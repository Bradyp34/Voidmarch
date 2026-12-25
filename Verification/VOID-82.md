# VOID-82 · Masteries and deep expeditions

[Issue](https://bradypprivate.atlassian.net/browse/VOID-82) · [Destinations](VOID-78.md) · [Boss patterns](VOID-80.md) · [Awakenings](VOID-81.md)

## Playtest in five minutes

Open **Mastery practice.cmd**, choose Play and use the gold globe at Mission launch. Practice uses a separate profile. The first three choices attach a mastery to your active ability. The last three attach one to Arc spool.

1. Choose Flash step on your class. You start at the depot gate with rank 1. Open the bag with I or D-pad up. Look for the gold end node on the Class tab. Spend ten insight to upgrade it.
2. Take the gate and start the fight. Fire half your magazine and dash. Use your active ability. Watch the dash become available and the magazine refill.
3. Try Soul tether on Arc spool. Land three eye shots with enemies close together. Look for the green effect and check your health. In an expedition, the nearby pilot with the lowest percentage of health gets the heal.
4. Try Sundering bolt against a boss and a group. Check which enemy the bolt hits. Compare the sound, visibility through the sights and timing of each power.

![Flash step and its upgrade cost at a gate](VOID-82-Bag.png)

![Soul tether draining three targets in a staged encounter](VOID-82-Combat.png)

## In an expedition

Complete a path in each of the three columns of any equipped class or Surge tree. That costs 12 insight. Select a gold end node again to keep the existing perk and add a mastery for 7 insight. Upgrade the same mastery for 10 more. Reset the tree for 30 salvage to recover up to 29 insight. Exchanging a Surge also returns its tree investment.

| Mastery | Rank 1 | Rank 2 |
| --- | --- | --- |
| Sundering bolt | 240 base kinetic damage | 420 base kinetic damage |
| Flash step | Refresh dash and refill 25% of the magazine | Refresh dash and refill 50% |
| Soul tether | 60 base Void damage and 5 HP per target | 100 base Void damage and 9 HP per target |

Each tree recharges separately in four seconds, except rank 1 Flash step, which takes six. Bolt considers current health plus shields. Bolt and tether require line of sight within 14 m of the trigger. Tether drains up to three enemies and heals one living pilot within 12 m of the caster, including the caster. It cannot heal through cover.

The clock advances during active combat. Before anyone crosses the starting area, while picking rewards and at the exit gate, the clock stands still. Waiting for a friend to finish a purchase cannot push the next encounter into a higher threat tier.

## Test method

The existing route test skips combat to cover checkpoints. The existing combat test takes the first ship home. The new deep test plays until extraction at stop six or a wipe. Each attempt starts from a new solo profile. The pilot is a Mender with a Pulse rifle, a healing spell and depot purchases. It uses the normal damage, movement, reward and upgrade rules. It can see target positions and dodge with precision. Reported times are combat time in the simulation. They exclude menu time, so human runs will take longer.

The basic policy uses the standard reward priorities. The invested policy also matches Surge pairs, chooses a class path and evolution, awakens a relic, buys branches and spends spare insight on masteries. Comparisons between these policies measure the whole build. They cannot isolate a single power. The game chooses the destinations. All risk choices within a test use the same tier. Room 1 is the common landing at each stop.

## Checks on the development build

- Editor and packaged verification covered 16 itineraries, 96 route saves, 10 destinations, 30 regional enemies, 20 bosses, 1,440 formations and 3,072 three-card rewards. Risk-specific roles and elite rewards are checked in the test logs. Players see a risk and reward tier before committing.
- The tree tests exercised all 39 choices and refunds across 13 trees. The gameplay checks covered 32 cases, the effect checks covered 76, and the scripted replay recorded 18 frames at 1440 × 810. It used a staged encounter for a clean view of all six casts.
- Fifteen periodic damage checks included rapid hits, a frozen target, a change of owner and Conduit on a lethal toxin tick. The simulation helper was also driven with a full second at once. Actual gameplay caps the time step for enemy simulation.
- On a single PC, a listen server and a guest bought different masteries. The host rejected a repeated request, a wrong-branch upgrade and an in-fight reset. Both recorded 300 damage for the guest and 27 healing for the host. A separate check simulated a predicted dash cooldown on the guest and verified that a refund on the server cleared it on both ends.

The older save test wrote a checkpoint with the archived VOID-81 executable, loaded it in the new build and confirmed the original file was unchanged. Older campaigns keep their encounter schedule. Checkpoint version 8 stores the new upgrade paths. Keep the same build on every machine and avoid loading a newer save in an older build.

All eight standalone tours launched on isolated profiles. Mastery practice deployed each of the six builds, upgraded the mastered branch, entered the next room and created no campaign saves. Three multiplayer expedition sessions used six local processes. Two additional accelerated tests covered 288 rooms and 424 checkpoint reloads with combat skipped.

## Results in live solo combat

Each seed in the table starts with a new profile. Salvage is the sum of the gains in the room logs before depot purchases. Boss time includes the rest of the encounter in rooms 3 and 6. The damage column counts health lost over the run, including health later restored.

| Landing and seed | Risk | Policy | Rooms cleared | Combat | Boss rooms | Damage taken | Salvage | XP |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Earth 483404 | Easy | Basic | 36 | 20m 06s | 9m 05s | 472 | 2,440 | 3,048 |
| Earth 483404 | Easy | Invested | 36 | 16m 23s | 6m 44s | 306 | 2,418 | 3,048 |
| Earth 483404 | Medium | Invested | 36 | 19m 06s | 9m 10s | 344 | 3,006 | 3,588 |
| Earth 483404 | Hard | Invested | 36 | 23m 06s | 9m 55s | 777 | 4,224 | 4,398 |
| Earth 481537 | Easy | Invested | 36 | 21m 56s | 10m 31s | 496 | 2,568 | 3,048 |
| Luna 100004 | Easy | Invested | 36 | 21m 19s | 10m 05s | 561 | 2,418 | 3,048 |
| Luna 100004 | Medium | Invested | 36 | 20m 03s | 9m 15s | 381 | 3,090 | 3,588 |
| Luna 100004 | Hard | Invested | 36 | 24m 31s | 11m 17s | 605 | 4,188 | 4,398 |

The three seeds together visited all ten destinations. The two Earth seeds split at stop four between Titan and the Asteroid Belt. The Luna seed visited Deimos, Io and Titan. Every route ended at Neptune and the Outer Ruins.

On Earth 483404 the invested Easy pilot finished 3m 43s ahead of the basic pilot and took 166 less damage. The invested pilot spent 76 of 84 insight, including four first-rank masteries. In an earlier editor run before masteries, the pilot finished with 36 insight it could no longer spend. The earlier timer included shopping, so only the packaged times are compared here.

Hard on Earth required 1,228,807 damage over the run. The invested Easy build dealt 495,079. The extra insight on Hard let this pilot buy three second ranks. The higher risk came with more opportunities to build around the enemy mix.

On the Luna route, Medium finished 76 seconds faster than Easy. Medium dealt 275,804 effect damage, compared with 56,566 on Easy. Even with a common pilot and seed, the reward choices change with tier. The result shows why time alone can obscure the difference in enemy pressure.

## Isolating the landing

This separate test extracts at the first ship using the **basic** policy. All six attempts extracted. It holds the starter loadout and aim policy constant, with the risk choice affecting combat and the available upgrades.

| Landing | Risk | Combat | Damage taken | Salvage | XP |
| --- | --- | ---: | ---: | ---: | ---: |
| Earth 483404 | Easy | 2m 43s | 82 | 313 | 448 |
| Earth 483404 | Medium | 3m 17s | 121 | 415 | 538 |
| Earth 483404 | Hard | 4m 30s | 238 | 638 | 673 |
| Luna 100004 | Easy | 2m 28s | 136 | 313 | 448 |
| Luna 100004 | Medium | 3m 16s | 229 | 415 | 538 |
| Luna 100004 | Hard | 4m 46s | 535 | 602 | 673 |

In this sample, Hard paid about twice the salvage of Easy. Damage taken on Hard was about 2.9 times as high on Earth and 3.9 times as high on Luna. One seed per landing cannot establish a win rate.

The [risk screen](VOID-77-Risk.png) captured in this package matched the existing image byte for byte. Input and capture tests recorded 138 route and menu frames, 36 relic frames and 80 boss frames. Seven rejoin scenarios ran across 21 local processes. A live six-room run also completed an Echo, the Overload junction and the Delay conversion.

## Remaining playtests

Listen for the three cues with four players firing and check the sights during simultaneous activations. The source effects were auditioned separately. Automated combat ran without sound. Try the first two bosses on each risk, record what made a choice worthwhile and time the pause at a depot while teammates spend insight. Play on separate PCs with real network delay. The balance runs used one operator and automated aim.

## Distribution

The Win64 Development package used gameplay commit `8207bc6`. The build check matched 414 inputs. The ZIP contained 54 files, and the extracted executable passed verification on a separate profile with seed 483404.

SHA-256 `C52CFA077F0B91AC66A3DFC885AD87A0EA4E041913AEECDF0E057B193672C2D7`

## Repeat the Windows checks

Run these commands from a development checkout with the Windows Development package staged in `Play/Windows`. Give the checkpoint test the path of the archived VOID-81 build. The test profiles are separate from normal play.

```powershell
.\Tools\Verify.ps1
.\Tools\Verify.ps1 -Packaged
.\Tools\TestMastery.ps1 -Packaged -Capture
.\Tools\TestSurgePractice.ps1
.\Tools\TestCheckpointUpgrade.ps1 -BeforeMastery -LegacyExe '.\Play\VOID-81\Voidmarch\Voidmarch\Binaries\Win64\Voidmarch.exe'
.\Tools\TestSquad.ps1
.\Tools\TestExpedition.ps1
.\Tools\TestDeepRun.ps1 -Packaged -Seed 483404
foreach ($Seed in 483404,481537,100004) {
    .\Tools\TestDeepRun.ps1 -Packaged -Invest -Seed $Seed
}
foreach ($Risk in 'Medium','Hard') {
    foreach ($Seed in 483404,100004) {
        .\Tools\TestDeepRun.ps1 -Packaged -Invest -Seed $Seed -Risk $Risk
    }
}
foreach ($Seed in 481537,100004) {
    .\Tools\TestCampaign.ps1 -Packaged -Seed $Seed
}
.\Tools\TestRouteChart.ps1 -Capture
.\Tools\TestRejoin.ps1
.\Tools\TestCampaign.ps1 -Packaged -Echoes -Junction Overload -Conversion Delay
.\Tools\TestRisk.ps1 -Seed 483404
.\Tools\TestRisk.ps1 -Seed 100004
.\Tools\TestAwaken.ps1 -Packaged -Capture
.\Tools\TestRuptures.ps1 -Packaged -Capture
```
