# Status

Updated per commit. Newest entry on top.

## Skeleton in place

- `Makefile` (fork root) declares `app-objects = app/miniosv/main.o` so
  miniOSv's build picks up our driver.
- `miniosv/main.cc` prints one line and halts.
- Docs (`PLAN.md`, this file) landed.

DuckDB is not yet built. No shims added. No source patches yet.

**Next:** wire the amalgamation build.
