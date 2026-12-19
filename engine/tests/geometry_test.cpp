#include "dunjourno/core/grid.hpp"
#include "dunjourno/core/terrain_builder.hpp"
#include "dunjourno/geometry/iso_projection.hpp"
#include "dunjourno/geometry/terrain_mesh.hpp"
#include "test_runner.hpp"

using namespace dunjourno;

TEST(projection_round_trips) {
    const geometry::IsoProjection tilted{};
    const geometry::Vec2 s1 = tilted.project(14.5f, 9.25f, 1.8f);
    const geometry::Vec2 c1 = tilted.unproject(s1, 1.8f);
    CHECK_NEAR(c1.x, 14.5f, 1e-4f);
    CHECK_NEAR(c1.y, 9.25f, 1e-4f);

    geometry::IsoProjection iso{};
    iso.mode = geometry::ProjectionMode::Isometric;
    const geometry::Vec2 s2 = iso.project(14.5f, 9.25f, 1.8f);
    const geometry::Vec2 c2 = iso.unproject(s2, 1.8f);
    CHECK_NEAR(c2.x, 14.5f, 1e-4f);
    CHECK_NEAR(c2.y, 9.25f, 1e-4f);
}

TEST(projection_matches_tilted_25d_and_classic_iso) {
    const geometry::IsoProjection tilted{};
    const geometry::Vec2 st = tilted.project(3.0f, 2.0f, 0.5f);
    CHECK_NEAR(st.x, 3.0f * 32.0f, 1e-4f);
    CHECK_NEAR(st.y, 2.0f * 20.0f - 0.5f * 80.0f, 1e-4f);

    geometry::IsoProjection iso{};
    iso.mode = geometry::ProjectionMode::Isometric;
    const geometry::Vec2 si = iso.project(3.0f, 1.0f, 0.5f);
    CHECK_NEAR(si.x, (3.0f - 1.0f) * 32.0f, 1e-4f);
    CHECK_NEAR(si.y, (3.0f + 1.0f) * 16.0f - 0.5f * 80.0f, 1e-4f);
}

TEST(mesh_triangle_count_and_ccw_winding) {
    auto grid_res = core::Grid::create(16, 16);
    CHECK(grid_res.has_value());

    core::TerrainState state{ .grid_size = 16, .erosion_drops_k = 5.0f, .seed = 77U };
    CHECK(core::populate_terrain_grid(*grid_res, state).has_value());

    const geometry::IsoProjection proj{};
    const auto mesh = geometry::build_terrain_mesh(
        grid_res->view(), proj, geometry::Lighting::from_time_of_day(14.0f), 2
    );

    // (16 - 1) * (16 - 1) cells * (2 * 2) micro-quads * 2 triangles = 1800
    CHECK_EQ(mesh.triangles.size(), size_t{1800});
    CHECK(mesh.bounds.valid);

    for (const auto& tri : mesh.triangles) {
        // Every emitted triangle must have non-positive cross product (CCW on +Y-down screen).
        CHECK(geometry::cross(tri.p[0], tri.p[1], tri.p[2]) <= 1e-4f);
        for (const auto& p : tri.p) {
            CHECK(p.x >= mesh.bounds.min.x && p.x <= mesh.bounds.max.x);
            CHECK(p.y >= mesh.bounds.min.y && p.y <= mesh.bounds.max.y);
        }
    }
}

TEST(mesh_subdivision_caps_effective_resolution) {
    auto grid_res = core::Grid::create(128, 128);
    CHECK(grid_res.has_value());

    const geometry::IsoProjection proj{};
    const auto mesh = geometry::build_terrain_mesh(
        grid_res->view(), proj, geometry::Lighting::from_time_of_day(12.0f), 32
    );

    // 128 * subdiv <= 512 => effective_subdiv == 4
    CHECK_EQ(mesh.effective_subdiv, 4);
}

TEST(noon_sun_is_highest_overhead) {
    const auto noon = geometry::Lighting::from_time_of_day(12.0f);
    const auto dawn = geometry::Lighting::from_time_of_day(6.5f);
    CHECK(noon.light_dir.z > dawn.light_dir.z);
}
