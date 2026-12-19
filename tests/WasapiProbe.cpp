// SPDX-License-Identifier: AGPL-3.0-only
#include "wasapi/Session.h"
#include <chrono>
#include <iostream>
#include <string_view>
#include <stdexcept>

using namespace voicecore;

int wmain(int argc, wchar_t** argv) {
    ComApartment apartment;
    if (argc == 2 && std::wstring_view(argv[1]) == L"--unavailable") {
        Session session;
        if (!session.start({L"voicecore-test-absent-input", L"voicecore-test-absent-output", {}}))
            return 3;
        Snapshot latest;
        bool recoveredSafely = false;
        for (unsigned i = 0; i < 40 && session.active(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            session.read(latest);
            if (latest.state == State::running)
                return 4;
            if (latest.state == State::recovering && latest.attempts >= 2) {
                recoveredSafely = latest.capture.rate == 0 && latest.main.rate == 0;
                break;
            }
        }
        session.requestStop();
        for (unsigned i = 0; i < 20 && session.active(); ++i)
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        session.read(latest);
        const bool stopped = !session.active() && latest.state == State::stopped;
        std::cout << "missing_endpoint_retries=" << latest.attempts << " no_fallback=" << recoveredSafely
                  << " stopped=" << stopped << '\n';
        return recoveredSafely && stopped ? 0 : 4;
    }
    const auto catalog = enumerate();
    if (FAILED(catalog.error))
        return 1;
    if (argc == 2 && std::wstring_view(argv[1]) == L"--list") {
        for (std::size_t i = 0; i < catalog.endpoints.size(); ++i) {
            const auto& endpoint = catalog.endpoints[i];
            std::wcout << i << (endpoint.flow == eCapture ? L" capture " : L" render ")
                       << endpoint.name << L" family=" << unsigned(endpoint.family) << L'\n';
        }
        return 0;
    }
    if (argc < 6 || argc > 7 || std::wstring_view(argv[1]) != L"--muted") {
        std::wcerr << L"--list | --unavailable | --muted <capture-index> <render-index> <period> <seconds> [monitor-index]\n";
        return 2;
    }
    try {
        const auto read = [&](int index) {
            std::size_t parsed{};
            const auto value = std::stoul(argv[index], &parsed);
            if (parsed != std::wstring_view(argv[index]).size())
                throw std::invalid_argument("number");
            return value;
        };
        const auto seconds = read(5);
        if (seconds == 0 || seconds > 7200)
            return 2;
        Route route{catalog.endpoints.at(read(2)).id, catalog.endpoints.at(read(3)).id,
                    argc == 7 ? catalog.endpoints.at(read(6)).id : std::wstring{},
                    static_cast<unsigned>(read(4)), 0};
        if (const auto* error = routeError(catalog, route)) {
            std::wcerr << error << L'\n';
            return 2;
        }
        Session session;
        session.mute(true);
        if (!session.start(route))
            return 3;
        Snapshot latest;
        ResourceMeter resources;
        bool wasRunning = false;
        using Clock = std::chrono::steady_clock;
        const auto started = Clock::now();
        auto print = [&] {
            const auto r = resources.read();
            const auto& cb = latest.callbacks[1];
            const auto& queue = latest.captureQueue;
            std::cout << "elapsed_s=" << std::chrono::duration<double>(Clock::now() - started).count()
                << " state=" << unsigned(latest.state) << " stage=" << unsigned(latest.stage)
                << " hr=0x" << std::hex << unsigned(latest.error) << std::dec
                << " monitor_reset=" << latest.monitorReset << " monitor_hr=0x" << std::hex
                << unsigned(latest.monitorError) << std::dec
                << " input=" << latest.capture.rate << '/' << latest.capture.period << '/' << latest.capture.buffer
                << " main=" << latest.main.rate << '/' << latest.main.period << '/' << latest.main.buffer
                << " monitor=" << latest.monitor.rate << '/' << latest.monitor.period << '/' << latest.monitor.buffer
                << " mmcss=" << latest.mmcss << " calls=" << cb.calls
                << " p50_us=" << cb.p50Us << " p95_us=" << cb.p95Us << " p99_us=" << cb.p99Us
                << " max_us=" << cb.maxUs << " p99_budget=" << cb.p99Budget << " max_budget=" << cb.maxBudget
                << " deadlines=" << cb.deadlines << " discontinuities=" << latest.discontinuities
                << " render_empty=" << latest.renderStarvations << " overflow=" << queue.overflows
                << " underflow=" << queue.underflows << " silent_frames=" << queue.inserted
                << " dropped=" << queue.discarded << " fill=" << queue.fill << " ppm=" << queue.ppm
                << " monitor_underflow=" << latest.monitorQueue.underflows
                << " monitor_overflow=" << latest.monitorQueue.overflows
                << " monitor_fill=" << latest.monitorQueue.fill << " monitor_ppm=" << latest.monitorQueue.ppm
                << " recovery=" << latest.recoveries << '/' << latest.attempts
                << " snapshots_lost=" << latest.publicationsLost << " estimated_ms=" << latest.mainEstimateMs
                << " thread_cpu=" << latest.threadCpu << " cpu=" << r.cpuPercent
                << " private_bytes=" << r.privateBytes << " working_set=" << r.workingSet
                << std::endl;
        };
        const auto until = started + std::chrono::seconds(seconds);
        auto nextReport = started;
        while (Clock::now() < until && session.active()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            session.read(latest);
            wasRunning |= latest.state == State::running;
            if (Clock::now() >= nextReport || latest.state == State::failed) {
                print();
                nextReport += std::chrono::seconds(5);
            }
        }
        print();
        session.requestStop();
        if (argc == 7 && latest.monitor.rate == 0)
            return 5;
        return wasRunning && latest.state == State::running && latest.callbacks[1].calls > 4 ? 0 : 4;
    } catch (const std::exception&) {
        return 2;
    }
}
