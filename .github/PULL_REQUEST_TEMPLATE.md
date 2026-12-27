## Summary

Describe the change and why it is needed.

## Verification Checklist

- [ ] Compiles cleanly as ISO C++20 with `-Wall -Wextra -Wpedantic -Wshadow -Wconversion`
- [ ] Index deserialization remains bounds-checked and checksum-verified
- [ ] Unit tests added/updated in `tests/test_fastidx.cpp`
- [ ] `ctest --output-on-failure` passes locally
- [ ] Documentation (`README.md`, `CHANGELOG.md`) updated if user-facing behavior changed
