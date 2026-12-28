#include "directx.h"

#include <dwmapi.h>
#include <imgui/imgui.h>
#include <imgui/backends/imgui_impl_win32.h>
#include <imgui/backends/imgui_impl_dx11.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

static constexpr wchar_t kClassName[] = L"DirectXOverlay";
static constexpr DWORD kBaseExStyle =
WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_TRANSPARENT;

static LRESULT CALLBACK wnd_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (ImGui_ImplWin32_WndProcHandler(h, msg, wp, lp))
        return TRUE;

    if (msg == WM_CLOSE || msg == WM_DESTROY) {
        directx::running = false;
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static void apply_click_through(bool click_through) {
    LONG_PTR style = GetWindowLongPtrW(directx::hwnd, GWL_EXSTYLE);
    if (click_through) style |= WS_EX_TRANSPARENT;
    else               style &= ~WS_EX_TRANSPARENT;
    SetWindowLongPtrW(directx::hwnd, GWL_EXSTYLE, style);
    SetWindowPos(directx::hwnd, nullptr, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
        SWP_FRAMECHANGED | SWP_NOACTIVATE);
}

bool directx::create() {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = &wnd_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = kClassName;

    if (!RegisterClassExW(&wc))
        return false;

    const int w = GetSystemMetrics(SM_CXSCREEN);
    const int h = GetSystemMetrics(SM_CYSCREEN);

    hwnd = CreateWindowExW(
        kBaseExStyle,
        kClassName, L"",
        WS_POPUP,
        0, 0, w, h,
        nullptr, nullptr, wc.hInstance, nullptr
    );
    if (!hwnd)
        return false;

    SetLayeredWindowAttributes(hwnd, 0, 255, LWA_ALPHA);

    MARGINS margins = { -1, -1, -1, -1 };
    DwmExtendFrameIntoClientArea(hwnd, &margins);

    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
    D3D_FEATURE_LEVEL obtained{};

    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
        levels, _countof(levels), D3D11_SDK_VERSION, &sd,
        &swapchain, &device, &obtained, &context
    );
    if (FAILED(hr)) {
        hr = D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0,
            levels, _countof(levels), D3D11_SDK_VERSION, &sd,
            &swapchain, &device, &obtained, &context
        );
    }
    if (FAILED(hr))
        return false;

    ID3D11Texture2D* back = nullptr;
    if (FAILED(swapchain->GetBuffer(0, IID_PPV_ARGS(&back))))
        return false;
    hr = device->CreateRenderTargetView(back, nullptr, &rtv);
    back->Release();
    if (FAILED(hr))
        return false;

    RECT client{};
    GetClientRect(hwnd, &client);
    ctx->screen_width = client.right - client.left;
    ctx->screen_height = client.bottom - client.top;

    drawsystem->initialize(device, context, hwnd);

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    return true;
}

void directx::destroy() {
    if (ImGui::GetCurrentContext()) {
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
    }

    if (rtv) { rtv->Release();       rtv = nullptr; }
    if (swapchain) { swapchain->Release(); swapchain = nullptr; }
    if (context) { context->Release();   context = nullptr; }
    if (device) { device->Release();    device = nullptr; }
    if (hwnd) { DestroyWindow(hwnd);  hwnd = nullptr; }
    if (wc.lpszClassName)
        UnregisterClassW(wc.lpszClassName, wc.hInstance);

    running = true;
}

bool directx::pump() {
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) { running = false; return false; }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return running;
}

void directx::begin_frame() {
    if (ctx->menu_open != last_menu_open) {
        apply_click_through(!ctx->menu_open);
        last_menu_open = ctx->menu_open;
    }

    context->OMSetRenderTargets(1, &rtv, nullptr);
    const float clear[4] = { 0.f, 0.f, 0.f, 0.f };
    context->ClearRenderTargetView(rtv, clear);

    drawsystem->start_paint();
}

void directx::end_frame() {
    drawsystem->finish_paint();
    swapchain->Present(0, 0);
}