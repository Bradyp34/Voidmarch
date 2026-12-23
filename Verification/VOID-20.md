# VOID-20 • Returning squad

Run `pwsh -File .\Tools\TestRejoin.ps1` after packaging Windows Development with the VOID-19 save changes. Use `-Game` to select another packaged Development binary and `-Port` to change the loopback port. The default is 17997.

The check starts seven separate sessions on one PC, with up to four simultaneous processes and 21 launches in total. Each session waits for every process to exit before the next starts. The host acknowledges each guest ID before the next guest starts. Each role reuses only its own disposable user directory. The script checks the generated guest IDs across launches without printing them. The normal disk save path stays enabled. Keep the logs and saves under `Saved/Rejoin` private.

| Session | Guests in order | Required outcome |
| --- | --- | --- |
| Seed | 1, 2, 3 | Launch Earth with seed 481537. Save a controlled leg 4 gate with distinct personal kits, three timers per player and one ground weapon. |
| Cancel | 3, 1 | Continue opens the review with Cancel selected. Cancel returns to launch. The host save hash stays identical. |
| Full | 3, 2, 1 | Restore four personal kits in reverse guest order. Each guest also validates its own replicated state and the weapon on the floor. |
| New | 4 | The host sees an unrecognized profile warning. Continue leaves the lobby and disk save intact. |
| Subset | 1, 3 | Confirm removal of the missing player and deploy with three restored kits. |
| Excluded | 2 | The removed profile cannot continue the run after a restart. The disk save hash stays identical. |
| Survivors | 3, 1 | Restore only the three committed profiles after another restart. |

For every successful deployment, the host compares the full kit including HP, ammo, salvage and relics, plus the exact tactical, ordnance and buff timers. Guests allow elapsed time for replication and check both timer offsets. The host also checks the gate, route, seed and ground weapon ID, tier, modifier and ammo.

The harness runs headlessly with scripted gate setup. It does not cover separate PCs, platform identity, a full campaign or the appearance of the menu. For a visual check, select Continue with one saved guest absent. Check the returning and missing loadouts and the warning about a reset profile. Press Back to wait, or confirm only after reviewing who will be removed. A change in connected profiles during review requires another selection from Mission launch.

## Results

The Windows Development build passed all seven sessions on 22 December 2026. All 21 processes exited successfully. The host and returning guests identified each kit in reverse order after a full shutdown. Cancel, a new ID and a removed ID left the host file byte-identical. The smaller roster survived a second shutdown and a different join order.

| Role | Gun index | HP | Relic mask | Tactical / ordnance / buff in seconds |
| --- | ---: | ---: | ---: | ---: |
| Host | 0 | 58 | 1 | 14 / 11 / 8 |
| 1 | 3 | 65 | 2 | 16 / 12 / 11 |
| 2 | 2 | 72 | 4 | 18 / 13 / 14 |
| 3 | 1 | 79 | 8 | 20 / 14 / 17 |

The host verified all four rows on the full restart and the host, 3 and 1 on the final restart. The separate squad and finish checks passed, including per-guest appearance after rejoining and both loadouts in the wipe record.

## Combined Windows Development build

- The extracted archive matched the staged executable and passed 181 checks with isolated user data. The v0.1.0 Luna gate and VOID-28 history upgrades passed, including the in-game reload after migration. Recovery, invalid files and unknown versions passed the [checkpoint checks](VOID-19.md).
- All [five departure cases](VOID-18.md) passed. UE 5.7 writes an error-level notice on deliberate host quit. The harness accepts only the expected host-closure and connection-lost messages for the surviving guest after it acknowledges the new room. The guest then has to use the title controls.
- All 48 planet events agreed between the solo player, server and client. The terrain, [campaign and weapon checks](VOID-38.md) passed.
- A final 3,600-frame [profile](VOID-22.md) recorded a 6.01 ms median room entry, an 8.72 ms worst entry, 6.61 ms P95 and 8.09 ms P99 across all frames. The four forced collections missed 16.67 ms, with a 32.91 ms worst frame. Peak resident memory reached 738.5 MiB.
