# VOID-23 · Movement, weapon handling and aim

[Watch the five-second comparison](VOID-23.mp4) · [Input replay](../Source/Voidmarch/VMVerify.cpp) · [Handling checks](../Source/Voidmarch/VMHandlingTest.cpp)

## What changed in play

Push forward and sprint to reach the same top speed sooner. Ground braking now uses the ground surface's friction. Letting go of forward in a jump preserves horizontal momentum. Sprint stays suppressed for 140 ms after firing to avoid bobbing back into the sprint pose between quick taps.

The camera follows mouse input directly. The weapon follows each turn with damped inertia, and the step audio and hands share a stride. Landing adds a small compression and rebound. Lowering **Motion** reduces these effects. Recoil still affects the shot.

Hold aim to align the actual rear and front rings with the camera. As the weapon rises, the crosshair contracts to a point. The optic takes over at full alignment. The host resolves hits from the camera ray. A teammate sees a separate full-size gun and a tracer originating from its muzzle.

| Family | Raise | Lower | Sight FOV at 16∶9 |
| --- | ---: | ---: | ---: |
| Pulse rifle | 160 ms | 125 ms | 69° |
| Splitbarrel | 195 ms | 148 ms | 74° |
| Railcaster | 225 ms | 160 ms | 53° |
| Spore needler | 145 ms | 115 ms | 72° |
| Rift beam | 175 ms | 135 ms | 66° |
| Cinderburst | 210 ms | 155 ms | 70° |

## Matched replay

Both columns use the same scripted keys on Earth, seed 481537, Vanguard, pulse rifle, 95° hip FOV and full motion. The baseline uses v0.1.0 gameplay with the replay driver added. The simulation advances at 60 Hz. Every second frame is captured offscreen at 960 × 540. The comparison shows both views at 30 fps.

| First observed state | v0.1.0 | VOID-23 |
| --- | ---: | ---: |
| Full sprint at 926 cm/s after input on frame 6 | 18 | 16 |
| Full ADS after input on frame 36 | 48 | 47 |
| Stopped after releasing forward on frame 41 | 46 | 46 |
| Full ADS after reloading on frame 102 | 200 | 199 |
| Rounds spent in the half-second burst | 6 | 6 |
| Peak recoil pitch in that burst | 0.412° | 0.363° |

Frame numbers include the time to process input. Their differences describe this seed and input sequence. They do not measure input latency on a physical display.

## Reproduce

Build the editor target first, then run from the project root in PowerShell 7.

~~~powershell
.\Tools\Verify.ps1
.\Tools\TestHandling.ps1
.\Tools\TestHandling.ps1 -Capture
~~~

The replay records 150 frames under `Saved/Handling` and timing samples in `Saved/EditorTake.log`. The matrix log is `Saved/EditorHandling.log`. After [packaging](../README.md#package-and-verify), add `-Packaged` to repeat each check against the Windows Development build. Run `.\Tools\TestSquad.ps1` separately for a local host and guest.

## What the tests cover

| Check | Result |
| --- | --- |
| [Editor and packaged route](../Source/Voidmarch/VMVerify.cpp) | 133 checks each on seed 481537, including sprint speed, momentum after releasing forward in a jump, an aimed hit, reloads and the usual progression checks |
| [Projection and timing matrix](../Source/Voidmarch/VMHandlingTest.cpp) | 72 combinations in each target. Six families × 30/60/120 Hz × 80°/110° hip FOV × 1920×1080/2560×1080 |
| Sight alignment | Maximum projected error of 0.000003 px across the front and rear ring centers while turning, recoiling and recovering from a landing |
| Near cover | 72 of 72 shots blocked by the wall 34 cm ahead. Maximum measured depth for the six starter muzzles including flash allowance was 23.954 cm |
| Open shot | 72 of 72 shots registered weak-point damage against a shield at 56 cm |
| [LAN](<Squad check.txt>) | The guest aligned both rings and received one confirmed shot. The host observed the shouldered muzzle, tracer and impact along the guest camera ray. The existing ordnance and crew checks also passed. |

The matrix advances camera and weapon code at simulated timesteps and calls Unreal’s projection math. It does not measure GPU performance or inspect display pixels at every resolution. It uses one representative firearm per family. The wall test uses a temporary solid in the same collision data as the combat trace. The LAN check is confined to one machine.

## Human playtest still open

1. Sprint toward cover, let go of forward and immediately turn into a strafe. Repeat on Earth and Europa. Note any slide, abrupt stop or loss of air control.
2. Aim at a bright core during a turn, take a short burst, reload while holding aim and fire again. Record any missing point, delayed shot, camera jerk or visible hand clipping.
3. Repeat with the railcaster and a faster weapon at both FOV extremes. Try motion at zero and full. Test against a wall while crouching, looking up and looking down.
4. Have a second player watch the stock, grip and tracer. Record the seed, weapon, rate cap, display size, sensitivity and which viewpoint showed a problem. Keep private account details and addresses out of shared reports.
