#include "grainfall/world.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <utility>

namespace grainfall {

namespace {

using E = Element;
using K = Kind;

// name, kind, density, flammability, spread, colour, variance
constexpr std::array<ElementInfo, kElementCount> kInfo{{
    {"Empty", K::None, 0, 0, 0, 0x000000, 0},
    {"Wall", K::Static, 255, 0, 0, 0x6b7280, 12},
    {"Sand", K::Powder, 90, 0, 0, 0xe9c46a, 26},
    {"Water", K::Liquid, 50, 0, 6, 0x3b82f6, 10},
    {"Oil", K::Liquid, 40, 70, 3, 0x7c5a2c, 12},
    {"Fire", K::Gas, 3, 0, 0, 0xff8a1f, 0},
    {"Smoke", K::Gas, 1, 0, 0, 0x60646f, 14},
    {"Steam", K::Gas, 2, 0, 0, 0xc7d2fe, 12},
    {"Lava", K::Liquid, 80, 0, 1, 0xff4d00, 0},
    {"Stone", K::Rubble, 120, 0, 0, 0x8b8d94, 22},
    {"Ice", K::Static, 60, 0, 0, 0xa5f3fc, 12},
    {"Snow", K::Powder, 30, 0, 0, 0xf1f5f9, 8},
    {"Plant", K::Static, 60, 40, 0, 0x22c55e, 30},
    {"Wood", K::Static, 70, 10, 0, 0x9a5b2a, 20},
    {"Acid", K::Liquid, 55, 0, 4, 0x9be22d, 12},
    {"Gunpowder", K::Powder, 70, 255, 0, 0x45454f, 20},
    {"Salt", K::Powder, 85, 0, 0, 0xf4f1ea, 12},
    {"Glass", K::Static, 200, 0, 0, 0xbae6fd, 8},
    {"Ember", K::Powder, 60, 0, 0, 0xff6a00, 0},
    {"Clone", K::Static, 255, 0, 0, 0xeab308, 0},
    {"Drain", K::Static, 255, 0, 0, 0x7c3aed, 0},
}};

constexpr std::array<std::pair<int, int>, 4> kNeighbours{{{0, -1}, {1, 0}, {0, 1}, {-1, 0}}};

constexpr bool movable(Kind k) { return k == K::Powder || k == K::Rubble || k == K::Liquid || k == K::Gas; }

// Elements that do something while standing still.
constexpr bool reactive(Element e) {
    switch (e) {
    case E::Fire: case E::Lava: case E::Acid: case E::Water: case E::Ice: case E::Snow:
    case E::Plant: case E::Steam: case E::Clone: case E::Drain: case E::Ember: case E::Wood:
        return true;
    default:
        return false;
    }
}

constexpr std::uint8_t kBurning = 1;

std::uint8_t clampByte(int v) { return static_cast<std::uint8_t>(std::clamp(v, 0, 255)); }

std::uint32_t rgba(int r, int g, int b) {
    return 0xff000000u | (std::uint32_t{clampByte(b)} << 16) | (std::uint32_t{clampByte(g)} << 8) | clampByte(r);
}

std::uint32_t hash(std::uint32_t a, std::uint32_t b, std::uint32_t c) {
    std::uint32_t h = a * 0x8da6b343u ^ b * 0xd8163841u ^ c * 0xcb1ab31fu;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 12;
    return h;
}

} // namespace

const ElementInfo& info(Element e) { return kInfo[static_cast<std::size_t>(e)]; }

World::World(int width, int height, std::uint32_t seed)
    : w_(std::max(1, width)), h_(std::max(1, height)), rng_(seed) {
    const auto n = static_cast<std::size_t>(w_) * static_cast<std::size_t>(h_);
    type_.assign(n, 0);
    shade_.assign(n, 0);
    life_.assign(n, 0);
    extra_.assign(n, 0);
    clock_.assign(n, 0);
}

Element World::get(int x, int y) const { return inside(x, y) ? at(idx(x, y)) : E::Wall; }

void World::set(int x, int y, Element e) {
    if (inside(x, y)) place(idx(x, y), e);
}

void World::place(int i, Element e) {
    type_[i] = static_cast<std::uint8_t>(e);
    shade_[i] = static_cast<std::uint8_t>(rng_.next());
    extra_[i] = 0;
    switch (e) {
    case E::Fire: life_[i] = static_cast<std::uint8_t>(20 + rng_.below(40)); break;
    case E::Smoke: life_[i] = static_cast<std::uint8_t>(40 + rng_.below(80)); break;
    case E::Steam: life_[i] = static_cast<std::uint8_t>(90 + rng_.below(120)); break;
    case E::Ember: life_[i] = static_cast<std::uint8_t>(30 + rng_.below(60)); break;
    default: life_[i] = 0; break;
    }
    clock_[i] = tick_; // a new particle waits for the next tick before moving
}

void World::swap(int a, int b) {
    std::swap(type_[a], type_[b]);
    std::swap(shade_[a], shade_[b]);
    std::swap(life_[a], life_[b]);
    std::swap(extra_[a], extra_[b]);
    clock_[a] = clock_[b] = tick_;
}

bool World::canEnter(Element mover, int target) const {
    const Element t = at(target);
    if (t == E::Empty) return true;
    const ElementInfo& ti = info(t);
    const ElementInfo& mi = info(mover);
    if (mi.kind == K::Gas) return false;
    // Heavier things sink through lighter liquids and gases.
    return (ti.kind == K::Liquid || ti.kind == K::Gas) && mi.density > ti.density;
}

// ------------------------------------------------------------------ movement

void World::updatePowder(int x, int y, bool slides) {
    const int i = idx(x, y);
    const Element e = at(i);
    if (y + 1 >= h_) return;
    const int below = idx(x, y + 1);
    if (!slides) {
        if (canEnter(e, below) && (at(below) == E::Empty || rng_.chance(150))) swap(i, below);
        return;
    }
    if (canEnter(e, below)) {
        // A falling stream jitters sideways now and then, so it fans out and
        // fills gaps instead of falling in perfectly straight columns.
        if (at(below) == E::Empty && rng_.chance(24)) {
            const int d = rng_.coin() ? -1 : 1;
            if (inside(x + d, y + 1) && at(idx(x + d, y + 1)) == E::Empty && at(idx(x + d, y)) == E::Empty) {
                swap(i, idx(x + d, y + 1));
                return;
            }
        }
        // Grains sink more slowly through liquids than through air.
        if (at(below) == E::Empty || rng_.chance(150)) swap(i, below);
        return;
    }
    const int first = rng_.coin() ? -1 : 1;
    for (int d : {first, -first}) {
        const int nx = x + d;
        if (!inside(nx, y + 1)) continue;
        const int diag = idx(nx, y + 1);
        if (canEnter(e, diag) && canEnter(e, idx(nx, y))) {
            swap(i, diag);
            return;
        }
    }
}

void World::updateLiquid(int x, int y) {
    const int i = idx(x, y);
    const Element e = at(i);
    if (e == E::Lava && !rng_.chance(90)) return; // lava is thick and slow
    if (y + 1 < h_) {
        const int below = idx(x, y + 1);
        if (canEnter(e, below)) {
            swap(i, below);
            return;
        }
        const int first = rng_.coin() ? -1 : 1;
        for (int d : {first, -first}) {
            if (inside(x + d, y + 1) && canEnter(e, idx(x + d, y + 1))) {
                swap(i, idx(x + d, y + 1));
                return;
            }
        }
    }
    // Flow sideways, up to `spread` cells, stopping early above a drop.
    const int spread = info(e).spread;
    const int first = rng_.coin() ? -1 : 1;
    for (int d : {first, -first}) {
        int target = -1;
        for (int k = 1; k <= spread; ++k) {
            const int nx = x + d * k;
            if (!inside(nx, y)) break;
            const int n = idx(nx, y);
            const Element t = at(n);
            if (t != E::Empty && info(t).kind != K::Gas) break;
            target = n;
            if (y + 1 < h_ && at(idx(nx, y + 1)) == E::Empty) break;
        }
        if (target >= 0) {
            swap(i, target);
            return;
        }
    }
}

void World::updateGas(int x, int y) {
    const int i = idx(x, y);
    const Element e = at(i);
    if (life_[i] > 0 && --life_[i] == 0) {
        if (e == E::Steam && rng_.chance(110)) place(i, E::Water); // condenses into a droplet
        else place(i, E::Empty);
        return;
    }
    auto canRise = [&](int n) {
        const Element t = at(n);
        return t == E::Empty || (info(t).kind == K::Gas && info(t).density > info(e).density);
    };
    // A little turbulence so smoke billows instead of rising in columns.
    if (rng_.chance(70)) {
        const int d = rng_.coin() ? -1 : 1;
        if (inside(x + d, y) && at(idx(x + d, y)) == E::Empty) {
            swap(i, idx(x + d, y));
            return;
        }
    }
    if (y > 0 && canRise(idx(x, y - 1))) {
        swap(i, idx(x, y - 1));
        return;
    }
    const int first = rng_.coin() ? -1 : 1;
    for (int d : {first, -first}) {
        if (inside(x + d, y - 1) && canRise(idx(x + d, y - 1))) {
            swap(i, idx(x + d, y - 1));
            return;
        }
    }
    for (int d : {first, -first}) {
        if (inside(x + d, y) && at(idx(x + d, y)) == E::Empty) {
            swap(i, idx(x + d, y));
            return;
        }
    }
}

void World::updateFire(int x, int y) {
    const int i = idx(x, y);
    if (life_[i] == 0 || --life_[i] == 0) {
        place(i, rng_.chance(90) ? E::Smoke : E::Empty);
        return;
    }
    // Flames cling to fuel; free flames flicker upwards.
    for (auto [dx, dy] : kNeighbours)
        if (inside(x + dx, y + dy) && info(at(idx(x + dx, y + dy))).flammability) return;
    if (!rng_.chance(140)) return;
    const int d = static_cast<int>(rng_.below(3)) - 1;
    if (inside(x + d, y - 1) && at(idx(x + d, y - 1)) == E::Empty) swap(i, idx(x + d, y - 1));
}

// ----------------------------------------------------------------- chemistry

void World::ignite(int i) {
    const Element t = at(i);
    switch (t) {
    case E::Oil:
        place(i, E::Fire);
        life_[i] = static_cast<std::uint8_t>(life_[i] + 30); // oil burns long
        break;
    case E::Gunpowder:
        explode(i % w_, i / w_, 3 + static_cast<int>(rng_.below(3)));
        break;
    case E::Wood:
    case E::Plant:
        if (!(extra_[i] & kBurning)) {
            extra_[i] |= kBurning;
            life_[i] = static_cast<std::uint8_t>(t == E::Wood ? 90 + rng_.below(140) : 8 + rng_.below(20));
        }
        break;
    default:
        break;
    }
}

void World::explode(int cx, int cy, int radius) {
    for (int dy = -radius; dy <= radius; ++dy) {
        for (int dx = -radius; dx <= radius; ++dx) {
            const int d2 = dx * dx + dy * dy;
            if (d2 > radius * radius || !inside(cx + dx, cy + dy)) continue;
            const int n = idx(cx + dx, cy + dy);
            const Element t = at(n);
            if (t == E::Wall || t == E::Clone || t == E::Drain) continue;
            if (t == E::Gunpowder) { // lit fuse: it blows next tick, so blasts chain through a pile
                extra_[n] |= kBurning;
                continue;
            }
            if (t == E::Water) place(n, E::Steam);
            else if (d2 >= (radius - 1) * (radius - 1) && rng_.chance(60)) place(n, E::Ember);
            else if (rng_.chance(200)) place(n, E::Fire);
            else place(n, E::Empty);
        }
    }
}

void World::react(int x, int y) {
    const int i = idx(x, y);
    const Element e = at(i);

    if (e == E::Gunpowder && (extra_[i] & kBurning)) {
        explode(x, y, 3 + static_cast<int>(rng_.below(3)));
        place(i, E::Fire);
        return;
    }

    // Burning wood and plants: smoulder in place, spreading flames.
    if ((e == E::Wood || e == E::Plant) && (extra_[i] & kBurning)) {
        for (auto [dx, dy] : kNeighbours) {
            if (!inside(x + dx, y + dy)) continue;
            const int n = idx(x + dx, y + dy);
            const Element t = at(n);
            if (t == E::Water) { // doused
                extra_[i] &= static_cast<std::uint8_t>(~kBurning);
                place(n, E::Steam);
                return;
            }
            if (info(t).flammability && rng_.chance(info(t).flammability)) ignite(n);
            if (t == E::Empty && dy <= 0 && rng_.chance(50)) place(n, E::Fire);
        }
        if (life_[i] == 0 || --life_[i] == 0) {
            if (e == E::Wood && rng_.chance(80)) place(i, E::Ember);
            else place(i, rng_.chance(100) ? E::Smoke : E::Empty);
        }
        return;
    }

    for (auto [dx, dy] : kNeighbours) {
        if (!inside(x + dx, y + dy)) continue;
        const int n = idx(x + dx, y + dy);
        const Element t = at(n);
        switch (e) {
        case E::Fire:
        case E::Ember:
            if (t == E::Water) {
                place(i, E::Steam);
                if (rng_.chance(100)) place(n, E::Steam);
                return;
            }
            if ((t == E::Ice || t == E::Snow) && rng_.chance(60)) place(n, E::Water);
            // Open flame catches things more readily than a smouldering neighbour does.
            if (info(t).flammability && rng_.chance(std::max<std::uint32_t>(info(t).flammability, 64))) ignite(n);
            break;
        case E::Lava:
            if (t == E::Water) {
                place(i, E::Stone);
                place(n, E::Steam);
                return;
            }
            if ((t == E::Ice || t == E::Snow) && rng_.chance(120)) place(n, E::Water);
            else if (t == E::Sand && rng_.chance(3)) place(n, E::Glass);
            else if (info(t).flammability && rng_.chance(120)) ignite(n);
            else if (t == E::Empty && dy < 0 && rng_.chance(2)) place(n, E::Fire);
            break;
        case E::Acid: {
            const Kind k = info(t).kind;
            if (t == E::Empty || t == E::Acid || t == E::Wall || t == E::Glass || t == E::Clone || t == E::Drain ||
                k == K::Gas)
                break;
            if (rng_.chance(40)) {
                place(n, rng_.chance(60) ? E::Smoke : E::Empty);
                if (rng_.chance(90)) {
                    place(i, E::Empty); // used up
                    return;
                }
            }
            break;
        }
        case E::Water:
            if (t == E::Salt && rng_.chance(6)) place(n, E::Empty); // dissolves
            break;
        case E::Ice:
            if (t == E::Water && rng_.chance(2)) place(n, E::Ice); // slowly freezes its surroundings
            if (t == E::Salt && rng_.chance(30)) {
                place(i, E::Water);
                return;
            }
            break;
        case E::Snow:
            if ((t == E::Water && rng_.chance(3)) || (t == E::Salt && rng_.chance(30))) {
                place(i, E::Water);
                return;
            }
            break;
        case E::Plant:
            if (t == E::Water && rng_.chance(5)) place(n, E::Plant); // grows by drinking
            break;
        case E::Steam:
            if ((t == E::Ice || t == E::Snow) && rng_.chance(40)) {
                place(i, E::Water);
                return;
            }
            break;
        case E::Clone:
            if (extra_[i] == 0) {
                if (t != E::Empty && t != E::Clone && t != E::Wall && t != E::Drain) extra_[i] = static_cast<std::uint8_t>(t);
            } else if (t == E::Empty && rng_.chance(40)) {
                place(n, static_cast<Element>(extra_[i]));
            }
            break;
        case E::Drain:
            if (movable(info(t).kind)) place(n, E::Empty);
            break;
        default:
            break;
        }
    }

    if (e == E::Ember && (life_[i] == 0 || --life_[i] == 0)) place(i, rng_.chance(80) ? E::Smoke : E::Empty);
}

// ---------------------------------------------------------------------- step

void World::step() {
    ++tick_;
    const bool leftToRight = tick_ & 1; // alternate to avoid a sideways bias
    for (int y = h_ - 1; y >= 0; --y) {
        for (int k = 0; k < w_; ++k) {
            const int x = leftToRight ? k : w_ - 1 - k;
            const int i = idx(x, y);
            if (clock_[i] == tick_) continue; // already moved this tick
            Element e = at(i);
            if (e == E::Empty) continue;
            if (reactive(e) || (extra_[i] & kBurning)) {
                react(x, y);
                if (clock_[i] == tick_ || at(i) != e) continue; // transformed
            }
            switch (info(e).kind) {
            case K::Powder: updatePowder(x, y, true); break;
            case K::Rubble: updatePowder(x, y, false); break;
            case K::Liquid: updateLiquid(x, y); break;
            case K::Gas:
                if (e == E::Fire) updateFire(x, y);
                else updateGas(x, y);
                break;
            default: break;
            }
        }
    }
}

// ------------------------------------------------------------------- editing

void World::paint(int cx, int cy, int radius, Element e, bool replace) {
    radius = std::max(0, radius);
    const Kind k = info(e).kind;
    const bool sprinkle = k == K::Powder || k == K::Rubble || k == K::Gas;
    for (int dy = -radius; dy <= radius; ++dy) {
        for (int dx = -radius; dx <= radius; ++dx) {
            if (dx * dx + dy * dy > radius * radius + radius || !inside(cx + dx, cy + dy)) continue;
            const int i = idx(cx + dx, cy + dy);
            if (e == E::Empty) {
                place(i, E::Empty);
                continue;
            }
            if (!replace && at(i) != E::Empty) continue;
            if (sprinkle && radius > 1 && !rng_.chance(110)) continue;
            place(i, e);
        }
    }
}

void World::paintLine(int x0, int y0, int x1, int y1, int radius, Element e, bool replace) {
    const int dx = std::abs(x1 - x0);
    const int dy = std::abs(y1 - y0);
    const int steps = std::max(dx, dy);
    const int stride = std::max(1, radius / 2);
    for (int s = 0; s <= steps; s += stride) {
        const int x = steps ? x0 + (x1 - x0) * s / steps : x0;
        const int y = steps ? y0 + (y1 - y0) * s / steps : y0;
        paint(x, y, radius, e, replace);
    }
    paint(x1, y1, radius, e, replace);
}

void World::clear() {
    std::fill(type_.begin(), type_.end(), 0);
    std::fill(life_.begin(), life_.end(), 0);
    std::fill(extra_.begin(), extra_.end(), 0);
}

int World::population() const {
    return static_cast<int>(std::count_if(type_.begin(), type_.end(), [](std::uint8_t t) { return t != 0; }));
}

int World::count(Element e) const {
    return static_cast<int>(std::count(type_.begin(), type_.end(), static_cast<std::uint8_t>(e)));
}

// ----------------------------------------------------------------- rendering

void World::render(std::span<std::uint32_t> out) {
    if (out.size() < type_.size()) return;
    const std::uint32_t slow = tick_ / 3;
    for (int y = 0; y < h_; ++y) {
        // Night-sky backdrop, slightly lighter towards the bottom.
        const int bgR = 10 + y * 8 / h_, bgG = 12 + y * 10 / h_, bgB = 24 + y * 14 / h_;
        for (int x = 0; x < w_; ++x) {
            const int i = idx(x, y);
            const Element e = at(i);
            if (e == E::Empty) {
                out[i] = rgba(bgR, bgG, bgB);
                continue;
            }
            const ElementInfo& el = info(e);
            int r = (el.color >> 16) & 0xff, g = (el.color >> 8) & 0xff, b = el.color & 0xff;
            const int shade = ((shade_[i] - 128) * el.variance) >> 7;
            r += shade;
            g += shade;
            b += shade;
            const std::uint32_t h = hash(static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(y), slow);
            switch (e) {
            case E::Fire: {
                const int heat = std::min<int>(life_[i] * 4, 180);
                r = 255;
                g = 60 + heat + static_cast<int>(h & 31);
                b = heat > 140 ? 90 : 10;
                break;
            }
            case E::Ember:
                r = 255;
                g = 70 + static_cast<int>(h & 63);
                b = 0;
                break;
            case E::Lava:
                r = 255;
                g = 50 + static_cast<int>(h & 63);
                b = static_cast<int>(h >> 8 & 15);
                break;
            case E::Water:
                b += static_cast<int>(h & 15);
                g += static_cast<int>(h >> 4 & 7);
                break;
            case E::Glass: // see-through
                r = (r + 2 * bgR) / 3 + 30;
                g = (g + 2 * bgG) / 3 + 40;
                b = (b + 2 * bgB) / 3 + 50;
                break;
            case E::Smoke:
            case E::Steam: { // fade out as they dissipate
                const int a = std::min<int>(life_[i] * 3, 200) + 55;
                r = (r * a + bgR * (255 - a)) / 255;
                g = (g * a + bgG * (255 - a)) / 255;
                b = (b * a + bgB * (255 - a)) / 255;
                break;
            }
            case E::Clone:
            case E::Drain:
                if (((x + y) >> 1) & 1) {
                    r -= 40;
                    g -= 40;
                    b -= 40;
                }
                break;
            default:
                break;
            }
            if (extra_[i] & kBurning && (e == E::Wood || e == E::Plant)) {
                r = (r + 255) / 2;
                g = (g + 80 + static_cast<int>(h & 63)) / 2;
                b /= 3;
            }
            out[i] = rgba(r, g, b);
        }
    }
}

// --------------------------------------------------------------- persistence
//
// Format: "GF" 1 | width u16 | height u16 | runs of (length varint, element u8)

std::vector<std::uint8_t> World::save() const {
    std::vector<std::uint8_t> out{'G', 'F', 1};
    auto u16 = [&](int v) {
        out.push_back(static_cast<std::uint8_t>(v & 0xff));
        out.push_back(static_cast<std::uint8_t>(v >> 8 & 0xff));
    };
    u16(w_);
    u16(h_);
    std::size_t i = 0;
    while (i < type_.size()) {
        std::size_t j = i;
        while (j < type_.size() && type_[j] == type_[i]) ++j;
        std::size_t run = j - i;
        while (run >= 0x80) {
            out.push_back(static_cast<std::uint8_t>(run & 0x7f) | 0x80);
            run >>= 7;
        }
        out.push_back(static_cast<std::uint8_t>(run));
        out.push_back(type_[i]);
        i = j;
    }
    return out;
}

bool World::load(std::span<const std::uint8_t> data) {
    if (data.size() < 7 || data[0] != 'G' || data[1] != 'F' || data[2] != 1) return false;
    const int w = data[3] | data[4] << 8;
    const int h = data[5] | data[6] << 8;
    if (w != w_ || h != h_) return false;
    std::vector<std::uint8_t> cells;
    cells.reserve(type_.size());
    std::size_t p = 7;
    while (p < data.size()) {
        std::size_t run = 0;
        int shift = 0;
        while (true) {
            if (p >= data.size() || shift > 28) return false;
            const std::uint8_t b = data[p++];
            run |= static_cast<std::size_t>(b & 0x7f) << shift;
            if (!(b & 0x80)) break;
            shift += 7;
        }
        if (p >= data.size()) return false;
        const std::uint8_t t = data[p++];
        if (t >= kElementCount || run == 0 || cells.size() + run > type_.size()) return false;
        cells.insert(cells.end(), run, t);
    }
    if (cells.size() != type_.size()) return false;
    for (std::size_t i = 0; i < cells.size(); ++i) place(static_cast<int>(i), static_cast<Element>(cells[i]));
    return true;
}

} // namespace grainfall
