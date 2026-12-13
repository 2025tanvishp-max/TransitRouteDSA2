# Transit Route with Transfer Penalties — DSA 2

C++17 implementation comparing:
1. **Primary:** Dijkstra on a state-expanded graph `(station, current line)`.
2. **Baseline:** ordinary station-only Dijkstra, which minimizes travel cost without accounting for transfers during optimization.

The baseline's chosen route is evaluated afterward using transfer penalties, making its reported total cost comparable to the primary solution.

## Requirements

- C++17 compiler (`g++` recommended)
- Python 3 for tests and benchmark scripts
- Matplotlib only if generating the benchmark graph

## Build

```bash
g++ -std=c++17 -O2 -Wall -Wextra main.cpp -o transit
g++ -std=c++17 -O2 -Wall -Wextra baseline.cpp -o baseline
```

## Run

```bash
./transit < tests/basic.txt
./transit --stats < tests/basic.txt
./baseline < tests/basic.txt
```

On Windows with MinGW, use `transit.exe` / `baseline.exe` and run them from PowerShell.

## Input format

```text
N M T
U1 V1 W1 LINE1
...
UM VM WM LINEM
SOURCE DESTINATION
```

- `N`: station count, station IDs are `0` through `N-1`
- `M`: number of undirected connections
- `T`: non-negative fixed transfer penalty
- `U V`: endpoint station IDs
- `W`: non-negative travel cost
- `LINE`: one-token line name (e.g. `Blue`)
- Final line: source and destination station IDs

Each connection is bidirectional. A transfer is charged when two consecutive edges use different lines. The first boarding is free. If source equals destination, the answer is zero.

## Run tests

```bash
python3 tests/test_runner.py
```

The test runner compiles both programs, checks fixed examples, and compares the primary algorithm against an independent Python state-expanded Dijkstra oracle on 150 deterministic random graphs (seed `20261208`).

## Run benchmarks

```bash
python3 benchmarks/run_benchmarks.py
```

This compiles optimized builds, generates deterministic connected graphs, performs seven timed repetitions per algorithm and input size, and writes actual measurements to `benchmarks/results.csv`.

Generate the labelled runtime graph:

```bash
python3 -m pip install matplotlib
python3 benchmarks/plot_results.py
```

Benchmark numbers are intentionally not included in advance: they must be measured on the submission machine. Record CPU, OS, compiler version, and Python version in the final report.

## Complexity

Let `N` be stations, `M` undirected connections, and `K` distinct transit lines.

- Baseline: `O((N + M) log N)` time and `O(N + M)` graph/distance storage.
- Expanded: at most `N(K+1)` allocated distance states and `2M` directed adjacency entries. A practical heap-based bound is `O((NK + M) log(NK))` for this implementation's generated reachable states, with `O(NK + M)` storage.

The implementation allocates a dense `N x (K+1)` distance/parent table, although not all states need be reachable.

## Assumptions and limitations

- All connections are undirected.
- Travel costs and transfer penalty are fixed and non-negative.
- Transfer penalty is the same for every line change.
- No timetables, waiting times, service frequency, accessibility, or line-specific transfer rules.
- Line names contain no spaces.
- A station-line state is sufficient because the next transfer cost depends only on the previously used line.
- Very large sums are guarded against overflow; values beyond the supported internal distance range are treated as non-relaxable.

## Important comparison note

The station-only baseline is not a fully correct solution to the transfer-penalty objective. It is a meaningful simple baseline that optimizes travel cost only. Its returned route is then rescored with transfer penalties. The primary state-expanded algorithm is the correct optimizer for the stated model.

## Project files

- `main.cpp`: primary implementation
- `baseline.cpp`: station-only baseline
- `common.hpp`: shared input, graph, algorithms and output utilities
- `tests/`: fixed datasets and independent-oracle test runner
- `benchmarks/`: reproducible workload generation, CSV measurement and plotting
