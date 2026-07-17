# Status

Updated per commit. Newest entry on top.

## POSIX stubs: silent → loud

Every stub in `miniosv/stubs/posix_stubs.cc` now halts the guest with an
explicit serial-console line if it's ever actually called at runtime:

```
> SELECT SINH(1);
miniduckdb: fatal — unsupported libc call to 'sinh'; halting.
```

The previous behaviour (return `NAN` / return `-1` / set `errno`) satisfied
the linker but turned any real call into silently-wrong results. Loud
halting makes misuse impossible to miss and keeps this file honest about
the libc surface we don't implement.

Covered: `fseek`, `ftell` (yyjson's FILE\*-based JSON reader), `realpath`
(DuckDB filesystem path canonicalization), `acosh`, `asinh`, `atanh`,
`cosh`, `sinh`, `tanh`, `lgamma`, `tgamma` (SQL wrappers in
`core_functions`).

Verified:
- TPC-H Q1 still runs (none of the stubs are on that path).
- `SELECT SINH(1);` in the REPL prints the panic line and halts.
- `nm` on the linked kernel confirms every one of these symbols resolves
  to `posix_stubs.o` — no weak libc definition is winning.

Related audit (kernel side, not this fork): `nm` on `duckdb.o` reports
`dlopen`, `dlsym`, `mmap`, `munmap`, `sysconf`, `getenv` as undefined
references, all satisfied by miniOSv's own libc — `libc/{dlfcn,mman,env}.o`
and `runtime.o`. That leaves the correctness of those miniOSv-side stubs
outside the scope of this fork; if they turn out to silently misbehave
(e.g. `mmap` returning a nonsense pointer), the fix lives in miniOSv,
not here.

## Static TPC-H generator + core_functions → TPC-H Q1 runs

Two DuckDB extensions linked in, registered at startup via
`db.LoadStaticExtension<T>()`. All 22 queries execute at SF 0.01. (See
PR #8.)

## Serial-console REPL

Guest reads SQL from the serial console until Ctrl-D; multi-line accumulates
until `;`. Bypasses libc stdin (which returns EOF) and polls COM1 directly.
(See PR #7.)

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

**Next:** open. Bootstrap is done; port surface is loud about what it does
not support. Follow-up threads (from earlier discussion): persistent
storage would need NVMe + FS in the kernel; a network-served query
protocol would need networking exposed to app code.
