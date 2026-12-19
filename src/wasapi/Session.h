// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "diagnostics/Telemetry.h"
#include <thread>

namespace voicecore {

class Session {
public:
    Session();
    ~Session();
    Session(const Session&) = delete;

    bool start(Route);
    void requestStop() noexcept;
    bool active() const noexcept;
    bool read(Snapshot&) noexcept;
    void mute(bool value) noexcept { mute_.store(value, std::memory_order_relaxed); }
    void monitorGain(float linear) noexcept;

private:
    void run(Route);
    void publish(Snapshot&, bool force = false) noexcept;

    Event stop_;
    Ring<Snapshot, 16> publications_;
    Ring<Snapshot, 2> terminal_;
    std::atomic<bool> active_{}, mute_{};
    std::atomic<float> monitorGain_{0.15f};
    std::jthread worker_;
};

} // namespace voicecore
