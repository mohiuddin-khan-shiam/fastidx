#include "fastidx/tokenizer.hpp"

#include <unordered_set>

namespace fastidx {

namespace {

inline bool is_ascii_alnum(unsigned char c) noexcept {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

inline char ascii_lower(unsigned char c) noexcept {
    if (c >= 'A' && c <= 'Z') {
        return static_cast<char>(c + ('a' - 'A'));
    }
    return static_cast<char>(c);
}

const std::unordered_set<std::string_view>& stopwords() {
    static const std::unordered_set<std::string_view> kWords = {
        "a", "an", "and", "are", "as", "at", "be", "but", "by", "for", "from", "has", "have",
        "he", "in", "is", "it", "its", "of", "on", "or", "that", "the", "this", "to", "was",
        "were", "will", "with", "not", "can", "into", "their", "there", "these", "those",
        "than", "then", "them", "they", "which", "when", "where", "while", "who", "would",
        "could", "should", "been", "being", "about", "also", "such", "more", "most", "only"
    };
    return kWords;
}

bool ends_with(std::string_view s, std::string_view suffix) noexcept {
    return s.size() >= suffix.size() &&
           s.substr(s.size() - suffix.size()) == suffix;
}

} // namespace

Tokenizer::Tokenizer(bool use_stemming, bool remove_stopwords)
    : use_stemming_(use_stemming), remove_stopwords_(remove_stopwords) {}

bool Tokenizer::is_stopword(std::string_view lower_word) {
    return stopwords().find(lower_word) != stopwords().end();
}

std::string Tokenizer::stem(std::string_view lower_word) {
    std::string w(lower_word);
    if (w.size() <= 3) {
        return w;
    }

    // Lightweight deterministic English suffix stemmer (preserves stem >= 3 chars).
    if (ends_with(w, "ies") && w.size() > 4) {
        w.replace(w.size() - 3, 3, "y");
        return w;
    }
    if (ends_with(w, "sses") && w.size() > 5) {
        w.resize(w.size() - 2);
        return w;
    }
    if (ends_with(w, "ization") && w.size() > 9) {
        w.replace(w.size() - 7, 7, "ize");
        return w;
    }
    if (ends_with(w, "tion") && w.size() > 6) {
        w.resize(w.size() - 3);
        return w;
    }
    if (ends_with(w, "ment") && w.size() > 6) {
        w.resize(w.size() - 4);
        return w;
    }
    if (ends_with(w, "ness") && w.size() > 6) {
        w.resize(w.size() - 4);
        return w;
    }
    if (ends_with(w, "ing") && w.size() > 5) {
        w.resize(w.size() - 3);
        if (w.size() >= 4 && w[w.size() - 1] == w[w.size() - 2] &&
            w[w.size() - 1] != 'l' && w[w.size() - 1] != 's' && w[w.size() - 1] != 'z') {
            w.pop_back();
        }
        return w;
    }
    if (ends_with(w, "ed") && w.size() > 4) {
        w.resize(w.size() - 2);
        if (w.size() >= 4 && w[w.size() - 1] == w[w.size() - 2] &&
            w[w.size() - 1] != 'l' && w[w.size() - 1] != 's' && w[w.size() - 1] != 'z') {
            w.pop_back();
        }
        return w;
    }
    if (ends_with(w, "ly") && w.size() > 4) {
        w.resize(w.size() - 2);
        return w;
    }
    if (ends_with(w, "er") && w.size() > 4) {
        w.resize(w.size() - 2);
        return w;
    }
    if (ends_with(w, "es") && w.size() > 4) {
        char prev = w[w.size() - 3];
        if (prev == 's' || prev == 'x' || prev == 'z' || prev == 'h') {
            w.resize(w.size() - 2);
            return w;
        }
    }
    if (w.back() == 's' && w.size() > 3 && w[w.size() - 2] != 's') {
        w.pop_back();
        return w;
    }
    return w;
}

std::string Tokenizer::normalize_term(std::string_view raw) const {
    std::string lower;
    lower.reserve(raw.size());
    for (char ch : raw) {
        const auto c = static_cast<unsigned char>(ch);
        if (is_ascii_alnum(c)) {
            lower.push_back(ascii_lower(c));
        }
    }
    if (lower.empty()) {
        return {};
    }
    if (remove_stopwords_ && is_stopword(lower)) {
        return {};
    }
    if (use_stemming_) {
        return stem(lower);
    }
    return lower;
}

std::vector<Token> Tokenizer::tokenize(std::string_view text) const {
    std::vector<Token> tokens;
    const std::size_t n = text.size();
    std::size_t i = 0;
    std::uint32_t pos = 0;

    while (i < n) {
        while (i < n && !is_ascii_alnum(static_cast<unsigned char>(text[i]))) {
            ++i;
        }
        if (i >= n) {
            break;
        }
        const std::size_t start = i;
        std::string lower;
        while (i < n && is_ascii_alnum(static_cast<unsigned char>(text[i]))) {
            lower.push_back(ascii_lower(static_cast<unsigned char>(text[i])));
            ++i;
        }
        const std::size_t len = i - start;

        // Always advance position for non-stopword tokens; stopwords are filtered out.
        if (remove_stopwords_ && is_stopword(lower)) {
            continue;
        }
        std::string term = use_stemming_ ? stem(lower) : std::move(lower);
        if (!term.empty()) {
            Token tok;
            tok.term = std::move(term);
            tok.position = pos++;
            tok.byte_offset = static_cast<std::uint32_t>(start);
            tok.byte_length = static_cast<std::uint32_t>(len);
            tokens.push_back(std::move(tok));
        }
    }

    return tokens;
}

} // namespace fastidx
