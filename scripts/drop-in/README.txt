ZERO HOUR - EXPERIMENTAL PRIVATE LAN RECOVERY

INSTALLATION
1. Extract this complete ZIP. Double-click Install-Private-LAN.cmd once.
2. Choose the existing Zero Hour folder containing INIZH.big.
3. If prompted, download the original Microsoft-signed DirectX 8.1 SDK archive
   or select your own verified copy. The installer verifies its exact SHA-256
   and Authenticode signature, extracts only d3dx8d.dll into the patch folder,
   and NEVER runs the archived EXE or installs an old DirectX runtime system-wide.
4. Open the Play Zero Hour - Private LAN shortcut (or generalszh-private-lan.exe)
   inside your game folder. No batch file or command-line setup is required.
   The original game executable, wrapper and saves are never overwritten.
   Removing the dedicated PrivateLANRecovery folder uninstalls the patch.
   Local saves and logs remain at %LOCALAPPDATA%\ZeroHourPrivateLAN\UserData.

TEST A PRIVATE 2-8 PLAYER MATCH
Every human player must install the same patch and use matching game data/mods.
In Multiplayer > Network, create or join a match.
Host: turn Resync on mismatch ON, click Copy and share the generated 32-character session
code PRIVATELY with all guests.
Every guest: turn Resync on mismatch ON, copy that code on your PC and click Paste, then Accept.
Host: press Start for a compatibility check. If all players pass, press Start again.
A different executable, INI, script or selected map in the checked manifest blocks
starting and the lobby reports the offending file(s) and player to everyone.
See private-compatibility.txt. Host may need to allow inbound TCP 38088
on the private network only. Do not port-forward it.
During play, press F8 on ONE non-host player to deliberately inject an RNG
mismatch. Do not press F8 on the host. A mismatch triggers recovery automatically
when all players have opted in. Expect a short pause and recovery notification,
then "Multiplayer mismatch recovered. Match resumed." Continue playing and check
private-recovery.txt on every PC, including the reported divergent state category.
If the same non-host player is the sole outlier on two consecutive authenticated
recovery checks (3 or more humans), the host sees a confirmation:
  YES = remove that player and resume, NO = retry, CANCEL = end the match.
The removed player exits, and the remaining players restore the host state and
continue with the smaller roster. A rapid repeat without a clear recurring
outlier ends the match safely. All peers must reach the recovery handshake.
If the recovery fails, stop the test and share
the logs. To play without injected faults, simply do not press F8.
Recovery is OFF on a fresh launch; verify all players opt in before each match.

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
lobby clients. Physical PCs, very long matches, every map/mod and all
possible mismatch causes are not yet verified.
This is experimental, for trusted private LAN matches only. The recovery
snapshot is authenticated, not encrypted. Do not use for public/online games.
Players must have distinct private LAN IPv4 addresses and remain connected.

This patch contains the modified GPL game executable and the redistributable
winpthreads runtime. No original game assets or Microsoft SDK DLL are included.
The corresponding modified source is in source.zip; dependencies and build
configuration are identified by the source repository's build scripts.
Source: https://github.com/GITitdoneboi/GeneralsGameCode-resync/tree/experimental/late-game-recovery
See LICENSE.md and LICENSE-winpthreads.txt.
