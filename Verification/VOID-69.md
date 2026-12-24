# VOID-69 · Crown hunts and the Echo checklist

## Read the trial before you leave

Run **Echo trials.cmd** and start on Earth as Vanguard. After the first room, collect the reward and press **E** at the floating crystal near the exit. Choose [one of the two trials](VOID-69-Trials.png). These examples use default keyboard controls. Your card shows the buttons you actually use.

| Trial | Start the timer in the next fight | Finish before time runs out |
| --- | --- | --- |
| Backblast | Throw the Shatter grenade with **Q**. It can miss. | Land three melee hits with **F** within **8 seconds** of the throw. |
| Clock Thief | Shoot an enemy in the eye. | Land two melee hits with **F**, then dash on the ground with **Left Alt**. Finish within **7 seconds** of the eye shot. |

You can hit the same enemy repeatedly or switch targets. Each swing or shot counts once. Misses and extra moves leave your progress intact. If the timer expires, start at step 1 again while enemies are still fighting. After you finish the steps, clear the room to receive the reward. Each pilot earns their own Echo.

The [combat tracker](VOID-69-Progress.png) shows what you still need and previews the following step. Open **I → Echoes** to see the [whole checklist](VOID-69-Checklist.png) even if you have already collected a power. The fight continues while the bag is open in multiplayer.

## Choose a Crown hunt

Start a fresh expedition. Check the [route map](VOID-69-Route.png) at either of the first two depot exits, before stops 5 and 9. Medium and Hard offer two different elites. Choose Easy to skip the hunt. Older saves keep their original rules.

One of the regular enemies arrives wearing the crown. Watch for the warning sound and the charge above its head. Shoot its eye or land a melee hit during the charge to interrupt it and stun it for two seconds. For ground attacks, move off the mark or jump over the blast. Storm strikes twice.

Kill the elite to [claim the power](VOID-69-Claim.png) for the entire squad. It works immediately, takes no loadout slot and lasts through the next depot. Hold **Tab** to review it. One teammate spending their effect leaves everyone else's ready.

### Try a specific fight

Run **Crown hunts.cmd**, choose **Play** and use the gold globe at Mission launch. The planet selector in this practice mode takes you to the corresponding hunt with a separate profile. A campaign shuffles the pairings.

| Practice destination | Elite and attack | What to do after the kill | Cooldown |
| --- | --- | --- | --- |
| Earth | [Ember](VOID-69-Ember.png) marks a fire blast. | Kill a target near a group. Enemies within 5 m take 140 fire damage. | 3 s |
| Luna | Storm strikes the same spot twice. | [Shoot an eye](VOID-69-Storm.png) to shock up to three other targets within 9 m for 110 each. | 2 s |
| Mars | Rime marks a frost blast that delays dashes. | Dash to freeze enemies within 7 m for 2 seconds. Bosses thaw after half a second. | 4 s |
| Europa | Briar heals nearby enemies for 25% of their maximum health. | Land a melee hit to recover 14 HP and deal 90 toxic damage around the target. | 3 s |
| Asteroid Belt | Eclipse speeds up nearby enemies. | Use a grenade or spell to move faster for 3 seconds and cut 4 seconds off your active cooldown. | 5 s |
| Outer Ruins | [Bastion](VOID-69-Bastion.png) shields nearby enemies. | Finish a reload for 1.6 seconds of protection and 3 seconds of Overdrive. | 6 s |

## Windows development verification

| Check | Observed result |
| --- | --- |
| Echo trials | Verified 1,000 seeded decks. Scripted combat on seed 100746 completed Backblast and Clock Thief as Vanguard and checked early inputs, the countdown, one remaining hit and the checklist while another Echo was equipped. |
| Crown hunts | Verified 6,144 offers on 256 seeds and loaded three new audio cues. All 86 combat, 73 power and 48 model and warning checks passed. |
| Presentation | The 1440 × 810 offscreen replay saved 95 frames. It spawned all six elites, interrupted each charge with an eye shot, and confirmed the stolen Storm power damaged a second target. |
| Campaign | Three routes across six planets passed 216 stops and 159 checkpoint loads. The checks compare the active crown before and after loading, on entry, and after the elite dies. |
| Two players | The host and guest saw Bastion charge before the kill, shared the power and each received one activation on reload. The guest received only their own cooldown. Public and private lobby checks passed on loopback. |
| Other checks | All 198 impact checks, 72 exposed and 72 blocked shots passed. Five practice modes covered six destinations each without creating a campaign save. |

### Pacing sample

The same automated Mender pilot used a starter pulse rifle on Earth with seed 483404. Both routes used Easy for the three objective choices. The second route used Medium at the other two gates to take both hunts. Changing difficulty also changes the enemies, layout and rewards, so this comparison does not isolate the effect of the crowns.

| Route | Stop 5 | Stop 9 | Total game time | Kills | Damage taken | XP |
| --- | --- | --- | --- | --- | --- | --- |
| All Easy | 22 s | 24 s | 6 min 47 s | 148 | 254 | 588 |
| Two Medium hunts | Briar, 29 s | Bastion, 28 s | 6 min 47 s | 150 | 185 | 612 |

Both runs extracted successfully. The two hunt rooms together took 11 seconds longer. Other rooms offset that time. A single pair of bot runs cannot establish human pacing or difficulty.

The first hunt run exposed a gap in the test. It rejected the protection granted by Bastion on reload. The test now checks the matching activation, room and 1.6-second limit before allowing that protection.

For repeat runs use **Tools/Verify.ps1** in editor and packaged modes, **TestCampaign.ps1** with `-Packaged` and then with `-Packaged -Combat` and `-Packaged -Hunts`. For the trial examples use **TestRouteChart.ps1** with `-Capture`. The campaign bot selects Mender and receives different trials. Also run **TestSquad**, **TestLobbies**, **TestSurgePractice**, **TestImpacts** and **TestHandling**. Use the packaged switch for impacts and handling.

These are scripted tests on one PC with muted playback. Check the sound mix, readability during chaotic fights, physical controller input and real LAN latency with human players. Use the same build on every squad PC.

The Windows Development ZIP contains 48 files. The extracted build completed verification with zero errors. The ZIP SHA-256 is `A545D2D0B09C1170AE31EE779A244275F49F26CF401FFE15DA6BDDB5040484B9`.
