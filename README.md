# B+ tree index

An in-memory B+ tree in C++20, the structure behind most database indexes. It is under construction.

## Build and test

```bash
cmake -B build -DASAN=ON && cmake --build build && ctest --test-dir build --output-on-failure
```
