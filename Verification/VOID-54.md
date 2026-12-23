# VOID-54–57 · Changing a build mid-expedition

[Discoveries](https://bradypprivate.atlassian.net/browse/VOID-54) · [Builds](https://bradypprivate.atlassian.net/browse/VOID-55) · [Environments](https://bradypprivate.atlassian.net/browse/VOID-56) · [Enemies](https://bradypprivate.atlassian.net/browse/VOID-57)

## Try a different route through the same fight

Open **I → Exchange** after the squad claims its rewards. In the example below, swapping Arc spool for Ice wake breaks one evolution, forms a new one with Rift edge and frees four insight. A precision build can turn into a dash-and-melee build in the middle of the expedition.

![The exchange preview shows the outgoing Surge, incoming dash effect, cost, broken pair and refund.](VOID-55-Exchange.png)

- A cache gives one insight, or two after a boss. The first Surge slot opens on Earth, the second at the first depot and the third on Luna.
- Skipped Surge offers stay in Exchange. Depots roll an extra alternative if one is eligible. Ordinary rooms without a Surge offer have a 25% chance to add one. The list lasts for this expedition.
- Click a row or node to inspect it, then confirm. A swap costs **45 salvage** and returns all insight spent on the outgoing Surge. That Surge stays on the list. Reset one tree for **30 salvage** from its last row to try the other side of a fork.

![Arc spool with two Impact nodes and the first Mobility and Recovery nodes active.](VOID-55-Tree.png)

Each equipped Surge and the selected class path have **21 nodes**. Start at the top of any column. Follow one side of each fork. A full column costs four insight. Each Surge has its own trigger and signature upgrade. Shared branches cover movement, cooldowns, control, damage and support.

[Class example](VOID-55-Class.png) · Vanguard can deepen Retort or learn the first rank of Ramjet for close-range damage. [Kit view](VOID-55-Kit.png) · Slipstream grants 3% movement per equipped tree. Vector boots add 6% or 9%. These bonuses stack up to 60%.

| New pair | First trigger | Second trigger | Together |
| --- | --- | --- | --- |
| Spore bloom + Frost bell | Every third kill releases toxin. | Reloading empty releases a cold blast. | The toxin radius doubles. Frost bell heals up to 12 HP. |
| Sinkhole + Storm pike | The last shot pulls enemies inward. | A melee kill arcs lightning to three enemies. | The pull stuns. Melee kills also refill the weapon and refresh dash. |

## Discoveries

![Collected Surges, unknown entries and the partner display in Archive.](VOID-54-Finds.png)

Check **Archive → Run finds** for 12 Surges, 12 relics and 14 stat upgrades. Grenades and spells appear in Gear. A preview leaves the entry hidden until someone in the squad takes it. The host profile keeps discoveries after defeat or extraction. Planet tour is temporary.

Ordinary equipment can appear before you buy it as starting gear. Secret gear keeps its gates. Field drops now include chevrons that grant stat upgrades. Five hidden operators join automatically when you complete their challenges. They cost no points and have no account level requirement. Earlier unlocks and qualifying proofs carry forward.

## Planetary cover

Tall, straight edges use buildings fitted to the existing collision footprint. Exposed natural banks use layered rock, soil, planted ledges and slope details. The same generated routes, sight lines and elevation changes remain available.

| World | What to look for |
| --- | --- |
| [Earth](VOID-56-Planet-0.png) | Glass greenhouses, copper ridges and masonry footings |
| [Luna](VOID-56-Planet-1.png) | Survey domes, pressure hatches and violet observation windows |
| [Mars](VOID-56-Planet-2.png) | Firing chambers, kiln supports and windcatchers |
| [Europa](VOID-56-Planet-3.png) | Insulated cold stores, frosted sills and ribbed vents |
| [Asteroid Belt](VOID-56-Planet-4.png) | Steel refinery bays, extraction vents and pipework |
| [Outer Ruins](VOID-56-Planet-5.png) | Temple windows, inset jewels and broken pylons |

![The approach to Earth's relay now runs beside a greenhouse.](VOID-56-Planet-0.png)

## Read the enemy

These twelve variants share three animation rigs. Each has a distinct silhouette and signature attack. Try a fresh expedition or Planet tour to see the full rotation. Older saved routes preserve their encounter schedules.

| Lineup, left to right | Counterplay |
| --- | --- |
| [Hookjaw · Firepod · Stinger · Razorwing](VOID-57-Lineup-0.png) | Dodge the crossing jaws. Leave space around an injured Firepod. Sidestep the double sting. Move out of the wing sweep. |
| [Borer · Bellmaw · Ironhorn · Kilnback](VOID-57-Lineup-1.png) | Step across the drill line. Escape the marked pull. Avoid a charge and its two side impacts. Move sideways through the mortar pattern. |
| [Glassray · Seedmother · Loom · Lifebloom](VOID-57-Lineup-2.png) | Break sight with the beam. Find the gaps in the seed ring. Dodge both diagonals. Interrupt the healer or separate it from injured enemies. |

![Four heavy variants at Luna's survey station.](VOID-57-Lineup-1.png)

## Verification

Unreal Engine 5.7.4, Windows Development. Captures use staged in-engine scenes at 1440 × 810. Automated tests use disposable profiles.

| Check | Result |
| --- | --- |
| Reward variety | Across 2,048 first-planet seeds on a fresh profile, the three-card offers included 21 alternative guns, 10 grenades or spells, four melee choices and all 14 stat upgrades. A separate 4,032-hand test covered eight reward categories. |
| Builds | 156 endpoints across 12 Surge trees and the class tree. Checked prerequisites, mutually exclusive forks, open slots, insufficient funds, duplicate purchases, fight restrictions, refunds, removal from a pair and stored build data. All six paired evolutions and 28 class paths passed their checks. |
| World and combat | The 96-room sample covered all twelve signature attacks, healing and stale target rejection. The Earth combat replay finished 12 rooms and extracted with 146 kills. |
| Progression | Three accelerated six-planet campaigns covered 216 rooms and 159 reloads. |
| Save upgrade | Loaded an isolated version 3 profile generated by VOID-44. The gate, host, kit, timers, pickup, encounters and expedition progress survived the upgrade. The test verified the original fixture stayed unchanged. |
| Movement and gunplay | Terrain traversal passed. All 72 sight tests hit the exposed target and blocked the obstructed shot. The impact suite passed 198 checks. |
| Co-op | Local host and guest processes matched solo layout and events across six worlds. The squad replay checked loadout recovery by player ID. Separate sessions passed push, wipe and extraction. |
| Controls and displays | Route input replay and 30 review captures. Controller replay passed 60 checks and eight captures at 1440 × 810. |
| Distribution | Verified 42 packaged files, checked the ZIP hash, extracted the bundle and launched the included executable with seed 483404. Gameplay verification finished with zero errors. |

These checks verify behavior. Difficulty, the value of exchanging a Surge and readability during busy fights still need player feedback.
