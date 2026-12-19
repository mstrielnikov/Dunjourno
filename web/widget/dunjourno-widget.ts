// Minimal zero-dependency WebAssembly canvas controller for Dunjourno.
// Designed for thin reactive hosts (vanilla TS, SolidJS signals, Alpine.js)
// while Wasm performs all procedural generation, tessellation, and rendering.
//
//   const widget = await DunjournoWidget.mount(el, { initialState: { terrainCoverage: 0.35 } });
//   widget.setState({ timeOfDay: 16.5, meshResolution: 8 });
//   widget.regenerate();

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
  moduleUrl?: string;
  engine?: EngineFactory;
}

const FALLBACK_SIZE = { width: 760, height: 480 } as const;
const STYLE_ID = "dunjourno-widget-style";

interface EngineModule {
  cwrap(name: string, returnType: null, argTypes: string[]): (...args: number[]) => void;
  cwrap(name: string, returnType: "number", argTypes: string[]): (...args: number[]) => number;
  pauseMainLoop?: () => void;
}

export type EngineFactory = (config: Record<string, unknown>) => Promise<EngineModule>;

interface EngineCalls {
  setTerrain: (...args: number[]) => void;
  regenerate: (seed: number) => void;
  setView: (timeOfDay: number, meshResolution: number) => void;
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
    this.#flush();

    this.#observer = new ResizeObserver(() => this.#syncSize());
    this.#observer.observe(container);
  }

  get state(): Readonly<TerrainSceneState> {
    return this.#state;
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

  /** Current camera zoom multiplier relative to auto-fit ViewFit (1.0 = exact fit). */
  get zoom(): number {
    return this.#destroyed ? 1.0 : this.#calls.getZoom();
  }

  /** Sets camera zoom multiplier (clamped to 0.25 .. 6.0). Works in both camera modes. */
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
