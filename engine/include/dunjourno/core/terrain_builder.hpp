#pragma once

#include <expected>

#include "dunjourno/core/grid.hpp"
#include "dunjourno/core/terrain_state.hpp"

namespace dunjourno::core {

/**
 * @brief Executes the default Dunjourno terrain generation pipeline:
 *        HybridTerrain -> ForestMask -> ForestPlacement -> TerrainTexture.
 */
std::expected<void, GenError> populate_terrain_grid(Grid& grid, const TerrainState& state);

} // namespace dunjourno::core
