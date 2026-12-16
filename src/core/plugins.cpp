#include "core/plugins.h"

#include "core/log.h"
#include "core/paths.h"

#include <windows.h>

#include <string>

namespace tp::plugins {
int LoadAll() {
    std::wstring dir = paths::PluginsDir();
    WIN32_FIND_DATAW data;
    HANDLE find = FindFirstFileW((dir + L"\\*.asi").c_str(), &data);
    if (find == INVALID_HANDLE_VALUE) return 0;
    int loaded = 0;
    do {
        if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::wstring path = dir + L"\\" + data.cFileName;
        HMODULE m = LoadLibraryW(path.c_str());
        log::Info("plugin %ls: %s", data.cFileName, m ? "loaded" : "FAILED");
        if (m) ++loaded;
    } while (FindNextFileW(find, &data));
    FindClose(find);
    return loaded;
}
}
