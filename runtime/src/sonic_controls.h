#pragma once
#include "ppc.h"
#include "sonic_stream.h"
void sonic_scanner_update(Cpu*);
void sonic_prompt_text(uint32_t, uint32_t);
void sonic_tutorial(uint32_t, uint32_t);
void sonic_control_layout(uint32_t, uint32_t, uint32_t);
void sonic_logbook(uint32_t);
uint32_t sonic_actions_capacity(uint32_t);
int sonic_road_step(Cpu*);
void sonic_road_gas(uint32_t actor, uint32_t zip);
void sonic_road_cancel(uint32_t actor);

static inline void sonic_stream_batch(Cpu* c) {
    uint32_t src = c->r[31], dst = c->r[26], avail = c->r[30], left = c->r[25];
    uint32_t base = c->r[23];
    if (avail < 8 || dst < base || avail > UINT32_MAX-src || left > UINT32_MAX-dst ||
        (src < dst+left && src+avail > base)) return;
    uint32_t cap = left < 65536 ? left : 65536;
    // Keep diagnostic write tracking and the guest scheduler intact.
#ifdef WWHD_WRITE_WATCH
    for (uint32_t i=dst>>11; cap && i<=((dst+cap-1)>>11); ++i)
        if (wwhd_ww_bm[i]) return;
#endif
    unsigned produced;
    unsigned used = sonic_stream_tokens(ppc_ptr(src), avail, ppc_ptr(dst), cap, dst-base, &produced);
    c->r[31] += used;
    c->r[30] -= used;
    c->r[26] += produced;
    c->r[25] -= produced;
    if (used) PPC_LOOP();
}
