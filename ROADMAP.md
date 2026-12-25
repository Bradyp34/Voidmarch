# Voidmarch roadmap

## Goal · VOID-6

Take a returning four-player squad from Earth or Luna through the Outer Ruins. Aim through the physical sight, survive a different layout each run, build distinct kits and resume together after quitting. The campaign test requires four separate PCs, no wave skips, a restart at a checkpoint and a record of the route, gear, revives and final extraction.

[Playable prototype](README.md) · [Release history](CHANGELOG.md) · [How changes land](CONTRIBUTING.md)

## Expedition pacing and future destinations

- [VOID-77](Verification/VOID-77.md) tests six rooms per planet across six stops. Compare the danger, time to clear and value of the reward on each route with the same squad.
- [VOID-78](Verification/VOID-78.md) rolls six stops from ten destinations. Test whether the new encounters change your tactics, whether first clears are clear in the atlas, and whether each squad member resumes on the same route. Compare repeat visits on different difficulties.
- [VOID-79](Verification/VOID-79.md) introduces class evolutions. Compare how often people take the second move upgrade over an elite item and whether it changes how they fight.
- [VOID-80](Verification/VOID-80.md) gives each boss two attack patterns. Check eye visibility, timing and escape routes at each difficulty, especially in a squad with different weapons and network delays.
- [VOID-81](Verification/VOID-81.md) lets each player awaken one relic at a gate. Track which relics players switch before the final boss, whether they recognize their own effect in co-op and whether the extra power leaves Hard challenging.
- [VOID-82](Verification/VOID-82.md) adds mastery choices after all three columns of a tree are complete. Compare the speed, survivability and unused insight of different builds at each ship.
- [VOID-83](Verification/VOID-83.md) adds a counter for each operator. Compare cue visibility at the hip and through sights, the guest's ability to time a dodge, and how often squad support changes a Hard fight.
- [VOID-84](Verification/VOID-84.md) adds a shared objective timer and three extra personal choices. Track which operators beat the clock, which rewards they take and how much time a missed bonus costs.
- [VOID-85](Verification/VOID-85.md) lets players specialize in one element. Compare keeping a mixed loadout for reactions with swapping for a matching link, especially when an operator can charge it with their active ability.

## Delivery plan

The issue keys match the project’s Jira board. The dates below are proposed planning windows. They can move as testing reveals the amount of work. The first row records the review of an existing prototype. The rest describe future outcomes.

| Epic | Window | Completion evidence |
| --- | --- | --- |
| VOID-1 · Windows prototype | 21 Dec 2026 | Tagged source, original content, reproducible tools and [test evidence](Verification/) |
| VOID-2 · Co-op and saves | 22 Dec 2026 – 31 Jan 2027 | A returning squad can resume on separate PCs without losing kits or blocking progress |
| VOID-3 · FPS feel and performance | 21 Dec 2026 – 28 Feb 2027 | Frame captures and player feedback on handling, visibility and hits under load |
| VOID-4 · Campaign variety | 1 Mar – 31 May 2027 | Six distinct destinations, reachable generated terrain and complete unaccelerated runs |
| VOID-5 · Distribution and extensibility | 1 Jun – 31 Jul 2027 | Clean Windows install, save upgrade, accessibility review and decisions on online play and mod support |

**Current focus · VOID-87 · Redline modules**

[VOID-87](Verification/VOID-87.md) adds a personal tradeoff at each depot. Compare taking a module with buying health or an upgrade. Track whether a module changes your weapon choices and when you decide to switch it off.

VOID-88 tracks an idle player blocking the exit ballot before the squad finishes collecting rewards. Preserve each player's choices and pay experience once when the squad moves on.

**VOID-86 · Squad gates, shields and operator silhouettes**

[VOID-86](Verification/VOID-86.md) combines route voting, optional personal trials and readiness. Test a split vote, an interrupted countdown and an extraction tie. Track whether the depot remains reachable after losing health early. Check if players recognize each other by silhouette while running, jumping and casting.

**VOID-85 · Build choices and combat pacing**

Compare a link build with a mixed-element build. Track when each player finds the first matching item, what they give up for it and whether the special shot changes how they play. Check which route rewards persuade players to switch. Record combat time separately from time spent discussing rewards.

The game starts the squad on Earth or Luna. The first three stops are open from the beginning. A frontier clear opens the next stop. At the ship, the squad votes to extract for points or take the current build deeper. Each squad member keeps their own path and evolution.

| Work | Evidence or next decision |
| --- | --- |
| VOID-48 · Exit chart | [Route previews](Verification/VOID-48.md). Can a player compare a patrol, boss hazard and personal reward without guessing what carries forward? |
| VOID-49 · Surge builds | [Research and playtest questions](Verification/VOID-49.md). Compare the first pick, time to a pair and boss survival across operators. |
| VOID-50 · Character and environment art | [Game captures](Verification/VOID-48.md). Check silhouettes, class-path marks, enemy visibility and landmarks in motion. |
| VOID-51 · Encounter pacing | [Route locks and room progression](Verification/VOID-51.md). Check movement triggers, continuous objective waves and jumps onto cover. |
| VOID-52 · Gun handling | [Input and recoil checks](Verification/VOID-51.md). Compare hip fire, ADS and grounded crouch across weapon families. |
| VOID-53 · Fabricators | [Depot stock and receipts](Verification/VOID-51.md). Check comparisons, swaps and per-player purchases after a reload. |
| VOID-54 · Discovery | [Archive and roster](Verification/VOID-54.md). Keep unrevealed entries anonymous and honor earned challenges on restore. |
| VOID-55 · Build variety | [Branches and exchange](Verification/VOID-54.md). Compare early loot, the cost of changing builds and each fork's effects. |
| VOID-56 · Planetary terrain | [Environment review](Verification/VOID-54.md). Check silhouettes, planted surfaces and structural details against collision. |
| VOID-57 · Enemy variety | [Lineups](Verification/VOID-54.md). Check attack cues, healing and readable silhouettes in mixed groups. |
| VOID-59 · Echo vaults | [Optional trials](Verification/VOID-59.md). Choose personal challenges at each assault exit, retry timed actions and keep the choice on resume. |
| VOID-60 · Echo powers | [Expedition builds](Verification/VOID-59.md). Earn 18 powers, combine three at once and track discoveries across runs. |
| VOID-61 · Earth diversion | [Earth power junction](Verification/VOID-61.md). Choose shelter, take on a lightning storm for higher-level gear or bypass the junction. Check how often each option wins players over before adding diversions to other planets. |
| VOID-62 · Weapon conversions | [Fabricator playtest](Verification/VOID-62.md). Fit a ricochet, a fork or a delayed shock. Check whether players change aim, positioning and weapon choices enough to justify the direct damage cost. |
| VOID-63 · Squad progression and combat | [Playtest route](Verification/VOID-63.md). Compare two personal Archives, split and change a power vote, earn operator abilities and try timed Echo trials. Check recoil comfort, incoming threats and the map key on a second PC. |
| VOID-64 · Expedition music | [Music playtest](Verification/VOID-64.md). Compare the six planets, guardian and finale. Listen for masked attack cues, fatigue after repeated rooms and the change in intensity when reaching a reward. |
| VOID-65 · Surge combos | [Combo playtest](Verification/VOID-65.md). Compare six pairs in practice and in ordinary expeditions. Check whether the follow-up prompts change combat decisions, how often players find a pair, and whether one combination dominates. |
| VOID-66 · Echo trial instructions | [Trial walkthrough](Verification/VOID-66.md). Check that players can tell what starts the timer, which hits count, how to retry and when the reward arrives. |
| VOID-67 · Elemental reactions | [Combat test](Verification/VOID-67.md). Compare build choices, reaction visibility and group damage in solo runs and with a teammate finishing the setup. |
| VOID-68 · Class follow-ups | [Practice guide](Verification/VOID-68.md). Compare the two paths for each operator. Check that the move, timer start and payoff are clear at the boss cache and during the fight. Test Echo trials from the landing pad. |
| VOID-69 · Crown hunts and Echo checklist | [Playtest guide](Verification/VOID-69.md). Compare Medium and Hard offers at depot exits. Check the interrupt cue, squad cooldowns and the full trial checklist in the bag. |
| VOID-70 · Weapon range and hit feedback | [Playtest guide](Verification/VOID-70.md). Compare direct hits, shield breaks and splash damage. Check attack direction by ear and compare what each squad member sees. |
| VOID-71 · Gun traits | [Gun guide and checks](Verification/VOID-71.md). Try a different firing pattern for each weapon family, compare the effects in the range and check private progress in co-op. |
| VOID-72 · Earth relays and run reports | [Playtest and measurements](Verification/VOID-72.md). Interrupt a contested capture with a freeze, compare builds at extraction, then check what each player learns after a wipe. |
| VOID-73 · Grenade and spell cores | [Practice and squad checks](Verification/VOID-73.md). Compare each found item with the starter version. Check whether a teammate can recognize the crystal and time the shot during a fight. |
| VOID-74 · Echo trial cards | [Trial examples and checks](Verification/VOID-74.md). Compare two offers in plain language. The next fight shows only completion status. |
| VOID-75 · Blade parries | [Practice and squad checks](Verification/VOID-75.md). Check whether a player can spot a bolt in a crowd, learn the return timing and choose between healing, control and damage on a blade drop. |
| VOID-76 · Interface overhaul | [Capture gallery and verification](Verification/VOID-76.md). Can players spot a tradeoff before equipping a drop, find their squad and read the HUD during a fight? |
| VOID-40 · Ship decisions and campaign progression | [Route, point values, scaling and save upgrades](Verification/VOID-40.md) |
| VOID-41 · Expedition recovery | [Host decisions, kit identity, full restarts and settled bonuses](Verification/VOID-41.md) |
| VOID-42 · Repeated visits and pacing | [Alternate missions, bosses, patrols and matched seed measurements](Verification/VOID-42.md). Compare human solo and squad times with the 52–65 minute target. |
| VOID-47 · Controller, dash and squad | [Control settings and tests](Verification/VOID-47.md). Try the double tap under pressure, alternate aim modes and inspect another player's gear during a run. |
| VOID-46 · Armory and melee | [Loadout screens and combat tests](Verification/VOID-46.md). Check scrolling, secret previews, Archive purchase decisions and melee against grouped enemies. |
| VOID-45 · Hard routes and progression | [Playtest notes](Verification/VOID-45.md). Check depot raids, item comparisons, fresh-profile unlock pacing and both ability slots through Mars. |
| VOID-44 · Operator identities | [Approved playtest](Verification/VOID-44.md) promoted to main and tagged `playtest/VOID-44`. |
| VOID-43 · Ascension | On hold for the operator playtest. After the first Outer Ruins victory, prototype opt-in modifiers with visible tier rewards. |

**In playtest · [VOID-38 difficulty](Verification/VOID-38.md) and [VOID-20 returning squads](Verification/VOID-20.md)**

Compare time to kill, boss attacks seen, weapon tier and deaths on Earth, Luna and the Outer Ruins. Record the seed, operator and gate choices. After a checkpoint, try returning in a different order and canceling a smaller roster. Use the same build on each PC.

**In playtest · [VOID-28 planetary objectives and boss encounters](Verification/VOID-28.md)**

Check whether players can identify each objective from the HUD and landmarks. Watch for threats hidden by the terrain, especially during ADS. Record the seed, room, health phase and whether the personal warning matched the hit. Try sharing deliveries on Mars and handing off the timed sprint in the Belt.

**In playtest · [VOID-37 Luna playtest fixes](Verification/VOID-37.md)**

Try a weapon in the base, then compare ranged pressure and impact visibility on Earth and Luna. Check a field crate once the inventory reaches twelve relics. Record the seed, gate and operator for any encounter that feels unfair.

**In playtest · [VOID-36 class paths, rewards and difficulty](Verification/VOID-36.md)**

Play Earth twice with the same operator and try a different path each time. Record the first heavy hit, deaths, boss choices, healing and purchases. Compare the new results with the [VOID-26 campaign baseline](Verification/VOID-26.md). VOID-29 still needs player timings and actual spending choices over full campaigns.

**In playtest · [VOID-35 elemental impacts](Verification/VOID-35.md) and [VOID-27 terrain and connected rooms](Verification/VOID-27.md)**

Check how often the squad splits in the Foundry and Divide. Follow a charging enemy over the crest and try a banked throw beside a tunnel entrance.

**In playtest · [VOID-25 co-op abilities](Verification/VOID-25.md)**

Compare a banked Shatter throw with Arc contact, then cast while a squadmate protects the group. Check that the incoming attack stays visible at both motion settings. Follow up on separate PCs with VOID-17.

**Also in playtest · [VOID-23 handling](Verification/VOID-23.md) and [VOID-24 weapon identity](Verification/VOID-24.md)**

Compare the six starter weapons in first person and from a teammate’s position. Review grip placement, sight clarity, sound timing and how quickly the support hand recovers after each reload. Check interruptions before trying the faster reload modifiers.

The Windows Development build now covers frame profiling, terrain uploads, save recovery, departures and full-process restarts. The next network milestone is a separate-PC session with latency and loss (VOID-17), followed by the four-player campaign test. Repeat upgrade, recovery and accessibility checks before release.

## Prototype history

| Work | What changed | Evidence |
| --- | --- | --- |
| VOID-8 | Original Unreal project, map, procedural surfaces and sounds | [Authoring code](Tools/Author.py) |
| VOID-9 | Walkable base, operator choice and equipment stations | [Operators](Verification/01-Operators.png) |
| VOID-10 | Movement, physical sights and reloads | [ADS](Verification/04-ADS.png) · [Reload](Verification/05-Reload.png) |
| VOID-11 | Close-range hits use the camera ray. The local tracer stays clear of the sight. | [Combat](Source/Voidmarch/VMCombat.cpp) |
| VOID-12 | Seeded rooms, connectivity checks, spawn lanes and enemy entry countdown | [Generator checks](Source/Voidmarch/VMMapTest.cpp) |
| VOID-13 | Attack warnings, elemental defenses and mandatory bosses | [Boss encounter](Verification/06-Boss.png) |
| VOID-14 | Run loot, salvage, permanent unlocks and extraction | [Upgrade screen](Verification/09-Upgrades.png) |
| VOID-15 | Host-owned checkpoints and individual squad kits | [Loopback evidence](<Verification/Squad check.txt>) |
| VOID-16 | Editor, packaged route, squad and archive checks | [Verification](Verification/) |
| VOID-7 | Versioned project, portable build tools and working agreement | [Development workflow](CONTRIBUTING.md) |

## Implemented in this build

- **Movement and aim.** Accelerated movement, sprint stamina, air control, buffered jumps, crouch and landing smoothing, configurable motion, recoil and return. The physical rear and front optic points line up with the camera at full aim. Weapon geometry moves with both hand positions. Other players have a separate body and weapon rig.
- **Starting choices.** Fourteen operators, each with a species, stats, passive, tactical and default equipment. Five start unlocked in the campaign. Choose a weapon, melee option, ordnance, augment and finish. A weapon family's handling carries across its variants. Planet tour allows immediate practice with every operator and weapon.
- **Progression.** The game draws a six-stop route from ten destinations. Each stop has six rooms, with bosses in rooms 3 and 6 and a depot in room 4. Easy, Medium and Hard change enemy roles, pressure and rewards. After the second boss, extract or carry your build deeper. The Outer Ruins end with extraction. A new expedition resets gear, upgrades and salvage.
- **Generation.** Eight plan types include two boss configurations, a redoubt, a recovery depot and four general combat layouts. Seeds vary the dimensions, hills, approaches, overhead cover and sightlines. Player movement, enemy navigation and weapons share the generated terrain.
- **Planet objectives.** Room 2 has a shared objective and an optional race for extra reward choices. Each boss adds a regional attack that escalates as it loses health. The crew shares mission progress and each pilot gets a personal danger cue.
- **Encounters.** Three monster body types have regional variants and selected attack sets. Twelve attack patterns include moving projectiles, slams, charges, falling strikes and pulls. Bosses have three health phases. The map distinguishes enemy roles and teammates. Shields, armor and flesh respond differently to damage types.
- **Run economy.** End-of-room rewards are personal. Floor drops are shared. Swapping preserves the old gun's magazine, tier and modifier. Class paths last for one expedition. Mystery relics and increasingly expensive fabricator upgrades compete for salvage. Twelve relics affect survival, attacks, currency and cooldowns.
- **Saving.** The host records crew identities, kits, individual ability timers, floor items and room state. A returning subset commits the smaller roster. The client identity is a locally generated installation ID. Server admission closes once a run starts.
- **Controls and UI.** The title leads to the walkable base. Operators, Armory, Archive, Mission launch, Records and Settings are physical stations. Controls support keyboard and mouse reassignment. The inventory, expanded map and results screens show information during and after a run.

## Verification and limits

The packaged test uses the actual controller for movement, aim and several interactions. It measures sight alignment during motion, fires at a weak spot, checks close-range shield damage, walks the reward flow, restores floor loot, purchases a relic and a permanent unlock, extracts on Earth and verifies a fresh start. The campaign tests carry the build between planets. Later waves are accelerated, the player has temporary protection, and positions are advanced for interaction tests. This exercises state transitions without proving balance or uninterrupted human play.

The [terrain suite](Verification/VOID-27.md) checks 10,080 generated layouts and samples real character movement over four different inclines. Navigation tests exercise actual collision traces and sample attacks across roles and phases. The separate squad script uses one host and one guest on one PC. It reorders saved IDs and simulates a missing third profile and an unfamiliar ID. No four-PC network trial or long-session performance benchmark has been completed.

## Work and verification

### VOID-2 · Co-op and saves

| Key | Outcome | How to check |
| --- | --- | --- |
| VOID-17 | Run a two- and four-PC LAN test with latency and packet loss | Compare two- and four-PC results under delay and loss. |
| VOID-58 | Add public room discovery, private invites and offline hosting controls. | [Local multiplayer walkthrough and test evidence](Verification/VOID-58.md). Repeat on separate PCs during VOID-17. |
| VOID-18 | Keep the run playable after guest departures | [Five departure cases and host quit](Verification/VOID-18.md) |
| VOID-19 | Version checkpoints and preserve the last good save | [Old builds, corruption and interrupted writes](Verification/VOID-19.md) |
| VOID-20 | Restore a returning squad after a full restart | [Seven sessions including cancellation and confirmed removal](Verification/VOID-20.md) |

### VOID-3 · FPS feel and performance

| Key | Outcome | How to check |
| --- | --- | --- |
| VOID-21 | Profile generation, enemy arrivals and sustained fire | [1080p baseline, thread costs, GPU and memory](Verification/VOID-21.md) |
| VOID-22 | Reduce frame spikes and check memory over repeated rooms | [Paired measurements and remaining collection spikes](Verification/VOID-22.md) |
| VOID-23 | Tune sprint, landing, recoil and true ADS across frame rates and FOVs | Check six families at 30, 60 and 120 fps, ultrawide, near walls and at 56 cm. |
| VOID-24 | Differentiate weapon silhouettes, reloads and first-person hand contact | Inspect hand contact, muzzle, canceled swaps and ammo timing from both views. |
| VOID-25 | Make grenades, spells and operator tacticals readable in co-op | Check fuse and impact behavior, cue overlap and reduced motion. |
| VOID-35 | Animate elemental hits on enemies and scenery | Compare six damage types, sky misses, piercing rounds, grenade bursts and sustained fire across motion settings. |
| VOID-37 | Fix wheel selection, field crates and lighting. Enable practice fire and improve ranged pressure and impacts. | [Check the lobby, mixed waves and full inventory on Luna](Verification/VOID-37.md). |

### VOID-4 · Campaign variety

| Key | Outcome | How to check |
| --- | --- | --- |
| VOID-26 | Automate Easy, Hard and mixed gate routes across every planet | [Check the three campaigns and a separate solo combat run](Verification/VOID-26.md). |
| VOID-36 | Offer three mixed rewards, two exclusive paths per operator and more dangerous waves | [Try two builds on the same route and compare pressure and reward choices](Verification/VOID-36.md). |
| VOID-27 | Generate connected multi-height rooms with ramps and safe entrances | Check 10,000 layouts, then test player and enemy traversal in game. |
| VOID-28 | Give each planet a distinct objective and boss arena mechanic | [Verify objectives, warnings, restore and extraction solo and in a squad](Verification/VOID-28.md). |
| VOID-29 | Balance salvage, relic combinations and unlock pacing over full runs | [Compare six matched pairs and per-world ledgers](Verification/VOID-29.md). |
| VOID-30 | Show earned finishes and richer expedition history in the base | [Check preview, guest rejoin and migrated records](Verification/VOID-30.md). |
| VOID-38 | Escalate enemies and bosses as the expedition advances and slow gun upgrades | [Compare combat rooms, boss health, rewards and arrival timing](Verification/VOID-38.md). |

### VOID-5 · Distribution and extensibility

| Key | Outcome | How to check |
| --- | --- | --- |
| VOID-31 | Review accessibility, remapping and controller navigation end to end | [Check five display sizes, saved controls and device loss](Verification/VOID-31.md). |
| VOID-32 | Qualify a Shipping build on a clean Windows installation | [Install, host, join and migrate a save on a PC without Unreal](Verification/VOID-32.md). |
| VOID-33 | Evaluate trusted online identity and session discovery before matchmaking | [Compare providers and replay the offline invitation and ownership checks](Verification/VOID-33.md). Live account tests remain open. |
| VOID-34 | Prototype a versioned content format and decide mod support scope | Exercise invalid data, legacy saves and mismatched client catalogs. |

Online play and public mod distribution each require a separate decision after the prototype evaluation. The current build supports trusted LAN sessions.
