# Change log

## v0.1.0 · 21 December 2026

First tracked Windows Development prototype on Unreal Engine 5.7.4. This entry records the imported baseline. [VOID-1](ROADMAP.md#prototype-history) covers the work that led to it.

### Playable

- Deploy from an orbital hub with 14 operators, six firearm families, melee equipment, ordnance and selectable upgrades.
- Choose gates through seeded arenas across six destinations. Fight mandatory bosses, spend salvage, extract and carry a kit forward.
- Aim through aligned sights. Camera traces resolve close-range hits while other players see shots from the muzzle.
- Host a trusted LAN session, revive allies, save individual kits and continue with the original roster or a smaller group.

### Development

- Original native content, C++ source, portable Windows build scripts, a [gameplay gallery](<Verification/Field review.html>) and editor, package, route and LAN checks.
- [Verification evidence](Verification/) includes 1,200 layout checks, 132 checks per packaged seed on four seeds, an extracted archive launch and a two-process LAN test.

### Known limitations

The arena floor is mostly flat. Later automated encounters use accelerated combat and direct positioning. Full campaign balance, remote PC sessions, save migration and frame pacing on target hardware still need testing. LAN identity is installation-local. Public matchmaking and host migration are unavailable.
