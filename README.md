# fastidx

High-performance inverted-index & **BM25** full-text search engine CLI written in pure portable **C++20** with **zero external dependencies**.

## Features

- **Recursive indexing** — Walks text, Markdown, and source-code directories; skips `.git`, `build`, `node_modules`, `__pycache__`, `.venv`, `target`, oversize files, and binary files (NUL-byte probe).
- **Text analysis pipeline** — ASCII case-folding tokenizer with positional offsets, toggleable English stopword filter (`--no-stop`), and lightweight deterministic suffix stemmer (`--no-stem`).
- **Compact binary index** — Custom `FIDX` little-endian format storing document table, sorted dictionary, term frequencies, and token positions, protected by an FNV-1a 64-bit payload checksum and strict bounds checks on load.
- **Okapi BM25 ranking** — Configurable `k1` (default `1.2`) and `b` (default `0.75`) with Lucene-style non-negative IDF.
- **Rich queries** — Multi-term `OR`/`AND` (default `OR`, override with `--op and`), explicit `AND`/`OR`/`NOT` operators, `-term` exclusions, and exact quoted `"phrase queries"` verified via stored token positions.
- **Highlighted snippets & JSON** — Returns focused context snippets highlighted with ANSI colors (or `[[match]]` under `--no-color`) plus properly escaped `--json` output.
- **Built-in micro-benchmark** — `fastidx --bench` measures indexing throughput (docs/s, MB/s, tokens/s), index size, save/load latency, and query latency (`avg`, `p50`, `p95` microseconds).

## Build & Test

### CMake + CTest (Recommended)

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build --output-on-failure -C Release
```

With sanitizers on Linux/macOS:

```bash
cmake -S . -B build-san -DFASTIDX_ENABLE_SANITIZERS=ON -DFASTIDX_WERROR=ON
cmake --build build-san
ctest --test-dir build-san --output-on-failure
```

### Direct g++ / Make

```bash
g++ -std=c++20 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -O2 -Iinclude src/*.cpp -o fastidx
make test
```

## Usage Examples

```bash
# Index a directory
./fastidx index examples/docs -o docs.idx

# Ranked BM25 search with exact phrase and exclusion
./fastidx search docs.idx '"inverted index"' --no-color
./fastidx search docs.idx 'latency OR throughput' --top 5 --json
./fastidx search docs.idx 'compaction -legacy' --op and --no-color

# Inspect index metadata and checksum verification
./fastidx info docs.idx --json

# Run built-in synthetic or directory benchmark
./fastidx --bench --docs 500 --iterations 200
./fastidx bench examples/docs --iterations 100 --json
```

## Exit Codes

- `0` — Success
- `1` — Usage / invalid arguments
- `2` — I/O or missing path error
- `3` — Corrupt or invalid index file

## Repository Structure

```text
fastidx/
├── include/fastidx/        # Public C++20 headers
│   ├── types.hpp
│   ├── tokenizer.hpp
│   ├── query.hpp
│   ├── index.hpp
│   ├── json.hpp
│   └── bench.hpp
├── src/                    # Implementations & CLI entry point
├── tests/test_fastidx.cpp  # Standalone C++20 unit test suite
├── examples/docs/          # Sample Markdown/code/text corpus
├── CMakeLists.txt          # Cross-platform CMake + CTest build
└── Makefile                # Convenience Make wrapper
```

## License

MIT License — © 2026 S. M. Mohiuddin Khan Shiam. See [LICENSE](LICENSE).
