# VOID-86 · Ready up together

## Try a two-player run

For a one-PC test, start **Two-player test.cmd**. It opens two windows with isolated profiles. Host a public lobby in one and join from the other. For repeatable solo trial cards, run **Echo trials.cmd** and choose Vanguard.

1. Use the same build on both PCs. Host a LAN lobby on one machine and join it from the other. Start an expedition. After room 1, have both pilots claim their cache.
2. Let the guest use the exit first. Choose Hard and review the two optional trials. Go back to check the route again. Confirm it and choose **Skip trial**.
3. Watch for **1 of 2 ready**. The host can open the ballot from across the map with **Enter** or **D-pad Right** on the default controls. The regular interaction button also works when clear of other pickups. Keep the countdown visible while looking in the bag.
4. Have the guest choose **Unready**. The timer should stop. Vote again, this time taking a trial. Leave the chart and reopen it to check the vote.
5. Have the host choose Easy and skip. The squad should depart immediately for Easy. Only the guest should have a trial. In room 2, check the tracker for completion. Clear the fight to earn the power.
6. At another exit, let the timer run out with one vote. Both pilots should travel. On the ship, split the vote between extraction and pushing deeper. Expect the squad to extract.

![Two pilots at the gate with one vote for Hard and the countdown running](VOID-86-Ballot.png)

![Choose Aurora, Trailblaze or skip the trial](VOID-86-Trials.png)

## What counts as ready

| Pilots | Start the 12-second timer | Leave immediately |
| --- | --- | --- |
| 1 | No wait | 1 |
| 2 | 1 | 2 |
| 3 | 2 | 3 |
| 4 | 2 | 4 |

Anyone can start the vote at the gate. Even a mandatory boss approach has a ready check. Confirming the route and resolving any personal trial submits one vote. Closing the chart keeps it. Unready removes the vote and the pending trial. Falling below the threshold cancels the timer. The server counts connected, living pilots and recalculates after a disconnect.

At departure the route with the most votes wins. The lower difficulty wins a tie. Extraction wins a ship tie. Players who never ready up still travel with their squad and take no new trial. The vote never changes the planet rolled for the expedition.

Trials appear after rooms 1 and 5 on a six-room visit. Each player can accept a separate challenge or skip it for free. A pending choice is private. It becomes part of the run at departure. An uncommitted vote is discarded when you reload a checkpoint.

## Keep an eye on your shield

Try Mender with a wounded teammate. Enter combat to trigger First shield. Use Barrier pulse before the next hit. Compare the shield display, its timer and the HP number. Aegis glyph is another way to protect a group. Warden can shield nearby allies with Ward spores.

Shields stack to **75** and last **8 seconds** from the most recent gain. They absorb damage after armor and other mitigation. Excess damage reaches HP. Shields expire at room clear and do not return after a checkpoint reload.

Room clears and entering the depot no longer give healthy or injured survivors free HP. You can still pay for treatment, gain health from vitality upgrades, revive a teammate by hand and carry Second heart for an emergency. A surviving squad can rescue a downed player on clear. A new planet refills health.

## Look at the crew

Rotate the preview in the Armory. Compare Vanguard's heavy breach suit and shield with Mender's buoyant diving gear. Watch another player run, crouch, aim and jump. Check their outline from the side, then look at your own gloves and cuffs. Character artwork does not change the collision capsule, hit detection or unlock rules.

| [Vanguard](VOID-86-Vanguard.png) | [Mender](VOID-86-Mender.png) |
| --- | --- |
| ![Vanguard in heavy armor](VOID-86-Vanguard.png) | ![Mender in a diving suit with barrier buoys](VOID-86-Mender.png) |
| [Pyre](VOID-86-Pyre.png) | [Catalyst](VOID-86-Catalyst.png) |
| ![Pyre with swept wings](VOID-86-Pyre.png) | ![Catalyst floating above the platform](VOID-86-Catalyst.png) |

The optional `Tools/CaptureOperators.ps1 -Wardrobe` review runs in a disposable development scene. It reveals all fourteen operators for art review. It leaves the player's collection alone. Normal previews still conceal secret operators.

## Verification

The Windows Development build uses Unreal Engine 5.7.4. Use matching builds. LAN discovery now advertises protocol 19. The vote and pending trial fields are transient gameplay state. The saved challenge still uses the existing Echo checkpoint format.

| Check | Result |
| --- | --- |
| `Verify.ps1 -Packaged` | Passed. Includes one to four players, threshold boundaries, ties, checkpoint behavior, 1,000 trial decks, damage reporting and reduced-motion effects. |
| `TestSquad.ps1` | Host and guest saw the same trial IDs, 0 and 9. The guest started and canceled a vote, the host committed a different trial and both advanced together. A guest effect shielded the host for 27 while leaving HP at 30. Both sight and shoulder tracer checks passed. |
| `TestExpedition.ps1` | Three loopback sessions. The guest joined ship votes from the spawn area. A split vote resolved to extraction and both peers recorded eight banked points. Pushing, saved-party reload and wipe settlement passed. The timer expiry case advances the server deadline in the test. |
| `TestDisconnects.ps1 -Case Gate` | One ready pilot out of three did not start the timer. After a disconnect the remaining two advanced and saved the new roster. |
| `TestCampaign.ps1 -Packaged -Seed 481537` | Four accelerated route plans covered 144 rooms. This checks progression and saves, with encounters skipped. |
| `TestCampaign.ps1 -Packaged -Echoes -Junction Overload -Conversion Delay` | The seeded combat pilot cleared all six rooms on Easy and earned Pinpoint and Double Down. |
| `TestRejoin.ps1` | Seven sessions with 21 processes covered reverse join order, cancellation, absent players, new guests and a surviving subset. |
| `TestPlanets.ps1 -Packaged` | Solo, host and guest each passed 60 checks across six worlds, including both bosses and extraction. |
| `TestAbilities.ps1 -Packaged` | The isolated ability encounter passed. |
| `TestAbilities.ps1 -Squad` | One host and three guests observed the same eight events and matching impacts with standard and reduced motion. |
| `TestRouteChart.ps1 -Capture` | Keyboard and gamepad replay passed. Captured 138 frames, including a simulated two-player ballot and the final boss approach. |
| `CaptureOperators.ps1` with and without `-Wardrobe` | Both sets of fourteen previews passed. The screenshots above use normal unlock visibility. |

These are local tests. Network tests run separate processes on one PC. Network latency between PCs, player comfort with the timer and the healing economy over a full human expedition still need playtesting.

## Windows handoff

Matched 444 tracked build inputs against the tested checkout. The ZIP contains 55 packaged files and excludes profiles and logs. The extracted launcher passed verification with seed 483404 in an isolated profile. Keep all clients on the same build.

- Windows Development ZIP size is 352,898,689 bytes.
- SHA-256 is `B67C6D1B09D9A1AE3AB5303138BCBAF3881785458AB2C82EE77FD377093A169D`.
