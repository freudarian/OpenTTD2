// Riverfold: a question for a file (Need::File). The player puts files into one folder beside the game, and picks one by its name. No window of the computer is needed.
#pragma once
#include "rvui/sheet.h"
#include <filesystem>

namespace rvui {

inline constexpr size_t FILES_SHOWN = 36;                  ///< So many are offered.
inline constexpr uintmax_t FILE_BYTES = 64u << 20;        ///< A larger one is not read.

/** The files with this ending, the newest first. Not in other folders, and none with a name that cannot be shown. @param kind Input::text: "png" or "txt". */
std::vector<std::filesystem::path> FilesIn(const std::filesystem::path &folder, const std::string &kind);
/** The question with the files as options: `value` is the place in `files`. Without files it says where to put them. */
Input WithFiles(Input question, const std::vector<std::filesystem::path> &files);
/** @return What went wrong. Empty: all that is in it stands in `out`. */
std::string ReadFile(const std::filesystem::path &file, std::string &out);

} // namespace rvui
