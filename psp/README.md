# Cosmo Enhanced PSP prototype

The PSP target uses PSPDEV and SDL3, with the existing Episode 1 platform code.
It packages homebrew as EBOOT.PBP. It does not bundle commercial game data.

## Build
Install PSPDEV, including SDL3, CMake and Ninja. On Linux or WSL set PSPDEV to
the SDK directory, then run from the project root:

    PSPDEV=/opt/pspdev sh psp/build.sh

The resulting portable folder is ../cosmo-psp-build/CosmoEnhanced. An optional
first argument to build.sh selects another build directory.

## Run
Copy CosmoEnhanced into PSP/GAME in PPSSPP's memory stick. Provide your own
Episode 1 COSMO1.STN and COSMO1.VOL files either beside EBOOT.PBP or in its\ngamedata directory. Open EBOOT.PBP. PPSSPP's Memory Stick root (ms:/CosmoEnhanced)\nis also supported; the Mods directory must remain beside EBOOT.PBP.
Keep your own licensed game data separate.

Controls: D-pad or analog stick moves; Cross jumps and confirms menus;
Circle drops a bomb or backs out of settings; Start opens the in-game menu;
SELECT acts as Escape; the left shoulder is unbound. Level Results is available as a default-on mod.

This is an initial Episode 1 port. The PC and Android builds are separate.
Original AdLib/PC speaker audio is compiled in as a fallback. The MP3 Audio
Replacements and Soft Sound Effects mods are included and enabled by default.
Copy their complete folders (including audio files) to Mods next to EBOOT.PBP
when updating an existing installation. Only Episode 1 is playable in this
PSP build. Physical PSP hardware and iOS are not yet tested.

## PSP audio
Audio uses a native 44100 Hz device with a 512-frame buffer. The original
AdLib timing remains at its native rate. MP3 remixes stream in a background
worker through the PSP MP3 decoder, with a bounded PCM ring and a small initial
prebuffer. The decoder is released and reinitialized between tracks. Music is
mixed to mono, as on Vita. Soft WAV cues are preloaded, resampled with integer
arithmetic and mixed with up to four simultaneous voices, one reserved for
critical cues. Either audio mod can be disabled independently in the launcher.

## PSP performance pass

This release uses native PSP texture uploads for the non-interpolated display,
fast planar graphics conversion, cooperative thread scheduling and an 8 MiB
maximum read-through cache of the original game archives. The PSP CPU clock is
set to 333 MHz; physical-hardware battery and temperature were not tested.

In PPSSPP v1.20.4, the instrumented Episode 1 build retained about 58-60 display
FPS and 10.8 original game updates per second, with widescreen, smooth gameplay
and level results enabled. Those three mod defaults remain enabled. These are
emulator measurements, not physical PSP performance guarantees.

For diagnostics use COSMO_PSP_PROFILE=ON in a separate CMake build directory;
the packaged release is compiled with profiling disabled. PC and Android
rendering and timing behavior are not changed by the PSP-only paths.
