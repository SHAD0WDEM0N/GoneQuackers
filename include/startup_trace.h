#pragma once
// Small elapsed-time milestones distinguish driver/device startup from asset
// and launcher work. No per-frame logging or filesystem scans are involved.
#include <chrono>
#include <cstdio>
namespace dq {
inline const auto startup_began = std::chrono::steady_clock::now();
inline void startup_mark(const char* phase) {
    const double elapsed = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - startup_began).count();
    std::fprintf(stderr, "Startup: %.1f ms %s\n", elapsed, phase);
}
}
