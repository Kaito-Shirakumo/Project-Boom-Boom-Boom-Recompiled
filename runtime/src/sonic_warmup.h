#pragma once
#include <atomic>
#include <cstdint>
struct SDL_Window;
namespace sonic {
inline std::atomic<uint32_t> warm_done{}, warm_total{};
void draw_warmup(SDL_Window*, int);
}
