#!/usr/bin/env python3
"""Create a runtime comparison graph from benchmarks/results.csv.
Requires matplotlib: python3 -m pip install matplotlib
"""
import csv
from pathlib import Path
import matplotlib.pyplot as plt

ROOT = Path(__file__).resolve().parents[1]
csv_path = ROOT / "benchmarks" / "results.csv"
if not csv_path.exists():
    raise SystemExit("Run python3 benchmarks/run_benchmarks.py first.")

rows = list(csv.DictReader(csv_path.open()))
algorithms = sorted({r["algorithm"] for r in rows})
for algorithm in algorithms:
    selected = [r for r in rows if r["algorithm"] == algorithm]
    selected.sort(key=lambda r: int(r["stations"]))
    x = [int(r["stations"]) for r in selected]
    y = [float(r["median_runtime_ms"]) for r in selected]
    plt.plot(x, y, marker="o", label=algorithm.replace("_", " ").title())

plt.xlabel("Number of stations")
plt.ylabel("Median runtime (milliseconds)")
plt.title("Transit Route Algorithms: Runtime Comparison")
plt.grid(True, alpha=0.3)
plt.legend()
plt.tight_layout()
out = ROOT / "benchmarks" / "runtime_comparison.png"
plt.savefig(out, dpi=180)
print(f"Saved graph to: {out}")
