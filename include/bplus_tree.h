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

  std::size_t size() const { return size_; }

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

  std::unique_ptr<Node> root_;
  std::size_t size_ = 0;
};
