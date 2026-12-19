#pragma once

#include <cstdint>
#include <vector>

#include "dunjourno/core/biome_theme.hpp"
#include "dunjourno/core/grid.hpp"
#include "dunjourno/core/terrain_state.hpp"

namespace dunjourno::core {

/// Tree morphology archetypes mapped to pairs of variants in the 8-tile atlas.
enum class TreeSpecies : uint8_t {
    Pine       = 0, ///< Tall tapered conifer (atlas tiles 0..1)
    Spruce     = 1, ///< Full dense cascading conifer (atlas tiles 2..3)
    Broadleaf  = 2, ///< Organic multi-lobe deciduous canopy (atlas tiles 4..5)
    AlpineSnow = 3  ///< Stunted high-altitude snow-dusted conifer (atlas tiles 6..7)
};

/// Single procedural tree positioned in continuous sub-cell grid coordinates.
struct TreeInstance {
    float       x          = 0.0f; ///< Grid X in [0, width - 1]
    float       y          = 0.0f; ///< Grid Y in [0, height - 1]
    float       ground_h   = 0.0f; ///< Bilinearly sampled terrain elevation at (x, y)
    float       scale      = 1.0f; ///< World scale multiplier (0.55 .. 1.35)
    uint8_t     variant    = 0;    ///< Sprite atlas tile index (0 .. 7)
    TreeSpecies species    = TreeSpecies::Pine;
    float       tint_shift = 0.0f; ///< Per-tree colour variation (-1.0 .. +1.0)
    float       snow_dust  = 0.0f; ///< Altitude-driven snow dusting (0.0 .. 1.0)
};

/**
 * @brief Generates deterministic, sub-cell jittered TreeInstances sorted back-to-front by `y`.
 *
 * Pure CPU computation — zero rendering or Raylib dependencies.
 * Respects `forest_mask`, `forest_density`, slope steepness, and `theme.treeline`.
 */
std::vector<TreeInstance> generate_trees(const GridView& grid,
                                         const TerrainState& state,
                                         const BiomeTheme& theme);

} // namespace dunjourno::core
