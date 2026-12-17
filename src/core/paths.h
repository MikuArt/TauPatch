#pragma once
#include <string>

namespace tp::paths {
std::wstring Exe();         // full path of the main exe
std::wstring GameDir();     // folder of the main exe, no trailing slash
std::wstring Ini();         // GameDir()\TauPatch.ini
std::wstring Log();         // GameDir()\TauPatch.log
std::wstring PluginsDir();  // GameDir()\plugins
}
