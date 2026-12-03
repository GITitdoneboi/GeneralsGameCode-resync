# Vulkan preview: auto-discovery and widescreen installer

The installer restores EA App, Steam and retail game discovery with manual fallback. Widescreen is the default visual selection. The original proprietary mod is supplied by its author; the helper verifies the locally downloaded ZIP and creates an isolated visual-only BIG excluding GameData.ini. No ControlBar HD or third-party assets are distributed. The launcher loads the isolated BIG via the engine's mod argument. Resolution defaults to 1920x1080 on a new widescreen profile and windowed edge scrolling is enabled. Existing installation and options remain separate.

## Reconnect preview and graphical setup
The native graphical setup detects complete game installations, offers the
verified original widescreen ZIP or no widescreen, allows an isolated install
directory, and displays asynchronous installer progress and errors. It creates
standard and Reconnect Preview shortcuts unless declined. The latter alone
enables the experimental crash-reconnect menu; all players should opt in,
enable private LAN re-sync and use the same build. The normal launcher does not
enable reconnect. See private-lan-resync.md and README.txt for test evidence
and limitations. No proprietary game or widescreen archive is distributed.

Package a clean committed checkout with scripts/package-vulkan-preview.ps1,
an x64 executable and a local WinRAR command-line tool directory. The script
creates a RAR, SFX, exact source archive and SHA-256 sums, then extracts both
archives and compares every included file to its stage hash.
