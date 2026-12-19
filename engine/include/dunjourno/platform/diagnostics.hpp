#pragma once

#include <cstdint>
#include <string>

#if defined(PLATFORM_WEB)

namespace dunjourno::platform {

inline std::string get_gpu_name() {
    return "WebGL (Wasm / Emscripten)";
}

inline float get_vram_usage_percent() {
    return 0.0f;
}

} // namespace dunjourno::platform

#else

#include <fstream>
extern "C" const unsigned char* glGetString(unsigned int name);

namespace dunjourno::platform {

inline std::string get_gpu_name() {
    const char* renderer = reinterpret_cast<const char*>(glGetString(0x1F01U)); // GL_RENDERER
    return renderer ? std::string(renderer) : "Unknown Native GPU";
}

inline float get_vram_usage_percent() {
    auto read_bytes = [](const char* path, uint64_t fallback) -> uint64_t {
        std::ifstream file(path);
        uint64_t bytes = 0;
        return (file >> bytes) ? bytes : fallback;
    };
    const uint64_t total = read_bytes("/sys/class/drm/card0/device/mem_info_vram_total",
                                      3072ULL * 1024ULL * 1024ULL);
    if (total == 0) return 0.0f;
    const uint64_t used = read_bytes("/sys/class/drm/card0/device/mem_info_vram_used", 0ULL);
    return static_cast<float>(used) / static_cast<float>(total) * 100.0f;
}

} // namespace dunjourno::platform

#endif
