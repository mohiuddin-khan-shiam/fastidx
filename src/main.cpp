#include "fastidx/bench.hpp"
#include "fastidx/index.hpp"
#include "fastidx/json.hpp"
#include "fastidx/types.hpp"

#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

using fastidx::ExitCode;

void print_help() {
    std::cout
        << "fastidx " << fastidx::kVersion << " — inverted-index & BM25 search engine CLI (C++20, zero deps)\n"
        << "\n"
        << "Usage:\n"
        << "  fastidx index <dir> -o <index_file> [--no-stem] [--no-stop] [--ext .md,.txt]\n"
        << "  fastidx search <index_file> <query...> [--top K] [--op and|or] [--k1 F] [--b F] [--json] [--no-color]\n"
        << "  fastidx info <index_file> [--json]\n"
        << "  fastidx bench [dir] [--docs N] [--iterations N] [--json]\n"
        << "  fastidx --bench [dir] [--docs N] [--iterations N] [--json]\n"
        << "  fastidx --help | --version\n"
        << "\n"
        << "Exit codes:\n"
        << "  0  ok\n"
        << "  1  usage / invalid arguments\n"
        << "  2  i/o or missing path error\n"
        << "  3  corrupt or invalid index file\n";
}

std::vector<std::string> split_csv(const std::string& s) {
    std::vector<std::string> out;
    std::size_t start = 0;
    while (start <= s.size()) {
        auto comma = s.find(',', start);
        if (comma == std::string::npos) {
            auto part = s.substr(start);
            if (!part.empty()) out.push_back(part);
            break;
        }
        auto part = s.substr(start, comma - start);
        if (!part.empty()) out.push_back(part);
        start = comma + 1;
    }
    return out;
}

bool parse_size(const std::string& s, std::size_t& out) {
    if (s.empty()) return false;
    char* end = nullptr;
    unsigned long long v = std::strtoull(s.c_str(), &end, 10);
    if (end == s.c_str() || *end != '\0') return false;
    out = static_cast<std::size_t>(v);
    return true;
}

bool parse_double(const std::string& s, double& out) {
    if (s.empty()) return false;
    char* end = nullptr;
    double v = std::strtod(s.c_str(), &end);
    if (end == s.c_str() || *end != '\0') return false;
    out = v;
    return true;
}

int cmd_index(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "error: index requires <dir> and -o <index_file>\n";
        return static_cast<int>(ExitCode::Usage);
    }
    std::string dir = argv[2];
    std::string out_file;
    fastidx::IndexConfig cfg;
    bool json = false;

    for (int i = 3; i < argc; ++i) {
        std::string arg = argv[i];
        if ((arg == "-o" || arg == "--output") && i + 1 < argc) {
            out_file = argv[++i];
        } else if (arg == "--no-stem") {
            cfg.use_stemming = false;
        } else if (arg == "--no-stop") {
            cfg.remove_stopwords = false;
        } else if (arg == "--ext" && i + 1 < argc) {
            cfg.extensions = split_csv(argv[++i]);
        } else if (arg == "--json") {
            json = true;
        } else {
            std::cerr << "error: unknown or incomplete option '" << arg << "'\n";
            return static_cast<int>(ExitCode::Usage);
        }
    }

    if (out_file.empty()) {
        std::cerr << "error: -o <index_file> is required\n";
        return static_cast<int>(ExitCode::Usage);
    }

    fastidx::InvertedIndex idx(cfg);
    std::string err;
    auto report = idx.index_directory(dir, err);
    if (!err.empty()) {
        std::cerr << "error: " << err << "\n";
        return static_cast<int>(ExitCode::IoError);
    }
    if (!idx.save(out_file, err)) {
        std::cerr << "error: " << err << "\n";
        return static_cast<int>(ExitCode::IoError);
    }

    auto st = idx.stats();
    if (json) {
        std::cout << "{\"index_file\":" << fastidx::json_escape(out_file)
                  << ",\"indexed_files\":" << report.indexed_files
                  << ",\"unique_terms\":" << st.term_count
                  << ",\"total_tokens\":" << report.total_tokens
                  << ",\"total_bytes\":" << report.total_bytes
                  << ",\"skipped_binary\":" << report.skipped_binary
                  << ",\"skipped_extension\":" << report.skipped_extension
                  << ",\"skipped_oversize\":" << report.skipped_oversize
                  << "}\n";
    } else {
        std::cout << "indexed " << report.indexed_files << " files ("
                  << st.term_count << " unique terms, "
                  << report.total_tokens << " tokens, "
                  << report.total_bytes << " bytes) -> " << out_file << "\n";
        if (report.skipped_binary > 0 || report.skipped_extension > 0 || report.skipped_oversize > 0) {
            std::cout << "skipped: binary=" << report.skipped_binary
                      << " extension=" << report.skipped_extension
                      << " oversize=" << report.skipped_oversize << "\n";
        }
    }
    return static_cast<int>(ExitCode::Ok);
}

int cmd_search(int argc, char** argv) {
    if (argc < 4) {
        std::cerr << "error: search requires <index_file> <query>\n";
        return static_cast<int>(ExitCode::Usage);
    }
    std::string idx_file = argv[2];
    fastidx::SearchOptions opts;
    bool json = false;
    bool no_color = false;
    std::ostringstream qbuf;
    bool first_q = true;

    for (int i = 3; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--top" && i + 1 < argc) {
            if (!parse_size(argv[++i], opts.top_k) || opts.top_k == 0) {
                std::cerr << "error: invalid --top value\n";
                return static_cast<int>(ExitCode::Usage);
            }
        } else if (arg == "--op" && i + 1 < argc) {
            std::string op = argv[++i];
            if (op == "and" || op == "AND") {
                opts.default_op = fastidx::QueryOp::And;
            } else if (op == "or" || op == "OR") {
                opts.default_op = fastidx::QueryOp::Or;
            } else {
                std::cerr << "error: --op must be 'and' or 'or'\n";
                return static_cast<int>(ExitCode::Usage);
            }
        } else if (arg == "--k1" && i + 1 < argc) {
            if (!parse_double(argv[++i], opts.k1) || opts.k1 < 0.0) {
                std::cerr << "error: invalid --k1 value\n";
                return static_cast<int>(ExitCode::Usage);
            }
        } else if (arg == "--b" && i + 1 < argc) {
            if (!parse_double(argv[++i], opts.b) || opts.b < 0.0 || opts.b > 1.0) {
                std::cerr << "error: invalid --b value (expected 0..1)\n";
                return static_cast<int>(ExitCode::Usage);
            }
        } else if (arg == "--json") {
            json = true;
        } else if (arg == "--no-color") {
            no_color = true;
        } else {
            if (!first_q) qbuf << ' ';
            qbuf << arg;
            first_q = false;
        }
    }

    opts.highlight_ansi = (!json && !no_color);
    const std::string query = qbuf.str();

    fastidx::InvertedIndex idx;
    std::string err;
    if (!fastidx::InvertedIndex::load(idx_file, idx, err)) {
        std::cerr << "error: " << err << "\n";
        if (err.find("cannot open") != std::string::npos) {
            return static_cast<int>(ExitCode::IoError);
        }
        return static_cast<int>(ExitCode::CorruptIndex);
    }

    auto hits = idx.search(query, opts);
    if (json) {
        std::cout << "{\"query\":" << fastidx::json_escape(query)
                  << ",\"hit_count\":" << hits.size() << ",\"hits\":[";
        for (std::size_t i = 0; i < hits.size(); ++i) {
            if (i > 0) std::cout << ',';
            std::cout << std::fixed << std::setprecision(4)
                      << "{\"rank\":" << (i + 1)
                      << ",\"path\":" << fastidx::json_escape(hits[i].path)
                      << ",\"score\":" << hits[i].score
                      << ",\"doc_length\":" << hits[i].doc_length
                      << ",\"snippet\":" << fastidx::json_escape(hits[i].snippet)
                      << "}";
        }
        std::cout << "]}\n";
    } else {
        if (hits.empty()) {
            std::cout << "no results for query: " << query << "\n";
            return static_cast<int>(ExitCode::Ok);
        }
        std::cout << std::fixed << std::setprecision(4);
        for (std::size_t i = 0; i < hits.size(); ++i) {
            std::cout << (i + 1) << ". " << hits[i].path
                      << "  (score=" << hits[i].score << ", len=" << hits[i].doc_length << ")\n"
                      << "   " << hits[i].snippet << "\n";
        }
    }
    return static_cast<int>(ExitCode::Ok);
}

int cmd_info(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "error: info requires <index_file>\n";
        return static_cast<int>(ExitCode::Usage);
    }
    std::string idx_file = argv[2];
    bool json = false;
    for (int i = 3; i < argc; ++i) {
        if (std::string(argv[i]) == "--json") {
            json = true;
        } else {
            std::cerr << "error: unknown option '" << argv[i] << "'\n";
            return static_cast<int>(ExitCode::Usage);
        }
    }

    fastidx::InvertedIndex idx;
    std::string err;
    if (!fastidx::InvertedIndex::load(idx_file, idx, err)) {
        std::cerr << "error: " << err << "\n";
        if (err.find("cannot open") != std::string::npos) {
            return static_cast<int>(ExitCode::IoError);
        }
        return static_cast<int>(ExitCode::CorruptIndex);
    }

    auto st = idx.stats();
    std::ostringstream hex;
    hex << std::hex << std::setw(16) << std::setfill('0') << st.payload_fnv1a64;

    if (json) {
        std::cout << std::fixed << std::setprecision(2)
                  << "{\"index_file\":" << fastidx::json_escape(idx_file)
                  << ",\"format_version\":" << st.format_version
                  << ",\"docs\":" << st.doc_count
                  << ",\"terms\":" << st.term_count
                  << ",\"total_tokens\":" << st.total_tokens
                  << ",\"total_bytes\":" << st.total_bytes
                  << ",\"avg_doc_length\":" << st.avg_doc_length
                  << ",\"stemming\":" << ((st.flags & fastidx::kFlagStemming) ? "true" : "false")
                  << ",\"stopwords\":" << ((st.flags & fastidx::kFlagStopwords) ? "true" : "false")
                  << ",\"checksum_fnv1a64\":" << fastidx::json_escape(hex.str())
                  << "}\n";
    } else {
        std::cout << std::fixed << std::setprecision(2)
                  << "index_file: " << idx_file << "\n"
                  << "format_version: " << st.format_version << "\n"
                  << "docs: " << st.doc_count << "\n"
                  << "terms: " << st.term_count << "\n"
                  << "total_tokens: " << st.total_tokens << "\n"
                  << "total_bytes: " << st.total_bytes << "\n"
                  << "avg_doc_length: " << st.avg_doc_length << "\n"
                  << "stemming: " << ((st.flags & fastidx::kFlagStemming) ? "on" : "off") << "\n"
                  << "stopwords: " << ((st.flags & fastidx::kFlagStopwords) ? "on" : "off") << "\n"
                  << "checksum_fnv1a64: " << hex.str() << " (verified)\n";
    }
    return static_cast<int>(ExitCode::Ok);
}

int cmd_bench(int argc, char** argv) {
    std::string dir;
    std::size_t doc_count = 500;
    std::size_t iterations = 200;
    bool json = false;

    for (int i = 2; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--docs" && i + 1 < argc) {
            if (!parse_size(argv[++i], doc_count) || doc_count == 0) {
                std::cerr << "error: invalid --docs value\n";
                return static_cast<int>(ExitCode::Usage);
            }
        } else if (arg == "--iterations" && i + 1 < argc) {
            if (!parse_size(argv[++i], iterations) || iterations == 0) {
                std::cerr << "error: invalid --iterations value\n";
                return static_cast<int>(ExitCode::Usage);
            }
        } else if (arg == "--json") {
            json = true;
        } else if (!arg.empty() && arg[0] != '-') {
            dir = arg;
        } else {
            std::cerr << "error: unknown option '" << arg << "'\n";
            return static_cast<int>(ExitCode::Usage);
        }
    }

    std::string err;
    fastidx::BenchStats bs = dir.empty()
                                 ? fastidx::run_synthetic_benchmark(doc_count, iterations, err)
                                 : fastidx::run_directory_benchmark(dir, iterations, err);
    if (!err.empty()) {
        std::cerr << "error: " << err << "\n";
        return static_cast<int>(ExitCode::IoError);
    }

    if (json) {
        std::cout << std::fixed << std::setprecision(2)
                  << "{\"corpus\":" << fastidx::json_escape(bs.corpus_label)
                  << ",\"docs\":" << bs.doc_count
                  << ",\"terms\":" << bs.term_count
                  << ",\"total_bytes\":" << bs.total_bytes
                  << ",\"total_tokens\":" << bs.total_tokens
                  << ",\"index_ms\":" << bs.index_ms
                  << ",\"docs_per_sec\":" << bs.docs_per_sec
                  << ",\"mb_per_sec\":" << bs.mb_per_sec
                  << ",\"tokens_per_sec\":" << bs.tokens_per_sec
                  << ",\"index_file_bytes\":" << bs.index_file_bytes
                  << ",\"save_ms\":" << bs.save_ms
                  << ",\"load_ms\":" << bs.load_ms
                  << ",\"query_iterations\":" << bs.query_iterations
                  << ",\"query_avg_us\":" << bs.query_avg_us
                  << ",\"query_p50_us\":" << bs.query_p50_us
                  << ",\"query_p95_us\":" << bs.query_p95_us
                  << "}\n";
    } else {
        std::cout << std::fixed << std::setprecision(2)
                  << "benchmark corpus: " << bs.corpus_label << "\n"
                  << "docs: " << bs.doc_count << "  terms: " << bs.term_count
                  << "  tokens: " << bs.total_tokens << "  bytes: " << bs.total_bytes << "\n"
                  << "index: " << bs.index_ms << " ms (" << bs.docs_per_sec << " docs/s, "
                  << bs.mb_per_sec << " MB/s, " << bs.tokens_per_sec << " tok/s)\n"
                  << "persist: save=" << bs.save_ms << " ms  load=" << bs.load_ms
                  << " ms  file=" << bs.index_file_bytes << " bytes\n"
                  << "queries (" << bs.query_iterations << " runs): avg=" << bs.query_avg_us
                  << " us  p50=" << bs.query_p50_us << " us  p95=" << bs.query_p95_us << " us\n";
    }
    return static_cast<int>(ExitCode::Ok);
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        print_help();
        return static_cast<int>(ExitCode::Usage);
    }

    std::string cmd = argv[1];
    if (cmd == "-h" || cmd == "--help") {
        print_help();
        return static_cast<int>(ExitCode::Ok);
    }
    if (cmd == "-V" || cmd == "--version") {
        std::cout << "fastidx " << fastidx::kVersion << "\n";
        return static_cast<int>(ExitCode::Ok);
    }
    if (cmd == "index") {
        return cmd_index(argc, argv);
    }
    if (cmd == "search") {
        return cmd_search(argc, argv);
    }
    if (cmd == "info") {
        return cmd_info(argc, argv);
    }
    if (cmd == "bench" || cmd == "--bench") {
        return cmd_bench(argc, argv);
    }

    std::cerr << "error: unknown command '" << cmd << "'\n";
    return static_cast<int>(ExitCode::Usage);
}
