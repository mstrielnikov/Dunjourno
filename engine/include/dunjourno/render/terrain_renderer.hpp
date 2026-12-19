#pragma once

#include <raylib.h>

#include "dunjourno/geometry/terrain_mesh.hpp"
#include "dunjourno/geometry/view_fit.hpp"

namespace dunjourno::render {

/**
 * @brief Caches a TerrainMesh inside an off-screen RenderTexture2D and blits it in 1 draw call.
 *
 * Supports two presentation modes:
 *   1. Fitted mode (`upload_fitted` + `draw_fitted`): bakes at the exact fitted screen scale
 *      for crisp 1:1 widget blitting with a frozen auto-fitting camera.
 *   2. World mode (`upload_world` + `draw_camera`): bakes once in world space so interactive
 *      panning and zooming run at 60 FPS without re-baking on camera motion.
 */
class TerrainRenderer {
public:
    TerrainRenderer() = default;
    TerrainRenderer(const TerrainRenderer&) = delete;
    TerrainRenderer& operator=(const TerrainRenderer&) = delete;

    /// Bakes at `fit.scale` for 1:1 screen-space blitting. Call outside BeginDrawing().
    void upload_fitted(const geometry::TerrainMesh& mesh, const geometry::ViewFit& fit);

    /// Bakes in world space at `preferred_scale` (capped to 8k). Call outside BeginDrawing().
    void upload_world(const geometry::TerrainMesh& mesh, float preferred_scale = 1.0f);

    /// Blits the fitted texture in screen space.
    void draw_fitted() const;

    /// Blits the world-baked texture under `camera`.
    void draw_camera(const Camera2D& camera) const;

    /// Frees the GPU render texture. Call before CloseWindow().
    void release();

    bool ready() const noexcept { return target_.id > 0; }

private:
    void bake_triangles(const geometry::TerrainMesh& mesh, float bake_scale);

    static constexpr float kMaxTexture = 8192.0f; ///< Safe WebGL2 / desktop texture ceiling
    static constexpr int   kBleed      = 2;       ///< Border texels preventing edge clipping

    RenderTexture2D target_{};
    int tex_w_ = 0;
    int tex_h_ = 0;
    geometry::Vec2 origin_{};
    float bake_scale_ = 1.0f;
    Rectangle screen_rect_{};
    Rectangle world_rect_{};
};

} // namespace dunjourno::render
