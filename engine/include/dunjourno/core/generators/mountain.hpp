#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <random>
#include <string>
#include <vector>

#include "dunjourno/core/generation.hpp"
#include "dunjourno/core/generators/noise.hpp"

namespace dunjourno::core {

/**
 * @brief Mountain Placement Generator
 *
 * Owns the full placement rule for mountains:
 *   1. Randomly selects N center positions on the grid
 *   2. For each center, fills a circular base area (radius in cells)
 *      marking cells as TerrainType::Mountain
 *   3. Sets initial height using a radial falloff from each center
 *      so the peak is at the center and slopes to 0 at the edge
 */
struct MountainPlacementGenerator {
    int      num_mountains = 3;
    float    base_radius   = 12.0f;
    uint32_t seed          = 42;

    MountainPlacementGenerator(int count, float radius, uint32_t s = 42)
        : num_mountains(count), base_radius(radius), seed(s) {}

    std::expected<void, GenError> apply(Grid& grid) {
        if (num_mountains <= 0) return {};

        std::mt19937 rng(seed);
        const int w = static_cast<int>(grid.width());
        const int h = static_cast<int>(grid.height());

        const int margin = static_cast<int>(std::ceil(base_radius * 0.5f));
        std::uniform_int_distribution<int> dist_x(margin, std::max(margin, w - margin - 1));
        std::uniform_int_distribution<int> dist_y(margin, std::max(margin, h - margin - 1));
        std::uniform_real_distribution<float> axis_scale(0.5f, 1.5f);
        std::uniform_real_distribution<float> angle_dist(0.0f, std::numbers::pi_v<float>);

        struct Center { float x, y, rx, ry, cos_a, sin_a; uint32_t seed; };
        std::vector<Center> centers;
        centers.reserve(static_cast<size_t>(num_mountains));

        for (int i = 0; i < num_mountains; ++i) {
            const float rx = base_radius * axis_scale(rng);
            const float ry = base_radius * axis_scale(rng);
            const float a  = angle_dist(rng);
            centers.push_back({
                static_cast<float>(dist_x(rng)), static_cast<float>(dist_y(rng)),
                rx, ry,
                std::cos(a), std::sin(a),
                static_cast<uint32_t>(rng())
            });
        }

        for (auto [x, y, cell] : grid.iter()) {
            float best_falloff = 0.0f;

            for (const auto& c : centers) {
                const float dx = static_cast<float>(x) - c.x;
                const float dy = static_cast<float>(y) - c.y;
                const float lx = dx * c.cos_a + dy * c.sin_a;
                const float ly = -dx * c.sin_a + dy * c.cos_a;

                const float ellipse_dist = std::sqrt((lx * lx) / (c.rx * c.rx) + (ly * ly) / (c.ry * c.ry));
                const float angle = std::atan2(ly, lx);
                const float n1 = noise::fbm_1d(angle * 6.0f, c.seed, 4, 2.0f, 0.5f);
                const float n2 = noise::fbm_1d(angle * 12.0f, c.seed + 7777U, 2, 2.0f, 0.4f);
                const float perturbed_boundary = 0.4f + 1.2f * (n1 * 0.7f + n2 * 0.3f);

                if (ellipse_dist < perturbed_boundary) {
                    const float norm = ellipse_dist / perturbed_boundary;
                    const float falloff = 0.5f * (1.0f + std::cos(norm * std::numbers::pi_v<float>));
                    best_falloff = std::max(best_falloff, falloff);
                }
            }

            if (best_falloff > 0.01f) {
                cell.terrain = TerrainType::Mountain;
                cell.height = std::max(cell.height, best_falloff);
            }
        }

        return {};
    }

    std::string get_name() const { return "MountainPlacement"; }
};

/**
 * @brief Mountain ridge generator using noise-perturbed spine paths.
 */
struct MountainRidgeGenerator {
    float    peak_height     = 3.0f;
    float    noise_amplitude = 8.0f;
    float    noise_frequency = 0.08f;
    int      spine_samples   = 256;
    float    falloff_power   = 2.5f;
    float    edge_jitter     = 0.20f;
    uint32_t seed            = 42;

    MountainRidgeGenerator(float peak = 3.0f, float amp = 8.0f, float freq = 0.08f,
                           float power = 2.5f, uint32_t s = 42)
        : peak_height(peak), noise_amplitude(amp), noise_frequency(freq),
          falloff_power(power), seed(s) {}

    std::expected<void, GenError> apply(Grid& grid) {
        std::mt19937 rng(seed);
        const uint32_t noise_seed = static_cast<uint32_t>(rng());

        struct Pt { float x, y; };
        std::vector<Pt> mountain_cells;
        for (auto [x, y, cell] : grid.iter()) {
            if (cell.terrain == TerrainType::Mountain) {
                mountain_cells.push_back({ static_cast<float>(x), static_cast<float>(y) });
            }
        }
        if (mountain_cells.size() < 2) return {};

        std::uniform_int_distribution<size_t> pick(0, mountain_cells.size() - 1);
        const Pt a = mountain_cells[pick(rng)];
        Pt b = mountain_cells[pick(rng)];
        int attempts = 0;
        while (a.x == b.x && a.y == b.y && attempts++ < 20) {
            b = mountain_cells[pick(rng)];
        }

        const float dx = b.x - a.x;
        const float dy = b.y - a.y;
        const float chord_len = std::sqrt(dx * dx + dy * dy);
        if (chord_len < 1.0f) return {};

        const float perp_x = -dy / chord_len;
        const float perp_y =  dx / chord_len;

        std::vector<Pt> spine;
        spine.reserve(static_cast<size_t>(spine_samples + 1));
        for (int i = 0; i <= spine_samples; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(spine_samples);
            float cx = a.x + t * dx;
            float cy = a.y + t * dy;

            const float n = noise::fbm_1d(t * chord_len * noise_frequency, noise_seed, 4);
            const float displacement = (n - 0.5f) * 2.0f * noise_amplitude;
            cx += perp_x * displacement;
            cy += perp_y * displacement;
            spine.push_back({ cx, cy });
        }

        std::vector<float> min_dist(grid.width() * grid.height(), -1.0f);
        float max_mountain_dist = 0.0f;

        for (auto [x, y, cell] : grid.iter()) {
            if (cell.terrain != TerrainType::Mountain) continue;

            float best = 1e9f;
            for (const auto& sp : spine) {
                const float ddx = static_cast<float>(x) - sp.x;
                const float ddy = static_cast<float>(y) - sp.y;
                const float d = ddx * ddx + ddy * ddy;
                if (d < best) best = d;
            }
            best = std::sqrt(best);
            min_dist[y * grid.width() + x] = best;
            max_mountain_dist = std::max(max_mountain_dist, best);
        }
        if (max_mountain_dist < 0.01f) max_mountain_dist = 1.0f;

        std::uniform_real_distribution<float> jitter_dist(-edge_jitter, edge_jitter);
        for (auto [x, y, cell] : grid.iter()) {
            if (cell.terrain != TerrainType::Mountain) continue;

            const float d = min_dist[y * grid.width() + x];
            const float norm_d = d / max_mountain_dist;
            const float base_falloff = 0.5f * (1.0f + std::cos(norm_d * std::numbers::pi_v<float>));
            float falloff = std::pow(base_falloff, falloff_power);

            const uint32_t px = static_cast<uint32_t>(x) * 374761393U;
            const uint32_t py = static_cast<uint32_t>(y) * 668265263U;
            const float pos_noise = noise::hash1d(px ^ py ^ noise_seed);
            falloff *= (0.7f + 0.6f * pos_noise);
            falloff = std::clamp(falloff + jitter_dist(rng), 0.0f, 1.0f);

            cell.height = peak_height * falloff;
            cell.roughness = std::clamp(pos_noise * falloff * 1.5f, 0.0f, 1.0f);
        }

        return {};
    }

    std::string get_name() const { return "MountainRidgeGenerator"; }
};

} // namespace dunjourno::core
