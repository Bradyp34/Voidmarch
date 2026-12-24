# VOID-67 · Elemental reactions and Echo trials

## Try the two Echo trials

Open **Echo trials.cmd**. Choose Vanguard and start a fresh run on Earth. After room 1, claim your reward and press **E** at the floating crystal near the exit. Choose one card. Start your first step when combat begins in room 2.

- **Backblast** — Throw your grenade with **Q**. Land three separate melee hits with **F** within eight seconds of the throw. The grenade can miss.
- **Clock Thief** — Shoot an enemy in the eye with **left click**. Land two separate melee hits with **F**, then dash with **Left Alt**. You have seven seconds from the eye shot.

The same enemy can count more than once. Follow the next move on the left. If the timer expires, try again from step one in the same fight. Finish the sequence and clear the room to earn the power. No kills are required for the steps. The reward section tells you how the power works later.

[Trial cards](VOID-67-Trials.png) · [One swing remaining](VOID-67-TrialProgress.png) · [Controller prompts](VOID-67-Controller.png)

## Try the six reactions

Open **Reaction practice.cmd**. Choose **Play**, approach the gold globe and open **Mission launch**. Select a planet. You start in room 2 with a matching spell and gun. Leave the landing pad. Aim at a sturdy enemy, cast with **Q**, then **left click** to shoot the same enemy as soon as the spell lands.

| Destination | Spell | Gun | What to look for |
| --- | --- | --- | --- |
| Earth | Cryo prism | Pulse rifle | **Shatter** deals 125 damage and sends shards at up to two nearby enemies. |
| Luna | Venom bloom | Slagburst | **Wildfire** burns up to five enemies within four metres. |
| Mars | Ember sigil | Cobalt Arc | **Conduction** jumps between up to four enemies, up to six metres per jump. |
| Europa | Ember sigil | Parallax | **Collapse** pulls up to five enemies together. |
| Asteroid Belt | Ember sigil | Aurora | **Steam** pushes up to four enemies back and stuns them for 0.8 seconds. |
| Outer Ruins | Cryo prism | Venom SMG | **Stasis** freezes up to four enemies for 1.6 seconds and poisons them. |

Only Shatter needs a specific order. Start with Cryo, then hit with Kinetic. For any reaction, the second hit needs to land within three seconds of the first. A teammate can land either hit. The bar above the target shows how much time you have left. Each enemy needs 2.5 seconds to recover after a reaction. You can switch targets while you wait. Bosses resist stuns and freezes and stay in place. Damage values are before armor, shields and bonuses.

![Inventory showing two moves using your current gear](VOID-67-Recipes.png)

[Follow-up prompt](VOID-67-Primed.png) · [Shatter](VOID-67-Shatter.png) · [Stasis](VOID-67-Stasis.png) · [Reward preview](VOID-67-Cache.png)

## Normal expeditions

Open **Voidmarch.exe** for random runs with your regular profile. Each practice launcher uses a separate profile. All reactions work in normal combat and require no unlocks. Use the same build on every squad PC. Older versions use an incompatible lobby format.

- Open **Bag → Reactions**. Green dots mark reactions you can already perform on your own. Check the buttons for your gun, spell or grenade, blade and active ability. A support move cannot supply an elemental hit.
- Compare the gains and losses at the reward cache before swapping gear. A second source of the same element can keep a reaction available.
- In a squad, try a fire hit from the host and a corrosive hit from the guest. Both should see **Squad reaction**. The player who finishes the reaction earns the damage.
- Check whether you can recognize the impact sounds over gunfire, read the prompts in a crowded room and see incoming attacks through the effects. Compare boss pacing with and without frequent reactions.

## Windows Development checks

| Check | Result |
| --- | --- |
| Editor and packaged verification | Passed. The Echo checks compare the card and combat sequence for 1,000 seeds across six planets, including expiry and retry. All 18 Echo powers passed. |
| Rendered review | 72 captures at 1440 × 810. The Vanguard replay uses seed 100746 and scripted trial events. It checks both cards, controller mode, an early swing, one remaining hit, the dash and the room-clear reminder. The reaction replay casts a spell and fires a gun against arranged enemies for all six effects. The cache shows a real swap from Stasis to Collapse. |
| Reactions and impacts | 50 effect checks, 187 timing and loadout checks, all six sound assets loaded, six visual effects with a peak of 96 quads per effect. All 198 impact checks passed. The handling suite hit 72 visible weak points and blocked 72 shots behind cover. |
| Squad and lobbies | Two Windows processes on one PC. The players kept separate trials. The host applied fire and the guest finished Wildfire. Both recorded one reaction and the same 148 total damage in the scripted encounter. Public discovery, private invite admission, rejection of an old invite and closing the offline listener passed. |
| Practice | Planet, Surge and reaction practice covered all six worlds. No campaign saves were written. |
| Expedition | Three routes, 216 stops and 159 checkpoint reloads passed. The campaign bot plays Mender, whose trial offers differ from Vanguard's. It completed 12 Earth rooms each on seeds 100746 and 483404. On 483404 it earned Pinpoint, missed two trials and extracted after 145 kills. |
| Distribution | Checked 46 ZIP entries. The extracted game passed verification on seed 483404 and the rendered trial replay using the launcher seed 100746. |

Reproduce with the PowerShell scripts in **Tools**. Run **Verify** in the editor and with `-Packaged`, **TestRouteChart** with `-Capture`, **TestSquad**, **TestLobbies**, **TestSurgePractice**, **TestImpacts** and **TestHandling** (both with `-Packaged`). Run **TestCampaign** with `-Packaged`, then add `-Echoes -Seed 100746` or `-Echoes -Junction Overload -Conversion Delay`.

The automated replays use muted audio. Physical controllers, real network conditions, the in-game mix and human difficulty still need playtesting.

Windows ZIP SHA-256 `9B8D9492E6EAC8D82F65F9572B1D5F702CBA0EA37FAFEB25651672E5D9E12E5C`
