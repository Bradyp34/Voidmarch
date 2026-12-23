# VOID-29 · Campaign economy

[Per-world ledger](VOID-29.csv) · Windows Development · seed 483404

Six paired campaigns used identical input policies under the old and revised rules. Each side started fresh on Earth. All twelve runs reached the last extraction with zero downs. Totals sum both seats for a duo. Time uses the world clock once per squad. Shop counts include purchases in all six worlds.

| Crew / gates / policy | Earned | Field spend | Shop spend | Shop count | Final cash | Seconds |
|---|---:|---:|---:|---:|---:|---:|
| Solo Easy / relics | 5445 → 4215 | 2673 → 3145 | 2618 → 932 | 65 → 33 | 154 → 138 | 2448 → 2451 |
| Solo Easy / save | 5397 → 4203 | 0 | 5050 → 4099 | 59 → 48 | 347 → 104 | 2241 → 2238 |
| Solo Hard / relics | 6705 → 5345 | 2673 → 3456 | 3738 → 1830 | 84 → 49 | 294 → 59 | 2481 → 2496 |
| Solo Hard / shop | 5625 → 4981 | 0 | 5408 → 4908 | 98 → 84 | 217 → 73 | 2216 → 2230 |
| Duo Easy / save | 7809 → 7258 | 0 | 7488 → 7079 | 103 → 90 | 321 → 179 | 2503 → 2485 |
| Duo Hard / shop | 8211 → 8642 | 0 | 7786 → 8198 | 165 → 155 | 425 → 444 | 2348 → 2350 |

## What changed

Bounty's bonus of three salvage doubled regular kill income. It now grants one. Each teammate also earns one per kill and seven on a boss. Hard clears pay four extra. A field crate starts at 34, then adds six per world and three per depth. A shop upgrade adds nine to subsequent prices. Repeated damage and cycle purchases each add another 18 to that particular line.

Solo Easy relics previously collected all twelve on Earth, then continued buying shards while still purchasing more upgrades than the saver. Now the set completes on Luna and the saver can buy 15 more upgrades. The solo Hard shopper still has the strongest final damage and cycle combination among revised runs (3.68 and 3.24). Both Hard strategies get the full relic set by the fourth world. Free reward cards and stacking make shopping particularly strong. Hard duo earnings were 513 apart and are now 246 apart. All sampled policies remained affordable.

## Repeat and interpret

Build Windows Development, then run `./Tools/TestEconomy.ps1 -Seed 483404 -Crew Solo -Route Hard -Strategy Shop`. Repeat with the other five combinations in the table. Each job starts two isolated profiles. Before uses the original rules through a verification-only switch. Shop alternates damage and cycle up to four times per depot. Relics buys available crates first, including shards after completion. Save waits until world four to spend. All three still pick up free rewards.

The fixed 30 Hz simulation plays every room with standard damage, enemy counts, timing, objectives, movement and ammunition. Headless execution can run faster than wall time. The scripted pilots have precise aim and act directly on the game. The duo uses two local controllers in one process. The comparison does not measure network effects or human survival odds. One seed and a single loadout do not establish difficulty balance. Next collect ordinary solo and LAN play with the optional Development flag `-VMRecordEconomy` on the host. It emits local `VM LEDGER` entries with seat indices and no account names.

World indices start at zero. Each row records one seat at world end. Spending and earnings cover that world, while unspent cash carries forward. Shared elapsed time and profile fields repeat for each seat. The relic, operator, gun and finish fields are bit masks. Points are recorded before the pilot buys another operator between worlds. A loss would have win zero. Review downs separately from a squad wipe.
