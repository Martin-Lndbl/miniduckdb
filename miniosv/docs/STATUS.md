# Status

Updated per commit. Newest entry on top.

## Serial-console REPL

`miniosv/main.cc` is now a REPL rather than a one-shot query. The guest
comes up, prints a banner, and reads SQL statements from the serial console
until Ctrl-D. Statements can span multiple lines; a terminating `;` is what
delimits them. Ctrl-C cancels the current statement; backspace edits.

Because miniOSv's `stdin` returns EOF (`libc/stdio/llvm_stdio.cc` in the
kernel), the REPL bypasses libc and polls the COM1 UART directly via `inb`
on port `0x3f8` / `0x3fd`. That works because miniOSv is a single-address-
space unikernel — port I/O from app code hits the hardware just like the
kernel's own driver would.

Serial session:

```
> SELECT 42 AS answer, 41+1 AS also_answer;
answer  also_answer
INTEGER INTEGER
[ Rows: 1]
42      42

>
miniduckdb: REPL exited; halting
```

Under QEMU with `-serial mon:stdio` the prompt appears once boot finishes;
Ctrl-A C toggles between the QEMU monitor and the guest if input isn't
routed. On AWS via `aws-deploy.py --attach` the console is the guest serial
directly.

## `SELECT 42` runs inside miniOSv

`miniosv/main.cc` opens an in-memory `duckdb::DuckDB`, gets a `Connection`,
runs a trivial SELECT, prints the result. (See PR #6.)

## Vendored cpp-httplib disabled

- `Makefile` adds `-DDUCKDB_DISABLE_BUILTIN_HTTPLIB` to the amalgamation
  TU's compile line.

## POSIX shims: `<libgen.h>`

- `miniosv/stubs/libgen.h` provides POSIX `basename()` and `dirname()` as
  small `static inline` implementations.

## Amalgamation build wired

- `Makefile` regenerates `src/amalgamation/duckdb.{hpp,cpp}` on demand and
  compiles the resulting `.cpp` with `-Wno-error -w`.

## Skeleton in place

- `Makefile` declares `app-objects` including our driver and the
  amalgamation object.

**Next:** static TPC-H — link DuckDB's `tpch` extension so
`CALL dbgen(sf=0.01)` populates the in-memory schema and TPC-H queries
answer from the REPL without ever touching a disk.
