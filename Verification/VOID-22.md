# VOID-22 · Room transition costs

[Baseline](VOID-21.md) · [Before](VOID-21.csv) · [After](VOID-22.csv)

The live game prepares the room layout and collision immediately. A worker builds the decorative terrain from a private copy of the seeded layout. During the deployment countdown the game thread uploads one mesh batch per frame. A new layout drops the previous pending result. Menus, the base and accelerated gameplay checks keep their synchronous path.

Repeat the [baseline procedure](VOID-21.md) with labels afterA and afterB. These are paired packaged Development captures on the same PC, seed 483404, 1080p D3D11, 3,600 frames per run, 336 shots per run. Frame values are milliseconds.

| Capture | All P50 | P95 | P99 | Worst | Entry P50 | Entry worst | Frames over 16.67 | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Before A | 4.739 | 6.885 | 9.163 | 79.423 | 50.386 | 79.423 | 16 | 778.2 |
| After A | 4.702 | 6.293 | 7.694 | 32.373 | 6.262 | 8.077 | 4 | 742.4 |
| Before B | 4.774 | 6.498 | 7.818 | 77.076 | 50.992 | 77.076 | 16 | 775.4 |
| After B | 4.699 | 6.495 | 7.599 | 33.558 | 6.453 | 7.565 | 4 | 741.5 |

Room setup P95 fell from 41.27 / 39.74 to 4.51 / 4.55 ms. Entry game-thread P95 fell from 42.95 / 41.25 to 6.66 / 6.16 ms. Gate GPU P95 fell from 51.61 / 46.92 to 6.49 / 6.73 ms. No arrival, gate, firing or boss frame exceeded budget after the change. Four deliberately forced full collections during loot still exceeded budget in each capture. Single-shot worst firing and boss frames increased slightly in some passes. No general frame rate guarantee follows from these captures.

At step 299 of all 48 rooms, each sample had 24 actors and zero active effects. The 27, 27, 29, 27, 27, 27 box counts matched across both circuits and all captures. Each rebuild checks collider counts against the layout and rejects carried effects, markers, grenades and enemy puppets. End-of-circuit resident memory went from 538 to 552 MiB in A and 538 to 550 in B after the change. Memory varied between collections. A longer soak would be needed to rule out slow growth.

The packaged baseline verification also passed the seeded layouts, planet hazards, practice weapons, drop and swap, checkpoint, wave and boss tests. Raw frame and residency rows are local in Saved/Perf.
