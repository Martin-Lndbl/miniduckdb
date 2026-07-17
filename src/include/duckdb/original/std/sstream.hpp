#pragma once

#include <sstream>

#define DUCKDB_BASE_STD

namespace duckdb_base_std {
using ::std::basic_stringstream;
using ::std::stringstream;
// miniOSv: libc++ is built narrow-only, so std::wstringstream is not
// exported. Nothing in DuckDB actually references
// duckdb_base_std::wstringstream, so drop the re-export.
} // namespace duckdb_base_std
