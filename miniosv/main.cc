// osv_app_main is the entry point miniOSv calls once early boot finishes.
// This is the bootstrap stub for the DuckDB port: it prints a marker and
// spins, so the kernel banner stays visible on the serial console. Actual
// DuckDB hookup lands in later commits (see miniosv/docs/PLAN.md).

#include <cstdio>

extern "C" void osv_app_main()
{
    printf("miniduckdb: hello from the DuckDB port bootstrap\n");

    while (true) {
        asm volatile("" ::: "memory");
    }
}
