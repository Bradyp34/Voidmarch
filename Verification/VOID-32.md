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

The script reads `SaveGames\Voidmarch_1.sav`, its `.bak` if present and `Config\Windows\GameUserSettings.ini`. It accepts legacy GVAS and version 1 VMCP headers, including an upgraded primary with a legacy backup. It copies the files to unique test folders under `Saved/ShippingChecks` and verifies their hashes. It truncates only the **Failed** primary, detects the difference, restores **Recovery** from **Backup** and checks that the source files stayed unchanged. It prints the private run directory. Never distribute it. The [checkpoint verifier](VOID-19.md) separately checks payload CRC and loading in the game.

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

**Hold stable release.** One Windows development PC passed the checks below. A separate Windows PC without Unreal, a fresh runtime install, physical input and a real two-PC network are still required. No public release was published.

| Candidate | Verified value |
| --- | --- |
| Source | [c358c66](https://github.com/Bradyp34/Voidmarch/commit/c358c660b15566a8ec1f2c5f5326980746403926a1bd28841abb4250bd68a874) · `candidate/VOID-32-0.2.0-rc.1` |
| Toolchain | Unreal Engine 5.7.4, Win64 Shipping, full cook, 22 December 2026 |
| Archive | `Voidmarch-0.2.0-rc.1-Windows.zip` · 268,304,540 bytes · 24 entries |
| SHA-256 | `dc888fe2ef3b583078cf988c057791e5d4dbae54ea6108ead7ea2c8d7ffd72d7` |

The host now starts the listener after loading the base. The initial archive attempt was discarded when verification detected that the launcher changed during packaging. A fresh compile and full cook passed. All 115 tracked source, content, configuration and build inputs compared with the build copy matched. The final archive passed the allowlist, runtime installer, bootstrap target, decompression, content and sidecar checks.

On the extracted archive, the Shipping host bound the loopback gameplay port. A second Shipping process joined through the direct guest option and wrote a new identity from its client pawn into its own temporary settings. Neither process exited before the test stopped them. The title menu was tested separately in Development.

The offline recovery rehearsal used a real disposable VOID-28 save and settings. It detected a truncated copy and restored both original hashes. The migration through a gameplay restart below ran in Development. A Shipping checkpoint resume, playthrough and rollback on the clean PC remain unverified.

An isolated packaging rehearsal on 22 December 2026 used synthetic Windows headers and placeholder profile bytes. The round trip and recovery checks passed. The verifier rejected a wrong checksum, embedded save, duplicate file, path traversal, DLL disguised as an EXE, incorrect launcher target and header-only checkpoint. No synthetic file belongs in a release.

An untested clean PC, a missing runtime dependency, a damaged save or a broken rollback keeps the stable release blocked.

## Integrated Windows playtest

The packaged Development build passed 179 checks on a separate extracted copy with seed 483404, plus the scripted screenshot route. The final campaign rerun covered 216 accelerated rooms and 12 live Earth rooms. A five-resolution controller pass checked 36 conditions and four image dimensions at each size. The 720p confirmation prompt now names the pending swap. A second process reused the remapped settings and verified that the new triggers fired, then restored the defaults. Controller input and device loss were simulated.

| Test | Result |
| --- | --- |
| [LAN menu](../Tools/TestLanJoin.ps1) | Guest typed the loopback address, pressed controller A and reached the server. The host started with the same `-VMHostLAN` option as the packaged launcher. |
| [Guest finishes](../Tools/TestFinishes.ps1) | Separate host and guest processes confirmed two equipped finishes before and after the guest restarted. Both received the two final outfits on a wipe. |
| [Archive migration](../Tools/TestProfileUpgrade.ps1) | An actual VOID-28 executable created a disposable Earth loss. An upgrade and restart kept the original summary, the new Mender debrief, equipped Ice glass and locked Orchid. |
| [Controller persistence](../Tools/TestControlsPersistence.ps1) | Settings and two unbound actions survived relaunch. The original mouse button initially did nothing. Remapped and restored triggers each spent ammo. |
| [Display verification](../Tools/TestControllerDisplays.ps1) | Passed at 1280×720, 1280×960, 1920×1080, 3440×1440 and 3840×2160. |

**Development test environment.** The host and guest gameplay sockets used loopback. Unreal also opened independent diagnostic TCP listeners on all interfaces during Development tests. Those test processes exited. No firewall changes were made. Run Development network tests on a trusted, isolated machine.

[Finish preview](VOID-32-Finish.png) · [Records](VOID-32-Records.png) · [Controller swap](VOID-32-Controls.png) · [LAN entry](VOID-32-LAN.png)

### How the release build starts a session

Unreal ignores the initial map override in this Shipping configuration. The host script starts the listener through the game instance on reaching the base. The Join LAN screen builds an IPv4 address from four bounded numbers. The optional direct launch switch uses the same private address check and travel path. Public addresses, suffixes, ports and map options are rejected by the game selector.

Use [TestShippingLan](../Tools/TestShippingLan.ps1) on a trusted Windows test PC to check the ZIP, extract another copy and run the two inner Shipping executables with disposable user directories. It checks the specific listening process and the address of its gameplay socket. It then looks for a new guest identity after client travel. The test stops its own processes after observation. Clean shutdown, real input, the prerequisite installer, separate-PC routing and checkpoint gameplay still require the manual sequence above.
