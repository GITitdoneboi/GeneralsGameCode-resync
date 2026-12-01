ZERO HOUR - EXPERIMENTAL PRIVATE LAN RECOVERY
ASYNC CHECKPOINT CANDIDATE (not yet multiplayer-validated)

Checkpoint serialization uses a bounded memory buffer; a background worker
writes and hashes the immutable snapshot. Replay command journals buffer
in memory, persist on recovery, and actual deterministic replay remains
on the simulation thread. Existing recovery must be retested before release.

INSTALLATION
1. Extract this complete ZIP. Double-click Install-Private-LAN.cmd once.
2. The installer automatically finds Zero Hour (EA App, Steam or retail).
   Choose an installation only if there is more than one; browse if none is found.
   Choose whether to leave your current INI unchanged or set MaxCameraHeight
   to 600.0 in Data\INI\GameData.ini. The installer backs up the original,
   extracting the original INI from your own INIZH.big only if needed.
   All players must use matching game data for recovery-enabled matches.
   Approve Windows administrator permission if required.
3. EXPERIMENTAL local MinGW build: includes the locally obtained, pinned
   DirectX 8.1 SDK d3dx8d.dll and libwinpthread-1.dll. They stay beside the
   private executable; no system-wide installation or download is needed.
   Keep this local package private and do not redistribute.
4. Double-click Play Zero Hour - Private LAN on your desktop.
   A second copy of the shortcut is inside the PrivateLANRecovery folder.
   No batch file or command-line setup is required to play.
   The original engine reads the normal GameData.ini camera setting.
   If you opted in to the camera change, see camera-restore-*.txt and the
   INI backup inside PrivateLANRecovery before uninstalling the patch.
   The original game executable, wrapper, BIG archives and saves are never overwritten.
   Remove the dedicated PrivateLANRecovery folder and desktop shortcut to uninstall.
   Local saves and logs remain at %LOCALAPPDATA%\ZeroHourPrivateLAN\UserData.

WIDESCREEN UI (ENGLISH)
The local installer expects the separately obtained ZeroHourWidescreen.zip. The source branch does not include third-party visual assets.
Control Bar HD is not installed. The installer validates the original ZIP
and creates OptionalVisuals.pack excluding GameData.ini. The private LAN
shortcut explicitly mounts the pack and uses your saved Options.ini resolution.
New widescreen profiles default to 1920 x 1080; existing choices are preserved.
Use a 16:9 resolution for the widescreen HUD.
On upgrades, old installer-owned OptionalVisuals.big backups are renamed
so they cannot be automatically loaded by the game. Retail archives remain
unchanged. To install without widescreen, use -VisualAddons None.
For re-sync matches use matching widescreen selections on all peers.
Camera height remains independent. Do not redistribute this local package.
The installer enables windowed edge scrolling and in-game cursor capture in
your private LAN Options.ini, preserving other settings and backing up changes.

TEST A PRIVATE 2-8 PLAYER MATCH
Every human player must install the same patch and use matching game data/mods.
In Multiplayer > Network, create or join a match.
The host superweapon dropdown offers None (construction prohibited), One (one per player), and Unrestricted. All participants receive the same rule, and changing it resets acceptance.
Host and every guest: tick Re-sync on mismatch before guests click Accept.
The host generates a fresh key during preflight and automatically sends it to
accepted opted-in LAN guests. No code, copy or paste is needed.
This key exchange is not encrypted by the game; only use a trusted private LAN.
Host: press Start for a compatibility check. If all players pass, press Start again.
A different executable, INI, script or selected map in the checked manifest blocks
starting and the lobby reports the offending file(s) and player to everyone.
See private-compatibility.txt. Every potential coordinator may need to allow
inbound TCP 38088 on the trusted private network only. Do not port-forward it.
During a private test, press F8 on ONE non-coordinator player to deliberately
inject an RNG mismatch. A mismatch triggers recovery automatically
when all players have opted in. Expect a short pause and recovery notification,
then "Re-sync successful. Match resumed." Continue playing and check
private-resync-*.txt on every PC, including the reported divergent state category.
If the same non-host player is the sole outlier on two consecutive authenticated
recovery checks (3 or more humans), the current coordinator sees a confirmation:
  Kick player = remove the displayed player and resume, Retry re-sync = retry, End match = stop.
The removed player exits, and remaining players restore the agreeing majority
state and continue with the smaller roster. With two humans, a rapid repeat instead
prompts Retry re-sync (host fallback) or End match; Kick player is disabled.
With three or more humans, a rapid repeat without a clear recurring outlier ends
the match safely. All peers must reach the recovery handshake.
Every mismatch recovery creates a separate local MismatchReports folder in
%LOCALAPPDATA%\ZeroHourPrivateLAN\UserData. pre-recovery.sav preserves the
original local state; state.txt records frame, slot, CRC history, RNG,
AI, pathfinding and individual object hashes; recent-commands.bin contains
up to 128 recent executed command frames (incomplete frames are marked);
The timestamped private-resync-*.txt records the attempt and outcome (UTC date and time, frame, slot and process ID). Collect each participant's corresponding folder.
Reports may contain player/game data; review before sharing. Nothing is
uploaded automatically. Old reports are not deleted automatically.
If the recovery fails, stop the test and share
the logs. To play without injected faults, simply do not press F8.
Recovery is OFF on a fresh launch; verify all players opt in before each match.

HISTORICAL RECOVERY (PROTOCOL 7 PRIVATE BETA)
For matches with 3 or more humans, the lowest connected human slot coordinates;
a strict majority can supply a snapshot even when the original host diverges.
When there is no majority, the experimental scheduler retains two local
checkpoints (first at 10 simulation seconds, then about once per minute).
At a tie it selects the newest candidate with unanimous CRC/RNG/object-ID,
roster and command-journal agreement. A damaged or inconsistent candidate
is rejected. If neither qualifies, the coordinator may choose one current
state group or end the match; that choice is not proof of fault.
Once all peers have restored and replayed the same commands, they must agree
on the target state before resuming. Replay or connection failures may end the
match. This prototype is not a guarantee against every mismatch.
Protocol 7 passed its periodic checkpoint and integrity matrices, including
rejection of damaged checkpoints/journals and safe fallback. The earlier MinGW graphical
4-client LAN match passed preflight, real Start/Accept, a 2-2 CRC split at
frame 2200, unanimous rollback to frame 2100, replay of 112 frames and two
commands, and 301 matching continuation frames. Same-PC recovery took 46 seconds.
A separate 3-human / 5-brutal-AI marathon recovered at frame 27056 after a
frame-27000 fault (786 objects) with 1801 matching continuation frames.
This is a private beta, not a guarantee of recovery from every desync.
The protocol-6 fixed-checkpoint test passed 4, 6 and 8 clients, a rendered
4-client test, and an active 4-human / 4-brutal-AI battle near frame 9062 with
901 matching continuation frames. Those were independent processes on one PC.
For Tailscale, 100.64.0.0/10 addresses are accepted by the validator; actual
LAN discovery, adapter selection and recovery over Tailscale are unverified.
Do not use public port forwarding.

This version passed 3-8 independent multiplayer loopback kick-and-resume
tests, with at least 500 matching continuation frames after removal, including
a middle-slot removal and the real graphical host confirmation. A further
deliberate mismatch after removal recovered with two survivors and 659
identical continuation frames. Previous recovery and file compatibility
regressions passed on 3-8 simulated LAN peers. The later active-game tests recovered a match with three human instances
and five brutal AI opponents (329 objects at fault injection), with 1201
matching CRC/RNG frames after the recovery at frame 3606. The host now
also reloads its verified authoritative snapshot. A graphical F8 / kick
regression passed afterward with 502 matching frames. A shared custom
GameData.ini MaxCameraHeight of 600.0 was accepted by all three graphical
lobby clients. Physical PCs, Tailscale, longer and more varied matches, every map/mod and all
possible mismatch causes are not yet verified.
This is experimental, for trusted private LAN matches only. The recovery
snapshot is authenticated, not encrypted. Do not use for public/online games.
Players must have distinct reachable IPv4 addresses and remain connected.

This patch contains the modified GPL game executable. No original game assets
or separate Microsoft SDK DLL are included.
The corresponding modified source is in source.zip; dependencies and build
configuration are identified by the source repository's build scripts.
Source: https://github.com/GITitdoneboi/GeneralsGameCode-resync/tree/experimental/private-lan-mods
See LICENSE.md.

No private IPv4-range allowlist is used. Radmin, Tailscale and other
VPNs can use their existing LAN game addresses without adapter whitelists.
Only valid unicast IPv4 endpoints, unique connected lobby participants and
authenticated, unanimously opted-in sessions may recover. The game
does not encrypt the lobby key or snapshots. Use a trusted network;
do not port-forward the recovery port or expose it publicly. Separate-PC
network and VPN testing remains required.

Recovery includes a non-activating progress panel with measured peer,
snapshot-byte and replay-frame progress where available. Saving/loading
and guest-side verification are indeterminate rather than guessed. The
panel performs no gameplay update and is closed before failure/removal
dialogs. Actual fullscreen presentation and recovery remain test gates.
