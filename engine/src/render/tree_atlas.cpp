#include "dunjourno/render/tree_atlas.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace dunjourno::render {

namespace {

struct PixelCanvas {
    int width  = 0;
    int height = 0;
    std::vector<uint8_t> rgba;

    PixelCanvas(int w, int h) : width(w), height(h), rgba(static_cast<size_t>(w * h * 4), 0) {}

    void blend_pixel(int x, int y, core::RgbF col, float alpha) noexcept {
        if (x < 0 || x >= width || y < 0 || y >= height || alpha <= 1e-4f) return;
        const float a = std::clamp(alpha, 0.0f, 1.0f);
        const size_t idx = static_cast<size_t>((y * width + x) * 4);

        const float dst_a = static_cast<float>(rgba[idx + 3]) / 255.0f;
        const float out_a = a + dst_a * (1.0f - a);
        if (out_a <= 1e-5f) return;

        const float dst_r = static_cast<float>(rgba[idx + 0]) / 255.0f;
        const float dst_g = static_cast<float>(rgba[idx + 1]) / 255.0f;
        const float dst_b = static_cast<float>(rgba[idx + 2]) / 255.0f;

        const float out_r = (col.r * a + dst_r * dst_a * (1.0f - a)) / out_a;
        const float out_g = (col.g * a + dst_g * dst_a * (1.0f - a)) / out_a;
        const float out_b = (col.b * a + dst_b * dst_a * (1.0f - a)) / out_a;

        rgba[idx + 0] = static_cast<uint8_t>(std::lround(std::clamp(out_r, 0.0f, 1.0f) * 255.0f));
        rgba[idx + 1] = static_cast<uint8_t>(std::lround(std::clamp(out_g, 0.0f, 1.0f) * 255.0f));
        rgba[idx + 2] = static_cast<uint8_t>(std::lround(std::clamp(out_b, 0.0f, 1.0f) * 255.0f));
        rgba[idx + 3] = static_cast<uint8_t>(std::lround(std::clamp(out_a, 0.0f, 1.0f) * 255.0f));
    }
};

uint32_t hash32(uint32_t x) noexcept {
    x ^= x >> 16U;
    x *= 0x7FEB352DU;
    x ^= x >> 15U;
    x *= 0x846CA68BU;
    x ^= x >> 16U;
    return x;
}

float rand01(uint32_t& state) noexcept {
    state = hash32(state + 0x9E3779B9U);
    return static_cast<float>(state & 0x00FFFFFFU) / static_cast<float>(0x01000000U);
}

core::RgbF mix_rgb(core::RgbF a, core::RgbF b, float t) noexcept {
    const float u = std::clamp(t, 0.0f, 1.0f);
    return {
        a.r + (b.r - a.r) * u,
        a.g + (b.g - a.g) * u,
        a.b + (b.b - a.b) * u
    };
}

core::RgbF scale_rgb(core::RgbF c, float s) noexcept {
    return {
        std::clamp(c.r * s, 0.0f, 1.0f),
        std::clamp(c.g * s, 0.0f, 1.0f),
        std::clamp(c.b * s, 0.0f, 1.0f)
    };
}

/// Paints a soft organic foliage tuft with scalloped edge irregularity and 3D dome shading.
void paint_foliage_tuft(PixelCanvas& dst, int tile_x,
                        float cx, float cy, float rx, float ry,
                        core::RgbF dark_col, core::RgbF light_col,
                        float alpha_scale, float roughness, uint32_t seed) {
    const int min_x = std::max(0, static_cast<int>(std::floor(cx - rx - 3.0f)));
    const int max_x = std::min(TreeAtlas::kTileSize - 1, static_cast<int>(std::ceil(cx + rx + 3.0f)));
    const int min_y = std::max(0, static_cast<int>(std::floor(cy - ry - 3.0f)));
    const int max_y = std::min(TreeAtlas::kTileSize - 1, static_cast<int>(std::ceil(cy + ry + 3.0f)));

    const float phase1 = static_cast<float>(seed & 255U) * 0.025f;
    const float phase2 = static_cast<float>((seed >> 8U) & 255U) * 0.041f;

    for (int y = min_y; y <= max_y; ++y) {
        for (int x = min_x; x <= max_x; ++x) {
            const float nx = (static_cast<float>(x) - cx) / std::max(rx, 0.5f);
            const float ny = (static_cast<float>(y) - cy) / std::max(ry, 0.5f);
            const float ang = std::atan2(ny, nx);
            const float ripple = 1.0f + roughness * (
                0.55f * std::sin(ang * 5.0f + phase1) +
                0.45f * std::cos(ang * 9.0f - phase2)
            );
            const float dist = std::sqrt(nx * nx + ny * ny) / std::max(ripple, 0.35f);
            if (dist >= 1.15f) continue;

            // Soft antialiased edge + subtle per-pixel leaf speckle.
            const float edge = std::clamp((1.12f - dist) / 0.28f, 0.0f, 1.0f);
            const float smooth_a = edge * edge * (3.0f - 2.0f * edge) * alpha_scale;

            // Directional dome shading: upper-left lit, lower-right shaded core.
            const float dome = std::clamp(0.54f - 0.42f * ny - 0.24f * nx - 0.14f * dist * dist, 0.0f, 1.0f);
            const float speckle = static_cast<float>(
                hash32(static_cast<uint32_t>(x * 73856093) ^ static_cast<uint32_t>(y * 19349663) ^ seed) & 255U
            ) / 255.0f;
            const float shade_t = std::clamp(dome + (speckle - 0.5f) * 0.18f, 0.0f, 1.0f);
            dst.blend_pixel(tile_x + x, y, mix_rgb(dark_col, light_col, shade_t), smooth_a);
        }
    }
}

/// Paints a tapered bark trunk with subtle root flare and left-side highlight.
void paint_trunk(PixelCanvas& dst, int tile_x,
                 float base_x, float base_y, float top_y,
                 float base_w, float top_w, core::RgbF bark, float lean) {
    const int y0 = std::max(0, static_cast<int>(std::floor(top_y)));
    const int y1 = std::min(TreeAtlas::kTileSize - 1, static_cast<int>(std::ceil(base_y)));
    const float span = std::max(base_y - top_y, 1.0f);

    for (int y = y0; y <= y1; ++y) {
        const float t = std::clamp((static_cast<float>(y) - top_y) / span, 0.0f, 1.0f);
        const float root_flare = (t > 0.80f) ? (1.0f + (t - 0.80f) * 2.2f) : 1.0f;
        const float half_w = (top_w + (base_w - top_w) * t) * 0.5f * root_flare;
        const float cx = base_x + lean * (1.0f - t);

        const int x0 = std::max(0, static_cast<int>(std::floor(cx - half_w - 1.5f)));
        const int x1 = std::min(TreeAtlas::kTileSize - 1, static_cast<int>(std::ceil(cx + half_w + 1.5f)));
        for (int x = x0; x <= x1; ++x) {
            const float dx = static_cast<float>(x) - cx;
            const float edge = std::clamp((half_w + 0.8f - std::abs(dx)) / 1.4f, 0.0f, 1.0f);
            if (edge <= 0.0f) continue;

            const float side = std::clamp(0.55f - (dx / std::max(half_w, 0.5f)) * 0.45f, 0.0f, 1.0f);
            const float shade = 0.62f + 0.50f * side * (0.65f + 0.35f * t);
            dst.blend_pixel(tile_x + x, y, scale_rgb(bark, shade), edge);
        }
    }
}

/// Paints a conifer variant (Pine, Spruce, or Snow-dusted Alpine Conifer).
void paint_conifer(PixelCanvas& dst, int tile_x, const core::BiomeTheme& theme,
                   bool full_spruce, bool snow_dusted, uint32_t seed) {
    uint32_t rng = seed;
    const float cx = 64.0f + (rand01(rng) - 0.5f) * 4.0f;
    const float base_y = 118.0f;
    const float top_y = full_spruce ? (16.0f + rand01(rng) * 8.0f) : (10.0f + rand01(rng) * 8.0f);
    const float lean = (rand01(rng) - 0.5f) * 4.0f;

    const float trunk_base_w = full_spruce ? 11.5f : 9.5f;
    paint_trunk(dst, tile_x, cx, base_y, top_y + 24.0f, trunk_base_w, 3.0f, theme.trunk_color, lean);

    const float crown_bottom = full_spruce ? (base_y - 12.0f) : (base_y - 20.0f);
    const float crown_h = crown_bottom - top_y;
    const int tiers = full_spruce ? 9 : 8;
    const float max_radius = full_spruce ? 40.0f : 31.0f;

    const core::RgbF deep_shadow = scale_rgb(theme.conifer_dark, 0.68f);
    const core::RgbF snow_shade  = scale_rgb(theme.snow, 0.84f);

    // Paint bottom-to-top so upper bough tiers naturally overlap lower tiers.
    for (int i = 0; i < tiers; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(tiers - 1); // 0 = bottom, 1 = spire tip
        const float ty = crown_bottom - t * crown_h;
        const float tier_cx = cx + lean * t + (rand01(rng) - 0.5f) * 3.0f;

        // Conical silhouette with slightly wider lower skirt.
        const float profile = std::pow(1.0f - t * 0.88f, full_spruce ? 0.86f : 0.96f);
        const float half_span = std::max(5.5f, max_radius * profile);

        // Dark shadowed inner bough core.
        paint_foliage_tuft(
            dst, tile_x,
            tier_cx + 1.5f, ty + 3.0f,
            half_span * 0.88f, std::max(5.5f, 11.5f * (1.0f - t * 0.45f)),
            deep_shadow, theme.conifer_dark,
            0.96f, 0.18f, hash32(rng + static_cast<uint32_t>(i * 31))
        );

        // Individual outward-drooping needle boughs across the tier.
        const int boughs = std::max(3, static_cast<int>(std::lround(4.0f + 5.0f * (1.0f - t * 0.65f))));
        for (int b = 0; b < boughs; ++b) {
            const float u = (boughs == 1) ? 0.0f : (static_cast<float>(b) / static_cast<float>(boughs - 1) * 2.0f - 1.0f);
            const float bx = tier_cx + u * half_span * 0.78f + (rand01(rng) - 0.5f) * 3.5f;
            const float droop = std::abs(u) * (full_spruce ? 5.5f : 4.2f);
            const float by = ty + droop + (rand01(rng) - 0.5f) * 3.0f;

            const float brx = std::max(4.5f, half_span * (0.34f + 0.14f * (1.0f - std::abs(u))));
            const float bry = std::max(4.0f, 8.8f * (1.0f - t * 0.38f));

            // Sunlit upper-left bias + altitude brightness gradient.
            const float lit_boost = std::clamp(0.28f + 0.48f * t - 0.25f * u, 0.0f, 1.0f);
            const core::RgbF b_dark  = mix_rgb(deep_shadow, theme.conifer_dark, 0.55f + 0.35f * t);
            const core::RgbF b_light = mix_rgb(theme.conifer_dark, theme.conifer_light, 0.45f + 0.55f * lit_boost);

            paint_foliage_tuft(
                dst, tile_x, bx, by, brx, bry,
                b_dark, b_light,
                0.92f, 0.24f, hash32(rng + static_cast<uint32_t>(i * 97 + b * 17))
            );

            // Optional snow pillows resting along the upper ledge of each bough.
            if (snow_dusted && theme.snow_cap_amount > 0.05f && (rand01(rng) < 0.72f + 0.25f * t)) {
                const float snow_alpha = std::clamp(0.45f + 0.50f * theme.snow_cap_amount, 0.0f, 0.96f);
                paint_foliage_tuft(
                    dst, tile_x,
                    bx - 0.6f, by - bry * 0.36f,
                    brx * 0.76f, bry * 0.52f,
                    snow_shade, theme.snow,
                    snow_alpha, 0.18f, hash32(rng + static_cast<uint32_t>(i * 193 + b * 29))
                );
            }
        }
    }

    // Crisp needle spire tip.
    paint_foliage_tuft(
        dst, tile_x, cx + lean, top_y + 3.0f, 5.0f, 10.0f,
        theme.conifer_dark, theme.conifer_light, 0.95f, 0.20f, hash32(rng + 777U)
    );
    if (snow_dusted && theme.snow_cap_amount > 0.1f) {
        paint_foliage_tuft(
            dst, tile_x, cx + lean, top_y + 1.5f, 4.0f, 6.0f,
            snow_shade, theme.snow, 0.85f * theme.snow_cap_amount, 0.14f, hash32(rng + 991U)
        );
    }
}

/// Paints an organic multi-lobe broadleaf (oak / maple / birch) crown.
void paint_broadleaf(PixelCanvas& dst, int tile_x, const core::BiomeTheme& theme, uint32_t seed) {
    uint32_t rng = seed;
    const float cx = 64.0f + (rand01(rng) - 0.5f) * 5.0f;
    const float base_y = 118.0f;
    const float trunk_top = 66.0f + (rand01(rng) - 0.5f) * 6.0f;
    const float lean = (rand01(rng) - 0.5f) * 5.0f;

    // Trunk + two subtle upper limbs visible beneath the canopy.
    paint_trunk(dst, tile_x, cx, base_y, trunk_top, 14.0f, 7.0f, theme.trunk_color, lean);
    paint_trunk(dst, tile_x, cx + lean * 0.7f, trunk_top + 14.0f, trunk_top - 12.0f, 6.0f, 3.0f,
                scale_rgb(theme.trunk_color, 0.88f), -13.0f);
    paint_trunk(dst, tile_x, cx + lean * 0.7f, trunk_top + 12.0f, trunk_top - 10.0f, 6.0f, 3.0f,
                scale_rgb(theme.trunk_color, 0.82f), 14.0f);

    const core::RgbF deep_col = scale_rgb(theme.broadleaf_dark, 0.66f);
    const core::RgbF mid_col  = mix_rgb(theme.broadleaf_dark, theme.broadleaf_light, 0.48f);
    const core::RgbF sun_col  = mix_rgb(theme.broadleaf_light, { 1.0f, 0.98f, 0.88f }, 0.14f);

    // 1. Shaded underside mass gives strong 3D spherical volume.
    struct Lobe { float ox, oy, rx, ry; };
    const Lobe lobes[6] = {
        { -20.0f,  10.0f, 22.0f, 18.0f },
        {  20.0f,  11.0f, 22.0f, 18.0f },
        {   0.0f,  14.0f, 26.0f, 19.0f },
        { -24.0f,  -7.0f, 23.0f, 20.0f },
        {  22.0f,  -6.0f, 22.0f, 19.0f },
        {  -2.0f, -20.0f, 27.0f, 22.0f }
    };
    const float crown_cy = 55.0f + (rand01(rng) - 0.5f) * 4.0f;

    for (int i = 0; i < 6; ++i) {
        const float lx = cx + lean + lobes[i].ox + (rand01(rng) - 0.5f) * 6.0f;
        const float ly = crown_cy + lobes[i].oy + (rand01(rng) - 0.5f) * 5.0f;
        paint_foliage_tuft(
            dst, tile_x, lx + 2.0f, ly + 4.0f,
            lobes[i].rx, lobes[i].ry,
            deep_col, theme.broadleaf_dark,
            0.94f, 0.17f, hash32(rng + static_cast<uint32_t>(i * 41))
        );
    }

    // 2. Layered mid-tone foliage clusters.
    for (int i = 0; i < 18; ++i) {
        const float ang = rand01(rng) * 6.2831853f;
        const float rad = std::sqrt(rand01(rng)) * 31.0f;
        const float lx = cx + lean + std::cos(ang) * rad * 1.12f;
        const float ly = crown_cy - 3.0f + std::sin(ang) * rad * 0.88f;
        const float r = 11.0f + rand01(rng) * 9.0f;

        const float lit = std::clamp(0.50f - (ly - crown_cy) / 55.0f - (lx - cx) / 90.0f, 0.0f, 1.0f);
        paint_foliage_tuft(
            dst, tile_x, lx, ly, r * 1.08f, r * 0.94f,
            theme.broadleaf_dark, mix_rgb(mid_col, theme.broadleaf_light, lit),
            0.88f, 0.22f, hash32(rng + static_cast<uint32_t>(i * 73 + 500))
        );
    }

    // 3. Sunlit dappled crown highlights along the upper-left crest.
    for (int i = 0; i < 11; ++i) {
        const float lx = cx + lean - 18.0f + rand01(rng) * 34.0f;
        const float ly = crown_cy - 28.0f + rand01(rng) * 26.0f;
        const float r = 7.5f + rand01(rng) * 7.5f;
        paint_foliage_tuft(
            dst, tile_x, lx, ly, r * 1.1f, r * 0.88f,
            mid_col, sun_col,
            0.84f, 0.24f, hash32(rng + static_cast<uint32_t>(i * 113 + 1200))
        );
    }
}

Texture2D upload_rgba_texture(const PixelCanvas& canvas, bool gen_mipmaps) {
    Image img{};
    img.data    = const_cast<uint8_t*>(canvas.rgba.data());
    img.width   = canvas.width;
    img.height  = canvas.height;
    img.mipmaps = 1;
    img.format  = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;

    Texture2D tex = LoadTextureFromImage(img);
    if (gen_mipmaps) {
        GenTextureMipmaps(&tex);
        SetTextureFilter(tex, TEXTURE_FILTER_TRILINEAR);
    } else {
        SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
    }
    SetTextureWrap(tex, TEXTURE_WRAP_CLAMP);
    return tex;
}

} // namespace

void TreeAtlas::build(const core::BiomeTheme& theme) {
    // 1. Synthesize 8-variant tree sprite atlas (1024 x 128).
    PixelCanvas atlas(kAtlasWidth, kAtlasHeight);

    // Tiles 0..1: Tall Pines
    paint_conifer(atlas, 0 * kTileSize, theme, false, false, 101U);
    paint_conifer(atlas, 1 * kTileSize, theme, false, false, 202U);
    // Tiles 2..3: Full Spruces
    paint_conifer(atlas, 2 * kTileSize, theme, true,  false, 303U);
    paint_conifer(atlas, 3 * kTileSize, theme, true,  false, 404U);
    // Tiles 4..5: Broadleaf Oaks / Maples
    paint_broadleaf(atlas, 4 * kTileSize, theme, 505U);
    paint_broadleaf(atlas, 5 * kTileSize, theme, 606U);
    // Tiles 6..7: Snow-Dusted Alpine Conifers
    paint_conifer(atlas, 6 * kTileSize, theme, true,  true,  707U);
    paint_conifer(atlas, 7 * kTileSize, theme, false, true,  808U);

    if (atlas_tex_.id > 0) UnloadTexture(atlas_tex_);
    // Note: WebGL 1 only supports mipmaps on power-of-two textures (1024x128 IS power-of-two!).
    atlas_tex_ = upload_rgba_texture(atlas, true);

    // 2. Synthesize 64x64 soft radial ground shadow disc once.
    if (shadow_tex_.id == 0) {
        constexpr int kShadowSize = 64;
        PixelCanvas sh(kShadowSize, kShadowSize);
        const float half = static_cast<float>(kShadowSize - 1) * 0.5f;
        for (int y = 0; y < kShadowSize; ++y) {
            for (int x = 0; x < kShadowSize; ++x) {
                const float nx = (static_cast<float>(x) - half) / half;
                const float ny = (static_cast<float>(y) - half) / half;
                const float r2 = nx * nx + ny * ny;
                if (r2 >= 1.0f) continue;
                const float falloff = std::exp(-r2 * 2.8f) * (1.0f - r2);
                sh.blend_pixel(x, y, { 0.04f, 0.06f, 0.10f }, falloff * 0.72f);
            }
        }
        shadow_tex_ = upload_rgba_texture(sh, false);
    }
}

void TreeAtlas::release() {
    if (atlas_tex_.id > 0) UnloadTexture(atlas_tex_);
    if (shadow_tex_.id > 0) UnloadTexture(shadow_tex_);
    atlas_tex_ = {};
    shadow_tex_ = {};
}

} // namespace dunjourno::render
