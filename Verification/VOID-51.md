# VOID-51–53 · Encounters, weapons and depots

[Room progression](https://bradypprivate.atlassian.net/browse/VOID-51) · [Handling](https://bradypprivate.atlassian.net/browse/VOID-52) · [Fabricator](https://bradypprivate.atlassian.net/browse/VOID-53)

## Read the next commitment

![Earth offers three difficulty choices for the relay, boss and depot. Gold bars mark those stops.](VOID-51-Map.png)

Choosing an assault commits the squad for one stop. Choosing an objective commits the squad for three. A [boss approach](VOID-51-Boss.png) shows two stops remaining and the depot shows one. The timeline includes depot raids. The objective card shows the maximum number of simultaneous enemies because the final count depends on how long the objective takes.

## Check the pace

Compare [deployment](VOID-51-Spawn.png) and [first contact](VOID-51-Approach.png) at the same Earth entrance. These captures come from a staged review with a fixed loadout and salvage balance.

- Wait, aim, turn or jump in place. The encounter clock and enemies wait for a living squad member to move 1.9 m horizontally from their own starting position. In an objective room, moving 45 cm starts the first wave.
- In an assault or depot, the next groups unlock at 28% and 59% of the distance to the exit. The dashed gold line marks the next threshold. The boss appears with the first group. Boss support thresholds come earlier at 15% and 36%. Falling back never reopens a group.
- Hold an objective open and clear the opening force. Reinforcements keep coming under the active cap. These extra enemies give no salvage or item drops. Completing the objective cancels future arrivals and leaves surviving enemies in play.
- Stand on reachable cover near a melee enemy. Watch the projected landing and step aside. Both melee types and their bosses can follow, provided the arc clears walls and ceilings.

New expeditions add 14 m to assaults, 10 m to objective rooms and 7 m to bosses and depots. Earlier checkpoints retain their original geometry.

## Compare two bursts

Set **[Gameplay → ADS look sensitivity](VOID-52-Settings.png)** to 70%. Compare turning while aiming with turning at the hip. Repeat with a controller. Both devices use the same multiplier from 40% to 160%, defaulting to 100%. The existing lens compensation still applies.

Fire at a fixed point in the base. The sight climbs and drifts in a repeatable pattern. Countersteer during a second burst and watch where the sight settles. Full ADS reduces the impulse by 37% and crouching reduces it by another 18%. Tap crouch during a jump to check that the input cannot queue a toggle on landing.

## Spend salvage

![A six-slot depot with a rolled gun, grenade, spell, melee weapon, tactical accelerator and relic](VOID-53-Stock.png)

The [eight standard upgrades and services](VOID-53-Upgrades.png) show their effect, current value, resulting value where applicable and remaining funds. The separate stock tab rolls its inventory from the route and operator. Purchase limits are per pilot. Swaps place the old weapon or ordnance on the ground. A capped tactical accelerator becomes a weapon upgrade and an already owned relic becomes a health upgrade.

## Verification

Windows Development, Unreal Engine 5.7.4. Tests use disposable profiles. Images are in-engine captures at 1440 × 810.

| Test | Result |
| --- | --- |
| Packaged gameplay verification | Passed idle deployment, staged releases, 20 recycled reinforcement waves, objective shutdown, vault ascent and descent, interruption, 128 fabricator seeds, purchases and checkpoint tests. |
| Route chart and controller | Route replay and 22 captures. Controller replay passed 60 checks and eight captures. Two standalone launches verified settings persistence. |
| Handling, impacts and terrain | All 24 firearms checked for recoil. 72 sight cases hit exposed weak spots and blocked all 72 obstructed shots. 198 impact checks passed. Terrain replay passed. |
| Combat replay, seed 483404 | Earth extraction after 12 stops, 1,118 shots and 192 damage taken. This is a scripted player using live movement and gunfire. |
| Accelerated campaign, seed 483404 | Three complete six-planet routes, 216 stops and 159 checkpoint reloads. This test accelerates combat to verify progression. |
| Squad and expeditions | Two processes on one PC checked guest movement, replicated sights, shooting, dash, rewards and restored kits. Push, wipe and extraction passed in separate sessions. |
| Six isolated planets | Solo, host and guest each passed 48 milestones with matching layouts. The accelerated replay collects obsolete room meshes between loads on both peers. |
| Previous checkpoint | A VOID-44 save retained its encounter plan, host, kit, timers, floor item and expedition progress. |
| Windows distribution | Verified 42 files and ran the extracted launcher with seed 483404. All 237 gameplay assertions passed with a clean exit. |

The automated runs do not measure how recoil feels in a player's hands or how a squad performs over a real network.

## Reproduce the checks

Use a staged Development package in `Play/Windows`. Run each PowerShell script separately. The campaign test checks available memory before each room.

```powershell
./Tools/Verify.ps1 -Packaged
./Tools/TestRouteChart.ps1 -Capture
./Tools/TestHandling.ps1 -Packaged
./Tools/TestControlsPersistence.ps1
./Tools/TestControllerDisplays.ps1 -Sizes 1440x810
./Tools/TestTerrain.ps1 -Packaged
./Tools/TestImpacts.ps1 -Packaged
./Tools/TestCampaign.ps1 -Packaged
./Tools/TestCampaign.ps1 -Packaged -Combat
./Tools/TestSquad.ps1
./Tools/TestPlanets.ps1 -Packaged
./Tools/TestExpedition.ps1
```
