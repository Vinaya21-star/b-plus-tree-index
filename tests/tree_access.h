#pragma once

#include <sstream>
#include <string>
#include <vector>

#include "bplus_tree.h"

// BPlusTree declares this struct as a friend, so it can reach the nodes.
struct BPlusTreeTestAccess {
  // These two let a test damage a tree on purpose.
  template <typename K, typename V, std::size_t Order>
  static auto& root(BPlusTree<K, V, Order>& tree) {
    return *tree.root_;
  }
  template <typename K, typename V, std::size_t Order>
  static std::size_t& size(BPlusTree<K, V, Order>& tree) {
    return tree.size_;
  }

  // The rule that check() found broken, or "" if the tree is valid.
  template <typename K, typename V, std::size_t Order>
  static std::string problem(const BPlusTree<K, V, Order>& tree) {
    const char* found = tree.problem();
    return found ? found : "";
  }

  // The tree as text, one string per level from the root down. Each node is
  // written as its keys in brackets: {"[3]", "[1 2] [3 4]"}.
  template <typename K, typename V, std::size_t Order>
  static std::vector<std::string> levels(const BPlusTree<K, V, Order>& tree) {
    std::vector<std::string> result;
    std::vector<const typename BPlusTree<K, V, Order>::Node*> level{
        tree.root_.get()};
    while (!level.empty()) {
      std::ostringstream text;
      decltype(level) below;
      for (const auto* node : level) {
        if (node != level.front()) text << ' ';
        text << '[';
        for (std::size_t i = 0; i < node->keys.size(); ++i) {
          if (i > 0) text << ' ';
          text << node->keys[i];
        }
        text << ']';
        for (const auto& child : node->children) below.push_back(child.get());
      }
      result.push_back(text.str());
      level = below;
    }
    return result;
  }
};
