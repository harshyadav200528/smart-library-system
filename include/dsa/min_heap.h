#pragma once
// Min-Heap — binary heap, smallest element on top.
// Used by the library as the overdue/fine priority queue: the most overdue
// loan (earliest due date) is always processed first.
// push/pop: O(log n); top: O(1).

#include <functional>
#include <stdexcept>
#include <utility>
#include <vector>

template <typename T, typename Compare = std::less<T>>
class MinHeap {
public:
    MinHeap() = default;
    explicit MinHeap(Compare cmp) : cmp_(cmp) {}

    void push(const T& value) {
        data_.push_back(value);
        siftUp(data_.size() - 1);
    }

    void push(T&& value) {
        data_.push_back(std::move(value));
        siftUp(data_.size() - 1);
    }

    const T& top() const {
        if (data_.empty()) throw std::runtime_error("MinHeap: top of empty heap");
        return data_.front();
    }

    T pop() {
        if (data_.empty()) throw std::runtime_error("MinHeap: pop of empty heap");
        T value = std::move(data_.front());
        data_.front() = std::move(data_.back());
        data_.pop_back();
        if (!data_.empty()) siftDown(0);
        return value;
    }

    bool empty() const { return data_.empty(); }
    size_t size() const { return data_.size(); }

    // Snapshot of the heap contents (heap order, not sorted). O(n)
    std::vector<T> items() const { return data_; }

private:
    std::vector<T> data_;
    Compare cmp_;

    static size_t parent(size_t i) { return (i - 1) / 2; }
    static size_t left(size_t i) { return 2 * i + 1; }
    static size_t right(size_t i) { return 2 * i + 2; }

    void siftUp(size_t i) {
        while (i > 0 && cmp_(data_[i], data_[parent(i)])) {
            std::swap(data_[i], data_[parent(i)]);
            i = parent(i);
        }
    }

    void siftDown(size_t i) {
        for (;;) {
            size_t smallest = i;
            size_t l = left(i), r = right(i);
            if (l < data_.size() && cmp_(data_[l], data_[smallest])) smallest = l;
            if (r < data_.size() && cmp_(data_[r], data_[smallest])) smallest = r;
            if (smallest == i) break;
            std::swap(data_[i], data_[smallest]);
            i = smallest;
        }
    }
};
