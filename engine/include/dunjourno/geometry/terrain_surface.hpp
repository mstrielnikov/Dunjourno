#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "dunjourno/core/grid.hpp"
#include "dunjourno/geometry/iso_projection.hpp"
#include "dunjourno/geometry/math.hpp"

namespace dunjourno::geometry {

/// Orthographic depth range inside Raylib's 2D projection [0.0 (near) .. -1.0 (far)].
inline constexpr float kSurfaceDepthBack  = -0.90f; ///< Furthest row (y = 0)
inline constexpr float kSurfaceDepthFront = -0.10f; ///< Closest row (y = H - 1)

/// Maps continuous grid Y coordinate to orthographic Z depth (larger Y => closer to camera).
inline constexpr float depth_for_grid_y(float fy, size_t grid_height) noexcept {
    const float denom = (grid_height > 1) ? static_cast<float>(grid_height - 1) : 1.0f;
    const float t = std::clamp(fy / denom, 0.0f, 1.0f);
    return kSurfaceDepthBack + (kSurfaceDepthFront - kSurfaceDepthBack) * t;
}

/// Physically inspired sun & sky lighting parameters derived from time of day (6h .. 18h).
struct SunAtmosphere {
    Vec3  sun_dir{ 0.0f, 0.0f, 1.0f };    ///< Unit vector pointing toward the sun
    Vec3  sun_color{ 1.0f, 0.96f, 0.88f }; ///< Warm direct sun colour
    Vec3  sky_color{ 0.48f, 0.60f, 0.78f }; ///< Cool hemisphere sky ambient colour
    float sun_intensity = 1.0f;            ///< Direct light strength
    float ambient_strength = 0.38f;        ///< Sky fill strength

    static SunAtmosphere from_time_of_day(float hours) noexcept;
};

/**
 * @brief GPU-ready terrain surface data built purely on CPU (no Raylib/GL dependencies).
 *
 * Supplies two bilinear-sampled RGBA8 attribute textures alongside projected
 * non-indexed triangle vertex/UV buffers with orthographic Z depth for hardware
 * occlusion of trees and shadows behind mountain ridges.
 */
struct TerrainSurface {
    size_t map_width  = 0;
    size_t map_height = 0;
    float  max_height = 1.0f;
    int    effective_subdiv = 1;

    /// RGBA8: R = nx*0.5+0.5, G = ny*0.5+0.5, B = nz, A = valley Ambient Occlusion
    std::vector<uint8_t> normal_ao_rgba;

    /// RGBA8: R = height/max_height, G = smoothed forest_mask, B = roughness, A = smoothed mountain_mask
    std::vector<uint8_t> height_attr_rgba;

    /// Non-indexed triangle vertices (3 floats/vertex: sx, sy, z_depth) and UVs (2 floats/vertex: u, v)
    std::vector<float> positions;
    std::vector<float> texcoords;

    Bounds2 bounds{};

    size_t vertex_count()   const noexcept { return positions.size() / 3; }
    size_t triangle_count() const noexcept { return vertex_count() / 3; }
    bool   empty()          const noexcept { return positions.empty(); }
};

/**
 * @brief Builds GPU-ready surface textures (normal+AO, height+attributes) and
 *        projected UV-mapped triangle buffers from a GridView.
 */
TerrainSurface build_terrain_surface(const core::GridView& grid,
                                     const IsoProjection& projection,
                                     int mesh_resolution = 4);

} // namespace dunjourno::geometry
