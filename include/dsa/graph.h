#pragma once
// Graph — weighted undirected adjacency-list graph.
// Used by the library to link related books (same author / same genre /
// "readers also borrowed"). Recommendations are a BFS from a book node.
// addEdge: O(1); neighbors: O(deg); BFS: O(V + E).

#include <algorithm>
#include <queue>
#include <unordered_set>
#include <utility>
#include <vector>

class Graph {
public:
    // Ensure node `id` exists.
    void addNode(int id) { ensure(id); }

    // Undirected weighted edge. O(1)
    void addEdge(int u, int v, double weight = 1.0) {
        ensure(u);
        ensure(v);
        if (u == v) return;
        upsert(u, v, weight);
        upsert(v, u, weight);
    }

    void removeEdge(int u, int v) {
        if (u < (int)adj_.size()) eraseFrom(u, v);
        if (v < (int)adj_.size()) eraseFrom(v, u);
    }

    std::vector<std::pair<int, double>> neighbors(int u) const {
        if (u < 0 || u >= (int)adj_.size()) return {};
        return adj_[u];
    }

    // BFS up to `maxDepth` hops, strongest (highest-weight) neighbours first.
    // Returns node ids in visit order, excluding the start node. O(V + E)
    std::vector<int> bfs(int start, int maxDepth = 2) const {
        std::vector<int> out;
        if (start < 0 || start >= (int)adj_.size()) return out;
        std::vector<int> depth(adj_.size(), -1);
        std::queue<int> q;
        q.push(start);
        depth[start] = 0;
        while (!q.empty()) {
            int u = q.front();
            q.pop();
            if (depth[u] >= maxDepth) continue;
            auto nbrs = adj_[u];
            std::sort(nbrs.begin(), nbrs.end(),
                      [](const auto& a, const auto& b) { return a.second > b.second; });
            for (const auto& [v, w] : nbrs) {
                if (depth[v] == -1) {
                    depth[v] = depth[u] + 1;
                    q.push(v);
                    out.push_back(v);
                }
            }
        }
        return out;
    }

    bool hasEdge(int u, int v) const {
        if (u < 0 || u >= (int)adj_.size()) return false;
        for (const auto& [to, w] : adj_[u])
            if (to == v) return true;
        return false;
    }

    size_t nodeCount() const { return adj_.size(); }

    void clear() { adj_.clear(); }

    size_t edgeCount() const {
        size_t n = 0;
        for (const auto& l : adj_) n += l.size();
        return n / 2;
    }

private:
    std::vector<std::vector<std::pair<int, double>>> adj_;

    void ensure(int id) {
        if (id >= (int)adj_.size()) adj_.resize(id + 1);
    }

    void upsert(int u, int v, double weight) {
        for (auto& [to, w] : adj_[u]) {
            if (to == v) {
                w = std::max(w, weight);
                return;
            }
        }
        adj_[u].emplace_back(v, weight);
    }

    void eraseFrom(int u, int v) {
        auto& l = adj_[u];
        l.erase(std::remove_if(l.begin(), l.end(),
                               [v](const auto& p) { return p.first == v; }),
                l.end());
    }
};
