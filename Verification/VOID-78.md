# VOID-78 · Destination atlas

## Playtest

1. Use the same Windows Development build on every PC. At the gold globe in the base, press **E** and choose **Start expedition**. The other rows preview possible destinations. The game chooses the route for the squad.
2. Watch where you land. Earth and Luna are both possible at the first stop. Check that your jump feels lighter on Luna. At the first gate, choose a risk for rooms 2–4. The chart should leave the exact encounter and reward a surprise.
3. Complete the objective, beat the first boss in room 3 and use the depot in room 4. Choose your risk for rooms 5 and 6. Check that the last boss has a different attack pattern.
4. At the ship, check the next destination and the points at risk. Push to keep your build or extract to bank your bonus. Stops 1–3 are open immediately. Clearing stops 3, 4 and 5 opens the next stop.
5. Return to base mid-run and choose **Continue expedition**. Your route should stay the same. Compare the atlas with another player’s atlas after returning to base. Each player tracks visits and first clears separately and earns two points on their own first clear of each destination.

![New expedition and the destination atlas](VOID-78-Atlas.png)

![Resuming a saved route](VOID-78-Continue.png)

![The next destination at the ship](VOID-78-Departure.png)

![Hard offers an elite reward on Deimos without naming the enemies or the item](VOID-78-Risk.png)

## What changes between runs

The first four stops each have two options. Neptune and the Outer Ruins finish all 16 routes. A full run stays at six stops of six rooms each. Encounters use the destination for art, music, movement, local enemy families, objectives and boss attacks. Difficulty and rewards scale with journey depth and the route you take.

| Stop | Possibilities | Local rules to try |
| --- | --- | --- |
| 1 | Earth or Luna | Keep enemies off the relay pads or shoot the lunar dishes. |
| 2 | Mars or Deimos | Deliver power cells or jump through low-gravity wells. |
| 3 | Europa or Io | Break ice anchors or prime vents and get everyone clear. |
| 4 | Asteroid Belt or Titan | Run the refinery course or bring samples to the purifier. |
| 5 | Neptune | Shoot the lightning rods before the circuit resets. |
| 6 | Outer Ruins | Complete the rune sequence and survive the last pair of bosses. |

Each destination has three local enemies and two bosses. The creatures share three animation rigs. Each family uses its own silhouettes, colors and attacks. The four new destinations have original instrumental loops made with Sound. The game switches to the existing boss cues during guardian and finale fights.

![Deimos skyline](VOID-78-Deimos.png)

![A boss encounter on Io](VOID-78-Io.png)

![Titan skyline](VOID-78-Titan.png)

![Landing at a Neptune station](VOID-78-Neptune.png)

## Compatibility

New expeditions store their entire itinerary at launch. Visit formats 0–6 retain their linear routes and original schedules. The profile envelope advances to version 5. Existing clear flags also count as discoveries on the corresponding original destinations. All squad members need the same network build. The six original practice destinations remain selectable in isolated training modes.

## Reproduction

Run these checks from a Windows Development checkout after packaging. The two seeds cover opposite branches. The campaign sweep advances encounters automatically. Combat mode plays the opening destination with live spawns and damage.

```powershell
.\Tools\Verify.ps1 -Packaged
foreach ($Seed in 481537,100004) {
    .\Tools\TestPlanets.ps1 -Packaged -Seed $Seed
    .\Tools\TestCampaign.ps1 -Packaged -Seed $Seed
}
.\Tools\TestCampaign.ps1 -Packaged -Combat -Seed 100004
.\Tools\TestExpedition.ps1
.\Tools\TestRejoin.ps1
.\Tools\TestCheckpointUpgrade.ps1 -BeforeDestinations -LegacyExe '.\Play\VOID-77\Voidmarch\Voidmarch\Binaries\Win64\Voidmarch.exe'
.\Tools\TestRouteChart.ps1 -Capture
.\Tools\TestDestinations.ps1
.\Tools\TestScore.ps1
```

## Results on Windows Development

- Both the editor and packaged verification runs completed with zero errors. The map sweep produced 2,448 unique, connected layouts. The sweep includes distinct legacy and current inputs. The arena suite passed 282 checks and the objective suite passed 132.
- The encounter tests covered 1,440 difficulty formations and 2,304 family cases. They checked 30 local enemies, 20 bosses and 10 family attacks. The tests measure mechanical differences. They do not establish how challenging Hard feels to a human squad.
- All 16 itineraries survived a save and reload at each of six depths. Incorrect itineraries were rejected. A checkpoint generated with the previous VOID-77 package resumed on Luna and preserved its encounter, gate, kit, timers, floor pickup and progress.
- The offscreen tests captured 40 destination views and 138 interface and encounter views. The two skyline views above deliberately use the same arena plan and camera for comparison.
- The editor import reported a missing decoder in the sound-disabled commandlet. The Windows cook completed with zero warnings or errors. All 13 stereo assets loaded across 144 scene checks. The packaged mixer recorded 19 scenes at 48 kHz stereo with a peak of 0.219, including the four new cues, both boss tracks, muting and menu attenuation. The new transitions were also checked by ear.

- Fast sweeps on 481537 and 100004 completed four paths apiece, covering 288 rooms and 424 checkpoint restores. The live combat pilot cleared Earth on 483404 and Luna on 100004. An initial overlapping render and campaign run tripped the test harness’s free memory guard. All affected cases passed when run separately with that guard intact.
- Each of the two opposite seeds passed all 54 planet checks in solo play, on a listen server and on a guest. Together the two itineraries include all ten destinations.

- Three loopback sessions covered pushing, wiping and extracting. Seven rejoin sessions across 21 processes checked player identity and equipment, reversed arrival order, cancellations, subset resumes and rejected participants. These are same-PC tests. A separate-machine squad playtest is still outstanding.
- The extracted 51-file Windows package passed verification on seed 483404 with zero errors. ZIP SHA-256 `080ddc5c454cbae698eb46a813262c9a07b46475de30c4c215343bc532de68d8`.
