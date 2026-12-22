# Upstream

Upstream is [7akeem0/albw-decomp-ai](https://github.com/7akeem0/albw-decomp-ai), a matching decompilation of the game (MIT; its notice is
`LICENSE-UPSTREAM-MIT`, see THIRD-PARTY.md). It is a reference folder, a git submodule at `extern/albw-decomp-ai`, pinned to one commit. Our repository
holds only our own code; the native build compiles upstream's matched sources from the submodule.

## Fetch

```
git submodule update --init
```

(`extern/re-setup-kit` comes with it.) The tools and CMake find upstream at `extern/albw-decomp-ai`; to use a checkout somewhere else, set
`ALBW_UPSTREAM` to its folder in the environment (tools and tests) and `-DALBW_UPSTREAM=<folder>` to CMake. `tools/upstream_root.py` is the one place
the tools read it from.

## What is read from it

Every path in our tables that names one of upstream's files is relative to its root: `shared/native_sources.txt`, `native_includes.tsv`,
`hand_ported.tsv`, `replaced_by_ours.tsv`, `upstream_linked.tsv`, `upstream_excluded.tsv`, `pointer_classes.tsv`, `arith_patterns.tsv`, `game_globals.tsv`, `global_users.tsv`
and the `file` columns of `docs/port-inventory.tsv` (`src/work8/...`). Upstream's data files are read from it too: `functions.json`, `funcs.json`,
`shared/symbols.jsonl` and `shared/include/` (headers every source includes). Tests that list an upstream source as a ledger source write it as
`native.UP + '/src/work8/...'`, so the ledger fingerprints the file in the submodule.

## Move the pin

```
git -C extern/albw-decomp-ai fetch && git -C extern/albw-decomp-ai checkout <commit>
git add extern/albw-decomp-ai
```

Then bring our tables up to date with the new commit: `tools/native_sources.py` (the source list), `tools/native_headers.py` (include folders), and the
upstream_batch, inventory, pointer_layout and arith_patterns tools in their own order (docs/build-native.md). A source that moved or changed makes the
tests that read it "not run on this code" in the ledger, and they run once. Pull our own work forward from upstream's new matches the same way.

## Pinned to

`c84a86aa` (upstream's master, "Refresh export from the current ledger (19,028 matched, 18,850 honest)"); our tree matched it file for file before the move
except README.md, LICENSE and .gitignore, which stay ours.
