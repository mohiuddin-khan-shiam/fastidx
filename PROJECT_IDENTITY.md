# Project Identity — `fastidx`

- **Name:** `fastidx`
- **Language:** C++ (ISO C++20, zero external dependencies)
- **Category:** Full-Text Search Engine & Inverted-Index CLI
- **Author / Maintainer:** S. M. Mohiuddin Khan Shiam
- **License:** MIT (`LICENSE`)
- **Version:** `1.0.0`
- **Build System:** CMake 3.16+ (`CMakeLists.txt`, CTest) & convenience `Makefile`
- **Core Capabilities:**
  - Recursive text/Markdown/code directory indexer (skips binary files & build/VCS dirs)
  - ASCII tokenizer with stopword filtering and lightweight suffix stemmer
  - Compact little-endian binary index (`FIDX` magic + version + FNV-1a 64-bit checksum)
  - Ranked Okapi BM25 search with exact phrase, boolean AND/OR, and `-exclude` queries
  - Highlighted context snippets (ANSI terminal, plain `[[...]]`, or JSON output)
  - Built-in indexing/persistence/query latency micro-benchmark (`bench` / `--bench`)
