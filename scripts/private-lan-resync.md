# Experimental private LAN host recovery (Zero Hour)

Opt-in for 2-8 connected human players, with distinct private IPv4 addresses. All players need the same patched executable and matching game data/mods. The host is authoritative; each guest authenticates a single shared snapshot using the same randomly generated session code. The snapshot itself is not encrypted. Do not expose the recovery TCP port to the public Internet. Public/online matches, reconnecting disconnected players and hostile participants are not supported.

## Install and use

Extract the packaged ZIP, run Install-Private-LAN.cmd once, and choose your Zero Hour game folder containing INIZH.big. The installer creates PrivateLANRecovery without overwriting original files. Launch PrivateLANRecovery/generalszh-private-lan.exe (or the Play shortcut) directly; no batch launcher or manually set environment variables are required. User data is isolated under %LOCALAPPDATA%/ZeroHourPrivateLAN/UserData.

1. Open Multiplayer > Network and host or join a LAN match.
2. Host: click Resync on mismatch to enable it, then click Copy and share the generated 32-character session code privately.
3. Every guest: enable Resync on mismatch and copy the host's code on your PC and click Paste before clicking Accept. The setting is local opt-in, not forced on other players.
4. Host: click Start to verify compatible game files. All players get the results in lobby chat. Once every player passes, click Start again within 60 seconds. The host may need to permit inbound TCP 38088 on its private network firewall only.
5. Press F8 on one non-host player while in the match to deliberately inject a random-state mismatch. Normal play doesn't require F8.

Private-match CRC messages carry the original simulation sample frame, so peers compare the same roster even when network run-ahead places CRCs in separate command lists. The game pauses at a safe simulation boundary after mismatch detection. The host waits for every expected guest to authenticate, saves once, sends the same snapshot to all, receives verified acknowledgments from every guest, and releases the existing network session. Check for "Multiplayer mismatch recovered. Match resumed." and PRIVATE_LAN_RECOVERY_PASS in private-recovery.txt on every machine. If recovery cannot safely finish, the match closes instead of intentionally continuing with a divergent state.

## Compatibility and mismatch diagnostics

With recovery enabled, Start checks an authenticated SHA-256 manifest per human slot. It covers the running executable, engine loaded-INI checksum, effective virtual Data/INI files, Data/Scripts and Data/AI, the selected map and map-specific INI/SCB/Lua/XML files that are found. The file names and hashes, not file contents or absolute personal paths, are exchanged. A missing, extra or different file prevents start; up to three details per player appear in lobby chat and the host logs the full list in private-compatibility.txt. Every guest logs the host's displayed report. Old builds or a wrong session code may not respond and fail closed. If the roster/map changes or the check expires, Start verifies again. This conservative exact-byte comparison can reject harmless INI-only cosmetic or comment changes too. It does not prove that all possible simulation inputs are identical.

The in-game recovery protocol reports RNG, objects/units/structures, player state, partition/pathfinding and AI differences relative to the host, and the first differing object ID where available. The same authenticated report is written to private-recovery.txt by each participant and displayed in game, before snapshot transfer. These are recovery-boundary observations, not proof of the first causal event or which player is responsible. An additional mismatch within 300 simulation frames after successful recovery halts rather than cycling snapshots. The rapid-repeat guard has not yet been tested with a second deliberate fault; an actual in-game removal is not implemented.

## Host removal of a recurring mismatch outlier (planned)

Host-controlled manual removal is the default design. Track per-recovery fingerprints, identify a repeat *sole* outlier only when the other participants agree, display each peer's divergence and prior recovery history, and offer Retry, Remove selected player and resume, or End match. Never automatically blame the peer just because it differs from the host. A two-player disagreement or split consensus is ambiguous. Do not remove the host automatically.

Removal must occur at the held simulation boundary: authenticate the host decision and proposed surviving roster, acknowledge it on every survivor, use the existing deterministic DisconnectManager/ConnectionManager player-exit path, distribute the same authoritative snapshot and verify post-removal state and roster, then release the survivors together. The removed client must leave the session; no commands from that slot may enter future frames. Any missing acknowledgement or mismatching final state must fail closed. Exercise 3-8 players, a repeat RNG fault, a player-state fault, host divergence, two outliers, target leaving during recovery, rejected host decision, and subsequent ordinary matches/recovery with the smaller roster. This work needs a separate protocol/UI implementation and tests.

## Automated tests

From the source tree, stage legally installed game data in build/runtime (headless) and build/graphical-runtime (rendered). Use the GNU Windows build in build/resync/GeneralsMD/generalszh.exe. The headless D3DX8 test guard is not suitable for gameplay; rendered tests need the original verified Microsoft SDK DLL locally.

Run these commands in PowerShell:

    & scripts/compare-multi-lan-resync.ps1 -Players @(3,4,5,6,7,8) -LateToken -FollowFrames 300
    & scripts/compare-multi-lan-resync.ps1 -Players @(3,8) -Graphical -KeyFault -LateToken -FollowFrames 300
    & scripts/compare-multi-lan-resync.ps1 -Players 8 -WrongToken -LateToken
    & scripts/compare-multi-lan-resync.ps1 -Players @(5,8) -SplitCRC -LateToken -FollowFrames 300

Real graphical lobby checks (staged runtime; test differences are confined to a separate fixture):

    & scripts/test-private-lan-compatibility.ps1 -Players 3
    & scripts/test-private-lan-compatibility.ps1 -Players 3 -DifferentFile -DifferentExe
    & scripts/test-private-lan-compatibility.ps1 -Players 8 -DifferentFile

The lobby fixture drives actual LAN create, direct join, accept, compatibility check and final authorization. It does not start the simulation. It checks that every player receives the same outcome; different-file fixture adds a harmless INI, different-executable fixture appends a byte to a copy of the executable. No installed game files are edited.

The fixture creates independent engines with distinct loopback addresses and an actual CRC mismatch. Each guest must load the identical snapshot, retain its existing network connection, reach the same frame, and match every checksum for 301 frames. The late-token option tests recovery enabled after initialization, like the GUI. KeyFault sends actual F8 messages to the graphical game's window. SplitCRC delays one peer's sampled CRC by five simulation frames and asserts that every peer observed the split. This exercises the timing race discovered in five-player graphical testing. The earlier two-peer rendered regression also tested player-state faults with 601 matching frames.

Physical cross-machine LAN matches, repeated recovery during the same match, every map/mod and all possible mismatch causes remain unverified. Treat this as an experimental private-match build.

## Packaging

Commit source and build the tested GNU Windows executable, then run scripts/package-private-lan.ps1. It creates a ZIP with executable, redistributable winpthreads library and license, source.zip, checksums and installer. No original game assets or Microsoft SDK DLLs are distributed. The installer uses a separately obtained, exact-hash- and Authenticode-verified Microsoft SDK archive without executing the archive or installing DirectX system-wide. Optional legacy batch launchers remain for developer regression testing.
