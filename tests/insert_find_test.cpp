#include <gtest/gtest.h>

#include "bplus_tree.h"

TEST(InsertFind, NewTreeIsEmpty) {
  BPlusTree<int, int, 4> tree;
  EXPECT_EQ(tree.size(), 0u);
}
