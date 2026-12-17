// Physics solver tuned to the frame rate: ragdolls no longer flung at high frame rates.
//
// The game steps the Havok world once per frame with the frame time (hkpWorld::stepDeltaTime,
// 008AA3C0). The solver corrects penetration and joint error by tau x error / stepTime, so at
// 280 fps that correction is about 9 times stronger than at the 30 fps the game was tuned for,
// and a body that dies overlapping others is thrown. Before each step we scale the solver's tau
// (and the values setTauAndDamping derives from it) by stepTime x 30, which keeps the correction
// speed of a 30 fps step. The game's own values are kept and restored when the option is off.
// Measured live and confirmed in game (see docs/notes/re-notes.md).
#include "core/game_module.h"
#include "core/log.h"
#include "fixes/fix.h"
#include "fixes/logic.h"

#include <safetyhook.hpp>

#include <cstdio>
#include <cstring>

namespace tp::fixes {
namespace {
// hkpWorld::stepDeltaTime(float): push ecx; push esi; mov esi,ecx; call; fld [esp+0C];
// mov ecx,[esi+8]; mov eax,[ecx]; mov edx,[eax+0C]; push ecx; fstp [esp]; call edx
constexpr const char* kStepPattern =
    "51 56 8B F1 E8 ?? ?? ?? ?? D9 44 24 0C 8B 4E 08 8B 01 8B 50 0C 51 D9 1C 24 FF D2";
constexpr uintptr_t kSolverInfoOffset = 0x1C0;  // hkpSolverInfo inside hkpWorld

safetyhook::MidHook g_stepHook;

uintptr_t g_world = 0;      // world whose game values are in g_base
bool g_valid = false;       // that world's solver info looked right
float g_base[24];           // the game's own solver stiffness
float g_writtenTau = 0;     // tau we last wrote, to see the game set its own

void Write(float* s, const logic::SolverStiffness& k) {
    s[1] = k.tau;
    s[3] = k.frictionTau;
    for (int i = 0; i < 4; i++) {
        s[12 + i] = k.integrateVelocityFactor;
        s[16 + i] = k.invIntegrateVelocityFactor;
    }
    s[20] = k.dampDivTau;
    s[21] = k.tauDivDamp;
    s[22] = k.dampDivFrictionTau;
    s[23] = k.frictionTauDivDamp;
    g_writtenTau = k.tau;
}

void OnStep(safetyhook::Context& ctx) {
    auto solver = reinterpret_cast<float*>(ctx.ecx + kSolverInfoOffset);
    if (ctx.ecx != g_world || solver[1] != g_writtenTau) {  // new world, or the game set its own
        g_world = ctx.ecx;
        g_valid = logic::IsSolverStiffness(solver);
        if (!g_valid) {
            log::Warn("Physics: solver values of world %08X not recognised, left alone",
                      static_cast<unsigned>(ctx.ecx));
            g_writtenTau = solver[1];
            return;
        }
        std::memcpy(g_base, solver, sizeof(g_base));
        g_writtenTau = solver[1];
    }
    if (!g_valid) return;

    float stepTime = *reinterpret_cast<float*>(ctx.esp + 4);
    float scale = CurrentSettings().fixPhysics ? logic::SolverTauScale(stepTime) : 1.0f;
    Write(solver, logic::ScaledStiffness(g_base[1], g_base[3], g_base[2], scale));
}

bool Install(std::string& detail) {
    auto step = game::Find(kStepPattern);
    if (!step) {
        detail = "physics step code not found";
        return false;
    }
    auto hook = safetyhook::MidHook::create(reinterpret_cast<void*>(*step), &OnStep);
    if (!hook) {
        detail = "cannot hook physics step";
        return false;
    }
    g_stepHook = std::move(*hook);

    char buf[64];
    snprintf(buf, sizeof(buf), "world step %08X (live)", static_cast<unsigned>(*step));
    detail = buf;
    return true;
}

bool AlwaysOn(const Settings&) { return true; }  // reads the setting live, so the menu toggles it

Registrar g_registrar({.name = "Physics at high frame rates", .enabled = &AlwaysOn, .install = &Install});
}
}
