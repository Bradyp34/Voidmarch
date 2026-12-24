# VOID-71 · Gun traits

## Start with the two Echo trials

Launch **Echo trials.cmd** and choose Vanguard on Earth. Clear the first room and take your reward. Press **E** at the floating crystal by the exit. The [trial cards](VOID-71-Trials.png) put the steps and their buttons first. The effect under **Reward** is what you earn.

| Trial | Start the timer | Finish before time runs out |
| --- | --- | --- |
| Backblast | Press **Q** to throw your Shatter grenade. The grenade can miss. | Within 8 seconds of the throw, land three separate melee hits with **F**. |
| Clock Thief | Shoot an enemy in the eye. | Within 7 seconds of that shot, land two melee hits with **F**, then dash on the ground with **Left Alt**. |

Start in the next room after you leave the landing area. The [tracker](VOID-70-Swing.png) shows your next input and how much time you have left. The hits can land on one enemy or several. One swing counts once. No kills are needed for the steps. If the timer runs out, repeat step one during the same fight. Finish the steps and then clear the room to collect your power. For your own bindings and progress, open **Inventory → Echoes**.

## Find a gun and try its effect

1. Read the colored rule on the gun at your [first cache](VOID-71-Cache.png). You can also check [fabricator stock](VOID-71-Stock.png) or [a dropped gun](VOID-71-Field.png) before choosing. A trait comes with the model. Level and rolled stats still vary between copies.
2. Track the hits above your ammo. One direct shot can light one segment, even when several pellets land. Splash damage and ongoing poison or fire damage do not charge the next effect. Fully charging the meter triggers the effect automatically. Open [Inventory](VOID-71-Kit.png) to read the rule again.
3. Try **Weapon range.cmd**. Pick **Weapon range** and use the wheel, arrow keys or D-pad left and right to cycle guns. Toggle **Inventory** (default **I** or **D-pad up**) to compare a shot with the trait off and on. Toggling restores the targets, refills the magazine and resets the counters. **Use** returns you to the firing line. The range has its own disposable profile.
4. With a **Pulse rifle**, aim at the center of the group on the right. Compare damage after five hits with the trait off and on. Try a **Railcaster** eye shot on the center target. With **Parallax**, hit left, center, then left again. With **Moonshot DMR**, dash and then land two eye shots to make your dash ready again.

## Gun guide

Starting guns stay plain. Guns with rolled stats found in an expedition have the following traits. Damage numbers are base values. Shields, armor and elemental bonuses change the final amount. A magazine can refill only to its current capacity.

| Range | Gun | Trait | How it works |
| ---: | --- | --- | --- |
| 1 | Pulse rifle | Shockwave | 5 hits blast nearby enemies for 65 damage. |
| 2 | Splitbarrel | Backdraft | Land 2 hits within 9 m to blast foes for 90 fire damage. |
| 3 | Railcaster | Lightning rod | Eye shots deal 90 damage to 2 other enemies. |
| 4 | Spore needler | Briar | 4 hits on one foe pin it for 1.5 s and deal 50 damage. |
| 5 | Rift beam | Singularity | 8 hits on one enemy pull its neighbors in for 45 damage. |
| 6 | Cinderburst | Blast door | 2 direct hits push enemies away and deal 100 fire damage. |
| 7 | Arc Splitter | Live wire | Land 2 hip-fire hits to shock 3 other foes for 85 damage. |
| 8 | Frostline lance | Deep freeze | 2 aimed hits freeze the target for 1.6 s. |
| 9 | Hailstorm | Cold front | Land 5 hits while moving to freeze nearby foes for 1 s. |
| 10 | Lodestar | Gravity hook | Hits at 10 m or more pull enemies in for 55 damage. |
| 11 | Frostbite | Ice breaker | 2 hits within 9 m freeze the group for 1.5 s. |
| 12 | Mireburst | Bog trap | 2 hits pin nearby foes for 1 s and deal 55 toxin damage. |
| 13 | Parallax | Crossfire | Switch targets with each of 3 hits for 100 extra damage. |
| 14 | Moonshot DMR | Second wind | 2 eye shots restore 4 rounds and reset your dash. |
| 15 | Cobalt Arc | Relay arc | Land 6 hits to shock 3 other foes for 60 damage. |
| 16 | Magnetar | Undertow | Land 4 hip-fire hits to pull foes in for 50 damage. |
| 17 | Stormcell | Skyfall | Land a hit midair to blast foes for 110 shock damage. |
| 18 | Aurora | Permafrost | 4 aimed hits pin nearby enemies in place for 1.4 s. |
| 19 | Axiom Saw | Pile driver | 10 hits on one enemy push it back and deal 160 damage. |
| 20 | Venom SMG | Adrenaline | 6 hits within 9 m give 6 rounds and cut dash cooldown 1 s. |
| 21 | Glassvine | Nightshade | 2 eye shots deal 75 toxin damage to 3 other enemies. |
| 22 | Slagburst | Hot streak | 4 moving hits add 3 rounds and cut ability cooldown 2 s. |
| 23 | Quakecoil | Fault breaker | Hits within 9 m push enemies back and deal 65 damage. |
| 24 | Storm railcaster | Thunderbolt | 2 hits at 10 m or more deal 250 extra shock damage. |

Each player builds charge independently. Missing a shot keeps your progress. For **Parallax**, hitting the same enemy twice in a row starts a new sequence with that hit. For **Spore needler**, **Rift beam** and **Axiom Saw**, hitting a different target starts a new sequence. Swapping guns, going down or entering another room clears progress. A teammate can see the effect and benefit from it without seeing your counter.

A pin stops movement. A freeze also interrupts the enemy. Enemies briefly resist repeated control. Bosses resist pushes and pulls, and break out of pins and freezes four times as fast. Cover blocks effects on nearby enemies.

## Verification

Windows Development, Unreal Engine 5.7.4. The editor and packaged verification both finished with zero errors. The Windows build used the previous cook because game content was unchanged. The rebuild compiled the C++ and restaged the game.

- **Echo Vault** · Seed 100746 presented Backblast and Clock Thief at the first Earth vault for Vanguard. The replay waited for the grenade to leave the hand, verified the next prompt, then completed both trials with actual combat actions. The input and route review produced 100 frames, including keyboard and controller layouts.
- **Range** · Verified 24 distinct triggers with live firing, 244 checks on combat behavior and 163 checks on the effects. Five shots at the center target dealt 212 total damage without the trait. [Shockwave](VOID-71-Pulse.png) added 65 damage each to two targets for a total of 342. The captured shotgun volley combined eight pellets into one figure of 132.8. The fresh ZIP run combined nine into 149.4. Tested a [pull](VOID-71-Pull.png), a [close-range freeze](VOID-71-Freeze.png), a midair hit, moving shots and ammo restoration. The range did not write a campaign save.
- **Squad** · A host and guest ran in separate processes on one PC. The captain held one hit while the guest fired six shots. Only the captain saw that first hit. Both saw one burst on the guest's fifth hit and the same 65 damage on a nearby enemy. Swapping after the sixth hit left no stored charge.
- **Regression** · A fast campaign covered 216 rooms on three routes. Three 12-stop replays covered hunts, seed 100746 and the Overload plus Delay combination. The surge practice checks, 198 impact checks and 72 handling cases passed. Loopback lobby checks admitted both public and invited private guests and rejected a guest without a valid invitation.

### Hard runs

The 30 Hz solo Mender pilot took the guaranteed first gun and kept it for the rest of Earth. Each pair used the same seed, gun, modifier and tier with the trait disabled and then enabled. The table shows off → on for changed values. [All 12 runs](VOID-71-Pairs.csv) include damage dealt and time in seconds. These are observations of a fixed strategy. Pellet spread and the pilot's decisions can still vary.

| Seed | Gun | Activations | Shots | Kills | Damage taken | Seconds | Stop reached |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 483404 | Cinderburst | 51 | 124 → 110 | 63 | 462 → 398 | 262 → 242 | 6 |
| 481537 | Aurora | 10 | 51 | 11 | 213 → 241 | 67 → 65 | 2 |
| 734129 | Lodestar | 5 | 15 → 13 | 11 | 230 → 222 | 58 → 60 | 2 |
| 100746 | Stormcell | 0 | 14 | 11 | 278 | 74 | 2 |
| 100002 | Hailstorm | 35 | 561 → 552 | 58 | 389 → 258 | 209 → 217 | 6 |
| 134690 | Cinderburst | 43 | 106 → 93 | 58 | 350 → 359 | 244 → 229 | 6 |

The pilot fired fewer shots in four pairs. Damage taken fell in three, rose in two and stayed the same in one. Stormcell requires an airborne hit and the pilot never landed one. The range confirmed that trigger while jumping. All 12 attempts ended in defeat at the same stop as the other run in their pair. These comparisons say little about a player who builds around the new effects or switches guns.

The ordinary shop pilot on seed 483404 kept its Railcaster. Repeating both builds from fresh profiles reproduced the observed difference. Both took 514 seconds to clear Earth and killed 176 foes there. VOID-70 took 465 damage on Earth and reached Mars before defeat at 21 minutes. VOID-71 took 553 damage on Earth and fell on Luna at 10 minutes 22 seconds. The first observed difference in enemy action logs was at the first Earth boss. The cause is unresolved. This comparison does not isolate a gun trait or demonstrate a general change in difficulty.

## Windows playtest

The ZIP contains 49 files, 344,383,637 bytes compressed. The SHA-256 digest is `57D3060021C57A2723F258AAC91D904D25150473A66F82B06BC89317FF1C7B50`. Use the same build for every player. The game, range and muted mixer checks passed after fresh extraction.

### Repeat the checks

Run `Tools/Verify.ps1` in the editor and again with `-Packaged`. Follow with `Tools/TestRange.ps1 -Capture -Audio`, `Tools/TestRouteChart.ps1 -Capture` and `Tools/TestSquad.ps1`. Run the scripts one at a time. Use `Tools/TestCampaign.ps1 -Packaged` alone, with `-Hunts`, with `-Echoes -Seed 100746` and with `-Echoes -Junction Overload -Conversion Delay`. Also run TestSurgePractice, TestLobbies, TestImpacts and TestHandling. Use `-Packaged` for the last two.

For the first-gun comparison use `Tools/TestWeaponTraits.ps1`, then `Tools/TestWeaponTraits.ps1 -Seeds 100746,100002,134690` in PowerShell. For the ordinary pilot use `Tools/TestVisits.ps1 -Seeds 483404` with `-BaselineGame` pointing to the previous build's inner Windows executable.

These checks use simulated input. They do not establish human difficulty, ideal run length, physical controller feel or behavior across two PCs with packet loss.
