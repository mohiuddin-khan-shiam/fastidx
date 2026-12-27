#include "fastidx/bench.hpp"
#include "fastidx/index.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <numeric>
#include <sstream>
#include <vector>

namespace fastidx {

namespace {

using Clock = std::chrono::steady_clock;

double ms_since(Clock::time_point start, Clock::time_point end) {
    return std::chrono::duration<double, std::milli>(end - start).count();
}

double us_since(Clock::time_point start, Clock::time_point end) {
    return std::chrono::duration<double, std::micro>(end - start).count();
}

void measure_save_load_and_queries(const InvertedIndex& idx, const std::string& label,
                                   double index_ms, std::size_t query_iterations,
                                   BenchStats& out, std::string& error_out) {
    const auto st = idx.stats();
    out.corpus_label = label;
    out.doc_count = st.doc_count;
    out.term_count = st.term_count;
    out.total_bytes = st.total_bytes;
    out.total_tokens = st.total_tokens;
    out.index_ms = index_ms;
    const double index_s = std::max(1e-9, index_ms / 1000.0);
    out.docs_per_sec = static_cast<double>(st.doc_count) / index_s;
    out.mb_per_sec = (static_cast<double>(st.total_bytes) / (1024.0 * 1024.0)) / index_s;
    out.tokens_per_sec = static_cast<double>(st.total_tokens) / index_s;

    const auto tmp_idx = std::filesystem::temp_directory_path() / "fastidx_bench_tmp.idx";
    const auto t_save0 = Clock::now();
    if (!idx.save(tmp_idx, error_out)) {
        return;
    }
    const auto t_save1 = Clock::now();
    out.save_ms = ms_since(t_save0, t_save1);

    std::error_code ec;
    out.index_file_bytes = static_cast<std::uint64_t>(std::filesystem::file_size(tmp_idx, ec));

    InvertedIndex loaded;
    const auto t_load0 = Clock::now();
    if (!InvertedIndex::load(tmp_idx, loaded, error_out)) {
        std::filesystem::remove(tmp_idx, ec);
        return;
    }
    const auto t_load1 = Clock::now();
    out.load_ms = ms_since(t_load0, t_load1);
    std::filesystem::remove(tmp_idx, ec);

    const std::array<const char*, 5> queries = {
        "inverted index bm25",
        "\"memory safety\" streaming",
        "latency AND throughput",
        "database storage compaction",
        "cache eviction -legacy"
    };

    const std::size_t iters = std::max<std::size_t>(1, query_iterations);
    std::vector<double> lat_us;
    lat_us.reserve(iters);

    SearchOptions sopts;
    sopts.top_k = 10;

    for (std::size_t i = 0; i < iters; ++i) {
        const auto q = queries[i % queries.size()];
        const auto q0 = Clock::now();
        volatile std::size_t sink = loaded.search(q, sopts).size();
        (void)sink;
        const auto q1 = Clock::now();
        lat_us.push_back(us_since(q0, q1));
    }

    std::sort(lat_us.begin(), lat_us.end());
    out.query_iterations = iters;
    out.query_avg_us = std::accumulate(lat_us.begin(), lat_us.end(), 0.0) / static_cast<double>(iters);
    out.query_p50_us = lat_us[iters / 2];
    const std::size_t p95_idx = std::min(iters - 1, (iters * 95) / 100);
    out.query_p95_us = lat_us[p95_idx];
}

std::string synthetic_doc(std::size_t i) {
    static const std::array<const char*, 12> kVocab = {
        "inverted", "index", "bm25", "ranking", "latency", "throughput",
        "streaming", "database", "storage", "compaction", "cache", "eviction"
    };
    static const std::array<const char*, 6> kExtras = {
        "memory safety", "zero allocation", "binary serialization",
        "query parser", "token stream", "hash checksum"
    };
    std::ostringstream oss;
    oss << "# Document " << i << "\n";
    oss << "System benchmark covering " << kExtras[i % kExtras.size()] << " and "
        << kVocab[i % kVocab.size()] << ".\n";
    for (std::size_t k = 0; k < 20; ++k) {
        oss << kVocab[(i * 7 + k * 3) % kVocab.size()] << ' ';
        if ((k + 1) % 10 == 0) {
            oss << "\n";
        }
    }
    if (i % 9 == 0) {
        oss << "legacy fallback path disabled during compaction.\n";
    }
    return oss.str();
}

} // namespace

BenchStats run_synthetic_benchmark(std::size_t doc_count, std::size_t query_iterations,
                                   std::string& error_out) {
    BenchStats bs;
    const std::size_t count = std::max<std::size_t>(1, doc_count);

    std::vector<std::string> docs;
    docs.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        docs.push_back(synthetic_doc(i));
    }

    InvertedIndex idx;
    const auto t0 = Clock::now();
    for (std::size_t i = 0; i < count; ++i) {
        idx.add_document("synthetic/doc_" + std::to_string(i) + ".md", docs[i]);
    }
    const auto t1 = Clock::now();

    measure_save_load_and_queries(idx, "synthetic", ms_since(t0, t1), query_iterations, bs, error_out);
    return bs;
}

BenchStats run_directory_benchmark(const std::filesystem::path& dir, std::size_t query_iterations,
                                   std::string& error_out) {
    BenchStats bs;
    InvertedIndex idx;
    const auto t0 = Clock::now();
    idx.index_directory(dir, error_out);
    const auto t1 = Clock::now();
    if (!error_out.empty()) {
        return bs;
    }
    measure_save_load_and_queries(idx, dir.generic_string(), ms_since(t0, t1),
                                  query_iterations, bs, error_out);
    return bs;
}

} // namespace fastidx
