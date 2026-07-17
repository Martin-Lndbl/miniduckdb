# miniduckdb benchmarks

Ad-hoc TPC-H harness for measuring miniduckdb inside miniOSv under QEMU.

## `tpch.py`

Drives a booted guest through the miniduckdb REPL, sends `.timer on`,
`CALL dbgen(sf=…)`, and then `PRAGMA tpch(1..22)` for _N_ iterations,
scraping the `Run Time: …` line the REPL prints after each query. Writes a
CSV of `(label, iteration, query, time_ms)` rows.

### Usage

Assumes an x86OSv checkout with this fork cloned into `app/` and the
kernel image already built (`nix develop .#cli --command make -j`).

```sh
nix develop <x86OSv>#cli --command \
    python3 miniosv/bench/tpch.py <label> <output.csv> <x86OSv_checkout> \
        [--sf 10] [--iters 5] [--mem 32G] [--cpus 8]
```

The `<x86OSv_checkout>` is passed straight to that repo's
`scripts/run.py`, so multiple checkouts (e.g. `git worktree add` on
different branches) can be compared without touching each other's
build/loader.img lock.

### How the harness talks to the guest

`run.py` uses `-serial mon:stdio`, so bytes on stdin land in the guest's
COM1 port. The REPL (see `miniosv/main.cc`) polls that port directly.
The harness reads the guest's serial-out via a pipe, waits for the `> `
prompt as the ready signal after each statement, and doesn't send the
next one until it sees the prompt.

Times are captured to millisecond precision (auto-scaled to `ns`/`us`/
`ms`/`s` on the guest side, converted back to ms in the CSV).

## `plot.py`

Grouped-bar comparison of two CSVs, with a delta-% panel below. Defaults
to the two `results/tpch-sf10-fp-*.csv` files and writes
`results/tpch-sf10-fp-comparison.png`.

```sh
nix-shell -p 'python3.withPackages(ps: with ps; [pandas matplotlib])' \
  --run 'python3 miniosv/bench/plot.py'
```

Override paths with `--fp-on / --fp-off / --out`.

## `results/`

Reference numbers from one specific comparison — not the definitive port
benchmark, just a snapshot.

- **`tpch-sf10-fp-on.csv`** — miniOSv's `feature/duckdb-app` branch
  (kernel Makefile keeps `-fno-omit-frame-pointer`).
- **`tpch-sf10-fp-off.csv`** — miniOSv's `feature/eh-frame-backtrace`
  branch (that flag removed; backtraces walk `.eh_frame` instead of the
  RBP chain).
- **`tpch-sf10-fp-comparison.png`** — grouped-bars visualisation of the
  two CSVs, produced by `plot.py`. Kept in-tree so it's visible on the
  GitHub PR that added the harness.

Both runs: SF=10, 5 iterations per query, 32 G guest memory, 8 vcpus,
KVM. Identical miniduckdb source (this branch's parent commit).

Aggregate: FP-on total ~32.2 s per 22-query pass, FP-off ~31.6 s
(~−1.8%). Concentration is on scan/hash-heavy queries (Q6 −8.6%,
Q11 −7.1%, Q10 −5.2%, Q22 −5.2%); near-zero-effect queries (Q1, Q19)
are memcpy/aggregation-dominated where the freed RBP register buys
little. Full delta table in the discussion of the PR that added this
directory.

Do not treat individual per-query deltas as significant — 5 iterations
is thin; the aggregate is trustworthy because noise cancels across
22×5 samples.

### Reproducing

```sh
# Branch A (FP on)
python3 miniosv/bench/tpch.py fp_on /tmp/fp-on.csv <x86OSv-A> --sf 10

# Branch B (FP off) — use a git worktree so the two checkouts don't
# race on build/release.x64/loader.img
git -C <x86OSv> worktree add /tmp/x86OSv-B feature/eh-frame-backtrace
ln -s <miniduckdb-clone> /tmp/x86OSv-B/app     # (or `cp -a`)
nix develop <x86OSv>#cli --command make -C /tmp/x86OSv-B -j
python3 miniosv/bench/tpch.py fp_off /tmp/fp-off.csv /tmp/x86OSv-B --sf 10
```
