#pragma once
#include <algorithm>
#include <cmath>
#include <atomic>
#include <cstdint>

namespace sonic_audio {
inline std::atomic<bool> frontend{true};
inline constexpr float game_drc = 2.5f;
inline constexpr float menu_drc = 4.5f;
inline constexpr float movie_level = 1.f + game_drc;

// The file-select confirmation still plays after the level stream opens.
// Ease back to gameplay gain over 300 AX blocks (900 ms).
struct MenuFade {
    int remaining = 0;
    float update(bool in_menu) {
        if (in_menu) remaining = 300;
        else if (remaining) --remaining;
        return game_drc + (menu_drc - game_drc) * (remaining / 300.f);
    }
};

// 48 kHz Bink PCM -> 32 kHz AX. At 3:2 only two fractional phases
// occur. Low-pass before decimation so sibilants cannot fold into speech.
struct MovieSrc {
    static constexpr int taps = 40;
    float history[taps]{};
    int cursor = 0;
    struct Kernel {
        float coeff[2][taps]{};
        Kernel() {
            constexpr double pi = 3.141592653589793;
            for (int p = 0; p < 2; ++p) {
                double sum = 0;
                for (int k = 0; k < taps; ++k) {
                    double x = k - taps/2 + p*0.5;
                    double a = pi * (14000.0 / 24000.0) * x;
                    double w = 0.5 + 0.5 * std::cos(2*pi*x/taps);
                    coeff[p][k] = float(w * (a == 0 ? 1 : std::sin(a)/a));
                    sum += coeff[p][k];
                }
                for (float& v : coeff[p]) v /= float(sum);
            }
        }
    };
    template<class Next>
    float sample(uint32_t& frac, Next next) {
        static const Kernel kernel;
        frac += 0x18000;
        while (frac >= 0x10000) {
            cursor = cursor ? cursor-1 : taps-1;
            history[cursor] = float(next());
            frac -= 0x10000;
        }
        float s = 0;
        for (int k = 0; k < taps; ++k)
            s += history[(cursor+k)%taps] * kernel.coeff[frac >> 15][k];
        return s;
    }
};

// Keep stereo imaging intact. Look ahead across the current 3 ms AX
// block, then release slowly across blocks (~100 ms time constant).
struct MovieGain {
    double gain = 1;
    template<int C, int N>
    void convert(const int32_t (&lr)[C][N], int16_t* pcm) {
        double peak = 1;
        for (auto& channel : lr)
            for (auto s : channel) peak = std::max(peak, std::abs(double(s)));
        double target = std::min(1., 32000. / peak);
        gain = std::min(target, gain + 0.03 * (1 - gain));
        for (int i = 0; i < N; ++i)
            for (int ch = 0; ch < C; ++ch)
                pcm[C*i+ch] = int16_t(std::lround(lr[ch][i] * gain));
    }
};
}
