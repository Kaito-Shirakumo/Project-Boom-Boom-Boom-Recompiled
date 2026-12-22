// Windows Sonic SDK test. Run with the same ppc.h as the guest translation.
#include "../src/sonic_parallel.h"
#include <assert.h>
#include <windows.h>

static void point(uint32_t p, float x, float y, float z, unsigned action) {
    stf32(p, x);
    stf32(p + 4, y);
    stf32(p + 8, z);
    st32(p + 12, action << 24 | 0x010203);
}

int main(void) {
    void *base = PPC_MEM_BASE + 0x10000000;
    void *allocation = VirtualAlloc(base, 0x1500000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    assert(allocation == base);
    const uint32_t sonic = 0x11000000, amy = 0x11004000;
    const uint32_t se = 0x11008000, ae = 0x11009000;
    st32(0x1066C728, 4);
    st32(0x114707A4, sonic);
    st32(0x114707B0, amy);
    st32(sonic + 8, se);
    st32(amy + 8, ae);
    st8(amy + 0x1C10, 1);
    stf32(ae + 0x6C, 915);
    uint32_t ai = sonic + 0x20D8;
    for (unsigned head = 0; head < 64; head++) {
        st16(ai + 0x320, head);
        st16(ai + 0x322, (head + 8) & 63);
        point(parallel_point(ai, head), 1113.5f, 903, 65, 9);
        point(parallel_point(ai, head + 1), 1104.5f, 903, 65, 0);
        stf32(ae + 0x5C, 1121);
        st8(sonic + 0x1C10, 1);
        parallel_approach(ai, 8);
        assert(ld16(ai + 0x320) == head);
        st8(sonic + 0x1C10, 0);
        parallel_approach(ai, 8);
        assert(ld16(ai + 0x320) == ((head - 1) & 63));
        assert(parallel_match(parallel_point(ai, head), 1113.5f, 903, 65, 9));
        assert(parallel_wait(ai));
        stf32(ae + 0x5C, 1119);
        assert(!parallel_wait(ai));
    }
    ai = amy + 0x20D8;
    st8(sonic + 0x1C10, 1);
    st8(amy + 0x1C10, 0);
    stf32(se + 0x5C, 1061.5f);
    stf32(se + 0x6C, 800);
    st16(ai + 0x322, 5);
    point(parallel_point(ai, 0), 1064.75f, 812, 50, 1);
    point(parallel_point(ai, 1), 1066, 812, 55, 2);
    assert(parallel_wait(ai));
    stf32(se + 0x5C, 1063);
    assert(!parallel_wait(ai));
    stf32(se + 0x5C, 1061.5f);
    st32(ai + 12, 9);
    assert(!parallel_wait(ai));
    st32(ai + 12, 0);
    point(parallel_point(ai, 1), 1067, 812, 55, 2);
    assert(!parallel_wait(ai));
    VirtualFree(allocation, 0, MEM_RELEASE);
}
