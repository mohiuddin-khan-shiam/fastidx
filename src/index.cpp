#include "fastidx/index.hpp"
#include "fastidx/query.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <set>
#include <unordered_set>

namespace fastidx {

namespace {

constexpr std::size_t kMaxPreviewBytes = 4096;
constexpr std::uint32_t kMaxDocsLimit = 5'000'000u;
constexpr std::uint32_t kMaxTermsLimit = 20'000'000u;
constexpr std::uint32_t kMaxStringBytes = 16u * 1024u * 1024u;

std::string lower_ascii(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char ch : s) {
        const auto c = static_cast<unsigned char>(ch);
        if (c >= 'A' && c <= 'Z') {
            out.push_back(static_cast<char>(c + ('a' - 'A')));
        } else {
            out.push_back(static_cast<char>(c));
        }
    }
    return out;
}

const std::unordered_set<std::string_view>& default_extensions() {
    static const std::unordered_set<std::string_view> kExts = {
        ".txt", ".md", ".markdown", ".rst", ".log", ".csv",
        ".c", ".h", ".cc", ".cpp", ".cxx", ".hpp", ".hh",
        ".py", ".rs", ".go", ".java", ".kt", ".swift", ".dart",
        ".js", ".jsx", ".ts", ".tsx", ".mjs", ".cjs",
        ".php", ".rb", ".lua", ".r", ".jl", ".scala", ".ex", ".exs",
        ".json", ".yaml", ".yml", ".toml", ".ini", ".xml", ".sql",
        ".sh", ".bash", ".ps1", ".psm1", ".psd1", ".cmake"
    };
    return kExts;
}

bool is_ignored_dirname(std::string_view name) {
    return name == ".git" || name == "build" || name == "node_modules" ||
           name == "__pycache__" || name == ".venv" || name == "target";
}

void write_u32_le(std::string& buf, std::uint32_t v) {
    buf.push_back(static_cast<char>(v & 0xffu));
    buf.push_back(static_cast<char>((v >> 8u) & 0xffu));
    buf.push_back(static_cast<char>((v >> 16u) & 0xffu));
    buf.push_back(static_cast<char>((v >> 24u) & 0xffu));
}

void write_u64_le(std::string& buf, std::uint64_t v) {
    for (unsigned int s = 0; s < 64u; s += 8u) {
        buf.push_back(static_cast<char>((v >> s) & 0xffu));
    }
}

void write_str(std::string& buf, std::string_view s) {
    write_u32_le(buf, static_cast<std::uint32_t>(s.size()));
    buf.append(s.data(), s.size());
}

class ByteReader {
public:
    ByteReader(const char* data, std::size_t size) : data_(data), size_(size) {}

    bool read_u32(std::uint32_t& out) {
        if (size_ - pos_ < 4) {
            return false;
        }
        const auto* p = reinterpret_cast<const std::uint8_t*>(data_ + pos_);
        out = static_cast<std::uint32_t>(p[0]) |
              (static_cast<std::uint32_t>(p[1]) << 8u) |
              (static_cast<std::uint32_t>(p[2]) << 16u) |
              (static_cast<std::uint32_t>(p[3]) << 24u);
        pos_ += 4;
        return true;
    }

    bool read_u64(std::uint64_t& out) {
        if (size_ - pos_ < 8) {
            return false;
        }
        const auto* p = reinterpret_cast<const std::uint8_t*>(data_ + pos_);
        out = 0;
        for (unsigned int i = 0; i < 8u; ++i) {
            out |= static_cast<std::uint64_t>(p[i]) << (i * 8u);
        }
        pos_ += 8;
        return true;
    }

    bool read_str(std::string& out) {
        std::uint32_t len = 0;
        if (!read_u32(len) || len > kMaxStringBytes || size_ - pos_ < len) {
            return false;
        }
        out.assign(data_ + pos_, len);
        pos_ += len;
        return true;
    }

    std::size_t remaining() const noexcept { return size_ - pos_; }

private:
    const char* data_;
    std::size_t size_;
    std::size_t pos_ = 0;
};

const Posting* find_posting(const std::vector<Posting>& plist, std::uint32_t doc_id) {
    auto it = std::lower_bound(
        plist.begin(), plist.end(), doc_id,
        [](const Posting& p, std::uint32_t id) { return p.doc_id < id; });
    if (it != plist.end() && it->doc_id == doc_id) {
        return &(*it);
    }
    return nullptr;
}

bool contains_ci(std::string_view hay, std::string_view needle) {
    if (needle.empty() || needle.size() > hay.size()) {
        return false;
    }
    const std::size_t lim = hay.size() - needle.size();
    for (std::size_t i = 0; i <= lim; ++i) {
        bool ok = true;
        for (std::size_t j = 0; j < needle.size(); ++j) {
            unsigned char a = static_cast<unsigned char>(hay[i + j]);
            unsigned char b = static_cast<unsigned char>(needle[j]);
            if (a >= 'A' && a <= 'Z') a = static_cast<unsigned char>(a + 32);
            if (b >= 'A' && b <= 'Z') b = static_cast<unsigned char>(b + 32);
            if (a != b) {
                ok = false;
                break;
            }
        }
        if (ok) {
            return true;
        }
    }
    return false;
}

std::string collapse_whitespace(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    bool in_ws = false;
    for (char ch : s) {
        const auto c = static_cast<unsigned char>(ch);
        if (c == '\r' || c == '\n' || c == '\t' || c == ' ') {
            if (!in_ws && !out.empty()) {
                out.push_back(' ');
            }
            in_ws = true;
        } else {
            out.push_back(static_cast<char>(c));
            in_ws = false;
        }
    }
    while (!out.empty() && out.back() == ' ') {
        out.pop_back();
    }
    return out;
}

} // namespace

InvertedIndex::InvertedIndex(IndexConfig config)
    : config_(std::move(config)),
      tokenizer_(config_.use_stemming, config_.remove_stopwords) {}

bool InvertedIndex::is_probably_binary(std::string_view sample) {
    const std::size_t check_len = std::min<std::size_t>(sample.size(), 4096);
    for (std::size_t i = 0; i < check_len; ++i) {
        if (sample[i] == '\0') {
            return true;
        }
    }
    return false;
}

bool InvertedIndex::has_allowed_extension(const std::filesystem::path& path,
                                          const std::vector<std::string>& custom_exts) {
    std::string ext = lower_ascii(path.extension().string());
    if (!custom_exts.empty()) {
        for (const auto& allowed : custom_exts) {
            std::string norm = lower_ascii(allowed);
            if (!norm.empty() && norm[0] != '.') {
                norm.insert(norm.begin(), '.');
            }
            if (ext == norm) {
                return true;
            }
        }
        return false;
    }
    return default_extensions().find(ext) != default_extensions().end();
}

std::uint32_t InvertedIndex::add_document(std::string path, std::string_view content) {
    const auto doc_id = static_cast<std::uint32_t>(docs_.size());
    auto tokens = tokenizer_.tokenize(content);

    DocumentInfo info;
    info.id = doc_id;
    info.path = std::move(path);
    info.length = static_cast<std::uint32_t>(tokens.size());
    info.size_bytes = static_cast<std::uint64_t>(content.size());
    info.preview.assign(content.data(), std::min<std::size_t>(content.size(), kMaxPreviewBytes));
    docs_.push_back(std::move(info));

    std::unordered_map<std::string, std::vector<std::uint32_t>> local_terms;
    local_terms.reserve(tokens.size());
    for (auto& tok : tokens) {
        local_terms[tok.term].push_back(tok.position);
    }

    for (auto& [term, positions] : local_terms) {
        Posting p;
        p.doc_id = doc_id;
        p.term_freq = static_cast<std::uint32_t>(positions.size());
        p.positions = std::move(positions);
        postings_[term].push_back(std::move(p));
    }

    total_tokens_ += static_cast<std::uint64_t>(tokens.size());
    total_bytes_ += static_cast<std::uint64_t>(content.size());
    return doc_id;
}

IndexDirReport InvertedIndex::index_directory(const std::filesystem::path& root,
                                              std::string& error_out) {
    IndexDirReport report;
    std::error_code ec;
    if (!std::filesystem::exists(root, ec) || ec) {
        error_out = "directory does not exist: " + root.generic_string();
        return report;
    }
    if (!std::filesystem::is_directory(root, ec) || ec) {
        error_out = "path is not a directory: " + root.generic_string();
        return report;
    }

    std::vector<std::filesystem::path> files;
    std::filesystem::recursive_directory_iterator it(
        root, std::filesystem::directory_options::skip_permission_denied, ec);
    const std::filesystem::recursive_directory_iterator end;

    while (it != end && !ec) {
        const auto& entry = *it;
        std::error_code entry_ec;
        if (entry.is_directory(entry_ec) && !entry_ec) {
            std::string name = entry.path().filename().string();
            if (is_ignored_dirname(name)) {
                it.disable_recursion_pending();
            }
        } else if (entry.is_regular_file(entry_ec) && !entry_ec) {
            files.push_back(entry.path());
        }
        it.increment(ec);
    }

    std::sort(files.begin(), files.end());

    for (const auto& fpath : files) {
        if (!has_allowed_extension(fpath, config_.extensions)) {
            report.skipped_extension++;
            continue;
        }
        std::error_code sz_ec;
        const std::uintmax_t sz = std::filesystem::file_size(fpath, sz_ec);
        if (sz_ec) {
            report.skipped_errors++;
            continue;
        }
        if (sz > config_.max_file_bytes) {
            report.skipped_oversize++;
            continue;
        }

        std::ifstream ifs(fpath, std::ios::binary);
        if (!ifs) {
            report.skipped_errors++;
            continue;
        }
        std::string content;
        content.resize(static_cast<std::size_t>(sz));
        if (sz > 0) {
            ifs.read(content.data(), static_cast<std::streamsize>(sz));
            if (!ifs && !ifs.eof()) {
                report.skipped_errors++;
                continue;
            }
        }
        if (is_probably_binary(content)) {
            report.skipped_binary++;
            continue;
        }

        std::error_code rel_ec;
        auto rel = std::filesystem::relative(fpath, root, rel_ec);
        std::string stored_path = rel_ec ? fpath.generic_string() : rel.generic_string();

        const auto prev_tokens = total_tokens_;
        add_document(std::move(stored_path), content);
        report.indexed_files++;
        report.total_bytes += static_cast<std::uint64_t>(content.size());
        report.total_tokens += (total_tokens_ - prev_tokens);
    }

    return report;
}

bool InvertedIndex::matches_phrase(std::uint32_t doc_id,
                                   const std::vector<std::string>& phrase) const {
    if (phrase.empty()) {
        return false;
    }
    auto first_it = postings_.find(phrase[0]);
    if (first_it == postings_.end()) {
        return false;
    }
    const Posting* first_post = find_posting(first_it->second, doc_id);
    if (!first_post) {
        return false;
    }
    if (phrase.size() == 1) {
        return true;
    }

    std::vector<const Posting*> rest;
    rest.reserve(phrase.size() - 1);
    for (std::size_t i = 1; i < phrase.size(); ++i) {
        auto it = postings_.find(phrase[i]);
        if (it == postings_.end()) {
            return false;
        }
        const Posting* p = find_posting(it->second, doc_id);
        if (!p) {
            return false;
        }
        rest.push_back(p);
    }

    for (std::uint32_t start_pos : first_post->positions) {
        bool all_match = true;
        for (std::size_t i = 0; i < rest.size(); ++i) {
            const std::uint32_t want = start_pos + static_cast<std::uint32_t>(i + 1);
            const auto& pos_vec = rest[i]->positions;
            if (!std::binary_search(pos_vec.begin(), pos_vec.end(), want)) {
                all_match = false;
                break;
            }
        }
        if (all_match) {
            return true;
        }
    }
    return false;
}

std::string InvertedIndex::build_snippet(const DocumentInfo& doc,
                                         const std::vector<std::string>& terms,
                                         const SearchOptions& opts) const {
    std::string text = collapse_whitespace(doc.preview);
    if (text.empty()) {
        return {};
    }

    std::size_t best_pos = 0;
    bool found = false;
    std::string lower_text = lower_ascii(text);

    for (const auto& t : terms) {
        auto pos = lower_text.find(t);
        if (pos != std::string::npos) {
            best_pos = pos;
            found = true;
            break;
        }
    }

    std::size_t win = opts.snippet_chars;
    std::size_t start = 0;
    if (found && best_pos > win / 3) {
        start = best_pos - win / 3;
    }
    if (start > text.size()) {
        start = 0;
    }
    std::size_t end = std::min<std::size_t>(text.size(), start + win);
    std::string slice = text.substr(start, end - start);

    // Highlight matching ASCII words in slice.
    std::string out;
    out.reserve(slice.size() + 32);
    if (start > 0) {
        out.append("...");
    }

    std::size_t i = 0;
    while (i < slice.size()) {
        unsigned char c = static_cast<unsigned char>(slice[i]);
        bool is_alnum = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        if (!is_alnum) {
            out.push_back(static_cast<char>(c));
            ++i;
            continue;
        }
        std::size_t wstart = i;
        while (i < slice.size()) {
            unsigned char ch = static_cast<unsigned char>(slice[i]);
            if ((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z')) {
                ++i;
            } else {
                break;
            }
        }
        std::string_view word(slice.data() + wstart, i - wstart);
        std::string norm = tokenizer_.normalize_term(word);
        bool matched = false;
        if (!norm.empty()) {
            for (const auto& t : terms) {
                if (norm == t || contains_ci(word, t)) {
                    matched = true;
                    break;
                }
            }
        }
        if (matched) {
            if (opts.highlight_ansi) {
                out.append("\033[1;33m");
                out.append(word);
                out.append("\033[0m");
            } else {
                out.append("[[");
                out.append(word);
                out.append("]]");
            }
        } else {
            out.append(word);
        }
    }

    if (end < text.size()) {
        out.append("...");
    }
    return out;
}

std::vector<SearchHit> InvertedIndex::search(std::string_view raw_query,
                                             const SearchOptions& opts) const {
    if (docs_.empty() || opts.top_k == 0) {
        return {};
    }

    ParsedQuery pq = QueryParser::parse(raw_query, tokenizer_, opts.default_op);
    if (pq.empty()) {
        return {};
    }

    // Collect excluded doc IDs.
    std::unordered_set<std::uint32_t> excluded;
    for (const auto& ex : pq.excluded_terms) {
        auto it = postings_.find(ex);
        if (it != postings_.end()) {
            for (const auto& p : it->second) {
                excluded.insert(p.doc_id);
            }
        }
    }

    // Gather all positive scoring terms.
    std::vector<std::string> scoring_terms;
    std::unordered_set<std::string> term_seen;
    auto add_scoring_term = [&](const std::string& t) {
        if (term_seen.insert(t).second) {
            scoring_terms.push_back(t);
        }
    };
    for (const auto& t : pq.required_terms) add_scoring_term(t);
    for (const auto& t : pq.optional_terms) add_scoring_term(t);
    for (const auto& ph : pq.required_phrases) {
        for (const auto& t : ph) add_scoring_term(t);
    }
    for (const auto& ph : pq.optional_phrases) {
        for (const auto& t : ph) add_scoring_term(t);
    }

    // Candidate accumulation via BM25.
    const double N = static_cast<double>(docs_.size());
    const double avgdl = docs_.empty() ? 1.0 : std::max(1.0, static_cast<double>(total_tokens_) / N);

    std::unordered_map<std::uint32_t, double> scores;
    std::unordered_map<std::uint32_t, std::vector<std::string>> doc_terms;

    for (const auto& term : scoring_terms) {
        auto it = postings_.find(term);
        if (it == postings_.end()) {
            continue;
        }
        const auto& plist = it->second;
        const double df = static_cast<double>(plist.size());
        // Lucene-style non-negative BM25 IDF.
        const double idf = std::log(1.0 + (N - df + 0.5) / (df + 0.5));

        for (const auto& p : plist) {
            if (excluded.count(p.doc_id) != 0) {
                continue;
            }
            const double tf = static_cast<double>(p.term_freq);
            const double dl = static_cast<double>(docs_[p.doc_id].length);
            const double denom = tf + opts.k1 * (1.0 - opts.b + opts.b * (dl / avgdl));
            const double term_score = idf * ((tf * (opts.k1 + 1.0)) / denom);
            scores[p.doc_id] += term_score;
            doc_terms[p.doc_id].push_back(term);
        }
    }

    std::vector<SearchHit> hits;
    hits.reserve(scores.size());

    for (const auto& [doc_id, base_score] : scores) {
        bool ok = true;
        // All required terms must appear.
        for (const auto& req : pq.required_terms) {
            auto it = postings_.find(req);
            if (it == postings_.end() || find_posting(it->second, doc_id) == nullptr) {
                ok = false;
                break;
            }
        }
        if (!ok) {
            continue;
        }
        // All required phrases must match consecutively.
        for (const auto& ph : pq.required_phrases) {
            if (!matches_phrase(doc_id, ph)) {
                ok = false;
                break;
            }
        }
        if (!ok) {
            continue;
        }

        // If query has only optional phrases (no optional/required terms), require at least one phrase match.
        double bonus = 0.0;
        bool has_optional_phrase_match = false;
        for (const auto& ph : pq.optional_phrases) {
            if (matches_phrase(doc_id, ph)) {
                has_optional_phrase_match = true;
                bonus += 1.5;
            }
        }
        if (pq.required_terms.empty() && pq.optional_terms.empty() &&
            pq.required_phrases.empty() && !pq.optional_phrases.empty() &&
            !has_optional_phrase_match) {
            continue;
        }

        // Phrase match boost for required phrases too.
        if (!pq.required_phrases.empty()) {
            bonus += 1.0 * static_cast<double>(pq.required_phrases.size());
        }

        SearchHit hit;
        hit.doc_id = doc_id;
        hit.path = docs_[doc_id].path;
        hit.doc_length = docs_[doc_id].length;
        hit.score = base_score + bonus;
        hit.matched_terms = doc_terms[doc_id];
        hit.snippet = build_snippet(docs_[doc_id], hit.matched_terms, opts);
        hits.push_back(std::move(hit));
    }

    std::sort(hits.begin(), hits.end(), [](const SearchHit& a, const SearchHit& b) {
        if (std::fabs(a.score - b.score) > 1e-12) {
            return a.score > b.score;
        }
        return a.path < b.path;
    });

    if (hits.size() > opts.top_k) {
        hits.resize(opts.top_k);
    }
    return hits;
}

bool InvertedIndex::save(const std::filesystem::path& file_path, std::string& error_out) const {
    std::string payload;
    write_u64_le(payload, total_tokens_);
    write_u64_le(payload, total_bytes_);

    write_u32_le(payload, static_cast<std::uint32_t>(docs_.size()));
    for (const auto& doc : docs_) {
        write_u32_le(payload, doc.id);
        write_u32_le(payload, doc.length);
        write_u64_le(payload, doc.size_bytes);
        write_str(payload, doc.path);
        write_str(payload, doc.preview);
    }

    // Sort terms deterministically before serializing.
    std::vector<std::string_view> terms;
    terms.reserve(postings_.size());
    for (const auto& [term, _] : postings_) {
        terms.push_back(term);
    }
    std::sort(terms.begin(), terms.end());

    write_u32_le(payload, static_cast<std::uint32_t>(terms.size()));
    for (const auto& term : terms) {
        const auto& plist = postings_.at(std::string(term));
        write_str(payload, term);
        write_u32_le(payload, static_cast<std::uint32_t>(plist.size()));
        for (const auto& p : plist) {
            write_u32_le(payload, p.doc_id);
            write_u32_le(payload, p.term_freq);
            write_u32_le(payload, static_cast<std::uint32_t>(p.positions.size()));
            for (std::uint32_t pos : p.positions) {
                write_u32_le(payload, pos);
            }
        }
    }

    const std::uint64_t hash = fnv1a_64_update(fnv1a_64_init(), payload.data(), payload.size());
    last_payload_hash_ = hash;

    std::uint32_t flags = 0;
    if (config_.use_stemming) flags |= kFlagStemming;
    if (config_.remove_stopwords) flags |= kFlagStopwords;

    std::string header;
    write_u32_le(header, kIndexMagic);
    write_u32_le(header, kIndexVersion);
    write_u32_le(header, flags);
    write_u64_le(header, hash);
    write_u64_le(header, static_cast<std::uint64_t>(payload.size()));

    std::ofstream ofs(file_path, std::ios::binary | std::ios::trunc);
    if (!ofs) {
        error_out = "cannot open index file for writing: " + file_path.generic_string();
        return false;
    }
    ofs.write(header.data(), static_cast<std::streamsize>(header.size()));
    ofs.write(payload.data(), static_cast<std::streamsize>(payload.size()));
    if (!ofs) {
        error_out = "failed writing index file: " + file_path.generic_string();
        return false;
    }
    return true;
}

bool InvertedIndex::load(const std::filesystem::path& file_path, InvertedIndex& out_index,
                         std::string& error_out) {
    std::ifstream ifs(file_path, std::ios::binary | std::ios::ate);
    if (!ifs) {
        error_out = "cannot open index file: " + file_path.generic_string();
        return false;
    }
    const std::streamoff end_pos = ifs.tellg();
    if (end_pos < 28) {
        error_out = "index file truncated (header too small)";
        return false;
    }
    ifs.seekg(0, std::ios::beg);
    std::string raw(static_cast<std::size_t>(end_pos), '\0');
    ifs.read(raw.data(), end_pos);
    if (!ifs) {
        error_out = "failed reading index file: " + file_path.generic_string();
        return false;
    }

    ByteReader hr(raw.data(), raw.size());
    std::uint32_t magic = 0;
    std::uint32_t version = 0;
    std::uint32_t flags = 0;
    std::uint64_t expected_hash = 0;
    std::uint64_t payload_size = 0;

    if (!hr.read_u32(magic) || !hr.read_u32(version) || !hr.read_u32(flags) ||
        !hr.read_u64(expected_hash) || !hr.read_u64(payload_size)) {
        error_out = "corrupt index header";
        return false;
    }
    if (magic != kIndexMagic) {
        error_out = "invalid index magic header";
        return false;
    }
    if (version != kIndexVersion) {
        error_out = "unsupported index format version";
        return false;
    }
    if (payload_size != hr.remaining()) {
        error_out = "index payload size mismatch (truncated or trailing bytes)";
        return false;
    }

    const char* payload_ptr = raw.data() + 28;
    const std::uint64_t actual_hash =
        fnv1a_64_update(fnv1a_64_init(), payload_ptr, static_cast<std::size_t>(payload_size));
    if (actual_hash != expected_hash) {
        error_out = "index payload checksum mismatch (corrupt file)";
        return false;
    }

    IndexConfig cfg;
    cfg.use_stemming = (flags & kFlagStemming) != 0;
    cfg.remove_stopwords = (flags & kFlagStopwords) != 0;

    InvertedIndex idx(cfg);
    idx.last_payload_hash_ = actual_hash;

    ByteReader pr(payload_ptr, static_cast<std::size_t>(payload_size));
    if (!pr.read_u64(idx.total_tokens_) || !pr.read_u64(idx.total_bytes_)) {
        error_out = "corrupt index totals";
        return false;
    }

    std::uint32_t doc_count = 0;
    if (!pr.read_u32(doc_count) || doc_count > kMaxDocsLimit) {
        error_out = "corrupt document count";
        return false;
    }
    idx.docs_.reserve(doc_count);
    for (std::uint32_t i = 0; i < doc_count; ++i) {
        DocumentInfo doc;
        if (!pr.read_u32(doc.id) || !pr.read_u32(doc.length) || !pr.read_u64(doc.size_bytes) ||
            !pr.read_str(doc.path) || !pr.read_str(doc.preview)) {
            error_out = "corrupt document entry";
            return false;
        }
        idx.docs_.push_back(std::move(doc));
    }

    std::uint32_t term_count = 0;
    if (!pr.read_u32(term_count) || term_count > kMaxTermsLimit) {
        error_out = "corrupt term count";
        return false;
    }
    idx.postings_.reserve(term_count);
    for (std::uint32_t i = 0; i < term_count; ++i) {
        std::string term;
        std::uint32_t plist_len = 0;
        if (!pr.read_str(term) || !pr.read_u32(plist_len) || plist_len > doc_count) {
            error_out = "corrupt dictionary entry";
            return false;
        }
        std::vector<Posting> plist;
        plist.reserve(plist_len);
        for (std::uint32_t j = 0; j < plist_len; ++j) {
            Posting p;
            std::uint32_t pos_len = 0;
            if (!pr.read_u32(p.doc_id) || !pr.read_u32(p.term_freq) || !pr.read_u32(pos_len)) {
                error_out = "corrupt posting entry";
                return false;
            }
            if (p.doc_id >= doc_count || pos_len > pr.remaining() / 4) {
                error_out = "posting bounds violation";
                return false;
            }
            p.positions.resize(pos_len);
            for (std::uint32_t k = 0; k < pos_len; ++k) {
                if (!pr.read_u32(p.positions[k])) {
                    error_out = "corrupt position entry";
                    return false;
                }
            }
            plist.push_back(std::move(p));
        }
        idx.postings_.emplace(std::move(term), std::move(plist));
    }

    if (pr.remaining() != 0) {
        error_out = "unexpected trailing data in index payload";
        return false;
    }

    out_index = std::move(idx);
    return true;
}

IndexStats InvertedIndex::stats() const {
    IndexStats st;
    st.doc_count = docs_.size();
    st.term_count = postings_.size();
    st.total_tokens = total_tokens_;
    st.total_bytes = total_bytes_;
    st.avg_doc_length = docs_.empty()
                            ? 0.0
                            : static_cast<double>(total_tokens_) / static_cast<double>(docs_.size());
    st.format_version = kIndexVersion;
    st.flags = (config_.use_stemming ? kFlagStemming : 0u) |
               (config_.remove_stopwords ? kFlagStopwords : 0u);
    st.payload_fnv1a64 = last_payload_hash_;
    return st;
}

} // namespace fastidx
