OPERATION SALVAGE - LAN PLAYTEST
==================================
Windows x64 / Vulkan. Private experimental co-op playtest.

Each player needs their own installed, unmodified Zero Hour game.
No original game files, campaign maps, or other retail assets are included.
Use the same test ZIP and matching game version/data on every PC.
When the game detects a mismatch, it automatically shares that incident's
game-generated text diagnostics with the authenticated LAN match coordinator,
whether re-sync succeeds or fails. The host receives per-slot state and recovery
logs under UserData\MismatchReports; failed transfers preserve local reports. A peer-slot comparison lists earliest recorded disagreement and same-frame CRC/object differences. Diagnostic transfer uses TCP 38091 by default (the re-sync port plus 3).
No divergent save files, unrelated files, or credentials are requested or sent.

1. Extract the entire ZIP to a permanent folder.
2. Double-click Play-Operation-Salvage.cmd. Choose your installed Zero Hour
   folder if not automatically found. It launches borderless fullscreen and makes a
   separate settings profile; the original installation is not modified.
3. Connect all computers to the same LAN (or a suitable LAN VPN).
4. Choose Multiplayer > Network. The host can select USA 5, China 4,
   GLA 5 or China 5. The lobby starts on USA 5 with three human slots
   and one Brutal enemy. The host can choose USA, China or GLA as the enemy.
5. Each of 1-3 human players selects ONE different hero: Colonel Burton, Black Lotus,
   or Jarmen Kell. Human and enemy teams are assigned automatically.
6. Accept and start. Starting cash is locked at zero, superweapons are disabled (both lobby controls hidden),
   mismatch re-sync is enabled and the view height is 700 automatically.
   The host rejects duplicate heroes or an invalid roster.
7. WASD pans the camera; legacy WASD hotkeys use Ctrl+Alt+WASD.
   Right-click a neutral capturable tech building to claim it with any
   hero. Captured oil derricks add cash to the shared treasury.
   Ground vehicles cannot be captured from a distance. Neutralize their crew,
   then order an infantry unit to board. Board allied vehicles together, and
   use Evacuate to dismount. An empty captured vehicle needs a new driver.
   Allied heroes can share a garrison or vehicle if it has free seats.
   Shared army units can be drag-selected, assigned to control groups, moved
   together, and given waypoint/garrison orders by their current commander.
   Select a teammate's occupied firing-capable vehicle or garrison to target
   enemies in range with your own passengers without taking over its movement.
   Heroes escape destroyed vehicles onto nearby ground, retaining their health.
   Jarmen defaults to the Bomb Charge cursor and click on enemy buildings and,
   until Driver Snipe is unlocked, on vehicles. Purchased Anti-Tank Rounds are his
   automatic vehicle attack; Driver Snipe is manual. The ability recharges using
   its normal timer, shown by a small blue bar above him or his occupied
   vehicle/building, and a greyed-out ability icon. The native sniper crosshair
   appears on valid enemy vehicles when Driver Snipe is selected, including
   when he is garrisoned.
   A vehicle carrying a hero uses the highest boarded hero's rank (display,
   weapon/armor sets, bonuses, health scaling); its own rank returns when the
   hero exits. One-way upgrades such as elite auto-heal are not borrowed.
   Barracks and other completed production buildings are shared too.
   Release your selection so another commander can select the building
   and queue units using the shared treasury.
   All heroes move 10% faster on foot; Black Lotus retains her prior 20% bonus (32% total). Right-click exposed enemy infantry to fire a manual tranquilliser shot,
   or use Capture / Tranquilliser. The attack cursor indicates a valid ready target.
   Her Rank 2 Vehicle Hacking skill ejects the driver, who retaliates for five seconds before trying to reclaim the vacant vehicle.
   Her vehicle-disable hack takes 1.5 seconds
   to activate. Jarmen can place timed or remote charges and booby traps without a setup
   countdown; timed demolition has a 5-second fuse.
   Revive a downed teammate with the existing 10-second action (progress bar,
   no numerical counter). Reviving no longer reveals either hero; normal enemy detection still applies.
   A tranquilised enemy collapses, neutral and unharmed, with EMP effects for 30 seconds.
   The one-second dart recharge has a visible bar above Lotus. Right-click a fallen soldier separately to approach and recruit them in two seconds for 25 XP. If left alone they wake on their original team. Enemy damage
   cancels reviving and capturing; progress
   resets, and a player must give a fresh order.
   Garrison alerts, escorts, and base snipers make this a tougher test.
   Your minimap starts offline. Locate the guarded Radar Station in the northwest,
   clear its selected-faction detachment and garrison it with allied infantry or a hero.
   All players gain radar together; defending the station keeps it online.
   Vacating or destroying it switches radar off. Other radar producers do
   not bypass the objective.
   Burton automatically switches to his rifle in a garrison and returns fire
   against visible enemies in its extended range.
   Destroying hostile infantry grants no cash bounty. Other hostile non-structure
   units pay 75% of their purchase price into the shared treasury.
   Destroyed structures retain the 20% reward; capture/disable alone pays nothing.
   Native GLA-style salvage crates retain their existing drop and pickup rules,
   including cash rewards.
   His charges plant immediately; timed demolition uses a 5-second fuse. Remote demolition unlocks at Rank 4; vehicle demolition at Rank 3.
   Qualifying enemy vehicles survive the blast at 10% health or less with
   no crew, ready for infantry boarding. Enemy crush-capable vehicles can
   down exposed heroes. A surviving teammate can revive them. If no heroes
   remain active, the match shows defeat and exits automatically.
   The host can select Restart from the in-match menu or the results screen
   to restart together with the same roster and hero choices. All players
   must be on the results screen for the results-screen restart.
   Fog is disabled for human commanders during this preview only.

Start fresh matches with this version; earlier USA 5 checkpoints do not
contain compatible crew and construction state. Recovery preserves the USA 5
scenario and patrol routes. Cosmetic GenericDebris is suppressed in this
LAN preview to avoid the destruction-debris synchronization fault.
Enemy dozers or workers seek reachable supply docks (not loose piles) and build compact,
road-aligned outposts using their faction's supply centre, power where required,
barracks, defense and factory. Patrols, radar guards, reinforcements and income
use the selected faction's native units and buildings. China uses hackers for
secondary income; GLA uses Black Markets and needs no power plants.
Patrols recognize nearby player-built structures by their edges and return to roads.
The main base continues building independently. Multiple dozers seek distinct outposts concurrently, without unit or
base-count caps. Completed enemy barracks and factories continuously train
reinforcements using normal costs and build time; expansion decisions are recorded in
salvage-expansion-trace.tsv in the match's isolated user-data folder. The launcher returns to a clean main menu if
a future recovery fails. Standalone save/rejoin remains experimental.
Allow LAN traffic on your private Windows network if prompted. Do not expose
the game to the public internet. LAN/VPN discovery depends on your network.
The player archive contains only the engine binary, launcher, original title
art, and license notices. Corresponding engine source is supplied separately
with the same source revision.
