# VOID-19 · Checkpoint migration and recovery

The following describes the original version 1 release. The [expedition build](VOID-40.md) writes version 2, reads both previous formats and protects the ship bonus. Keep a backup before changing versions.

## What happens to a save

The Windows host owns `Saved/SaveGames/Voidmarch_1.sav`. A legacy UE 5.7 GVAS profile loads directly, including v0.1.0 and summary-only history. Opening it does not rewrite it. The next successful save retains the original as `.sav.bak`. The old game cannot read the new primary.

New files start with `VMCP`, schema 1, payload byte count and CRC32. Each field is four bytes, little endian. The payload uses Unreal's tagged profile format. Load checks the envelope, UE header, class, archive completion and gameplay values before exposing the profile. The checksum detects accidental corruption. Legacy saves never had a checksum, so a changed value that remains plausible can pass validation.

The host writes `.sav.tmp`, flushes it and reads it back. A valid primary moves to `.sav.bak` before the staged file becomes the primary. The first save creates an additional verified copy. An incomplete temporary file never takes precedence over a committed save.

- A missing or damaged primary falls back to a valid backup. The next save keeps that backup and moves any damaged primary aside.
- A newer schema in either committed file blocks writes. The readable copy can be played in memory. Update the game before continuing to save progress.
- With damaged files and no readable copy, saving stays disabled. Close the game, keep copies of the affected files and restore a known good copy before restarting.
- A persistent host notice appears on the title, at the base and on Mission launch. A failed write also alerts the squad.

## Repeatable Development checks

Run from the project root in PowerShell 7. Keep the archived v0.1.0 Development package intact under `Play`. Pass the inner executable, in a directory without spaces below `Play`. Give `-GameExe` the new inner executable when it is staged elsewhere.

~~~powershell
.\Tools\Verify.ps1
.\Tools\Verify.ps1 -Packaged
.\Tools\TestCheckpointUpgrade.ps1 -LegacyExe '.\Play\v0.1.0\Voidmarch\Binaries\Win64\Voidmarch.exe'
.\Tools\TestProfileUpgrade.ps1
~~~

The baseline verifier generates a disposable two-person checkpoint under `Saved/CheckpointTests`. It checks ID order, equipment, cooldowns, a pickup, the cleared room and account points after rotation. It simulates interruption during staging and between renames. It also tests truncated and altered bytes, future schema write refusal with byte comparisons, invalid equipment, duplicate IDs, inconsistent timers, a sector bank and the original solo inventory layout.

The upgrade script is the v0.1.0 fixture generator. Its input is a synthetic solo operator named Captain. The old process advances from Reward to Gate on Luna, leg 5, with seed 481537. An isolated new process imports a copy and actually resumes it. The test checks the original host, operator, money, magazine, relics, HP, three cooldowns, pickup 73, kill count and cleared state. The script checks that the original bytes remain unchanged. `-PrepareOnly` runs just the archived process. The existing profile upgrade script separately exercises the VOID-28 summary and finish migration.

## Scope

Interruption checks reproduce the on-disk states at write boundaries. They do not exercise a physical power loss or simultaneous writers. A writable local filesystem and a single host process per save directory are assumed. The legacy header reader targets UE 5.7 GVAS v3 with optimized custom versions. Recheck the reader and fixtures when changing engine versions.
