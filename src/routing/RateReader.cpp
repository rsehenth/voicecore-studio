// SPDX-License-Identifier: AGPL-3.0-only
#include "routing/RateReader.h"
#include <cmath>
#include <numbers>

namespace voicecore {

RateReader::RateReader(AudioRing& ring, unsigned sourceRate, unsigned destinationRate,
                       unsigned target)
    : ring_(ring), nominal_(double(sourceRate) / destinationRate),
      average_(target), target_(target), destinationRate_(destinationRate),
      fade_(destinationRate) {
    const double cutoff = 0.94 * std::min(1.0, 1.0 / (nominal_ * 1.002));
    for (unsigned phase = 0; phase < phases; ++phase) {
        double total = 0.0;
        for (unsigned tap = 0; tap < taps; ++tap) {
            const double offset = double(tap) - (taps / 2 - 1) - double(phase) / phases;
            const double x = std::numbers::pi * cutoff * offset;
            const double sinc = x == 0.0 ? cutoff : cutoff * std::sin(x) / x;
            const double position = 2.0 * std::numbers::pi * tap / (taps - 1);
            const double window = 0.42 - 0.5 * std::cos(position) + 0.08 * std::cos(2 * position);
            filters_[phase][tap] = static_cast<float>(sinc * window);
            total += filters_[phase][tap];
        }
        for (auto& coefficient : filters_[phase])
            coefficient /= static_cast<float>(total);
    }
}

unsigned RateReader::required(unsigned outputFrames) const noexcept {
    return static_cast<unsigned>(phase_ + outputFrames * nominal_) + taps;
}

void RateReader::dropped(unsigned frames) noexcept {
    if (frames != 0) {
        ++stats.overflows;
        stats.discarded += frames;
        resync_ = true;
    }
}

void RateReader::discontinuity() noexcept {
    const auto pending = ring_.available();
    stats.discarded += pending;
    ring_.discard(pending);
    resync_ = true;
}

void RateReader::recover(unsigned available) noexcept {
    if (available > target_ && target_ != 0) {
        ring_.discard(available - target_);
        stats.discarded += available - target_;
    }
    phase_ = correction_ = integral_ = 0.0;
    average_ = target_;
    playing_ = resync_ = false;
}

void RateReader::read(std::span<float> output) noexcept {
    unsigned available = ring_.available();
    const double duration = double(output.size()) / destinationRate_;
    const bool excessive = target_ != 0 && available > 3 * target_;
    if (resync_ || excessive) {
        stats.overflows += excessive && !resync_;
        recover(available);
        available = ring_.available();
    }
    if (target_ == 0) {
        playing_ = true;
    } else if (!playing_ && available >= target_ + required(static_cast<unsigned>(output.size()))
               && std::abs(last_) < 1.0e-6f) {
        playing_ = true;
    }
    if (playing_ && target_ != 0) {
        // Regulate the reserve left after this block, independent of the size
        // of the driver's most recent packet or the amount rendered at once.
        const double reserve = available - nominal_ * double(output.size());
        average_ += (reserve - average_) * std::min(1.0, duration * 2.0);
        const double error = (average_ - target_) / target_;
        integral_ = std::clamp(integral_ + error * duration * 0.0006, -0.0015, 0.0015);
        const double desired = std::clamp(error * 0.012 + integral_, -0.002, 0.002);
        const double slew = duration * 0.0006;
        correction_ += std::clamp(desired - correction_, -slew, slew);
    }
    const double step = nominal_ * (1.0 + correction_);
    unsigned offset = 0;
    for (float& sample : output) {
        const auto advance = static_cast<unsigned>(phase_ + step);
        if (playing_ && available - offset >= std::max(taps, advance)) {
            const auto index = std::min(phases - 1, static_cast<unsigned>(phase_ * phases));
            std::array<float, taps> window;
            ring_.copyWindow(offset, window);
            float filtered = 0.0f;
            for (unsigned tap = 0; tap < taps; ++tap)
                filtered += window[tap] * filters_[index][tap];
            const float gain = target_ == 0 ? 1.0f : fade_.next(1.0f);
            last_ = sample = filtered * gain;
            phase_ = (phase_ + step) - advance;
            offset += advance;
        } else {
            if (playing_) {
                ++stats.underflows;
                playing_ = false;
                phase_ = 0.0;
                average_ = target_;
                correction_ = integral_ = 0.0;
            }
            // Hold the last emitted sample and decay across a missing segment.
            // Restart only after the envelope reaches zero and the FIFO primes.
            const float gain = fade_.next(0.0f);
            if (gain == 0.0f)
                last_ = 0.0f;
            sample = last_ * gain;
            ++stats.inserted;
        }
    }
    ring_.discard(offset);
    stats.fill = ring_.available();
    stats.ppm = correction_ * 1.0e6;
}

} // namespace voicecore
