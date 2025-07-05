#pragma once

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

// An ordered map from K to V, stored as a B+ tree.
// Order is the maximum number of children of an internal node.
//
// One convention holds everywhere: a key in an internal node is the lower bound
// of the subtree to its right, so a search goes right if search_key >= node_key.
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
    std::optional<Split> split = insertInto(*root_, key, value);
    if (!split) return;

    // The root was split, so the tree grows by one level. This is the only
    // place where it does, which is why all leaves stay at the same depth.
    std::unique_ptr<Node> newRoot = makeInternal();
    newRoot->keys.push_back(std::move(split->key));
    newRoot->children.push_back(std::move(root_));
    newRoot->children.push_back(std::move(split->right));
    root_ = std::move(newRoot);
  }

  std::optional<V> find(const K& key) const {
    const Node& leaf = findLeaf(key);
    const std::size_t pos = lowerBound(leaf, key);
    if (!holdsKeyAt(leaf, pos, key)) return std::nullopt;
    return leaf.values[pos];
  }

  // All pairs with from <= key <= to, in key order. Empty if from > to.
  std::vector<std::pair<K, V>> range(const K& from, const K& to) const {
    std::vector<std::pair<K, V>> result;
    const Node* leaf = &findLeaf(from);
    // All keys of the first leaf may be below `from`. pos is then its size, and
    // the loop goes straight on to the next leaf.
    std::size_t pos = lowerBound(*leaf, from);
    for (; leaf; leaf = leaf->next, pos = 0) {
      for (; pos < leaf->keys.size(); ++pos) {
        if (to < leaf->keys[pos]) return result;
        result.emplace_back(leaf->keys[pos], leaf->values[pos]);
      }
    }
    return result;
  }

  std::size_t size() const { return size_; }

  // Whether every rule of the tree holds. Visits every node: for tests.
  bool check() const { return problem() == nullptr; }

 private:
  // Lets the tests look at the nodes. It is defined only in the tests.
  friend struct BPlusTreeTestAccess;

  // children[i] holds the keys below keys[i], and children[i + 1] the keys from
  // keys[i] upwards, so an internal node has one more child than it has keys.
  struct Node {
    bool leaf = true;
    std::vector<K> keys;
    std::vector<V> values;                        // leaf only
    std::vector<std::unique_ptr<Node>> children;  // internal only
    Node* next = nullptr;                         // leaf only, not owned
  };

  // What a node that was split hands to its parent: the new node, which goes
  // directly to the right of the old one, and the separator between the two.
  struct Split {
    K key;
    std::unique_ptr<Node> right;
  };

  static std::unique_ptr<Node> makeLeaf() {
    auto node = std::make_unique<Node>();
    // A full leaf has Order - 1 pairs, and one more for the moment between an
    // insert and the split it causes. Reserving that avoids any regrowth.
    node->keys.reserve(Order);
    node->values.reserve(Order);
    return node;
  }

  static std::unique_ptr<Node> makeInternal() {
    auto node = std::make_unique<Node>();
    node->leaf = false;
    // As in a leaf, there is room for one item too many just before a split.
    node->keys.reserve(Order);
    node->children.reserve(Order + 1);
    return node;
  }

  // Index of the child to follow for `key`. upper_bound finds the first
  // separator greater than key. Every separator before it is <= key, and
  // passing those is what "go right if search_key >= node_key" means.
  static std::size_t childIndex(const Node& node, const K& key) {
    const auto it = std::upper_bound(node.keys.begin(), node.keys.end(), key);
    return static_cast<std::size_t>(it - node.keys.begin());
  }

  // The only leaf that can hold `key`.
  const Node& findLeaf(const K& key) const {
    const Node* node = root_.get();
    while (!node->leaf) node = node->children[childIndex(*node, key)].get();
    return *node;
  }

  // Inserts into the subtree below `node`. Returns a Split if `node` itself had
  // to be split, for the parent to add.
  std::optional<Split> insertInto(Node& node, const K& key, V& value) {
    if (node.leaf) return insertIntoLeaf(node, key, value);

    const std::size_t i = childIndex(node, key);
    std::optional<Split> split = insertInto(*node.children[i], key, value);
    if (!split) return std::nullopt;

    node.keys.insert(node.keys.begin() + i, std::move(split->key));
    node.children.insert(node.children.begin() + i + 1,
                         std::move(split->right));

    if (node.children.size() <= Order) return std::nullopt;
    return splitInternal(node);
  }

  std::optional<Split> insertIntoLeaf(Node& leaf, const K& key, V& value) {
    const std::size_t pos = lowerBound(leaf, key);
    if (holdsKeyAt(leaf, pos, key)) {
      leaf.values[pos] = std::move(value);
      return std::nullopt;
    }
    leaf.keys.insert(leaf.keys.begin() + pos, key);
    leaf.values.insert(leaf.values.begin() + pos, std::move(value));
    ++size_;

    if (leaf.keys.size() < Order) return std::nullopt;
    return splitLeaf(leaf);
  }

  // Moves the upper half of a leaf with Order pairs to a new leaf on its right.
  static Split splitLeaf(Node& left) {
    std::unique_ptr<Node> right = makeLeaf();
    const std::size_t mid = left.keys.size() / 2;
    moveTail(left.keys, mid, right->keys);
    moveTail(left.values, mid, right->values);

    right->next = left.next;
    left.next = right.get();

    // The separator is a copy, because the pair itself must stay in a leaf.
    K separator = right->keys.front();
    return Split{std::move(separator), std::move(right)};
  }

  // Splits an internal node with Order + 1 children and Order keys. The middle
  // key moves up to the parent and stays in neither half: unlike in a leaf, no
  // value belongs to it, so a copy down here would guide nothing.
  static Split splitInternal(Node& left) {
    std::unique_ptr<Node> right = makeInternal();
    const std::size_t mid = left.keys.size() / 2;
    moveTail(left.keys, mid + 1, right->keys);
    moveTail(left.children, mid + 1, right->children);

    K separator = std::move(left.keys.back());
    left.keys.pop_back();
    return Split{std::move(separator), std::move(right)};
  }

  // Moves the items of `from` starting at position `first` to the end of `to`.
  template <typename T>
  static void moveTail(std::vector<T>& from, std::size_t first,
                       std::vector<T>& to) {
    std::move(from.begin() + first, from.end(), std::back_inserter(to));
    from.erase(from.begin() + first, from.end());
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

  struct LeafAtDepth {
    const Node* node;
    std::size_t depth;
  };

  // The first broken rule found, or nullptr if the tree is valid. Naming the
  // rule lets the tests prove that each one is really being checked.
  const char* problem() const {
    std::vector<LeafAtDepth> leaves;
    if (const char* found = problemBelow(*root_, 0, nullptr, nullptr, leaves)) {
      return found;
    }

    // `leaves` was collected through the parents, so it is in key order. If the
    // links visit exactly the same nodes, they visit every key in order.
    // Comparing node by node also ends the walk if the links form a loop.
    const Node* linked = leaves.front().node;
    std::size_t count = 0;
    for (const LeafAtDepth& leaf : leaves) {
      if (linked != leaf.node) return "leaf links don't match the leaf order";
      count += linked->keys.size();
      linked = linked->next;
    }
    if (linked) return "last leaf has a next link";
    if (count != size_) return "size() differs from the number of keys";
    return nullptr;
  }

  // Checks `node` and everything below it, and appends its leaves to `leaves`.
  // Every key must be >= *lower and < *upper; nullptr means there is no limit.
  const char* problemBelow(const Node& node, std::size_t depth, const K* lower,
                           const K* upper,
                           std::vector<LeafAtDepth>& leaves) const {
    const bool isRoot = &node == root_.get();

    for (std::size_t i = 0; i + 1 < node.keys.size(); ++i) {
      if (!(node.keys[i] < node.keys[i + 1])) return "keys out of order";
    }
    for (const K& key : node.keys) {
      if (lower && key < *lower) return "key below its lower bound";
      if (upper && !(key < *upper)) return "key not below its upper bound";
    }

    if (node.leaf) {
      if (node.values.size() != node.keys.size() || !node.children.empty()) {
        return "leaf must have one value per key and no children";
      }
      if (node.keys.size() > Order - 1) return "leaf too full";
      if (!isRoot && node.keys.size() < (Order - 1) / 2) return "leaf too empty";
      if (!leaves.empty() && depth != leaves.front().depth) {
        return "leaves at different depths";
      }
      leaves.push_back({&node, depth});
      return nullptr;
    }

    if (node.children.size() != node.keys.size() + 1 || !node.values.empty()) {
      return "internal node must have one more child than keys and no values";
    }
    if (node.children.size() > Order) return "internal node too full";
    // The table's M / 2 rounded up. A root may have fewer children, but with
    // only one it would be a level that serves no purpose.
    const std::size_t fewest = isRoot ? 2 : (Order + 1) / 2;
    if (node.children.size() < fewest) return "internal node too empty";

    for (std::size_t i = 0; i < node.children.size(); ++i) {
      const K* childLower = i == 0 ? lower : &node.keys[i - 1];
      const K* childUpper = i == node.keys.size() ? upper : &node.keys[i];
      if (const char* found = problemBelow(*node.children[i], depth + 1,
                                           childLower, childUpper, leaves)) {
        return found;
      }
    }
    return nullptr;
  }

  std::unique_ptr<Node> root_;
  std::size_t size_ = 0;
};
