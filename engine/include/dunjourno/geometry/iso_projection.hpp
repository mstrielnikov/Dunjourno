#pragma once

#include "dunjourno/geometry/math.hpp"

namespace dunjourno::geometry {

/**
 * @brief 2:1 isometric projection between grid space (x, y, height) and world pixels.
 *
 *   screen.x = (x - y) * tile_half_w
 *   screen.y = (x + y) * tile_half_h - height * height_scale
 */
struct IsoProjection {
    float tile_half_w  = 32.0f;
    float tile_half_h  = 16.0f;
    float height_scale = 80.0f;

    constexpr Vec2 project(float x, float y, float height) const noexcept {
        return {
            (x - y) * tile_half_w,
            (x + y) * tile_half_h - height * height_scale
        };
    }

    /// Inverse projection onto the horizontal plane at `height` (cell picking).
    constexpr Vec2 unproject(Vec2 screen, float height = 0.0f) const noexcept {
        const float diff = screen.x / tile_half_w;
        const float sum  = (screen.y + height * height_scale) / tile_half_h;
        return { (sum + diff) * 0.5f, (sum - diff) * 0.5f };
    }
};

} // namespace dunjourno::geometry
