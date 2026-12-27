# Binary Storage and Checksums

Compact binary persistence writes a fixed little-endian header containing a
magic signature (`FIDX`), format version, tokenizer flags, payload byte length,
and an FNV-1a 64-bit integrity checksum over the serialized payload.

On load, every count and string length is bounds-checked before memory
allocation so truncated or tampered index files fail closed cleanly.
