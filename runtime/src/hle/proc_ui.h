#pragma once
namespace proc_ui {
enum Event : unsigned { Acquire, Release, Exit, NetStart, NetStop, HomeDenied };
void post(Event event);
bool exit_pending();
}
