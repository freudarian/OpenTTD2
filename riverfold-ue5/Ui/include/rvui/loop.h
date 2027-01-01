// Riverfold: a whole evening: the menu, continue, a new game, loading, saving, open to others or at somebody else's, and back. See Docs/loop.md.
// The game keeps one of these as long as the program runs. It knows nothing about pictures or keys.
#pragma once
#include "rv/addon.h"
#include "rv/save.h"
#include "rvui/together.h"
#include "rv/safe.h"

namespace rvui {

/** What a new game needs. */
struct NewWorld {
	rv::MapChoices map;
	rv::Settings settings;                 ///< The climate and the first year follow from the map.
	rv::TownRules towns;
	std::vector<rv::UsedAddOn> addons;     ///< From ChosenOf() in game.h.
	rv::SafeFunction<rv::NewGame(const rv::Parallel &)> make; ///< Instead of all that: rv::TheFirstGame.
	rv::SafeFunction<std::string(rv::World &, const rv::Parallel &)> then; ///< Before anybody sees it: what a lesson or a scenario puts into it. A text is what went wrong.
	Lesson lesson = Lesson::None;
	Window opens = Window::None;           ///< This window opens with it: the goals of a scenario.
};

/** A saved game in the list. */
struct SavedGame {
	std::string file;                      ///< Its name without the folder and the end. For Load and Remove.
	rv::SaveCard card;                     ///< With the name that the player gave.
	int64_t written = 0;                   ///< A larger number is newer.
	std::string problem;                   ///< Why it can't be loaded. Empty: it can.
	std::string world;                     ///< The same for all saves of one world. Empty: from before this was kept.
	bool put_aside = false;                ///< The game kept it by itself, because another world needed its place.
	bool idle = false;                     ///< Nobody has built or changed anything in it yet.
	uint64_t began = 0;                    ///< The step at which somebody loaded an older save and went another way: from there it is a world of its own. 0: it began as a new world.
};

class GameLoop {
public:
	struct Setup {
		std::string version;               ///< Changes with every commit of the rules.
		std::filesystem::path saves;       ///< The folder. It is made when it is not there.
		std::filesystem::path shelf;       ///< With one folder for each add-on, or empty.
		rv::Parallel parallel;             ///< Used from two threads at the same time while something loads.
		rv::SafeFunction<std::vector<uint8_t>()> picture; ///< A small PNG of the screen for the list of saved games. May be empty.
	};
	explicit GameLoop(Setup setup);
	~GameLoop();                           ///< Waits until everything is written.
	GameLoop(const GameLoop &) = delete;
	GameLoop &operator=(const GameLoop &) = delete;

	/** Playing with others, every command, and all windows about the world. Its `tell`, `fresh` and `keep` belong to this class. */
	Together together;

	/* ---- What the player does. None of them waits. */
	void Start();                          ///< When the program starts: the menu, with the newest saved game behind it. Without one: the first game.
	void Start(NewWorld world);            ///< Without the menu, for tests and other beginnings.
	void Continue();                       ///< The newest saved game. When it lies behind the menu already and nothing has happened in it, there is no second loading.
	void Back();                           ///< From the menu into the game behind it.
	void ToMenu();                         ///< The game goes on behind it only when others play in it.
	void Escape();                         ///< One of those two.
	void New(NewWorld world);
	void Load(const std::string &file);    ///< As in SavedGame::file.
	void Save(const std::string &name = ""); ///< Under a new name of the player: one that is there already is refused, see Over(). Empty: after the company and the day.
	void QuickSave();
	void QuickLoad();
	void Remove(const std::string &file);  ///< Deletes a saved game.
	void Rename(const std::string &file, const std::string &name); ///< Also a way to keep one that the game made by itself.
	void Over(const std::string &file);    ///< Saves in the place of this one, under the same name.
	void Likes(const Taste &taste);        ///< How often it saves by itself. Call it at the start, and after each Act::taste.
	void Cancel();                         ///< Stops making or loading a world, and stops asking to join.
	void Host();                           ///< Lets others in, with the choices of the window Play.
	void Join(const std::string &address);
	void Leave();                          ///< Of somebody else's game: back to the menu, with the own newest game behind it.
	void Quit();                           ///< Saves, and then MayClose() is true. Called again after saving failed: without saving.
	Together::Answer Do(const rv::Command &command); ///< Every command to the world.
	void Update(double seconds);           ///< Each frame. It makes the steps of the world.

	/* ---- What the game asks each frame */
	const rv::World *Now() const { return this->together.Now(); } ///< To draw. Null: nothing yet.
	rv::World *Now() { return this->together.Now(); }
	uint32_t Number() const { return this->number; } ///< Another number is another world: draw everything again.
	bool InMenu() const { return this->menu; }
	bool Steady() const { return !this->job && !this->closing && this->together.Steady(); } ///< See Together::Steady.
	bool Still() const;                    ///< No time passes, because of the menu or because something loads.

	/* ---- The show behind the menu: as long as nobody has begun, a second world goes on there from where the saved game stands. The game of the player never moves. */
	rv::World *Seen() { return this->shown ? this->show->world.get() : this->Now(); } ///< To draw, instead of Now(). Anything else about the game: Now().
	bool Shows() const { return this->shown; }
	bool Turns() const { return this->show && (this->shown ? !this->Wants() : this->Wants() && this->show->over); } ///< Seen() is another one after the next Update.
	/** Called then, with the land that differs. The Number() stays: nearly everything is the same. What Seen() was lives ten seconds longer, for threads that still look at it. */
	rv::SafeFunction<void(const std::vector<int> &tiles)> turned;
	bool may_show = true;
	static constexpr int SHOW_STEPS = 72000; ///< An hour. After that it stands still: nobody looks any more, and the show would only move away from the game.

	enum class Busy : uint8_t { No, Making, Loading, Joining, Leaving, COUNT }; ///< Leaving: the last save is being written.
	struct State {
		Busy busy = Busy::No;
		double done = -1;                  ///< 0 to 1, or below 0: not known.
		std::string text;                  ///< For the screen: "Making the world: rivers".
		bool covers = false;               ///< There is no world to look at meanwhile, or it will be gone in a moment: show the loading screen.
		bool saving = false;               ///< For a small sign in a corner. It never holds anybody up.
	};
	State Is() const;

	struct Message { std::string text; bool good = true; };
	bool Take(Message &out);               ///< The next sentence for the screen. False: there is none.
	bool Take(Ask &out);                   ///< A window that must open now, such as the password of a game. False: none.

	/** What the main menu can offer now. */
	struct Menu {
		bool can_continue = false;         ///< There is a saved game.
		std::string newest;                ///< Its name.
		std::string company;               ///< Of that game, and
		int32_t day = 0;                   ///< its calendar: DateOf(). 0: not known.
		bool at_once = false;              ///< It lies behind the menu already.
		bool can_go_back = false;          ///< A game has begun behind the menu.
		bool can_save = false;             ///< It is the player's own.
		bool guest = false;                ///< "Leave this game" instead of "Save and quit".
	};
	Menu Offers() const;
	Sheet Make(const Ask &ask);           ///< Every window: those of `together`, and the saved games. Also in the menu.
	const std::vector<SavedGame> &Saves() const { return this->saves; } ///< The newest first.
	void Read();                          ///< Looks at their folder again: another part of the program put something there.
	const std::vector<uint8_t> *PictureOf(uint64_t key) const; ///< For a Cell with `picture` in the window Saves: a PNG. Null: none.
	const std::string &From() const { return this->from; } ///< The saved game that the world of now came from. Empty: a new one, or somebody else's.
	bool Touched() const;                  ///< Something has happened in it since it was loaded or saved.
	bool MayClose() const { return this->closing && !this->writing && this->line.empty(); } ///< After Quit: the program can end now.

	Lesson Teaching() const { return this->lesson; } ///< What the world of now is for. None: an ordinary game, or a lesson that was saved and loaded again.

	static uint64_t KeyOf(const std::string &file); ///< Of its row, and of its picture.
	static std::string FileFor(const std::string &name); ///< A name that every computer can write. Empty when nothing is left of it.

	static constexpr int MOST_SLOTS = 10;
	static constexpr const char *AUTOSAVE = "autosave", *QUICK = "quick", *LAST = "last game", *END = ".riverfold";

private:
	/** One world on its way, on a thread of its own. */
	struct Job {
		std::thread thread;
		std::atomic<bool> over = false, stop = false;
		std::atomic<int> done{-1};         ///< Thousandths.
		std::atomic<const char *> step{""};
		Busy kind = Busy::Loading;
		std::vector<std::string> files;    ///< Saved games: the first one that is whole.
		std::string file, problem;         ///< The one that it became, and what was wrong with the first.
		bool first = false;                ///< When none of them is: the first game.
		bool again = false;                ///< The world that was there has gone for it already, because of other add-ons.
		bool begun = false;
		NewWorld fresh;
		std::unique_ptr<rv::World> world;
		std::shared_ptr<const rv::Frozen> frozen; ///< For the show.
		std::vector<uint8_t> book;
		uint8_t company = 1;
	};
	struct Show {
		std::thread thread;
		std::atomic<bool> over = false;
		std::shared_ptr<const rv::Frozen> from;
		std::unique_ptr<rv::World> world;  ///< Null: it did not work, so there is no show.
		~Show() { if (this->thread.joinable()) this->thread.join(); }
	};
	struct Write {
		std::shared_ptr<const rv::Frozen> game;
		std::vector<uint8_t> book, picture;
		bool idle = false;
		uint64_t began = 0, aside_began = 0;
		std::string file, name, world, aside_world;
		std::string aside, aside_name;     ///< What is in the file now belongs to another world and goes here first.
		std::vector<std::string> older;    ///< Those that were put aside before, of that same world.
		uint8_t company = 1;
		bool tell = false;
	};
	struct Writing {
		std::thread thread;
		std::atomic<bool> over = false;
		Write what;
		std::string problem;
		std::vector<SavedGame> found;      ///< All saved games after it, read by the same thread: with many of them, or a virus scanner, that takes longer than a picture may.
		bool listed = false;               ///< It got that far.
		bool stale = false;                ///< Something in the folder changed meanwhile. Only for the thread of the game.
	};

	Setup setup;
	std::vector<SavedGame> saves;
	std::filesystem::file_time_type looked{}; ///< When the folder of saved games had last changed as it was read.
	std::unique_ptr<Job> job;
	std::unique_ptr<Show> show;
	bool shown = false;
	int shown_steps = 0;
	double owed = 0;                       ///< Seconds of the show that are not steps yet.
	std::unique_ptr<Show> last;            ///< What Seen() was, and for how long it stays. Its thread takes it away.
	double last_for = 0;
	std::vector<std::unique_ptr<Job>> dropped; ///< Were cancelled, and still have to notice it.
	std::deque<Write> line;
	std::unique_ptr<Writing> writing;
	std::deque<Message> messages;
	std::deque<Ask> windows;
	std::string from;
	Lesson lesson = Lesson::None;
	std::string world;                     ///< Which world this is. See SavedGame::world.
	bool played = false;                   ///< Somebody gave a command in it, now or before it was saved.
	uint64_t branched = 0;                 ///< See SavedGame::began.
	static constexpr uint64_t SHORTER_BY = 3600; ///< Steps, three minutes: another way that is shorter is not kept by itself, or trying the same thing ten times leaves ten files.
	std::string file_next, name_next;      ///< For the next call of `keep`. Empty: it saves by itself.
	bool tell_next = false, kept = false;
	int slots = 3;                         ///< Of saves by itself.
	int slot = 0;                          ///< Of the last save by itself, from 1.
	uint32_t number = 0;
	uint64_t clean = 0;                    ///< The step at which the world was the same as in `from`.
	bool changed = false;                  ///< A command came after that.
	bool menu = true, begun = false, closing = false, failed = false;
	bool enter = false;                    ///< Out of the menu as soon as the world is there.
	Together::Role was = Together::Role::Nothing;
	bool asked = false, ended = false;     ///< The window for the password, or for what to do after the end, was opened.

	void Tell(std::string text, bool good) { if (!text.empty()) this->messages.push_back({std::move(text), good}); }
	void Open(Window window);
	std::filesystem::path PathOf(const std::string &file) const;
	std::string Called() const;            ///< The usual name for a game of now.
	std::string InUse(const std::string &file) const;
	Sheet MakeSaves(const Ask &ask);
	Sheet MakeLessons(const Ask &ask);     ///< In lessons.cpp.
	Sheet MakeTales(const Ask &ask);       ///< The scenarios to begin: in tales.cpp.
	Button Begins(int32_t id, std::string text, rv::SafeFunction<NewWorld()> world); ///< A button that starts a world of its own.
	bool Known(const std::string &name, const std::string &except = "") const;
	std::string FreeFile(const std::string &name) const;
	void Keep(std::shared_ptr<const rv::Frozen> game, std::vector<uint8_t> book);
	bool SaveAs(const std::string &file, const std::string &name, bool tell);
	bool Own() const { const Together::Role r = this->together.Is(); return r == Together::Role::Alone || r == Together::Role::Open || (r == Together::Role::Joining && this->Now()); }
	std::string NewestFile() const;        ///< Also one that is still being written.
	bool Has(const std::string &file) const;
	void Begin(std::unique_ptr<Job> job, bool enter);
	void Drop();
	bool Wants() const { return this->menu && !this->begun && !this->job && !this->closing && this->together.Is() == Together::Role::Alone; }
	void Play(double seconds);             ///< The show.
	void EndShow() { this->show = nullptr; this->last = nullptr; this->shown = false; } ///< Only when nobody looks at a world any more.
	void Work();                           ///< Lets the threads begin that can, and takes what they have made.
	void Arrived();
	void Newest();
	void Clean(const std::string &file);
	void PutAside(Write &w) const;
};

} // namespace rvui
