#pragma once
#include <windows.h>
#include <unknwn.h>

namespace tp::proxy {
// Parameter type for the GUID of IDirectInput8::CreateDevice in our hook. It must be a
// pointer: with REFGUID, InlineHook::stdcall deduces the argument as a GUID by value
// (16 bytes on the stack instead of 4) and the real CreateDevice crashes.
using CreateDeviceGuid = const GUID*;
}
