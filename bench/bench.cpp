// Simulation throughput on a busy world.
#include <chrono>
#include <cstdio>

#include "grainfall/world.hpp"

using grainfall::Element;

int main() {
    constexpr int W = 400, H = 225, TICKS = 2000;
    grainfall::World w(W, H, 1);
    w.loadScene(1);
    grainfall::Rng r(9);
    for (int i = 0; i < 300; ++i)
        w.paint(static_cast<int>(r.below(W)), static_cast<int>(r.below(H / 2)), 4,
                static_cast<Element>(1 + r.below(grainfall::kElementCount - 1)), false);
    std::vector<std::uint32_t> px(W * H);
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < TICKS; ++i) {
        w.step();
        w.render(px);
    }
    const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("%dx%d world, %d particles: %.0f ticks/s (step + render), %.1f M cell updates/s\n", W, H,
                w.population(), TICKS / s, TICKS * double(W) * H / s / 1e6);
}
