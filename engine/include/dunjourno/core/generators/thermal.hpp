#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "dunjourno/core/generation.hpp"

namespace dunjourno::core {

/**
 * @brief Thermal Erosion Generator
 *
 * Simulates material slumping down steep slopes to reach a natural angle of repose.
 */
struct ThermalErosionGenerator {
    float talus_threshold = 0.1f;
    float erosion_rate    = 0.1f;
    int   iterations      = 5;

    ThermalErosionGenerator(float threshold = 0.1f, float rate = 0.1f, int iters = 5)
        : talus_threshold(threshold), erosion_rate(rate), iterations(iters) {}

    std::expected<void, GenError> apply(Grid& grid) {
        const int w = static_cast<int>(grid.width());
        const int h = static_cast<int>(grid.height());

        std::vector<float> heights(static_cast<size_t>(w * h));
        std::vector<float> roughness(static_cast<size_t>(w * h), 0.0f);
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                heights[static_cast<size_t>(y * w + x)] =
                    grid(static_cast<size_t>(x), static_cast<size_t>(y)).height;
            }
        }

        for (int i = 0; i < iterations; ++i) {
            for (int y = 0; y < h; ++y) {
                for (int x = 0; x < w; ++x) {
                    const float current_h = heights[static_cast<size_t>(y * w + x)];
                    float max_delta = 0.0f;
                    int target_x = -1, target_y = -1;

                    constexpr int dx[] = { 0, 0, -1, 1 };
                    constexpr int dy[] = { -1, 1, 0, 0 };
                    for (int n = 0; n < 4; ++n) {
                        const int nx = x + dx[n];
                        const int ny = y + dy[n];
                        if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
                            const float delta = current_h - heights[static_cast<size_t>(ny * w + nx)];
                            if (delta > max_delta) {
                                max_delta = delta;
                                target_x = nx;
                                target_y = ny;
                            }
                        }
                    }

                    if (max_delta > talus_threshold) {
                        const float amount = (max_delta - talus_threshold) * erosion_rate;
                        const size_t src_idx = static_cast<size_t>(y * w + x);
                        const size_t dst_idx = static_cast<size_t>(target_y * w + target_x);
                        heights[src_idx] -= amount;
                        heights[dst_idx] += amount;
                        roughness[src_idx] += amount * 10.0f;
                        roughness[dst_idx] -= amount * 5.0f;
                    }
                }
            }
        }

        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const size_t idx = static_cast<size_t>(y * w + x);
                Cell& cell = grid(static_cast<size_t>(x), static_cast<size_t>(y));
                cell.height = heights[idx];
                cell.roughness = std::clamp(roughness[idx], 0.0f, 1.0f);
            }
        }

        return {};
    }

    std::string get_name() const { return "ThermalErosion"; }
};

} // namespace dunjourno::core
