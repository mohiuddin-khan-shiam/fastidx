#ifndef FASTIDX_TOKENIZER_HPP
#define FASTIDX_TOKENIZER_HPP

#include "fastidx/types.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace fastidx {

class Tokenizer {
public:
    explicit Tokenizer(bool use_stemming = true, bool remove_stopwords = true);

    std::vector<Token> tokenize(std::string_view text) const;
    std::string normalize_term(std::string_view raw) const;

    static bool is_stopword(std::string_view lower_word);
    static std::string stem(std::string_view lower_word);

    bool use_stemming() const noexcept { return use_stemming_; }
    bool remove_stopwords() const noexcept { return remove_stopwords_; }

private:
    bool use_stemming_;
    bool remove_stopwords_;
};

} // namespace fastidx

#endif // FASTIDX_TOKENIZER_HPP
