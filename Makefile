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

app-objects = app/miniosv/main.o
