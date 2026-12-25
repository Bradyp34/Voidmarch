# VOID-83 · Perfect dodges

[Issue](https://bradypprivate.atlassian.net/browse/VOID-83) · [Routes and risk](VOID-77.md) · [Destination atlas](VOID-78.md) · [Masteries](VOID-82.md)

## Try it in a fight

Move sideways on the ground. [Check the controls in the field menu](VOID-83-Pause.png). When a white arrow appears on the red warning arc, press **Left Alt**, **D-pad down** or **double-tap B** to dash out of the attack. Watch for **Perfect** beside the dash cooldown and listen for a short sound. You can keep aiming through the sights.

Try dashing along a beam instead. If it still hits you, you take damage. Leaving early is safe, but the counter only fires when you escape a hit at the last moment. In a crowd you get at most one counter per dash.

![A white arrow on the red arc above the target marks the timing](VOID-83-Cue.png)

**Vanguard** can pin the attackers left behind. Try it next to a group, then turn and fire. **Mender** heals the pilot with the lowest percentage of health within 12 m, including Mender. Try it with a wounded teammate in sight.

![Field stitch leaves the sight clear when Mender escapes the attack](VOID-83-Mender.png)

## What the game checks

The host checks the pilot's starting position against the attack at impact, including its reach, height and cover rules. The dash must start within 0.34 seconds of impact and move the pilot at least 65 cm horizontally. An attack that would have missed anyway gives no reward. The host waits until the impacts for that frame resolve. A hit can cancel the counter even if a guard absorbs the damage.

Dashing has the same movement, cooldown and vulnerability as before. The arrow estimates time to impact and requires a ready dash. It doesn't tell you which direction is safe. Large attacks may need more distance. Returning to base or changing rooms clears the timing window.

![Vanguard's counter in operator selection](VOID-83-Roster.png)

<details>
<summary>Counter reference for all 14 operators, including secret operators</summary>

| Operator | Counter | Effect |
| --- | --- | --- |
| Vanguard | Ram lock | Pin up to two foes within 5 m of the start for 1.6 seconds. Bosses break free sooner. |
| Mender | Field stitch | Restore 14 HP to the most wounded pilot in sight within 12 m. |
| Strider | Fleetfoot | Refill stamina and run 27% faster for 2.5 seconds. |
| Pyre | Cinder trap | Ignite up to three foes within 5 m of the start. |
| Catalyst | Short fuse | Cut three seconds from both active and ordnance cooldowns. |
| Aegis | Supply dome | Refill a quarter of each nearby pilot’s magazine. |
| Sentinel | Forked bolt | Shock up to two foes within 20 m for 75 base damage each. |
| Rime | Rimebite | Deal 60 base cold damage within 20 m and freeze a vulnerable foe for two seconds. Bosses thaw sooner. |
| Vesper | Stolen breath | Deal 85 base void damage to a foe within 18 m and restore 8 HP. |
| Vector | Jetstream | Nearby pilots move 27% faster for two seconds. |
| Warden | Spore trail | Poison up to four foes within 3 m of the dash path. |
| Harrier | Parting shot | Hit the farthest visible foe within 32 m for 160 base damage. |
| Relay | Quick relay | Cut two seconds from nearby pilots’ active cooldowns. |
| Bastion | Reprisal | Hit a foe within 20 m for 100 base damage, doubled against shields. |

Squad boosts reach 12 m, require line of sight and include the player who dashed. Damage uses the operator's build and target defenses.

![A successful Warden dash in a staged fight](VOID-83-Warden.png)

</details>

## Windows development checks

The editor and packaged checks used UE 5.7.4 on one Windows PC, with disposable profiles. The movement replay used seed 483404 at 60 simulated frames per second. The packaged renderer captured the warning and 14 successful dodges at 1440 × 810, alternating between hip fire and aiming.

- All 12 rule checks passed, including loading the three sounds, expiry, leaving the room, a guarded hit, the safe area and a blocked dash. All 28 effect checks and 158 visual checks passed. The most detailed effect used 352 triangles.
- Each operator escaped one rail strike 0.15 seconds after starting a sideways dash. Each earned exactly one counter. Standing still or dashing along the beam cost 27 HP. An early dash and a start behind solid cover avoided damage. None of these four cases triggered a counter.
- The packaged checks covered 180 chart previews, 1,440 formations, 3,072 reward drafts and 2,304 enemy family cases across ten destinations. They verified 30 local enemies, 20 bosses and 40 boss attack patterns. The host could not choose the next destination.

The test sessions run with sound muted. Verify the balance between the confirmation sound, gunfire and incoming attacks in a live squad.

## Squad check

One Windows PC ran separate host and guest processes over loopback. The guest used a normal dash request. The host resolved two simultaneous bites after seeing the guest move 167.9 cm. Both peers recorded 100 HP for the guest, one Reprisal worth 100 damage credited to the guest, and zero counter damage credited to the host. Only the guest saw a personal confirmation. Use matching builds for LAN. Protocol 16 filters out previous versions.

Rejoin checks passed in seven sessions across 21 processes on this PC. The route input replay passed and the renderer captured all 138 expected review frames plus all 14 operator previews. I inspected the operator selection screen, the field menu, the atlas, the second gate, the timing arrow, hip fire and aiming.

Solo, host and guest each passed 54 planet checks across six stops. Two accelerated campaign tests covered eight routes and 288 rooms, including 424 checkpoint reloads with combat skipped. The additional combat replay cleared six rooms with Echo trials, Overload and Delay. The mastery and boss replays passed, including 80 boss captures.

A multiplayer playtest on separate PCs is still needed. Compare cue timing as host and guest, especially when dodging through overlapping attacks. Check whether the support effects are easy to notice from a teammate’s perspective.

## Risk and pacing

Start a fresh expedition. The game picks [six stops from ten destinations](VOID-83-Atlas.png). All pilots follow the same itinerary. Each planet starts with a common landing. Pick a risk after room 1 for rooms 2–4. Use the depot after the first boss and choose again for rooms 5–6. The bosses are in rooms 3 and 6.

![A risk choice at the gate shows the commitment and broad reward tier](VOID-83-Risk.png)

### Full expeditions

The solo Mender used the [invested build policy](VOID-82.md) and chose the same risk at both gates on every planet. The dash policy waits briefly for some incoming attacks and attempts a grounded dash when there is a clear path. The standard policy moves out of danger without requesting a dash. Times cover simulated combat only. Damage taken counts health lost even if restored later. The comparisons include differences in movement, timed objectives and the resulting builds. They cannot isolate the healing effect of Field stitch.

| Start and seed | Risk | Movement | Rooms | Combat | Damage taken | Counters | Dashes |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: |
| Earth 483404 | Easy | Dash | 36 | 16m 26s | 298 | 5 | 8 |
| Earth 483404 | Medium | Dash | 36 | 18m 49s | 292 | 7 | 20 |
| Earth 483404 | Hard | Dash | 36 | 26m 40s | 597 | 45 | 79 |
| Earth 483404 | Hard | Standard | 36 | 23m 06s | 777 | 0 | 0 |
| Luna 100004 | Hard | Dash | 36 | 24m 32s | 225 | 34 | 53 |

The two Earth Hard attempts differed by 214 seconds. Neptune's timed objective accounted for 165 of those seconds. The dash pilot spent 207 seconds there and the standard pilot spent 42. Check whether players can identify the next rod and reach it while evading. Both pilots finished that room at full health. The timing rules are unchanged.

Across the entire Earth run, the dash pilot on Medium took six less damage than on Easy. The dash pilot on the Luna route took less damage on Hard than the same pilot on Earth took on Easy. Treat these as individual route samples. Difficulty, rewards, build choices and objective layouts all affect survival. A human squad should compare several seeds before drawing conclusions about overall balance.

### First planet with starting gear

The single-planet tests kept the same pilot, starting equipment and input policy on each landing. All six attempts extracted after the second boss. The results below are observed totals across six rooms. There is no fixed payout shown at a gate.

| Start and seed | Risk | Combat | Damage taken | Salvage earned | XP |
| --- | --- | ---: | ---: | ---: | ---: |
| Earth 483404 | Easy | 2m 43s | 82 | 313 | 448 |
| Earth 483404 | Medium | 3m 17s | 121 | 415 | 538 |
| Earth 483404 | Hard | 4m 30s | 238 | 638 | 673 |
| Luna 100004 | Easy | 2m 28s | 136 | 313 | 448 |
| Luna 100004 | Medium | 3m 16s | 229 | 415 | 538 |
| Luna 100004 | Hard | 4m 46s | 535 | 602 | 673 |

### Repeat the tests

From the project with a Win64 Development package in `Play/Windows`, run the following in PowerShell 7. The tests write to disposable profiles.

~~~powershell
./Tools/Verify.ps1 -Packaged
./Tools/TestEvade.ps1 -Packaged -Capture
./Tools/TestSquad.ps1
./Tools/TestRejoin.ps1
./Tools/TestPlanets.ps1 -Packaged
./Tools/TestCampaign.ps1 -Packaged -Seed 481537
./Tools/TestCampaign.ps1 -Packaged -Seed 100004
./Tools/TestCampaign.ps1 -Packaged -Echoes -Junction Overload -Conversion Delay
./Tools/TestMastery.ps1 -Packaged -Capture
./Tools/TestRuptures.ps1 -Packaged -Capture
./Tools/TestRouteChart.ps1 -Capture
./Tools/CaptureOperators.ps1
./Tools/TestRisk.ps1 -Seed 483404
./Tools/TestRisk.ps1 -Seed 100004
foreach ($Risk in 'Easy','Medium','Hard') {
    ./Tools/TestDeepRun.ps1 -Packaged -Seed 483404 -Risk $Risk -Invest -Counter
}
./Tools/TestDeepRun.ps1 -Packaged -Seed 483404 -Risk Hard -Invest
./Tools/TestDeepRun.ps1 -Packaged -Seed 100004 -Risk Hard -Invest -Counter
~~~

## Windows archive

The build matched all 428 checked inputs across source, tools, configuration, the project descriptor and audio. The 54-file ZIP was extracted to a new folder. The extracted launcher completed verification with zero errors on a disposable profile. Use this build on every squad PC.

- Archive size is 352,763,883 bytes.
- SHA-256 is `FB6B856D7B8BAEBB63138C8BD50CD5C01B83542EBE87DEBCF832BEE80D118E6D`.
