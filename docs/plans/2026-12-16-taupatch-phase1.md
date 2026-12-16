# TauPatch — Phase 1 (fondations) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A `dinput8.dll` that Dead Space 3 loads by itself, which logs, reads `TauPatch.ini`, opens an in-game ImGui settings menu on F1, and ships the first two fixes: skip intro logos and FOV.

**Architecture:** A 32-bit proxy `dinput8.dll` forwards DirectInput to the real DLL. It does its setup from a hook on the exe's entry point, after the loader lock is released. It finds game code with byte signatures, hooks Direct3D 9 through the exe's `Direct3DCreate9` import (so it sits on top of whatever `d3d9.dll` is present, including the texture loader), and draws the menu in `EndScene`. Settings live in one `Settings` struct that both the menu and the ini read and write, and that a future Extras-menu frontend can drive.

**Tech Stack:** C++20, MSVC (Visual Studio 2022 Community), CMake ≥ 3.24, Win32 (x86) target; safetyhook (hooking, pulls Zydis), Dear ImGui (DX9 + Win32 backends), mINI (ini). All fetched with CMake FetchContent at pinned tags. Tests: a small console test executable run through CTest.

**Spec:** `docs/specs/2026-12-16-taupatch-design.md`

## Global Constraints

- Target: `deadspace3.exe`, PE32 x86, D3D9, SHA-256 `b06504c252aa866eb2b8fd40c6ac66de53c96253166cbc54554f580630b21f83`. Build everything as Win32/x86.
- Load path: proxy named **`dinput8.dll`**. Never use the name `d3d9.dll`, which the texture loader already uses.
- Chaining: if `dinput8_chain.dll` exists in the game folder, forward to it instead of the system `dinput8.dll`.
- No file of the game is changed on disk by phase 1. Installing means copying files in; uninstalling means deleting `dinput8.dll`, `TauPatch.ini` and `TauPatch.log`.
- A fix whose signature is not found exactly once is disabled and logged. It never crashes the game.
- A fix that is safe is on by default. A fix that changes gameplay is off by default.
- Files: `TauPatch.ini` and `TauPatch.log` sit next to `deadspace3.exe`. The log is overwritten on every launch.
- Menu key: `MenuKey` in the ini, a decimal Windows virtual-key code, default `112` (F1). The menu is driven by mouse and keyboard; gamepad navigation is not required.
- Menu and log text are in English, so the patch can be published. Translation comes later.
- License: GPL-2.0 (`LICENSE` at the repo root), so code from Wemino/MarkerPatch can be reused with credit.
- Nothing touches `Core\Activation.dll`, activation, the EA account or online play.
- The game reads its own settings from `%LOCALAPPDATA%\EA Games\Dead Space 3\system.txt`. That file contains `Window.FOVScale`, `Window.VSync`, `Window.Hz`. TauPatch never edits it.

## Review Focus

1. **A signature matches zero times or more than once** (another game version, or a crack that changed the code). Expected: that fix shows "not found" in the log and in the menu; the rest keeps working. Pinned by `Pattern.ScanRejectsZeroOrMultipleMatches` (Task 2) and `Fixes.MissingSignatureDisablesFix` (Task 6).
2. **`TauPatch.ini` is missing, partial, hand-edited with garbage, or out of range** (e.g. `FOVScale = abc` or `= 9`). Expected: the file is created with defaults when missing, bad values fall back to their defaults, out-of-range values are clamped, unknown keys are kept. Pinned by the `Settings.*` tests (Task 3).
3. **The game folder is read-only** (e.g. under Program Files). Expected: the game still starts; the log or ini failure is reported once (in the debugger output if the log itself cannot open) and the menu still works with in-memory settings. Pinned by `Settings.SaveToUnwritablePathReturnsFalse` (Task 3) and the in-game check in Task 4.
4. **The D3D device is reset** (alt-tab out of fullscreen, a resolution change in the game's options). Expected: no crash, no black menu; ImGui's device objects are released before `Reset` and recreated after. Pinned by the in-game check in Task 5.
5. **The menu is open during gameplay**. Expected: mouse clicks and keys go to the menu only, so Isaac does not shoot, aim or walk; the cursor is visible; closing the menu gives control back with no stuck key. Pinned by `Input.BlockedStateIsZeroed` (Task 5) and the in-game check in Task 5.

---

## File Structure

```
CMakeLists.txt                 build: dinput8.dll + taupatch_tests, FetchContent deps
LICENSE                        GPL-2.0 text
README.md                      install / uninstall / credits
cmake/deps.cmake               FetchContent pins
tools/deploy.ps1               copy build output into the game folder
src/dinput8.def                exports of the proxy
src/dllmain.cpp                DllMain, exe entry-point hook, startup order
src/proxy/dinput8_proxy.{h,cpp}   real-DLL loading, exported functions, DInput device hooks (input blocking)
src/core/log.{h,cpp}           TauPatch.log
src/core/paths.{h,cpp}         game folder, ini/log/plugin paths
src/core/pattern.{h,cpp}       signature parsing and scanning
src/core/game_module.{h,cpp}   exe info: .text range, timestamp, image size
src/core/settings.{h,cpp}      Settings struct, ini load/save, clamping
src/core/plugins.{h,cpp}       load plugins\*.asi
src/core/input_block.{h,cpp}   pure input-blocking helpers (tested)
src/fixes/fix.{h,cpp}          fix registry: name, state, detail
src/fixes/skip_intro.cpp       fix: skip company logos
src/fixes/fov.cpp              fix: FOV scale
src/render/d3d9_hooks.{h,cpp}  Direct3DCreate9 IAT hook, CreateDevice, EndScene, Reset, WndProc
src/ui/menu.{h,cpp}            ImGui menu
tests/test_main.cpp            minimal test runner (TEST macro, CHECK macro)
tests/test_pattern.cpp
tests/test_settings.cpp
tests/test_input.cpp
tests/test_fixes.cpp
```

`src/core/*` and `src/fixes/fix.cpp` must not include Direct3D or ImGui headers. They link into both the DLL and the tests.

---

### Task 1: Project skeleton, build and log

**Files:**
- Create: `CMakeLists.txt`, `cmake/deps.cmake`, `LICENSE`, `.gitignore`, `src/core/log.{h,cpp}`, `src/core/paths.{h,cpp}`, `tests/test_main.cpp`

**Interfaces:**
- Produces:
  - `namespace tp::log { bool Open(const std::wstring& path); void Info(const char* fmt, ...); void Warn(const char* fmt, ...); void Error(const char* fmt, ...); void Close(); }`. Each line is `[HH:MM:SS.mmm] [INFO|WARN|ERROR] text`, flushed right away and thread-safe. If `Open` fails, lines go to `OutputDebugStringA`.
  - `namespace tp::paths { std::wstring GameDir(); std::wstring Ini(); std::wstring Log(); std::wstring PluginsDir(); }`. `GameDir()` is the folder of the main exe, from `GetModuleFileNameW(nullptr, …)`.
  - Test runner: `TEST(Group, Name) { … }` registers a test; `CHECK(expr)` records a failure with file and line; `main` runs everything, prints `PASS`/`FAIL` per test, and returns non-zero if any failed.
  - CMake targets: `taupatch_core` (static library: `src/core/*`, `src/fixes/fix.cpp`), `taupatch` (SHARED library, `OUTPUT_NAME dinput8`, `.def` file, links core + safetyhook + imgui + mINI + `d3d9.lib`), `taupatch_tests` (links core). `enable_testing()` and `add_test(NAME unit COMMAND taupatch_tests)`.
  - FetchContent pins in `cmake/deps.cmake`: safetyhook at its latest release tag with `SAFETYHOOK_FETCH_ZYDIS ON`, imgui at its latest release tag (built as a static library from `imgui*.cpp` plus `backends/imgui_impl_dx9.cpp` and `backends/imgui_impl_win32.cpp`), mINI at its latest release tag (header only). Write the exact tags into the file.
  - Static CRT (`MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"`), so players do not need a VC++ redistributable.

- [ ] **Step 1:** `git init` in `F:\Claude\TauPatcher`. Add a `.gitignore` for `build/` and `out/`, and the GPL-2.0 `LICENSE` text.
- [ ] **Step 2:** Write `tests/test_main.cpp` with the runner and one test, `TEST(Log, OpenWritesLine)`: open a log in the system temp folder, call `Info("hello %d", 42)`, `Close()`, then read the file and `CHECK` that it contains `[INFO] hello 42`.
- [ ] **Step 3:** Configure and build. Run `cmake -S . -B build -A Win32` then `cmake --build build --config Debug`. Expected: it fails because `tp::log` does not exist yet.
- [ ] **Step 4:** Implement `log` and `paths`, plus an empty `src/dllmain.cpp` (`DllMain` returns TRUE) and a `src/dinput8.def` that lists `DirectInput8Create`, `DllCanUnloadNow PRIVATE`, `DllGetClassObject PRIVATE`, `DllRegisterServer PRIVATE`, `DllUnregisterServer PRIVATE`, `GetdfDIJoystick`, with stub bodies for now.
- [ ] **Step 5:** Run `cmake --build build --config Debug` then `ctest --test-dir build -C Debug --output-on-failure`. Expected: `build\Debug\dinput8.dll` exists, and `dumpbin /headers` reports machine `14C (x86)`. The test `Log.OpenWritesLine` passes.
- [ ] **Step 6:** Commit with `chore: project skeleton, log, test runner`.

### Task 2: Signature scanner

**Files:**
- Create: `src/core/pattern.{h,cpp}`, `src/core/game_module.{h,cpp}`, `tests/test_pattern.cpp`

**Interfaces:**
- Produces:
  - `namespace tp::pattern { struct Pattern { std::vector<uint8_t> bytes; std::vector<bool> mask; }; std::optional<Pattern> Parse(std::string_view text); std::optional<uintptr_t> FindUnique(const uint8_t* begin, size_t size, const Pattern& p); std::vector<uintptr_t> FindAll(const uint8_t* begin, size_t size, const Pattern& p); }`
    - Text format: hex bytes separated by spaces, with `?` or `??` as a wildcard, e.g. `"8B 0D ?? ?? ?? ?? 85 C9 74 ?"`.
    - `FindUnique` returns a value only when there is exactly one match.
  - `namespace tp::game { struct ModuleInfo { uintptr_t base; uintptr_t textBegin; size_t textSize; uint32_t timeDateStamp; uint32_t sizeOfImage; }; ModuleInfo Main(); std::optional<uintptr_t> Find(std::string_view pattern); }`. `Find` parses the pattern, scans `.text` of the main exe, and returns a value only on a unique match. Every miss is logged with the pattern text and the match count.

- [ ] **Step 1:** Write the tests in `tests/test_pattern.cpp`:
  - `Pattern.ParsesBytesAndWildcards`: `Parse("8B ?? 0D ?")` gives `bytes == {0x8B,0,0x0D,0}` and `mask == {1,0,1,0}`.
  - `Pattern.RejectsBadText`: `Parse("")`, `Parse("8G")`, `Parse("123")` and `Parse("8B  0D x")` each return nullopt.
  - `Pattern.FindsUniqueMatch`: in a buffer `{0x90,0x8B,0x45,0x0D,0x90}` with pattern `"8B ? 0D"`, the result is `begin + 1`.
  - `Pattern.ScanRejectsZeroOrMultipleMatches`: a buffer with no match gives nullopt, and a buffer `{0xAA,0xBB,0xAA,0xBB}` with pattern `"AA BB"` gives nullopt from `FindUnique` and a size of 2 from `FindAll`.
  - `Pattern.MatchAtBufferEnd`: a pattern that ends on the last byte is found, and a pattern longer than the buffer gives nullopt.
- [ ] **Step 2:** Run `ctest --test-dir build -C Debug --output-on-failure`. Expected: it fails because `tp::pattern` does not exist yet.
- [ ] **Step 3:** Implement `pattern` (a plain masked linear scan is enough), then `game_module`, which reads the PE section headers of `GetModuleHandleW(nullptr)`.
- [ ] **Step 4:** Run the tests again. Expected: all pass.
- [ ] **Step 5:** Commit with `feat: signature scanner and module info`.

### Task 3: Settings and ini

**Files:**
- Create: `src/core/settings.{h,cpp}`, `tests/test_settings.cpp`

**Interfaces:**
- Produces:
  - ```cpp
    namespace tp {
    struct Settings {
      // [General]
      int   menuKey      = 112;   // VK_F1
      bool  skipIntro    = true;  // safe → on by default
  bool  noAttractVideo = false; // player preference, off by default
      // [Display]
      bool  fovEnabled   = false;
      float fovScale     = 1.0f;  // clamped to [0.5, 2.0]
    };
    bool LoadSettings(const std::wstring& path, Settings& out);   // false if file missing/unreadable; out keeps defaults for bad/missing keys
    bool SaveSettings(const std::wstring& path, const Settings& s); // false on write failure; preserves unknown keys and sections already in the file
    Settings& CurrentSettings();                                    // process-wide instance
    }
    ```
  - Ini layout: section `[General]` holds `MenuKey`, `SkipIntro` and `NoAttractVideo`; section `[Display]` holds `FOVEnabled` and `FOVScale`. Booleans are written `1`/`0` and read as `1/0/true/false`, case-insensitive. Floats are written with 2 decimals.

- [ ] **Step 1:** Write the tests in `tests/test_settings.cpp`, each working on its own file in the temp folder:
  - `Settings.MissingFileKeepsDefaults`: `LoadSettings` returns false, and `out` equals `Settings{}` on every field.
  - `Settings.RoundTrip`: save `{menuKey=113, skipIntro=false, noAttractVideo=true, fovEnabled=true, fovScale=1.25f}`, load it back, and every field is equal (`fovScale` within 0.001).
  - `Settings.BadValuesFallBack`: the file `[Display]\nFOVScale = abc\nFOVEnabled = maybe\n` loads `fovScale == 1.0f` and `fovEnabled == false`.
  - `Settings.OutOfRangeClamped`: `FOVScale = 9` loads as `2.0f`, and `FOVScale = 0.1` loads as `0.5f`.
  - `Settings.UnknownKeysPreserved`: a file with `[Custom]\nFoo = bar\n`, loaded and then saved, still contains `Foo = bar`.
  - `Settings.SaveToUnwritablePathReturnsFalse`: saving to `L"Z:\\does\\not\\exist\\TauPatch.ini"` returns false and does not throw.
- [ ] **Step 2:** Run `ctest --test-dir build -C Debug --output-on-failure`. Expected: it fails because `tp::Settings` does not exist yet.
- [ ] **Step 3:** Implement with mINI. Convert the wide path with `std::filesystem::path`, parse numbers with `std::from_chars`, and clamp after parsing.
- [ ] **Step 4:** Run the tests again. Expected: all pass.
- [ ] **Step 5:** Commit with `feat: settings with ini load/save`.

### Task 4: Proxy loading, startup order, plugins, deploy

**Files:**
- Create: `src/proxy/dinput8_proxy.{h,cpp}`, `src/core/plugins.{h,cpp}`, `tools/deploy.ps1`
- Modify: `src/dllmain.cpp`, `src/dinput8.def`

**Interfaces:**
- Consumes: `tp::log`, `tp::paths`, `tp::LoadSettings`/`SaveSettings`/`CurrentSettings`, `tp::game::Main()`.
- Produces:
  - `namespace tp::proxy { HMODULE RealDInput8(); }`. It loads lazily and exactly once: first `GameDir()\dinput8_chain.dll` if that file exists, otherwise `GetSystemDirectoryW()\dinput8.dll` (SysWOW64 for this 32-bit process). Each exported function forwards to the same-named function of that DLL. If the DLL cannot load, `DirectInput8Create` returns `DIERR_GENERIC`, and the error is logged.
  - `namespace tp::plugins { int LoadAll(); }`. It runs `LoadLibraryW` on every `PluginsDir()\*.asi` (`PluginsDir` = `GameDir()\plugins`), logs each result, and returns the count loaded.
  - `void tp::Startup();` in `dllmain.cpp`. Order: open the log, then log the version and the exe's `timeDateStamp`/`sizeOfImage` (once Task 4's in-game check has recorded the known values as constants in `game_module.cpp`, also a `WARN` line "untested game build" when they differ; never refuse to start), then load the settings (if the file is missing, save the defaults; a failed save logs a warning), then `fixes::InstallAll()` (an empty registry until Task 6), then `render::InstallD3D9Hook()` (a stub until Task 5), then `plugins::LoadAll()`.
  - `DllMain(PROCESS_ATTACH)` does only one thing: an inline safetyhook on the exe's entry point (`base + AddressOfEntryPoint`). The hook calls `tp::Startup()` once and then the original entry point. Nothing in `DllMain` loads a library.
  - `tools/deploy.ps1 -GameDir <path> [-Config Debug|Release]` copies `dinput8.dll` into the game folder. It never overwrites an existing `dinput8.dll` that is not TauPatch: it checks for the version resource `ProductName = TauPatch`, and if the file is foreign, it refuses and tells the user to rename it to `dinput8_chain.dll`.

- [ ] **Step 1:** Implement the proxy, the plugins loader, the entry-point hook and `Startup()`. Add a `VERSIONINFO` resource (`ProductName "TauPatch"`, `FileVersion 0.1.0`).
- [ ] **Step 2:** Run `cmake --build build --config Debug`, `ctest --test-dir build -C Debug`, then `dumpbin /exports build\Debug\dinput8.dll`. Expected: the build and the tests pass, and the export list shows the six names from Task 1.
- [ ] **Step 3:** Deploy with `powershell -File tools/deploy.ps1 -GameDir "<game folder>"`. Expected: `dinput8.dll` is copied, and the folder had no `dinput8.dll` before.
- [ ] **Step 4: In-game check (player).** Launch the game and play one minute, then quit. Expected:
  - The game reaches the main menu and gameplay as before.
  - The 2K textures are still there: `dsmod.log` still shows `162 textures de remplacement prêtes`.
  - `TauPatch.log` exists. It has the startup lines in order, and the exe timestamp is `0x…` (record the value in the plan's notes).
  - `TauPatch.ini` was created with defaults.
  - Keyboard and mouse in the game still work, which shows DirectInput is forwarded.
- [ ] **Step 5:** Commit with `feat: dinput8 proxy, startup, plugins, deploy script`.

### Task 5: Direct3D 9 hooks, ImGui menu, input blocking

**Files:**
- Create: `src/render/d3d9_hooks.{h,cpp}`, `src/ui/menu.{h,cpp}`, `src/core/input_block.{h,cpp}`, `tests/test_input.cpp`
- Modify: `src/proxy/dinput8_proxy.cpp`, `src/dllmain.cpp`

**Interfaces:**
- Consumes: `tp::CurrentSettings()`, `tp::SaveSettings`, `tp::paths::Ini()`, `tp::fixes::All()` (added in Task 6; until then the menu shows an empty list).
- Produces:
  - `namespace tp::render { void InstallD3D9Hook(); }`. It patches the exe's IAT entry for `d3d9.dll!Direct3DCreate9` (IAT VA `0xD1C4B8` in this exe; find it at runtime by walking the import table, never hard-code it). The wrapper calls the original, then hooks `IDirect3D9::CreateDevice` (vtable index 16). After a device is created successfully, it hooks `IDirect3DDevice9::Reset` (index 16) and `EndScene` (index 42), and subclasses the focus window (`hFocusWindow`, or `pPresentationParameters->hDeviceWindow` when null) with `SetWindowLongW(GWL_WNDPROC)`. Use safetyhook `VmtHook` or inline hooks on the vtable targets, so hooks survive whatever object the texture-loader proxy returns.
  - `EndScene` hook: on the first call it runs `ImGui::CreateContext`, `ImGui_ImplWin32_Init(hwnd)`, `ImGui_ImplDX9_Init(device)`, with `io.IniFilename = nullptr`. When the menu is open, it draws the frame and then calls the original.
  - `Reset` hook: calls `ImGui_ImplDX9_InvalidateDeviceObjects()`, then the original `Reset`, then, if that succeeded, `ImGui_ImplDX9_CreateDeviceObjects()`.
  - WndProc: a `WM_KEYDOWN` of `CurrentSettings().menuKey` (ignore key repeats) toggles the menu. While the menu is open, messages go to `ImGui_ImplWin32_WndProcHandler`, and mouse and keyboard messages are not passed to the game. `io.MouseDrawCursor = true` while it is open. While it is open, call `ClipCursor(nullptr)`; on close, leave cursor clipping to the game.
  - `namespace tp::ui { bool IsMenuOpen(); void SetMenuOpen(bool); void Draw(); }`. A window titled `TauPatch 0.1.0` with tabs:
    - **General**: `MenuKey` shown, `Skip intro` checkbox ("applies at next launch"), `No idle video in main menu` checkbox (live).
    - **Display**: `FOV override` checkbox and `FOV scale` slider from 0.50 to 2.00.
    - **Status**: one row per fix (name, state, detail).
    - **About**: version, GPL-2.0, credits to MarkerPatch (Wemino).

    Any change writes `CurrentSettings()` and calls `SaveSettings` (debounced: at most once per 500 ms, plus once on close).
  - Input blocking in the proxy: hook `IDirectInput8W/A::CreateDevice` (vtable index 3) on the object `DirectInput8Create` returns. On each created device, hook `GetDeviceState` (index 9) and `GetDeviceData` (index 10). While `tp::ui::IsMenuOpen()`, `GetDeviceState` calls the original, then zero-fills the buffer, and `GetDeviceData` calls the original, then sets `*pdwInOut = 0`. Keeping the original calls drains the game's buffers, so no input is stuck on close. Put that logic in pure functions `void tp::input::BlockState(void* data, DWORD size)` and `void tp::input::BlockData(DWORD* inOut)` in `src/core/input_block.{h,cpp}` (part of `taupatch_core`, no DirectInput headers), called by the proxy hooks.

- [ ] **Step 1:** Write the tests in `tests/test_input.cpp`:
  - `Input.BlockedStateIsZeroed`: a 256-byte buffer filled with `0x80`, after `BlockState`, is all zeros.
  - `Input.BlockedDataCountIsZero`: `DWORD n = 5; BlockData(&n);` gives `n == 0`, and `BlockData(nullptr)` does not crash.
- [ ] **Step 2:** Run `ctest --test-dir build -C Debug --output-on-failure`. Expected: it fails because the functions do not exist yet.
- [ ] **Step 3:** Implement the D3D9 hooks, the WndProc, the menu and the DirectInput hooks as described above.
- [ ] **Step 4:** Run the build and the tests, then `tools/deploy.ps1`. Expected: everything passes, and the DLL is deployed.
- [ ] **Step 5: In-game check (player).** Expected:
  - F1 opens and closes the TauPatch window, both in the main menu and in gameplay.
  - With the window open, clicking does not fire, moving the mouse does not turn the camera, and Z/W/A/S (or the player's binds) do not move Isaac.
  - Closing the window gives control back with no stuck key and no auto-fire.
  - Alt-tab out and back, and change the resolution in the game's options: no crash, and the menu still draws.
  - Ticking a checkbox and quitting: `TauPatch.ini` has the new value at next launch.
  - The 2K textures are still there.
- [ ] **Step 6:** Commit with `feat: d3d9 hooks, ImGui menu, input blocking`.

### Task 6: Fix registry and FOV

**Files:**
- Create: `src/fixes/fix.{h,cpp}`, `src/fixes/fov.cpp`, `tests/test_fixes.cpp`
- Modify: `src/dllmain.cpp`, `src/ui/menu.cpp`

**Interfaces:**
- Consumes: `tp::game::Find`, `tp::CurrentSettings()`, `tp::log`.
- Produces:
  - ```cpp
    namespace tp::fixes {
    enum class State { Active, Disabled, NotFound, Failed };
    struct Fix {
      const char* name;
      bool (*enabled)(const Settings&);            // read from settings at startup
      bool (*install)(std::string& detail);       // find signatures + hook; false → NotFound/Failed with detail
      void (*onSettingsChanged)(const Settings&); // may be null; called from the menu on change
      State state = State::Disabled; std::string detail;
    };
    void Register(Fix fix);
    void InstallAll();                       // for each: enabled? install : Disabled; logs "<name>: <state> (<detail>)"
    std::vector<Fix>& All();
    void NotifySettingsChanged();            // calls onSettingsChanged of every Active fix
    }
    ```
    A fix registers itself through a static object in its own `.cpp`. `InstallAll` catches every C++ exception from `install` and marks that fix `Failed`.
  - FOV fix (`"FOV"`): enabled when `fovEnabled`. It applies `fovScale` to the game's `Window.FOVScale` value live.
    - Reverse-engineering steps: find the xrefs to the string `"Window.FOVScale"` (file offset `0x97AD48`; convert it to a VA through the section table). Identify the float that holds the current value (likely a config-variable object registered next to `"Window.WideScreen"` and `"Window.VSync"`), and find where the camera code reads it.
    - Mechanism, in this order of preference: (a) write the float directly, if the camera reads it every frame; (b) otherwise, use a mid-function safetyhook at the read site that substitutes `fovScale`.
    - Express the signature for the chosen site as a pattern string with wildcards over addresses, and write the found VA into the log `detail`.
    - `onSettingsChanged` updates the value, so the slider takes effect live.
    - Record the found addresses and the reasoning in `docs/notes/re-notes.md`.

- [ ] **Step 1:** Write the tests in `tests/test_fixes.cpp`, which use only the registry, with fake fixes:
  - `Fixes.DisabledFixIsNotInstalled`: a fix with `enabled` returning false ends `Disabled`, and its `install` is never called.
  - `Fixes.MissingSignatureDisablesFix`: a fix whose `install` sets `detail = "pattern not found"` and returns false ends `NotFound` with that detail, and `InstallAll` still runs the next fix.
  - `Fixes.ThrowingInstallIsFailed`: a fix whose `install` throws ends `Failed`, and the next fix is still installed.
  - `Fixes.ChangeNotifiesOnlyActive`: `NotifySettingsChanged` calls `onSettingsChanged` on the `Active` fix and not on the `Disabled` one.

  Give the registry a test-only `void ResetForTests();`.
- [ ] **Step 2:** Run `ctest --test-dir build -C Debug --output-on-failure`. Expected: it fails because `tp::fixes` does not exist yet.
- [ ] **Step 3:** Implement the registry. Wire `InstallAll()` into `Startup()` and `NotifySettingsChanged()` into the menu's change handler, and fill the Status tab from `All()`.
- [ ] **Step 4:** Run the tests. Expected: all pass.
- [ ] **Step 5:** Do the FOV reverse engineering with the REA tools on the exe on disk, never by running it. Write `docs/notes/re-notes.md`, then implement `src/fixes/fov.cpp`.
- [ ] **Step 6:** Build, test and deploy. **In-game check (player).** Enable `FOV override` in the menu during gameplay, then move the slider to 1.30: the view widens within a second, and back at 1.00 it returns to normal. The Status tab shows `FOV: Active`, and the log has its line.
- [ ] **Step 7:** Commit with `feat: fix registry and FOV override`.

### Task 7: Skip intro logos and main-menu idle video

**Files:**
- Create: `src/fixes/skip_intro.cpp`
- Modify: `docs/notes/re-notes.md`

**Interfaces:**
- Consumes: `tp::fixes::Register`, `tp::game::Find`, `tp::CurrentSettings()`.
- Produces: the fix `"Skip intro"`, enabled when `skipIntro`, and the fix `"No attract video"`, enabled when `noAttractVideo` (it reads the setting live through `onSettingsChanged`). That second fix stops the main menu from starting `attract.vp6`/`attract_eu.vp6` (file offsets `0x944148`/`0x944138`) when idle, by hooking the idle-timer/attract trigger, or else the video start for those two names. The menu itself stays and works as normal.
  - Reverse-engineering leads in the exe: the message `"iMsgUIStartCompanyLogos"` (file offset `0x9474C8`), `"iMsgUIStartGameLogo"` (`0x944FF4`), `"IsLoadingIntro"`, `"launchNoIntro"`, and the VP6 decoder strings.
  - Mechanism, in this order of preference: (a) make the front-end state machine skip the company-logo state straight to the state after it; (b) hook video playback and end the logo videos immediately.
  - The "previously on" video (`previously.vp6`) is never skipped. The `attract*.vp6` videos are skipped only by the `"No attract video"` fix.
  - Record the findings in `docs/notes/re-notes.md`.

- [ ] **Step 1:** Do the reverse engineering on disk and write the notes.
- [ ] **Step 2:** Implement `skip_intro.cpp`.
- [ ] **Step 3:** Build, run `ctest --test-dir build -C Debug`, and deploy. Expected: everything passes.
- [ ] **Step 4: In-game check (player).** With `SkipIntro = 1`, launching goes to the title/press-start screen with no EA or Visceral logos. With `SkipIntro = 0`, the logos play as before. With `No idle video` off, leaving the main menu idle for ~1 minute plays the attract video as before. With it on, nothing plays and the menu stays usable. The Status tab shows both fixes `Active`.
- [ ] **Step 5:** Commit with `feat: skip intro logos and idle video`.

### Task 8: Release build and README

**Files:**
- Create: `README.md`, `tools/package.ps1`

**Interfaces:**
- Produces: `tools/package.ps1` builds Release and writes `out/TauPatch-0.1.0.zip`, which holds `dinput8.dll`, `TauPatch.ini` (defaults, generated by running the test exe with a `--write-default-ini <path>` option, added to `tests/test_main.cpp`), `README.md` and `LICENSE`. The zip contains no game file.

- [ ] **Step 1:** Write `README.md` in English with these sections:
  - What it is.
  - Install: extract next to `deadspace3.exe`.
  - Uninstall: delete `dinput8.dll` and `TauPatch.ini`.
  - F1 menu.
  - Features with their ini keys.
  - Compatibility: tested on one build of the game; Steam and EA App untested.
  - Coexistence: an existing `dinput8.dll` must be renamed `dinput8_chain.dll`; the texture loader `d3d9.dll` works.
  - Credits: MarkerPatch (Wemino), safetyhook, Dear ImGui, mINI.
  - License: GPL-2.0.
- [ ] **Step 2:** Run `powershell -File tools/package.ps1`. Expected: the zip exists and lists exactly the four files.
- [ ] **Step 3:** Deploy the Release DLL and run the in-game checks from Tasks 5, 6 and 7 once more on the Release build. Expected: all of them pass.
- [ ] **Step 4:** Commit with `chore: release packaging and README` and tag it `v0.1.0`.

