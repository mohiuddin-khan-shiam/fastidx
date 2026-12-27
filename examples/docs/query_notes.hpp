// Sample C++20 query engine notes for fastidx indexing demo.
// Covers latency percentiles (p50, p95), cache locality, and zero external deps.

#include <string_view>

namespace demo {
constexpr std::string_view kEngineName = "fastidx";
constexpr double kDefaultK1 = 1.2;
constexpr double kDefaultB = 0.75;
// Latency stays low because postings lists are sorted by doc_id for binary search.
} // namespace demo
