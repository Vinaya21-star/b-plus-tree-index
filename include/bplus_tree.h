#pragma once

#include <cstddef>

// An ordered map from K to V, stored as a B+ tree.
// Order is the maximum number of children of an internal node.
template <typename K, typename V, std::size_t Order = 64>
class BPlusTree {
  static_assert(Order >= 4, "Order must be at least 4");

 public:
  std::size_t size() const { return size_; }

 private:
  std::size_t size_ = 0;
};
