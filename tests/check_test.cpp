#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <type_traits>
#include <utility>

#include "bplus_tree.h"
#include "tree_access.h"

using Access = BPlusTreeTestAccess;

TEST(Check, AcceptsAnEmptyTreeAndASingleLeaf) {
  BPlusTree<int, int, 4> tree;
  EXPECT_TRUE(tree.check());
  tree.insert(1, 1);
  EXPECT_TRUE(tree.check());
}

// check() is only useful if it fails on a bad tree. Each test below starts from
// the valid tree in the drawing, breaks one rule, and expects check() to name
// that rule.
//
//                [7]
//        [3 5]         [9]
//     [1 2] [3 4] [5 6] [7 8] [9 10]
class CheckRejects : public testing::Test {
 protected:
  using Tree = BPlusTree<int, int, 4>;

  CheckRejects() {
    for (int key = 1; key <= 10; ++key) tree.insert(key, key);
  }

  void SetUp() override { ASSERT_EQ(Access::problem(tree), ""); }

  void expectProblem(const std::string& rule) {
    EXPECT_FALSE(tree.check());
    EXPECT_EQ(Access::problem(tree), rule);
  }

  auto& root() { return Access::root(tree); }
  auto& internal(int i) { return *root().children.at(i); }
  // Counted from the left: leaf(0) is [1 2] and leaf(4) is [9 10].
  auto& leaf(int i) {
    return i < 3 ? *internal(0).children.at(i) : *internal(1).children.at(i - 3);
  }

  Tree tree;
};

TEST_F(CheckRejects, KeysOutOfOrder) {
  std::swap(leaf(1).keys[0], leaf(1).keys[1]);
  expectProblem("keys out of order");
}

TEST_F(CheckRejects, DuplicateKeys) {
  leaf(0).keys[1] = 1;
  expectProblem("keys out of order");
}

TEST_F(CheckRejects, InternalKeysOutOfOrder) {
  std::swap(internal(0).keys[0], internal(0).keys[1]);
  expectProblem("keys out of order");
}

TEST_F(CheckRejects, KeyBelowTheSeparatorOnItsLeft) {
  leaf(3).keys[0] = 6;  // the separator above it is 7
  expectProblem("key below its lower bound");
}

// The convention: a key equal to the separator belongs on the right of it.
TEST_F(CheckRejects, KeyEqualToTheSeparatorOnItsRight) {
  leaf(2).keys[1] = 7;
  expectProblem("key not below its upper bound");
}

TEST_F(CheckRejects, SeparatorOutsideTheBoundsFromAbove) {
  root().keys[0] = 10;  // now 9, the separator on its right, is too small
  expectProblem("key below its lower bound");
}

TEST_F(CheckRejects, LeafTooFull) {
  for (int key : {11, 12}) {
    leaf(4).keys.push_back(key);
    leaf(4).values.push_back(key);
  }
  Access::size(tree) = 12;
  expectProblem("leaf too full");
}

TEST_F(CheckRejects, LeafTooEmpty) {
  leaf(1).keys.clear();
  leaf(1).values.clear();
  Access::size(tree) = 8;
  expectProblem("leaf too empty");
}

TEST_F(CheckRejects, LeafWithAMissingValue) {
  leaf(1).values.pop_back();
  expectProblem("leaf must have one value per key and no children");
}

TEST_F(CheckRejects, InternalNodeTooFull) {
  // Moves [7 8] and [9 10] under the left node, which then has 5 children.
  auto& left = internal(0);
  left.keys.push_back(7);
  left.keys.push_back(9);
  for (auto& child : internal(1).children) {
    left.children.push_back(std::move(child));
  }
  auto onlyNode = std::move(root().children[0]);
  root() = std::move(*onlyNode);
  expectProblem("internal node too full");
}

TEST_F(CheckRejects, InternalNodeTooEmpty) {
  internal(1).keys.clear();
  internal(1).children.pop_back();
  leaf(3).next = nullptr;
  Access::size(tree) = 8;
  expectProblem("internal node too empty");
}

TEST_F(CheckRejects, RootWithASingleChild) {
  root().keys.clear();
  root().children.pop_back();
  leaf(2).next = nullptr;
  Access::size(tree) = 6;
  expectProblem("internal node too empty");
}

TEST_F(CheckRejects, InternalNodeWithAMissingChild) {
  internal(0).children.pop_back();
  expectProblem(
      "internal node must have one more child than keys and no values");
}

TEST_F(CheckRejects, ValueInAnInternalNode) {
  internal(0).values.push_back(3);
  expectProblem(
      "internal node must have one more child than keys and no values");
}

TEST_F(CheckRejects, LeavesAtDifferentDepths) {
  // Replaces the leaf [9 10] by a node [10] above the leaves [9] and [10].
  using Node = std::remove_reference_t<decltype(root())>;
  auto high = std::make_unique<Node>();
  high->keys = {10};
  high->values = {10};
  auto low = std::move(internal(1).children[1]);
  low->keys = {9};
  low->values = {9};
  low->next = high.get();

  auto extra = std::make_unique<Node>();
  extra->leaf = false;
  extra->keys = {10};
  extra->children.push_back(std::move(low));
  extra->children.push_back(std::move(high));
  internal(1).children[1] = std::move(extra);
  expectProblem("leaves at different depths");
}

TEST_F(CheckRejects, LinkMissing) {
  leaf(2).next = nullptr;  // the link that crosses from one parent to the next
  expectProblem("leaf links don't match the leaf order");
}

TEST_F(CheckRejects, LinkSkippingALeaf) {
  leaf(0).next = &leaf(2);
  expectProblem("leaf links don't match the leaf order");
}

TEST_F(CheckRejects, LinksFormingALoop) {
  leaf(4).next = &leaf(0);
  expectProblem("last leaf has a next link");
}

TEST_F(CheckRejects, WrongSize) {
  Access::size(tree) = 11;
  expectProblem("size() differs from the number of keys");
}
