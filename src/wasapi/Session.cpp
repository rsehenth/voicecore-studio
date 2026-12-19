// SPDX-License-Identifier: AGPL-3.0-only
#include "wasapi/Session.h"
#include <avrt.h>
#include <cmath>
#include <float.h>
#include <utility>

namespace voicecore {
namespace {

static_assert(std::atomic<float>::is_always_lock_free);
static_assert(std::atomic<bool>::is_always_lock_free);

struct Priority {
    DWORD index{};
    HANDLE task{AvSetMmThreadCharacteristicsW(L"Pro Audio", &index)};
    ~Priority() { if (task) AvRevertMmThreadCharacteristics(task); }
};

void addQueue(QueueStats& out, const QueueStats& base, const QueueStats& live) noexcept {
    out = {base.underflows + live.underflows, base.overflows + live.overflows,
           base.inserted + live.inserted, base.discarded + live.discarded, live.fill, live.ppm};
}

unsigned queueTarget(double sourceFrames) noexcept {
    return std::clamp(static_cast<unsigned>(std::ceil(2.0 * sourceFrames)) + 24u, 96u, 9000u);
}

double periodIn(const StreamInfo& stream, unsigned rate) noexcept {
    return double(stream.period) * rate / stream.rate;
}

class AudioPath {
public:
    AudioPath(const Stream& input, const Stream& main, const Stream* monitor)
        : captureReader_(captured_, input.info.rate, engineRate,
                         queueTarget(std::max(double(input.info.period), periodIn(main.info, input.info.rate)))),
          mainReader_(converted_, engineRate, main.info.rate),
          monitorReader_(monitored_, engineRate, monitor ? monitor->info.rate : engineRate,
                         monitor ? queueTarget(std::max(periodIn(main.info, engineRate),
                                                        periodIn(monitor->info, engineRate))) : 0),
          monitorGain_(monitor ? monitor->info.rate : engineRate) {}

    HRESULT capture(Stream& stream, unsigned selection, Snapshot& stats) noexcept {
        const auto stride = stream.format.bytes * stream.format.channels;
        // Limit callbacks even if a faulty driver continually generates packets.
        for (unsigned packet = 0; packet < 64; ++packet) {
            UINT32 pending{};
            auto hr = stream.capture->GetNextPacketSize(&pending);
            if (FAILED(hr) || pending == 0)
                return hr;
            BYTE* raw{};
            UINT32 frames{};
            DWORD flags{};
            hr = stream.capture->GetBuffer(&raw, &frames, &flags, nullptr, nullptr);
            if (hr == AUDCLNT_S_BUFFER_EMPTY)
                return S_OK;
            if (FAILED(hr))
                return hr;
            if (frames > stream.info.buffer || (!raw && !(flags & AUDCLNT_BUFFERFLAGS_SILENT))) {
                stream.capture->ReleaseBuffer(frames);
                return E_UNEXPECTED;
            }
            if (flags & AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY) {
                if (seenPacket_) {
                    ++stats.discontinuities;
                    captureReader_.discontinuity();
                }
            }
            seenPacket_ = true;
            stats.timestampErrors += (flags & AUDCLNT_BUFFERFLAGS_TIMESTAMP_ERROR) != 0;
            for (unsigned offset = 0; offset < frames;) {
                const auto length = std::min(blockFrames, frames - offset);
                auto block = std::span(scratch_).first(length);
                if (flags & AUDCLNT_BUFFERFLAGS_SILENT)
                    std::ranges::fill(block, 0.0f);
                else
                    for (unsigned i = 0; i < length; ++i)
                        block[i] = stream.format.readMono(raw + (offset + i) * stride, selection);
                captureReader_.dropped(length - captured_.push(block));
                offset += length;
            }
            if (FAILED(hr = stream.capture->ReleaseBuffer(frames)))
                return hr;
        }
        return S_OK;
    }

    HRESULT render(Stream& stream, bool monitor, bool mute, float gain, bool feedMonitor,
                   Snapshot& stats) noexcept {
        UINT32 padding{};
        auto hr = stream.client->GetCurrentPadding(&padding);
        if (FAILED(hr))
            return hr;
        if (padding > stream.info.buffer)
            return E_UNEXPECTED;
        if (padding == 0 && rendered_[monitor])
            ++stats.renderStarvations;
        const auto frames = stream.info.buffer - padding;
        if (frames == 0)
            return S_OK;

        BYTE* raw{};
        hr = stream.render->GetBuffer(frames, &raw);
        if (FAILED(hr) || hr == AUDCLNT_S_BUFFER_EMPTY)
            return hr;
        if (!raw) {
            stream.render->ReleaseBuffer(frames, AUDCLNT_BUFFERFLAGS_SILENT);
            return E_UNEXPECTED;
        }

        const auto stride = stream.format.bytes * stream.format.channels;
        for (unsigned offset = 0; offset < frames;) {
            const auto count = std::min(blockFrames, frames - offset);
            auto block = std::span(render_).first(count);
            if (monitor) {
                monitorReader_.read(block);
                for (float& sample : block)
                    sample *= monitorGain_.next(gain);
            } else if (stream.info.rate == engineRate) {
                process(block, mute, feedMonitor, stats);
            } else {
                const auto required = mainReader_.required(count);
                while (converted_.available() < required) {
                    const auto needed = std::min(blockFrames, required - converted_.available());
                    auto source = std::span(scratch_).first(needed);
                    process(source, mute, feedMonitor, stats);
                    converted_.push(source);
                }
                mainReader_.read(block);
            }
            const auto physical = levels(block);
            stats.clips += physical.clips;
            if (monitor) {
                stats.monitorLevel.peak = std::max(stats.monitorLevel.peak, physical.peak);
                stats.monitorLevel.rms = std::max(stats.monitorLevel.rms, physical.rms);
            }
            for (unsigned i = 0; i < count; ++i)
                stream.format.writeMono(raw + (offset + i) * stride, block[i]);
            offset += count;
        }
        rendered_[monitor] = true;
        return stream.render->ReleaseBuffer(frames, 0);
    }

    void updateQueues(Snapshot& stats, const Snapshot& before) const noexcept {
        addQueue(stats.captureQueue, before.captureQueue, captureReader_.stats);
        addQueue(stats.monitorQueue, before.monitorQueue, monitorReader_.stats);
    }

private:
    void process(std::span<float> mono, bool mute, bool feedMonitor, Snapshot& stats) noexcept {
        captureReader_.read(mono);
        engine_.process(mono, mute);
        const auto accumulate = [](Levels& target, Levels current) {
            target.peak = std::max(target.peak, current.peak);
            target.rms = std::max(target.rms, current.rms);
            target.clips += current.clips;
        };
        accumulate(stats.input, engine_.input);
        accumulate(stats.output, engine_.output);
        if (feedMonitor)
            monitorReader_.dropped(static_cast<unsigned>(mono.size()) - monitored_.push(mono));
    }

    AudioRing captured_, converted_, monitored_;
    RateReader captureReader_, mainReader_, monitorReader_;
    Ramp monitorGain_;
    Engine engine_;
    std::array<float, blockFrames> scratch_{}, render_{};
    bool seenPacket_{}, rendered_[2]{};
};

bool validPeriod(unsigned period) {
    return period == 64 || period == 128 || period == 256 || period == 512;
}

} // namespace

Session::Session() : stop_(makeEvent(true)) {}
Session::~Session() {
    requestStop();
    if (worker_.joinable())
        worker_.join();
}

bool Session::start(Route route) {
    if (!stop_ || active() || !validPeriod(route.period) || route.captureChannel > 32 ||
        route.input.empty() || route.main.empty())
        return false;
    if (worker_.joinable())
        worker_.join();
    Snapshot ignored;
    while (publications_.pop(ignored)) {}
    while (terminal_.pop(ignored)) {}
    ResetEvent(stop_.get());
    active_.store(true, std::memory_order_release);
    try {
        worker_ = std::jthread([this, route = std::move(route)]() mutable {
            try {
                run(std::move(route));
            } catch (...) {
                Snapshot failed;
                failed.state = State::failed;
                failed.error = E_FAIL;
                publish(failed, true);
            }
            active_.store(false, std::memory_order_release);
        });
    } catch (...) {
        active_.store(false, std::memory_order_release);
        return false;
    }
    return true;
}

void Session::requestStop() noexcept {
    if (stop_)
        SetEvent(stop_.get());
}

bool Session::active() const noexcept { return active_.load(std::memory_order_acquire); }

void Session::monitorGain(float value) noexcept {
    monitorGain_.store(std::clamp(clean(value), 0.0f, 1.0f), std::memory_order_relaxed);
}

bool Session::read(Snapshot& output) noexcept {
    bool received = false;
    while (publications_.pop(output))
        received = true;
    if (terminal_.pop(output)) {
        Snapshot ignored;
        while (publications_.pop(ignored)) {}
        received = true;
    }
    return received;
}

void Session::publish(Snapshot& snapshot, bool force) noexcept {
    auto packet = std::span(&snapshot, 1);
    if (force) {
        terminal_.push(packet);
    } else if (publications_.push(packet) == 0) {
        ++snapshot.publicationsLost;
    }
}

void Session::run(Route route) {
    Snapshot stats;
    stats.state = State::opening;
    publish(stats);
    ComApartment com;
    ComPtr<IMMDeviceEnumerator> enumerator;
    stats.error = FAILED(com.result) ? com.result
        : CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator));
    auto changed = makeEvent();
    if (FAILED(stats.error) || !changed) {
        stats.stage = Stage::catalog;
        stats.state = State::failed;
        if (SUCCEEDED(stats.error))
            stats.error = E_OUTOFMEMORY;
        publish(stats, true);
        return;
    }
    Notifications notifications(enumerator.Get(), route, changed.get());
    const double frequency = clockFrequency();
    const auto startTime = clockTicks();
    const auto startCpu = audioThreadCpu();
    auto nextPublish = startTime;
    std::array<CallbackHistory, 3> histories{};
    unsigned retries = 0;
    bool recovering = false;

    for (;;) {
        if (WaitForSingleObject(stop_.get(), 0) == WAIT_OBJECT_0)
            break;

        Stage stage = Stage::catalog;
        HRESULT hr = S_OK;
        const Snapshot before = stats;
        stats.capture = stats.main = stats.monitor = {};
        stats.input = stats.output = stats.monitorLevel = {};
        stats.mainEstimateMs = stats.monitorEstimateMs = 0.0;

        {
            const auto catalog = enumerate(enumerator.Get());
            hr = catalog.error;
            if (SUCCEEDED(hr)) {
                stage = Stage::route;
                if (routeError(catalog, route)) {
                    if (!route.monitor.empty()) {
                        auto mainOnly = route;
                        mainOnly.monitor.clear();
                        if (!routeError(catalog, mainOnly)) {
                            route.monitor.clear();
                            stats.monitorReset = true;
                            stats.monitorError = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
                        } else {
                            hr = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
                        }
                    } else {
                        hr = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
                    }
                }
            }

            Stream capture, main, monitor;
            bool withMonitor = !route.monitor.empty();
            if (SUCCEEDED(hr)) {
                stage = Stage::capture;
                hr = capture.open(*enumerator.Get(), route.input, true, route.period);
                if (SUCCEEDED(hr) && route.captureChannel > capture.info.channels)
                    hr = E_INVALIDARG;
            }
            if (SUCCEEDED(hr)) {
                stage = Stage::main;
                hr = main.open(*enumerator.Get(), route.main, false, route.period);
            }
            if (SUCCEEDED(hr) && withMonitor) {
                stats.monitorError = monitor.open(*enumerator.Get(), route.monitor, false, route.period);
                if (FAILED(stats.monitorError)) {
                    route.monitor.clear();
                    withMonitor = false;
                    stats.monitorReset = true;
                }
            }

            if (SUCCEEDED(hr)) {
                // Prepare and touch all storage before raising the thread priority.
                auto path = std::make_unique<AudioPath>(capture, main, withMonitor ? &monitor : nullptr);
                stage = Stage::capture;
                hr = capture.start();
                if (SUCCEEDED(hr)) {
                    stage = Stage::main;
                    hr = main.start();
                }
                if (SUCCEEDED(hr) && withMonitor) {
                    stats.monitorError = monitor.start();
                    if (FAILED(stats.monitorError)) {
                        route.monitor.clear();
                        withMonitor = false;
                        stats.monitorReset = true;
                    }
                }
                if (SUCCEEDED(hr)) {
                    Priority priority;
                    stats.mmcss = priority.task != nullptr;
                    stats.capture = capture.info;
                    stats.main = main.info;
                    stats.monitor = withMonitor ? monitor.info : StreamInfo{};
                    stats.state = State::running;
                    stats.stage = Stage::none;
                    stats.error = S_OK;
                    if (recovering)
                        ++stats.recoveries;
                    retries = 0;
                    publish(stats);
                    _controlfp_s(nullptr, _DN_FLUSH, _MCW_DN);

                    const std::array<HANDLE, 5> events{
                        stop_.get(), changed.get(), capture.event.get(), main.event.get(), monitor.event.get()};
                    std::array<Stream*, 3> streams{&capture, &main, &monitor};
                    const std::array<Stage, 3> stages{Stage::capture, Stage::main, Stage::monitor};
                    std::array<std::uint64_t, 3> lastEvent{clockTicks(), clockTicks(), clockTicks()};
                    while (SUCCEEDED(hr)) {
                        const DWORD wait = WaitForMultipleObjects(withMonitor ? 5 : 4, events.data(), FALSE, 250);
                        const auto begin = clockTicks();
                        if (wait == WAIT_OBJECT_0)
                            break;
                        if (wait == WAIT_OBJECT_0 + 1) {
                            const auto mask = notifications.take();
                            if ((mask & 3u) || (withMonitor && (mask & 4u))) {
                                stage = (mask & 1u) ? Stage::capture : ((mask & 2u) ? Stage::main : Stage::monitor);
                                hr = AUDCLNT_E_DEVICE_INVALIDATED;
                            }
                        } else if (wait >= WAIT_OBJECT_0 + 2 && wait < WAIT_OBJECT_0 + 5) {
                            const auto index = wait - WAIT_OBJECT_0 - 2;
                            auto& stream = *streams[index];
                            lastEvent[index] = begin;
                            stage = stages[index];
                            if (index == 0)
                                hr = path->capture(stream, route.captureChannel, stats);
                            else
                                hr = path->render(stream, index == 2, mute_.load(std::memory_order_relaxed),
                                                  monitorGain_.load(std::memory_order_relaxed),
                                                  withMonitor, stats);
                            histories[index].record(double(clockTicks() - begin) * 1.0e6 / frequency,
                                                    1.0e6 * stream.info.period / stream.info.rate);
                        } else if (wait != WAIT_TIMEOUT) {
                            stage = Stage::wait;
                            hr = HRESULT_FROM_WIN32(GetLastError());
                            if (SUCCEEDED(hr))
                                hr = E_FAIL;
                        }

                        if (SUCCEEDED(hr)) {
                            for (unsigned index = 0; index < (withMonitor ? 3u : 2u); ++index) {
                                if (double(begin - lastEvent[index]) > frequency * 1.5) {
                                    stage = stages[index];
                                    hr = HRESULT_FROM_WIN32(WAIT_TIMEOUT);
                                    break;
                                }
                            }
                        }

                        if (FAILED(hr) && stage == Stage::monitor) {
                            // A monitor fault does not change or restart the main route.
                            monitor.stop();
                            withMonitor = false;
                            route.monitor.clear();
                            stats.monitor = {};
                            stats.monitorEstimateMs = 0.0;
                            stats.monitorReset = true;
                            stats.monitorError = hr;
                            stats.stage = Stage::monitor;
                            stats.error = hr;
                            hr = S_OK;
                        }

                        if (begin >= nextPublish) {
                            nextPublish = begin + static_cast<std::uint64_t>(frequency / 24.0);
                            path->updateQueues(stats, before);
                            stats.mainEstimateMs = stats.capture.reportedMs + stats.main.reportedMs +
                                1000.0 * (stats.captureQueue.fill + 12.0) / stats.capture.rate +
                                (stats.main.rate == engineRate ? 0.0 : 1000.0 * 24 / engineRate);
                            if (withMonitor)
                                stats.monitorEstimateMs = stats.capture.reportedMs + stats.monitor.reportedMs +
                                    1000.0 * (stats.captureQueue.fill + 12.0) / stats.capture.rate +
                                    1000.0 * (stats.monitorQueue.fill + 12.0) / engineRate;
                            stats.threadCpu = begin > startTime ? 100.0 * double(audioThreadCpu() - startCpu) *
                                frequency / (1.0e7 * double(begin - startTime)) : 0.0;
                            for (unsigned i = 0; i < histories.size(); ++i)
                                stats.callbacks[i] = histories[i].summarize();
                            publish(stats);
                            stats.input = stats.output = stats.monitorLevel = {};
                        }
                    }
                }
                path->updateQueues(stats, before);
            }
        }

        if (SUCCEEDED(hr) || WaitForSingleObject(stop_.get(), 0) == WAIT_OBJECT_0)
            break;

        if (stage == Stage::capture && hr == E_INVALIDARG) {
            stats.state = State::failed;
            stats.stage = stage;
            stats.error = hr;
            publish(stats, true);
            return;
        }

        if (!route.monitor.empty()) {
            route.monitor.clear();
            stats.monitorReset = true;
        }
        stats.input = stats.output = stats.monitorLevel = {};
        stats.capture = stats.main = stats.monitor = {};
        stats.mainEstimateMs = stats.monitorEstimateMs = 0.0;
        stats.stage = stage;
        stats.error = hr;
        stats.state = State::recovering;
        ++stats.attempts;
        publish(stats);
        recovering = true;

        const HANDLE waitFor[]{stop_.get(), changed.get()};
        const auto wait = WaitForMultipleObjects(2, waitFor, FALSE, retries++ < 4 ? 350 : 1800);
        if (wait == WAIT_OBJECT_0)
            break;
        if (wait == WAIT_OBJECT_0 + 1)
            notifications.take();
        if (wait == WAIT_FAILED) {
            stats.state = State::failed;
            publish(stats, true);
            return;
        }
    }

    if (retries == 0) {
        stats.error = S_OK;
        stats.stage = Stage::none;
    }
    stats.state = State::stopped;
    stats.input = stats.output = stats.monitorLevel = {};
    for (unsigned i = 0; i < histories.size(); ++i)
        stats.callbacks[i] = histories[i].summarize();
    publish(stats, true);
}

} // namespace voicecore
