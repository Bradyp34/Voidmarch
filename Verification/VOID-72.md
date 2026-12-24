# VOID-72 · Earth relays and run reports

## Try the two Echo trials

Launch **Echo trials.cmd** to use a separate profile and a repeatable Earth seed. Pick Vanguard. After the first fight, claim the cache and press **E** at the floating crystal by the exit. Choose one [trial](VOID-72-Trials.png). The instructions at the top describe what to do. The reward underneath explains the power you get.

| Choice | What starts the timer | What to do before it expires |
| --- | --- | --- |
| Backblast | Throw a grenade with **Q**. It can miss. | Land three melee hits with **F** within eight seconds of the throw. |
| Clock Thief | Shoot an enemy in the eye. | Land two melee hits with **F**, then dash on the ground with **Left Alt**. Finish within seven seconds of the eye shot. |

Use your current bindings if you changed them. Start after you leave the landing area in the next fight. The [combat prompt](VOID-72-Tracker.png) shows what to do now and what comes next. You can hit one enemy repeatedly or switch targets. Each attack counts once. No kills are required for the steps. Misses leave your progress intact. If the timer expires, repeat the first step while the fight is still going. Finish the trial, then clear the room. In co-op, waiting for a revive costs time.

## Take a contested relay

- Stand in the active ring for 2.5 seconds per relay or six seconds at the single vault. The bar shows partial progress. The prompt identifies the current relay and shows the time left.
- If the [ring turns red](VOID-72-Blocked.png), kill, displace or freeze all enemies blocking it. A root alone leaves an enemy able to contest. A wall or raised cover separates an enemy from the pad.
- [Relay's Freeze pulse](VOID-72-Capture.png) gives 2.25 seconds against ordinary enemies. Hold briefly before casting if you want to finish a relay in one pulse. A thaw or a retreat pauses progress. Return and finish the remaining time.
- Enemy reinforcements prefer safe entry points away from the active pad. A split squad can still force a fallback.

## Read the report

[After a wipe](VOID-72-Down.png), read the top hit first. The row names the attacker, move and HP lost. Older hits show their time before the final blow. Second Heart flags a save. Reviving starts a new history. The tip at the bottom addresses the attack that ended your last life.

[After extraction](VOID-72-Extract.png), compare damage by source. The top right shows squad totals across the expedition. The bars show your own damage on this planet, including weapons you replaced. Shields count, overkill does not. Banked shots count as gunfire. Other effects includes damage over time and chained attacks. Non-damaging gun traits can still add activations. A legacy save can have earlier damage without a known source.

The detailed hit list goes only to its owner. Records keeps each pilot's leading tracked source and, when applicable, what downed them. A push to the next planet starts a fresh breakdown. Use the same build on every PC.

The screenshots use controlled scenes. The example report uses seeded combat totals and three scripted hits to show the layout. The relay scene casts the real ability.

## Identical seed after waiting in the lobby

A solo Hard pilot used the starting Railcaster on seed 483404. The second launch waited 90 frames (three seconds at 30 Hz) before leaving the lobby. Before the final fix the first discrepancy was a 0.30 s difference on Earth stop four. One pilot finished the expedition and the other fell on Luna.

The starting pose had depended on Unreal's recycled component ID. The enemy's eye is a live hit target, so this affected combat. Stance now uses the replicated enemy slot, type and variant. Enemy animation, caster strafing and the internal cooldown for upgrade effects use encounter time. In automated replays only, multi-projectile shots use a separate seeded spread stream. In regular play spread is still random.

With the final build the two logs matched across all 27 encounters, 40 damaging hits and planet totals. Both pilots went down to **Dust front** on Mars stop three at 20:59. This is one reproducible comparison. It does not isolate a single cause for earlier differences across builds.

| Planet | Result | Active time | Kills | Shots | Damage taken |
| --- | --- | ---: | ---: | ---: | ---: |
| Earth | Cleared | 8:40 | 213 | 356 | 328 |
| Luna | Cleared | 10:14 | 208 | 477 | 550 |
| Mars | Downed | 2:05 | 40 | 110 | 213 |
| Total | Partial | 20:59 | 461 | 943 | 1,091 |

## Six seeds on Hard

The [24 runs](VOID-72-Pairs.csv) compare two behaviors on the same Windows build. Each uses a solo pilot that takes the first reward gun and keeps it. Each seed gets one attempt without its trait and one with it. The pilots can choose different targets as positions and threats change.

The original pilot stopped shooting during Earth captures once the initial spawn queue emptied. It cleared Earth in **3 of 12** attempts. The updated pilot approaches the pad while fighting, prioritizes enemies in the ring, dodges and reloads during breaks. It cleared **10 of 12**. The six early failures at stop two disappeared. No enemy health or spawn rate changes were made from these numbers.

The table shows the updated pilot only. In each pair, the first number is without the trait and the second is with it. Times are active seconds. Activations and extra damage are for the enabled trait. The stop number in the CSV includes depots.

| Seed | Gun | Activations | Direct trait damage | Seconds | Shots | Damage taken |
| ---: | --- | ---: | ---: | ---: | ---: | ---: |
| 100002 | Hailstorm | 244 | 0 | 487 / 493 | 2281 / 2272 | 255 / 47 |
| 100746 | Stormcell | 0 | 0 | 564 / 564 | 343 / 343 | 432 / 432 |
| 134690 | Cinderburst | 77 | 5257 | 292 / 265 | 180 / 163 | 425 / 288 |
| 481537 | Aurora | 436 | 0 | 536 / 527 | 1812 / 1768 | 126 / 114 |
| 483404 | Cinderburst | 198 | 12860 | 694 / 630 | 449 / 408 | 671 / 469 |
| 734129 | Lodestar | 162 | 2595 | 507 / 501 | 281 / 278 | 288 / 225 |

- Hailstorm illustrates why the report counts activations too. Its freeze does no direct damage. That pilot took 208 less damage and finished six seconds later.
- On 483404, Cinderburst saved 41 shots and 64 seconds. On 134690 the Spore Sovereign's fan volley ended both attempts at stop seven. The shorter time there means an earlier defeat.
- Stormcell needs an airborne hit. Neither pilot made one. With the same pellet scatter the two attempts matched across all seven comparison metrics. The replay script now checks this whenever a trait never activates.

These are observations for particular seeds and decisions. They give us specific encounters to try by hand.

## Windows checks

- Editor and packaged verification passed, including 108 objective setups, 1,000 Echo decks, 337 damage report checks across 25 attack types and 12 arena hazards, and 244 trait checks across 24 guns.
- Route input and 104 rendered frames passed. The captured relay scene used a real Freeze pulse. The server credited the damage to the operator's active ability and the pad began charging.
- A guest rejoined a listen host in separate processes on this PC. One player dealt 41 gun damage and the other 73 melee damage. Both saw the correct summary. The guest received only their own hit history. The squad also passed the private trait test.
- A checkpoint produced by the previous VOID-71 executable resumed in this build with its host, gate, equipment, timers, dropped item and expedition progress intact. The fixture uses separate user directories.
- The fast campaign covered 216 rooms. Three combat routes covered the Crown hunts, the Echo launcher seed and an Overload run with Aftershock. Surge practice, impacts, handling and lobby checks passed.
- The Windows ZIP contains 49 files and is 344,421,907 bytes. SHA-256 is `C2E4B4C4DBF72668AC94084B00ECC073D54A05EFE2D86AC6D871BC75254AC7EA`. Launch, game verification, the range and muted audio checks passed after extracting it.

The co-op checks used loopback. Physical controllers, packet loss, separate PCs and human balance still need playtesting.

## Repeat the tests

Use PowerShell 7 and a Development package. Run each command separately. The scripted pilots have precise aiming, no network latency and limited shopping behavior. These runs cannot tell us how the difficulty feels to a person or how long friends spend reading offers.

~~~powershell
./Tools/Verify.ps1
./Tools/Verify.ps1 -Packaged
./Tools/TestRange.ps1 -Capture -Audio
./Tools/TestRouteChart.ps1 -Capture
./Tools/TestFinishes.ps1 -Packaged
./Tools/TestSquad.ps1
./Tools/TestLobbies.ps1
./Tools/TestCheckpointUpgrade.ps1 -BeforeReports -LegacyExe './Play/VOID-71/Voidmarch/Voidmarch/Binaries/Win64/Voidmarch.exe'
./Tools/TestEncounterClock.ps1 -Seed 483404
$Seeds = 100746,481537,100002,483404,734129,134690
./Tools/TestWeaponTraits.ps1 -Seeds $Seeds
./Tools/TestWeaponTraits.ps1 -OriginalHolds -Seeds $Seeds
./Tools/TestCampaign.ps1 -Packaged
./Tools/TestCampaign.ps1 -Packaged -Hunts
./Tools/TestCampaign.ps1 -Packaged -Echoes -Seed 100746
./Tools/TestCampaign.ps1 -Packaged -Echoes -Junction Overload -Conversion Delay
./Tools/TestSurgePractice.ps1
./Tools/TestImpacts.ps1 -Packaged
./Tools/TestHandling.ps1 -Packaged
~~~

For a human co-op check, use two PCs with the same build. Pick different trial cards, start the timers independently and let one expire. Check that only the player who timed out has to start again. Take turns freezing a relay and reviving each other. After a wipe, compare the private timelines with the shared Records entry. Look for missing or misleading directions, especially with rebound controls and latency.
