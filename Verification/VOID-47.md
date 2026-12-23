# VOID-47 · Controller, dash and squad

[Playtest issue](https://bradypprivate.atlassian.net/browse/VOID-47) · [Player guide](../README.md) · [Armory and melee](VOID-46.md)

## Gameplay settings

![Gameplay preferences in the controller menu](VOID-47-Gameplay.png)

Open **Settings → Gameplay** from the title, the base or the field menu. Press **A** or click a preference to switch it. Use **Controls** for bindings and **Display & sound** for graphics, audio and HUD options. Changing a mode affects both input devices. Inversion and the double-tap shortcut apply only to the controller.

| Action | Default | Controller | Keyboard and mouse |
| --- | --- | --- | --- |
| Look up | Normal | Right stick up | Mouse up |
| Sprint | Toggle | Click LS while moving forward | Tap Shift while moving forward |
| Crouch | Toggle | B | C or left Ctrl |
| Aim down sights | Hold | LT | Right mouse |
| Dash | Press | D-pad Down or double-tap B | Left Alt |
| Inspect squad | Select a player | Menu → Squad | P → Squad |

Up and down on the D-pad and left stick now use one repeat timer. The first step is immediate, with a 0.38 s delay before the next step and 0.13 s between repeats. The wheel still scrolls independently. Pressing B to leave a menu does not start a crouch or a dash.

### Dash

![Dash state and remaining cooldown while moving](VOID-47-Dash.png)

A single controller crouch press takes effect immediately. A second press within 0.28 s restores the prior stance and requests a dash. The shortcut follows a remapped crouch button. Disable **Double-tap crouch to dash** if you only want the dedicated binding. A previous custom assignment on D-pad Down or Left Alt takes priority and leaves that device's dedicated dash button unbound.

Move to dash in that direction or stand still to go forward. Each dash covers about 3.6 m on level ground in 0.18 s. It costs no sprint energy and gives no invulnerability. The character must be grounded, alive and outside the entry countdown. The cooldown lasts 2.4 s. The guest predicts movement and the host checks the request against the current room, cooldown and character state.

## Squad

[Open the field menu](VOID-47-Pause.png) and select **Squad**. Pick another player with the stick, D-pad, keyboard or mouse. Your own operator appears first. Session numbers distinguish players using the same character. Multiplayer combat continues in the background.

![Squad equipment and upgrades in the Windows build](VOID-47-Squad.png)

This screenshot uses a disposable player with example equipment and upgrades in the actual menu. The multiplayer check uses two local game processes with distinct kits. The loadout shows the selected player's current gun and magazine, melee weapon, ordnance, rolled properties, active and passive abilities, timers, relics, stat bonuses, augment and class path.

## Verification

Unreal Engine 5.7.4, Win64 Development. These tests used isolated profiles and simulated controller events. They leave physical button feel, Bluetooth latency, remote networks and Shipping for later playtests.

| Check | Result |
| --- | --- |
| Extracted Windows build | 209 baseline checks passed, including legacy binding migration, input modes, squad data and dash collision. |
| Controller input | 58 checks passed headless and in the rendered game at 1280 × 960, 1440 × 810 and 3440 × 1440. Covered both Y directions, held D-pad up and down, menu exits, sprint and aim toggles, hold crouch, single and double B, and the dedicated dash bindings. |
| Settings on disk | Two ordinary Development launches changed controls and reloaded them. Both sets of bindings could be reset independently of the mode switches. Ammo trace 32, 32, 31, 30, 29, 28. |
| Movement | Straight and diagonal dashes traveled 360.2 cm at 30 and 120 Hz respectively. The rear wall stopped the 60 Hz test at 145.0 cm. The cooldown blocked repeated requests. |
| Weapon handling | 72 weak point hits and 72 blocked shots across 72 cases, plus 2,253 pose samples and melee checks for all five weapons. |
| Local multiplayer | The host observed guest displacement and cooldown. After recovery the guest opened Squad and selected the host with a distinct weapon, relic mask, specialization and salvage total. |

### Reproduce

Run the following in PowerShell from the project directory with a staged Development game in `Play/Windows`. The squad test starts two processes on the same computer. Use a fresh test profile for manual preference checks.

~~~powershell
.\Tools\Verify.ps1 -Packaged
.\Tools\TestControlsPersistence.ps1
.\Tools\TestControllerDisplays.ps1 -Sizes @('1280x960','1440x810','3440x1440')
.\Tools\TestHandling.ps1 -Packaged
.\Tools\TestSquad.ps1
~~~

### Windows package

The archive includes 42 runtime files and no player profiles, logs or debugging symbols. The extracted binary matched the tested game binary. The updated quick start is beside the launcher.

| File | Bytes | SHA-256 |
| --- | ---: | --- |
| `Voidmarch-Windows.zip` | 325,214,908 | `e386c0ae666d1573e6b14ba46aba14d3e876666004d02d91978b6ddfc54367ba` |
