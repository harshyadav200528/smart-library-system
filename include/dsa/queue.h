#pragma once
// Queue — FIFO, singly-linked list with head/tail pointers.
// Used by the library for per-book reservation waitlists: the first member
// to reserve a checked-out book is the first offered it on return.
// push/pop/front: O(1); size: O(1).

#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

template <typename T>
class Queue {
public:
    Queue() = default;
    ~Queue() { clear(); }
    Queue(const Queue&) = delete;
    Queue& operator=(const Queue&) = delete;

    void push(const T& value) { enqueue(new Node(value)); }
    void push(T&& value) { enqueue(new Node(std::move(value))); }

    T pop() {
        if (!head_) throw std::runtime_error("Queue: pop of empty queue");
        Node* n = head_;
        T value = std::move(n->value);
        head_ = head_->next;
        if (!head_) tail_ = nullptr;
        delete n;
        --size_;
        return value;
    }

    const T& front() const {
        if (!head_) throw std::runtime_error("Queue: front of empty queue");
        return head_->value;
    }

    bool empty() const { return size_ == 0; }
    size_t size() const { return size_; }

    // 1-based position of `value` in the queue, 0 when absent. O(n)
    size_t position(const T& value) const {
        size_t pos = 1;
        for (Node* n = head_; n; n = n->next, ++pos)
            if (n->value == value) return pos;
        return 0;
    }

    bool contains(const T& value) const { return position(value) != 0; }

    // Snapshot in FIFO order. O(n)
    std::vector<T> items() const {
        std::vector<T> out;
        out.reserve(size_);
        for (Node* n = head_; n; n = n->next) out.push_back(n->value);
        return out;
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

    void enqueue(Node* n) {
        if (tail_) tail_->next = n;
        else head_ = n;
        tail_ = n;
        ++size_;
    }
};
