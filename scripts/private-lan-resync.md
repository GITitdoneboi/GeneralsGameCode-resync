# Experimental private LAN consensus recovery (Zero Hour)

Opt-in for 2-8 connected human players, with distinct reachable IPv4 addresses. All players need the same patched executable and matching game data/mods. The lowest connected human slot coordinates recovery; the strict majority of matching states supplies the snapshot. The original lobby creator is not permanently authoritative. All peers authenticate recovery messages using the same randomly generated per-match key, exchanged automatically during lobby preflight. The LAN key exchange and the snapshot are not encrypted by the game. Do not expose the recovery TCP port to the public Internet. Public/online matches, reconnecting disconnected players and hostile participants are not supported.

## Install and use

Extract the packaged ZIP and run Install-Private-LAN.cmd once. The installer discovers EA App, Steam and retail Zero Hour installations; choose or browse only when needed. Choose whether to leave the current camera INI unchanged or change the original MaxCameraHeight setting to 600.0 in Data/INI/GameData.ini. The installer backs up the INI (or extracts it from the user's own INIZH.big when absent), preserving the original archives and requiring matching game data for recovery. It creates PrivateLANRecovery and a desktop Play Zero Hour - Private LAN shortcut without overwriting original executables. Launch the shortcut directly; no batch launcher or manually set environment variables are required. User data is isolated under %LOCALAPPDATA%/ZeroHourPrivateLAN/UserData.

1. Open Multiplayer > Network and host or join a LAN match.
2. Host: tick Re-sync on mismatch beside Limit Super Weapons.
3. Every guest: tick Re-sync on mismatch before clicking Accept. The setting is local opt-in, not forced on other players. Once a guest clicks Accept, leave and rejoin to change that choice. The key is generated automatically during preflight, sent only to requesting accepted guests and activated by the signed match start. There is no code entry or clipboard step.
4. Host: click Start to verify compatible game files. All players get the results in lobby chat. Once every player passes, click Start again within 60 seconds. The host and potential successor coordinators may need to permit inbound TCP 38088 on its private network firewall only.
5. Press F8 on any one human player while in the match to deliberately inject a random-state mismatch. Normal play doesn't require F8.

Private-match CRC messages carry the original simulation sample frame, so peers compare the same roster even when network run-ahead places CRCs in separate command lists. The game pauses at a safe simulation boundary after mismatch detection. The current coordinator waits for every expected human to authenticate and reports a vote table containing the current CRC, RNG CRC and next object ID. With three or more humans, a strict majority determines the recovery snapshot donor, which may be a guest. The donor saves once, the coordinator relays the same snapshot to everyone, all participants restore it, and the simulation resumes only after verified acknowledgements. Two-player ties retain the coordinator fallback (there is no independent majority). Check for "Re-sync successful. Match resumed." and PRIVATE_LAN_RECOVERY_PASS in private-resync-*.txt on every machine. If recovery cannot safely finish, the match closes instead of intentionally continuing with a divergent state.

## Compatibility and mismatch diagnostics

With recovery enabled, Start checks an authenticated SHA-256 manifest per human slot. It covers the running executable, engine loaded-INI checksum, effective virtual Data/INI files, Data/Scripts and Data/AI, the selected map and map-specific INI/SCB/Lua/XML files that are found. The file names and hashes, not file contents or absolute personal paths, are exchanged. A missing, extra or different file prevents start; up to three details per player appear in lobby chat and the host logs the full list in private-compatibility.txt. Every guest logs the host's displayed report. Old builds or guests who did not enable recovery may not respond and fail closed. If the roster/map changes or the check expires, Start verifies again. This conservative exact-byte comparison can reject harmless INI-only cosmetic or comment changes too. It does not prove that all possible simulation inputs are identical.

The in-game re-sync protocol reports player names and slots, RNG, objects/units/structures, player state, partition/pathfinding and AI differences relative to the selected majority authority, and the first differing object ID where available. The same authenticated report is written to private-resync-*.txt by each participant and displayed in game, before snapshot transfer. These are recovery-boundary observations, not proof of the first causal event or which player is responsible. A rapid additional mismatch within 300 simulation frames after successful recovery without a confirmed recurring sole outlier halts rather than cycling snapshots.

## No-majority fallback and coordinator migration

A split such as 2-2, 3-3 or 4-4 has no independently established correct current state. The experimental protocol 7 first looks for an eligible historical checkpoint (below). When no unanimous checkpoint and command history are available, the coordinator receives a dialog listing each distinct group with player names and slots. No choice is preselected. Select a group and click Use selected state, or click End match. Closing the dialog or waiting 90 seconds ends the match. Manual selection is explicitly an adoption of a state, not proof of fault or correctness. No player can be removed on an ambiguous vote. Rapid repeated mismatches in matches with three or more humans and without a confirmed recurring lone outlier terminate rather than repeatedly selecting states. A rapid two-player repeat instead offers the coordinator Retry re-sync (using the same host fallback) or End match; Kick player is disabled.

The current coordinator communicates its selected donor in the authenticated decision, and each client validates the selected slot against the matching-state table before acknowledging the commit. After the original host gracefully leaves, the lowest connected human slot coordinates subsequent recovery. CRC groups from the old roster are discarded. A hard crash, partition, unreachable coordinator during recovery, or recovery transport failure is not proven recoverable.

This development branch uses recovery protocol revision 7. All players must use exactly the same executable and matching game files. Prior releases do not include all of these features. Do not substitute this experimental build for the existing release until the periodic-scheduler and integrity integration tests pass.

## Experimental historical tie recovery

The periodic scheduler is intended to acquire two bounded, local snapshots for opted-in private LAN matches with at least three connected humans. The first capture is at simulation frame 300 (about 10 seconds at 30 logic FPS), then another every 1,800 frames (about one minute). A checkpoint can briefly pause simulation while it is serialized. Rolling journals record executed commands including empty frames.

At a tie, the recovery handshake compares checkpoint metadata and the ordered journal hash across all current peers and chooses the newest candidate with exact unanimous agreement. Local snapshots must still match their original file fingerprints and the journal must pass a non-destructive format check. If the latest is inconsistent or damaged, the other retained candidate may qualify. If neither qualifies, the explicit manual group selection or safe end-match choice remains. This is not an indefinite archive of every formerly agreed state: only two captures are retained.

During a committed rollback every peer locally restores the chosen checkpoint and replays already executed commands while the native network is paused at the current boundary. Replay must not retransmit inputs or rewind the transport. The coordinator compares every peer's replayed target CRC, random state, object counter and roster before signed release. A failure or a peer departure during recovery may require ending the match; migration before a subsequent recovery is distinct from migration during a committed rollback. The checkpoint/journal candidates are invalidated after recovery or a roster/session transition. Two-player matches continue to use the explicit coordinator fallback. A reproduced deterministic bug or incompatible data can still fail.

Protocol 6 passed a 4-4 tie across eight independent loopback clients, four graphical clients, and a late 4-human + 4-AI battle at frame 9062 with 901 matched follow-up frames. Protocol 7 adds the production-schedule prototype and corruption checks; the live test matrix was still pending at the time of this change. See private-lan-rollback-design.md for exact test results and limitations.

## Separate-machine test checklist

- Install the identical ZIP on each PC using the isolated patch installer; do not replace the original executable. Confirm every player uses the same mod, game data and map.
- On the same trusted LAN, all players opt in before Accept; no manual code is required. Verify the Start compatibility check succeeds, then start the match.
- After several minutes of ordinary gameplay, press F8 on **one** non-coordinator client. Confirm recovery and continue issuing commands, building and attacking for several minutes. Repeat at a later stage of a different match. A single intentional F8 is not a 2-2 tie test.
- Collect private-resync-*.txt and private-periodic-checkpoint.txt (when present) from each isolated user-data folder. Compare frame, authority, recovery outcome and pause duration. Never publish session secrets or private player addresses.
- Radmin, Tailscale and other overlays no longer require an address or adapter allowlist. Valid IPv4 endpoints are accepted independently of subnet; the authenticated roster and explicit opt-in are required. This does not prove LAN discovery or interface selection works on the overlay. Verify the game already joins normally on that private network before attempting recovery. Allow inbound recovery TCP 38088 only on the trusted LAN/Tailscale path on every potential coordinator; do not expose it publicly. Real separate-PC and Tailscale recovery are still release-validation work.

## Coordinator removal of a recurring mismatch outlier

The host is offered a three-way Windows confirmation dialog if the same non-host slot is the sole checksum/RNG outlier on consecutive authenticated recovery checks with the same roster, and at least three humans are connected. The same peer must be the outlier; all other peers must agree with one another. This is evidence of divergence, not proof that the player caused the underlying issue. A coordinator divergence or split consensus cannot be used to kick a guest. The coordinator may choose retry from the majority or stop when it is the repeated sole outlier. The choice is manual, not automatic:

- Kick player: remove the displayed player and resume with the survivors.
- Retry re-sync: retry with the original roster.
- End match: stop the match rather than resume a divergent state.

For a rapid repeated mismatch in a two-player match (within 300 simulation frames of successful re-sync), the coordinator receives the same dialog with Kick player disabled. Retry uses the coordinator fallback, not a majority claim. End match, closing the dialog, or its 90-second timeout safely stops the match.

All players receive the authenticated action, exact current simulation frame, target slot and original/reduced roster masks, acknowledge the action, and wait for the authenticated commit. The removed peer is notified and quits; it receives no second snapshot. Survivors restore the same selected majority snapshot, apply the stock disconnect handler locally at that frame, release the target's connection and future frame commands, reject late input from its slot and IP, and acknowledge the same new roster and restored CRC/RNG before resuming. Normal synchronized destroy-player semantics remove/transfer the departed player's assets. Slots are not renumbered, and later recovery can use the smaller roster. During every recovery, the coordinator and donor also restore the verified selected snapshot so reconstructed transient state is normalized on all survivors. During the connection barrier, the original reliable UDP transport continues relaying commands without advancing the paused simulation or triggering disconnect vote/timeouts.

All current peers, including the target, must reach and authenticate the recovery handshake; this feature does not promise to recover from a crashed, unreachable, or intentionally uncooperative peer. Guests wait up to two minutes for the host decision. If a required acknowledgement or restore verification fails, the match stops. Use matching patch versions, and only with trusted friends on a private network. This feature has no automatic kick setting.

## Active-match snapshot restoration and checksum history

The live checkpoint now preserves active AI groups in the recovery-only AI chunk: list order, group ID, member object IDs, cached movement speed, dirty flag and ground path. Group ownership is validated in both pointer and reference-counted builds, and object IDs are resolved against the restored world rather than copying addresses. The ordinary save file format is unchanged. The weapon-set loader also clears a freshly constructed object's default weapon when the saved slot is empty.

Recent native checksum groups are retained in a 64-entry in-memory history, including source simulation frame, first-seen/observed frame, expected/actual player masks, per-player CRC and outcome (agreement, divergence, incomplete or conflicting duplicate). The history is written to private-resync-*.txt at recovery or checkpoint-result.txt in a regression run; it is reset after recovery. This locates the first observed differing sample, not necessarily the first causal event. It does not continuously write checksums to disk.

The extended harness can fill unused lobby slots with actual brutal AI players. For example:

    & scripts/compare-multi-lan-resync.ps1 -Players 3 -AIPlayers 5 -LateToken -Frame 1500 -FollowFrames 600 -TimeoutSeconds 480

The initial active-game fixture (Twilight Flame, three human peers and five brutal AI opponents) reproduced a checkpoint save rejection with four live AI groups. After group serialization, it reproduced mismatched weapon availability on three construction dozers. Both defects were corrected: the same scenario recovered at frame 1506 with 258 objects at fault injection, identical snapshot bytes on the guests, and 601 matching frame-by-frame CRC/RNG values through frame 2106. This is more demanding than the earlier idle-human fixtures, not yet proof of reliable recovery in every long match.

The deeper fixture at frame 3606 exposed two more independent restore errors. Two ChinaStandardMine objects were created again by upgrade behavior during loading, adding 14 unexpected update modules (2517 saved versus 2531 rebuilt). Recovery now suppresses mine generation while the authoritative snapshot is being loaded, retaining the strict heap membership/order check. The stock partition refresh also consumed three queued undo-shroud reveals at the restore frame. The checkpoint-only rebuild now preserves the saved queue and lets the next natural simulation update process it.

For reproducible debugging, the harness supports a load-only probe of a frozen snapshot without replaying the entire match. Supply both expected checksum values from the original host to verify it rather than only comparing the independently loaded peers. Example for the recorded frame-3606 fixture:

    & scripts/compare-multi-lan-resync.ps1 -Players 3 -AIPlayers 5 -LateToken -LoadOnlySnapshot <snapshot> -ExpectedLoadCRC D1BCE228 -ExpectedLoadRNG 5171C4E9 -TimeoutSeconds 120

The original snapshot had failed to load. With the two fixes, three independent peers loaded it at frame 3606, all 334 object diagnostics matched, and the original host CRC D1BCE228 and RNG 5171C4E9 were restored exactly. A load-only test does not prove subsequent simulation remains deterministic. In fact, the next live retry verified all peers at frame 3606 but the untouched host differed from both identically restored guests at frame 3607, including RNG. This is evidence that CRC equality at the boundary does not cover all transient execution state. The host now goes through the same checkpoint restore path on every recovery (previously done only after player removal), still requiring its original network object, roster, frame, CRC and RNG to match before transmitting the authoritative snapshot and releasing the barrier. The next live regression passed: 329 objects at fault injection, three humans plus five brutal AI, same CRC/RNG at frame 3606, identical SHA-256 snapshot bytes across clients, and 1201 matching CRC/RNG samples through 4806. Recovery including all three reloads took about 3.3 seconds on local loopback. The real F8 / host confirmation regression also passed on three graphical peers, with two recoveries and 502 matching post-kick frames. After the host-reload change, eight human loopback peers also passed the middle-slot removal test (slot 1, survivor mask FD), two recoveries and 553 matching post-kick frames.

The compatibility fixture also verifies a shared custom camera configuration without editing installed game files:

    & scripts/test-private-lan-compatibility.ps1 -Players 3 -SameCameraHeight 600

All three actual graphical lobby clients parsed MaxCameraHeight=600.0 (rather than original 310.0) and passed the authenticated compatibility check. The fixture extracts the installed INIZH.big GameData.ini locally and changes only the maximum camera height in a temporary runtime; no game data is committed. This confirms that matching custom configurations are allowed, not that different configuration files or all mods are safe.

## Automated tests

From the source tree, stage legally installed game data in build/runtime (headless) and build/graphical-runtime (rendered). Use the GNU Windows build in build/resync/GeneralsMD/generalszh.exe. The headless D3DX8 test guard is not suitable for gameplay; rendered tests need the original verified Microsoft SDK DLL locally.

Run these commands in PowerShell:

    & scripts/compare-multi-lan-resync.ps1 -Players @(3,4,5,6,7,8) -LateToken -FollowFrames 300
    & scripts/compare-multi-lan-resync.ps1 -Players @(3,8) -Graphical -KeyFault -LateToken -FollowFrames 300
    & scripts/compare-multi-lan-resync.ps1 -Players 8 -WrongToken -LateToken
    & scripts/compare-multi-lan-resync.ps1 -Players @(5,8) -SplitCRC -LateToken -FollowFrames 300

Kick and Resume regression (two real faults, same slot):

    & scripts/compare-multi-lan-resync.ps1 -Players @(3,4,5,6,7,8) -LateToken -RepeatDecision kick -FollowFrames 600
    & scripts/compare-multi-lan-resync.ps1 -Players 8 -LateToken -RepeatDecision kick -RepeatSlot 1 -FollowFrames 600
    & scripts/compare-multi-lan-resync.ps1 -Players 3 -Graphical -KeyFault -LateToken -RepeatDecision kick -ExerciseHostDialog -FollowFrames 600
    & scripts/compare-multi-lan-resync.ps1 -Players 3 -LateToken -RepeatDecision retry -FollowFrames 600
    & scripts/compare-multi-lan-resync.ps1 -Players 3 -LateToken -RepeatDecision abort -SecondFaultSlot 0 -FollowFrames 600
    & scripts/compare-multi-lan-resync.ps1 -Players 3 -LateToken -RepeatDecision kick -PostKickFaultSlot 1 -FollowFrames 1100

The kick regression requires the target to receive no second snapshot or resume, all survivors to agree on the reduced roster, the target to be defeated and disconnected on every survivor, and at least 301 identical post-decision frames. The post-kick fault test exercises a later recovery using the reduced roster. The rendered dialog option exercises the actual Yes/No/Cancel host window rather than the test-only decision override.

Tie and migration regressions:

    & scripts/compare-multi-lan-resync.ps1 -Players 4 -LateToken -TieFault -TieAuthority 2 -FollowFrames 300
    & scripts/compare-multi-lan-resync.ps1 -Players 4 -LateToken -TieFault -TieAuthority 0 -FollowFrames 300
    & scripts/compare-multi-lan-resync.ps1 -Players 4 -LateToken -TieFault -Graphical -ExerciseTieDialog -TieAuthority 2 -FollowFrames 300
    & scripts/compare-multi-lan-resync.ps1 -Players 4 -LateToken -TieFault -Graphical -ExerciseTieDialog
    & scripts/compare-multi-lan-resync.ps1 -Players 8 -LateToken -HostExitFrame 60 -Frame 300 -FollowFrames 300
    python scripts/test-private-lan-consensus.py --compiler g++

The unit test extracts the actual selector and decision validation from GameEngine.cpp and enumerates sparse rosters and three state labels, including absent slot zero. The tie fixture validates both groups' injected divergence, authenticated decision, identical donor bytes, all-peer resume and frame-by-frame agreement (or no snapshot/resume on abort).

Real graphical lobby checks (staged runtime; test differences are confined to a separate fixture):

    & scripts/test-private-lan-compatibility.ps1 -Players 3
    & scripts/test-private-lan-compatibility.ps1 -Players 3 -DifferentFile -DifferentExe
    & scripts/test-private-lan-compatibility.ps1 -Players 8 -DifferentFile

The lobby fixture drives actual LAN create, direct join, accept, compatibility check and final authorization. It does not start the simulation. It checks that every player receives the same outcome; different-file fixture adds a harmless INI, different-executable fixture appends a byte to a copy of the executable. No installed game files are edited.

The fixture creates independent engines with distinct loopback addresses and an actual CRC mismatch. Each guest must load the identical snapshot, retain its existing network connection, reach the same frame, and match every checksum for 301 frames. The late-token option tests recovery enabled after initialization, like the GUI. KeyFault sends actual F8 messages to the graphical game's window. SplitCRC delays one peer's sampled CRC by five simulation frames and asserts that every peer observed the split. This exercises the timing race discovered in five-player graphical testing. The earlier two-peer rendered regression also tested player-state faults with 601 matching frames.

Observed kick regressions passed for 3, 4, 5, 6, 7 and 8 independent game instances with 500 or more matching continuation frames; a middle-slot removal and the actual graphical host confirmation also passed. A third induced mismatch after removal recovered with two survivors and 659 further identical frames. These tests use local network loopback, not separate computers. Physical cross-machine LAN matches, every map/mod, all possible mismatch causes, and removal of an unreachable peer remain unverified. Treat this as an experimental private-match build.


## Extended stress matrix (development)

The regression harness accepts a deterministic game seed and one exact playable
PlayerTemplate name per occupied human/AI slot (or Random), and records the chosen
templates on every peer. For example, run a rendered match on Fallen Empire with
aircraft and GLA AI factions:

    & scripts/compare-multi-lan-resync.ps1 -Players 2 -AIPlayers 2 -Graphical -LateToken -FaultPlayer -Map 'Maps\Fallen Empire\Fallen Empire.map' -Seed 12345 -Factions @('FactionChinaNukeGeneral','FactionGLAStealthGeneral','FactionAmericaAirForceGeneral','FactionGLAToxinGeneral') -Frame 3600 -FollowFrames 900 -TimeoutSeconds 600

The repeatable matrix records an explicit result, source revision, whether tracked
source was dirty, executable SHA-256, elapsed time and original logs for each case.
Its quick profile covers 2-8 humans, repeated recovery and removal, authentication
failure, delayed network CRC, graphical F8 and compatible/incompatible lobbies.
Its active profile exercises populated matches, multiple maps and factions, and
repeated recovery. Marathon includes 27,000 and 54,000-frame injections (15 and 30
simulation minutes at 30 Hz). A planned case is not a passed case.

    & scripts/run-private-lan-stress.ps1 -Profile quick
    & scripts/run-private-lan-stress.ps1 -Profile active
    & scripts/run-private-lan-stress.ps1 -Profile marathon
    & scripts/run-private-lan-stress.ps1 -Case recover-2,lobby-custom-camera-3


Development evidence (recorded independently of the previous release):

- Fallen Empire, seed 12345, two humans and two brutal AI (Nuke, Stealth,
  Air Force and Toxin): 172 objects at injection, recovery at frame 3606,
  901 matching samples through 4506, about 1.8 seconds.
- Twilight Flame, three humans plus five brutal AI at frame 9000 (494
  objects): first live recovery saved successfully but reloaded CRC
  5ABADFD1 instead of 1161E143; RNG 8DC0417D was unchanged.
  The original checkpoint was replayed from disk. All 499 saved object
  diagnostics, partition and pathfinder state, and player checksums matched.
  The failure was isolated to AI groups: 33 saved, 30 reconstructed.
  Stock TunnelTracker and OpenContain restored existing passengers by
  removing their AI group membership. Private recovery now preserves that
  membership during loading. Replay preserved 30 contained memberships,
  restored all 33 groups, and restored the authoritative CRC/RNG on all
  three independent peers.
- A fresh live attempt reached frame 9011 and verified the host reload,
  but the host took about 79 seconds and guests expired after 15 seconds.
  Snapshot bytes are now sent before the host reload so peers can reconstruct
  concurrently. Authenticated snapshot operations receive a separate
  180-second timeout; authentication/decision timeouts remain unchanged.
  A successful restore on every survivor is still required before resume.
- Third live Twilight Flame attempt passed: three human peers and five brutal
  AI, 494 objects at injected frame 9000; recovery at 9024, payload 5899006
  bytes, host CRC 4894F24C / RNG A04553DD, all authenticated ACKs received.
  Recovery took 76687 ms with all three peers on one PC. All 1801 frame,
  CRC and RNG samples through 10824 agreed, and all snapshot SHA256s matched.
  The live snapshot had a naturally occurring ID gap (saved 1892, next
  surviving ID 1891), also retained after reload.
- Deliberately delayed host and guest restores (25 seconds each, separate
  rendered three-peer tests) both passed with 301 matching continuation frames.
- Eight rendered peers running concurrently with the large battlefield test
  exited before a native mismatch, after the F8 message was posted. This is
  not a recovery pass; retest independently of the eight-AI workload.
- Object ID counter: the existing saved map block contains the original
  high-water counter, but stock load recomputed it from the live objects.
  Recovery now retains the original counter after reconstruction and rejects
  any overlap with surviving IDs. No new save format is required.
- The graphical matrix passed F8 (2), actual kick confirmation (3),
  identical lobby (8), different executable (3), different INI (8) and
  shared camera height 600 (3). The last three required a retry after
  fixing the harness to wait for its own processes to exit and restoring
  its environment between cases.

Use slow host/guest delay cases to check that a paused peer cannot timeout
at the previous 15-second threshold:

    & scripts/run-private-lan-stress.ps1 -Case slow-host-restore,slow-guest-restore

Only one simultaneous suite per staged runtime: each test copies the binary to
its own test executable in that runtime. Do not edit installed game data, and do
not publish a test package unless the relevant cases have succeeded.

## Packaging

Commit source and build the tested GNU Windows executable, then run scripts/package-private-lan.ps1. It creates a ZIP with executable, redistributable winpthreads library and license, source.zip, checksums and installer. No original game assets or Microsoft SDK DLLs are distributed. The installer uses a separately obtained, exact-hash- and Authenticode-verified Microsoft SDK archive without executing the archive or installing DirectX system-wide. Optional legacy batch launchers remain for developer regression testing.

## Private LAN diagnostics and checkpoint export (experimental fork)

These features are enabled for opted-in private LAN matches only. They do not change gameplay rules, simulation frame ordering, or the CRC compatibility checks.

- **Ctrl+Shift+F9:** display a current local network/performance summary. Each participant writes a timestamped private-network-diagnostics text file in its Zero Hour user-data directory, sampling approximately every five seconds. Simulation FPS is measured from elapsed time and frame advancement; draw FPS counts completed WW3D render cycles rather than physical monitor presents. Frame-ack latency is a smoothed engine round-trip measurement, not a raw ping; its history is initially seeded and can become stale during a stall. The normal packet router has other players' reported legacy FPS/latency estimates; other peers show unavailable remote metrics. A connected slot means membership, not proof that packets are arriving. Negative values are unavailable. Traffic rates are measurements, not packet-loss estimates. A stopped simulation alone does not identify fault or blame.
- **Ctrl+Shift+F10:** the current re-sync coordinator can export a timestamped local peer checkpoint to the Save directory. Serialization occurs at a frame boundary and must leave frame, CRC, RNG and object counter unchanged. The disk/hash worker publishes the snapshot and a sidecar .sav.txt with SHA-256, byte count, frame and roster mask. This is marked LOCAL_PEER_CHECKPOINT_ONLY; it is not a resumable multiplayer save for a new lobby. Do not open it with the ordinary single-player load menu.
- Temporary interruption grace: private opted-in LAN timeout is at least 120 seconds (retail configuration remains unchanged). The normal disconnect vote remains available; a previously removed or restarted player cannot rejoin through this feature. It does not implement a new IP/session authentication handshake.

Regression fixture (use an isolated runtime and the candidate executable):

    .\scripts\compare-multi-lan-resync.ps1 -Players 3 -Frame 480 -FollowFrames 300 -LateToken -Graphical -DiagnosticsExportFrame 90 -ReconnectStallSeconds 70 -TimeoutSeconds 220 -BinaryOverride <candidate> -RuntimeOverride <isolated-runtime> -NoLegacyDependencies

The fixture suspends only its own last test peer for seventy seconds, resumes it in a finally block, then requires a later controlled mismatch to recover with identical follow-up CRC traces. The export test checks that only the coordinator produced a checkpoint and verifies its sidecar byte count and SHA-256. This is a synthetic test, not evidence that all real networking failures or late-game mismatches are solved.

## Fresh-session checkpoint resume (QA prototype only)

The new-session bootstrap can load a host-exported local peer checkpoint before
normal simulation resumes, verify SHA-256, file size, frame, CRC, RNG, object
counter and human roster mask, preserve the new network and receiver slot,
then initialise the command-frame ring at the restored frame. The path is
restricted to an explicitly configured automated private-LAN test. It is
not available in the regular lobby or single-player load menu. Production
resume additionally needs authenticated checkpoint selection/distribution,
full map/engine/player/faction/team/AI identity validation, and a coordinated
all-peers-ready barrier. Crash rejoin into an already running match is a
separate unsolved feature.

The source-equivalence regression compares 301 samples (frame, CRC, RNG,
object counter) from the original exported checkpoint onward with all
restarted peers, not just the peer-to-peer agreement after restore:

    .\scripts\compare-multi-lan-resync.ps1 -Players 3 -AIPlayers 3 -Frame 1000 -FollowFrames 100 -LateToken -Graphical -DiagnosticsExportFrame 600 -BinaryOverride <candidate> -RuntimeOverride <isolated-runtime> -NoLegacyDependencies -TimeoutSeconds 120
    .\scripts\compare-multi-lan-resync.ps1 -Players 3 -AIPlayers 3 -Frame 1000 -FollowFrames 100 -LateToken -Graphical -FreshResumeCheckpoint <exported-save> -CompareSavedContinuation -BinaryOverride <candidate> -RuntimeOverride <isolated-runtime> -NoLegacyDependencies -TimeoutSeconds 120

Regression (2026-12-03): three rendered peers, Twilight Flame, six configured
slots (three human, three AI). Prior to the fix the restored frame 600
matched, but frame 601 diverged from the uninterrupted run: partition CRC
changed while object, player and AI hashes, RNG and object counter agreed.
VictoryConditions reset on load; already eliminated players were processed
again and acquired another whole-map shroud looker. The versioned private
CHUNK_ResyncVictory now saves the cached roster, eliminated/victorious
masks, alliance/end-frame and victory-rule state. Restore rebinds local
identity, checks the saved roster, restores the bookkeeping rather than
reprocessing defeat, and is restricted to private network recovery. Ordinary
saves do not contain this block. Legacy reconstruction from player-dead
flags is allowed only in explicit fresh-resume QA with an older checkpoint.

On the same older checkpoint, source-equivalence passed all 301 frames
600-900, with subsequent induced re-sync at frame 1026 and 101 matching
frames. A newly exported 5,564,627-byte checkpoint with the new block also
passed the 301-frame source-equivalence comparison on all three restarted
peers, followed by a controlled mismatch at frame 1000 and 101 matching
frames 1007-1107. Normal in-session re-sync in its source run passed 101
frames 1006-1106. This is a controlled fixture with 223 objects, not a
natural late-game mismatch, complex battle or real Internet rejoin test.
The fixture finish signal is now polled independently of logic advancement
so a completed peer cannot strand another at teardown.

Separate fullscreen-host repeated-mismatch regression: two recoveries, actual Retry button clicked by the harness, 502 matching post-decision frames 308-809 across three rendered peers. The dialog was exposed but did not acquire foreground in this multi-window automated run; this is not proof of real fullscreen foreground focus.

## Authenticated real-lobby checkpoint preflight (QA stage)

Private LAN compatibility protocol v4 includes an additional canonical
setup digest: human names and occupied slot type/faction/team/color/start
position, starting money, superweapon restriction, camera height, and
old-factions-only flag. Unoccupied slots are normalized; IP addresses,
acceptance flags, the room name, and a newly generated seed are not part
of the identity. The original checkpoint contains the authoritative RNG.
All participants must agree on this digest; the authenticated Start
packet also commits the exact manifest root. A lobby setup change
invalidates a successful preflight. Ordinary non-opted-in LAN starts
retain the existing path.

Manual checkpoint export from such a match appends rules_sha256 and
setup_sha256 to the LOCAL_PEER_CHECKPOINT_ONLY sidecar if the connected
human roster still matches the authenticated original roster. The former
covers executable, rule/script files, selected map and map-specific
overrides; the latter covers the original setup before random faction,
position and color selection. The snapshot and sidecar are still local,
and old exports without these bindings cannot pass this preflight.

The real-lobby fixture accepts a local save selection per process through
an isolated-test environment variable. Each peer verifies the bounded
sidecar, original rules/setup and roster, exact size and SHA-256 of its
local save, and adds the save and sidecar hashes to its authenticated
compatibility manifest. Directory names are kept local. A checkpoint
selection explicitly cannot start a match yet (including bypassing the
Start button); a successful compatibility check alone does not load it.

This verifies shared match configuration and file identity, not the
historical identity of someone using the same display name. Production
resume still requires a safe UI/file distribution workflow, persistent
per-participant cryptographic identity proof and a coordinated
authenticated load-and-ready barrier. The prior independent QA
fresh-session resume probe remains separate and disabled in normal play.

To test in a staged runtime, first run:

    .\scripts\test-private-lan-resume-preflight.ps1 -Binary <candidate> -Runtime <isolated-runtime> -Mode Export -Players 3

Then supply the emitted checkpoint path:

    .\scripts\test-private-lan-resume-preflight.ps1 -Binary <candidate> -Runtime <isolated-runtime> -Mode Verify -Players 3 -Checkpoint <exported-save>

Repeat with MissingGuest, TamperedGuest, MetadataConflict (3 players) and
WrongRoster (2 players) and WrongSetup (3 players, host starts with a different cash amount). Verify requires all peers to validate their
independent local copies and the host's second Start action to be
blocked. Negative fixtures require a compatibility failure and specific
diagnostic. Each fixture launches real independent graphical lobby peers;
it never stops an unrelated game process or alters installed game files.

Regression results 2026-12-03: the real three-peer automatic-key graphical
lobby started a normal match and exported a 5,266,855-byte checkpoint at
frame 90 (CRC 6C688993, RNG BC5EA264, object counter 218, human mask 07).
Verify accepted three separate copies and blocked the second Start action.
MissingGuest, TamperedGuest, MetadataConflict, WrongRoster, and WrongSetup
all blocked start, with the expected local or host diagnostic. No resume
from the real lobby was attempted; the tests intentionally stop at the
preflight boundary.
Existing rendered three-peer repeated-mismatch regression also passed, with two recoveries and 502 matching post-decision frames 307-808.

### Coordinated fresh-lobby load/readiness barrier (isolated QA)

This extends the preflight-only stage above, not normal multiplayer play.
The v5 compatibility metadata includes the original startup seed and an
authenticated resume-mode marker. Old checkpoint sidecars without the seed
are not accepted by real-lobby preflight; the independent synthetic probe
still supports its existing legacy test metadata. Resume remains disabled
unless the explicit isolated real-lobby test flags are present.

After authenticated start, each participant verifies exact checkpoint and
sidecar bytes again under read-only file handles, hashes both, and enters
a separately domain-authenticated TCP PREPARE/READY/RELEASE barrier. Peers
must match the selection before loading; host must observe every READY
after save load, exact restored frame/CRC/RNG/object counter, original
local slot, roster and pregame network rebase. The simulation does not
update while this barrier is open. Before preparation only, UDP transport
is serviced to complete the normal pregame loading handshake without
advancing game logic. Failed validation or load prevents release; an
interrupted final release is not an atomic distributed commit. The resumed
session uses a new network connection and starts with empty run-ahead
frames, so commands not present in the checkpoint are not recovered.

Fresh user profiles also need a Save directory when loading a checkpoint
selected elsewhere; map extraction now creates it before deserialization.
Block-level errors are logged for private recovery.

Test commands (using the same isolated candidate and runtime):
    .\scripts\test-private-lan-resume-preflight.ps1 -Binary <candidate> -Runtime <runtime> -Mode Export -Players 3
    .\scripts\test-private-lan-resume-preflight.ps1 -Binary <candidate> -Runtime <runtime> -Mode DelayedResume -Players 3 -Checkpoint <exported-save>
    .\scripts\test-private-lan-resume-preflight.ps1 -Binary <candidate> -Runtime <runtime> -Mode FailedLoad -Players 3 -Checkpoint <exported-save>
    .\scripts\test-private-lan-resume-preflight.ps1 -Binary <candidate> -Runtime <runtime> -Mode MixedMode -Players 3 -Checkpoint <exported-save>
    .\scripts\test-private-lan-resume-preflight.ps1 -Binary <candidate> -Runtime <runtime> -Mode Verify -Players 3 -Checkpoint <exported-save>

Observed 2026-12-03 with three independent graphical Vulkan game peers:
the frame-90 snapshot restored with CRC 4FE027EA, RNG 557A0386, and
object counter 218. Delaying slot 2 for five seconds held all clients
until readiness; all three then matched the uninterrupted source's 301
samples (frames 90-390, idle scenario, trace SHA-256
93FDE69D6DAA4969C94511F7D70D99437C352A2A7CE565B9D124F460251351B8).
Local camera and ghost perspectives stayed distinct, each with one
visible own structure and none obscured. FailedLoad rejected slot 2 and
recorded no RELEASE or continuation frames on any peer. MixedMode blocked
start. Verify still checked selection but blocked load/start.

Not a production saved-match feature: historical per-player identity proof,
normal lobby file selection/distribution, exporting new bound checkpoints
after a resumed match, and recovery after process/connection loss remain
outstanding. Same-machine three-peer fixtures do not establish cross-PC
or long-session reliability.

Movement regression: add -ExerciseMove to both Export and DelayedResume.
Slot 1 submits a real selection and movement command through the game's
message stream. The source and restored tests target execution frame
160, not submission frame: the fresh session initially uses the default
network run-ahead, while the source has already negotiated a different
value. In an earlier same-submission-frame test, all restored peers
matched each other; the source move executed at frame 129, the restored
move at frame 151, and their final frame-390 signatures matched. This was
a command scheduling difference rather than a peer mismatch. The fixed
test compares the full source trace with matching execution timing.

Matching-execution movement regression PASS: all three independent
restored clients matched all 301 source frames, including 35 distinct
simulation signatures, from frame 90 through 390. Source submitted the
move at frame 152 and restored client at frame 155; both executed the
same command at frame 160. Trace SHA-256:
83B47288C76B66627CC83F8D420C348CD1EDCF6A7DE1DDE36CA9B3DE0519B94D.
Five-second delayed readiness also passed in this run. The final build
was separately retested for rejected load and no release.

### Original match identity (v6)

Each re-sync-enabled LAN profile generates a persistent ECDSA P-256 key.
The private key stays local in PrivateResume/identity.dpapi, encrypted
with Windows DPAPI for the Windows user. Missing or invalid existing keys
fail closed; keys are never silently replaced. The host and guests sign
domain-separated fresh nonces, slot and manifest root. Host checks every
guest signature, records unique member public-key fingerprints, and signs
the original match identity and roster digest in the authenticated Start
message. Each participant stores a local match receipt. The host receipt
contains the original full fingerprint roster; guests pin the original
host key, own key, original slot, rules/setup and signed roster digest.

Exports include match_id and identity_roster_sha256. A real-lobby restore
requires matching local receipt and key, fresh original host signature,
and original guest signatures for their original slots. A copied or newly
created receipt alone does not confer authority. Old v5 sidecars are not
eligible. This is trust on first use within the trusted LAN lobby: it is
not online account authentication or a guarantee against tampering with
the user's own machine or theft of the protected key. Do not copy private
keys between users. The test harness copies isolated profiles on this one
Windows account to model restarting the same participants.

The initial three-peer GUI source export and delayed resume passed, with
55 distinct simulation signatures and 301 exact source-equivalent samples.
WrongIdentity and MissingReceipt blocked Start.
WrongProof also blocked Start on the host even after the substituted guest receipt was locally edited to match the wrong key.

### Lobby picker and authenticated automatic checkpoint transfer (v7)

In a trusted re-sync LAN lobby, host can select a .sav with its matching
.sav.txt sidecar using the new Select checkpoint button. A second click
clears it. Selection or clearing rotates the lobby consent epoch and
resets acceptance; the host must set the original map, roster and game
options before starting. The selected path remains local. All original
players must opt in and accept again.

The host hashes both files and starts a bounded background TCP listener on
the actual LAN IPv4 endpoint. The signed offer binds a fresh preflight
nonce, original match identity, lengths, SHA-256 hashes and the temporary
port. A guest checks the original host signature and local receipt, then
signs a fresh TCP challenge with its original slot key before the host
sends bytes. Guests independently hash both bounded files before an
atomic local write in PrivateResume. The host cannot start until all
guests validate the files and manifest; the load-and-ready barrier still
runs before simulation. Selection and transfer cancel on abandoned lobby
or changed verified roster. This is authenticated but NOT encrypted LAN
traffic; it is not intended for untrusted networks.

QA Picker selected through the real graphical button callback with a
fixture-supplied file path (the native OS dialog itself was bypassed).
Only the host had the original save before preflight. Both guests
received byte-identical save and metadata, and all 301 restored samples
matched the original movement source including 74 distinct signatures.
TransferWrongIdentity, TransferWrongProof (locally forged receipt), and
TransferCorrupt each blocked starting. Neither the rejected guest nor
corrupt transfer was published as a received checkpoint. Existing v6
sidecars do not pass a different executable/protocol manifest.

Restoration is now entered by the authenticated resume generation, not
by guest test file environment variables; production continuation does
not run the expensive per-frame QA CRC probe.

### Durable rolling crash checkpoints

In authenticated re-sync matches the host writes a timestamped
private-autosave-<match-id>-<date>-<time>-p<pid>-f<frame>.sav and its
matching .sav.txt metadata to the game's Save folder. First capture is
frame 300, then every 1800 logic frames (nominally 60 game seconds).
For three or more humans this reuses existing periodic checkpoint bytes:
there is no second game-state serialization; the worker writes the durable
copy after the ordinary periodic checkpoint. For two humans the existing
isolated export path captures the same state on that schedule. It is not
enabled for ordinary non-re-sync games. Both files must be present and
verify before a new lobby can restore them. Keep the newest two complete
autosaves per original match; manually exported checkpoints are not
pruned. A partial or corrupt pair cannot pass preflight. Only the verified
host can select a checkpoint; the original player identities and setup
are still required. This is a recovery to a checkpoint in a new lobby,
not live replacement of a disconnected process and not rollback-free
rejoining. Unsaved progress after the checkpoint can be lost.

QA ExportCrash (3 graphical LAN processes, loopback) generated the
automatic save at frame 300, compared 301 samples of the original moving
game (73 distinct signatures), forcibly terminated the coordinator, and
verified that both files retained their SHA-256 hashes. Picker then
restarted all three original profiles, automatically distributed the
checkpoint to both guests, waited for all peers to verify and load, and
matched all 301 original simulation samples.

The eight-slot fixture (3 humans + 5 Brutal AI configured in the lobby)
ran to frame 4200. At frame 3900 its third autosave was published, the
oldest was pruned, and both newest autosaves remained after forced host
termination. The source had 43 distinct continuation signatures after
scheduled movement. All 301 source samples matched across the three
processes and on resume from the frame 3900 checkpoint. Both guests
received byte-identical files. The deliberate FailedLoad regression
with the same setup released zero peers and advanced zero frames.
The AI setup did not produce large-army combat during this fixture:
CRC, RNG and object counter were unchanged between 300 and 2100.
This is not a late-game combat stress result.

Two-player ExportCrash also passed at frame 300 (63 distinct movement
signatures, 301 identical source samples); the recovered pair matched
all 301 samples after the host was terminated.

The actual Win32 file picker was also exercised with a two-player
checkpoint, using window handles scoped to the isolated host PID to
enter the filename and click Open. The lobby reported PICKER_SELECTED;
the guest received both exact files and all 301 resumed samples matched.

The same candidate passed the eight independent headless peers regression,
all FactionChinaInfantryGeneral, seed 27, Twilight Flame, deliberate
fault at frame 5400 and repeat decision retry. All eight remained in
the roster (FF), two recoveries completed and 501 matching simulation
frames followed the second decision (5508-6008). No pre-fault mismatch
was observed in sampled network diagnostics. This is a loopback recovery
test with induced faults, not proof of natural mismatch elimination or
large-unit combat. Genuine multi-computer LAN and live mid-match
reconnection of a restarted process are still unverified/not implemented
respectively.

### Direct crash-rejoin prototype: stage 1 (authentication)

At authenticated match start each participant has a per-match
rejoin-<match-id>.dpapi ticket in PrivateResume, containing the original
receipt, slot, IPv4 endpoints, original seed, serialized game options
and executable hash. It is sealed under the Windows user profile and
contains no shared session key. Reading requires the matching receipt,
persistent identity key and executable. The experimental TCP challenge
is deliberately enabled only in isolated QA profiles. Both sides sign
fresh nonces and the exact match, slot, executable, rule, setup and
identity-roster digests. The original host pins the joining player's
fingerprint and source IP. It returns a signed proof of acceptance, not
a grant of a gameplay slot.

RejoinProof used 3 real graphical LAN clients, 301 identical source
frames with movement, then forcibly terminated slot 2. On restarting
the same profile, the invalid signature was rejected by the live
original host; a second new process with the correct signature was
authenticated. The host PID remained unchanged. No simulation or UDP
queue was modified by authentication. No live gameplay rejoin is
advertised yet.

### Direct crash-rejoin prototype: stage 2 (live snapshot staging)

After mutual identity authentication, the listener requests one
bounded checkpoint from the original host's engine thread at a safe
update boundary. The host checks that serializing did not alter frame,
CRC, RNG or object counter. The worker signs the exact snapshot
metadata and SHA-256 under the fresh challenge, sends the bytes, and
the restarted guest independently verifies them before publishing a
QA-only rejoin-live save and metadata pair. These files are deliberately
not eligible as ordinary exported checkpoints (type=REJOIN_PROBE_ONLY).
The listener and state capture are isolated-fixture only.

The restarted guest reconstructs the original LAN options in a detached
LANGameInfo (no LAN socket), checks the original slot, endpoints, seed,
setup and roster digests, and recomputes the effective rules/map
manifest before authentication; ordinary preflight uses the same
shared rules-manifest implementation. The second complete crash test
captured frame 405 after the initial 301 source samples, with bytes
matching SHA-256 on both host and guest. The original host did not
restart. The separate credential test also rejected a tampered DPAPI
ticket and an extra effective INI in an isolated cloned runtime.
No original installation or original profile was modified.

### Direct crash-rejoin prototype: stage 3 (network epoch swap)

The isolated LiveRebase fixture has all existing graphical peers
agree on the identical frame, CRC, RNG, object counter, player roster
and a fresh UDP port with a separate authenticated barrier magic.
Each reserves its new socket before the barrier. The old network and
its pending command queues are destroyed only after PREPARE; a fresh
network uses the new port, same roster and existing game state.
Every peer must verify the local state and report READY before release.
Old UDP datagrams cannot enter the new socket. Unexecuted old
run-ahead orders are discarded (not replayed); this prototype is not
yet a production reconnect protocol. In the 3-player test, rebase
at frame 300 retained 301 identical continuation samples and 60
distinct state signatures including movement issued after rebase.

### Direct crash-rejoin prototype: stage 4 (autonomous authenticated rejoin)

An original host and all original guests create authenticated TCP control
channels after an opted-in real LAN lobby start. Mutual ECDSA P-256 proof
binds original identities, match, rules, setup, roster, executable, slot,
nonces and ephemeral ECDH exchange. The host rejects replacement of a
still-connected slot and unverified identities. When one original control
connection closes, a restarted original guest can request recovery.
The original host waits for the old UDP simulation to stall and captures
the live snapshot on the engine thread. It signs the snapshot digest,
state and fresh epoch parameters; ECDH-derived per-channel masks protect
the new random session key. All peers must independently verify state
and complete the existing fresh-network prepare/ready/release barrier.
No fixture control file, injected key, host restart, or replay is involved.
The snapshot payload is integrity-checked, not fully encrypted; this is
still an isolated trusted-LAN QA protocol, not an Internet service.

Graphical Windows/Vulkan regression results (one PC, independent profile
and loopback endpoint per peer; no installed-game replacement):
- 20261203-133828-RejoinProof-bbec49d8: 3 peers, rejoin frame 403,
  301/301 continuation samples, 47 distinct state signatures.
- 20261203-134101-RejoinProof-81df9566: 4 peers, rejoin frame 499,
  301/301 continuation samples, 74 distinct state signatures,
  valid credential clone denied while original slot active.
- 20261203-135036-RejoinProof-121950b1: 8 peers, rejoin frame 554,
  301/301 continuation samples, 111 distinct state signatures,
  valid live duplicate and bad identity proof denied.
  Snapshot SHA256 EECE5334AECE9555421831B420926F7CF11051CDB4D793639E103CA9CD9BAFEF.
  Continued gameplay included a normal unit move sent by the returned player.
  All seven original watchers authenticated; host PID 20928 remained alive
  and guest PID 22204 was replaced by PID 3624. Exit code 0.
- The first two eight-player attempts failed preflight, before gameplay:
  legacy LAN options shortened Compat0..Compat7 on guest peers. Actual
  settings and slot occupancy matched. Setup digest domain v2 excludes
  cosmetic names but retains cash, rules options and each occupied slot's
  type, faction, team, color and start position. The signed identity roster
  continues to bind slot ownership. Diagnostic setup fields are written
  in isolated test profiles. The successful 8-player run retains the same
  long-name fixture. Old setup-digest receipts are deliberately incompatible
  with the new executable/domain.

Reproduce with the same isolated binary/runtime arguments using
scripts/test-private-lan-resume-preflight.ps1 -Mode RejoinProof -Players 8
-ExerciseRejoinRelease -ExerciseRejoinMove -ExerciseAutoRejoin
-TimeoutSeconds 180.

Remaining production gates: user-driven ticket selection/reconnect menu,
nonblocking connection and progress/cancel UI, network-drop detection
beyond process close, authenticated reconnect grace/abort/kick handling,
rearming after a successful rejoin, handling multiple missing guests,
cross-machine testing, and a host-crash fallback. The current listener
is QA-gated and permits one recovery per match. No release or installed
game has been changed.

Late-match regression: the automatic host listener no longer expires at
180 seconds. It is cancelled with the match/lobby. Run
20261203-135335-RejoinProof-efb139e1 (3 peers, -RejoinDelaySeconds 190)
passed after the old listener expiry: crash/rejoin frame 6018,
301/301 identical continuation frames, 68 distinct signatures and
replacement unit movement. Snapshot SHA256
AB47BCE7FAED460D4C790930EEB42689080F84066231EBBE1D90BB487416EA6B.
The host retained PID 3576; replacement PID 21812. Exit code 0.
The wall-clock wait takes place after the initial source-state comparison,
rather than altering process clocks or the simulated frame counter.

Negative gameplay-settings regression: 20261203-135821-WrongSetup-02e93430, 3 peers, changed starting cash; RESUME_PREFLIGHT_WRONGSETUP_PASS actual=COMPAT_BLOCKED, exit code 0. The earlier overlapping attempt could not join slot 1 and was not counted.

### Direct crash-rejoin prototype: stage 5 (repeated recovery)

The generation-aware automatic QA path consumes each signed grant once,
allocates four distinct ports per recovery (barrier, watcher, final UDP,
temporary bootstrap), and generates a fresh key. The generation is
included in signed proof and grant. All players atomically persist the
next DPAPI ticket before READY; after the authenticated release the
original host starts the next listener and each living guest (including
the restarted guest) re-establishes its mutually authenticated watcher.
The original match/slot identity and original setup/rules remain bound.
No replay or control file is used. Separate per-epoch continuation, CRC
and release logs preserve evidence. Maximum 32 recovery generations
within the bounded port range. A failure during destructive rebase is
still fail-closed, and a crash before a new watcher authenticates is
not covered by this prototype.

20261203-140705-RejoinProof-44d78079: three graphical Windows/Vulkan
peers on one PC. Original host PID 2292 stayed alive. Three consecutive
recoveries in one match: slot 2 frame 499 (replacement PID 10708),
slot 1 frame 910 (PID 22680), slot 2 again frame 1319 (PID 18892).
Each epoch had 301/301 exact continuation samples, authenticated tagged
CRC messages, verified replacement unit movement (73, 73, 64 distinct
state signatures respectively), signed snapshots, rejection of an active
duplicate and invalid proof, and successful watcher re-arm on distinct
ports. Exit code 0, REPEATED_CRASH_REJOIN_PASS rounds=3.
Reproduce with -Mode RejoinProof -Players 3 -ExerciseRejoinRelease
-ExerciseRejoinMove -ExerciseAutoRejoin -RejoinRounds 3 -AlternateRejoinSlot.

Eight-player repeated recovery: 20261203-141034-RejoinProof-1e875c8f,
host PID 7332 retained, slot 7 rejoin frame 510 (PID 7628), slot 6 rejoin
frame 922 (PID 22724). Both 301/301 exact continuation samples, tagged
CRC messages and verified movement (44 and 111 distinct state signatures).
All seven watchers authenticated after each release. Negative fixture
sent an obsolete generation number to the current control port for the
vacant slot before sending invalid proof and then valid credentials;
the current listener explicitly rejected the stale generation. It took
no snapshot until valid proof. Exit code 0, REPEATED_CRASH_REJOIN_PASS
rounds=2. Reproduce with -Players 8 -RejoinRounds 2 -AlternateRejoinSlot
and the three automatic/release/movement switches above.

### Main-menu reconnect prototype

The experimental automatic-rejoin mode exposes a native Reconnect to Match
button on the main menu when a valid protected guest ticket is present.
It discovers the newest valid local ticket, verifies the executable,
receipt, identity, original lobby and effective rules, and derives the
reconnect endpoint from the ticket. No command-line match ID or port is
required. Host authentication, epoch receipt and snapshot transfer happen
on a worker thread; only the engine thread publishes the verified plan
and queues the detached load. The native button reports progress and
retryable failures, and suppresses duplicate actions while pending.
The command-line proof path still uses the same transfer implementation.
Menu status/callback diagnostics are in private-rejoin-menu.txt.
This remains isolated behind the test userdata and automatic-rejoin
switches; it is not a production release or cross-PC validation.

20261203-143056-RejoinProof-40ec1758: three graphical Windows/Vulkan peers.
Actual main-menu selection callback (fixture-dispatched GBM_SELECTED,
not a physical mouse click) discovered tickets without externally supplied
match, load or port variables. Slot 2 rejoined frame 488 (PID 19736);
slot 1 rejoined frame 898 (PID 16288). Host PID 13092 remained unchanged.
Each epoch released at the same verified state, with 301/301 identical
continuation samples, tagged CRC messages and unit movement (73 and 52
distinct state signatures), and all watchers re-armed. Invalid proof,
stale generation and active-duplicate attempts were rejected.
After closing the isolated host, a copied current guest profile retried
twice via the menu: both attempts showed host unavailable, the process
remained alive, and no gameplay bootstrap was queued. Exit code 0.

Reproduce using -Mode RejoinProof -Players 3 -ExerciseRejoinRelease
-ExerciseRejoinMove -ExerciseAutoRejoin -ExerciseRejoinMenu
-RejoinRounds 2 -AlternateRejoinSlot.

Eight-player menu-driven repeat: 20261203-143347-RejoinProof-8a9fa558.
Final build after gadget reuse guard. Original host PID 20396; slot 7
rejoined frame 534 (PID 23384), slot 6 frame 944 (PID 18460).
Both menu callbacks discovered tickets without match/load/port variables.
All eight peers produced identical 301-frame traces after each release,
verified movement (54 and 111 distinct state signatures), tagged CRC
messages, and all seven watchers re-armed. Active duplicates, stale
generation and wrong proof rejected. Two unavailable-host retry attempts
also passed, with the game process alive and no load. Exit code 0.
Reproduce with the preceding menu fixture command and -Players 8.

### Opt-in installed reconnect preview

The release uses GENERALS_RESYNC_PRIVATE_RECONNECT=1 only through a separate
Reconnect Preview launcher, with private isolated userdata. The ordinary
launcher disables it. All participants must use the preview launcher and
enable private LAN re-sync. This is not host-crash recovery.
20261203-144517-RejoinProof-9973134b verified one recovery but the second
restarted client was blocked by the ordinary single-instance mutex on
the shared test machine. The fixture-only graphical/peer-role/menu-click
guard now permits isolated private-profile replacements without enabling
multi-instance for normal launches.
Final release-gate run 20261203-144922-RejoinProof-57b2ee58: no test auto
rejoin flag; replacements use GENERALS_RESYNC_PRIVATE_USERDATA, not
GENERALS_RESYNC_TEST_USERDATA. Host PID 18364 survived. Slot 2 frame 524
(PID 2116), slot 1 frame 929 (PID 7488); both 301 identical samples on
all three peers, authenticated tagged CRC traffic, invalid/stale/duplicate
proof rejected, both watchers rearmed, and two unavailable-host menu
retries left process alive without gameplay load. Exit 0. This test
does not inject movement; the preceding three/eight-player QA runs did.
Reproduce with -Players 3 -Mode RejoinProof -ExerciseRejoinRelease
-ExerciseAutoRejoin -ExerciseRejoinMenu -ExerciseReconnectReleaseGate
-RejoinRounds 2 -AlternateRejoinSlot. Separate computers not yet validated.
