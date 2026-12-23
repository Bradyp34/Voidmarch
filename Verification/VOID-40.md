# Earth to the Outer Ruins

Start **Play → Mission launch → Earth**. Earth, Luna and Mars are open on a fresh profile. The globe previews the rest of the route. **Planet tour.cmd** still lets a solo player practice a destination directly in the Development build without touching the campaign.

## Make the call at the ship

[Launch globe](VOID-40-Launch.png) · [Extract](VOID-40-Extract.png) · [Replace a checkpoint](VOID-40-Restart.png)

![Pushing from Earth to Luna with three bonus points and two at risk](VOID-40-Push.png)

Defeat the last boss, claim a reward, clear the final depot and gather at the center gate. Press **E** as host. You can close the menu and finish shopping before deciding. The ship checks the squad again on confirmation.

- **Extract** ends the run and banks the displayed bonus. With the squad back at base, a new expedition starts on Earth with a fresh loadout.
- **Push deeper** keeps the seed, weapons, rolls, upgrades, relics, class progression, escalating shop prices and salvage. Health and ammo refill. The next landing is a checkpoint. Each push adds 8% enemy health and 5% arrival pace to the normal progression curve. The 220 ms minimum spawn interval still applies.
- **Continue expedition** resumes the saved run. Using the field menu to return to base suspends it. Starting over requires confirmation. Abandoning a run pays the same fraction of the carried bonus as a wipe.

| Planet completed | Extract now | Next destination | If wiped there, keep | Lose |
| --- | ---: | --- | ---: | ---: |
| Earth | 3 | Luna | 1 | 2 |
| Luna | 8 | Mars | 4 | 4 |
| Mars | 15 | Europa | 7 | 8 |
| Europa | 24 | Asteroid Belt | 12 | 12 |
| Asteroid Belt | 35 | Outer Ruins | 17 | 18 |
| Outer Ruins | 48 | End of expedition | — | — |

These are cumulative ship bonuses on an uninterrupted Earth start. Cashing out is the only option at the end of the route. A wipe banks half the carried bonus rounded down. XP, boss points, purchases in the Archive and prior unlocks are safe. Each destination's first final-boss kill grants two immediate points and opens the next planet if it was locked. This includes kills before the last wave is cleared. The account tracks each first-clear award once.

## Saves

Before upgrading, keep a copy of the entire Saved directory. Schema 2 reads older GVAS and VMCP v1 saves, including banked transfers. It preserves existing route access, opens at least through Mars and starts legacy kits with zero ship bonus. An existing checkpoint on another world can still be resumed. A v1 game cannot update a v2 save.

## Verification

Use PowerShell 7 in a checkout with a Windows Development package.

~~~powershell
.\Tools\Verify.ps1 -Packaged
.\Tools\TestCampaign.ps1 -Packaged -Seed 483404
.\Tools\TestCampaign.ps1 -Packaged -Seed 483404 -Combat
.\Tools\TestPlanets.ps1 -Packaged
.\Tools\TestEconomy.ps1 -Crew Solo -Route Hard -Strategy Shop -Seed 483404
~~~

The fast campaign exercises Easy, Hard and mixed routes. It positions the player and advances waves. Live combat uses regular timing on Earth. The economy pilot uses the new push rules for both price policies. A scripted player is useful for comparing rewards and cannot establish human difficulty.

### Results on seed 483404

Windows Development completed three six-planet routes with 216 rooms, 159 checkpoint reloads, 15 pushes and three final extractions. A separate live Earth pilot extracted with 91 kills, 158 shots and 201 damage taken. On the six-world planet test, solo, host and guest agreed on all 48 objective, boss, recovery and extraction events.

The current-price solo Hard shop pilot finished with 1,084 kills and 1,928 shots, taking 937 damage in 2,742 simulated seconds. It finished without a down. The previous [pressure test](VOID-38.md) took 824 damage, including zero in the Outer Ruins. The new route took 90 damage there. The new pilot stays on the expedition between planets and skips base purchases. These comparisons include both the increased pressure and the change in the pilot's behavior.

| World | Kills | Shots | Damage taken | Carried on arrival | Available at ship |
| --- | ---: | ---: | ---: | ---: | ---: |
| Earth | 118 | 186 | 195 | 0 | 3 |
| Luna | 143 | 233 | 280 | 3 | 8 |
| Mars | 168 | 296 | 255 | 8 | 15 |
| Europa | 193 | 318 | 78 | 15 | 24 |
| Asteroid Belt | 218 | 401 | 39 | 24 | 35 |
| Outer Ruins | 244 | 494 | 90 | 35 | 48 |

Measure extraction decisions, first-clear times and deaths on fresh human runs before adjusting the curve. The short scripted time omits player deliberation and exploration.
