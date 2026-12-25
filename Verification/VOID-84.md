# VOID-84 · Objective bonuses

[Issue](https://bradypprivate.atlassian.net/browse/VOID-84) · [Six-room pacing](VOID-77.md) · [Destination atlas](VOID-78.md) · [Previous combat baseline](VOID-83.md)

## Playtest

1. Start an expedition on the same Windows build as your squad. The game draws six stops from ten destinations. Try a different difficulty after landing. The choice lasts through the objective, first boss and depot. Pick again at the depot for the assault and final boss.
2. In room 2, find your first target before committing. The first successful action by anyone starts one timer for the squad. On Mars, picking up a cell starts it. On Earth, charging a relay starts it. Finish the objective before the clock runs out. You can clear surviving enemies afterward.
3. Try running out of time on purpose. Your squad keeps its progress and can still finish the room for the usual rewards. Shooting the wrong rune still resets the pattern. No action restarts the bonus clock in that fight.
4. If you beat the clock, open the bonus cache with **E** or **Y**. Click **Standard** or **Bonus**, press **Tab** or use either shoulder button to switch pages. Compare both before committing. Clicking a card or pressing **1**, **2** or **3** claims it immediately. Use **Enter** or **A** for the highlighted card.
5. Take one reward per player. Try taking a different page from your teammate. Verify that your gear matches your preview and that one player cannot collect twice.

### Reading the gate

The landing is neutral. Easy gives the squad time to regroup, Medium introduces specialists and Hard combines more dangerous roles with shorter breaks between attacks. The chart shows the length of the commitment, terrain, pressure and reward tier. Opponents appear in combat. Personal items appear after the clear.

In co-op, the host confirms the risk. The itinerary stays fixed for the run. Earth or Luna leads to Mars or Deimos, then Europa or Io, then the Asteroid Belt or Titan. The last two stops are Neptune and the Outer Ruins. Bosses always occupy rooms 3 and 6 of each stop in a new expedition.

![Gate after the depot with the second risk choice and both boss markers](VOID-84-Gate.png)

## What to look for

![Active lightning rod on Neptune](VOID-84-Rod.png)

![Refinery course on the Asteroid Belt](VOID-84-Sprint.png)

![Progress after the timer expires](VOID-84-LateRod.png)

![Personal bonus choices on Hard](VOID-84-Extra.png)

## Design

The two pages use separate seeded draws. The first three items stay the same whether you beat the timer or miss it. The bonus page always offers a stat upgrade and equipment. Its remaining slot offers more equipment or an unowned relic. The same item cannot repeat across pages, even with different rolls. Medium and Hard keep their featured equipment tier on both pages. Only one claim grants insight.

The host checks the objective result, room, distance to the cache and previous claims before granting a bonus item. The lobby version advances to 17. Existing expeditions with a stored itinerary get the new bonus rules. Linear saves keep their earlier schedules and rules. Checkpoints still restore the last saved state. A disconnect during a fight can replay the room.

The timer varies by objective. It measures time after the first successful action, so the squad can scout or plan a handoff before starting.

| Destination | Standard objective | Alternate objective |
| --- | ---: | ---: |
| Earth | 10 s | 24 s |
| Luna | 10 s | 19 s |
| Mars | 37 s | 34 s |
| Deimos | 19 s | 22 s |
| Europa | 18 s | 21 s |
| Io | 19 s | 19 s |
| Asteroid Belt | 19 s | 16 s |
| Titan | 25 s | 25 s |
| Neptune | 18 s | 22 s |
| Outer Ruins | 11 s | 17 s |

## Windows verification

UE 5.7.4 Win64 Development, gameplay commit `982ef02`. The editor and staged game each finished verification with zero errors.

| Check | Result |
| --- | --- |
| Generated routes | 16 itineraries, 96 saves and ten destinations. Legacy routes loaded and mismatches were rejected. |
| Risk and rewards | 180 previews, 1,440 formations, 3,072 primary drafts and 1,008 bonus drafts, including 336 Hard bonus drafts. |
| Objectives | 132 mission cases. Four isolated replays exercised on-time and late finishes, hidden and available tabs, stale requests, invalid slots, input switching and final kit comparison. |
| Solo and two-player loopback | 60 milestones per role across six stops on each of two seeds. Host and guest alternated pages while requesting the same slot. One claim and one insight payout per pilot per objective. Duplicate requests had no effect. |

The isolated objective replays suppress enemy waves, place the pilot near the targets and force the two timeouts. The loopback suite accelerates combat for reproducibility. It cannot establish performance on a physical LAN.

## Live combat

The automated Mender used a Pulse rifle, spent insight and attempted last-second dodges. The pilot scored both pages against the same build priorities and kept the original pick on ties. It favors survival and rifle upgrades. It rarely changes weapons, so these results cannot predict which items people will choose.

On Hard seed 483404, both the original-page control and the pilot allowed to compare both pages took 1,410 simulated seconds to clear 36 rooms. Both pilots chose the same items. The previous build needed 1,600 seconds. The Neptune room alone went from 207 seconds and 1,109 shots to 31 seconds and 190 shots. The pilot missed the bonus and kept the charged rods. This comparison isolates the pacing improvement from any advantage of collecting a bonus item.

The table uses the sum of logged room times, excluding actual time a player might spend shopping or discussing the gate. Boss time includes the other combat in those rooms. Damage is accumulated across the run and can exceed maximum HP due to healing. Salvage is gross income before spending.

| Seed | Difficulty | Combat | Boss rooms | Damage taken | Salvage | Bonuses earned | Bonus picks |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 483404 | Easy | 16m 15s | 6m 35s | 334 | 2,418 | 4 | 1 |
| 483404 | Medium | 18m 41s | 8m 49s | 220 | 3,415 | 5 | 2 |
| 483404 | Hard | 23m 30s | 10m 10s | 547 | 4,224 | 1 | 0 |
| 100004 | Hard | 24m 07s | 10m 53s | 237 | 4,188 | 1 | 0 |
| 483417 | Hard | 28m 44s | 13m 14s | 1,396 | 4,190 | 2 | 0 |

All six pilots extracted, including the control. The three Hard routes covered all ten destinations. On seed 483417, the pilot earned both the Asteroid Belt and Neptune bonuses, completing those rooms in 31 and 26 seconds respectively.

On the same itinerary, combat time, boss time and income rose at each tier. The Medium pilot took less damage than Easy. On Hard the damage varied substantially across the three routes. The pilot earned four of 18 possible bonuses across those Hard routes and kept a standard choice each time. Compare a wider range of player builds and objective completion rates before changing those windows. These runs measure one automated strategy and leave human difficulty, shopping time and squad coordination open for playtesting.

### Opening destination

A separate set of six-room runs used the same basic pilot on each risk without the investment and dodge policies above. This keeps late-run mastery choices out of the comparison. All six extracted after the second boss.

| Landing | Risk | Combat | Damage taken | Salvage | XP |
| --- | --- | ---: | ---: | ---: | ---: |
| Earth 483404 | Easy | 2m 43s | 82 | 313 | 448 |
| Earth 483404 | Medium | 3m 17s | 121 | 415 | 538 |
| Earth 483404 | Hard | 4m 30s | 238 | 638 | 673 |
| Luna 100004 | Easy | 2m 28s | 136 | 313 | 448 |
| Luna 100004 | Medium | 3m 16s | 229 | 415 | 538 |
| Luna 100004 | Hard | 4m 46s | 535 | 602 | 673 |

The opening runs show increasing pressure and rewards on both landings. These are individual samples. Use multiple seeds, operators and player counts to check the same pattern in play.

## Other checks

Two accelerated campaign seeds covered eight route playthroughs over 288 rooms and 424 checkpoint reloads. These tests bypass combat. The two-player squad suite and seven rejoin sessions with 21 local processes passed. Route input passed and the chart suite captured 138 frames. The bonus replays produced ten frames each at 1440 × 810 and 1920 × 810. Review included the risk gate, keyboard and controller tabs, running timer and expired objective. The dodge suite passed with 15 frames.

### Repeat the checks

From PowerShell 7 with the Win64 Development package in `Play/Windows`, run the following on disposable profiles.

~~~powershell
./Tools/Verify.ps1 -Packaged
./Tools/TestBonus.ps1 -Packaged -Capture
./Tools/TestBonus.ps1 -Packaged -Capture -Width 1920 -Height 810
./Tools/TestPlanets.ps1 -Packaged
./Tools/TestPlanets.ps1 -Packaged -Seed 483417
./Tools/TestCampaign.ps1 -Packaged -Seed 481537
./Tools/TestCampaign.ps1 -Packaged -Seed 100004
./Tools/TestSquad.ps1
./Tools/TestRejoin.ps1
./Tools/TestRouteChart.ps1 -Capture
./Tools/TestEvade.ps1 -Packaged -Capture
./Tools/TestRisk.ps1 -Seed 483404
./Tools/TestRisk.ps1 -Seed 100004
./Tools/TestDeepRun.ps1 -Packaged -Seed 483404 -Risk Hard -Invest -Counter
foreach ($Risk in 'Easy','Medium','Hard') {
    ./Tools/TestDeepRun.ps1 -Packaged -Seed 483404 -Risk $Risk -Invest -Counter -Bonus
}
./Tools/TestDeepRun.ps1 -Packaged -Seed 100004 -Risk Hard -Invest -Counter -Bonus
./Tools/TestDeepRun.ps1 -Packaged -Seed 483417 -Risk Hard -Invest -Counter -Bonus
~~~

## Windows archive

All 430 checked source, project, configuration, tool and audio inputs matched the tested checkout. The build reused cooked content unchanged from VOID-83. The 54-file archive was extracted into a new folder. The included launcher completed verification with zero errors on a disposable profile.

- Archive size is 352,783,170 bytes.
- SHA-256 is `8938E7722073BCFBA59B8E760649F502E2D13EDDC7A22D3CA8DE12B1B7CD76C7`.
