// Stack.h
//
// Contributors:
//   Project 4: Long Huynh (Addition 4: per-patient visit stack)
//
// A last-in, first-out stack, used for each patient's visit history. The
// newest visit is pushed on top, so peek() (top) is always the most recent
// visit: the first thing a doctor wants to see when opening a chart. Older
// visits stay underneath and are never edited; a follow-up is a new push.
//
// It is a thin wrapper over std::vector (back() is the top), with one extra
// read-only accessor, fromTop(i), so the history panel can list the visits
// newest first without popping (and losing) them.
#pragma once

#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

template <typename T>
class Stack {
public:
    void push(T item) { items_.push_back(std::move(item)); }

    // Removes the top item. Throws if the stack is empty.
    void pop() {
        if (items_.empty()) throw std::out_of_range("pop on an empty stack");
        items_.pop_back();
    }

    // The top (most recent) item. Throws if the stack is empty.
    const T& peek() const {
        if (items_.empty()) throw std::out_of_range("peek on an empty stack");
        return items_.back();
    }

    bool empty() const { return items_.empty(); }
    std::size_t size() const { return items_.size(); }

    // i = 0 is the top, i = size()-1 is the bottom (the oldest item).
    const T& fromTop(std::size_t i) const { return items_.at(items_.size() - 1 - i); }

private:
    std::vector<T> items_;
};
