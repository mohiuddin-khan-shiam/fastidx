# Security Policy

## Supported Versions

| Version | Supported |
| ------- | --------- |
| `1.0.x` | Yes       |

## Reporting a Vulnerability

If you discover a deserialization flaw, out-of-bounds read, denial-of-service vector, or integer overflow in `fastidx`:

1. **Do not** disclose exploit details in a public issue.
2. Report privately via GitHub Private Vulnerability Reporting (when hosted on GitHub).
3. Include a minimal reproduction corpus or malformed `.idx` file, compiler version, flags, and ASan/UBSan output if available.

## Hardening Practices

- FNV-1a 64-bit checksum verification over every loaded index payload
- Explicit little-endian decoding with strict upper bounds on doc/term/string counts
- Binary-file probing and maximum file size caps during recursive indexing
- CI testing under AddressSanitizer and UndefinedBehaviorSanitizer on Linux
