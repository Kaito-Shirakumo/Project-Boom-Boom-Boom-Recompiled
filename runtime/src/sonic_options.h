#pragma once
#include <atomic>
#include <algorithm>
#include <cstdint>

namespace sonic {
inline std::atomic<int> output{0}; // 0 tracks the SDL window
inline std::atomic<int> prompts{0}, detected{1};
inline int layout() {
    int selected = prompts.load();
    return selected ? selected : detected.load();
}
inline int target(int hz) {
    int cap = std::clamp(hz > 0 ? hz : 60, 30, 240);
    int choice = output.load();
    return choice ? std::clamp(choice, 30, cap) : cap;
}
// A rational accumulator also handles refresh rates such as 144 and 165 Hz.
struct Cadence {
    int remainder = 0, rate = 0, count = 0, index = 0;
    int64_t start = 0, due = 0;
    float begin(int hz, int64_t now) {
        if (rate != hz) { rate = hz; remainder = 0; }
        remainder += rate;
        count = remainder / 30;
        remainder %= 30;
        start = now;
        index = 0;
        return advance(now);
    }
    float advance(int64_t now) {
        do {
            ++index;
            due = index < count ? start + int64_t(index)*1000000000/rate : 0;
        } while (due && due <= now);
        return float(index)/count;
    }
};
inline thread_local float blend = 1.f;
}
