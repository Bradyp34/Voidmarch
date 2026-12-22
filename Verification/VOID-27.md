# VOID-27 · Traversable terrain

Run **Terrain tour.cmd** from the extracted Windows folder. Pick Play, launch Earth and take **Medium → Easy → Medium → Medium → Easy** whenever a choice is offered. Boss and depot gates are automatic choices. The launcher fixes seed 483404 in a separate player directory. Start Voidmarch.exe for a normal randomized expedition.

![Earth expedition with terrain, overhead cover, squad starts and gates](VOID-27.png)

Each panel shows a generated room from entry on the left to exit on the right. The color scale shows the height of the walkable surface. The striped sections sit under roofs. In the game the expanded map uses forward as up, with blue chevrons pointing uphill. This diagram comes from the game’s own [layout export](../Source/Voidmarch/VMMapTest.cpp), independent of combat progression.

## Where to look

- **Foundry** splits into a sheltered freight bay and an exposed gallery. Try moving between them while an enemy on the opposite side is firing.
- **Divide** has two tunnels with separate sightlines. Use a banked grenade around a corner and check where the blast ends on the ramp.
- **Canyon and Crescent** use offset passes and changes in elevation to hide the next chamber. Look for enemies approaching from side slopes.
- **Redoubt, Pit, Colonnade and Depot** preserve space for the relay, boss attacks and recovery stops. The geometry and routes through these spaces vary with the seed.

## Verification

Run the following from the project root on Windows with UE 5.7.4 and PowerShell 7. Use a Development package for the last two commands.

~~~powershell
.\Tools\TestTerrain.ps1
.\Tools\TestTerrain.ps1 -Packaged
.\Tools\TestTerrain.ps1 -Packaged -Capture
~~~

The editor check generated 140 expeditions per world across six worlds and twelve stops. It replayed every layout and checked room connectivity at 80 cm intervals, a 70 cm navigation margin, clearance under roofs, matching collision slabs, spawn masks, squad entrances, chest and gates. The 10,080 layouts produced 10,080 distinct signatures and 129 footprint dimensions. 6,305 included overhead cover. Across 9,240 adjacent pairs, 192 repeated a plan family and none repeated the layout. A failure logs the world, seed, leg, route and plan.

A separate [movement check](../Source/Voidmarch/VMTerrainTest.cpp) placed a character at each approach and used ordinary movement input for the rest of the crossing. The eight passes had ground contact at all 186 samples per pass. The UE [navigation test](../Source/Voidmarch/VMNavTest.cpp) checked collision and routed all 22 enemy starts back to the entry on each of the four samples and the initial Earth deployment.

| World | Plan | Seed | Elevation change each way |
| --- | --- | ---: | ---: |
| Earth | Canyon | 541281 | 4.26 m |
| Mars | Crescent | 487138 | 3.26 m |
| Europa | Divide | 539414 | 4.48 m |
| Asteroid Belt | Foundry | 487138 | 2.46 m |

The exhaustive count covers generated geometry. Real character movement and enemy pathfinding were sampled. A full human squad run through the pictured route and long fights in tight corners remain open playtest work. Everyone in a squad must use matching builds. Older checkpoints regenerate with new terrain, so the same seed may give a different route. Saved items are projected back to the new floor.
