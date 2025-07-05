#include <gtest/gtest.h>

#include <algorithm>
#include <numeric>
#include <random>
#include <vector>

#include "bplus_tree.h"
#include "orders.h"
#include "tree_access.h"

// Inserts 10,000 keys in different orders and checks the tree after every one.
template <typename OrderT>
class InsertOrder : public testing::Test {
 protected:
  static std::vector<int> risingKeys() {
    std::vector<int> keys(10'000);
    std::iota(keys.begin(), keys.end(), 0);
    return keys;
  }

  void insertAndCheck(const std::vector<int>& keys) {
    BPlusTree<int, int, OrderT::value> tree;
    for (std::size_t i = 0; i < keys.size(); ++i) {
      tree.insert(keys[i], -keys[i]);
      ASSERT_TRUE(tree.check()) << BPlusTreeTestAccess::problem(tree)
                                << " after insert " << i;
      ASSERT_EQ(tree.size(), i + 1);
    }
    for (int key : keys) ASSERT_EQ(tree.find(key), -key);
  }
};
TYPED_TEST_SUITE(InsertOrder, TestedOrders);

TYPED_TEST(InsertOrder, Rising) { this->insertAndCheck(this->risingKeys()); }

TYPED_TEST(InsertOrder, Falling) {
  std::vector<int> keys = this->risingKeys();
  std::reverse(keys.begin(), keys.end());
  this->insertAndCheck(keys);
}

TYPED_TEST(InsertOrder, Random) {
  std::vector<int> keys = this->risingKeys();
  std::mt19937 random(8);
  std::shuffle(keys.begin(), keys.end(), random);
  this->insertAndCheck(keys);
}
