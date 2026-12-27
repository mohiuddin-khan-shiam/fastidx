#include "fastidx/query.hpp"

#include <algorithm>
#include <cctype>

namespace fastidx {

namespace {

std::string upper_copy(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char ch : s) {
        const auto c = static_cast<unsigned char>(ch);
        if (c >= 'a' && c <= 'z') {
            out.push_back(static_cast<char>(c - ('a' - 'A')));
        } else {
            out.push_back(static_cast<char>(c));
        }
    }
    return out;
}

void push_unique(std::vector<std::string>& vec, const std::string& val) {
    if (std::find(vec.begin(), vec.end(), val) == vec.end()) {
        vec.push_back(val);
    }
}

} // namespace

ParsedQuery QueryParser::parse(std::string_view raw_query, const Tokenizer& tokenizer,
                               QueryOp default_op) {
    ParsedQuery pq;
    const std::size_t n = raw_query.size();
    std::size_t i = 0;

    bool next_required = (default_op == QueryOp::And);
    bool next_excluded = false;
    bool explicit_op = false;

    while (i < n) {
        while (i < n && std::isspace(static_cast<unsigned char>(raw_query[i]))) {
            ++i;
        }
        if (i >= n) {
            break;
        }

        if (raw_query[i] == '-') {
            next_excluded = true;
            ++i;
            continue;
        }
        if (raw_query[i] == '+') {
            next_required = true;
            explicit_op = true;
            ++i;
            continue;
        }

        if (raw_query[i] == '"') {
            ++i;
            const std::size_t start = i;
            while (i < n && raw_query[i] != '"') {
                ++i;
            }
            std::string_view phrase_text = raw_query.substr(start, i - start);
            if (i < n && raw_query[i] == '"') {
                ++i;
            }
            auto toks = tokenizer.tokenize(phrase_text);
            if (!toks.empty()) {
                std::vector<std::string> terms;
                terms.reserve(toks.size());
                for (auto& t : toks) {
                    terms.push_back(std::move(t.term));
                }
                if (next_required || default_op == QueryOp::And) {
                    pq.required_phrases.push_back(std::move(terms));
                } else {
                    pq.optional_phrases.push_back(std::move(terms));
                }
            }
            next_required = (default_op == QueryOp::And);
            next_excluded = false;
            explicit_op = false;
            continue;
        }

        const std::size_t start = i;
        while (i < n && !std::isspace(static_cast<unsigned char>(raw_query[i])) &&
               raw_query[i] != '"') {
            ++i;
        }
        std::string_view atom = raw_query.substr(start, i - start);
        std::string upper = upper_copy(atom);

        if (upper == "AND") {
            // Promote previous optional term to required if explicit AND appears between terms.
            if (!pq.optional_terms.empty() && !explicit_op) {
                push_unique(pq.required_terms, pq.optional_terms.back());
                pq.optional_terms.pop_back();
            }
            next_required = true;
            explicit_op = true;
            continue;
        }
        if (upper == "OR") {
            next_required = false;
            explicit_op = true;
            continue;
        }
        if (upper == "NOT") {
            next_excluded = true;
            explicit_op = true;
            continue;
        }

        auto toks = tokenizer.tokenize(atom);
        for (const auto& t : toks) {
            if (next_excluded) {
                push_unique(pq.excluded_terms, t.term);
            } else if (next_required || (default_op == QueryOp::And && !explicit_op)) {
                push_unique(pq.required_terms, t.term);
            } else {
                push_unique(pq.optional_terms, t.term);
            }
        }
        next_required = (default_op == QueryOp::And);
        next_excluded = false;
        explicit_op = false;
    }

    return pq;
}

} // namespace fastidx
