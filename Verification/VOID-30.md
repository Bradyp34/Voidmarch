# VOID-30 · Operator finishes and expedition records

## What to look for

At **Archive → Finishes**, the host can unlock a suit finish for the entire squad. The host and each guest can preview it at **Operators → Augments & finishes**. The rotating model shows the selection. The card names the currently equipped finish and distinguishes locked, owned and equipped options. Select an owned finish to wear it or select Factory to restore the operator's original colors. A teammate's base nameplate shows their finish.

Each host save remembers the captain and each guest separately, using the same local guest identity as checkpoint resume. A new base selection takes precedence over an older checkpoint. A squad wipe ends the expedition and preserves earned finishes. Rejoining requires the same guest profile and an open base.

The debrief shows personal gear and the ordered Easy, Medium and Hard choices. Mandatory boss and recovery gates are omitted. At **Records**, highlight any of the seven most recent runs to see its difficulty choices and final squad loadouts. The host appears first. A loadout covers operator, finish, active augment and path when present, gun and roll, melee and ordnance. Records retain display names without storing guest IDs. Older summaries keep their original text. Missing details are marked unavailable and unrecorded choices in older checkpoints appear as Unknown.

## Repeatable checks

Run these from the project root with a current Development Editor build. Add `-Packaged` to use a current packaged Development build.

```powershell
.\Tools\Verify.ps1
.\Tools\Verify.ps1 -Pictures
.\Tools\TestFinishes.ps1
```

- The verifier checks that preview does not equip, the server rejects a locked finish, a newer selection survives a banked transfer, and the finish remains after five losses. It exercises in-memory Unreal save round trips with original summary fields, missing details, stale or out-of-range choices, a mixed seven-row archive, and a post-wipe account. Look for `VM VERIFY COMPLETE errors=0`.
- The picture run requests `08-Extraction.png`, `09-Finish.png` and `11-Records.png` under the game’s `Saved/Review` folder. Check the preview, card, selected history row and text at the captured resolution.
- The campaign verifier also compares each extracted record with its independent five-gate plan after checkpoint restores.
- The loopback script starts a disposable listen server, joins a guest who equips Ice glass while the host wears Solar brass, then exits and restarts that guest with the same user directory. The returning process sends no equip request. Both processes check their local kit and the finish used to build the remote body. The guest acknowledges the restored selection before a forced wipe. Both peers must receive both final loadouts. Logs are in a fresh `Saved/Finishes` subfolder. The default loopback port is 17994 and can be changed with `-Port`.

The headless network check covers a listen server and one real guest on a single machine. It does not inspect rendered pixels or exercise a full four-person group.

## Upgrade from a packaged VOID-28 save

With both Windows Development packages available, run `.\Tools\TestProfileUpgrade.ps1`. It expects the archived package in `Play/VOID-28/Voidmarch` and the candidate in `Play/Windows`. Override `-LegacyExe` or `-GameExe` with the corresponding inner `Voidmarch/Binaries/Win64/Voidmarch.exe` path if needed.

The script creates fresh user directories and a unique save-directory suffix. The earlier executable receives three points through the Development console. It buys Ice glass through the Archive, deploys to Earth and loses the run to the opening enemies. Use `-PrepareOnly` to stop after checking the original summary in the old binary save.

The candidate opens a copy, checks that the prior summary, remaining points and finish survived, attempts to equip locked Orchid, and deploys as Mender. After the second wipe, another process reads the mixed records back from disk. It must see Mender's new loadout and the original summary with no invented gear. All three logs and both slots remain under `Saved/ProfileUpgrade` for local inspection.
