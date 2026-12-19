#pragma once

#include <cmath>
#include <cstdint>

namespace dunjourno::core::noise {

inline float hash1d(uint32_t n) noexcept {
    n = (n << 13U) ^ n;
    n = n * (n * n * 15731U + 789221U) + 1376312589U;
    return static_cast<float>(n & 0x7fffffffU) / static_cast<float>(0x7fffffff);
}

inline float value_noise_1d(float x, uint32_t seed) noexcept {
    const float i = std::floor(x);
    const float f = x - i;
    const float u = f * f * (3.0f - 2.0f * f); // Smoothstep

    const uint32_t n0 = static_cast<uint32_t>(static_cast<int32_t>(i)) + seed;
    const uint32_t n1 = n0 + 1U;

    return hash1d(n0) * (1.0f - u) + hash1d(n1) * u;
}

/// Multi-octave 1D fractal Brownian motion (fBm).
inline float fbm_1d(float x, uint32_t seed, int octaves = 4,
                    float lacunarity = 2.0f, float gain = 0.5f) noexcept {
    float sum = 0.0f;
    float amp = 1.0f;
    float freq = 1.0f;
    float max_amp = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * value_noise_1d(x * freq, seed + static_cast<uint32_t>(i) * 137U);
        max_amp += amp;
        amp *= gain;
        freq *= lacunarity;
    }
    return sum / max_amp;
}

/// 2D value noise using hash-based lattice interpolation.
inline float value_noise_2d(float x, float y, uint32_t seed) noexcept {
    const float ix = std::floor(x);
    const float iy = std::floor(y);
    const float fx = x - ix;
    const float fy = y - iy;
    const float ux = fx * fx * (3.0f - 2.0f * fx);
    const float uy = fy * fy * (3.0f - 2.0f * fy);

    const uint32_t nx = static_cast<uint32_t>(static_cast<int32_t>(ix));
    const uint32_t ny = static_cast<uint32_t>(static_cast<int32_t>(iy));

    const float v00 = hash1d(nx + ny * 57U + seed);
    const float v10 = hash1d((nx + 1U) + ny * 57U + seed);
    const float v01 = hash1d(nx + (ny + 1U) * 57U + seed);
    const float v11 = hash1d((nx + 1U) + (ny + 1U) * 57U + seed);

    const float a = v00 + (v10 - v00) * ux;
    const float b = v01 + (v11 - v01) * ux;
    return a + (b - a) * uy;
}

/// Multi-octave 2D fractal Brownian motion (fBm).
inline float fbm_2d(float x, float y, uint32_t seed, int octaves = 6,
                    float lacunarity = 2.0f, float gain = 0.5f) noexcept {
    float sum = 0.0f;
    float amp = 1.0f;
    float freq = 1.0f;
    float max_amp = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * value_noise_2d(x * freq, y * freq, seed + static_cast<uint32_t>(i) * 31U);
        max_amp += amp;
        amp *= gain;
        freq *= lacunarity;
    }
    return sum / max_amp;
}

} // namespace dunjourno::core::noise
