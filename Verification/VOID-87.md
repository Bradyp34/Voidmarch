# VOID-87 · Redline

## Try the tradeoff

Open **Redline practice.cmd** and choose Play. Use the gold globe at Mission launch. Pick a module and move away from the landing spot. A strip above your abilities shows the trigger, charges or cooldown.

For a quick test, choose **Last Ember**. Fire the first three rounds into the ground and hit a group with the fourth. Reload after three shots instead and compare the next hit. Then try **Splitstream**. Dash, fire a deliberate miss and check that you still have four charges. Shoot a cluster of enemies to see lightning bounce between them.

Practice uses a separate profile. You can choose an operator and keep their abilities. The preset supplies the equipment and module. Campaign progress is untouched.

## Make a decision in room 4

During a regular expedition, open the fabricator and select **Redline**. Each pilot has one slot. Decide between two offers, or keep your current setup. Both installation and replacement cost **90 salvage**. Replacing a module discards it. A new one activates immediately.

An active module caps your temporary shield at **25** and raises incoming damage by **25%** before mitigation. Switching it off at a depot restores the usual shield limit of **75**. Switching it on or off costs nothing. You keep your module across planets and checkpoints. Charges and cooldowns reset between fights.

Try a co-op run with different choices. Have one pilot install a module and the other leave theirs off. Use Mender's Barrier pulse together. Compare shield values and ask each player how much health they have left after the next boss. Remember that the [squad gate and trial rules](VOID-86.md) still apply.

## Six ways to fight

| Module | Trigger | Effect at base strength |
| --- | --- | --- |
| Deadeye | Hit an eye on three consecutive shots. A miss or body shot resets the streak. | Hit the target and up to three more lined up behind it for 230 damage. Recharges in 1.25 seconds. |
| Splitstream | Dash, then land four gun hits. | Each hit deals 125 shock damage and can jump twice, up to 12 m per jump. |
| Faultbreaker | Hit with a melee swing. | Deal 350 damage to up to five enemies within 8 m and knock them back. Recover 0.55 seconds of dash cooldown. Recharges in 1.8 seconds. |
| Last Ember | Hit with the magazine's last round. | Ignite up to five enemies within 6 m for 500 fire damage. Recharges in 2 seconds. |
| Rimeburst | Use ordnance and land a shot. | Freeze up to five enemies within 9 m for 440 damage. Recover 3 seconds of ordnance cooldown. Bosses thaw faster. |
| Sky Volley | Use your active ability and land five shots. | Each shot calls down a 4 m blast for 210 void damage against up to five enemies. |

Each trigger pull counts once, even with a shotgun. A miss preserves charges from a dash, ordnance or an active. Repeating the trigger refills the charges up to the normal limit. An enemy killed by the original shot can still anchor a blast. Solid cover blocks secondary hits. The base damage scales with weapon strength. Armor, resistances, shields and boss defenses affect the final damage.

## In the Windows build

![Compare Deadeye with Faultbreaker and check the cost before committing](VOID-87-Fabricator.png)

![Last Ember on the final Cinderburst round](VOID-87-Hit-4.png)

Check the field menu for a reminder of your trigger and risk. In **Squad**, select a pilot to see their module and shield cap, or whether they have switched it off.

| [Field menu](VOID-87-Pause.png) | [Squad loadout](VOID-87-Squad.png) |
| --- | --- |
| ![Rimeburst and Ram lock together](VOID-87-Pause.png) | ![Sky Volley active with a 25-point shield cap](VOID-87-Squad.png) |

## Verification

Windows Development build with Unreal Engine 5.7.4. Run the PowerShell scripts from the Tools directory. Use the same build on each PC. LAN discovery now uses protocol 20.

- **Verify.ps1 -Packaged** passed. This includes 59 module checks, 65 effect checks, 128 seeds across six depots, personal kit serialization, invalid and repeated transactions, and the existing combat and progression suite. Effects use at most eight simultaneous impact groups. The highest single effect in the test used 672 triangles.
- **TestRedline.ps1 -Packaged -Capture** passed on seed 483404. The replay used keyboard and controller input at the fabricator and the live weapon, melee, dash and cast code against a fixed group of enemies. It checked one charge spent for a nine-pellet shot, visible impacts, expiry and damage. The dash movement was canceled after activation to hold the same camera position. The launcher test uses **-Tour** in place of **-Capture**.
- **TestSquad.ps1** on seed 481537 recorded Deadeye and Splitstream bought by different players for 90 salvage each. Duplicate transactions failed. Only the guest reactivated their module. Both players saw a 50-point hit leave the host at 100 HP with 25 shield and the guest at 62.5 HP with zero shield. An attempted mid-fight toggle failed.
- **TestRedline.ps1 -Packaged -Tour** passed all six launch presets. **CaptureOperators.ps1 -Wardrobe** rendered all fourteen operator previews in the test scene.
- **TestAbilities.ps1** passed both the packaged solo scenario and the four-process squad scenario. The host and three guests observed eight ability events and the same impact mask with standard and reduced motion.
- **TestRouteChart.ps1** and the gate case of **TestDisconnects.ps1** passed. **TestExpedition.ps1** passed three two-player sessions on loopback covering extract, push and wipe.
- **TestPlanets.ps1 -Packaged** passed 60 checks each for solo, host and guest. **TestCampaign.ps1** completed 144 accelerated rooms across four routes and a separate six-room combat run with trials, Overload and Delay.
- Rendered **TestRedline.ps1** at 1280 × 720, 1440 × 810 and 1920 × 810. Each captured ten frames covering the fabricator, six impacts, pause and squad views.

## Expedition comparison

For each pair, the same automated Vanguard started with the pulse rifle on the same seed. Both used the same policy for bonus objectives, dodging, equipment links and upgrades. The Redline pilot could spend at each depot. It preferred Deadeye, then Last Ember, Sky Volley, Rimeburst, Splitstream and Faultbreaker. It kept an existing module if neither offer ranked higher.

Run `TestDeepRun.ps1 -Packaged -Seed 483404 -Risk Hard -Invest -Bonus -Counter -Links` and repeat with `-Redline`. The in-game clock counts active combat after leaving spawn. Damage taken counts HP lost across planets, including the last fight in a wipe. Damage absorbed counts shield points spent after mitigation. Module damage counts immediate hits. Later burn ticks are separate.

A wipe is a valid balance result. The comparison includes the different purchases and combat decisions that follow from accepting a module. It does not isolate the damage multiplier or estimate a human win rate.

| Start and difficulty | Seed | Standard clock | Redline clock | HP lost, standard | HP lost, Redline | Redline activations | Immediate damage |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Earth Easy | 483404 | 14:40 | 13:53 | 57 | 84 | 277 | 69,956 |
| Earth Medium | 483404 | 16:12 | 15:20 | 72 | 84 | 361 | 91,528 |
| Earth Hard | 483404 | 24:56 | Wipe at 6:17 | 243 | 208 before wipe | 112 | 24,643 |
| Luna Medium | 100004 | 16:20 | 14:55 | 25 | 25 | 305 | 79,672 |
| Luna Hard | 100004 | 20:45 | 19:19 | 6 | 41 | 407 | 126,229 |
| Earth Hard | 483417 | 25:05 | 23:11 | 245 | 412 | 409 | 162,774 |

Eleven runs reached extraction after 36 rooms. On seed 483404 at Hard, the pilot bought Deadeye, cleared Earth in 200 seconds instead of 214 and fired 73 fewer shots. It then wiped on the second planet's final boss after clearing 11 rooms. Comparing its accumulated injury total with the 36-room control would be misleading.

The other five pairs finished 47 to 114 seconds faster with Redline. Four of those runs lost more health and one lost the same amount. On 483417 the pilot paid 270 salvage to install Sky Volley, switch to Last Ember and finally take Deadeye. On the other seeds the pilot bought Deadeye for 90 and kept it.

The control on Luna Hard took very little damage. Compare other operators and builds on these seeds before changing the starting destination or enemy balance. Only three seeds and one play style were exercised here. Human timing, listening comfort, co-op balance and latency between PCs still need playtesting.

## Windows handoff

All 456 tracked build inputs checked against the isolated gameplay build matched. The ZIP contains 56 packaged files, with no saved profiles or logs. The extracted game passed verification on seed 483404 in a separate profile.

- Windows Development ZIP size is 352,957,263 bytes.
- SHA-256 is `BAB90C43AA666283069D43FBC740C511D4983C8A1EA5EA726BBC48C7920C82FF`.

The previous build is untouched. The optional Redline tab appears on the current six-room itinerary. Older twelve-room visits keep their original fabricator. Both co-op tests and the expedition simulations ran on one PC.

An outstanding co-op issue predates this build. Every player still needs to take their reward before the first person can open the exit vote. An idle player at the cache can hold up the squad. VOID-88 tracks preserving outstanding personal rewards when advancing.
