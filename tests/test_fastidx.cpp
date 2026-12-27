#include "fastidx/bench.hpp"
#include "fastidx/index.hpp"
#include "fastidx/json.hpp"
#include "fastidx/query.hpp"
#include "fastidx/tokenizer.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace {

int g_passed = 0;
int g_failed = 0;

#define CHECK(expr)                                                                     \
    do {                                                                                \
        if (!(expr)) {                                                                  \
            std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << ": " #expr "\n";     \
            ++g_failed;                                                                 \
            return;                                                                     \
        }                                                                               \
    } while (0)

void test_tokenizer_stopwords_stemmer() {
    fastidx::Tokenizer tok(true, true);
    auto tokens = tok.tokenize("The quick brown foxes are jumping over the lazy dogs!");
    CHECK(tokens.size() == 7);
    CHECK(tokens[0].term == "quick");
    CHECK(tokens[0].position == 0);
    CHECK(tokens[2].term == "fox");
    CHECK(tokens[3].term == "jump");
    CHECK(tokens[4].term == "over");
    CHECK(tokens[6].term == "dog");
    CHECK(tokens[6].position == 6);

    fastidx::Tokenizer raw(false, false);
    auto raw_tokens = raw.tokenize("The Indexing Engine");
    CHECK(raw_tokens.size() == 3);
    CHECK(raw_tokens[0].term == "the");
    CHECK(raw_tokens[1].term == "indexing");
    CHECK(raw_tokens[2].term == "engine");

    CHECK(fastidx::Tokenizer::stem("studies") == "study");
    CHECK(fastidx::Tokenizer::stem("running") == "run");
    CHECK(fastidx::Tokenizer::stem("stopped") == "stop");
    ++g_passed;
}

void test_bm25_ranking_order() {
    fastidx::InvertedIndex idx;
    idx.add_document("low.md", "systems notes with database once and filler filler filler filler");
    idx.add_document("high.md", "database database database query planner database tuning");
    idx.add_document("other.md", "networking sockets tcp tls handshake latency");

    auto hits = idx.search("database");
    CHECK(hits.size() == 2);
    CHECK(hits[0].path == "high.md");
    CHECK(hits[1].path == "low.md");
    CHECK(hits[0].score > hits[1].score);
    CHECK(hits[0].snippet.find("[[database]]") != std::string::npos);

    // Rare term should boost score more than common term.
    idx.add_document("rare.md", "compaction systems notes");
    auto multi = idx.search("systems compaction");
    CHECK(!multi.empty());
    CHECK(multi[0].path == "rare.md");
    ++g_passed;
}

void test_boolean_and_phrase_queries() {
    fastidx::InvertedIndex idx;
    idx.add_document("a.md", "inverted index enables fast full text search");
    idx.add_document("b.md", "index structure inverted order is different");
    idx.add_document("c.md", "inverted index legacy deprecated engine");

    // Exact phrase must match a.md and c.md, NOT b.md.
    auto phrase_hits = idx.search("\"inverted index\"");
    CHECK(phrase_hits.size() == 2);
    for (const auto& h : phrase_hits) {
        CHECK(h.path != "b.md");
    }

    // Exclusion (-legacy) must filter out c.md.
    auto excl_hits = idx.search("\"inverted index\" -legacy");
    CHECK(excl_hits.size() == 1);
    CHECK(excl_hits[0].path == "a.md");

    // AND mode requires both terms.
    fastidx::SearchOptions and_opts;
    and_opts.default_op = fastidx::QueryOp::And;
    auto and_hits = idx.search("inverted search", and_opts);
    CHECK(and_hits.size() == 1);
    CHECK(and_hits[0].path == "a.md");

    // Explicit AND keyword in OR mode.
    auto exp_and = idx.search("inverted AND legacy");
    CHECK(exp_and.size() == 1);
    CHECK(exp_and[0].path == "c.md");
    ++g_passed;
}

void test_index_roundtrip_and_corruption() {
    const auto tmp = std::filesystem::temp_directory_path() / "fastidx_test_rt.idx";
    std::error_code ec;
    std::filesystem::remove(tmp, ec);

    fastidx::InvertedIndex orig;
    orig.add_document("doc1.md", "portable C++20 inverted index search engine");
    orig.add_document("doc2.md", "BM25 ranking with compact binary persistence");

    std::string err;
    CHECK(orig.save(tmp, err));

    fastidx::InvertedIndex loaded;
    CHECK(fastidx::InvertedIndex::load(tmp, loaded, err));
    CHECK(loaded.stats().doc_count == orig.stats().doc_count);
    CHECK(loaded.stats().term_count == orig.stats().term_count);
    CHECK(loaded.stats().total_tokens == orig.stats().total_tokens);

    auto h1 = orig.search("binary persistence");
    auto h2 = loaded.search("binary persistence");
    CHECK(h1.size() == h2.size() && h1.size() == 1);
    CHECK(h1[0].path == h2[0].path);
    CHECK(std::fabs(h1[0].score - h2[0].score) < 1e-12);

    // Flip a byte in the payload -> checksum must fail.
    {
        std::fstream fs(tmp, std::ios::in | std::ios::out | std::ios::binary);
        CHECK(fs.is_open());
        fs.seekg(32, std::ios::beg);
        char b = 0;
        fs.read(&b, 1);
        b = static_cast<char>(b ^ 0x55);
        fs.seekp(32, std::ios::beg);
        fs.write(&b, 1);
    }
    fastidx::InvertedIndex bad;
    CHECK(!fastidx::InvertedIndex::load(tmp, bad, err));
    CHECK(err.find("checksum") != std::string::npos);

    // Wrong magic header.
    {
        std::ofstream ofs(tmp, std::ios::binary | std::ios::trunc);
        ofs << "NOT_AN_INDEX_FILE_0123456789ABCDEF";
    }
    CHECK(!fastidx::InvertedIndex::load(tmp, bad, err));
    CHECK(err.find("magic") != std::string::npos);

    // Truncated file.
    {
        std::ofstream ofs(tmp, std::ios::binary | std::ios::trunc);
        ofs << "FIDX";
    }
    CHECK(!fastidx::InvertedIndex::load(tmp, bad, err));
    CHECK(err.find("truncated") != std::string::npos);

    std::filesystem::remove(tmp, ec);
    ++g_passed;
}

void test_edge_queries_and_fs_handling() {
    fastidx::InvertedIndex empty_idx;
    CHECK(empty_idx.search("anything").empty());

    empty_idx.add_document("d.txt", "alpha beta gamma");
    CHECK(empty_idx.search("").empty());
    CHECK(empty_idx.search("   ").empty());
    CHECK(empty_idx.search("!!! ???").empty());
    CHECK(empty_idx.search("the and or").empty()); // stopwords only

    // Missing directory returns error message.
    std::string err;
    empty_idx.index_directory("this/directory/definitely/does/not/exist", err);
    CHECK(!err.empty());

    // Binary file detection and directory skipping.
    const auto tmpdir = std::filesystem::temp_directory_path() / "fastidx_test_dir";
    std::error_code ec;
    std::filesystem::remove_all(tmpdir, ec);
    std::filesystem::create_directories(tmpdir / "sub", ec);
    std::filesystem::create_directories(tmpdir / "build", ec);

    {
        std::ofstream(tmpdir / "good.md") << "hello search engine";
        std::ofstream(tmpdir / "sub" / "nested.txt") << "nested document search";
        std::ofstream(tmpdir / "build" / "ignored.txt") << "should not be indexed";
        std::ofstream(tmpdir / "skip.bin", std::ios::binary) << "binary";
        std::ofstream bin_txt(tmpdir / "has_nul.txt", std::ios::binary);
        const char buf[] = {'a', 'b', '\0', 'c', 'd'};
        bin_txt.write(buf, sizeof(buf));
    }

    fastidx::InvertedIndex dir_idx;
    err.clear();
    auto rep = dir_idx.index_directory(tmpdir, err);
    CHECK(err.empty());
    CHECK(rep.indexed_files == 2);
    CHECK(rep.skipped_binary == 1);
    CHECK(rep.skipped_extension == 1);

    std::filesystem::remove_all(tmpdir, ec);
    ++g_passed;
}

void test_json_escape_and_bench() {
    CHECK(fastidx::json_escape("a\"b\\c\nd\te") == "\"a\\\"b\\\\c\\nd\\te\"");

    std::string err;
    auto bs = fastidx::run_synthetic_benchmark(40, 20, err);
    CHECK(err.empty());
    CHECK(bs.doc_count == 40);
    CHECK(bs.term_count > 0);
    CHECK(bs.index_file_bytes > 28);
    CHECK(bs.query_iterations == 20);
    ++g_passed;
}

} // namespace

int main() {
    test_tokenizer_stopwords_stemmer();
    test_bm25_ranking_order();
    test_boolean_and_phrase_queries();
    test_index_roundtrip_and_corruption();
    test_edge_queries_and_fs_handling();
    test_json_escape_and_bench();

    std::cout << "fastidx unit tests: " << g_passed << " passed, " << g_failed << " failed\n";
    return (g_failed == 0) ? 0 : 1;
}
