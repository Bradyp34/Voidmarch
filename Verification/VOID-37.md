# VOID-37 · Luna playtest

[Launch and controls](../README.md#start-playing) · [Class paths](VOID-36.md) · [Impact recording](VOID-37-Impacts.mp4)

## Get the current build

Run **Voidmarch.exe** in the extracted Windows folder. To use Unreal Editor, save your work, close any session using this project and run [Open Voidmarch Editor.cmd](<../Open Voidmarch Editor.cmd>). It rebuilds the gameplay module first and opens the project only after the build succeeds. It refuses to replace this project's module while it is loaded. The Windows package runs independently of the editor.

Use matching builds on all PCs. To practice on a fixed Earth seed without replacing a regular campaign, use **Terrain tour.cmd** in the extracted package.

![Firing the Pulse rifle in the orbital base](VOID-37-Practice.png)

## Playtest checklist

1. **Scroll in the Armory.** Park the pointer over a row and roll the wheel past the ninth item. Move the mouse slightly between detents. The highlight should follow the wheel. Move deliberately after scrolling to resume hover, or click a row to act immediately. The same rule applies to keyboard navigation.
2. **Fire in the base.** Take a Pulse rifle or Cinderburst from the Armory. Shoot a floor panel, try aiming down sights and reload. The weapon uses its real spread, recoil, magazine, audio and impact effects. No hit or explosion deals damage. Melee, ordnance and tacticals stay disabled. Fresh deployments start with a full magazine and zero practice shots in the combat statistics. Continue uses the saved kit.
3. **Check a crate.** The small gold field crate is a shared salvage purchase. The large reward chest after a fight gives each living player a personal three-card choice. Look at the small crate and press **E**. Check the receipt, then press **I** to review active relics.
4. **Try a full collection.** With all twelve passives, the prompt changes to **Vital shard** and shows the price and benefit before you buy. It increases current and maximum HP by four for this expedition, even at full health. A spent Second heart makes that relic available again. The crate opens once. A player without enough salvage sees the shortfall and keeps the money.
5. **Continue to Luna.** Watch the objective at the top left. The main light now has forward shading priority 2 and the fill light has priority 1. Unreal warnings remain enabled.

![An opening field crate with the Arc web reward receipt](VOID-37-Crate.png)

## Impact visibility

[Watch all six elements on bullets and ordnance](VOID-37-Impacts.mp4)

The recording uses a stationary test target so the differences are easy to compare. The first six weapon demonstrations show kinetic debris, shock branches, fire, ice, corrosive spray and void trails. The second half shows the corresponding grenade and spell effects. Hits leave visible surface marks for about a second and blast effects last up to 1.55 s. On a moving enemy, fire, acid, ice and void effects follow the target while the matching damage or slow is active. Lower **Motion** to reduce particle movement and remove the contact light flash.

## Enemy tuning

| Enemy | Base HP before | Base HP now |
| --- | ---: | ---: |
| Skitter | 66 | 118 |
| Armored brute | 196 | 302 |
| Ranged caster | 102 | 158 |
| Standard boss | 1,150 | 1,900 |
| Armored boss | 1,420 | 2,250 |

These values precede the room, variant, planet, party and threat multipliers. Casters also have shields. The first six enemies include three ranged opponents. Normal Easy groups include two ranged enemies per five, Medium one per pair and Hard three per five. Partial groups vary. The first enemy is still a melee arrival. Caster range rises from 17 to 23 m and their spawn selection favors a clear line of fire. Damage per attack is unchanged.

![Luna with the objective clear of the lighting warning](VOID-37-Luna.png)

## Solo Earth comparison

[Current room records](VOID-37.csv) · [Earlier build](VOID-36.md#solo-combat-on-earth) · [Pilot code](../Source/Voidmarch/VMCampaignPilot.cpp)

Mender used the Railcaster and Mender glyph and took Triage at each boss. Both seeds used Easy at every optional gate. The pilot waited for a real opening hit, then aimed, dodged and healed using the live encounter schedule. All four attempts reached extraction.

| Seed | Build | Enemies | Ranged | Ranged attacks launched | Shots fired | Damage taken | Time |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 483404 | VOID-36 | 86 | — | — | 97 | 19 | 4m 44s |
| 483404 | VOID-37 | 87 | 39 | 13 | 119 | 19 | 5m 02s |
| 734129 | VOID-36 | 86 | — | — | 97 | 14 | 4m 40s |
| 734129 | VOID-37 | 87 | 38 | 15 | 122 | 42 | 4m 58s |

The earlier build did not record caster counts or releases. In the current build, the automated pilot can kill a caster before it finishes an attack. The shot count rose on both seeds. Incoming damage was unchanged on one and tripled on the other. A player test across several weapons and routes is still needed to judge the difficulty.

## Verification

Unreal Engine 5.7.4, Windows Development. The footage and screenshots were rendered by the game. No playtester's profile or screenshot was used in the published evidence.

- **Editor and package** each passed 161 baseline checks on seed 481537. The player controller fired and reloaded in the base. A second check fired all six weapon families, including explosive shots, and verified health, run statistics, abilities and save state.
- **Menu and light checks** replayed small cursor movements across a row boundary, continued detents, a long pause, an intentional move and an immediate click. The test used simulated pointer coordinates. It checked the registered light priorities on the base and all six destinations.
- **Crate checks** covered an ordinary buy, insufficient funds, a full set at max HP, a repeated request, the gate snapshot and the return of a consumed Second heart to the pool. The full collection was staged on a disposable profile.
- **Combat and effects** passed 198 impact checks at normal and zero Motion. The test separates a floor impact away from the target from an incendiary hit close enough to set it on fire. The second burn remains visible after the explosion ends. The recording contains 540 frames at 30 fps. Handling passed 72 cases and 2,160 pose samples. Ability testing passed 437 checks.
- **Routes** passed 161 checks on each of three additional seeds. Across two campaign seeds and three gate plans per seed, the fast tests completed 432 rooms, 36 extractions and 318 checkpoint reloads. Ranged roles accounted for 2,127 of 4,350 spawns. These tests skip combat using accelerated waves and direct kills. Only the two full-wave Earth runs above measure attack releases and time.
- **Networking** used a host and guest on one PC for aim, shooting, ordnance, class choices and checkpoint continuity. The four-process ability test used the same PC.
- **Distribution** verified 41 packaged files. After extraction, the Windows executable matched the compiled binary and passed 161 checks with a separate profile at seed 483404. The open editor stayed on its original module throughout testing.

## Reproduce

Use the [source build instructions](../README.md#build-from-source), then run these commands in PowerShell.

~~~powershell
.\Tools\Verify.ps1
.\Tools\Package.ps1
.\Tools\Verify.ps1 -Packaged
.\Tools\Verify.ps1 -Packaged -Pictures
.\Tools\TestImpacts.ps1 -Packaged
.\Tools\TestImpacts.ps1 -Packaged -Capture
.\Tools\TestHandling.ps1 -Packaged
.\Tools\TestAbilities.ps1 -Packaged
.\Tools\TestRoutes.ps1
foreach ($Seed in 483404,734129) {
    .\Tools\TestCampaign.ps1 -Packaged -Combat -Seed $Seed
    .\Tools\TestCampaign.ps1 -Packaged -Seed $Seed
}
.\Tools\TestSquad.ps1
.\Tools\TestAbilities.ps1 -Squad
.\Tools\Bundle.ps1
~~~

Campaign logs under `Saved/Campaign` record each roster with `VM ROLES`. A `VM CAST` line is one caster attack reaching its release time. A volley can contain several projectiles. Automated controls and one-PC networking cannot establish difficulty for human players or reliability between separate machines.
