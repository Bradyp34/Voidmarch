# VOID-35 · Elemental impacts

[Watch the 30-second comparison](VOID-35.mp4) · [See the generated terrain route](VOID-27.md)

![Six impact effects and three first-person terrain views](VOID-35.png)

## Compare the contacts

Choose **Vanguard**, equip the Railcaster at the **Armory** and deploy to Earth. Shoot a wall at an angle, fire through a target with the Railcaster, then throw Shatter against the wall. Switch to **Strider** on the next run to try Arc against a shield. Try **Pyre** for Ember. Compare motion at full and zero in Settings. Check the sight and the red attack warning when several impacts overlap.

| Time | Weapon or cast | Look for |
| --- | --- | --- |
| 0.0 s | Pulse rifle | Kinetic sparks, spinning fragments and a short contact flash |
| 1.2 s | Railcaster | Forked lightning at each pierced body and the final surface |
| 2.4 s | Cinderburst | Flame tongues that turn upward, with rising embers |
| 3.6 s | Frostline lance | Faceted cryo shards with detached chips |
| 4.8 s | Glassvine | Corrosive droplets and a splash |
| 6.0 s | Rift beam | A contracting void center with curved trails |
| 7.2 s and 9.0 s | Shatter and Arc grenades | A short pressure front with debris, then a branching electrical discharge |
| 10.8–18.0 s | Ember, Cryo, Venom and Gravity | The larger spell impacts with their area indicators |
| 18.0–30.0 s | Four terrain samples | A canyon climb, a basin descent, an uphill tunnel and a covered freight bay |

The [impact recording](../Source/Voidmarch/VMImpactTest.cpp) freezes one target on Earth for comparison. It uses actual game shots and casts. The [terrain recording](../Source/Voidmarch/VMTerrainTest.cpp) starts each view at a chosen ramp and moves with normal character input. The HUD is hidden for these four shots. The video uses a timed mix of the game's synthesized cues. It omits live spatialization and is separate from the multiplayer test.

## How it works

The [server](../Source/Voidmarch/VMCombat.cpp) sends one cosmetic event per shot, with up to three visible pellet lanes and up to eight pierced enemies. Damage still resolves for every pellet. Sky misses have a tracer with no surface effect. A second surface check anchors a short-lived mark only on actual scenery. A grenade takes its normal from the collision sweep. Support casts keep their own cues.

The [renderer](../Source/Voidmarch/VMImpact.cpp) batches all contact geometry into one reusable mesh with no collision. Each client has a budget of 24 round contacts and eight bursts, 4,096 quads and two short shadowless lights. Blasts take priority. Zero motion disables point flashes, reduces size and replaces travel with a fixed pose and a fade. Room changes clear the batch. The new network event requires matching game versions.

## Reproduction

Use UE 5.7.4 on Windows, Development configuration and PowerShell 7. The default seed is 481537.

~~~powershell
.\Tools\TestImpacts.ps1
.\Tools\TestImpacts.ps1 -Packaged
.\Tools\TestTerrain.ps1 -Packaged
.\Tools\TestHandling.ps1 -Packaged
.\Tools\TestAbilities.ps1 -Packaged
.\Tools\TestAbilities.ps1 -Packaged -Squad
.\Tools\TestSquad.ps1
.\Tools\Verify.ps1 -Packaged
.\Tools\TestRoutes.ps1
.\Tools\TestImpacts.ps1 -Packaged -Capture
.\Tools\TestTerrain.ps1 -Packaged -Capture
~~~

The impact checks cover a gun for each element at both motion settings, empty sky, floor and body hits, pass-throughs, blast geometry, expiry, limits and room isolation. Capture runs replace the comparison log and write 540 impact frames or 360 terrain frames. The simulation runs at 60 Hz and records every other frame.

## Results

- The editor and packaged game passed all 131 impact checks. The 120-contact stress case held 32 active effects with 2,935 quads at the 80 ms sample.
- The packaged game passed 16 grenade flight checks, 437 ability checks, 72 handling cases, 2,160 weapon pose samples and the [10,080-layout terrain test](VOID-27.md). Each of four campaign seeds passed 134 checks. The extracted build passed another 134 checks using the tour seed 483404.
- One listen host and one guest checked scoped aim, visible shot contact, ordnance and crew restore. In a separate session a host and three guests agreed on the layout, eight impacts and eight cooldowns. Two peers used reduced motion. All processes ran on one PC without added latency or loss.

Live squad visibility, spatial sound, frame cost during prolonged fights and separate-PC networking still need playtesting.
