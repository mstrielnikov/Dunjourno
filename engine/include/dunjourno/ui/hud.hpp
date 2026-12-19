#pragma once

#include "dunjourno/core/terrain_state.hpp"

namespace dunjourno::ui {

inline constexpr int kHudHeight = 60;

/// Draws the top screen-space status bar (title, GPU info, active terrain stats, FPS).
void draw_hud(const core::TerrainState& state,
              const core::ViewSettings& view,
              const char* gpu_name,
              float vram_pct);

} // namespace dunjourno::ui
