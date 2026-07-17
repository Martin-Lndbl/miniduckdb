#!/usr/bin/env python3
"""
Plot the FP-on vs FP-off TPC-H comparison as grouped bars.

Reads (defaults, resolved relative to this script):
  results/tpch-sf10-fp-on.csv
  results/tpch-sf10-fp-off.csv

Writes:
  results/tpch-sf10-fp-comparison.png

Depends on pandas and matplotlib. If your default python doesn't have
them, run under nix-shell:

    nix-shell -p 'python3.withPackages(ps: with ps; [pandas matplotlib])' \\
      --run 'python3 miniosv/bench/plot.py'

CLI overrides:
    --fp-on / --fp-off / --out    # alternative CSV / output paths
    --title / --xlabel / --dpi
"""

import argparse
import pathlib

import matplotlib
matplotlib.use("Agg")               # headless (no $DISPLAY needed)
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd


def load(path: pathlib.Path) -> pd.DataFrame:
    """Return per-query {mean, std} in ms across iterations."""
    df = pd.read_csv(path)
    df["time_ms"] = pd.to_numeric(df["time_ms"], errors="coerce")
    return (df.dropna(subset=["time_ms"])
              .groupby("query")["time_ms"]
              .agg(["mean", "std", "count"]))


def main():
    here = pathlib.Path(__file__).resolve().parent
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[1])
    ap.add_argument("--fp-on",  type=pathlib.Path,
                    default=here / "results" / "tpch-sf10-fp-on.csv")
    ap.add_argument("--fp-off", type=pathlib.Path,
                    default=here / "results" / "tpch-sf10-fp-off.csv")
    ap.add_argument("--out",    type=pathlib.Path,
                    default=here / "results" / "tpch-sf10-fp-comparison.png")
    ap.add_argument("--title",
                    default="TPC-H SF=10, 5 iterations — miniOSv FP-on vs FP-off")
    ap.add_argument("--dpi", type=int, default=120)
    args = ap.parse_args()

    a = load(args.fp_on)
    b = load(args.fp_off)
    queries = sorted(set(a.index) & set(b.index))
    if not queries:
        raise SystemExit("no queries common to both CSVs")

    x = np.arange(len(queries))
    w = 0.40

    fig, (ax_time, ax_delta) = plt.subplots(
        2, 1, figsize=(13, 7.5),
        gridspec_kw={"height_ratios": [3, 1], "hspace": 0.12},
        sharex=True)

    # Panel 1: grouped bars of per-query means, with stddev error bars.
    ax_time.bar(x - w / 2, a.loc[queries, "mean"], w,
                yerr=a.loc[queries, "std"], capsize=3,
                label="FP on  (feature/duckdb-app)",  color="#c94a4a")
    ax_time.bar(x + w / 2, b.loc[queries, "mean"], w,
                yerr=b.loc[queries, "std"], capsize=3,
                label="FP off (feature/eh-frame-backtrace)", color="#4a86c9")
    ax_time.set_ylabel("avg execution time (ms)")
    ax_time.set_title(args.title)
    ax_time.legend(loc="upper left")
    ax_time.grid(axis="y", alpha=0.3)

    # Panel 2: percentage delta. Improvement (< 0) = blue, regression = red.
    delta_pct = (100
                 * (b.loc[queries, "mean"] - a.loc[queries, "mean"])
                 / a.loc[queries, "mean"])
    colors = ["#4a86c9" if d < 0 else "#c94a4a" for d in delta_pct]
    ax_delta.bar(x, delta_pct, color=colors)
    ax_delta.axhline(0, color="black", linewidth=0.6)
    ax_delta.set_ylabel("Δ %  (FP-off vs FP-on)")
    ax_delta.set_xlabel("TPC-H query")
    ax_delta.set_xticks(x)
    ax_delta.set_xticklabels([f"Q{q}" for q in queries])
    ax_delta.grid(axis="y", alpha=0.3)

    args.out.parent.mkdir(parents=True, exist_ok=True)
    plt.savefig(args.out, dpi=args.dpi, bbox_inches="tight")
    total_a = a.loc[queries, "mean"].sum()
    total_b = b.loc[queries, "mean"].sum()
    print(f"wrote {args.out}")
    print(f"  Σ FP-on:  {total_a:8.1f} ms/pass")
    print(f"  Σ FP-off: {total_b:8.1f} ms/pass  "
          f"({100*(total_b-total_a)/total_a:+.2f}%)")


if __name__ == "__main__":
    main()
