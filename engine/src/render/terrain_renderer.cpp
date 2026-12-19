#include "dunjourno/render/terrain_renderer.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include <raymath.h>
#include <rlgl.h>

#include "terrain_shaders.hpp"

namespace dunjourno::render {

namespace {

void set_uniform_f(const Shader& sh, int loc, float value) {
    if (loc >= 0) SetShaderValue(sh, loc, &value, SHADER_UNIFORM_FLOAT);
}

void set_uniform_v2(const Shader& sh, int loc, float x, float y) {
    if (loc >= 0) {
        const float v[2] = { x, y };
        SetShaderValue(sh, loc, v, SHADER_UNIFORM_VEC2);
    }
}

void set_uniform_v3(const Shader& sh, int loc, float x, float y, float z) {
    if (loc >= 0) {
        const float v[3] = { x, y, z };
        SetShaderValue(sh, loc, v, SHADER_UNIFORM_VEC3);
    }
}

void set_uniform_rgb(const Shader& sh, int loc, core::RgbF c) {
    set_uniform_v3(sh, loc, c.r, c.g, c.b);
}

Texture2D make_rgba_texture(const uint8_t* rgba, int w, int h) {
    Image img{};
    img.data    = const_cast<uint8_t*>(rgba);
    img.width   = w;
    img.height  = h;
    img.mipmaps = 1;
    img.format  = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;

    Texture2D tex = LoadTextureFromImage(img);
    SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(tex, TEXTURE_WRAP_CLAMP);
    return tex;
}

uint8_t to_u8(float v) noexcept {
    return static_cast<uint8_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f));
}

} // namespace

bool TerrainRenderer::init() {
    if (shaders_ready_) return true;

    terrain_shader_ = LoadShaderFromMemory(shaders::kTerrainVS, shaders::kTerrainFS);
    shadow_shader_  = LoadShaderFromMemory(shaders::kTreeShadowVS, shaders::kTreeShadowFS);
    tree_shader_    = LoadShaderFromMemory(shaders::kTreeVS, shaders::kTreeFS);

    if (terrain_shader_.id == 0 || shadow_shader_.id == 0 || tree_shader_.id == 0) {
        release();
        return false;
    }

    // Cache terrain shader uniform locations.
    t_loc_.grid_size        = GetShaderLocation(terrain_shader_, "u_gridSize");
    t_loc_.max_height       = GetShaderLocation(terrain_shader_, "u_maxHeight");
    t_loc_.col_meadow       = GetShaderLocation(terrain_shader_, "u_colMeadow");
    t_loc_.col_forest_floor = GetShaderLocation(terrain_shader_, "u_colForestFloor");
    t_loc_.col_dirt         = GetShaderLocation(terrain_shader_, "u_colDirt");
    t_loc_.col_highland     = GetShaderLocation(terrain_shader_, "u_colHighland");
    t_loc_.col_rock         = GetShaderLocation(terrain_shader_, "u_colRock");
    t_loc_.col_snow         = GetShaderLocation(terrain_shader_, "u_colSnow");
    t_loc_.col_haze         = GetShaderLocation(terrain_shader_, "u_colHaze");
    t_loc_.snow_line        = GetShaderLocation(terrain_shader_, "u_snowLine");
    t_loc_.snow_slope_max   = GetShaderLocation(terrain_shader_, "u_snowSlopeMax");
    t_loc_.cliff_slope      = GetShaderLocation(terrain_shader_, "u_cliffSlope");
    t_loc_.highland_line    = GetShaderLocation(terrain_shader_, "u_highlandLine");
    t_loc_.strata_strength  = GetShaderLocation(terrain_shader_, "u_strataStrength");
    t_loc_.micro_grain      = GetShaderLocation(terrain_shader_, "u_microGrain");
    t_loc_.haze_strength    = GetShaderLocation(terrain_shader_, "u_hazeStrength");
    t_loc_.use_tex_pack     = GetShaderLocation(terrain_shader_, "u_useTexturePack");
    t_loc_.tex_pack_blend   = GetShaderLocation(terrain_shader_, "u_texPackBlend");
    t_loc_.tex_pack_scale   = GetShaderLocation(terrain_shader_, "u_texPackScale");
    t_loc_.sun_dir          = GetShaderLocation(terrain_shader_, "u_sunDir");
    t_loc_.sun_color        = GetShaderLocation(terrain_shader_, "u_sunColor");
    t_loc_.sky_color        = GetShaderLocation(terrain_shader_, "u_skyColor");
    t_loc_.sun_intensity    = GetShaderLocation(terrain_shader_, "u_sunIntensity");
    t_loc_.ambient_strength = GetShaderLocation(terrain_shader_, "u_ambientStrength");

    // Cache tree shadow & canopy uniform locations.
    s_loc_.sun_dir          = GetShaderLocation(shadow_shader_, "u_sunDir");

    f_loc_.grid_size        = GetShaderLocation(tree_shader_, "u_gridSize");
    f_loc_.max_height       = GetShaderLocation(tree_shader_, "u_maxHeight");
    f_loc_.sun_dir          = GetShaderLocation(tree_shader_, "u_sunDir");
    f_loc_.sun_color        = GetShaderLocation(tree_shader_, "u_sunColor");
    f_loc_.sky_color        = GetShaderLocation(tree_shader_, "u_skyColor");
    f_loc_.col_haze         = GetShaderLocation(tree_shader_, "u_colHaze");
    f_loc_.sun_intensity    = GetShaderLocation(tree_shader_, "u_sunIntensity");
    f_loc_.ambient_strength = GetShaderLocation(tree_shader_, "u_ambientStrength");
    f_loc_.haze_strength    = GetShaderLocation(tree_shader_, "u_hazeStrength");

    // 1x1 white fallback texture so texture2 is always valid even without a custom T3 pack.
    const uint8_t white_px[4] = { 255, 255, 255, 255 };
    dummy_pack_tex_ = make_rgba_texture(white_px, 1, 1);

    terrain_mat_ = LoadMaterialDefault();
    terrain_mat_.shader = terrain_shader_;
    terrain_mat_.maps[MATERIAL_MAP_NORMAL].texture = dummy_pack_tex_;

    shadow_mat_ = LoadMaterialDefault();
    shadow_mat_.shader = shadow_shader_;

    tree_mat_ = LoadMaterialDefault();
    tree_mat_.shader = tree_shader_;

    shaders_ready_ = true;

    tree_atlas_.build(theme_);
    theme_atlas_built_ = true;
    shadow_mat_.maps[MATERIAL_MAP_DIFFUSE].texture = tree_atlas_.shadow_texture();
    tree_mat_.maps[MATERIAL_MAP_DIFFUSE].texture   = tree_atlas_.atlas_texture();

    apply_theme_uniforms();
    apply_atmosphere_uniforms();
    apply_material_pack_uniforms();
    return true;
}

void TerrainRenderer::upload_surface(const geometry::TerrainSurface& surface) {
    if (!shaders_ready_ && !init()) return;
    unload_surface_gpu();
    if (surface.empty() || surface.map_width < 2 || surface.map_height < 2) return;

    grid_w_     = static_cast<float>(surface.map_width);
    grid_h_     = static_cast<float>(surface.map_height);
    max_height_ = std::max(surface.max_height, 0.05f);

    normal_ao_tex_ = make_rgba_texture(
        surface.normal_ao_rgba.data(),
        static_cast<int>(surface.map_width),
        static_cast<int>(surface.map_height)
    );
    height_attr_tex_ = make_rgba_texture(
        surface.height_attr_rgba.data(),
        static_cast<int>(surface.map_width),
        static_cast<int>(surface.map_height)
    );

    const int vcount = static_cast<int>(surface.vertex_count());
    terrain_mesh_ = {};
    terrain_mesh_.vertexCount   = vcount;
    terrain_mesh_.triangleCount = static_cast<int>(surface.triangle_count());
    terrain_mesh_.vertices      = static_cast<float*>(MemAlloc(static_cast<unsigned int>(surface.positions.size() * sizeof(float))));
    terrain_mesh_.texcoords     = static_cast<float*>(MemAlloc(static_cast<unsigned int>(surface.texcoords.size() * sizeof(float))));

    std::memcpy(terrain_mesh_.vertices, surface.positions.data(), surface.positions.size() * sizeof(float));
    std::memcpy(terrain_mesh_.texcoords, surface.texcoords.data(), surface.texcoords.size() * sizeof(float));

    UploadMesh(&terrain_mesh_, false);
    terrain_ready_ = true;

    terrain_mat_.maps[MATERIAL_MAP_DIFFUSE].texture   = normal_ao_tex_;
    terrain_mat_.maps[MATERIAL_MAP_METALNESS].texture = height_attr_tex_;
    terrain_mat_.maps[MATERIAL_MAP_NORMAL].texture    = has_custom_pack_ ? custom_pack_tex_ : dummy_pack_tex_;

    tree_mat_.maps[MATERIAL_MAP_METALNESS].texture = height_attr_tex_;

    set_uniform_v2(terrain_shader_, t_loc_.grid_size, grid_w_, grid_h_);
    set_uniform_f(terrain_shader_, t_loc_.max_height, max_height_);
    set_uniform_v2(tree_shader_, f_loc_.grid_size, grid_w_, grid_h_);
    set_uniform_f(tree_shader_, f_loc_.max_height, max_height_);
}

void TerrainRenderer::upload_trees(std::span<const core::TreeInstance> trees,
                                   const geometry::IsoProjection& projection,
                                   size_t grid_width,
                                   size_t grid_height) {
    if (!shaders_ready_ && !init()) return;
    unload_tree_gpu();
    tree_count_ = trees.size();
    if (trees.empty() || grid_width < 2 || grid_height < 2) return;

    const int count = static_cast<int>(trees.size());
    const int vcount = count * 6;
    const int tcount = count * 2;

    shadow_mesh_ = {};
    shadow_mesh_.vertexCount   = vcount;
    shadow_mesh_.triangleCount = tcount;
    shadow_mesh_.vertices      = static_cast<float*>(MemAlloc(static_cast<unsigned int>(vcount * 3 * sizeof(float))));
    shadow_mesh_.texcoords     = static_cast<float*>(MemAlloc(static_cast<unsigned int>(vcount * 2 * sizeof(float))));
    shadow_mesh_.normals       = static_cast<float*>(MemAlloc(static_cast<unsigned int>(vcount * 3 * sizeof(float))));

    tree_mesh_ = {};
    tree_mesh_.vertexCount   = vcount;
    tree_mesh_.triangleCount = tcount;
    tree_mesh_.vertices      = static_cast<float*>(MemAlloc(static_cast<unsigned int>(vcount * 3 * sizeof(float))));
    tree_mesh_.texcoords     = static_cast<float*>(MemAlloc(static_cast<unsigned int>(vcount * 2 * sizeof(float))));
    tree_mesh_.normals       = static_cast<float*>(MemAlloc(static_cast<unsigned int>(vcount * 3 * sizeof(float))));
    tree_mesh_.colors        = static_cast<unsigned char*>(MemAlloc(static_cast<unsigned int>(vcount * 4 * sizeof(unsigned char))));

    // Base world-pixel tree height scales proportionally with cell size.
    const float base_size = projection.cell_w * 1.72f;
    // Trunk anchor sits at y = 118 / 128 inside each sprite tile.
    constexpr float kAnchorY = 118.0f / 128.0f;
    constexpr float kInvVariants = 1.0f / static_cast<float>(TreeAtlas::kVariantCount);

    const float inv_w = 1.0f / static_cast<float>(grid_width - 1);
    const float inv_h = 1.0f / static_cast<float>(grid_height - 1);
    const float u_bias = 0.5f / static_cast<float>(grid_width);
    const float v_bias = 0.5f / static_cast<float>(grid_height);
    const float u_span = static_cast<float>(grid_width - 1) / static_cast<float>(grid_width);
    const float v_span = static_cast<float>(grid_height - 1) / static_cast<float>(grid_height);

    for (size_t i = 0; i < trees.size(); ++i) {
        const core::TreeInstance& tr = trees[i];
        const geometry::Vec2 base = projection.project(tr.x, tr.y, tr.ground_h);

        // Bias slightly forward so trunk base does not clip into its own hillside,
        // while ridges >= 1 cell in front cleanly occlude trees behind them.
        const float z_shadow = geometry::depth_for_grid_y(tr.y + 0.28f, grid_height);
        const float z_tree   = geometry::depth_for_grid_y(tr.y + 0.45f, grid_height);

        const float sz = base_size * tr.scale;
        const float half_w = sz * 0.5f;
        const float top_y  = base.y - sz * kAnchorY;
        const float bot_y  = base.y + sz * (1.0f - kAnchorY);

        // Inset atlas UVs slightly to avoid bleeding from neighbouring sprite tiles.
        const float tile_idx = static_cast<float>(tr.variant % TreeAtlas::kVariantCount);
        const float u0 = (tile_idx + 0.008f) * kInvVariants;
        const float u1 = (tile_idx + 0.992f) * kInvVariants;

        // Encode grid UV + tint jitter + snow dust into vertexColor for the tree shader.
        const uint8_t cr = to_u8(u_bias + (tr.x * inv_w) * u_span);
        const uint8_t cg = to_u8(v_bias + (tr.y * inv_h) * v_span);
        const uint8_t cb = to_u8(tr.tint_shift * 0.5f + 0.5f);
        const uint8_t ca = to_u8(tr.snow_dust);

        // Quad corners: TL(0), BL(1), TR(2), BR(3) -> 2 CCW triangles: (0,1,2) & (1,3,2)
        const float tx[4] = { base.x - half_w, base.x - half_w, base.x + half_w, base.x + half_w };
        const float ty[4] = { top_y,           bot_y,           top_y,           bot_y           };
        const float tu[4] = { u0, u0, u1, u1 };
        const float tv[4] = { 0.0f, 1.0f, 0.0f, 1.0f };
        const float lu[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
        const float lv[4] = { 0.0f, 1.0f, 0.0f, 1.0f };

        // Shadow quad local coordinates: perp_x in [-sr, +sr], along_y in [0, 1]
        const float sr = sz * 0.34f;
        const float sx_loc[4] = { -sr, -sr, sr, sr };
        const float sy_loc[4] = { 0.0f, 1.0f, 0.0f, 1.0f };
        const float su[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
        const float sv[4] = { 0.0f, 1.0f, 0.0f, 1.0f };

        constexpr int kTriIdx[6] = { 0, 1, 2, 1, 3, 2 };
        const size_t vbase = i * 6;

        for (int k = 0; k < 6; ++k) {
            const int c = kTriIdx[k];
            const size_t vi = vbase + static_cast<size_t>(k);

            // Tree canopy vertex
            tree_mesh_.vertices[vi * 3 + 0] = tx[c];
            tree_mesh_.vertices[vi * 3 + 1] = ty[c];
            tree_mesh_.vertices[vi * 3 + 2] = z_tree;

            tree_mesh_.texcoords[vi * 2 + 0] = tu[c];
            tree_mesh_.texcoords[vi * 2 + 1] = tv[c];

            tree_mesh_.normals[vi * 3 + 0] = lu[c];
            tree_mesh_.normals[vi * 3 + 1] = lv[c];
            tree_mesh_.normals[vi * 3 + 2] = 0.0f;

            tree_mesh_.colors[vi * 4 + 0] = cr;
            tree_mesh_.colors[vi * 4 + 1] = cg;
            tree_mesh_.colors[vi * 4 + 2] = cb;
            tree_mesh_.colors[vi * 4 + 3] = ca;

            // Ground shadow vertex (projected dynamically in kTreeShadowVS)
            shadow_mesh_.vertices[vi * 3 + 0] = base.x;
            shadow_mesh_.vertices[vi * 3 + 1] = base.y;
            shadow_mesh_.vertices[vi * 3 + 2] = z_shadow;

            shadow_mesh_.texcoords[vi * 2 + 0] = su[c];
            shadow_mesh_.texcoords[vi * 2 + 1] = sv[c];

            shadow_mesh_.normals[vi * 3 + 0] = sx_loc[c];
            shadow_mesh_.normals[vi * 3 + 1] = sy_loc[c];
            shadow_mesh_.normals[vi * 3 + 2] = sz;
        }
    }

    UploadMesh(&shadow_mesh_, false);
    UploadMesh(&tree_mesh_, false);
    trees_ready_ = true;
}

void TerrainRenderer::set_theme(const core::BiomeTheme& theme) {
    const core::BiomeTheme clean = theme.sanitized();
    const bool rebuild_atlas = !theme_atlas_built_ || theme_.foliage_differs(clean);
    theme_ = clean;

    if (!shaders_ready_) return;
    if (rebuild_atlas) {
        tree_atlas_.build(theme_);
        theme_atlas_built_ = true;
        shadow_mat_.maps[MATERIAL_MAP_DIFFUSE].texture = tree_atlas_.shadow_texture();
        tree_mat_.maps[MATERIAL_MAP_DIFFUSE].texture   = tree_atlas_.atlas_texture();
    }
    apply_theme_uniforms();
}

void TerrainRenderer::set_atmosphere(const geometry::SunAtmosphere& atmosphere) {
    atmosphere_ = atmosphere;
    if (shaders_ready_) apply_atmosphere_uniforms();
}

bool TerrainRenderer::set_material_pack_rgba(const uint8_t* rgba, int width, int height,
                                             float blend, float tile_scale) {
    if (!rgba || width < 3 || height < 2) return false;
    if (!shaders_ready_ && !init()) return false;

    if (custom_pack_tex_.id > 0) UnloadTexture(custom_pack_tex_);
    custom_pack_tex_ = make_rgba_texture(rgba, width, height);
    has_custom_pack_ = (custom_pack_tex_.id > 0);
    pack_blend_      = std::clamp(blend, 0.0f, 1.0f);
    pack_scale_      = std::clamp(tile_scale, 0.02f, 4.0f);

    terrain_mat_.maps[MATERIAL_MAP_NORMAL].texture = has_custom_pack_ ? custom_pack_tex_ : dummy_pack_tex_;
    apply_material_pack_uniforms();
    return has_custom_pack_;
}

void TerrainRenderer::clear_material_pack() {
    if (custom_pack_tex_.id > 0) {
        UnloadTexture(custom_pack_tex_);
        custom_pack_tex_ = {};
    }
    has_custom_pack_ = false;
    if (shaders_ready_) {
        terrain_mat_.maps[MATERIAL_MAP_NORMAL].texture = dummy_pack_tex_;
        apply_material_pack_uniforms();
    }
}

void TerrainRenderer::draw_camera(const Camera2D& camera) const {
    if (!ready()) return;

    BeginMode2D(camera);
        rlDrawRenderBatchActive();
        rlDisableBackfaceCulling();
        rlEnableDepthTest();
        rlEnableDepthMask();

        // 1. Opaque terrain surface writes exact orthographic Z depth per row.
        DrawMesh(terrain_mesh_, terrain_mat_, MatrixIdentity());

        // 2. Depth-tested, back-to-front alpha-blended tree shadows & canopies.
        if (trees_ready_ && tree_count_ > 0) {
            rlDisableDepthMask();
            DrawMesh(shadow_mesh_, shadow_mat_, MatrixIdentity());
            DrawMesh(tree_mesh_, tree_mat_, MatrixIdentity());
            rlEnableDepthMask();
        }

        rlDisableDepthTest();
        rlEnableBackfaceCulling();
    EndMode2D();
}

void TerrainRenderer::unload_surface_gpu() {
    if (terrain_ready_) {
        UnloadMesh(terrain_mesh_);
        terrain_mesh_ = {};
        terrain_ready_ = false;
    }
    if (normal_ao_tex_.id > 0) {
        UnloadTexture(normal_ao_tex_);
        normal_ao_tex_ = {};
    }
    if (height_attr_tex_.id > 0) {
        UnloadTexture(height_attr_tex_);
        height_attr_tex_ = {};
    }
}

void TerrainRenderer::unload_tree_gpu() {
    if (trees_ready_) {
        UnloadMesh(shadow_mesh_);
        UnloadMesh(tree_mesh_);
        shadow_mesh_ = {};
        tree_mesh_   = {};
        trees_ready_ = false;
    }
    tree_count_ = 0;
}

void TerrainRenderer::release() {
    unload_tree_gpu();
    unload_surface_gpu();
    clear_material_pack();
    tree_atlas_.release();
    theme_atlas_built_ = false;

    if (dummy_pack_tex_.id > 0) {
        UnloadTexture(dummy_pack_tex_);
        dummy_pack_tex_ = {};
    }
    if (terrain_shader_.id > 0) {
        UnloadShader(terrain_shader_);
        terrain_shader_ = {};
    }
    if (shadow_shader_.id > 0) {
        UnloadShader(shadow_shader_);
        shadow_shader_ = {};
    }
    if (tree_shader_.id > 0) {
        UnloadShader(tree_shader_);
        tree_shader_ = {};
    }

    // Free Raylib default material maps array without double-unloading owned shaders/textures.
    if (terrain_mat_.maps != nullptr) {
        RL_FREE(terrain_mat_.maps);
        terrain_mat_.maps = nullptr;
    }
    if (shadow_mat_.maps != nullptr) {
        RL_FREE(shadow_mat_.maps);
        shadow_mat_.maps = nullptr;
    }
    if (tree_mat_.maps != nullptr) {
        RL_FREE(tree_mat_.maps);
        tree_mat_.maps = nullptr;
    }

    shaders_ready_ = false;
}

void TerrainRenderer::apply_theme_uniforms() {
    set_uniform_rgb(terrain_shader_, t_loc_.col_meadow,       theme_.meadow);
    set_uniform_rgb(terrain_shader_, t_loc_.col_forest_floor, theme_.forest_floor);
    set_uniform_rgb(terrain_shader_, t_loc_.col_dirt,         theme_.dirt);
    set_uniform_rgb(terrain_shader_, t_loc_.col_highland,     theme_.highland);
    set_uniform_rgb(terrain_shader_, t_loc_.col_rock,         theme_.rock);
    set_uniform_rgb(terrain_shader_, t_loc_.col_snow,         theme_.snow);
    set_uniform_rgb(terrain_shader_, t_loc_.col_haze,         theme_.haze_color);

    set_uniform_f(terrain_shader_, t_loc_.snow_line,       theme_.snow_line);
    set_uniform_f(terrain_shader_, t_loc_.snow_slope_max,  theme_.snow_slope_max);
    set_uniform_f(terrain_shader_, t_loc_.cliff_slope,     theme_.cliff_slope);
    set_uniform_f(terrain_shader_, t_loc_.highland_line,   theme_.highland_line);
    set_uniform_f(terrain_shader_, t_loc_.strata_strength, theme_.strata_strength);
    set_uniform_f(terrain_shader_, t_loc_.micro_grain,     theme_.micro_grain);
    set_uniform_f(terrain_shader_, t_loc_.haze_strength,   theme_.haze_strength);

    set_uniform_rgb(tree_shader_, f_loc_.col_haze,      theme_.haze_color);
    set_uniform_f(tree_shader_,   f_loc_.haze_strength, theme_.haze_strength);
}

void TerrainRenderer::apply_atmosphere_uniforms() {
    const auto& a = atmosphere_;
    set_uniform_v3(terrain_shader_, t_loc_.sun_dir,   a.sun_dir.x, a.sun_dir.y, a.sun_dir.z);
    set_uniform_v3(terrain_shader_, t_loc_.sun_color, a.sun_color.x, a.sun_color.y, a.sun_color.z);
    set_uniform_v3(terrain_shader_, t_loc_.sky_color, a.sky_color.x, a.sky_color.y, a.sky_color.z);
    set_uniform_f(terrain_shader_,  t_loc_.sun_intensity,    a.sun_intensity);
    set_uniform_f(terrain_shader_,  t_loc_.ambient_strength, a.ambient_strength);

    set_uniform_v3(shadow_shader_, s_loc_.sun_dir, a.sun_dir.x, a.sun_dir.y, a.sun_dir.z);

    set_uniform_v3(tree_shader_, f_loc_.sun_dir,   a.sun_dir.x, a.sun_dir.y, a.sun_dir.z);
    set_uniform_v3(tree_shader_, f_loc_.sun_color, a.sun_color.x, a.sun_color.y, a.sun_color.z);
    set_uniform_v3(tree_shader_, f_loc_.sky_color, a.sky_color.x, a.sky_color.y, a.sky_color.z);
    set_uniform_f(tree_shader_,  f_loc_.sun_intensity,    a.sun_intensity);
    set_uniform_f(tree_shader_,  f_loc_.ambient_strength, a.ambient_strength);
}

void TerrainRenderer::apply_material_pack_uniforms() {
    set_uniform_f(terrain_shader_, t_loc_.use_tex_pack,   has_custom_pack_ ? 1.0f : 0.0f);
    set_uniform_f(terrain_shader_, t_loc_.tex_pack_blend, pack_blend_);
    set_uniform_f(terrain_shader_, t_loc_.tex_pack_scale, pack_scale_);
}

} // namespace dunjourno::render
