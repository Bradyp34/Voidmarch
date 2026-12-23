# VOID-48–50 · Route map, Surges and world art

[Exit chart](https://bradypprivate.atlassian.net/browse/VOID-48) · [Progression](https://bradypprivate.atlassian.net/browse/VOID-49) · [Art direction](https://bradypprivate.atlassian.net/browse/VOID-50) · [Design analysis](VOID-49.md)

## One gate, different destinations

![Mars route selection showing an evolution offer, available cover and carried bonus](VOID-48-Map.png)

On this Mars seed, Easy leads to a crescent with 12 hostiles. Hard leads to a divided arena with 19. The Hard cache offers Sunstamp to a player carrying Arc spool. The squad has three bonus points from a previous departure and stands to lose two on defeat.

At the [central gate](VOID-48-Gate.png), use the interaction binding. The D-pad, arrow keys, W/S, a click or 1–3 pins a selection. Press Enter or controller A, or click **Travel**. Esc, B or right click backs out. A guest can inspect personal forecasts. Only the host can commit, and the host checks distance and gathering again at that moment.

[Objective preview](VOID-48-Objective.png) · [Boss commitment](VOID-48-Boss.png)

A fresh expedition uses visit version 2. Choose from three different plans at each fork. When the next stop is an objective, that difficulty also applies to the boss and the depot. Mandatory stops display one route. The final gate opens the ship decision. The chart counts twelve stops including depots. The combat HUD counts nine combat rooms.

The chart reuses encounter generation without creating actors, consuming loot rolls or advancing the run. It marks entry, potential spawn sites and exit. Actual wave placement depends on the fight. Enemy count uses the current party and threat. Clear pay includes any patrol bounty and excludes income from kills. In a live squad the party or threat can change before travel.

## Reading a build

![The first Earth cache offers an upgrade, Ice wake, and a gun](VOID-49-Draft.png)

See the [paired Archive entry](VOID-49-Archive.png) for requirements and both evolutions. Compare [Meteor swarm](VOID-49-Meteor.png) and [Arc spool](VOID-49-Spool.png). These two captures deliberately trigger evolved effects in an empty room so their timing and HUD badge can be judged against the same background.

![The boss cache previews a class specialization and its bracer](VOID-50-Path.png)

Each of the 14 operators still has two exclusive class paths. Rank appears in the first-person glove, the reward preview and the squad model. Compare [three spurs](VOID-50-Branch-A.png), [three crystals](VOID-50-Branch-B.png) and the [plain reset](VOID-50-Unequipped.png).

## Art review

All images in this review come from the Windows game. The roster uses distinct silhouettes, paint, rig proportions, stances and facial details. The previews below avoid revealing hidden recruits.

| [Mender](VOID-50-Mender.png) | [Pyre](VOID-50-Pyre.png) |
| --- | --- |
| ![Mender’s gills, field case and medic cape](VOID-50-Mender.png) | ![Pyre’s horns and plated armor](VOID-50-Pyre.png) |

The camera is at the entrance for these six comparisons. Each world uses its own props, skyline and traversal profile. The panels use an already cleared room so the landscape is visible.

| Planet | Navigation cue | In-game capture |
| --- | --- | --- |
| Earth | Split climbing lanes, copper trees and sheltered walkways | [Foothills](VOID-50-Planet-0.png) |
| Luna | Ridge channels, lunar habitat lights and rock spires | [Highlands](VOID-50-Planet-1.png) |
| Mars | Climbing terraces, warm basalt and industrial supports | [Canyons](VOID-50-Planet-2.png) |
| Europa | Long inclines, ice teeth and aurora | [Glacial shelf](VOID-50-Planet-3.png) |
| Asteroid Belt | Steeper access ramps, pipes and refinery gantries | [Refinery](VOID-50-Planet-4.png) |
| Outer Ruins | Channels behind ridges, suspended stone and broken arches | [Citadel](VOID-50-Planet-5.png) |

![Europa's entry lane and frozen spires](VOID-50-Planet-3.png)

## Verification

Windows Development on Unreal Engine 5.7.4. The tests use disposable profiles and fixed seeds. Full campaign results are deterministic simulations. Only the separate Earth combat replay fights through all twelve stops in sequence with live enemies.

| Check | Observed result |
| --- | --- |
| Route map | 126 destination previews across six planets. The input replay opened the map, changed a selection without leaving, backed out with keyboard and controller, then confirmed Hard and retained it into the boss. |
| Campaign, seed 483404 | Easy, Hard and mixed routes across six planets, 216 stops and 159 reloads. Compared each selected preview’s plan, cover, spawns, terrain bands and stations with the destination. |
| Earth combat, seed 483404 | 12 stops, 111 kills, 801 shots, 184 damage taken and an extraction. This used the Easy policy. |
| Surge draft | In 2,048 fully unlocked Earth opening caches, 1,730 Uncommon, 237 Rare and 81 Exotic offers. The same seeds on new profiles offered only the four starting powers. All eight powers, four pairs and 15 combat checks passed. |
| Terrain | 10,080 distinct, connected layouts. Grounded walking replay across rises and descents. Compared direct and streamed mesh data for the same Canyon on six planets. Earth was the heaviest of these six samples at 325,059 vertices in 14 batches. |
| Weapons and impacts | 72 handling cases, 72 weak hits, 72 expected obstructions and 198 impact checks. |
| Multiplayer | Host and guest passed the local squad test. Three loopback sessions tested host-only decisions, pushing to Europa, a wipe and extraction. |
| Persistence | Round-tripped the Surge mask, rejected invalid bits and loaded a version 3 checkpoint generated by the VOID-44 executable. Earlier visit schedules remain available when continuing. |
| Art | 18 game captures from the route review and 14 fresh-profile roster frames. Hidden operators remain concealed. |

The UI and color comparisons use offscreen rendering. This pass did not test a physical controller, two separate PCs, the appearance of every remote sleeve in motion, or sustained frame rates in a four-player fight. Check those and the human difficulty curve before promoting the playtest.

## Reproduce

From a Windows checkout with a Development package under `Play/Windows`, run the following in PowerShell. The chart command prints a fresh directory for every capture.

```powershell
.\Tools\Verify.ps1 -Packaged
.\Tools\TestRouteChart.ps1 -Capture
.\Tools\TestCampaign.ps1 -Packaged -Seed 483404
.\Tools\TestCampaign.ps1 -Packaged -Combat -Seed 483404
.\Tools\TestTerrain.ps1 -Packaged
.\Tools\TestHandling.ps1 -Packaged
.\Tools\TestImpacts.ps1 -Packaged
.\Tools\TestSquad.ps1
.\Tools\TestExpedition.ps1
```
