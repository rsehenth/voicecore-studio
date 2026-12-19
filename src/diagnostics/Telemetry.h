// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "routing/RateReader.h"
#include "wasapi/Stream.h"

namespace voicecore {

enum class State { idle, opening, running, recovering, failed, stopped };
enum class Stage { none, catalog, route, capture, main, monitor, wait };

struct CallbackSummary {
    std::uint64_t calls{}, deadlines{};
    double p50Us{}, p95Us{}, p99Us{}, maxUs{}, p99Budget{}, maxBudget{};
};

struct Snapshot {
    State state{};
    Stage stage{};
    HRESULT error{};
    HRESULT monitorError{};
    bool mmcss{}, monitorReset{};
    StreamInfo capture, main, monitor;
    Levels input, output, monitorLevel;
    QueueStats captureQueue, monitorQueue;
    CallbackSummary callbacks[3];
    std::uint64_t discontinuities{}, timestampErrors{}, renderStarvations{}, clips{},
        attempts{}, recoveries{}, publicationsLost{};
    double mainEstimateMs{}, monitorEstimateMs{}, threadCpu{};
};

class CallbackHistory {
public:
    void record(double microseconds, double periodUs) noexcept;
    CallbackSummary summarize() const noexcept;
private:
    // Two fixed histograms with 5-us and 0.5%-of-period buckets.
    static constexpr unsigned bins = 2048;
    std::array<std::uint64_t, bins> times_{}, budgets_{};
    std::uint64_t calls_{}, deadlines_{};
    double maxUs_{}, maxBudget_{};
};

struct ResourceSample {
    double cpuPercent{};
    std::size_t privateBytes{}, workingSet{};
};

class ResourceMeter {
public:
    ResourceSample read() noexcept;
private:
    std::uint64_t previousCpu_{}, previousTime_{};
};

std::uint64_t clockTicks() noexcept;
double clockFrequency() noexcept;
std::uint64_t audioThreadCpu() noexcept;

} // namespace voicecore
