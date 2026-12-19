#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

#include "dunjourno/core/generation.hpp"

namespace dunjourno::core {

/**
 * @brief Terrain Texture Generator
 *
 * Computes slope/steepness at each cell alongside relative elevation to
 * assign biome RGB colours (snow, rock, highland, grass, dirt, forest).
 */
struct TerrainTextureGenerator {
    std::expected<void, GenError> apply(Grid& grid) {
        const int w = static_cast<int>(grid.width());
        const int h = static_cast<int>(grid.height());

        float max_height = 0.01f;
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                max_height = std::max(
                    max_height,
                    grid(static_cast<size_t>(x), static_cast<size_t>(y)).height
                );
            }
        }

        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                Cell& cell = grid(static_cast<size_t>(x), static_cast<size_t>(y));

                float dx = 0.0f;
                float dy = 0.0f;
                if (x > 0 && x < w - 1) {
                    dx = (grid(static_cast<size_t>(x + 1), static_cast<size_t>(y)).height -
                          grid(static_cast<size_t>(x - 1), static_cast<size_t>(y)).height) * 0.5f;
                }
                if (y > 0 && y < h - 1) {
                    dy = (grid(static_cast<size_t>(x), static_cast<size_t>(y + 1)).height -
                          grid(static_cast<size_t>(x), static_cast<size_t>(y - 1)).height) * 0.5f;
                }
                const float steepness = std::sqrt(dx * dx + dy * dy);
                const float rel_h = cell.height / max_height;

                uint8_t r = 60, g = 140, b = 60; // Base Grass
                if (cell.terrain == TerrainType::Tree) {
                    r = 30; g = 100; b = 30;
                } else if (cell.terrain == TerrainType::Mountain) {
                    if (rel_h > 0.75f && steepness < 0.05f) {
                        r = 240; g = 240; b = 250; // Snow
                    } else if (steepness > 0.05f) {
                        const float grey = 80.0f + 50.0f * rel_h;
                        r = static_cast<uint8_t>(grey);
                        g = static_cast<uint8_t>(grey);
                        b = static_cast<uint8_t>(grey + 5.0f);
                    } else if (rel_h > 0.4f) {
                        r = 110; g = 95; b = 75;   // Mid-altitude rock
                    } else {
                        r = 90; g = 130; b = 80;   // Low highland grass
                    }
                } else if (cell.terrain == TerrainType::Grass && steepness > 0.08f) {
                    r = 139; g = 115; b = 85;       // Dirt slope
                }

                cell.r = r;
                cell.g = g;
                cell.b = b;
            }
        }

        return {};
    }

    std::string get_name() const { return "TerrainTexture"; }
};

} // namespace dunjourno::core
