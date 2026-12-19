#include "dunjourno/geometry/terrain_mesh.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <utility>

namespace dunjourno::geometry {

Lighting Lighting::from_time_of_day(float hours) noexcept {
    const float clamped = std::clamp(hours, 6.0f, 18.0f);
    const float sun_theta = (clamped - 6.0f) / 12.0f * std::numbers::pi_v<float>;
    return {
        .light_dir = normalize({ std::cos(sun_theta), std::cos(sun_theta) * 0.5f, std::sin(sun_theta) }),
        .ambient   = 0.35f,
        .diffuse   = 0.80f,
    };
}

namespace {

constexpr int   kMaxEffectiveRes = 512;
constexpr float kNormalZScale    = 2.5f;

constexpr float lerp_f(float a, float b, float t) noexcept {
    return a + (b - a) * t;
}

constexpr float bilerp(float c00, float c10, float c01, float c11, float u, float v) noexcept {
    return lerp_f(lerp_f(c00, c10, u), lerp_f(c01, c11, u), v);
}

/// Deterministic 2D hash micro-jitter driven by thermal/hydraulic roughness.
float apply_roughness_jitter(float gx, float gy, float base_h, float base_roughness) noexcept {
    if (base_roughness <= 0.01f) return base_h;

    const uint32_t ix = std::bit_cast<uint32_t>(gx);
    const uint32_t iy = std::bit_cast<uint32_t>(gy);
    uint32_t hsh = ix * 374761393U + iy * 668265263U;
    hsh = (hsh ^ (hsh >> 13U)) * 1274126177U;
    const float jitter = static_cast<float>(hsh & 0x7fffffffU) / static_cast<float>(0x7fffffff);

    return base_h + (jitter - 0.5f) * std::clamp(base_h * 1.5f, 0.0f, 1.0f) * base_roughness;
}

void emit_triangle(TerrainMesh& out, Vec2 a, Vec2 b, Vec2 c, Rgba8 color) {
    // Normalize to counter-clockwise screen winding (+Y down) expected by Raylib DrawTriangle.
    if (cross(a, b, c) > 0.0f) std::swap(b, c);
    out.triangles.push_back({ { a, b, c }, color });
    out.bounds.add(a);
    out.bounds.add(b);
    out.bounds.add(c);
}

} // namespace

TerrainMesh build_terrain_mesh(const core::GridView& grid,
                               const IsoProjection& projection,
                               const Lighting& lighting,
                               int mesh_resolution) {
    TerrainMesh mesh;
    if (grid.width() < 2 || grid.height() < 2) return mesh;

    int subdiv = std::max(1, mesh_resolution);
    const int max_dim = static_cast<int>(std::max(grid.width(), grid.height()));
    if (max_dim * subdiv > kMaxEffectiveRes) {
        subdiv = std::max(1, kMaxEffectiveRes / max_dim);
    }
    mesh.effective_subdiv = subdiv;

    const size_t quads = (grid.height() - 1) * (grid.width() - 1) *
                         static_cast<size_t>(subdiv) * static_cast<size_t>(subdiv);
    mesh.triangles.reserve(quads * 2);

    const float inv_subdiv = 1.0f / static_cast<float>(subdiv);

    for (size_t y = 0; y < grid.height() - 1; ++y) {
        for (size_t x = 0; x < grid.width() - 1; ++x) {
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

                    const float r00 = bilerp(c00.roughness, c10.roughness, c01.roughness, c11.roughness, uu0, vv0);
                    const float r10 = bilerp(c00.roughness, c10.roughness, c01.roughness, c11.roughness, uu1, vv0);
                    const float r01 = bilerp(c00.roughness, c10.roughness, c01.roughness, c11.roughness, uu0, vv1);
                    const float r11 = bilerp(c00.roughness, c10.roughness, c01.roughness, c11.roughness, uu1, vv1);

                    h00 = apply_roughness_jitter(fx00, fy00, h00, r00);
                    h10 = apply_roughness_jitter(fx10, fy10, h10, r10);
                    h01 = apply_roughness_jitter(fx01, fy01, h01, r01);
                    h11 = apply_roughness_jitter(fx11, fy11, h11, r11);

                    const Vec3 p00{ fx00, fy00, h00 * kNormalZScale };
                    const Vec3 p10{ fx10, fy10, h10 * kNormalZScale };
                    const Vec3 p01{ fx01, fy01, h01 * kNormalZScale };
                    const Vec3 p11{ fx11, fy11, h11 * kNormalZScale };

                    const Vec2 s00 = projection.project(fx00, fy00, h00);
                    const Vec2 s10 = projection.project(fx10, fy10, h10);
                    const Vec2 s01 = projection.project(fx01, fy01, h01);
                    const Vec2 s11 = projection.project(fx11, fy11, h11);

                    const Vec3 n1 = upward_normal(p00, p01, p10);
                    const float l1 = std::clamp(dot(n1, lighting.light_dir), 0.0f, 1.0f);
                    const float i1 = std::clamp(lighting.ambient + l1 * lighting.diffuse, 0.0f, 1.0f);
                    emit_triangle(mesh, s00, s01, s10, shade(c00.r, c00.g, c00.b, i1));

                    const Vec3 n2 = upward_normal(p10, p01, p11);
                    const float l2 = std::clamp(dot(n2, lighting.light_dir), 0.0f, 1.0f);
                    const float i2 = std::clamp(lighting.ambient + l2 * lighting.diffuse, 0.0f, 1.0f);
                    emit_triangle(mesh, s01, s11, s10, shade(c00.r, c00.g, c00.b, i2));
                }
            }
        }
    }

    return mesh;
}

} // namespace dunjourno::geometry
