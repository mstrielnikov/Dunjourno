#include "dunjourno/ui/control_panel.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include <raygui.h>

namespace dunjourno::ui {

namespace {

constexpr int   kRowStep  = 35;
constexpr int   kLabelX   = 15;
constexpr int   kSliderX  = 105;
constexpr float kSliderW  = 155.0f;
constexpr float kSliderH  = 24.0f;
constexpr int   kFontSize = 16;

void slider_row(int panel_x, int& y, const char* label, const char* value_text,
                float* value, float min_v, float max_v) {
    DrawText(label, panel_x + kLabelX, y, kFontSize, RAYWHITE);
    GuiSliderBar(
        { static_cast<float>(panel_x + kSliderX), static_cast<float>(y - 4), kSliderW, kSliderH },
        "", value_text, value, min_v, max_v
    );
    y += kRowStep;
}

} // namespace

Rectangle ControlPanel::bounds(bool interactive_camera) const {
    const int height = interactive_camera ? 402 : 337;
    return {
        static_cast<float>(GetScreenWidth() - kWidth - kMargin),
        static_cast<float>(kTop),
        static_cast<float>(kWidth),
        static_cast<float>(height)
    };
}

bool ControlPanel::contains(Vector2 point, bool interactive_camera) const {
    return CheckCollisionPointRec(point, bounds(interactive_camera));
}

PanelActions ControlPanel::draw(core::TerrainState& state,
                                core::ViewSettings& view,
                                core::BiomeTheme& theme,
                                float& user_zoom,
                                bool interactive_camera) {
    PanelActions actions{};

    // Sync local slider draft whenever external code mutates `state` (while not dragging).
    if (!initialized_ || (!IsMouseButtonDown(MOUSE_BUTTON_LEFT) && !draft_.approx_equals(state))) {
        draft_ = state;
        grid_size_slider_ = static_cast<float>(state.grid_size);
        initialized_ = true;
    }
    if (static_cast<int>(std::lround(subdiv_slider_)) != view.mesh_resolution) {
        subdiv_slider_ = static_cast<float>(view.mesh_resolution);
    }

    const Rectangle rect = bounds(interactive_camera);
    const int x = static_cast<int>(rect.x);
    DrawRectangleRec(rect, Fade(BLACK, 0.85f));

    GuiSetStyle(DEFAULT, TEXT_SIZE, kFontSize);
    GuiSetStyle(DEFAULT, TEXT_COLOR_NORMAL, ColorToInt(RAYWHITE));

    int y = static_cast<int>(rect.y) + 15;

    // Compact Biome Preset cycle button.
    const std::string biome_label = std::string("Biome: ") + std::string(core::biome_preset_name(theme.preset));
    if (GuiButton({ static_cast<float>(x + 15), static_cast<float>(y - 2), 250.0f, 26.0f }, biome_label.c_str())) {
        const int cur = static_cast<int>(theme.preset);
        const int next = (cur >= 0 && cur < core::kBiomePresetCount) ? ((cur + 1) % core::kBiomePresetCount) : 0;
        theme = core::BiomeTheme::from_preset(static_cast<core::BiomePreset>(next));
    }
    y += 37;

    if (interactive_camera) {
        slider_row(x, y, "Zoom", TextFormat("%.2fx", user_zoom), &user_zoom, 1.0f, 6.0f);
    }

    slider_row(x, y, "Time of Day", TextFormat("%.1fh", view.time_of_day), &view.time_of_day, 6.0f, 18.0f);
    slider_row(x, y, "Grid Size",   TextFormat("%.0f", grid_size_slider_), &grid_size_slider_, 32.0f, 256.0f);
    slider_row(x, y, "Coverage",    TextFormat("%.0f%%", draft_.terrain_coverage * 100.0f), &draft_.terrain_coverage, 0.05f, 1.0f);
    slider_row(x, y, "Peak Hgt",    TextFormat("%.1f", draft_.peak_height), &draft_.peak_height, 1.0f, 8.0f);
    slider_row(x, y, "Erosion K",   TextFormat("%.0fk", draft_.erosion_drops_k), &draft_.erosion_drops_k, 10.0f, 200.0f);
    slider_row(x, y, "Forest Den",  TextFormat("%.2f", draft_.forest_density), &draft_.forest_density, 0.0f, 1.0f);
    slider_row(x, y, "Subdiv Res",  TextFormat("%.0f", subdiv_slider_), &subdiv_slider_, 1.0f, 64.0f);

    draft_.grid_size = std::clamp(static_cast<int>(std::lround(grid_size_slider_)), 32, 256);
    view.mesh_resolution = std::clamp(static_cast<int>(std::lround(subdiv_slider_)), 1, 64);

    if (GuiButton({ static_cast<float>(x + 15), static_cast<float>(y), 250.0f, 26.0f }, "Generate Terrain")) {
        state = draft_;
        actions.terrain_committed = true;
        actions.new_seed_requested = true;
    } else if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && !draft_.approx_equals(state)) {
        state = draft_;
        actions.terrain_committed = true;
    }

    if (interactive_camera) {
        y += 32;
        if (GuiButton({ static_cast<float>(x + 15), static_cast<float>(y), 250.0f, 26.0f }, "Reset View")) {
            actions.reset_view = true;
        }
    }

    return actions;
}

} // namespace dunjourno::ui
