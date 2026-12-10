#pragma once
// Trie (prefix tree) — character-by-character prefix search.
// Used by the library for title/author prefix search: type the first few
// letters and get every matching book. insert/search: O(L) where L is the
// length of the key; collecting all matches under a prefix is O(P + M)
// where P is the prefix length and M the number of matches.

#include <algorithm>
#include <cctype>
#include <map>
#include <memory>
#include <string>
#include <vector>

class Trie {
public:
    // Insert a key (title or author) pointing at a book ISBN.
    void insert(const std::string& key, const std::string& isbn) {
        Node* n = root_.get();
        for (char c : normalize(key)) {
            auto& child = n->children[c];
            if (!child) child = std::make_unique<Node>();
            n = child.get();
        }
        n->terminal = true;
        if (std::find(n->isbns.begin(), n->isbns.end(), isbn) == n->isbns.end())
            n->isbns.push_back(isbn);
    }

    // All ISBNs whose key starts with `prefix` (case-insensitive). O(P + M)
    std::vector<std::string> searchPrefix(const std::string& prefix) const {
        const Node* n = walk(normalize(prefix));
        std::vector<std::string> out;
        if (n) collect(n, out);
        return out;
    }

    bool searchExact(const std::string& key) const {
        const Node* n = walk(normalize(key));
        return n && n->terminal;
    }

    // Remove one ISBN from a key; prunes empty branches. O(L)
    void erase(const std::string& key, const std::string& isbn) {
        erase(root_.get(), normalize(key), 0, isbn);
    }

    bool empty() const { return root_->children.empty(); }

    void clear() { root_ = std::make_unique<Node>(); }

    static std::string normalize(const std::string& s) {
        std::string out;
        out.reserve(s.size());
        for (unsigned char c : s) out.push_back(static_cast<char>(std::tolower(c)));
        return out;
    }

private:
    struct Node {
        std::map<char, std::unique_ptr<Node>> children;
        bool terminal = false;
        std::vector<std::string> isbns;
    };

    std::unique_ptr<Node> root_ = std::make_unique<Node>();

    const Node* walk(const std::string& key) const {
        const Node* n = root_.get();
        for (char c : key) {
            auto it = n->children.find(c);
            if (it == n->children.end()) return nullptr;
            n = it->second.get();
        }
        return n;
    }

    static void collect(const Node* n, std::vector<std::string>& out) {
        out.insert(out.end(), n->isbns.begin(), n->isbns.end());
        for (const auto& kv : n->children) collect(kv.second.get(), out);
    }

    // Returns true when the node can be deleted (no children, not terminal).
    static bool erase(Node* n, const std::string& key, size_t depth,
                      const std::string& isbn) {
        if (!n) return false;
        if (depth == key.size()) {
            auto& v = n->isbns;
            v.erase(std::remove(v.begin(), v.end(), isbn), v.end());
            if (v.empty()) n->terminal = false;
            return n->children.empty() && !n->terminal;
        }
        auto it = n->children.find(key[depth]);
        if (it == n->children.end()) return false;
        bool drop = erase(it->second.get(), key, depth + 1, isbn);
        if (drop) n->children.erase(it);
        return n->children.empty() && !n->terminal && n != nullptr;
    }
};
