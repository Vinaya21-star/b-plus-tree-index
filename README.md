# B+ tree index

An in-memory B+ tree in C++20, the structure behind most database indexes. It keeps keys sorted, finds one quickly, and reads all keys between two limits by walking along its leaves.

```cpp
BPlusTree<int, std::string, 64> tree;                             // order 64
tree.insert(7, "seven");                                          // or replace
std::optional<std::string> value = tree.find(7);
std::vector<std::pair<int, std::string>> some = tree.range(5, 9);  // both included
```

## Build, test and run

```bash
cmake -B build -DASAN=ON && cmake --build build && ctest --test-dir build --output-on-failure

cmake -B build-release -DCMAKE_BUILD_TYPE=Release && cmake --build build-release
./build-release/benchmark
```

The tree is one header, `include/bplus_tree.h`, so there is no `src` folder. To use it, add `include` to the include path.

## Design

- **One convention:** a key in an internal node (a separator) is the lower bound of the subtree to its right. A search goes right if `search_key >= node_key`.
- **Values are only in the leaves**, so internal nodes hold more keys and the tree is flatter. The leaves are linked from left to right, and `range` follows those links without going back up.
- **Limits for order M:** an internal node has at most M children, and at least M / 2 rounded up. A leaf has at most M - 1 pairs, and at least (M - 1) / 2 rounded down. The root may have fewer.
- **Insert is recursive.** Each call returns nothing, or the new node and separator that its parent must add. Only a split of the root makes the tree taller, so all leaves stay at the same depth.
- **`check()`** verifies order, node sizes, leaf depth, separator bounds and leaf links.

### How a split works

Order 4, inserting 10. A leaf holds at most 3 pairs, and an internal node at most 3 keys.

```
Before:                 [3 5 7]
                /      |       |      \
            [1 2] -> [3 4] -> [5 6] -> [7 8 9]

1. Leaf split. [7 8 9 10] is too full, so its upper half moves to a new leaf.
   The first key of the new leaf, 9, is COPIED up: the pair stays in the leaf.

                       [3 5 7 9]                   <- one key too many
              /      |      |      |      \
         [1 2] -> [3 4] -> [5 6] -> [7 8] -> [9 10]

2. Internal split. The middle key, 7, is MOVED up: it stays in neither half.
   This node was the root, so 7 goes into a new root.

                           [7]
                      /           \
                 [3 5]             [9]
              /    |    \         /    \
         [1 2] -> [3 4] -> [5 6] -> [7 8] -> [9 10]
```

This is the drawing that the first split test follows, for keys 1 to 10.

## Tests

- After every insert of 10,000 keys in rising, falling and random order, `check()` is true.
- 100,000 random inserts, updates, finds and ranges match `std::map`.
- Both of those run at orders 4, 5 and 64. Odd orders expose rounding mistakes.
- `check()` itself is tested: a test-only friend damages a valid tree, one rule at a time, and `check()` must name the broken rule.

All 48 tests pass with AddressSanitizer and UndefinedBehaviorSanitizer on, and in a Release build.

## Results

1 million random 64-bit keys with 64-bit values. Each cell is the median of 5 rounds, with the fastest and slowest in brackets. A scan time is for one whole scan.

| Index | Insert, ns | Find, ns | Scan 100 keys, µs | Scan 10,000 keys, µs |
|---|---|---|---|---|
| std::map | 412 (404-415) | 544 (525-591) | 9.69 (9.04-9.85) | 817.0 (790.2-839.8) |
| B+ tree, order 16 | 214 (207-218) | 250 (247-253) | 1.05 (1.03-1.13) | 64.9 (62.0-66.3) |
| B+ tree, order 64 | 168 (164-172) | 172 (168-177) | 0.54 (0.53-0.72) | 27.2 (26.9-32.9) |
| B+ tree, order 256 | 180 (179-181) | 169 (166-170) | 0.44 (0.43-0.45) | 18.3 (17.9-19.5) |

At order 64 the tree was 2.5 times as fast as `std::map` for inserts and 3.2 times for finds. Scans were 18 times as fast for 100 keys and 30 times for 10,000. That fits the design: neighbouring keys sit together in a leaf, while `std::map` follows a pointer to a separate node for every key.

Order 256 scanned fastest, but its inserts were slower than at order 64, probably because each insert shifts more keys within a leaf. Both sides copy their matches into a vector, and that copying is part of the scan times.

Measured on an Intel Core i7-14700HX, pinned to one performance core with `taskset -c 4`, on Linux with g++ 16.2.1 and `-O3 -DNDEBUG` (CMake's Release). A desktop session was running, with a load average of about 5, so expect some noise.

## Known limits

- No deletion, no saving to disk, and no locking for use from several threads.
- `range` copies its matches into a vector, so a very large range needs memory for a second copy.
- If memory runs out in the middle of a split, the exception can leave the tree incomplete.
- A tree can't be copied or moved.
