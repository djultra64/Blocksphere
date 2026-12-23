#pragma once

#include <atomic>
#include <chrono>
#include <cstdio>

namespace tetrisphere {

// Guest threads are cooperative: while one sits in a host call, no other guest
// thread runs and retrace events back up. Record host calls slow enough to
// matter, so a player log shows them.
class HostStallTimer {
public:
    explicit HostStallTimer(const char* operation)
        : operation_(operation), start_(std::chrono::steady_clock::now()) {}

    HostStallTimer(const HostStallTimer&) = delete;
    HostStallTimer& operator=(const HostStallTimer&) = delete;

    ~HostStallTimer() {
        constexpr long long threshold_ms = 50;
        constexpr unsigned max_lines = 16;
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start_).count();
        if (elapsed < threshold_ms) return;
        static std::atomic_uint lines{0};
        if (lines.fetch_add(1, std::memory_order_relaxed) >= max_lines) return;
        std::fprintf(stdout, "{\"event\":\"host_stall\",\"operation\":\"%s\",\"ms\":%lld}\n",
                     operation_, static_cast<long long>(elapsed));
        std::fflush(stdout);
    }

private:
    const char* operation_;
    std::chrono::steady_clock::time_point start_;
};

} // namespace tetrisphere
