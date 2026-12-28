#pragma once

#include "../link.h"

namespace directx
{
    inline HWND                    hwnd = nullptr;
    inline WNDCLASSEXW             wc{};
    inline ID3D11Device* device = nullptr;
    inline ID3D11DeviceContext* context = nullptr;
    inline IDXGISwapChain* swapchain = nullptr;
    inline ID3D11RenderTargetView* rtv = nullptr;
    inline bool                    running = true;
    inline bool                    last_menu_open = false;

    bool create();
    void destroy();
    bool pump();

    void begin_frame();
    void end_frame();

    inline bool is_running() { return running; }
}