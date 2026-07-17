// miniOSv: last-resort stubs for libc symbols that llvm-libc does not ship
// but the DuckDB amalgamation, tpch, and core_functions reference at link
// time. Each stub loudly identifies itself on the serial console and halts.
//
// This replaces the earlier "silent noop / return NaN" behaviour, which
// satisfied the linker but turned any actual runtime call into silently
// wrong results (e.g. a SQL `SINH(1)` returned NaN as if the input were bad,
// masking that the guest has no wide libm surface at all). Loud halting
// makes misuse impossible to miss, and keeps this file honest about which
// libc surface the port genuinely does not implement.
//
// If a stub is ever seen firing on a real code path we care about, the fix
// is EITHER a proper implementation (or a specific narrow shim) here, OR a
// SQL-level guard higher up — not to make the stub silent again.
//
// A short list of what's covered and why nothing exercised so far hits it:
//
//   fseek, ftell     yyjson's FILE*-based JSON reader (yyjson_read_fp).
//                    In-memory DuckDB never opens a FILE*, so nothing on
//                    the REPL or TPC-H path reaches this.
//   realpath         DuckDB path canonicalization. No filesystem here.
//   acosh..tanh      SQL SINH(x), COSH(x), ... in core_functions.
//                    TPC-H does not use them; miniduckdb REPL users only
//                    hit them by explicitly typing the SQL wrapper.
//   lgamma, tgamma   SQL LGAMMA(x), TGAMMA(x); same story.

#include <cerrno>
#include <cstdio>
#include <cmath>
#include <sys/types.h>

namespace {

[[noreturn]] void panic(const char *sym)
{
    // The console is set up long before any of these can fire, so plain
    // stdout is safe. Flush belt-and-braces in case something buffered a
    // preceding fprintf.
    fprintf(stderr,
            "\nminiduckdb: fatal — unsupported libc call to '%s'; halting.\n",
            sym);
    fflush(stderr);
    fflush(stdout);
    // cli+hlt keeps the CPU halted definitively (an NMI could still wake
    // it, but nothing in this image sends one).
    while (true) {
        asm volatile("cli\n\thlt");
    }
}

}

extern "C" {

#define PANIC_STUB0(NAME, RET) \
    RET NAME(void) { panic(#NAME); }
#define PANIC_STUB1(NAME, RET, A1) \
    RET NAME(A1) { panic(#NAME); }
#define PANIC_STUB2(NAME, RET, A1, A2) \
    RET NAME(A1, A2) { panic(#NAME); }
#define PANIC_STUB3(NAME, RET, A1, A2, A3) \
    RET NAME(A1, A2, A3) { panic(#NAME); }

// stdio: FILE*-based operations that only yyjson_read_fp uses in-tree.
PANIC_STUB3(fseek,   int,   std::FILE *, long, int)
PANIC_STUB1(ftell,   long,  std::FILE *)

// path canonicalization — no filesystem behind this image.
PANIC_STUB2(realpath, char *, const char *, char *)

// wide libm surface: SQL wrappers exist in core_functions; nothing on
// the tested query paths calls them, but that could change.
PANIC_STUB1(acosh,  double, double)
PANIC_STUB1(asinh,  double, double)
PANIC_STUB1(atanh,  double, double)
PANIC_STUB1(cosh,   double, double)
PANIC_STUB1(sinh,   double, double)
PANIC_STUB1(tanh,   double, double)
PANIC_STUB1(lgamma, double, double)
PANIC_STUB1(tgamma, double, double)

}
