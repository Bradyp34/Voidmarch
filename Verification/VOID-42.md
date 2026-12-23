# Repeat visits and expedition pace

[Gameplay rules](../README.md#repeat-expeditions--void-42) · [Full pilot ledger](VOID-42.csv)

## How to see the changes

Launch a fresh expedition. The host rolls a seed that changes the opening Earth terrain from the previous new-format run. A Development `-VMSeed` override deliberately allows exact replays. A suspended older expedition uses its original rules all the way through extraction or a wipe. The separate Planet tour still demonstrates the original encounters.

1. Look at the gate after an assault. The preview names the next objective. After the objective, it names the upcoming boss hazard. Each planet includes both versions of its mission and both versions of its hazard.
2. At the first two recovery stops, check for a patrol offer. At most one gate on a planet can offer it. Easy remains clear of patrols. Choose the marked Medium or Hard gate to add a four-enemy escort after the opening pair. On clear, every pilot receives 24 extra salvage on top of the regular rewards. The gate checkpoint includes the payment.
3. At the last depot, highlight **Push deeper** to see the next planet’s first mission and hazard. The next expedition always begins on Earth. Open **Records** at the base for the seed, first-clear marker, elapsed expedition clock and damage taken on that planet by the pilots present at departure. Old entries without these fields still show their original summaries.

## Deterministic checks

The visit test covered 256 seeds on each of six planets. It found all four opening plans and all four Earth squad orders. Every world used three different assault layouts, both boss layouts and both mission and hazard variants. Of 4,608 missions, 2,303 used the alternate objective. Of 4,608 bosses, 2,281 used the alternate hazard. The 1,536 worlds offered 501 Iron guard and 511 Spellguard patrols. The remaining 524 had no patrol. Offers are optional.

The terrain sweep generated 10,080 distinct connected layouts across eight plan types and 129 dimensions. No adjacent pair among 9,240 comparisons used the same plan. Eight ramp walks crossed four different regions in both directions. Objective checks covered 108 layouts. Arena checks covered 162 combinations of planet, boss room, phase and encounter rules.

## Pacing

The pilot uses the same healing operator, Hard gates and shop policy in each build. It aims, moves, buys upgrades and plays through waves at a fixed 30 Hz simulation step. It spends almost no time comparing rewards. The reported times use the in-game clock, which excludes paused solo menus. Human completion times may differ, especially with unfamiliar gear or a group choosing when to leave.

| Seed | Previous | New | Previous damage taken | New damage taken | New shots |
| --- | ---: | ---: | ---: | ---: | ---: |
| 483404 | 45m42s | 50m50s | 937 | 1,494 | 2,481 |
| 481537 | 46m21s | 50m57s | 888 | 1,312 | 2,538 |
| 734129 | 44m26s | 49m14s | 758 | 879 | 2,214 |

All six runs extracted without a down. Average active time rose from 45m30s to 50m20s. The pilot fired 29% more shots and took 43% more damage. This small sample falls short of the **52–65 minute human target**. We still need player times and builds, especially for returning squads.

| Planet | Previous mean time | New mean time | Previous mean damage taken | New mean damage taken |
| --- | ---: | ---: | ---: | ---: |
| Earth | 7m17s | 7m43s | 195 | 194 |
| Luna | 7m21s | 7m54s | 215 | 268 |
| Mars | 7m41s | 8m15s | 203 | 281 |
| Europa | 7m45s | 8m29s | 84 | 119 |
| Asteroid Belt | 7m36s | 8m55s | 58 | 191 |
| Outer Ruins | 7m51s | 9m04s | 106 | 176 |

The new health multiplier starts at 1.0. Each preceding combat room adds 0.8 percentage points for regular enemies and 1.1 for bosses. The final encounter reaches 1.424 and 1.583 respectively on top of expedition pressure. The new multiplier ignores elapsed time. Existing local threat still advances every four active minutes. No extra waiting periods or squad decision deadlines were added.

On Earth the pilot took about the same damage in both builds. The pilot still took less damage in the Outer Ruins than on Mars despite shooting substantially more. Two pilots had every relic by the end of Europa and the third finished the set in the Asteroid Belt. Compare healing, damage avoidance and boss survival with other operators before another global health increase.

## Reproduce in PowerShell 7

Use the packaged Windows Development game. The optional comparison takes the previous build’s inner executable. For visual checks, run the game offscreen with the last command. Captures are staged views using the live HUD and effects.

~~~powershell
.\Tools\TestVisits.ps1 -BaselineGame '.\Play\VOID-41\Voidmarch\Voidmarch\Binaries\Win64\Voidmarch.exe'
.\Tools\TestCampaign.ps1 -Packaged
.\Tools\TestCampaign.ps1 -Packaged -Combat
.\Tools\TestPlanets.ps1 -Packaged
.\Tools\TestExpedition.ps1
.\Tools\TestTerrain.ps1 -Packaged
.\Tools\TestCheckpointUpgrade.ps1 -VersionTwo -LegacyExe '.\Play\VOID-41\Voidmarch\Voidmarch\Binaries\Win64\Voidmarch.exe'
.\Tools\Verify.ps1 -Packaged -Pictures
.\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe -game -unattended -NoSplash -NoP4 -nosound -RenderOffscreen -ForceRes -windowed -ResX=1440 -ResY=810 -VMVerify -VMSeed=481537 -UseFixedTimeStep -FPS=60 -VMPictures -VMPlanetPictures -VMVisitPictures
~~~

The route matrix accelerated waves, exercised 216 rooms and restored 159 checkpoints. The separate Easy combat pilot crossed Earth in 5m47s, firing 162 times and taking 289 damage. Solo, host and guest each passed 48 checks over six worlds. The two-player recovery test passed three sessions with both processes restarted between them. Both network tests used one PC. Practice visits left the campaign untouched.

Schema 3 prevents earlier builds from overwriting the new layout rules. Disposable imports from the original unversioned game, version 1 and version 2 preserved their original encounters, loadout, pickup and timers. The version 2 fixture retained the Earth clear, 3 carried points, 118 prior kills and 443 seconds. A separate older summary kept its history and finish ownership across restart.

## Windows playtest

The 42-file Windows Development ZIP contained no saves, private settings, logs or debug symbols. The extracted executable matched the built binary and passed 190 checks with audio enabled. Three extra seeds each passed 190 checks. A separate loopback smoke test confirmed matching layouts, ADS, ability fire, reward choices and returning crew identities. Timing and campaign checks used the gameplay revision 6daa66d. The final update repositioned the gate labels and the screenshot camera.

ZIP SHA-256 `b92cab4366b0b22fb7a7c9026632572703acdba18f502e4d5c3cff7e1b7adb90`

[Earth seed relay](VOID-42-0-Earth.png) · [Asteroid Belt ore rings](VOID-42-4-Belt.png) · [Outer Ruins rift lattice](VOID-42-5-Ruins-Boss.png)

![A Hard gate on Earth offers a Spellguard fight against four extra casters for 24 additional salvage per player.](VOID-42-Patrol.png)
