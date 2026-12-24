# Where the program keeps what the player makes

`src/platform/fs/folders.*` gives one answer for every module: the base folder, and under it `settings.toml`, `saves/`,
`logs/`, `screenshots/` and `mods/romfs/`.

## The base folder, in order

1. `--write-dir <folder>` (or `--write-dir=<folder>`) on the command line (`albw_native` refuses to start when the folder
   after it is missing or empty);
2. the `ALBW_WRITE_DIR` environment variable;
3. SDL's per-user folder for the app: `SDL_GetPrefPath("", "ALBW")`. The app folder name is `ALBW`, with no organization
   folder above it.

Every test and every run of ours uses 1 or 2 with a scratch folder, so nothing touches a real user folder. Our test runs
also set `ALBW_NO_USER_FOLDERS=1`: with it set and no override, `resolve_folders` refuses instead of falling through to the
per-user folder.

## The paths SDL gives (from SDL's source, `SDL_sysfilesystem` for each platform; not run here, because the call makes the folder)

| system | base folder |
|---|---|
| macOS | `~/Library/Application Support/ALBW/` |
| Windows | `%APPDATA%\ALBW\` (the roaming application-data folder) |
| Linux | `$XDG_DATA_HOME/ALBW/`, or `~/.local/share/ALBW/` when that is not set |

With an empty organization SDL leaves the organization folder out on every platform. Everything under the base:

| path | what |
|---|---|
| `settings.toml` | the one settings file (`docs/config.md`); made by the settings layer, once, never overwritten |
| `saves/` | the Play Coins and the StreetPass mailbox; the game's save files in `saves/data/` (docs/saves.md, "What the program sets up") |
| `logs/` | logs |
| `screenshots/` | screenshots |
| `mods/romfs/` | replacement game files (`docs/mods.md`); made empty, only ever read |
| `setup-kit-own-file.txt`, `install/` | which dump is the player's, or a copy of it (docs/setup.md); `rekit-*.txt` are the setup kit's notes |

Paths are UTF-8 on every platform and every file is opened through SDL, so a user name with non-ASCII letters works on
Windows. The base, the three sub-folders and `mods/romfs` are made when missing (parents included).
