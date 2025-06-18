#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "bplus_tree.h"
#include "tree_access.h"

using Levels = std::vector<std::string>;

// Drawn by hand before the splitting code was written: keys 1 to 10 at order 4.
// A leaf holds at most 3 pairs, and an internal node at most 3 keys.
//
//   1 2 3    [1 2 3]
//
//   4        the leaf has 4 pairs, so it splits and 3 is copied up
//                  [3]
//            [1 2] [3 4]
//
//   5 6      [3 4 5 6] splits, 5 is copied up
//                     [3 5]
//            [1 2] [3 4] [5 6]
//
//   7 8      [5 6 7 8] splits, 7 is copied up
//                    [3 5 7]
//            [1 2] [3 4] [5 6] [7 8]
//
//   9 10     [7 8 9 10] splits, 9 is copied up. The root would be [3 5 7 9],
//            one key too many, so it splits as well and 7 is moved up.
//                       [7]
//               [3 5]         [9]
//            [1 2] [3 4] [5 6] [7 8] [9 10]
TEST(Split, KeysOneToTenMatchTheDrawing) {
  BPlusTree<int, int, 4> tree;
  auto insertUpTo = [&tree](int last) {
    for (int key = static_cast<int>(tree.size()) + 1; key <= last; ++key) {
      tree.insert(key, key * 100);
    }
  };

  insertUpTo(3);
  EXPECT_EQ(BPlusTreeTestAccess::levels(tree), (Levels{"[1 2 3]"}));
  insertUpTo(4);
  EXPECT_EQ(BPlusTreeTestAccess::levels(tree), (Levels{"[3]", "[1 2] [3 4]"}));
  insertUpTo(6);
  EXPECT_EQ(BPlusTreeTestAccess::levels(tree),
            (Levels{"[3 5]", "[1 2] [3 4] [5 6]"}));
  insertUpTo(8);
  EXPECT_EQ(BPlusTreeTestAccess::levels(tree),
            (Levels{"[3 5 7]", "[1 2] [3 4] [5 6] [7 8]"}));
  // Key 10 needs an internal split, which comes in the next step.

  EXPECT_EQ(tree.size(), 8u);
  for (int key = 1; key <= 8; ++key) EXPECT_EQ(tree.find(key), key * 100);
}

TEST(Split, AKeyEqualToASeparatorIsFoundOnTheRight) {
  BPlusTree<int, int, 4> tree;
  for (int key : {10, 20, 30, 40}) tree.insert(key, key);
  ASSERT_EQ(BPlusTreeTestAccess::levels(tree),
            (Levels{"[30]", "[10 20] [30 40]"}));

  EXPECT_EQ(tree.find(30), 30);
  tree.insert(30, 31);  // must update the pair on the right, not add a second
  EXPECT_EQ(tree.size(), 4u);
  EXPECT_EQ(tree.find(30), 31);

  tree.insert(29, 29);  // just below the separator, so it goes left
  EXPECT_EQ(BPlusTreeTestAccess::levels(tree),
            (Levels{"[30]", "[10 20 29] [30 40]"}));
}
