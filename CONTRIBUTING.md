# Working on Voidmarch

Start with the [build instructions](README.md#build-from-source) and [roadmap](ROADMAP.md). Use one Jira key for each independently testable change. The board is private. Keep public commits and pull requests understandable to a reader who only has the issue key and the repository.

## Branches and reviews

| Branch | Purpose | Merge target |
| --- | --- | --- |
| `main` | Playable snapshots. Tag a verified commit with the project version. | — |
| `develop` | Integration and playtesting between snapshots | `main` after regression checks |
| `feature/VOID-<number>-<topic>` | A single story or technical task | `develop` |
| `fix/VOID-<number>-<topic>` | Reproduction, fix and regression check | `develop` |
| `hotfix/VOID-<number>-<topic>` | Urgent correction to a tagged build, based on `main` | `main`, then merge `main` into `develop` |

For example, start the frame profiling task with the following commands.

~~~powershell
git fetch origin --prune
git switch develop
git pull --ff-only
git switch -c feature/VOID-21-frame-profiling
~~~

Move the item to **In Progress** when work starts. Prefix commits and the pull request title with the Jira key. Push the topic branch with `git push -u origin HEAD`. On GitHub, choose **develop** as the base for normal work. Move the item to **In Review** and include the test route, observed results and remaining risks. Once the change is merged and acceptance criteria pass, link the merge or tag in Jira, update the roadmap if scope changed and move it to **Done**. Keep incomplete checks visible in the issue.

These are project conventions. Board transitions and release checks are manual.

## Before a pull request

1. Inspect `git status --short`. Stage only files relevant to the issue. Review `git diff --cached` and run `git diff --cached --check`.
2. Run `.\Tools\CheckRepository.ps1` in PowerShell 7. This checks the Git index for required assets, descriptor errors, PowerShell syntax, generated files, local profile paths and common credential patterns. Review screenshots, binary metadata and other sensitive content yourself.
3. For gameplay changes run `.\Build.ps1` and `.\Tools\Verify.ps1`. Record the seed, route, build, settings and result. For generation changes include failing and passing seeds. For handling changes compare hip fire, aim, recoil, reload, sprint and the view of a second player.
4. For multiplayer, save or packaging changes run the [packaged checks](README.md#package-and-verify). State the number of machines and processes. The loopback test alone cannot establish network reliability.
5. Keep the issue updated with reproduction steps, evidence and unresolved problems. Remove local paths, account IDs, server addresses and personal data from evidence.

## Unreal content

Keep the map, surface materials and audio assets in Git. Coordinate before editing a shared `.umap` or `.uasset` because Git cannot merge them as text. Use the Unreal Editor to move or rename assets and fix redirectors. Avoid regenerating unrelated assets while editing code. Review any changes Unreal makes to project settings.

Keep local saves, credentials, engine files, derived data, compiled output and packaged archives out of commits. Never add a previous project's assets or code. For larger new assets, agree on storage and redistribution rights before import.

## Cutting a playable snapshot

Use a clean checkout of the candidate, verify its version in [DefaultGame.ini](Config/DefaultGame.ini), build and run both editor and packaged checks. Launch the extracted archive in a clean folder, verify its contents and document remaining limitations in [CHANGELOG.md](CHANGELOG.md). Merge the reviewed candidate into `main`, annotate the tested commit with `vMAJOR.MINOR.PATCH`, then bring `develop` up to date. Keep existing tags fixed. Share packaged builds separately from source history.
