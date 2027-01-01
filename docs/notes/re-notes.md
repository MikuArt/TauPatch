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
- Movie dispatcher `0x50B190`: thiscall `(name, a, b)`, `ret 0xC`, only called directly from the
  four sites above. Its result is ignored there; after it the menu sets `[esi+0x10]=2`.
  TauPatch hooks it and returns before it runs for attract videos (BrethrenPatch instead turns
  the two attract calls into `add esp,0C`, same effect, not live). Signature:
  `55 8B EC 81 EC 00 09 00 00 53 8B D9 8B 4B 2C 8B 01 8B 50 14 56 FF D2 BE BF FF FF FF` (unique).
- Intro logos are not movies (see "Startup logos").
- Signature (body after SEH prologue, function start = match − 0x1D):
  `8B 75 0C 33 DB 3B F3 0F 84 ?? ?? ?? ?? 38 1E 0F 84 ?? ?? ?? ?? 57 89 5D E4 89 5D E8 89 5D EC 89 5D F0 8B 0D ?? ?? ?? ?? 6A FF 89 5D FC E8 ?? ?? ?? ?? 8B F8 38 5D 10 74 05 BF` (unique).

## Dead Space 2 reference

- MarkerPatch (GPL-2.0) addresses for DS2 1.0 (`Dec 14 2010`, column 0 of its table) are a guide,
  but DS3 code differs enough that direct signature ports failed (camera, RtMoviePlayer).

## Startup logos

Found by BrethrenPatch (MIT, github.com/RichardHafer/BrethrenPatch, `src/SkipStartupLogos.cpp`),
re-checked on the tested build:

- The EA / Visceral logos are a frontend state, not a movie (no `movie:` line ever logged for them).
- `0x53B580` enters the frontend: if the "logos already shown" flag (bit 3 of `[this+0x14]`) is set
  it jumps straight to `0x53A2F0` (next stage), else to `0x51F890` (start logos).
- `0x51F890` sends `iMsgUIStartCompanyLogos` (`call 0xA7DE60` at `0x51F8FE`, cdecl; the caller
  pops all three calls' 0x14 bytes with one `add esp,14`), then `fld [0xD44208]` (= 9.0f, read
  only here) → `fstp [edi+0x10]` arms the state timer, `mov [edi+0x28],1`.
- `0x53B5F0` ticks the timer down by the frame time and calls `0x53A2F0` when it reaches 0.
- TauPatch: NOP the send and replace the `fld` by `fldz` → the next tick reaches `0x53A2F0`,
  the same place the game goes when the logos were already shown.
- The "Dead Space 3" title logo (`iMsgUIStartGameLogo`, `0x4FFBDD`) arms no timer and is left alone.
- Signature: `D9 05 08 42 D4 00 83 C4 14 D9 5F 10 C7 47 28 01 00 00 00` (unique, at `0x51F90C`).

## Frame rate (30 fps cap)

- Measured: with the game's V-Sync on, exactly 30.0 fps on a 280 Hz monitor; off, ~350 fps.
  CreateDevice is windowed with `PresentationInterval = IMMEDIATE` either way: the cap is the game's
  own V-Sync, not D3D9's.
- The main loop (`0x40E0xx`, message pump) calls `0xB35950` each pass and `SleepEx(0)` when it says
  "no frame due" (~2.5 million times per second, found with a temporary wait probe).
- `0x5C3B10` applies system.txt: `Window.Hz` → `0xB6C290` (word `[0x132BD78]`), `Window.VSync` →
  `SetVSync 0xB74DA0` (`mov al,[ebp+8]; mov [0x11B61A0],al`), also called from `0xB72F9C`, `0xB730DC`.
- Present parameters (`0xB70780`): windowed → interval IMMEDIATE always; fullscreen → depends on the flag.
- TauPatch (FixVSync): hooks SetVSync, remembers what the game asked and always stores 0; when the
  game asked for V-Sync, CreateDevice/Reset get `D3DPRESENT_INTERVAL_ONE` (real V-Sync at the
  monitor rate). Located through its caller in `0x5C3BA0`:
  `8B 45 F0 50 E8 ?? ?? ?? ?? 83 C4 10 80 7D F0 00 0F 84 ?? ?? ?? ?? 80 7D EC 00` (unique).
- Side effect found 2027-01-01: `0x653230` refills the video options object from the live state
  (`0xB6C280` → getter `0xB74DB0` → `[object+0x12]`), and `0x632B10` saves that as `Window.VSync`. With the
  flag held at 0 the game saved V-Sync as off. TauPatch now puts the player's choice in `al` at `0x653286`.
- MarkerPatch's DS2 limiter (`fpsLimiter`) has no direct DS3 counterpart.

## Mouse (raw input)

- Mouse rate filter `0040D820` (thiscall: dt, float* x, float* y; ret 0xC). Reads the mouse as a
  virtual right stick through `00ABC510` (returns at `0040D8DE`, X at [ebp-4], Y at [ebp-8]),
  averages it over [esi+4] = 1/30 s, blends with the previous window, normalizes by 1/(t x 30)
  and clamps to ±[esi+0xC] = 2. This is the smoothing and the acceleration. Callers: `0073F402`
  (chase camera state) and 8 others.
- Chase camera state `0073F310`: yaw -= [esi+150] (0.0611) x [esi+70] (frameTime x 30) x 2.15 x
  rate. Linear once the filter returns stick / (frameTime x 30). Measured live: the aim yaw then
  stops the frame the mouse stops, 0.131 rad per stick unit, frame-rate independent.
- Orientation damp `0073EF10` (factors at [esp+8], [esp+0xC] on entry), called from the camera
  update `0074D6F0` at `0074DA6D` (follow, 1 - [esi+148] x dt30), `0074DB89` (aim direction,
  [esi+5F4]/[esi+5F8] blended in the state function) and `0074DC60` (aim transition). Factors of 1
  remove the camera lag. Only fixing `0074DA6D` left a drift when not aiming.
- Active device: `[[011D1914]+578]` == 0x12 for the mouse.
- Vertical speed: at `0073F7E1` the chase camera computes pitch speed [esi+158] (0.0436) x
  [esi+70] x [ebp-0C] (1, from `0042EE80`) into [ebp-30], and yaw speed [esi+150] (0.0611) x
  [esi+70] x [ebp-44] (2.15, from `0042ED00`/`ED80`/`EE00`) x [ebp-18]: up/down is 3x slower.
  Confirmed live: writing the yaw speed into [ebp-30] at `0073F7F0` makes both axes feel the same
  (user: "horizontal et vertical sont identiques").
- Method and damping site from DeadSpace3-RawInputMouseFix by slopkhayzo (MIT).

## Physics at high frame rates (ragdolls)

- The game steps the Havok world once per frame with a smoothed frame time:
  00B4A030 -> 00B48D10 (game wrapper, also moves the player and AI: never skip it) ->
  008AA3C0 hkpWorld::stepDeltaTime(float) -> 008BEC70 hkpSimulation::integrate.
- hkpSolverInfo sits at hkpWorld+0x1C0: one 1, tau 0.6, damping 1, frictionTau 0.3,
  integrateVelocityFactor x4 (+0x30), inverse x4 (+0x40), dampDivTau, tauDivDamp,
  dampDivFrictionTau, frictionTauDivDamp (+0x50..+0x5C). 4 solver micro steps.
- Ragdolls flung at 280 fps, weaker at 30 (user). Ruled out live: hard keyframes
  (hkpKeyFrameUtility::applyHardKeyFrame 008A5A30; caller 005831F9 clamps invDt to 30 through
  00595850: removing the clamp made dismemberment snaps violent, ragdolls still flung) and
  per-frame impulses (none seen at deaths). Stepping physics at 60 Hz broke the player and AI.
- Fix: before each step, tau and frictionTau x min(1, stepTime x 30), derived values recomputed
  as setTauAndDamping does. Confirmed in game by the user (2026-12-17).

## Extras menu (investigated, not done)

- Extras menu object: vtable 00D49B00. Labels by index from the pointer table at 00EC881C
  ($UIMenu_Progress, $UIMenu_PreviouslyOnDS, $UIMenu_Credits) through vtable slot 46
  (004FA250: out+4 = label, out+0 = arg 4). Accept: slot 31 (0052A280, thiscall(index):
  0 Progress, 1 Previously on Dead Space 0050D7E0, 2 Credits 00520270). Input: slot 8 (event 0xD
  = MainMenuAccept).
- Item list source at menu+0x58 (vtable 00D4836C); count from its slot 1 (00C8E9C0, shared
  getter, [src+0xF0]); the menu resets it to 3 on each open. Forcing the getter to 4 made the
  game ask the label of index 3, but nothing was shown: the screen layout (data, not code) has
  three button slots. A fourth entry would need the UI layout data changed.

## Subtitles (in progress, 2026-12-17)

- Audio options object: global 0x11D191C, secondary vtable 0xD7ACCC (slot 0 = load 0x645090, reads "Audio.Subtitles").
  Applying the options sets bit 0x80 of `[[0x11D1A90]+4]` (0x632D20).
- Subtitle manager update 0x5B3E00: updates channel `this+0x1C` always and the subtitles channel `this+0x2C`
  (via 0x590B70) only when that bit is set. Read live at 0x5B3E38 only during dialogue.
- Each subtitle line is a new 0x50-byte element made in 0x5B3F70 (only caller 0x5B4B90, with the name "subtitles"):
  0x567970 copies the Framework::Text template (pos/size, justify, fontID hash, scale, colours, shadow).
  The text scale is at element+0x20 (0.64 in the shipped data). Element right after the copy: esi at 0x5B3FAC.
- Confirmed live: scaling element+0x20 right after the copy in 0x5B3E60 (return 0x5B3F04) makes the line bigger. Lines go through 0x5B4BB0 (arg 2 = channel name, "titles" or "subtitles").
- A MemoryAccessMonitor on a heap element crashed the game once: do not watch heap memory that the game frees.

## Automatic fire rate (checked, no fix needed, 2026-12-17)

- 0x455F20 sends iMsgSPShotFired once per player shot. Measured live with an automatic weapon:
  at ~280 fps a shot every 100-104 ms; with the 30 fps limit every 100 or 133 ms (3 or 4 frames).
  The rate holds at high frame rates; at 30 fps it is a bit slower because shots wait for a frame.

## Bodies and limbs (checked, no fix needed, 2026-12-17)

- No global corpse/limb limit found in the exe: "Corpses", "Dismembered Parts" etc. (table 0xED29A8) are
  entity group names; limits like m_maxDismemberedLimbs (2) are per enemy type data.
- In game (user, 5+ kills with dismemberment, wait, leave and come back): bodies, limbs and blood all stay.

## Camera shake

- Stomp and melee hits taken all run through one method: 0x72E330, slot 2 of the shake camera
  modifier vtable 0xDA22E0 (aligned-stack prologue, `this` in ecx, frame time at [ebx+8]).
- Fields seen live: +0x20 velocity (100), +0x24 amplitude, +0x28 noise (0.2), +0x2C duration (0.2),
  +0x30 a random unit direction, +0x84 blend 0..1, +0x80 current intensity (decays by
  dt/duration*amplitude). The random offset written to the camera is scaled by +0x80.
- Confirmed live: writing 0 to +0x80 on entry removes the shake completely (user: "Plus du tout").
- Not it: 0x630330 (player m_fShakeModifier getter, +0x5CC) and the readers of the
  CMD_SetCameraShake* fields (+0x294..) never ran during these shakes.

## Frame time (micro-stutter)

- Frame tick `00A99920` (thiscall, 1 arg, ret 4) measures the frame with QueryPerformanceCounter
  into [012A9A48] (seconds, float) and with timeGetTime (`00AC0840`, whole ms). The game uses the
  ms one: [012A9B08], copied to [012A9AA8] (the chase camera reads it). Flag [010CFF48] = 0 here.
- Measured live at ~280 fps over 40 frames: game 1/2/3/4/5 ms, real 2.2 to 5.1 ms (mean 3.6),
  about 10% error per frame, worst 1 ms for 2.5 ms.
- Fix: after the tick, the precise value replaces both (unless the game's is 0 or the precise one
  is outside 0..0.1 s). Confirmed live (user: "plus fluide"), ~279 fps steady.
- Possible further step if still uneven: hand the game the present-to-present interval instead.

## Door buzz

- Symptom: near some doors (kinesis torque doors among them) a continuous, stuttering buzz, in the
  base game, at any frame rate; at 30 fps it only sounds choppier.
- The audio engine (EAAudioCore / "EARS") logs through 0xA5F010, an empty `ret` in this build, so
  its call sites still push the arguments. Useful log sites (call instruction):
  - 0xB472FC `ASoundManager::Play("%s")`: name of a one-shot sound (the door buzz never shows here);
  - 0xB3E5D8 `ASoundManager::AddInstance(instanceID %d, guid 0x%08x)`;
  - 0xB4294C/0xB42977/0xB4541D/0xB45442 `DeleteInstance`;
  - 0xB35AF3 `Voice_Start[%d]: vel %d, rate %ld, rvb %d` (ecx = voice, vel stored at voice+0x1C,
    5th argument = the voice's source); 0xB35CC1 `VoiceFree`; 0xB352B5/0xB3AC11 Play/StopStream.
- Live, near a buzzing door: sound guid 0xA22CA953 is added about 240 times a second (2400 per 10 s)
  and deleted right after; about 30 times a second a voice starts within a few ms of an add, always
  with the same source value (a heap address, 0x100E045C that session). 490 of 494 voices in 15 s
  came from that source. No voice lives longer than a few seconds: the "loop" is restarts.
- Velocity 0 on those voices removes the buzz at every affected door; no other sound went missing.
  A time-window-only match (mute the next voice after each add) missed about 5% and left the buzz
  "par à-coups"; learning the source and muting all its voices fixed that.
- Fix: src/fixes/door_buzz.cpp + logic::DoorBuzzFilter: learns the source after 3 voices in a row
  (about 0.1 s), keeps it through pauses, forgets it after a minute without adds. A first version
  forgot it after 1 s, so the buzz came back for a moment after every pause.
  Until the source is learnt, the first voice after each buzz add is muted too, so the buzz is
  silent from its first voice after loading a save (other voices are rare: about 4 a second).

- Correction (2027-01-01), after a 0.1.1 user still heard the buzz:
  - Voice_Start logs four values only (index, vel, rate, rvb). The "5th argument" above is the
    caller's saved edi (an object of the playing sound, [player+8]), not a source id.
  - 240 adds a second leave about 4 ms between adds, so "a voice starts within 4 ms of an add" is
    true about 96% of the time by chance: it does not show that the buzz sound causes the voice.
  - New method: refuse the sound itself. 0xB46850 ASoundManager play(sound, ?, desc): [sound] is
    the name hash; returns a handle, or 0 with no free slot. Its caller 0xB470C0 also returns 0
    when a sound restarts too soon. Confirmed in game by the user (2027-01-01): no buzz.
- User report, 0.1.1 on Steam: crash at 0x994303 opening a buzzing kinesis door. 0x9942E0 unlinks
  an item from a linked list (over 2000 callers, 11 of them in the audio code) and runs off the
  end when the item is not in it. Cause not established.
- The EA app overlay opens with Shift+F1; up to 0.1.1 the menu took F1 with any modifier.

## Steam / EA app exe (store exe)

- Read from a Steam copy's deadspace3.exe (EAStore.ini: StoreName=Steam), not run. Same build as
  the tested exe (timeDateStamp 0x511E9327, same section layout) with one unnamed section added
  at RVA 0x12D4000 (SizeOfImage 0x12D6000). .text is encrypted on disk (entropy 8.0); the import
  table on file lists only SHLWAPI, KERNEL32 and USER32.
- Its entry point (RVA 0x12D4830) is in the added section: it loads Core\Activation.dll, calls its
  export ordinal 100, and that unpacks the game, fills in the imports (dinput8.dll gets loaded
  here) and runs the game's own start (RVA 0x782FF6, as in the tested exe).
- So TauPatch is loaded after the exe's entry point has run: hooking it, as 0.1.0 did, starts
  nothing. Since 0.1.1 TauPatch hooks the game's C runtime start (signature, 0xB82E89 in the
  tested exe) on a store exe, and Direct3DCreate9 / SetCursorPos / ClipCursor / GetAsyncKeyState
  in their DLLs when the exe's import table does not list them. Fallback: start at the first
  DirectInput8Create (late: the game creates its D3D device about 4 s before that).
- Nothing in the protection is changed; its code is never hooked.

## Camera unevenness when turning (measured 2027-01-01)

- Live, 280 fps fullscreen, V-Sync off, limiter at 280: frames are even (279-280 fps, 3.3-3.9 ms)
  and the frame time given to the game matches the real one within 0.05 ms (median).
- The yaw step per camera update (0x73F81B, [ebp-4] - [ebp-12C]) is always a multiple of
  0.001555 rad (0.089 degrees), one mouse count at the user's sensitivity. In a steady turn a frame
  gets 2, 3 or 4 counts, so the step changes by about a third from one frame to the next.
- Second recording, V-Sync on, 15000 updates sorted by turning speed: the step changes by 26-29% from
  one frame to the next at every speed from 20 to over 480 degrees/s (2 to 30 counts per frame);
  about 10% averaged over 2 frames, 7-8% over 3. Late frames: under 0.5%.
- The same share at 30 counts per frame as at 3 rules out the mouse's resolution (DPI) as the main
  cause. It fits reports arriving at a fixed rate (simulated: 1000 Hz gives 22-26%, 500 Hz
  26-34%): at 280 fps a frame holds 3 or 4 reports of a 1000 Hz mouse. Polling rate not checked.
- The game's own filter hid this at the cost of lag; RawInput removes that filter.
