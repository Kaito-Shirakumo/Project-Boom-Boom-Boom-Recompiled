#include "../src/hle/sonic_movie_audio.h"
#include <cassert>
#include <cstdio>

double response(int hz) {
    sonic_audio::MovieSrc src;
    uint32_t frac = 0;
    int pos = 0;
    double power = 0;
    for (int i = 0; i < 3296; ++i) {
        float s = src.sample(frac, [&] {
            return 16000 * std::sin(2 * 3.141592653589793 * hz * pos++ / 48000.);
        });
        if (i >= 96) power += s*s;
        if (i % 96 == 95) assert(pos == (i+1)*3/2 && frac == 0);
    }
    return 10 * std::log10(power / (3200. * 16000 * 16000 / 2));
}
int main() {
    double speech = response(1000), alias = response(20000);
    std::printf("1 kHz %.4f dB, 20 kHz %.2f dB\n", speech, alias);
    assert(std::abs(speech) < 0.01 && alias < -50);
    sonic_audio::MovieGain gain;
    int32_t lr[2][144]{};
    int16_t pcm[288];
    lr[0][12] = -80000;
    lr[1][12] = 40000;
    gain.convert(lr, pcm);
    assert(pcm[24] == -32000 && pcm[25] == 16000);
    lr[0][12] = -10000;
    lr[1][12] = 5000;
    gain.convert(lr, pcm);
    assert(gain.gain > 0.4 && gain.gain < 0.43);
    // At default volume a mirrored gameplay signal and one Bink copy
    // should reach the same level. Menu clicks receive extra DRC gain.
    using namespace sonic_audio;
    assert(movie_level == 1 + game_drc && menu_drc > game_drc);
    MenuFade fade;
    assert(fade.update(false) == game_drc);
    assert(fade.update(true) == menu_drc);
    for (int i = 0; i < 299; ++i) assert(fade.update(false) > game_drc);
    assert(fade.update(false) == game_drc);
    int32_t surround[6][144]{};
    int16_t out[6 * 144];
    surround[2][1] = int32_t(4000 * movie_level);
    gain = {};
    gain.convert(surround, out);
    assert(out[8] == 14000);
    surround[0][1] = int32_t(-16000 * (1 + menu_drc));
    surround[1][1] = -surround[0][1] / 2;
    gain.convert(surround, out);
    assert(out[6] == -32000 && out[7] == 16000);
    for (auto sample : out) assert(std::abs(int(sample)) <= 32000);
}
