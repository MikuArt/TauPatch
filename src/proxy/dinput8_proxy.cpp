#include "proxy/dinput8_proxy.h"

#include "core/log.h"
#include "core/paths.h"

#include <unknwn.h>

#include <mutex>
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
}

using tp::proxy::Real;

// DIERR_GENERIC == E_FAIL
extern "C" {
HRESULT WINAPI DirectInput8Create(HINSTANCE inst, DWORD version, REFIID riid, LPVOID* out,
                                  IUnknown* outer) {
    using Fn = HRESULT(WINAPI*)(HINSTANCE, DWORD, REFIID, LPVOID*, IUnknown*);
    auto fn = Real<Fn>("DirectInput8Create");
    return fn ? fn(inst, version, riid, out, outer) : E_FAIL;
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
