# VOID-38 · Combat pressure and gun progression

Combat progress counts nine fights per destination and skips depots. A leg inside a planet and the destination determine the base pressure. The local clock still adds threat every four active minutes, up to eight steps. The clock resets on transfer. A direct launch into a later world starts at that world's difficulty. No saved weapon or earned upgrade is downgraded.

| Encounter | Old HP multiplier | New HP multiplier | Old gap | New gap | Old / new gun tier |
| --- | ---: | ---: | ---: | ---: | ---: |
| Earth opening | 1.00 | 1.15 | 560 ms | 560 ms | 1 / 1 |
| Earth first boss | 1.16 | 2.46 | 460 ms | 440 ms | 3 / 1 |
| Earth final boss | 1.62 | 3.30 | 460 ms | 389 ms | 5 / 2 |
| Luna opening | 1.29 | 1.80 | 533 ms | 464 ms | 2 / 2 |
| Outer Ruins final boss | 3.98 | 13.32 | 368 ms | 220 ms | 10 / 8 |

The table isolates progress at zero local threat for one player. HP multiplies the health of that enemy type before its variant and shield. Arrival gaps are within packs on Medium or the mandatory boss route. The initial single-enemy preview, the boss entrance, pack breaks and the short depot encounters are separate. Newly spawned enemies retain their tell. The game caps the crowd at nine and keeps at least 220 ms between arrivals. Each five completed combat rooms adds another opponent to non-depot encounters.

A 1,900 HP base boss before variant rolls now has about 4,667 HP in the first arena, 6,275 at Earth's last arena and 25,309 at the last destination. Each additional squad member adds 70% of the solo boss pool. Stronger bosses have time to use their existing attacks and arena phases. There are no forced immunity windows.

## Weapons

The reward cache now advances a gun tier every eight combat rooms. Hard encounters get two rooms of credit and bosses get four. Field guns use the same schedule and drop one tier below it, with a minimum of one. Class paths, elemental rolls and the three-card choice remain available.

Damage and cycle purchases now give 8% and 7%, down from 14% and 12%. Buying damage repeatedly costs 76, 121 and 166 salvage, previously 58, 85 and 112. Choosing another stat after the first damage purchase avoids the 32 repeat surcharge. Basic cards give 5% damage or 4% fire rate and enhanced cards give 7% or 6%. Magazine, handling and reload upgrades also arrive in smaller steps. Healing and cooldown resets stay flat.

## Verification

### Windows Development results · 22 December 2026

Compare the solo Hard shop pilot on seed 483404 at 30 simulation steps per second with the After rows from [VOID-29](VOID-29.csv). Both policies use the same operator, weapon, power, class path and relic masks at each extraction. The baseline comes from the earlier build. Toggling the old price switch alone cannot recreate the earlier combat rules.

| Destination | Kills before → now | Damage taken before → now | Damage multiplier before → now | Fire rate multiplier before → now |
| --- | ---: | ---: | ---: | ---: |
| Earth | 114 → 118 | 82 → 195 | 1.51 → 1.29 | 1.44 → 1.18 |
| Luna | 123 → 143 | 62 → 290 | 1.88 → 1.42 | 1.80 → 1.38 |
| Mars | 132 → 168 | 37 → 210 | 2.42 → 1.72 | 2.12 → 1.55 |
| Europa | 141 → 193 | 0 → 86 | 2.78 → 1.92 | 2.56 → 1.72 |
| Asteroid Belt | 149 → 218 | 0 → 43 | 3.14 → 2.12 | 2.92 → 1.98 |
| Outer Ruins | 158 → 244 | 0 → 0 | 3.68 → 2.34 | 3.24 → 2.15 |

The pilot went from 817 to 1,084 kills and from 181 to 824 total damage taken. It still finished without a down and took no damage in the Outer Ruins. The pilot can aim and evade precisely. Check human survival, particularly with a fully developed build. To reproduce the current run, use `Tools/TestEconomy.ps1 -Crew Solo -Route Hard -Strategy Shop -Seed 483404 -FPS 30` in a staged checkout and read the After rows.

The combined build also passed 216 accelerated rooms and 159 checkpoint reloads on three routes. In live Earth combat on seed 483404 the automated player extracted after 91 kills, 158 shots and 201 damage taken. All six weapon families and 72 handling cases passed. The separate pressure audit on seed 481537 measured 4,835 solo HP for the first Earth boss and 24,396 for the final Outer Ruins boss after variant rolls.

### Repeat the checks

Use `Tools/Verify.ps1 -Packaged` and inspect the 54 `VM PRESSURE` rows. The check builds actual solo and four-player enemies, exercises progression across all destinations, checks boss floors, price calculations and the bounded late-game spawn interval. Run `Tools/TestCampaign.ps1 -Packaged` for all gate plans and add `-Combat` for a live Earth attempt. The accelerated route validates progression and rewards. Only the live attempt exercises combat difficulty. Human playtests should record time to kill, boss casts seen, build and deaths for each route.
