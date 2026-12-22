// Included only in the Sonic Lua translation unit, after funcs.h.
#include <setjmp.h>
#include <stdlib.h>

// The PPC setjmp saves guest registers, but cannot save a native continuation
// in a helper that has already returned. Keep one live around luaD_rawrunprotected's
// callback. Nested protected calls have distinct guest jump buffers.
typedef struct SonicLuaFrame {
    struct SonicLuaFrame *outer;
    Cpu *cpu;
    uint32_t buffer;
    jmp_buf resume;
} SonicLuaFrame;

static _Thread_local SonicLuaFrame *sonic_lua_top;

static void sonic_lua_dispatch(Cpu *c) {
    SonicLuaFrame frame;
    frame.outer = sonic_lua_top;
    frame.cpu = c;
    frame.buffer = c->r[1] + 0x10;
    sonic_lua_top = &frame;
    if (setjmp(frame.resume) == 0)
        ppc_dispatch(c);
    sonic_lua_top = frame.outer;
}

static _Noreturn void sonic_lua_throw(Cpu *c) {
    SonicLuaFrame *frame = sonic_lua_top;
    while (frame && (frame->cpu != c || frame->buffer != c->r[3]))
        frame = frame->outer;
    if (!frame) {
        ppc_trap(c, 0x02466C8C);
        abort();
    }
    // Let the guest restore SP, LR and nonvolatile registers. Resume at
    // 02466D20 so Lua unlinks the handler and returns its actual error code.
    f_04162ADC(c);
    longjmp(frame->resume, 1);
}
