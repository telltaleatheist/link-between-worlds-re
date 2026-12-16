// Which release a game's RomFS is, read from its folder names, so nothing assumes "US". The folders come from the game itself: the
// US release's code names "US", "US_English", "US_French" and "US_Spanish" (docs/regions.md); the European release's RomFS is known
// from another project's notes to hold "EU_English" and the same for French, German, Italian and Spanish (not checked on a copy).
// A region folder holds the boot archive (RegionBoot.szs, with the fonts); a language folder is "<region>_<language>" and holds the
// message archives.
#pragma once
#include <string>
#include <vector>

namespace albw_assets {

struct RegionInfo {
    std::string region;                          // "US", "EU", "JP"...: the folder holding the boot archive; empty when none
    std::string boot_archive;                    // its path in the RomFS, "/US/RegionBoot.szs"; empty when none
    std::vector<std::string> language_folders;   // "US_English"... in name order: the region's own, each holding at least one file
};

// `paths` are the RomFS's file paths with '/' separators and a leading '/'. A file "/X/RegionBoot.szs" with X free of '_' names the
// region X (when several folders do, the first by name); language folders are the top-level "X_<language>" folders that hold a file.
// If no boot archive is present the region is taken from the language folders when they all share one prefix. Odd names (empty
// parts, "." and "..", other depths) are ignored.
RegionInfo find_region(const std::vector<std::string>& paths);

}  // namespace albw_assets
