// Riverfold: fills the Shelf from the disk, keeps lists of add-ons, and says the texts of the windows in another language. See Docs/shelf.md.
#pragma once
#include "rvui/game.h"
#include <filesystem>
#include <memory>
#include <unordered_map>

namespace rvui {

struct ShelfPlaces {
	std::vector<std::filesystem::path> addons; ///< Folders with one folder for each add-on. What stands in the first one wins over the same text in a later one.
	std::filesystem::path languages;           ///< The translations of the game itself: one .txt for each, as in Docs/add-ons.md, "Languages".
	std::filesystem::path lists;               ///< Lists of add-ons that the player kept.
};
/** Reads the disk. Everything that is not there is empty, and it never throws. The settings are as usual. What cannot be read comes as a sentence for each: for the log. */
Shelf ReadShelf(const ShelfPlaces &places, std::vector<std::string> &problems);

/** Act::keep with a list of add-ons: a file in this folder, and in the shelf at once. A list with the same name is replaced. Gives why not, or nothing. */
std::string KeepList(Shelf &shelf, const std::filesystem::path &lists, const struct Keep &keep);

/** The language with this key as Ask::about of its window. 0, English: when it is empty or not there. */
uint32_t TongueOf(const Shelf &shelf, const std::string &key);
std::string KeyOfTongue(const Shelf &shelf, uint32_t about); ///< What to keep in the settings file. Empty: English.

/** The number, among the built-in ones, of what is drawn for something of the rules: itself, or for something of an add-on the one that it is like. Every number of the rules goes through this before it becomes a number of the models. */
int32_t DrawnAs(const rv::Catalog &goods, rv::Good kind, int32_t number);
/** The same for a vehicle, when there are pictures only for the first `end` built-in ones: a later one is drawn as the older one that is most like it. */
int32_t DrawnAs(const rv::Catalog &goods, rv::Good kind, int32_t number, int32_t end);
/** Which of the colours of a company a model of a vehicle wears. */
rv::Livery LiveryOf(rv::Good kind, int32_t model);

#ifdef __APPLE__
constexpr bool ON_MAC = true;
#else
constexpr bool ON_MAC = false;
#endif
std::string ForMac(std::string text);    ///< With the names that the keys have there: Unreal gives Cmd as Ctrl.

/** Says texts in one language, and remembers what it said, because a window says the same in every frame. For one thread. */
class Speaker {
public:
	void Use(std::shared_ptr<const rv::Language> language) { this->language = std::move(language); this->said.clear(); } ///< Null: English.
	bool English() const { return !this->language && !ON_MAC; } ///< Every text stays as it is.
	const std::string &Say(const std::string &english);
	size_t Size() const { return this->said.size(); }
	static constexpr size_t MOST = 6000;   ///< Money and dates bring new texts all the time.
private:
	std::shared_ptr<const rv::Language> language;
	std::unordered_map<std::string, std::string> said;
};

} // namespace rvui
