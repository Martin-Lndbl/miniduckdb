# Status

Updated per commit. Newest entry on top.

## Query timing in the REPL

sqlite-CLI-style dot commands and per-query timing:

```
> .help
Meta-commands (each on its own line, no trailing ';'):
  .timer on    print elapsed wall-clock time after each query
  .timer off   silence timing (default)
  .help        show this list

> .timer on
Timer on.

> SELECT 42;
[…]
Run Time: 1.121 ms

> CALL dbgen(sf=0.01);
[…]
Run Time: 205.541 ms

> PRAGMA tpch(1);
[…]
Run Time: 6.641 ms
```

Timing is measured around `Connection::Query()` only — `result->Print()` is
UI and its cost is deliberately excluded. Elapsed auto-scales: ns / μs / ms
/ s so a 900 ns statement doesn't render as `0.000 ms` and a 3.7 s scan
doesn't come out `3700.000 ms`. Default is off, matching the previous REPL
behaviour.

Dot commands are recognised only at the start of a fresh statement (empty
SQL accumulator), so a multi-line SQL block whose second line happens to
begin with `.` isn't swallowed as a meta-command.

## POSIX stubs: silent → loud

Every stub in `miniosv/stubs/posix_stubs.cc` halts the guest with an
explicit serial-console line if it's ever actually called at runtime.
(See PR #9.)

## Static TPC-H generator + core_functions → TPC-H queries run

Two DuckDB extensions linked in, registered at startup. All 22 queries
execute at SF 0.01. (See PR #8.)

## Serial-console REPL

Guest reads SQL from the serial console until Ctrl-D. Bypasses libc stdin
(which returns EOF) and polls COM1 directly. (See PR #7.)

## `SELECT 42` runs inside miniOSv

`miniosv/main.cc` opens an in-memory DB and runs a trivial SELECT. (See
PR #6.)

## Vendored cpp-httplib disabled

- `Makefile` adds `-DDUCKDB_DISABLE_BUILTIN_HTTPLIB` to the amalgamation TU.

## POSIX shims: `<libgen.h>`

- `miniosv/stubs/libgen.h` provides POSIX `basename()` and `dirname()`.

## Amalgamation build wired

- `Makefile` regenerates `src/amalgamation/duckdb.{hpp,cpp}` on demand.

## Skeleton in place

- `app-objects` picks up the driver, stubs, amalgamation, and both linked
  extensions.
