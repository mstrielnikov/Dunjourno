# Dunjourno

**Dunjourno** is a procedural terrain generator and isometric 3D renderer targeting both native desktop (C++23 + Raylib) and embeddable WebAssembly widgets (Emscripten/WebGL + TypeScript). It uses a strictly layered architecture where pure C++23 terrain generation (`core`) and isometric tessellation/projection math (`geometry`) stay completely free of Raylib/GPU dependencies and are verified by headless unit tests.

## Workspace & Layered Architecture

```text
Dunjourno/
├── Makefile                    # Global orchestrator (gui, wasm, run, test, serve, setup-wasm)
├── engine/                     # Layered C++23 engine
│   ├── include/dunjourno/
│   │   ├── core/               # Grid, GridView, Pipeline, TerrainState, ViewSettings, generators/*
│   │   ├── geometry/           # Vec2/Vec3/Rgba8, IsoProjection, ViewFit, TerrainMesh
│   │   ├── render/             # TerrainRenderer (off-screen RenderTexture2D: fitted & interactive modes)
│   │   ├── ui/                 # ControlPanel (Raygui overlay) & Hud
│   │   ├── app/                # Platform-agnostic App (dirty tracking, camera & external bridge)
│   │   └── platform/           # GPU & VRAM diagnostics
│   ├── src/                    # Multi-TU static library (libdunjourno.a per platform)
│   ├── targets/
│   │   ├── native/             # Desktop loop driver (build/bin/Dunjourno-gui)
│   │   └── wasm/               # Modular ES6 Emscripten exports (createDunjourno)
│   └── tests/                  # Headless C++23 unit tests (links core + geometry only)
└── web/                        # TypeScript widget SDK, standalone demo & Bun dev server
    ├── widget/                 # DunjournoWidget wrapper (ResizeObserver, HiDPI, Shadow-DOM safe)
    ├── demo/                   # Interactive HTML/TS showcase
    └── tools/                  # Bun static server
```

### Layer Responsibilities

1. **`core` (Pure C++23, no Raylib)**:
   - `Grid` & `GridView`: Cache-friendly flat `std::vector<Cell>` storage with C++23 `std::expected` factory and range views.
   - `TerrainState` vs `ViewSettings`: Separates terrain generation inputs (`grid_size`, `terrain_coverage`, `peak_height`, `erosion_drops_k`, `forest_density`, `seed`) from presentation parameters (`time_of_day`, `mesh_resolution`) so sun/tessellation updates never re-run hydraulic erosion.
   - Variadic compile-time `Pipeline<Layers...>` constrained by the `GeneratorLayer` concept.
2. **`geometry` (Pure C++23, no Raylib)**:
   - `IsoProjection`: 2:1 isometric projection + `unproject()` inverse for cell picking.
   - `ViewFit` (`fit_bounds`): Uniform world-to-viewport auto-fitting math that centers and scales any grid size (`32`–`256`) to any container size, serving both frozen widget mode and the baseline framing for interactive pan/zoom.
   - `build_terrain_mesh`: Sub-grid bilinear tessellation, `std::bit_cast` erosion roughness micro-jitter, 3D surface-normal Lambertian sun shading, and CCW screen-space winding normalization.
3. **`render` & `ui` (Raylib / Raygui)**:
   - `TerrainRenderer`: Bakes triangles into an off-screen `RenderTexture2D` (1:1 pixel-snapped in auto-fit widget mode, or world-space cached for 60 FPS `Camera2D` pan/zoom) and blits in a single draw call.
   - `ControlPanel` & `Hud`: Screen-space overlays isolating float slider proxies from the data model.

---

## Generation Pipeline

The terrain is generated through a multi-stage pipeline executed in order:

```
HybridTerrain → ForestMask → ForestPlacement → TerrainTexture
```

### 1. Hybrid Terrain Generation

A coverage-controlled terrain layer combining a **noise-based allocation mask** with **Newtonian hydraulic erosion** (following [SimpleErosion](https://github.com/weigert/SimpleErosion)). Mountain regions emerge in organic shapes determined by the coverage percentage, while remaining terrain stays flat and walkable.

#### Phase 1 — Noise-Based Coverage Mask

A low-frequency 4-octave `fbm_2d` field ($s _ {\text{mask}} = 0.015$) allocates the top `coverage%` of cells to the mountain pool:

$$m(x, y) = \text{fbm} _ 2(x \cdot s _ {\text{mask}}, y \cdot s _ {\text{mask}}), \quad \tau = \text{sorted}[N _ {\text{total}} - N _ {\text{target}}]$$

#### Phase 2 — Heightmap Within Coverage Mask

A 6-octave fBm heightmap is generated inside the mask with smooth edge blending ($\Delta _ {\text{blend}} = 0.05$):

$$h(x, y) = H _ {\text{peak}} \cdot \text{clamp}\left(\text{fbm} _ 2(x \cdot s, y \cdot s) \cdot 1.3 - 0.15,\enspace 0,\enspace 1\right) \cdot \text{clamp}\left(\frac{m(x, y) - \tau}{\Delta _ {\text{blend}}},\enspace 0,\enspace 1\right)$$

#### Phase 3 — Newtonian Droplet Erosion

Water droplets spawn inside mask cells and follow surface-normal acceleration, friction damping, unified equilibrium erosion/deposition, and evaporation:

$$\vec{s} \mathrel{+}= \frac{\Delta t \cdot \hat{n} _ {xz}}{V \cdot \rho}, \quad C _ {\max} = V \cdot |\vec{s}| \cdot \max(h _ {\text{old}} - h _ {\text{new}},\enspace 0)$$

$$S \mathrel{+}= \Delta t \cdot D \cdot (C _ {\max} - S), \quad h(p) \mathrel{-}= \Delta t \cdot V \cdot D \cdot (C _ {\max} - S)$$

### 2. Forest Mask & Placement

`ForestMaskGenerator` computes an elevation fertility mask, and `ForestPlacementGenerator` plants trees deterministically from `TerrainState::seed` where `random() < mask × density`.

### 3. Terrain Texturing

`TerrainTextureGenerator` uses relative height thresholds and central-difference slope steepness to assign snow, grey cliff rock, highland rock/grass, forest canopy, grass, and dirt colours.

---

## Building & Running

Requires Clang 18+ (`libc++` for C++23 `<expected>` and `<format>`) for native builds, Emscripten for WebAssembly, and Bun for bundling/serving the TypeScript widget.

**Headless Unit Tests (no GPU or window required):**

```bash
make test
```

**Native Desktop GUI:**

```bash
make gui
make run # Runs ./build/bin/Dunjourno-gui
```

**WebAssembly Widget & Demo:**

```bash
make setup-wasm # Bootstraps .toolchain/{python,emsdk,raylib-src}
make wasm       # Builds build/wasm/{dunjourno.js, dunjourno.wasm, dunjourno-widget.js, demo.js, index.html}
make serve      # Serves build/wasm/ at http://localhost:8080
```

## Embedding `DunjournoWidget` in TypeScript / HTML

```ts
import { DunjournoWidget } from "./dunjourno-widget.js";

const widget = await DunjournoWidget.mount(document.getElementById("terrain")!, {
  width: 820,
  height: 520,
  interactiveCamera: true, // drag pan + wheel zoom around auto-fit ViewFit
  zoom: 1.0,
  initialState: { gridSize: 128, terrainCoverage: 0.30, seed: 42 },
});

widget.setState({ timeOfDay: 16.25, meshResolution: 6 });
widget.zoomIn();          // 1.25× (or widget.zoomOut(), widget.setZoom(2.0), widget.resetCamera())
widget.regenerate();      // Generates a new terrain seed
```

## Example Output

![Scene rendering](./demo/image1.png)

![Scene rendering](./demo/image2.png)

![Scene rendering](./demo/image3.png)

![Scene rendering](./demo/image4.png)
