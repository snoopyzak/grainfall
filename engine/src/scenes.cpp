// Built-in example scenes, drawn procedurally so they fit any world size.
#include <algorithm>
#include <cmath>

#include "grainfall/world.hpp"

namespace grainfall {

namespace {

using E = Element;

struct Pen {
    World& w;

    void rect(int x0, int y0, int x1, int y1, E e) {
        for (int y = std::min(y0, y1); y <= std::max(y0, y1); ++y)
            for (int x = std::min(x0, x1); x <= std::max(x0, x1); ++x) w.set(x, y, e);
    }
    void disc(int cx, int cy, int r, E e) {
        for (int y = -r; y <= r; ++y)
            for (int x = -r; x <= r; ++x)
                if (x * x + y * y <= r * r) w.set(cx + x, cy + y, e);
    }
    void line(int x0, int y0, int x1, int y1, int thickness, E e) {
        const int steps = std::max(std::abs(x1 - x0), std::abs(y1 - y0));
        for (int s = 0; s <= steps; ++s) {
            const int x = steps ? x0 + (x1 - x0) * s / steps : x0;
            const int y = steps ? y0 + (y1 - y0) * s / steps : y0;
            rect(x, y, x + thickness - 1, y + thickness - 1, e);
        }
    }
};

} // namespace

std::string_view World::sceneName(int id) {
    switch (id) {
    case 0: return "Blank canvas";
    case 1: return "Volcano";
    case 2: return "Hourglass";
    case 3: return "Forest";
    case 4: return "Waterworks";
    default: return "";
    }
}

void World::loadScene(int id) {
    clear();
    Pen p{*this};
    const int W = w_, H = h_;
    const int ground = H - 1 - H / 14;

    switch (id) {
    case 1: { // A mountain with a lava chamber, next to a lake and a meadow.
        p.rect(0, ground, W - 1, H - 1, E::Stone);
        const int cx = W / 2, top = H / 4, half = W / 4;
        for (int y = top; y < ground; ++y) {
            const int span = half * (y - top) / (ground - top);
            p.rect(cx - span, y, cx + span, y, E::Stone);
        }
        p.disc(cx, ground - (ground - top) / 4, (ground - top) / 5, E::Lava);
        p.rect(cx - 2, top + 4, cx + 2, ground - (ground - top) / 4, E::Lava);
        p.rect(cx - half / 3, top - 2, cx + half / 3, top + 3, E::Snow);
        p.rect(4, ground - H / 7, cx - half - 2, ground - 1, E::Water);
        for (int x = cx + half + 6; x < W - 6; x += 9) p.rect(x, ground - 6, x + 1, ground - 1, E::Plant);
        p.rect(cx + half + 2, ground - 2, W - 3, ground - 1, E::Water);
        break;
    }
    case 2: { // Glass hourglass full of sand.
        const int cx = W / 2, top = H / 10, bottom = H - H / 10, mid = (top + bottom) / 2;
        const int half = std::min(W / 5, (bottom - top) / 2);
        p.line(cx - half, top, cx + half, top, 2, E::Glass);
        p.line(cx - half, bottom, cx + half, bottom, 2, E::Glass);
        p.line(cx - half, top, cx - 2, mid, 2, E::Glass);
        p.line(cx + half, top, cx + 3, mid, 2, E::Glass);
        p.line(cx - 2, mid, cx - half, bottom, 2, E::Glass);
        p.line(cx + 3, mid, cx + half, bottom, 2, E::Glass);
        for (int y = top + 3; y < mid - 4; ++y) {
            const int span = half * (mid - y) / (mid - top) - 4;
            if (span > 0) p.rect(cx - span, y, cx + span, y, E::Sand);
        }
        break;
    }
    case 3: { // Trees, grass, an oil spill and a powder keg. Bring fire.
        p.rect(0, ground, W - 1, H - 1, E::Sand);
        p.rect(0, ground - 1, W - 1, ground - 1, E::Plant);
        for (int x = W / 10; x < W - W / 10; x += W / 7) {
            const int h = H / 4 + (x * 7 % (H / 6));
            p.rect(x - 1, ground - h, x + 1, ground - 1, E::Wood);
            p.disc(x, ground - h, H / 12, E::Plant);
        }
        p.rect(W / 2 - 18, ground - 2, W / 2 + 18, ground - 2, E::Oil);
        p.rect(W - W / 12 - 4, ground - 10, W - W / 12 + 4, ground - 1, E::Gunpowder);
        break;
    }
    case 4: { // Clone spouts pour water and sand over ramps into a drain.
        p.rect(W / 6, 6, W / 6 + 4, 9, E::Clone);
        set(W / 6 + 2, 5, E::Water); // the clone learns what touches it
        p.rect(W / 2, 6, W / 2 + 4, 9, E::Clone);
        set(W / 2 + 2, 5, E::Sand);
        p.line(W / 10, H / 3, W / 3, H / 3 + H / 10, 2, E::Wood);
        p.line(W / 2 + W / 8, H / 3, W / 3 + 10, H / 2 + 4, 2, E::Wood);
        p.line(W / 10, H / 2 + H / 8, W / 2, H / 2 + H / 5, 2, E::Wall);
        p.rect(W / 2 + 10, ground - H / 6, W / 2 + W / 8, ground - 1, E::Ice);
        p.rect(0, H - 3, W - 1, H - 1, E::Wall);
        p.rect(W - W / 5, H - 4, W - 6, H - 4, E::Drain);
        p.rect(W - W / 4, H / 5, W - W / 4 + 8, H / 5 + 4, E::Salt);
        break;
    }
    default:
        break;
    }
}

} // namespace grainfall
