#pragma once

#include <cstdint>
#include <span>

#include <raylib.h>

#include "dunjourno/core/biome_theme.hpp"
#include "dunjourno/core/tree.hpp"
#include "dunjourno/geometry/iso_projection.hpp"
#include "dunjourno/geometry/terrain_surface.hpp"
#include "dunjourno/render/tree_atlas.hpp"

namespace dunjourno::render {

/**
 * @brief GPU-accelerated terrain + forest renderer (Raylib GL 3.3 / WebGL ES 2.0).
 *
 * Uploads static vertex buffers (terrain mesh, dynamic tree shadow quads,
 * back-to-front sorted tree canopy quads) and RGBA8 attribute maps once per
 * terrain rebuild. Renders live under Camera2D with hardware depth testing so
 * zooming up to 6x stays 1:1 crisp and sun/biome updates run at 60 FPS via
 * shader uniforms with zero mesh rebuild.
 */
class TerrainRenderer {
public:
    TerrainRenderer() = default;
    TerrainRenderer(const TerrainRenderer&) = delete;
    TerrainRenderer& operator=(const TerrainRenderer&) = delete;

    /// Compiles shaders and initializes default GPU resources. Call after InitWindow().
    bool init();

    /// Uploads terrain geometry VBOs and surface attribute maps.
    void upload_surface(const geometry::TerrainSurface& surface);

    /// Uploads back-to-front sorted tree canopy & shadow VBOs for `trees`.
    void upload_trees(std::span<const core::TreeInstance> trees,
                      const geometry::IsoProjection& projection,
                      size_t grid_width,
                      size_t grid_height);

    /// Updates biome shader uniforms and rebuilds the procedural tree atlas when foliage changes.
    void set_theme(const core::BiomeTheme& theme);

    /// Updates live sun/sky lighting uniforms (60 FPS, zero geometry rebuild).
    void set_atmosphere(const geometry::SunAtmosphere& atmosphere);

    /// T3 hook: binds a custom 3x2 tileable material texture atlas (RGBA8 pixel buffer).
    /// Layout: row 0 = [meadow, forest_floor, dirt], row 1 = [highland, rock, snow].
    bool set_material_pack_rgba(const uint8_t* rgba, int width, int height,
                                float blend = 0.85f, float tile_scale = 0.28f);

    /// Reverts to pure procedural T2 splatting.
    void clear_material_pack();

    /// Renders depth-tested terrain, directional tree shadows, and tree canopies under `camera`.
    void draw_camera(const Camera2D& camera) const;

    /// Releases all GPU buffers, textures, and shaders. Call before CloseWindow().
    void release();

    bool ready() const noexcept { return shaders_ready_ && terrain_ready_; }
    size_t tree_count() const noexcept { return tree_count_; }

private:
    void unload_surface_gpu();
    void unload_tree_gpu();
    void apply_theme_uniforms();
    void apply_atmosphere_uniforms();
    void apply_material_pack_uniforms();

    // Shaders & cached uniform locations
    Shader terrain_shader_{};
    Shader shadow_shader_{};
    Shader tree_shader_{};
    bool   shaders_ready_ = false;

    struct TerrainUniforms {
        int grid_size        = -1;
        int max_height       = -1;
        int col_meadow       = -1;
        int col_forest_floor = -1;
        int col_dirt         = -1;
        int col_highland     = -1;
        int col_rock         = -1;
        int col_snow         = -1;
        int col_haze         = -1;
        int snow_line        = -1;
        int snow_slope_max   = -1;
        int cliff_slope      = -1;
        int highland_line    = -1;
        int strata_strength  = -1;
        int micro_grain      = -1;
        int haze_strength    = -1;
        int use_tex_pack     = -1;
        int tex_pack_blend   = -1;
        int tex_pack_scale   = -1;
        int sun_dir          = -1;
        int sun_color        = -1;
        int sky_color        = -1;
        int sun_intensity    = -1;
        int ambient_strength = -1;
    } t_loc_{};

    struct ShadowUniforms {
        int sun_dir = -1;
    } s_loc_{};

    struct TreeUniforms {
        int grid_size        = -1;
        int max_height       = -1;
        int sun_dir          = -1;
        int sun_color        = -1;
        int sky_color        = -1;
        int col_haze         = -1;
        int sun_intensity    = -1;
        int ambient_strength = -1;
        int haze_strength    = -1;
    } f_loc_{};

    // GPU meshes & materials
    Mesh     terrain_mesh_{};
    Material terrain_mat_{};
    bool     terrain_ready_ = false;

    Mesh     shadow_mesh_{};
    Material shadow_mat_{};
    Mesh     tree_mesh_{};
    Material tree_mat_{};
    bool     trees_ready_ = false;
    size_t   tree_count_  = 0;

    // GPU textures
    Texture2D normal_ao_tex_{};
    Texture2D height_attr_tex_{};
    Texture2D dummy_pack_tex_{};
    Texture2D custom_pack_tex_{};
    bool      has_custom_pack_ = false;
    float     pack_blend_      = 0.85f;
    float     pack_scale_      = 0.28f;

    TreeAtlas tree_atlas_{};

    // Cached state for uniform synchronization
    float grid_w_     = 128.0f;
    float grid_h_     = 128.0f;
    float max_height_ = 1.0f;

    core::BiomeTheme theme_ = core::BiomeTheme::from_preset(core::BiomePreset::Alpine);
    bool theme_atlas_built_ = false;
    geometry::SunAtmosphere atmosphere_ = geometry::SunAtmosphere::from_time_of_day(15.0f);
};

} // namespace dunjourno::render
