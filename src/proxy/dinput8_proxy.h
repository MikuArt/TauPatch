#pragma once
#include <windows.h>

namespace tp::proxy {
// The DLL DirectInput calls are forwarded to, loaded once on first use:
// GameDir()\dinput8_chain.dll if present, else <system dir>\dinput8.dll. May be null.
HMODULE RealDInput8();
}
