#include <gtest/gtest.h>

#include <utility>
#include <vector>

#include "bplus_tree.h"

using Pairs = std::vector<std::pair<int, int>>;

TEST(Range, EmptyTreeHasNoMatches) {
  BPlusTree<int, int, 4> tree;
  EXPECT_EQ(tree.range(0, 100), Pairs{});
}

// Keys 10, 20, ... 100 with order 4 give the leaves
// [10 20] [30 40] [50 60] [70 80] [90 100].
class RangeOfTens : public testing::Test {
 protected:
  RangeOfTens() {
    for (int i = 1; i <= 10; ++i) tree.insert(i * 10, i);
  }

  BPlusTree<int, int, 4> tree;
};

TEST_F(RangeOfTens, IncludesBothLimits) {
  EXPECT_EQ(tree.range(30, 60), (Pairs{{30, 3}, {40, 4}, {50, 5}, {60, 6}}));
}

TEST_F(RangeOfTens, LimitsNeedNotBeKeys) {
  EXPECT_EQ(tree.range(35, 55), (Pairs{{40, 4}, {50, 5}}));
}

TEST_F(RangeOfTens, StartsInTheNextLeafIfTheFirstHasNoMatch) {
  // The search for 25 ends in [10 20], but the first match is in [30 40].
  EXPECT_EQ(tree.range(25, 30), (Pairs{{30, 3}}));
}

TEST_F(RangeOfTens, SingleKey) {
  EXPECT_EQ(tree.range(70, 70), (Pairs{{70, 7}}));
}

TEST_F(RangeOfTens, NoMatches) {
  EXPECT_EQ(tree.range(41, 49), Pairs{});    // between two leaves
  EXPECT_EQ(tree.range(31, 39), Pairs{});    // inside a leaf
  EXPECT_EQ(tree.range(-5, 9), Pairs{});     // before the first key
  EXPECT_EQ(tree.range(101, 200), Pairs{});  // after the last key
}

TEST_F(RangeOfTens, CoveringEverything) {
  const Pairs all = tree.range(0, 1000);
  ASSERT_EQ(all.size(), 10u);
  for (int i = 1; i <= 10; ++i) {
    EXPECT_EQ(all[i - 1], std::make_pair(i * 10, i));
  }
}

TEST_F(RangeOfTens, FromGreaterThanToIsEmpty) {
  EXPECT_EQ(tree.range(60, 30), Pairs{});
  EXPECT_EQ(tree.range(35, 31), Pairs{});
}
