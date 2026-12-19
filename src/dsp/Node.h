// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <cstdint>
#include <span>

namespace voicecore::dsp {

struct Layout {
    unsigned inputs{};
    unsigned outputs{};
};

struct Preparation {
    double sampleRate{};
    unsigned maxFrames{};
    Layout layout{};
};

struct Block {
    std::span<const float* const> inputs;
    std::span<float* const> outputs;
    unsigned frames{};
};

struct Parameter {
    std::uint32_t id{};
    float value{};
};

struct Tail {
    std::uint64_t frames{};
    bool infinite{};
};

class Node {
public:
    virtual ~Node() = default;

    // The control thread owns preparation and destruction. The audio thread
    // owns processing, reset and parameter changes after the plan is published.
    virtual bool supports(Layout) const noexcept = 0;
    virtual bool prepare(const Preparation&) = 0;
    virtual void reset() noexcept = 0;
    virtual void process(Block) noexcept = 0;
    virtual void setBypass(bool) noexcept = 0;
    virtual bool setParameter(Parameter) noexcept = 0;
    virtual unsigned latencyFrames() const noexcept = 0;
    virtual Tail tail() const noexcept = 0;
};

} // namespace voicecore::dsp
