#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <string>
#include <tuple>
#include <vector>

#include "dunjourno/core/generation.hpp"
#include "dunjourno/core/generators/noise.hpp"

namespace dunjourno::core {

/**
 * @brief Hydraulic Terrain Generator
 *
 * Physically-based Newtonian droplet erosion over an fBm heightmap
 * (based on weigert/SimpleErosion).
 */
struct HydraulicTerrainGenerator {
    float    noise_scale        = 0.02f;
    int      noise_octaves      = 6;
    float    base_height        = 3.0f;
    int      num_droplets       = 70000;
    float    dt                 = 1.2f;
    float    friction           = 0.05f;
    float    density            = 1.0f;
    float    deposition_rate    = 0.1f;
    float    evaporation_rate   = 0.01f;
    float    min_volume         = 0.01f;
    float    mountain_threshold = 0.3f;
    uint32_t seed               = 42;

    std::expected<void, GenError> apply(Grid& grid) {
        const int w = static_cast<int>(grid.width());
        const int h = static_cast<int>(grid.height());

        std::vector<float> heightmap(static_cast<size_t>(w * h), 0.0f);
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const float val = std::clamp(
                    noise::fbm_2d(static_cast<float>(x) * noise_scale,
                                  static_cast<float>(y) * noise_scale,
                                  seed, noise_octaves, 2.0f, 0.5f) * 1.3f - 0.3f,
                    0.0f, 1.0f
                );
                heightmap[static_cast<size_t>(y * w + x)] = val * base_height;
            }
        }

        std::vector<float> erosion_map(static_cast<size_t>(w * h), 0.0f);
        std::mt19937 rng(seed + 1U);
        std::uniform_int_distribution<int> rand_x(0, w - 1);
        std::uniform_int_distribution<int> rand_y(0, h - 1);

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
            float px = static_cast<float>(rand_x(rng));
            float py = static_cast<float>(rand_y(rng));
            float sx = 0.0f, sy = 0.0f;
            float volume = 1.0f;
            float sediment = 0.0f;

            while (volume > min_volume) {
                const int ix = static_cast<int>(px);
                const int iy = static_cast<int>(py);
                auto [nx, ny, nz] = surface_normal(ix, iy);
                (void)ny;

                const float mass = volume * density;
                sx += dt * nx / mass;
                sy += dt * nz / mass;
                px += dt * sx;
                py += dt * sy;
                sx *= (1.0f - dt * friction);
                sy *= (1.0f - dt * friction);

                if (px < 0.0f || px >= static_cast<float>(w) ||
                    py < 0.0f || py >= static_cast<float>(h)) break;

                const int new_ix = std::clamp(static_cast<int>(px), 0, w - 1);
                const int new_iy = std::clamp(static_cast<int>(py), 0, h - 1);

                const float speed = std::sqrt(sx * sx + sy * sy);
                const float h_diff = heightmap[static_cast<size_t>(iy * w + ix)] -
                                     heightmap[static_cast<size_t>(new_iy * w + new_ix)];
                const float max_sediment = std::max(0.0f, volume * speed * std::max(h_diff, 0.0f));
                const float sdiff = max_sediment - sediment;

                sediment += dt * deposition_rate * sdiff;
                modify_cell(ix, iy, -dt * volume * deposition_rate * sdiff);
                volume *= (1.0f - dt * evaporation_rate);
            }
        }

        float max_erosion = 0.01f;
        for (float e : erosion_map) max_erosion = std::max(max_erosion, e);

        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const size_t idx = static_cast<size_t>(y * w + x);
                Cell& cell = grid(static_cast<size_t>(x), static_cast<size_t>(y));
                const float height = std::max(heightmap[idx], 0.0f);
                cell.height = height;
                cell.terrain = (height > mountain_threshold) ? TerrainType::Mountain : TerrainType::Grass;

                const float erosion_intensity = erosion_map[idx] / max_erosion;
                cell.roughness = std::clamp(erosion_intensity * std::clamp(height, 0.0f, 1.0f), 0.0f, 1.0f);
            }
        }

        return {};
    }

    std::string get_name() const { return "HydraulicTerrain"; }
};

} // namespace dunjourno::core
