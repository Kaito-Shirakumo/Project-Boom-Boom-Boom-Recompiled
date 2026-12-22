#include "runtime.h"

// Local wireless is unavailable. The library constructor has no guest
// objects to register until UDS networking is implemented.
extern "C" void imp_nn_uds___sti___11_uds_Api_cpp_f5d9abb2(Cpu*) {}

#include <mutex>
#include <condition_variable>
#include <cstring>

uint32_t console_language();
HLE(coreinit, MCP_Open) { ret(c,1); }
HLE(coreinit, MCP_Close) { ret(c,0); }
HLE(coreinit, MCP_GetSysProdSettings) {
    uint32_t out = arg(c,1);
    if (!out || arg(c,0)!=1) return ret(c,-1);
    std::memset(mem::ptr(out),0,0x46);
    // The US language table falls back to English for German and Italian.
    auto language = console_language();
    st32(out,language==0 ? 1 : (language==3 || language==4 ? 4 : 2));
    ret(c,0);
}
HLE(nn_act, IsNetworkAccount__Q2_2nn3actFv) { ret(c,0); }

namespace {
std::mutex sem_lock;
std::condition_variable changed;
}
HLE(coreinit, OSInitSemaphore) {
    std::lock_guard lock(sem_lock);
    st32(arg(c,0)+12,arg(c,1));
}
HLE(coreinit, OSSignalSemaphore) {
    std::lock_guard lock(sem_lock);
    auto address = arg(c,0)+12, n = ld32(address);
    st32(address,n+1);
    changed.notify_all();
    ret(c,n);
}
HLE(coreinit, OSTryWaitSemaphore) {
    std::lock_guard lock(sem_lock);
    auto address = arg(c,0)+12, n = ld32(address);
    if (int32_t(n)>0) st32(address,n-1);
    ret(c,n);
}
HLE(coreinit, OSWaitSemaphore) {
    auto address = arg(c,0)+12;
    BlockingScope block;
    std::unique_lock lock(sem_lock);
    changed.wait(lock,[&]{return int32_t(ld32(address))>0;});
    auto n = ld32(address);
    st32(address,n-1);
    ret(c,n);
}

HLE(coreinit, FSChangeDir) {
    auto dir = mem::read_cstr(arg(c,2));
    ret(c,dir == "/vol/content" || dir == "/vol/content/" ? 0 : -6);
}
// The boot loader uses callback completion. Complete synchronously after
// the SDK releases its file locks, preserving the original callback context.
static void complete_fs(Cpu* c, PpcFunc op, uint32_t params) {
    auto client = arg(c,0), cmd = arg(c,1);
    if (!params || !ld32(params)) return ret(c,-1);
    auto cb = ld32(params), context = ld32(params+4);
    op(c);
    auto result = arg(c,0);
    guest_call(c,cb,{client,cmd,result,context});
    ret(c,0);
}
extern "C" void imp_coreinit_FSOpenFile(Cpu*);
HLE(coreinit, FSOpenFileAsync) { complete_fs(c,imp_coreinit_FSOpenFile,arg(c,6)); }
extern "C" void imp_coreinit_FSCloseFile(Cpu*);
HLE(coreinit, FSCloseFileAsync) { complete_fs(c,imp_coreinit_FSCloseFile,arg(c,4)); }
extern "C" void imp_coreinit_FSReadFile(Cpu*);
HLE(coreinit, FSReadFileAsync) { complete_fs(c,imp_coreinit_FSReadFile,ld32(c->r[1]+8)); }
extern "C" void imp_coreinit_FSWriteFile(Cpu*);
HLE(coreinit, FSWriteFileAsync) { complete_fs(c,imp_coreinit_FSWriteFile,ld32(c->r[1]+8)); }
extern "C" void imp_coreinit_FSGetStatFile(Cpu*);
HLE(coreinit, FSGetStatFileAsync) { complete_fs(c,imp_coreinit_FSGetStatFile,arg(c,5)); }

extern "C" void imp_snd_core_AXRegisterAppFrameCallback(Cpu*);
extern "C" void imp_snd_core_AXDeregisterAppFrameCallback(Cpu*);
HLE(snd_core, AXRegisterFrameCallback) {
    static uint32_t previous;
    static std::mutex lock;
    std::lock_guard guard(lock);
    uint32_t next = arg(c,0), old = previous;
    if (old) {
        c->r[3] = old;
        imp_snd_core_AXDeregisterAppFrameCallback(c);
    }
    if (next) {
        c->r[3] = next;
        imp_snd_core_AXRegisterAppFrameCallback(c);
    }
    previous = next;
    ret(c,old);
}
HLE(snd_core, AXGetDRCVSMode) {
    if (!arg(c,0)) return ret(c,-1);
    st32(arg(c,0),0);
    ret(c,0);
}

HLE(gx2, GX2InitPolygonControlReg) {
    auto bit = [&](int i,int shift) { return (arg(c,i)&1u)<<shift; };
    st32(arg(c,0),bit(1,2)|bit(2,0)|bit(3,1)|((arg(c,4)&3)<<3)|
         ((arg(c,5)&7)<<5)|((arg(c,6)&7)<<8)|bit(7,11)|
         ((ld32(c->r[1]+8)&1)<<12)|((ld32(c->r[1]+12)&1)<<13));
}
namespace {
uint32_t gx_alloc, gx_free;
}
HLE(gx2, GX2RSetAllocator) {
    gx_alloc = arg(c,0);
    gx_free = arg(c,1);
}
HLE(gx2, GX2RCreateBuffer) {
    auto b = arg(c,0);
    uint64_t bytes = uint64_t(ld32(b+4))*ld32(b+8);
    if (!gx_alloc || !bytes || bytes>0xffffff00u) return ret(c,0);
    auto ptr = guest_call(c,gx_alloc,{ld32(b),(uint32_t(bytes)+255u)&~255u,256});
    st32(b+12,ptr);
    ret(c,ptr!=0);
}
HLE(gx2, GX2RLockBufferEx) { ret(c,ld32(arg(c,0)+12)); }
HLE(gx2, GX2RUnlockBufferEx) { /* Unified host memory is coherent. */ }
HLE(gx2, GX2RDestroyBufferEx) {
    auto b = arg(c,0), ptr = ld32(b+12);
    if (ptr && gx_free) guest_call(c,gx_free,{ld32(b),ptr});
    st32(b+12,0);
}

HLE(gx2, GX2InitBlendControlReg) {
    auto out = arg(c,0);
    st32(out,arg(c,1)&7);
    st32(out+4,(arg(c,2)&31)|((arg(c,4)&7)<<5)|((arg(c,3)&31)<<8)|
         ((arg(c,6)&31)<<16)|((ld32(c->r[1]+8)&7)<<21)|
         ((arg(c,7)&31)<<24)|((arg(c,5)!=0u)<<29));
}
HLE(coreinit, DCTouchRange) { /* Prefetch hint only. */ }


#include "../gx2/gx2_cmd.h"
#include <atomic>
#include "sonic_ui.h"
#include "../input.h"
#include "../overlay/overlay.h"
static std::atomic<uint32_t> swap_interval{1};
extern "C" void __real_imp_gx2_GX2SetSwapInterval(Cpu*);
extern "C" void __wrap_imp_gx2_GX2SetSwapInterval(Cpu* c) {
    swap_interval = arg(c,0);
    __real_imp_gx2_GX2SetSwapInterval(c);
}
HLE(gx2, GX2GetSwapInterval) { ret(c,swap_interval.load()); }
HLE(gx2, GX2SetDepthOnlyControl) {
    gx2::set_reg(0xa200,(arg(c,0)?2u:0u)|(arg(c,1)?4u:0u)|((arg(c,2)&7)<<4));
}

// Bink assigns worker identifiers with a big-endian 64-bit fetch-add.
HLE(coreinit, OSAddAtomic64) {
    auto ptr = reinterpret_cast<uint64_t*>(mem::ptr(arg(c,0)));
    uint64_t raw = __atomic_load_n(ptr,__ATOMIC_SEQ_CST);
    const auto increment = arg64(c,5);
    for (;;) {
        auto old = __builtin_bswap64(raw);
        if (__atomic_compare_exchange_n(ptr,&raw,__builtin_bswap64(old+increment),
                                        false,__ATOMIC_SEQ_CST,__ATOMIC_SEQ_CST))
            return ret64(c,old);
    }
}

#include <cstdio>
#include <chrono>

// A press expires if the DRC update loop was suspended (e.g. while loading).
using ScannerClock = std::chrono::steady_clock;
static std::atomic<ScannerClock::time_point> scanner_press{ScannerClock::time_point{}};
extern "C" void sonic_scanner_update(Cpu* c) {
    auto press = scanner_press.exchange({});
    if (press == ScannerClock::time_point{} || ScannerClock::now()-press > std::chrono::milliseconds(200)) return;
    // Match VisionCallback (030947E8), including the toggle cooldown.
    // RequestDRCMode handles both directions, story unlocks and gameplay locks.
    uint32_t vars = ld32(0x1066A7E0);
    if (!vars || ldf32(vars+0x6FC) > 0) return;
    Cpu saved = *c;
    uint32_t actor = guest_call(c, 0x031F540C, {0});
    uint32_t input = actor ? ld32(actor + 0x1AD4) : 0;
    bool ok = input && guest_call(c, 0x03263140, {input, 1});
    *c = saved;
    if (getenv("SONIC_TEST_PAD"))
        LOG("[scanner] actor=%08X unlocked=%d accepted=%d active=%d", actor, !ld8(c->r[3]+0x35), ok, ld8(0x10669C61));
}
#include <mutex>
#include <string>
#include <array>
namespace {
struct PromptLine {
    uint32_t id;
    std::array<std::u16string,3> translations;
};
std::mutex promptLock;
PromptLine promptLines[]={{0x315b3ee8},{0xaf14b172},{0xdf7e45fd},{0x88d5b8b5}};
}
extern "C" void sonic_tutorial(uint32_t data, uint32_t length) {
    if (!data || length > UINT32_MAX-data || length<16 || ld32(data+4)!=2) return;
    if(sonic_ui::tutorials(ppc_ptr(data),length)) LOG("[scanner] localized three scanner hints");
    auto n=ld32(data);
    if(n>(length-16)/8)return;
    std::lock_guard lock(promptLock);
    for(uint32_t i=0;i<n;++i){
        auto id=ld32(data+16+i*4);
        for(auto& line:promptLines)if(id==line.id){
            auto pos=ld32(data+16+4*(n+i));
            if(pos>=(length-16-8*n)/2)continue;
            std::u16string original;
            for(auto j=16+8*n+2*pos;j+1<length && original.size()<512;j+=2){
                auto ch=ld16(data+j);if(!ch)break;
                original+=char16_t(ch);
            }
            if(original.size()==512)continue;
            line.translations.fill(original);
            for(int f:{2,3}){
                auto& text=line.translations[f-1];
                auto replace=[&](std::u16string_view token,std::u16string_view name){
                    auto at=text.find(token);
                    if(at!=text.npos && name.size()<=token.size())text.replace(at,token.size(),name);
                };
                replace(u"$inputRoadEvadeL",f==2?u"L2":u"LT");
                replace(u"$inputRoadEvadeR",f==2?u"R2":u"RT");
                replace(u"Select-Taste (-)",f==2?u"Create-Taste":u"View-Taste");
                replace(u"Select (-)",f==2?u"Create":u"View");
                replace(u"\u30bb\u30ec\u30af\u30c8\u30dc\u30bf\u30f3 (-)",f==2?u"Create\u30dc\u30bf\u30f3":u"View\u30dc\u30bf\u30f3");
            }
        }
    }
}
// text_get returns a pointer into the loaded UTF-16BE table. Restore from
// the original on layout changes, only within a verified string's capacity.
extern "C" void sonic_prompt_text(uint32_t id,uint32_t ptr){
    for(auto& line:promptLines)if(line.id==id && ptr && ptr<UINT32_MAX-1024){
        std::lock_guard lock(promptLock);
        auto& next=line.translations[sonic::layout()-1];
        if(next.empty())return;
        for(auto& old:line.translations){
            unsigned i=0;
            while(i<old.size() && ld16(ptr+2*i)==old[i])++i;
            if(i!=old.size() || ld16(ptr+2*i))continue;
            if(next!=old){
                for(i=0;i<next.size();++i)st16(ptr+2*i,next[i]);
                st16(ptr+2*i,0);
            }
            return;
        }
    }
}
extern "C" uint32_t sonic_actions_capacity(uint32_t size) {
    return sonic_ui::actions_capacity(size);
}
extern "C" void sonic_control_layout(uint32_t data,uint32_t size,uint32_t start) {
    if(data && size<=UINT32_MAX-data) sonic_ui::select_controls(ppc_ptr(data),size,start);
}
extern "C" void sonic_logbook(uint32_t object) {
    uint32_t data = ld32(object+8);
    if (!data) return;
    uint32_t size = ld32(object+12);
    if (sonic_ui::logbook(ppc_ptr(data),size))
        LOG("[display] LogbookView locked to GamePad Only");
    if (size == sonic_ui::controls_size) {
        auto added = sonic_ui::scanner_label(ppc_ptr(data),size,console_language());
        if (added) {
            st32(object+12,size+added);
            LOG("[scanner] ControllerDRCView label installed");
        }
    }
}
static std::atomic<uint32_t> road_triggers{0};
// UpdateMovement branches to NewRoad only for state 0x44 (0320A74C).
// Each actual road update authorizes one VPAD sample. Never dereference
// the saved actor address on the input thread or carry gas across a state exit.
static std::atomic<uint32_t> road_gas_actor{0};
extern "C" void sonic_road_cancel(uint32_t actor) {
    road_gas_actor.compare_exchange_strong(actor, 0);
}
extern "C" void sonic_road_gas(uint32_t actor, uint32_t zip) {
    const uint32_t pad = ld32(actor + 0x1AD4);
    if (zip || ld32(actor + 0x1B48) != 0x44 || !ld8(actor + 0x1C10) ||
        !pad || ld32(pad + 8) != 0) {
        sonic_road_cancel(actor);
        return;
    }
    road_gas_actor = actor;
}
static bool road_gas_sample() {
    if (!road_gas_actor.exchange(0) || overlay::blocks_input()) return false;
    // Same pause and cinematic camera guards as the game's DRC input.
    const auto env = ld32(0x106393FC), camera = ld32(0x1066A234);
    return env && camera && !ld8(env + 0x16D) && !ld8(camera + 0x4B90);
}
extern "C" int sonic_road_step(Cpu* c) {
    const uint32_t actor = c->r[30];
    const uint32_t pad = ld32(actor + 0x1AD4);
    // IsPlayerControlled and GetByControllerIndex(0). Keep AI and P2 native.
    if (!pad || !ld8(actor + 0x1C10) || ld32(pad + 8) != 0) return 0;
    const auto edges = road_triggers.exchange(0);
    c->r[29] = int(bool(edges & input::kZR)) - int(bool(edges & input::kZL));
    return 1;
}
extern "C" void __real_imp_vpad_VPADRead(Cpu*);
extern "C" void __wrap_imp_vpad_VPADRead(Cpu* c) {
    auto st = arg(c,1);
    __real_imp_vpad_VPADRead(c);
    static const char* script = getenv("SONIC_TEST_PAD");
    if (!st || arg(c,0)!=1) return;
    // Optional headless input test: VPAD read ranges and button masks.
    if (script) {
        static unsigned mask=0, reads=0;
        ++reads;
        unsigned next = 0;
        if (FILE* f = fopen(script,"r")) {
            unsigned begin, end, buttons;
            while (fscanf(f,"%u %u %x",&begin,&end,&buttons)==3)
                if (reads>=begin && reads<=end) next |= buttons;
            fclose(f);
        }
        if (mask!=next || reads%120==0) LOG("[test] VPAD read %u mask %04X",reads,next);
        st32(st,ld32(st)|next);
        st32(st+4,ld32(st+4)|(next&~mask));
        st32(st+8,ld32(st+8)|(mask&~next));
        mask = next;
    }
    if (road_gas_sample()) stf32(st + 0x10, 1.0f);
    constexpr uint32_t minus = 4;
    // One lane step per pull. Release discards unused presses from other modes.
    road_triggers.fetch_and(ld32(st));
    road_triggers.fetch_or(ld32(st+4) & (input::kZL | input::kZR));
    if (ld32(st+4) & minus) scanner_press = ScannerClock::now();
    for (unsigned offset : {0u,4u,8u}) st32(st+offset,ld32(st+offset) & ~minus);
}

HLE(gx2, GX2SetCullOnlyControl) {
    gx2::set_reg(0xa205,(2u<<5)|(2u<<8)|((arg(c,0)&1)<<2)|(arg(c,1)&1)|((arg(c,2)&1)<<1));
}
