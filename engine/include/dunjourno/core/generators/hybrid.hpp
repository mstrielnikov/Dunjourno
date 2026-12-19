#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <random>
#include <string>
#include <tuple>
#include <vector>

#include "dunjourno/core/generation.hpp"
#include "dunjourno/core/generators/noise.hpp"

namespace dunjourno::core {

/**
 * @brief Hybrid Terrain Generator
 *
 * Uses noise-based coverage allocation for natural mountain formation:
 *   Phase 1: Generate a 2D noise mask and threshold it to allocate exactly
 *            coverage% of the map as mountain terrain in organic shapes
 *   Phase 2: Generate fBm heightmap only inside the masked region
 *   Phase 3: Run hydraulic erosion droplets within the mask boundary
 *   Phase 4: Classify terrain — outside mask = flat Grass (walkable)
 */
struct HybridTerrainGenerator {
    float    terrain_coverage = 0.25f;
    float    peak_height      = 3.0f;
    int      noise_octaves    = 6;
    int      num_droplets     = 70000;
    float    dt               = 1.2f;
    float    friction         = 0.05f;
    float    density          = 1.0f;
    float    deposition_rate  = 0.1f;
    float    evaporation_rate = 0.01f;
    float    min_volume       = 0.01f;
    uint32_t seed             = 42;

    std::expected<void, GenError> apply(Grid& grid) {
        const int w = static_cast<int>(grid.width());
        const int h = static_cast<int>(grid.height());
        const int total_cells = w * h;

        // Phase 1: Noise-based coverage mask
        const int target_cells = static_cast<int>(
            static_cast<float>(total_cells) * std::clamp(terrain_coverage, 0.0f, 1.0f)
        );
        const uint32_t mask_seed = seed + 99991U;
        constexpr float mask_scale = 0.015f;

        std::vector<float> mask_noise(static_cast<size_t>(total_cells));
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                mask_noise[static_cast<size_t>(y * w + x)] = noise::fbm_2d(
                    static_cast<float>(x) * mask_scale,
                    static_cast<float>(y) * mask_scale,
                    mask_seed, 4, 2.0f, 0.5f
                );
            }
        }

        std::vector<float> sorted_noise(mask_noise);
        std::sort(sorted_noise.begin(), sorted_noise.end());

        float threshold = 0.0f;
        if (target_cells <= 0) {
            threshold = sorted_noise.back() + 1.0f;
        } else if (target_cells >= total_cells) {
            threshold = sorted_noise.front() - 1.0f;
        } else {
            threshold = sorted_noise[static_cast<size_t>(total_cells - target_cells)];
        }

        std::vector<bool> pool_mask(static_cast<size_t>(total_cells), false);
        for (int i = 0; i < total_cells; ++i) {
            pool_mask[static_cast<size_t>(i)] = (mask_noise[static_cast<size_t>(i)] >= threshold);
        }

        // Phase 2: Generate fBm heightmap within mask
        std::vector<float> heightmap(static_cast<size_t>(total_cells), 0.0f);
        const float effective_radius = std::sqrt(
            static_cast<float>(target_cells) / std::numbers::pi_v<float>
        );
        const float height_scale = 2.0f / std::max(effective_radius, 1.0f);

        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const size_t idx = static_cast<size_t>(y * w + x);
                if (!pool_mask[idx]) continue;

                const float nx = static_cast<float>(x) * height_scale;
                const float ny = static_cast<float>(y) * height_scale;
                const float val = std::clamp(
                    noise::fbm_2d(nx, ny, seed, noise_octaves, 2.0f, 0.5f) * 1.3f - 0.15f,
                    0.0f, 1.0f
                );

                const float depth = mask_noise[idx] - threshold;
                constexpr float blend_range = 0.05f;
                const float blend = std::clamp(depth / blend_range, 0.0f, 1.0f);

                heightmap[idx] = val * peak_height * blend;
            }
        }

        // Phase 3: Hydraulic erosion within mask
        std::vector<float> erosion_map(static_cast<size_t>(total_cells), 0.0f);
        std::vector<int> mask_indices;
        mask_indices.reserve(static_cast<size_t>(std::max(0, target_cells)));
        for (int i = 0; i < total_cells; ++i) {
            if (pool_mask[static_cast<size_t>(i)]) mask_indices.push_back(i);
        }

        if (!mask_indices.empty()) {
            std::mt19937 rng(seed + 1U);
            std::uniform_int_distribution<size_t> cell_dist(0, mask_indices.size() - 1);

            auto surface_normal = [&](int x, int y) -> std::tuple<float, float, float> {
                const float hL = heightmap[static_cast<size_t>(y * w + std::max(x - 1, 0))];
                const float hR = heightmap[static_cast<size_t>(y * w + std::min(x + 1, w - 1))];
                const float hD = heightmap[static_cast<size_t>(std::max(y - 1, 0) * w + x)];
                const float hU = heightmap[static_cast<size_t>(std::min(y + 1, h - 1) * w + x)];
                const float nx = (hL - hR) * 0.5f;
                const float ny = 1.0f;
                const float nz = (hD - hU) * 0.5f;
                const float len = std::sqrt(nx * nx + ny * ny + nz * nz);
                return { nx / len, ny / len, nz / len };
            };

            auto modify_cell = [&](int x, int y, float amount) {
                x = std::clamp(x, 0, w - 1);
                y = std::clamp(y, 0, h - 1);
                const size_t idx = static_cast<size_t>(y * w + x);
                heightmap[idx] += amount;
                erosion_map[idx] += std::abs(amount);
            };

            for (int drop = 0; drop < num_droplets; ++drop) {
                const int idx = mask_indices[cell_dist(rng)];
                float px = static_cast<float>(idx % w);
                float py = static_cast<float>(idx / w);
                float sx = 0.0f, sy = 0.0f;
                float volume = 1.0f;
                float sediment = 0.0f;

                while (volume > min_volume) {
                    const int ix = static_cast<int>(px);
                    const int iy = static_cast<int>(py);
                    auto [n_x, n_y, n_z] = surface_normal(ix, iy);
                    (void)n_y;

                    const float mass = volume * density;
                    sx += dt * n_x / mass;
                    sy += dt * n_z / mass;
                    px += dt * sx;
                    py += dt * sy;
                    sx *= (1.0f - dt * friction);
                    sy *= (1.0f - dt * friction);

                    if (px < 0.0f || px >= static_cast<float>(w) ||
                        py < 0.0f || py >= static_cast<float>(h)) break;

                    const int new_ix = std::clamp(static_cast<int>(px), 0, w - 1);
                    const int new_iy = std::clamp(static_cast<int>(py), 0, h - 1);
                    if (!pool_mask[static_cast<size_t>(new_iy * w + new_ix)]) break;

                    const float speed = std::sqrt(sx * sx + sy * sy);
                    const float h_diff = heightmap[static_cast<size_t>(iy * w + ix)] -
                                         heightmap[static_cast<size_t>(new_iy * w + new_ix)];
                    const float max_sediment = volume * speed * std::max(h_diff, 0.0f);
                    const float sdiff = max_sediment - sediment;

                    sediment += dt * deposition_rate * sdiff;
                    modify_cell(ix, iy, -dt * volume * deposition_rate * sdiff);
                    volume *= (1.0f - dt * evaporation_rate);
                }
            }
        }

        // Phase 3.5: Edge falloff — iterative halve-and-floor at borders
        {
            const int min_dim = std::min(w, h);
            const int margin = (min_dim < 128) ? 1 : 2;
            constexpr float Q = 20.0f;

            for (int y = 0; y < h; ++y) {
                for (int x = 0; x < w; ++x) {
                    const int dist = std::min({ x, w - 1 - x, y, h - 1 - y });
                    if (dist <= margin) {
                        const int steps = margin - dist;
                        float h_val = heightmap[static_cast<size_t>(y * w + x)];
                        for (int s = 0; s < steps; ++s) {
                            h_val = std::floor(h_val * Q) / (2.0f * Q);
                        }
                        heightmap[static_cast<size_t>(y * w + x)] = h_val;
                    }
                }
            }
        }

        // Phase 4: Write back to grid + classify
        float max_erosion = 0.01f;
        for (float e : erosion_map) max_erosion = std::max(max_erosion, e);

        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const size_t idx = static_cast<size_t>(y * w + x);
                Cell& cell = grid(static_cast<size_t>(x), static_cast<size_t>(y));
                const float height = std::max(heightmap[idx], 0.0f);
                cell.height = height;
                cell.terrain = pool_mask[idx] ? TerrainType::Mountain : TerrainType::Grass;

                const float erosion_intensity = erosion_map[idx] / max_erosion;
                cell.roughness = std::clamp(erosion_intensity * std::clamp(height, 0.0f, 1.0f), 0.0f, 1.0f);
            }
        }

        return {};
    }

    std::string get_name() const { return "HybridTerrain"; }
};

} // namespace dunjourno::core
