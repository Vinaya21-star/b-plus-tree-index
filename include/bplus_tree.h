#pragma once

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

// An ordered map from K to V, stored as a B+ tree.
// Order is the maximum number of children of an internal node.
template <typename K, typename V, std::size_t Order = 64>
class BPlusTree {
  static_assert(Order >= 4, "Order must be at least 4");

 public:
  BPlusTree() : root_(makeLeaf()) {}

  // A moved-from tree would have no root, and every function would need to
  // check for that, so moving isn't allowed. The unique_ptrs rule out copying.
  BPlusTree(BPlusTree&&) = delete;
  BPlusTree& operator=(BPlusTree&&) = delete;

  // Replaces the value if the key already exists.
  void insert(const K& key, V value) {
    Node& leaf = *root_;
    const std::size_t pos = lowerBound(leaf, key);
    if (holdsKeyAt(leaf, pos, key)) {
      leaf.values[pos] = std::move(value);
      return;
    }
    leaf.keys.insert(leaf.keys.begin() + pos, key);
    leaf.values.insert(leaf.values.begin() + pos, std::move(value));
    ++size_;
  }

  std::optional<V> find(const K& key) const {
    const Node& leaf = *root_;
    const std::size_t pos = lowerBound(leaf, key);
    if (!holdsKeyAt(leaf, pos, key)) return std::nullopt;
    return leaf.values[pos];
  }

  std::size_t size() const { return size_; }

 private:
  struct Node {
    bool leaf = true;
    std::vector<K> keys;
    std::vector<V> values;  // leaf only
  };

  static std::unique_ptr<Node> makeLeaf() {
    auto node = std::make_unique<Node>();
    // A full leaf has Order - 1 pairs, and one more for the moment between an
    // insert and the split it causes. Reserving that avoids any regrowth.
    node->keys.reserve(Order);
    node->values.reserve(Order);
    return node;
  }

  // Position of the first key that is not less than `key`.
  static std::size_t lowerBound(const Node& leaf, const K& key) {
    const auto it = std::lower_bound(leaf.keys.begin(), leaf.keys.end(), key);
    return static_cast<std::size_t>(it - leaf.keys.begin());
  }

  // `pos` comes from lowerBound, so keys[pos] >= key. The two are equal if key
  // isn't smaller. Using only `<` means K needs no other operator.
  static bool holdsKeyAt(const Node& leaf, std::size_t pos, const K& key) {
    return pos < leaf.keys.size() && !(key < leaf.keys[pos]);
  }

  std::unique_ptr<Node> root_;
  std::size_t size_ = 0;
};
