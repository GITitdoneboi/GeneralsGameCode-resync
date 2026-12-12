# Salvage diagnostics prototype

This is a **partial prototype**, not the requested complete live diagnostics
subsystem. It reads existing local files and experimental opt-in live data;
game requests are read-only unit lookups and bounded area snapshots. It requires Python 3.9 or newer.

Streaming is off by default. In the updated graphical launcher, check
**Enable diagnostics (experimental)** before pressing Play. The setting applies
only to that launch and cannot be changed while the game is running.
Peers use `unbound-pid-<pid>` session identifiers; these do not identify a
shared match.

For a test package without the graphical launcher, open PowerShell in its
extracted directory and start the game with the explicit switch:

```powershell
.\Play-Operation-Salvage.ps1 -Diagnostics
```

In another PowerShell window in the package directory, run
`python .\salvage_monitor.py`. Close the monitor with Ctrl+C. Each peer must
be started with diagnostics enabled; the monitor only sees processes on its
own machine. Starting the game normally leaves streaming disabled.

Run `python salvage_monitor.py` for one-second console summaries and new
events, or `python salvage_monitor.py --mcp` for a local MCP server over
standard input/output. The MCP tools are `list_peers`, `summary`, `unit`,
`area_snapshot`, and
`history`. Tool calls take the explicit session and peer identifiers returned
by `list_peers`. `unit` accepts an object ID. `history` accepts an optional
event ID in `after` and returns at most 200 events.

`area_snapshot` accepts integer world coordinates `x`, `y`, and `radius`
(1–2000) as well as `session` and `peer`. It samples objects on one simulation
frame and returns positions, headings, collision geometry, object types,
ownership, AI state, current goal and velocity, goal-path index, and patrol
assignment when available. Bounding circles are only approximations and do not
prove actual collisions or identify the cause of an obstruction. The
nearest 64 matching objects from the first 8192 scanned are included; metadata
reports the number matched and whether the scan was truncated. A truncated
scan may omit nearer objects later in the world list.

Each result includes its capture timestamp and frame, `transport_complete`,
`scope_complete`, missing packet indices, and cumulative game-side drop
counters before and after the request. UDP loss, a paused game, disabled
diagnostics or an older game can produce a partial result or timeout; global
drop counters cannot identify which request lost packets. The monitor records
complete and partial results in its bounded history. A busy peer accepts at most
one monitor snapshot request at a time; the game request queue is bounded and
its simulation thread never waits for the monitor.

The monitor detects active Windows processes with existing private-network
diagnostic files under `%LOCALAPPDATA%\OperationSalvageLAN\*\UserData`.
Processes with a matching game executable name but no attributable diagnostics
are listed as `candidate-pid-<pid>` with unverified identity; the name alone
cannot distinguish Operation Salvage from another installation of the game.
Additional directories can be supplied with `--profile`. An enabled game also
announces itself with live packets; `peer` is its local process ID. It stores bounded
event history in `%LOCALAPPDATA%\OperationSalvageMonitor\history.sqlite3`;
use `--history` and `--history-limit` to change this. New events are polled
at 250 ms, and the in-memory display queue is limited to 256 events.
`--categories` selects comma-separated categories from `network`, `units`,
`crc`, `checkpoint`, `recovery`, `construction`, `movement`, and `patrol`;
`--verbosity normal` suppresses console event lines. Live output and requests
use UDP on loopback only; the monitor exclusively binds port 46193, so only
one monitor can receive live packets at a time. Packets and requests are not
authenticated. On Windows the monitor checks the sending UDP socket's owning
process ID, and the game accepts requests only from the monitor port. These
checks do not verify the process executable or match label, and another local
process can occupy the port before the monitor starts, receive data, or flood
packets. Use only on a trusted machine. A peer becomes stale after five seconds;
unit lookups time out after two seconds, including while the game is paused.

Limitations:

- An **experimental, unfinished, disabled-by-default** traffic recorder is
  intended for isolated testing. It may add overhead; its performance and
  deterministic behavior in production multiplayer are not verified, and it
  is not a complete incident recorder. The graphical launcher's diagnostics
  checkbox enables both diagnostic streaming and the recorder for the next
  launch. To explicitly opt in for a single launch, run the package's game script
  from PowerShell:

  ```powershell
  .\Play-Operation-Salvage.ps1 -TrafficRecorderExperimental
  ```

  This also enables diagnostic streaming for that launch. Normal launches
  leave both disabled; `-Diagnostics` also enables both. Direct development
  launches require both `GENERALS_SALVAGE_DIAGNOSTICS=1` and
  `GENERALS_SALVAGE_TRAFFIC_RECORDER_PROTOTYPE=1`. It samples every six logic
  frames (five samples per second at 30 logic frames/second) and writes up to
  four incident files asynchronously to the game UserData directory. Files
  can be inspected with `python traffic_record.py <file> [--frame <frame>]`.
  For a file interrupted mid-record, add `--recover-partial-tail` to inspect
  only intact samples; the result reports the discarded tail and whether the
  incident boundary was actually recorded. The original file is not modified.
  The decoder reports missing frames, scan/object limits and queue drops. The
  prototype does not capture checkpoints. Same-frame patrol steering decisions
  may include a leader, a predicted corridor blocker, requested/limited speeds,
  and a reason: 0 clear, 1 aggregate terrain rejection (older files), 2
  predicted object obstruction, 3 route geometry, 4 following speed, 5 another
  speed limit, 6 underwater, 7 invalid locomotor position, or 8 ground-path
  passability rejection.
  The reason can be the last rejected candidate rather than the cause of the
  final speed, and a leader does not necessarily mean it limited that speed.
  A predicted blocker is not proof of collision; unavailable decisions are
  explicitly marked.   Version 2 additionally includes path cells, waiting/stuck state, blocked
  frames, current path point, desired and maximum locomotor speed, and layer.
  Version 3 captures up to four IDs that an instrumented AI collision branch
  classified as blockers in that sample frame; other branches are not covered. It has explicit
  per-unit and cache truncation, plus stored blocked/bump speed limits.
  `last_collidee` can be old and is not evidence of a current collision.
  Version 4 captures an entrance only when gameplay requested it in that same
  frame. Sources 1, 2 and 3 mean a docking bone, the docker's position, and
  the building's position respectively; only source 1 is a fixed entrance.
  Multiple same-frame requests for a building overwrite earlier ones and are
  counted. Unrequested entrances and cache overflow are explicitly reported.
  Version 5 gives ground units priority over scenery within the fixed 1,024
  object slots and reports unit and scenery drops separately. It also marks
  unit coverage incomplete if the 8,192-object scan limit is reached; counts
  in that case are lower bounds. Completeness applies only to captured samples,
  not missing samples or units excluded by the engine's object filters.
  The live summary exposes the latest locally sampled frame and coverage/loss
  counters; `traffic_tracking_drops` counts failed per-unit tracking attempts
  cumulatively until the simulation frame resets, as do the blocker, decision
  and entrance cache drop counters. A sample
  can still be dropped before reaching the incident file.
  Version 6 adds the active temporary AI state and current goal object ID.
  These are state-machine observations, not a reconstruction of the original
  player or AI command. A null temporary state means no temporary state is
  active, or no AI state machine is available.
  It also captures the latest observed non-quick `computePath` attempt (up to 60
  seconds old), its original destination and reason bits: 1 invalid
  destination, 2 closest-path fallback attempted, 4 fallback found a path,
  8 fallback failed. The event frame, missing events and bounded-cache drops
  are reported. Quick paths and attack-path computations are not covered.
  It also includes ground units on non-ground layers. Version 7 records the
  classified type, flags, surface mask and stored obstacle, occupying-unit and
  goal-unit IDs at the unit's stored current-cell coordinates and at its
  stored goal coordinates, when available. It also records the surface mask
  for the unit's locomotor set. The goal cell is a ground projection, not evidence
  of the goal's actual layer; current cells on non-ground layers are
  unavailable. These are stored grid classifications, not a pathfinding probe
  or a complete passability decision: footprints, transitions, other cells
  and transient collision rules can matter. IDs are the grid's stored IDs,
  not proof of present contact; zero means no stored ID. Cell types 0 through
  6 mean clear, water, cliff, rubble, obstacle, impassable bridge and
  impassable. Cell flag values 0, 1, 2, 3 and 5 mean no unit, goal,
  moving unit, stationary unit, and goal with another moving unit. Surface
  masks use bits 1 ground, 2 water, 4 cliff, 8 air and 16 rubble.
  Version 8 extends stall tracking from assigned patrols following a path to
  ordered patrols that are idle or waiting for a path; disabled, contained and
  attacking units are excluded. The recorded eligibility and ordered flags distinguish
  these cases. An idle patrol can still represent an intentional pause, not
  necessarily an obstruction. The detector starts a local observation when
  the unit becomes eligible, resets it after movement of more than four world
  units or a sampling gap over 12 frames, and triggers after 180 frames without
  such progress. `last_progress` is the road agent's separate stored value,
  not the detector's observation time. Incidents have a global 60-second
  cooldown and a four-file process limit.
  Version 9 adds the most recent base `AIUpdateInterface::aiDoCommand` dispatch
  for each unit, its frame, command type and source. It passed that base
  dispatcher's eligibility filters but may have had no effect and is not
  necessarily the current order. Subclass-specific and other paths that
  bypass the base dispatcher are not captured. The entry expires after 60
  simulation seconds; unavailable entries are explicit. Each replacement of
  an unexpired entry for the same unit increments the overwrite count, which
  includes events already sampled, so it is not an exact count of missing
  events. Cache drops and overwrites are reported in the file and live summary.
  Interpret type IDs using `AICommandType` in the matching build's
  `GameLogic\AI.h`; conditional build options change some values. Source IDs
  are defined by `CommandSourceType` in `Common\GameCommon.h`.
  Version 10 records only the latest blocker event in an interval and reports
  overwritten earlier event frames. Version 11 instead records up to four
  distinct instrumented AI blocker
  IDs observed in the preceding six-frame sampling interval, with the latest
  observation frame for each ID. These are historical observations, not
  necessarily current blockers. Further blocker observations in a full
  per-unit interval are dropped and counted cumulatively in the file and live
  summary; repeated observations of a dropped ID each count. Cache and
  per-interval truncation are separately reported. Missed samples can still
  lose events.
  Version 12 adds the most recent instrumented patrol steering decision in the
  sampling interval, with its event frame, leader, predicted blocker, reason,
  and requested/limited speeds. This is historical and does not prove that the
  decision still applies at the sample frame. Multiple decisions for a unit
  within one interval replace earlier ones; those replacements are counted in
  the file and live summary. Decision-cache drops and missed samples are
  reported separately.
  Version 13 omits unused object slots from each on-disk sample. The fixed
  in-memory limits, same-frame contents, loss reporting and asynchronous
  writing remain unchanged; older incident formats are still readable.
  The queue and history also copy only the populated slots, while retaining
  the same fixed maximum capacity; an invalid count fails the recorder visibly.
  Version 14 counts path observations replaced for the same unit between
  sampling attempts. The cumulative count is included in recordings and the
  live summary; queue drops and unit truncation are reported separately.
  For non-quick `computePath` events, version 14 also records reason bits
  16 for a patch attempt, 32 for a null direct or patch result, 64 for no
  new path after fallback, and 128 when an old path existed at that point.
  Bit 128 does not imply the old path survived the subsequent update. These
  are observed outcomes, not explanations of individual grid rejections.
  The decoder provides reason names alongside the original bitmask and
  reports unrecognized bits separately.
  General collision/pathfinding rejections,
  detailed terrain passability, most building entrances, the current command identity, and many
  locomotor restrictions are absent.
  Object/scan caps may exclude units. The live summary exposes initialization
  failure, last file error (Windows error code; older prototypes used CRT
  errno), and queue drops. The worker writes directly to the operating system
  file cache, but abrupt
  process termination or disk failure can still leave incomplete evidence.
  The latest live incident summary reports state 0 waiting, 1 recording,
  2 complete, 3 file error, 4 frame reset, or 5 process capture limit,
  alongside its frame and object ID. These live values are individually
  sampled, not an atomic incident snapshot. `traffic_enqueue_peak_us` measures
  the slowest submit call, including initialization, not total recorder
  overhead or the separate sampling time. `summary_frame` and
  `summary_sampled_at` identify the network summary itself; the peer's
  top-level frame and timestamp refer to its latest packet of any category.
  It must not be used to claim a complete incident capture.
- The native cache regression can be built from an x64 Visual Studio developer
  prompt at the repository root (the executable is test-only):

  ```powershell
  cl /nologo /EHsc /std:c++20 /I scripts\operation-salvage\monitor\traffic-cache-test-include /I GeneralsMD\Code\GameEngine\Include scripts\operation-salvage\monitor\test_traffic_cache.cpp GeneralsMD\Code\GameEngine\Source\Common\SalvageTrafficRecorder.cpp /Fe:traffic-cache-test.exe
  .\traffic-cache-test.exe
  ```
  Build `test_traffic_ring.cpp` the same way, substituting it for
  `test_traffic_cache.cpp`. Run it in separate processes with arguments
  `<empty-output-directory> order`, `reset`, `exit`, `error`, and `invalid`, using a
  different empty directory each time. The exit case intentionally leaves an
  incomplete incident file; the error case checks a missing directory and
  invalid checks rejection of an out-of-range object count.
- Existing log-based network samples are normally five seconds apart. Live
  samples are produced approximately once per second while the game updates.
- Without live streaming, unit information covers only tracked patrols in the
  existing snapshot. A changing snapshot is reported unavailable instead of
  being treated as an empty list.
- Current files do not reliably associate shared non-network logs with
  multiple running processes. In that case the monitor withholds those logs
  and patrol records rather than guessing a peer.
- Live session labels are operator-supplied, not verified match identities;
  log-only session identifiers are local filenames. Live checkpoint binding
  and recovery coverage is incomplete.
- When a private-LAN per-peer network log is available, telemetry startup
  failures are recorded in its next five-second sample and shown as network
  events. No such fallback is guaranteed outside private LAN or if logging
  fails. This is not immediate failure notification.
- The new channel has bounded queues and nonwaiting game-thread enqueue, but
  its effects on determinism and recovery have not been verified in a real
  multiplayer session. Existing game-side logging may still use synchronous
  file I/O. Do not include this prototype in a publication as complete.

Run the focused tests from the repository root with:

```
python -m unittest discover -s scripts\operation-salvage\monitor -p "test_*.py" -v
```
