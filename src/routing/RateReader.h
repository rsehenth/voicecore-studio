// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "engine/Engine.h"
#include "routing/Ring.h"

namespace voicecore {

struct QueueStats {
    std::uint64_t underflows{}, overflows{}, inserted{}, discarded{};
    unsigned fill{};
    double ppm{};
};

class RateReader {
public:
    RateReader(AudioRing&, unsigned sourceRate, unsigned destinationRate, unsigned target = 0);
    void read(std::span<float>) noexcept;
    unsigned required(unsigned outputFrames) const noexcept;
    void dropped(unsigned frames) noexcept;
    void discontinuity() noexcept;

    QueueStats stats;
private:
    static constexpr unsigned taps = 24, phases = 128;
    AudioRing& ring_;
    std::array<std::array<float, taps>, phases> filters_{};
    double nominal_{}, phase_{}, average_{}, integral_{}, correction_{};
    unsigned target_{}, destinationRate_{};
    bool playing_{}, resync_{};
    float last_{};
    Ramp fade_;

    void recover(unsigned available) noexcept;
};

} // namespace voicecore
