#pragma once

#include <cmath>
#include <cstdint>

namespace dunjourno::core {

/**
 * @brief Procedural terrain generation parameters (pure data model).
 *
 * Free of UI widget proxies, camera zoom, or lighting parameters so the
 * terrain grid is rebuilt only when generation inputs actually change.
 */
struct TerrainState {
    int      grid_size        = 128;   ///< Grid width & height in cells (32 .. 256)
    float    terrain_coverage = 0.25f; ///< Fraction of grid allocated to mountains (0.05 .. 1.00)
    float    peak_height      = 3.0f;  ///< Maximum terrain elevation (1.0 .. 8.0)
    float    erosion_drops_k  = 70.0f; ///< Hydraulic erosion droplets in thousands (10 .. 200)
    float    forest_density   = 0.40f; ///< Forest placement density (0.0 .. 1.0)
    uint32_t seed             = 42;    ///< Deterministic seed for heightmap, erosion & forest

    bool approx_equals(const TerrainState& other) const noexcept {
        return grid_size == other.grid_size &&
               seed == other.seed &&
               std::abs(terrain_coverage - other.terrain_coverage) < 1e-3f &&
               std::abs(peak_height - other.peak_height) < 1e-2f &&
               std::abs(erosion_drops_k - other.erosion_drops_k) < 0.1f &&
               std::abs(forest_density - other.forest_density) < 1e-3f;
    }
};

/**
 * @brief Scene presentation & tessellation settings independent of the generated Grid.
 *
 * Changing these re-tessellates and re-shades the mesh without re-running
 * hydraulic erosion or forest placement.
 */
struct ViewSettings {
    float time_of_day     = 15.0f; ///< Sun angle in hours (6.0 .. 18.0)
    int   mesh_resolution = 4;     ///< Sub-grid tessellation subdivisions per cell (1 .. 64)

    bool approx_equals(const ViewSettings& other) const noexcept {
        return mesh_resolution == other.mesh_resolution &&
               std::abs(time_of_day - other.time_of_day) < 1e-2f;
    }
};

} // namespace dunjourno::core
