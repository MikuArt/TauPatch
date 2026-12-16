# Reverse-engineering notes — deadspace3.exe

Tested build: PE32, timeDateStamp `0x511E9327`, SizeOfImage `0x012D4000`,
SHA-256 `b06504c252aa866eb2b8fd40c6ac66de53c96253166cbc54554f580630b21f83`. Image base `0x400000`.
All findings are static (the game was never run by the tools). Helpers: `tools/re/re.py`
(strings, refs, calls, scan, dis) and `tools/re/port.py` (DS2 → DS3 signature port).

## Settings

- The game's config dictionary is `%LOCALAPPDATA%\EA Games\Dead Space 3\system.txt`.
  Generic float getter `0x419480(name, default)`, setter `0x419830(name, value)`.
- Video-settings object: vtable `0xD7ACE4` (load `0x653230`, apply/save `0x632B10`).
  It is the subobject at `+0x30` of the singleton stored in `[0x11D191C]` (constructor `0x65A750`).
  Fields: `+0x1C` gamma (`Window.Gamma`), `+0x20` `Window.FOVScale`.
  So the live FOV scale is `*(float*)([0x11D191C] + 0x50)`.

## FOV

- `0x72B0C0` (cdecl-ish, `ret 0x10`, called through a pointer): reads `[[0x11D191C]+0x50]`
  into local `[ebp-4]`, returns early if it equals 1.0, else blends `fov *= scale` into the
  float pointed to by its second argument, with a per-viewport blend factor from `[0x1227DAC]`.
- TauPatch mid-hooks `0x72B0D3` (`fld [ebp-4]`) and writes its own scale into the local.
  Live, and nothing is written back to the settings object or system.txt.
- Signature: `55 8B EC 51 A1 ?? ?? ?? ?? 85 C0 74 ?? D9 40 ?? D9 5D FC D9 45 FC D9 C0 D9 E8 DA E9 DF E0 F6 C4 44` (unique).

## Movies

- `0x481530` builds a movie path: cdecl `(out, name, localized)` → `"movies/<lang>/<name>"`
  (format `%s/%s/%s` at `0xD2F514`). Empty/null name: early exit.
- Callers: `0x48164C`, `0x4C9310`, `0x4D398F`, `0x50B287` (play wrapper `0x50B190`), `0x628A96`.
- `attract.vp6` / `attract_eu.vp6` are started from `0x516B0E` / `0x516B34` (main-menu idle),
  `previously.vp6` from `0x50D823` / `0x50F7D5`.
- Intro logo names are not in the exe as literals (data-driven UI, `iMsgUIStartCompanyLogos`);
  TauPatch logs every movie name to identify them.
- Signature (body after SEH prologue, function start = match − 0x1D):
  `8B 75 0C 33 DB 3B F3 0F 84 ?? ?? ?? ?? 38 1E 0F 84 ?? ?? ?? ?? 57 89 5D E4 89 5D E8 89 5D EC 89 5D F0 8B 0D ?? ?? ?? ?? 6A FF 89 5D FC E8 ?? ?? ?? ?? 8B F8 38 5D 10 74 05 BF` (unique).

## Dead Space 2 reference

- MarkerPatch (GPL-2.0) addresses for DS2 1.0 (`Dec 14 2010`, column 0 of its table) are a guide,
  but DS3 code differs enough that direct signature ports failed (camera, RtMoviePlayer).
