# Last-known-good checkpoint and replay (next recovery layer)

Status: design, not a production rollback system. Protocol 5 uses majority recovery, explicit manual tie selection, and safe termination. A historical checksum match is not yet evidence that a replayable checkpoint exists.

## Relevant engine boundaries

- GameEngine::update() defers recovery until GameLogic::UPDATE() and GameClient::step() have returned. It can save and restore a live snapshot there without advancing the network during recovery.
- GameLogic::update() records the ordinary CRC only after script and terrain updates, before recorder and command-list processing. This is **not** the same state as the outside-update save boundary. Promoting a save based on the CRC sampled mid-update could certify the wrong state.
- RecorderClass::updateRecord() receives the ordered, delivered TheCommandList before GameLogic::processCommandList(). Its replay serialization stores execution frame, type, player index, argument types and values. Replay playback injects commands into TheCommandList and runs in a different engine mode, so ordinary replay playback is not a live rollback algorithm.

## Milestones (fail closed at every step)

1. Prove a non-disruptive, recovery-format checkpoint captured by all peers at exactly the same outside-update frame. Require CRC, RNG, object-ID counter and roster agreement; do not compare whole save bytes across peers because some local camera/UI fields differ. Verify no state mutation from saving and compare later frames with a no-capture control.
2. Add a separate tagged checkpoint attestation containing session/roster/generation, exact snapshot frame, CRC, RNG and next object ID. Retain at most two eligible checkpoints per session, promote only on unanimous complete matching attestation in current roster, disqualify on incomplete/conflicting votes or later roster/recovery transition. Bound size, CPU time and disk footprint. Do not replace the native mismatch detector.
3. Keep a bounded command journal of *executed* ordered game messages from the checkpoint to the recovery boundary. Mirror recorder serialization, deep-copy arguments rather than pointer addresses, include empty frame boundaries, track immutable sequence and per-frame command digest. A journal gap, oversized message or unrepresentable command invalidates the checkpoint. Require unanimous journal digest and target frame for replay.
4. Develop frozen offline rollback/replay harness first. Restore the checkpoint at frame C, feed the recorded command list for C through T-1 exactly once each, run normal deterministic simulation updates, suppress outgoing CRC/UDP, recorder duplication, local UI/audio effects and irreversible side effects. Compare an uninterrupted reference against replayed CRC/RNG/object-ID on every frame including real move/build/attack and AI commands. A bad command causing the original bug may reproduce the same failure; consensus is not proof of correctness.
5. Integrate into authenticated live tie handshake only after the replay harness passes. Freeze all peers at T, agree on C and journal identities, replay locally without advancing actual network frame queues, restore/preserve local player identity, selection and transport objects, and verify unanimous target CRC/RNG/ID/roster and ready barrier before resuming. Never rewind the transport or retransmit already executed player messages. On a replay failure, do not attempt to continue the partially changed simulation; retain an authenticated current-state donor snapshot as fallback if validated, or stop.
6. Stress late battles, departures, repeat divergence, sparse rosters, save failures, journal loss, network delay, actual player-issued commands, and real separate PCs. Profile long restore times before promising an unobtrusive rollback.

Current manual ties are useful, but must not be described as automatic last-known-good recovery. A checkpoint can be unanimously agreed and still contain a bug that later causes deterministic failure.

## Verified first milestone (30 November 2026)

The test-only capture hook runs after a complete logic update and before the deliberate fault/recovery probes. It uses the already tested recovery-format serializer, skips all ordinary games, never promotes a checkpoint into the live protocol, never rolls back the network, and fails the fixture if the target frame was skipped or saving changed the frame/CRC/RNG/next object ID.

Three independent loopback LAN processes and three brutal AI opponents (Twilight Flame, seed 12345) captured at frame 300. All recorded CRC 8DB632E4, RNG 838081F9 and next object ID 233. Compared with a separate no-capture control, their frame-900 pre-fault CRC was the same (5D9569EB); normal recovery and the subsequent 297 overlapping simulation frames were identical. A fresh 3-peer load-only probe loaded the historical frame-300 save and verified the saved authoritative CRC/RNG on each peer. These checks are performed by the external test harness, not an in-game consensus protocol. The capture fixture is a development tool, not a user-facing automatic checkpoint system.

Reproduce with a build of this branch and staged headless runtime:

    & scripts/test-private-lan-checkpoint-capture.ps1

Or capture at a specific frame before an ordinary deliberate native fault:

    & scripts/compare-multi-lan-resync.ps1 -Players 3 -AIPlayers 3 -LateToken -Seed 12345 -CaptureFrame 300 -Frame 900 -FollowFrames 300 -TimeoutSeconds 480

Next milestone: exact-frame checkpoint attestation and ordered command journal. A successful historical load by itself does not re-execute commands or reconcile the live transport.

## Verified delivered command journal

The regression-only Journal flag captures every executed frame in [CaptureFrame, Frame). Ordered network gameplay commands include originating player, type and typed arguments; CRC and replay-camera messages are excluded. The format uses bounded 32-bit words, explicit frame records including empty frames, no pointer addresses or union padding. A malformed/missed frame, unsupported argument or size overflow fails the fixture. Files are not trusted as an on-network protocol and are not yet used for replay.

At seed 12345 (3 humans, 3 brutal AI), slot 1 issued actual selection and movement commands into the regular message stream at frame 330 (object 215), followed by normal native delivery at frame 337. All 3 journals matched exactly across 600 frames, 2 executed commands, SHA256 42b2f4a16d6feb9b37d96a6ca77c2d0e13976749216d05842871b351cc46fad6. A native mismatch at 906 subsequently recovered through frame 1206. This proves recording, not re-execution.

    & scripts/compare-multi-lan-resync.ps1 -Players 3 -AIPlayers 3 -LateToken -Seed 12345 -CaptureFrame 300 -Frame 900 -FollowFrames 300 -Journal -TimeoutSeconds 480
    python scripts/verify-private-lan-command-journal.py <run-directory> --players 3 --start 300 --end 900

## Restore performance regression

The per-contained-unit debug print was removed without changing the saved group membership. Using the same frozen authoritative save and seed, the frame-9024 reload triplet completed in 12.7s versus 111.38s for the baseline; frame-54006 reload pair completed in 44.64s versus 117.43s. All peers matched the original authoritative CRC/RNG. These are elapsed load-only harness times, including launch/teardown; not end-to-end live recovery timings. The print was gated to regression user-data mode, so do not claim the full speedup for ordinary matches.

## Verified historical re-execution

The headless ReplayProbe fixture records CRC/RNG/next-object-ID at every outside-update frame, then independently loads its own earlier recovery-format save, reconstructs actual GameMessage objects from the bounded typed journal, and executes the original GameLogic update sequence once for every recorded frame. It suppresses ordinary CRC generation and recorder updates during the replay. The original network pointer and player mapping are preserved but no live continuation is attempted; the processes stop after verification. This is deliberately a test-only feature, not the automatic tie fallback.

- 2 human peers, seed 12345, frames 120-240: 121 identical reference states per peer (including selection and move), about 5.31 seconds to load and replay.
- 3 human peers plus 3 brutal AI, seed 12345, frames 300-900: 601 identical reference states per peer, two actual player commands, about 6.61 seconds to load and replay. Reference trace SHA256 2DA4FCEBD5625429F4CBC1B96D9230BD1B04A09D7C00D0ADB424E09C3B2E6241, final CRC CCC045E9, RNG ACA8ACE9, next object ID 244.
- Each test also verified bytewise-equal command journals from all participants.

    & scripts/compare-multi-lan-resync.ps1 -Players 2 -LateToken -Seed 12345 -CaptureFrame 120 -Frame 240 -Journal -ReplayProbe -TimeoutSeconds 480
    & scripts/compare-multi-lan-resync.ps1 -Players 3 -AIPlayers 3 -LateToken -Seed 12345 -CaptureFrame 300 -Frame 900 -Journal -ReplayProbe -TimeoutSeconds 480

Next: authenticated historical-state eligibility and online replay result agreement at a native mismatch. No claim of restored lockstep continuity until after the all-peer barrier and post-resume frames are tested.
