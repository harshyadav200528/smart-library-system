#pragma once
// Stack — LIFO, singly-linked list.
// Used by the library for the operation/undo history: every mutating
// operation pushes an inverse record, so the last action can be undone.
// push/pop/top: O(1).

#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

template <typename T>
class Stack {
public:
    Stack() = default;
    ~Stack() { clear(); }
    Stack(const Stack&) = delete;
    Stack& operator=(const Stack&) = delete;

    void push(const T& value) {
        Node* n = new Node(value);
        n->next = top_;
        top_ = n;
        ++size_;
    }

    void push(T&& value) {
        Node* n = new Node(std::move(value));
        n->next = top_;
        top_ = n;
        ++size_;
    }

    T pop() {
        if (!top_) throw std::runtime_error("Stack: pop of empty stack");
        Node* n = top_;
        T value = std::move(n->value);
        top_ = top_->next;
        delete n;
        --size_;
        return value;
    }

    const T& top() const {
        if (!top_) throw std::runtime_error("Stack: top of empty stack");
        return top_->value;
    }

    bool empty() const { return size_ == 0; }
    size_t size() const { return size_; }

    // Snapshot, most-recent first. O(n)
    std::vector<T> items() const {
        std::vector<T> out;
        out.reserve(size_);
        for (Node* n = top_; n; n = n->next) out.push_back(n->value);
        return out;
    }

    void clear() {
        while (top_) {
            Node* n = top_;
            top_ = top_->next;
            delete n;
        }
        size_ = 0;
    }

private:
    struct Node {
        T value;
        Node* next = nullptr;
        explicit Node(const T& v) : value(v) {}
        explicit Node(T&& v) : value(std::move(v)) {}
    };

    Node* top_ = nullptr;
    size_t size_ = 0;
};
