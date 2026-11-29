ZERO HOUR - EXPERIMENTAL PRIVATE LAN RECOVERY

INSTALLATION
1. Extract this complete ZIP. Double-click Install-Private-LAN.cmd.
2. Choose the existing Zero Hour folder containing INIZH.big.
3. If prompted, download the original Microsoft-signed DirectX 8.1 SDK archive
   or select your own verified copy. The installer verifies its exact SHA-256
   and Authenticode signature, extracts only d3dx8d.dll into the patch folder,
   and NEVER runs the archived EXE or installs an old DirectX runtime system-wide.
4. Open PrivateLANRecovery\Start-Private-LAN.cmd inside your game folder.
   The original game executable, wrapper and saves are never overwritten.
   Removing the dedicated PrivateLANRecovery folder uninstalls the patch.
   Local saves and logs remain at %LOCALAPPDATA%\ZeroHourPrivateLAN\UserData.

TEST A PRIVATE 2-PLAYER MATCH
On host select H and share the generated 32-character code privately.
On the client select T and enter that same code. Both machines MUST use the
same patch and game data/mods. Start a LAN game normally. Host may need to
allow TCP 38088 inbound on the private network only. Do not port-forward it.
At simulation frame 900 the client deliberately injects a mismatch.
The game should say "Multiplayer mismatch recovered. Match resumed."
Continue playing for 10 minutes and compare private-recovery.txt on BOTH PCs.
Use C (no deliberate fault) for ordinary private LAN client play.

This is experimental; two rendered local-loopback instances successfully
recovered RNG (301 frames) and player-state (601 frames) faults. Actual
cross-machine recovery, all maps/mods and all mismatch causes are unverified.
Not for public/online games, more than two humans or untrusted participants.
The recovery snapshot is authenticated, not encrypted.

This patch contains the modified GPL game executable and the redistributable
winpthreads runtime. No original game assets or Microsoft SDK DLL are included.
The corresponding modified source is in source.zip; dependencies and build
configuration are identified by the source repository's build scripts.
Source: https://github.com/GITitdoneboi/GeneralsGameCode-resync/tree/experimental/host-resync
See LICENSE.md and LICENSE-winpthreads.txt.
