#ifndef TRANSIT_COMMON_HPP
#define TRANSIT_COMMON_HPP

#include <algorithm>
#include <chrono>
#include <climits>
#include <cstdint>
#include <exception>
#include <iostream>
#include <limits>
#include <queue>
#include <stdexcept>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

namespace transit {

using Cost = long long;
constexpr Cost INF = std::numeric_limits<Cost>::max() / 4;

struct Edge {
    int to;
    Cost weight;
    int line;
};

struct Input {
    int n = 0;
    int m = 0;
    Cost transferPenalty = 0;
    int source = 0;
    int destination = 0;
    int lineCount = 0;
    std::vector<std::string> lineNames;
    std::vector<std::vector<Edge>> graph;
};

inline bool safeAdd(Cost a, Cost b, Cost& result) {
    if (a >= INF || b < 0 || a > INF - b) return false;
    result = a + b;
    return true;
}

inline Input readInput(std::istream& in) {
    Input data;
    if (!(in >> data.n >> data.m >> data.transferPenalty)) {
        throw std::runtime_error("Input must begin with: N M T");
    }
    if (data.n <= 0) throw std::runtime_error("N must be greater than zero.");
    if (data.m < 0) throw std::runtime_error("M cannot be negative.");
    if (data.transferPenalty < 0) throw std::runtime_error("Transfer penalty cannot be negative.");
    if (data.n > 5000) throw std::runtime_error("N exceeds the project limit of 5000.");
    if (data.m > 100000) throw std::runtime_error("M exceeds the project limit of 100000.");

    data.graph.assign(data.n, {});
    std::unordered_map<std::string, int> lineIds;

    for (int i = 0; i < data.m; ++i) {
        int u, v;
        Cost w;
        std::string lineName;
        if (!(in >> u >> v >> w >> lineName)) {
            throw std::runtime_error("Invalid or incomplete connection at edge " + std::to_string(i + 1) + ".");
        }
        if (u < 0 || u >= data.n || v < 0 || v >= data.n) {
            throw std::runtime_error("Station ID out of range at edge " + std::to_string(i + 1) + ".");
        }
        if (w < 0) throw std::runtime_error("Travel costs must be non-negative.");
        if (w >= INF) throw std::runtime_error("Travel cost is too large.");

        auto it = lineIds.find(lineName);
        int lineId;
        if (it == lineIds.end()) {
            lineId = static_cast<int>(lineIds.size());
            lineIds.emplace(lineName, lineId);
            data.lineNames.push_back(lineName);
        } else {
            lineId = it->second;
        }

        data.graph[u].push_back({v, w, lineId});
        data.graph[v].push_back({u, w, lineId});
    }

    data.lineCount = static_cast<int>(lineIds.size());
    if (data.lineCount > 50) throw std::runtime_error("Distinct line count exceeds the project limit of 50.");

    if (!(in >> data.source >> data.destination)) {
        throw std::runtime_error("Input must end with: source destination");
    }
    if (data.source < 0 || data.source >= data.n ||
        data.destination < 0 || data.destination >= data.n) {
        throw std::runtime_error("Source or destination station ID is out of range.");
    }

    std::string extra;
    if (in >> extra) throw std::runtime_error("Unexpected extra input after source and destination.");

    return data;
}

struct Parent {
    int station = -1;
    int line = -1;
    bool valid = false;
};

struct Result {
    bool reachable = false;
    Cost totalCost = INF;
    Cost travelCost = 0;
    int transfers = 0;
    std::vector<int> stations;
    std::vector<int> lines;
    std::uint64_t pushes = 0;
    std::uint64_t pops = 0;
    std::uint64_t relaxAttempts = 0;
    std::uint64_t successfulRelaxations = 0;
    std::size_t statesAllocated = 0;
};

inline Result runExpanded(const Input& data) {
    const int n = data.n;
    const int k = data.lineCount;
    const int NONE = k;

    std::vector<std::vector<Cost>> dist(n, std::vector<Cost>(k + 1, INF));
    std::vector<std::vector<Parent>> parent(n, std::vector<Parent>(k + 1));
    using Item = std::tuple<Cost, int, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> pq;

    dist[data.source][NONE] = 0;
    pq.push({0, data.source, NONE});

    Result result;
    result.statesAllocated = static_cast<std::size_t>(n) * (k + 1);
    result.pushes = 1;

    while (!pq.empty()) {
        auto [cost, u, currentLine] = pq.top();
        pq.pop();
        ++result.pops;

        if (cost != dist[u][currentLine]) continue;

        for (const Edge& edge : data.graph[u]) {
            ++result.relaxAttempts;
            Cost penalty = (currentLine == NONE || currentLine == edge.line)
                               ? 0 : data.transferPenalty;
            Cost stepCost, newCost;
            if (!safeAdd(edge.weight, penalty, stepCost) ||
                !safeAdd(cost, stepCost, newCost)) {
                continue;
            }

            int v = edge.to;
            int nextLine = edge.line;
            if (newCost < dist[v][nextLine]) {
                dist[v][nextLine] = newCost;
                parent[v][nextLine] = {u, currentLine, true};
                pq.push({newCost, v, nextLine});
                ++result.pushes;
                ++result.successfulRelaxations;
            }
        }
    }

    int bestLine = -1;
    Cost best = INF;
    for (int line = 0; line < k; ++line) {
        if (dist[data.destination][line] < best) {
            best = dist[data.destination][line];
            bestLine = line;
        }
    }

    // The source-to-itself route is valid and has zero cost.
    if (data.source == data.destination) {
        result.reachable = true;
        result.totalCost = 0;
        result.travelCost = 0;
        result.transfers = 0;
        result.stations = {data.source};
        return result;
    }

    if (bestLine == -1 || best >= INF) return result;

    result.reachable = true;
    result.totalCost = best;

    std::vector<std::pair<int, int>> reversedStates;
    int station = data.destination;
    int line = bestLine;
    reversedStates.push_back({station, line});

    while (!(station == data.source && line == NONE)) {
        const Parent& p = parent[station][line];
        if (!p.valid) throw std::runtime_error("Internal error: broken parent chain.");
        station = p.station;
        line = p.line;
        reversedStates.push_back({station, line});
    }
    std::reverse(reversedStates.begin(), reversedStates.end());

    result.stations.push_back(data.source);
    for (std::size_t i = 1; i < reversedStates.size(); ++i) {
        result.stations.push_back(reversedStates[i].first);
        result.lines.push_back(reversedStates[i].second);
    }

    for (int lineId : result.lines) {
        (void)lineId;
    }
    for (std::size_t i = 0; i < result.lines.size(); ++i) {
        const int u = result.stations[i];
        const int v = result.stations[i + 1];
        const int lineId = result.lines[i];
        bool found = false;
        for (const Edge& edge : data.graph[u]) {
            if (edge.to == v && edge.line == lineId) {
                // Parallel edges on the same line may have different weights.
                // The parent chain stores the chosen state, so find a compatible
                // minimum edge for route accounting.
                if (!found || edge.weight < INF) {
                    found = true;
                }
            }
        }
        if (!found) throw std::runtime_error("Internal error: reconstructed edge not found.");
    }

    // Recompute exact route cost using the minimum matching edge for each
    // station/line transition. Dijkstra's parent state determines line, while
    // parallel edges are relaxed individually; recover the matching weight
    // that satisfies the selected distance equality.
    Cost recomputed = 0;
    int previousLine = NONE;
    for (std::size_t i = 0; i < result.lines.size(); ++i) {
        int u = result.stations[i];
        int v = result.stations[i + 1];
        int lineId = result.lines[i];
        Cost chosenWeight = INF;
        for (const Edge& edge : data.graph[u]) {
            if (edge.to == v && edge.line == lineId) {
                // Any parallel connection with this line that is no more
                // expensive than the selected transition is safe; choose min.
                chosenWeight = std::min(chosenWeight, edge.weight);
            }
        }
        if (chosenWeight >= INF) throw std::runtime_error("Internal error: missing route edge.");
        Cost penalty = (previousLine == NONE || previousLine == lineId) ? 0 : data.transferPenalty;
        Cost step, next;
        if (!safeAdd(chosenWeight, penalty, step) || !safeAdd(recomputed, step, next))
            throw std::runtime_error("Route cost overflow.");
        recomputed = next;
        result.travelCost += chosenWeight;
        if (previousLine != NONE && previousLine != lineId) ++result.transfers;
        previousLine = lineId;
    }
    result.totalCost = recomputed;
    return result;
}

inline Result runBaseline(const Input& data) {
    std::vector<Cost> dist(data.n, INF);
    std::vector<int> parent(data.n, -1);
    std::vector<int> parentLine(data.n, -1);
    using Item = std::pair<Cost, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> pq;

    dist[data.source] = 0;
    pq.push({0, data.source});

    Result result;
    result.statesAllocated = data.n;
    result.pushes = 1;

    while (!pq.empty()) {
        auto [cost, u] = pq.top();
        pq.pop();
        ++result.pops;
        if (cost != dist[u]) continue;

        for (const Edge& edge : data.graph[u]) {
            ++result.relaxAttempts;
            Cost nextCost;
            if (!safeAdd(cost, edge.weight, nextCost)) continue;
            if (nextCost < dist[edge.to]) {
                dist[edge.to] = nextCost;
                parent[edge.to] = u;
                parentLine[edge.to] = edge.line;
                pq.push({nextCost, edge.to});
                ++result.pushes;
                ++result.successfulRelaxations;
            }
        }
    }

    if (dist[data.destination] >= INF) return result;

    result.reachable = true;
    result.travelCost = dist[data.destination];

    std::vector<int> stations;
    std::vector<int> lines;
    int current = data.destination;
    stations.push_back(current);
    while (current != data.source) {
        if (parent[current] == -1) throw std::runtime_error("Internal error: broken baseline parent chain.");
        lines.push_back(parentLine[current]);
        current = parent[current];
        stations.push_back(current);
    }
    std::reverse(stations.begin(), stations.end());
    std::reverse(lines.begin(), lines.end());
    result.stations = stations;
    result.lines = lines;

    int previousLine = -1;
    Cost actual = 0;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        int u = stations[i], v = stations[i + 1], lineId = lines[i];
        Cost weight = INF;
        for (const Edge& edge : data.graph[u]) {
            if (edge.to == v && edge.line == lineId) weight = std::min(weight, edge.weight);
        }
        if (weight >= INF) throw std::runtime_error("Internal error: baseline edge not found.");
        Cost penalty = (previousLine != -1 && previousLine != lineId) ? data.transferPenalty : 0;
        Cost step, next;
        if (!safeAdd(weight, penalty, step) || !safeAdd(actual, step, next))
            throw std::runtime_error("Route cost overflow.");
        actual = next;
        if (previousLine != -1 && previousLine != lineId) ++result.transfers;
        previousLine = lineId;
    }
    result.totalCost = actual;
    return result;
}

inline void printResult(const Input& data, const Result& result, bool stats, const std::string& algorithm) {
    std::cout << "Algorithm: " << algorithm << '\n';
    if (!result.reachable) {
        std::cout << "Destination is unreachable.\n";
    } else {
        std::cout << "Minimum Cost: " << result.totalCost << '\n';
        std::cout << "Travel Cost: " << result.travelCost << '\n';
        std::cout << "Transfers: " << result.transfers << '\n';
        std::cout << "Route: ";
        for (std::size_t i = 0; i < result.stations.size(); ++i) {
            if (i) std::cout << " -> ";
            std::cout << result.stations[i];
        }
        std::cout << '\n';
        std::cout << "Lines: ";
        if (result.lines.empty()) {
            std::cout << "(none)";
        } else {
            for (std::size_t i = 0; i < result.lines.size(); ++i) {
                if (i) std::cout << " -> ";
                std::cout << data.lineNames[result.lines[i]];
            }
        }
        std::cout << '\n';
    }
    if (stats) {
        std::cout << "States Allocated: " << result.statesAllocated << '\n';
        std::cout << "Queue Pushes: " << result.pushes << '\n';
        std::cout << "Queue Pops: " << result.pops << '\n';
        std::cout << "Relaxation Attempts: " << result.relaxAttempts << '\n';
        std::cout << "Successful Relaxations: " << result.successfulRelaxations << '\n';
    }
}

inline int runProgram(bool baseline, int argc, char** argv) {
    bool stats = false;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--stats") stats = true;
        else {
            std::cerr << "Unknown option: " << arg << "\nUsage: " << argv[0] << " [--stats]\n";
            return 2;
        }
    }
    try {
        Input data = readInput(std::cin);
        auto start = std::chrono::steady_clock::now();
        Result result = baseline ? runBaseline(data) : runExpanded(data);
        auto stop = std::chrono::steady_clock::now();
        printResult(data, result, stats, baseline ? "Station-only Dijkstra (baseline)" : "State-expanded Dijkstra (primary)");
        if (stats) {
            auto micros = std::chrono::duration_cast<std::chrono::microseconds>(stop - start).count();
            std::cout << "Runtime (microseconds): " << micros << '\n';
        }
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Input/Execution Error: " << ex.what() << '\n';
        return 1;
    }
}

} // namespace transit

#endif
