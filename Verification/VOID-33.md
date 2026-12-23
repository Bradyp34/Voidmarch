# VOID-33 · Private session evaluation

**No-go for online release or public matchmaking.** Keep the current build on solo and trusted LAN. Proceed only to an invite-only Epic Online Services (EOS) sandbox test once a project and approved test accounts are available. EOS fits the existing Windows ZIP distribution without choosing a storefront. If the team moves to Steam-only distribution, revisit Steamworks to use the player's existing Steam identity.

## What ran

Run from the repository root in PowerShell 7. The [test](../Tools/Online/TestInvites.ps1) loads the [offline model](../Tools/Online/InviteLab.ps1) in memory. It makes no network calls and reads no player profile.

~~~powershell
pwsh -NoProfile -File .\Tools\Online\TestInvites.ps1
~~~

On 22 December 2026, one Windows PC running PowerShell 7.7 returned `VOID-33 PASS | 37 offline checks | synthetic accounts only`. The caller plays all seven test accounts. `Grant` supplies a simulated access decision. Invite numbers identify events, and the 60-second expiry uses a virtual clock. These are test choices. No platform sign-in, overlay, relay, game connection or disk save was exercised.

| Scenario | Observed in the model |
| --- | --- |
| Host invites a guest at base | Only the intended account can reply. Decline, replacement, expiry, replay, wrong build and revoked access block entry. |
| Two guests compete for the final seat | At most four members join, including the host. Deployment cancels outstanding offers. |
| Guest disconnects during play | The last snapshot survives. The guest needs a fresh invite after the host returns to base. |
| The same local name arrives from another provider | Continue rejects the substitute before applying any kits. The original crew can still restore in a different join order. |
| The host drops or loses access | The lobby closes. Another host gets a separate save. Reopening with the original host restores the original kits. |
| A smaller squad continues | The next snapshot excludes absent accounts. A later invite can admit a former member to base, but that member blocks Continue. |

To try an individual path, run this in a fresh PowerShell 7 session.

~~~powershell
. .\Tools\Online\InviteLab.ps1
$Lobby = [VMInviteLab]::new()
$Lobby.Grant('lab/A')
$Lobby.Grant('lab/B')
$Lobby.Open('lab/A')
$Offer = $Lobby.Invite('lab/A', 'lab/B')
$Lobby.Reply('lab/B', $Offer, $true, $Lobby.Build)
$Lobby.Launch('lab/A', $false)
$Lobby.Disconnect('lab/B')
$Lobby.ReturnToBase('lab/A')
$Offer = $Lobby.Invite('lab/A', 'lab/B')
$Lobby.Reply('lab/B', $Offer, $true, $Lobby.Build)
$Lobby.Launch('lab/A', $true)
$Lobby.Kits  # lab/A keeps Kit-1 and lab/B keeps Kit-2
~~~

## Provider comparison for Unreal Engine 5.7

Both candidates have Unreal Online Subsystem plugins. Neither is configured for Voidmarch. For the proposed EOS trial, use existing authorized members of the product's organization. Epic restricts Epic Account Services login to that group until [brand verification](https://dev.epicgames.com/docs/epic-online-services/accounts-and-social/eos-epic-account-services/brand-review/brand-review-intro).

| Requirement | Epic Online Services | Steamworks |
| --- | --- | --- |
| Setup and identity | Register the product and configure a sandbox, deployment, client policy and [OSS EOS](https://dev.epicgames.com/documentation/en-us/unreal-engine/online-subsystem-eos-plugin-in-unreal-engine?application_version=5.7). For this trial, use Epic Account Services for login and [Connect](https://dev.epicgames.com/docs/epic-online-services/eos-fundamentals/connect-interface/connect-guide/log-in-with-an-epic-games-account) for the per-product Product User ID. | Configure [OSS Steam](https://dev.epicgames.com/documentation/en-us/unreal-engine/online-subsystem-steam-interface-in-unreal-engine?application_version=5.7) with a project App ID and licensed test accounts. Bind the SteamID after a successful [session ticket validation callback](https://partner.steamgames.com/doc/features/auth). End the session and cancel its ticket on departure. |
| Consent and privacy | Request Basic Profile. Add Friends List only if the picker needs it. Epic limits that list to consenting friends and supports [revocation](https://dev.epicgames.com/docs/epic-online-services/accounts-and-social/eos-epic-account-services/eos-data-privacy-visibility?lang=en-US). Leave presence off for this trial. | Ask players to opt in before connecting. Explain that [lobby members can access profile details](https://partner.steamgames.com/doc/api/ISteamMatchmaking) such as names and avatars. Use Steam's picker and avoid storing the social graph. |
| Discovery and invitations | [`EOS_LPL_INVITEONLY`](https://dev.epicgames.com/docs/epic-online-services/multiplayer/lobbies-and-sessions/lobby-interface/lobby-interface-reference?lang=en-US) hides the lobby from searches. Members may invite, so enforce the captain's approved roster separately. | Use [`k_ELobbyTypePrivate`](https://partner.steamgames.com/doc/api/ISteamMatchmaking). Friends-only also permits uninvited friends. Check the same admission rules on an in-game callback and on cold launch via `+connect_lobby`. |
| Hosting and peer privacy | Test a four-seat listen server with [forced relays](https://dev.epicgames.com/docs/api-ref/enums/eos-e-relay-control?lang=en-US) to hide peer IPs at the cost of latency. [Disable lobby migration](https://dev.epicgames.com/docs/api-ref/structs/eos-lobby-create-lobby-options?lang=en-US) and leave voice off. | Test a listen server over [Steam Datagram Relay](https://partner.steamgames.com/doc/features/multiplayer/steamdatagramrelay). [Steam can reassign lobby ownership](https://partner.steamgames.com/doc/api/ISteamMatchmaking) on exit. End the game session if the original host leaves. |

A relay carries traffic. The host still runs the simulation and controls the local save. A compromised host can change its own files. Restrict the trial to trusted invitees and keep rewards local.

For both providers, keep invitation state in memory until reply, expiry, deployment or lobby closure. Limit lobby metadata to build compatibility, capacity and joinability. Never publish run data, network addresses or account mappings in those fields. Keep the minimum durable participant keys with the host's checkpoint, remove absent keys on subset resume and clear them on deletion. Confirm any [provider restrictions on sending and accepting invites](https://dev.epicgames.com/docs/epic-online-services/accounts-and-social/social-overlay/social-overlay-tabs/social) in the sandbox.

## Boundary with the current game

The Windows Development regression used a listen host and a guest on the same machine. Both pilots saw the same layout and distinct reward choices. The host rejected a replacement participant, restored the original two kits by identity and removed an absent seat after a smaller squad continued. A separate guest process rejoined wearing its prior finish. These are local game results. The 37 model checks above run independently and cannot establish provider identity or transport behavior.

For the game checks, run [TestSquad](../Tools/TestSquad.ps1), [TestFinishes](../Tools/TestFinishes.ps1) with `-Packaged` and [TestLanJoin](../Tools/TestLanJoin.ps1) on a trusted test machine. The Development game can open separate Unreal diagnostic TCP listeners even when gameplay uses loopback.

The [LAN pilot](../Source/Voidmarch/VMPilot.cpp) supplies a local GUID. [VMGame](../Source/Voidmarch/VMGame.cpp) assigns `Captain` to the local host and checks capacity and deployment. [VMProgress](../Source/Voidmarch/VMProgress.cpp) parses the guest GUID, matches the crew to saved kits and commits a successful subset resume. A syntactically valid guest GUID cannot prove online account ownership. The [existing squad run](<Squad check.txt>) covers the LAN restore path separately.

For a provider trial, isolate the online net driver and save slots from LAN. Use the verified provider, product, environment and account to key each host slot and each participant. Derive identity from the validated connection on the host. Ignore client-supplied GUIDs, display names, join order and lobby ownership changes. Reject duplicate or unverified identities before spawning. Never import a LAN checkpoint automatically. Preserve the last good snapshot on any failed restore. Warn the host before committing a smaller roster.

## Remaining work before a decision to ship

1. **Owner and privacy review.** Approve a test deployment and restricted accounts. Keep privileged credentials out of clients, logs and Git. Document the data sent to the provider and visible to peers, retention and deletion of local account mappings, age and parental restrictions, blocking, reporting and revocation. Offer explicit online opt-in, sign-out and a clear path back to solo or LAN.
2. **Private integration.** In an isolated build, bind provider verification to the connection and the captain's current invite list. Recheck the build, lobby, identity, capacity and deployment after asynchronous callbacks. Close stale connections on timeout, logout or host loss. Require relay use and fail closed if unavailable. Keep public search, open joins, chat, migration and public matchmaking disabled.
3. **Provider test accounts.** Use two PCs on separate networks, then four. Exercise acceptance from a running and closed game, decline, blocked users, consent denial and revocation, replay, timeout, build mismatch, a full lobby and a late invite. Confirm an uninvited account cannot discover or enter. Check relay routing and measure join time, latency and packet loss. Record only redacted outcomes.
4. **Checkpoint and LAN regression.** Restart both game processes, reconnect in reverse order and verify exact kits, timers and room. Test a different host on the same machine, a substituted guest, a reduced crew and host or guest loss during a save. Re-run [TestSquad](../Tools/TestSquad.ps1) and separate-PC LAN with the provider unavailable. Confirm existing LAN saves remain usable. Review those results before enabling any online build. Public matchmaking requires a separate review.
