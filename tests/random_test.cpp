#include <gtest/gtest.h>

#include <map>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "bplus_tree.h"
#include "orders.h"
#include "tree_access.h"

using Model = std::map<int, std::string>;
using Pairs = std::vector<std::pair<int, std::string>>;

static std::optional<std::string> modelFind(const Model& model, int key) {
  const auto it = model.find(key);
  if (it == model.end()) return std::nullopt;
  return it->second;
}

static Pairs modelRange(const Model& model, int from, int to) {
  Pairs result;
  for (auto it = model.lower_bound(from); it != model.end() && it->first <= to;
       ++it) {
    result.emplace_back(it->first, it->second);
  }
  return result;
}

template <typename OrderT>
class RandomOperations : public testing::Test {};
TYPED_TEST_SUITE(RandomOperations, TestedOrders);

// Does the same 100,000 operations on the tree and on a std::map, which is
// known to be right, and compares every answer.
TYPED_TEST(RandomOperations, MatchStdMap) {
  constexpr int kOperations = 100'000;
  constexpr int kKeys = 20'000;  // few enough that many inserts are updates

  BPlusTree<int, std::string, TypeParam::value> tree;
  Model model;
  std::mt19937 random(42);
  std::uniform_int_distribution<int> percent(0, 99);
  std::uniform_int_distribution<int> anyKey(0, kKeys - 1);
  // Sometimes negative, so some ranges have from > to.
  std::uniform_int_distribution<int> anyLength(-20, 300);
  int updates = 0, found = 0, ranges = 0;

  for (int i = 0; i < kOperations; ++i) {
    const int action = percent(random);
    const int key = anyKey(random);
    if (action < 50) {
      updates += model.count(key);
      tree.insert(key, "value " + std::to_string(i));
      model[key] = "value " + std::to_string(i);
      ASSERT_EQ(tree.size(), model.size());
    } else if (action < 80) {
      const auto expected = modelFind(model, key);
      found += expected.has_value();
      ASSERT_EQ(tree.find(key), expected) << "key " << key;
    } else {
      const int to = key + anyLength(random);
      ASSERT_EQ(tree.range(key, to), modelRange(model, key, to))
          << "from " << key << " to " << to;
      ++ranges;
    }
    if (i % 1000 == 0) {
      ASSERT_TRUE(tree.check()) << BPlusTreeTestAccess::problem(tree);
    }
  }

  ASSERT_TRUE(tree.check()) << BPlusTreeTestAccess::problem(tree);
  EXPECT_EQ(tree.range(0, kKeys), modelRange(model, 0, kKeys));
  // Each kind of operation must really have been exercised.
  EXPECT_GT(updates, 10'000);
  EXPECT_GT(found, 10'000);
  EXPECT_GT(ranges, 10'000);
}
