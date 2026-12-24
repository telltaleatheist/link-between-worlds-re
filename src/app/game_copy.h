// The player's own copy of the game, as the setup kit's setup finds, checks and remembers it (docs/setup.md): the recipe the
// kit's screen and a launcher's questions both use, the copy a start plays from, and the answer to --status. The one way in
// is a dump the player made and decrypted; nothing here names or fetches another.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "../platform/fs/code_bin.h"
#include "../platform/text/string_table.h"
#include "rekit/own_file.h"
#include "rekit/sdl/setup_screen.h"
#include "rekit/status.h"

namespace albw_app {

inline constexpr const char* kGameId = "albw";   // the launcher's name for the game

// The release a dump must hold; a test's made-up one has its own.
struct Release {
    uint64_t code_size = albw_fs::kCodeBinSize;
    std::string code_sha1 = albw_fs::kCodeBinSha1;
    uint64_t program_id = albw_fs::kSupportedProgramId;
    std::string product = "CTR-P-BZL";   // the product code without its last letter, the region
};

// Whether the file is a dump of that release. When not, *why is what the player is told.
bool is_the_game(const std::string& path, const Release& release, const albw_text::StringTable& strings, std::string* why);

// The kit's recipe. `strings` must outlive it.
rekit::sdl::Game setup_recipe(const albw_text::StringTable& strings, const Release& release = Release());

struct GameCopy {
    std::string path;        // the dump a start plays from; empty: none is set up
    bool in_place = false;   // the player's own file, read where it is
    std::string words;       // none: what is wrong with the one that was, for the player; empty when there never was one
};

// The folder an unpacked or copied dump is kept in, under the player's folder.
std::string install_folder(const std::string& user_folder);
// The copy the setup left: the player's own file it remembers, else the one in install_folder.
GameCopy find_copy(const std::string& user_folder, rekit::OwnFileLook look);

// The answer to --status. `given`: ALBW_DUMP's value, a developer's; empty: none.
rekit::Status status_of(const std::string& user_folder, const std::string& given, const std::string& version);

}  // namespace albw_app
