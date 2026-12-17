#include "render/anisotropy.h"

#include "core/log.h"
#include "core/settings.h"
#include "fixes/logic.h"

#include <safetyhook.hpp>

#include <array>
#include <atomic>

namespace tp::render::anisotropy {
namespace {
constexpr size_t kSetTexture = 65;
constexpr size_t kSetSamplerState = 69;
constexpr DWORD kStages = 16;  // pixel shader samplers; vertex texture samplers are left alone

safetyhook::InlineHook g_setTextureHook;
safetyhook::InlineHook g_setSamplerHook;
int g_deviceMax = 0;
std::atomic<int> g_level = 0;

// What the game asked for, per sampler. Render thread only. Every request still reaches the
// device (no "already set" shortcut): state blocks, ours (ImGui) or the game's, change the
// device behind these hooks.
struct Stage {
    DWORD minFilter = D3DTEXF_POINT, magFilter = D3DTEXF_POINT, maxAnisotropy = 1;
    bool plain = false;  // an ordinary texture is bound
};
std::array<Stage, kStages> g_stages;

void* VtableEntry(void* object, size_t index) { return (*reinterpret_cast<void***>(object))[index]; }

bool IsPlain(IDirect3DBaseTexture9* texture) {
    if (!texture) return false;
    D3DSURFACE_DESC desc{};
    switch (texture->GetType()) {
    case D3DRTYPE_TEXTURE:
        if (FAILED(static_cast<IDirect3DTexture9*>(texture)->GetLevelDesc(0, &desc))) return false;
        break;
    case D3DRTYPE_CUBETEXTURE:
        if (FAILED(static_cast<IDirect3DCubeTexture9*>(texture)->GetLevelDesc(0, &desc))) return false;
        break;
    default:
        return false;  // volume textures: lookup tables
    }
    return !(desc.Usage & (D3DUSAGE_RENDERTARGET | D3DUSAGE_DEPTHSTENCIL));
}

HRESULT SetState(IDirect3DDevice9* device, DWORD stage, D3DSAMPLERSTATETYPE type, DWORD value) {
    return g_setSamplerHook.stdcall<HRESULT>(device, stage, type, value);
}

// Sets the device's filters for `stage` from what the game asked and the setting.
void Apply(IDirect3DDevice9* device, DWORD index) {
    const Stage& s = g_stages[index];
    int level = g_level;
    DWORD min = logic::AnisotropicFilter(s.minFilter, s.plain, level);
    DWORD mag = logic::AnisotropicFilter(s.magFilter, s.plain, level);
    bool aniso = min == D3DTEXF_ANISOTROPIC || mag == D3DTEXF_ANISOTROPIC;
    SetState(device, index, D3DSAMP_MAXANISOTROPY, aniso ? static_cast<DWORD>(level) : s.maxAnisotropy);
    SetState(device, index, D3DSAMP_MINFILTER, min);
    SetState(device, index, D3DSAMP_MAGFILTER, mag);
}

HRESULT WINAPI HookSetTexture(IDirect3DDevice9* self, DWORD stage, IDirect3DBaseTexture9* texture) {
    HRESULT hr = g_setTextureHook.stdcall<HRESULT>(self, stage, texture);
    if (SUCCEEDED(hr) && stage < kStages) {
        bool plain = IsPlain(texture);
        if (plain != g_stages[stage].plain) {
            g_stages[stage].plain = plain;
            Apply(self, stage);
        }
    }
    return hr;
}

HRESULT WINAPI HookSetSamplerState(IDirect3DDevice9* self, DWORD stage, D3DSAMPLERSTATETYPE type, DWORD value) {
    if (stage >= kStages ||
        (type != D3DSAMP_MINFILTER && type != D3DSAMP_MAGFILTER && type != D3DSAMP_MAXANISOTROPY))
        return SetState(self, stage, type, value);
    Stage& s = g_stages[stage];
    (type == D3DSAMP_MINFILTER ? s.minFilter : type == D3DSAMP_MAGFILTER ? s.magFilter : s.maxAnisotropy) = value;
    Apply(self, stage);
    return D3D_OK;
}
}

void OnFrame() {
    int level = logic::AnisotropyLevel(CurrentSettings().anisotropy, g_deviceMax);
    if (level != g_level.exchange(level)) log::Info("anisotropic filtering: %s%d", level ? "x" : "off ", level);
}

void Install(IDirect3DDevice9* device) {
    D3DCAPS9 caps{};
    if (SUCCEEDED(device->GetDeviceCaps(&caps)) && (caps.TextureFilterCaps & D3DPTFILTERCAPS_MINFANISOTROPIC))
        g_deviceMax = static_cast<int>(caps.MaxAnisotropy);
    if (g_deviceMax < 2) {
        log::Warn("anisotropic filtering: not supported by the graphics card");
        return;
    }
    auto texture = safetyhook::InlineHook::create(VtableEntry(device, kSetTexture), &HookSetTexture);
    auto sampler = safetyhook::InlineHook::create(VtableEntry(device, kSetSamplerState), &HookSetSamplerState);
    if (!texture || !sampler) {
        log::Error("anisotropic filtering: cannot hook SetTexture/SetSamplerState");
        return;
    }
    g_setTextureHook = std::move(*texture);
    g_setSamplerHook = std::move(*sampler);
    log::Info("anisotropic filtering: hooked (card maximum x%d)", g_deviceMax);
    OnFrame();
}

void OnReset() { g_stages = {}; }

int ActiveLevel() { return g_level; }
}
