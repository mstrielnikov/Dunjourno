#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace dunjourno::core {

enum class BiomePreset : uint8_t {
    Alpine = 0,
    Temperate,
    Arid,
    Tundra,
    Autumn,
    Volcanic,
    Custom
};

inline constexpr int kBiomePresetCount = 6; ///< Built-in named presets (excludes Custom)

inline constexpr std::string_view biome_preset_name(BiomePreset preset) noexcept {
    switch (preset) {
        case BiomePreset::Alpine:    return "Alpine";
        case BiomePreset::Temperate: return "Temperate";
        case BiomePreset::Arid:      return "Arid Canyon";
        case BiomePreset::Tundra:    return "Nordic Tundra";
        case BiomePreset::Autumn:    return "Autumn Highlands";
        case BiomePreset::Volcanic:  return "Volcanic";
        case BiomePreset::Custom:    return "Custom";
    }
    return "Alpine";
}

/// Normalized linear/sRGB colour triplet in [0.0, 1.0].
struct RgbF {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;

    static constexpr RgbF from_u8(uint8_t r8, uint8_t g8, uint8_t b8) noexcept {
        return {
            static_cast<float>(r8) / 255.0f,
            static_cast<float>(g8) / 255.0f,
            static_cast<float>(b8) / 255.0f
        };
    }

    constexpr RgbF clamped() const noexcept {
        return {
            std::clamp(r, 0.0f, 1.0f),
            std::clamp(g, 0.0f, 1.0f),
            std::clamp(b, 0.0f, 1.0f)
        };
    }

    bool approx_equals(const RgbF& o, float eps = 1e-3f) const noexcept {
        return std::abs(r - o.r) < eps &&
               std::abs(g - o.g) < eps &&
               std::abs(b - o.b) < eps;
    }
};

/**
 * @brief Customizable terrain material, foliage, and atmosphere theme.
 *
 * Pure data model shared across core tree placement, CPU fallback colouring,
 * GPU splatting shaders, procedural tree atlas synthesis, and TypeScript hosts.
 */
struct BiomeTheme {
    static constexpr int kFloatCount = 46;

    BiomePreset preset = BiomePreset::Alpine;

    // 6 surface material base colours
    RgbF meadow       = RgbF::from_u8(88, 134, 68);
    RgbF forest_floor = RgbF::from_u8(54, 86, 46);
    RgbF dirt         = RgbF::from_u8(126, 102, 76);
    RgbF highland     = RgbF::from_u8(118, 126, 82);
    RgbF rock         = RgbF::from_u8(108, 112, 118);
    RgbF snow         = RgbF::from_u8(236, 241, 248);

    // Foliage & bark colours for the procedural 8-variant tree atlas
    RgbF conifer_dark    = RgbF::from_u8(24, 58, 38);
    RgbF conifer_light   = RgbF::from_u8(62, 108, 66);
    RgbF broadleaf_dark  = RgbF::from_u8(42, 86, 38);
    RgbF broadleaf_light = RgbF::from_u8(102, 148, 68);
    RgbF trunk_color     = RgbF::from_u8(84, 62, 46);

    // Subtle aerial perspective haze tint
    RgbF haze_color = RgbF::from_u8(168, 192, 218);

    // Elevation, slope & detail thresholds
    float snow_line       = 0.68f; ///< Relative elevation where snow begins (0.20 .. 1.10)
    float snow_slope_max  = 0.34f; ///< Max slope (1 - nz) that retains snow (0.05 .. 0.85)
    float cliff_slope     = 0.24f; ///< Slope where exposed rock dominates (0.05 .. 0.70)
    float highland_line   = 0.36f; ///< Relative elevation transitioning meadow -> highland (0.10 .. 0.90)
    float treeline        = 0.64f; ///< Relative elevation ceiling for trees (0.15 .. 1.00)
    float strata_strength = 0.45f; ///< Sedimentary/metamorphic cliff banding (0.0 .. 1.0)
    float micro_grain     = 0.24f; ///< Procedural surface noise contrast (0.0 .. 1.0)
    float haze_strength   = 0.14f; ///< Distance/elevation aerial haze factor (0.0 .. 0.5)
    float conifer_ratio   = 0.72f; ///< Fraction of conifers vs broadleaf trees (0.0 .. 1.0)
    float snow_cap_amount = 0.85f; ///< Snow dusting on high-altitude conifers (0.0 .. 1.0)

    BiomeTheme sanitized() const noexcept {
        BiomeTheme t = *this;
        t.meadow          = t.meadow.clamped();
        t.forest_floor    = t.forest_floor.clamped();
        t.dirt            = t.dirt.clamped();
        t.highland        = t.highland.clamped();
        t.rock            = t.rock.clamped();
        t.snow            = t.snow.clamped();
        t.conifer_dark    = t.conifer_dark.clamped();
        t.conifer_light   = t.conifer_light.clamped();
        t.broadleaf_dark  = t.broadleaf_dark.clamped();
        t.broadleaf_light = t.broadleaf_light.clamped();
        t.trunk_color     = t.trunk_color.clamped();
        t.haze_color      = t.haze_color.clamped();
        t.snow_line       = std::clamp(t.snow_line, 0.20f, 1.15f);
        t.snow_slope_max  = std::clamp(t.snow_slope_max, 0.05f, 0.85f);
        t.cliff_slope     = std::clamp(t.cliff_slope, 0.05f, 0.70f);
        t.highland_line   = std::clamp(t.highland_line, 0.10f, 0.90f);
        t.treeline        = std::clamp(t.treeline, 0.15f, 1.00f);
        t.strata_strength = std::clamp(t.strata_strength, 0.0f, 1.0f);
        t.micro_grain     = std::clamp(t.micro_grain, 0.0f, 1.0f);
        t.haze_strength   = std::clamp(t.haze_strength, 0.0f, 0.5f);
        t.conifer_ratio   = std::clamp(t.conifer_ratio, 0.0f, 1.0f);
        t.snow_cap_amount = std::clamp(t.snow_cap_amount, 0.0f, 1.0f);
        return t;
    }

    bool approx_equals(const BiomeTheme& o) const noexcept {
        return preset == o.preset &&
               meadow.approx_equals(o.meadow) &&
               forest_floor.approx_equals(o.forest_floor) &&
               dirt.approx_equals(o.dirt) &&
               highland.approx_equals(o.highland) &&
               rock.approx_equals(o.rock) &&
               snow.approx_equals(o.snow) &&
               conifer_dark.approx_equals(o.conifer_dark) &&
               conifer_light.approx_equals(o.conifer_light) &&
               broadleaf_dark.approx_equals(o.broadleaf_dark) &&
               broadleaf_light.approx_equals(o.broadleaf_light) &&
               trunk_color.approx_equals(o.trunk_color) &&
               haze_color.approx_equals(o.haze_color) &&
               std::abs(snow_line - o.snow_line) < 1e-3f &&
               std::abs(snow_slope_max - o.snow_slope_max) < 1e-3f &&
               std::abs(cliff_slope - o.cliff_slope) < 1e-3f &&
               std::abs(highland_line - o.highland_line) < 1e-3f &&
               std::abs(treeline - o.treeline) < 1e-3f &&
               std::abs(strata_strength - o.strata_strength) < 1e-3f &&
               std::abs(micro_grain - o.micro_grain) < 1e-3f &&
               std::abs(haze_strength - o.haze_strength) < 1e-3f &&
               std::abs(conifer_ratio - o.conifer_ratio) < 1e-3f &&
               std::abs(snow_cap_amount - o.snow_cap_amount) < 1e-3f;
    }

    /// True when foliage palette or tree species mix differs enough to rebuild the tree atlas/placement.
    bool foliage_differs(const BiomeTheme& o) const noexcept {
        return !conifer_dark.approx_equals(o.conifer_dark) ||
               !conifer_light.approx_equals(o.conifer_light) ||
               !broadleaf_dark.approx_equals(o.broadleaf_dark) ||
               !broadleaf_light.approx_equals(o.broadleaf_light) ||
               !trunk_color.approx_equals(o.trunk_color) ||
               !snow.approx_equals(o.snow) ||
               std::abs(snow_cap_amount - o.snow_cap_amount) >= 1e-3f;
    }

    bool tree_placement_differs(const BiomeTheme& o) const noexcept {
        return std::abs(treeline - o.treeline) >= 1e-3f ||
               std::abs(cliff_slope - o.cliff_slope) >= 1e-3f ||
               std::abs(conifer_ratio - o.conifer_ratio) >= 1e-3f ||
               std::abs(snow_line - o.snow_line) >= 1e-3f;
    }

    /// Packs all 46 theme floats into a deterministic flat array (for JS/Wasm interop).
    std::array<float, kFloatCount> to_floats() const noexcept {
        return {
            meadow.r, meadow.g, meadow.b,
            forest_floor.r, forest_floor.g, forest_floor.b,
            dirt.r, dirt.g, dirt.b,
            highland.r, highland.g, highland.b,
            rock.r, rock.g, rock.b,
            snow.r, snow.g, snow.b,
            conifer_dark.r, conifer_dark.g, conifer_dark.b,
            conifer_light.r, conifer_light.g, conifer_light.b,
            broadleaf_dark.r, broadleaf_dark.g, broadleaf_dark.b,
            broadleaf_light.r, broadleaf_light.g, broadleaf_light.b,
            trunk_color.r, trunk_color.g, trunk_color.b,
            haze_color.r, haze_color.g, haze_color.b,
            snow_line, snow_slope_max, cliff_slope, highland_line, treeline,
            strata_strength, micro_grain, haze_strength, conifer_ratio, snow_cap_amount
        };
    }

    /// Reconstructs a Custom BiomeTheme from a flat array of `kFloatCount` floats.
    static BiomeTheme from_floats(const float* data, int count) noexcept {
        BiomeTheme t = from_preset(BiomePreset::Alpine);
        if (!data || count < kFloatCount) return t;
        t.preset          = BiomePreset::Custom;
        t.meadow          = { data[0],  data[1],  data[2]  };
        t.forest_floor    = { data[3],  data[4],  data[5]  };
        t.dirt            = { data[6],  data[7],  data[8]  };
        t.highland        = { data[9],  data[10], data[11] };
        t.rock            = { data[12], data[13], data[14] };
        t.snow            = { data[15], data[16], data[17] };
        t.conifer_dark    = { data[18], data[19], data[20] };
        t.conifer_light   = { data[21], data[22], data[23] };
        t.broadleaf_dark  = { data[24], data[25], data[26] };
        t.broadleaf_light = { data[27], data[28], data[29] };
        t.trunk_color     = { data[30], data[31], data[32] };
        t.haze_color      = { data[33], data[34], data[35] };
        t.snow_line       = data[36];
        t.snow_slope_max  = data[37];
        t.cliff_slope     = data[38];
        t.highland_line   = data[39];
        t.treeline        = data[40];
        t.strata_strength = data[41];
        t.micro_grain     = data[42];
        t.haze_strength   = data[43];
        t.conifer_ratio   = data[44];
        t.snow_cap_amount = data[45];
        return t.sanitized();
    }

    static BiomeTheme from_preset(BiomePreset preset) noexcept {
        BiomeTheme t{};
        t.preset = preset;
        switch (preset) {
            case BiomePreset::Alpine:
            case BiomePreset::Custom:
                t.meadow          = RgbF::from_u8(86, 132, 66);
                t.forest_floor    = RgbF::from_u8(52, 82, 44);
                t.dirt            = RgbF::from_u8(124, 102, 78);
                t.highland        = RgbF::from_u8(116, 124, 82);
                t.rock            = RgbF::from_u8(108, 113, 120);
                t.snow            = RgbF::from_u8(236, 241, 248);
                t.conifer_dark    = RgbF::from_u8(22, 56, 38);
                t.conifer_light   = RgbF::from_u8(58, 104, 66);
                t.broadleaf_dark  = RgbF::from_u8(42, 84, 40);
                t.broadleaf_light = RgbF::from_u8(98, 144, 66);
                t.trunk_color     = RgbF::from_u8(82, 60, 44);
                t.haze_color      = RgbF::from_u8(170, 194, 222);
                t.snow_line       = 0.66f;
                t.snow_slope_max  = 0.34f;
                t.cliff_slope     = 0.23f;
                t.highland_line   = 0.36f;
                t.treeline        = 0.62f;
                t.strata_strength = 0.45f;
                t.micro_grain     = 0.24f;
                t.haze_strength   = 0.14f;
                t.conifer_ratio   = 0.74f;
                t.snow_cap_amount = 0.85f;
                break;

            case BiomePreset::Temperate:
                t.meadow          = RgbF::from_u8(102, 148, 72);
                t.forest_floor    = RgbF::from_u8(62, 92, 46);
                t.dirt            = RgbF::from_u8(134, 108, 78);
                t.highland        = RgbF::from_u8(126, 138, 78);
                t.rock            = RgbF::from_u8(118, 116, 110);
                t.snow            = RgbF::from_u8(238, 240, 244);
                t.conifer_dark    = RgbF::from_u8(28, 66, 40);
                t.conifer_light   = RgbF::from_u8(66, 114, 64);
                t.broadleaf_dark  = RgbF::from_u8(46, 94, 40);
                t.broadleaf_light = RgbF::from_u8(118, 162, 72);
                t.trunk_color     = RgbF::from_u8(88, 66, 46);
                t.haze_color      = RgbF::from_u8(184, 206, 224);
                t.snow_line       = 0.84f;
                t.snow_slope_max  = 0.26f;
                t.cliff_slope     = 0.26f;
                t.highland_line   = 0.44f;
                t.treeline        = 0.72f;
                t.strata_strength = 0.32f;
                t.micro_grain     = 0.22f;
                t.haze_strength   = 0.12f;
                t.conifer_ratio   = 0.32f;
                t.snow_cap_amount = 0.45f;
                break;

            case BiomePreset::Arid:
                t.meadow          = RgbF::from_u8(188, 152, 102);
                t.forest_floor    = RgbF::from_u8(146, 126, 84);
                t.dirt            = RgbF::from_u8(168, 114, 76);
                t.highland        = RgbF::from_u8(178, 126, 86);
                t.rock            = RgbF::from_u8(148, 86, 60);
                t.snow            = RgbF::from_u8(216, 190, 156); // Sun-bleached sandstone crests
                t.conifer_dark    = RgbF::from_u8(54, 72, 42);
                t.conifer_light   = RgbF::from_u8(94, 112, 66);
                t.broadleaf_dark  = RgbF::from_u8(78, 88, 46);
                t.broadleaf_light = RgbF::from_u8(124, 130, 72);
                t.trunk_color     = RgbF::from_u8(96, 74, 56);
                t.haze_color      = RgbF::from_u8(224, 194, 158);
                t.snow_line       = 0.96f;
                t.snow_slope_max  = 0.22f;
                t.cliff_slope     = 0.18f;
                t.highland_line   = 0.32f;
                t.treeline        = 0.48f;
                t.strata_strength = 0.82f;
                t.micro_grain     = 0.30f;
                t.haze_strength   = 0.18f;
                t.conifer_ratio   = 0.60f;
                t.snow_cap_amount = 0.0f;
                break;

            case BiomePreset::Tundra:
                t.meadow          = RgbF::from_u8(126, 132, 92);
                t.forest_floor    = RgbF::from_u8(84, 92, 68);
                t.dirt            = RgbF::from_u8(102, 94, 82);
                t.highland        = RgbF::from_u8(136, 134, 112);
                t.rock            = RgbF::from_u8(84, 92, 102);
                t.snow            = RgbF::from_u8(232, 240, 250);
                t.conifer_dark    = RgbF::from_u8(24, 48, 42);
                t.conifer_light   = RgbF::from_u8(56, 86, 74);
                t.broadleaf_dark  = RgbF::from_u8(84, 88, 52);
                t.broadleaf_light = RgbF::from_u8(136, 132, 74);
                t.trunk_color     = RgbF::from_u8(74, 64, 56);
                t.haze_color      = RgbF::from_u8(180, 198, 220);
                t.snow_line       = 0.46f;
                t.snow_slope_max  = 0.42f;
                t.cliff_slope     = 0.22f;
                t.highland_line   = 0.26f;
                t.treeline        = 0.48f;
                t.strata_strength = 0.40f;
                t.micro_grain     = 0.28f;
                t.haze_strength   = 0.18f;
                t.conifer_ratio   = 0.88f;
                t.snow_cap_amount = 1.0f;
                break;

            case BiomePreset::Autumn:
                t.meadow          = RgbF::from_u8(134, 138, 68);
                t.forest_floor    = RgbF::from_u8(106, 72, 44);
                t.dirt            = RgbF::from_u8(122, 94, 68);
                t.highland        = RgbF::from_u8(148, 118, 72);
                t.rock            = RgbF::from_u8(102, 104, 110);
                t.snow            = RgbF::from_u8(238, 240, 246);
                t.conifer_dark    = RgbF::from_u8(24, 58, 38);
                t.conifer_light   = RgbF::from_u8(56, 96, 58);
                t.broadleaf_dark  = RgbF::from_u8(152, 54, 28);
                t.broadleaf_light = RgbF::from_u8(224, 148, 42);
                t.trunk_color     = RgbF::from_u8(78, 56, 42);
                t.haze_color      = RgbF::from_u8(212, 192, 176);
                t.snow_line       = 0.74f;
                t.snow_slope_max  = 0.30f;
                t.cliff_slope     = 0.24f;
                t.highland_line   = 0.38f;
                t.treeline        = 0.66f;
                t.strata_strength = 0.42f;
                t.micro_grain     = 0.26f;
                t.haze_strength   = 0.15f;
                t.conifer_ratio   = 0.28f;
                t.snow_cap_amount = 0.60f;
                break;

            case BiomePreset::Volcanic:
                t.meadow          = RgbF::from_u8(76, 78, 72);
                t.forest_floor    = RgbF::from_u8(54, 60, 50);
                t.dirt            = RgbF::from_u8(94, 70, 56);
                t.highland        = RgbF::from_u8(84, 76, 72);
                t.rock            = RgbF::from_u8(52, 52, 58);
                t.snow            = RgbF::from_u8(156, 148, 138); // Pale pumice/ash crests
                t.conifer_dark    = RgbF::from_u8(28, 44, 34);
                t.conifer_light   = RgbF::from_u8(58, 78, 54);
                t.broadleaf_dark  = RgbF::from_u8(58, 54, 42);
                t.broadleaf_light = RgbF::from_u8(102, 86, 56);
                t.trunk_color     = RgbF::from_u8(52, 46, 44);
                t.haze_color      = RgbF::from_u8(146, 138, 136);
                t.snow_line       = 0.82f;
                t.snow_slope_max  = 0.36f;
                t.cliff_slope     = 0.18f;
                t.highland_line   = 0.34f;
                t.treeline        = 0.44f;
                t.strata_strength = 0.65f;
                t.micro_grain     = 0.34f;
                t.haze_strength   = 0.20f;
                t.conifer_ratio   = 0.85f;
                t.snow_cap_amount = 0.15f;
                break;
        }
        return t;
    }
};

} // namespace dunjourno::core
