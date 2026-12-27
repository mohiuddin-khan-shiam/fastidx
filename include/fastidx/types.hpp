#ifndef FASTIDX_TYPES_HPP
#define FASTIDX_TYPES_HPP

#include <cstdint>
#include <string>
#include <vector>

namespace fastidx {

inline constexpr const char* kVersion = "1.0.0";
inline constexpr uint32_t kIndexMagic = 0x58444946u; // "FIDX" little-endian
inline constexpr uint32_t kIndexVersion = 1u;

inline constexpr uint32_t kFlagStemming = 1u << 0;
inline constexpr uint32_t kFlagStopwords = 1u << 1;

enum class ExitCode : int {
    Ok = 0,
    Usage = 1,
    IoError = 2,
    CorruptIndex = 3
};

enum class QueryOp {
    Or,
    And
};

struct IndexConfig {
    bool use_stemming = true;
    bool remove_stopwords = true;
    std::uint64_t max_file_bytes = 16ull * 1024ull * 1024ull;
    std::vector<std::string> extensions; // empty = default allowlist
};

struct Token {
    std::string term;
    std::uint32_t position = 0;
    std::uint32_t byte_offset = 0;
    std::uint32_t byte_length = 0;
};

struct DocumentInfo {
    std::uint32_t id = 0;
    std::string path;
    std::uint32_t length = 0;       // indexed token count
    std::uint64_t size_bytes = 0;
    std::string preview;            // truncated raw text for snippets
};

struct Posting {
    std::uint32_t doc_id = 0;
    std::uint32_t term_freq = 0;
    std::vector<std::uint32_t> positions;
};

struct SearchOptions {
    std::size_t top_k = 10;
    QueryOp default_op = QueryOp::Or;
    double k1 = 1.2;
    double b = 0.75;
    std::size_t snippet_chars = 160;
    bool highlight_ansi = false;
};

struct SearchHit {
    std::uint32_t doc_id = 0;
    std::string path;
    double score = 0.0;
    std::uint32_t doc_length = 0;
    std::string snippet;
    std::vector<std::string> matched_terms;
};

struct IndexStats {
    std::size_t doc_count = 0;
    std::size_t term_count = 0;
    std::uint64_t total_tokens = 0;
    std::uint64_t total_bytes = 0;
    double avg_doc_length = 0.0;
    std::uint32_t format_version = kIndexVersion;
    std::uint32_t flags = 0;
    std::uint64_t payload_fnv1a64 = 0;
};

struct IndexDirReport {
    std::size_t indexed_files = 0;
    std::size_t skipped_binary = 0;
    std::size_t skipped_extension = 0;
    std::size_t skipped_oversize = 0;
    std::size_t skipped_errors = 0;
    std::uint64_t total_bytes = 0;
    std::uint64_t total_tokens = 0;
};

struct BenchStats {
    std::string corpus_label;
    std::size_t doc_count = 0;
    std::size_t term_count = 0;
    std::uint64_t total_bytes = 0;
    std::uint64_t total_tokens = 0;
    double index_ms = 0.0;
    double docs_per_sec = 0.0;
    double mb_per_sec = 0.0;
    double tokens_per_sec = 0.0;
    std::uint64_t index_file_bytes = 0;
    double save_ms = 0.0;
    double load_ms = 0.0;
    std::size_t query_iterations = 0;
    double query_avg_us = 0.0;
    double query_p50_us = 0.0;
    double query_p95_us = 0.0;
};

inline std::uint64_t fnv1a_64_init() noexcept {
    return 0xcbf29ce484222325ull;
}

inline std::uint64_t fnv1a_64_update(std::uint64_t h, const void* data, std::size_t len) noexcept {
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    constexpr std::uint64_t kPrime = 0x100000001b3ull;
    for (std::size_t i = 0; i < len; ++i) {
        h ^= static_cast<std::uint64_t>(bytes[i]);
        h *= kPrime;
    }
    return h;
}

} // namespace fastidx

#endif // FASTIDX_TYPES_HPP
