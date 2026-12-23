# VOID-36 · Class paths, mixed rewards and difficulty

[Play instructions](../README.md#start-playing) · [Reward code](../Source/Voidmarch/VMReward.cpp) · [Class effects](../Source/Voidmarch/VMTalents.cpp) · [Earlier combat results](VOID-26.md)

## Two ways to play Pyre

Start a fresh expedition with **Pyre** and the **Splitbarrel**. The default attack and **Ember** both deal heat damage. After the first boss, the chest offers two paths plus one other reward. Take **Flashpoint** and aim for the weakest enemy in a group. Its death can set off a blast that hits the others. In another run, choose **Bellows**, apply a burn with Ember, then fire at the burning target. Compare the two approaches on packs and bosses.

![Boss chest with a choice of class paths](VOID-36-Path.png)

Bosses appear at stops **3, 7 and 11** on each planet. Skipping the two paths keeps both available next time. Picking one commits your operator for the run. Subsequent boss chests offer its next rank until you reach III. You can still choose either of the other rewards. Inspect the path and your relics with **I**. Continue carries the path between planets. A new expedition resets it and replaces your checkpoint.

## Operator paths

Numbers in each row give the total effect at **rank I / II / III**. For example, a rank III Flashpoint explosion has a base damage of 90. A blast from a path cannot trigger a second path blast.

| Operator | First path | Second path |
| --- | --- | --- |
| Vanguard | **Ramjet** adds 12/24/36% damage within 4 m. | **Retort** takes 1/2/3 s off tactical cooldown when hit. |
| Mender | **Triage** restores 10/20/30 more HP to targets below half health. | **Adrenaline** gives heal recipients 35% extra damage for 1.2/2.4/3.6 s. |
| Strider | **Tailwind** grants 27% move speed for 0.7/1.4/2.1 s on weak spot hits. | **Crosswind** takes 1.5/3/4.5 s off Quick Cycle when you use ordnance. |
| Pyre | **Flashpoint** makes heat kills explode for 30/60/90 damage within 3.5 m. | **Bellows** adds 8/16/24% damage against burning or poisoned foes. |
| Catalyst | **Long Orbit** slows targets of void hits for 1/2/3 s. | **Reclaimer** takes 1/2/3 s off ordnance cooldown on kills against slowed targets. |
| Aegis | **Repulsor** adds a 45/90/135 damage shock burst to Shield Field. | **Borrowed Light** heals 8/16/24 HP when you break an enemy shield. |
| Sentinel | **Grid Fault** triggers 35/70/105 shock damage within 4 m on shield breaks. | **Surge Return** takes 1.5/3/4.5 s off tactical cooldown on shock kills. |
| Rime | **Brittle** adds 10/20/30% damage to slowed or frozen targets. | **Cold Snap** freezes nearby foes for up to 0.5/1/1.5 s on cold kills. Bosses recover five times faster. |
| Vesper | **Hollow Point** restores 10/20/30% of your magazine on void kills. | **Veil** adds 10/20/30% damage while guard is active. |
| Vector | **Wide Arc** increases melee impact radius by 15/30/45%. | **Flourish** grants 35% extra damage for 1/2/3 s on melee kills. |
| Warden | **Shared Roots** heals every living squad member for 1/2/3 HP per kill. | **Spore Ring** adds 40/80/120 toxin damage around Mending Spores. |
| Harrier | **Standoff** adds 9/18/27% damage beyond 12 m. | **Rangefinder** takes 1.5/3/4.5 s off tactical cooldown on aimed weak spot kills. |
| Relay | **Mesh Link** takes 0.3/0.6/0.9 s off the squad's ordnance cooldowns per kill. | **Whiteout** extends Freeze Pulse radius by 1/2/3 m. |
| Bastion | **Last Stand** reduces incoming damage by 7/14/21% below half health. | **Redline** adds 9/18/27% damage below a quarter magazine. |

## What comes out of a chest

![Three shuffled rewards in the packaged game](VOID-36-Cache.png)

- **Choose one.** The first room on each planet offers a firearm, a grenade or spell, and a stat increase in shuffled order. Later hands can omit weapons entirely. At least one card always keeps both equipped items.
- **Keep the build flexible.** A replacement leaves your previous equipment on the ground for anyone in the squad. The gun keeps its remaining magazine, tier and modifier. Swapping ordnance keeps the cooldown. Spells and grenades can be found before you unlock them for starting kits. Guns respect the unlocked pool.
- **Stack upgrades.** Stat cards rotate through a shuffled set for each operator and planet. A healing glyph skips the ordnance damage card. Relic cards only offer effects you lack. Hard and boss rooms offer higher gun tiers and improve the stat bonuses shown below.
- **Budget salvage.** Each stat purchase raises all six stat prices by 12 for that expedition. Healing and cooldown service prices stay fixed. Room clears restore 6 HP, or 12 for Mender. There is no automatic per-chest damage bonus or salvage payout for passing on equipment.

| Card | Effect | Standard | Hard or boss |
| --- | --- | ---: | ---: |
| Deep magazine | Magazine size | +16% | +24% |
| Barrel brace | Weapon stability | +20% | +30% |
| Speed loader | Reload speed | +15% | +22% |
| Pulse drive | Fire rate | +8% | +12% |
| Heavy rounds | Weapon damage | +9% | +13% |
| Blast coil | Ordnance power | +18% | +27% |
| Vital mesh | Maximum HP | +10 | +15 |

At the second boss, this Vanguard has to choose between a faster reload, an incendiary spell and a stronger close-range attack. The preview shows the current, offered and future ranks.

![A boss chest with Speed loader, Ember sigil and Ramjet II](VOID-36-Rank.png)

## Combat pressure

The solo Earth opener now sends six enemies. Medium adds two and Hard adds five over an equivalent Easy encounter. Ordinary fights also scale with planet, party size and time. Enemies arrive in groups, try to flank and close in during reloads. Ranged attacks lead the player before committing to a visible strike. Change direction after the warning locks. Leave an escape lane for the delayed hits on either side of a boss attack.

## Windows verification

[Room-by-room results for both seeds](VOID-36.csv) · [Earlier results](VOID-26.csv)

### Solo combat on Earth

Both builds use the same two seeds, the same five Easy gate choices and the same automated Mender pilot with the Railcaster and Mender glyph. It waits for one real hit at the start, then aims at weak spots and chooses dodge directions using the attack warnings. It plays the full wave schedule without accelerated kills or extra protection. In VOID-36 it keeps its gun and ordnance, takes Triage and buys fire rate and damage.

The original report labeled the combat pilot as Vanguard and path 0 as Ramjet. VOID-37 corrected these labels against the test code. The recorded measurements are unchanged.

| Seed | Build | Kills | Shots | Damage taken | Time | Result |
| --- | --- | ---: | ---: | ---: | ---: | --- |
| 483404 | VOID-26 | 54 | 61 | 13 | 4m 26s | Extracted |
| 483404 | VOID-36 | 86 | 97 | 19 | 4m 44s | Extracted |
| 734129 | VOID-26 | 54 | 61 | 10 | 4m 23s | Extracted |
| 734129 | VOID-36 | 86 | 97 | 14 | 4m 40s | Extracted |

The two automated runs each faced 32 more enemies. The pilot still took little damage, and the opening hit was deliberate. These checks measure enemy counts and show that Earth remains completable. Player difficulty, later planets and long-run spending still need human testing.

### Rewards, routes and saves

- The editor and Windows package each passed 148 checks on seed 481537. The [reward test](../Source/Voidmarch/VMRewardTest.cpp) dealt 4,032 sample hands across all 14 operators. Of those, 1,975 contained no gun. All six categories appeared in each slot. This sample varies class ranks, routes and inventory states, so the proportion can differ in a real run.
- All 212 class checks passed. They cover inactive controls, each rank, combat effects and cooldowns. The reward tests reject the alternate path after commitment and prevent claiming the same rank twice.
- The fast route test spans Earth to the Outer Ruins on Easy, Hard and mixed gates. **Each seed** passed 216 rooms, including 54 boss stops and 54 depots, with 18 extractions and 159 in-memory checkpoint round trips. Every chest had three cards. The test checks duplicate claims and compares the restored kit and saved timer. The timer can differ from the live clock by one second when the frame crosses a second boundary.
- Fast mode accelerates waves, kills enemies directly and moves the pilot for interactions. Both seeds counted 651 enemies on Easy, 723 on the mixed route and 801 on Hard across all six planets. Only combat rows include room duration. The CSV uses one-based slots. Filter by seed, mode and decisions before summing earnings and spending. The Bounty relic can change salvage earned on the same route.
- In the [two-process test](Squad%20check.txt), the host chose Vanguard's Ramjet and the guest chose Pyre's Bellows through separate menus at a staged boss chest. The host restored the choices after the player records were reordered. The guest confirmed the replicated Pyre path. This used two processes on one PC.
- Three additional seeds (734129, 212903 and 501867) each passed 148 checks. The package also passed 72 handling cases, 2,160 weapon pose samples, 437 ability checks and 131 impact checks.
- A separate ability test used one host and three guests on one PC. All four agreed on the layout and observed eight events and eight cooldowns at two motion settings. This checks overlapping casts. The two-player test covers class choices.
- The final Windows executable reproduced all four campaign reports byte for byte. The distribution contained 41 files. After extraction, the game passed 148 checks on seed 483404 with a separate player profile.

## Reproduce

Run from the repository root after following the [build instructions](../README.md#build-from-source). The campaign reports are written under `Saved/Campaign`. The screenshots in this guide come from the packaged game at 1440 × 810.

~~~powershell
.\Tools\Verify.ps1
.\Tools\Package.ps1
.\Tools\Verify.ps1 -Packaged
foreach ($Seed in 483404,734129) {
    .\Tools\TestCampaign.ps1 -Packaged -Combat -Seed $Seed
    .\Tools\TestCampaign.ps1 -Packaged -Seed $Seed
}
.\Tools\TestSquad.ps1
.\Tools\Verify.ps1 -Packaged -Pictures
.\Tools\TestHandling.ps1 -Packaged
.\Tools\TestAbilities.ps1 -Packaged
.\Tools\TestAbilities.ps1 -Squad
.\Tools\TestImpacts.ps1 -Packaged
.\Tools\TestRoutes.ps1
.\Tools\Bundle.ps1
~~~

## Human playtest

Use matching builds for the whole squad. To compare paths without replacing a regular checkpoint, run **Terrain tour.cmd** from the extracted package. It uses a separate profile and a fixed Earth seed. Pick the same gates on both attempts. Note your first big hit, any unreadable attack, the cards you passed over and why, the first depot purchase and the reason for any wipe. A full campaign with separate PCs and a comparison of solo and squad spending remain open.
