#ifndef FASTIDX_QUERY_HPP
#define FASTIDX_QUERY_HPP

#include "fastidx/tokenizer.hpp"
#include "fastidx/types.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace fastidx {

struct ParsedQuery {
    std::vector<std::string> required_terms;     // AND terms
    std::vector<std::string> optional_terms;     // OR terms
    std::vector<std::string> excluded_terms;     // NOT / -term
    std::vector<std::vector<std::string>> required_phrases;
    std::vector<std::vector<std::string>> optional_phrases;
    bool empty() const noexcept {
        return required_terms.empty() && optional_terms.empty() &&
               required_phrases.empty() && optional_phrases.empty();
    }
};

class QueryParser {
public:
    static ParsedQuery parse(std::string_view raw_query, const Tokenizer& tokenizer,
                             QueryOp default_op = QueryOp::Or);
};

} // namespace fastidx

#endif // FASTIDX_QUERY_HPP
