#pragma once
// AVL Tree — self-balancing binary search tree.
// Used by the library to index books by title for O(log n) retrieval.
// All operations: insert/find/erase O(log n) average and worst case.

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

template <typename K, typename V>
class AVLTree {
public:
    struct Node {
        K key;
        V value;
        Node* left = nullptr;
        Node* right = nullptr;
        int height = 1;
        Node(const K& k, const V& v) : key(k), value(v) {}
    };

    AVLTree() = default;
    ~AVLTree() { clear(root_); }
    AVLTree(const AVLTree&) = delete;
    AVLTree& operator=(const AVLTree&) = delete;

    // Insert or replace. O(log n)
    void insert(const K& key, const V& value) { root_ = insert(root_, key, value); }

    // Find value by key. O(log n). Returns false when absent.
    bool find(const K& key, V& out) const {
        Node* n = find(root_, key);
        if (!n) return false;
        out = n->value;
        return true;
    }

    bool contains(const K& key) const { return find(root_, key) != nullptr; }

    // Erase key if present. O(log n)
    void erase(const K& key) { root_ = erase(root_, key); }

    // All entries in sorted key order. O(n)
    std::vector<std::pair<K, V>> inorder() const {
        std::vector<std::pair<K, V>> out;
        inorder(root_, out);
        return out;
    }

    // Entries whose key contains `sub` (case-sensitive substring scan over
    // the inorder traversal). O(n) — used for "title contains" search.
    std::vector<std::pair<K, V>> findContaining(const std::string& sub) const {
        std::vector<std::pair<K, V>> out;
        for (const auto& kv : inorder()) {
            if (kv.first.find(sub) != std::string::npos) out.push_back(kv);
        }
        return out;
    }

    size_t size() const { return size_; }
    int height() const { return height(root_); }
    bool empty() const { return size_ == 0; }

    void clear() {
        clear(root_);
        root_ = nullptr;
        size_ = 0;
    }

private:
    Node* root_ = nullptr;
    size_t size_ = 0;

    static int height(Node* n) { return n ? n->height : 0; }
    static int balanceFactor(Node* n) { return n ? height(n->left) - height(n->right) : 0; }
    static void updateHeight(Node* n) {
        if (n) n->height = 1 + std::max(height(n->left), height(n->right));
    }

    static Node* rotateRight(Node* y) {
        Node* x = y->left;
        Node* t = x->right;
        x->right = y;
        y->left = t;
        updateHeight(y);
        updateHeight(x);
        return x;
    }

    static Node* rotateLeft(Node* x) {
        Node* y = x->right;
        Node* t = y->left;
        y->left = x;
        x->right = t;
        updateHeight(x);
        updateHeight(y);
        return y;
    }

    static Node* rebalance(Node* n) {
        updateHeight(n);
        int bf = balanceFactor(n);
        if (bf > 1) {
            if (balanceFactor(n->left) < 0) n->left = rotateLeft(n->left);
            return rotateRight(n);
        }
        if (bf < -1) {
            if (balanceFactor(n->right) > 0) n->right = rotateRight(n->right);
            return rotateLeft(n);
        }
        return n;
    }

    Node* insert(Node* n, const K& key, const V& value) {
        if (!n) {
            ++size_;
            return new Node(key, value);
        }
        if (key < n->key) n->left = insert(n->left, key, value);
        else if (key > n->key) n->right = insert(n->right, key, value);
        else n->value = value;  // replace
        return rebalance(n);
    }

    static Node* find(Node* n, const K& key) {
        while (n) {
            if (key < n->key) n = n->left;
            else if (key > n->key) n = n->right;
            else return n;
        }
        return nullptr;
    }

    Node* erase(Node* n, const K& key) {
        if (!n) return nullptr;
        if (key < n->key) n->left = erase(n->left, key);
        else if (key > n->key) n->right = erase(n->right, key);
        else {
            --size_;
            if (!n->left || !n->right) {
                Node* child = n->left ? n->left : n->right;
                delete n;
                return child;
            }
            Node* succ = n->right;
            while (succ->left) succ = succ->left;
            n->key = succ->key;
            n->value = succ->value;
            n->right = erase(n->right, succ->key);
            ++size_;  // successor removal decremented; this node survives
        }
        return rebalance(n);
    }

    static void inorder(Node* n, std::vector<std::pair<K, V>>& out) {
        if (!n) return;
        inorder(n->left, out);
        out.emplace_back(n->key, n->value);
        inorder(n->right, out);
    }

    static void clear(Node* n) {
        if (!n) return;
        clear(n->left);
        clear(n->right);
        delete n;
    }
};
