# Status

Updated per commit. Newest entry on top.

## `SELECT 42` runs inside miniOSv 🎉

The bootstrap milestone is done. `miniosv/main.cc` opens an in-memory
`duckdb::DuckDB`, gets a `Connection`, runs
`SELECT 42 AS answer, 'hello from miniOSv' AS greeting;` and prints the
resulting relation. Serial console after boot:

```
miniosv UEFI stub starting
OSv v0.1
Booted up in 1559.12 ms
miniduckdb: opening in-memory database
answer  greeting
INTEGER VARCHAR
[ Rows: 1]
42      hello from miniOSv

miniduckdb: query complete; halting
```

### Changes in this milestone

- `Makefile` — link `app/src/amalgamation/duckdb.o` into the kernel. `main.o`
  gets `-Iapp/src/amalgamation` so `#include "duckdb.hpp"` resolves.
- `miniosv/main.cc` — opens the DB, runs the query, prints via
  `result->Print()`, halts.
- `miniosv/stubs/posix_stubs.cc` — implementations of three libc symbols
  llvm-libc does not ship but the DuckDB amalgamation references:
  `fseek`, `ftell` (used by yyjson's `yyjson_read_fp`), `realpath` (used by
  DuckDB filesystem code). Each returns an error at runtime. miniOSv does
  not exercise these code paths — the query flow is entirely in-memory —
  so the stubs are unreachable at runtime. Their job is purely to satisfy
  the linker.

### What runs

- The core DuckDB engine: parser (libpg_query), planner, expression
  execution, in-memory table storage, catalog, result printing.
- `fmt` for formatting.
- Everything the amalgamation includes minus the cpp-httplib block and
  the wchar_t explicit instantiations (disabled in earlier PRs).

### What doesn't yet

- File-backed databases (would need a real fs).
- The httpfs extension (deliberately gated out).
- Dynamic extension loading (no dlopen).
- Multi-threaded queries — not tested. `main.cc` runs the single query on
  the app thread; the connection may still spin threads internally.

### Earlier milestones

- **Wide-char surface patched** — narrow-only libc++ meets DuckDB's fmt
  bindings. `wchar_shim.hpp` + a small fmt gate.
- **Vendored cpp-httplib disabled** — `-DDUCKDB_DISABLE_BUILTIN_HTTPLIB`.
- **POSIX shims** — `<libgen.h>` (`basename`/`dirname`).
- **Amalgamation build wired** — regenerates on demand from `src/`.
- **Integration skeleton** — top-level `Makefile` replaced; `main.cc` stub.
- **README rewrite** — first commit; explains the fork's purpose.

### Next

Beyond the bootstrap, the interesting questions become app-side rather than
port-side:

- Persistent storage: point DuckDB at the NVMe boot disk?
- Serving queries: a serial-console REPL, or a network protocol once
  miniOSv's networking is exposed to app code?
- Benchmarks: how does DuckDB fare on this stack under AWS Nitro?
