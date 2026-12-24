# VOID-64 · Expedition music

Windows Development · Unreal Engine 5.7.4 · 23 December 2026

## Three things to listen for

1. Wait in the orbital base, then deploy to Earth. Stand still at the landing site and listen again as the squad moves out. The same theme grows brighter and louder when the first group engages. It softens at the cache. Open the bag and close it. You should hear the music continue from the same point.
2. Play to the first guardian. Listen for the change to heavy guitar and drums once the fight starts. Fire a burst, reload and use your tactical. Can you still pick out the last reload click and the ability-ready cue? On the final boss of each planet, listen for the brass theme instead.
3. Open **Settings → Display & sound**. Click either volume bar, or hold left or right on the keyboard or D-pad. Set music to zero and fire in the base. The shots should still sound. Set the master to zero and both should be silent. Restore both levels and re-open the game to confirm they stick.

![Separate master and music controls](VOID-64-Music.png)

Music starts at 55%. Master keeps your previous sound level and defaults to 72% on a new profile. Left and right move in five-point steps, stopping at mute or maximum. A click on a bar sets its value directly. Select cycles through the levels. Each listener's volume and menu changes apply on their own PC.

## Original soundtrack

| Location | Sound | Loop length |
| --- | --- | ---: |
| Orbital base | Slow, spacious electric guitar and a clicking backbeat | 53.33 s |
| Earth | Syncopated bass, wooden percussion and a playful guitar hook | 60.01 s |
| Luna | Metallic mallets over a rolling breakbeat | 56.25 s |
| Mars | Twanging strings and a distorted desert guitar lead | 56.25 s |
| Europa | A glassy high register, bowed melody and a quieter middle passage | 56.00 s |
| Asteroid Belt | Industrial percussion and a clipped bass riff | 56.25 s |
| Outer Ruins | A soaring, sustained electric lead over rapid drums | 60.00 s |
| Guardians | Heavy palm-muted guitars and an agile lead line | 57.60 s |
| Planet finales | Orchestral brass and strings over fast electronic drums | 57.62 s |

The nine instrumental sources were generated for Voidmarch with OpenAI Sound. Stereo edits aligned overlapping passages, trimmed silence and matched the loop levels at −18 LUFS before game gain. Level edits preserve the distinction between loud and quiet passages within a track. The project includes the resulting SoundWave assets in `Content/Audio/Score`. No network connection or external music player is required. The optional editor import script expects the prepared stereo loops in `Saved/Music`. Building the project uses the checked-in assets directly.

## Runtime behavior

The local player reads the replicated encounter state. Music adds no replicated timers, ballot state, equipment modifiers or save migration. The first movement that activates a fight also opens the music filter. Downed players hear a muffled mix. Recovery, gear screens and defeat pull back the volume. The base theme returns on extraction.

Two audio components can overlap during transitions. The player retains playback positions when switching to a boss and back. The streaming handle is scoped to one world. A level unload stops both components and releases the handle.

## Verification

Both the Editor and Windows Development verifiers loaded nine looping stereo assets, checked the music selection across 72 combinations of planet and stop, and passed the standard suite on seed 481537. The extracted distribution passed the verifier on seed 483404.

**Mixer capture.** The packaged executable recorded its own output for 48.939 seconds in stereo at 48 kHz. It ran a sequence of 15 controlled scenes in the base using a copy of the encounter state. The test sends these inputs to the same score player used during live gameplay. The capture includes live game sounds for six shots, hit feedback and four reload contacts over the guardian track. No microphone, OS volume adjustment or other applications' sound is involved.

- The music and master mute windows both measured zero. A confirmation cue with only music muted reached 0.145 full scale. The complete recording peaked at 0.219, below clipping.
- In the Earth passage, measured RMS went from 0.0156 during combat to 0.0095 in Settings. The score returned at 0.0153 after unmuting. Both music voices overlapped on transitions and settled to one.
- [Measured values for all 15 scenes](VOID-64-Mix.csv). Recording windows skip the leading transition and leave a margin before each scene changes.
- The first test recording lost silent intervals when Unreal put the idle submix to sleep. A test-only listener keeps that submix rendering until capture ends. The resulting file and mixer clock differ by one 1,024-frame audio buffer.
- Reviewed the recording, the edited loop boundaries and the original tracks. The short capture exercises transitions and controls. It does not cover an hour of repeated listening, the full range of weapons or the mix in a live four-player firefight.

**Controls.** The packaged controller route passed 66 checks and captured nine screens at each of 1280 × 720, 1440 × 810 and 3440 × 1440. A held D-pad changed music from 55% to 40% while master stayed at 72%. Keyboard right raised music to 45% and both levels survived a settings reload. The initial numeric test was too strict about floating-point rounding. The revised test separates the selected row from level checks and tolerates 0.001 percentage point.

**Gameplay.** The Windows two-process squad regression and a 12-stop Earth combat run with Echoes, Overload and Aftershock passed. Network checks used loopback on one PC. Human reaction to the mix at normal play volume, Bluetooth playback and separate physical PCs remain open playtest questions.

### Repeat the checks

Use the project build and packaging steps in the [README](../README.md) first. Run these from PowerShell 7 in the project root.

~~~powershell
.\Tools\Verify.ps1
.\Tools\Verify.ps1 -Packaged
.\Tools\TestScore.ps1
.\Tools\TestControllerDisplays.ps1 -Sizes 1440x810,1280x720,3440x1440
.\Tools\TestSquad.ps1
.\Tools\TestCampaign.ps1 -Packaged -Echoes -Junction Overload -Conversion Delay
~~~

The score test requires an active Unreal audio device. It mutes hardware output in its own process after recording the master bus. Find the local mix under `Saved/Score/<run>/Saved/ScoreMix.wav`. The test uses a separate profile and has no effect on expedition progress.

Windows development archive · 343,646,049 bytes · SHA-256 `7e25b627aacc6f28fe5ff242ff128fe1a68dc142ffc76aea56545c00ddcd64d0`
