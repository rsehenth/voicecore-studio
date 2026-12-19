// SPDX-License-Identifier: AGPL-3.0-only
#include "diagnostics/Telemetry.h"
#include <psapi.h>

namespace voicecore {
namespace {

std::uint64_t ticks(FILETIME t) noexcept {
    return (std::uint64_t(t.dwHighDateTime) << 32) | t.dwLowDateTime;
}

} // namespace

void CallbackHistory::record(double us, double periodUs) noexcept {
    const double budget = 100.0 * us / periodUs;
    ++times_[static_cast<unsigned>(std::min(double(bins - 1), us / 5.0))];
    ++budgets_[static_cast<unsigned>(std::min(double(bins - 1), budget * 2.0))];
    ++calls_;
    deadlines_ += budget >= 100.0;
    maxUs_ = std::max(maxUs_, us);
    maxBudget_ = std::max(maxBudget_, budget);
}

CallbackSummary CallbackHistory::summarize() const noexcept {
    if (calls_ == 0)
        return {};
    const auto quantile = [this](const auto& histogram, unsigned percentile, double width, double limit) {
        const auto rank = (calls_ * percentile + 99) / 100;
        std::uint64_t total{};
        for (unsigned bin = 0; bin + 1 < bins; ++bin) {
            total += histogram[bin];
            if (total >= rank)
                return std::min((bin + 1) * width, limit);
        }
        return limit;
    };
    return {calls_, deadlines_, quantile(times_, 50, 5, maxUs_), quantile(times_, 95, 5, maxUs_),
            quantile(times_, 99, 5, maxUs_), maxUs_,
            quantile(budgets_, 99, 0.5, maxBudget_), maxBudget_};
}

std::uint64_t clockTicks() noexcept {
    LARGE_INTEGER value{};
    QueryPerformanceCounter(&value);
    return static_cast<std::uint64_t>(value.QuadPart);
}

double clockFrequency() noexcept {
    LARGE_INTEGER frequency{};
    QueryPerformanceFrequency(&frequency);
    return double(frequency.QuadPart);
}

std::uint64_t audioThreadCpu() noexcept {
    FILETIME created{}, exited{}, kernel{}, user{};
    return GetThreadTimes(GetCurrentThread(), &created, &exited, &kernel, &user)
        ? ticks(kernel) + ticks(user) : 0;
}

ResourceSample ResourceMeter::read() noexcept {
    ResourceSample sample;
    const auto now = clockTicks();
    FILETIME created{}, exited{}, kernel{}, user{};
    if (GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user)) {
        const auto cpu = ticks(kernel) + ticks(user);
        if (previousTime_ != 0 && now > previousTime_) {
            const auto cores = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
            sample.cpuPercent = 100.0 * double(cpu - previousCpu_) * clockFrequency() /
                                (1.0e7 * double(now - previousTime_) * cores);
        }
        previousTime_ = now;
        previousCpu_ = cpu;
    }

    PROCESS_MEMORY_COUNTERS_EX memory{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory),
                             sizeof(memory))) {
        sample.privateBytes = memory.PrivateUsage;
        sample.workingSet = memory.WorkingSetSize;
    }
    return sample;
}

} // namespace voicecore
