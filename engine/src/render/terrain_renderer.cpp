#include "dunjourno/render/terrain_renderer.hpp"

#include <algorithm>
#include <cmath>

namespace dunjourno::render {

namespace {

Color to_color(geometry::Rgba8 c) noexcept {
    return { c.r, c.g, c.b, c.a };
}

} // namespace

void TerrainRenderer::bake_triangles(const geometry::TerrainMesh& mesh, float bake_scale) {
    const float world_w = std::max(mesh.bounds.width(), 1.0f);
    const float world_h = std::max(mesh.bounds.height(), 1.0f);

    bake_scale_ = std::min({ std::max(bake_scale, 1e-3f), kMaxTexture / world_w, kMaxTexture / world_h });
    const int w = std::max(1, static_cast<int>(std::ceil(world_w * bake_scale_)) + 2 * kBleed);
    const int h = std::max(1, static_cast<int>(std::ceil(world_h * bake_scale_)) + 2 * kBleed);

    if (w != tex_w_ || h != tex_h_) {
        release();
        target_ = LoadRenderTexture(w, h);
        tex_w_ = w;
        tex_h_ = h;
    }

    origin_ = {
        mesh.bounds.min.x - static_cast<float>(kBleed) / bake_scale_,
        mesh.bounds.min.y - static_cast<float>(kBleed) / bake_scale_
    };

    auto to_tex = [&](geometry::Vec2 p) -> Vector2 {
        return { (p.x - origin_.x) * bake_scale_, (p.y - origin_.y) * bake_scale_ };
    };

    BeginTextureMode(target_);
        ClearBackground(BLANK);
        for (const auto& tri : mesh.triangles) {
            DrawTriangle(to_tex(tri.p[0]), to_tex(tri.p[1]), to_tex(tri.p[2]), to_color(tri.color));
        }
    EndTextureMode();
}

void TerrainRenderer::upload_fitted(const geometry::TerrainMesh& mesh, const geometry::ViewFit& fit) {
    screen_rect_ = {};
    if (mesh.triangles.empty() || !mesh.bounds.valid || !fit.valid()) return;

    bake_triangles(mesh, fit.scale);

    const geometry::Vec2 top_left = fit.to_screen(origin_);
    const float blit = fit.scale / bake_scale_;
    screen_rect_ = {
        std::round(top_left.x),
        std::round(top_left.y),
        static_cast<float>(tex_w_) * blit,
        static_cast<float>(tex_h_) * blit
    };
}

void TerrainRenderer::upload_world(const geometry::TerrainMesh& mesh, float preferred_scale) {
    world_rect_ = {};
    if (mesh.triangles.empty() || !mesh.bounds.valid) return;

    bake_triangles(mesh, preferred_scale);
    world_rect_ = {
        origin_.x,
        origin_.y,
        static_cast<float>(tex_w_) / bake_scale_,
        static_cast<float>(tex_h_) / bake_scale_
    };
}

void TerrainRenderer::draw_fitted() const {
    if (!ready() || screen_rect_.width <= 0.0f) return;
    const Rectangle src = { 0.0f, 0.0f, static_cast<float>(tex_w_), -static_cast<float>(tex_h_) };
    DrawTexturePro(target_.texture, src, screen_rect_, { 0.0f, 0.0f }, 0.0f, WHITE);
}

void TerrainRenderer::draw_camera(const Camera2D& camera) const {
    if (!ready() || world_rect_.width <= 0.0f) return;
    const Rectangle src = { 0.0f, 0.0f, static_cast<float>(tex_w_), -static_cast<float>(tex_h_) };
    BeginMode2D(camera);
        DrawTexturePro(target_.texture, src, world_rect_, { 0.0f, 0.0f }, 0.0f, WHITE);
    EndMode2D();
}

void TerrainRenderer::release() {
    if (target_.id > 0) UnloadRenderTexture(target_);
    target_ = {};
    tex_w_ = 0;
    tex_h_ = 0;
}

} // namespace dunjourno::render
