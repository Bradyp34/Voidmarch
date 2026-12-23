# VOID-58 · Play together on a local network

[Implementation](https://bradypprivate.atlassian.net/browse/VOID-58) · [Separate-PC testing](https://bradypprivate.atlassian.net/browse/VOID-17)

## Pick a setup

**One Windows PC.** Launch **Two-player test.cmd** once in the extracted folder. It starts two windowed copies with independent practice profiles. Use either window as the host and switch with Alt+Tab. Both games use the loopback adapter for multiplayer. Close both before starting a regular session. If performance is limited, test on separate computers.

**Two Windows PCs.** Extract the same ZIP on each computer. Both players open **Voidmarch.exe** on the same trusted local network. Leave the host in the orbital base until the squad has joined. Each lobby has four seats including the host. The host controls deployment and saves. The one-PC shortcut and Planet tour are separate from regular LAN play.

## Test public discovery

1. Host opens **Host game → Public**. Note the generated name, then choose **Enter orbital base**. To change visibility from the base, use **P** or the controller Menu button, then **Lobby settings**.
2. Guest opens **Join game**. Look for the matching name and **1 / 4 players** on the left. The list updates every second. Use **R** to scan again.
3. Click the row or select it with the D-pad and press **A**. Expect to arrive in the same orbital base. Both players can check **P → Squad**.
4. Guest chooses **P → Leave lobby** to return to the title. The host stays at base.

![The Join game screen shows one actual public room, its occupancy and the private invite panel.](VOID-58-Browser.png)

## Test a private invitation

1. Host opens **Lobby settings → Private**. Note the eight digits. Guests who are already connected keep their seats.
2. Guest opens **Join game**. The old public entry should disappear within about four seconds. The private lobby stays off the list.
3. Host selects **New code**. Try the previous code on the guest. After roughly four seconds the guest should see an error and remain on the join screen.
4. Host shares the current code. On one PC, use **Copy code**, switch windows, and press **Ctrl+V**. On separate PCs, type all eight digits including leading zeros. The on-screen keypad works with the mouse and controller. Choose **Join with code**. The two players should see each other at base.

![The private host can copy a code or generate a replacement. This test code has expired.](VOID-58-Host.png)

[Example with a partially typed invite](VOID-58-Keypad.png). The lobby code only lasts for that hosting session. Returning to Public, going Offline, replacing the code or closing the host invalidates it.

## Test Offline

Host opens **P → Lobby settings → Offline**. With guests connected, select **Offline** again within six seconds to confirm. The host remains in the base. Guests return to the title. Verify the lobby no longer appears or accepts the previous code. Choose **Public** again to reopen.

## If no lobby appears

- Make sure both PCs are using matching builds, the host is in the orbital base and a seat is available. Full squads and deployed expeditions stop accepting guests.
- Use the same local subnet. Guest Wi-Fi and client isolation can prevent computers from seeing each other. Both public discovery and private code lookup require LAN broadcast.
- Check whether Windows allows the game to communicate on the trusted private network. Discovery uses UDP 47837. Gameplay normally uses UDP 7777. Internet matchmaking, relay, host migration and cross-network invites are outside this build.
- On one PC, keep one host open. Close other test sessions before relaunching. The two-player shortcut uses loopback UDP 47838 for discovery and 17996 for gameplay.

## Implementation and verification

The host responds to public queries with a generated name, game port and occupancy. The browser derives the address from the sender and expires stale entries after 3.5 seconds. Private discovery uses a random eight-digit code, Windows CNG challenge responses and a temporary one-use ticket bound to the requesting address. The raw code stays out of travel URLs and discovery broadcasts. Admission is checked before travel and again when the remote player spawns. Use a trusted LAN. The game transport is unencrypted.

Run `Tools/TestLobbies.ps1 -Capture` against the packaged Windows Development build to reproduce the two-process replay and review captures. Profiles are isolated. The host screenshot uses an invite that expires during the test.

### Playtest results

| Check | Result |
| --- | --- |
| Visibility | Started offline, opened a public lobby, closed its listener, reopened it, discovered the matching name and occupancy, and joined. The guest left through the field menu and returned to the title. |
| Private admission | The lobby stayed off the public list. The server denied a direct connection without a ticket. The guest saw an error for a retired code, joined with the new code and appeared in the host's squad. The host confirmed Offline and the guest returned to the title. |
| Controls | The browser accepted keypad input with a leading zero, deletion and clearing. A separate input replay opened the real browser and joined a discovered lobby with controller A. The general controller suite passed 60 checks at 1440 × 810. |
| Multiplayer regressions | Two-process squad identification and restore, three-process gate disconnect and host quit, plus separate expedition push, wipe and extract sessions passed. |
| Distribution | Checked 43 packaged files, extracted the ZIP and verified the launcher. Two copies of the extracted executable connected using the shortcut settings, automated key input and isolated profiles. |

All network tests ran locally on one Windows machine. Broadcast traffic between separate computers, Wi-Fi behavior, firewall configuration, four-player latency and packet loss still need physical testing under [VOID-17](https://bradypprivate.atlassian.net/browse/VOID-17).
