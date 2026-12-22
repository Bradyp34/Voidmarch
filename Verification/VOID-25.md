# VOID-25 · Co-op abilities

[Watch the 23-second cast review](VOID-25.mp4) · [Try the Windows build](../README.md#co-op-ability-preview--void-25) · [Weapon checks](VOID-24.md)

![Shatter, Arc, two spells, team protection and the four-cast charge warning](VOID-25.png)

## What to try on Earth

**Q** casts your equipped ordnance. **V** activates your operator’s tactical. Both use the support hand, so a cast can interrupt a reload and a second cast during the gesture is ignored. Watch the brackets on the selected point, the timer over a live Shatter grenade and the two cooldown bars above your health. Controls follow the current bindings.

| Time | Ability | What to watch |
| --- | --- | --- |
| 0.0 s | Shatter grenade | The amber band, bounce and remaining fuse. A direct hit can end the flight early. |
| 1.7 s | Arc grenade | Blue conductors and immediate discharge on contact with a shield. |
| 3.3 s | Ember sigil | Held diamond, flame tips and burn. |
| 5.0 s | Cryo prism | Ice shards and a slow. |
| 6.7 s | Venom bloom | Spore clusters and damage over time. |
| 8.3 s | Gravity well | Inward spiral and pull. |
| 10.0 s | Rift anchor | A wider pull with diamond markers. |
| 11.7 s | Mender glyph | Green cross and immediate squad healing. |
| 13.3–20.0 s | Vanguard, Mender, Aegis and Strider | Offensive pulse, squad heal, protection and a refill with overdrive. |
| 20.0 s and 21.7 s | Four simultaneous casts | Compare full and zero motion. Follow the enemy charge lane and EVADE warning through the friendly fields. |

The last two shots use one player and three staged character rigs against a held attack warning. The [capture driver](../Source/Voidmarch/VMAbilityReview.cpp) fixes the Earth layout, enemy and timing to make the two views comparable. The separate network test below uses four independent game processes.

For a quick comparison with VOID-24, try the same wall on Earth with Vanguard and Strider. In VOID-24 both grenades burst on scenery or at the estimated arrival time, and offensive spells hit on the input frame. In VOID-25 only Arc bursts on that first wall. To check spell timing, take Pyre, aim at an enemy and turn immediately after pressing **Q**. Ember should land at the original point when the hand opens. Hold **ADS** again after the gesture to check the return to the sight.

## Rules and feedback

- The [flight solver](../Source/Voidmarch/VMFlight.cpp) releases a sphere with a 6 cm radius after 265 ms and sweeps against scenery and enemy bodies in steps of at most 1/120 s. Shatter banks off walls and slopes and expires 0.62–1.12 s after release unless it hits an enemy. Arc discharges on the first contact, with a travel-time fallback. The host removes the flight before applying one damage event. Cover can block the blast.
- [Offensive spells](../Source/Voidmarch/VMCombat.cpp) keep the original target and payload through a 235 ms wind-up. A downed caster or room transition cancels a pending spell. Healing and tacticals act immediately. The hand returns after 0.55 s for ordnance or 0.65 s for a tactical. Base cooldowns are 9 s for offensive ordnance, 18 s for Mender glyph and 19 s for a tactical.
- [Friendly markers](../Source/Voidmarch/VMAbility.cpp) use broken outlines and shape cues. Motion controls their vertical movement and rotation. Their horizontal footprint stays fixed. The display caps active fields at 12 and favors the local player. Incoming attack lanes have a dark edge and draw over friendly cues.
- [Audio](../Source/Voidmarch/VMAbilityAudio.cpp) includes cast, impact and ready sounds for 22 abilities plus two grenade flight cues. Distant impacts use positional sound. The review video mixes exported mono samples at their recorded event times. The game audio mixer ran with final output muted during capture. The video demonstrates timing and timbre. Headphone testing of the live spatial mix remains open.

## Reproduction

Use Unreal Engine 5.7.4 on Windows, the Development configuration and seed 481537. Run from the project root in PowerShell 7. Build the editor and package Windows as described in the [README](../README.md).

~~~powershell
.\Tools\TestAbilities.ps1
.\Tools\Verify.ps1
.\Tools\TestHandling.ps1
.\Tools\TestAbilities.ps1 -Packaged
.\Tools\Verify.ps1 -Packaged
.\Tools\TestHandling.ps1 -Packaged
.\Tools\TestAbilities.ps1 -Packaged -Squad
.\Tools\TestSquad.ps1
.\Tools\CaptureAbilities.ps1
~~~

The capture writes 700 frames at 1152 × 648 and 68 distinct mono PCM cues (24 kHz, signed 16-bit) under `Play/Windows/Voidmarch/Saved/Abilities`. The simulation runs at a fixed 60 Hz and saves alternate frames. Event times are in `Saved/PackageAbilityReview.log`.

## Results

| Check | Observed |
| --- | --- |
| [Grenade flight](../Source/Voidmarch/VMFlightTest.cpp) | 16 checks in each target covering release, thin walls, an inclined ramp, floor contact, expiry, shield advantage, one damage application, obstruction and room cleanup |
| [Ability behavior](../Source/Voidmarch/VMAbilityTest.cpp) | 437 checks in each target. Six non-grenade powers and 14 tacticals at two motion settings. 40 impacts, 1,760 paired hand samples and at most 12 active markers |
| [Four-player loopback](../Source/Voidmarch/VMAbilityNet.cpp) | One Windows PC, one listen host and three guests. Each received eight distinct impacts and eight cooldowns on layout `-1111927634`. Two zero-motion clients held marker scale fixed. The two full-motion peers saw animated height. |
| Earlier handling checks | 2,160 paired pose samples, 72 sight/cover combinations, all 72 blocked shots and all 72 weak-point hits in each target |
| Campaign and co-op regression | 134 checks in the editor, staged game and extracted package. The two-process check passed scoped fire, ordnance and crew restoration. |

**Open playtest work** · Try overlapping actions under real combat load, check directional sound on headphones and verify visibility on separate PCs with network delay. The tests measure attachment points and replicated state. They cannot rate comfort or prove every pose is free of clipping. Use matching builds because the action timers and events are replicated. No save migration is required.
