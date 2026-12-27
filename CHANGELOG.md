# Changelog

All notable changes to `fastidx` are documented in this file.

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [1.0.0] - 2026-12-27

### Added
- Recursive text/Markdown/code directory indexer with extension filtering, binary detection, and ignored-directory pruning.
- ASCII tokenizer with stopword filtering and lightweight deterministic suffix stemmer.
- Compact little-endian `FIDX` binary index format with FNV-1a 64-bit payload checksum and strict bounds validation on load.
- Okapi BM25 ranking with configurable `k1`/`b`, phrase queries, boolean `AND`/`OR`/`NOT`, and `-term` exclusions.
- Context snippet highlighter (ANSI or `[[...]]`) and JSON output format.
- Built-in synthetic & directory micro-benchmark (`bench` / `--bench`), CMake + CTest suite, convenience `Makefile`, and sample docs corpus.
