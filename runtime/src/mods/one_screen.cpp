// The SDK references these layout queries. Sonic uses native TV routing
// and has no WWHD controller menu or Off-TV Play hooks.
#include "mods.h"
#include "../input.h"
namespace mods {
bool one_screen_enabled() { return false; }
bool one_screen_active() { return false; }
bool one_screen_next() { return false; }
void set_one_screen_next(bool) {}
bool one_screen_off_tv() { return false; }
void one_screen_pad(input::PadState&) {}
bool one_screen_hidden_pane(const char*) { return false; }
}
