#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <raylib.h>

#include "dunjourno/core/biome_theme.hpp"
#include "dunjourno/core/grid.hpp"
#include "dunjourno/core/terrain_state.hpp"
#include "dunjourno/core/tree.hpp"
#include "dunjourno/geometry/iso_projection.hpp"
#include "dunjourno/geometry/terrain_surface.hpp"
#include "dunjourno/geometry/view_fit.hpp"
#include "dunjourno/render/terrain_renderer.hpp"
#include "dunjourno/ui/control_panel.hpp"

namespace dunjourno {

/// Presentation options; defaults suit the native interactive desktop window.
struct AppOptions {
    bool  show_controls      = true;                ///< Floating Raygui parameter overlay
    bool  show_hud           = true;                ///< Top diagnostic status bar
    bool  interactive_camera = true;                ///< Pan/zoom around ViewFit vs frozen auto-fit
    float pixel_ratio        = 1.0f;                ///< Device pixels per CSS/logical pixel
    Color background         = { 30, 30, 35, 255 };
};

/**
 * @brief Platform-agnostic application core.
 *
 * Owns procedural terrain state, biome themes, GPU surface & forest rendering,
 * bounded edge-to-edge camera pan/zoom, and debug UI overlays.
 */
class App {
public:
    bool init(const char* title, int width, int height, const AppOptions& options = {});
    void frame();
    void shutdown();

    /// External bridge: updates terrain generation parameters.
    void set_external_state(int grid_size, float terrain_coverage, float peak_height,
                            float erosion_drops_k, float forest_density, uint32_t seed);

    /// Triggers regeneration with an explicit seed (or advances the current seed if 0).
    void regenerate(uint32_t seed = 0);

    /// Updates presentation settings (sun time-of-day and sub-grid tessellation).
    void set_view_settings(float time_of_day, int mesh_resolution);

    /// Selects one of the 6 built-in biome presets.
    void set_biome_preset(core::BiomePreset preset);

    /// Applies a custom BiomeTheme (colours, thresholds, foliage palette).
    void set_theme(const core::BiomeTheme& theme);

    /// T3 texture pack hook: binds a custom 3x2 tileable material atlas (RGBA8).
    bool set_material_pack_rgba(const uint8_t* rgba, int width, int height,
                                float blend = 0.85f, float tile_scale = 0.28f);

    /// Reverts to pure procedural T2 splatting.
    void clear_material_pack();

    /// Switches between frozen auto-fit widget mode (false) and interactive pan/zoom (true).
    void set_camera_mode(bool interactive);

    /// Sets camera zoom relative to full-scene ViewFit (1.0 = whole scene fits, range 1.0 .. 6.0).
    void set_zoom(float zoom);

    /// Multiplies current camera zoom by `factor` (e.g. 1.25 to zoom in, 0.8 to zoom out).
    void zoom_by(float factor);

    /// Resets pan and user zoom back to the exact auto-fitted ViewFit framing.
    void reset_camera();

    /// Resizes the window / canvas and schedules a refit.
    void resize(int width, int height, float pixel_ratio);

    void set_overlays(bool show_controls, bool show_hud);
    void set_background(Color color);

    bool  interactive_camera() const noexcept { return options_.interactive_camera; }
    float zoom()               const noexcept { return user_zoom_; }
    const core::BiomeTheme& theme() const noexcept { return theme_; }

private:
    void rebuild_grid();
    void rebuild_surface();
    void rebuild_trees();
    void update_camera(const geometry::ViewFit& fit);
    geometry::Viewport scene_viewport() const;

    std::unique_ptr<core::Grid> grid_;
    core::GridView grid_view_;
    AppOptions options_;

    core::TerrainState state_;
    core::TerrainState last_state_;
    core::ViewSettings view_;
    core::ViewSettings last_view_{ .time_of_day = -1.0f, .mesh_resolution = -1 };
    core::BiomeTheme   theme_      = core::BiomeTheme::from_preset(core::BiomePreset::Alpine);
    core::BiomeTheme   last_theme_ = core::BiomeTheme::from_preset(core::BiomePreset::Alpine);
    bool               theme_dirty_ = true;

    geometry::IsoProjection projection_{};
    geometry::Bounds2 cover_bounds_{}; ///< Safe interior rectangle of the terrain (no empty edges)
    geometry::TerrainSurface surface_{};
    std::vector<core::TreeInstance> trees_;

    // Interactive camera state relative to ViewFit (pan = {0,0}, user_zoom = 1 => exact ViewFit).
    geometry::Vec2 pan_{ 0.0f, 0.0f };
    float user_zoom_ = 1.0f;
    bool dragging_scene_ = false;

    render::TerrainRenderer renderer_;
    ui::ControlPanel panel_;
    std::string gpu_name_;
};

} // namespace dunjourno
