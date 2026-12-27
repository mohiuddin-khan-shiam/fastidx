# Inverted Index Architecture

An inverted index maps every normalized term to a sorted postings list of document IDs,
term frequencies, and token positions. Storing positions enables exact phrase queries
like `"inverted index"` without re-scanning source files on disk.

When indexing source code and Markdown notes, lightweight ASCII suffix stemming
groups morphological variants (`indexing`, `indexed`, `indexes`) while keeping
memory usage predictable and index serialization compact.
