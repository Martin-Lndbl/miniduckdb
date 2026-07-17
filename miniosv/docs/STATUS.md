# Status

Updated per commit. Newest entry on top.

## Wide-char surface patched → amalgamation compiles clean 🎉

Three changes to make the DuckDB amalgamation TU compile against miniOSv's
narrow-only libc++:

- `src/include/duckdb/original/std/sstream.hpp` — drop the dead
  `using ::std::wstringstream;` re-export. Nothing in DuckDB uses
  `duckdb_base_std::wstringstream`.
- `third_party/fmt/format.cc` — gate the explicit-instantiation block for
  wchar_t behind `#ifndef DUCKDB_MINIOSV_NO_WCHAR_INSTANTIATIONS`. Those
  instantiations were the only remaining sites that forced full
  instantiation of `basic_string<wchar_t>` (via `std::wstring`), which
  requires the undefined `char_traits<wchar_t>`.
- `miniosv/stubs/wchar_shim.hpp` — force-included on the amalgamation TU
  only. Provides a minimal `std::char_traits<wchar_t>` specialization plus
  `std::wstring` / `std::wstringstream` aliases so fmt's template
  DEFINITIONS (which reference these types by name but never instantiate
  them) can parse. Nothing here is ever called at runtime.

The amalgamation object now builds:

```
$ make build/release.x64/app/src/amalgamation/duckdb.o
CXX app/src/amalgamation/duckdb.cpp
$ ls -lh build/release.x64/app/src/amalgamation/duckdb.o
-rw-r--r-- 287M duckdb.o          # unstripped; --gc-sections will shrink it
```

Still latent — `app-objects` does not yet include `duckdb.o`. Enabling the
link is the next PR; if link-time surprises appear (unresolved symbols,
missing pthread pieces, ...), each will be its own commit before the final
"first SELECT" lands.

## Vendored cpp-httplib disabled

- `Makefile` adds `-DDUCKDB_DISABLE_BUILTIN_HTTPLIB` to the amalgamation TU's
  compile line. Upstream's own guard skips the entire cpp-httplib block.
- DuckDB has no built-in HTTP client in the miniOSv image. Fine for local
  queries; if httpfs is wanted later, port miniOSv networking up to DuckDB.

## POSIX shims: `<libgen.h>`

- `miniosv/stubs/libgen.h` provides POSIX `basename()` and `dirname()` as
  small `static inline` implementations.

## Amalgamation build wired (latent)

- `Makefile` regenerates `src/amalgamation/duckdb.{hpp,cpp}` on demand and
  compiles the resulting `.cpp` with `-Wno-error -w`.

## Skeleton in place

- `miniosv/main.cc` prints one line and halts.
- `Makefile` declares `app-objects = app/miniosv/main.o`.

**Next:** enable link — add `app/src/amalgamation/duckdb.o` to `app-objects`,
teach `main.cc` to open an in-memory database and run `SELECT 42;`, address
any link-time surprises, boot in QEMU and confirm the answer prints.
