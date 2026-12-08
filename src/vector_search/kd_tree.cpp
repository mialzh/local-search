#include "kd_tree.hpp"

#include <algorithm>
#include <cmath>
#include <queue>
#include <utility>

namespace local_search {

KDtree::KDtree(std::vector<std::size_t> point_indices)
    : point_indices_(std::move(point_indices)) {}

void KDtree::Build(const Coordinates& coordinates) {
    if (point_indices_.size() <= 1) {
        return;
    }

    const auto first_point = coordinates(point_indices_.front());
    float max_diameter = 0.0f;
    for (std::size_t axis = 0; axis < first_point.size(); ++axis) {
        float min_value = first_point[axis];
        float max_value = first_point[axis];
        for (const auto point_index : point_indices_) {
            const float value = coordinates(point_index)[axis];
            min_value = std::min(min_value, value);
            max_value = std::max(max_value, value);
        }

        const float diameter = max_value - min_value;
        if (diameter > max_diameter) {
            max_diameter = diameter;
            split_axis_ = axis;
        }
    }

    const auto middle = point_indices_.begin() + point_indices_.size() / 2;
    std::nth_element(point_indices_.begin(), middle, point_indices_.end(),
        [&](std::size_t lhs, std::size_t rhs) {
            return coordinates(lhs)[split_axis_] < coordinates(rhs)[split_axis_];
        });
    split_value_ = coordinates(*middle)[split_axis_];

    // Points on the split plane may occur in either child.
    auto left = std::make_unique<KDtree>(
        std::vector<std::size_t>(point_indices_.begin(), middle));
    auto right = std::make_unique<KDtree>(
        std::vector<std::size_t>(middle, point_indices_.end()));
    left->Build(coordinates);
    right->Build(coordinates);
    left_ = std::move(left);
    right_ = std::move(right);
    std::vector<std::size_t>{}.swap(point_indices_);
}

KDtree& KDtree::FindLeaf(std::size_t point_index, const Coordinates& coordinates) {
    KDtree* node = this;
    if (!node->IsLeaf()) {
        const auto point = coordinates(point_index);
        do {
            node = point[node->split_axis_] < node->split_value_
                ? node->left_.get()
                : node->right_.get();
        } while (!node->IsLeaf());
    }

    return *node;
}

void KDtree::Add(std::size_t point_index, const Coordinates& coordinates) {
    FindLeaf(point_index, coordinates).point_indices_.push_back(point_index);
}

void KDtree::AddRange(
    std::size_t first, std::size_t end, const Coordinates& coordinates) {
    std::vector<KDtree*> updated_leaves;
    updated_leaves.reserve(end - first);
    try {
        for (auto index = first; index < end; ++index) {
            auto& leaf = FindLeaf(index, coordinates);
            leaf.point_indices_.push_back(index);
            updated_leaves.push_back(&leaf);
        }
    } catch (...) {
        for (auto* leaf : updated_leaves) {
            leaf->point_indices_.pop_back();
        }
        throw;
    }
}

std::vector<Neighbor> KDtree::Search(
    std::span<const float> query, std::size_t limit,
    const Coordinates& coordinates) const {
    if (limit == 0) {
        return {};
    }

    const auto better = [](const Neighbor& lhs, const Neighbor& rhs) {
        if (lhs.distance != rhs.distance) {
            return lhs.distance < rhs.distance;
        }
        return lhs.point_index < rhs.point_index;
    };
    std::priority_queue<Neighbor, std::vector<Neighbor>, decltype(better)> best(better);

    const auto visit = [&](const auto& self, const KDtree& node) -> void {
        if (node.IsLeaf()) {
            for (const auto index : node.point_indices_) {
                const auto point = coordinates(index);
                float squared = 0.0f;
                for (std::size_t axis = 0; axis < query.size(); ++axis) {
                    const float delta = point[axis] - query[axis];
                    squared += delta * delta;
                }
                const Neighbor candidate{index, std::sqrt(squared)};
                if (best.size() < limit) {
                    best.push(candidate);
                } else if (better(candidate, best.top())) {
                    best.pop();
                    best.push(candidate);
                }
            }
            return;
        }

        const float delta = query[node.split_axis_] - node.split_value_;
        const auto& near = delta < 0 ? *node.left_ : *node.right_;
        const auto& far = delta < 0 ? *node.right_ : *node.left_;
        self(self, near);
        // Use the same rounded distance as candidates, including boundary ties.
        if (best.size() < limit || std::sqrt(delta * delta) <= best.top().distance) {
            self(self, far);
        }
    };
    visit(visit, *this);

    std::vector<Neighbor> result(best.size());
    for (auto it = result.rbegin(); it != result.rend(); ++it) {
        *it = best.top();
        best.pop();
    }
    return result;
}

} // namespace local_search
