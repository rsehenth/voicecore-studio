// SPDX-License-Identifier: AGPL-3.0-only
#include "engine/Engine.h"
#include "routing/RateReader.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <vector>

using namespace voicecore;

int main() {
    using Clock = std::chrono::steady_clock;
    AudioRing capture, monitor;
    RateReader input(capture, 44100, 48000, 600), local(monitor, 48000, 48000, 600);
    Engine engine;
    std::array<float, 600> source{};
    std::array<float, 256> block{}, output{};
    for (unsigned i = 0; i < source.size(); ++i)
        source[i] = 0.3f * std::sin(float(i) * 0.1f);
    capture.push(source);
    monitor.push(source);
    constexpr unsigned warmup = 2000, samples = 50000;
    std::vector<double> times;
    times.reserve(samples);
    unsigned remainder = 0;
    for (unsigned i = 0; i < warmup + samples; ++i) {
        remainder += 256 * 44100;
        const auto frames = remainder / 48000;
        remainder %= 48000;
        const auto begin = Clock::now();
        input.dropped(frames - capture.push(std::span(source).first(frames)));
        input.read(block);
        engine.process(block, i % 600 < 4);
        local.dropped(256 - monitor.push(block));
        local.read(output);
        const auto end = Clock::now();
        if (i >= warmup)
            times.push_back(std::chrono::duration<double, std::micro>(end - begin).count());
    }
    std::ranges::sort(times);
    std::cout << "blocks=" << samples << " frames=256 path=44100-48000+monitor"
              << " p50_us=" << times[samples / 2 - 1]
              << " p95_us=" << times[samples * 95 / 100 - 1]
              << " p99_us=" << times[samples * 99 / 100 - 1] << " max_us=" << times.back()
              << " underruns=" << input.stats.underflows + local.stats.underflows
              << " overruns=" << input.stats.overflows + local.stats.overflows << '\n';
}
