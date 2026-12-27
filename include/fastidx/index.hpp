#ifndef FASTIDX_INDEX_HPP
#define FASTIDX_INDEX_HPP

#include "fastidx/tokenizer.hpp"
#include "fastidx/types.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace fastidx {

class InvertedIndex {
public:
    explicit InvertedIndex(IndexConfig config = {});

    std::uint32_t add_document(std::string path, std::string_view content);
    IndexDirReport index_directory(const std::filesystem::path& root, std::string& error_out);

    std::vector<SearchHit> search(std::string_view raw_query, const SearchOptions& opts = {}) const;

    bool save(const std::filesystem::path& file_path, std::string& error_out) const;
    static bool load(const std::filesystem::path& file_path, InvertedIndex& out_index,
                     std::string& error_out);

    IndexStats stats() const;
    const IndexConfig& config() const noexcept { return config_; }
    const Tokenizer& tokenizer() const noexcept { return tokenizer_; }
    const std::vector<DocumentInfo>& documents() const noexcept { return docs_; }

    static bool is_probably_binary(std::string_view sample);
    static bool has_allowed_extension(const std::filesystem::path& path,
                                      const std::vector<std::string>& custom_exts);

private:
    IndexConfig config_;
    Tokenizer tokenizer_;
    std::vector<DocumentInfo> docs_;
    std::unordered_map<std::string, std::vector<Posting>> postings_;
    std::uint64_t total_tokens_ = 0;
    std::uint64_t total_bytes_ = 0;
    mutable std::uint64_t last_payload_hash_ = 0;

    bool matches_phrase(std::uint32_t doc_id, const std::vector<std::string>& phrase) const;
    std::string build_snippet(const DocumentInfo& doc, const std::vector<std::string>& terms,
                              const SearchOptions& opts) const;
};

} // namespace fastidx

#endif // FASTIDX_INDEX_HPP
