# VOID-32 · Windows Shipping candidate

**0.2.0-rc.1 is a pre-release. No-go for a stable release until the exact ZIP passes on a PC without Unreal Engine.** Use candidate tag `candidate/VOID-32-0.2.0-rc.1` on the reviewed source commit. Keep the last known-good release available. A changed candidate needs a fresh version, tag and checksum.

## Build and verify

Use PowerShell 7 on the build machine with Unreal Engine 5.7.4. Start with a clean checkout, build the editor module, then run the Shipping build. [Ship](../Tools/Ship.ps1) runs BuildCookRun for Win64 Shipping with a full cook, staging, packing, archive and `-nodebuginfo`. The Development package in `Play/Windows` remains separate.

~~~powershell
.\Build.ps1
.\Tools\Ship.ps1
.\Tools\TestShipping.ps1
~~~

To rebundle the same staged Shipping build with its engine's redistributable, run `.\Tools\Ship.ps1 -ArchiveOnly` and repeat verification. Rebuild after any source, config or content change. The stage is `Play/Shipping/0.2.0-rc.1/Windows`. Only the two sibling files below are distribution assets.

- `Voidmarch-0.2.0-rc.1-Windows.zip`
- `Voidmarch-0.2.0-rc.1-Windows.zip.sha256`

The [manifest](../Tools/Shipping/Manifest.ps1) selects exact names for the Shipping executable, bootstrap, runtime libraries, cooked data, Microsoft runtime installer, LAN launcher and [quick start](<../Tools/Shipping/Quick start.txt>). Rebundling checks the decompressed files against their sources. The [verification tool](../Tools/TestShipping.ps1) validates the sidecar and reads each entry. It rejects duplicate, unlisted and empty files, missing requirements, invalid executable headers and a bootstrap pointing to another build. It never launches the game or installer. Keep the raw stage, local profiles and debug files private.

Before assigning the candidate tag, run the checks above and record the source commit and ZIP digest. Publish both files together on the matching **pre-release** only after review. Paste the full SHA-256 digest into the release notes so testers can compare it separately. Include the known issues, previous build link and rollback steps. Leave the stable tag and latest stable release in place.

## Install on a clean PC

1. Use a separate Windows x64 test account on a machine without Unreal Engine or development tools. Record Windows version, GPU, driver, available disk space and whether the Visual C++ runtime is already installed.
2. Download the ZIP and checksum. In PowerShell, run `Get-FileHash .\Voidmarch-0.2.0-rc.1-Windows.zip -Algorithm SHA256` and compare the full digest with the published value and sidecar. Stop on a mismatch. Extract the entire ZIP into a fresh location with spaces in its path.
3. Launch `Voidmarch\Voidmarch.exe`. If Windows reports a missing Visual C++ runtime, verify the Microsoft publisher of `Engine\Extras\Redist\en-us\vc_redist.x64.exe` in the extracted game folder and install it, then retry. Record any prerequisite prompt. Microsoft documents [x64 runtime versions and compatibility](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist?view=msvc-170).
4. **Fresh start.** Confirm a new profile has no existing expedition. Set sensitivity and rebind one key. Start Earth, clear a room, claim a reward and record the seed, room, kit and salvage. Exit normally and relaunch. Verify the settings and Continue, including equipment and the cleared room. Check for unexpected writes in the extracted folder.
5. **Trusted LAN.** Install the same ZIP on another PC. The host starts `Host LAN.cmd` and stays at base. Guests use **Join LAN** on the title screen with the host's private IPv4 address on UDP 7777. Exercise mouse, keyboard and controller entry, cancellation, invalid input and an unreachable host. Try the fourth seat, a full squad and joining after deployment. Check that the host can save, quit and resume with the same crew. Never expose the listener to the public internet.

## Upgrade and recover without touching a player's profile

Close both builds. Use a disposable previous-build test account with a known checkpoint and saved settings. Record the old build, planet, room, kit, currency and key binding. Retain the previous installation and a separate backup of its full `Saved` directory. For an upgrade rehearsal on the QA machine, supply the path to a **copy** of that directory.

~~~powershell
.\Tools\TestShipping.ps1 -Archive '.\Downloads\Voidmarch-0.2.0-rc.1-Windows.zip' -PreviousSaved '.\QA\Old\Saved'
~~~

The script reads `SaveGames\Voidmarch_1.sav` and `Config\Windows\GameUserSettings.ini`. It checks the save header, copies both files to unique test folders under `Saved/ShippingChecks` and verifies their hashes. It truncates only the **Failed** copy, detects the difference, restores **Recovery** from **Backup** and checks that both original files stayed unchanged. It prints the private run directory. Never distribute it.

Use separate disposable Windows accounts, or launch each build manually with `-UserDir="<absolute path to branch>"`. Confirm where the clean run writes settings before continuing. If the override is ignored, isolate each branch with a separate test account. Keep both **Backup** and the original previous-build copy closed to the game.

| Branch | Manual check | Pass condition |
| --- | --- | --- |
| Clean | Launch the extracted candidate, change a setting, save a new run and quit. | A new profile appears only in the intended test location. Relaunch restores the run. |
| Upgrade | Open the copied older save in the candidate. Continue, collect a reward, exit and relaunch. | Prior progress, settings and kits survive. Later progress persists. Check old floor drops remain reachable. |
| Failed | Treat the truncated copy as an interrupted upgrade. Quarantine this folder and stop further writes. | The hash mismatch is detected. The good copy remains unchanged. |
| Recovery | Open the restored copy with its original build. | The previous checkpoint, settings and gear match the recorded values. |

The file rehearsal cannot establish Unreal deserialization, automatic rollback or gameplay compatibility. [Current resume logic](../Source/Voidmarch/VMProgress.cpp) matches crew identities and repositions old floor drops. Use the original squad for the upgrade check. Accepting a subset commits that smaller roster.

**Rollback for players.** Close Voidmarch, preserve the failed folder for private diagnosis and extract the previous build into a separate empty directory. Restore a copy of its matching full `Saved` backup into the original profile location. Verify the expected checkpoint before starting another run. If no known-good backup exists, retain all copies and avoid saving over them.

## Evidence and release decision

An isolated packaging rehearsal on 22 December 2026 used synthetic Windows headers and placeholder profile bytes. The round trip and recovery checks passed. The verifier rejected a wrong checksum, embedded save, duplicate file, path traversal, DLL disguised as an EXE, incorrect launcher target and header-only checkpoint. No synthetic file belongs in a release.

Record results for the actual candidate separately. Include the commit, tag, digest, build log outcome, tested PCs, runtime installation, input devices, fresh start, upgrade, recovery, LAN outcomes and any crashes. Omit player IDs, addresses and personal paths. A missing runtime dependency, damaged save, broken rollback or an untested clean PC keeps the stable release blocked.
