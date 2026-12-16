# Mods: replacing the game's files

A mod is a file you put in a folder. When the game asks for a file, the program looks in your mod folders first and only
then in your own copy of the game. Nothing is ever written to a mod folder, and your copy of the game is never changed.

## Where the folder is

The folder is `mods/romfs`, in the program's folder for your user (the same folder that holds `settings.toml`):

| system | folder |
|---|---|
| macOS | `~/Library/Application Support/ALBW/mods/romfs/` |
| Windows | `%APPDATA%\ALBW\mods\romfs\` |
| Linux | `~/.local/share/ALBW/mods/romfs/` (or `$XDG_DATA_HOME/ALBW/mods/romfs/`) |

The program makes this folder, empty, the first time it runs, next to `saves` and `logs`, so you only have to put files
in it. (If you started the program with `--write-dir`, the folder is inside that one.) It makes nothing inside the extra
folders you list in `[mods]`, and it never writes into any mod folder.

## How to replace a file

Lay the folder out the way the game's own files are laid out, and give your file the **exact name and path** of the one it
replaces. If the game has `World/Byaml/xxx.byaml`, your replacement is `mods/romfs/World/Byaml/xxx.byaml`. Capital letters
matter: `world` is not `World`, even on a system that does not care about case elsewhere. A file the game does not have is
simply new: the game can be told to look for it, and a folder listing shows it next to the game's own files.

## More folders: `[mods]` in settings.toml

```toml
[mods]
enabled = true
folders = ["my-mods", "D:/more-mods"]
```

- `enabled = false` turns every mod folder off and plays the game's own files.
- `folders` lists more folders to look in, each laid out like the game's own files. A name without a full path is taken from
  the program's folder for your user (where `settings.toml` is).
- The order matters when two folders hold the same file: `mods/romfs` first, then each folder in the list from left to
  right, then the game's own copy. The first one that has the file wins.

## What is refused

- A mod file whose name tries to climb out of its folder (`..`) is never read.
- A link (a symbolic link or shortcut-like folder link) that leads out of the mod folder is not followed. The game's own
  file is used instead, and the program writes one line about it to the log.
- A mod file that cannot be read (no permission, damaged) is skipped: the game's own file is used and the program logs one
  line. A bad mod never stops the game from starting.

## Mods made for other ports

Other ports of this game may use a different folder layout or different file formats. A mod made for them may not work here
without moving its files, and the other way round. Files here follow the layout of the game's own data, nothing more.
