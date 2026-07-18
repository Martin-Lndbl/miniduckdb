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
#include <cstdarg>
#include <cstdio>
#include <cmath>
#include <sys/syscall.h>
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
    // Halt the CPU definitively: mask interrupts, then wait. On x86 that's
    // cli+hlt; on aarch64 it's masking IRQ/FIQ (DAIFSet I|F) then wfi. An
    // NMI (x86) / SError (aarch64) could still wake it, but nothing in this
    // image sends one.
    while (true) {
#if defined(__x86_64__)
        asm volatile("cli\n\thlt");
#elif defined(__aarch64__)
        asm volatile("msr daifset, #3\n\twfi");
#else
#error "posix_stubs: unsupported architecture for halt"
#endif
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

// syscall(): miniOSv is a unikernel — there is no syscall() instruction path
// for app code and llvm-libc ships no syscall() wrapper. DuckDB's RandomEngine
// seeds its PRNG with syscall(SYS_getrandom, ...) whenever SYS_getrandom is
// defined; it is on aarch64's <bits/syscall.h> but NOT on x64's (which only
// defines __NR_getrandom), so this reference only appears in the arm build,
// where the x86 build silently falls through to its chrono fallback instead.
//
// Rather than panic (this sits on a live path — RandomEngine is constructed
// for any query that touches random()/sampling/hash seeds), forward the one
// SYS_getrandom case to miniOSv's native getrandom() so seeding stays real,
// and return -1/ENOSYS for anything else so callers take their own fallback,
// matching the x64 build's implicit behaviour.
ssize_t getrandom(void *buf, size_t count, unsigned int flags);

long syscall(long number, ...)
{
    va_list ap;
    va_start(ap, number);
#ifdef SYS_getrandom
    if (number == SYS_getrandom) {
        void        *buf   = va_arg(ap, void *);
        size_t       count = va_arg(ap, size_t);
        unsigned int flags = va_arg(ap, unsigned int);
        va_end(ap);
        return getrandom(buf, count, flags);
    }
#endif
    va_end(ap);
    errno = ENOSYS;
    return -1;
}

}
