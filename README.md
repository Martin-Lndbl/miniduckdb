# miniduckdb

A hard fork of [DuckDB](https://github.com/duckdb/duckdb) `v1.5.4`, ported to
[miniOSv](https://github.com/seb711/miniosv) — a slim research unikernel
targeting x86-64 and aarch64, derived from OSv.

## Why a hard fork?

DuckDB assumes a reasonably complete POSIX + C++ environment. miniOSv is
deliberately minimal: llvm-libc, a stripped-down libc++ (no wide characters,
no full locale), a single application statically linked into the kernel image,
no dynamic loader, and only the parts of the POSIX surface that the kernel
actually needs to boot itself.

Bridging the two requires patches. This fork does all of them on the DuckDB
side. **The miniOSv kernel is not modified.** When DuckDB reaches for something
miniOSv does not provide, the fix lives here — either as a shim under
`miniosv/stubs/` or as an in-place patch to `src/`.

Upstream DuckDB is not a goal. This tree will diverge and there is no plan to
submit anything back.

## Build

miniduckdb is not built standalone. It is the single application linked into
the miniOSv kernel image. From an
[miniOSv](https://github.com/seb711/miniosv) checkout:

```sh
git clone -b feature/miniosv-port \
    https://github.com/Martin-Lndbl/miniduckdb.git app
nix develop .#cli --command make -j
```

The kernel image lands in `build/release.x64/loader.img`. Boot it locally in
QEMU with `scripts/run.py`, or deploy to AWS EC2 with
`scripts/aws-deploy.py --attach`.

## Status

Bootstrapping — the port does not yet run queries. See:

- [miniosv/docs/PLAN.md](miniosv/docs/PLAN.md) — the roadmap and porting
  principles.
- [miniosv/docs/STATUS.md](miniosv/docs/STATUS.md) — what compiles, what runs,
  what is stubbed, what is blocked.

## Layout

- `src/`, `scripts/`, `third_party/`, `extension/`, ... — DuckDB upstream tree,
  patched in place as needed.
- `miniosv/` — all miniOSv-specific additions kept in one subtree:
  integration code, POSIX shims, and docs.
- `Makefile` — replaces upstream's CMake wrapper. This is the entry point
  miniOSv sees when its top-level Makefile does `include app/Makefile`.
- `README.upstream.md` — the original DuckDB README, preserved for reference.
- `LICENSE`, `CITATION.cff`, `CODE_OF_CONDUCT.md`, ... — unchanged from
  upstream.

## License

DuckDB is MIT-licensed (see [LICENSE](LICENSE)); this fork inherits that
license.
