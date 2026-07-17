// miniOSv: stub implementations for POSIX libc functions that llvm-libc does
// not ship. DuckDB references them from code paths that miniOSv does not
// exercise (file-backed I/O and path canonicalization). If any of these
// stubs is actually called at runtime, the caller sees a normal "operation
// failed" return — not a crash.

#include <cerrno>
#include <cstdio>
#include <cstddef>

extern "C" {

// stdio: file-position primitives used by yyjson's yyjson_read_fp (JSON
// reading from FILE*). miniOSv has no real file streams routed here, so any
// FILE* handed in would already be a caller mistake; report failure.
int fseek(std::FILE *, long, int)
{
    errno = EBADF;
    return -1;
}

long ftell(std::FILE *)
{
    errno = EBADF;
    return -1;
}

// path canonicalization: DuckDB uses realpath to normalize on-disk file
// paths. miniOSv is a single-image unikernel with no user-visible filesystem
// mount, so this cannot succeed; return NULL and let the caller propagate
// the error.
char *realpath(const char *, char *)
{
    errno = ENOENT;
    return nullptr;
}

}
