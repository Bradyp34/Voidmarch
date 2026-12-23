# Earth power junction · VOID-61

[Roadmap](../ROADMAP.md) · [Jira](https://bradypprivate.atlassian.net/browse/VOID-61) · [Personal Echo trials](VOID-59.md)

## Find the turbine

Start a fresh Earth expedition. In **room 2**, check the sides of the landing area for a copper turbine with a gold lightning symbol. Follow the cable or the bolt on the map. The approach can switch sides across seeds. You can clear the objective first, then visit the turbine on the way out. Continuing an older expedition keeps its original rooms.

![The junction at the end of a cable on Earth](VOID-61-Junction.png)

1. Walk up to the turbine and press **E** or controller **Y**. Highlight a circuit with **1**, **2**, a click or the D-pad. Confirm with **Enter**, **A**, or the confirmation button. The host makes one choice for the whole squad. Guests can inspect both cards. Combat continues in co-op.
2. Back out with **Esc** or **B** to leave the decision open. Travel with the junction untouched for the usual fight and rewards.
3. Check the exit map before leaving. The previous difficulty choice and the boss's own hazard still apply. The junction only changes the first boss. The next depot has its normal rules.

![Two circuits with an explanation of each risk and payout](VOID-61-Choice.png)

![The exit chart shows Overload alongside the route's existing Thorn bloom](VOID-61-Preview.png)

## Two ways to play the same arena

**Shelter** places a fixed field ahead of the squad when the boss emerges. Inside its 4.8 m radius, incoming damage is halved. Step out to dodge, then return before the 18 seconds expire. The field cannot block the boss's attacks for someone outside it.

![Shelter, its floor boundary and an independent boss attack warning](VOID-61-Shelter.png)

**Overload** marks one living pilot's position at a time. A 2.6-second warning locks onto the ground. Get every living teammate out of the red circle before impact. Surviving a hit inside with guard still forfeits the counter. A clean dodge can stun enemies inside the ring for 1.6 seconds, or interrupt a boss for 0.38 seconds. Enemies recovering from crowd control can resist it. Try luring a pursuing enemy onto the mark, then dashing sideways.

![The strike area before impact](VOID-61-Overload.png)

Win with Overload and **one of the three boss rewards** offers gear with two extra levels. Each pilot can take that item or choose a different reward. The number shown on the item includes the bonus. When the standard hand has no gear, a stat or relic slot can become a gun, melee weapon, grenade or spell. Class paths and Surge cards stay available.

![A level-three Chainblade alongside a recharge upgrade and an operator path](VOID-61-Cache.png)

## Matched combat runs

Packaged Windows Development, seed **483404**, all Easy, 60 Hz simulation, one automated pilot. Each run walked to the turbine and fought through all 12 Earth stops to extraction. The pilot used the ordinary movement, shooting and healing code. The table measures the **first boss room only** on the same layout, with nine enemies. Damage counts hits before healing.

| Pilot behavior | Shots | Damage taken | Time in field | Strikes | Bonus gear |
| --- | ---: | ---: | ---: | ---: | --- |
| Inspect and bypass | 151 | 127 | — | 0 | — |
| Shelter, ordinary dodges | 151 | 127 | 7.7 s | 0 | — |
| Shelter, return to cover after dodging | 152 | 53 | ~18 s | 0 | — |
| Overload, dodge marked strikes | 152 | 24 | — | 4 | Level 3 |
| Overload with Pinpoint earned in room 2 | 134 | 48 | — | 3 | Level 3 |

**Positioning mattered.** The pilot that moved out of the shield early took as much damage as the pilot that skipped the turbine. Returning to cover changed that result. An isolated check with the same incoming attack dealt 8.4 inside and 16.8 outside. Overload sent the pilot along a different path through incoming attacks. On this seed the pilot took the least damage while dodging lightning, so its extra reward may be too generous for experienced players. Revisit that tradeoff after human runs on Hard and co-op runs on separate PCs.

## Verification

- The packaged verifier compared 144 current layouts to their pre-junction equivalents. Both openings were clear and the spawn sites, stations and grades were unchanged. The full terrain sweep found 10,080 distinct connected layouts, plus eight successful uphill and downhill walks.
- A 2,048-hand cache test covered all three card positions and four gear types, including 155 hands with no existing gear. The control hands stayed unchanged.
- The input replay covered preview, cancel, invalid and repeated commits, a Hard route, resume during combat and at the gate, and a boss restart with a fresh warning. Mid-fight commits retain the decision without banking loose salvage. The art replay captured 42 frames. The six above are staged in-game views at 1440 × 810.
- The server and guest on one PC agreed on the boss, layout and cache for all three routes. The guest tried changing the host's selection. Only the host's decision took effect. The Overload offer matched on both peers in the second card slot at level 3.
- A separate accelerated campaign run covered 216 stops across Easy, Hard and mixed six-planet routes and 159 restores.
- Three two-process expedition sessions on loopback passed, including a wipe and extraction. Public and private lobby checks passed. A version-three save generated with the VOID-44 binary restored the encounter, exit, kit, timers, pickup and expedition progress.
- The editor verifier passed at seed 481537. The distribution check verified 43 packaged files. The extracted build passed the verifier with seed 483404 in an isolated profile.
- The extracted game also restored a version-four checkpoint made by the previous Echo vaults binary with one equipped and one stored power. Both compatibility fixtures represent an older route schedule. Neither uses a player's own profile.

## Reproduce

Build and stage the Windows Development package first. The combat checks write separate reports to `Saved/Campaign`.

~~~powershell
.\Tools\Verify.ps1 -Packaged
.\Tools\TestRouteChart.ps1 -Capture
.\Tools\TestCampaign.ps1 -Packaged -Junction Bypass
.\Tools\TestCampaign.ps1 -Packaged -Junction Shelter
.\Tools\TestCampaign.ps1 -Packaged -Junction Shelter -HoldShelter
.\Tools\TestCampaign.ps1 -Packaged -Junction Overload
.\Tools\TestCampaign.ps1 -Packaged -Junction Overload -Echoes
.\Tools\TestCampaign.ps1 -Packaged
.\Tools\TestSquad.ps1
.\Tools\TestTerrain.ps1 -Packaged
.\Tools\TestExpedition.ps1
.\Tools\TestLobbies.ps1
~~~

To generate a compatibility fixture, put a separate copy of the VOID-59 package under `Play/VOID-59`. Run the following command against the staged build.

~~~powershell
.\Tools\TestCheckpointUpgrade.ps1 -EchoBuild -LegacyExe '.\Play\VOID-59\Voidmarch\Voidmarch\Binaries\Win64\Voidmarch.exe'
~~~
