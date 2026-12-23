# VOID-18 · Leaving a LAN expedition

A departing guest stops counting toward revives, chest claims and gathering at a gate. The host cancels a revive targeting the departed player and tells the remaining crew how many are still present. A different active revive can continue. The last completed checkpoint remains intact until normal play saves again. A cleared room, a gate purchase or entry to the next room saves the remaining players by identity. Quitting as host returns guests to the title with **Lost connection to the LAN host**.

## Packaged regression check

Use the current Windows Development package with the VOID-19 checkpoint loader. From the project root run

```powershell
.\Tools\TestDisconnects.ps1
```

Use `-Case Claim` to repeat one case, `-Port` to change the default loopback port 18018 or `-GameExe` for an alternative inner Development executable. Each case launches a fresh listen server and two real guests on one Windows PC. All three use different user directories under a new `Saved/Disconnects` run and a disposable save suffix. Only the host may write an expedition checkpoint.

| Case | Disconnect timing | Required behavior |
| --- | --- | --- |
| Down | The downed guest observes the host's revive in progress. | The host cancels one revive. Progress clears with no rescue credit. |
| Open | The last player to claim exits with the chest open. | The other two keep their claims and the gate opens. |
| Claim | The guest requests a gun twice and sees the confirmed trade. | Exactly one old gun drops. Retrying the pickup ID yields a single swap. The other guest can still claim. |
| Shop | Both host and guest buy an upgrade. The guest exits in the shop after seeing the charge. | Only the host's own purchase affects the host's balance. |
| Gate | A guest stays behind while two players try the same gate. | The gate blocks the first attempt, then advances after the guest leaves. |

Each host log must contain exactly one `VM GUEST LEFT` event. The host reloads the next checkpoint from disk and compares both identities, kits, balances, earnings and spending. The remaining guest acknowledges room 2 (room 5 for Shop), two players and the expected personal balance. The host then chooses Quit in the pause menu. The guest verifies the title, cursor and notice, enters Join LAN, backs out and selects Play. The script checks exit codes, errors, markers and save locations. Logs and saves remain in the run directory.

The test uses Earth seed 481537, skips waves, positions pawns and credits test salvage. It exercises gameplay actions and network replication with rendering disabled. It covers normal process exits on loopback. Physical network loss, separate PCs and visual presentation require a manual pass.
