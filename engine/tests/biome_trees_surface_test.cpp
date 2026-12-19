#include <cmath>
#include <cstdint>

#include "dunjourno/core/biome_theme.hpp"
#include "dunjourno/core/grid.hpp"
#include "dunjourno/core/terrain_builder.hpp"
#include "dunjourno/core/tree.hpp"
#include "dunjourno/geometry/iso_projection.hpp"
#include "dunjourno/geometry/terrain_surface.hpp"
#include "test_runner.hpp"

using namespace dunjourno;

TEST(biome_presets_and_float_round_trip) {
    for (int i = 0; i < core::kBiomePresetCount; ++i) {
        const auto preset = static_cast<core::BiomePreset>(i);
        const core::BiomeTheme theme = core::BiomeTheme::from_preset(preset);
        CHECK(!core::biome_preset_name(preset).empty());
        CHECK(theme.snow_line >= 0.2f && theme.snow_line <= 1.15f);
        CHECK(theme.treeline >= 0.15f && theme.treeline <= 1.0f);

        const auto packed = theme.to_floats();
        core::BiomeTheme unpacked = core::BiomeTheme::from_floats(packed.data(), core::BiomeTheme::kFloatCount);
        unpacked.preset = theme.preset;
        CHECK(theme.approx_equals(unpacked));
    }
}

TEST(trees_are_deterministic_jittered_and_back_to_front) {
    auto grid_res = core::Grid::create(32, 32);
    CHECK(grid_res.has_value());

    core::TerrainState state{
        .grid_size = 32,
        .terrain_coverage = 0.25f,
        .peak_height = 3.0f,
        .erosion_drops_k = 5.0f,
        .forest_density = 0.65f,
        .seed = 123U
    };
    CHECK(core::populate_terrain_grid(*grid_res, state).has_value());

    const auto theme = core::BiomeTheme::from_preset(core::BiomePreset::Alpine);
    const auto trees_a = core::generate_trees(grid_res->view(), state, theme);
    const auto trees_b = core::generate_trees(grid_res->view(), state, theme);

    CHECK(!trees_a.empty());
    CHECK_EQ(trees_a.size(), trees_b.size());

    int non_integer_coords = 0;
    for (size_t i = 0; i < trees_a.size(); ++i) {
        CHECK_NEAR(trees_a[i].x, trees_b[i].x, 1e-6f);
        CHECK_NEAR(trees_a[i].y, trees_b[i].y, 1e-6f);
        CHECK(trees_a[i].variant < 8U);
        CHECK(trees_a[i].scale >= 0.50f && trees_a[i].scale <= 1.40f);
        if (std::fabs(trees_a[i].x - std::floor(trees_a[i].x)) > 0.01f) {
            ++non_integer_coords;
        }
        if (i > 0) {
            CHECK(trees_a[i].y >= trees_a[i - 1].y);
        }
    }
    CHECK(non_integer_coords > static_cast<int>(trees_a.size() / 2));

    // Zero forest density yields zero trees.
    state.forest_density = 0.0f;
    CHECK(core::generate_trees(grid_res->view(), state, theme).empty());
}

TEST(terrain_surface_maps_and_monotonic_depth) {
    auto grid_res = core::Grid::create(16, 16);
    CHECK(grid_res.has_value());

    core::TerrainState state{ .grid_size = 16, .erosion_drops_k = 5.0f, .seed = 77U };
    CHECK(core::populate_terrain_grid(*grid_res, state).has_value());

    const geometry::IsoProjection proj{};
    const auto surf = geometry::build_terrain_surface(grid_res->view(), proj, 2);

    CHECK_EQ(surf.map_width, size_t{16});
    CHECK_EQ(surf.map_height, size_t{16});
    CHECK_EQ(surf.normal_ao_rgba.size(), size_t{16 * 16 * 4});
    CHECK_EQ(surf.height_attr_rgba.size(), size_t{16 * 16 * 4});
    CHECK_EQ(surf.triangle_count(), size_t{1800});
    CHECK(surf.bounds.valid);

    // Orthographic depth must increase strictly from back edge (y=0) to front edge (y=H-1).
    const float z_back  = geometry::depth_for_grid_y(0.0f, 16);
    const float z_mid   = geometry::depth_for_grid_y(7.5f, 16);
    const float z_front = geometry::depth_for_grid_y(15.0f, 16);
    CHECK_NEAR(z_back, geometry::kSurfaceDepthBack, 1e-5f);
    CHECK_NEAR(z_front, geometry::kSurfaceDepthFront, 1e-5f);
    CHECK(z_back < z_mid && z_mid < z_front);

    for (size_t i = 0; i < surf.texcoords.size(); ++i) {
        CHECK(surf.texcoords[i] >= 0.0f && surf.texcoords[i] <= 1.0f);
    }

    // Atmosphere check: noon sun higher than dawn, dawn light warmer (lower blue) than noon.
    const auto noon = geometry::SunAtmosphere::from_time_of_day(12.0f);
    const auto dawn = geometry::SunAtmosphere::from_time_of_day(6.5f);
    CHECK(noon.sun_dir.z > dawn.sun_dir.z);
    CHECK(dawn.sun_color.z < noon.sun_color.z);
}
