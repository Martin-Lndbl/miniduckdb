// miniOSv: wide-character shim for the DuckDB amalgamation TU.
//
// libc++ is built narrow-only (see x86OSv/scripts/build-libcxx.sh), so
// `std::wstring`, `std::wstringstream`, and `std::char_traits<wchar_t>` are
// not exported. Nothing in the miniOSv image uses wide chars at runtime, so
// none of these are ever actually called. But the vendored `fmt` inside
// DuckDB has non-dependent references to `std::wstring` in template return
// types (e.g. `template <typename T> std::wstring to_wstring(const T&)`) —
// the compiler needs those types to be complete at PARSE time, not just at
// instantiation. This shim provides just enough for the templates to parse.
//
// Force-included via `-include` on the amalgamation TU's compile line only;
// the rest of the kernel keeps libc++'s narrow-only exports unshadowed.
//
// Note: technically extending namespace std with new names is UB, but the
// alternative — patching every fmt reference to wstring in-tree — is worse
// for maintainability. Nothing here is ever executed at runtime.

#pragma once

#include <string>
#include <sstream>
#include <cstring>

namespace std {

// Minimal char_traits<wchar_t> so basic_string<wchar_t> can be instantiated.
// libc++'s primary basic_string template only checks
// `is_same<_CharT, traits_type::char_type>::value` (a static_assert) — so as
// long as `char_type` is `wchar_t`, the assert passes and instantiation
// proceeds. No member function of char_traits<wchar_t> is ever called
// because the runtime never actually uses a wstring.
template <>
struct char_traits<wchar_t> {
    using char_type  = wchar_t;
    using int_type   = long;
    using off_type   = long long;
    using pos_type   = long long;
    using state_type = int;
};

using wstring = basic_string<wchar_t>;
using wstringstream = basic_stringstream<wchar_t>;

}
