# VOID-31 · Controls and accessibility

## Play with a controller

Prompts use Xbox button names and follow the last active input. Keyboard and mouse remain available. Open **Settings → Controls** from the title, field menu or base. The two tabs store independent layouts.

| Context | Default inputs |
| --- | --- |
| Menus and rewards | D-pad or left stick to browse, A to select, B to go back. LB / RB or D-pad left / right changes tabs. Right-click also goes back. |
| Base and field | Left stick moves, right stick looks. Hold LS moving forward to sprint. A jumps, hold B to crouch. Y interacts. Hold Y to revive. |
| Combat | Hold LT to aim, RT to fire. X reloads. RS strikes. LB casts ordnance and RB uses the tactical. |
| Map and inventory | Hold View for the map. D-pad up opens inventory, B closes it. Menu opens the field menu. |
| Debrief as host | A or Enter returns to base. Y or M returns to title. Both buttons also accept a click. |

Choose a binding, then press the new input. **P, Esc or Menu** cancels capture. If the input is in use, inspect both proposed assignments. Confirm with A or Enter, or cancel with B or Esc. On a highlighted row, **X or Delete** clears the binding. X remains assignable while listening. Restore defaults at the end of either list to reset only that device. Menu navigation, analog axes and pause are fixed so they remain available even with an empty layout.

The HUD size setting changes the in-field interface and menu body text. High contrast brightens secondary text, darkens backing panels and increases attack outlines. When a pending strike covers your position, **EVADE** names the attack. A bar fills toward impact. The warning remains over the expanded map. Motion at zero preserves recoil and gameplay animations.

## Automated check

Run the Windows game with a disposable user directory. Keep physical controls idle during the scripted sequence.

```powershell
& .\Voidmarch.exe -VMVerify -VMControls -UseFixedTimeStep -FPS=60 -windowed -ResX=1280 -ResY=720 -VMPictures -log
```

Look for `VM CONTROLS COMPLETE errors=0` and a successful process exit. The script drives simulated controller, keyboard and mouse-button events through PlayerController. It positions the player at each station, injects a connection change during rebinding, checks the layout and settings through a separate `Saved/VMControlsVerify.ini`, opens the base map, deploys, aims, shoots, opens inventory, pauses, forces a debrief and returns to title. Screenshot requests use the `Controls-` prefix in `Saved/Review`. The geometry assertions cover minimum margins and debrief targets. They cannot assess visual legibility.

## Windows results

The packaged controller route passed 36 checks at each of 1280×720, 1280×960, 1920×1080, 3440×1440 and 3840×2160. [TestControllerDisplays](../Tools/TestControllerDisplays.ps1) checks the dimensions of all four PNGs per resolution. It captures the conflict, settings, base map and debrief with an isolated profile. Inspect the images in `Saved/Controls`. The scripted route checks 115% HUD size, high contrast, zero camera motion and mute.

[TestControlsPersistence](../Tools/TestControlsPersistence.ps1) passed two separate launches using the same disposable user directory and the ordinary settings file. It checked seven options, unbinding and firing with reassigned mouse and controller inputs. The ammo trace was 32, 32, 31, 30, 29, 28. The original mouse trigger stopped firing after remapping. Both original triggers fired again after resetting the devices.

## Manual checks still required

- Repeat at 1280×720, 1280×960, 1920×1080, 3440×1440 and 3840×2160. At 85%, 100% and 115%, check all six stations, title, reward, pause, settings, maps, records and debrief. Click each tab, first and last visible rows and both debrief actions. Check for clipping, stale highlights and overlap at maximum text size.
- In a regular session, reassign mouse fire and controller ordnance, reject a conflict, accept one and clear two actions. Change volume, motion, contrast, stick speed and HUD size. Quit, relaunch, verify actual input and values, then restore each device separately.
- Unplug a physical controller while browsing, awaiting a binding, confirming a conflict, aiming, firing and reviving. Expect no accidental choice, held action or changed binding. Continue with keyboard or mouse, reconnect, release sticks and buttons and resume with the controller.
- Run a room and reward on each device. Check movement, aim, reload, ordnance, tactical, melee, drops, cache, fabricator, map, inventory and gates. Compare normal and grayscale views during simultaneous incoming attacks and friendly fields. At zero motion verify the warning survives while aiming, reloading and holding the map. At mute listen for shots, footsteps, interface, reload and ability cues. Restore volume and repeat.
- On a LAN guest, disconnect and rejoin the host using the same profile. Check saved settings, controller prompts, revive interruption, host-only debrief return and the guest's return to the base. Test physical reconnection separately from network recovery.
