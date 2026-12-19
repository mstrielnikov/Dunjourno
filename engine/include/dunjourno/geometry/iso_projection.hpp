#pragma once

#include <cstdint>

#include "dunjourno/geometry/math.hpp"

namespace dunjourno::geometry {

enum class ProjectionMode : uint8_t {
    Tilted25D = 0, ///< Screen-aligned 2.5D tilted orthographic (rectangular footprint, no corner void)
    Isometric = 1  ///< Classic 45-degree 2:1 isometric diamond
};

/**
 * @brief Projection between grid space (x, y, height) and 2D world pixels.
 *
 * Tilted25D (default):
 *   screen.x = x * cell_w
 *   screen.y = y * cell_h - height * height_scale
 *
 * Isometric (45-degree diamond):
 *   screen.x = (x - y) * tile_half_w
 *   screen.y = (x + y) * tile_half_h - height * height_scale
 */
struct IsoProjection {
    ProjectionMode mode = ProjectionMode::Tilted25D;

    // Tilted 2.5D parameters (1.60:1 aspect ratio, ~38.7 deg camera pitch)
    float cell_w       = 32.0f;
    float cell_h       = 20.0f;

    // Classic 2:1 isometric parameters
    float tile_half_w  = 32.0f;
    float tile_half_h  = 16.0f;

    float height_scale = 80.0f;

    constexpr Vec2 project(float x, float y, float height) const noexcept {
        if (mode == ProjectionMode::Isometric) {
            return {
                (x - y) * tile_half_w,
                (x + y) * tile_half_h - height * height_scale
            };
        }
        return {
            x * cell_w,
            y * cell_h - height * height_scale
        };
    }

    /// Inverse projection onto the horizontal plane at `height` (cell picking).
    constexpr Vec2 unproject(Vec2 screen, float height = 0.0f) const noexcept {
        if (mode == ProjectionMode::Isometric) {
            const float diff = screen.x / tile_half_w;
            const float sum  = (screen.y + height * height_scale) / tile_half_h;
            return { (sum + diff) * 0.5f, (sum - diff) * 0.5f };
        }
        return {
            screen.x / cell_w,
            (screen.y + height * height_scale) / cell_h
        };
    }
};

} // namespace dunjourno::geometry
