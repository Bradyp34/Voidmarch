# VOID-80 · Interrupting a boss

[Issue](https://bradypprivate.atlassian.net/browse/VOID-80) · [Difficulty and rewards](VOID-77.md) · [Automatic destinations](VOID-78.md) · [Class path evolutions](VOID-79.md)

## Try the new fights

Open **Boss practice.cmd**, choose **Play** and go to the gold globe at **Mission launch**. Pick a stop. You get one opponent on Medium, with no reinforcements. Practice has its own profile, separate from the campaign. The game rolls the destination and opponent. The boss has 5,000 health so you can learn both attacks with a starting gun.

In a new expedition the squad lands on Earth or Luna. Choose your first difficulty after room 1. This covers the objective, the first boss and the depot. Make a second choice after the depot for the assault and the final boss. The chart shows how long the choice lasts and what tier of reward is available. Open the cache to see what you earned. Finish room 6 to extract or continue to the next stop. Old checkpoints keep their original route and room schedule.

[See a route choice after the depot](VOID-80-Gate.png)

### Try both responses

- **Interrupt the first attack.** When the eye lights up and the gold segments appear below the health bar, aim with the right mouse button and fire into the eye. The squad shares that meter. A melee hit removes two segments. Empty it before the timer runs out to cancel the attack and deal 35% extra damage for 2.4 seconds.
- **Dodge the second attack.** Look for the gaps between the marked areas. Dash out with **Left Alt** and watch for the next wave. The boss aims at where a player stood when the attack began. It cannot steer the attack after that. An attack can only hit each player once, even where zones overlap.

| Route | Segments when solo | First charge | Second charge |
| --- | ---: | ---: | ---: |
| Easy | 2 | 3.4 s | 3.2 s |
| Medium | 3 | 2.9 s | 2.7 s |
| Hard | 4 | 2.4 s | 2.2 s |

Each additional living player adds one segment when the charge starts. A direct eye shot removes one segment, or two with weapons whose base firing interval is at least 0.38 seconds. Pellets from one shot count together. Secondary damage and damage over time don’t remove segments. Shots to the body still deal 55% damage while the boss charges.

Bosses can start these attacks at 67% and 34% health, after finishing any attack already in motion. The second pattern covers more ground. A strong build can skip a phase or finish the boss before it attacks. The arena finishes warnings it already showed and waits to start another during a charge or stagger.

## What to look for with friends

Use this build on every PC. Test whether you can read the eye with a scope raised and see a gap to dash through when enemies are nearby. Try one run with a player focused on interrupts and another with everyone dodging. Record the landing, difficulty, time, downs and which cache rewards changed the build. Use expedition fights to judge balance. Practice omits reinforcements and sets boss health to the same value at every stop.

### Compare routes yourself

To keep the landing and starting profile consistent across three attempts, open PowerShell inside the extracted Voidmarch folder. Run this once per attempt, closing the game between attempts. The seed is fixed and each launch gets its own test directory. Start a new expedition with the same operator and choose the same risk at both gates.

```powershell
$ProfileDir = Join-Path $env:TEMP ("VMRoute-" + [guid]::NewGuid().ToString("N"))
.\Voidmarch.exe -VMSeed=483404 "-UserDir=$ProfileDir"
```

Changing risk can change terrain, enemies and gear. The comparison is for the entire route. Keep the timing of any optional junction vote consistent.

## In-game captures

These shots show selected bosses. Open the gallery if you’re comfortable seeing them before they appear in your run.

<details>
<summary>View the charge, aiming, impacts and stagger</summary>

![The first Earth boss charging while the pilot is in range](VOID-80-Charge.png)

![The second Earth boss with a clear shot through the raised sight](VOID-80-Eye.png)

![The attack pattern on Deimos](VOID-80-Deimos.png)

![Ice erupting on Europa](VOID-80-Impact.png)

![The bonus damage window on Neptune](VOID-80-Stagger.png)

</details>

## Windows playtest results

### Same landing, three risks

An automated pilot used the same starting loadout and equipment policy across all three risks. Each run took the same risk at both gates and extracted after room 6. Times are on the game clock. Salvage is earned before spending. Damage is cumulative, including damage the pilot later healed.

| Landing and seed | Risk | Time | Damage taken | Salvage | XP | Points | Attacks interrupted |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Earth 483404 | Easy | 3m 14s | 82 | 313 | 448 | 10 | 4 of 4 |
| Earth 483404 | Medium | 3m 56s | 121 | 415 | 538 | 11 | 4 of 4 |
| Earth 483404 | Hard | 5m 05s | 253 | 641 | 673 | 12 | 3 of 4 |
| Luna 100004 | Easy | 3m 07s | 136 | 313 | 448 | 10 | 4 of 4 |
| Luna 100004 | Medium | 3m 58s | 229 | 415 | 538 | 11 | 3 of 4 |
| Luna 100004 | Hard | 5m 24s | 484 | 605 | 673 | 12 | 4 of 4 |

On both landings, the Hard run paid roughly twice the salvage of Easy and dealt over three times the damage. The pilot interrupted 22 of the 24 attacks and survived every run. A player who has to spot and aim at the eye under pressure may have a different experience. Two seeds are too few to estimate how often players will win.

### Coverage and limitations

- Editor and packaged verification passed 42 combat checks, including cover, hit ownership per trigger, damage over time, one impact per pilot, phase skipping, legacy bosses and the absence of new arena hazards during a charge. The shape test compared 40 distinct ground patterns. In open terrain every pattern left at least 14 of 72 sampled dash directions clear. Walls and other enemies still matter.
- The formation test covered 1,440 groups across the three risks. The enemy roster test covered 30 regional enemies and 20 bosses. The reward test covered 3,072 sets of three choices, including 960 elite offers. The game keeps the enemy mix and individual rolls off the route chart.
- Two accelerated campaigns ran four route combinations each, covering 288 rooms and 424 checkpoint reloads. These skip fights. The six runs in the table used combat. A separate checkpoint test loaded a VOID-78 save. All six practice modes passed launch checks without writing a save.
- The two-process guest interruption replay ran on one PC. Both sides reconstructed the same six impact zones. When the guest hit the boss with a spear, both saw 209 damage attributed to the guest, no new melee damage credited to the host and 2.3917 seconds of stagger remaining after the first simulation tick. The first test had left a second spear target nearby and assumed the timer was still at its initial value. The rerun isolated the boss and accounted for the tick.
- Seven rejoin scenarios used 21 processes on the same PC. A live run also completed six rooms with an Echo, Overload and the Delay conversion. Play over a real LAN, player difficulty feedback and listening to the cues during a full squad fight are still outstanding.
- The route, save, practice and live campaign checks used `5119a5a`. The final change in `889183d` split the incoming warning around the sight and corrected the network test. Editor and packaged verification, the guest interruption, the boss replay and route input tests ran again on that revision. The boss replay took 80 frames at 1440 × 810. It staged both health thresholds, advanced the impact clock for captures, took one hit from each first attack and used a fully raised sight to cancel each second attack. The route suite captured another 138 frames.

The Windows ZIP contains 52 files. The build check matched 380 project inputs against the test checkout. The extracted executable passed verification with an isolated profile on seed 483404. SHA-256 `33C90D1F6936D477D3DCBDF7E483B43BFDDF9EDA21A022F4E6D7C9BA9E03F321`.

## Repeat the checks

Run these commands in PowerShell from a development checkout with a Win64 Development package staged in `Play/Windows`. The replays use isolated profiles.

```powershell
.\Tools\Verify.ps1
.\Tools\Verify.ps1 -Packaged
.\Tools\TestRuptures.ps1 -Packaged -Capture
.\Tools\TestSquad.ps1
.\Tools\TestSurgePractice.ps1
.\Tools\TestCheckpointUpgrade.ps1 -BeforeEvolutions -LegacyExe '.\Play\VOID-78\Voidmarch\Voidmarch\Binaries\Win64\Voidmarch.exe'
.\Tools\TestCampaign.ps1 -Packaged -Seed 481537
.\Tools\TestCampaign.ps1 -Packaged -Seed 100004
.\Tools\TestRisk.ps1 -Seed 483404
.\Tools\TestRisk.ps1 -Seed 100004
.\Tools\TestRejoin.ps1
.\Tools\TestCampaign.ps1 -Packaged -Echoes -Junction Overload -Conversion Delay
.\Tools\TestRouteChart.ps1 -Capture
```
