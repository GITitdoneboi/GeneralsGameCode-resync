ZERO HOUR PRIVATE LAN - EXPERIMENTAL X64 VULKAN PREVIEW

Requires an existing, legitimately installed Zero Hour game and 64-bit Windows,
a Vulkan-capable graphics driver and the Microsoft Visual C++ x64 runtime if
not already present. No retail game data is included.

INSTALL
1. Run the self-extracting archive and choose a writable extraction folder.
   Alternatively extract the normal RAR with WinRAR or another RAR tool.
2. Run Install-ZeroHour-Vulkan.cmd if it did not open automatically.
3. Select the installed Zero Hour folder containing INIZH.big.
4. Start the game using the "Zero Hour Vulkan Private LAN" desktop shortcut.
   The launcher is also in %LOCALAPPDATA%\ZeroHourVulkanPrivateLAN.

The launcher uses the original game directory for data, but the executable
and settings are separate under %LOCALAPPDATA%\ZeroHourVulkanPrivateLAN.
The installer never overwrites the retail executable, original BIG archives
or retail settings. Reinstalling preserves the isolated UserData directory.

Changes in this experimental preview:
- Native x64 Vulkan renderer integration with vanilla game content.
- Classic water rendering improvements and projectile depth-state correction.
- View height in display options and LAN lobby; default 500, maximum 800.
- Camera height preference persistence and always-on windowed edge scrolling.
- Audio playback rate/pitch and ADPCM decoding corrections.
- Compatibility diagnostics identify effective source archives and loose files.
- Private LAN re-sync and superweapon limit options carried forward.

Experimental: full-length multiplayer, repeated re-sync, projectiles in combat
and all rendering paths are not yet comprehensively validated. Use identical
builds and compatible game data on all peers. This is not the stable release.
This build is unsigned; follow your organisation's normal security policy.

Source: source.zip in this archive, LICENSE.md, THIRD_PARTY_NOTICES.md.
