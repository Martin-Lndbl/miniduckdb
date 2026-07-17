# miniduckdb — the miniOSv port of DuckDB.
#
# This file replaces upstream DuckDB's convenience Makefile (a wrapper around
# their CMake build). It is NOT meant to be invoked directly: it is included
# by miniOSv's top-level Makefile via `include app/Makefile` and just declares
# which objects get linked into the kernel image.
#
# All object paths are relative to miniOSv's root; from here (the fork root
# mounted at app/) we prefix everything with `app/`.
#
# For the fork's purpose and layout, see README.md.
# For the porting roadmap and current status, see miniosv/docs/{PLAN,STATUS}.md.

# DuckDB is linked into the kernel via its single-TU amalgamation. main.cc
# uses the public C++ API from src/include/duckdb.hpp; the amalgamation
# collapses the whole engine into duckdb.cpp. posix_stubs.cc supplies libc
# symbols DuckDB references but llvm-libc doesn't ship (fseek/ftell/
# realpath); the stubs return errors — miniOSv does not exercise those code
# paths at runtime. See miniosv/docs/PLAN.md for porting principles and
# STATUS.md for what compiles and runs today.
app-objects = app/miniosv/main.o \
              app/miniosv/stubs/posix_stubs.o \
              app/src/amalgamation/duckdb.o

# ---------------------------------------------------------------------------
# DuckDB single-translation-unit amalgamation.
#
# Upstream ships DuckDB as a many-file CMake build. miniOSv builds a flat set
# of objects with no CMake, so we collapse DuckDB into one TU via upstream's
# own scripts/amalgamation.py. The rule regenerates on demand: delete
# app/src/amalgamation/ and re-run make after patching app/src/.
#
# The generated duckdb.cpp is compiled with -w and -Wno-error so vendored
# warnings don't fail the kernel's -Werror surface; app/miniosv/main.cc and
# the rest of the kernel still get the full warning treatment.
#
# The generated .cpp is picked up by app-objects (above); `make -j` from
# miniOSv regenerates it and compiles it into the kernel image. Run
# `make amalgamation` for a regen-only convenience target.
# ---------------------------------------------------------------------------

DUCKDB_AMAL_HPP := app/src/amalgamation/duckdb.hpp
DUCKDB_AMAL_CPP := app/src/amalgamation/duckdb.cpp

# One Python invocation produces both files; GNU-make grouped targets (`&:`)
# stops parallel make from firing the script twice.
$(DUCKDB_AMAL_CPP) $(DUCKDB_AMAL_HPP) &:
	@echo "  AMALGAMATE app -> src/amalgamation/"
	@cd app && python3 scripts/amalgamation.py > /dev/null

# The vendored TU is .cpp (upstream convention), not the kernel's .cc — add a
# targeted rule instead of teaching the top-level %.o: %.cc pattern about .cpp.
# -Iapp/miniosv/stubs makes the fork's POSIX shim headers (currently just
# <libgen.h>) visible ONLY to the DuckDB TU, so the rest of the kernel keeps
# using llvm-libc's headers unshadowed.
#
# DuckDB feature disables (see miniosv/docs/STATUS.md for rationale):
#   -DDUCKDB_DISABLE_BUILTIN_HTTPLIB    skip the vendored cpp-httplib block,
#                                       which would need a full networking
#                                       stack (arpa/inet.h, netdb.h, poll.h,
#                                       sys/socket.h, ...) that miniOSv does
#                                       not provide. Upstream's own gate.
#   -DDUCKDB_MINIOSV_NO_WCHAR_INSTANTIATIONS  gate a fork-owned #ifdef in
#                                             third_party/fmt/format.cc that
#                                             skips the explicit-instantiation
#                                             block for wchar_t. libc++ is
#                                             narrow-only, so those force
#                                             basic_string<wchar_t> which
#                                             needs the undefined
#                                             char_traits<wchar_t>.
#   -include miniosv/stubs/wchar_shim.hpp     force-include a tiny header
#                                             that adds std::wstring /
#                                             std::wstringstream aliases so
#                                             fmt's template DEFINITIONS
#                                             (never instantiated) can parse.
$(out)/app/src/amalgamation/duckdb.o: $(DUCKDB_AMAL_CPP) | generated-headers $(out)/.libcxx-built
	$(makedir)
	$(call quiet, $(CXX) $(CXXFLAGS) -Iapp/miniosv/stubs \
	    -DDUCKDB_DISABLE_BUILTIN_HTTPLIB \
	    -DDUCKDB_MINIOSV_NO_WCHAR_INSTANTIATIONS \
	    -include app/miniosv/stubs/wchar_shim.hpp \
	    -Wno-error -w -c -o $@ $<, CXX $<)

# main.cc uses the amalgamated DuckDB header. Depend on the generated .hpp
# so a fresh clone builds it before compiling main.o, and add the include
# path so `#include "duckdb.hpp"` resolves.
$(out)/app/miniosv/main.o: $(DUCKDB_AMAL_HPP)
$(out)/app/miniosv/main.o: CXXFLAGS += -Iapp/src/amalgamation

# Phony convenience: `make amalgamation` from miniOSv root regenerates without
# linking. Useful when iterating on src/ patches.
.PHONY: amalgamation
amalgamation: $(DUCKDB_AMAL_CPP) $(DUCKDB_AMAL_HPP)
