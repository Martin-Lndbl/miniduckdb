# Status

Updated per commit. Newest entry on top.

## Static TPC-H generator + core_functions → TPC-H Q1 runs 🎉

Two DuckDB extensions are now linked into the miniOSv image and registered
at startup via `db.LoadStaticExtension<T>()` — no dlopen path required:

- **`tpch`** — the TPC-H schema/data generator plus the `PRAGMA tpch(N)` /
  `tpch(N)` machinery. Provides `CALL dbgen(sf=…)`.
- **`core_functions`** — the aggregate + scalar function surface most SQL
  reaches for (`sum`, `avg`, `extract`, `regexp_matches`, etc.). Without
  this, even `SELECT SUM(x) …` errors out.

Session against the REPL from PR #7:

```
> CALL dbgen(sf=0.01);
Success

> PRAGMA tpch(1);
l_returnflag  l_linestatus  sum_qty     sum_base_price  ...  count_order
VARCHAR       VARCHAR       DECIMAL     DECIMAL         ...  BIGINT
[ Rows: 4]
A  F  380456.00  532348211.65   ...  14876
N  F   8971.00    12384801.37   ...    348
N  O  742802.00 1041502841.45   ...  29181
R  F  381449.00  534594445.35   ...  14902
```

### Wiring

- `Makefile` — a shared `DUCKDB_EXT_CXXFLAGS` variable captures the flags
  every DuckDB extension needs (internal-header includes, third-party
  includes, the same feature-disables as the amalgamation, the wchar
  shim). Per-extension pattern rules add extension-specific includes.
  `app-objects` picks up all `*.cpp` under each extension dir via `find`,
  so upstream cherry-picks that add new TUs Just Work.
- `main.cc` — calls `db.LoadStaticExtension<duckdb::CoreFunctionsExtension>()`
  and `db.LoadStaticExtension<duckdb::TpchExtension>()` right after
  constructing the DB. DuckDB's own template turns each Extension into an
  `ExtensionLoader`, runs `Load()`, finalises registration.
- One `-Dverbose=dbgen_verbose` on the tpch build renames dbgen's C-style
  global `verbose` (declared via `EXTERN long verbose;` in `dbgen/dss.h`)
  so it doesn't collide with the miniOSv kernel's own `bool verbose`.

### New stubs

`miniosv/stubs/posix_stubs.cc` now also supplies:

- `acosh, asinh, atanh, cosh, sinh, tanh` — hyperbolic trig.
- `lgamma, tgamma` — gamma functions.

llvm-libc doesn't ship them; `core_functions` has SQL wrappers that pull
them in at link time. Nothing in the TPC-H or REPL path calls these; the
stubs return `NAN` if invoked.

## Serial-console REPL

Guest reads SQL from the serial console until Ctrl-D; multi-line accumulates
until `;`. Kernel's `stdin` returns EOF, so the REPL polls the COM1 UART
directly via `inb` on `0x3f8`/`0x3fd`. (See PR #7.)

## `SELECT 42` runs inside miniOSv

`miniosv/main.cc` opens an in-memory `duckdb::DuckDB`, gets a `Connection`,
runs a trivial SELECT, prints the result. (See PR #6.)

## Vendored cpp-httplib disabled

- `Makefile` adds `-DDUCKDB_DISABLE_BUILTIN_HTTPLIB` to the amalgamation TU.

## POSIX shims: `<libgen.h>`

- `miniosv/stubs/libgen.h` provides POSIX `basename()` and `dirname()`.

## Amalgamation build wired

- `Makefile` regenerates `src/amalgamation/duckdb.{hpp,cpp}` on demand and
  compiles the resulting `.cpp` with `-Wno-error -w`.

## Skeleton in place

- `Makefile` declares `app-objects` including the driver, stubs, the
  amalgamation, and the two extensions.

**Next:** audit `miniosv/stubs/posix_stubs.cc` (and the extension symbol
surface generally) — turn every "silent stub" into either a real
implementation or an explicit-panic stub that names itself on the serial
console before halting. No more silent misbehaviour.
