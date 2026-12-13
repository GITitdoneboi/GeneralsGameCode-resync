# Operation: Salvage (experimental)

Three human commanders start with one hero each, zero cash and no base.
Capture abandoned equipment and builders, fund a shared army through the
existing GLA-style cash bounty, build a base, expand and defeat the enemy HQ.
Enemy scouting parties should obey line of sight and report discoveries after
a delay; interception prevents transmission. Escalation is intelligence-driven.

With exactly one human commander, heroes have twice their normal maximum health.
During the first ten minutes, each human commander gets two automatic free
helicopter rescues that return their hero to the starting area at half health.
Rescues already underway may finish after ten minutes. A helicopter lost or
unable to complete its flight uses that rescue; the purchased extraction
ability retains its separate cooldown.
The Crew Fire Rate skill increases an occupied allied vehicle's firing rate
by 50%. An allied vehicle uses the highest boarded Salvage hero's veterancy
for rank display, weapon and armor sets, weapon bonuses and health scaling;
its own experience and veterancy resume when the heroes leave. One-way
veterancy upgrades, such as auto-heal and toxin-tractor upgrades, are not
borrowed.
Expert Pilot keeps standard Field Repair healing and adds 25% weapon range,
damage and firing rate to an allied vehicle occupied by a hero with the
ability. Vehicles can also collect identifiable native vehicle-specific
Salvage crate abilities. Humvees gain TOW missiles, Paladins gain composite
armor (their point-defense laser remains a native ability both before and after
the crate), and covered GLA/China/America variants gain matching native
upgrades such as Scorpion rockets, buggy ammo, AP bullets, bomb payload,
radar van scan, Black Napalm, nuclear tanks, Overlord gattling and Helix
gattling. Vehicles without a distinct native upgrade keep existing Salvage
crate progression.
GLA Bomb Trucks use their native payload upgrade: Chemical/GC-Chemical
variants receive the biological bomb, while normal and Demo variants receive
the high-explosive bomb.
Each collected vehicle crate adds 10% weapon damage, 10% firing rate and 10%
movement speed. Bonuses stack per collected crate without a code cap, and each
crate adds one visual-only chevron beside the normal veterancy marker. The
chevron count does not change actual veterancy or hero rank. Native armor and
drone upgrades remain random among unowned applicable upgrades.
Eligible Operation Salvage heroes preserve their active stealth when exiting
friendly vehicles or buildings. Lotus and Kell require their existing innate
stealth eligibility; firing, ability-using, disabled or otherwise ineligible
heroes are not forced stealth, while stale exit/detection state is cleared and
can be legitimately re-detected by nearby enemy detectors. Burton and other non-stealth heroes
are unchanged.
Vehicle Salvage crates choose randomly between the native applicable upgrades
that the vehicle does not already have. The choice uses the synchronized
simulation RNG. If the vehicle has no remaining eligible native upgrade,
existing non-vehicle Salvage crate behavior continues normally.
Collectible crates in Operation Salvage persist indefinitely. The Salvage
crate's stock 30–35 second deletion timer is disabled while Salvage is active;
the crate remains until collected or normal match cleanup destroys it.
The right-hand cooldown bar stacks from the bottom; hero cooldown
indicators select the relevant hero, while purchased abilities remain usable
from their shortcuts.

## Current engine milestone
Only operation_salvage.map / operation_salvage_test.map enable actual mode
rules (plus an explicitly isolated QA test switch). Allied human-owned
mobile non-hero units are reserved when selected; the existing synchronized
selection squad is the reservation. Hotkey selection respects reservations.
The group command filter checks the reservation. Unit display colour is derived
from the reservation and does not change actual ownership or relationships.
Ordinary maps retain their existing ownership rule. Buildings retain normal ownership in this milestone.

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
Create an original scenario, lobby roster enforcement and LOS-based scout party AI;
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

## Phase 2: opening, capture and economy

- Fresh scenario starts slot 0 with Burton, slot 1 with Lotus, slot 2 with
  Jarmen, with no standard starting buildings or dozers.
- Three eligible human commanders use one serialized treasury, initially
  zero; hostile infantry grant no cash bounty, while other hostile non-structure units pay 75% of their purchase cost to the shared treasury through the native bounty path. Structures retain the stock 20% bounty. Native GLA-style salvage crates retain their existing drop and pickup rules, including cash rewards.
  Paid production/construction cancellation can still refund.
- Ordinary income is suppressed, including collection, sales and script
  cash. Shared wallet balance and bounty rates enter the simulation CRC.
- A neutral named vehicle or dozer with prefix salvage_capture_ can be
  reclaimed within 40 game units by a living hero with direct vision.
  Nearby hostile infantry/vehicles contest it. Object-ID ordering resolves
  equal distances. Captured ownership persists and mobile units are shared.
- Scenario defeat is cooperative: hero-only starts are valid, and an
  individual hero loss does not defeat the entire surviving team.
- Scenario foes use the basic AI path for authored patrol logic, rather than
  the default skirmish-team scripts. The intelligence director and original
  scenario map are not implemented in this milestone.
- Reproduce opening/economy QA with -ExerciseSalvageOpening in place of
  -ExerciseSalvage; both modes check wallet rules and export continuation.

### Phase 2 proof (2026-12-03)

Opening fixture: build/resume-lobby-tests/20261203-165010-Export-437385c1
Three Vulkan LAN peers passed the same 9 assertions:
one correct hero per commander and no additional owned objects at frame 25;
zero starting wallet; passive and friendly credits rejected; actual hostile
ranger death credits $45 for a $225 unit; guest 1 spends $22, leaving $23;
guest 2 refunds $22, returning to $45; hero captures marked abandoned dozer;
guest claims that dozer. Checkpoint export at frame 400 and 301 matching
continuation frames passed. The fixture induces a deterministic enemy death
for coverage; it is not a natural combat soak.

### Before a playable scenario release

The original level, roster restrictions, patrol routes, report/counterattack
logic and mission objectives still need implementing. Confirm multiplayer
fog of war, contest/tie capture behavior, construction and actual queue
refunds, native CashBountyPower interactions, cash-transfer crate paths,
recoloring on screen, complete hero loss, individual commander disconnect,
checkpoint restore/rejoin, replay and re-sync. The current isolated test uses
an existing QA map as a harness only; it is not the Salvage level.

Shared-control/economy regression:
build/resume-lobby-tests/20261203-165128-Export-2f91a6e9
All 3 peers passed 6 economy assertions plus 6 control assertions, including
43.44 units of allied movement; checkpoint export and 301 matching frames.

Normal LAN regression on the Phase 2 binary:
build/resume-lobby-tests/20261203-165223-Export-b7826789
Three peers, 59 distinct movement states, checkpoint export, 301 matching
continuation frames, no Salvage mode enabled.

## Phase 3A: original scenario draft

generate_map.py creates an entirely original desert-valley height map, with
four start positions, three hero insertion points, six equipment caches,
three enemy scout groups, guarded depots and a fortified northern approach.
No retail map was copied. Names of installed terrain and unit templates are
referenced. Run the generator with an output folder named operation_salvage.
For solo playtesting, pass --solo and use an operation_salvage_test folder.
The solo variant places all three heroes under one local commander, at the
same insertion points, and uses the regular kill bounty and capture rules.

The multiplayer map passes a real custom-map LAN fixture with three peers:
build/resume-lobby-tests/20261203-170436-Export-5d21042e
All 9 opening and economy assertions, checkpoint export and 301 matching
continuation frames. The map is not a finished campaign. Placement/geometry,
base building, guard behaviour, AI patrol and intelligence reporting need
playtesting. No scout movement/report logic is included yet in Phase 3A.

Use scripts/operation-salvage/launch-solo-preview.ps1 with isolated -Binary,
-Runtime and -Profile build paths. It generates a separate map/profile and
starts a separate process, without modifying the installed game or sending
synthetic inputs. The live user playtest loaded at frame zero with the camera
centred on Burton at (280,260).

## Phase 5: building-style salvage capture

- Only an explicit target-object capture order starts a capture; walking past
  equipment does nothing. The three heroes retain personal ownership and
  remain outside the reclaimed vehicle. Normal transport boarding is a
  separate action after capture.
- The vehicle is neutral for 20 logic seconds (600 frames), matching the
  standard infantry building capture preparation time in the installed
  Zero Hour INIs. No text or numerical overlay is shown. The stock
  building-capture cursor, commander-colour flash and ticking audio are used.
- A new order, leaving the capture radius or a contest resets the deadline.
  A new capture attempt draws eligible existing enemy units within 450
  world units towards the equipment; no reinforcement is spawned.
- The AI target order and capture deadline are stored by existing snapshot
  state; the deadline is included explicitly in the scenario CRC.
- Patrols follow the original level waypoints and mobilise nearby guards
  on sightings. Downed personal heroes have an experimental ten-second
  revival deadline; visual, combat and reconnect testing remains necessary.

Reproduce the opening regression with -ExerciseSalvageMap -Players 3
-AIPlayers 1 -Mode Export -ExportFrame 1100. The seven opening checks
include exclusive heroes, rejected foreign selections, no proximity-only
capture, full countdown, actual capture, and shared command access.

Phase 5 regression: build/resume-lobby-tests/20261203-173953-Export-e890445d.
All three clients observed 600 frames (start 151, deadline 751), passed
all seven opening and six economy checks, and matched 301 continuation
frames following checkpoint export at frame 1100. Alert behavior was
observed by the user; interrupted capture and revive need dedicated tests.

## Phase 6: enemy engagement

Capture work renews the hero's existing serialized detection timer for
two seconds, making the hero targetable while working and briefly afterward.
All mobile enemy fighters periodically acquire the closest valid hostile
in their own vision, using ordinary weapon eligibility and fog/stealth
checks. Investigation without sight still uses attack-move. Existing
attack orders are not replaced, and downed heroes are not new targets.
Compiled; live engagement and three-client regression remain to be tested.

## Phase 7: field treatment

Two allied active personal heroes standing within 40 world units of one
another can heal each other for five percent of maximum health per logic
second. Both must be stationary, neither can be attacking a current victim
or have taken damage in the last three seconds. No resource cost or
stacking with a third helper. Uses native healing and damage timestamps;
does not bypass downed-hero revival. The solo preview permits treatment
between its three heroes under the same commander. Compiled; gameplay
regression pending.

## Phase 12: hero abilities and construction

The standard Kell is replaced by the installed Demolition General's variant
in the scenario opening (both multiplayer and solo). This makes timed and
remote building charges available without changing the standard game's units.
The hero retains the existing exclusive selection and revival rules.

Black Lotus may target hostile aircraft with her existing vehicle-disable
special in Salvage. A completed hack causes normal, attributed fatal damage
if the target is airborne; landed aircraft receive the existing temporary
disable. Ordinary game modes keep their original target restrictions.

In USA 5, a completed ground-vehicle hack instead ejects its enemy driver
as hostile infantry and leaves the intact vehicle neutral and unmanned.
The driver retaliates against Lotus for five seconds, then walks back to
reclaim the vehicle if still vacant. Killing the driver prevents
reclaim; players capture the vehicle by boarding with real infantry. If no
legal exit is available, the ordinary temporary disable is retained.

Enemy dozers use native task state to determine availability. The original
test map has a broader flat base area and searches more candidate build
positions. Extended construction and direct hero-ability tests are pending.

## Phase 13: installed-terrain solo map previews

The isolated solo launcher accepts a Map parameter:

- Test: original custom Salvage test level (default)
- USA05: installed USA Mission 5 terrain
- GLA03: installed GLA Mission 3 terrain
- GLA05: installed GLA Mission 5 terrain

Example: launch-solo-preview.ps1 -Binary <isolated exe> -Runtime <isolated
runtime> -Profile <isolated profile> -Map USA05

The three installed maps are opened by archive path, not copied, distributed
or edited. Only an explicitly tagged isolated single-player process may
substitute the Salvage teams and own scenario layout. Original campaign
scripts, armies, mission INI overrides and cinematics are not used; civilian
scenery and existing resources remain as terrain context. Heroes, abandoned
equipment, patrols, guard posts and enemy base sites are independently
placed by a deterministic search for legal terrain and clear footprints.

This is a preview, not a released multiplayer map selector. These runtime
layouts are not yet supported for save/load, checkpoint recovery or LAN use.
Headless startup tests ran each terrain independently into live simulation
with enemy construction started. Graphical play, route accessibility,
complete base build-out and balance still require playtesting.

Layout regression: all four variants (Test, USA05, GLA03, GLA05) reached
frame 300 with exactly three participant heroes, six marked salvage targets,
five scouting units, eight guards, one enemy dozer and one structure under
construction. Profiles: build/operation-salvage-layoutqa-phase13-*.

## Phase 14: enemy production regression

Campaign AI disables unit production until a script enables it. The Salvage
opening now enables native unit production for playable computer commanders
only in the dedicated mode; normal games are unchanged. The original test
map baseline (Phase 13) completed construction but had only its opening ten
rangers and one tank at frame 4500. In Phase 14, the independent headless
regression passed by frame 3600: all four structures, one supply aircraft,
14 rangers, two tanks, three heroes and all six salvage targets. Actual
production queues and native purchase checks passed; the original unit caps
and resource costs remain in effect.

Reproduce with scripts/operation-salvage/test-enemy-base.ps1 -Binary
<isolated exe> -Runtime <isolated runtime> -FrameTarget 3600. It creates a
unique profile and uses a separate headless instance, then cleans up its own
process. QA evidence: build/operation-salvage-preview-phase14/base-qa-6ed11dc9.

## Phase 15: connected terrain and full-screen preview

The installed-terrain preview used to reject water at the immediate placement
point but could put an objective on disconnected land. Every post-insertion
placement now uses the first hero's ground locomotor and native map
connectivity check. This includes equipment, additional heroes, the enemy
HQ, dozer, supply dock, guards and scouting waypoints. The placement search
can expand farther; invalid patrol points fall back to a previously valid
point. No terrain is changed. This checks terrain connectivity, not every
possible moving-unit path; player traversal and vehicle-width/bridge checks
remain an active playtest item.

The solo launcher now uses -fullscreen at the primary display's native
resolution by default; -Windowed retains the prior test mode. GLA03 launched
successfully at 2560x1440 and reached frame 600 with all three heroes,
six salvage targets, five scouts, eight guards and enemy construction
under way. The desktop map menu now points to the Phase 15 binary.

## Phases 16-20: hard USA05 road-patrol playtest

USA05 alone now begins on Hard with the three heroes together in the southwest,
an expanded enemy economy, 12 base reserves, and 36 roaming units distributed
over 12 connected road/path routes. The native terrain checks are used to
sample the installed road graph and validate joins. There are no preplaced
abandoned vehicles or recoverable builders on this test variant; players
must seize enemy equipment. Other map layouts retain their prior settings.

The enemy maintains two working dozers and uses legal native build sites,
construction costs, dependencies and production. Its build-site searches
can expand around blocked locations. Newly trained Rangers, Missile Defenders,
Crusaders and Humvees are eligible for patrol assignment after completing
their native exit/rally orders. Hard-mode production also considers USA
Pathfinders, Avengers, Tomahawks and less-common Paladins, China Dragon tanks and Overlords, and
GLA Quad Cannons and Rocket Buggies. Their normal prerequisites, costs and
production times still apply; at most two Avengers provide anti-air support.
Routes are balanced by distance and active
patrol count; initial reserves, dozers and supply aircraft stay in their
appropriate roles. The long native follow-path command replaces repeated
point-to-point movement; combat may interrupt a route and stalled patrols
can recover. The enemy still requires a real sighting to react to heroes.

The isolated solo launcher supports -ObserveAI (the desktop menu defaults
to enabled): reveal only the user side's fog and log AI state, positions,
queues and construction to salvage-ai-trace.tsv, salvage-road-routes.tsv
and salvage-build-trace.tsv in that run's profile. No reveal is given to
the enemy. This is intentionally test-only. Phase 19's final 30-second
sample window had 1,102 of 1,116 scout observations moving (98.7%), all
36 scouts moving at its final sampled frame, and no abandoned equipment.

Operation Salvage preview controls: W/A/S/D pan the camera up/left/down/right,
including diagonals. Arrow keys and mouse scrolling remain available.
Hold Ctrl+Alt while pressing and releasing W/A/S/D to invoke the former
unmodified hotkeys, including contextual command bar shortcuts. Existing
other modifier bindings are not changed. Text fields get input first;
released holds are checked against the keyboard state. These input
changes are local to the explicitly tagged solo preview process.
Keyboard feel and the legacy chord need a graphical playtest; headless
simulation is not a visual smoothness test.

Phase 20 evidence: build/operation-salvage-preview-phase20/usa05-hard-qa.
Phase 20 passed a 4,080-frame independent hard USA05 simulation: 48
scouts, including 12 native recruits (eight Rangers, two Crusaders and two
Humvees) all moving in AI_FOLLOW_PATH at the sampled frame. The base kept
12 initial guards; two dozers and two Chinooks remained non-patrol units.
This confirms the native reinforcement dispatch rather than just
renaming idle recruits. The new keyboard controls have compiled but still
need an interactive full-screen check.

## Phase 21: smoother camera and presentation

The Phase 20 runtime reported 3-4 ms draw times (~250-300 FPS), while the
primary display reported 59 Hz at 2560x1440. Its Vulkan swapchain chose
IMMEDIATE (present mode 0), which can tear during panning. The isolated
Salvage preview now defaults to FIFO synchronized presentation; set
GENERALS_SALVAGE_VSYNC=0 before launching for an A/B comparison. The normal
renderer selection is unchanged.

All preview scroll modes cap a single render delta at 1/30 second (previously
1/5 second). User-controlled terrain height/pivot adjustment uses the same
cap; simulation timing is unchanged. Keyboard pan has a 35 ms acceleration
time constant and normalized diagonals, with no drift on release. Observation
mode aggregates 60 render updates per row in salvage-camera-trace.tsv:
mean and maximum frame timing, count of clamped scroll frames, and camera
world-space input step magnitudes. These measurements exclude terrain pivot
adjustments. Build succeeded; actual visual feel needs interactive testing.


## USA 5 crew, hero and rebuild update

- Salvage ground vehicles require a live infantry passenger to reclaim an
  unmanned or neutral vehicle. Additional allied passengers can board within
  capacity; an empty captured vehicle is unmanned. Native containment is
  serialized for recovery.
- Lotus uses manual tranquilliser shots on exposed non-hero enemy infantry
  through the existing Capture / Tranquilliser command. Infantry collapse
  with the native EMP disable effect, neutral ownership and no damage for 15 seconds.
  A visible one-second recharge bar appears above Lotus; the dart is manual only. Right-click a collapsed soldier separately to approach and recruit them over two seconds for 25 XP. Unrecruited soldiers recover their original allegiance.
  Vehicle capture remains crew-only.
- Jarmen's charge/trap setup is instant; timed demolition charges use a five-second fuse.
  Lotus's vehicle-disable preparation is 1.5 seconds.
- The ten-second revival is unchanged, with a progress bar but no text.
  Rescue does not force either hero to become detected; ordinary detection and interruption by hostile hits still apply.
- Captured oil derricks have shared capture bonuses and recurring income.
- The enemy construction manager waits on available builders, travel and
  replacement cooldowns. Forward expansion still uses authored site regions,
  with native dozer pathfinding and construction.
- Cosmetic non-object debris is omitted only from the Salvage LAN simulation.
  Real objects/wrecks are not removed. Use a fresh match after updating.

### Native transport re-entry hotfix

The native collision boarding callback re-enables crew-operated allied vehicles after an infantry passenger enters. It clears only the unmanned disable; real EMP and hacking effects are preserved. The Humvee fixture repeats boarding after dismount and checks native drive and evacuation.


### Dynamic enemy expansions and shared production

USA 5 now searches road-adjacent and open ground candidates, checks native terrain
and dozer connectivity, and commits a builder to a distinct site. Main-base
construction uses other dozers concurrently. Expansion power, barracks,
Patriot and war factory are paid, native construction tasks. There is no fixed
army size or outpost cap. Distinct available dozers can establish multiple sites
in parallel; destroyed or abandoned plots are not immediately reused. Each
working barracks and factory queues paid reinforcements, with
distance from previous sites and the player spawn. A bounded history, reserved
builder, current foundation, build destination and deadline are included in
the LAN snapshot and CRC. The per-match salvage-expansion-trace.tsv records
site selection, dozer travel, actual foundations and completion.

Completed human production structures now use the existing allied unit
selection reservation. Either teammate can select and queue there when the
other has released selection. Shared treasury, original building ownership
and native production costs are retained. Shared queue IDs are allocated
deterministically on simulation dispatch. Cancellation accepts the reserved
controller. Personal heroes remain exclusive. The isolated LAN crew fixture
includes a real guest selection, queue and cancel test on the host barracks.

### Radar, combat and match flow

Radar is aligned with the fenced northwest compound. Burton's garrison targeting
and damage use the same extended range. His timed demolition charges plant
immediately and detonate after five seconds. A qualifying enemy ground vehicle
becomes unmanned with at most 10% hull health, ready for infantry boarding.
Native crush-capable enemy vehicles can down exposed heroes. A surviving hero
can still revive teammates; a total hero wipe triggers the stock defeat screen
and automatic match exit. The LAN host can request a synchronized opening-state
restart once the opening checkpoint is available.

On Iron Gorge, the scheduled train starts after one minute and repeats every
five minutes. Salvage checkpoint format 23 is rejected because it was shipped
with two incompatible layouts; new checkpoints use version 27 and retain
each commander's free rescue state.

USA 5 expansion uses reachable, populated supply warehouses, not loose piles. Each FOB plans a compact road-aligned supply centre, power, barracks, defense and factory before construction. Patrols detect nearby player structures by their edges and return to their routes. Garrisoned Burton selects his rifle, can return fire with its extended range and prioritizes visible attackers.

- Sniper Frenzy is a rank 3 Jarmen skill. Each human commander can train Pathfinders from an available Pathfinder-producing barracks at rank 5 without spending a promotion point.
- The host can enable Solo Mode for exactly one human player. Promotion XP thresholds are halved, hero health is doubled, and Jarmen's purchased Anti-Tank Rounds remain active. The first two automatic recoveries within ten minutes remain free; subsequent recoveries cost $5,000 each when the aircraft launches. A failed flight does not refund its cost.
- Armed Burton and Jarmen can return fire at visible attackers from buildings and vehicles that allow passengers to fire. Closed transports cannot fire passengers' weapons; Lotus's tranquilizer cannot be used while contained.
- In buildings, Jarmen can switch from an automatically targeted vehicle to an attackable infantry threat while Driver Snipe reloads. Explicit player attacks and ready vehicle weapons retain priority.
- Garrisoned infantry can automatically acquire enemies within range of an available building firing point; visibility and line-of-fire restrictions still apply.

### Results rematch and vehicle survival

- The results screen gains a host-controlled Restart button for the retained USA 5 LAN roster. Peers acknowledge the authenticated rematch request; the new match uses the same seed and hero selections and a fresh game port.
- Jarmen defaults to timed charges against enemy ground vehicles until Driver Sniping is unlocked. Driver Sniping is a manual ability: select it to capture a vehicle, and it waits for its real cooldown. Purchased Anti-Tank Rounds are his automatic attack against enemy vehicles, and manual Driver Sniping remains usable alongside them. The button is grey during recharge and an allied-only blue progress bar appears above Jarmen.
- Heroes are ejected before a destroyed vehicle damages its passengers, using the normal containment removal and navigation placement. Ordinary passengers retain the existing death behavior.

### Garrison sniper and interface update

- Colonel Burton's full name appears in the LAN hero selector and the Escape menu restart label is RESTART.
- Jarmen's manual Driver Snipe is available inside firing garrisons; attack hints display the native driver-snipe crosshair when it is selected. The real weapon recharge indicator follows him into an occupied building or vehicle.
- All three heroes move 10% faster on foot in Salvage; Lotus retains her prior 20% bonus (32% total above original). Reviving does not force either hero out of stealth.

- Driver-snipe reload retains its original synchronized deadline when Jarmen enters or exits garrisons, gains veterancy, reloads his infantry rifle or reconstructs his weapon set. HUD cooldown queries read the deadline without changing weapon state.

- The sniper crosshair appears only when the real driver-snipe cooldown has finished; the unavailable cursor replaces the attack cursor while recharging, but a queued attack can wait for the ability.

### Jarmen cursor and vehicle veterancy update

- Jarmen defaults to the Bomb Charge cursor and click when targeting enemy buildings. Against vehicles, Bomb Charge stays the default until Driver Snipe is unlocked; Driver Snipe remains usable manually.
- A vehicle carrying a Salvage hero uses the highest boarded hero's rank: displayed rank, weapon and armor sets, weapon bonuses and health scaling. The vehicle's own rank and XP are restored when the hero exits. Limitation: one-way veterancy upgrade effects (elite/heroic auto-heal, toxin-tractor upgrades) are not borrowed.
