#include <gtest/gtest.h>

#include <optional>
#include <string>

#include "bplus_tree.h"

TEST(InsertFind, NewTreeIsEmpty) {
  BPlusTree<int, int, 4> tree;
  EXPECT_EQ(tree.size(), 0u);
  EXPECT_EQ(tree.find(1), std::nullopt);
}

TEST(InsertFind, FindsKeysInsertedOutOfOrder) {
  BPlusTree<int, std::string, 4> tree;
  tree.insert(20, "twenty");
  tree.insert(30, "thirty");
  tree.insert(10, "ten");

  EXPECT_EQ(tree.size(), 3u);
  EXPECT_EQ(tree.find(10), "ten");
  EXPECT_EQ(tree.find(20), "twenty");
  EXPECT_EQ(tree.find(30), "thirty");
}

TEST(InsertFind, MissingKeysAreNotFound) {
  BPlusTree<int, int, 4> tree;
  tree.insert(10, 1);
  tree.insert(20, 2);

  EXPECT_EQ(tree.find(5), std::nullopt);
  EXPECT_EQ(tree.find(15), std::nullopt);
  EXPECT_EQ(tree.find(25), std::nullopt);
}

TEST(InsertFind, InsertingAnExistingKeyReplacesTheValue) {
  BPlusTree<int, std::string, 4> tree;
  tree.insert(1, "old");
  tree.insert(2, "other");
  tree.insert(1, "new");

  EXPECT_EQ(tree.size(), 2u);
  EXPECT_EQ(tree.find(1), "new");
  EXPECT_EQ(tree.find(2), "other");
}
