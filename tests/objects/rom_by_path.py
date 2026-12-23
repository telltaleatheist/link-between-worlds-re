"""While the save's file calls are answered (startup_boot.py), the original's calls for the game's own files, which are told
apart by their path ("rom:"), go to the dump all the same, whichever thread makes them; ours has two file systems. Used for
cases that go on past the save into a scene that asks whether a file is there: `with rom_by_path.on():`."""
import contextlib

import startup_romfs as rom


def _of_the_game(hooks, pc):
    o = hooks.orig
    if pc in (rom.OPEN_FILE, rom.OPEN_DIR):
        return hooks._path(o.reg(1))[0] is not None
    if pc == rom.CLOSE_DIR:
        return o.reg(0) in hooks.dirs
    handle = {rom.READ: lambda: o.u32(o.reg(0)) & ~1, rom.FLUSH: lambda: o.u32(o.reg(0)) & ~1, rom.SIZE: lambda: o.reg(1), rom.CLOSE: lambda: o.reg(0)}[pc]()
    return handle in hooks.files


@contextlib.contextmanager
def on():
    hook, mine = rom.RomHooks._hook, rom.RomHooks.mine
    asked = [0]   # how often the call at work is still to be asked about: here, then by the save's hook at the same address

    def both(self, uc, pc, size, user):
        asked[0] = 2 if not self.active and _of_the_game(self, pc) else 0   # before the first answer changes the registers
        return hook(self, uc, pc, size, user)

    def is_mine(self):
        if asked[0]:
            asked[0] -= 1
            return True
        return mine(self)
    rom.RomHooks._hook, rom.RomHooks.mine = both, is_mine
    try:
        yield
    finally:
        rom.RomHooks._hook, rom.RomHooks.mine = hook, mine
