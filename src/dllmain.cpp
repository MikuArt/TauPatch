#include <windows.h>
#include <unknwn.h>

// Stub exports; Task 4 forwards them to the real dinput8.dll.
extern "C" {
HRESULT WINAPI DirectInput8Create(HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN) { return E_FAIL; }
HRESULT WINAPI DllCanUnloadNow() { return S_FALSE; }
HRESULT WINAPI DllGetClassObject(REFCLSID, REFIID, LPVOID*) { return E_FAIL; }
HRESULT WINAPI DllRegisterServer() { return E_FAIL; }
HRESULT WINAPI DllUnregisterServer() { return E_FAIL; }
const void* WINAPI GetdfDIJoystick() { return nullptr; }
}

BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID) { return TRUE; }
