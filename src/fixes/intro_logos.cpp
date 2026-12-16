// Skip intro logos (SkipIntro): EA and Visceral logos at launch go straight to the next screen.
// Method found by BrethrenPatch (MIT, github.com/RichardHafer/BrethrenPatch), checked against
// the tested build in docs/notes/re-notes.md. The "Dead Space 3" title logo is data-driven and stays.
#include "core/game_module.h"
#include "fixes/fix.h"
#include "fixes/logic.h"

#include <cstdio>

namespace tp::fixes {
namespace {
// 0051F90C: fld [9.0f]; add esp,14; fstp [edi+10]; mov dword [edi+28],1. The constant's address
// is part of the signature: it is read by this instruction only.
constexpr const char* kPattern = "D9 05 08 42 D4 00 83 C4 14 D9 5F 10 C7 47 28 01 00 00 00";

bool Install(std::string& detail) {
    auto at = game::Find(kPattern);
    if (!at) {
        detail = "logo sequence code not found";
        return false;
    }
    if (!logic::PatchStartupLogos(*at)) {
        detail = "logo sequence code differs, left alone";
        return false;
    }
    char buf[48];
    snprintf(buf, sizeof(buf), "at %08X", static_cast<unsigned>(*at));
    detail = buf;
    return true;
}

bool Enabled(const Settings& s) { return s.skipIntro; }

Registrar g_registrar({.name = "Skip intro logos", .enabled = &Enabled, .install = &Install});
}
}
