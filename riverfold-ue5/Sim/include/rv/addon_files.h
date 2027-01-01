// Riverfold: the pictures, sounds and languages of add-ons on this computer, and those that a host gives to a guest. See Docs/add-ons.md.
// The rules never look at them: the texts of the add-ons travel with the world, and these files are only for the picture.
#pragma once
#include "rv/addon.h"
#include "rv/secret.h"
#include <filesystem>
#include <memory>

namespace rv {

constexpr uint32_t MOST_FILE = 16u << 20;     ///< Bytes in one file of an add-on.
constexpr uint64_t MOST_OF_FILES = 128u << 20; ///< Bytes of all files that a host gives.
constexpr size_t MOST_FILES = 400;

/** A file that a host has, as a guest hears about it. */
struct FileNote {
	std::string addon, path;               ///< The key of the add-on, and the path inside its folder.
	uint32_t size = 0;
	secret::Key print{};                   ///< Sha256 of what is in it.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.addon, s.path, s.size, s.print); }
};
struct AddOnFile { FileNote note; std::shared_ptr<const std::vector<uint8_t>> bytes; };

/** Every path that its text names, in order. */
std::vector<std::string> FilesOf(const AddOn &addon);
/** Only pictures (.glb .png .jpg), sounds (.ogg .wav) and languages (.txt) may travel, and only when they really are that. Empty: it may. */
std::string WhyNotFile(const std::string &path, const std::vector<uint8_t> &bytes);

/** A path that every computer can write, and that stays inside its folder: letters, digits, hyphens, dots and slashes, and no name that Windows keeps for a device. Not addon.txt itself. */
bool CanBeWritten(const std::string &path);

/* All of these read the disk, and may run on any thread. The root is the folder with one folder for each add-on. They never throw. */

struct HeldAddOn { std::filesystem::path folder; std::string text; };
std::vector<HeldAddOn> AddOnsIn(const std::filesystem::path &root); ///< In the order of their folders.
/** What a host can give to others. What may not travel, or is too much, stands in `left`, one sentence for each. */
std::vector<AddOnFile> StockOf(const std::filesystem::path &root, const std::vector<UsedAddOn> &used, std::vector<std::string> &left);
/** An add-on of a game that is not whole on this computer. */
struct LackingAddOn {
	std::string key, name;
	int32_t version = 1;
	std::vector<std::string> paths;        ///< The files that are not here.
	bool here = false;                     ///< The add-on itself is, only these files are not.
	std::string Text() const;              ///< One sentence for the player.
};
std::vector<LackingAddOn> Lacking(const std::filesystem::path &root, const std::vector<UsedAddOn> &used); ///< Those without any file are never lacking.
/** Puts a file that came from a host into the folder of its add-on, and makes that folder when there is none. It writes only what the text of the add-on names, and never over something. Gives why not, or nothing. */
std::string PutFile(const std::filesystem::path &root, const std::string &text, const FileNote &note, const std::vector<uint8_t> &bytes);

/** Writes one file below a folder, also over an older one, so that never half a file stands there. Nothing when the path is not good or a link would lead somewhere else. Gives why not, or nothing. */
std::string WriteBelow(const std::filesystem::path &folder, const std::string &path, const std::vector<uint8_t> &bytes);
bool ReadBelow(const std::filesystem::path &folder, const std::string &path, uint64_t most, std::vector<uint8_t> &out); ///< False: not there, too large, or behind a link.

} // namespace rv
