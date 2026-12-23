# VOID-63 · Squad playtest

Windows Development · Unreal Engine 5.7.4 · 23 December 2026

This builds on [the conversion playtest](VOID-62.md). Use the same build on both PCs. Back up the Saved folder before upgrading. Launch **Voidmarch.exe** and start a new Earth expedition to test the challenges. Planet tour gives access to locked content for previews.

## In the base

Compare the same operator on two profiles. All five Armory rows count usable options, including the operator’s own starting equipment. Locked alternate abilities still have a card you can inspect. They join the count when purchased.

![Five Armory counts on a new Vanguard](VOID-63-Armory.png)

Buy a gun or operator on one PC. Check the balance on both, reconnect the buyer and try to equip the purchase on the other PC. The host keeps the expedition checkpoint. XP, Archive points, purchased equipment, operators, augments, finishes, alternate abilities, secret credit and discoveries follow each player’s local profile. A guest can pick up a weapon during a run without adding it to their starting loadout.

The host validates equipment and purchases against the Archive the pilot brought into the session. Returning guest writes update the personal fields of that player's save. The save keeps its own expedition and roster. The host's existing purchases stay with that profile. Earlier shared use does not identify a guest who bought the item. Personal ownership begins with the data in each local save. This is a trusted LAN design and assumes players control their own save files.

## First fights

1. Hold the trigger at a wall in the base, strafe, then stop. The reticle expands with hip spread and settles after the burst. The camera stays steady. Hold right mouse or LT for tighter shots with a small, smooth rise and recovery.
2. Reload and start sprinting while the magazine is out. Try starting the reload during a sprint too. Check the ammo counter and sprint speed.
3. Walk out of the landing area. Enemies arrive as you advance. Future wave positions stay hidden in the world, HUD and map. Hold **Tab** for the symbol key.
4. Turn with a threat on your flank. A red arc should move with its bearing. Special attacks such as a rail strike or charge can still mark the ground. Check how easy it is to read while scoped.

![Earth map and illustrated legend on seed 134690](VOID-63-Legend.png)

![Directional warning during combat](VOID-63-Aura.png)

## Earth room 2

After the first cache, pick a personal Echo trial at the crystal. Choose between a timed burst and an ordered three-step sequence. Try starting the sequence too late, letting the timer expire and starting again. Requirements increase in later sectors and on later planets. Win the encounter to collect a successful trial. Open **I → Echoes** to check.

![Two Echo trials with a time limit and a hit requirement](VOID-63-Vault.png)

Follow the gold cables to the turbine and use **E** or **Y**. Each connected pilot gets one vote. You can change your vote until a circuit wins a majority. A departing pilot's vote drops out. The chart at the exit shows the result.

| Players | Votes needed | Example |
| --- | --- | --- |
| 1 | 1 | One selection immediately powers the circuit. |
| 2 | 2 | Split the vote, reopen the panel and switch to agree. |
| 3 | 2 | Two matching votes decide the result. |
| 4 | 3 | A two-two split stays open. |

Leave without a majority to take the normal boss. Shelter offers a protective field. Overload adds lightning and one stronger equipment offer for winning. Check the junction wall by the cables. The growth follows the recessed wall around the opening.

![Earth junction wall after adjusting the placement of foliage](VOID-63-Bank.png)

## Operator challenges

The 14 operators each have separate active and passive objectives. Check **Armory → Active** and **Passive** before starting. During play, select yourself in **Pause → Squad**. Counters apply to the current planet.

- Vanguard's active requires ten kills within six seconds of Breach pulse. Each cast opens a new window. Reach the target and beat a Hard boss standing on that planet, then spend five points in the base.
- Vanguard's passive requires twelve melee kills and a final boss clear without going down on that planet. Spend four points in the base.
- Other operators use different conditions, including elemental finishes, weak spots, airborne kills and health thresholds. Old purchases remain available. Eight secret challenges now require stronger feats. Select a completed secret in the Archive to see what earned it, including earlier requirements where applicable.

![Vanguard passive challenge](VOID-63-Passive.png)

<details>
<summary>Show one secret and its completed challenge</summary>

![Completed challenge in the Archive](VOID-63-Proof.png)

</details>

## Verification

Development builds used a separate working copy and disposable profiles on one Windows PC. Network sessions used separate processes on loopback. Captures are 1440 × 810. The campaign simulation uses a fixed step and automated input.

The Windows ZIP was built from [486b6d1](https://github.com/Bradyp34/Voidmarch/commit/486b6d151a01a3d00b2b53d287eabdf72d25bde1834f207cbb17131c979189a8) with the updated Quick start file. SHA-256 `82f45129f1196baa27696f6fea1b10a1ad5d068d11c255ed9baef7d23fc2d0d8`.

| Check | Result |
| --- | --- |
| Editor and packaged verifier, seed 481537 | Passed. 2,706 gear checks, 144 paired junction layouts and 126 route previews. The suite includes separate tests for a burning boss and a poison finish. Each gives one kill with the correct challenge credit. |
| Extracted ZIP, seed 483404 | 43 packaged files verified. The extracted game passed the verifier. |
| Handling | 24 weapons had zero hip camera kick. Peak aimed rise for a single shot was 0.3513° with a maximum step of 0.1241° at 60 Hz. All 72 clear shots hit the weak point and all 72 obstructed shots were blocked. |
| Campaign, seed 483404 | Fast route sweep passed 216 rooms across three routes. The live 12-stop Earth combat simulation chose Overload with Aftershock and extracted. It earned Pinpoint and missed Double Down and Black Magnet. |
| Two-player squad | Host and guest agreed on all three outcomes, including a one-one split and a changed ballot. Both saw the same junction room. The guest tested sight alignment and the host observed the tracer and hit. |
| Personal Archive | Separate operators, guns, alternate abilities, finishes and balances. Guest attempts to use host-only unlocks were rejected. The guest rejoined after restarting and both kits survived the wipe back to base. |
| Other multiplayer checks | Three expedition sessions covered pushing deeper, wiping and extracting. A gate disconnect and host quit passed. Guest saves were checked for a personal Archive without the host's checkpoint. |
| Save upgrade | Two disposable saves generated by the VOID-44 and VOID-59 builds loaded with the original encounter, gate, kit, timers, pickup and expedition state. |
| Display and regression checks | 48 chart and gameplay captures, eight controller captures with 60 display checks and 139 weapon conversion checks. Reviewed the Armory, passive card, completed secret, Echo choices, Earth junction, map key and incoming attack direction. |

The screenshots, controller, conversion, disconnect and expedition checks used the initial build. After correcting elemental kill attribution, the Windows and Editor verifiers, extracted archive, older saves, campaign routes, handling, squad and personal Archive checks ran again.

### Reproduce from a Windows Development build

~~~powershell
.\Build.ps1
.\Tools\Verify.ps1
.\Tools\Verify.ps1 -Packaged
.\Tools\TestRouteChart.ps1 -Capture
.\Tools\TestHandling.ps1 -Packaged
.\Tools\TestCampaign.ps1 -Packaged
.\Tools\TestCampaign.ps1 -Packaged -Echoes -Junction Overload -Conversion Delay
.\Tools\TestFinishes.ps1 -Packaged
.\Tools\TestSquad.ps1
.\Tools\TestExpedition.ps1
.\Tools\TestDisconnects.ps1 -Case Gate
.\Tools\TestControllerDisplays.ps1 -Sizes 1440x810
.\Tools\TestConversions.ps1
~~~

### Still to playtest

Check burst comfort and warning visibility with your usual mouse or controller, especially on fast guns and at high zoom. Test two physical PCs with different Archives, then three and four players under real network conditions. A human run should judge the difficulty of each operator's two feats. The junction repair covers the reported geometry. Report other floating scenery with the planet, room and seed.
