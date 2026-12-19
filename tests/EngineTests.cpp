// SPDX-License-Identifier: AGPL-3.0-only
#include "engine/Engine.h"
#include "routing/RateReader.h"
#include "wasapi/Stream.h"
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <numbers>
#include <string_view>
#include <thread>

using namespace voicecore;

void check(bool condition, const char* detail) {
    if (!condition) {
        std::cerr << detail << '\n';
        std::exit(1);
    }
}

void signal() {
    Engine engine;
    std::array<float, 256> block{};
    block.fill(0.25f);
    engine.process(block, false);
    check(block.front() > 0 && block.front() < 0.002f && block.back() == 0.25f, "start ramp");
    block.fill(-0.25f);
    engine.process(block, false);
    check(std::ranges::all_of(block, [](float v) { return v == -0.25f; }), "exact dry path");
    check(engine.input.peak == 0.25f && engine.output.rms == 0.25f, "meter calibration");
    block.fill(0.25f);
    engine.process(block, true);
    check(block.front() > 0.24f && block.front() < 0.25f && block.back() == 0, "mute endpoint");
    for (unsigned i = 1; i < block.size(); ++i)
        check(block[i] <= block[i - 1] && block[i - 1] - block[i] < 0.0011f, "mute continuity");

    for (const auto bits : {16u, 24u, 32u}) {
        PcmFormat stereo{2, bits / 8, bits, false, {true, true}};
        BYTE packed[8]{};
        for (float value : {-1.0f, -0.375f, 0.0f, 0.25f, 0.999f, 1.25f}) {
            stereo.writeMono(packed, value);
            check(std::abs(stereo.readMono(packed, 1) - std::clamp(value, -1.0f, 1.0f)) < 0.00004f
                  && stereo.readMono(packed, 1) == stereo.readMono(packed, 2), "PCM/stereo");
        }
        stereo.encode(packed, 0.5f);
        stereo.encode(packed + stereo.bytes, -0.5f);
        check(stereo.readMono(packed, 0) == 0 && stereo.readMono(packed, 2) == -0.5f, "stereo phase/channel");
    }
    PcmFormat surround{6, 4, 32, true, {true, true}};
    BYTE packed[24]{};
    surround.writeMono(packed, 0.5f);
    check(surround.readMono(packed, 2) == 0.5f && surround.readMono(packed, 4) == 0.0f, "surround routing");
    surround.encode(packed, std::numeric_limits<float>::infinity());
    check(surround.readMono(packed, 1) == 0.0f, "nonfinite PCM");

    for (const auto [sourceRate, outputRate] : {std::pair{44100, 48000}, std::pair{48000, 44100}}) {
        AudioRing ring;
        RateReader reader(ring, sourceRate, outputRate);
        constexpr double tone = 1000.0, amplitude = 0.4;
        std::array<float, 8192> samples{};
        std::array<float, 4800> converted{};
        const auto sourcePhase = 2.0 * std::numbers::pi * tone / sourceRate;
        const auto outputPhase = 2.0 * std::numbers::pi * tone / outputRate;
        for (unsigned i = 0; i < samples.size(); ++i)
            samples[i] = static_cast<float>(amplitude * std::sin(sourcePhase * i));
        ring.push(samples);
        auto output = std::span(converted).first(outputRate / 10);
        reader.read(output);
        double cosine = 0, sine = 0;
        for (unsigned i = 0; i < output.size(); ++i) {
            cosine += output[i] * std::cos(outputPhase * i);
            sine += output[i] * std::sin(outputPhase * i);
        }
        const double measured = 2.0 * std::hypot(cosine, sine) / double(output.size());
        check(std::abs(measured - amplitude) < 0.002 && reader.stats.underflows == 0,
              "sample rate conversion altered a 1 kHz voice-band tone");
    }
}

void routing() {
    Catalog catalog;
    catalog.endpoints = {{L"mic", L"Microfone", {}, {}, eCapture},
                         {L"in", L"CABLE Output", {}, {}, eCapture, identifyVirtual(L"CABLE Output")},
                         {L"cable", L"CABLE Input", {}, {}, eRender, identifyVirtual(L"CABLE Input")},
                         {L"head", L"Fone", {}, {}, eRender}};
    check(routeError(catalog, {L"in", L"cable", {}}), "virtual loop allowed");
    check(routeError(catalog, {L"mic", L"cable", L"cable"}), "duplicate route allowed");
    check(!routeError(catalog, {L"mic", L"cable", L"head"}), "legitimate route blocked");
    catalog.endpoints.pop_back();
    check(routeError(catalog, {L"mic", L"cable", L"head"}), "missing monitor");
    check(routeError(catalog, {L"mic", L"head", {}}), "missing route silently changed");
    catalog.endpoints.push_back({L"head", L"Fone renomeado", {}, {}, eRender});
    check(!routeError(catalog, {L"mic", L"head", {}}), "stable ID recovery");
    check(nearestPeriod(256, 48, 96, 480, 480) == 240 &&
          nearestPeriod(64, 4, 96, 480, 480) == 96 &&
          nearestPeriod(512, 4, 48, 480, 480) == 480, "period alignment");

    AudioRing ring;
    RateReader reader(ring, 48000, 48000, 512);
    std::array<float, 256> out{}, in{};
    in.fill(0.4f);
    std::array<float, 32768> overload{};
    overload.fill(0.4f);
    check(ring.push(overload) == overload.size() && ring.push(in) == 0, "bounded overflow");
    reader.dropped(static_cast<unsigned>(in.size()));
    reader.read(out);
    check(reader.stats.overflows == 1 && reader.stats.discarded >= overload.size() - 512,
          "overflow realignment");
    for (unsigned i = 0; i < 4; ++i) {
        ring.push(in);
        reader.read(out);
    }
    check(std::abs(out.back() - 0.4f) < 0.0001f, "overflow reprime");
    for (unsigned i = 0; i < 4; ++i)
        reader.read(out);
    check(reader.stats.underflows == 1 && out.back() == 0, "underflow fade and silence");
    for (unsigned i = 0; i < 5; ++i) {
        ring.push(in);
        reader.read(out);
    }
    check(std::abs(out.back() - 0.4f) < 0.0001f, "queue reprime");
}

void drift() {
    for (const auto [source, destination] : {std::pair{44100, 48000}, std::pair{48000, 48000},
                                             std::pair{48000, 44100}}) {
        for (int ppm : {-300, -100, 100, 300}) {
            AudioRing ring;
            RateReader reader(ring, source, destination, 600);
            std::array<float, 1024> input{};
            std::array<float, 256> output{};
            input.fill(0.37f);
            ring.push(std::span(input).first(600));
            double credit = 0;
            const unsigned iterations = static_cast<unsigned>(destination * 30 / output.size());
            for (unsigned block = 0; block < iterations; ++block) {
                // One missed capture event is followed by delivery of both packets.
                credit += 256.0 * source / destination * (1.0 + ppm * 1.0e-6);
                if (block % 157 != 156) {
                    const auto frames = static_cast<unsigned>(credit);
                    check(ring.push(std::span(input).first(frames)) == frames, "drift ring overflow");
                    credit -= frames;
                }
                reader.read(output);
                if (block > 200 && std::abs(output.back() - 0.37f) >= 0.0001f) {
                    std::cerr << source << '/' << destination << " ppm=" << ppm << " block=" << block
                              << " sample=" << output.back() << " fill=" << reader.stats.fill
                              << " correction=" << reader.stats.ppm << " underflows="
                              << reader.stats.underflows << " overflows=" << reader.stats.overflows << '\n';
                    check(false, "resampler discontinuity or DC loss");
                }
            }
            check(reader.stats.underflows == 0 && reader.stats.overflows == 0, "loss with clock drift");
            check(reader.stats.fill >= 350 && reader.stats.fill <= 780, "clock fill away from target");
            check(std::abs(reader.stats.ppm - ppm) < 105.0, "steady correction away from drift");
        }
    }
}

void concurrency() {
    Ring<unsigned, 256> ring;
    constexpr unsigned total = 200000;
    std::jthread producer([&] {
        for (unsigned i = 0; i < total; ++i)
            while (!ring.push(std::span(&i, 1)))
                std::this_thread::yield();
    });
    for (unsigned i = 0; i < total; ++i) {
        unsigned value{};
        while (!ring.pop(value))
            std::this_thread::yield();
        check(value == i, "corrupted or reordered SPSC publication");
    }
}

int main(int argc, char** argv) {
    const std::string_view mode = argc == 2 ? argv[1] : "";
    if (mode == "signal") signal();
    else if (mode == "routing") routing();
    else if (mode == "drift") drift();
    else if (mode == "concurrency") concurrency();
    else return 2;
}
