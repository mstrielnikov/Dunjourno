// Dunjourno — native desktop entry point.
// Owns only window creation flags and the desktop loop driver.
#include <cstdint>
#include <raylib.h>

#include "dunjourno/app/app.hpp"

static dunjourno::App g_app;

extern "C" void SetExternalTerrainState(
    int grid_size, float terrain_coverage, float peak_height,
    float erosion_drops_k, float forest_density, uint32_t seed
) {
    g_app.set_external_state(grid_size, terrain_coverage, peak_height,
                             erosion_drops_k, forest_density, seed);
}

int main() {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT | FLAG_MSAA_4X_HINT);
    if (!g_app.init("Dunjourno", 1200, 840)) return 1;
    SetTargetFPS(60);

    while (!WindowShouldClose()) {
        g_app.frame();
    }

    g_app.shutdown();
    return 0;
}
