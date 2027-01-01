#include "core/settings.h"

#define MINI_CASE_SENSITIVE
#include <mini/ini.h>

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <filesystem>
#include <system_error>

namespace tp {
namespace {
std::string Lower(std::string s) {
    for (auto& c : s) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return s;
}

void ReadBool(mINI::INIStructure& ini, const char* section, const char* key, bool& out) {
    if (!ini.has(section) || !ini[section].has(key)) return;
    auto v = Lower(ini[section][key]);
    if (v == "1" || v == "true") out = true;
    else if (v == "0" || v == "false") out = false;
}

void ReadInt(mINI::INIStructure& ini, const char* section, const char* key, int& out) {
    if (!ini.has(section) || !ini[section].has(key)) return;
    const auto& v = ini[section][key];
    int parsed = 0;
    auto [end, ec] = std::from_chars(v.data(), v.data() + v.size(), parsed);
    if (ec == std::errc() && end == v.data() + v.size()) out = parsed;
}

void ReadFloat(mINI::INIStructure& ini, const char* section, const char* key, float& out) {
    if (!ini.has(section) || !ini[section].has(key)) return;
    const auto& v = ini[section][key];
    float parsed = 0;
    auto [end, ec] = std::from_chars(v.data(), v.data() + v.size(), parsed);
    if (ec == std::errc() && end == v.data() + v.size()) out = parsed;
}

std::string FormatFloat(float f) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%.2f", f);
    return buf;
}
}

bool LoadSettings(const std::wstring& path, Settings& out) {
    std::error_code ec;
    if (!std::filesystem::exists(std::filesystem::path(path), ec)) return false;
    mINI::INIStructure ini;
    try {
        mINI::INIFile file(std::filesystem::path(path).string());
        if (!file.read(ini)) return false;
    } catch (...) {
        return false;  // e.g. a path that cannot be converted to the ANSI code page
    }

    ReadInt(ini, "General", "MenuKey", out.menuKey);
    ReadBool(ini, "General", "SkipIntro", out.skipIntro);
    ReadBool(ini, "General", "NoAttractVideo", out.noAttractVideo);
    ReadBool(ini, "General", "ShowVersion", out.showVersion);
    ReadBool(ini, "Display", "FOVEnabled", out.fovEnabled);
    ReadFloat(ini, "Display", "FOVScale", out.fovScale);
    ReadInt(ini, "Display", "Anisotropy", out.anisotropy);
    ReadBool(ini, "Display", "SubtitleFollowScreen", out.subtitleFollowScreen);
    ReadFloat(ini, "Display", "SubtitleScale", out.subtitleScale);
    ReadBool(ini, "Display", "NoCameraShake", out.noCameraShake);
    ReadBool(ini, "Mouse", "RawInput", out.rawMouse);
    ReadBool(ini, "Mouse", "EqualAxes", out.mouseEqualAxes);
    ReadInt(ini, "Mouse", "Smoothing", out.mouseSmoothing);
    ReadBool(ini, "FrameRate", "FixVSync", out.fixVSync);
    ReadInt(ini, "FrameRate", "FrameLimit", out.frameLimit);
    ReadBool(ini, "FrameRate", "FixPhysics", out.fixPhysics);
    ReadBool(ini, "FrameRate", "PreciseFrameTime", out.preciseFrameTime);
    ReadBool(ini, "Audio", "FixDoorBuzz", out.fixDoorBuzz);

    if (out.menuKey < 1 || out.menuKey > 254) out.menuKey = Settings{}.menuKey;
    out.fovScale = std::clamp(out.fovScale, kFovScaleMin, kFovScaleMax);
    out.subtitleScale = std::clamp(out.subtitleScale, kSubtitleScaleMin, kSubtitleScaleMax);
    out.mouseSmoothing = std::clamp(out.mouseSmoothing, 0, kMouseSmoothingMax);
    {  // round down to a level the API takes
        int level = 0;
        for (int l : {2, 4, 8, 16}) if (out.anisotropy >= l) level = l;
        out.anisotropy = level;
    }
    if (out.frameLimit < 0) out.frameLimit = -1;
    else if (out.frameLimit > 0) out.frameLimit = std::clamp(out.frameLimit, kFrameLimitMin, kFrameLimitMax);
    return true;
}

bool SaveSettings(const std::wstring& path, const Settings& s) {
    try {
        mINI::INIFile file(std::filesystem::path(path).string());
        mINI::INIStructure ini;
        std::error_code ec;
        if (std::filesystem::exists(std::filesystem::path(path), ec)) file.read(ini);

        ini["General"]["MenuKey"] = std::to_string(s.menuKey);
        ini["General"]["SkipIntro"] = s.skipIntro ? "1" : "0";
        ini["General"]["NoAttractVideo"] = s.noAttractVideo ? "1" : "0";
        ini["General"]["ShowVersion"] = s.showVersion ? "1" : "0";
        ini["Display"]["FOVEnabled"] = s.fovEnabled ? "1" : "0";
        ini["Display"]["FOVScale"] = FormatFloat(s.fovScale);
        ini["Display"]["Anisotropy"] = std::to_string(s.anisotropy);
        ini["Display"]["SubtitleFollowScreen"] = s.subtitleFollowScreen ? "1" : "0";
        ini["Display"]["SubtitleScale"] = FormatFloat(s.subtitleScale);
        ini["Display"]["NoCameraShake"] = s.noCameraShake ? "1" : "0";
        ini["Mouse"]["RawInput"] = s.rawMouse ? "1" : "0";
        ini["Mouse"]["EqualAxes"] = s.mouseEqualAxes ? "1" : "0";
        ini["Mouse"]["Smoothing"] = std::to_string(s.mouseSmoothing);
        ini["FrameRate"]["FixVSync"] = s.fixVSync ? "1" : "0";
        ini["FrameRate"]["FrameLimit"] = std::to_string(s.frameLimit);
        ini["FrameRate"]["FixPhysics"] = s.fixPhysics ? "1" : "0";
        ini["FrameRate"]["PreciseFrameTime"] = s.preciseFrameTime ? "1" : "0";
        ini["Audio"]["FixDoorBuzz"] = s.fixDoorBuzz ? "1" : "0";

        return file.write(ini, true);
    } catch (...) {
        return false;
    }
}

Settings& CurrentSettings() {
    static Settings s;
    return s;
}
}
