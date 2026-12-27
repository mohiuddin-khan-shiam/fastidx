# Roadmap

## Planned Enhancements

- Incremental index updates (`fastidx update`) using file modification time and content hash diffs.
- Variable-byte (varint) + delta-encoded postings lists to shrink on-disk index size.
- Optional fuzzy matching (Damerau-Levenshtein distance 1–2) for typo-tolerant queries.
- Memory-mapped (`mmap`) read path for multi-gigabyte index files.
- UTF-8 word boundary awareness alongside the fast ASCII default path.
