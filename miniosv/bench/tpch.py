#!/usr/bin/env python3
"""
TPC-H benchmark harness for miniduckdb inside miniOSv (QEMU).

Spawns an x86OSv checkout's `scripts/run.py` (which does the firmware
setup and starts QEMU with `-serial mon:stdio`) via `subprocess.Popen`
with piped stdin/stdout, so we can drive the guest deterministically.
Sends `.timer on`, `CALL dbgen(sf=…)`, then `PRAGMA tpch(1..22)` for the
requested number of iterations, waiting for the `> ` prompt to reappear
between statements and scraping the `Run Time: …` line the REPL prints
after each query.

Usage:
    python3 tpch.py <label> <output_csv> <x86OSv_checkout> \\
                    [--sf N] [--iters N] [--mem 32G] [--cpus 8]

Writes rows to <output_csv>:
    label,iteration,query,time_ms

The kernel must already be built in <x86OSv_checkout> — the harness does
not run make. See miniosv/bench/README.md for the recommended
two-checkout (git worktree) recipe when comparing branches.
"""

import argparse
import csv
import os
import re
import select
import subprocess
import sys
import time


PROMPT_RE = re.compile(rb'\r?\n?> $')
RUNTIME_RE = re.compile(
    rb'Run Time:\s+([\d.]+)\s+(ns|us|ms|s)\b')


def to_ms(val, unit):
    if unit == b'ns':
        return val / 1_000_000
    if unit == b'us':
        return val / 1_000
    if unit == b'ms':
        return val
    if unit == b's':
        return val * 1000
    raise ValueError(f'unknown unit {unit!r}')


def read_until(proc, needle, timeout, echo=True):
    """Read from proc.stdout until `needle` (regex or bytes) is seen.

    Returns the accumulated buffer including the match.
    """
    if isinstance(needle, bytes):
        pattern = re.compile(re.escape(needle))
    else:
        pattern = needle
    buf = bytearray()
    deadline = time.time() + timeout
    fd = proc.stdout.fileno()
    while time.time() < deadline:
        r, _, _ = select.select([fd], [], [], 0.5)
        if r:
            chunk = os.read(fd, 65536)
            if not chunk:
                # EOF
                time.sleep(0.05)
                continue
            buf.extend(chunk)
            if echo:
                sys.stdout.buffer.write(chunk)
                sys.stdout.buffer.flush()
            if pattern.search(buf):
                return bytes(buf)
        # else timed slice; check deadline
    raise TimeoutError(
        f'timed out waiting for {needle!r}; last 400 bytes: '
        f'{bytes(buf[-400:])!r}')


def send(proc, s):
    proc.stdin.write(s.encode())
    proc.stdin.flush()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('label')
    ap.add_argument('output_csv')
    ap.add_argument('checkout_dir')
    ap.add_argument('--sf', type=float, default=10.0)
    ap.add_argument('--iters', type=int, default=5)
    ap.add_argument('--mem', default='32G')
    ap.add_argument('--cpus', default='8')
    args = ap.parse_args()

    # Drive run.py directly with piped stdio. It uses `-serial mon:stdio`,
    # so keyboard chars are multiplexed to both the QEMU monitor and the
    # guest — the guest sees everything we send. stty setup silently no-ops
    # when stdin isn't a tty.
    cmd = [os.path.join(args.checkout_dir, 'scripts/run.py'),
           '-c', args.cpus, '-m', args.mem, '--nogdb']

    print(f'[{args.label}] spawning: {" ".join(cmd)}', file=sys.stderr)

    env = os.environ.copy()
    proc = subprocess.Popen(
        cmd,
        stdin=subprocess.PIPE, stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        cwd=args.checkout_dir,
        env=env,
        bufsize=0)

    try:
        # Wait for REPL banner + first prompt.
        read_until(proc, b'miniduckdb REPL', timeout=180)
        read_until(proc, PROMPT_RE, timeout=30)

        # Enable timing.
        send(proc, '.timer on\n')
        read_until(proc, PROMPT_RE, timeout=10)

        # Generate.
        print(f'\n[{args.label}] CALL dbgen(sf={args.sf}) ...', file=sys.stderr)
        send(proc, f'CALL dbgen(sf={args.sf});\n')
        gen_out = read_until(proc, PROMPT_RE, timeout=1800)
        m = RUNTIME_RE.search(gen_out)
        if m:
            gen_ms = to_ms(float(m.group(1)), m.group(2))
            print(f'[{args.label}] dbgen done in {gen_ms:.1f} ms',
                  file=sys.stderr)

        # Iterations.
        rows = []
        for iteration in range(1, args.iters + 1):
            for q in range(1, 23):
                send(proc, f'PRAGMA tpch({q});\n')
                out = read_until(proc, PROMPT_RE, timeout=600)
                m = RUNTIME_RE.search(out)
                if m:
                    val_ms = to_ms(float(m.group(1)), m.group(2))
                    rows.append((args.label, iteration, q, val_ms))
                    print(f'[{args.label}] iter {iteration} Q{q}: '
                          f'{val_ms:.3f} ms', file=sys.stderr)
                else:
                    rows.append((args.label, iteration, q, ''))
                    print(f'[{args.label}] iter {iteration} Q{q}: MISSING',
                          file=sys.stderr)

        # Exit REPL.
        send(proc, '\x04')
        try:
            proc.wait(timeout=10)
        except subprocess.TimeoutExpired:
            proc.terminate()

        # Write CSV.
        new = not os.path.exists(args.output_csv)
        with open(args.output_csv, 'a', newline='') as f:
            w = csv.writer(f)
            if new:
                w.writerow(['label', 'iteration', 'query', 'time_ms'])
            w.writerows(rows)
        print(f'[{args.label}] wrote {len(rows)} rows to {args.output_csv}',
              file=sys.stderr)
    finally:
        if proc.poll() is None:
            proc.terminate()
            try:
                proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                proc.kill()


if __name__ == '__main__':
    main()
