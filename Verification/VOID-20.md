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

Packaged execution pending integration with the checkpoint and disconnect changes.
