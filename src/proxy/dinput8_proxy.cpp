#include "proxy/dinput8_proxy.h"

#include "core/input_block.h"
#include "core/log.h"
#include "core/paths.h"
#include "proxy/hook_signatures.h"
#include "ui/menu.h"

#include <unknwn.h>
#include <safetyhook.hpp>

#include <intrin.h>
#include <mutex>
#include <vector>
#include <string>

namespace tp::proxy {
HMODULE RealDInput8() {
    static HMODULE module = nullptr;
    static std::once_flag once;
    std::call_once(once, [] {
        std::wstring chain = paths::GameDir() + L"\\dinput8_chain.dll";
        if (GetFileAttributesW(chain.c_str()) != INVALID_FILE_ATTRIBUTES) {
            module = LoadLibraryW(chain.c_str());
            log::Info("dinput8: forwarding to dinput8_chain.dll (%s)", module ? "loaded" : "FAILED");
            if (module) return;
        }
        wchar_t sys[MAX_PATH];
        UINT n = GetSystemDirectoryW(sys, MAX_PATH);  // SysWOW64 for this 32-bit process
        std::wstring real = std::wstring(sys, n) + L"\\dinput8.dll";
        module = LoadLibraryW(real.c_str());
        if (module) log::Info("dinput8: forwarding to system dinput8.dll");
        else log::Error("dinput8: cannot load system dinput8.dll (error %lu)", GetLastError());
    });
    return module;
}

template <typename Fn>
Fn Real(const char* name) {
    HMODULE m = RealDInput8();
    return m ? reinterpret_cast<Fn>(GetProcAddress(m, name)) : nullptr;
}

// While the TauPatch menu is open the game sees no keyboard/mouse/pad input. The original
// calls still run so the device buffers drain and nothing is stuck when the menu closes.
namespace {
constexpr size_t kDInputCreateDevice = 3;   // IDirectInput8::CreateDevice
constexpr size_t kDeviceGetState = 9;       // IDirectInputDevice8::GetDeviceState
constexpr size_t kDeviceGetData = 10;       // IDirectInputDevice8::GetDeviceData

std::mutex g_mutex;
safetyhook::InlineHook g_createDevice, g_getState, g_getData;

void* VtableEntry(void* object, size_t index) {
    return (*reinterpret_cast<void***>(object))[index];
}

// Logs each distinct game call site once (which code reads which device, and how).
void NoteCaller(const char* what, void* caller, DWORD size) {
    static std::mutex m;
    static std::vector<std::pair<void*, DWORD>> seen;
    std::lock_guard lock(m);
    for (auto& e : seen)
        if (e.first == caller && e.second == size) return;
    if (seen.size() >= 32) return;
    seen.emplace_back(caller, size);
    log::Info("dinput8: %s called from %p (size %lu)", what, caller, size);
}

HRESULT WINAPI HookGetDeviceState(void* self, DWORD size, void* data) {
    NoteCaller("GetDeviceState", _ReturnAddress(), size);
    HRESULT hr = g_getState.stdcall<HRESULT>(self, size, data);
    if (ui::IsMenuOpen()) input::BlockState(data, size);
    return hr;
}

HRESULT WINAPI HookGetDeviceData(void* self, DWORD objSize, void* data, DWORD* inOut, DWORD flags) {
    NoteCaller("GetDeviceData", _ReturnAddress(), objSize);
    HRESULT hr = g_getData.stdcall<HRESULT>(self, objSize, data, inOut, flags);
    if (ui::IsMenuOpen()) input::BlockData(inOut);
    return hr;
}

HRESULT WINAPI HookCreateDevice(void* self, CreateDeviceGuid guid, void** device, IUnknown* outer) {
    HRESULT hr = g_createDevice.stdcall<HRESULT>(self, guid, device, outer);
    if (guid)
        log::Info("dinput8: CreateDevice {%08lX-...} from %p: hr=0x%08lX", guid->Data1,
                  _ReturnAddress(), hr);  // 6F1D2B60 = system mouse, 6F1D2B61 = keyboard
    if (SUCCEEDED(hr) && device && *device) {
        std::lock_guard lock(g_mutex);
        if (!g_getState) {
            auto st = safetyhook::InlineHook::create(VtableEntry(*device, kDeviceGetState), &HookGetDeviceState);
            auto dt = safetyhook::InlineHook::create(VtableEntry(*device, kDeviceGetData), &HookGetDeviceData);
            if (st && dt) {
                g_getState = std::move(*st);
                g_getData = std::move(*dt);
                log::Info("dinput8: device input hooks installed");
            } else {
                log::Error("dinput8: cannot hook device input (menu will not block game input)");
            }
        }
    }
    return hr;
}

void HookDirectInput(void* dinput) {
    std::lock_guard lock(g_mutex);
    if (g_createDevice) return;
    if (auto h = safetyhook::InlineHook::create(VtableEntry(dinput, kDInputCreateDevice), &HookCreateDevice))
        g_createDevice = std::move(*h);
    else
        log::Error("dinput8: cannot hook CreateDevice");
}
}
}

using tp::proxy::Real;

// DIERR_GENERIC == E_FAIL
extern "C" {
HRESULT WINAPI DirectInput8Create(HINSTANCE inst, DWORD version, REFIID riid, LPVOID* out,
                                  IUnknown* outer) {
    using Fn = HRESULT(WINAPI*)(HINSTANCE, DWORD, REFIID, LPVOID*, IUnknown*);
    auto fn = Real<Fn>("DirectInput8Create");
    if (!fn) return E_FAIL;
    HRESULT hr = fn(inst, version, riid, out, outer);
    if (SUCCEEDED(hr) && out && *out) tp::proxy::HookDirectInput(*out);
    return hr;
}
HRESULT WINAPI DllCanUnloadNow() {
    auto fn = Real<HRESULT(WINAPI*)()>("DllCanUnloadNow");
    return fn ? fn() : S_FALSE;
}
HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID riid, LPVOID* out) {
    auto fn = Real<HRESULT(WINAPI*)(REFCLSID, REFIID, LPVOID*)>("DllGetClassObject");
    return fn ? fn(clsid, riid, out) : CLASS_E_CLASSNOTAVAILABLE;
}
HRESULT WINAPI DllRegisterServer() {
    auto fn = Real<HRESULT(WINAPI*)()>("DllRegisterServer");
    return fn ? fn() : E_FAIL;
}
HRESULT WINAPI DllUnregisterServer() {
    auto fn = Real<HRESULT(WINAPI*)()>("DllUnregisterServer");
    return fn ? fn() : E_FAIL;
}
const void* WINAPI GetdfDIJoystick() {
    auto fn = Real<const void*(WINAPI*)()>("GetdfDIJoystick");
    return fn ? fn() : nullptr;
}
}
