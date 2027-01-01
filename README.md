# TauPatch

![TauPatch](docs/images/banner.png)

A community patch for **Dead Space 3** (PC). It fixes problems the PC version has at high frame
rates and high resolutions, and adds a few options, all from an in-game menu (**F1**).

TauPatch changes nothing in the game files: it runs from one DLL next to the game exe, and
removing that DLL brings back the original game. The only exception is the optional 4GB patch,
which you trigger yourself from the menu and which keeps a backup of the exe.

## Features

**Display**
- Field of view: wider or narrower than the game's.
- Subtitles that grow with your screen (the game sizes them for 720p), plus a size slider.
- Forced anisotropic filtering (up to 16x) for sharper textures at an angle.
- Option to disable camera shake (off by default).

**Controls**
- Raw mouse input: no smoothing, no acceleration, no camera lag, the same at any frame rate.
- The mouse turns the camera as fast up and down as sideways (the game is 3x slower vertically).

**Performance**
- Real V-Sync at your monitor refresh rate (the game's own V-Sync holds it at 30 fps).
- Frame limiter: monitor refresh rate, custom, or none.
- Physics tuned to the frame rate: ragdolls and loose bodies are no longer flung at high fps.
- Precise frame time: the game counts frames in whole milliseconds, which makes small stutters
  at high frame rates; TauPatch gives it a precise timer.

**Audio**
- No more buzz near some doors: the game restarts one sound about 30 times a second there.

**Game**
- Skip the intro logos.
- No idle video in the main menu (optional).
- TauPatch version shown in the main menu corner.
- 4GB patch button: lets the game use 4 GB of memory (useful with texture mods).

Works with the Steam and EA app versions of the game, whose exe is unpacked by the store's
protection when the game starts: TauPatch waits for that and never touches the protection.

Every fix checks the game code before it changes anything. If it does not recognise the code
(another game version, for example), that fix turns itself off and says so in `TauPatch.log`;
the game is never left half-patched.

## Install

1. Copy `dinput8.dll` into the game folder, next to `deadspace3.exe`.
2. Start the game and press **F1** for the menu.

`TauPatch.ini` is created next to the exe on the first launch. Settings change from the menu and
are saved on their own.

Works alongside texture-loader mods that use `d3d9.dll`. If you already use another
`dinput8.dll` mod, rename it to `dinput8_chain.dll`: TauPatch loads it.

**Uninstall:** delete `dinput8.dll`, `TauPatch.ini` and `TauPatch.log`. If you applied the 4GB
patch, the original exe is kept as `deadspace3.exe.bak`.

## Not touched

TauPatch does not touch DRM, activation, the EA account or online play.

## Changes

**0.1.2**
- Fixed: the game now remembers V-Sync. With TauPatch it was saved as off, so it was off again at
  the next start. If yours is off, turn it on once in the game's options.
- Fixed: the door buzz could still be heard, on Steam for example. That sound is now blocked before
  it plays.
- Fixed: the menu no longer opens with Shift+F1, the EA app overlay shortcut. Only F1 alone opens it.

**0.1.1**
- New: fix for the buzz some doors make (on by default, in the menu under Game > Audio).
- Steam and EA app versions: TauPatch now starts on them. In 0.1.0 it stayed inactive there.

**0.1.0**
- First release.

## Building

Windows, Visual Studio 2022 (C++23), CMake 3.24 or newer. The build is 32-bit, like the game.

```
cmake -S . -B build -A Win32
cmake --build build --config Release
```

Dependencies are fetched by CMake: safetyhook, Dear ImGui, mINI.

## Credits

- **MarkerPatch** by Wemino (Dead Space 2): the inspiration and the list of fixes to look for.
- **BrethrenPatch** by RichardHafer: the intro logo skip.
- **DeadSpace3-RawInputMouseFix** by slopkhayzo (MIT): the raw mouse method and its damping factors.
- **safetyhook** (BSL-1.0), **Dear ImGui** (MIT), **mINI** (MIT).

## License

GPL-2.0. See `LICENSE`.
