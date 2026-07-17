# Status

Updated per commit. Newest entry on top.

## Amalgamation build wired (latent)

- `Makefile` gains rules to regenerate `src/amalgamation/duckdb.{hpp,cpp}` on
  demand via upstream's `scripts/amalgamation.py`, and a compile rule for the
  resulting `.cpp` (with `-Wno-error -w` so DuckDB's vendored warnings do not
  fail the kernel's strict `-Werror` surface).
- Both rules sit **latent** — no top-level target depends on the amalgamation
  object yet, so `make -j` from miniOSv still only compiles our driver.
  Exercise on demand with `make amalgamation` or by asking for the object
  path directly.
- App-objects will pick up `app/src/amalgamation/duckdb.o` once the missing
  POSIX shims and source patches in follow-up PRs make the amalgamation TU
  compile cleanly.

## Skeleton in place

- `Makefile` (fork root) declares `app-objects = app/miniosv/main.o` so
  miniOSv's build picks up our driver.
- `miniosv/main.cc` prints one line and halts.
- Docs (`PLAN.md`, this file) landed.

DuckDB is not yet built. No shims added. No source patches yet.

**Next:** POSIX shims for the amalgamation compile (`<libgen.h>`, ...).
