# Contributing to `fastidx`

Thank you for contributing to `fastidx`!

## Guidelines

1. Keep code strictly portable **ISO C++20** with **zero external dependencies**.
2. Compile cleanly with `-Wall -Wextra -Wpedantic -Wshadow -Wconversion`.
3. Validate all untrusted byte lengths and counts before allocating when changing index serialization.
4. Add unit tests in `tests/test_fastidx.cpp` covering new query operators, ranking behavior, or edge cases.
5. Verify locally:
   ```bash
   cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
   cmake --build build
   ctest --test-dir build --output-on-failure
   ```
6. Do not commit compiled binaries or generated `.idx` files.
