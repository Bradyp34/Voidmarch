# VOID-70 · Echo trials, weapon range and combat feedback

## Try the two trials

Launch **Echo trials.cmd**, pick Vanguard and start on Earth. Claim the first room reward, then press **E** at the floating crystal beside the exit. The [two cards](VOID-70-Trials.png) show the steps at the top. Everything below **Reward** describes the power you earn.

- For **Backblast**, press **Q** to throw your Shatter grenade in the next fight. The throw starts the eight-second timer even if you miss. Wait for [the throw to end](VOID-70-Throw.png), then [land three melee hits](VOID-70-Swing.png) with **F** before time runs out.
- For **Clock Thief**, shoot an enemy in the eye. Within seven seconds of that shot, [land two melee hits](VOID-70-Progress.png) with **F**, then dash on the ground with **Left Alt**.

You can hit the same enemy again. One swing counts once, even if it hits several enemies. Misses and other moves do not erase hits or extend the timer. If time runs out, repeat step 1 while the fight is still going. Finish the steps in time, then clear the room to collect your power.

The top line tells you what to do now. The next line previews the upcoming move or shows your trial name. If your hands are busy or the ability is recharging, watch for the button to appear. With an empty-magazine trial, fire until empty and let the reload finish. The cards and tracker show your current keyboard or [controller bindings](VOID-70-Pad.png). Open **Inventory → Echoes** for the [full checklist](VOID-70-Checklist.png). Multiplayer keeps running while you read.

## Compare guns

Run **Weapon range.cmd**, then select **Weapon range**. The [firing line](VOID-70-Range.png) has five targets. Use your normal fire, aim and reload controls. Cycle through the 24 guns with the wheel, left or right arrow, or D-pad left or right. Dedicated bindings take precedence over the arrow and D-pad shortcuts. Changing guns resets the comparison. **Use** also returns you to the firing line. This mode has a separate profile.

| Try this | What to look for |
| --- | --- |
| Shoot the [left target](VOID-70-Plate.png) below the eye. | Gold chevrons mean armor. Compare the number with an eye shot. |
| Switch to the shotgun and fire once. | [Pellets that land on the same target](VOID-70-Volley.png) add together. The damage counter totals health and shield damage actually dealt. |
| Aim the Railcaster at the middle target's eye. | A gold flare marks the eye shot. A [split shield](VOID-70-Shield.png) and a crack mean the shield broke. |
| Try an explosive weapon on the [right group](VOID-70-Cluster.png). | Compare individual targets and the overall counter. A red X marks a kill. Targets return after 1.4 seconds. |

Colors follow the damage element. A burn adds up separately from the shot that started it. The display prioritizes direct hits and shows at most six figures at once to keep sights and prompts readable. A short cue plays as the magazine runs low.

## Listen in a squad

Use the same Windows build on every PC. Stand on opposite sides of a doorway. Have one player fire while the other turns and moves behind cover. The shooter hears their own weapon immediately and sees their own damage. The teammate hears the shot from the muzzle. Compare the warning sounds for a leap, a heavy strike and a ranged attack. Watch for a shield break during a noisy fight.


## Verification on Windows

Tested the Development build on Windows with Unreal Engine 5.7.4. All pictures here are in-game captures at 1440 × 810.

| Area | Evidence |
| --- | --- |
| Editor and packaged game | Both verification runs ended with zero errors. The Echo checks covered 1,000 decks, 18 powers and 28 power checks. |
| Trial replay | The world review exercised Backblast and Clock Thief with real combat actions. The button was absent during the throw and returned before the first swing. The chart review captured 97 frames, including controller prompts. |
| Weapon range | All 24 guns fired real shots and returned a hit. Reload, cycling, reset, pause, respawn, splash, armor, shield, account and save isolation checks passed. Nine Splitbarrel pellets added up to 149.40, exactly matching the immediate health loss. The running total includes later fire damage. |
| Audio and damage | With the live mixer running and output muted, 71 checks passed for the sounds, spatial components, cover, priority and cleanup. Another 17 checks covered hit processing and the six new mono cues. |
| Two processes | Host and guest chose distinct Echo trials. Two guest hits dealt 103 total damage and broke a shield. The guest received one combined number. The host received none. Both saw the shared Crown effect and the guest's class follow-up. |
| Campaign and LAN | Three fast routes covered 216 rooms. Three 12-room combat replays covered hunts, the trial seed and Overload with Delay. Public and private lobby checks passed on loopback. |
| Other regressions | 198 impact checks, 72 exposed shots and 72 blocked shots passed. Five other practice modes covered six destinations each without saving. |

The first pass caught two descriptions over the 60-character limit. Both now fit. The co-op test also had a race when the guest finished casting and sent the follow-up before the next host check. The host now verifies that the ability opened its window immediately. The guest still waits for the cast to end. The game rules and timing remain unchanged.

### One Hard run

The automated solo pilot chose Hard and used shops on seed 483404. It cleared Earth and Luna, then died on Mars in both builds. No enemy or reward tuning changed in this pass.

| Build | Active time | Kills | Shots | Damage taken |
| --- | --- | --- | --- | --- |
| VOID-69 | 21 min 1 s | 422 | 890 | 1,234 |
| VOID-70 | 21 min | 427 | 887 | 1,214 |

One partial bot run cannot establish human difficulty, pacing or full expedition length. Tests ran on one machine. A physical gamepad, a second PC, network loss, and whether players can distinguish the cues on their own headphones still need a human playtest. The mixer test verifies component positions and gain with muted output.

### Repeat the checks

Run `Tools/Verify.ps1` in editor and again with `-Packaged`. Then use `Tools/TestRange.ps1 -Capture -Audio`, `Tools/TestRouteChart.ps1 -Capture` and `Tools/TestSquad.ps1`. Run those serially. The campaign replays use `Tools/TestCampaign.ps1 -Packaged` alone, with `-Hunts`, with `-Echoes -Seed 100746` and with `-Echoes -Junction Overload -Conversion Delay`. Further checks use TestSurgePractice, TestLobbies, TestImpacts and TestHandling. Run the last two with `-Packaged`. Use `Tools/TestVisits.ps1 -Seeds 483404` for the Hard pilot.

## Distribution

The Windows ZIP contains 49 files, 344,336,782 bytes compressed. The normal launch test, the 24-gun range and the live mixer pass all succeeded from a fresh extraction. The build excludes saves and logs.

SHA-256 `152F8F74FECB2CEA36C480C3772EDAD71DA070C5BD37D75EE5D6FB5E1A4449B0`
