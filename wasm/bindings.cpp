// C ABI for the browser. Plain exported functions keep the WebAssembly
// module small (no embind); JavaScript reads pixels and snapshots straight
// out of linear memory.
#include <emscripten/emscripten.h>

#include <memory>
#include <vector>

#include "grainfall/world.hpp"

using grainfall::Element;
using grainfall::World;

namespace {
std::unique_ptr<World> world;
std::vector<std::uint32_t> pixels;
std::vector<std::uint8_t> snapshot; // last save(), or a buffer JS writes into for load()
} // namespace

extern "C" {

EMSCRIPTEN_KEEPALIVE void gf_init(int width, int height, unsigned seed) {
    world = std::make_unique<World>(width, height, seed);
    pixels.assign(static_cast<std::size_t>(width) * height, 0);
}

EMSCRIPTEN_KEEPALIVE void gf_step(int times) {
    for (int i = 0; i < times; ++i) world->step();
}

EMSCRIPTEN_KEEPALIVE std::uint32_t* gf_render() {
    world->render(pixels);
    return pixels.data();
}

EMSCRIPTEN_KEEPALIVE void gf_paint(int x0, int y0, int x1, int y1, int radius, int element, int replace) {
    if (element < 0 || element >= grainfall::kElementCount) return;
    world->paintLine(x0, y0, x1, y1, radius, static_cast<Element>(element), replace != 0);
}

EMSCRIPTEN_KEEPALIVE int gf_get(int x, int y) { return static_cast<int>(world->get(x, y)); }
EMSCRIPTEN_KEEPALIVE void gf_clear() { world->clear(); }
EMSCRIPTEN_KEEPALIVE int gf_population() { return world->population(); }
EMSCRIPTEN_KEEPALIVE void gf_scene(int id) { world->loadScene(id); }
EMSCRIPTEN_KEEPALIVE int gf_scene_count() { return World::kSceneCount; }
EMSCRIPTEN_KEEPALIVE const char* gf_scene_name(int id) { return World::sceneName(id).data(); }

EMSCRIPTEN_KEEPALIVE int gf_element_count() { return grainfall::kElementCount; }
EMSCRIPTEN_KEEPALIVE const char* gf_element_name(int e) { return grainfall::info(static_cast<Element>(e)).name.data(); }
EMSCRIPTEN_KEEPALIVE unsigned gf_element_color(int e) { return grainfall::info(static_cast<Element>(e)).color; }

/// Saves the world; returns the size. The bytes are at gf_buffer().
EMSCRIPTEN_KEEPALIVE int gf_save() {
    snapshot = world->save();
    return static_cast<int>(snapshot.size());
}

/// Makes room for `size` bytes that JavaScript then writes at gf_buffer().
EMSCRIPTEN_KEEPALIVE std::uint8_t* gf_reserve(int size) {
    snapshot.assign(static_cast<std::size_t>(size), 0);
    return snapshot.data();
}

EMSCRIPTEN_KEEPALIVE std::uint8_t* gf_buffer() { return snapshot.data(); }

EMSCRIPTEN_KEEPALIVE int gf_load() { return world->load(snapshot) ? 1 : 0; }

} // extern "C"
