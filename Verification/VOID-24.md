# VOID-24 · Weapon identity and reloads

[Watch both perspectives with sound](VOID-24.mp4) · [Earlier handling replay](VOID-23.mp4) · [Return to the roadmap](../ROADMAP.md)

![Six support-hand poses during removal](VOID-24.png)

## How each weapon handles

Each of the first six Armory entries is available on a fresh save. Higher-tier variants inherit the family action. The times below are the base reload durations with no perks, buffs or weapon modifiers.

| Video start | Firearm | Support hand and feed | Base reload |
| --- | --- | --- | --- |
| 0.0 s | Pulse rifle | Pull the curved magazine straight down, tip the spine forward and seat it | 1.43 s |
| 4.6 s | Splitbarrel | Turn the paired shells sideways, insert the carrier and cycle the pump | 1.82 s |
| 9.2 s | Railcaster | Slide the long sabot left out of its rails and close the action | 1.67 s |
| 13.8 s | Spore needler | Pull three luminous ampoules diagonally and snap the clip home | 1.46 s |
| 18.4 s | Rift beam | Twist the cylinder out, replace it and turn the locking collar | 1.78 s |
| 23.0 s | Cinderburst | Rock the drum off its lug and rotate the brass timing mark into position | 2.03 s |

The [pose code](../Source/Voidmarch/VMWeaponPose.cpp) drives the first-person weapon, the operator’s external rig and the loadout preview from shared socket positions. The right hand holds the trigger grip. The left wrist follows the moving feed through extraction and insertion. The four [sound cues](../Source/Voidmarch/VMReloadAudio.cpp) follow the catch, removal, seating and closing beats. The authority refills the weapon at the end of the timer. A melee strike, successful ordnance cast or gun pickup cancels the refill. The hand returns from the cast after 0.55 seconds, independent of ability cooldown.

## Review setup

Windows Development, Unreal Engine 5.7.4, Earth seed 481537. The [recording driver](../Source/Voidmarch/VMWeaponReview.cpp) makes two matching passes at a fixed 60 Hz, saving alternate frames. The player pass uses 95° hip FOV and full motion. The observer camera watches the external character rig. The operator runs in place so that the hands stay in shot. The HUD is hidden. Each pass goes through hip, sprint, aim, a short firing window, reload and rest.

The video pairs 828 frames per view at 30 fps. Its soundtrack mixes the original authored shots and the game’s exported reload samples at the logged event times. This isolates cue timing. In-game device output, room ambience and distance falloff still need a listening pass. The two camera passes run locally. The host and guest check below uses separate processes.

## Checks

Build the editor and Windows targets as described in the [README](../README.md). Run from the project root in PowerShell 7.

~~~powershell
.\Tools\Verify.ps1
.\Tools\TestHandling.ps1
.\Tools\Verify.ps1 -Packaged
.\Tools\TestHandling.ps1 -Packaged
.\Tools\TestHandling.ps1 -Packaged -Weapons
.\Tools\TestSquad.ps1
~~~

The packaged capture writes PNG frames and mono 24 kHz signed 16-bit reload samples to `Play/Windows/Voidmarch/Saved/Armory`. The event log is `Saved/PackageArmory.log`.

| What was checked | Result |
| --- | --- |
| [Weapon actions](../Source/Voidmarch/VMWeaponTest.cpp) | Six families, 2,160 paired samples in each target. Trigger, support, cuff and moving feed errors below 0.01 cm. All four beats occurred in order. |
| Reload audio | The 24 exported cues had distinct sample data, durations of 76–193 ms and zero-valued endpoints. Peak amplitude was 24,184 out of 32,767 before volume and mixing. With audio enabled and output muted, the extracted game logged four procedural voices and four scheduled stops during the pulse reload. |
| Reload boundaries | Ammo stayed spent 1 ms before completion and refilled by 1 ms after. Melee, throws and gun pickups canceled active reloads. Swapping from a Mender glyph to a grenade preserved the ability cooldown and allowed a reload when the cast ended. |
| [Aim and cover](../Source/Voidmarch/VMHandlingTest.cpp) | Six starters × 30/60/120 Hz × 80°/110° FOV × 1920×1080/2560×1080. Maximum projected ring error 0.000003 px and muzzle depth with flash allowance 23.886 cm. All 72 shots at the 34 cm wall were blocked. All 72 open shots at 56 cm hit the weak point. |
| [Campaign fixture](../Source/Voidmarch/VMVerify.cpp) | 133 checks in the editor, the staged Windows game and the extracted package. |
| Host and guest | Two packaged processes on one PC over loopback. The host observed the scoped guest’s muzzle, tracer and camera-directed impact. Both sides agreed on the layout and completed their combat checks. |

These contact measurements compare the actual component transforms against their sockets. They cannot rule out finger or sleeve intersections with every surface. The matrix uses simulated timesteps. It does not measure rendered frame rate. Both co-op players should use the same build because the short throw timer is now replicated.

## Playtest questions

- Can you tell which gun is up by its sight and firing rhythm? Try the Splitbarrel and the Railcaster against both dark cover and the sky.
- With a partially spent magazine, hold aim and reload. Check the moment the hand reaches the feed and the sight returns. Repeat with Quickdraw.
- Interrupt a reload with melee, a throw and a gun pickup. Confirm that ammunition stays spent and that the next reload is available when the supporting hand returns.
- Ask a teammate to watch the grips and stock while you strafe, crouch, fire and look up or down near cover. Record the weapon, FOV, frame cap and the action where a gap or overlap appears.
