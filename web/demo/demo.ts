import {
  DEFAULT_STATE,
  DunjournoWidget,
  type BiomePreset,
  type TerrainSceneState,
} from "../widget/dunjourno-widget";

const terrainKeys = [
  "gridSize",
  "terrainCoverage",
  "peakHeight",
  "erosionDropsK",
  "forestDensity",
] as const;
const liveViewKeys = ["timeOfDay", "meshResolution"] as const;

const formatters: Record<Exclude<keyof TerrainSceneState, "seed">, (v: number) => string> = {
  gridSize: (v) => `${Math.round(v)}×${Math.round(v)}`,
  terrainCoverage: (v) => `${Math.round(v * 100)}%`,
  peakHeight: (v) => v.toFixed(1),
  erosionDropsK: (v) => `${Math.round(v)}k`,
  forestDensity: (v) => `${Math.round(v * 100)}%`,
  timeOfDay: (v) => `${v.toFixed(2)} h`,
  meshResolution: (v) => `${Math.round(v)}×`,
};

const host = document.querySelector<HTMLElement>("#terrain-widget")!;
const form = document.querySelector<HTMLFormElement>("#controls")!;
const statusEl = document.querySelector<HTMLElement>("#status")!;

function setOutput(key: Exclude<keyof TerrainSceneState, "seed">, val: number): void {
  const out = form.querySelector<HTMLOutputElement>(`output[data-for="${key}"]`);
  if (out) out.textContent = formatters[key](val);
}

for (const key of [...terrainKeys, ...liveViewKeys]) {
  const input = form.elements.namedItem(key) as HTMLInputElement;
  input.value = String(DEFAULT_STATE[key]);
  setOutput(key, DEFAULT_STATE[key]);
}

const widget = await DunjournoWidget.mount(host, {
  background: "#1e1e23",
  showControls: false,
  showHud: false,
  interactiveCamera: true,
});

const zoomSlider = document.querySelector<HTMLInputElement>("#zoom-slider")!;
const zoomOutEl = document.querySelector<HTMLOutputElement>("#zoom-out")!;

function syncZoomUi(z = widget.zoom): void {
  zoomSlider.value = z.toFixed(2);
  zoomOutEl.textContent = `${z.toFixed(2)}×`;
}

function updateStatus(): void {
  const s = widget.state;
  statusEl.textContent =
    `Biome ${widget.biome} · Seed ${s.seed} · Grid ${s.gridSize}×${s.gridSize} · ` +
    `Coverage ${Math.round(s.terrainCoverage * 100)}% · ` +
    `Erosion ${Math.round(s.erosionDropsK)}k · Subdiv ${s.meshResolution}× · Zoom ${widget.zoom.toFixed(2)}×`;
}
syncZoomUi();
updateStatus();

document.querySelector<HTMLSelectElement>("#biome-preset")!.addEventListener("change", (ev) => {
  const preset = (ev.currentTarget as HTMLSelectElement).value as BiomePreset;
  widget.setBiome(preset);
  updateStatus();
});

// Live view sliders (sun lighting & tessellation) update continuously while dragging.
for (const key of liveViewKeys) {
  const input = form.elements.namedItem(key) as HTMLInputElement;
  input.addEventListener("input", () => {
    const val = Number(input.value);
    setOutput(key, val);
    widget.setState({ [key]: val });
    updateStatus();
  });
}

// Terrain generation sliders update readouts live and commit hydraulic erosion on release.
for (const key of terrainKeys) {
  const input = form.elements.namedItem(key) as HTMLInputElement;
  input.addEventListener("input", () => setOutput(key, Number(input.value)));
  input.addEventListener("change", () => {
    widget.setState({ [key]: Number(input.value) });
    updateStatus();
  });
}

document.querySelector<HTMLButtonElement>("#btn-regenerate")!.addEventListener("click", () => {
  widget.regenerate();
  updateStatus();
});

document.querySelector<HTMLSelectElement>("#size-preset")!.addEventListener("change", (ev) => {
  const [w, h] = (ev.currentTarget as HTMLSelectElement).value.split("x").map(Number);
  widget.resize(w, h);
});

const camCheck = document.querySelector<HTMLInputElement>("#opt-camera")!;
const hudCheck = document.querySelector<HTMLInputElement>("#opt-hud")!;
const ctrlCheck = document.querySelector<HTMLInputElement>("#opt-controls")!;

function syncOverlays(): void {
  widget.setOptions({
    interactiveCamera: camCheck.checked,
    showHud: hudCheck.checked,
    showControls: ctrlCheck.checked,
  });
}

camCheck.addEventListener("change", syncOverlays);
hudCheck.addEventListener("change", syncOverlays);
ctrlCheck.addEventListener("change", syncOverlays);

zoomSlider.addEventListener("input", () => {
  syncZoomUi(widget.setZoom(Number(zoomSlider.value)));
  updateStatus();
});

document.querySelector<HTMLButtonElement>("#btn-zoom-in")!.addEventListener("click", () => {
  syncZoomUi(widget.zoomIn());
  updateStatus();
});

document.querySelector<HTMLButtonElement>("#btn-zoom-out")!.addEventListener("click", () => {
  syncZoomUi(widget.zoomOut());
  updateStatus();
});

document.querySelector<HTMLButtonElement>("#btn-reset-cam")!.addEventListener("click", () => {
  widget.resetCamera();
  syncZoomUi(1.0);
  updateStatus();
});

// Keep the zoom readout synced when zooming via mouse wheel over the canvas.
widget.canvas.addEventListener("wheel", () => {
  requestAnimationFrame(() => {
    syncZoomUi();
    updateStatus();
  });
}, { passive: true });
