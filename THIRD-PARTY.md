# Third-party code and licenses

This project is licensed under the GNU General Public License, version 2 (`LICENSE`).

## albw-decomp-ai (MIT)

The matched sources in `src/`, the tools in `tools/` and the headers in `shared/` began as the work of
[7akeem0/albw-decomp-ai](https://github.com/7akeem0/albw-decomp-ai) and its contributors, which is under the MIT
license. Their notice is kept in full in `LICENSE-UPSTREAM-MIT` and covers that code. MIT is compatible with
the GPL, so the combined work is distributed under the GPL.

The projects this work learned from, and the people who made it possible, are in `docs/UPSTREAM-README.md` (upstream's own acknowledgements) and the README's credits.

## albw-native (GPL-2.0-or-later)

`shared/sdk_areas.tsv` is derived from `native/sdk_areas.json` in
[spacestate1/albw-native](https://github.com/spacestate1/albw-native), which is GPL-2.0-or-later (its README).
It lists which areas of the 3DS system library the game's functions belong to, and is used as evidence by
`tools/inventory.py`.
