# Streaming Systems and Memory Safety

High-throughput C11 utilities avoid unbounded line buffers, unsafe functions
such as `gets` or `strcpy`, and unchecked integer multiplications. Fixed-size
read buffers paired with FNV-1a 64-bit streaming hashes keep latency flat
regardless of input file size.

Deterministic exit codes let CI pipelines distinguish usage errors, I/O
failures, and checksum verification mismatches reliably.
