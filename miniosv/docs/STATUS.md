# Status

Updated per commit. Newest entry on top.

## POSIX shims: `<libgen.h>`

- `miniosv/stubs/libgen.h` provides POSIX `basename()` and `dirname()` as
  small `static inline` implementations. DuckDB uses `basename()` in exactly
  one place (extracting a friendly process name from argv[0]-style input);
  llvm-libc does not ship `<libgen.h>`.
- `Makefile` puts `-Iapp/miniosv/stubs` on the amalgamation TU's compile line
  only — the rest of the kernel still uses llvm-libc's headers unshadowed.

The amalgamation compile now clears the `<libgen.h>` file-not-found fatal.
The next fatal is inside the vendored cpp-httplib block (`<arpa/inet.h>` at
duckdb.cpp:282913, followed by ~8 more networking headers). That block is
gated by `#ifndef DUCKDB_DISABLE_BUILTIN_HTTPLIB` upstream, so the next PR
disables it via a compile-time flag rather than shimming a networking stack.

Beyond httplib, the known remaining errors are the `std::wstring` /
`std::wstringstream` collisions with libc++'s narrow-only build (source
patch, planned two PRs out).

## Amalgamation build wired (latent)

- `Makefile` gains rules to regenerate `src/amalgamation/duckdb.{hpp,cpp}` on
  demand via upstream's `scripts/amalgamation.py`, and a compile rule for the
  resulting `.cpp` (with `-Wno-error -w` so DuckDB's vendored warnings do not
  fail the kernel's strict `-Werror` surface).
- Both rules sit **latent** — no top-level target depends on the amalgamation
  object yet, so `make -j` from miniOSv still only compiles our driver.

## Skeleton in place

- `Makefile` (fork root) declares `app-objects = app/miniosv/main.o` so
  miniOSv's build picks up our driver.
- `miniosv/main.cc` prints one line and halts.

**Next:** disable the vendored cpp-httplib block via
`-DDUCKDB_DISABLE_BUILTIN_HTTPLIB` on the amalgamation TU's compile line.
