#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <random>
#include <string>
#include <vector>

#include "dunjourno/core/generation.hpp"

namespace dunjourno::core {

struct ForestMaskGenerator {
    float limit = 0.6f;     // Height where trees approximately hit 0%
    float steepness = 2.0f; // Higher value = trees forced lower into valleys

    ForestMaskGenerator(float l, float s) : limit(l), steepness(s) {}

    std::expected<void, GenError> apply(Grid& grid) {
        const float safe_limit = std::max(limit, 1e-4f);
        for (auto [x, y, cell] : grid.iter()) {
            (void)x;
            (void)y;
            if (cell.terrain == TerrainType::Mountain) {
                cell.forest_mask = 0.05f; // Rare stunted alpine trees
                continue;
            }
            if (cell.height > safe_limit) {
                cell.forest_mask = 0.5f;
            } else {
                const float h_norm = cell.height / safe_limit;
                cell.forest_mask = std::clamp(1.0f - std::pow(h_norm, steepness), 0.0f, 1.0f);
            }
        }
        return {};
    }

    std::string get_name() const { return "ForestMaskGeneratorSteep"; }
};

struct GaussianForestSeeder {
    struct Seed { float x, y, sx, sy, amp; };
    std::vector<Seed> clusters;

    GaussianForestSeeder(float x, float y, float sx, float sy, float amp) {
        clusters.push_back({ x, y, sx, sy, amp });
    }

    GaussianForestSeeder(std::initializer_list<Seed> s) : clusters(s) {}

    std::expected<void, GenError> apply(Grid& grid) {
        for (auto [x, y, cell] : grid.iter()) {
            float total_weight = 0.0f;
            for (const auto& s : clusters) {
                const float dx = static_cast<float>(x) - s.x;
                const float dy = static_cast<float>(y) - s.y;
                const float exponent = -((dx * dx) / (2.0f * s.sx * s.sx) +
                                         (dy * dy) / (2.0f * s.sy * s.sy));
                total_weight += s.amp * std::exp(exponent);
            }
            cell.forest_mask = std::clamp(total_weight * cell.forest_mask, 0.0f, 1.0f);
        }
        return {};
    }

    std::string get_name() const { return "GaussianClustering"; }
};

struct ForestPlacementGenerator {
    bool  allow_anomalies = true;
    float anomaly_chance  = 0.005f;
    float density         = 0.4f;
    std::mt19937 gen{ 42 };
    std::uniform_real_distribution<float> dist{ 0.0f, 1.0f };

    explicit ForestPlacementGenerator(float d, uint32_t seed = 42)
        : density(d), gen(seed) {}

    std::expected<void, GenError> apply(Grid& grid) {
        for (auto& cell : grid.cells()) {
            if (cell.terrain == TerrainType::Mountain) continue;

            const float n = dist(gen);
            const bool should_spawn =
                (n < (cell.forest_mask * density)) ||
                (allow_anomalies && cell.height < 0.95f && n < anomaly_chance);

            cell.terrain = should_spawn ? TerrainType::Tree : TerrainType::Grass;
        }
        return {};
    }

    std::string get_name() const { return "ForestPlacementGenerator"; }
};

} // namespace dunjourno::core
