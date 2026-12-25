# VOID-85 · Elemental links

[Issue](https://bradypprivate.atlassian.net/browse/VOID-85) · [Elemental reactions](VOID-67.md) · [Weapon traits](VOID-71.md) · [Bonus cache](VOID-84.md)

## Try it

Open **Link practice.cmd** in the extracted Windows folder. Choose **Play**, go to the gold globe and pick a link at Mission launch. Each of the six loadouts includes matching ordnance and a found gun. Leave the starting area, cast or throw with **Q**, then shoot an enemy. Listen for a click as the round charges. A missed shot keeps your charge. The launcher uses a separate profile.

In a normal expedition, look for a match between your gun and your ordnance, blade or active ability. At least one item in the pair must have a roll from the run. For example, the starter Pulse rifle can link with a found Shatter grenade. A found Kinetic gun can link with Vanguard's Breach pulse, starting Chainblade and starting Shatter grenade at the same time.

- Cast the matching active or ordnance. If the matching item is your blade, hit an enemy with it.
- When **Next hit** appears above your ammo, hit an enemy with your gun. A direct hit or bank shot spends the charge. A splash, wall hit or miss leaves it ready.
- You can hold one charge. A single trigger pull releases at most one effect, even with a shotgun or piercing rifle. Wait five seconds after a release before charging again.
- Swapping equipment clears a pending shot. Swapping during cooldown keeps the remaining wait. Changing rooms or going down clears the charge.

![A found gun adds a new link](VOID-85-Cache.png)

![In-game guide to the equipped link](VOID-85-Bag.png)

![Storm relay ready after the first shot misses](VOID-85-Sights.png)

## Choosing an element

Mixing different elements still enables reactions between players. A matching setup gives one pilot a reliable follow-up. You can keep both by matching one slot and bringing a different element in another.

| Gun element | Link | Follow-up |
| --- | --- | --- |
| Kinetic | [Hammerfall](VOID-85-Hit-0.png) | A heavy direct hit pushes the target back and sends up to three neighbors outward. |
| Shock | [Storm relay](VOID-85-Hit-1.png) | Lightning jumps up to four more times. Each jump needs a visible enemy within 7.6 m of the last one. |
| Incendiary | [Firestorm](VOID-85-Hit-2.png) | Ignite up to six enemies within 6 m. |
| Cryo | [Whiteout](VOID-85-Hit-3.png) | Freeze up to four enemies within 4.8 m for two seconds. Bosses thaw in half a second. |
| Corrosive | [Leech bloom](VOID-85-Hit-4.png) | Poison up to three enemies within 5 m and restore six HP per target hit by the effect. |
| Void | [Singularity](VOID-85-Hit-5.png) | Pull enemies inward and damage up to six foes within 7 m. |

Damage scales with the gun's strength. Cover blocks secondary hits. Bosses resist displacement and existing control immunity still applies. A killing shot can anchor a blast even if the primary target is gone.

The host validates the pairing, room, life state, charge and cooldown. Charge and ready audio belong to the player. Anyone nearby can see the impact. The effects use a pool of six animated bursts, scale down when aiming and respect the motion setting. Two short Sound effects accompany the charge and impact. The originals were mixed down to mono at 48 kHz with a short fade at the end. Existing music is unchanged.

All squad members need this build. LAN discovery advances to version 18. The matching rule uses existing equipment rolls on resume. A pending shot never enters a save or a dropped item.

![Hammerfall pushes apart the front line](VOID-85-Hit-0.png)

![Singularity draws targets together](VOID-85-Hit-5.png)

## Pacing and risk

Start a **new expedition** at the globe for a six-room visit. Pre-existing saves retain their itinerary and room schedule. The game picks the squad's six stops from ten destinations when the host launches. Check the [atlas](VOID-78.md) to see the possible routes.

| After | Choice | Applies to |
| --- | --- | --- |
| Landing | First risk | Objective, first boss and depot in rooms 2–4 |
| Depot | Second risk | Assault and final boss in rooms 5–6 |
| Final boss | Extract or push | The ship reveals where the run takes you next |

Easy gives you room to recover. Medium introduces specialist attacks. Hard combines overlapping threats and gives you a better chance to put a build together early. The gate shows the reward tier. Exact items and their stats appear at the cache. Try comparing your current gear with the bonus page before claiming a reward.

### First destination results

The automated pilot chose the same risk at both gates on each run. It followed the same gear policy across all three difficulties and extracted after room 6. The six tests include live combat. Salvage shows the sum earned before purchases. Menus and time spent reading the gate are outside the combat clock.

| Start and seed | Risk | Clock | Damage taken | Salvage | XP |
| --- | --- | ---: | ---: | ---: | ---: |
| Earth 483404 | Easy | 2m 43s | 82 | 313 | 448 |
| Earth 483404 | Medium | 3m 17s | 121 | 415 | 538 |
| Earth 483404 | Hard | 4m 30s | 238 | 638 | 673 |
| Luna 100004 | Easy | 2m 28s | 136 | 313 | 448 |
| Luna 100004 | Medium | 3m 16s | 229 | 415 | 538 |
| Luna 100004 | Hard | 4m 46s | 535 | 602 | 673 |

Hard took longer and paid more on both starts. Luna punished mistakes more heavily in these samples. A human playtest should check how often an extra tier of gear is worth risking the next boss and whether the time spent at caches feels right.

## Reproduce the checks

Run from the project root with the Development build staged under `Play/Windows`. The automated checks use isolated profiles. The squad replay uses two processes on one machine.

```powershell
.\Tools\Verify.ps1 -Packaged
.\Tools\TestLinks.ps1 -Packaged -Capture
.\Tools\TestLinks.ps1 -Packaged -Capture -Width 1920 -Height 810
.\Tools\TestLinks.ps1 -Packaged -Tour
.\Tools\TestSquad.ps1
.\Tools\TestRisk.ps1 -Seed 483404
.\Tools\TestDeepRun.ps1 -Packaged -Seed 483404 -Risk Hard -Invest -Counter -Bonus -Links
.\Tools\TestDeepRun.ps1 -Packaged -Seed 483404 -Risk Hard -Invest -Counter -Bonus -PlainLinks
```

For the paired runs the automated Vanguard starts with unrolled gear, buys upgrades, attempts dash counters and considers bonus choices. Both variants try to match equipment and use a matching action. Only the control disables charging. Damage and movement can change later drops, decisions and time under fire. The replay clock excludes time spent comparing the items. These samples measure what happened for this pilot on these routes.

### Full expeditions

All eight runs reached extraction after 36 rooms. The linked Earth runs used Hammerfall. The linked Luna run used both Hammerfall and Firestorm. The damage column shows the immediate damage attributed to the link, excluding later burn ticks. The release count includes bank shots.

| Seed | Risk | Links | Clock | Damage taken | Releases | Link damage |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| 483404 | Easy | Off | 15m 00s | 185 | 0 | 0 |
| 483404 | Easy | On | 14m 40s | 179 | 99 | 26,015 |
| 483404 | Medium | Off | 16m 41s | 153 | 0 | 0 |
| 483404 | Medium | On | 16m 12s | 200 | 134 | 37,130 |
| 483404 | Hard | Off | 27m 32s | 729 | 0 | 0 |
| 483404 | Hard | On | 25m 07s | 557 | 211 | 64,137 |
| 100004 | Medium | Off | 16m 28s | 92 | 0 | 0 |
| 100004 | Medium | On | 16m 14s | 110 | 71 | 19,231 |

The largest time difference was on Hard. The pilot saved 145 seconds and took 172 less damage. On both Medium routes the pilot saved time but took more damage. Easy and Medium are closer on the full route than on the first stop. The pilot cleared every sample, so a squad playtest is still needed to judge survival pressure and whether players will take the risk of a Hard route.

### Windows checks

- The editor and packaged game passed the verification suite. It covers 2,075 link checks, 47 impact checks, 180 gate previews, 1,440 formations, 3,072 reward drafts and 96 saved routes across all 16 possible itineraries.
- The rendered replay covered all six elements at 1440 × 810 and 1920 × 810. It charged via ordnance, a melee hit and an active ability, fired a miss, then landed a hit. The checks require the impact animation to advance and expire even when weapon traits have yet to trigger. All six practice starts passed.
- The route replay exercised inputs and captured 138 frames. The objective bonus replay passed. The accelerated campaign on seed 481537 passed four routes, 144 rooms and 212 checkpoint reloads. The campaign and the Luna control completed on rerun after the compiler released memory.
- Planet checks passed on six stops with 60 checks each for solo, host and guest. Seven reconnect sessions used 21 game processes. Multiplayer checks used local loopback. Audio playback was disabled for the automatic combat tests.

- The squad replay checks that a real scoped shot consumes the guest's private charge before attempting a second activation. Host and guest agreed on one Hammerfall, 338 bonus damage including 98 splash and a five-second cooldown. The host kept their independent charge.

### Distribution

The packaged gameplay code is at `200cdbe`. The release check matched 442 files from the repository against the test checkout, verified 55 packaged files and ran the extracted executable on an isolated profile. The extracted copy reported zero verification errors. The archive is 352,864,461 bytes.

SHA-256 for `Voidmarch-Windows.zip` is `5149AA3E1B68BFFC0CFFDD2BFB16D682883749F89A82358E0AC035F4E0EE25FA`.
