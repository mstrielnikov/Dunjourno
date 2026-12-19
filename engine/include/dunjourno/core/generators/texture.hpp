#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

#include "dunjourno/core/biome_theme.hpp"
#include "dunjourno/core/generation.hpp"

namespace dunjourno::core {

/**
 * @brief Terrain Texture Generator (CPU fallback surface colours)
 *
 * Computes smooth weight-based biome RGB colours from elevation, slope,
 * erosion roughness, and forest_mask using the active BiomeTheme.
 * Forested cells receive natural forest-floor colouring rather than green squares.
 */
struct TerrainTextureGenerator {
    BiomeTheme theme = BiomeTheme::from_preset(BiomePreset::Alpine);

    TerrainTextureGenerator() = default;
    explicit TerrainTextureGenerator(const BiomeTheme& t) : theme(t.sanitized()) {}

    static float smoothstep(float edge0, float edge1, float x) noexcept {
        if (edge1 <= edge0) return x >= edge1 ? 1.0f : 0.0f;
        const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }

    static RgbF mix(RgbF a, RgbF b, float t) noexcept {
        return {
            a.r + (b.r - a.r) * t,
            a.g + (b.g - a.g) * t,
            a.b + (b.b - a.b) * t
        };
    }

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
                const float nx = -dx * 2.5f;
                const float ny = -dy * 2.5f;
                const float slope = 1.0f - 1.0f / std::sqrt(nx * nx + ny * ny + 1.0f);
                const float rel_h = cell.height / max_height;

                // Smooth biome blending mirroring the GPU splatting shader.
                RgbF col = mix(theme.meadow, theme.forest_floor,
                               smoothstep(0.15f, 0.75f, cell.forest_mask));
                col = mix(col, theme.highland,
                          smoothstep(theme.highland_line - 0.14f, theme.highland_line + 0.18f, rel_h));
                col = mix(col, theme.dirt,
                          smoothstep(0.08f, 0.36f, cell.roughness * 0.75f + slope * 0.6f) * 0.55f);
                col = mix(col, theme.rock,
                          smoothstep(theme.cliff_slope - 0.08f, theme.cliff_slope + 0.12f, slope));

                const float snow_alt = smoothstep(theme.snow_line - 0.10f, theme.snow_line + 0.12f, rel_h);
                const float snow_flat = 1.0f - smoothstep(theme.snow_slope_max - 0.10f, theme.snow_slope_max + 0.10f, slope);
                col = mix(col, theme.snow, snow_alt * snow_flat);

                cell.r = static_cast<uint8_t>(std::clamp(col.r * 255.0f, 0.0f, 255.0f));
                cell.g = static_cast<uint8_t>(std::clamp(col.g * 255.0f, 0.0f, 255.0f));
                cell.b = static_cast<uint8_t>(std::clamp(col.b * 255.0f, 0.0f, 255.0f));
            }
        }

        return {};
    }

    std::string get_name() const { return "TerrainTexture"; }
};

} // namespace dunjourno::core
