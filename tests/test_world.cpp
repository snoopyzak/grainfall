// Behaviour tests for the simulation. A tiny self-contained harness keeps the
// project free of dependencies.
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "grainfall/world.hpp"

using grainfall::Element;
using grainfall::World;
using E = Element;

namespace {

int failures = 0;
int checks = 0;
std::vector<std::pair<std::string, std::function<void()>>>& registry() {
    static std::vector<std::pair<std::string, std::function<void()>>> r;
    return r;
}
struct Register {
    Register(const char* name, std::function<void()> fn) { registry().emplace_back(name, std::move(fn)); }
};

#define TEST(name)                                     \
    static void name();                                \
    static Register reg_##name(#name, name);           \
    static void name()

#define CHECK(cond)                                                                \
    do {                                                                           \
        ++checks;                                                                  \
        if (!(cond)) {                                                             \
            ++failures;                                                            \
            std::printf("    %s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #cond); \
        }                                                                          \
    } while (0)

void run(World& w, int ticks) {
    for (int i = 0; i < ticks; ++i) w.step();
}

/// Highest row (smallest y) that contains `e`, or -1.
int topOf(const World& w, Element e) {
    for (int y = 0; y < w.height(); ++y)
        for (int x = 0; x < w.width(); ++x)
            if (w.get(x, y) == e) return y;
    return -1;
}

} // namespace

TEST(sand_falls_and_is_conserved) {
    World w(40, 40);
    w.paint(20, 5, 4, E::Sand, true);
    const int n = w.count(E::Sand);
    CHECK(n > 20);
    run(w, 200);
    CHECK(w.count(E::Sand) == n);       // nothing created or destroyed
    CHECK(w.get(20, 39) == E::Sand);    // reached the floor
    CHECK(topOf(w, E::Sand) > 25);      // and settled into a pile
}

TEST(sand_forms_a_slope_not_a_column) {
    World w(61, 40);
    for (int i = 0; i < 300; ++i) {
        w.set(30, 0, E::Sand);
        w.step();
    }
    run(w, 200);
    CHECK(w.get(20, 39) == E::Sand); // spread out sideways
    CHECK(w.get(40, 39) == E::Sand);
}

TEST(falling_streams_fill_gaps) {
    // Regression: grains beside an empty column used to fall straight down
    // forever, leaving a permanent one-cell-wide hole.
    World w(400, 225, 3);
    w.loadScene(2); // hourglass
    run(w, 300);
    int hollow = 0;
    for (int y = 85; y < 100; ++y)
        for (int x = 190; x < 210; ++x) hollow += w.get(x, y) == E::Empty;
    CHECK(hollow < 15);
}

TEST(stone_rubble_falls_straight_down) {
    World w(20, 20);
    w.set(5, 0, E::Stone);
    w.set(5, 1, E::Stone);
    run(w, 60);
    CHECK(w.get(5, 19) == E::Stone);
    CHECK(w.get(5, 18) == E::Stone); // stacked, did not slide
}

TEST(water_spreads_out_flat) {
    World w(60, 20);
    w.paint(30, 3, 3, E::Water, true);
    const int n = w.count(E::Water);
    run(w, 400);
    CHECK(w.count(E::Water) == n);
    CHECK(topOf(w, E::Water) >= 19); // a single-cell-deep puddle covers the floor
}

TEST(oil_floats_on_water_and_sand_sinks) {
    World w(30, 30);
    for (int y = 20; y < 30; ++y)
        for (int x = 0; x < 30; ++x) w.set(x, y, E::Water);
    for (int x = 0; x < 30; ++x) w.set(x, 10, E::Oil);
    w.set(15, 5, E::Sand);
    run(w, 400);
    CHECK(w.get(15, 29) == E::Sand);
    CHECK(topOf(w, E::Oil) < topOf(w, E::Water));
    int oilBelowWater = 0;
    for (int x = 0; x < 30; ++x)
        for (int y = 25; y < 30; ++y) oilBelowWater += w.get(x, y) == E::Oil;
    CHECK(oilBelowWater == 0);
}

TEST(smoke_rises_and_fades) {
    World w(20, 60);
    w.set(10, 58, E::Smoke);
    run(w, 25);
    CHECK(topOf(w, E::Smoke) < 50);
    run(w, 300);
    CHECK(w.count(E::Smoke) == 0);
}

TEST(lava_meets_water_makes_stone_and_steam) {
    World w(20, 20);
    for (int x = 0; x < 20; ++x) {
        w.set(x, 19, E::Water);
        w.set(x, 18, E::Lava);
    }
    run(w, 5);
    CHECK(w.count(E::Stone) > 0);
    CHECK(w.count(E::Steam) > 0);
}

TEST(fire_burns_wood_down) {
    World w(20, 20);
    for (int y = 5; y < 20; ++y) w.set(10, y, E::Wood);
    const int wood = w.count(E::Wood);
    w.set(10, 4, E::Fire);
    w.set(9, 19, E::Fire);
    run(w, 1500);
    CHECK(w.count(E::Wood) < wood / 2);
}

TEST(fire_spreads_across_an_oil_slick) {
    World w(60, 30, 4);
    for (int x = 0; x < 60; ++x) {
        w.set(x, 29, E::Water);
        w.set(x, 28, E::Water);
        w.set(x, 27, E::Oil);
        w.set(x, 26, E::Oil);
    }
    w.paint(30, 24, 3, E::Fire, false);
    run(w, 400);
    CHECK(w.count(E::Oil) < 60); // most of the slick burned off
    CHECK(w.count(E::Water) > 0);
}

TEST(water_puts_out_fire) {
    World w(10, 10);
    w.set(5, 9, E::Fire);
    w.set(5, 8, E::Water);
    run(w, 3);
    CHECK(w.count(E::Fire) == 0);
    CHECK(w.count(E::Steam) > 0);
}

TEST(gunpowder_explodes) {
    World w(40, 40);
    w.paint(20, 35, 4, E::Gunpowder, true);
    run(w, 10); // let the pile settle
    const int top = topOf(w, E::Gunpowder);
    w.set(20, top - 1, E::Fire);
    run(w, 30);
    CHECK(w.count(E::Gunpowder) == 0);
}

TEST(acid_dissolves_things_but_not_glass) {
    World w(20, 20);
    for (int x = 0; x < 20; ++x) w.set(x, 19, E::Glass);
    for (int x = 0; x < 20; ++x) w.set(x, 18, E::Stone);
    w.paint(10, 5, 3, E::Acid, true);
    run(w, 400);
    CHECK(w.count(E::Stone) < 20);
    CHECK(w.count(E::Glass) == 20);
}

TEST(plants_grow_into_water) {
    World w(20, 20);
    for (int x = 0; x < 20; ++x) w.set(x, 19, E::Water);
    w.set(0, 18, E::Plant);
    run(w, 600);
    CHECK(w.count(E::Plant) > 3);
}

TEST(ice_melts_near_fire_and_salt) {
    World w(20, 20);
    w.set(5, 19, E::Ice);
    w.set(5, 18, E::Lava);
    w.set(15, 19, E::Ice);
    w.set(15, 18, E::Salt);
    run(w, 100);
    CHECK(w.count(E::Ice) == 0);
}

TEST(clone_copies_what_touches_it_and_drain_removes) {
    World w(30, 30);
    w.set(5, 5, E::Clone);
    w.set(5, 4, E::Sand);
    w.set(20, 29, E::Drain);
    run(w, 200);
    CHECK(w.count(E::Sand) > 20);
    World d(10, 10);
    d.set(5, 9, E::Drain);
    d.set(5, 2, E::Water);
    run(d, 50);
    CHECK(d.count(E::Water) == 0);
    CHECK(d.count(E::Drain) == 1);
}

TEST(eraser_and_replace) {
    World w(20, 20);
    w.paint(10, 10, 3, E::Wall, true);
    const int walls = w.count(E::Wall);
    w.paint(10, 10, 3, E::Sand, false); // only fills empty cells
    CHECK(w.count(E::Wall) == walls);
    w.paint(10, 10, 1, E::Empty);
    CHECK(w.get(10, 10) == E::Empty);
}

TEST(save_and_load_round_trip) {
    World a(64, 48, 7);
    a.loadScene(1);
    run(a, 50);
    const auto bytes = a.save();
    CHECK(bytes.size() < 64 * 48 / 4); // run-length encoding pays off
    World b(64, 48, 99);
    CHECK(b.load(bytes));
    for (int y = 0; y < 48; ++y)
        for (int x = 0; x < 64; ++x) CHECK(a.get(x, y) == b.get(x, y));
}

TEST(load_rejects_bad_data) {
    World w(10, 10);
    w.set(1, 1, E::Sand);
    auto good = w.save();
    World other(12, 10);
    CHECK(!other.load(good)); // wrong size
    auto bad = good;
    bad.back() = 200; // unknown element
    CHECK(!w.load(bad));
    bad = good;
    bad.resize(bad.size() - 2); // truncated
    CHECK(!w.load(bad));
    CHECK(!w.load(std::vector<std::uint8_t>{'X', 'Y'}));
    CHECK(w.get(1, 1) == E::Sand); // untouched after failures
}

TEST(same_seed_same_result) {
    World a(50, 40, 123), b(50, 40, 123);
    a.loadScene(3);
    b.loadScene(3);
    a.paint(5, 30, 3, E::Fire, true);
    b.paint(5, 30, 3, E::Fire, true);
    run(a, 300);
    run(b, 300);
    CHECK(a.save() == b.save());
}

TEST(every_scene_runs_and_every_element_survives_chaos) {
    for (int s = 0; s < World::kSceneCount; ++s) {
        World w(120, 80, static_cast<std::uint32_t>(s + 1));
        w.loadScene(s);
        CHECK(!World::sceneName(s).empty());
        run(w, 100);
    }
    // Random soup of everything: must never crash or read out of bounds.
    World w(80, 60, 42);
    grainfall::Rng r(5);
    for (int i = 0; i < 400; ++i)
        w.paint(static_cast<int>(r.below(80)), static_cast<int>(r.below(60)), static_cast<int>(r.below(4)),
                static_cast<Element>(r.below(grainfall::kElementCount)), true);
    run(w, 1000);
    std::vector<std::uint32_t> px(80 * 60);
    w.render(px);
    CHECK(px[0] >> 24 == 0xff);
}

int main() {
    for (auto& [name, fn] : registry()) {
        const int before = failures;
        fn();
        std::printf("%s %s\n", failures == before ? "PASS" : "FAIL", name.c_str());
    }
    std::printf("\n%zu tests, %d checks, %d failures\n", registry().size(), checks, failures);
    return failures ? 1 : 0;
}
