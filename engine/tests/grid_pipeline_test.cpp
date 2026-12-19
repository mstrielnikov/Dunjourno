#include <cstddef>

#include "dunjourno/core/grid.hpp"
#include "dunjourno/core/terrain_builder.hpp"
#include "dunjourno/core/terrain_state.hpp"
#include "test_runner.hpp"

using namespace dunjourno::core;

TEST(grid_rejects_zero_dimensions) {
    CHECK(!Grid::create(0, 32).has_value());
    CHECK(!Grid::create(32, 0).has_value());
}

TEST(pipeline_respects_mountain_coverage_share) {
    auto grid_res = Grid::create(64, 64);
    CHECK(grid_res.has_value());
    Grid& grid = *grid_res;

    TerrainState state;
    state.grid_size        = 64;
    state.terrain_coverage = 0.25f;
    state.erosion_drops_k  = 10.0f;
    state.forest_density   = 0.40f;
    state.seed             = 1337U;

    CHECK(populate_terrain_grid(grid, state).has_value());

    size_t mountains = 0;
    size_t trees = 0;
    size_t colored = 0;
    for (const auto& cell : grid.cells()) {
        if (cell.terrain == TerrainType::Mountain) ++mountains;
        if (cell.terrain == TerrainType::Tree) ++trees;
        if (cell.r > 0 || cell.g > 0 || cell.b > 0) ++colored;
    }

    const float ratio = static_cast<float>(mountains) / static_cast<float>(grid.size());
    CHECK_NEAR(ratio, 0.25f, 0.02f);
    CHECK(trees > 0);
    CHECK_EQ(colored, grid.size());
}

TEST(same_seed_produces_identical_terrain) {
    auto g1 = Grid::create(48, 48);
    auto g2 = Grid::create(48, 48);
    CHECK(g1.has_value() && g2.has_value());

    TerrainState state;
    state.grid_size       = 48;
    state.erosion_drops_k = 10.0f;
    state.seed            = 999U;

    CHECK(populate_terrain_grid(*g1, state).has_value());
    CHECK(populate_terrain_grid(*g2, state).has_value());

    bool identical = true;
    for (size_t i = 0; i < g1->size(); ++i) {
        const Cell& a = g1->cells()[i];
        const Cell& b = g2->cells()[i];
        if (a.height != b.height || a.terrain != b.terrain ||
            a.r != b.r || a.g != b.g || a.b != b.b) {
            identical = false;
            break;
        }
    }
    CHECK(identical);
}

TEST(different_seeds_change_terrain_layout) {
    auto g1 = Grid::create(48, 48);
    auto g2 = Grid::create(48, 48);
    CHECK(g1.has_value() && g2.has_value());

    TerrainState s1{ .grid_size = 48, .erosion_drops_k = 10.0f, .seed = 101U };
    TerrainState s2{ .grid_size = 48, .erosion_drops_k = 10.0f, .seed = 202U };

    CHECK(populate_terrain_grid(*g1, s1).has_value());
    CHECK(populate_terrain_grid(*g2, s2).has_value());

    size_t diffs = 0;
    for (size_t i = 0; i < g1->size(); ++i) {
        if (g1->cells()[i].terrain != g2->cells()[i].terrain ||
            g1->cells()[i].height != g2->cells()[i].height) {
            ++diffs;
        }
    }
    CHECK(diffs > 100);
}
