#include "vector_search/vector_index.hpp"

#include <chrono>
#include <iostream>
#include <stdexcept>

namespace {

using namespace local_search;
using Clock = std::chrono::steady_clock;

Embedding ReadEmbedding() {
    Embedding embedding;
    for (auto& value : embedding) {
        if (!(std::cin >> value)) {
            throw std::runtime_error("Incomplete embedding");
        }
    }
    return embedding;
}

void CheckResults(const std::vector<VectorHit>& actual,
                  const std::vector<VectorHit>& expected) {
    if (actual.size() != expected.size()) {
        throw std::runtime_error("Result counts differ");
    }
    for (std::size_t i = 0; i < actual.size(); ++i) {
        const auto& a = actual[i];
        const auto& b = expected[i];
        if (a.document_id != b.document_id || a.dist != b.dist ||
            a.begin_byte != b.begin_byte || a.end_byte != b.end_byte) {
            throw std::runtime_error("Vector search results differ");
        }
    }
}

} // namespace

int main() try {
    std::size_t document_count, query_count, limit, rounds;
    if (!(std::cin >> document_count >> query_count >> limit >> rounds) ||
        query_count == 0 || rounds == 0) {
        throw std::runtime_error("Invalid benchmark input");
    }

    VectorIndex index;
    std::size_t chunk_count = 0;
    for (std::size_t document = 0; document < document_count; ++document) {
        std::size_t count;
        if (!(std::cin >> count)) {
            throw std::runtime_error("Missing chunk count");
        }
        std::vector<IndexedChunk> chunks;
        chunks.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            std::size_t begin, end;
            if (!(std::cin >> begin >> end)) {
                throw std::runtime_error("Missing chunk offsets");
            }
            chunks.push_back({static_cast<DocumentId>(document + 1), begin, end,
                              ReadEmbedding()});
        }
        index.AddChunks(chunks);
        chunk_count += count;
    }
    std::vector<Embedding> queries;
    for (std::size_t i = 0; i < query_count; ++i) {
        queries.push_back(ReadEmbedding());
    }

    const auto start = Clock::now();
    index.Build();
    const std::chrono::duration<double, std::milli> build = Clock::now() - start;
    for (const auto& query : queries) {
        CheckResults(index.FindNearest(query, limit), index.FindNearestLinear(query, limit));
    }

    const auto time = [&](const Embedding& query, auto search) {
        const auto before = Clock::now();
        const auto result = (index.*search)(query, limit);
        return std::chrono::duration<double, std::micro>(Clock::now() - before).count();
    };
    double kd = 0.0, linear = 0.0;
    for (std::size_t round = 0; round < rounds; ++round) {
        for (const auto& query : queries) {
            if (round % 2 == 0) {
                kd += time(query, &VectorIndex::FindNearest);
                linear += time(query, &VectorIndex::FindNearestLinear);
            } else {
                linear += time(query, &VectorIndex::FindNearestLinear);
                kd += time(query, &VectorIndex::FindNearest);
            }
        }
    }
    const double samples = static_cast<double>(rounds) * query_count;
    std::cout << "Matched results for " << query_count << " queries, limit " << limit << '\n'
              << document_count << " documents, " << chunk_count << " chunks\n"
              << "KD-tree build: " << build.count() << " ms\n"
              << "KD-tree mean: " << kd / samples << " us/query\n"
              << "Linear mean:  " << linear / samples << " us/query\n";
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
