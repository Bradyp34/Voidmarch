# VOID-79 · Class path evolutions

[Issue](https://bradypprivate.atlassian.net/browse/VOID-79) · [Difficulty and pacing](VOID-77.md) · [Destination atlas](VOID-78.md)

## Try both versions of a move

Open **Class practice.cmd**, choose **Play** and pick **Vanguard**. At the gold globe, the first two options are your base paths. The other four let you try both evolutions of each path at full power. Practice uses a separate profile and caps the active ability cooldown at seven seconds.

Pick **Battering ram**. Move off the landing pad, activate Breach pulse with **V** and land a melee attack with **F** within six seconds. Try lining up enemies in a corridor. Then try **Lockdown** with the same inputs against a group. The first attack pierces enemies behind your target. The second roots nearby enemies at the point of impact. The original Ramjet knockback and damage still happen.

| Operator and path | After your active, within six seconds | One option | Other option |
| --- | --- | --- | --- |
| Vanguard · Retort | Finish a reload | Static tax hits shields twice as hard | Shield relay guards nearby pilots and refills their magazines |
| Mender · Triage | Dash on the ground | Inoculation poisons a group and shortens your ordnance cooldown per hit | Rally cry heals nearby pilots and speeds them up |
| Strider · Crosswind | Use a grenade or spell | Sky strike hits the farthest target in range | Gust ride restores your dash and stamina and boosts movement speed |

![Lockdown on a Vanguard melee strike](VOID-79-Lockdown.png)

![Mender triggering Rally cry on a dash](VOID-79-Rally.png)

## Try an expedition

1. Start **Voidmarch.exe** on the same build as your squad. Pick **Start expedition** at the globe. The game rolls your destination. Choose a difficulty after rooms 1 and 4. You can see the reward tier before travelling. The item and enemy mix stay hidden.
2. Defeat the boss in room 3. Take one of the two class paths to get a passive and a follow-up move. You can also take the other reward and decide at a later boss.
3. Defeat the boss in room 6. Compare both evolutions with the equipment offer. On Hard an elite item still has a place in the cache. The evolution you choose adds an effect to the same move and stays with your character for this expedition.
4. Push to the next destination. At the next boss, check the current and final effects side by side. Rank 3 boosts your evolution and your passive. Check **Kit** and **Squad** before and after continuing a saved run. Two players can take opposite evolutions on the same operator.

![The rank 2 choice at the end of Earth](VOID-79-Fork.png)

![Kit showing the selected move](VOID-79-Kit.png)

![The rank 3 upgrade on Mars](VOID-79-Mastery.png)

## Save and multiplayer behavior

- Each of 14 operators has two paths. Each path has two mutually exclusive evolutions, for 56 choices in all. The host resolves gameplay. The follow-up cue carries the selected effect and rank, so an observer can see the right move even when inventory updates arrive later.
- The checkpoint stores the choice per pilot. Earlier paths retain their rank. An older rank 2 path can choose an evolution when taking rank 3. A path already at rank 3 keeps its existing move for the rest of that expedition.
- Everyone should use this build for LAN. Back up any existing profile you want to open in an earlier version before saving with this one.

## Verification

### Live difficulty comparison

The automated pilot started with the same loadout and used the same gear policy on each landing. It took the same risk at both gates and extracted after room 6 in all six runs. Each row includes the initial landing. Salvage is total earned before spending. The route changes terrain, opponents and drops, so the results reflect the whole route.

| Landing and seed | Risk | Run clock | Damage taken | Salvage | XP | Points |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Earth 483404 | Easy | 3m 15s | 136 | 313 | 448 | 10 |
| Earth 483404 | Medium | 3m 59s | 146 | 415 | 538 | 11 |
| Earth 483404 | Hard | 4m 55s | 199 | 638 | 673 | 12 |
| Luna 100004 | Easy | 3m 09s | 162 | 313 | 448 | 10 |
| Luna 100004 | Medium | 4m 06s | 251 | 415 | 538 | 11 |
| Luna 100004 | Hard | 5m 28s | 509 | 605 | 673 | 12 |

Earth’s Medium route took 44 seconds longer than Easy but dealt only 10 more damage. Luna’s Hard route dealt over three times as much damage as Easy. These are two seeds. During playtesting, watch for how often Hard forces a change of position or an emergency heal and whether the elite item is worth the risk.

### Windows Development checks

- The editor and packaged verification suites passed. They checked 84 boss hands, 168 upgrades, 465 combat assertions and 224 effect casts across both motion settings. The largest evolution used 94 quads. A separate input replay picked two upgrades, fired eight moves and produced 15 frames at 1440 × 810.
- The difficulty tests passed for 1,440 formations and 3,072 reward hands, including 960 elite offers. The family checks covered 30 local enemies, 20 bosses and 10 distinct family attacks. The route input and capture suite produced 138 frames.
- Two seeds ran four accelerated routes each. The 288 rooms included 96 boss encounters and 424 checkpoint reloads. The accelerated test skips combat. Live combat separately covered Earth with an Echo trial, Overload and Aftershock, plus a six-room Luna clear.
- A two-player loopback session confirmed the guest’s rank 3 Crosswind evolution triggered once and left the host’s path intact. Seven rejoin sessions used 21 processes on the same PC. Checkpoints created by VOID-77 and VOID-78 both resumed, including a legacy rank 2 path. All five practice modes passed in disposable profiles and wrote no saves.
- The full multiplayer and campaign suite ran before the last visual-only change, which makes dash effects smaller for the caster. The editor, Windows verification, eight-move replay and difficulty comparisons ran on the final revision. Separate-PC play and human balance feedback are still pending.

The extracted copy also passed verification on seed 483404. The ZIP contains 51 files built from gameplay revision `76cf831`. SHA-256 `8301C9DE09DD1E340D7CCB820CCC5D2526E0F81A1B4BA640413700C258C2E561`.

## Repeat the checks

Use a Win64 Development build staged under `Play/Windows`. Run these commands from the project root in PowerShell.

```powershell
.\Tools\Verify.ps1 -Packaged
.\Tools\TestRisk.ps1 -Seed 483404
.\Tools\TestRisk.ps1 -Seed 100004
.\Tools\TestEvolutions.ps1 -Packaged -Capture
.\Tools\TestCampaign.ps1 -Packaged -Seed 481537
.\Tools\TestCampaign.ps1 -Packaged -Seed 100004
.\Tools\TestCampaign.ps1 -Packaged -Echoes -Junction Overload -Conversion Delay
.\Tools\TestCampaign.ps1 -Packaged -Combat -Seed 100004
.\Tools\TestSquad.ps1
.\Tools\TestRejoin.ps1
.\Tools\TestSurgePractice.ps1
.\Tools\TestRouteChart.ps1 -Capture
```

For migration checks, keep the earlier packages in separate folders. The test creates a disposable save with the old executable and verifies the original file is unchanged.

```powershell
.\Tools\TestCheckpointUpgrade.ps1 -BeforeEvolutions -LegacyExe '.\Play\VOID-78\Voidmarch\Voidmarch\Binaries\Win64\Voidmarch.exe'
.\Tools\TestCheckpointUpgrade.ps1 -BeforeDestinations -LegacyExe '.\Play\VOID-77\Voidmarch\Voidmarch\Binaries\Win64\Voidmarch.exe'
```
