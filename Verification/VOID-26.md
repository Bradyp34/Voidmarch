# VOID-26 · Campaign routes

These results preserve the original weapon-only chest and encounter balance for comparison. For the current reward rules and combat measurements, see [VOID-36](VOID-36.md).

[Room-by-room Windows results](VOID-26.csv) · [Test runner](../Tools/TestCampaign.ps1)

The CSV separates ordinary earnings from chest salvage and spending. Filter by **Seed**, **Mode** and **Decisions** before adding up a campaign. The last three columns before the time are running totals. Only combat rows include duration. Counting time in the fast test would measure shortcuts in the test harness.

Unreal Engine 5.7.4, Win64 Development. Both Windows seeds passed 216 fast room checks, 18 extractions and 159 reloads each. Each also passed a separate twelve-stop combat run. Both reports for 483404 matched the editor byte for byte. The baseline verifier passed all 134 checks in the editor and package.

## Campaign results

| Plan | Earth | Luna | Mars | Europa | Belt | Ruins | Total enemies | Kill and clear salvage | XP |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Easy · EEEEE | 54 | 54 | 63 | 63 | 72 | 72 | 378 | 2,742 | 4,248 |
| Mixed · EHMHE | 64 | 64 | 73 | 73 | 82 | 82 | 438 | 3,132 | 4,608 |
| Hard · HHHHH | 74 | 74 | 83 | 83 | 92 | 92 | 498 | 3,522 | 4,968 |

At initial threat, choosing Hard over Easy at all 30 decisions adds **120 enemies, 780 salvage and 720 XP**. Each decision adds four enemies, 12 salvage from the kills and 14 from clearing the room. The table excludes the optional 25 salvage from each chest and shop spending. On an actual run, time can raise threat every four minutes and change the enemy count.

| Plan | Weapon picks | Salvage picks | Spent at depots | Final balance | Points |
| --- | ---: | ---: | ---: | ---: | ---: |
| Easy | 54 | 18 | 828 | 2,364 | 70 |
| Mixed | 56 | 16 | 828 | 2,704 | 72 |
| Hard | 59 | 13 | 828 | 3,019 | 75 |

## Solo combat results on Earth

| Seed | Enemies | Shots | Damage taken | Elapsed game time | Salvage left | Result |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| 483404 | 54 | 61 | 13 | 4m 26s | 498 | Extracted |
| 734129 | 54 | 61 | 10 | 4m 23s | 498 | Extracted |

The first fast editor trial exhausted Windows commit after 52 rooms. With explicit cleanup the final editor test peaked at 1,824 MiB of process commit. The packaged fast tests peaked at 675 and 654 MiB respectively. These are headless automation measurements. A long rendered play session still needs profiling.

## Reproduction

Run the two tests separately. Both start the game with a disposable profile, the default bindings, no renderer or audio, and a 60 Hz fixed simulation step. Each run gets its own log and user directory. Change the seed to try a different generated campaign.

~~~powershell
.\Build.ps1
.\Tools\TestCampaign.ps1 -Seed 483404
.\Tools\TestCampaign.ps1 -Combat -Seed 483404
.\Tools\Package.ps1
.\Tools\TestCampaign.ps1 -Packaged -Seed 483404
.\Tools\TestCampaign.ps1 -Packaged -Combat -Seed 483404
.\Tools\TestCampaign.ps1 -Packaged -Seed 734129
.\Tools\TestCampaign.ps1 -Packaged -Combat -Seed 734129
~~~

## Gate choices

Read one letter each time the game offers a choice. E means Easy, M means Medium and H means Hard. Always take the center gate when only one exit is available.

| Stop | Next destination | Easy | Hard | Mixed |
| --- | --- | --- | --- | --- |
| 1 | Second encounter | E | H | E |
| 2, 6, 10 | Mandatory boss | Center | Center | Center |
| 3, 7, 11 | Recovery depot | Center | Center | Center |
| 4 | Fourth encounter | E | H | H |
| 5 | Fifth encounter | E | H | M |
| 8 | Seventh encounter | E | H | H |
| 9 | Eighth encounter | E | H | E |
| 12 | Extraction | Center | Center | Center |

## What each run measures

The [fast test](../Source/Voidmarch/VMCampaignTest.cpp) starts a fresh account for each plan. It advances spawn timers, applies lethal damage and positions the pilot at stations. The game still spawns each enemy, pays out kills, runs relay charge, rolls offers and resolves gate actions. The test compares room budgets against a table for Medium with adjustments for the selected gate, world and elapsed threat. It checks the number and identity of bosses, rejects side exits at mandatory stops and checks salvage, XP and point balances. It rotates through weapon slots and salvage, retries an already claimed reward, and buys a magazine upgrade at each depot.

Per planet it serializes and reloads the second fight, the first cleared gate and all six boss and recovery gates. Each of the first five extractions also reloads the next planet, checking earned equipment, fresh health and ammunition and reset combat counters. Extracting from the Outer Ruins must close Continue. This uses Unreal's in-memory save format within one process. Disk interruption, migration and rejoining after a restart belong to VOID-19 and VOID-20.

The [combat pilot](../Source/Voidmarch/VMCampaignPilot.cpp) walks to Operators, selects Mender, equips the Railcaster and launches Earth on Easy. It waits for an actual opening hit. It then uses character movement, controller rotation and simulated keys to aim, fire, reload and heal. It walks to chests, takes salvage and purchases cycle speed and damage at the first two depots. Combat uses the game’s countdown, spawns, health and damage rules. The test grants no protection and skips no waves. The test checks the deployment countdown, spacing between arrivals, post-countdown protection and actual damage taken. The pilot can read enemy positions, attack warnings and the navigation grid. Its timing is unsuitable for estimating player difficulty or frame rate.

## Reading a failure

The script prints the seed and planned gates on failure. Look for `VM CAMPAIGN FAIL` and the last successful room in the named log. The world index starts at 0 for Earth. Stops run from 1 to 12. The path and exit codes are 0 Easy, 1 Medium, 2 Hard, 3 boss, 4 recovery and 5 extract. Pick indices start at 0. Picking the index equal to the number of weapon offers means taking 25 salvage. Gain includes kill and clear payouts plus any salvage choice. XP, points and balances carry forward across planets within one plan.

Fast mode requests garbage collection every third stop because an entire campaign can finish before Unreal's normal cleanup interval. Both tests stop at a room boundary if less than 1.5 GiB of commit remains available. This check applies only to campaign automation.

The script writes successful summaries to `Saved/Campaign`. Keep the raw Unreal logs local.
