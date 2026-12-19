#include "dunjourno/ui/hud.hpp"

#include <raylib.h>

namespace dunjourno::ui {

void draw_hud(const core::TerrainState& state,
              const core::ViewSettings& view,
              const char* gpu_name,
              float vram_pct) {
    DrawRectangle(0, 0, GetScreenWidth(), kHudHeight, Fade(BLACK, 0.80f));
    DrawText("Dunjourno", 20, 10, 20, GOLD);
    DrawText(
        TextFormat("Renderer: %s | VRAM: %.1f%% | Grid: %dx%d (Subdiv %d) | Coverage: %.0f%% | Seed: %u",
                   gpu_name,
                   vram_pct,
                   state.grid_size,
                   state.grid_size,
                   view.mesh_resolution,
                   state.terrain_coverage * 100.0f,
                   state.seed),
        20, 35, 14, LIME
    );
    DrawFPS(GetScreenWidth() - 85, 10);
}

} // namespace dunjourno::ui
