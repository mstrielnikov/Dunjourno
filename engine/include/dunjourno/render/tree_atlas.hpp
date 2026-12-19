#pragma once

#include <raylib.h>

#include "dunjourno/core/biome_theme.hpp"

namespace dunjourno::render {

/**
 * @brief Procedural multi-variant 2.5D tree sprite atlas + soft ground shadow texture.
 *
 * Synthesizes 8 organic tree variants (2 pines, 2 spruces, 2 broadleaves,
 * 2 snow-dusted alpine conifers) into a single 1024x128 RGBA8 texture tinted
 * to the active BiomeTheme, requiring zero external image assets.
 */
class TreeAtlas {
public:
    static constexpr int kVariantCount = 8;
    static constexpr int kTileSize     = 128;
    static constexpr int kAtlasWidth   = kVariantCount * kTileSize;
    static constexpr int kAtlasHeight  = kTileSize;

    TreeAtlas() = default;
    TreeAtlas(const TreeAtlas&) = delete;
    TreeAtlas& operator=(const TreeAtlas&) = delete;

    /// Generates (or regenerates) the 8-variant tree atlas and shadow disc for `theme`.
    void build(const core::BiomeTheme& theme);

    /// Releases GPU textures. Call before CloseWindow().
    void release();

    const Texture2D& atlas_texture()  const noexcept { return atlas_tex_; }
    const Texture2D& shadow_texture() const noexcept { return shadow_tex_; }
    bool ready() const noexcept { return atlas_tex_.id > 0 && shadow_tex_.id > 0; }

private:
    Texture2D atlas_tex_{};
    Texture2D shadow_tex_{};
};

} // namespace dunjourno::render
