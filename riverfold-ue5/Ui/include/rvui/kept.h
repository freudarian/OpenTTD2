// Riverfold: what a player keeps for other games in small files: designs for beside a road, and faces. See "Kept for other games" in Docs/likes.md.
#pragma once
#include "rvui/sheet.h"
#include "rv/layers.h"
#include <filesystem>

namespace rvui {

/** Never changed once it is in Taste::kept, so that every thread can read it. */
struct Album {
	struct Portrait { std::string name; std::array<uint8_t, rv::FACE_PARTS> parts{}; };
	std::vector<rv::Design> designs;       ///< Both in the order of their names.
	std::vector<Portrait> faces;
	static constexpr size_t MOST = 200;    ///< Of each.
};
/** Reads all files of a folder. What makes no sense is left out. */
std::shared_ptr<const Album> ReadKept(const std::filesystem::path &folder);
/** For Act::keep with a design or a face: writes or removes its file, and puts the new state in `all`. Gives why not, or nothing. */
std::string KeepThing(std::shared_ptr<const Album> &all, const std::filesystem::path &folder, const struct Keep &keep);

std::string TextOf(const Album::Portrait &face); ///< One line for its file.
std::optional<Album::Portrait> FaceFrom(const std::string &text);

/* For the files of a player, also used by the shelf. */
std::string FileFor(const std::string &kind, const std::string &name); ///< "face-Ida-1234.txt". Two names never share a file.
bool WriteBeside(const std::filesystem::path &file, const std::string &text); ///< First beside it, so that a full disk never takes the old one away.

} // namespace rvui
