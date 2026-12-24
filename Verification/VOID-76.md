# VOID-76 · Reading a run

## Try a pickup

Stand beside a dropped weapon, blade, grenade or spell. **Equipped** stays on the left. **Found** is the item on the ground. Press your Use button only if you want the swap. At the cache or fabricator, **Offer** is the highlighted choice.

![Equipped and found Shatter grenades](VOID-76-Shatter.png)

The level 1 Shatter grenade has a larger blast radius than the level 2 grenade. It does less damage, replaces the 0.5 second stun with a 0.8 second root and leaves the cooldown alone. The green plus and red minus identify the new and lost effects. These symbols describe a swap. Root and stun do different things.

- Chevrons compare matching stats. A shorter reload or cooldown gets a green up arrow. Healing and damage are separate stats with no ranking between them.
- Matching bonuses line up even if the game rolled them in a different order. The numbers above include your equipment rolls and relevant kit upgrades.
- The damage number is for a base hit or a full shot before enemy defenses, distance falloff, critical hits and conditional effects. The strip below shows the extra power on a found item.

## Screen tour

| Screen | What to check |
| --- | --- |
| [Title](VOID-76-Title.png) and [armory](VOID-76-Armory.png) | Follow the gold outline. Inspect an ability and check that the detail panel follows your selection. |
| [HUD](VOID-76-HUD.png) and [area map](VOID-76-Map.png) | Watch a cooldown, then hold the map key. Compare the symbols along the bottom with the markers on the map. |
| [Cache](VOID-76-Cache.png) and [fabricator](VOID-76-Service.png) | Browse an offer, inspect the result of a purchase and check the salvage you would keep. |
| [Surge tree](VOID-76-Tree.png) and [trials](VOID-76-Trials.png) | Follow the branch to a skill. At the vault, compare the challenge with its reward. Combat only shows completion status. |
| [Route](VOID-76-Route.png) and [debrief](VOID-76-Report.png) | Check how many rooms your choice locks. At the end, review recent damage, squad totals and your final gear. |

## Verification

- The editor and Win64 Development builds passed the game verification suite. An equipment check applies all 41 offers in turn to a test kit, then compares the resulting gear to the preview. Separate fixtures check the exact Shatter swap above and a switch from damage to healing.
- At 1280 × 720 the loadout and campaign replays produced 42 captures. At 1440 × 810 the route and world replay checked 121 named frames, including controller prompts and the Shatter comparison with high contrast and a 115% HUD. These checks confirm the files were created. Selected frames were visually inspected.
- The route input replay exercised controller and keyboard choices. The range replay covered 24 guns, 12 grenades and spells, and five blade attacks. Lobby, squad and finish tests used separate game processes on loopback, including guest rejoin and personal damage reports.
- No physical gamepad or separate PCs were tested. In a live squad, check long binding names, map labels around players and comparisons during combat.

### Run locally

Use a staged Win64 Development build in `Play/Windows`. The interface and chart tools write screenshots to separate folders under `Saved`. Run each command from the project root in PowerShell.

~~~powershell
./Tools/Verify.ps1
./Tools/Verify.ps1 -Packaged
./Tools/TestInterface.ps1 -Width 1280 -Height 720
./Tools/TestRouteChart.ps1 -Capture
./Tools/TestFinishes.ps1 -Packaged
./Tools/TestSquad.ps1
./Tools/TestLobbies.ps1 -Capture
./Tools/TestRange.ps1 -Capture -Audio
~~~

The Windows playtest ZIP has SHA-256 `355C2DDE4EADD3CC67267698A4F832926AD6F0921DF693EE7A0526393012B6C7`.
