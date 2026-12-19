#pragma once

#include <vector>

#include "dunjourno/core/grid.hpp"
#include "dunjourno/geometry/iso_projection.hpp"
#include "dunjourno/geometry/math.hpp"

namespace dunjourno::geometry {

/// Directional sun lighting derived from the time of day (6:00 .. 18:00).
struct Lighting {
    Vec3  light_dir{ 0.0f, 0.0f, 1.0f }; ///< Unit vector toward the sun
    float ambient = 0.35f;               ///< Base illumination floor
    float diffuse = 0.80f;               ///< Lambertian sun strength

    static Lighting from_time_of_day(float hours) noexcept;
};

/// CPU-side tessellated terrain geometry, ready for any renderer backend.
struct TerrainMesh {
    std::vector<Triangle> triangles; ///< Painter-ordered (back to front), CCW on screen
    Bounds2 bounds;                  ///< World-pixel bounding box of all triangles
    int effective_subdiv = 1;        ///< Clamped subdivision resolution actually applied
};

/**
 * @brief Tessellates a GridView into sub-grid triangles with bilinear elevation,
 *        erosion roughness micro-jitter, 3D surface-normal shading, and CCW screen winding.
 *
 * Pure CPU computation — contains no Raylib or GPU dependencies.
 */
TerrainMesh build_terrain_mesh(const core::GridView& grid,
                               const IsoProjection& projection,
                               const Lighting& lighting,
                               int mesh_resolution = 4);

} // namespace dunjourno::geometry
