#!/usr/bin/env python3
"""Compile the C++ programs, run fixed cases, and cross-check random small graphs
against an independent Python state-expanded Dijkstra oracle.
"""
import heapq
import random
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CASES = {
    "basic.txt": (9, 0),
    "one_transfer.txt": (9, 1),
    "multiple_transfers.txt": (19, 3),
    "unreachable.txt": (None, None),
    "source_equals_destination.txt": (0, 0),
    "zero_cost.txt": (0, 1),
    "parallel_lines.txt": (7, 0),
}

def compile_program(source, output):
    subprocess.run(
        ["g++", "-std=c++17", "-O2", "-Wall", "-Wextra",
         str(ROOT / source), "-o", str(output)],
        check=True,
    )

def oracle(n, edges, penalty, source, target):
    graph = [[] for _ in range(n)]
    lines = set()
    for u, v, w, line in edges:
        graph[u].append((v, w, line))
        graph[v].append((u, w, line))
        lines.add(line)
    start = (source, None)
    dist = {start: 0}
    pq = [(0, source, -1)]
    while pq:
        cost, u, old_line = heapq.heappop(pq)
        old = None if old_line == -1 else old_line
        if cost != dist.get((u, old), float("inf")):
            continue
        for v, w, line in graph[u]:
            nc = cost + w + (penalty if old is not None and old != line else 0)
            state = (v, line)
            if nc < dist.get(state, float("inf")):
                dist[state] = nc
                heapq.heappush(pq, (nc, v, line))
    if source == target:
        return 0
    vals = [c for (v, _), c in dist.items() if v == target]
    return min(vals) if vals else None

def make_input(n, edges, penalty, s, d):
    rows = [f"{n} {len(edges)} {penalty}"]
    rows += [f"{u} {v} {w} {line}" for u, v, w, line in edges]
    rows.append(f"{s} {d}")
    return "\n".join(rows) + "\n"

def main():
    with tempfile.TemporaryDirectory() as tmp:
        primary = Path(tmp) / "transit"
        baseline = Path(tmp) / "baseline"
        compile_program("main.cpp", primary)
        compile_program("baseline.cpp", baseline)

        for filename, expected in CASES.items():
            data = (ROOT / "tests" / filename).read_text()
            proc = subprocess.run([str(primary)], input=data, text=True,
                                  capture_output=True, check=True)
            if expected[0] is None:
                assert "Destination is unreachable." in proc.stdout, (filename, proc.stdout)
            else:
                assert f"Minimum Cost: {expected[0]}" in proc.stdout, (filename, proc.stdout)
                assert f"Transfers: {expected[1]}" in proc.stdout, (filename, proc.stdout)
            print(f"PASS fixed case: {filename}")

        # The baseline is intentionally not expected to match the primary
        # algorithm in transfer-sensitive cases. Verify it executes on fixtures.
        for filename in CASES:
            subprocess.run([str(baseline)], input=(ROOT / "tests" / filename).read_text(),
                           text=True, capture_output=True, check=True)
        print("PASS baseline execution on all fixed cases")

        rng = random.Random(20261208)
        for case_id in range(150):
            n = rng.randint(2, 8)
            m = rng.randint(1, min(18, n * (n - 1)))
            edges = []
            for _ in range(m):
                u = rng.randrange(n)
                v = rng.randrange(n - 1)
                if v >= u:
                    v += 1
                edges.append((u, v, rng.randint(0, 20), f"L{rng.randrange(1, 4)}"))
            penalty = rng.randint(0, 12)
            s, d = rng.sample(range(n), 2)
            expected = oracle(n, edges, penalty, s, d)
            proc = subprocess.run([str(primary)], input=make_input(n, edges, penalty, s, d),
                                  text=True, capture_output=True, check=True)
            if expected is None:
                assert "Destination is unreachable." in proc.stdout, (case_id, proc.stdout)
            else:
                assert f"Minimum Cost: {expected}" in proc.stdout, (
                    case_id, expected, proc.stdout, make_input(n, edges, penalty, s, d))
        print("PASS 150 randomized oracle comparisons (seed=20261208)")
        print("ALL TESTS PASSED")

if __name__ == "__main__":
    main()
