// A newer Boo: what the update page offers, and what Boo says about it. Shared by Windows and the Mac.
// Each app fetches, checks and swaps itself in its own way, and only when someone picks Update Boo.
#pragma once
#include <string>

/// Goes up by one for every version that is given out. The release and mac/build.sh read this line.
constexpr int booVersion = 4;
/// The releases on GitHub. Each holds the finished apps and a latest.json, made by .github/workflows/build.yml.
inline const char updatePage[] = "https://github.com/Sneha0004/boo-project/releases/";
inline const char updateOffer[] = "latest/download/latest.json";          // always the newest release

struct Update {
    int version = 0;
    std::string path, sha256;                  // on the page, and what the file must add up to
    /// `system` is "windows" or "mac". False if it makes no sense.
    static bool read(const std::string &json, const char *system, Update &out);
};

enum class UpdateNews { looking, getting, done, newest, unreachable, broken, stuck, unsent };
const char *say(UpdateNews);
