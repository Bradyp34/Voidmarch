# VOID-68 · Class follow-ups

## Try both Vanguard paths

1. Open **Class practice.cmd**, choose **Play** and pick **Vanguard** at **Operators**. Solo practice unlocks every operator and both active abilities temporarily. Your campaign saves stay untouched.
2. At the gold **Mission launch** globe, choose **Earth** for **Ramjet**. Leave the landing pad in room 2. Once combat starts, press **V** for Breach pulse. Close the gap and land a melee hit with **F** within **6 seconds** to knock enemies back.
3. Try **Luna** for **Retort**. Fire a shot, press **V**, then press **R**. Finish reloading before time runs out to interrupt nearby attacks.

Either equipped active starts the timer. Look above your ammo for the next button and time left. You get one follow-up per cast. Missed it? Use your active again when ready. Practice caps its cooldown at **7 seconds**.

[Boss cache](VOID-68-Choice.png) · [Kit details](VOID-68-Kit.png) · [Melee prompt](VOID-68-Ready.png) · [Flashpoint](VOID-68-Flashpoint.png) · [Grid Fault](VOID-68-GridFault.png)

## Pick your move

Use **V** first. Then take the action shown below. Shoot with **left click**, land melee hits with **F**, dash with **Left Alt** or finish a reload with **R**. The game shows your current bindings.

**Q** means throw your grenade or cast your spell. For these paths, using your active cuts the remaining grenade or spell cooldown to **2 seconds at most**. The throw or cast counts even if it misses.

| Operator | Earth, Mars or Asteroid Belt | Luna, Europa or Outer Ruins |
| --- | --- | --- |
| Vanguard | **Ramjet** — Land a melee hit to blast an 8 m cone for 210 damage. | **Retort** — Reload to guard for 2 s and interrupt non-boss attacks within 7 m. |
| Mender | **Triage** — Dash to heal the weakest pilot within 15 m for 28 HP and guard them. | **Adrenaline** — Shoot an eye to give nearby pilots 30% ammo and 35% more damage for 4 s. |
| Strider | **Tailwind** — Shoot an eye to reset dash, refill stamina and run faster for 4 s. | **Crosswind** — Use Q to cut its cooldown by 6 s and guard for 2 s. |
| Pyre | **Flashpoint** — Shoot an enemy to ignite up to five foes within 5 m. | **Bellows** — Dash to burn foes within 6 m. Burning foes take double damage. |
| Catalyst | **Long Orbit** — Shoot an eye to pull foes together and root them for 2 s. | **Reclaimer** — Land a melee hit to drain up to five foes, healing 6 HP each. |
| Aegis | **Repulsor** — Dash to push foes back 3.5 m and stun them. | **Borrowed Light** — Use Q to heal nearby pilots for 12 HP and extend their guard by 2.5 s, up to 8.5 s. |
| Sentinel | **Grid Fault** — Shoot an enemy to chain lightning through four foes, favoring shields. | **Surge Return** — Reload to shock up to four foes. Each cuts your active cooldown by 1 s. |
| Rime | **Brittle** — Land a melee hit for a 5 m cold blast. Slowed or frozen foes take double damage. | **Cold Snap** — Use Q to freeze up to six foes within 8 m for 2.4 s. |
| Vesper | **Hollow Point** — Shoot an enemy to pierce 10 m past them and refill 25% of your magazine. | **Veil** — Dash to guard for 2 s and deal 35% more damage for 4 s. |
| Vector | **Wide Arc** — Land a melee hit to shock enemies all around you within 6 m. | **Flourish** — Shoot an eye to fill your magazine and guard for 1 s. |
| Warden | **Shared Roots** — Shoot an enemy to root nearby foes and heal nearby pilots for 15 HP. | **Spore Ring** — Reload to poison foes within 7 m. Foes below half HP take double damage. |
| Harrier | **Standoff** — Shoot an exposed eye for 400 extra damage, even over low cover. A kill cuts your active cooldown by 5 s. | **Rangefinder** — Use Q to snipe the three farthest visible foes within 35 m. |
| Relay | **Mesh Link** — Dash to refill stamina and cut grenade or spell cooldowns by 4 s for you and standing allies in sight within 10 m. | **Whiteout** — Shoot an enemy to freeze a line of foes for 2 s, extending 10 m past the hit. |
| Bastion | **Last Stand** — Reload to guard for 1 s and heal 25 HP, doubled below half HP. | **Redline** — Land a melee hit to burn an 8 m cone and run faster for 3 s. |

Nearby pilots include you and living teammates in sight within 10 m. Bosses resist crowd control.

## Earn a path in a normal expedition

Open **Voidmarch.exe** and start on Earth. Pick a class path at a boss reward cache. You keep its passive bonus and gain the follow-up for this run. Higher ranks improve the passive. Learning the other passive keeps your original follow-up. Press **I** and open **Kit** to review your move.

## Try the two Echo trials

Open **Echo trials.cmd** and start a fresh Earth run as Vanguard. Claim the first room’s reward. Press **E** at the floating crystal near the exit and [choose one card](VOID-68-Trials.png). Begin when combat starts in the next room.

- **Backblast** — Throw your grenade with **Q**. Land three separate melee hits with **F** within **8 seconds** of the throw. The grenade can miss.
- **Clock Thief** — Shoot an enemy in the eye. Land two melee hits with **F**, then dash on the ground with **Left Alt**. Finish within **7 seconds** of the eye shot.

[Controller buttons](VOID-68-Controller.png) · [Before combat](VOID-68-Wait.png) · [Backblast with one hit left](VOID-68-Backblast.png)

You can hit the same enemy repeatedly. Each swing counts once. If time runs out, repeat step one in the same fight. Complete the steps and clear the room to earn the power.

## Windows verification

These checks use disposable player profiles. Keyboard labels and simulated controller labels were reviewed at 1440 × 810. The replays run muted. A physical controller, in-game sound balance, latency between PCs and difficulty for human players still need playtesting.

| Check | Result |
| --- | --- |
| Editor and packaged game | Both passed the seeded verifier. All 28 paths passed 338 timing and input checks, 126 effect checks and eight visual styles. |
| Echo trials | The card layout uses the same steps as the server across 1,000 seeded decks. With seed 100746 the rendered Vanguard replay checked each card, the waiting message, progress, an early swing and the final room-clear reminder. It then completed both trials with the actual combat handlers against arranged enemies. |
| Class moves | The 85 captures include an actual boss-cache choice, the Kit page and eight moves using six different actions. The test activated both standard and alternate abilities. Each successful follow-up fired once. |
| Squad | Two Windows processes on one PC verified separate Echo choices, three junction outcomes and a shared Wildfire. The guest used Crosswind and received exactly one payoff without spending or seeing the host’s Ramjet timer. The first replay stalled when two stance messages arrived together. The test now waits for a host acknowledgement between messages. |
| Campaign | All 216 stops and 159 checkpoint reloads passed on three six-planet routes. The combat bot plays Mender, so it receives different trials from Vanguard. It finished 12 Earth rooms on each of seeds 100746 and 483404. On 483404 it earned Pinpoint and extracted with 146 kills. Two runs originally hit the memory guard during compilation. They passed in sequence with the guard enabled. |
| Handling and practice | All 198 impact checks passed. Handling hit 72 exposed weak points and blocked all 72 covered shots. The four practice modes covered six destinations apiece and wrote no campaign saves. |
| LAN | Public discovery, private admission, rejection of a stale invitation and offline listener shutdown passed on loopback. |
| Distribution | The ZIP contains 47 entries. The game launched from a fresh extraction and passed the seed 483404 verifier. |

To repeat the checks in **Tools**, run **Verify** in editor and packaged modes, **TestRouteChart** with `-Capture`, **TestSquad**, **TestLobbies**, **TestSurgePractice**, **TestImpacts** and **TestHandling**. Use `-Packaged` for impacts, handling and **TestCampaign**. Run the campaign once with no other flags, then with `-Echoes -Seed 100746` and finally with `-Echoes -Junction Overload -Conversion Delay`.

Windows ZIP SHA-256 `167787D1B84581C40EBC6B250DB1BB969B0439641BEB2B22F3038799F7717FF3`
