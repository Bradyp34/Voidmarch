# VOID-73 · Grenade and spell cores

## Try it in a minute

1. Open **Ordnance range.cmd** in the extracted Windows build. Select **Ordnance range**. This uses a separate profile.
2. Aim at the group on the right. Press **Q** to throw the Shatter grenade. Watch the first blast.
3. Shoot the floating crystal once with **left mouse** before its six-second timer runs out. Look for a second set of hits.
4. Press **E** to reset and **I** to switch to the starter version. Repeat the throw. Only the first blast happens.
5. Press **I** again for found gear. Scroll or use left and right on the D-pad to try the other items. Mender glyph starts you wounded so you can see both heals.

In a run, look for the core's name and effect on a [reward](VOID-73-Cache.png), a [drop](VOID-73-Pickup.png) or a [fabricator offer](VOID-73-Shop.png). Open your [bag](VOID-73-Bag.png) to look it up later. A starter grenade or spell stays plain even after you find one of the same type. You must equip the found item.

[Watch for impact](VOID-73-Flight.png) · [Aim at the Arc relay](VOID-73-Ready.png) · [See the chain](VOID-73-Release.png) · [Try Sanctuary](VOID-73-Sanctuary.png)

## Decide when to shoot

| Found item | Core | What happens when someone shoots it |
| --- | --- | --- |
| Shatter grenade | Shrapnel | Hit up to five enemies within 8 m for 180 damage each. |
| Arc grenade | Arc relay | Chain 120 shock damage through up to five enemies, with up to 6 m between jumps. |
| Ember sigil | Firebreak | Ignite enemies within 6 m and push them back up to 2.5 m. |
| Cryo prism | Ice splinters | Deal 110 cold damage within 6 m. Shoot while enemies are slowed or frozen for double damage. |
| Venom bloom | Stranglethorn | Poison nearby enemies and hold them in place for two seconds. They can still attack. |
| Gravity well | Undertow | Pull enemies within 8 m back toward the first blast. |
| Rift anchor | Rift tap | Hit up to five enemies within 7 m. Each hit cuts one second from both the caster's and the shooter's active cooldown. A solo player gets the reduction once. |
| Mender glyph | Sanctuary | Heal living teammates within 12 m of the original cast for another 24 HP and protect them for two seconds. |
| Glacier grenade | Whiteout | Freeze enemies within 7 m for two seconds. Use it to free a contested relay. |
| Singularity grenade | Repulsor | Knock enemies away and stun them for 0.8 seconds within 7 m. |
| Thunder lance | Storm nail | Strike one enemy within 10 m for 390 shock damage. Shielded enemies take priority. |
| Solar eruption | Flashpoint | Deal 120 fire damage within 7 m. Shoot while enemies are burning for double damage. |

These are base values. Your item and build can increase damage or healing. Armor and shields affect the result. Most area effects reach up to eight enemies. Bosses resist control and ignore pushes and pulls.

## Play with a friend

Use the same build on every PC. Choose a public or private LAN lobby. Bring a found Cryo prism. Cast it near enemies and have a friend shoot the crystal twice. The first shot triggers the extra damage once. Both rounds can still hit normal targets. Check your report after the planet. The crystal damage counts toward the caster's grenade and spell total. The shooter keeps the normal gun hit.

Try Mender glyph when both players are hurt and nearby. Wait for the first heal, then have the other player shoot the crystal for protection. The effect stays at the original location even if you move away. Cover can block it.

Only one crystal per caster can be active. A fresh impact replaces the previous crystal. Switching gear after casting does not change the effect. Crystals expire when the fight ends.

## What the tests covered

- The editor and packaged checks exercise all 12 effects in 94 assertions. Another 23 checks cover targeting, blocked shots, starter gear, timeouts, ownership, swapping gear, room changes and the report totals.
- The practice replay launches each found item, waits for its impact, fires one round at the crystal and fires again at the same spot. All 12 released once. The range made no campaign saves. The 24 gun comparisons and 71 field audio checks also passed. The mixer was active with game output muted.
- The HUD replay produced 108 frames. A Vanguard in the Earth room 2 test scene took Rift anchor from the second slot at seed 100747. The replay checked the bag, a staged Venom bloom drop and Thunder lance at a fabricator. The early cache and the fabricator use the regular offer code.
- In the same-PC squad test the guest cast Cryo prism and Mender glyph. The host fired two rounds at each. Both processes saw the same two positions and tokens. The guest's core count advanced once per cast. Direct core damage went from 0 to 508 and stayed at 508 after healing. Both players gained two seconds of protection. The host received no duplicate core credit.
- Public joining, private rejection and joining with a valid code passed on loopback. The previous Development build generated a disposable VOID-72 checkpoint with a damage report. This build loaded the saved room, timers, inventory, pickup and expedition progress.
- Three accelerated routes covered 216 rooms with 159 resumes. Three additional Earth combat runs covered crown hunts, Echoes, Overload and a delayed conversion. Surge practice, impacts, 72 weapon handling cases and personal squad reports passed. These checks ran before the final changes to labels, prompt timing and the extra in-flight screenshot.
- The [Echo trials](VOID-72.md) launcher uses seed 100746. Play as Vanguard for the two pictured trials. The scripted combat pilot plays as Mender and draws different cards. A separate input replay completed Backblast and Clock Thief with Vanguard and checked the remaining-hit prompt.

The LAN test used two processes on one PC. Separate computers, real network delay, four-player visibility, perceived loudness and long-run balance still need human playtesting.

## Windows playtest

- Development build at [14c4367](https://github.com/Bradyp34/Voidmarch/commit/14c4367198e85e74de225581d1d4aae7168524a10441666f22b058b256e2880d). The build reused cooked content. No content assets changed.
- The bundle check compared 290 files with the test checkout. The ZIP contains 50 files and excludes saves and logs.
- The local `Play/VOID-73/Voidmarch-Windows.zip` is 344,498,611 bytes. Its SHA-256 is `B1F77D555519582F9AD8ADA757C62C507D1D2DF087259F9430DE0F7959EFE6F0`.

## Reproduce the checks

Run in a Development checkout with the Windows package staged under Play/Windows. Keep the previous package in its own folder for the upgrade test.

~~~powershell
./Tools/Verify.ps1
./Tools/Verify.ps1 -Packaged
./Tools/TestRange.ps1 -Capture -Audio
./Tools/TestRouteChart.ps1 -Capture
./Tools/TestSquad.ps1
./Tools/TestFinishes.ps1 -Packaged
./Tools/TestLobbies.ps1
./Tools/TestCheckpointUpgrade.ps1 -BeforeCores -LegacyExe './Play/VOID-72/Voidmarch/Voidmarch/Binaries/Win64/Voidmarch.exe'
./Tools/TestCampaign.ps1 -Packaged
./Tools/TestCampaign.ps1 -Packaged -Hunts
./Tools/TestCampaign.ps1 -Packaged -Echoes -Seed 100746
./Tools/TestCampaign.ps1 -Packaged -Echoes -Junction Overload -Conversion Delay
./Tools/TestSurgePractice.ps1
./Tools/TestImpacts.ps1 -Packaged
./Tools/TestHandling.ps1 -Packaged
~~~
