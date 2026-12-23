# VOID-44 · Operator identities

Open **Planet tour.cmd**, choose **Play** and hold **Tab** to find Operators. Hold **A** or **D** or move the right stick to turn a model. Pick a pilot before customizing the gear at Armory. In the field, wait for the countdown, then use **Q** for ordnance and **V** for the tactical.

The tour uses a disposable profile with every operator, gun, melee weapon and ordnance choice. **Voidmarch.exe** keeps ordinary campaign unlocks. No map or endgame changes are part of this pass.

![Operator silhouettes from the in-game roster](VOID-44-Roster.jpg)

[Watch the staged comparison](VOID-44-Operators.mp4) · [Roster detail](VOID-44-Pyre.png) · [In combat](VOID-44-Rift.png)

## Choosing a pilot

| Pilot | Species | Tactical | How it plays |
| --- | --- | --- | --- |
| Vanguard | Rhino | Breach pulse | Stagger and shove nearby enemies. Boss attacks continue. |
| Mender | Axolotl | Restore pulse | Heal the squad for 76 HP. Revived allies get three seconds of guard. |
| Strider | Jackal | Quick cycle | Refill the magazine and stamina, instantly refresh ordnance and gain seven seconds of overdrive. |
| Pyre | Fire drake | Ignition rush | Ignite nearby enemies, refill stamina and gain five seconds of overdrive. |
| Catalyst | Cephalopod | Rift sync | Place a rift up to 24 m ahead. Each enemy caught removes 1.5 seconds of ordnance cooldown, up to six seconds. |
| Aegis | Tortoise | Shield field | Guard the standing squad for six seconds. |
| Sentinel | Automaton | Chain surge | Strike up to four enemies with lightning. Each jump needs line of sight and deals less damage. |
| Rime | Snowy owl | Ice storm | Place an ice storm up to 24 m ahead. It slows enemies for 2.8 seconds. |
| Vesper | Bat | Void pull | Draw nearby enemies inward and gain 1.8 seconds of guard. |
| Vector | Mantis | Surge | Aim a shock strike up to 3.7 m ahead. It counts as melee and grants four seconds of overdrive. |
| Warden | Grove spirit | Mending spores | Heal standing allies for 44 HP and poison nearby enemies. |
| Harrier | Falcon | Rapid focus | Reload instantly and gain eight seconds of overdrive. While boosted, aimed shots pierce enemies up to cover, except with launchers. |
| Relay | Arctic hare | Freeze pulse | Freeze enemies for 2.25 seconds. Bosses break out after 0.32 seconds. |
| Bastion | Stone golem | Iron tide | Slam the ground and guard standing teammates for three seconds. |

Tacticals share a 19-second base cooldown. Guard prevents incoming damage. Overdrive adds 35% damage and shortens the shot interval by 23%. Strider, Pyre and Vector also move faster while boosted. Paths, passives and gear can modify the results.

## Art and animation

- Anatomy and armor are procedural meshes. The eye layer blinks separately and the head turns and tilts. The same parts appear on the base turntable and on squadmates. The first-person rig carries the matching gauntlet and species details.
- Each gun has a moving assembly. The six families drive a piston, pump, cooling carriage, injector, aperture or breech. The support hand follows the pump. The shot has a short initial flash and a second effect that fades with the cycle. Reload timing remains shared by family.
- Shatter leaves hot fragments and Arc trails electricity. Separate hand paths and crests identify 14 tacticals. Five offensive spells resolve after the wind-up and Mender glyph heals immediately. At zero motion a fixed pose and effect still identify the action.
- The video pairs 14 still roster captures with real-time 30 fps first-person footage. The development harness holds targets in a repeatable encounter and explicitly equips each kit. It uses actual firing, ability and presentation code. Audio is an offline mix of the game's weapon samples and logged ability cues. These staged clips measure neither difficulty nor completion time.

## Windows Development results

Unreal Engine 5.7.4 on one Windows PC. The packaged checks and captures used seed 481537 with a fixed 60 Hz clock where supported.

| Check | Observed result |
| --- | --- |
| Baseline | 190 passes each in the editor and package. The extracted copy passed the same 190 checks with the mixer enabled and muted. |
| Campaign regression | Seed 483404 passed 216 rooms and 159 reloads across three accelerated six-planet routes. A separate automated Earth combat run cleared 12 rooms with 92 kills, 162 shots and 266 damage taken before extraction. |
| Tactical and ordnance | 440 checks, 40 resolved casts, 1,760 pose samples and a maximum of 12 active markers. Both motion settings passed. This test starts at spell ID 2. The grenade checks use their own flight fixture and capture. |
| Talents | 212 checks passed across the 28 operator paths. |
| Handling | 24 weapon cycles, six reload families, 2,160 hand samples, 72 weak hits and 72 blocked shots. Worst contact error was below 0.001 cm on both rigs. |
| Impacts | 198 checks passed. The stress case used 3,842 quads. |
| Planet tour | 52 checks passed for 14 starting kits, 24 weapons, eight ordnance choices and six destinations. |
| Four local processes | Four operators cast four spells and four tacticals. All four processes agreed on the eight impacts and cooldowns, with two clients using zero motion. |
| Two local processes | Guest ADS, confirmed shot, host muzzle origin, ordnance, finish selections, rejoin, loadouts after a wipe and reward choices passed. |
| Capture | 14 roster stills and 800 fresh combat frames covering both grenades and all 14 tactical actions. Each scene produced one ability impact. The final cut runs 47.67 seconds at 1152 × 648. |
| Distribution | 42 files in the ZIP. No player directories, logs, saves or debug symbols. The inner executable matched the built binary. |

The distribution remains outside the source repository. SHA-256 of the Windows ZIP is `f3da9d84f3a98c162715593d99a0a2a0a42eb1bb4b3dc5cdf0502facc0659370`.

## Reproducing the review

Run from the project root after making a Development package.

~~~powershell
.\Tools\Verify.ps1 -Packaged
.\Tools\TestHandling.ps1 -Packaged
.\Tools\TestImpacts.ps1 -Packaged
.\Tools\TestAbilities.ps1 -Packaged
.\Tools\TestAbilities.ps1 -Squad
.\Tools\TestFinishes.ps1 -Packaged
.\Tools\TestSquad.ps1
.\Tools\TestCampaign.ps1 -Packaged -Seed 483404
.\Tools\TestCampaign.ps1 -Packaged -Combat -Seed 483404
.\Tools\CaptureOperators.ps1
.\Tools\CaptureOperators.ps1 -Combat
~~~

The capture scripts check for fresh outputs in `Play/Windows/Voidmarch/Saved/Review` and `Abilities`. The four-player check uses independent processes on one computer. A separate PC playtest is still useful for judging effects under latency and the visibility of enemy warnings when several players cast together.

The campaign harness stopped at its memory guard when run during compilation. Both campaign tests passed after the build finished, with the guard unchanged.
