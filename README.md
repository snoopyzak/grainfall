# Grainfall

**A falling-sand physics sandbox: C++20 compiled to WebAssembly.**

Paint sand, water, fire, lava, plants, acid and gunpowder, then watch them flow, burn, melt and explode. When you build something good, share it: the whole world fits in a link.

### ▶ [Play it in your browser](https://snoopyzak.github.io/grainfall/)

No install and no sign-up. It works on desktop and phones.

![Pouring sand, water and oil, burning a forest, and cooling a volcano](docs/demo.gif)

[![CI](https://github.com/snoopyzak/grainfall/actions/workflows/ci.yml/badge.svg)](https://github.com/snoopyzak/grainfall/actions/workflows/ci.yml)
[![Deploy](https://github.com/snoopyzak/grainfall/actions/workflows/pages.yml/badge.svg)](https://github.com/snoopyzak/grainfall/actions/workflows/pages.yml)
![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus)
![WebAssembly](https://img.shields.io/badge/WebAssembly-55%20KB-654FF0?logo=webassembly&logoColor=white)
![License: MIT](https://img.shields.io/badge/license-MIT-green)

## Things to try

- **Volcano:** pour water into the crater. The lava cools into stone and throws up clouds of steam.
- **Forest:** drop one spark of fire at the base of a tree, then watch the blaze jump from tree to tree.
- **Hourglass:** just watch. The sand drains through the neck and builds a pile below.
- **Make glass:** pour sand onto lava, then try dissolving the result with acid (you can't).
- **Build a machine:** a Clone block copies the first thing that touches it forever, and a Drain swallows whatever falls in. Pair them into a waterfall that never empties.
- **Chain reaction:** bury gunpowder under sand and toss an ember on top.

## Features

- **20 elements, each with its own behaviour.** Powders pile into slopes, liquids level out, and gases rise, drift and fade. Heavier things sink through lighter ones, so oil floats and sand sinks.
- **Chemistry:**

  | Reaction | Result |
  | --- | --- |
  | Lava + water | Stone + steam |
  | Lava + sand | Glass |
  | Fire + wood / plant / oil | Spreading flames, then embers and smoke |
  | Fire + gunpowder | An explosion that chains through the whole pile |
  | Acid + almost anything | Dissolved (glass and walls resist) |
  | Water + fire | Steam; the fire goes out |
  | Ice + water | More ice |
  | Salt or heat + ice | Water |
  | Plant + water | The plant grows |
  | Steam | Condenses back into water |

- **Share links.** The world is run-length encoded, deflated and base64url'd into the URL, so a busy scene comes to about 3 KB. Opening the link restores it grain for grain.
- **Undo, pause, single-step and 1×/2×/4× speed,** plus five built-in scenes, a brush-size slider, an overwrite mode, PNG snapshots and keyboard shortcuts.
- **Touch and mouse** input through Pointer Events. Right-drag erases, and holding the pointer still keeps pouring.

## How it works

```
engine/   C++20 simulation, no dependencies         ─┐
wasm/     extern "C" bindings (Emscripten)            ├─ make wasm → 55 KB .wasm + 8 KB loader
web/      TypeScript + Vite UI, no framework         ─┘
tests/    behaviour tests (+ ASan/UBSan build)
bench/    throughput benchmark
```

**A cellular automaton.** The world is a 400×225 grid. Every tick, each cell looks at its neighbours and decides whether to fall, slide, flow, rise or react. Some design points:

- **Struct-of-arrays storage.** Type, colour shade, lifetime, flags and an update clock live in separate flat arrays, which keeps the hot loop cache-friendly.
- **Bottom-up scan in alternating directions.** Falling things move in one pass. Flipping the horizontal direction every tick stops piles from leaning to one side.
- **A per-cell clock** stamps cells that moved this tick, so a grain can't be updated twice when it falls into a row that hasn't been scanned yet.
- **Density-based swaps.** "Can A enter B?" is a single rule: B is empty, or B is a lighter liquid or gas. That one rule gives floating, sinking and bubbling.
- **A deterministic xorshift RNG.** The same seed and the same inputs give exactly the same world. A test checks this.

**Rendering without copies.** `gf_render()` writes RGBA pixels into a buffer inside WebAssembly memory. JavaScript wraps that memory in an `ImageData` and calls `putImageData`. The canvas is 400×225 and CSS scales it up with `image-rendering: pixelated`. There is no WebGL and no per-pixel JavaScript.

**A small C ABI instead of embind.** The module exports about 20 plain functions (`gf_step`, `gf_paint`, `gf_save`, …), which keeps the binary at 55 KB (12 KB gzipped).

**Save format.** `"GF"`, a version byte, the width and height, then runs of `(varint length, element)`. `load()` validates every byte (magic, size, element ids, run lengths) before it touches the world, so a corrupted share link can't crash anything. Tests feed it truncated and garbage data.

### Performance

Measured with `make bench` (step + render, every element on screen):

| | ticks / second | cell updates / second |
| --- | --- | --- |
| Native, g++ -O3 | ~1,080 | ~97 M |

In the browser the simulation and render take about 1.2 ms of a 16.7 ms frame. The rest of the frame budget goes to the browser itself. One lesson from profiling: a `backdrop-filter` blur on the HUD over a canvas that changes every frame cut the frame rate from 56 to 10 in software-rendered Chrome, so I removed it.

## Build and run

Requirements: a C++20 compiler, Node 22+, and either Emscripten or Docker. The Makefile falls back to the official `emscripten/emsdk` image when `em++` isn't installed.

```bash
make test     # behaviour tests
make asan     # the same tests under AddressSanitizer + UndefinedBehaviorSanitizer
make bench    # throughput
make wasm     # compile the engine to WebAssembly
make dev      # wasm + Vite dev server on http://localhost:5173
make web      # production build in web/dist
```

## Tests

`tests/test_world.cpp` checks behaviour, not implementation:

- **Conservation:** sand is neither created nor destroyed.
- **Physics:** piles form slopes, water levels out, oil floats, and smoke rises and fades.
- **Chemistry:** every reaction in the table above, explosions that chain, and fire spreading across an oil slick.
- **Regressions:** falling streams fill gaps instead of leaving hollow columns.
- **Save/load:** round-trips exactly, rejects wrong sizes, unknown elements and truncated data, and leaves the world untouched when a load fails.
- **Determinism:** two worlds with the same seed match after 300 ticks.
- **Chaos:** 400 random brush strokes of random elements, run for 1,000 ticks under the sanitizers.

CI builds with GCC and Clang, runs everything under ASan/UBSan, compiles to WebAssembly and deploys to GitHub Pages on every push to `main`.

## Screenshots

| Desktop | Mobile |
| --- | --- |
| ![Volcano scene](docs/screenshot.png) | <img src="docs/mobile.png" width="260" alt="Mobile layout"> |

![Forest fire](docs/forest-fire.png)

## License

MIT
