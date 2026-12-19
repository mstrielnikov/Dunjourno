#pragma once

namespace dunjourno::render::shaders {

#if defined(PLATFORM_WEB)
#define DJ_VS_HEADER \
    "#version 100\n" \
    "precision highp float;\n" \
    "attribute vec3 vertexPosition;\n" \
    "attribute vec2 vertexTexCoord;\n" \
    "attribute vec3 vertexNormal;\n" \
    "attribute vec4 vertexColor;\n" \
    "uniform mat4 mvp;\n"
#define DJ_VOUT "varying "

#define DJ_FS_HEADER \
    "#version 100\n" \
    "precision highp float;\n" \
    "#define TEX2D texture2D\n" \
    "#define FRAG_OUT gl_FragColor\n"
#define DJ_FIN "varying "
#define DJ_FS_OUT ""
#else
#define DJ_VS_HEADER \
    "#version 330\n" \
    "in vec3 vertexPosition;\n" \
    "in vec2 vertexTexCoord;\n" \
    "in vec3 vertexNormal;\n" \
    "in vec4 vertexColor;\n" \
    "uniform mat4 mvp;\n"
#define DJ_VOUT "out "

#define DJ_FS_HEADER \
    "#version 330\n" \
    "#define TEX2D texture\n" \
    "#define FRAG_OUT finalColor\n"
#define DJ_FIN "in "
#define DJ_FS_OUT "out vec4 finalColor;\n"
#endif

// -----------------------------------------------------------------------------
// 1. Terrain Procedural Splatting + Optional Texture Pack + Horizon Shadow Shader
// -----------------------------------------------------------------------------

inline constexpr const char* kTerrainVS =
    DJ_VS_HEADER
    DJ_VOUT "vec2 fragTexCoord;\n"
    "void main() {\n"
    "    fragTexCoord = vertexTexCoord;\n"
    "    gl_Position = mvp * vec4(vertexPosition, 1.0);\n"
    "}\n";

inline constexpr const char* kTerrainFS =
    DJ_FS_HEADER
    DJ_FIN "vec2 fragTexCoord;\n"
    DJ_FS_OUT
    "uniform sampler2D texture0;\n" // normal_ao_tex: rgb = normal, a = valley AO
    "uniform sampler2D texture1;\n" // height_attr_tex: r = h_norm, g = forest_mask, b = roughness, a = mtn_mask
    "uniform sampler2D texture2;\n" // optional 3x2 tileable material pack atlas
    "\n"
    "uniform vec2  u_gridSize;\n"
    "uniform float u_maxHeight;\n"
    "\n"
    "// Biome material palette\n"
    "uniform vec3 u_colMeadow;\n"
    "uniform vec3 u_colForestFloor;\n"
    "uniform vec3 u_colDirt;\n"
    "uniform vec3 u_colHighland;\n"
    "uniform vec3 u_colRock;\n"
    "uniform vec3 u_colSnow;\n"
    "uniform vec3 u_colHaze;\n"
    "\n"
    "// Material thresholds & detail\n"
    "uniform float u_snowLine;\n"
    "uniform float u_snowSlopeMax;\n"
    "uniform float u_cliffSlope;\n"
    "uniform float u_highlandLine;\n"
    "uniform float u_strataStrength;\n"
    "uniform float u_microGrain;\n"
    "uniform float u_hazeStrength;\n"
    "\n"
    "// Optional T3 texture pack hook\n"
    "uniform float u_useTexturePack;\n"
    "uniform float u_texPackBlend;\n"
    "uniform float u_texPackScale;\n"
    "\n"
    "// Live sun & sky atmosphere\n"
    "uniform vec3  u_sunDir;\n"
    "uniform vec3  u_sunColor;\n"
    "uniform vec3  u_skyColor;\n"
    "uniform float u_sunIntensity;\n"
    "uniform float u_ambientStrength;\n"
    "\n"
    "float hash21(vec2 p) {\n"
    "    p = fract(p * vec2(123.34, 456.21));\n"
    "    p += dot(p, p + 45.32);\n"
    "    return fract(p.x * p.y);\n"
    "}\n"
    "\n"
    "float valueNoise(vec2 p) {\n"
    "    vec2 i = floor(p);\n"
    "    vec2 f = fract(p);\n"
    "    vec2 u = f * f * (3.0 - 2.0 * f);\n"
    "    float a = hash21(i);\n"
    "    float b = hash21(i + vec2(1.0, 0.0));\n"
    "    float c = hash21(i + vec2(0.0, 1.0));\n"
    "    float d = hash21(i + vec2(1.0, 1.0));\n"
    "    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);\n"
    "}\n"
    "\n"
    "float fbm3(vec2 p) {\n"
    "    float v = 0.0;\n"
    "    float a = 0.5;\n"
    "    for (int i = 0; i < 3; ++i) {\n"
    "        v += a * valueNoise(p);\n"
    "        p = p * 2.03 + vec2(17.1, 31.7);\n"
    "        a *= 0.5;\n"
    "    }\n"
    "    return v;\n"
    "}\n"
    "\n"
    "// Samples one tile (col 0..2, row 0..1) from the 3x2 tileable material pack.\n"
    "vec3 samplePackTile(vec2 tileUv, float col, float row) {\n"
    "    vec2 wrapped = fract(tileUv) * 0.96 + 0.02;\n"
    "    vec2 uv = (vec2(col, row) + wrapped) / vec2(3.0, 2.0);\n"
    "    return TEX2D(texture2, uv).rgb;\n"
    "}\n"
    "\n"
    "// Heightmap horizon raymarch for soft mountain cast shadows.\n"
    "float computeCastShadow(vec2 uv0, float h0) {\n"
    "    float invZScale = 1.0 / max(u_maxHeight * 2.5, 0.05);\n"
    "    vec2 stepUv = u_sunDir.xy / max(u_gridSize, vec2(2.0));\n"
    "    float stepH = u_sunDir.z * invZScale;\n"
    "    float occ = 0.0;\n"
    "    for (int i = 1; i <= 12; ++i) {\n"
    "        float fi = float(i);\n"
    "        float dist = fi * (0.9 + 0.14 * fi);\n"
    "        vec2 suv = uv0 + stepUv * dist;\n"
    "        if (suv.x < 0.0 || suv.x > 1.0 || suv.y < 0.0 || suv.y > 1.0) {\n"
    "            break;\n"
    "        }\n"
    "        float rayH = h0 + stepH * dist + 0.008;\n"
    "        float sampleH = TEX2D(texture1, suv).r;\n"
    "        float penumbra = smoothstep(0.0, 0.045 + 0.004 * dist, sampleH - rayH);\n"
    "        occ = max(occ, penumbra);\n"
    "    }\n"
    "    return mix(1.0, 0.28, occ);\n"
    "}\n"
    "\n"
    "void main() {\n"
    "    vec4 nAo  = TEX2D(texture0, fragTexCoord);\n"
    "    vec4 attr = TEX2D(texture1, fragTexCoord);\n"
    "\n"
    "    vec3 N = normalize(vec3(nAo.xy * 2.0 - 1.0, max(nAo.z, 0.05)));\n"
    "    float ao = nAo.a;\n"
    "\n"
    "    float hNorm      = attr.r;\n"
    "    float forestMask = attr.g;\n"
    "    float roughness  = attr.b;\n"
    "    float mtnMask    = attr.a;\n"
    "    float slope      = 1.0 - N.z;\n"
    "\n"
    "    vec2 gridPos = fragTexCoord * u_gridSize;\n"
    "    float macroN = fbm3(gridPos * 0.18);\n"
    "    float midN   = fbm3(gridPos * 0.65 + vec2(macroN * 1.4, -macroN * 1.1));\n"
    "    float fineN  = valueNoise(gridPos * 2.6 + vec2(midN * 0.8));\n"
    "    float microN = valueNoise(gridPos * 6.8);\n"
    "\n"
    "    // 1. Compute continuous smooth splat weights for all 6 biome materials.\n"
    "    float warp = (macroN - 0.5) * 0.16 + (midN - 0.5) * 0.06;\n"
    "\n"
    "    float wForestFloor = smoothstep(0.14, 0.72, forestMask + (midN - 0.5) * 0.18);\n"
    "    float wHighland    = smoothstep(u_highlandLine - 0.14, u_highlandLine + 0.18, hNorm + warp * 0.9);\n"
    "    float wDirt        = smoothstep(0.10, 0.44, roughness * 0.85 + slope * 0.55 + (midN - 0.5) * 0.14)\n"
    "                         * (0.65 + 0.35 * (1.0 - wForestFloor));\n"
    "    float wRock        = smoothstep(u_cliffSlope - 0.09, u_cliffSlope + 0.13,\n"
    "                                    slope + mtnMask * 0.05 + (midN - 0.5) * 0.06);\n"
    "\n"
    "    // Shaded north/away-from-sun slopes retain snow slightly lower than sunlit faces.\n"
    "    float aspectBias = clamp(-dot(N.xy, u_sunDir.xy) * 0.06, -0.04, 0.05);\n"
    "    float snowAlt    = smoothstep(u_snowLine - 0.10, u_snowLine + 0.12, hNorm + warp * 0.85 + aspectBias);\n"
    "    float snowSlope  = 1.0 - smoothstep(u_snowSlopeMax - 0.11, u_snowSlopeMax + 0.12, slope + (midN - 0.5) * 0.05);\n"
    "    float wSnow      = clamp(snowAlt * snowSlope, 0.0, 1.0);\n"
    "\n"
    "    // Hierarchical normalized weights so all 6 layers sum cleanly to 1.0.\n"
    "    float rem = 1.0;\n"
    "    float fSnow = wSnow;\n"
    "    rem -= fSnow;\n"
    "    float fRock = rem * wRock;\n"
    "    rem -= fRock;\n"
    "    float fDirt = rem * clamp(wDirt * 0.72, 0.0, 0.85);\n"
    "    rem -= fDirt;\n"
    "    float fHigh = rem * wHighland;\n"
    "    rem -= fHigh;\n"
    "    float fForest = rem * wForestFloor;\n"
    "    float fMeadow = max(0.0, rem - fForest);\n"
    "\n"
    "    // 2. Procedural micro-detail variation per material (rock strata, meadow mottling, snow sparkle).\n"
    "    float grain = ((fineN - 0.5) * 0.65 + (microN - 0.5) * 0.35) * u_microGrain;\n"
    "    float strataWave = sin(hNorm * 46.0 + macroN * 5.2 + gridPos.x * 0.09 + gridPos.y * 0.05);\n"
    "    float strata = (strataWave * 0.5 + (midN - 0.5) * 0.6) * u_strataStrength * 0.24;\n"
    "\n"
    "    vec3 cMeadow   = u_colMeadow * (0.90 + 0.22 * macroN + grain * 0.85);\n"
    "    vec3 cForest   = u_colForestFloor * (0.86 + 0.24 * midN + grain * 0.90);\n"
    "    vec3 cDirt     = u_colDirt * (0.88 + 0.24 * fineN + grain * 1.15);\n"
    "    vec3 cHighland = u_colHighland * (0.90 + 0.20 * macroN + grain * 0.90);\n"
    "    vec3 cRock     = u_colRock * (0.88 + 0.20 * midN + strata + grain * 1.25);\n"
    "    vec3 cSnow     = u_colSnow * (0.96 + 0.06 * fineN + grain * 0.20);\n"
    "\n"
    "    vec3 albedo = cMeadow * fMeadow + cForest * fForest + cDirt * fDirt +\n"
    "                  cHighland * fHigh + cRock * fRock + cSnow * fSnow;\n"
    "\n"
    "    // 3. Optional T3 tileable texture pack blend.\n"
    "    if (u_useTexturePack > 0.5) {\n"
    "        vec2 tuv = gridPos * u_texPackScale;\n"
    "        vec3 pAlbedo =\n"
    "            samplePackTile(tuv, 0.0, 0.0) * fMeadow +\n"
    "            samplePackTile(tuv, 1.0, 0.0) * fForest +\n"
    "            samplePackTile(tuv, 2.0, 0.0) * fDirt +\n"
    "            samplePackTile(tuv, 0.0, 1.0) * fHigh +\n"
    "            samplePackTile(tuv, 1.0, 1.0) * fRock +\n"
    "            samplePackTile(tuv, 2.0, 1.0) * fSnow;\n"
    "        // Preserve procedural rock strata/grain modulation subtly over sampled textures.\n"
    "        vec3 modulated = pAlbedo * (1.0 + strata * fRock * 0.65);\n"
    "        albedo = mix(albedo, modulated, clamp(u_texPackBlend, 0.0, 1.0));\n"
    "    }\n"
    "\n"
    "    // 4. Micro-normal perturbation for crisp relief even at 6x zoom.\n"
    "    vec3 microNrm = normalize(N + vec3((fineN - 0.5), (microN - 0.5), 0.0) * (0.14 * u_microGrain + 0.10 * fRock));\n"
    "    float NdotL = max(dot(microNrm, u_sunDir), 0.0);\n"
    "    float shadow = computeCastShadow(fragTexCoord, hNorm);\n"
    "\n"
    "    // Subtle snow specular sheen & warm sun / cool sky hemisphere fill.\n"
    "    vec3 viewDir = normalize(vec3(0.0, 0.55, 0.84));\n"
    "    vec3 halfVec = normalize(u_sunDir + viewDir);\n"
    "    float snowSpec = pow(max(dot(microNrm, halfVec), 0.0), 22.0) * fSnow * 0.24 * shadow;\n"
    "\n"
    "    vec3 directLit  = u_sunColor * (u_sunIntensity * NdotL * shadow);\n"
    "    vec3 ambientLit = u_skyColor * (u_ambientStrength * mix(0.62, 1.12, microNrm.z) * ao);\n"
    "    vec3 lit = albedo * (directLit + ambientLit) + u_sunColor * snowSpec;\n"
    "\n"
    "    // 5. Gentle atmospheric perspective toward the distant upper edge.\n"
    "    float distFade = (1.0 - fragTexCoord.y) * (1.0 - 0.35 * hNorm);\n"
    "    float hazeAmt = clamp(distFade * u_hazeStrength, 0.0, 0.45);\n"
    "    lit = mix(lit, u_colHaze * (0.65 + 0.35 * u_sunColor), hazeAmt);\n"
    "\n"
    "    // Soft highlight rolloff (Reinhard-inspired knee above 0.85) prevents blown-out snow.\n"
    "    lit = lit / (1.0 + max(lit - vec3(0.85), vec3(0.0)) * 0.65);\n"
    "    FRAG_OUT = vec4(clamp(lit, 0.0, 1.0), 1.0);\n"
    "}\n";

// -----------------------------------------------------------------------------
// 2. Dynamic Sun-Sheared Tree Ground Shadow Shader
// -----------------------------------------------------------------------------

inline constexpr const char* kTreeShadowVS =
    DJ_VS_HEADER
    DJ_VOUT "vec2 fragTexCoord;\n"
    "uniform vec3 u_sunDir;\n"
    "void main() {\n"
    "    fragTexCoord = vertexTexCoord;\n"
    "    // vertexNormal = (local_perp_px, local_along_01, tree_height_px)\n"
    "    float elev = max(u_sunDir.z, 0.22);\n"
    "    float shadowLen = clamp(0.68 / elev, 0.50, 2.15) * vertexNormal.z * 0.56;\n"
    "    vec2 horiz = vec2(-u_sunDir.x, -u_sunDir.y * 0.55);\n"
    "    float hLen = length(horiz);\n"
    "    vec2 castDir = (hLen > 0.01) ? (horiz / hLen) : vec2(0.0, 1.0);\n"
    "    vec2 perpDir = vec2(-castDir.y, castDir.x);\n"
    "    vec2 offset = perpDir * vertexNormal.x + castDir * (vertexNormal.y * shadowLen - vertexNormal.z * 0.10);\n"
    "    vec3 pos = vec3(vertexPosition.xy + offset, vertexPosition.z);\n"
    "    gl_Position = mvp * vec4(pos, 1.0);\n"
    "}\n";

inline constexpr const char* kTreeShadowFS =
    DJ_FS_HEADER
    DJ_FIN "vec2 fragTexCoord;\n"
    DJ_FS_OUT
    "uniform sampler2D texture0;\n"
    "uniform vec3 u_sunDir;\n"
    "void main() {\n"
    "    vec4 tex = TEX2D(texture0, fragTexCoord);\n"
    "    float strength = mix(0.32, 0.58, clamp(u_sunDir.z, 0.0, 1.0));\n"
    "    float a = tex.a * strength;\n"
    "    if (a < 0.01) discard;\n"
    "    FRAG_OUT = vec4(tex.rgb, a);\n"
    "}\n";

// -----------------------------------------------------------------------------
// 3. Batched Lit Tree Canopy Shader (Atlas + Live Sun + Mountain Cast Shadow)
// -----------------------------------------------------------------------------

inline constexpr const char* kTreeVS =
    DJ_VS_HEADER
    DJ_VOUT "vec2 fragTexCoord;\n"
    DJ_VOUT "vec4 fragColor;\n"
    DJ_VOUT "vec2 v_localUv;\n"
    "void main() {\n"
    "    fragTexCoord = vertexTexCoord;\n"
    "    fragColor    = vertexColor;\n"
    "    v_localUv    = vertexNormal.xy;\n" // [0..1] within the single tree sprite
    "    gl_Position  = mvp * vec4(vertexPosition, 1.0);\n"
    "}\n";

inline constexpr const char* kTreeFS =
    DJ_FS_HEADER
    DJ_FIN "vec2 fragTexCoord;\n"
    DJ_FIN "vec4 fragColor;\n"
    DJ_FIN "vec2 v_localUv;\n"
    DJ_FS_OUT
    "uniform sampler2D texture0;\n" // 8-variant tree sprite atlas
    "uniform sampler2D texture1;\n" // terrain height_attr_tex for mountain cast shadows
    "uniform vec2  u_gridSize;\n"
    "uniform float u_maxHeight;\n"
    "uniform vec3  u_sunDir;\n"
    "uniform vec3  u_sunColor;\n"
    "uniform vec3  u_skyColor;\n"
    "uniform vec3  u_colHaze;\n"
    "uniform float u_sunIntensity;\n"
    "uniform float u_ambientStrength;\n"
    "uniform float u_hazeStrength;\n"
    "\n"
    "float sampleTerrainShadow(vec2 uv0) {\n"
    "    float h0 = TEX2D(texture1, uv0).r;\n"
    "    float invZScale = 1.0 / max(u_maxHeight * 2.5, 0.05);\n"
    "    vec2 stepUv = u_sunDir.xy / max(u_gridSize, vec2(2.0));\n"
    "    float stepH = u_sunDir.z * invZScale;\n"
    "    float occ = 0.0;\n"
    "    for (int i = 1; i <= 8; ++i) {\n"
    "        float fi = float(i);\n"
    "        float dist = fi * (1.2 + 0.22 * fi);\n"
    "        vec2 suv = uv0 + stepUv * dist;\n"
    "        if (suv.x < 0.0 || suv.x > 1.0 || suv.y < 0.0 || suv.y > 1.0) break;\n"
    "        float rayH = h0 + stepH * dist + 0.015;\n"
    "        float sampleH = TEX2D(texture1, suv).r;\n"
    "        occ = max(occ, smoothstep(0.0, 0.055 + 0.005 * dist, sampleH - rayH));\n"
    "    }\n"
    "    return mix(1.0, 0.38, occ);\n"
    "}\n"
    "\n"
    "void main() {\n"
    "    vec4 tex = TEX2D(texture0, fragTexCoord);\n"
    "    if (tex.a < 0.04) discard;\n"
    "\n"
    "    // fragColor encodes: r = grid_u, g = grid_v, b = tint_shift [0..1], a = snow_dust\n"
    "    vec2 gridUv = fragColor.rg;\n"
    "    float tintShift = (fragColor.b - 0.5) * 0.24;\n"
    "    vec3 baseCol = tex.rgb * vec3(1.0 + tintShift * 0.75, 1.0 + tintShift * 0.45, 1.0 - tintShift * 0.45);\n"
    "\n"
    "    // Dynamic directional crown shading across the sprite relative to live sun azimuth.\n"
    "    float sideLit = (v_localUv.x - 0.5) * u_sunDir.x * 0.55;\n"
    "    float topLit  = (1.0 - v_localUv.y) * 0.32;\n"
    "    float crownNdotL = clamp(0.54 + sideLit + topLit * (0.6 + 0.4 * u_sunDir.z), 0.18, 1.15);\n"
    "\n"
    "    float mtnShadow = sampleTerrainShadow(gridUv);\n"
    "    vec3 direct  = u_sunColor * (u_sunIntensity * crownNdotL * mtnShadow * 0.82);\n"
    "    vec3 ambient = u_skyColor * (u_ambientStrength * mix(0.68, 1.08, 1.0 - v_localUv.y));\n"
    "    vec3 lit = baseCol * (direct + ambient);\n"
    "\n"
    "    // Matching aerial perspective haze.\n"
    "    float hazeAmt = clamp((1.0 - gridUv.y) * u_hazeStrength * 0.90, 0.0, 0.42);\n"
    "    lit = mix(lit, u_colHaze * (0.65 + 0.35 * u_sunColor), hazeAmt);\n"
    "\n"
    "    FRAG_OUT = vec4(clamp(lit, 0.0, 1.0), tex.a);\n"
    "}\n";

#undef DJ_VS_HEADER
#undef DJ_VOUT
#undef DJ_FS_HEADER
#undef DJ_FIN
#undef DJ_FS_OUT

} // namespace dunjourno::render::shaders
