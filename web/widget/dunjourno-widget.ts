// Minimal zero-dependency WebAssembly canvas controller for Dunjourno.
// Designed for thin reactive hosts (vanilla TS, SolidJS signals, Alpine.js)
// while Wasm performs all procedural generation, GPU splatting, and tree rendering.
//
//   const widget = await DunjournoWidget.mount(el, { biome: "alpine" });
//   widget.setState({ timeOfDay: 16.5, forestDensity: 0.65 });
//   widget.setBiome("autumn");
//   widget.setTheme({ base: "alpine", snowLine: 0.52, rock: "#5a606c" });

export interface TerrainSceneState {
  gridSize: number;        // cells per side (32 .. 256)
  terrainCoverage: number; // mountain coverage fraction (0.05 .. 1.00)
  peakHeight: number;      // max peak elevation (1.0 .. 8.0)
  erosionDropsK: number;   // hydraulic erosion droplets in thousands (10 .. 200)
  forestDensity: number;   // tree placement density (0.0 .. 1.0)
  seed: number;            // deterministic 32-bit unsigned seed
  timeOfDay: number;       // sun angle in hours (6.0 .. 18.0)
  meshResolution: number;  // tessellation subdivisions per cell (1 .. 64)
}

export type BiomePreset = "alpine" | "temperate" | "arid" | "tundra" | "autumn" | "volcanic";

export const BIOME_PRESETS: readonly BiomePreset[] = [
  "alpine",
  "temperate",
  "arid",
  "tundra",
  "autumn",
  "volcanic",
] as const;

export interface BiomeTheme {
  // 6 terrain surface colours (#rrggbb)
  meadow: string;
  forestFloor: string;
  dirt: string;
  highland: string;
  rock: string;
  snow: string;
  // 5 foliage & bark colours (#rrggbb)
  coniferDark: string;
  coniferLight: string;
  broadleafDark: string;
  broadleafLight: string;
  trunkColor: string;
  // Atmospheric haze colour (#rrggbb)
  hazeColor: string;
  // Elevation, slope & surface detail parameters
  snowLine: number;
  snowSlopeMax: number;
  cliffSlope: number;
  highlandLine: number;
  treeline: number;
  strataStrength: number;
  microGrain: number;
  hazeStrength: number;
  coniferRatio: number;
  snowCapAmount: number;
}

export const BIOME_THEMES: Readonly<Record<BiomePreset, Readonly<BiomeTheme>>> = {
  alpine: {
    meadow: "#568442",
    forestFloor: "#34522c",
    dirt: "#7c664e",
    highland: "#747c52",
    rock: "#6c7178",
    snow: "#ecf1f8",
    coniferDark: "#163826",
    coniferLight: "#3a6842",
    broadleafDark: "#2a5428",
    broadleafLight: "#629042",
    trunkColor: "#523c2c",
    hazeColor: "#aac2de",
    snowLine: 0.66,
    snowSlopeMax: 0.34,
    cliffSlope: 0.23,
    highlandLine: 0.36,
    treeline: 0.62,
    strataStrength: 0.45,
    microGrain: 0.24,
    hazeStrength: 0.14,
    coniferRatio: 0.74,
    snowCapAmount: 0.85,
  },
  temperate: {
    meadow: "#669448",
    forestFloor: "#3e5c2e",
    dirt: "#866c4e",
    highland: "#7e8a4e",
    rock: "#76746e",
    snow: "#eef0f4",
    coniferDark: "#1c4228",
    coniferLight: "#427240",
    broadleafDark: "#2e5e28",
    broadleafLight: "#76a248",
    trunkColor: "#58422e",
    hazeColor: "#b8cee0",
    snowLine: 0.84,
    snowSlopeMax: 0.26,
    cliffSlope: 0.26,
    highlandLine: 0.44,
    treeline: 0.72,
    strataStrength: 0.32,
    microGrain: 0.22,
    hazeStrength: 0.12,
    coniferRatio: 0.32,
    snowCapAmount: 0.45,
  },
  arid: {
    meadow: "#bc9866",
    forestFloor: "#927e54",
    dirt: "#a8724c",
    highland: "#b27e56",
    rock: "#94563c",
    snow: "#d8be9c",
    coniferDark: "#36482a",
    coniferLight: "#5e7042",
    broadleafDark: "#4e582e",
    broadleafLight: "#7c8248",
    trunkColor: "#604a38",
    hazeColor: "#e0c29e",
    snowLine: 0.96,
    snowSlopeMax: 0.22,
    cliffSlope: 0.18,
    highlandLine: 0.32,
    treeline: 0.48,
    strataStrength: 0.82,
    microGrain: 0.30,
    hazeStrength: 0.18,
    coniferRatio: 0.60,
    snowCapAmount: 0.0,
  },
  tundra: {
    meadow: "#7e845c",
    forestFloor: "#545c44",
    dirt: "#665e52",
    highland: "#888670",
    rock: "#545c66",
    snow: "#e8f0fa",
    coniferDark: "#18302a",
    coniferLight: "#38564a",
    broadleafDark: "#545834",
    broadleafLight: "#88844a",
    trunkColor: "#4a4038",
    hazeColor: "#b4c6dc",
    snowLine: 0.46,
    snowSlopeMax: 0.42,
    cliffSlope: 0.22,
    highlandLine: 0.26,
    treeline: 0.48,
    strataStrength: 0.40,
    microGrain: 0.28,
    hazeStrength: 0.18,
    coniferRatio: 0.88,
    snowCapAmount: 1.0,
  },
  autumn: {
    meadow: "#868a44",
    forestFloor: "#6a482c",
    dirt: "#7a5e44",
    highland: "#947648",
    rock: "#66686e",
    snow: "#eef0f6",
    coniferDark: "#183a26",
    coniferLight: "#38603a",
    broadleafDark: "#98361c",
    broadleafLight: "#e0942a",
    trunkColor: "#4e382a",
    hazeColor: "#d4c0b0",
    snowLine: 0.74,
    snowSlopeMax: 0.30,
    cliffSlope: 0.24,
    highlandLine: 0.38,
    treeline: 0.66,
    strataStrength: 0.42,
    microGrain: 0.26,
    hazeStrength: 0.15,
    coniferRatio: 0.28,
    snowCapAmount: 0.60,
  },
  volcanic: {
    meadow: "#4c4e48",
    forestFloor: "#363c32",
    dirt: "#5e4638",
    highland: "#544c48",
    rock: "#34343a",
    snow: "#9c948a",
    coniferDark: "#1c2c22",
    coniferLight: "#3a4e36",
    broadleafDark: "#3a362a",
    broadleafLight: "#665638",
    trunkColor: "#342e2c",
    hazeColor: "#928a88",
    snowLine: 0.82,
    snowSlopeMax: 0.36,
    cliffSlope: 0.18,
    highlandLine: 0.34,
    treeline: 0.44,
    strataStrength: 0.65,
    microGrain: 0.34,
    hazeStrength: 0.20,
    coniferRatio: 0.85,
    snowCapAmount: 0.15,
  },
};

export interface MaterialPackOptions {
  /** Blend factor between procedural T2 splatting (0.0) and tileable texture pack (1.0). */
  blend?: number;
  /** Texture repeat density per terrain grid cell (default 0.28). */
  tileScale?: number;
}

export type MaterialPackSource =
  | HTMLImageElement
  | HTMLCanvasElement
  | ImageBitmap
  | ImageData;

type ClampedKey = Exclude<keyof TerrainSceneState, "seed">;

export const STATE_LIMITS: Readonly<Record<ClampedKey, readonly [number, number]>> = {
  gridSize: [32, 256],
  terrainCoverage: [0.05, 1.0],
  peakHeight: [1.0, 8.0],
  erosionDropsK: [10, 200],
  forestDensity: [0.0, 1.0],
  timeOfDay: [6.0, 18.0],
  meshResolution: [1, 64],
};

export const DEFAULT_STATE: Readonly<TerrainSceneState> = {
  gridSize: 128,
  terrainCoverage: 0.25,
  peakHeight: 3.0,
  erosionDropsK: 70,
  forestDensity: 0.4,
  seed: 42,
  timeOfDay: 15.0,
  meshResolution: 4,
};

export const ZOOM_LIMITS = [1.0, 6.0] as const;

export interface OverlayOptions {
  showControls?: boolean;
  showHud?: boolean;
  interactiveCamera?: boolean;
  /** Camera zoom multiplier relative to grid-to-grid cover fit (1.0 = full cover, 1.0 .. 6.0). */
  zoom?: number;
  background?: string;
}

export interface WidgetOptions extends OverlayOptions {
  width?: number;
  height?: number;
  initialState?: Partial<TerrainSceneState>;
  biome?: BiomePreset;
  theme?: Partial<BiomeTheme>;
  moduleUrl?: string;
  engine?: EngineFactory;
}

const FALLBACK_SIZE = { width: 760, height: 480 } as const;
const STYLE_ID = "dunjourno-widget-style";
const THEME_FLOAT_COUNT = 46;

interface EngineModule {
  cwrap(name: string, returnType: null, argTypes: string[]): (...args: number[]) => void;
  cwrap(name: string, returnType: "number", argTypes: string[]): (...args: number[]) => number;
  _malloc(bytes: number): number;
  _free(ptr: number): void;
  HEAPU8: Uint8Array;
  HEAPF32: Float32Array;
  pauseMainLoop?: () => void;
}

export type EngineFactory = (config: Record<string, unknown>) => Promise<EngineModule>;

interface EngineCalls {
  setTerrain: (...args: number[]) => void;
  regenerate: (seed: number) => void;
  setView: (timeOfDay: number, meshResolution: number) => void;
  setBiomePreset: (presetIndex: number) => void;
  setCustomTheme: (ptr: number, count: number) => void;
  setMaterialPack: (ptr: number, width: number, height: number, blend: number, tileScale: number) => number;
  clearMaterialPack: () => void;
  setCameraMode: (interactive: number) => void;
  setZoom: (zoom: number) => void;
  zoomBy: (factor: number) => void;
  getZoom: () => number;
  resetCamera: () => void;
  setSize: (width: number, height: number, pixelRatio: number) => void;
  setOverlays: (showControls: number, showHud: number) => void;
  setBackground: (r: number, g: number, b: number) => void;
}

let canvasCounter = 0;

export class DunjournoWidget {
  readonly container: HTMLElement;
  readonly canvas: HTMLCanvasElement;

  #engine: EngineModule;
  #calls: EngineCalls;
  #state: TerrainSceneState;
  #biome: BiomePreset | "custom" = "alpine";
  #theme: BiomeTheme = { ...BIOME_THEMES.alpine };
  #overlays = { showControls: false, showHud: false, interactiveCamera: false };
  #terrainDirty = true;
  #viewDirty = true;
  #pending = false;
  #frame = 0;
  #size = { width: 0, height: 0, pixelRatio: 0 };
  #observer: ResizeObserver;
  #destroyed = false;

  /** Mounts onto an existing `<canvas>` or creates one inside `target`. */
  static async mount(
    target: HTMLCanvasElement | HTMLElement,
    options: WidgetOptions = {},
  ): Promise<DunjournoWidget> {
    ensureStyle();

    let container: HTMLElement;
    let canvas: HTMLCanvasElement;
    if (target instanceof HTMLCanvasElement) {
      canvas = target;
      container = target.parentElement ?? target;
    } else {
      container = target;
      canvas = document.createElement("canvas");
      container.classList.add("dunjourno-widget");
      container.replaceChildren(canvas);
    }

    if (!canvas.id) canvas.id = `dunjourno-canvas-${++canvasCounter}`;
    canvas.classList.add("dunjourno-canvas");
    canvas.addEventListener("contextmenu", (e) => e.preventDefault());

    const size = initialSize(container, options);
    const factory = options.engine ?? (await importEngine(options.moduleUrl));
    const pixelRatio = window.devicePixelRatio || 1;
    const engine = await factory({
      canvas,
      arguments: [String(size.width), String(size.height), String(pixelRatio)],
      print: (text: string) => console.debug("[dunjourno]", text),
      printErr: (text: string) => console.warn("[dunjourno]", text),
    });

    return new DunjournoWidget(container, canvas, engine, options, { ...size, pixelRatio });
  }

  private constructor(
    container: HTMLElement,
    canvas: HTMLCanvasElement,
    engine: EngineModule,
    options: WidgetOptions,
    size: { width: number; height: number; pixelRatio: number },
  ) {
    this.container = container;
    this.canvas = canvas;
    this.#engine = engine;
    this.#calls = {
      setTerrain: engine.cwrap("SetExternalTerrainState", null, Array(6).fill("number")),
      regenerate: engine.cwrap("RegenerateTerrain", null, ["number"]),
      setView: engine.cwrap("SetViewSettings", null, ["number", "number"]),
      setBiomePreset: engine.cwrap("SetBiomePreset", null, ["number"]),
      setCustomTheme: engine.cwrap("SetCustomTheme", null, ["number", "number"]),
      setMaterialPack: engine.cwrap("SetMaterialPackRGBA", "number", ["number", "number", "number", "number", "number"]),
      clearMaterialPack: engine.cwrap("ClearMaterialPack", null, []),
      setCameraMode: engine.cwrap("SetCameraMode", null, ["number"]),
      setZoom: engine.cwrap("SetCameraZoom", null, ["number"]),
      zoomBy: engine.cwrap("ZoomBy", null, ["number"]),
      getZoom: engine.cwrap("GetCameraZoom", "number", []),
      resetCamera: engine.cwrap("ResetCamera", null, []),
      setSize: engine.cwrap("SetWidgetSize", null, ["number", "number", "number"]),
      setOverlays: engine.cwrap("SetWidgetOptions", null, ["number", "number"]),
      setBackground: engine.cwrap("SetBackgroundColor", null, ["number", "number", "number"]),
    };
    this.#size = size;

    this.#state = normalize({ ...DEFAULT_STATE, ...options.initialState });
    this.setOptions(options);
    if (options.biome) {
      this.setBiome(options.biome);
    }
    if (options.theme) {
      this.setTheme(options.theme);
    }
    this.#flush();

    this.#observer = new ResizeObserver(() => this.#syncSize());
    this.#observer.observe(container);
  }

  get state(): Readonly<TerrainSceneState> {
    return this.#state;
  }

  get biome(): BiomePreset | "custom" {
    return this.#biome;
  }

  get theme(): Readonly<BiomeTheme> {
    return this.#theme;
  }

  setState(patch: Partial<TerrainSceneState>): void {
    if (this.#destroyed) return;
    const prev = this.#state;
    const next = normalize({ ...prev, ...patch });
    this.#state = next;

    if (
      next.gridSize !== prev.gridSize ||
      next.terrainCoverage !== prev.terrainCoverage ||
      next.peakHeight !== prev.peakHeight ||
      next.erosionDropsK !== prev.erosionDropsK ||
      next.forestDensity !== prev.forestDensity ||
      next.seed !== prev.seed
    ) {
      this.#terrainDirty = true;
    }
    if (next.timeOfDay !== prev.timeOfDay || next.meshResolution !== prev.meshResolution) {
      this.#viewDirty = true;
    }

    if ((this.#terrainDirty || this.#viewDirty) && !this.#pending) {
      this.#pending = true;
      this.#frame = requestAnimationFrame(() => this.#flush());
    }
  }

  /** Switches to one of the 6 built-in curated biome presets (instant GPU uniform + tree atlas update). */
  setBiome(preset: BiomePreset): void {
    if (this.#destroyed) return;
    const idx = BIOME_PRESETS.indexOf(preset);
    if (idx < 0) {
      console.warn(`[dunjourno] unknown biome preset "${String(preset)}"`);
      return;
    }
    this.#biome = preset;
    this.#theme = { ...BIOME_THEMES[preset] };
    this.#calls.setBiomePreset(idx);
  }

  /**
   * Applies a custom BiomeTheme (or partial overrides on top of `base` or the active theme).
   * Designed for JSON theme configs and future material-editor integrations.
   */
  setTheme(patch: Partial<BiomeTheme> & { base?: BiomePreset }): void {
    if (this.#destroyed) return;
    const { base, ...overrides } = patch;
    const origin = base && base in BIOME_THEMES ? BIOME_THEMES[base] : this.#theme;
    const merged: BiomeTheme = { ...origin, ...overrides };
    this.#biome = "custom";
    this.#theme = merged;

    const floats = packThemeFloats(merged);
    const ptr = this.#engine._malloc(floats.byteLength);
    try {
      this.#engine.HEAPF32.set(floats, ptr >> 2);
      this.#calls.setCustomTheme(ptr, THEME_FLOAT_COUNT);
    } finally {
      this.#engine._free(ptr);
    }
  }

  /**
   * T3 texture pack hook: binds a custom 3x2 tileable material atlas image/canvas.
   * Row 0: [meadow, forestFloor, dirt], Row 1: [highland, rock, snow].
   */
  setMaterialPack(source: MaterialPackSource, options: MaterialPackOptions = {}): boolean {
    if (this.#destroyed) return false;
    const imgData = extractImageData(source);
    if (!imgData || imgData.width < 3 || imgData.height < 2) return false;

    const blend = options.blend ?? 0.85;
    const tileScale = options.tileScale ?? 0.28;
    const ptr = this.#engine._malloc(imgData.data.byteLength);
    try {
      this.#engine.HEAPU8.set(imgData.data, ptr);
      return this.#calls.setMaterialPack(ptr, imgData.width, imgData.height, blend, tileScale) !== 0;
    } finally {
      this.#engine._free(ptr);
    }
  }

  /** Clears any bound custom texture pack and reverts to pure procedural T2 splatting. */
  clearMaterialPack(): void {
    if (!this.#destroyed) this.#calls.clearMaterialPack();
  }

  regenerate(seed?: number): number {
    if (this.#destroyed) return this.#state.seed;
    const nextSeed =
      seed !== undefined && Number.isFinite(seed) && seed > 0
        ? (Math.trunc(seed) >>> 0)
        : randomSeed(this.#state.seed);
    this.#state = { ...this.#state, seed: nextSeed };
    this.#calls.regenerate(nextSeed);
    return nextSeed;
  }

  setOptions(options: OverlayOptions): void {
    if (this.#destroyed) return;
    if (options.showControls !== undefined) this.#overlays.showControls = options.showControls;
    if (options.showHud !== undefined) this.#overlays.showHud = options.showHud;
    this.#calls.setOverlays(Number(this.#overlays.showControls), Number(this.#overlays.showHud));

    if (options.interactiveCamera !== undefined) {
      this.#overlays.interactiveCamera = options.interactiveCamera;
      this.#calls.setCameraMode(Number(this.#overlays.interactiveCamera));
    }

    if (options.zoom !== undefined) {
      this.setZoom(options.zoom);
    }

    if (options.background !== undefined) {
      const rgb = parseHexColor(options.background);
      if (rgb) this.#calls.setBackground(...rgb);
      else console.warn(`[dunjourno] ignoring background "${options.background}" (expected #rgb or #rrggbb)`);
    }
  }

  /** Current camera zoom multiplier relative to grid-to-grid cover fit (1.0 = full cover). */
  get zoom(): number {
    return this.#destroyed ? 1.0 : this.#calls.getZoom();
  }

  /** Sets camera zoom multiplier (clamped to 1.0 .. 6.0). Works in both camera modes. */
  setZoom(zoom: number): number {
    if (this.#destroyed) return 1.0;
    const [lo, hi] = ZOOM_LIMITS;
    const clamped = Number.isFinite(zoom) ? Math.min(hi, Math.max(lo, zoom)) : 1.0;
    this.#calls.setZoom(clamped);
    return this.#calls.getZoom();
  }

  /** Multiplies current zoom by `factor` (default 1.25×) and returns the new zoom. */
  zoomIn(factor = 1.25): number {
    if (this.#destroyed || !Number.isFinite(factor) || factor <= 0) return this.zoom;
    this.#calls.zoomBy(factor);
    return this.#calls.getZoom();
  }

  /** Divides current zoom by `factor` (default 1.25×) and returns the new zoom. */
  zoomOut(factor = 1.25): number {
    if (this.#destroyed || !Number.isFinite(factor) || factor <= 0) return this.zoom;
    this.#calls.zoomBy(1.0 / factor);
    return this.#calls.getZoom();
  }

  resetCamera(): void {
    if (!this.#destroyed) this.#calls.resetCamera();
  }

  resize(width?: number, height?: number): void {
    if (this.#destroyed) return;
    if (width !== undefined) this.container.style.width = `${width}px`;
    if (height !== undefined) this.container.style.height = `${height}px`;
    this.#syncSize();
  }

  destroy(): void {
    if (this.#destroyed) return;
    this.#destroyed = true;
    cancelAnimationFrame(this.#frame);
    this.#observer.disconnect();
    this.#engine.pauseMainLoop?.();
    this.canvas.remove();
  }

  #flush(): void {
    this.#pending = false;
    if (this.#destroyed) return;
    const s = this.#state;
    if (this.#terrainDirty) {
      this.#terrainDirty = false;
      this.#calls.setTerrain(
        s.gridSize,
        s.terrainCoverage,
        s.peakHeight,
        s.erosionDropsK,
        s.forestDensity,
        s.seed,
      );
    }
    if (this.#viewDirty) {
      this.#viewDirty = false;
      this.#calls.setView(s.timeOfDay, s.meshResolution);
    }
  }

  #syncSize(): void {
    if (this.#destroyed) return;
    const cw = Math.round(this.container.clientWidth);
    const ch = Math.round(this.container.clientHeight);
    if (cw <= 0 || ch <= 0) return;
    const pixelRatio = window.devicePixelRatio || 1;
    const s = this.#size;
    if (cw === s.width && ch === s.height && pixelRatio === s.pixelRatio) return;
    this.#size = { width: cw, height: ch, pixelRatio };
    this.#calls.setSize(cw, ch, pixelRatio);
  }
}

function packThemeFloats(t: BiomeTheme): Float32Array {
  const out = new Float32Array(THEME_FLOAT_COUNT);
  const colors = [
    t.meadow,
    t.forestFloor,
    t.dirt,
    t.highland,
    t.rock,
    t.snow,
    t.coniferDark,
    t.coniferLight,
    t.broadleafDark,
    t.broadleafLight,
    t.trunkColor,
    t.hazeColor,
  ];
  let idx = 0;
  for (const hex of colors) {
    const rgb = parseHexColor(hex) ?? [128, 128, 128];
    out[idx++] = rgb[0] / 255;
    out[idx++] = rgb[1] / 255;
    out[idx++] = rgb[2] / 255;
  }
  out[idx++] = t.snowLine;
  out[idx++] = t.snowSlopeMax;
  out[idx++] = t.cliffSlope;
  out[idx++] = t.highlandLine;
  out[idx++] = t.treeline;
  out[idx++] = t.strataStrength;
  out[idx++] = t.microGrain;
  out[idx++] = t.hazeStrength;
  out[idx++] = t.coniferRatio;
  out[idx++] = t.snowCapAmount;
  return out;
}

function extractImageData(source: MaterialPackSource): ImageData | null {
  if (source instanceof ImageData) return source;
  const width = source instanceof HTMLImageElement ? source.naturalWidth || source.width : source.width;
  const height = source instanceof HTMLImageElement ? source.naturalHeight || source.height : source.height;
  if (width <= 0 || height <= 0) return null;

  const canvas = document.createElement("canvas");
  canvas.width = width;
  canvas.height = height;
  const ctx = canvas.getContext("2d");
  if (!ctx) return null;
  ctx.drawImage(source, 0, 0, width, height);
  return ctx.getImageData(0, 0, width, height);
}

function normalize(state: TerrainSceneState): TerrainSceneState {
  const out = { ...state };
  for (const key of Object.keys(STATE_LIMITS) as ClampedKey[]) {
    const [lo, hi] = STATE_LIMITS[key];
    const value = Number(out[key]);
    out[key] = Number.isFinite(value) ? Math.min(hi, Math.max(lo, value)) : DEFAULT_STATE[key];
  }
  out.gridSize = Math.round(out.gridSize);
  out.meshResolution = Math.round(out.meshResolution);
  const seedNum = Number(out.seed);
  out.seed = Number.isFinite(seedNum) && seedNum > 0 ? (Math.trunc(seedNum) >>> 0) : DEFAULT_STATE.seed;
  return out;
}

function randomSeed(current: number): number {
  let next = (Math.random() * 0xffffffff) >>> 0;
  if (next === 0 || next === current) next = ((current ^ 0x9e3779b9) >>> 0) || 42;
  return next;
}

function initialSize(container: HTMLElement, options: WidgetOptions): { width: number; height: number } {
  const fromData = (v: string | undefined) => (v !== undefined && Number(v) > 0 ? Number(v) : undefined);
  const width = options.width ?? fromData(container.dataset.width);
  const height = options.height ?? fromData(container.dataset.height);
  if (width !== undefined) container.style.width = `${width}px`;
  if (height !== undefined) container.style.height = `${height}px`;

  if (width === undefined && container.clientWidth === 0) {
    container.style.width = `${FALLBACK_SIZE.width}px`;
  }
  if (height === undefined && container.clientHeight === 0) {
    container.style.height = `${FALLBACK_SIZE.height}px`;
  }
  return {
    width: Math.max(1, Math.round(container.clientWidth || width || FALLBACK_SIZE.width)),
    height: Math.max(1, Math.round(container.clientHeight || height || FALLBACK_SIZE.height)),
  };
}

async function importEngine(moduleUrl?: string): Promise<EngineFactory> {
  const url = moduleUrl ?? new URL("./dunjourno.js", import.meta.url).href;
  return (await import(/* @vite-ignore */ url)).default as EngineFactory;
}

function ensureStyle(): void {
  if (document.getElementById(STYLE_ID)) return;
  const style = document.createElement("style");
  style.id = STYLE_ID;
  style.textContent = `
    .dunjourno-widget { position: relative; overflow: hidden; }
    .dunjourno-canvas { display: block; width: 100%; height: 100%; outline: none; }
  `;
  document.head.append(style);
}

function parseHexColor(color: string): [number, number, number] | null {
  const m = /^#?([0-9a-f]{3}|[0-9a-f]{6})$/i.exec(color.trim());
  if (!m) return null;
  const hex = m[1].length === 3 ? [...m[1]].map((c) => c + c).join("") : m[1];
  return [0, 2, 4].map((i) => parseInt(hex.slice(i, i + 2), 16)) as [number, number, number];
}
