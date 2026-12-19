#include "dunjourno/core/terrain_builder.hpp"

#include <algorithm>
#include <utility>

#include "dunjourno/core/generators/forest.hpp"
#include "dunjourno/core/generators/hybrid.hpp"
#include "dunjourno/core/generators/texture.hpp"
#include "dunjourno/core/pipeline.hpp"

namespace dunjourno::core {

std::expected<void, GenError> populate_terrain_grid(Grid& grid, const TerrainState& state) {
    HybridTerrainGenerator hybrid;
    hybrid.terrain_coverage = std::clamp(state.terrain_coverage, 0.0f, 1.0f);
    hybrid.peak_height      = std::max(0.1f, state.peak_height);
    hybrid.num_droplets     = std::max(0, static_cast<int>(state.erosion_drops_k * 1000.0f));
    hybrid.seed             = state.seed;

    const float forest_density = std::clamp(state.forest_density, 0.0f, 1.0f);
    const uint32_t forest_seed = state.seed ^ 0x9E3779B9U;

    auto pipeline = Pipeline(
        std::move(hybrid),
        ForestMaskGenerator{ 0.6f, 2.0f },
        ForestPlacementGenerator{ forest_density, forest_seed },
        TerrainTextureGenerator{}
    );
    return pipeline.execute(grid);
}

} // namespace dunjourno::core
