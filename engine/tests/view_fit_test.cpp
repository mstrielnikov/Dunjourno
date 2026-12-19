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
