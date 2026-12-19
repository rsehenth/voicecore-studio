// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <span>

namespace voicecore {

constexpr unsigned engineRate = 48000;
constexpr unsigned blockFrames = 256;

float clean(float value) noexcept;

struct Levels {
    float peak{};
    float rms{};
    unsigned clips{};
};

Levels levels(std::span<const float>) noexcept;

class Ramp {
public:
    explicit Ramp(unsigned rate = engineRate) noexcept;
    float next(float target) noexcept;
private:
    float current_{};
    float step_{};
};

class Engine {
public:
    void process(std::span<float> mono, bool mute) noexcept;
    Levels input{}, output{};
private:
    Ramp gain_;
};

} // namespace voicecore
