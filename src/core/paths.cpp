#include "core/paths.h"

#include <windows.h>

namespace tp::paths {
std::wstring GameDir() {
    wchar_t buf[MAX_PATH * 4];
    DWORD n = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(std::size(buf)));
    std::wstring path(buf, n);
    auto slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? std::wstring(L".") : path.substr(0, slash);
}
std::wstring Ini() { return GameDir() + L"\\TauPatch.ini"; }
std::wstring Log() { return GameDir() + L"\\TauPatch.log"; }
std::wstring PluginsDir() { return GameDir() + L"\\plugins"; }
}
