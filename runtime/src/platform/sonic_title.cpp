// Keep the SDK's SDL window creation, flags, GamePad and FPS text intact.
#include <SDL3/SDL.h>
#include <string>
#include "../runtime.h"
#include <string_view>

static std::string game_title(const char* title) {
    std::string value = title ? title : "";
    return value;
}
extern "C" SDL_Window* __real_SDL_CreateWindow(const char*,int,int,SDL_WindowFlags);
extern "C" SDL_Window* __wrap_SDL_CreateWindow(const char* title,int w,int h,SDL_WindowFlags flags) {
    auto window = __real_SDL_CreateWindow(game_title(title).c_str(),w,h,flags);
    if (window) LOG("[display] %s (%dx%d)",SDL_GetWindowTitle(window),w,h);
    return window;
}
extern "C" bool __real_SDL_SetWindowTitle(SDL_Window*,const char*);
extern "C" bool __wrap_SDL_SetWindowTitle(SDL_Window* window,const char* title) {
    const auto name = game_title(title);
    static uint64_t last = 0;
    if (SDL_GetTicks() - last >= 10000) {
        LOG("[display] %s (hidden=%d)",name.c_str(),int(bool(SDL_GetWindowFlags(window)&SDL_WINDOW_HIDDEN)));
        last = SDL_GetTicks();
    }
    return __real_SDL_SetWindowTitle(window,name.c_str());
}


#include "sonic_warmup.h"
#include <windows.h>
#include <cstdio>
#include <algorithm>

// Keep GDI off the Vulkan swapchain HWND. A separate child owns the
// progress display until the first guest frame, even on a warm cache.
void sonic::draw_warmup(SDL_Window* window, int percent) {
    static HWND hwnd;
    if (percent<0) {
        if (hwnd) DestroyWindow(hwnd);
        hwnd=nullptr;
        return;
    }
    if (!window || SDL_GetWindowFlags(window)&SDL_WINDOW_HIDDEN) return;
    auto parent = static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(window),
                                                        SDL_PROP_WINDOW_WIN32_HWND_POINTER,nullptr));
    RECT area{};
    if (!parent || !GetClientRect(parent,&area) || !area.right || !area.bottom) return;
    if (!hwnd) hwnd = CreateWindowExW(0,L"STATIC",L"",WS_CHILD|WS_VISIBLE|SS_BLACKRECT,
        0,0,area.right,area.bottom,parent,nullptr,GetModuleHandleW(nullptr),nullptr);
    if (!hwnd) return;
    SetWindowPos(hwnd,HWND_TOP,0,0,area.right,area.bottom,SWP_NOACTIVATE);
    UpdateWindow(hwnd);
    HDC screen = GetDC(hwnd);
    if (!screen) return;
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP buffer = CreateCompatibleBitmap(screen, area.right, area.bottom);
    if (dc && buffer) {
        auto old = SelectObject(dc, buffer);
        FillRect(dc, &area, (HBRUSH)GetStockObject(BLACK_BRUSH));
        if (percent >= 0) {
            int w = std::min(area.right * 2 / 3, 480L);
            int x = (area.right - w) / 2, y = area.bottom / 2;
            auto font = CreateFontW(-std::clamp(w / 20, 12, 24), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
            auto prev = SelectObject(dc, font);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(245,248,255));
            char label[64];
            std::snprintf(label, sizeof label, "Loading / Compiling Shaders... %d%%", percent);
            RECT text{0, 0, area.right, y - 10};
            DrawTextA(dc, label, -1, &text, DT_CENTER | DT_BOTTOM | DT_SINGLELINE);
            SelectObject(dc, prev);
            DeleteObject(font);
            RECT bar{x, y + 6, x + w, y + 14};
            auto brush = (HBRUSH)GetStockObject(DC_BRUSH);
            SetDCBrushColor(dc, RGB(45,50,59));
            FillRect(dc, &bar, brush);
            bar.right = x + w * percent / 100;
            SetDCBrushColor(dc, RGB(58,191,241));
            FillRect(dc, &bar, brush);
        }
        BitBlt(screen, 0, 0, area.right, area.bottom, dc, 0, 0, SRCCOPY);
        SelectObject(dc, old);
    }
    if (buffer) DeleteObject(buffer);
    if (dc) DeleteDC(dc);
    ReleaseDC(hwnd, screen);
}
