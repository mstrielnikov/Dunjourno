#include "dunjourno/app/app.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <utility>

#include "dunjourno/core/terrain_builder.hpp"
#include "dunjourno/platform/diagnostics.hpp"
#include "dunjourno/ui/hud.hpp"

namespace dunjourno {

namespace {

constexpr float kMinZoom = 1.0f; ///< 1.0 = whole terrain fills viewport edge-to-edge (no void)
constexpr float kMaxZoom = 6.0f;

int to_device_pixels(int logical, float ratio) noexcept {
    return std::max(1, static_cast<int>(std::lround(static_cast<float>(logical) * ratio)));
}

uint32_t advance_seed(uint32_t current) noexcept {
    uint32_t x = (current == 0U) ? 0x6D2B79F5U : current;
    x ^= x << 13U;
    x ^= x >> 17U;
    x ^= x << 5U;
    return (x == 0U) ? 42U : x;
}

} // namespace

void App::set_external_state(int grid_size, float terrain_coverage, float peak_height,
                             float erosion_drops_k, float forest_density, uint32_t seed) {
    state_.grid_size        = std::clamp(grid_size, 32, 256);
    state_.terrain_coverage = std::clamp(terrain_coverage, 0.05f, 1.0f);
    state_.peak_height      = std::clamp(peak_height, 1.0f, 8.0f);
    state_.erosion_drops_k  = std::clamp(erosion_drops_k, 10.0f, 200.0f);
    state_.forest_density   = std::clamp(forest_density, 0.0f, 1.0f);
    if (seed != 0U) state_.seed = seed;
}

void App::regenerate(uint32_t seed) {
    state_.seed = (seed != 0U) ? seed : advance_seed(state_.seed);
}

void App::set_view_settings(float time_of_day, int mesh_resolution) {
    view_.time_of_day     = std::clamp(time_of_day, 6.0f, 18.0f);
    view_.mesh_resolution = std::clamp(mesh_resolution, 1, 64);
}

void App::set_biome_preset(core::BiomePreset preset) {
    set_theme(core::BiomeTheme::from_preset(preset));
}

void App::set_theme(const core::BiomeTheme& theme) {
    const core::BiomeTheme clean = theme.sanitized();
    if (!theme_.approx_equals(clean)) {
        theme_ = clean;
        theme_dirty_ = true;
    }
}

bool App::set_material_pack_rgba(const uint8_t* rgba, int width, int height,
                                 float blend, float tile_scale) {
    return renderer_.set_material_pack_rgba(rgba, width, height, blend, tile_scale);
}

void App::clear_material_pack() {
    renderer_.clear_material_pack();
}

void App::set_camera_mode(bool interactive) {
    if (options_.interactive_camera == interactive) return;
    options_.interactive_camera = interactive;
    dragging_scene_ = false;
}

void App::set_zoom(float zoom) {
    user_zoom_ = std::clamp(zoom, kMinZoom, kMaxZoom);
}

void App::zoom_by(float factor) {
    if (factor > 0.0f && std::isfinite(factor)) {
        set_zoom(user_zoom_ * factor);
    }
}

void App::reset_camera() {
    pan_ = { 0.0f, 0.0f };
    user_zoom_ = 1.0f;
}

void App::resize(int width, int height, float pixel_ratio) {
    options_.pixel_ratio = std::clamp(pixel_ratio, 0.5f, 4.0f);
    const int w = to_device_pixels(width, options_.pixel_ratio);
    const int h = to_device_pixels(height, options_.pixel_ratio);
    if (w != GetScreenWidth() || h != GetScreenHeight()) {
        SetWindowSize(w, h);
    }
}

void App::set_overlays(bool show_controls, bool show_hud) {
    options_.show_controls = show_controls;
    options_.show_hud = show_hud;
}

void App::set_background(Color color) {
    options_.background = color;
}

bool App::init(const char* title, int width, int height, const AppOptions& options) {
    options_ = options;
    options_.pixel_ratio = std::clamp(options_.pixel_ratio, 0.5f, 4.0f);

    InitWindow(to_device_pixels(width, options_.pixel_ratio),
               to_device_pixels(height, options_.pixel_ratio), title);
    if (!IsWindowReady()) return false;

    gpu_name_ = platform::get_gpu_name();
    if (!renderer_.init()) {
        std::cerr << "Failed to initialize GPU terrain shaders\n";
        CloseWindow();
        return false;
    }

    theme_dirty_ = true;
    rebuild_grid();
    return true;
}

void App::shutdown() {
    renderer_.release();
    CloseWindow();
}

void App::frame() {
    // 1. Sync dirty data: grid -> surface VBO -> trees -> live shader uniforms.
    const bool grid_dirty = !grid_ || !state_.approx_equals(last_state_);
    if (grid_dirty) {
        rebuild_grid();
    }

    if (view_.mesh_resolution != last_view_.mesh_resolution) {
        rebuild_surface();
    }

    if (theme_dirty_ || !theme_.approx_equals(last_theme_)) {
        const bool placement_changed = grid_dirty || theme_.tree_placement_differs(last_theme_);
        renderer_.set_theme(theme_);
        if (placement_changed && grid_) {
            rebuild_trees();
        }
        last_theme_ = theme_;
        theme_dirty_ = false;
    }

    if (std::abs(view_.time_of_day - last_view_.time_of_day) >= 1e-3f) {
        renderer_.set_atmosphere(geometry::SunAtmosphere::from_time_of_day(view_.time_of_day));
        last_view_.time_of_day = view_.time_of_day;
    }

    const geometry::Viewport viewport = scene_viewport();
    const geometry::ViewFit fit = geometry::fit_cover(cover_bounds_, viewport);

    if (options_.interactive_camera) {
        update_camera(fit);
    }
    pan_ = geometry::clamp_bounds_pan(pan_, cover_bounds_, viewport, fit, user_zoom_);

    // 2. Render frame live on GPU at native 1:1 HiDPI resolution.
    BeginDrawing();
        ClearBackground(options_.background);

        if (fit.valid()) {
            const Camera2D cam{
                .offset   = { fit.screen_center.x, fit.screen_center.y },
                .target   = { fit.world_center.x + pan_.x, fit.world_center.y + pan_.y },
                .rotation = 0.0f,
                .zoom     = std::max(1e-4f, fit.scale * user_zoom_)
            };
            renderer_.draw_camera(cam);
        }

        if (options_.show_hud) {
            ui::draw_hud(state_, view_, gpu_name_.c_str(), platform::get_vram_usage_percent());
        }
        if (options_.show_controls) {
            const ui::PanelActions actions = panel_.draw(
                state_, view_, theme_, user_zoom_, options_.interactive_camera
            );
            if (actions.new_seed_requested) regenerate(0U);
            if (actions.reset_view) reset_camera();
        }
    EndDrawing();
}

void App::rebuild_grid() {
    const int size = std::clamp(state_.grid_size, 16, 256);
    auto res = core::Grid::create(static_cast<size_t>(size), static_cast<size_t>(size));
    if (!res.has_value()) {
        std::cerr << "Failed to allocate terrain Grid\n";
        return;
    }
    grid_ = std::make_unique<core::Grid>(std::move(*res));
    if (auto status = core::populate_terrain_grid(*grid_, state_); !status.has_value()) {
        std::cerr << "Terrain generation pipeline failed\n";
    }
    grid_view_ = grid_->view();

    // Exact rectangular cover footprint of the tilted 2.5D terrain (accounting for bottom lift).
    const size_t gw = grid_view_.width();
    const size_t gh = grid_view_.height();
    float max_bottom_h = 0.0f;
    for (size_t x = 0; x < gw; ++x) {
        max_bottom_h = std::max(max_bottom_h, grid_view_(x, gh - 1).height);
    }
    const geometry::Vec2 tl = projection_.project(0.0f, 0.0f, 0.0f);
    const geometry::Vec2 br = projection_.project(
        static_cast<float>(gw - 1), static_cast<float>(gh - 1), 0.0f
    );
    const float lift_px = max_bottom_h * projection_.height_scale;
    cover_bounds_ = {};
    cover_bounds_.add({ tl.x, tl.y });
    cover_bounds_.add({ br.x, std::max(tl.y + 1.0f, br.y - lift_px) });

    last_state_ = state_;
    last_view_.mesh_resolution = -1; // Force surface VBO rebuild
    rebuild_surface();
    rebuild_trees();
    renderer_.set_atmosphere(geometry::SunAtmosphere::from_time_of_day(view_.time_of_day));
    last_view_.time_of_day = view_.time_of_day;
}

void App::rebuild_surface() {
    surface_ = geometry::build_terrain_surface(grid_view_, projection_, view_.mesh_resolution);
    renderer_.upload_surface(surface_);
    last_view_.mesh_resolution = view_.mesh_resolution;
}

void App::rebuild_trees() {
    trees_ = core::generate_trees(grid_view_, state_, theme_);
    renderer_.upload_trees(trees_, projection_, grid_view_.width(), grid_view_.height());
}

void App::update_camera(const geometry::ViewFit& fit) {
    if (!fit.valid()) return;

    const Vector2 mouse = GetMousePosition();
    const bool over_ui = options_.show_controls && panel_.contains(mouse, true);

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
        dragging_scene_ = !over_ui;
    }
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT) && !IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
        dragging_scene_ = false;
    }

    if (dragging_scene_) {
        const Vector2 delta = GetMouseDelta();
        const float eff_zoom = std::max(1e-4f, fit.scale * user_zoom_);
        pan_.x -= delta.x / eff_zoom;
        pan_.y -= delta.y / eff_zoom;
    }

    const float wheel = GetMouseWheelMove();
    if (wheel != 0.0f && !over_ui) {
        const float old_scale = std::max(1e-4f, fit.scale * user_zoom_);
        const geometry::Vec2 rel{ mouse.x - fit.screen_center.x, mouse.y - fit.screen_center.y };
        const geometry::Vec2 world_under_mouse{
            fit.world_center.x + pan_.x + rel.x / old_scale,
            fit.world_center.y + pan_.y + rel.y / old_scale
        };

        zoom_by(std::pow(1.12f, wheel));

        const float new_scale = std::max(1e-4f, fit.scale * user_zoom_);
        pan_ = {
            world_under_mouse.x - rel.x / new_scale - fit.world_center.x,
            world_under_mouse.y - rel.y / new_scale - fit.world_center.y
        };
    }

    if (IsKeyPressed(KEY_EQUAL) || IsKeyPressed(KEY_KP_ADD)) {
        zoom_by(1.25f);
    }
    if (IsKeyPressed(KEY_MINUS) || IsKeyPressed(KEY_KP_SUBTRACT)) {
        zoom_by(1.0f / 1.25f);
    }
    if (IsKeyPressed(KEY_ZERO) || IsKeyPressed(KEY_KP_0)) {
        reset_camera();
    }
}

geometry::Viewport App::scene_viewport() const {
    return {
        0.0f,
        0.0f,
        static_cast<float>(GetScreenWidth()),
        static_cast<float>(GetScreenHeight())
    };
}

} // namespace dunjourno
