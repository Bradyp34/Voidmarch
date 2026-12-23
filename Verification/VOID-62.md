# VOID-62 · Weapon conversions

## Try it on Earth

Clear the depot after the first boss and claim the reward. Find the Fabricator and use **E** or **Y**. Press **Tab** or **RB** twice to open **Conversions**. Highlight a row to see how it works. Confirm with **Enter** or **A**.

![Two free options and Standard with a shot preview](VOID-62-Depot.png)

Every depot offers two patterns to the squad. Each pilot can equip one for free. Across the first two depots you'll see all three. You can back out to keep your current pattern even if it isn't offered. Choosing **Standard** restores full direct damage for free.

The selection carries across gun swaps, gates and a push to another planet. Extraction or defeat clears it. Check **Pause → Squad** to compare loadouts. The host's **Archive → Mods** records each pattern on its first shot in combat. Previewing, equipping and practicing in the lobby leave the entry hidden.

| Pattern | Try this | Direct hit cost |
| --- | --- | --- |
| Bank shot | Aim at a floor or wall. A single bounce carries 180% of base damage and can land a weak hit. | −18% |
| Fork shot | Hit a central enemy. Up to two other enemies within 12 m and in sight of the impact take 60% of base damage each. | −15% |
| Aftershock | Land two body hits or two weak hits on the same target within 2.4 s. A shock worth 125% of one base shot lands 0.35 s later. | −15% |

### Bank shot

Aim down sights. Move the reticle along the ground until the dotted path meets the enemy. Green predicts a hit and gold predicts a weak hit. The preview follows the center ray. Movement of the enemy can still spoil the shot.

![Sight picture with a gold predicted weak hit](VOID-62-Guide.png)

A banked shotgun blast commits the whole volley. A launcher carries its blast to the reflected impact. There is no second bounce.

[View a ricochet in flight](VOID-62-Bank.png)

### Fork shot

Draw enemies out from behind cover. Two amber paths show which neighbors took damage. The number at the crosshair includes simultaneous hits. Consider switching at a depot before a fight against a lone target.

![One pulse rifle shot splitting into two nearby enemies](VOID-62-Fork.png)

### Aftershock

Follow the pink prompt. Hitting another enemy or switching between body and weak hits starts a new pair. Swapping guns clears an unfinished pair, even if the replacement is the same model. Pellets from one trigger cannot complete a pair.

![A marked enemy with the time remaining for the second weak hit](VOID-62-Prime.png)

[View the shock burst](VOID-62-Shock.png) · [Undiscovered Archive](VOID-62-Hidden.png) · [Completed Archive](VOID-62-Archive.png)

## Live combat comparison

Windows Development, Unreal Engine 5.7.4, seed 483404, Mender with a pulse rifle, Easy at every gate. All four automated pilots extracted from Earth. The first depot offered Aftershock and Bank shot. The second offered Bank shot and Fork shot. The comparison uses route chart stops 9–12, including the last depot, so every pilot had a chance to equip the requested pattern.

| Pattern | Shots | Additional or reflected hits | Enemies | Damage taken | Combat time |
| --- | ---: | ---: | ---: | ---: | ---: |
| Standard | 435 | 0 | 58 | 22 | 108.13 s |
| Bank shot | 409 | 212 | 58 | 22 | 115.05 s |
| Fork shot | 504 | 116 | 59 | 0 | 126.67 s |
| Aftershock | 409 | 133 | 58 | 22 | 104.50 s |

The pilot aims at weak points and attempts floor reflections when equipped. Timing changes the number of reinforcements. These figures cover one seed, one loadout and one difficulty. In particular, Fork shot hit plenty of neighbors but took the longest. Check whether its spread damage earns its slot during a human run on Hard.

An earlier tuning pass took 565 shots with Bank shot, 560 with Fork shot and 471 with Aftershock. Reflections can now land weak hits, forks reach farther and hit harder, and the delayed strike lands sooner with a larger payoff.

## Checks

- The packaged conversion fixture passed 139 checks. The test also walked 512 seeds for rotating offers and checked one Aftershock pair per two triggers on all 24 guns.
- In the same formation, a standard pulse weak hit dealt 49.68 and a banked weak hit dealt 89.42. Fork shot dealt 42.23 to the primary and 16.20 to each flank. Two matched weak hits with Aftershock dealt a total of 118.21 including the shock.
- Cover blocked the second path. One reflected volley spent one round. Splitbarrel and Frostbite used the target's respective elemental responses. Cinderburst exploded at the reflected contact and left an open sky miss harmless. A recycled enemy slot could not inherit a delayed hit.
- The squad replay used a host and a guest on one computer. Both observed Bank shot on the host and Fork shot on the guest. The host rejected stale, distant and unavailable offers. Both reported only the fired pattern discovered. Separate PCs and network latency remain untested.
- The eight captures above use a controlled encounter in the packaged game at 1440 × 810. The campaign comparison used ordinary generated levels.
- A second Aftershock run also took Overload, earned Pinpoint and completed Earth. The pilot missed the Double Down and Black Magnet trials. Three accelerated routes covered 216 stops across six planets.
- The controller replay passed 60 checks at 1440 × 810. All six weapon families had zero measured ADS center and front sight error in the packaged verifier. Route input passed. Lobby admission and three sessions covering push, wipe and extraction passed on loopback.
- Resuming at the depot restored the conversion. Returning to base, wiping and launching a fresh run restored Standard. Discoveries survived the wipe. The live campaign checked extraction cleanup.
- The Development ZIP contained 43 files. The extracted executable matched the staged binary and passed verification on seed 483404. Two fresh fixtures generated by VOID-44 and VOID-59 passed the version 3 and version 4 checkpoint tests. Each retained the original encounters, gate, host, kit, timers, pickup and expedition progress. No player saves were used.

The SHA-256 digest of the playtest ZIP is `91BF457FC627B4B2BC9BF14C97095F3FFBAAD9ACD2F100B8CCAA0DF17F85D740`.

## Reproduce

Build the Editor and Windows Development targets using the [project instructions](../README.md#build-from-source). Run from the project root in PowerShell 7.

~~~powershell
.\Tools\Verify.ps1
.\Tools\Verify.ps1 -Packaged
.\Tools\TestConversions.ps1 -Capture
foreach ($pattern in 'Standard','Bank','Fork','Delay') {
    .\Tools\TestCampaign.ps1 -Packaged -Seed 483404 -Conversion $pattern
}
.\Tools\TestCampaign.ps1 -Packaged -Junction Overload -Echoes -Conversion Delay
.\Tools\TestCampaign.ps1 -Packaged
.\Tools\TestSquad.ps1
.\Tools\TestControllerDisplays.ps1 -Sizes 1440x810
.\Tools\TestLobbies.ps1
.\Tools\TestExpedition.ps1
.\Tools\TestRouteChart.ps1
~~~

Use **Delay** to select Aftershock in the test script. The script writes a separate report for each pattern in `Saved/Campaign`. Automated tests use separate profiles. Use the same Windows build on each machine for a squad playtest.
