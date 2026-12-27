#ifndef FASTIDX_BENCH_HPP
#define FASTIDX_BENCH_HPP

#include "fastidx/types.hpp"

#include <cstddef>
#include <filesystem>
#include <string>

namespace fastidx {

BenchStats run_synthetic_benchmark(std::size_t doc_count, std::size_t query_iterations,
                                   std::string& error_out);

BenchStats run_directory_benchmark(const std::filesystem::path& dir, std::size_t query_iterations,
                                   std::string& error_out);

} // namespace fastidx

#endif // FASTIDX_BENCH_HPP
