// The save store: where the game's save archive lives on a PC and how its writes are kept safe. Not wired to the game yet.
// The game's own save module opens the 3DS save archive once, writes whole files or pieces of fixed-size files, and calls
// the archive's commit after each save (docs/saves.md has the addresses). The store gives that the same shape on a PC:
//   * every write goes to a temporary file in the archive's folder, created exclusively (it never opens an existing file);
//   * nothing is visible to readers until commit(), the way the console's save archive shows only the committed state;
//   * commit() flushes and syncs every temporary file, records the whole commit in a small journal (itself written to a
//     temporary file, synced and renamed into place), then replaces each file atomically (rename on POSIX, MoveFileEx on
//     Windows), keeping the file's previous version as "<name>.bak". A crash at any step leaves the old save or the new one,
//     never a torn file, and the next open() finishes or discards what the crash left;
//   * a missing file is a fresh game (NotFound), never an error; a file that fails the caller's check is moved aside to
//     "<name>.bad<N>" (never deleted, never overwritten) and the backup is offered instead.
// Paths are UTF-8 on every system. The folder is whatever the caller gives (Folders::saves plus a subfolder): the module never
// chooses a folder itself, so every test passes a scratch one.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace albw_fs {

enum class SaveStatus {
    Ok,
    NotFound,      // no such file (a fresh game when reading)
    Exists,        // create() of a file that is already there
    BadName,       // a name that is not a plain file name
    ReadOnly,      // the folder or file refuses writes
    NoSpace,       // the disk is full
    IoError,       // any other failure of the system
    Corrupt,       // the file failed the caller's check and no backup passed it; the file was set aside
    Crashed,       // the store was stopped by an injected failure (tests); every later call fails the same way
    NotOpen,
};
const char* save_status_text(SaveStatus s);

struct SaveReadResult {
    SaveStatus status = SaveStatus::NotFound;
    std::vector<uint8_t> data;
    bool from_backup = false;       // the file failed its check; this is the backup's content
    std::string set_aside;          // the file name the bad file was moved to, when it was
};

class SaveStore {
public:
    // Called before every step of a write or commit with the step's name and an index (the file's number in the commit).
    // Returning Ok lets the step run; Crashed stops the store on the spot as a killed process would (nothing after it runs);
    // any other status makes that step fail with it (a full or read-only disk). Tests only.
    typedef std::function<SaveStatus(const char* step, int index)> Hook;
    // True when the bytes are a sound file of this name.
    typedef std::function<bool(const std::string& name, const uint8_t* data, size_t n)> Validator;
    typedef std::function<void(const std::string& line)> Logger;

    // Makes the folder (and its parents) and recovers from an earlier crash.
    SaveStatus open(const std::string& dir);
    bool is_open() const { return open_; }
    const std::string& dir() const { return dir_; }

    void set_hook(Hook h) { hook_ = h; }
    void set_validator(Validator v) { validator_ = v; }
    void set_logger(Logger l) { logger_ = l; }
    const std::vector<std::string>& log() const { return log_; }

    // The last committed content. NotFound is a fresh game.
    SaveStatus read(const std::string& name, SaveReadResult* out);
    bool exists(const std::string& name) const;     // committed

    // Staged until commit(). create() makes a zero-filled file of `size`; write() changes part of an existing file (growing it
    // when it runs past the end); remove() deletes one.
    SaveStatus create(const std::string& name, uint64_t size);
    SaveStatus write(const std::string& name, uint64_t offset, const void* data, size_t n);
    SaveStatus remove(const std::string& name);

    SaveStatus commit();
    void rollback();                                // drops everything staged
    bool dirty() const { return !staged_.empty(); }
    bool crashed() const { return crashed_; }

    // Finishes or discards what an earlier crash left (open() does this).
    SaveStatus recover();

    // The number the next temporary file's name will carry (the names are ".<file>.tmp<process>_<number>"); tests use it to put
    // files in the way.
    static unsigned temp_serial();

    ~SaveStore();

private:
    struct Staged {
        std::string temp;            // full path
        intptr_t handle = -1;
        uint64_t size = 0;
        bool removed = false;
        bool created = false;        // not in the committed state
    };
    SaveStatus step(const char* name, int index);
    SaveStatus stage(const std::string& name, Staged** out);
    SaveStatus roll_forward(const std::string& journal_path);
    void note(const std::string& line);
    std::string path_of(const std::string& name) const;

    std::string dir_;
    bool open_ = false, crashed_ = false, pending_ = false;
    Hook hook_;
    Validator validator_;
    Logger logger_;
    std::vector<std::string> log_;
    std::map<std::string, Staged> staged_;
};

// The checksum the game uses for its save records (004A143C): CRC-32, polynomial 0xEDB88320, start and end inverted.
uint32_t save_crc32(const uint8_t* data, size_t n);

// The game's own checks of its save files (docs/saves.md): SaveCommon.bin, 0x200 bytes with a CRC at +0x1FC over the bytes
// before it and a version of 4 at +0; Save_N.bin, 0x1604 bytes whose first 0xE00-byte part must carry its CRC at +0xDFC. The
// other two parts of a slot are repaired by the game when they fail (0025CDE0 to 0025CE48), so they are not checked here.
// A name that is neither is accepted.
bool game_save_file_ok(const std::string& name, const uint8_t* data, size_t n);

}  // namespace albw_fs
