# VOID-66 · Echo trials

## Try the two cards from the playtest

Launch **Echo trials.cmd** in the Windows Development build. Pick **Vanguard** and start a fresh Earth expedition. Clear room 1, take the reward and use the floating crystal beside the exit. This launcher fixes the seed at **100746** and keeps its own profile. Use **Voidmarch.exe** for ordinary random runs.

Each card gives you a task at the top and a reward below. Choose **one**. Start the steps after combat begins in the next room. Look on the left for your next move, current controls, hits and time left. The time limit covers the whole sequence.

| Trial | Default keyboard and mouse | Default controller |
| --- | --- | --- |
| Backblast · 8 seconds | Press **Q** to throw your grenade or cast your spell. Land three **F** swings. | Use **LB**, then land three hits with the right stick button. |
| Clock Thief · 7 seconds | Shoot an enemy in the eye with **left click**. Land two **F** swings. Dash with **Left Alt**. | Shoot the eye with **RT**, land two hits with the right stick button, then press **D-pad down**. |

Backblast starts on the throw or cast, even if it misses. Clock Thief starts on the eye shot. A swing that catches multiple enemies counts once. Hitting the same enemy with separate swings works. Kills are optional.

If you run out of time, start with step 1 again during the same fight. Other actions do not reset or extend your time. After you finish the steps, clear the room to collect the reward. The cooldown in the reward section applies to the power after you earn it.

![Backblast and Clock Thief with keyboard prompts](VOID-66-Vault.png)

[Controller prompts](VOID-66-Pad.png) · [Clock Thief after the first melee hit](VOID-66-Progress.png)

## What to check

- Compare the card with the currently equipped grenade, spell or active ability. Change a binding and check the matching prompt.
- Try a melee swing before the Clock Thief eye shot. The timer should stay idle. Shoot the eye and land one melee hit. Look for **1 / 2**, then dash after the second hit.
- Let the timer expire and retry. Check that completion replaces the timer with a reminder to clear the room.
- Reopen the crystal before leaving the gate to review your accepted trial. The other choice should be dimmed.

## Automated checks

The Windows Development replay uses a separate profile. Run `Tools/TestRouteChart.ps1 -Capture` against the staged build to reproduce the 63 frames. The final six cover the two cards, controller selection, the opening step, one of two melee hits, dash and completion. These captures use scripted combat events and controller mode. Physical controller feel still needs a playtest.

The Echo verifier compares the card and combat steps for 1,000 seeds across six planets and three vaults per planet. It checks the first valid action, out-of-order actions, expiry, retry, completion and inventory results. The same ordered sequence drives the host and the UI.

The packaged two-process loopback check passed on the host and guest with different personal trials. The 12-room Earth combat run on seed 483404 earned Pinpoint and missed Double Down and Black Magnet. All three resolved correctly. The extracted Windows package passed verification on the same seed.

Windows Development ZIP SHA-256 `1B03A610F7DD704F1062E63D3DE62D3ABF969E2A1D5C3C64F766CBCA88B2B82B`
