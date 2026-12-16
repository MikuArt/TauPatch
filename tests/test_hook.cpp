#include "test.h"

#include "proxy/hook_signatures.h"

#include <safetyhook.hpp>

// Regression: IDirectInput8::CreateDevice takes REFGUID (a pointer). Forwarding it through
// InlineHook::stdcall with a reference parameter deduced the argument as a 16-byte GUID by
// value, so the real function received garbage and crashed the game.
namespace {
const GUID* g_seenGuid = nullptr;
safetyhook::InlineHook g_hook;

__declspec(noinline) HRESULT WINAPI Target(void*, const GUID* guid, void**, IUnknown*) {
    g_seenGuid = guid;
    return S_OK;
}

HRESULT WINAPI Hook(void* self, tp::proxy::CreateDeviceGuid guid, void** out, IUnknown* outer) {
    return g_hook.stdcall<HRESULT>(self, guid, out, outer);
}
}

TEST(Hook, CreateDeviceGuidForwardedAsPointer) {
    auto h = safetyhook::InlineHook::create(&Target, &Hook);
    CHECK(h.has_value());
    if (!h) return;
    g_hook = std::move(*h);
    GUID guid{0x6F1D2B60, 0xD5A0, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0, 0}};
    void* out = nullptr;
    auto fn = &Target;  // call through a pointer so the hooked code runs
    fn(nullptr, &guid, &out, nullptr);
    CHECK(g_seenGuid == &guid);
    g_hook = {};
}
