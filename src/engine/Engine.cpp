// SPDX-License-Identifier: AGPL-3.0-only
#include "engine/Engine.h"
#include <algorithm>
#include <cmath>

namespace voicecore {

float clean(float value) noexcept {
    return std::isfinite(value) && std::abs(value) >= 1.0e-20f
        ? std::clamp(value, -16.0f, 16.0f) : 0.0f;
}

Levels levels(std::span<const float> samples) noexcept {
    Levels result;
    float squares = 0.0f;
    for (const float sample : samples) {
        const auto magnitude = std::abs(sample);
        result.peak = std::max(result.peak, magnitude);
        result.clips += magnitude >= 1.0f;
        squares += sample * sample;
    }
    if (!samples.empty())
        result.rms = std::sqrt(squares / static_cast<float>(samples.size()));
    return result;
}

Ramp::Ramp(unsigned rate) noexcept : step_(200.0f / static_cast<float>(rate)) {}

float Ramp::next(float target) noexcept {
    const float delta = target - current_;
    current_ = std::abs(delta) <= step_ ? target : current_ + std::clamp(delta, -step_, step_);
    return current_;
}

void Engine::process(std::span<float> mono, bool mute) noexcept {
    input = levels(mono);
    for (float& sample : mono)
        sample *= gain_.next(mute ? 0.0f : 1.0f);
    output = levels(mono);
}

} // namespace voicecore
