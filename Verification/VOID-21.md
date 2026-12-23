# VOID-21 · Frame capture

[Before samples by phase](VOID-21.csv) · 22 December 2026 · Windows Development · i7-8700K · GTX 1060 6 GB · D3D11 · offscreen 1920×1080 at 100% · 16.67 ms target.

Run `./Tools/Profile.ps1 -Label beforeA -Seed 483404` and repeat as beforeB. The harness uses a fresh profile, no VSync, sound or frame limit, and a fixed 60 Hz simulation. Frame duration uses elapsed wall time between probes. Raw data stays in Saved/Perf. Each launch warms up for 90 simulation frames and records 3,600. Twelve room transitions alternate regular and boss rooms across Earth, Mars and the Asteroid Belt twice. The protected player fires a pulse rifle continuously for 150 frames of each encounter, then a forced clear opens loot. This isolates repeatable load rather than measuring player survival. Full collections are deliberately requested every third room. The first sample is a live room load after warmup. OS and engine boot are excluded.

| All frames | Median | P95 | P99 | Worst | Over 16.67 ms | Peak resident |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| A | 4.739 | 6.885 | 9.163 | 79.423 | 16 | 778.2 MiB |
| B | 4.774 | 6.498 | 7.818 | 77.076 | 16 | 775.4 MiB |

All 12 room swaps missed budget in each run. Median room-entry frames were 50.39 and 50.99 ms. Peak synchronous room setup took 41.27 and 39.74 ms. The game thread peaked near 43 ms at entry, while GPU P95 during the following gate frames was 51.61 and 46.92 ms. Thread and GPU counters are asynchronous and can spill into adjacent phases. They overlap and must not be summed. The other four misses in each pass coincided with forced full collections during loot. Sustained fire and bosses stayed under 11 ms.

Prioritize terrain construction and render uploads. Retain actor counts, resident memory and collider checks across the repeated route. Compare the entire gate window and the next wave so a delayed hitch stays visible. This single-machine capture is sensitive to background work.
