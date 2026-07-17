# Porting plan

Bring DuckDB up as the single application running inside miniOSv, without
modifying the miniOSv kernel. Ship it as an incremental, reviewable commit
sequence on this fork's `feature/miniosv-port` branch.

## Principles

- **All changes live in this fork.** The miniOSv kernel is not modified. If
  DuckDB needs something miniOSv does not provide, we shim it or patch DuckDB.
- **Prefer shims over source patches.** Additive shims under
  `miniosv/stubs/` keep the vendored `src/` tree close to upstream and easy
  to re-amalgamate.
- **Patch `src/` only when a POSIX assumption is baked in deep.** Every such
  patch is a distinct commit with a short justification.
- **Amalgamation is the compilation unit.** miniOSv sees one big `duckdb.cpp`
  produced on demand by upstream's own `scripts/amalgamation.py`. Fast
  rebuilds, and edits to `src/` regenerate automatically.
- **Halt on blockers.** If a dependency cannot be shimmed or patched cleanly
  (e.g. requires kernel-level features miniOSv genuinely lacks), record it
  in `STATUS.md` and stop — do not paper over with a no-op stub.
- **One commit per concept.** Wiring, each stub, each source patch, each
  runtime capability — all separate.

## Bootstrap sequence

1. **Skeleton.** Replace upstream's top-level Makefile with a miniOSv-facing
   one, add `miniosv/main.cc` that prints "hello". Boots and halts.
2. **Amalgamation wiring.** `Makefile` regenerates `src/amalgamation/duckdb.{hpp,cpp}`
   on demand and compiles the resulting `.cpp` into the kernel image.
   `main.cc` does not yet include `duckdb.hpp`; first amalgamation-TU
   compile surfaces the real error surface.
3. **POSIX shims.** For each missing header/symbol the amalgamation asks for
   (`<libgen.h>`, ...), add a minimal shim under `miniosv/stubs/` and put
   `miniosv/stubs/` on the include path.
4. **Source patches.** For deeper mismatches — e.g. `std::wstring`,
   Windows-only branches — patch `src/` and regenerate the amalgamation.
   Each patch is its own commit.
5. **First `#include "duckdb.hpp"` in `main.cc`.** Header compiles clean;
   any remaining amalgamation TU errors are linkage-only.
6. **Open an in-memory database.**
7. **Run `SELECT 42;` and print the result.** End of bootstrap.

## After bootstrap

Whatever the user wants to demonstrate — reading NVMe-backed Parquet from the
kernel image's disk, TPC-H on synthetic data, an HTTP-driven query surface —
follows once bootstrap is green. Add features one commit at a time; keep
`STATUS.md` current.

## What this port does not aim to do

- Sync with upstream DuckDB.
- Support aarch64. miniOSv builds aarch64 elsewhere, but this port only
  targets x86-64 for now.
- Support extensions loaded at runtime (miniOSv has no dynamic loader).
- Match upstream test coverage. A green `SELECT 42` is a win here.
