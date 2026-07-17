// osv_app_main is the entry point miniOSv calls once early boot finishes.
// This is the miniOSv-side driver for the DuckDB port. For the first
// bootstrap milestone it opens an in-memory database, runs a trivial
// SELECT, prints the result, and halts so the guest console keeps the
// output visible.

#include "duckdb.hpp"

#include <cstdio>

extern "C" void osv_app_main()
{
    printf("miniduckdb: opening in-memory database\n");
    duckdb::DuckDB db(nullptr);
    duckdb::Connection con(db);

    auto result = con.Query("SELECT 42 AS answer, 'hello from miniOSv' AS greeting;");
    result->Print();

    printf("miniduckdb: query complete; halting\n");
    while (true) {
        asm volatile("" ::: "memory");
    }
}
