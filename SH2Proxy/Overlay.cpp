#include "stdafx.h"
#include "Overlay.h"
#include "UI.h"
#include <MinHook.h>
#include <d3d11.h>
#include <dxgi.h>
#include "imgui.h"
#include "backends/imgui_impl_win32.h"
#include "backends/imgui_impl_dx11.h"

typedef HRESULT(WINAPI* D3D11CreateDeviceAndSwapChain_t)(
    IDXGIAdapter* pAdapter,
    D3D_DRIVER_TYPE DriverType,
    HMODULE Software,
    UINT Flags,
    const D3D_FEATURE_LEVEL* pFeatureLevels,
    UINT FeatureLevels,
    UINT SDKVersion,
    const DXGI_SWAP_CHAIN_DESC* pSwapChainDesc,
    IDXGISwapChain** ppSwapChain,
    ID3D11Device** ppDevice,
    D3D_FEATURE_LEVEL* pFeatureLevel,
    ID3D11DeviceContext** ppImmediateContext);

typedef HRESULT(STDMETHODCALLTYPE* Present_t)(IDXGISwapChain* swapChain, UINT syncInterval, UINT flags);
typedef HRESULT(STDMETHODCALLTYPE* ResizeBuffers_t)(IDXGISwapChain* swapChain, UINT bufferCount,
    UINT width, UINT height, DXGI_FORMAT newFormat, UINT swapChainFlags);

static Present_t g_origPresent = nullptr;
static ResizeBuffers_t g_origResizeBuffers = nullptr;
static ID3D11Device* g_device = nullptr;
static ID3D11DeviceContext* g_context = nullptr;
static ID3D11RenderTargetView* g_renderTarget = nullptr;
static HWND g_hwnd = NULL;
static WNDPROC g_origWndProc = NULL;
static bool g_imguiInitialized = false;

static void OverlayLog(const char* msg) {
    FILE* f = nullptr;
    fopen_s(&f, "Overlay.log", "a");
    if (f) {
        fprintf(f, "%s\n", msg);
        fclose(f);
    }
}

static void CleanupRenderTarget() {
    if (g_renderTarget) {
        g_renderTarget->Release();
        g_renderTarget = nullptr;
    }
}

static bool CreateRenderTarget(IDXGISwapChain* swapChain) {
    CleanupRenderTarget();

    ID3D11Texture2D* backBuffer = nullptr;
    HRESULT hr = swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&backBuffer);
    if (FAILED(hr) || !backBuffer) {
        OverlayLog("ImGui DX11: failed to get backbuffer");
        return false;
    }

    hr = g_device->CreateRenderTargetView(backBuffer, NULL, &g_renderTarget);
    backBuffer->Release();

    if (FAILED(hr) || !g_renderTarget) {
        OverlayLog("ImGui DX11: failed to create render target");
        return false;
    }
    return true;
}

extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

static LRESULT CALLBACK WndProcHook(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (g_imguiInitialized && UI::IsVisible()) {
        if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam))
            return TRUE;

        ImGuiIO& io = ImGui::GetIO();
        if ((io.WantCaptureMouse && (msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST)) ||
            (io.WantCaptureKeyboard && (msg >= WM_KEYFIRST && msg <= WM_KEYLAST))) {
            return TRUE;
        }
    }
    return CallWindowProc(g_origWndProc, hwnd, msg, wParam, lParam);
}

static bool InitImGui(IDXGISwapChain* swapChain) {
    if (g_imguiInitialized)
        return true;

    DXGI_SWAP_CHAIN_DESC desc = {};
    if (FAILED(swapChain->GetDesc(&desc)) || !desc.OutputWindow) {
        OverlayLog("ImGui DX11: failed to get swapchain desc");
        return false;
    }
    g_hwnd = desc.OutputWindow;

    HRESULT hr = swapChain->GetDevice(__uuidof(ID3D11Device), (void**)&g_device);
    if (FAILED(hr) || !g_device) {
        OverlayLog("ImGui DX11: swapchain is not backed by ID3D11Device");
        return false;
    }
    g_device->GetImmediateContext(&g_context);
    if (!g_context) {
        OverlayLog("ImGui DX11: failed to get immediate context");
        return false;
    }

    if (!CreateRenderTarget(swapChain))
        return false;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = NULL;

    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 7.0f;
    style.FrameRounding = 4.0f;
    style.GrabRounding = 4.0f;

    ImGui_ImplWin32_Init(g_hwnd);
    ImGui_ImplDX11_Init(g_device, g_context);

    g_origWndProc = (WNDPROC)SetWindowLongPtr(g_hwnd, GWLP_WNDPROC, (LONG_PTR)WndProcHook);
    g_imguiInitialized = true;
    OverlayLog("ImGui DX11: initialized from game swapchain");
    return true;
}

static void RenderMenu() {
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    if (UI::IsVisible()) {
        bool open = true;
        ImGui::SetNextWindowSize(ImVec2(360.0f, 0.0f), ImGuiCond_FirstUseEver);
        ImGui::Begin("H1emu Patch Menu", &open, ImGuiWindowFlags_AlwaysAutoResize);

        const auto controls = UI::GetControlsSnapshot();
        for (size_t i = 0; i < controls.size(); ++i) {
            if (controls[i].type == UI::Control::Toggle && controls[i].boolState) {
                bool value = *controls[i].boolState;
                if (ImGui::Checkbox(controls[i].label.c_str(), &value)) {
                    *controls[i].boolState = value;
                    if (controls[i].onToggleChanged)
                        controls[i].onToggleChanged(value);
                }
            } else if (controls[i].type == UI::Control::Button && controls[i].action) {
                if (ImGui::Button(controls[i].label.c_str(), ImVec2(260.0f, 0.0f)))
                    controls[i].action();
            } else if (controls[i].type == UI::Control::Slider && controls[i].floatState) {
                float value = *controls[i].floatState;
                if (ImGui::SliderFloat(controls[i].label.c_str(), &value, controls[i].minValue, controls[i].maxValue, "%.1f")) {
                    *controls[i].floatState = value;
                    if (controls[i].onSliderChanged)
                        controls[i].onSliderChanged(value);
                }
            }
        }

        ImGui::Separator();
        ImGui::TextDisabled("Toggle: Ctrl+Shift+M or /ui");
        ImGui::End();

        if (!open)
            UI::SetVisible(false);
    }

    ImGui::Render();
    if (g_renderTarget) {
        g_context->OMSetRenderTargets(1, &g_renderTarget, NULL);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    }
}

static HRESULT STDMETHODCALLTYPE PresentHook(IDXGISwapChain* swapChain, UINT syncInterval, UINT flags) {
    if (!g_imguiInitialized)
        InitImGui(swapChain);

    if (g_imguiInitialized)
        RenderMenu();

    return g_origPresent(swapChain, syncInterval, flags);
}

static HRESULT STDMETHODCALLTYPE ResizeBuffersHook(IDXGISwapChain* swapChain, UINT bufferCount,
    UINT width, UINT height, DXGI_FORMAT newFormat, UINT swapChainFlags) {
    CleanupRenderTarget();
    HRESULT hr = g_origResizeBuffers(swapChain, bufferCount, width, height, newFormat, swapChainFlags);
    if (SUCCEEDED(hr) && g_imguiInitialized)
        CreateRenderTarget(swapChain);
    return hr;
}

static bool HookDxgiSwapChain() {
    HMODULE d3d11 = LoadLibraryA("d3d11.dll");
    if (!d3d11) {
        OverlayLog("ImGui DX11: d3d11.dll not found");
        return false;
    }

    auto createDeviceAndSwapChain = (D3D11CreateDeviceAndSwapChain_t)GetProcAddress(d3d11, "D3D11CreateDeviceAndSwapChain");
    if (!createDeviceAndSwapChain) {
        OverlayLog("ImGui DX11: D3D11CreateDeviceAndSwapChain not found");
        return false;
    }

    WNDCLASSEXA wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = "H1emuImGuiDummyWindow";
    RegisterClassExA(&wc);

    HWND hwnd = CreateWindowA(wc.lpszClassName, "", WS_OVERLAPPEDWINDOW,
        0, 0, 100, 100, NULL, NULL, wc.hInstance, NULL);
    if (!hwnd) {
        OverlayLog("ImGui DX11: failed to create dummy window");
        return false;
    }

    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount = 1;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 };
    D3D_FEATURE_LEVEL createdLevel = D3D_FEATURE_LEVEL_11_0;
    IDXGISwapChain* swapChain = nullptr;
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* context = nullptr;

    HRESULT hr = createDeviceAndSwapChain(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0,
        levels, ARRAYSIZE(levels), D3D11_SDK_VERSION, &sd,
        &swapChain, &device, &createdLevel, &context);

    if (FAILED(hr)) {
        hr = createDeviceAndSwapChain(NULL, D3D_DRIVER_TYPE_WARP, NULL, 0,
            levels, ARRAYSIZE(levels), D3D11_SDK_VERSION, &sd,
            &swapChain, &device, &createdLevel, &context);
    }

    if (FAILED(hr) || !swapChain) {
        DestroyWindow(hwnd);
        UnregisterClassA(wc.lpszClassName, wc.hInstance);
        OverlayLog("ImGui DX11: failed to create dummy swapchain");
        return false;
    }

    void** vtbl = *(void***)swapChain;
    MH_CreateHook(vtbl[8], PresentHook, (void**)&g_origPresent);       // IDXGISwapChain::Present
    MH_EnableHook(vtbl[8]);
    MH_CreateHook(vtbl[13], ResizeBuffersHook, (void**)&g_origResizeBuffers); // ResizeBuffers
    MH_EnableHook(vtbl[13]);

    if (context) context->Release();
    if (device) device->Release();
    if (swapChain) swapChain->Release();
    DestroyWindow(hwnd);
    UnregisterClassA(wc.lpszClassName, wc.hInstance);

    OverlayLog("ImGui DX11: DXGI Present hook installed");
    return true;
}

void Overlay::Init() {
    OverlayLog("Overlay::Init ImGui DX11");
    HookDxgiSwapChain();
    UI::InitInput();
}
