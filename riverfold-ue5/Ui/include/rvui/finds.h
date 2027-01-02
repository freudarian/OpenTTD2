// Riverfold: finding add-ons, scenarios, land, music and stories on the web, and keeping them up to date. See Docs/finds.md.
// One list says what there is. Nothing in it is trusted: each file is checked as if it came from a stranger, also when its checksum is right.
// This knows nothing about the web itself: the game gives a Fetch. An address that is a folder is read from the disk, for makers and tests.
#pragma once
#include "rv/addon_files.h"
#include "rv/multiplayer.h"
#include "rvui/sheet.h"
#include <atomic>
#include <deque>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <thread>

namespace rvui {

enum class FindKind : uint8_t { AddOn, Scenario, Land, Music, Script, COUNT }; ///< Land: a picture of heights. Script: a story or a rival.
const char *WordOf(FindKind kind);         ///< "addon", as in the list, and the name of its folder on the web.

/** One thing that can be found. */
struct Find {
	struct File { uint64_t size = 0; rv::secret::Key print{}; std::string path; }; ///< Print: Sha256 of what is in it.
	FindKind kind = FindKind::AddOn;
	std::string key;                       ///< Small letters, digits, hyphens.
	int32_t version = 1;
	std::string name, maker, license, about;
	int32_t day = 0;                       ///< When it came or changed, such as 20270101. 0: not known.
	int32_t game = 0;                      ///< The lowest SAVE_VERSION that can read it. 0: every one.
	bool player = false;                   ///< Made by a player, and not by Riverfold.
	std::vector<rv::AddOn::Need> needs;    ///< Other add-ons.
	std::vector<File> files;
	std::optional<File> picture;           ///< A PNG, only for the window.
	uint64_t Id() const;                   ///< The same for every version.
	uint64_t Size() const { uint64_t n = 0; for (const File &f : this->files) n += f.size; return n; }
	std::string Folder() const { return std::string(WordOf(this->kind)) + "/" + this->key + "/" + std::to_string(this->version) + "/"; } ///< Below the address of the list.
};
struct FindList {
	std::string rules, report;             ///< Pages on the web: what may be in the list, and where to tell that something is wrong. May be empty.
	std::vector<Find> all;
};
inline constexpr uint64_t MOST_LIST = 4u << 20;      ///< Bytes of the list itself.
inline constexpr uint64_t MOST_FOUND_PICTURE = 300000;
/** False: this is no list. One that is wrong is left out, with a sentence in `problems`, and so is what only a later game knows. */
bool ReadFinds(const std::string &text, FindList &out, std::vector<std::string> &problems);
std::string TextOf(const FindList &list);
/** Whether these bytes, one for each of its files, are what the list says and nothing else. It reads them as the game will. Empty: they are. */
std::string WhyNotFind(const Find &find, const std::vector<std::vector<uint8_t>> &bytes);

/** Something on its way. The side that fetches fills it in, on any thread, and sets `over` last. */
struct Download {
	uint64_t most = 0;                     ///< Stop as soon as there are more bytes.
	std::atomic<uint64_t> have{0};
	std::atomic<bool> stop{false}, over{false};
	std::vector<uint8_t> bytes;
	std::string problem;                   ///< Empty: it is here.
};
using Fetch = rv::SafeFunction<void(const std::string &address, std::shared_ptr<Download> into)>;
void FetchFile(const std::string &path, Download &into); ///< From the disk. It waits, so not on the thread of the game.

/** Where things go. */
struct FindPlaces {
	std::filesystem::path addons, scenarios, files, music; ///< Files: land and scripts.
	std::vector<std::filesystem::path> shelves;            ///< All folders with add-ons, to see what is here already.
	std::filesystem::path record;                          ///< A file: what came from the list. Only that is ever taken away or replaced.
};

class Finds {
public:
	/** @param address Begins with https://, or is a folder. Empty: there is no list yet. */
	Finds(std::string address, FindPlaces places, Fetch fetch, int32_t game);
	~Finds();                              ///< Waits for a file that is being written.
	Finds(const Finds &) = delete;
	Finds &operator=(const Finds &) = delete;

	void Look();                           ///< Gets the list. Only after a click of the player: the game never calls the web by itself.
	void Used(std::vector<rv::UsedAddOn> used); ///< The add-ons of the world of now, to say which files it lacks.
	void Update();                         ///< In each frame.
	Sheet Make(const Ask &ask);            ///< Window::Finds. Ask::tab: 0 all, or one more than a FindKind. Ask::picked: the Id of the one that is looked at.

	std::string Get(const Find &find);     ///< With what it needs. Gives why not, or nothing.
	std::string Drop(const Find &find);    ///< All versions of it.
	void Stop(uint64_t id);

	struct Message { std::string text; bool good = true; };
	bool Take(Message &out);               ///< The next sentence for the screen.
	bool Changed(FindKind kind);           ///< Something of this kind came or went since the last call: read its folder again.
	uint32_t Turn() const { return this->turn; } ///< Another number: the window looks different. Also some times in a second while something comes.
	const std::vector<uint8_t> *PictureOf(uint64_t key) const; ///< For a Cell with `picture`. Null: none yet.
	bool Busy() const { return this->work || !this->orders.empty() || this->listing; }

private:
	/** What is on this computer. Made beside the thread of the game. */
	struct Lack { std::string name; int32_t version = 1; rv::secret::Key print{}; };
	struct Ground {
		std::vector<Find> got;             ///< From the record, and still there.
		std::set<uint64_t> torn;           ///< Of those: a file is gone. They can come again.
		std::map<std::string, int32_t> addons; ///< Every add-on here, also those that the player put there: the newest version.
		std::vector<Lack> lacks;
	};
	struct Order { Find find; std::vector<std::shared_ptr<Download>> files; };
	struct Work { std::thread thread; std::atomic<bool> over{false}; bool listed = false, dropped = false; FindList list; Ground ground; Find find; std::string problem; };

	std::string address;
	FindPlaces places;
	Fetch fetch;
	int32_t game;
	FindList list;
	Ground ground;
	bool known = false, stale = true;      ///< The list is here. What is on the disk must be looked at again.
	std::string problem;                   ///< Why there is no list.
	std::shared_ptr<Download> listing, seeing; ///< The list, and a picture.
	uint64_t seen = 0, wanted = 0;         ///< Of which the picture is under way, and which one the window asks for.
	std::map<uint64_t, std::vector<uint8_t>> pictures; ///< Empty: there is none that can be shown.
	std::deque<Order> orders;
	std::deque<Find> drops;
	std::unique_ptr<Work> work;            ///< One at a time.
	std::vector<rv::UsedAddOn> used;
	std::deque<Message> messages;
	std::array<bool, size_t(FindKind::COUNT)> changed{};
	uint32_t turn = 1;
	uint64_t shown = 0;                    ///< Bytes at the last turn.

	void Call(const std::string &path, std::shared_ptr<Download> into);
	void Begin(std::unique_ptr<Work> next, rv::SafeFunction<void(Work &)> what);
	void End();
	void Tell(std::string text, bool good) { this->messages.push_back({std::move(text), good}); this->turn++; }
	const Find *Newest(FindKind kind, const std::string &key) const;  ///< That this game can read.
	int32_t Here(const Find &find) const;  ///< The newest version on this computer, or 0.
	bool Ours(const Find &find) const;
	const Order *Coming(uint64_t id) const;
	const Find *Exactly(const Lack &lack) const;
	static Ground See(const FindPlaces &places, const std::vector<rv::UsedAddOn> &used);
	static std::string Store(const FindPlaces &places, const Find &find, const std::vector<std::vector<uint8_t>> &bytes);
	static std::string Remove(const FindPlaces &places, const Find &find);
};

/** Whether there is a list on the web. Without one no button leads to this window: an empty shop only disappoints. */
inline std::atomic<bool> finds_on_web = false;
/** "Find more", for other windows. With `kind` only things of that kind. */
Button FindMore(const Ask &ask, int32_t id, FindKind kind);

} // namespace rvui
