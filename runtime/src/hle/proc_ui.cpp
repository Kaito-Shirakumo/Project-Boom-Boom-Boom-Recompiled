#include "runtime.h"
#include "proc_ui.h"
#include <algorithm>
#include <chrono>
#include <deque>
#include <mutex>
#include <vector>

namespace proc_ui {
enum State : unsigned { Foreground, Background, Releasing, Exiting };
struct Callback { unsigned type, fn, context, priority; };
static std::mutex lock;
static std::vector<Callback> callbacks;
static std::deque<Event> pending;
static State state = Foreground;
static unsigned save, context;
static bool running, dispatching, quitting;

void post(Event event) {
    std::lock_guard guard(lock);
    if (!running || quitting) return;
    if (event == Exit) quitting = true;
    pending.push_back(event);
}
bool exit_pending() {
    std::lock_guard guard(lock);
    return running && quitting && (dispatching || state != Exiting);
}
static void init(unsigned fn, unsigned arg) {
    std::lock_guard guard(lock);
    if (running) return;
    running = true;
    state = Foreground;
    save = fn;
    context = arg;
    quitting = false;
    LOG("[proc_ui] Sonic Boom: Rise of Lyric Recompiled in foreground");
}
static State current() {
    std::lock_guard guard(lock);
    return state;
}
static void process(Cpu* c, bool sub) {
    using namespace std::chrono;
    const bool block = arg(c,0) != 0;
    // A worker can poll in a tight loop while holding a guest core. Give
    // other runnable threads time on that core without suspending the host.
    if (sub && block) {
        static thread_local auto start = steady_clock::now();
        static thread_local unsigned burst = 0;
        auto now = steady_clock::now();
        if (now-start > milliseconds(2)) { start=now; burst=0; }
        if (++burst >= 16) {
            static thread_local bool reported = false;
            if (!reported) {
                LOG("[proc_ui] yielding guest core during rapid worker polling (lr=%08X)", c->lr);
                reported = true;
            }
            burst=0;
            threads::park_sleep_until(now+microseconds(250));
        }
    }
    for (;;) {
        std::unique_lock guard(lock);
        if (!running || dispatching) return ret(c,state);
        if (pending.empty() || (state==Releasing && pending.front()!=Exit)) {
            if (state!=Background || !block) return ret(c,state);
            guard.unlock();
            threads::park_sleep_until(steady_clock::now()+milliseconds(2));
            continue;
        }
        auto event=pending.front();
        pending.pop_front();
        if (event==Release && state!=Foreground) continue;
        if (event==Acquire && state!=Background) continue;
        if (event==Release) state=Releasing;
        if (event==Acquire) state=Foreground;
        if (event==Exit) state=Exiting;
        dispatching=true;
        auto list=callbacks;
        auto fn=save, data=context;
        guard.unlock();
        // Never hold the lifecycle lock across reentrant PowerPC code.
        for (auto cb:list)
            if (cb.type==event) guest_call(c,cb.fn,{cb.context});
        if (fn && (event==Release || event==Exit)) guest_call(c,fn,{data});
        guard.lock();
        dispatching=false;
        if (state==Exiting || state==Releasing) return ret(c,state);
    }
}
}
HLE(proc_ui, ProcUIInit) { proc_ui::init(arg(c,0),0); }
HLE(proc_ui, ProcUIInitEx) { proc_ui::init(arg(c,0),arg(c,1)); }
HLE(proc_ui, ProcUIProcessMessages) { proc_ui::process(c,false); }
HLE(proc_ui, ProcUISubProcessMessages) { proc_ui::process(c,true); }
HLE(proc_ui, ProcUIGetState) { ret(c,proc_ui::current()); }
HLE(proc_ui, ProcUIInShutdown) { ret(c,proc_ui::current()==proc_ui::Exiting); }
HLE(proc_ui, ProcUIRegisterCallback) {
    using namespace proc_ui;
    Callback cb{arg(c,0),arg(c,1),arg(c,2),arg(c,3)};
    if (!cb.fn || cb.type>HomeDenied) return;
    std::lock_guard guard(proc_ui::lock);
    callbacks.insert(std::upper_bound(callbacks.begin(),callbacks.end(),cb,
        [](auto a,auto b){return a.priority<b.priority;}),cb);
}
HLE(proc_ui, ProcUIDrawDoneRelease) {
    using namespace proc_ui;
    std::lock_guard guard(proc_ui::lock);
    if (state==Releasing) state=Background;
}
HLE(proc_ui, ProcUIShutdown) {
    using namespace proc_ui;
    std::lock_guard guard(proc_ui::lock);
    running=false;
    callbacks.clear();
    pending.clear();
    save=context=0;
}
