#include "vector_index.hpp"

#include <unordered_map>
#include <algorithm>
#include <numeric>
#include <stdexcept>
#include <utility>

namespace local_search {
namespace {

using DocumentHits = std::unordered_map<DocumentId, VectorHit>;

void CollectHit(DocumentHits& hits, const IndexedChunk& chunk, float distance) {
    const auto id = chunk.document_id;
    const auto it = hits.find(id);
    if (it == hits.end() || distance < it->second.dist ||
        (distance == it->second.dist && chunk.begin_byte < it->second.begin_byte)) {
        hits.insert_or_assign(id, VectorHit{id, chunk.begin_byte, chunk.end_byte, distance});
    }
}

std::vector<VectorHit> RankDocuments(const DocumentHits& hits, std::size_t limit) {
    std::vector<VectorHit> result;
    result.reserve(hits.size());
    for (const auto& [id, hit] : hits) {
        result.push_back(hit);
    }
    const auto better = [](const VectorHit& lhs, const VectorHit& rhs) {
        if (lhs.dist != rhs.dist) {
            return lhs.dist < rhs.dist;
        }
        return lhs.document_id < rhs.document_id;
    };
    const auto count = std::min(limit, result.size());
    std::partial_sort(result.begin(), result.begin() + count, result.end(), better);
    result.resize(count);
    return result;
}

} // namespace

KDtree::Coordinates VectorIndex::GetCoordinates() const {
    return [this](std::size_t index) -> std::span<const float> {
        return chunks_[index].embedding;
    };
}

void VectorIndex::Build() {
    std::vector<std::size_t> indices(chunks_.size());
    std::iota(indices.begin(), indices.end(), std::size_t{0});
    KDtree rebuilt(std::move(indices));
    rebuilt.Build(GetCoordinates());
    tree_ = std::move(rebuilt);
}

std::vector<VectorHit> VectorIndex::FindNearest(
    const Embedding& query, std::size_t limit) const {
    const auto total = chunks_.size();
    limit = std::min(limit, indexed_document_ids_.size());
    if (limit == 0) {
        return {};
    }

    const auto coordinates = GetCoordinates();
    auto count = limit + std::min<std::size_t>(1, total - limit);
    for (;; count += std::min(count, total - count)) {
        const auto neighbors = tree_.Search(query, count, coordinates);
        DocumentHits hits;
        for (const auto& neighbor : neighbors) {
            CollectHit(hits, chunks_[neighbor.point_index], neighbor.distance);
        }

        if (count == total) {
            return RankDocuments(hits, limit);
        }
        if (hits.size() >= limit) {
            auto result = RankDocuments(hits, limit);
            // Unseen chunks at the boundary can change document or snippet ties.
            if (neighbors.back().distance > result.back().dist) {
                return result;
            }
        }
    }
}

std::vector<VectorHit> VectorIndex::FindNearestLinear(
    const Embedding& query, std::size_t limit) const {
    if (limit == 0) {
        return {};
    }
    DocumentHits hits;
    for (const auto& chunk : chunks_) {
        CollectHit(hits, chunk, EmbeddingDist(chunk.embedding, query));
    }
    return RankDocuments(hits, limit);
}

void VectorIndex::AddChunks(std::span<const IndexedChunk> chunks) {
    if (chunks.empty()) {
        return;
    }

    const DocumentId id = chunks.front().document_id;
    for (const auto& chunk : chunks) {
        if (chunk.document_id != id) {
            throw std::invalid_argument("Chunks must belong to one document");
        }
    }

    const auto [it, inserted] = indexed_document_ids_.insert(id);
    if (!inserted) {
        throw std::runtime_error("Document already indexed");
    }

    const auto first = chunks_.size();
    try {
        chunks_.insert(chunks_.end(), chunks.begin(), chunks.end());
        tree_.AddRange(first, chunks_.size(), GetCoordinates());
    } catch (...) {
        chunks_.resize(first);
        indexed_document_ids_.erase(it);
        throw;
    }
}

void VectorIndex::Add(IndexedChunk chunk) {
    AddChunks(std::span<const IndexedChunk>{&chunk, 1});
}
} // namespace local_search
