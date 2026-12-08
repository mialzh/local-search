#include "search/search_engine.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <numeric>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
using Milliseconds = std::chrono::duration<double, std::milli>;

std::size_t ParsePositive(std::string_view text) {
    std::size_t value = 0;
    const auto end = text.data() + text.size();
    const auto [ptr, error] = std::from_chars(text.data(), end, value);
    if (error != std::errc{} || ptr != end || value == 0) {
        throw std::invalid_argument("Expected a positive integer");
    }
    return value;
}

std::string ReadText(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        throw std::runtime_error("Cannot open " + path.string());
    }
    std::string text((std::istreambuf_iterator<char>(input)), {});
    if (text.starts_with("\xEF\xBB\xBF")) {
        text.erase(0, 3);
    }
    return text;
}

} // namespace

int main(int argc, char** argv) try {
    if (argc < 4 || argc > 6) {
        std::cerr << "Usage: bm25_benchmark DOCUMENTS QUERIES EMPTY_STORE [LIMIT] [ROUNDS]\n";
        return 2;
    }
    const auto limit = argc >= 5 ? ParsePositive(argv[4]) : 5;
    const auto rounds = argc >= 6 ? ParsePositive(argv[5]) : 20;
    if (limit > 100) {
        throw std::invalid_argument("LIMIT must be in [1, 100]");
    }

    std::vector<fs::path> paths;
    for (const auto& entry : fs::directory_iterator(argv[1])) {
        if (entry.is_regular_file() && entry.path().extension() == ".txt") {
            paths.push_back(entry.path());
        }
    }
    std::sort(paths.begin(), paths.end());

    const auto query_text = ReadText(argv[2]);
    std::vector<std::string> queries;
    std::string_view remaining = query_text;
    while (!remaining.empty()) {
        const auto newline = remaining.find('\n');
        auto line = remaining.substr(0, newline);
        const auto first = line.find_first_not_of(" \t\r");
        if (first != std::string_view::npos) {
            queries.emplace_back(line.substr(first, line.find_last_not_of(" \t\r") - first + 1));
        }
        remaining.remove_prefix(line.size() + (newline != std::string_view::npos));
    }
    if (paths.empty() || queries.empty()) {
        throw std::invalid_argument("Provide at least one .txt document and one query");
    }

    const fs::path store_path = argv[3];
    if (fs::exists(store_path) && !fs::is_empty(store_path)) {
        throw std::invalid_argument("Benchmark store must be empty");
    }
    local_search::DocumentStore store(store_path);
    local_search::DocumentId document_count = 0;
    for (const auto& path : paths) {
        auto text = ReadText(path);
        if (!text.empty()) {
            store.Save({++document_count, path.filename().string(), std::move(text)});
        }
    }
    if (document_count == 0) {
        throw std::invalid_argument("All documents are empty");
    }

    local_search::SearchEngine engine(store);
    const auto restore_start = Clock::now();
    engine.Restore();
    const Milliseconds restore_time = Clock::now() - restore_start;
    for (const auto& query : queries) {
        engine.Search(query, limit);
    }

    std::vector<double> samples;
    std::size_t hits = 0;
    for (std::size_t round = 0; round < rounds; ++round) {
        for (const auto& query : queries) {
            const auto start = Clock::now();
            const auto result = engine.Search(query, limit);
            const Milliseconds elapsed = Clock::now() - start;
            samples.push_back(elapsed.count());
            hits += result.size();
        }
    }
    std::sort(samples.begin(), samples.end());
    const auto mean = std::accumulate(samples.begin(), samples.end(), 0.0) / samples.size();
    const auto p95_index = samples.size() - samples.size() / 20 - 1;
    std::cout << document_count << " documents, " << queries.size() << " queries, limit "
              << limit << ", " << rounds << " rounds\n"
              << "BM25 restore: " << restore_time.count() << " ms\n"
              << "BM25 mean: " << mean << " ms/query\n"
              << "BM25 p50: " << samples[(samples.size() - 1) / 2] << " ms/query\n"
              << "BM25 p95: " << samples[p95_index] << " ms/query\n"
              << "Returned hits: " << hits << '\n';
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
