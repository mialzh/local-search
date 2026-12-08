#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <span>
#include <vector>

namespace local_search {

struct Neighbor {
    std::size_t point_index;
    float distance;
};

class KDtree {
public:
    // The caller supplies finite coordinates of equal, positive dimension.
    // Point indices must keep referring to the same points between builds.
    using Coordinates = std::function<std::span<const float>(std::size_t)>;

    explicit KDtree(std::vector<std::size_t> point_indices);

    // Builds the tree from the indices supplied to the constructor.
    void Build(const Coordinates& coordinates);
    void Add(std::size_t point_index, const Coordinates& coordinates);
    void AddRange(std::size_t first, std::size_t end, const Coordinates& coordinates);
    std::vector<Neighbor> Search(
        std::span<const float> query, std::size_t limit,
        const Coordinates& coordinates) const;

    bool IsLeaf() const {
        return !left_ && !right_;
    }

private:
    KDtree& FindLeaf(std::size_t point_index, const Coordinates& coordinates);

    std::size_t split_axis_ = 0;
    float split_value_ = 0.0f;
    std::unique_ptr<KDtree> left_;
    std::unique_ptr<KDtree> right_;
    std::vector<std::size_t> point_indices_;
};
} // namespace local_search
