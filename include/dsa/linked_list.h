#pragma once
// Linked List — singly-linked list with head/tail.
// Used by the library as the append-only transaction log: every issue,
// return, fine and reservation is appended in order and can be replayed.
// push_back/push_front: O(1); iteration: O(n).

#include <cstddef>
#include <functional>
#include <utility>
#include <vector>

template <typename T>
class LinkedList {
public:
    LinkedList() = default;
    ~LinkedList() { clear(); }
    LinkedList(const LinkedList&) = delete;
    LinkedList& operator=(const LinkedList&) = delete;

    void push_back(const T& value) { append(new Node(value)); }
    void push_back(T&& value) { append(new Node(std::move(value))); }
    void push_front(const T& value) {
        Node* n = new Node(value);
        n->next = head_;
        head_ = n;
        if (!tail_) tail_ = n;
        ++size_;
    }

    size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }

    // Iterate in insertion order. O(n)
    void forEach(const std::function<void(const T&)>& fn) const {
        for (Node* n = head_; n; n = n->next) fn(n->value);
    }

    // Snapshot in insertion order. O(n)
    std::vector<T> toVector() const {
        std::vector<T> out;
        out.reserve(size_);
        for (Node* n = head_; n; n = n->next) out.push_back(n->value);
        return out;
    }

    // Last `count` elements, oldest-first. O(n)
    std::vector<T> last(size_t count) const {
        std::vector<T> all = toVector();
        if (count >= all.size()) return all;
        return std::vector<T>(all.end() - static_cast<long>(count), all.end());
    }

    void clear() {
        while (head_) {
            Node* n = head_;
            head_ = head_->next;
            delete n;
        }
        tail_ = nullptr;
        size_ = 0;
    }

private:
    struct Node {
        T value;
        Node* next = nullptr;
        explicit Node(const T& v) : value(v) {}
        explicit Node(T&& v) : value(std::move(v)) {}
    };

    Node* head_ = nullptr;
    Node* tail_ = nullptr;
    size_t size_ = 0;

    void append(Node* n) {
        if (tail_) tail_->next = n;
        else head_ = n;
        tail_ = n;
        ++size_;
    }
};
