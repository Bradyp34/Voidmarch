# VOID-77 · Six-room expeditions

[Issue](https://bradypprivate.atlassian.net/browse/VOID-77) · [Future destinations](https://bradypprivate.atlassian.net/browse/VOID-78)

## Playtest

Use the same Win64 Development build on each PC. Pick a **new Earth expedition** on a profile without an active run, or finish your current run first. Earlier checkpoints keep their schedule through the end of that expedition. Practice launchers can still use custom scenarios.

1. Clear the landing. Compare all three routes before travelling. Look for different terrain, pressure and reward tiers. Enemy totals, lineups and specific loot should stay hidden.
2. Choose a route. The objective, first boss and depot all inherit that choice. Check the lock at each gate. After room 3, take a reward before defending the depot.
3. Visit the [fabricator](VOID-77-Depot.png) in room 4. All three conversions and a return to Standard should be available. Choose a different risk for the assault and final boss. Check that room 6 inherits it.
4. Clear the second boss and claim the last cache. Meet at the gate to extract or push deeper. Save and reload at a gate to check the same choices and payouts.
5. Compare another run on the same operator. Record the route, time to clear, damage taken, revives and whether a better cache changed your build. Compare the opener and how enemy roles interact, especially on Hard.

![First gate with a three-room commitment](VOID-77-Opening.png)

![Two-room choice after the depot](VOID-77-Risk.png)

![Final boss with the route locked](VOID-77-Finale.png)

![Example reward shown after the fight](VOID-77-Elite.png)

## Design and compatibility

- New expeditions use visit format 6. The initial landing has no difficulty bonus. Choices are recorded at the end of rooms 1 and 4. Both boss encounters vary the boss breed, arena and planetary hazard. The last boss is tougher at a given risk.
- The enemy mix uses a seeded pool for each world. Easy limits complex attacks, Medium adds specialists, and Hard combines dangerous frontliners and support. Reinforcement timing, density, durability and damage also differ.
- Risk changes the clear payout, experience, insight, Surge odds and the quality of a featured choice. Hard promotes both attributes on its elite offer. The Earth junction bonus stacks. The player sees rolled stats at the cache.
- Each planet has one depot. Echo vaults after rooms 1 and 5 lead to trials in rooms 2 and 6. Stolen crowns carry through the final boss. On a fixed Medium or Hard route all six worlds deal different crowns.
- Earlier saves retain the long itinerary and previous offer logic. The LAN discovery version changed to keep mismatched builds out of the lobby list. There are still six campaign destinations. Automatic alternatives, dedicated planetary rosters and a larger world pool are tracked separately in VOID-78.

## Test record

Win64 Development, UE 5.7, gameplay commit `3f02ffe`. Tests used isolated profiles.

| Check | Result |
| --- | --- |
| Editor, packaged verification and extracted copy | Passed with zero errors in all three checks |
| Generation | 1,836 deterministic, unique, connected layouts across new and previous schedules |
| Route checks | 180 previews and both gate choices across all six worlds, including the boss and depot locks |
| Encounters and loot | 1,440 formations, 3,072 reward hands including 960 elite choices, 64 stacked bonuses and 9,216 crown cases |
| Fast campaign, seed 483404 | Four routes, 144 rooms, 48 boss encounters and 212 checkpoint reloads. This accelerated check skips combat. |
| Combat replay | Six Earth rooms with a crown hunt. Separate clears with Echo trials, including an Overload and Aftershock run. |
| Multiplayer | All six worlds passed 54 milestones per role in solo and two-player loopback. Three expedition sessions covered push, loss and extraction. Squad, finish, lobby and invite-code checks also passed. |
| In-engine review | 124 captures from the chart suite and eight conversion captures. Reviewed both forks, the locked finale, the elite cache and the four-row conversion menu at 1440 × 810. |

## Same-seed playtest comparison

An automated pilot played Earth with live combat, using the same difficulty at both gates. Each pair used the same seed and a fresh isolated profile. The route changes terrain, offers and opponents, so the figures reflect the whole route. All four tests extracted.

| Seed | Route | Run clock | Damage taken |
| --- | --- | ---: | ---: |
| 483404 | Easy | 3m 21s | 191 |
| 483404 | Hard | 5m 31s | 452 |
| 100746 | Easy | 3m 01s | 76 |
| 100746 | Hard | 5m 34s | 520 |

For a repeat, run the packaged Development executable with `-VMVerify -VMCampaign -VMCampaignCombat -VMSeed=483404 -UseFixedTimeStep -FPS=60` and a fresh `-UserDir` for each case. Add `-VMHardProbe` for Hard. These timings measure automated play. Human balance and separate-PC co-op still need feedback.

The Windows archive contains 51 files. Its SHA-256 is `41EA0D72B3B3A20231AA8246FB48239FEE4C24C350EBD185DA4CD71BA46F9797`. The code, tools and captures are versioned separately from the binary distribution.
