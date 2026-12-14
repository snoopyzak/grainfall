import "./style.css";
import { DESCRIPTIONS, El, GROUPS } from "./elements";
import { Engine, HEIGHT, WIDTH } from "./engine";
import { decodeWorld, encodeWorld } from "./share";

const $ = <T extends HTMLElement>(id: string) => document.getElementById(id) as T;

const canvas = $<HTMLCanvasElement>("world");
const ctx = canvas.getContext("2d", { alpha: false })!;
const brushRing = $<HTMLDivElement>("brush");
const playBtn = $<HTMLButtonElement>("play");
const sizeInput = $<HTMLInputElement>("size");
const replaceInput = $<HTMLInputElement>("replace");
const sceneSelect = $<HTMLSelectElement>("scene");

const ICON_PAUSE = '<svg viewBox="0 0 24 24"><path d="M7 5h4v14H7zM13 5h4v14h-4z"/></svg>';
const ICON_PLAY = '<svg viewBox="0 0 24 24"><path d="M7 5v14l12-7z"/></svg>';
const GLOWING = new Set<number>([El.Fire, El.Lava, El.Ember, El.Acid, El.Clone, El.Drain]);
const MAX_UNDO = 40;

const state = {
  element: El.Sand as number,
  radius: 4,
  replace: false,
  speed: 1,
  paused: false,
  stepOnce: false,
};

const pointer = { inside: false, down: false, erase: false, x: 0, y: 0, lastX: 0, lastY: 0, clientX: 0, clientY: 0 };
const undo: Uint8Array[] = [];

let toastTimer = 0;
function toast(message: string) {
  const el = $("toast");
  el.textContent = message;
  el.classList.add("show");
  clearTimeout(toastTimer);
  toastTimer = window.setTimeout(() => el.classList.remove("show"), 2200);
}

const engine = await Engine.create(Date.now());
const elements = engine.elements();
const paletteOrder = GROUPS.flatMap((g) => g.ids);

// ------------------------------------------------------------------ palette

function swatch(id: number): HTMLSpanElement {
  const s = document.createElement("span");
  s.className = "swatch";
  if (id === El.Empty) s.classList.add("eraser");
  else {
    s.style.background = elements[id].color;
    if (GLOWING.has(id)) {
      s.classList.add("glow");
      s.style.setProperty("--glow", elements[id].color);
    }
  }
  return s;
}

const chips = new Map<number, HTMLButtonElement>();
for (const group of GROUPS) {
  const section = document.createElement("section");
  section.className = "group";
  const h = document.createElement("h3");
  h.textContent = group.title;
  const grid = document.createElement("div");
  grid.className = "chips";
  for (const id of group.ids) {
    const chip = document.createElement("button");
    chip.className = "chip";
    chip.title = DESCRIPTIONS[id];
    const label = document.createElement("span");
    label.textContent = id === El.Empty ? "Eraser" : elements[id].name;
    chip.append(swatch(id), label);
    const n = paletteOrder.indexOf(id);
    if (n < 9) {
      const k = document.createElement("kbd");
      k.textContent = String(n + 1);
      chip.append(k);
    }
    chip.addEventListener("click", () => select(id));
    chips.set(id, chip);
    grid.append(chip);
  }
  section.append(h, grid);
  $("groups").append(section);
}

function select(id: number) {
  state.element = id;
  for (const [cid, chip] of chips) chip.classList.toggle("on", cid === id);
  const sw = $("aboutSwatch");
  sw.replaceWith(Object.assign(swatch(id), { id: "aboutSwatch" }));
  $("aboutName").textContent = id === El.Empty ? "Eraser" : elements[id].name;
  $("aboutText").textContent = DESCRIPTIONS[id];
}
select(El.Sand);

// ----------------------------------------------------------------- controls

function setPaused(paused: boolean) {
  state.paused = paused;
  playBtn.innerHTML = paused ? ICON_PLAY : ICON_PAUSE;
  playBtn.setAttribute("aria-label", paused ? "Play" : "Pause");
}
setPaused(false);
playBtn.addEventListener("click", () => setPaused(!state.paused));
$("step").addEventListener("click", () => {
  setPaused(true);
  state.stepOnce = true;
});

for (const b of $("speed").querySelectorAll<HTMLButtonElement>("button")) {
  b.addEventListener("click", () => {
    state.speed = Number(b.dataset.speed);
    for (const o of $("speed").querySelectorAll("button")) o.classList.toggle("on", o === b);
  });
}

function setRadius(r: number) {
  state.radius = Math.max(0, Math.min(20, r));
  sizeInput.value = String(state.radius);
  $("sizeOut").textContent = String(state.radius);
  placeBrush();
}
sizeInput.addEventListener("input", () => setRadius(Number(sizeInput.value)));
replaceInput.addEventListener("change", () => (state.replace = replaceInput.checked));

function pushUndo() {
  undo.push(engine.save());
  if (undo.length > MAX_UNDO) undo.shift();
}
function popUndo() {
  const snap = undo.pop();
  if (snap) engine.load(snap);
  else toast("Nothing to undo");
}
$("undo").addEventListener("click", popUndo);
$("clear").addEventListener("click", () => {
  pushUndo();
  engine.clear();
  toast("Cleared. Ctrl+Z brings it back.");
});

engine.scenes().forEach((name, i) => sceneSelect.add(new Option(name, String(i))));
sceneSelect.addEventListener("change", () => {
  pushUndo();
  engine.loadScene(Number(sceneSelect.value));
  history.replaceState(null, "", location.pathname + location.search);
});

$("png").addEventListener("click", () => {
  const scale = 4;
  const out = document.createElement("canvas");
  out.width = WIDTH * scale;
  out.height = HEIGHT * scale;
  const o = out.getContext("2d")!;
  o.imageSmoothingEnabled = false;
  o.drawImage(canvas, 0, 0, out.width, out.height);
  out.toBlob((blob) => {
    if (!blob) return;
    const a = document.createElement("a");
    a.href = URL.createObjectURL(blob);
    a.download = `grainfall-${Date.now()}.png`;
    a.click();
    setTimeout(() => URL.revokeObjectURL(a.href), 1000);
  });
});

$("share").addEventListener("click", async () => {
  const code = await encodeWorld(engine.save());
  const url = `${location.origin}${location.pathname}#w=${code}`;
  history.replaceState(null, "", url);
  try {
    await navigator.clipboard.writeText(url);
    toast(`Link copied (${(code.length / 1024).toFixed(1)} KB). Anyone who opens it gets this exact world.`);
  } catch {
    toast("Link is in the address bar. Copy it from there.");
  }
});

// -------------------------------------------------------------- pointer i/o

function toWorld(clientX: number, clientY: number) {
  const r = canvas.getBoundingClientRect();
  return {
    x: Math.floor(((clientX - r.left) / r.width) * WIDTH),
    y: Math.floor(((clientY - r.top) / r.height) * HEIGHT),
  };
}

function placeBrush() {
  if (!pointer.inside) {
    brushRing.hidden = true;
    return;
  }
  const r = canvas.getBoundingClientRect();
  const frame = $("frame").getBoundingClientRect();
  const size = ((state.radius * 2 + 1) * r.width) / WIDTH;
  brushRing.hidden = false;
  brushRing.style.width = brushRing.style.height = `${size}px`;
  brushRing.style.left = `${pointer.clientX - frame.left}px`;
  brushRing.style.top = `${pointer.clientY - frame.top}px`;
}

function track(e: PointerEvent) {
  pointer.clientX = e.clientX;
  pointer.clientY = e.clientY;
  const p = toWorld(e.clientX, e.clientY);
  pointer.x = p.x;
  pointer.y = p.y;
  placeBrush();
}

canvas.addEventListener("pointerdown", (e) => {
  e.preventDefault();
  canvas.setPointerCapture(e.pointerId);
  track(e);
  pushUndo();
  pointer.down = true;
  pointer.erase = e.button === 2;
  pointer.lastX = pointer.x;
  pointer.lastY = pointer.y;
  paint();
});
canvas.addEventListener("pointermove", (e) => {
  pointer.inside = true;
  track(e);
  if (pointer.down) paint();
});
const release = () => (pointer.down = false);
canvas.addEventListener("pointerup", release);
canvas.addEventListener("pointercancel", release);
canvas.addEventListener("pointerenter", (e) => {
  pointer.inside = true;
  track(e);
});
canvas.addEventListener("pointerleave", () => {
  pointer.inside = false;
  placeBrush();
  $("hover").textContent = "";
});
canvas.addEventListener("contextmenu", (e) => e.preventDefault());

function paint() {
  const element = pointer.erase ? El.Empty : state.element;
  engine.paint(pointer.lastX, pointer.lastY, pointer.x, pointer.y, state.radius, element, state.replace);
  pointer.lastX = pointer.x;
  pointer.lastY = pointer.y;
}

window.addEventListener("keydown", (e) => {
  if (e.target instanceof HTMLInputElement || e.target instanceof HTMLSelectElement) return;
  if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "z") {
    e.preventDefault();
    popUndo();
    return;
  }
  if (e.ctrlKey || e.metaKey || e.altKey) return;
  if (e.key === " ") {
    e.preventDefault();
    setPaused(!state.paused);
  } else if (e.key === ".") {
    setPaused(true);
    state.stepOnce = true;
  } else if (e.key === "[") setRadius(state.radius - 1);
  else if (e.key === "]") setRadius(state.radius + 1);
  else if (e.key.toLowerCase() === "e") select(El.Empty);
  else if (e.key.toLowerCase() === "r") {
    replaceInput.checked = !replaceInput.checked;
    state.replace = replaceInput.checked;
    toast(state.replace ? "Overwrite on: paint over anything" : "Overwrite off: fill empty space only");
  } else if (/^[1-9]$/.test(e.key)) select(paletteOrder[Number(e.key) - 1]);
});

// --------------------------------------------------------------- main loop

let frames = 0;
let fpsClock = performance.now();

function frame(now: number) {
  // Holding the pointer still keeps pouring.
  if (pointer.down) paint();
  if (!state.paused) engine.step(state.speed);
  else if (state.stepOnce) engine.step(1);
  state.stepOnce = false;

  ctx.putImageData(new ImageData(engine.pixels(), WIDTH, HEIGHT), 0, 0);

  if (pointer.inside && pointer.x >= 0 && pointer.y >= 0 && pointer.x < WIDTH && pointer.y < HEIGHT) {
    const id = engine.get(pointer.x, pointer.y);
    $("hover").textContent = id === El.Empty ? `${pointer.x}, ${pointer.y}` : elements[id].name;
  }

  frames++;
  if (now - fpsClock >= 500) {
    $("fps").textContent = `${Math.round((frames * 1000) / (now - fpsClock))} fps`;
    $("count").textContent = `${engine.population().toLocaleString()} grains`;
    frames = 0;
    fpsClock = now;
  }
  requestAnimationFrame(frame);
}

// --------------------------------------------------------------------- boot

async function boot() {
  const match = location.hash.match(/^#w=([A-Za-z0-9_-]+)$/);
  let loaded = false;
  if (match) {
    const bytes = await decodeWorld(match[1]);
    loaded = !!bytes && engine.load(bytes);
    toast(loaded ? "Loaded a shared world" : "That link is broken, so here is a volcano instead");
  }
  if (!loaded) {
    engine.loadScene(1);
    sceneSelect.value = "1";
  }
  $("loading").classList.add("gone");
  window.addEventListener("resize", placeBrush);
  requestAnimationFrame(frame);
}

window.addEventListener("hashchange", () => location.reload());
await boot();
