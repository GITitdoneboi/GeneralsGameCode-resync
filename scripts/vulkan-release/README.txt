ZERO HOUR PRIVATE LAN - EXPERIMENTAL X64 VULKAN PREVIEW

Requires a complete, legitimate Zero Hour installation, 64-bit Windows,
Vulkan graphics drivers and the Microsoft Visual C++ x64 runtime if missing.
No retail data or third-party mod files are distributed.

INSTALL
1. Open the SFX and choose an extraction folder, or extract the plain RAR.
2. The graphical installer starts automatically from Setup.exe. After extracting the plain RAR, run Install-ZeroHour-Vulkan.cmd.
3. The installer locates EA App, Steam and retail copies automatically.
   When several are found you choose one; when none are found you browse.
4. Widescreen is enabled by default. If the original ZeroHourWidescreen.zip
   is in Downloads it installs automatically after SHA-256 verification.
   Otherwise the author download page opens; download the ZIP and continue.
   You can choose N to skip widescreen instead. ControlBar HD is not installed.
5. Launch via the Zero Hour Vulkan Private LAN desktop shortcut.

Widescreen uses a separate locally generated visual-only BIG archive,
excluding GameData.ini, so camera height remains an in-game setting.
The initial widescreen resolution is 1920x1080 if not previously chosen.
Windowed edge scrolling and cursor capture are enabled. Existing settings
are preserved. The original executable and BIG archives are untouched.
Widescreen UI mod: pWn3d, Stalker, xezon. Original download:
https://www.moddb.com/groups/cc-generals-lovers/addons/widescreen-for-zero-hour

Includes Vulkan water/projectile depth-state fixes, saved view height (default
500, up to 800), audio pitch/rate/ADPCM corrections, compatibility source
diagnostics, and private LAN re-sync and superweapon controls.

Experimental: full-length multiplayer, repeated re-sync and all rendering
paths are not comprehensively tested. Use matching builds and visual add-ons
on all multiplayer peers. The installer uses a process-only PowerShell execution policy override; it does not change system policy. This build is unsigned; follow your normal
Windows security policy. Source: source.zip, LICENSE.md, THIRD_PARTY_NOTICES.md.

CRASH RECONNECT - EXPERIMENTAL OPT-IN
Use the separate Zero Hour Reconnect Preview shortcut on ALL participating
computers and enable private LAN re-sync before starting. If a guest crashes,
restart using the SAME preview shortcut and choose Reconnect to Match.
Do not restart the host or recreate the lobby. A valid saved protected ticket
must match the original executable, identity, map and rules. The menu uses
the newest valid guest ticket. A normal launcher leaves reconnect disabled.
If the host is unavailable, the button reports failure and permits retry.
The protocol requires the original host and the other peers to remain in the
match; if recovery fails after destructive network transition, the game fails
closed. No host crash recovery or general internet matchmaking is promised.
All players must run the identical release and the same preview mode.
The automated tests used separate processes on one PC, not separate computers.