// Compares BPlusTree with std::map on 1 million random 64-bit keys.
// Prints a Markdown table. Build with -DCMAKE_BUILD_TYPE=Release.

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <map>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "bplus_tree.h"

using Key = std::int64_t;
using Value = std::int64_t;

constexpr std::size_t kKeys = 1'000'000;
constexpr int kRounds = 5;

// std::map behind the same interface as the tree. It returns copies in the same
// form, so both sides pay the same for building a result.
class MapIndex {
 public:
  void insert(Key key, Value value) { map_.insert_or_assign(key, value); }

  std::optional<Value> find(Key key) const {
    const auto it = map_.find(key);
    if (it == map_.end()) return std::nullopt;
    return it->second;
  }

  std::vector<std::pair<Key, Value>> range(Key from, Key to) const {
    std::vector<std::pair<Key, Value>> result;
    for (auto it = map_.lower_bound(from); it != map_.end() && it->first <= to;
         ++it) {
      result.emplace_back(it->first, it->second);
    }
    return result;
  }

 private:
  std::map<Key, Value> map_;
};

using Limits = std::vector<std::pair<Key, Key>>;

struct Workload {
  std::vector<Key> inserts;
  std::vector<Key> finds;  // the same keys in a different random order
  Limits shortScans;       // each matches exactly 100 keys
  Limits longScans;        // each matches exactly 10,000 keys
};

static Limits makeScans(const std::vector<Key>& sorted, std::size_t length,
                        std::size_t count, std::mt19937_64& random) {
  std::uniform_int_distribution<std::size_t> start(0, sorted.size() - length);
  Limits scans;
  for (std::size_t i = 0; i < count; ++i) {
    const std::size_t first = start(random);
    scans.emplace_back(sorted[first], sorted[first + length - 1]);
  }
  return scans;
}

static Workload makeWorkload() {
  std::mt19937_64 random(2026);
  Workload work;
  for (std::size_t i = 0; i < kKeys; ++i) {
    work.inserts.push_back(static_cast<Key>(random()));
  }
  work.finds = work.inserts;
  std::shuffle(work.finds.begin(), work.finds.end(), random);

  std::vector<Key> sorted = work.inserts;
  std::sort(sorted.begin(), sorted.end());
  work.shortScans = makeScans(sorted, 100, 20'000, random);
  work.longScans = makeScans(sorted, 10'000, 500, random);
  return work;
}

// Nanoseconds per operation (one insert, one find or one whole scan).
template <typename Work>
double timePerOperation(std::size_t operations, Work work) {
  const auto start = std::chrono::steady_clock::now();
  work();
  const std::chrono::duration<double, std::nano> elapsed =
      std::chrono::steady_clock::now() - start;
  return elapsed.count() / static_cast<double>(operations);
}

struct Result {
  std::string name;
  std::vector<double> insert, find, shortScan, longScan;  // one per round
  std::uint64_t checksum = 0;
};

template <typename Index>
void runRound(const Workload& work, Result& result) {
  // The sum of every value read. It must be the same for all indexes, and it
  // stops the compiler from removing reads whose results aren't used.
  std::uint64_t sum = 0;
  Index index;

  result.insert.push_back(timePerOperation(work.inserts.size(), [&] {
    Value value = 0;
    for (Key key : work.inserts) index.insert(key, value++);
  }));

  result.find.push_back(timePerOperation(work.finds.size(), [&] {
    for (Key key : work.finds) sum += index.find(key).value();
  }));

  auto scanAll = [&](const Limits& scans) {
    return timePerOperation(scans.size(), [&] {
      for (const auto& [from, to] : scans) {
        for (const auto& [key, value] : index.range(from, to)) sum += value;
      }
    });
  };
  result.shortScan.push_back(scanAll(work.shortScans));
  result.longScan.push_back(scanAll(work.longScans));
  result.checksum = sum;
}

// Median, then the fastest and slowest round. `unit` is in nanoseconds.
static std::string summary(std::vector<double> times, double unit,
                           int decimals) {
  std::sort(times.begin(), times.end());
  char text[64];
  std::snprintf(text, sizeof text, "%.*f (%.*f-%.*f)", decimals,
                times[times.size() / 2] / unit, decimals, times.front() / unit,
                decimals, times.back() / unit);
  return text;
}

int main() {
#ifndef NDEBUG
  std::puts("WARNING: not a Release build, so these times mean nothing.\n");
#endif
  const Workload work = makeWorkload();

  std::vector<Result> results(4);
  results[0].name = "std::map";
  results[1].name = "B+ tree, order 16";
  results[2].name = "B+ tree, order 64";
  results[3].name = "B+ tree, order 256";
  // Every round runs all four, so that a slow moment on the machine doesn't
  // land on a single index.
  for (int round = 0; round < kRounds; ++round) {
    runRound<MapIndex>(work, results[0]);
    runRound<BPlusTree<Key, Value, 16>>(work, results[1]);
    runRound<BPlusTree<Key, Value, 64>>(work, results[2]);
    runRound<BPlusTree<Key, Value, 256>>(work, results[3]);
  }

  std::printf("Median (fastest-slowest) of %d rounds, %zu keys\n\n", kRounds,
              kKeys);
  std::puts(
      "| Index | Insert, ns | Find, ns | Scan 100 keys, us "
      "| Scan 10,000 keys, us |");
  std::puts("|---|---|---|---|---|");
  for (const Result& result : results) {
    if (result.checksum != results[0].checksum) {
      std::printf("%s read different values than std::map\n",
                  result.name.c_str());
      return 1;
    }
    std::printf("| %s | %s | %s | %s | %s |\n", result.name.c_str(),
                summary(result.insert, 1, 0).c_str(),
                summary(result.find, 1, 0).c_str(),
                summary(result.shortScan, 1000, 2).c_str(),
                summary(result.longScan, 1000, 1).c_str());
  }
}
