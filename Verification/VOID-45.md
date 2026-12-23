# VOID-45 · Hard routes, individual equipment and operator mastery

[Playtest issue](https://bradypprivate.atlassian.net/browse/VOID-45) · [Approved VOID-44 tag](https://github.com/Bradyp34/Voidmarch/tree/playtest/VOID-44) · [Player guide](../README.md)

The approved operator build is commit `c315c45` on main. The new playtest is based on it. Back up the previous Saved folder before transferring progress. Version 4 reads earlier saves and retains their original starter unlocks. The older game cannot read a profile rewritten by this build. A clean launch from the new extracted folder lets you test the fresh roster. **Planet tour.cmd** uses its own practice profile.

## Start with a choice

Vanguard brings a Pulse rifle, a Chainblade and Shatter. Mender brings a Spore needler, a Grav hammer and Mender glyph. The first two paid pilots are Strider for 3 points and Pyre for 4. Neither requires extraction or a planet clear. Every 150 XP raises account level and awards one point. Boss exits, first clears and extraction also award points.

The Archive offers two early guns, two melee weapons and two ordnance purchases for points alone. Later entries use level, planet and hidden combat requirements. A secret hints at its triggering action. Completing a feat satisfies its hidden requirement, and any remaining level, clear and point costs still apply. An operator keeps access to their signature kit even before those models enter the general drop pool.

[See the Archive and a secret hint](VOID-45-Secret.png)

## How the route changes

The chosen objective gate sets the difficulty of the objective, boss and depot raid. Entering a mandatory gate or reloading its checkpoint retains that choice. Hard raises enemy health, hit damage and attack frequency, shortens breaks between waves and favors ranged attackers. Active enemies remain capped at nine. The initial landing keeps its normal introduction.

| Solo post-boss raid | First | Second | Third |
| --- | ---: | ---: | ---: |
| Previous build | 3 | 3 | 3 |
| Earth · Easy | 6 | 9 | 11 |
| Earth · Medium | 7 | 10 | 12 |
| Earth · Hard | 10 | 14 | 17 |
| Luna · Hard | 13 | 16 | 20 |
| Mars · Hard | 16 | 19 | 23 |

These are total enemies across waves before elapsed threat. Extra players increase the budget. The new curve applies to new expeditions and resumable version 3 visits. Expeditions that began before the visit system retain their legacy budgets.

## Inspect a roll

![Cache comparison with a rooted melee weapon, a damage upgrade and a firearm](VOID-45-Cache.png)

Found equipment has a level and two rolled attributes. Each level adds 9% of base damage or healing before the rolled power multiplier. Starting gear has no random attributes. Press **I** to [check your equipped rolls](VOID-45-Gear.png). Pick up a discarded item to recover the original roll. A grenade or delayed spell already released keeps its roll if its owner changes gear.

| Attribute | Range and use |
| --- | --- |
| Power | +6–18% damage or healing |
| Radius | +12–32% area on compatible attacks |
| Root | Hold an enemy in place for 0.8–1.8 seconds. It can still attack. |
| Stun | Interrupt movement and attacks for 0.4–0.9 seconds. |
| Cooldown | 8–23% shorter ordnance cooldown |
| Firearm handling | +4–11% fire rate, +10–26% stability, +10–25% reload speed or +12–32% magazine size |

Root and stun share a recovery period. Bosses receive one quarter of the duration and six seconds of recovery. Neither stat can roll alongside the other or on Glacier, which already freezes its targets. Mender glyph rolls power and cooldown. The two values still vary independently.

For a quick comparison, open Planet tour and try **Glacier** on contact, then bank **Singularity** off a wall for a delayed pull. **Thunder lance** concentrates shock in a narrow area. **Solar eruption** deals 65% more damage across its blast if an exposed target within it is already burning.

## Operator choices

At **Operators → Abilities** equip one tactical and one passive. After finishing a Hard boss fight standing, spend 5 Archive points to unlock that operator’s alternate tactical. At level 4 each operator’s alternate passive costs 4 points. The host purchases each option once for the squad. Switching is free. The **Q** slot uses the Armory’s interchangeable grenades and spells.

![Vanguard’s two independent ability slots](VOID-45-Abilities.png)

| Operator | Alternate tactical | Alternate passive |
| --- | --- | --- |
| Vanguard | Hold fast guards the squad and replenishes magazines. | Counterfire activates overdrive when hit. |
| Mender | Siphon bloom heals the squad per enemy caught in a toxin blast. | Vital signs heals teammates on weak-point kills. |
| Strider | Snow trail chills pursuers and restores sprint energy. | Second wind boosts damage below 40% stamina. |
| Pyre | Plasma flare adds shock against burning targets. | Kiln cuts ordnance time on fire kills. |
| Catalyst | Null tide sweeps a cone and recovers ammunition per hit. | Crossfade boosts void damage against burning or chilled targets. |
| Aegis | Shield bash shoves enemies and grants guard per hit. | Bulwark guards briefly after an injury. |
| Sentinel | Rail spike pierces enemies and hits shields harder. | Feedback cuts both cooldowns on shield break. |
| Rime | Icebreaker freezes slowed enemies for double damage. | Permafrost roots slowed non-bosses on weak hits. |
| Vesper | Moonbite drains life in an aimed blast. | Eclipse boosts damage against unshielded enemies below 30% health. |
| Vector | Flame wheel burns a circle and triggers melee perks. | Blade dance grants speed on melee hits. |
| Warden | Regrowth gives extra healing and guard to injured teammates. | Pollinate slows nearby foes on toxin kills. |
| Harrier | Talon shot doubles damage against targets below 35% health. | Ambush boosts weak hits on the first round. |
| Relay | Live wire shocks enemies and reduces squad ordnance timers. | Conduit cuts squad tactical timers every fourth kill. |
| Bastion | Last salvo doubles guard and overdrive time when low on ammo. | Reserve plate reduces incoming damage while reloading. |

Alternate tacticals reuse matching cast gestures and effects from the operator library. Null tide and Shield bash show directional sweeps. The four added ordnance types have separate presentation and impact behavior.


## Evidence · Win64 Development · Unreal 5.7.4

Gameplay and verification code at `17c210a`. Screens above are unedited 1440 × 810 renders of the game with a staged profile and seeded gear (`-VMVerify -VMPictures -VMProgressReview -VMSeed=481537`). The unlocks and gear in that fixture illustrate the menus.

| Check | Observed result |
| --- | --- |
| Staged game and extracted archive | 194 baseline assertions each, zero failures. Extracted run used muted audio with the sound system enabled. |
| Equipment | 2,687 checks covering all 41 models, deterministic replay, roll validation, swaps, boss control and unlock gates. |
| Rewards | 4,032 hands across all operators. All seven categories appeared in all three positions. 2,368 hands had no gun. |
| Abilities | 98 tactical and 116 passive assertions across 14 operators. 524 ability checks, 44 impacts and 1,936 pose samples. |
| Handling and impact | 72 handling cases with 72 unobstructed weak hits and 72 blocked shots. 198 impact checks passed. |
| Pressure and route logic | 162 difficulty cases. Easy, Hard and mixed plans on seed 483404 completed 216 stops and 159 checkpoint restores. These accelerated routes validate budgets, objectives, rewards and transitions. |
| Profile upgrade | An isolated VOID-44 process wrote a version 3 suspended expedition with legacy encounter rules. VOID-45 loaded the gate, pilot, weapon, field item, timers and progress. The original fixture remained byte-identical. Version 4 tests also cover roll and ability retention and damaged save recovery. |
| Local network | A host and three guests agreed on the layout and all eight simultaneous cast signals, including the four new ordnance types, with motion enabled and disabled. Two-player tests covered sights, distinct choices, crew restore, finishes, rejoin and wipe. |
| Planet tour | 84 access checks passed, including both alternate ability slots. |

### Combat sample

The same automated Mender used a starter Pulse rifle and Mender glyph. The pilot fired through normal combat and took damage. The combat policy favors upgrades, keeps the starting equipment and does not represent a human optimizing a build. Hard is a diagnostic run that reports a wipe separately from a test error.

| Seed | Earth gates | Outcome | Kills |
| ---: | --- | --- | ---: |
| 483404 | Easy | Extracted in 396 simulation seconds, 422 damage taken | 111 |
| 483404 | Hard | Wiped at stop 11, final boss encounter | 144 |
| 481537 | Hard | Extracted in 550 simulation seconds, 1,428 damage taken | 177 |
| 483405 | Hard | Wiped at stop 10, third objective | 120 |

The sample shows that a late Earth wipe is possible. It cannot estimate a player win rate. Play through Luna and Mars with rolled gear, note the lowest HP in each sector and record where a build starts to outpace incoming damage. Separate-PC latency, human co-op balance and Shipping remain unverified.

### Reproduce

Use PowerShell in a packaged source checkout. Run campaign tests one at a time so the memory guard can reserve the next room.

```powershell
.\Tools\Verify.ps1 -Packaged
.\Tools\TestCampaign.ps1 -Packaged -Seed 483404
.\Tools\TestCampaign.ps1 -Packaged -Combat -Seed 483404
.\Tools\TestCheckpointUpgrade.ps1 -VersionThree -LegacyExe '.\Play\VOID-44\Voidmarch\Voidmarch\Binaries\Win64\Voidmarch.exe'
.\Tools\TestAbilities.ps1 -Packaged
.\Tools\TestAbilities.ps1 -Squad
.\Tools\TestHandling.ps1 -Packaged
.\Tools\TestImpacts.ps1 -Packaged
.\Tools\TestFinishes.ps1 -Packaged
.\Tools\TestSquad.ps1
```

For the Hard diagnostic use the packaged game with `-game -unattended -nullrhi -nosound -UseFixedTimeStep -FPS=60 -VMVerify -VMCampaign -VMCampaignCombat -VMHardProbe -VMSeed=483404`. Look for `VM HARD PROBE wipe` or `VM CAMPAIGN EXTRACT` in the log. A test error logs `VM CAMPAIGN FAIL`.

The local ZIP contains 42 files, 325,158,765 bytes. The extracted executable matched the built executable. The archive contains no logs, debug symbols, saves or profile settings.

SHA-256 `755ab85ca01f11e175332787c02e5c12d02810bc5bc6e9066f00a6366f9ab563`
