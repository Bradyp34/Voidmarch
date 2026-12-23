# VOID-28 · Planet encounters

[Controls and deployment](../README.md#start-playing) · [Encounter rules](../README.md#planet-objectives-and-boss-attacks--void-28) · [Solo, host and guest checkpoints](VOID-28.csv)

## Try a planet in two rooms

Open **Planet tour.cmd** in the Windows distribution. Select **Play**, approach the gold globe, press **E** and choose any destination. Start in the first objective room, take a reward and go through the boss gate. The tour uses the starting kit without a first-room upgrade. It runs solo with separate settings and discards campaign progress on exit. To change planets, return to base and deploy again.

Open **Voidmarch.exe** for ordinary progression. Use matching builds for LAN. Rooms 2, 5 and 8 require both the shared objective and a clear room on Easy, Medium and Hard. The numbered combat rooms exclude depots, so boss rooms 3, 6 and 9 appear in diagnostics as stops 3, 7 and 11. Stop 12 is the final depot and extraction.

## What to look for

| Planet | Try this during the mission | Read the boss |
| --- | --- | --- |
| Earth | Let a hostile enter the seed vault circle. The red boundary and paused timer should clear when you drive it out. The six seconds can be split across visits. | **Thorn bloom** locks onto a pilot. Step into a gap between clusters. Later casts add thorns and cover more ground. |
| Luna | Shoot the gold cores in any order. Shots must reach the target. Cover and intervening enemies can block ordinary ammunition. | **Moonquake** marks a disc. Leave it or jump at impact. The jump cue appears in the last 0.55 seconds. |
| Mars | Walk into a cell and return it to the furnace. Split the two cells between pilots or make two trips. A downed or disconnected pilot's cell returns to its original spot. | **Solar flare** tests line of sight from the marked source. Take cover or crouch until it flashes. |
| Europa | Use melee at close range on the ice anchors. The prompt follows your key binding, which defaults to **F**. | **Ice ring** leaves a safe eye inside the band. Either move into it or escape beyond the rim. The eye shrinks in later phases. |
| Asteroid Belt | The timer starts at ring 1. A teammate can take the next ring. Missing the deadline resets the route without restarting combat. | **Meteor fall** has two impacts. Escape the first strike. For the next 1.75 seconds, move back into the green center or beyond the falling fragments. |
| Outer Ruins | Shoot Sun, Eye and Moon in the displayed sequence. Hitting a wrong unlit rune resets the sequence. The same seed and route reproduce the order. | **Rift cross** changes angle between casts. Leave the marked strips and stand in a diagonal gap. |

The warning shows your own exposure to the named attack. **Safe** can change when you move. Regular attacks and other enemies can still hit you. Each new cast locks its target and health phase during the warning.

| Boss health | Initial warning | Recovery after impact |
| --- | ---: | ---: |
| Above 67% | 2.85 s | 5.3 s |
| Above 34% through 67% | 2.63 s | 4.5 s |
| 34% and below | 2.41 s | 3.7 s |

## First-person review

The following frames use staged camera positions in the packaged game. Objective shots isolate the props after the wave. Boss shots hold a phase-two boss in place to show the warning. The visuals and HUD use the same code as play.

| Earth · seed vault | Luna · signal dishes |
| --- | --- |
| ![Earth vault with six-second hold progress](VOID-28-Earth.png) | ![Luna dish targets and direction indicators](VOID-28-Luna.png) |
| **Mars · solar flare** | **Europa · ice anchors** |
| ![Flare warning radiating from the marked source](VOID-28-Mars.png) | ![An ice anchor with the melee prompt](VOID-28-Europa.png) |
| **Asteroid Belt · fragments** | **Outer Ruins · rift cross** |
| ![Safe center between the incoming fragments](VOID-28-Belt.png) | ![A safe gap between the arms of the cross](VOID-28-Ruins.png) |

## Verification

Ran the Windows Development build and Unreal Engine 5.7.4 editor on one Windows PC. The Windows build reused the existing cooked assets. All changes to game visuals are implemented in C++.

| Check | Observed result |
| --- | --- |
| Editor and packaged baseline, seed 481537 | 163 checks each, zero failures. The planet tour separately launched all six destinations in room 2. |
| Objective fixtures, seed 483404 | 54 combinations of planet, objective room and route. Checked placement, spacing and instructions, plus one recovery or invalid-action case per world. |
| Boss fixtures | 54 combinations of planet, mandatory room and health phase. Tested safe and exposed positions, stable targeting across phase changes and cancellation on boss death. The Belt also checks damage from fragments. These are controlled geometry tests. |
| Solo and two-player loopback, seed 481537 | All three processes recorded the same 48 [milestones and layout IDs](VOID-28.csv). Each destination covered blocked progression after the final kill, a room-entry restore, a wipe, an objective clear with a fresh launch, three live boss warnings and extraction. |
| Full route checks, seeds 483404 and 734129 | Easy, Hard and mixed paths through all six planets on each seed. 432 stops, 318 checkpoint reloads and 36 extractions. |
| Earth combat, same two seeds | Input-driven Easy expeditions completed all twelve stops. Seed 483404 took 289 in-game seconds with 101 damage taken. Seed 734129 took 288 seconds with 109 damage taken. |
| Rendered review | Reviewed 12 screenshots at 1440 × 810, one objective and one phase-two boss per planet. The original hidden floor warning was fixed and the new captures show all six patterns. |

The network check guards the players, advances spawns and applies direct damage to enemies. It skips ordinary rooms between bosses. The host drives the objective and the guest acknowledges replicated milestones, including the warning mesh and HUD hint. Fast campaign checks also move the pilot, accelerate waves and kill enemies directly. Shooting and melee objectives use the gameplay hit paths. Only the separate Earth combat checks run normal encounters from input through extraction.

## Reproduce the checks

From the project root, build and package using the [Windows instructions](../README.md#package-and-verify). Run these in PowerShell 7.

~~~powershell
.\Tools\Verify.ps1
.\Tools\Verify.ps1 -Packaged
.\Tools\TestPlanets.ps1 -Packaged -Seed 481537
foreach ($Seed in 483404,734129) {
    .\Tools\TestCampaign.ps1 -Packaged -Seed $Seed
    .\Tools\TestCampaign.ps1 -Packaged -Combat -Seed $Seed
}
~~~

Use the packaged executable with `-game -VMVerify -VMPlanetTour -VMSeed=481537 -UseFixedTimeStep -FPS=60 -nullrhi -nosound` to check all six tour deployments. For the twelve review frames, run it with `-game -VMVerify -VMSeed=481537 -UseFixedTimeStep -FPS=60 -RenderOffscreen -ForceRes -windowed -ResX=1440 -ResY=810 -VMPictures -VMPlanetPictures`. Look in `Voidmarch/Saved/Review` inside the package for filenames starting with `28-`.

## Remaining playtest questions

Can you tell which way to move while aiming? Is the Belt still readable on sloped ground, and can you complete the route during a wave? On Mars, can an escort find the return path? If a warning looks wrong, record the planet, seed from **Tab**, room, route, boss phase and which pilot was hosting. Real network latency, four independent PCs and full-length player-driven balance across all planets remain unverified.
