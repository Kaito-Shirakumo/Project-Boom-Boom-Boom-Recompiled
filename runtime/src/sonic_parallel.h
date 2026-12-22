// Rise of Lyric, level01_lyricstomb. The outgoing S05 and S07 flowgraphs
// queue the next companion route on a timer, even during the input lock.
// Keep it in the guest's 64-entry BrbAIGoto ring until the player sets off.
#pragma once
#include "ppc.h"

static inline uint32_t parallel_point(uint32_t ai, unsigned index) {
    return ai + 0x324 + (index & 63) * 16;
}

static inline int parallel_match(uint32_t p, float x, float y, float z, unsigned action) {
    return ld8(p + 12) == action && ldf32(p) == x && ldf32(p + 4) == y && ldf32(p + 8) == z;
}

// Use the same actor list as 032DFDE4. Both heroes must be present, with
// exactly the expected one controlled. Never steer a second human player.
static inline uint32_t parallel_leader(uint32_t ai, unsigned partner) {
    if (ld32(0x1066C728) != 4) return 0;
    uint32_t actor = ld32(0x114707A4 + 4 * partner);
    uint32_t other = ld32(0x114707A4 + 4 * (3 - partner));
    if (!actor || actor + 0x20D8 != ai || !other || ld8(actor + 0x1C10) || !ld8(other + 0x1C10))
        return 0;
    return ld32(other + 8);
}

// After 031E4EE0 has accepted the S08 chain, give Sonic a walk from his
// spawn to the foot of the lower ramp before the original type-9 warp up to z=65.
// Copy the movement parameters from the next walking point. The warp and
// all subsequent jumps stay in the original order, including at ring wrap.
static inline void parallel_approach(uint32_t ai, unsigned count) {
    if (count != 8) return;
    unsigned head = ld16(ai + 0x320);
    if (((ld16(ai + 0x322) - head) & 63) != count) return;
    uint32_t first = parallel_point(ai, head), next = parallel_point(ai, head + 1);
    if (!parallel_match(first, 1113.5f, 903, 65, 9) ||
        !parallel_match(next, 1104.5f, 903, 65, 0) || !parallel_leader(ai, 0)) return;
    uint32_t approach = parallel_point(ai, head - 1);
    stf32(approach, 1117.75f);
    stf32(approach + 4, 903.f);
    stf32(approach + 8, 50.f);
    st32(approach + 12, ld32(next + 12));
    st16(ai + 0x320, (head - 1) & 63);
}

// Suppress only the route priority at the two entrances. Animation, physics
// and other AI tasks keep ticking. Leave already running routes alone.
static inline int parallel_wait(uint32_t ai) {
    unsigned head = ld16(ai + 0x320);
    unsigned pending = (ld16(ai + 0x322) - head) & 63;
    if ((pending != 5 && pending != 9) || ld32(ai + 12) == 9) return 0;
    uint32_t first = parallel_point(ai, head);
    if (pending == 5 && parallel_match(first, 1064.75f, 812, 50, 1) &&
        parallel_match(parallel_point(ai, head + 1), 1066, 812, 55, 2)) {
        uint32_t sonic = parallel_leader(ai, 3);
        return sonic && fabs(ldf32(sonic + 0x5C) - 1061.5f) < 1.f &&
               fabs(ldf32(sonic + 0x6C) - 800.f) < 1.f;
    }
    if (pending == 9 && parallel_match(first, 1117.75f, 903, 50, 0) &&
        parallel_match(parallel_point(ai, head + 1), 1113.5f, 903, 65, 9)) {
        uint32_t amy = parallel_leader(ai, 0);
        return amy && fabs(ldf32(amy + 0x5C) - 1121.f) < 1.f &&
               fabs(ldf32(amy + 0x6C) - 915.f) < 1.f;
    }
    return 0;
}

