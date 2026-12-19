#include "dunjourno/core/tree.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace dunjourno::core {

namespace {

uint32_t hash_u32(uint32_t x) noexcept {
    x ^= x >> 16U;
    x *= 0x7FEB352DU;
    x ^= x >> 15U;
    x *= 0x846CA68BU;
    x ^= x >> 16U;
    return x;
}

uint32_t hash_cell(uint32_t x, uint32_t y, uint32_t slot, uint32_t seed) noexcept {
    uint32_t h = seed ^ (x * 374761393U) ^ (y * 668265263U) ^ (slot * 2246822519U);
    return hash_u32(h);
}

float u32_to_unit(uint32_t h) noexcept {
    return static_cast<float>(h & 0x00FFFFFFU) / static_cast<float>(0x01000000U);
}

/// Smooth low-frequency grove noise so woodlands form natural clusters and clearings.
float grove_noise(float x, float y, uint32_t seed) noexcept {
    const float sx = x * 0.14f;
    const float sy = y * 0.14f;
    const int x0 = static_cast<int>(std::floor(sx));
    const int y0 = static_cast<int>(std::floor(sy));
    const float fx = sx - static_cast<float>(x0);
    const float fy = sy - static_cast<float>(y0);
    const float ux = fx * fx * (3.0f - 2.0f * fx);
    const float uy = fy * fy * (3.0f - 2.0f * fy);

    auto corner = [&](int cx, int cy) -> float {
        return u32_to_unit(hash_cell(static_cast<uint32_t>(cx), static_cast<uint32_t>(cy), 91U, seed));
    };

    const float a = corner(x0, y0);
    const float b = corner(x0 + 1, y0);
    const float c = corner(x0, y0 + 1);
    const float d = corner(x0 + 1, y0 + 1);
    const float top = a + (b - a) * ux;
    const float bot = c + (d - c) * ux;
    return top + (bot - top) * uy;
}

float sample_height_bilinear(const GridView& grid, float fx, float fy) noexcept {
    const size_t w = grid.width();
    const size_t h = grid.height();
    const float cx = std::clamp(fx, 0.0f, static_cast<float>(w - 1));
    const float cy = std::clamp(fy, 0.0f, static_cast<float>(h - 1));
    const size_t x0 = static_cast<size_t>(std::floor(cx));
    const size_t y0 = static_cast<size_t>(std::floor(cy));
    const size_t x1 = std::min(x0 + 1, w - 1);
    const size_t y1 = std::min(y0 + 1, h - 1);
    const float u = cx - static_cast<float>(x0);
    const float v = cy - static_cast<float>(y0);

    const float h00 = grid(x0, y0).height;
    const float h10 = grid(x1, y0).height;
    const float h01 = grid(x0, y1).height;
    const float h11 = grid(x1, y1).height;

    const float top = h00 + (h10 - h00) * u;
    const float bot = h01 + (h11 - h01) * u;
    return top + (bot - top) * v;
}

float cell_slope(const GridView& grid, size_t x, size_t y) noexcept {
    const size_t xm = (x > 0) ? x - 1 : 0;
    const size_t xp = std::min(x + 1, grid.width() - 1);
    const size_t ym = (y > 0) ? y - 1 : 0;
    const size_t yp = std::min(y + 1, grid.height() - 1);

    const float dx = (grid(xp, y).height - grid(xm, y).height) * 0.5f;
    const float dy = (grid(x, yp).height - grid(x, ym).height) * 0.5f;
    // Match the 3D normal vertical scale used in surface shading (kNormalZScale = 2.5).
    const float nx = -dx * 2.5f;
    const float ny = -dy * 2.5f;
    const float nz = 1.0f / std::sqrt(nx * nx + ny * ny + 1.0f);
    return 1.0f - nz;
}

} // namespace

std::vector<TreeInstance> generate_trees(const GridView& grid,
                                         const TerrainState& state,
                                         const BiomeTheme& theme) {
    std::vector<TreeInstance> trees;
    if (grid.width() < 2 || grid.height() < 2) return trees;

    const float density = std::clamp(state.forest_density, 0.0f, 1.0f);
    if (density <= 1e-4f) return trees;

    const size_t w = grid.width();
    const size_t h = grid.height();

    float max_height = 0.05f;
    for (size_t y = 0; y < h; ++y) {
        for (size_t x = 0; x < w; ++x) {
            max_height = std::max(max_height, grid(x, y).height);
        }
    }

    const uint32_t tree_seed = state.seed ^ 0x517CC1B7U;
    const float max_slope = theme.cliff_slope * 1.15f;
    const float treeline = std::max(theme.treeline, 0.15f);

    // Reserve roughly expected count to avoid repeated reallocations.
    trees.reserve(static_cast<size_t>(static_cast<float>(w * h) * density * 0.55f));

    for (size_t y = 0; y < h - 1; ++y) {
        for (size_t x = 0; x < w - 1; ++x) {
            const Cell& cell = grid(x, y);
            const float rel_h = cell.height / max_height;
            if (rel_h > treeline * 1.08f) continue;

            const float slope = cell_slope(grid, x, y);
            if (slope > max_slope) continue;

            // Smooth altitude fade approaching treeline & steep cliff edges.
            const float alt_fade = std::clamp((treeline * 1.08f - rel_h) / std::max(treeline * 0.35f, 0.08f), 0.0f, 1.0f);
            const float slope_fade = std::clamp((max_slope - slope) / std::max(max_slope * 0.45f, 0.05f), 0.0f, 1.0f);

            // Combine core forest_mask with organic grove clumping noise.
            const float grove = 0.55f + 0.75f * grove_noise(static_cast<float>(x), static_cast<float>(y), tree_seed);
            const float base_mask = (cell.terrain == TerrainType::Tree)
                ? std::max(cell.forest_mask, 0.65f)
                : cell.forest_mask * 0.85f;
            const float prob = std::clamp(base_mask * density * alt_fade * slope_fade * grove * 1.15f, 0.0f, 1.0f);
            if (prob <= 0.02f) continue;

            // Up to 2 sub-cell jittered candidates per cell in dense woodlands.
            const int slots = (prob > 0.62f) ? 2 : 1;
            for (int slot = 0; slot < slots; ++slot) {
                const uint32_t h0 = hash_cell(static_cast<uint32_t>(x), static_cast<uint32_t>(y),
                                              static_cast<uint32_t>(slot * 4 + 0), tree_seed);
                const float roll = u32_to_unit(h0);
                const float slot_prob = (slot == 0) ? prob : (prob - 0.52f) * 1.15f;
                if (roll >= slot_prob) continue;

                const uint32_t h1 = hash_cell(static_cast<uint32_t>(x), static_cast<uint32_t>(y),
                                              static_cast<uint32_t>(slot * 4 + 1), tree_seed);
                const uint32_t h2 = hash_cell(static_cast<uint32_t>(x), static_cast<uint32_t>(y),
                                              static_cast<uint32_t>(slot * 4 + 2), tree_seed);
                const uint32_t h3 = hash_cell(static_cast<uint32_t>(x), static_cast<uint32_t>(y),
                                              static_cast<uint32_t>(slot * 4 + 3), tree_seed);

                // Stratified sub-cell jitter keeps spacing natural and eliminates grid rows.
                const float jx = (slot == 0)
                    ? (0.08f + 0.84f * u32_to_unit(h1))
                    : (0.12f + 0.76f * u32_to_unit(h1));
                const float jy = (slot == 0)
                    ? (0.08f + 0.84f * u32_to_unit(h2))
                    : (0.12f + 0.76f * u32_to_unit(h2));

                const float tx = std::clamp(static_cast<float>(x) + jx, 0.05f, static_cast<float>(w - 1) - 0.05f);
                const float ty = std::clamp(static_cast<float>(y) + jy, 0.05f, static_cast<float>(h - 1) - 0.05f);
                const float gh = sample_height_bilinear(grid, tx, ty);
                const float pt_rel_h = gh / max_height;
                if (pt_rel_h > treeline * 1.06f) continue;

                // Determine species smoothly from altitude + biome conifer_ratio.
                const float species_roll = u32_to_unit(h3);
                const float alt_conifer_boost = std::clamp(pt_rel_h / treeline, 0.0f, 1.0f) * 0.45f;
                const float eff_conifer = std::clamp(theme.conifer_ratio + alt_conifer_boost, 0.0f, 1.0f);

                const float snow_zone = std::clamp(
                    (pt_rel_h - (theme.snow_line - 0.22f)) / 0.26f, 0.0f, 1.0f
                );
                const float snow_dust = snow_zone * theme.snow_cap_amount;

                TreeSpecies species = TreeSpecies::Pine;
                if (snow_dust > 0.42f && species_roll < eff_conifer + 0.25f) {
                    species = TreeSpecies::AlpineSnow;
                } else if (species_roll < eff_conifer * 0.55f) {
                    species = TreeSpecies::Pine;
                } else if (species_roll < eff_conifer) {
                    species = TreeSpecies::Spruce;
                } else {
                    species = TreeSpecies::Broadleaf;
                }

                const uint8_t sub_variant = static_cast<uint8_t>((h0 >> 24U) & 1U);
                const uint8_t variant = static_cast<uint8_t>(static_cast<uint8_t>(species) * 2U + sub_variant);

                // Trees are fuller in sheltered valleys, smaller/stunted near rocky treeline.
                const float size_rand = u32_to_unit(h3 ^ 0xA5A5A5A5U);
                const float vigor = 0.72f + 0.36f * alt_fade * slope_fade;
                const float scale = std::clamp((0.68f + 0.52f * size_rand) * vigor, 0.52f, 1.35f);

                const float tint_shift = u32_to_unit(h2 ^ 0x3C6EF35FU) * 2.0f - 1.0f;

                trees.push_back({
                    .x          = tx,
                    .y          = ty,
                    .ground_h   = gh,
                    .scale      = scale,
                    .variant    = variant,
                    .species    = species,
                    .tint_shift = tint_shift,
                    .snow_dust  = snow_dust
                });
            }
        }
    }

    // Strict back-to-front painter's order on screen (+Y down) for smooth alpha blending.
    std::sort(trees.begin(), trees.end(), [](const TreeInstance& a, const TreeInstance& b) {
        if (a.y != b.y) return a.y < b.y;
        return a.x < b.x;
    });

    return trees;
}

} // namespace dunjourno::core
