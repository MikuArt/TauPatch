#include "render/d3d9_hooks.h"

#include "core/fps_meter.h"
#include "core/iat.h"
#include "core/log.h"
#include "core/settings.h"
#include "fixes/logic.h"
#include "fixes/main_menu.h"
#include "fixes/vsync.h"
#include "render/anisotropy.h"
#include "render/frame_limiter.h"
#include "ui/menu.h"
#include "ui/theme.h"

#include <d3d9.h>
#include <imgui.h>
#include <imgui_impl_dx9.h>
#include <imgui_impl_win32.h>
#include <safetyhook.hpp>

#include <atomic>
#include <iterator>
#include <mutex>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace tp::render {
namespace {
// vtable indices
constexpr size_t kD3D9CreateDevice = 16;
constexpr size_t kDeviceReset = 16;
constexpr size_t kDevicePresent = 17;

using Direct3DCreate9Fn = IDirect3D9*(WINAPI*)(UINT);
Direct3DCreate9Fn g_origCreate9 = nullptr;

// Inline hooks on the functions the vtables point to: they cover every object of the
// class (the game may create several IDirect3D9 objects) and outlive any one object.
std::mutex g_hookMutex;
safetyhook::InlineHook g_createDeviceHook;
safetyhook::InlineHook g_resetHook;
safetyhook::InlineHook g_presentHook;
bool g_d3dHooked = false;
bool g_deviceHooked = false;

void* VtableEntry(void* object, size_t index) {
    return (*reinterpret_cast<void***>(object))[index];
}

// Guards ImGui: the window thread feeds input, the render thread builds frames.
std::recursive_mutex g_imguiMutex;
bool g_imguiReady = false;
HWND g_window = nullptr;
WNDPROC g_origWndProc = nullptr;

using SetCursorPosFn = BOOL(WINAPI*)(int, int);
using ClipCursorFn = BOOL(WINAPI*)(const RECT*);
using GetAsyncKeyStateFn = SHORT(WINAPI*)(int);
SetCursorPosFn g_origSetCursorPos = nullptr;
ClipCursorFn g_origClipCursor = nullptr;
GetAsyncKeyStateFn g_origGetAsyncKeyState = nullptr;

// While the menu is open the game must not recentre, clip or poll the cursor/keys.
BOOL WINAPI HookSetCursorPos(int x, int y) {
    if (ui::IsMenuOpen()) return TRUE;
    return g_origSetCursorPos(x, y);
}
BOOL WINAPI HookClipCursor(const RECT* rect) {
    if (ui::IsMenuOpen()) return g_origClipCursor(nullptr);
    return g_origClipCursor(rect);
}
SHORT WINAPI HookGetAsyncKeyState(int vk) {
    if (ui::IsMenuOpen()) return 0;
    return g_origGetAsyncKeyState(vk);
}

bool IsInputMessage(UINT msg) {
    return (msg >= WM_KEYFIRST && msg <= WM_KEYLAST) ||
           (msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST) || msg == WM_INPUT;
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_KEYDOWN &&
        logic::IsMenuKeyPress(static_cast<int>(wp), CurrentSettings().menuKey, lp & (1 << 30),
                              GetKeyState(VK_SHIFT) < 0, GetKeyState(VK_CONTROL) < 0)) {
        bool open = !ui::IsMenuOpen();
        ui::SetMenuOpen(open);
        if (open) g_origClipCursor(nullptr);
        return 0;
    }
    if (ui::IsMenuOpen()) {
        {
            std::lock_guard lock(g_imguiMutex);
            if (g_imguiReady) ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp);
        }
        if (IsInputMessage(msg)) return 0;
        if (msg == WM_SETCURSOR) return TRUE;
    }
    return CallWindowProcW(g_origWndProc, hwnd, msg, wp, lp);
}

void InitImGui(IDirect3DDevice9* device) {
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    RECT rc{};
    GetClientRect(g_window, &rc);
    float scale = rc.bottom > 0 ? static_cast<float>(rc.bottom) / 1080.0f : 1.0f;
    if (scale < 1.0f) scale = 1.0f;
    ui::theme::Apply(scale);
    ImGui_ImplWin32_Init(g_window);
    ImGui_ImplDX9_Init(device);
    g_imguiReady = true;
    log::Info("menu: ImGui ready (scale %.2f)", scale);
}

void RenderMenu(IDirect3DDevice9* device) {
    std::lock_guard lock(g_imguiMutex);
    if (!g_imguiReady) InitImGui(device);
    ui::Tick();
    bool open = ui::IsMenuOpen();
    bool corner = logic::WatermarkVisible(CurrentSettings(), fixes::LastMainMenuTick(), GetTickCount64());
    if (!open && !corner) return;

    // The corner text alone must leave the game's cursor alone.
    ImGuiIO& io = ImGui::GetIO();
    io.MouseDrawCursor = open;
    if (open) io.ConfigFlags &= ~ImGuiConfigFlags_NoMouseCursorChange;
    else io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    ImGui_ImplDX9_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
    if (corner) ui::DrawWatermark();
    if (open) ui::Draw();
    ImGui::EndFrame();
    ImGui::Render();

    // Draw onto the back buffer, whatever render target the game left bound.
    IDirect3DSurface9* backBuffer = nullptr;
    IDirect3DSurface9* previousTarget = nullptr;
    device->GetRenderTarget(0, &previousTarget);
    if (SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backBuffer))) {
        device->SetRenderTarget(0, backBuffer);
        if (SUCCEEDED(device->BeginScene())) {
            ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
            device->EndScene();
        }
        backBuffer->Release();
    }
    if (previousTarget) {
        device->SetRenderTarget(0, previousTarget);
        previousTarget->Release();
    }
}

FpsMeter g_fps(10.0);  // render thread only
std::atomic<float> g_lastFps{0.0f};
std::atomic<int> g_monitorHz{0};
std::atomic<int> g_screenHeight{0};

// Back buffer height; windowed with 0 means the window's client height.
void UpdateScreenHeight(const D3DPRESENT_PARAMETERS* p, HWND window) {
    int h = p ? static_cast<int>(p->BackBufferHeight) : 0;
    RECT rc{};
    if (h == 0 && window && GetClientRect(window, &rc)) h = rc.bottom - rc.top;
    g_screenHeight = h;
}

// Refresh rate of the monitor showing the game window (0 if unknown).
int MonitorHz(HWND window) {
    MONITORINFOEXW info{};
    info.cbSize = sizeof(info);
    HMONITOR monitor = MonitorFromWindow(window, MONITOR_DEFAULTTOPRIMARY);
    if (!GetMonitorInfoW(monitor, &info)) return 0;
    DEVMODEW mode{};
    mode.dmSize = sizeof(mode);
    if (!EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode)) return 0;
    return mode.dmDisplayFrequency > 1 ? static_cast<int>(mode.dmDisplayFrequency) : 0;
}

void UpdateMonitorHz(HWND window) {
    int hz = MonitorHz(window);
    if (hz != g_monitorHz.exchange(hz)) log::Info("monitor: %d Hz", hz);
}
double g_presentMs = 0;  // time spent in the real Present during the current window

double NowSeconds() {
    static const double freq = [] {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return static_cast<double>(f.QuadPart);
    }();
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart / freq;
}

void MeasureFrame() {
    g_fps.OnFrame(NowSeconds());
    FpsMeter::Report r;
    if (!g_fps.TakeReport(r)) return;
    g_lastFps = static_cast<float>(r.avgFps);
    log::Info("fps: %.1f average, slowest frame %.1f ms (last 10 s), render thread %lu, %.1f ms/frame in Present",
              r.avgFps, r.worstMs, GetCurrentThreadId(), g_presentMs / (r.frames ? r.frames : 1));
    g_presentMs = 0;
}

void LogPresentParams(const char* what, const D3DPRESENT_PARAMETERS* p) {
    if (!p) return;
    log::Info("%s: %ux%u windowed=%d refresh=%u Hz interval=0x%08lX buffers=%u swap=%d", what,
              p->BackBufferWidth, p->BackBufferHeight, p->Windowed, p->FullScreen_RefreshRateInHz,
              p->PresentationInterval, p->BackBufferCount, static_cast<int>(p->SwapEffect));
}

HRESULT WINAPI HookPresent(IDirect3DDevice9* self, const RECT* src, const RECT* dst, HWND wnd,
                           const RGNDATA* dirty) {
    anisotropy::OnFrame();
    RenderMenu(self);
    double before = NowSeconds();
    HRESULT hr = g_presentHook.stdcall<HRESULT>(self, src, dst, wnd, dirty);
    g_presentMs += (NowSeconds() - before) * 1000.0;
    LimitFrameRate(logic::TargetFps(CurrentSettings(), g_monitorHz, fixes::vsync::Active()));
    MeasureFrame();
    return hr;
}

HRESULT WINAPI HookReset(IDirect3DDevice9* self, D3DPRESENT_PARAMETERS* params) {
    {
        std::lock_guard lock(g_imguiMutex);
        if (g_imguiReady) ImGui_ImplDX9_InvalidateDeviceObjects();
    }
    fixes::vsync::AdjustPresentParams(params);
    UpdateMonitorHz(g_window);
    LogPresentParams("device Reset", params);
    HRESULT hr = g_resetHook.stdcall<HRESULT>(self, params);
    {
        std::lock_guard lock(g_imguiMutex);
        if (g_imguiReady && SUCCEEDED(hr)) ImGui_ImplDX9_CreateDeviceObjects();
    }
    if (SUCCEEDED(hr)) anisotropy::OnReset();
    if (SUCCEEDED(hr)) UpdateScreenHeight(params, g_window);
    log::Info("device Reset: hr=0x%08lX", hr);
    return hr;
}

void HookDevice(IDirect3DDevice9* device, HWND window) {
    std::lock_guard lock(g_hookMutex);
    if (g_deviceHooked) {
        log::Warn("second D3D9 device created: menu stays on the first one");
        return;
    }
    auto reset = safetyhook::InlineHook::create(VtableEntry(device, kDeviceReset), &HookReset);
    auto present = safetyhook::InlineHook::create(VtableEntry(device, kDevicePresent), &HookPresent);
    if (!reset || !present) {
        log::Error("cannot hook D3D9 Present/Reset");
        return;
    }
    g_resetHook = std::move(*reset);
    g_presentHook = std::move(*present);
    g_deviceHooked = true;
    anisotropy::Install(device);

    g_window = window;
    g_origWndProc = reinterpret_cast<WNDPROC>(
        SetWindowLongW(window, GWL_WNDPROC, reinterpret_cast<LONG>(&WndProc)));
    log::Info("D3D9 device hooked (window %p)", window);
}

HRESULT WINAPI HookCreateDevice(IDirect3D9* self, UINT adapter, D3DDEVTYPE type, HWND focus,
                                DWORD flags, D3DPRESENT_PARAMETERS* params,
                                IDirect3DDevice9** out) {
    fixes::vsync::AdjustPresentParams(params);
    HRESULT hr = g_createDeviceHook.stdcall<HRESULT>(self, adapter, type, focus, flags, params, out);
    log::Info("CreateDevice: hr=0x%08lX", hr);
    LogPresentParams("CreateDevice", params);
    if (SUCCEEDED(hr) && out && *out) {
        HWND window = focus ? focus : (params ? params->hDeviceWindow : nullptr);
        HookDevice(*out, window);
        UpdateMonitorHz(window);
        UpdateScreenHeight(params, window);
    }
    return hr;
}

IDirect3D9* WINAPI HookDirect3DCreate9(UINT sdk) {
    IDirect3D9* d3d = g_origCreate9(sdk);
    std::lock_guard lock(g_hookMutex);
    if (d3d && !g_d3dHooked) {
        auto hook = safetyhook::InlineHook::create(VtableEntry(d3d, kD3D9CreateDevice), &HookCreateDevice);
        if (hook) {
            g_createDeviceHook = std::move(*hook);
            g_d3dHooked = true;
            log::Info("Direct3DCreate9 hooked");
        } else {
            log::Error("cannot hook IDirect3D9::CreateDevice");
        }
    }
    return d3d;
}
}

float CurrentFps() { return g_lastFps; }
int CurrentMonitorHz() { return g_monitorHz; }
int CurrentScreenHeight() { return g_screenHeight; }

namespace {
// Hooks the game's calls to dll!function: through the exe's import table when it lists the
// function, else on the function itself in the DLL. The Steam / EA app exe has its real
// imports filled in at run time by the store's protection, so its table on file lists only a
// few functions. Returns the function to call on, or nullptr if neither works.
safetyhook::InlineHook g_exportHooks[4];
size_t g_exportHookCount = 0;

void* HookGameCall(const wchar_t* module, const char* dll, const char* function,
                   void* replacement) {
    if (void* original = iat::Patch(dll, function, replacement)) return original;
    // Loaded by name, as the game loads it: from the game folder first (a texture loader's
    // d3d9.dll), else from Windows. The game keeps it loaded anyway.
    HMODULE m = LoadLibraryW(module);
    void* target = m ? reinterpret_cast<void*>(GetProcAddress(m, function)) : nullptr;
    if (!target || g_exportHookCount == std::size(g_exportHooks)) {
        log::Error("%s!%s: cannot hook (not in the import table, not found in the DLL)", dll,
                   function);
        return nullptr;
    }
    auto hook = safetyhook::InlineHook::create(target, replacement);
    if (!hook) {
        log::Error("%s!%s: cannot hook in the DLL", dll, function);
        return nullptr;
    }
    auto& slot = g_exportHooks[g_exportHookCount++];
    slot = std::move(*hook);
    log::Info("%s!%s: hooked in the DLL (not in the exe's import table)", dll, function);
    return slot.original<void*>();
}
}

void InstallD3D9Hook() {
    g_origCreate9 = reinterpret_cast<Direct3DCreate9Fn>(HookGameCall(
        L"d3d9.dll", "d3d9.dll", "Direct3DCreate9", reinterpret_cast<void*>(&HookDirect3DCreate9)));
    g_origSetCursorPos = reinterpret_cast<SetCursorPosFn>(HookGameCall(
        L"user32.dll", "USER32.dll", "SetCursorPos", reinterpret_cast<void*>(&HookSetCursorPos)));
    g_origClipCursor = reinterpret_cast<ClipCursorFn>(HookGameCall(
        L"user32.dll", "USER32.dll", "ClipCursor", reinterpret_cast<void*>(&HookClipCursor)));
    g_origGetAsyncKeyState = reinterpret_cast<GetAsyncKeyStateFn>(
        HookGameCall(L"user32.dll", "USER32.dll", "GetAsyncKeyState",
                     reinterpret_cast<void*>(&HookGetAsyncKeyState)));
    if (!g_origClipCursor) g_origClipCursor = &ClipCursor;
    if (!g_origSetCursorPos) g_origSetCursorPos = &SetCursorPos;
    if (!g_origGetAsyncKeyState) g_origGetAsyncKeyState = &GetAsyncKeyState;
    log::Info("menu hooks: %s", g_origCreate9 ? "installed" : "Direct3DCreate9 NOT HOOKED");
}
}
