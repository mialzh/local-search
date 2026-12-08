#include "vector_search/vector_index.hpp"

#include <catch2/catch_test_macros.hpp>
#include <stdexcept>

namespace {

using namespace local_search;

IndexedChunk Chunk(DocumentId id, std::size_t begin, float value) {
    Embedding embedding{};
    embedding[0] = value;
    return {id, begin, begin + 10, embedding};
}

void RequireSameHits(const VectorIndex& index, std::size_t limit) {
    const Embedding query{};
    const auto linear = index.FindNearestLinear(query, limit);
    const auto kd = index.FindNearest(query, limit);
    REQUIRE(kd.size() == linear.size());
    for (std::size_t i = 0; i < kd.size(); ++i) {
        CHECK(kd[i].document_id == linear[i].document_id);
        CHECK(kd[i].begin_byte == linear[i].begin_byte);
        CHECK(kd[i].end_byte == linear[i].end_byte);
        CHECK(kd[i].dist == linear[i].dist);
    }
}

} // namespace

TEST_CASE("KD search preserves document and chunk ties") {
    VectorIndex index;
    const IndexedChunk chunks[] = {
        Chunk(30, 20, 0), Chunk(30, 10, 0), Chunk(30, 0, 0),
    };
    index.AddChunks(chunks);
    index.Add(Chunk(20, 0, 1));
    index.Add(Chunk(10, 0, -1));

    RequireSameHits(index, 2);
    index.Build();
    RequireSameHits(index, 0);
    RequireSameHits(index, 2);
    RequireSameHits(index, 100);

    const auto hits = index.FindNearest(Embedding{}, 2);
    REQUIRE(hits.size() == 2);
    CHECK(hits[0].document_id == 30);
    CHECK(hits[0].begin_byte == 0);
    CHECK(hits[1].document_id == 10);
}

TEST_CASE("KD search includes additions after building and rebuilding") {
    VectorIndex index;
    index.Build();
    RequireSameHits(index, 5);
    index.Add(Chunk(1, 0, -2));
    index.Add(Chunk(2, 0, 2));
    index.Build();

    index.Add(Chunk(3, 0, 0));
    index.Add(Chunk(4, 0, 2));
    CHECK_THROWS(index.Add(Chunk(3, 0, 4)));
    RequireSameHits(index, 3);
    REQUIRE(index.FindNearest(Embedding{}, 1).size() == 1);
    CHECK(index.FindNearest(Embedding{}, 1).front().document_id == 3);
    index.Build();
    RequireSameHits(index, 5);
}

TEST_CASE("KD batch insertion rolls back when coordinate lookup fails") {
    const Embedding point{};
    const KDtree::Coordinates coordinates = [&](std::size_t index) -> std::span<const float> {
        if (index == 3) {
            throw std::runtime_error("Missing point");
        }
        return point;
    };
    KDtree tree({0, 1});
    tree.Build(coordinates);
    CHECK_THROWS(tree.AddRange(2, 4, coordinates));
    const auto hits = tree.Search(point, 5, coordinates);
    REQUIRE(hits.size() == 2);
    CHECK(hits[0].point_index == 0);
    CHECK(hits[1].point_index == 1);
}
