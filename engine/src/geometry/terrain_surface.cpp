#include "dunjourno/geometry/terrain_surface.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <utility>

namespace dunjourno::geometry {

namespace {

constexpr int   kMaxSurfaceRes = 256; ///< Smooth ridge silhouettes while keeping VBO compact for Wasm
constexpr float kNormalZScale  = 2.5f;

constexpr float lerp_f(float a, float b, float t) noexcept {
    return a + (b - a) * t;
}

constexpr Vec3 lerp_v3(Vec3 a, Vec3 b, float t) noexcept {
    return { lerp_f(a.x, b.x, t), lerp_f(a.y, b.y, t), lerp_f(a.z, b.z, t) };
}

constexpr float bilerp(float c00, float c10, float c01, float c11, float u, float v) noexcept {
    return lerp_f(lerp_f(c00, c10, u), lerp_f(c01, c11, u), v);
}

uint8_t to_u8(float v) noexcept {
    return static_cast<uint8_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f));
}

float apply_roughness_jitter(float gx, float gy, float base_h, float base_roughness) noexcept {
    if (base_roughness <= 0.01f) return base_h;
    const uint32_t ix = std::bit_cast<uint32_t>(gx);
    const uint32_t iy = std::bit_cast<uint32_t>(gy);
    uint32_t hsh = ix * 374761393U + iy * 668265263U;
    hsh = (hsh ^ (hsh >> 13U)) * 1274126177U;
    const float jitter = static_cast<float>(hsh & 0x7fffffffU) / static_cast<float>(0x7fffffff);
    return base_h + (jitter - 0.5f) * std::clamp(base_h * 1.2f, 0.0f, 1.0f) * base_roughness * 0.45f;
}

void push_tri(TerrainSurface& out,
              Vec3 a, Vec2 uva,
              Vec3 b, Vec2 uvb,
              Vec3 c, Vec2 uvc) {
    // Normalize to CCW screen winding (+Y down).
    if (cross({ a.x, a.y }, { b.x, b.y }, { c.x, c.y }) > 0.0f) {
        std::swap(b, c);
        std::swap(uvb, uvc);
    }

    out.positions.push_back(a.x); out.positions.push_back(a.y); out.positions.push_back(a.z);
    out.positions.push_back(b.x); out.positions.push_back(b.y); out.positions.push_back(b.z);
    out.positions.push_back(c.x); out.positions.push_back(c.y); out.positions.push_back(c.z);

    out.texcoords.push_back(uva.x); out.texcoords.push_back(uva.y);
    out.texcoords.push_back(uvb.x); out.texcoords.push_back(uvb.y);
    out.texcoords.push_back(uvc.x); out.texcoords.push_back(uvc.y);

    out.bounds.add({ a.x, a.y });
    out.bounds.add({ b.x, b.y });
    out.bounds.add({ c.x, c.y });
}

} // namespace

SunAtmosphere SunAtmosphere::from_time_of_day(float hours) noexcept {
    const float clamped = std::clamp(hours, 6.0f, 18.0f);
    const float sun_theta = (clamped - 6.0f) / 12.0f * std::numbers::pi_v<float>;
    const float sin_elev = std::sin(sun_theta); // 0 at 6h/18h, 1 at 12h
    const float cos_azim = std::cos(sun_theta); // +1 at 6h, -1 at 18h

    // Keep sun slightly above the horizon even at 6:00 / 18:00 for clean golden-hour raking light.
    const float elev = std::max(sin_elev, 0.14f);
    const Vec3 dir = normalize({ cos_azim, cos_azim * 0.42f + 0.28f, elev });

    // Smooth daylight factor: 0 at dawn/dusk, 1 at high sun.
    const float day_t = std::clamp((sin_elev - 0.05f) / 0.55f, 0.0f, 1.0f);
    const float smooth_day = day_t * day_t * (3.0f - 2.0f * day_t);

    const Vec3 golden_sun{ 1.00f, 0.72f, 0.42f };
    const Vec3 noon_sun  { 1.00f, 0.97f, 0.91f };
    const Vec3 dusk_sky  { 0.34f, 0.40f, 0.62f };
    const Vec3 noon_sky  { 0.52f, 0.66f, 0.86f };

    return {
        .sun_dir          = dir,
        .sun_color        = lerp_v3(golden_sun, noon_sun, smooth_day),
        .sky_color        = lerp_v3(dusk_sky, noon_sky, smooth_day),
        .sun_intensity    = lerp_f(0.95f, 1.12f, smooth_day),
        .ambient_strength = lerp_f(0.32f, 0.44f, smooth_day),
    };
}

TerrainSurface build_terrain_surface(const core::GridView& grid,
                                     const IsoProjection& projection,
                                     int mesh_resolution) {
    TerrainSurface surf;
    const size_t w = grid.width();
    const size_t h = grid.height();
    if (w < 2 || h < 2) return surf;

    surf.map_width = w;
    surf.map_height = h;

    float max_h = 0.05f;
    for (size_t y = 0; y < h; ++y) {
        for (size_t x = 0; x < w; ++x) {
            max_h = std::max(max_h, grid(x, y).height);
        }
    }
    surf.max_height = max_h;

    // 1. Pack normal + valley AO map and height + smoothed attribute map (W x H RGBA8).
    surf.normal_ao_rgba.resize(w * h * 4);
    surf.height_attr_rgba.resize(w * h * 4);

    auto sample_h = [&](int x, int y) -> float {
        const size_t cx = static_cast<size_t>(std::clamp(x, 0, static_cast<int>(w) - 1));
        const size_t cy = static_cast<size_t>(std::clamp(y, 0, static_cast<int>(h) - 1));
        return grid(cx, cy).height;
    };

    for (size_t y = 0; y < h; ++y) {
        for (size_t x = 0; x < w; ++x) {
            const int ix = static_cast<int>(x);
            const int iy = static_cast<int>(y);
            const core::Cell& c = grid(x, y);

            // Central-difference world normal.
            const float dx = (sample_h(ix + 1, iy) - sample_h(ix - 1, iy)) * 0.5f;
            const float dy = (sample_h(ix, iy + 1) - sample_h(ix, iy - 1)) * 0.5f;
            const Vec3 n = normalize({ -dx * kNormalZScale, -dy * kNormalZScale, 1.0f });

            // Multi-radius concavity ambient occlusion: gullies & valley floors darken naturally.
            float sum_r1 = 0.0f;
            float sum_r2 = 0.0f;
            constexpr int kOff[8][2] = {
                {-1, 0}, {1, 0}, {0, -1}, {0, 1},
                {-1, -1}, {1, -1}, {-1, 1}, {1, 1}
            };
            for (const auto& o : kOff) {
                sum_r1 += sample_h(ix + o[0], iy + o[1]);
                sum_r2 += sample_h(ix + o[0] * 2, iy + o[1] * 2);
            }
            const float avg_r1 = sum_r1 * 0.125f;
            const float avg_r2 = sum_r2 * 0.125f;
            // Positive when surrounding terrain is higher than this cell (concave valley/gully).
            const float concavity = std::max(0.0f, (avg_r1 - c.height) * 2.2f + (avg_r2 - c.height) * 1.1f);
            const float ao = std::clamp(1.0f - concavity * 0.72f - c.roughness * 0.14f, 0.36f, 1.0f);

            // Light 3x3 smoothing for forest_mask and mountain_mask to eliminate square boundaries.
            float forest_acc = 0.0f;
            float mtn_acc = 0.0f;
            float w_acc = 0.0f;
            for (int oy = -1; oy <= 1; ++oy) {
                for (int ox = -1; ox <= 1; ++ox) {
                    const size_t sx = static_cast<size_t>(std::clamp(ix + ox, 0, static_cast<int>(w) - 1));
                    const size_t sy = static_cast<size_t>(std::clamp(iy + oy, 0, static_cast<int>(h) - 1));
                    const float wt = (ox == 0 && oy == 0) ? 4.0f : ((ox == 0 || oy == 0) ? 2.0f : 1.0f);
                    const core::Cell& nb = grid(sx, sy);
                    const float f_val = (nb.terrain == core::TerrainType::Tree)
                        ? std::max(nb.forest_mask, 0.75f)
                        : nb.forest_mask;
                    forest_acc += f_val * wt;
                    mtn_acc += (nb.terrain == core::TerrainType::Mountain ? 1.0f : 0.0f) * wt;
                    w_acc += wt;
                }
            }

            const size_t idx = (y * w + x) * 4;
            surf.normal_ao_rgba[idx + 0] = to_u8(n.x * 0.5f + 0.5f);
            surf.normal_ao_rgba[idx + 1] = to_u8(n.y * 0.5f + 0.5f);
            surf.normal_ao_rgba[idx + 2] = to_u8(n.z);
            surf.normal_ao_rgba[idx + 3] = to_u8(ao);

            surf.height_attr_rgba[idx + 0] = to_u8(c.height / max_h);
            surf.height_attr_rgba[idx + 1] = to_u8(forest_acc / w_acc);
            surf.height_attr_rgba[idx + 2] = to_u8(c.roughness);
            surf.height_attr_rgba[idx + 3] = to_u8(mtn_acc / w_acc);
        }
    }

    // 2. Build projected non-indexed GPU vertex & UV arrays with orthographic Z depth.
    int subdiv = std::max(1, mesh_resolution);
    const int max_dim = static_cast<int>(std::max(w, h));
    if (max_dim * subdiv > kMaxSurfaceRes) {
        subdiv = std::max(1, kMaxSurfaceRes / max_dim);
    }
    surf.effective_subdiv = subdiv;

    const size_t quads = (h - 1) * (w - 1) * static_cast<size_t>(subdiv) * static_cast<size_t>(subdiv);
    surf.positions.reserve(quads * 6 * 3);
    surf.texcoords.reserve(quads * 6 * 2);

    const float inv_subdiv = 1.0f / static_cast<float>(subdiv);
    const float inv_w = 1.0f / static_cast<float>(w - 1);
    const float inv_h = 1.0f / static_cast<float>(h - 1);
    // Inset UVs by half a texel so linear sampling maps texel centers exactly to grid vertices.
    const float u_bias = 0.5f / static_cast<float>(w);
    const float v_bias = 0.5f / static_cast<float>(h);
    const float u_span = static_cast<float>(w - 1) / static_cast<float>(w);
    const float v_span = static_cast<float>(h - 1) / static_cast<float>(h);

    auto grid_uv = [&](float fx, float fy) -> Vec2 {
        return {
            u_bias + (fx * inv_w) * u_span,
            v_bias + (fy * inv_h) * v_span
        };
    };

    for (size_t y = 0; y < h - 1; ++y) {
        for (size_t x = 0; x < w - 1; ++x) {
            const core::Cell& c00 = grid(x, y);
            const core::Cell& c10 = grid(x + 1, y);
            const core::Cell& c01 = grid(x, y + 1);
            const core::Cell& c11 = grid(x + 1, y + 1);

            for (int v = 0; v < subdiv; ++v) {
                const float vv0 = static_cast<float>(v) * inv_subdiv;
                const float vv1 = static_cast<float>(v + 1) * inv_subdiv;

                for (int u = 0; u < subdiv; ++u) {
                    const float uu0 = static_cast<float>(u) * inv_subdiv;
                    const float uu1 = static_cast<float>(u + 1) * inv_subdiv;

                    const float fx00 = static_cast<float>(x) + uu0;
                    const float fy00 = static_cast<float>(y) + vv0;
                    const float fx10 = static_cast<float>(x) + uu1;
                    const float fy10 = static_cast<float>(y) + vv0;
                    const float fx01 = static_cast<float>(x) + uu0;
                    const float fy01 = static_cast<float>(y) + vv1;
                    const float fx11 = static_cast<float>(x) + uu1;
                    const float fy11 = static_cast<float>(y) + vv1;

                    float h00 = bilerp(c00.height, c10.height, c01.height, c11.height, uu0, vv0);
                    float h10 = bilerp(c00.height, c10.height, c01.height, c11.height, uu1, vv0);
                    float h01 = bilerp(c00.height, c10.height, c01.height, c11.height, uu0, vv1);
                    float h11 = bilerp(c00.height, c10.height, c01.height, c11.height, uu1, vv1);

                    if (subdiv > 1) {
                        const float r00 = bilerp(c00.roughness, c10.roughness, c01.roughness, c11.roughness, uu0, vv0);
                        const float r10 = bilerp(c00.roughness, c10.roughness, c01.roughness, c11.roughness, uu1, vv0);
                        const float r01 = bilerp(c00.roughness, c10.roughness, c01.roughness, c11.roughness, uu0, vv1);
                        const float r11 = bilerp(c00.roughness, c10.roughness, c01.roughness, c11.roughness, uu1, vv1);

                        h00 = apply_roughness_jitter(fx00, fy00, h00, r00);
                        h10 = apply_roughness_jitter(fx10, fy10, h10, r10);
                        h01 = apply_roughness_jitter(fx01, fy01, h01, r01);
                        h11 = apply_roughness_jitter(fx11, fy11, h11, r11);
                    }

                    const Vec2 s00 = projection.project(fx00, fy00, h00);
                    const Vec2 s10 = projection.project(fx10, fy10, h10);
                    const Vec2 s01 = projection.project(fx01, fy01, h01);
                    const Vec2 s11 = projection.project(fx11, fy11, h11);

                    const float z0 = depth_for_grid_y(fy00, h);
                    const float z1 = depth_for_grid_y(fy01, h);

                    const Vec3 p00{ s00.x, s00.y, z0 };
                    const Vec3 p10{ s10.x, s10.y, z0 };
                    const Vec3 p01{ s01.x, s01.y, z1 };
                    const Vec3 p11{ s11.x, s11.y, z1 };

                    const Vec2 uv00 = grid_uv(fx00, fy00);
                    const Vec2 uv10 = grid_uv(fx10, fy10);
                    const Vec2 uv01 = grid_uv(fx01, fy01);
                    const Vec2 uv11 = grid_uv(fx11, fy11);

                    push_tri(surf, p00, uv00, p01, uv01, p10, uv10);
                    push_tri(surf, p01, uv01, p11, uv11, p10, uv10);
                }
            }
        }
    }

    return surf;
}

} // namespace dunjourno::geometry
