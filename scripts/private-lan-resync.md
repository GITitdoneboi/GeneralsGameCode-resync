# Experimental private LAN host recovery (Zero Hour)

Opt-in, two-human-player LAN matches only. Both participants must run the same patched executable and privately enter the same randomly generated 32-hex-character session code. It authenticates the recovery packets; the snapshot itself is not encrypted. Do not expose the recovery TCP port to the public Internet. No changes are made to the installed game. Use matching game data/mods on both PCs.

## Launch

On the staged Windows install, double-click Start-private-LAN.cmd and select H (host), C (client), or T (client deliberate fault).

Build the patched Zero Hour game using a supported Windows compiler and stage its executable and legally installed game data in a separate graphical runtime. For the current local layout the launcher expects build/resync/GeneralsMD/generalszh.exe and build/graphical-runtime, or specify -Executable and -RuntimeDirectory. The headless D3DX8 test guard is not suitable for gameplay; the launcher rejects it. The GNU Windows build requires the original Microsoft DirectX 8.1 SDK debug D3DX8 library locally; a supported MSVC build can use the static SDK library. Do not distribute SDK debug DLLs. If a copied third-party d3d8.dll wrapper crashes, remove it only from the separate staged runtime to use Windows Direct3D.

On host:
    powershell -ExecutionPolicy Bypass -File scripts/start-private-lan-resync.ps1 -NewCode

On client:
    powershell -ExecutionPolicy Bypass -File scripts/start-private-lan-resync.ps1

Share the generated session code privately; the client will prompt for it. Both PCs must use the same port (default TCP 38088) and normally working LAN connection. The host may need to allow inbound TCP 38088 on its private network firewall. Use Multiplayer > Network as usual. The isolated test user-data folder is build/private-lan-userdata unless overridden.

The host is the authority. If native CRC processing detects a mismatch, the game pauses at the next safe simulation boundary. The host serializes the game, the client authenticates and loads that state, both verify frame/checksum/random state, and the existing network session resumes. The in-game success message is "Multiplayer mismatch recovered. Match resumed." If recovery cannot safely finish, the match closes rather than continuing with partly restored state. See private-recovery.txt under the isolated test user-data directory.

## Deliberate test

Only on the client, add -FaultFrame 900 to the launcher command to inject a once-only random-state mismatch in a real two-player private match. Play normally after the recovery message and check the log for PRIVATE_LAN_RECOVERY_PASS on both peers. Do not use this option for normal play.

Automated regression:
    powershell -ExecutionPolicy Bypass -File scripts/compare-live-resync-peers.ps1 -Lan -Auto -PrivateTransport -Frame 120 -FollowFrames 300

Add -WrongToken to check that unauthenticated peers are rejected before the snapshot transfer. Add -Graphical to run the regression with two normal rendered game instances in build/graphical-runtime. Both test modes use separate loopback LAN IPs; the graphical RNG test passed 301 matching frame/RNG checks after recovery, and the graphical player-state fault test (-FaultPlayer -FollowFrames 600) passed 601 matching checks. Neither mode proves cross-machine recovery through a real LAN lobby. This is experimental, not a guarantee that all mismatch causes or map/mod states can be recovered. Online play, more than two human players, reconnecting dropped players and hostile hosts are not supported.

## Drop-in package

Use scripts/package-private-lan.ps1 after committing the source and building the tested GNU Windows executable. It creates a ZIP containing the modified executable, redistributable winpthreads runtime and license, full modified source archive, checksums and an installer. Game assets and the Microsoft debug SDK library are not included. On each PC extract the ZIP and run Install-Private-LAN.cmd, then choose the folder containing INIZH.big. The installer extracts the dependency from a separately obtained, hash- and signature-verified Microsoft SDK archive; it does not execute the SDK installer or change system DirectX. It installs into a PrivateLANRecovery subfolder, leaving the original game executable, DLLs and saves unchanged. Run PrivateLANRecovery/Start-Private-LAN.cmd in the game folder. The sidecar working directory is the original game folder; the executable's own directory supplies its dependencies.
