# Experimental private LAN Vulkan integration

Status: x64 MSVC build and visual/GUI smoke tests passed. This is an experimental local build, not a multiplayer-validated release.

## Provenance
- ModernGeneralsZH project: https://github.com/JaChriCaeTob/ModernGeneralsZH, source commit 040bf2cd6 (GPLv3). Source-only delta, no release archives or replacement graphic assets.
- Common ancestor: 2bfaea60b3b9d5a798a0d0a1aff7ea61b6cee3ed.
- Private LAN source: experimental/private-lan-mods at 6a6fd298934bf99e9ac72c561b65cc0eae93defa, its baseline 0f43d371d3981b94baaaacd6367106fe360a4d60.
- The common older upstream is intentional for the prototype: direct transplantation into the newer upstream failed due to changed source layout. This does not contain all newer upstream fixes.
- Private CRC handling uses the older MSG_LOGIC_CRC message; untagged traffic retains the legacy playback flag and tagged private LAN traffic uses the second integer as a frame. This adaptation has not been tested. Private path serialization was adapted to the older AIPathfind.cpp; the older frame-zero policy was not replaced.

## Intended scope
Native Vulkan / x64 and independent presentation pacing; keep private LAN re-sync and superweapon controls, normal camera height and original gameplay configuration. New visual effects default off. Original visual fidelity, option persistence, network compatibility and actual performance still require testing. No Reimagined game data, rule changes, executable or assets imported.

## Build checkpoint
Local worktree: D:/GeneralsGameCode-resync/build/qa-vulkan-integration.
Local build tree: D:/GeneralsGameCode-resync/build/vulkan-x64-local.
MSYS2 UCRT64 GCC / Ninja CMake configure succeeds with the experimental x64 changes, local Wine IDL compiler (mingw-tools/ucrt64/bin/widl.exe), WINE_WINDOWS_INCLUDE_DIR=C:/msys64/ucrt64/include, CMAKE_CXX_MODULE_STD=OFF, CMAKE_CXX_SCAN_FOR_MODULES=OFF. FFmpeg is disabled for this first build, so video playback is not validated.
The build is blocked in debug_debug.cpp (x86 inline assembly, pointer-size casts) and profile_funclevel.h (pointer-size cast). Do not hide these errors with -fpermissive. The existing x64 crash code omits legacy 32-bit ImageHlp symbol lookup; raw exception code/address reporting remains.
Logs: configure-3.log, build-3.log. This was the initial GCC checkpoint; superseded by the successful MSVC build below.
Preferred next step: use the original port's intended MSVC x64 + Windows SDK toolchain, then resolve compilation errors and run isolated smoke tests. Do not assume it builds with MSVC or that private LAN is compatible with earlier builds.

## Validation gates
1. Build and launch in a separate test runtime; no changes to installed retail or stable private LAN games.
2. Check original visual style, HUD and animation, camera movement, edge scrolling, resolution persistence and video playback.
3. Compare FPS/frame-time distribution and scrolling hitches using the same map and settings; check simulation speed remains unchanged.
4. Run LAN with matching experimental clients, verify host/guest start compatibility, repeated re-sync, spectator behavior, kick, timeout and a long mass-army game.
5. Package a local ZIP only after the candidate passes. Do not push or publish without approval.


## MSVC build checkpoint — 2026-12-02
- Installed the Microsoft VS Community 2026 x64/x86 C++ build tools (MSVC 14.50.35717), x64/x86 ATL and Windows 11 SDK 10.0.26100.0. No reboot was requested.
- MSVC build succeeded with local UCRT64 CMake/Ninja, with CMAKE_DISABLE_FIND_PACKAGE_ZLIB=TRUE (avoid linking MinGW zlib into MSVC), CMAKE_NINJA_CMCLDEPS_RC=0 (MSYS2 CMake lacks cmcldeps.exe), and INCLUDE containing a build-local afxres.h shim including winres.h. Bundled pinned zlib was compiled by MSVC. Full local command: D:/GeneralsGameCode-resync/build/vulkan-x64-msvc/build-msvc.cmd.
- Adapted two private-source references for the older base: WorkingDirectory's sidecar parent lookup and compatibility-manifest path canonicalisation. Both preserve the intended Windows path behavior; no network compatibility with other builds is claimed.
- Built D:/GeneralsGameCode-resync/build/vulkan-x64-msvc/GeneralsMD/generalszh.exe. PE machine 0x8664, 8,356,864 bytes; SHA256 ADB1FB7DAD65F7C10AD1820AACFF3142EA119B4CED5B25FE81D4117D9D7B8F39.
- Isolated runtime: D:/GeneralsGameCode-resync/build/vulkan-vanilla-runtime. Uses copied retail game data plus existing private lobby layout, without the replacement decals pack; no original installation files changed. Launcher: Launch Vulkan Vanilla Test.cmd; user data: D:/GeneralsGameCode-resync/build/vulkan-vanilla-userdata. Desktop shortcut Zero Hour - Vulkan Test. Vulkan flag is selected by the launcher.
- Smoke results: launched successfully; Vulkan loader and NVIDIA x64 driver loaded. Native renderer screenshots confirmed animated shell scene, LAN options HUD and map preview, superweapon dropdown and re-sync checkbox. Harness result GUI_RECOVERY_TOGGLE_PASS in vulkan-lobby-userdata/gui-recovery-test.txt. Alpine Assault direct-map single-player test ran more than 60 seconds, terrain/minimap/HUD visible. This test did not run a populated match.
- Initial renderer samples were ~0.2–0.8 ms on light scenes, not representative of a large-army game or scrolling hitches. 120 FPS setting unexpectedly limited rendering to ~30 FPS, so reverted to FPSLimit=No. High-refresh rendering is enabled, but a better configurable independent render cap needs follow-up. RenderFpsFontSize/SystemTimeFontSize/GameTimeFontSize/NetworkLatencyFontSize are 0 in isolated options.
- FFmpeg remains disabled. Actual multiplayer acceptance/authentication, mismatch recovery, fog-of-war, kick, repeated mismatch, edge scroll/hitches, gameplay fidelity and multi-hour stability are not yet proven. Source is local only; no release published.
