# VOID-74 · Echo trials

## Try the two cards

Open **Echo trials.cmd** in the extracted Windows build. Start a fresh expedition on Earth as Vanguard. After the first room, take your reward and interact with the crystal by the exit. This launcher uses seed 101752 and a separate profile.

![Aurora and Trailblaze in the Echo Vault](VOID-74-Trials.png)

**Aurora** · Land 3 melee hits within 8 seconds of using Breach pulse.

**Trailblaze** · Dash on the ground, land 3 eye shots, and finish with a melee hit, all within 7 seconds.

The lower part of each card describes the reward. Pick a card with the mouse, number keys or D-pad and confirm with Enter or A. You can read it again at the crystal before leaving.

## During the next fight

The HUD shows your trial name and [Incomplete](VOID-74-Incomplete.png) until the last action counts. It then shows [Complete](VOID-74-Complete.png) with a check mark. The [Echoes tab](VOID-74-Inventory.png) uses the same status. Neither display reveals how far along you are.

The first action starts the clock. Each shot or swing counts once. You can hit the same enemy repeatedly. If you run out of time, the attempt resets silently and you can try again in the same fight. Clear the room to collect your reward. Each squad member has their own trial.

## Verification

- The Windows Development build checked 18,000 trial combinations across 1,000 seeds, six planets and three vaults per planet. It compared the description at the vault with the following fight, verified the count and time against the host's rules, and checked that an expired attempt and every partial attempt remain incomplete.
- The packaged replay verified both sentences above with Vanguard. It captured 109 frames across the interface, including the card pair, the inventory and both states of the combat row at 1440 × 810.
- A second pair of cards at seed 100746 covered Backblast and Clock Thief. The replay selected a trial with a controller and completed both challenges through the usual grenade, shot, melee and dash actions. These are automated tests on one PC.
- The packaged gameplay check includes loading an accepted trial from a checkpoint and granting its reward once. This update leaves the existing saves, LAN protocol and reward rules unchanged.

To reproduce the checks with a locally staged Development build, run the following commands from the project root.

~~~powershell
./Tools/Verify.ps1 -Packaged
./Tools/TestRouteChart.ps1 -Capture
~~~

The Windows playtest in `Play/VOID-74` uses [1e0138e](https://github.com/Bradyp34/Voidmarch/commit/1e0138eb19038cecec304c57c962bcae25047279e1bfe7b225b01c746db69074) and existing cooked content. All 290 compared inputs matched the verification checkout. The ZIP contains 50 files and is 344,497,625 bytes. Its SHA-256 is `786CA7917A5EFAADED71B078ECF9D903419AA8DF5539B7EB19771D5471AD3A34`.
