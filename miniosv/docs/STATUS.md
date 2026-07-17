# Status

Updated per commit. Newest entry on top.

## Vendored cpp-httplib disabled

- `Makefile` adds `-DDUCKDB_DISABLE_BUILTIN_HTTPLIB` to the amalgamation TU's
  compile line. Upstream's own guard skips the entire cpp-httplib block,
  which pulls in `<arpa/inet.h>`, `<netdb.h>`, `<poll.h>`, `<sys/socket.h>`,
  `<netinet/in.h>`, `<netinet/tcp.h>`, `<net/if.h>`, `<sys/un.h>`,
  `<ifaddrs.h>` — a whole networking stack miniOSv doesn't provide.
- With httplib gone, DuckDB has no built-in HTTP client. That's fine for
  local queries; if a later feature wants HTTP (e.g. the httpfs extension),
  we'll port miniOSv's own networking to DuckDB rather than dragging a full
  POSIX socket layer under it.

The amalgamation compile is now down to **4 errors, all wide-character
related** — 3 direct `std::wstring` / `std::wstringstream` collisions with
libc++'s narrow-only build, plus 1 cascading `vformat` explicit-instantiation
failure that depends on `wstring`. The next PR patches these in `src/`.

## POSIX shims: `<libgen.h>`

- `miniosv/stubs/libgen.h` provides POSIX `basename()` and `dirname()` as
  small `static inline` implementations.
- `Makefile` puts `-Iapp/miniosv/stubs` on the amalgamation TU's compile line
  only.

## Amalgamation build wired (latent)

- `Makefile` gains rules to regenerate `src/amalgamation/duckdb.{hpp,cpp}` on
  demand and compile the resulting `.cpp` with `-Wno-error -w`.
- Latent — no top-level target depends on the amalgamation object yet.

## Skeleton in place

- `Makefile` declares `app-objects = app/miniosv/main.o`.
- `miniosv/main.cc` prints one line and halts.

**Next:** patch `std::wstring` / `std::wstringstream` usage out of DuckDB
source; regenerate the amalgamation. Should clear the last compile errors.
