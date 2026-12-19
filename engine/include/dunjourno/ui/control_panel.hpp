#pragma once

#include <raylib.h>

#include "dunjourno/core/biome_theme.hpp"
#include "dunjourno/core/terrain_state.hpp"

namespace dunjourno::ui {

struct PanelActions {
    bool terrain_committed  = false; ///< Expensive terrain params committed (button or mouse release)
    bool new_seed_requested = false; ///< "Generate Terrain" button clicked (advance seed)
    bool reset_view         = false; ///< "Reset View" button clicked
};

/**
 * @brief Floating immediate-mode Raygui parameter overlay.
 *
 * Isolates float slider proxies here so `core::TerrainState` keeps clean integer
 * types. Defers expensive hydraulic erosion commits until mouse-button release
 * while allowing live lighting, biome preset, tessellation, and zoom updates.
 */
class ControlPanel {
public:
    static constexpr int kWidth  = 280;
    static constexpr int kMargin = 20;
    static constexpr int kTop    = 80;

    Rectangle bounds(bool interactive_camera) const;
    bool contains(Vector2 point, bool interactive_camera) const;

    PanelActions draw(core::TerrainState& state,
                      core::ViewSettings& view,
                      core::BiomeTheme& theme,
                      float& user_zoom,
                      bool interactive_camera);

private:
    core::TerrainState draft_{};
    bool initialized_ = false;
    float grid_size_slider_ = 128.0f;
    float subdiv_slider_    = 4.0f;
};

} // namespace dunjourno::ui
