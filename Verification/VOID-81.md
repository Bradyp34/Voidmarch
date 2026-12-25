# VOID-81 · Relic awakenings

[Playtest issue](https://bradypprivate.atlassian.net/browse/VOID-81) · [Route checks](VOID-77.md) · [Destinations](VOID-78.md)

## Try it in a run

1. Claim a relic from a cache. When the squad finishes choosing rewards, open the bag with **I** or **D-pad up**. Pick an owned relic on the Relics tab and confirm. Every passive stays active.
2. Trigger its power in the next fight. Look above the dash meter for the activation and cooldown. Check the effect from both sides of cover. Try switching in combat. The power should stay locked.
3. At the next gate, change your awakening. Check that your salvage stays the same. Try a different approach before the second boss. Does the choice affect what you do in combat?
4. On LAN, equip different relics. Check the squad view, leave from a gate, then resume together on matching builds. Verify that each player keeps their choice. A pre-update save should retain all relics and leave the new slot empty.

**Relic practice.cmd** uses a separate profile. Choose Play and use the gold globe at Mission launch. The six entries each suggest two relics to compare. You start at the depot gate with all twelve passives and the first power selected. Change to any other relic in the bag. Choose a risk for the final two rooms.

## What to try

| Relic | Awakening | How to use it |
| --- | --- | --- |
| Siphon | Blood bond | Finish an enemy near a pack. Drain up to three others to heal nearby allies and yourself. |
| Arc web | Chain storm | Shoot an eye to chain lightning through a group. |
| Spare fuse | Fire swarm | Throw a grenade or cast a spell to ignite nearby enemies. |
| Flash frost | Cold snap | Finish reloading near enemies to freeze them. Bosses thaw faster. |
| Starling | Razor wake | Dash along the ground through a line of enemies. |
| Second heart | Rebirth | Survive one lethal blow, fully heal, blast nearby enemies and protect nearby allies. This consumes the relic. |
| Reactor | Meltdown | Finish an enemy near a pack to pull survivors into a burning vortex. |
| Bounty | Gold rush | Hit a fresh enemy that can survive the first blow. Carry up to 250 salvage to strengthen the second strike. You keep the salvage. |
| Carapace | Quill burst | Survive a hit near enemies to fire spikes at them. |
| Split core | Prism fan | Shoot an eye while enemies are lined up behind the target. |
| Rewind | Afterimage | Land a melee hit to slam the area and recover three seconds of active cooldown. |
| Ion leech | Overcharge | Use your active near a group to gain a second of guard per target struck. |

## Packaged combat replay

A Vanguard faced the same group of targets for each power. These staged activations demonstrate the combat rules. They do not predict DPS or survival in a full run.

[Choose an awakening](VOID-81-Choice.png) · [Equipped in the bag](VOID-81-Bag.png)

| Power | Observed outcome |
| --- | --- |
| [Cold snap](VOID-81-ColdSnap.png) | One reload hit five targets for 90 each. |
| [Chain storm](VOID-81-ChainStorm.png) | An eye hit chained to four more targets for 95 each. The original passive also hit its secondary target. |
| [Razor wake](VOID-81-RazorWake.png) | One dash clipped two targets for 220 each. |
| [Gold rush](VOID-81-GoldRush.png) | An opening shot dealt a second hit of 285 with 185 salvage in the bag. The player kept the salvage. |

## Verification

- Win64 Development editor and packaged game both finished the baseline verifier with zero errors. The checks include 1,440 enemy formations, 3,072 reward drafts, 180 gate previews and a two-pilot checkpoint.
- All 76 relic behavior and 112 visual checks passed. The packaged combat replay recorded one activation of each power and captured 36 frames. The boss replay checked 20 bosses and 40 charge sequences.
- All seven solo practice modes passed. The six relic practice entries each allowed a free switch and carried the new selection into the following fight. No campaign saves were written.
- The squad test rejected an unowned relic and a mid-combat switch. The guest dealt 145 effect damage with Carapace. Both processes saw the same target health and only the guest saw the activation on the personal HUD. The expedition test passed across three sessions with six processes. The rejoin test passed across seven sessions with 21 processes.
- Imported real checkpoints from VOID-78 and VOID-80. Both retained their room, gear, timers, pickup and progress. Eight accelerated campaigns on seeds 481537 and 100004 covered 288 rooms and 424 reloads. Accelerated runs bypass combat.

The route input replay passed and captured 138 frames. The gate at room 4 shows the next two rooms, keeps lineups and exact loot hidden, and labels Hard with “Elite reward available.” The final boss preview retains the commitment. A six-room run using Echo trials, Overload and Delay also passed.

### Difficulty comparison

One combat pilot policy, a fresh profile for every run and the same landing seed across risks. Each row covers one six-room destination through extraction. Damage is cumulative across the fights, including health regained between hits. The pilot used its usual loadout decisions. These runs test risk balance separately from the staged awakening comparisons above.

| Landing | Risk | Duration | Damage taken | Salvage earned | XP |
| --- | --- | ---: | ---: | ---: | ---: |
| Earth · 483404 | Easy | 3m 14s | 82 | 313 | 448 |
| Earth · 483404 | Medium | 3m 56s | 121 | 415 | 538 |
| Earth · 483404 | Hard | 5m 05s | 253 | 641 | 673 |
| Luna · 100004 | Easy | 3m 07s | 136 | 313 | 448 |
| Luna · 100004 | Medium | 3m 58s | 229 | 415 | 538 |
| Luna · 100004 | Hard | 5m 24s | 484 | 605 | 673 |

The pilot extracted on all six attempts. Hard was considerably more punishing and paid more on both seeds. Two seeds cannot establish the wipe rate for human squads. Test a full run on separate PCs and compare the final boss with and without a defensive awakening. The automated checks use local networking and muted audio. Check the mix and effect visibility during a busy fight with friends.

## Windows build

The bundle matched all 394 checked inputs and contains 53 files. The extracted executable passed the verifier with seed 483404 in a new profile. ZIP SHA-256 `C9702DCAC0B5A1DE8BF1A13C6B1724A14AFEB3A564B2F5842A78AC1E36B1373E`.

## Repeat the checks

Use PowerShell at the root of a development checkout with a Win64 Development game in `Play/Windows`. The two upgrade commands also require the indicated earlier builds.

```powershell
.\Tools\Verify.ps1
.\Tools\Verify.ps1 -Packaged
.\Tools\TestAwaken.ps1 -Packaged -Capture
.\Tools\TestRuptures.ps1 -Packaged -Capture
.\Tools\TestSquad.ps1
.\Tools\TestExpedition.ps1
.\Tools\TestRejoin.ps1
.\Tools\TestSurgePractice.ps1
.\Tools\TestCheckpointUpgrade.ps1 -BeforeEvolutions -LegacyExe '.\Play\VOID-78\Voidmarch\Voidmarch\Binaries\Win64\Voidmarch.exe'
.\Tools\TestCheckpointUpgrade.ps1 -BeforeAwakening -LegacyExe '.\Play\VOID-80\Voidmarch\Voidmarch\Binaries\Win64\Voidmarch.exe'
.\Tools\TestCampaign.ps1 -Packaged -Seed 481537
.\Tools\TestCampaign.ps1 -Packaged -Seed 100004
.\Tools\TestCampaign.ps1 -Packaged -Echoes -Junction Overload -Conversion Delay
.\Tools\TestRisk.ps1 -Seed 483404
.\Tools\TestRisk.ps1 -Seed 100004
.\Tools\TestRouteChart.ps1 -Capture
```
