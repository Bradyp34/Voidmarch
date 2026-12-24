# VOID-65 · Surge combos

Windows Development · Unreal Engine 5.7.4 · 24 December 2026

## Try Icebreaker in under a minute

Open **Surge practice.cmd**, select **Play**, approach the gold globe at Mission launch and choose **Earth**. Move away from the landing pad to start the encounter. Approach the first pack, dash with **Left Alt** and swing with **F** within six seconds. The second action restores your dash. Use it to get clear. Try pulling a group together with a swing, then dashing through them.

The separate solo practice launcher loads a pair at the second objective, room 5 on the HUD and stop 6 on the route map. It does not read or write an expedition save. Return to base to pick another destination. Normal runs still use random offers, equipment requirements and the usual socket limits.

## Six ways to finish

The order is up to you. Repeat the first move and the deadline stays where it was. Miss it and your next trigger starts a new window. The extra effect recharges in eight seconds. The individual powers keep their original evolved benefits the entire time.

| Practice destination | Combo and pair | Actions | Window | Result |
| --- | --- | --- | ---: | --- |
| Earth | **Icebreaker** · Ice wake + Rift edge | Dash and swing a melee weapon | 6 s | Cold blast within 6 m. Deals 210 base damage to frozen foes and 90 to others. Resets dash. |
| Luna | **Solar flare** · Sunstamp + Arc spool | Connect the first shot from a full magazine and land a third weak hit | 8 s | Chain 180 shock to up to four distinct foes. Each jump reaches 7 m and needs a clear path. |
| Mars | **Starfall** · Meteor swarm + Star choir | Use ordnance and an active ability | 8 s | Pull the pack into a 7 m fire blast centered on the toughest visible foe within 24 m. Up to 220 base damage. |
| Europa | **Winter rot** · Spore bloom + Frost bell | Reach a third kill and reload from empty | 9 s | Poison enemies in 9 m and freeze them for 2.4 s. Bosses thaw after 0.32 s. |
| Asteroid Belt | **Lifeline** · Glass thorns + Heartbreak | Survive a damaging hit and break an enemy shield | 12 s | Restore 20 HP and grant 2.5 s of protection to yourself and living allies within 10 m. |
| Outer Ruins | **Thunderhead** · Sinkhole + Storm pike | Hit with a magazine's last round and get a melee kill | 10 s | Reload immediately. For four seconds direct gun hits also apply 40% of base hit power as shock. |

Weak hits and kills count in groups of three throughout the run. The prompt counts the remaining hits or kills. A completed combo belongs to the pilot who performed both actions. Teammates can see its effect and hear a quieter cue nearby.

## In an expedition

![A matching Sunstamp offer shows both actions and the passive bonuses](VOID-65-Offer.png)

1. Take a Surge at a cache. The second socket opens at the first depot, the third on Luna. Inspect the evolution preview when a matching power appears. The last depot guarantees a match when you have one eligible power and room to take the other.
2. Open **I → Exchange** at a gate. A trade costs 45 salvage. Inspect the preview and see which pair it completes. Check **I → Kit** for the two actions and the time limit.
3. In solo play, trigger the first power and open the bag. The encounter and combo timer should both wait. In co-op, compare prompts while each pilot works on a different pair. Going down or leaving the room clears your combo.
4. Earn a new operator challenge, then leave before choosing a cache reward. Reload the same personal profile and check the Armory. A successful challenge should still be credited. The expedition retains its ordinary checkpoint.

![The Kit tab displays the partner, follow-up and recharge time](VOID-65-Bag.png)

## Sound and effects

Six original one-shot effects were generated with Sound. Each stereo source was imported as a non-looping Sound Wave. The game scales the cues separately, applies the listener's master volume and fades other players' effects with distance. The six animated effects share the existing impact mesh budget. They add no camera impulses.

![Icebreaker in a staged encounter on Luna](VOID-65-Combo-1.png)

![Solar flare with the underlying fire blast reduced to reveal the lightning ring](VOID-65-Combo-0.png)

## Verification

Tests used disposable profiles and separate Windows processes on one development PC. The action-order checks exercise the host's Surge handlers directly. The extra Thunderhead check fires the weapon into an enemy weak point. The multiplayer check uses the guest's dash and melee inputs. The screenshots use a scripted enemy lineup on Luna.

The ZIP uses [91cdd72](https://github.com/Bradyp34/Voidmarch/commit/91cdd72fcfc89b7c0aa3ef60d83ab8438cf60f1d14b4ef84f277795970edb7cb). SHA-256 `4d8c987d3904eba57124b2094b7254b4bed1cc42faad305f585dd554d663277a`. After the visual review, the last change capped the guest's displayed time and cleared expired prompts from the host. The Editor, package, network combo, extracted ZIP and save compatibility tests ran on that final revision. The other entries describe the preceding build.

| Check | Observed result |
| --- | --- |
| Editor and Windows Development, seed 481537 | 105 combo checks across both orders of all six pairs. Covered deadlines, repeated actions, room changes, missing partners, single activations, walls, cooldowns, boss control and the six sound assets. The charged shot did more damage with one weak hit credit. |
| Practice | Six original tour deployments and six practice deployments. The latter checked each equipped pair. Neither process created a save. |
| Gear | 2,708 checks, including banking active and passive proof before claiming a reward. |
| Guest restart | A simulated Mender clear sent both proofs before cache claim. The returning guest reloaded them from disk. The host retained the separate Vanguard unlocks. |
| Network combat | Host kept its Solar flare timer private while the guest dashed and swung. Each process saw one Icebreaker. After the recharge, the guest swung and dashed. Both saw the second burst with zero remaining dash cooldown. |
| Rendered review | 57 frames captured at 1440 × 810, including the cache, bag, follow-up, all six combat effects and the earlier playtest screens. Reduced the opaque blast beneath a finisher after reviewing the first set of frames. |
| Handling | 24 weapons, zero hip camera kick, maximum single-shot aimed rise 0.3513°. All 72 clear shots hit weak points and all 72 obstructed shots were blocked. |
| Expedition regression, seed 483404 | The fast route sweep covered 216 stops across three routes with 159 checkpoint reloads. The automated combat run completed all 12 Earth stops and extracted with 145 kills. It chose Overload and Aftershock and earned one of three Echo trials. |
| Distribution | Checked 44 ZIP entries and launched the extracted game with seed 483404. The verifier passed. Checkpoints created by VOID-44 and VOID-59 retained their original encounters, gate, host, kit, timers, pickup and expedition progress. |

### Reproduce

Run from the root of a built checkout with a Development package staged in Play/Windows.

~~~powershell
.\Tools\Verify.ps1
.\Tools\Verify.ps1 -Packaged
.\Tools\TestSurgePractice.ps1
.\Tools\TestRouteChart.ps1 -Capture
.\Tools\TestSquad.ps1
.\Tools\TestFinishes.ps1 -Packaged
.\Tools\TestHandling.ps1 -Packaged
.\Tools\TestCampaign.ps1 -Packaged
.\Tools\TestCampaign.ps1 -Packaged -Echoes -Junction Overload -Conversion Delay
~~~

### Still to playtest

Check the timing and visibility on a controller, with low motion enabled and during a crowded boss fight. Listen for whether the cue competes with attack warnings. Compare real drop rates, time to first combo and extraction decisions across human runs. The automated combat policy favors stat upgrades. Its results do not establish combo balance. Physical LAN, latency and three or four players still need testing.
