// Grainfall: a falling-sand simulation.
//
// The world is a grid of cells. Every cell holds one element (sand, water,
// fire...) plus a few bytes of per-cell state. Each tick walks the grid once,
// moving particles according to their kind (powder, liquid, gas...) and
// running chemistry between neighbours (lava + water -> stone + steam).
//
// The engine has no dependencies and no I/O: the same code runs natively
// (tests, benchmarks) and in the browser through WebAssembly.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace grainfall {

enum class Element : std::uint8_t {
    Empty,
    Wall,
    Sand,
    Water,
    Oil,
    Fire,
    Smoke,
    Steam,
    Lava,
    Stone,
    Ice,
    Snow,
    Plant,
    Wood,
    Acid,
    Gunpowder,
    Salt,
    Glass,
    Ember,
    Clone,
    Drain,
    Count,
};

constexpr int kElementCount = static_cast<int>(Element::Count);

/// How an element moves.
enum class Kind : std::uint8_t {
    None,    // empty space
    Static,  // never moves (walls, wood, plants...)
    Powder,  // falls and piles up into slopes
    Rubble,  // falls straight down, never slides
    Liquid,  // falls, then spreads sideways
    Gas,     // rises and drifts
};

struct ElementInfo {
    std::string_view name;
    Kind kind;
    std::uint8_t density;      // heavier sinks below lighter liquids and gases
    std::uint8_t flammability; // chance out of 255 per tick to catch fire next to a flame
    std::uint8_t spread;       // how far a liquid flows sideways per tick
    std::uint32_t color;       // 0xRRGGBB
    std::uint8_t variance;     // how much individual grains differ in brightness
};

const ElementInfo& info(Element e);

/// Small, fast, deterministic random numbers (xorshift32).
class Rng {
public:
    explicit Rng(std::uint32_t seed = 0x9e3779b9u) : state_(seed ? seed : 1) {}
    std::uint32_t next() {
        std::uint32_t x = state_;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        return state_ = x;
    }
    /// Uniform in [0, n).
    std::uint32_t below(std::uint32_t n) { return static_cast<std::uint32_t>((std::uint64_t{next()} * n) >> 32); }
    /// True with probability p/256.
    bool chance(std::uint32_t p) { return (next() & 0xff) < p; }
    bool coin() { return next() & 0x80000000u; }

private:
    std::uint32_t state_;
};

class World {
public:
    World(int width, int height, std::uint32_t seed = 1);

    int width() const { return w_; }
    int height() const { return h_; }
    std::uint64_t ticks() const { return tick_; }

    /// Advances the simulation by one tick.
    void step();

    Element get(int x, int y) const;
    /// Places a single fresh particle (with random shade and lifetime).
    void set(int x, int y, Element e);

    /// Paints a filled circle. Powders are sprinkled rather than packed so
    /// they look natural. Unless `replace` is set, only empty cells are
    /// painted; Element::Empty always erases.
    void paint(int cx, int cy, int radius, Element e, bool replace = false);
    /// Paints circles along a line, so fast mouse moves leave no gaps.
    void paintLine(int x0, int y0, int x1, int y1, int radius, Element e, bool replace = false);

    void clear();
    /// Number of non-empty cells.
    int population() const;
    int count(Element e) const;

    /// Renders the world as RGBA pixels (one per cell, row by row).
    void render(std::span<std::uint32_t> rgba);

    /// Compact binary snapshot (run-length encoded element ids).
    std::vector<std::uint8_t> save() const;
    /// Restores a snapshot made by save(). Returns false (and leaves the
    /// world untouched) if the data is invalid or for another world size.
    bool load(std::span<const std::uint8_t> data);

    /// Built-in example scenes.
    static constexpr int kSceneCount = 5;
    static std::string_view sceneName(int id);
    void loadScene(int id);

private:
    int idx(int x, int y) const { return y * w_ + x; }
    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < w_ && y < h_; }
    Element at(int i) const { return static_cast<Element>(type_[i]); }

    void swap(int a, int b);
    void place(int i, Element e);
    bool canEnter(Element mover, int target) const;

    void updatePowder(int x, int y, bool slides);
    void updateLiquid(int x, int y);
    void updateGas(int x, int y);
    void updateFire(int x, int y);
    void react(int x, int y);
    void ignite(int i);
    void explode(int cx, int cy, int radius);

    int w_, h_;
    std::vector<std::uint8_t> type_;
    std::vector<std::uint8_t> shade_;  // per-grain colour variation
    std::vector<std::uint8_t> life_;   // remaining lifetime / burn timer
    std::vector<std::uint8_t> extra_;  // element-specific: burning flag, clone source
    std::vector<std::uint32_t> clock_; // tick in which the cell last moved
    std::uint32_t tick_ = 0;
    Rng rng_;
};

} // namespace grainfall
