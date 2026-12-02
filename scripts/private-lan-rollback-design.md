ï»¿# Last-known-good checkpoint and replay (next recovery layer)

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

## Experimental live rollback (protocol 6; regression-only)

The native mismatch detector freezes the real match at T. Each peer finalizes its ordered journal for [C,T), then supplies an authenticated record of checkpoint C, outside-update CRC, RNG, object ID, roster and SHA-256 of the journal. The coordinator distributes the entire authenticated table; each peer verifies its own entry and the roster. A strict majority still takes the normal snapshot route. A tie with unanimous history can choose action 3 (replay); a tie with missing or conflicting history uses the existing manual choice/abort route. A rapid repeat without an established authority still fails closed. In a two-player tie, the lobby-host fallback remains available through a manual Retry re-sync or End match choice on rapid repeats; kicking is disabled.

On committed replay, each peer loads its own C snapshot, preserves the original network and local player identity, executes only the recorded frames without resending executed messages, and discards obsolete CRCs and replay-generated messages. The coordinator compares the signed target frame/CRC/RNG/object-ID/roster tuples and sends a signed release only after every participant is ready. A destructive replay failure aborts rather than attempting a second unverified restore. Agreement is not proof that a checkpoint or command is bug-free.

Initial protocol-6 headless tests:
- 4 clients, 2-2 split, C=120/T=315: 195 replayed frames; all peers continued another 301 identical frames.
- 4 clients + 4 brutal AI, C=300/T=906: 606 replayed frames with actual selection/movement commands; 301 identical resumed frames.
- 6 clients, 3-3 split, C=120/T=308: 188 replayed frames; 301 identical resumed frames.
- An altered journal hash from slot 2 prevents historical rollback and allows manual donor slot 2, with 301 identical resumed frames.
- Ordinary 2-player fallback, 3-player majority (original host outlier), and ordinary manual 4-player tie all pass.
- The first 8-client split failed before a replay decision; the coordinator authenticated the peers but a participant timed out waiting for the collective table. The next build enables TCP_NODELAY for private recovery sockets and provides a bounded 60-second client receive wait during the sequential consensus stage (15-second host receive and send timeout preserved). The actual restore timeout remains separate.
- The timing-adjusted build (SHA256 7A4EFE53478AE2E4A222091CFF9CEEF3C789708FA39EA6E43B0DE39DAD4E68A0) passed a full 8-client 4-4 split, C=120/T=317: 197 replayed frames, 2 real commands, all 7 remote ready acknowledgements, no donor snapshot and no kick, 31.766 seconds end-to-end, 301 matching post-resume frames. Journal SHA256 629E5D2095E28DDD387D2A74EC06C430CE6E046F6F2DE9E77FC51D8F4EB4C828.

Reproduction (requires experimental build, staged runtime and game data):

    & scripts/run-private-lan-stress.ps1 -Case rollback-tie-4,rollback-tie-6,rollback-tie-8,rollback-history-disagreement-4,rollback-active-4,rollback-graphical-4
    & scripts/compare-multi-lan-resync.ps1 -Players 8 -LateToken -Seed 12345 -CaptureFrame 120 -Frame 240 -Journal -LiveRollback -TieFault -FollowFrames 300 -TimeoutSeconds 480

This is still test-gated. In a normal private LAN game action 3 cannot be selected because no regression checkpoint/journal is advertised. Do not release or recommend this binary as an automatic production rollback product. Next: session-scoped bounded checkpoint rotation (preserve the older eligible checkpoint until newer one is unanimously attested), journal lifetime/error handling that does not terminate an otherwise healthy match, UI feedback, repeated recovery and late-game tests, and independent networked PCs.
- The timing-adjusted binary also passed four actual graphical clients, C=120/T=309, 189 replayed frames and 301 matching post-resume frames. The previous graphical attempt failed in the handshake before replay (while an isolated build was compiling). The successful retest ran without a concurrent build; this is not a multi-machine test or a manual UI review.

## Experimental periodic scheduler (protocol 7)

This is a separate experimental branch. The verified protocol-6 branch remains frozen at d6d019f460266eb78e89f1319bcdeafdfa5fcb7c. Protocol 7 expands the authenticated table to two independent candidates per peer. It selects the newest candidate that is exact and unanimous in the current roster. If the second candidate was captured after a divergence began, it must reject that candidate and use the older agreeing one. If neither agrees, it must use the existing manual tie path. There is no claim that an agreeing candidate is immune to an underlying deterministic save/replay bug.

For an ordinary opted-in LAN game with at least three connected humans, the prototype starts at frame 300 and rotates two fixed local checkpoint/journal slots every 1,800 simulation frames (roughly one minute at 30 logic FPS). Only outside-update exact-frame captures are used, and CRC/RNG/ID are checked after saving. A candidate failing save or journal creation is invalidated. Journal gaps, oversized messages and unsupported argument types invalidate only that candidate instead of quitting an otherwise healthy game. Both journals are closed and invalidated on session-code changes, confirmed roster changes, frame rewind/new network, or a completed recovery. Existing solo and non-opted-in network gameplay should not acquire checkpoints. These behaviors are intended by the code, not yet all integration-tested.

The scheduler does not pre-attest a candidate in the middle of a normal match, but attests each retained candidate separately during the mismatch handshake. It retains the last two captures, not indefinitely the last agreed capture. The older one can still be overwritten by subsequent captures; manual choice is required if neither remains unanimous. Local save integrity before destructive replay, journal/disk failures, capture hitch duration in real late matches, session lifetime, repeat recovery, actual GUI play and separate-PC tests remain explicit release blockers.

Unit suite: 8,398 history validation/selection cases across all eligible sparse rosters, 65,511 majority selections, 655,110 manual groups and 1,573,698 decision validations passed. The new source was built in an isolated worktree; the actual periodic gameplay tests are queued, not passed yet.

Reproduction: protocol-7 test binary and staged runtime. The PeriodicRollback fixture accelerates the schedule to captures at frames 120 and 240, with the fault at 220 (older candidate must win) or 260 (newest candidate must win). It verifies both checkpoint signatures, the actual picked frame, unanimous replay release, same journal hash, no donor snapshot/kick, and 301 matching resumed frames.

    & scripts/compare-multi-lan-resync.ps1 -Players 4 -LateToken -Seed 12345 -CaptureFrame 120 -Frame 220 -Journal -LiveRollback -TieFault -PeriodicRollback -FollowFrames 300 -TimeoutSeconds 480
    & scripts/compare-multi-lan-resync.ps1 -Players 4 -LateToken -Seed 12345 -CaptureFrame 120 -Frame 260 -Journal -LiveRollback -TieFault -PeriodicRollback -FollowFrames 300 -TimeoutSeconds 480

## Local checkpoint integrity hardening (unverified follow-on)

The next isolated worktree records a per-peer SHA-256 of the actual local save file at capture (not a shared digest, since save bytes can include local state). It streams bounded files rather than allocating a second snapshot-sized buffer. Before advertising a candidate, it rechecks the local save fingerprint and finalizes the journal; an unavailable/damaged local file is omitted from the vote. The fingerprint is checked again before destructive load. This is protection against ordinary local corruption, not a guarantee against malicious concurrent changes or an unserialized engine field. A local rejection is written to the recovery log.

The regression suite adds a deliberately damaged newest local checkpoint on slot 2, and independently requires all four peers to select the intact older checkpoint. It also uses the real production schedule (frames 300 and 2100) in a separate active 4+4 AI fixture. Both are queued but not yet verified. A graphical replay status message is also added; it needs an actual GUI test. The verified protocol-6 and periodic prototype branches are unchanged.

    & scripts/run-private-lan-stress.ps1 -Case rollback-corrupted-checkpoint-4,rollback-periodic-real-4

## Non-destructive journal preflight

The local eligibility stage now runs the actual journal decoder with command append disabled before advertising a checkpoint. It checks the header, exact frame order, total/individual record bounds, message range, player index, argument types and lengths, and end-of-file. It neither allocates a GameMessage nor resets the live command list. The same dry-run check repeats on the open journal before the committed load. A malformed local candidate is omitted, so a tie can use the other candidate or retain the explicit manual recovery path.

The actual decoder was compiled with trapped game-command side effects: 190 unit cases passed, including valid typed commands and empty frames, every byte-truncation offset, invalid header/type/player/argument lengths, invalid boolean, trailing bytes and cumulative budget overflow. Engine mutations=0. Tests of actual corruption, older fallback and both histories invalid with manual donor 2 are queued, not yet passed.

    python scripts/test-private-lan-journal-preflight.py
    & scripts/run-private-lan-stress.ps1 -Case rollback-corrupt-journal-4,rollback-both-invalid-manual-4

### Root cause of the frozen frame-27041 restore failure

Offline script scripts/audit-private-checkpoint-roster.py verified snapshot SHA-256
A00CF3202163AC5DD9BC847235A79A5AEA1BF10A4AA019075107FC3197B68CE3:
GameLogic v12, frame 27041, 143 template entries, exactly 794 unique object IDs
(1..14551, no IDs >= saved next ID 14552). All names/IDs match the donor's
authoritative pre-recovery dump.

Quiet restore audit, binary SHA-256 A38204C66EC8A03B2C81ED45C2A7E6022473917167F1149FB20D2F91A672A82F,
logs build/multi-resync-tests/20261130-132027-3-dc26372c, reproduced all
six unexpected object creations independently on the three peers. Five
SupW_AmericaTankAvenger objects and one Lazr_AmericaTankAvenger invoke
OverlordContain::onObjectCreated -> createPayload() while reconstructing the
world. Each creates AmericaTankAvengerLaserTurret before saved state is applied.
The saved roster already contains the real payloads. The resulting 800 objects
include the six new IDs 14992, 15034, 15076, 15106, 15138, 15184. This accounts
for the exact saved=14552 in_use_next=15185 rejection.

Correction: suppress OverlordContain payload creation only during an actual
private snapshot load; ordinary creation and historical replay must still
create payloads. TransportContain/OpenContain xfer the existing payload flag
and containment IDs. Also reject a version-12 restore when the actual object
count differs from the serialized count. The existing ID high-water check
remains intact. The source-extracted eight-condition guard test passed.
Full engine frozen-save CRC/RNG verification and fresh live regressions are
queued; do not mark the deep recovery defect resolved until these succeed.

### Frozen late-game snapshot restoration verified (2026-11-30)

Built isolated executable SHA-256 DEB58D75BD404F552C3B90D71C197D64EB701EC179D8DFA2DFB41BE32A1164A8.
All three independent clients restored the exact original failing checkpoint
(frame 27041, snapshot SHA-256 A00CF3202163AC5DD9BC847235A79A5AEA1BF10A4AA019075107FC3197B68CE3).
Every client reported saved_count=794 actual_count=794, saved next ID 14552
and in-use next ID 14552, original CRC C6E08272 and RNG ACEBBC9B.
Run: build/multi-resync-tests/20261130-132631-3-868f935a.
This verifies exact snapshot restoration, not a full late-game live resume.
Fresh live regression and a rerun of the exact original 27000-frame
3-human/5-brutal-AI majority scenario (follow 1800 frames) are queued.

### Post-Avenger-fix live regressions

All 3/3 isolated live regressions passed with exact binary
DEB58D75BD404F552C3B90D71C197D64EB701EC179D8DFA2DFB41BE32A1164A8:
four-player and eight-player older checkpoint fallback and normal three-player
majority recovery. All verified 301 matching frames. Offline roster auditor
unit matrix also passed 20/20 cases (including bad IDs, template IDs, object
block lengths, versions, frame, and authoritative dump comparisons).
Full marathon rerun started 13:29:40 local time (build/avenger-fix-v8-marathon-matrix.log).

### Full late-game live marathon rerun PASSED (2026-11-30)

Exact build SHA-256 DEB58D75BD404F552C3B90D71C197D64EB701EC179D8DFA2DFB41BE32A1164A8.
3 human test clients + 5 Brutal AI; seed 0, Twilight Flame, injected player-state
fault at frame 27000 with 786 live objects. Strict majority selected donor slot 0
(two of three); slot 2 was the outlier. All peers restored and cleared the
authenticated barrier at frame 27056; coordinator measured recovery 15719 ms.
All three peers verified 1801 consecutive matching frames (27056..28856).
Identical snapshot SHA-256 A70CD08055D014305ADDD855EA11626EC7FDF6DA283B5496E18F5BBA1F3BD3D5.
Run build/multi-resync-tests/20261130-132940-3-eb4c545f, 
build/avenger-fix-v8-marathon-matrix.log. Started 13:29:40, ended 13:57:55 local.
The original late-game restore blocker is resolved in this live workload.
Integrated graphical fixture and actual separate-machine acceptance remain pending.


### Integrated graphical LAN live recovery (2026-11-30)

Exact candidate executable SHA-256: 92C1DB33A99138255A884EB78763C96B19C043F582F9B7E010928AA0BBA7BF49.
Source executable changes at b1cf0c68a. All four independent graphical clients
joined a real LAN match via the normal lobby, with all map metadata and map
availability verified, preflight passed, and actual GUI Start/Accept actions.
Production checkpoints at frames 300 and 2100 passed on all four. A player
move was issued at frame 2130 and native F8 faults at frame 2200 on slots 0/1
created a 2-2 CRC split. The authenticated rollback selected checkpoint 2100,
replayed 112 frames and two commands, and all four restored frame 2212 with
CRC CA656672, RNG 7F5BAEF9, next object ID 220. Coordinator acknowledged three
remote peers after its own local ready. All four observed 301 contiguous matching
frames through 2512, digest 83C3E3A75D3A27578B387450B79C414F178CE90F5F7D630785441EE9870A7F75.
All clients displayed the shared no-fault checkpoint and replay explanation.
Coordinator recovery elapsed 45688 ms on the four-client single-PC fixture.
Run: build/gui-live-tests/20261130-140830-92f05369.
Initial checker expected four remote acknowledgements instead of three;
corrected checker revalidated the complete existing run and passed. The first
fixture attempt omitted map metadata; corrected fixture required real map
availability and successfully entered the game. No game data was changed.
Physical-machine LAN and Tailscale tests remain necessary.
