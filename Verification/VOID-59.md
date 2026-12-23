# Echo vaults · VOID-59 and VOID-60

[Personal trials](https://bradypprivate.atlassian.net/browse/VOID-59) · [Expedition powers](https://bradypprivate.atlassian.net/browse/VOID-60) · [LAN setup](VOID-58.md)

## Find a vault

Start a normal expedition on Earth. After clearing the first assault, everyone must claim a cache reward. Look for the floating crystal beside the exit. There are three vaults per planet, after rooms **1, 4 and 7** on the HUD. The route chart includes depots and numbers the same stops **1, 5 and 9**.

![An Echo vault beside the exit](VOID-59-Shrine.png)

1. Approach the crystal and press **E**. Compare the two effects, their cooldowns and the tasks below them. Pick with a click, **1** or **2**, or the D-pad. Confirm with **Enter** or controller **A**. Back out before confirming to keep your options open.
2. Once confirmed, you can review the choice at the crystal. The host still confirms the route at the main gate. A teammate can pick a different trial or skip it.
3. Leave the spawn area to start combat in the objective room. Watch the task under the objective. A timed trial gives you six seconds from the first move. Repeat the opener to try again if time runs out.
4. Finish the objective and clear the room. Completing a task pays once at room clear. Missing it leaves the normal reward and your existing build intact.

![Two trial cards and their rewards](VOID-59-Vault.png)

![An active trial under the room objective](VOID-59-Trial.png)

## Change direction mid-run

Your first three powers equip automatically. Extras stay in the bag. At a cleared gate, use **I → Echoes** to unequip a power and activate another for free. Use **Pause → Squad** to check teammates' active powers. Each power has an independent cooldown. A single shotgun blast can earn one weak hit for the trial, even if several pellets connect.

![Echo equipment and trigger details in the bag](VOID-60-Echoes.png)

When a power fires, its name appears above the ability timers. The squad can see the world effect. Only the triggering player sees the name.

![Clip Shift reloads the rifle on a dash while Guarded remains readable below the activation label](VOID-60-Activation.png)

<details>
<summary>Three combinations to try once you have found the powers</summary>

- **Close the distance.** Hit a weak point with Cryo Relay to chill nearby targets. Dash to one of those neighbors and land a melee blow with Glass Hammer. The shatter can shock the whole group.
- **Spend your last round.** Empty your magazine near a crowd. Black Magnet pulls enemies inward on reload. Backblast sets them on fire and pushes them away when you cast ordnance.
- **Stay in motion.** Fire ordnance, dash and aim for weak points with Clock Thief. Spend the rest of your magazine and reload with Split Second to ready another dash and reduce the active cooldown.

</details>

Each planet deals the six triggers once. The first three planets offer all 18 powers across nine vaults. Later planets prefer powers you missed in a trigger family. When you already own all three, that family's trial pays two insight. Inspecting a card leaves it concealed in the Archive until someone in the host's expedition earns it. Equipment resets at the end of a run.

![Earned and undiscovered powers in the Archive](VOID-60-Archive.png)

## Playtest questions

- Did you choose a different route, weapon or ability because of a trial?
- When a fourth power arrived, was it clear how to make room for it?
- Did an effect feel too strong on a Hard boss or too subtle to recognize? Record the planet, the room, your operator and the equipped powers.

## Windows Development verification

The test checkout used UE 5.7.4 and separate profiles. The capture tool arranges gear and positions for the screenshots. The two combat runs below use a separate automated pilot that moves, aims, shoots, reloads, heals and visits the stations.

| Earth, seed 483404, Mender, Easy | Kills | Shots | Damage taken | Simulated time | XP | Points |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Walk past the vaults | 147 | 1,167 | 131 | 6m 41s | 588 | 12 |
| Visit all three | 144 | 1,053 | 199 | 6m 30s | 588 | 12 |

The pilot earned Pinpoint through weak hits and triggered it in all ten remaining encounters. It missed Double Down and Black Magnet. Both runs extracted normally. Objective waves continue until the mission is secured, so the number of enemies can differ. The second run used fewer shots but took more damage. This single comparison cannot establish the balance of Hard routes or four-player squads.

| Check | Observed result |
| --- | --- |
| Packaged verifier, seed 481537 | Checked 1,000 seeded schedules, both trial types, expiry and retry, single payouts, inventory, checkpoint serialization and resume. All 28 library and effect checks passed. |
| Input and captures | Keyboard and controller replay covered selection, cancellation, commitment and free swaps. Reviewed the vault, trial, bag, Archive and activation frames at 1440 × 810. |
| Squad | Two consecutive host and guest runs on one PC agreed on distinct trial IDs 0 and 9, the host's exclusive right to travel and the guest's equipment change. The observer check now compares the tracer with the barrel at the moment of the shot, before the next animation tick. |
| Regression checks | Public and private lobbies, three local expedition sessions with six processes and 60 controller and display checks passed. |
| Campaign matrix | Easy, Hard and mixed routes across six planets each. 216 accelerated rooms and 159 checkpoint restores. |
| Earlier save | A version-three fixture generated by VOID-44 restored its encounter, kit, timers, pickup, crew and expedition progress. |
| Distribution | Verified 43 files and ran the extracted package with seed 483404 and a disposable profile. |

### Reproduction

Run after building and staging the Development package. The campaign commands write separate reports to the local Saved directory.

~~~powershell
.\Tools\Verify.ps1 -Packaged
.\Tools\TestRouteChart.ps1 -Capture
.\Tools\TestSquad.ps1
.\Tools\TestCampaign.ps1 -Packaged
.\Tools\TestCampaign.ps1 -Packaged -Combat -Seed 483404
.\Tools\TestCampaign.ps1 -Packaged -Echoes -Seed 483404
~~~

Separate-PC multiplayer, long-session human play and the balance of all power combinations remain open playtest work.
