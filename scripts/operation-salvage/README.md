# Operation: Salvage (experimental)

Three human commanders start with one hero each, zero cash and no base.
Capture abandoned equipment and builders, fund a shared army through the
existing GLA-style cash bounty, build a base, expand and defeat the enemy HQ.
Enemy scouting parties should obey line of sight and report discoveries after
a delay; interception prevents transmission. Escalation is intelligence-driven.

## Current engine milestone
Only operation_salvage.map / operation_salvage_test.map enable actual mode
rules (plus an explicitly isolated QA test switch). Allied human-owned
mobile non-hero units are reserved when selected; the existing synchronized
selection squad is the reservation. Hotkey selection respects reservations.
The group command filter checks the reservation. Unit display colour is derived
from the reservation and does not change actual ownership or relationships.
Ordinary maps retain their existing ownership rule. Buildings retain normal
ownership in this milestone. Starting heroes are not yet spawned by the mode.

## Standalone rule prototype
SalvageRules.h and test_salvage.cpp are a reference model and test harness,
not linked into the Windows game. The bounty amount is supplied by the engine
adapter; it is not a separate bounty formula. Tests cover a zero shared treasury,
reservation transitions, exclusive heroes, no friendly-fire bounty, and scout
report cancellation. Three in-process replicas replay 10,000 ordered events.
Run with a C++17 compiler, e.g.:
    c++ -std=c++17 -O2 -Wall -Wextra -Werror test_salvage.cpp -o test_salvage
    ./test_salvage

## Remaining work
Create an original scenario and opening conditions; integrate the shared
treasury and real Cash Bounty hook, captures and LOS-based scout party AI;
verify all direct command and hotkey paths, visible colour changes, disconnect,
save/load, replay and re-sync. No claim that the full mode is playable yet.

## Windows engine verification
Three actual local Vulkan LAN clients plus one enemy AI ran the isolated
fixture on 2026-12-03. On every peer:
- Guest 1 claimed host-owned unit 213 at phase frame 110.
- Guest 2 could not steal its reservation at frame 175.
- Guest 1 moved it 44.66 game units by frame 175.
- The actual owner was blocked while guest 1 had the unit (frame 240).
- Release returned it to the shared pool (frame 305).
- Guest 2 acquired it (frame 370).
- 301 matching continuation frames; checkpoint export passed.
Evidence: build/resume-lobby-tests/20261203-161453-Export-1f11d1aa
Reproduce with scripts/test-private-lan-resume-preflight.ps1
-Mode Export -Players 3 -AIPlayers 1 -ExportFrame 400 -ExerciseSalvage,
providing isolated -Binary and -Runtime paths.
Model recolour code is compiled, but visual confirmation remains outstanding.

## Normal LAN regression
With Salvage disabled: ordinary three-player LAN movement, checkpoint export
and 301 matching continuation frames passed (73 distinct movement states).
Evidence: build/resume-lobby-tests/20261203-161611-Export-f73ca6d3
