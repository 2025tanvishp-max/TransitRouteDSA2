#!/usr/bin/env python3
"""Generate deterministic workloads and collect repeated wall-clock timings.
Requires g++ and Python 3. The script records measurements from the machine
where it is run; no benchmark values are pre-filled or fabricated.
"""
import csv
import random
import statistics
import subprocess
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SIZES = [(100, 180), (300, 600), (600, 1400), (1000, 2500), (1500, 4000)]
REPEATS = 7
SEED = 20261208

def compile_one(src, out):
    subprocess.run(["g++", "-std=c++17", "-O2", "-DNDEBUG",
                    str(ROOT / src), "-o", str(out)], check=True)

def dataset(n, m, seed):
    rng = random.Random(seed)
    lines = ["Blue", "Red", "Green", "Yellow", "Purple"]
    edges = []
    # A connected backbone guarantees a route; extra edges add branching.
    for u in range(n - 1):
        edges.append((u, u + 1, rng.randint(1, 30), rng.choice(lines)))
    while len(edges) < m:
        u = rng.randrange(n)
        v = rng.randrange(n - 1)
        if v >= u:
            v += 1
        edges.append((u, v, rng.randint(1, 30), rng.choice(lines)))
    penalty = 8
    rows = [f"{n} {len(edges)} {penalty}"]
    rows.extend(f"{u} {v} {w} {line}" for u, v, w, line in edges)
    rows.append(f"0 {n - 1}")
    return "\n".join(rows) + "\n"

def main():
    output = ROOT / "benchmarks" / "results.csv"
    with tempfile.TemporaryDirectory() as tmp:
        primary = Path(tmp) / "primary"
        baseline = Path(tmp) / "baseline"
        compile_one("main.cpp", primary)
        compile_one("baseline.cpp", baseline)
        rows = []
        for n, m in SIZES:
            data = dataset(n, m, SEED + n)
            for name, binary in [("station_only_baseline", baseline),
                                 ("state_expanded_primary", primary)]:
                timings = []
                last = None
                for _ in range(REPEATS):
                    start = time.perf_counter()
                    last = subprocess.run([str(binary), "--stats"], input=data,
                                          text=True, capture_output=True, check=True)
                    timings.append((time.perf_counter() - start) * 1000)
                def metric(label):
                    for line in last.stdout.splitlines():
                        if line.startswith(label + ":"):
                            return line.split(":", 1)[1].strip()
                    return ""
                rows.append({
                    "algorithm": name, "stations": n, "connections": m,
                    "repeats": REPEATS,
                    "median_runtime_ms": round(statistics.median(timings), 4),
                    "min_runtime_ms": round(min(timings), 4),
                    "max_runtime_ms": round(max(timings), 4),
                    "states_allocated": metric("States Allocated"),
                    "queue_pushes": metric("Queue Pushes"),
                    "queue_pops": metric("Queue Pops"),
                    "relaxation_attempts": metric("Relaxation Attempts"),
                    "successful_relaxations": metric("Successful Relaxations"),
                    "correctness_output": "reachable" if "Minimum Cost:" in last.stdout else "unreachable",
                })
                print(f"{name}: N={n}, M={m}, median={rows[-1]['median_runtime_ms']} ms")
    with output.open("w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=list(rows[0].keys()))
        writer.writeheader()
        writer.writerows(rows)
    print(f"\nSaved measured results to: {output}")

if __name__ == "__main__":
    main()
