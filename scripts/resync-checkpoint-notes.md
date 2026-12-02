# Experimental host-authoritative checkpoint test

This is a local, offline diagnostic for the existing save/load snapshot. It is not
a multiplayer resync implementation. The normal install and main worktree are
not modified. The test only runs with explicitly supplied environment variables.

## Run
From a PowerShell prompt in D:\GeneralsGameCode-resync:
```powershell
.\scripts\run-resync-checkpoint.ps1 -Frame 30
.\scripts\run-resync-checkpoint.ps1 -Frame 120
```
The runner expects the experimental MinGW engine in
build/resync/GeneralsMD/generalszh.exe and a staged copy of owned Zero Hour data
in build/runtime. It places each run in a separate build/checkpoint-tests
directory, and never writes checkpoints into the normal game user-data folder.
Return 0 means restored frame + CRC + RNG match; a divergence is a failed
equivalence test, not a failed diagnostic. A missing result means the probe did
not execute.

The optional local d3dx8d.dll guard in the isolated runtime is NOT a real DX8
library. Every exported graphics call terminates the process and records which
function was called. It is used only by this headless runner; never distribute it
as a game DLL or run a graphic game with it.

## Verified results (29 November 2026)
Map: Maps\MD_USA01\MD_USA01.map.
- Frame 30: before 517A996A, after save 517A996A, after load 7A2CFEED,
  after full RNG restore 582502C8. This exact result was reproduced twice.
  1393 object CRC checkpoints match and in the same order.
  First cumulative difference after restoring RNG: partition manager.
- Frame 120: before 86317C38, after save 86317C38, after load 1BE01AE8,
  after full RNG restore 233556C4.
  Independent component CRCs before -> after RNG restoration:
  partition F7F6A3B1 -> 94BBE332, players 00102683 -> 00102683,
  AI E23C435E -> 623C4D3F. Objects match up to the partition manager.

Results are in build/checkpoint-tests/20261129-202728-96024601
and build/checkpoint-tests/20261129-203000-3a7c5e46.
The save files are actual existing engine checkpoint saves.

Next: investigate shroud data changed during load/post-process and AI/pathfinder
state, then assert identical CRCs over subsequent frames after restoration.
Only after deterministic restoration is verified should the multiplayer
barrier, host-transfer and resume code be designed. Normal loadGame resets the
network subsystem, so it cannot simply be called live in multiplayer.

The changes are an experimental local branch; review and disclose AI-assisted
code per the upstream AI contribution policy before any human-authored PR.


## Follow-up experiment: deterministic checkpoint restoration (29 November 2026)

Worktree: D:\GeneralsGameCode-resync; branch experimental/host-resync.
The original D:\GeneralsGameCode main checkout and installed game are unchanged.

Validated frame 120 save/load on MD_USA01:
- Before save, after save and immediately after load: engine CRC 86317C38.
- Logic RNG CRC before and after load: A375C9FD (all seven RNG words are transferred in the checkpoint).
- All 13,095 shroud cell checksums and all 1,401 queued undo-reveal records survive restoration. The ordinary partition update previously reapplied visibility changes; the checkpoint-specific rebuild skips that duplicate shroud operation while rebuilding value/threat maps.
- Additional checkpoint-specific snapshots restore pathfinder metadata and queue, AI ID counters, player retaliation mode, script-disabled input state and the update scheduler's exact order. The latter stores object ID, behavior-module ordinal and packed priority, validates membership, uniqueness, and the heap invariant before replacement. This does not persist pointers.

The first follow-on test drifted at frame 181; it was traced to a redundant retaliation command allocating an AI group when disabled script input was lost. Restoring the input gate eliminated that drift.
The next drift at frame 362 was traced to the heap rebuild changing equal-priority update ordering from frame 121, assigning RNG results to different turret owners at frame 284. Restoring the heap eliminated that drift. The complete turret trace hashes agree in the 20261129-211336-4448387c / 20261129-211400-d28fe359 pair.

Full-length comparison (300 follow-on frames, frame 120-420):
- Runs 20261129-211449-4671269c (control), 20261129-211515-e08397b3 (restored).
- ROUNDTRIP_PASS, both complete frame 420; 300/301 pairs match, including all RNG checksums.
- Only frame 398 differs (F5AFC159 vs B5AFC169, RNG 85FD766D both).
- At frame 398 all object checksums, partition cells, player CRCs, group IDs and pathfinder queue metadata agree; pathfinder m_cumulativeCellsAllocated is 28698 vs 28656. This counts explored pathfinding cells and affects the processing budget. Do not suppress it from CRC; reconstruct/transfer the missing grid/zone/occupancy state and compare path search details.
- Frame 420: both CRC 1D491F7D, RNG 85FD766D. This later equality is not sufficient for a full consistency pass.

Reproduce with:
  powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\compare-resync-checkpoints.ps1 -Frame 120 -FollowFrames 300 -TraceFrame 398

Known limits: offline headless Zero Hour campaign only. The experiment declines to save if active AI groups exist, rather than silently losing them. Full pathfinder grid state, all other unchecksummed state, independent machine/peer snapshot transfer, multiplayer pause/barrier and local-player mapping are not implemented. Ordinary loadGame resets networking; do not invoke it in a live network match. The passing scope must not be described as a multiplayer mismatch fix.

Strict passing regression (277 follow-on frames):
- Control: build/checkpoint-tests/20261129-211741-030beb6b
- Restored: build/checkpoint-tests/20261129-211807-2822ea62
- Exit code 0; CONSISTENCY_PASS: 278 identical frame and RNG checksums, frames 120-397.
- Reproduce: powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\compare-resync-checkpoints.ps1 -Frame 120 -FollowFrames 277
- Both last frame CRCs 93D00ED5, RNG 85FD766D.
- Frame 398 remains a documented failing regression in the separate 300-frame test.

## 2026-11-29: Verified deterministic restore and TCP recovery

- Full pathfinding state is captured in the experimental v3 pathfinder record, including logical zones, cell state, hierarchy and bridge layers. Restoring it after partition reconstruction removed the frame-398 divergence.
- Offline round trip: 301 matching game/RNG checksums, frames 120–420; log runs 20261129-212621-c862686e and 20261129-212648-a1a6cddf. Final CRC 1D491F7D, RNG 85FD766D.
- Two independent headless engine processes, isolated user-data/save directories, TCP loopback session: build/live-resync-tests/20261129-213232-09e25907. Client RNG was deliberately corrupted (CRC C631AC0B versus host 86317C38), restored from the host's actual 7,728,044-byte save, then both engines matched for 301 frames (120–420).
- Snapshot SHA256 matched at sender and receiver: 2AE0AE08CD5DFDF480A4D0495BF20328240958DF549F581853AB6F714D01981C.
- Reproduce: powershell -ExecutionPolicy Bypass -File scripts/compare-live-resync-peers.ps1 -Frame 120 -FollowFrames 300.
- This is a live checkpoint/recovery transport on a headless campaign simulation, not yet an ordinary LAN multiplayer match. Actual LAN CRC-triggered recovery, continued gameplay commands, additional maps and active AI, graphical UI and real remote machines require separate verification. The loopback test is intentionally not a public network protocol.

## 2026-11-29: Actual LAN lockstep and scheduled live recovery

- Tournament Desert, two distinct LAN slots, using the existing Network/ConnectionManager and UDP loopback. Same seed and map, two independent processes. Baseline: 301 matching checksums frames 120–420, run 20261129-214009-be2b92a2.
- Scheduled fault: run 20261129-214224-5a25330e; at frame 120 host CRC AF6DAC39, client CRC 76EDAC3B after real RNG damage. Host transmitted 1,355,073 bytes; client recovered CRC AF6DAC39 and preserved original NetworkInterface and local slot 1. Both ran to frame 420 with 301/301 matching checksums. SHA256 7C170587C3E288ECF69A24DC5462811E6158415551012137B674951C03C84CF2.
- Reproduce: powershell -ExecutionPolicy Bypass -File scripts/compare-live-resync-peers.ps1 -Lan -Baseline -Frame 120 -FollowFrames 300 (baseline); omit -Baseline for deliberate scheduled fault and real snapshot transfer.
- Recovery uses only the opt-in headless LAN test. The actual user-facing lobby and multiplayer UI have not been changed to expose recovery. Local test ports and token are allocated by the runner; private cross-machine negotiation and timeout/error handling remain necessary.

## 2026-11-29: Native detector-triggered live LAN recovery

- Run 20261129-214627-ac598dd9, actual game LAN networking on Tournament Desert. Injected real client RNG fault at frame 120; both native CRC paths detected the mismatch at frame 208. Host CRC D7934E21, client BF134E21. Sent 1,355,049 bytes with payload CRC CF834BCA; receiver independently restored state, original network pointer and slot 1 preserved. Both resumed at D7934E21 and matched exactly across 301 frame and RNG checksums (208–508). No subsequent native mismatch.
- Snapshot SHA256: 5E65390964B2ED67CE3AEAF4B7DA0147E4E9C0C86A1ADED6BCAF84B9111D4A1C.
- Reproduce: powershell -ExecutionPolicy Bypass -File scripts/compare-live-resync-peers.ps1 -Lan -Auto -Frame 120 -FollowFrames 300
- Automatic recovery is enabled only for this headless loopback test. The native mismatch handler defers recovery to the engine's frame boundary; the test fails if another native mismatch occurs after resume. It is not a general-purpose production recovery protocol.

- Second map and longer native regression: Desert Fury, run 20261129-214717-80786475; fault frame 245, native CRC mismatch frame 308, 901 matching frame/RNG checksums frames 308–1208; original LAN connection preserved. Snapshot 1,726,938 bytes SHA256 F9C17AF25AFE405DE37BBF99D2C4A3B309D3E78606E2136DA25998A28BA358AE.

- Non-RNG regression: Tournament Desert, run 20261129-214920-f1ee6719; client general/science purchase points altered at frame 120. Native detector caught it at frame 206: host CRC D7934E21 and client D792CE21 with identical RNG CRC 6E748139. Host recovery restored client CRC D7934E21, original network and local slot preserved; 301 identical checksums frames 206–506. SHA256 88E45BE19AB290797B532E85577D67FA3A1C81E518351700E11F68A42439A50F.
- Reproduce the non-RNG test: powershell -ExecutionPolicy Bypass -File scripts/compare-live-resync-peers.ps1 -Lan -Auto -FaultPlayer -Frame 120 -FollowFrames 300.
- Native automatic test accepts a CRC mismatch even if RNG CRC is identical. Follow-up still checks both game and RNG CRCs. This corrects the earlier RNG-specific transport assumption.
- Actual local simulation player index also remained 3 before and after the client reload (checkpoint-player-flags.txt), independent of network slot 1.
- Scope: two peers, loopback on one Windows machine, headless, no user-driven combat/building commands. This is a proof of live recovery, not a release build ready for normal friends' matches. Multiple clients, repeated faults, unsupported active AI snapshot states, cross-PC authenticated transport, UI state and full gameplay still require testing.
