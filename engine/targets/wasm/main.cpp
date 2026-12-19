// Dunjourno — WebAssembly widget entry point.
// Owns the browser loop driver and the C exports called from TypeScript
// (see web/widget/dunjourno-widget.ts). Sizes are in CSS pixels.
#include <algorithm>
#include <cstdint>
#include <cstdlib>

#include <emscripten/emscripten.h>

#include "dunjourno/app/app.hpp"

static dunjourno::App g_app;

// Detach Emscripten GLFW's global window key listeners (which otherwise swallow
// Backspace / Tab in host page inputs), and gate canvas wheel capture on
// whether interactive camera zoom is currently enabled.
EM_JS(void, configure_page_input, (), {
    if (typeof GLFW === 'undefined') return;
    window.removeEventListener('keydown', GLFW.onKeydown, true);
    window.removeEventListener('keypress', GLFW.onKeyPress, true);
    window.removeEventListener('keyup', GLFW.onKeyup, true);
    const canvas = Module['canvas'];
    if (canvas) {
        canvas.removeEventListener('wheel', GLFW.onMouseWheel, true);
        canvas.removeEventListener('mousewheel', GLFW.onMouseWheel, true);
        Module['__dunjournoInteractiveWheel'] = false;
        canvas.addEventListener('wheel', function(ev) {
            if (Module['__dunjournoInteractiveWheel']) {
                GLFW.onMouseWheel(ev);
            }
        }, { passive: false });
    }
});

EM_JS(void, set_wheel_capture, (int enabled), {
    Module['__dunjournoInteractiveWheel'] = !!enabled;
});

extern "C" {

EMSCRIPTEN_KEEPALIVE void SetExternalTerrainState(
    int grid_size, float terrain_coverage, float peak_height,
    float erosion_drops_k, float forest_density, uint32_t seed
) {
    g_app.set_external_state(grid_size, terrain_coverage, peak_height,
                             erosion_drops_k, forest_density, seed);
}

EMSCRIPTEN_KEEPALIVE void RegenerateTerrain(uint32_t seed) {
    g_app.regenerate(seed);
}

EMSCRIPTEN_KEEPALIVE void SetViewSettings(float time_of_day, int mesh_resolution) {
    g_app.set_view_settings(time_of_day, mesh_resolution);
}

EMSCRIPTEN_KEEPALIVE void SetCameraMode(int interactive) {
    const bool on = (interactive != 0);
    g_app.set_camera_mode(on);
    set_wheel_capture(interactive);
}

EMSCRIPTEN_KEEPALIVE void SetCameraZoom(float zoom) {
    g_app.set_zoom(zoom);
}

EMSCRIPTEN_KEEPALIVE void ZoomBy(float factor) {
    g_app.zoom_by(factor);
}

EMSCRIPTEN_KEEPALIVE float GetCameraZoom() {
    return g_app.zoom();
}

EMSCRIPTEN_KEEPALIVE void ResetCamera() {
    g_app.reset_camera();
}

EMSCRIPTEN_KEEPALIVE void SetWidgetSize(int width, int height, float pixel_ratio) {
    g_app.resize(width, height, pixel_ratio);
}

EMSCRIPTEN_KEEPALIVE void SetWidgetOptions(int show_controls, int show_hud) {
    g_app.set_overlays(show_controls != 0, show_hud != 0);
}

EMSCRIPTEN_KEEPALIVE void SetBackgroundColor(int r, int g, int b) {
    g_app.set_background({
        static_cast<unsigned char>(r),
        static_cast<unsigned char>(g),
        static_cast<unsigned char>(b),
        255
    });
}

} // extern "C"

// argv (from Module.arguments): [width, height, pixel_ratio].
int main(int argc, char** argv) {
    dunjourno::AppOptions options;
    options.show_controls      = false; // Host page renders its own UI by default
    options.show_hud           = false;
    options.interactive_camera = false; // Auto-fit widget by default; toggleable via SetCameraMode

    int width = 800;
    int height = 500;
    if (argc > 2) {
        width  = std::max(1, std::atoi(argv[1]));
        height = std::max(1, std::atoi(argv[2]));
    }
    if (argc > 3) options.pixel_ratio = static_cast<float>(std::atof(argv[3]));

    if (!g_app.init("Dunjourno", width, height, options)) return 1;
    configure_page_input();

    emscripten_set_main_loop([] { g_app.frame(); }, 0, 1);

    g_app.shutdown();
    return 0;
}
