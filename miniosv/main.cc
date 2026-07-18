// miniOSv-side driver for miniduckdb.
//
// Runs a serial-console SQL REPL against an in-memory DuckDB. miniOSv's
// llvm-libc stdin path returns EOF (libc/stdio/llvm_stdio.cc), so we bypass
// it and read the COM1 UART directly. The kernel is a single-address-space
// unikernel, so port I/O from app code just works.

// Include DuckDB via its canonical public header rather than the
// amalgamation: the amalgamation strips header guards, so any internal
// header (e.g. ExtensionLoader) included alongside it triggers
// redefinition. src/include/duckdb.hpp gates on the same guards the
// internal headers use, so main.cc, tpch_extension.hpp, and the extension
// TUs all agree.
#include "duckdb.hpp"
#include "tpch_extension.hpp"
#include "core_functions_extension.hpp"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>

namespace {

#if defined(__x86_64__)

// COM1 UART register layout (see drivers/isa-serial-base.cc in miniOSv).
constexpr uint16_t COM1_BASE   = 0x3f8;
constexpr uint16_t COM1_DATA   = COM1_BASE + 0;
constexpr uint16_t COM1_LSR    = COM1_BASE + 5;
constexpr uint8_t  LSR_RX_READY = 0x01;

inline uint8_t inb(uint16_t port)
{
    uint8_t val;
    asm volatile("inb %1, %0" : "=a"(val) : "Nd"(port));
    return val;
}

int read_char_blocking()
{
    while (!(inb(COM1_LSR) & LSR_RX_READY)) {
        asm volatile("pause");
    }
    return inb(COM1_DATA);
}

#elif defined(__aarch64__)

// PL011 UART register layout (see drivers/pl011.cc in miniOSv). aarch64 has
// no port I/O, so the UART is memory-mapped. QEMU's "virt" machine — the
// target scripts/run.py boots — maps PL011 at 0x9000000. Registers are
// accessed as 32-bit MMIO (byte accesses don't decode on the SBSA UART);
// RXFE (receive FIFO empty) in the flag register gates a blocking read of
// the data register.
constexpr uintptr_t PL011_BASE   = 0x9000000;
constexpr uintptr_t UARTDR       = PL011_BASE + 0x00;
constexpr uintptr_t UARTFR       = PL011_BASE + 0x18;
constexpr uint32_t  UARTFR_RXFE  = 1u << 4;

inline uint32_t mmio_read32(uintptr_t addr)
{
    return *reinterpret_cast<volatile uint32_t *>(addr);
}

int read_char_blocking()
{
    while (mmio_read32(UARTFR) & UARTFR_RXFE) {
        asm volatile("yield");
    }
    return static_cast<int>(mmio_read32(UARTDR) & 0xff);
}

#else
#error "miniduckdb: unsupported architecture for serial console"
#endif

// Read one line from the console. Handles CR/LF as terminator, DEL/BS for
// edits, Ctrl-C to cancel the current line (returns false), Ctrl-D as EOF
// (returns false with `eof` set).
bool read_line(std::string &out, bool &eof)
{
    out.clear();
    eof = false;
    for (;;) {
        int c = read_char_blocking();
        if (c == '\r' || c == '\n') {
            printf("\n");
            fflush(stdout);
            return true;
        }
        if (c == 0x7f || c == 0x08) {
            if (!out.empty()) {
                out.pop_back();
                printf("\b \b");
                fflush(stdout);
            }
            continue;
        }
        if (c == 0x03) {         // Ctrl-C
            printf("^C\n");
            fflush(stdout);
            return false;
        }
        if (c == 0x04) {         // Ctrl-D
            printf("\n");
            fflush(stdout);
            eof = true;
            return false;
        }
        if (c < 0x20) continue;  // ignore other control chars
        out.push_back(static_cast<char>(c));
        printf("%c", static_cast<char>(c));
        fflush(stdout);
    }
}

bool statement_complete(const std::string &sql)
{
    auto end = sql.find_last_not_of(" \t\r\n");
    return end != std::string::npos && sql[end] == ';';
}

// Meta-commands are single lines starting with '.', modelled on the sqlite
// CLI ("dot commands"). They short-circuit before the SQL accumulator, do
// not require a terminating ';', and only match at the start of a fresh
// statement (i.e. when the accumulator is empty).
bool handle_meta(const std::string &cmd, bool &timer_on)
{
    if (cmd == ".timer on")  { timer_on = true;  printf("Timer on.\n");  return true; }
    if (cmd == ".timer off") { timer_on = false; printf("Timer off.\n"); return true; }
    if (cmd == ".help" || cmd == ".?") {
        printf("Meta-commands (each on its own line, no trailing ';'):\n");
        printf("  .timer on    print elapsed wall-clock time after each query\n");
        printf("  .timer off   silence timing (default)\n");
        printf("  .help        show this list\n");
        return true;
    }
    printf("Unknown meta-command '%s'. Try .help.\n", cmd.c_str());
    return true;
}

void print_elapsed(std::chrono::steady_clock::duration d)
{
    // Auto-scale so short queries do not print as "0.000 ms". Anything at
    // or above 1 s is shown in seconds so tables with big scans stay
    // readable.
    auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(d).count();
    if (ns < 1'000) {
        printf("Run Time: %lld ns\n", (long long)ns);
    } else if (ns < 1'000'000) {
        printf("Run Time: %.3f us\n", ns / 1'000.0);
    } else if (ns < 1'000'000'000) {
        printf("Run Time: %.3f ms\n", ns / 1'000'000.0);
    } else {
        printf("Run Time: %.3f s\n", ns / 1'000'000'000.0);
    }
}

void print_banner()
{
    printf("\n");
    printf("miniduckdb REPL — in-memory DuckDB on miniOSv\n");
    printf("End statements with ';'. Ctrl-C cancels, Ctrl-D exits.\n");
    printf("Meta-commands start with '.'; try .help.\n");
    printf("\n");
}

}

extern "C" void osv_app_main()
{
    duckdb::DuckDB db(nullptr);

    // Register extensions statically. LoadStaticExtension<T>() is DuckDB's
    // own path for extensions linked into the main binary rather than
    // dlopen'd at runtime. core_functions supplies the SQL surface most
    // queries reach for (sum, avg, extract, ...); tpch adds dbgen and
    // PRAGMA tpch(N).
    db.LoadStaticExtension<duckdb::CoreFunctionsExtension>();
    db.LoadStaticExtension<duckdb::TpchExtension>();

    duckdb::Connection con(db);

    print_banner();

    bool timer_on = false;

    std::string sql;
    std::string line;
    bool eof = false;

    while (!eof) {
        printf("%s", sql.empty() ? "> " : ". ");
        fflush(stdout);

        if (!read_line(line, eof)) {
            // Ctrl-C or Ctrl-D: drop any accumulated statement.
            sql.clear();
            continue;
        }

        // Meta-commands (.timer on/off, .help). Only recognised at the
        // start of a fresh statement so they cannot swallow a line inside
        // a multi-line SQL block that happens to begin with '.'.
        if (sql.empty() && !line.empty() && line[0] == '.') {
            handle_meta(line, timer_on);
            continue;
        }

        if (!sql.empty()) sql.push_back('\n');
        sql += line;

        if (!statement_complete(sql)) {
            continue;
        }

        // Time only Query(); Print() is UI and shouldn't skew the number
        // reviewers care about.
        auto start = std::chrono::steady_clock::now();
        auto result = con.Query(sql);
        auto end   = std::chrono::steady_clock::now();
        result->Print();
        if (timer_on) {
            print_elapsed(end - start);
        }
        sql.clear();
    }

    printf("miniduckdb: REPL exited; halting\n");
    while (true) {
        asm volatile("" ::: "memory");
    }
}
