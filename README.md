# B+ Tree Index

An in-memory C++ exercise in keeping keys sorted across linked leaves. It supports insert, lookup, and range scans.

## Run it

Use a C++20 compiler and CMake 3.20 or newer. The first build fetches GoogleTest.

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## How it works

Start with [bplus_tree.h](include/bplus_tree.h). Values live in leaves. Internal nodes guide a search toward the right leaf. When a node fills, it splits and sends a separator up to its parent.

```cpp
BPlusTree<int, int, 4> tree;
for (int key = 1; key <= 8; ++key) {
    tree.insert(key, key * 10);
}
auto pairs = tree.range(3, 6);
```

## Try changing it

Use order 4 and draw the leaves as you insert keys. Then trace a range that crosses from one leaf to the next.

## Scope

The tree lives in memory and supports replacing a value on insert. Deletion and disk storage are outside the exercise.
