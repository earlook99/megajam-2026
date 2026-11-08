# megajam-2026

Team repository for the 2026 Epic AI MegaJam (November 12–15, 2026).

Only repository configuration was committed before the contest period. All game content is created after the contest starts (November 12, 2026, 12:00 AM ET).

## Setup

1. Install [Git LFS](https://git-lfs.com) and run `git lfs install` once.
2. Clone this repository.
3. Unreal Engine version: 5.8

The Unreal project lives at the repository root.

## Editing Unreal assets

`.uasset` and `.umap` files are binary and cannot be merged, so they are checked out read-only.

```bash
git lfs lock Content/Maps/Main.umap     # before editing
git lfs unlock Content/Maps/Main.umap   # after pushing your change
git lfs locks                           # see who holds which file
```

## Packaging

Package builds into `Packaged/` at the repository root. That folder is ignored.
