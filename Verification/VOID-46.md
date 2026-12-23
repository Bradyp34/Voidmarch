# VOID-46 · Loadout, Archive and melee

[Playtest issue](https://bradypprivate.atlassian.net/browse/VOID-46) · [Player guide](../README.md) · [Parent playtest](VOID-45.md)

## Armory

![Five equipped slots and live operator preview](VOID-46-Loadout.png)

Choose an operator first. At **Armory**, select a slot with a click, **W/S** and **Enter**, or the D-pad and **A**. Highlighting a gun changes the weapon in the pilot’s hands. Hold **A / D** or move the right stick to inspect it from another angle. Select an item to equip it and return to the five slots. To cancel, use **Loadout**, **Esc**, right-click or controller **B**.

[Compare gun choices](VOID-46-Guns.png) · [Compare active abilities](VOID-46-Active.png) · [Compare passives](VOID-46-Passive.png)

The three equipment lists contain shared unlocks plus the current pilot’s usable signature items. The active and passive lists show both the original and alternate, with requirements and costs for locked choices. The other equipped ability stays visible during comparison. Host purchases still apply to the squad. The Operators station retains the roster, owned augments and owned finishes.

## Scroll and inspect

- Scroll the [Archive gun list](VOID-46-Scroll.png). A distant selection keeps its details and model while the scroll bar and row range follow the wheel. Resting the pointer or moving it slightly during a wheel gesture leaves the selection alone. Move deliberately afterward to inspect another row, or click at any time.
- **Enter** on an offscreen selection reveals it. Press again to activate it. The first **W/S** or D-pad movement after scrolling away starts from the visible list. Short lists never cycle choices via the wheel.
- The Archive shows [character stats, active ability and passive](VOID-46-Recruit.png) or [item behavior and combat numbers](VOID-46-Blade.png). The cost and current requirement are separate from the description.
- Undiscovered recruits use [one anonymous silhouette](VOID-46-Secret.png). Undiscovered equipment uses [a sealed case](VOID-46-Sealed.png). A challenge clue remains visible. Completing the feat alone does not reveal the identity. Acquisition does. Planet tour grants temporary access to the catalog, so use a fresh normal profile to check secrecy.

## Melee tuning

| Weapon | Prior hit | New hit | Swing time | Direct DPS |
| --- | ---: | ---: | ---: | ---: |
| Chainblade | 97 | 162 | 0.66 s | 245 |
| Grav hammer | 153 | 238 | 0.98 s | 243 |
| Volt spear | 130 | 171 | 0.76 s | 225 |
| Rime pike | 121 | 189 | 0.81 s | 233 |
| Null cleaver | 181 | 252 | 0.94 s | 268 |

Each press initiates a swing when ready. Damage is full within 65% of the sweep radius and falls to 80% at the edge, up from 65%. Blades can hit multiple targets but walls block the sweep. Aim low against small enemies. The contact point now stays above the floor.

The old shared recovery was 0.52 s. Every weapon hits harder per swing. The hammer, spear and cleaver trade some ideal repeated center-hit DPS for heavier individual hits. The comparison rifle averages 286.5 DPS with half weak hits and 201.8 DPS with body hits alone, including reload time. The table assumes perfect repeat timing before enemy resistances, talents, levels and rolled stats.

## Verification

UE 5.7.4, Win64 Development. The images above use the game’s regular HUD and meshes with the isolated `-VMVerify -VMPictures -VMLoadoutReview` test route at 1440 × 810. The menu review positions the selector programmatically. Separate controls checks drive engine input.

- The extracted Windows build passed 205 baseline assertions. These included the five Armory slots, 171 row mappings across 14 operators, purchases, hidden identities and description coverage across the 54 Archive entries.
- All 38 controls checks passed. They included wheel input through Unreal, controller navigation into and out of the gun list, triggers and the debrief. Planet tour passed its 84 access and deployment checks.
- All five melee weapons passed direct and glancing contact, blocked and missed targets, recovery and rolled damage checks. All 72 aiming cases hit the weak spot and stopped at cover on the blocked repeat. The weapon suite sampled 2,253 poses across six families.
- The ability suite passed 524 checks. Two local processes verified separate kits, guest weapon handling, guest rejoin, finishes, different cache choices and returning to base after a wipe.
- With seed `483404`, three accelerated routes completed 216 rooms and 159 checkpoint reloads. A separate automated combat run cleared 12 rooms on Earth and extracted.

## Distribution

The 42-file Windows archive contains no saves, settings, logs or debug symbols. Its main game binary matched the tested executable after extraction.

| File | Bytes | SHA-256 |
| --- | ---: | --- |
| `Voidmarch-Windows.zip` | 325,189,280 | `cfeb6378240260bc07e91770e607d3e3b2dafbda9f2d4429f12c434c4decb77d` |

These checks cover a Development build and local co-op processes on one PC. Separate-PC play and Shipping remain unverified. During human play, compare landing one heavy hit and retreating against repeatedly swinging at the same group. Check whether the longer recovery leaves enough time to respond to a shot.
