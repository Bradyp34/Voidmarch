# Expedition recovery and two-player verification

[Gameplay and route](VOID-40.md) · [Ship decision](VOID-40-Push.png) · [Restart confirmation](VOID-40-Restart.png)

## Three sessions, six processes

Windows Development, 22 December 2026, seed 481537, one host and one guest on the same PC. Both roles exited between sessions. Only the host wrote the campaign save.

| Session | Observed result |
| --- | --- |
| Push | Both players reached Europa with 15 carried points and 14 protected points. The host retained 248 salvage and the guest retained 220. Gear, relics and path ranks matched their own profiles. |
| Restart and wipe | Both recovered the Europa landing and personal kits. Losing the fight banked 7 points and forfeited 8. The balance became 21. The save retained Europa access and cleared Continue. |
| Restart and extract | The next expedition started on Earth with fresh kits. The host pushed to Luna, then extracted. Both saw an 8-point settlement, 35 total points and no resumable run. Clearing old bosses again did not award extra first-clear points. |

Each departure rejects a guest's attempt to decide, waits for a distant teammate and rechecks gathering when the host confirms. The script stages the final boss and depot, skips combat and credits deterministic kits. It runs real server actions, replication, writes and process restarts. Use the [campaign test](VOID-40.md) for regular room transitions.

## Repeat in PowerShell 7

Use a packaged Windows Development game under Play/Windows or pass the inner executable to `-Game` or `-GameExe`. Supply the matching archived builds for the upgrade checks. Use only disposable fixtures. The scripts write isolated profiles and leave private artifacts under Saved.

~~~powershell
.\Tools\TestExpedition.ps1
.\Tools\TestCheckpointUpgrade.ps1 -LegacyExe '.\Play\v0.1.0\Voidmarch\Binaries\Win64\Voidmarch.exe'
.\Tools\TestCheckpointUpgrade.ps1 -VersionOne -LegacyExe '.\Play\VOID-20\Voidmarch\Voidmarch\Binaries\Win64\Voidmarch.exe'
.\Tools\TestProfileUpgrade.ps1
~~~

Both older checkpoint formats restored the original Luna gate, host, cooldowns, equipment and ground pickup. The files used as migration inputs stayed byte-identical. The VOID-28 summary-only upgrade also preserved history and finish ownership after a restart.

The Development verifier exercised cancellation, confirmation, new runs, duplicate award protection, corruption recovery and unknown schema protection. The six-destination tour check created no campaign save. Three additional seeds 734129, 212903 and 501867 each passed 189 checks.

## Remaining playtests

The extracted Windows build matched the packaged executable and passed all 189 baseline checks. The archive contained 42 files and excluded saved profiles, settings and logs.

Check a real squad on separate machines, including latency and loss. Have the host inspect the displayed reward and ask a teammate to step away before committing. On the same run, confirm an early extraction or push to the next world, quit at the landing and reconnect. Record human difficulty and duration separately from scripted timing.
