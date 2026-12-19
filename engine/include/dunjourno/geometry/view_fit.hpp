#pragma once

#include <algorithm>

#include "dunjourno/geometry/iso_projection.hpp"
#include "dunjourno/geometry/math.hpp"

namespace dunjourno::geometry {

/// Screen-space rectangle available to the scene, in device pixels.
struct Viewport {
    float x      = 0.0f;
    float y      = 0.0f;
    float width  = 0.0f;
    float height = 0.0f;

    bool operator==(const Viewport&) const = default;
};

/// Usable terrain domain in grid coordinates [min_x, max_x] x [min_y, max_y].
struct GridBounds {
    float min_x = 0.0f;
    float max_x = 0.0f;
    float min_y = 0.0f;
    float max_y = 0.0f;

    float width()  const noexcept { return std::max(0.0f, max_x - min_x); }
    float height() const noexcept { return std::max(0.0f, max_y - min_y); }
    bool  valid()  const noexcept { return max_x > min_x && max_y > min_y; }
};

/**
 * @brief Uniform world -> screen mapping between world pixels and a viewport.
 *
 * `scale == 0` means there is nothing to fit (empty bounds or viewport).
 */
struct ViewFit {
    float scale = 0.0f;
    Vec2 world_center;
    Vec2 screen_center;

    bool valid() const noexcept { return scale > 0.0f; }

    constexpr Vec2 to_screen(Vec2 p) const noexcept {
        return {
            (p.x - world_center.x) * scale + screen_center.x,
            (p.y - world_center.y) * scale + screen_center.y
        };
    }

    constexpr Vec2 to_world(Vec2 screen) const noexcept {
        return {
            (screen.x - screen_center.x) / scale + world_center.x,
            (screen.y - screen_center.y) / scale + world_center.y
        };
    }
};

/// Fits an axis-aligned world box inside `viewport` ("contain" framing with padding).
inline ViewFit fit_bounds(const Bounds2& world, const Viewport& viewport, float padding) noexcept {
    ViewFit fit;
    if (!world.valid || viewport.width <= 0.0f || viewport.height <= 0.0f) return fit;

    const float avail_w = std::max(1.0f, viewport.width  - 2.0f * padding);
    const float avail_h = std::max(1.0f, viewport.height - 2.0f * padding);
    const float world_w = std::max(world.width(),  1e-6f);
    const float world_h = std::max(world.height(), 1e-6f);

    fit.scale         = std::min(avail_w / world_w, avail_h / world_h);
    fit.world_center  = { (world.min.x + world.max.x) * 0.5f, (world.min.y + world.max.y) * 0.5f };
    fit.screen_center = { viewport.x + viewport.width * 0.5f, viewport.y + viewport.height * 0.5f };
    return fit;
}

/// Scales an axis-aligned world box to completely cover `viewport` ("cover" framing).
/// Guarantees zero empty background bars or corners at `user_zoom >= 1.0`.
inline ViewFit fit_cover(const Bounds2& world, const Viewport& viewport) noexcept {
    ViewFit fit;
    if (!world.valid || viewport.width <= 0.0f || viewport.height <= 0.0f) return fit;

    const float world_w = std::max(world.width(),  1e-6f);
    const float world_h = std::max(world.height(), 1e-6f);

    fit.scale         = std::max(viewport.width / world_w, viewport.height / world_h);
    fit.world_center  = { (world.min.x + world.max.x) * 0.5f, (world.min.y + world.max.y) * 0.5f };
    fit.screen_center = { viewport.x + viewport.width * 0.5f, viewport.y + viewport.height * 0.5f };
    return fit;
}

/**
 * @brief Clamps a world-space camera `pan` offset (relative to `fit.world_center`)
 *        against `world` bounds at `effective_scale = fit.scale * user_zoom`.
 *
 * Axes where the scaled scene fits completely inside `viewport` remain centered
 * (`pan = 0`). Axes that overflow `viewport` can pan smoothly up to the exact
 * edges of `world` without going outside the scene.
 */
inline Vec2 clamp_bounds_pan(Vec2 pan,
                             const Bounds2& world,
                             const Viewport& viewport,
                             const ViewFit& fit,
                             float user_zoom) noexcept {
    if (!world.valid || !fit.valid()) return { 0.0f, 0.0f };

    const float scale = std::max(fit.scale, fit.scale * std::max(1.0f, user_zoom));
    const float vis_w = viewport.width  / scale;
    const float vis_h = viewport.height / scale;

    const float max_pan_x = std::max(0.0f, (world.width()  - vis_w) * 0.5f);
    const float max_pan_y = std::max(0.0f, (world.height() - vis_h) * 0.5f);

    return {
        std::clamp(pan.x, -max_pan_x, max_pan_x),
        std::clamp(pan.y, -max_pan_y, max_pan_y)
    };
}

/**
 * @brief Grid-to-grid "cover" framing: scales the isometric terrain so every
 *        corner of `viewport` lies strictly inside `bounds` (no scene floating
 *        in empty space).
 *
 * At `user_zoom == 1.0`, the viewport fills the largest rectangle inscribed in
 * the isometric terrain diamond. Higher zoom levels shrink the viewport
 * footprint inside `bounds`, unlocking bounded panning.
 */
inline ViewFit fit_grid_cover(const GridBounds& bounds,
                              const IsoProjection& proj,
                              const Viewport& viewport) noexcept {
    ViewFit fit;
    if (!bounds.valid() || viewport.width <= 0.0f || viewport.height <= 0.0f) return fit;

    const float min_span = std::min(bounds.width(), bounds.height());
    const float grid_footprint =
        (viewport.width / proj.tile_half_w + viewport.height / proj.tile_half_h) * 0.5f;

    fit.scale         = grid_footprint / min_span;
    fit.world_center  = proj.project(
        (bounds.min_x + bounds.max_x) * 0.5f,
        (bounds.min_y + bounds.max_y) * 0.5f,
        0.0f
    );
    fit.screen_center = {
        viewport.x + viewport.width * 0.5f,
        viewport.y + viewport.height * 0.5f
    };
    return fit;
}

/**
 * @brief Clamps a world-space camera `pan` offset (relative to `fit.world_center`)
 *        so all four corners of `viewport` remain inside the terrain `bounds`.
 *
 * Clamping happens independently along grid axes (gx, gy), so dragging into a
 * diagonal isometric border glides smoothly along the edge without exposing
 * empty background outside the scene.
 */
inline Vec2 clamp_grid_pan(Vec2 pan,
                           const GridBounds& bounds,
                           const IsoProjection& proj,
                           const Viewport& viewport,
                           const ViewFit& fit,
                           float user_zoom) noexcept {
    if (!bounds.valid() || !fit.valid()) return { 0.0f, 0.0f };

    const float scale = std::max(fit.scale, fit.scale * std::max(1.0f, user_zoom));
    const float half_e =
        (viewport.width / proj.tile_half_w + viewport.height / proj.tile_half_h) / (4.0f * scale);

    const Vec2 g = proj.unproject(fit.world_center + pan, 0.0f);

    auto clamp_axis = [](float val, float lo, float hi) noexcept {
        return (lo >= hi) ? (lo + hi) * 0.5f : std::clamp(val, lo, hi);
    };

    const float gx = clamp_axis(g.x, bounds.min_x + half_e, bounds.max_x - half_e);
    const float gy = clamp_axis(g.y, bounds.min_y + half_e, bounds.max_y - half_e);

    return proj.project(gx, gy, 0.0f) - fit.world_center;
}

} // namespace dunjourno::geometry
