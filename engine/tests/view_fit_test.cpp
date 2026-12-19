#include "dunjourno/geometry/view_fit.hpp"
#include "test_runner.hpp"

using namespace dunjourno::geometry;

TEST(wide_bounds_fill_viewport_width) {
    Bounds2 b;
    b.add({ -200.0f, -50.0f });
    b.add({  200.0f,  50.0f });

    const ViewFit fit = fit_bounds(b, { 0.0f, 0.0f, 800.0f, 600.0f }, 0.0f);
    CHECK(fit.valid());
    CHECK_NEAR(fit.scale, 2.0f, 1e-4f);
    CHECK_NEAR(fit.to_screen({ -200.0f, 0.0f }).x, 0.0f, 1e-3f);
    CHECK_NEAR(fit.to_screen({  200.0f, 0.0f }).x, 800.0f, 1e-3f);
}

TEST(tall_bounds_fill_viewport_height) {
    Bounds2 b;
    b.add({ -50.0f, -200.0f });
    b.add({  50.0f,  200.0f });

    const ViewFit fit = fit_bounds(b, { 0.0f, 0.0f, 800.0f, 400.0f }, 0.0f);
    CHECK(fit.valid());
    CHECK_NEAR(fit.scale, 1.0f, 1e-4f);
    CHECK_NEAR(fit.to_screen({ 0.0f, -200.0f }).y, 0.0f, 1e-3f);
    CHECK_NEAR(fit.to_screen({ 0.0f,  200.0f }).y, 400.0f, 1e-3f);
}

TEST(padding_and_viewport_offset_are_respected) {
    Bounds2 b;
    b.add({ 0.0f, 0.0f });
    b.add({ 100.0f, 100.0f });

    const ViewFit fit = fit_bounds(b, { 20.0f, 60.0f, 240.0f, 240.0f }, 20.0f);
    CHECK(fit.valid());
    CHECK_NEAR(fit.scale, 2.0f, 1e-4f);
    CHECK_NEAR(fit.to_screen({ 0.0f, 0.0f }).x, 40.0f, 1e-3f);
    CHECK_NEAR(fit.to_screen({ 0.0f, 0.0f }).y, 80.0f, 1e-3f);
}

TEST(invalid_bounds_or_viewport_returns_invalid_fit) {
    Bounds2 empty;
    CHECK(!fit_bounds(empty, { 0.0f, 0.0f, 400.0f, 300.0f }, 10.0f).valid());

    Bounds2 b;
    b.add({ 0.0f, 0.0f });
    b.add({ 10.0f, 10.0f });
    CHECK(!fit_bounds(b, { 0.0f, 0.0f, 0.0f, 300.0f }, 10.0f).valid());
}

TEST(zoom_around_view_fit_keeps_world_center_anchored) {
    Bounds2 b;
    b.add({ -100.0f, -50.0f });
    b.add({  100.0f,  50.0f });

    const ViewFit base = fit_bounds(b, { 0.0f, 0.0f, 800.0f, 400.0f }, 0.0f);
    const ViewFit zoomed_in  = { base.scale * 2.0f, base.world_center, base.screen_center };
    const ViewFit zoomed_out = { base.scale * 0.5f, base.world_center, base.screen_center };

    CHECK_NEAR(zoomed_in.to_screen(base.world_center).x, base.screen_center.x, 1e-4f);
    CHECK_NEAR(zoomed_in.to_screen(base.world_center).y, base.screen_center.y, 1e-4f);
    CHECK_NEAR(zoomed_out.to_screen(base.world_center).x, base.screen_center.x, 1e-4f);
    CHECK_NEAR(zoomed_out.to_screen(base.world_center).y, base.screen_center.y, 1e-4f);
}

TEST(grid_cover_fills_all_four_viewport_corners_inside_grid) {
    IsoProjection proj{};
    proj.mode = ProjectionMode::Isometric;
    const GridBounds gb{ 0.5f, 126.5f, 0.5f, 126.5f };
    const Viewport vp{ 0.0f, 0.0f, 820.0f, 520.0f };

    const ViewFit fit = fit_grid_cover(gb, proj, vp);
    CHECK(fit.valid());

    // Every corner of the viewport must map strictly inside the grid domain (no empty void).
    const Vec2 corners[4] = {
        { vp.x, vp.y },
        { vp.x + vp.width, vp.y },
        { vp.x, vp.y + vp.height },
        { vp.x + vp.width, vp.y + vp.height }
    };
    for (const Vec2 c : corners) {
        const Vec2 g = proj.unproject(fit.to_world(c), 0.0f);
        CHECK(g.x >= gb.min_x - 1e-3f && g.x <= gb.max_x + 1e-3f);
        CHECK(g.y >= gb.min_y - 1e-3f && g.y <= gb.max_y + 1e-3f);
    }

    // At zoom == 1.0 on a square grid, panning cannot move outside the cover framing.
    const Vec2 p = clamp_grid_pan({ 5000.0f, -3000.0f }, gb, proj, vp, fit, 1.0f);
    CHECK_NEAR(p.x, 0.0f, 1e-3f);
    CHECK_NEAR(p.y, 0.0f, 1e-3f);
}

TEST(zoomed_pan_clamping_allows_dragging_without_exposing_void) {
    IsoProjection proj{};
    proj.mode = ProjectionMode::Isometric;
    const GridBounds gb{ 0.5f, 126.5f, 0.5f, 126.5f };
    const Viewport vp{ 0.0f, 0.0f, 820.0f, 520.0f };
    const ViewFit fit = fit_grid_cover(gb, proj, vp);

    const float zoom = 2.5f;
    const Vec2 extreme_pans[4] = {
        {  99999.0f,  99999.0f },
        { -99999.0f,  99999.0f },
        {  99999.0f, -99999.0f },
        { -99999.0f, -99999.0f }
    };
    const Vec2 corners[4] = {
        { vp.x, vp.y },
        { vp.x + vp.width, vp.y },
        { vp.x, vp.y + vp.height },
        { vp.x + vp.width, vp.y + vp.height }
    };

    for (const Vec2 raw_pan : extreme_pans) {
        const Vec2 clamped = clamp_grid_pan(raw_pan, gb, proj, vp, fit, zoom);
        // Should actually allow non-zero panning when zoomed in.
        CHECK(std::fabs(clamped.x) > 10.0f || std::fabs(clamped.y) > 10.0f);

        const ViewFit zoomed_view{ fit.scale * zoom, fit.world_center + clamped, fit.screen_center };
        for (const Vec2 c : corners) {
            const Vec2 g = proj.unproject(zoomed_view.to_world(c), 0.0f);
            CHECK(g.x >= gb.min_x - 1e-3f && g.x <= gb.max_x + 1e-3f);
            CHECK(g.y >= gb.min_y - 1e-3f && g.y <= gb.max_y + 1e-3f);
        }
    }
}

TEST(bounds_pan_locks_axes_that_fit_and_clamps_overflowing_axes) {
    Bounds2 world;
    world.add({ -400.0f, -200.0f });
    world.add({  400.0f,  200.0f }); // 800 x 400 world box (2:1)

    const Viewport vp{ 0.0f, 0.0f, 800.0f, 600.0f };
    const ViewFit fit = fit_bounds(world, vp, 0.0f); // scale = 1.0

    // At 1.0x the whole scene fits: pan is locked at (0, 0).
    const Vec2 p1 = clamp_bounds_pan({ 300.0f, -200.0f }, world, vp, fit, 1.0f);
    CHECK_NEAR(p1.x, 0.0f, 1e-4f);
    CHECK_NEAR(p1.y, 0.0f, 1e-4f);

    // At 1.25x: scaled world is 1000 x 500 inside 800 x 600.
    // X overflows (can pan up to (800 - 800/1.25)/2 = 80 world units), Y still fits (locked at 0).
    const Vec2 p2 = clamp_bounds_pan({ 500.0f, 500.0f }, world, vp, fit, 1.25f);
    CHECK_NEAR(p2.x, 80.0f, 1e-3f);
    CHECK_NEAR(p2.y, 0.0f, 1e-4f);

    // At 2.0x: scaled world is 1600 x 800 inside 800 x 600.
    // Both X (max_pan = 200) and Y (max_pan = 50) unlock and clamp cleanly at scene edges.
    const Vec2 p3 = clamp_bounds_pan({ -999.0f, 999.0f }, world, vp, fit, 2.0f);
    CHECK_NEAR(p3.x, -200.0f, 1e-3f);
    CHECK_NEAR(p3.y,   50.0f, 1e-3f);
}

TEST(tilted_rect_cover_fills_viewport_with_zero_empty_corners) {
    const IsoProjection proj{}; // Tilted25D: 32 x 20 (1.60 aspect)
    const Vec2 tl = proj.project(0.0f, 0.0f, 0.0f);
    const Vec2 br = proj.project(127.0f, 127.0f, 0.0f);
    Bounds2 cover;
    cover.add(tl);
    cover.add(br);

    const Viewport vp{ 0.0f, 0.0f, 960.0f, 600.0f }; // exact 1.60 aspect
    const ViewFit fit = fit_cover(cover, vp);
    CHECK(fit.valid());

    // All four viewport corners land right on the terrain rectangle — zero void!
    const Vec2 w_tl = fit.to_world({ 0.0f, 0.0f });
    const Vec2 w_br = fit.to_world({ 960.0f, 600.0f });
    CHECK_NEAR(w_tl.x, cover.min.x, 1e-2f);
    CHECK_NEAR(w_tl.y, cover.min.y, 1e-2f);
    CHECK_NEAR(w_br.x, cover.max.x, 1e-2f);
    CHECK_NEAR(w_br.y, cover.max.y, 1e-2f);
}
