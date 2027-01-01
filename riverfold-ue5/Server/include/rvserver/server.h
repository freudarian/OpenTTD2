// Riverfold: a server without a picture: one world that goes on by itself, players who come and go, and an owner who types. See Docs/server.md.
// It knows no screen and no keyboard, so a test can run it: main.cpp brings those.
#pragma once
#include "rvserver/control.h"
#include "rvserver/plan.h"
#include "rvui/console.h"
#include <map>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <list>
#include <mutex>
#include <thread>

namespace rvserver {

/** Passwords as they lie in a file of their own: nobody can turn them back into words. */
struct Keys {
	rv::secret::Lock game, managers, control;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.game, s.managers, s.control); }
};
bool ReadKeys(const std::filesystem::path &folder, Keys &out); ///< False: the file is damaged. Without a file there are no passwords, and that is good.
void OwnFile(const std::filesystem::path &file); ///< Makes this file, if it is not there, so that only its owner can open it.
std::string WriteKeys(const std::filesystem::path &folder, const Keys &keys); ///< Gives what went wrong, or nothing.

bool OwnKey(const std::filesystem::path &folder, rv::secret::Key &out); ///< The lasting key of this server, by which guests know it again. Made once. False: the file cannot be read or written.

/** Chooses a password: "game" to come in, "managers" to look after the game from within, "control" from outside. Empty: none. Gives what is wrong, or nothing. */
std::string SetKey(Keys &keys, const std::string &which, const std::string &password);

/** Writes one saved game after the other, beside the game. */
class Keeper {
public:
	explicit Keeper(rv::Parallel parallel);
	~Keeper();                             ///< Writes what is left.
	void Keep(const std::filesystem::path &file, const std::string &name, std::shared_ptr<const rv::Frozen> game, std::vector<uint8_t> book, bool tell);
	void Wait();                           ///< Until everything is on the disk, and nothing of the old world is held any more.
	struct Done { std::string name, problem; bool tell = false; };
	std::vector<Done> Fresh();
private:
	struct Task { std::filesystem::path file; std::string name; std::shared_ptr<const rv::Frozen> game; std::vector<uint8_t> book; bool tell = false; };
	rv::Parallel parallel;
	std::mutex lock;
	std::condition_variable wake, still;
	std::deque<Task> tasks;
	std::vector<Done> done;
	bool busy = false, stop = false;
	std::thread thread;
	void Run();
};

/** A saved game in the folder. */
struct Saved { std::string file; rv::SaveCard card; std::string problem; };

class Server {
public:
	/** @param folder With "saves", "addons", the keys, and the files with lines. @param version Of the rules: only equal ones can play together. */
	Server(std::filesystem::path folder, Plan plan, std::string version, rv::Parallel parallel);
	~Server();
	Server(const Server &) = delete;
	Server &operator=(const Server &) = delete;

	std::string Begin();                   ///< Opens or makes the world, and the door. Takes a while. Gives what went wrong, or nothing.
	void Update(double seconds);           ///< Sixty times in a second.
	/** What the owner types. @param here At the server itself. Passwords can only be changed there. */
	void Type(const std::string &line, bool here = true);
	bool AsksPassword() const { return !this->asking.empty(); } ///< The next line is a password: do not show it.
	void Stop() { this->stopping = true; } ///< As the command. May not be called from another thread.
	bool Over() const { return this->over; }
	std::string Fresh();                   ///< What it told since the last time: for the screen.

	uint16_t Port() const { return this->wire.Port(); }
	uint16_t ControlPort() const { return this->desk.Port(); }
	const rv::online::Host *Game() const { return this->host.get(); }
	std::vector<Saved> Saves() const;      ///< The newest first.

	struct Word { const char *word, *use, *help; };
	static const std::vector<Word> &Words(); ///< Those of the server itself. The others come from the console of the game.

private:
	std::filesystem::path folder;
	Plan plan;
	Keys keys;
	std::string version;
	rv::Parallel parallel;
	rvui::Console console;
	std::string screen, file;              ///< Not shown yet, and not written yet.
	size_t written = 0;                    ///< Bytes in the file.
	std::list<std::pair<std::thread, std::shared_ptr<std::atomic<bool>>>> works;
	Keeper keeper;
	rv::online::Wire wire;
	uint32_t trying = 0;                   ///< The line on which it looks whether a player could be reached as the next host. 0: none.
	uint8_t tried = 0;                     ///< Who that is.
	std::unique_ptr<rv::online::Beacon> beacon;
	Desk desk;
	std::unique_ptr<rv::online::Host> host;
	struct Goods { std::atomic<bool> ready = false; std::vector<rv::AddOnFile> files; };
	std::shared_ptr<Goods> goods;          ///< Pictures and sounds of the add-ons, while they are being read.
	std::string asking;                    ///< Which password comes next.
	bool stopping = false, over = false;
	bool touched = false;                  ///< Something happened since it was saved.
	uint64_t saved_at = 0;                 ///< The step.
	int slot = 0;
	struct Next { bool fresh = false; std::string file; };
	std::optional<Next> next;              ///< Another world, after what was told has been shown.
	std::string save_file, save_name;      ///< For the next call of on_keep. Empty: by itself.
	std::set<uint8_t> inside;              ///< Who plays.
	double looked = 0;
	std::deque<std::pair<uint8_t, std::string>> orders; ///< Typed by managers in the game, for after the update.
	bool asked = false;                    ///< One of those is being carried out.
	std::map<std::string, std::string> banned; ///< Names by address, of who was banned since the start.
	std::set<std::string> files;           ///< Saved games that managers in the game made,
	int worlds = 0;                        ///< and how often they changed the world, which saves the old one.
	std::optional<std::chrono::steady_clock::time_point> wrote; ///< When they did that last.
	int deep = 0;                          ///< Lines of files that call files.

	void Tell(rvui::Voice voice, const std::string &text);
	void Say(const std::string &text) { this->Tell(rvui::Voice::Answer, text); }
	void Wrong(const std::string &text) { this->Tell(rvui::Voice::Warning, text); }
	std::string Flush();                   ///< Gives what went out.
	void Obey(uint8_t player, const std::string &line);
	std::filesystem::path PathOf(const std::string &file) const;
	std::unique_ptr<rv::World> Load(const std::string &file, std::vector<uint8_t> &book, std::string &problem);
	std::unique_ptr<rv::World> Make(std::string &problem);
	std::string UseWorldAddOns();
	void Open(std::unique_ptr<rv::World> world, const std::vector<uint8_t> &book);
	void Shut(const std::string &text);
	void Change();
	void Keep(std::shared_ptr<const rv::Frozen> game, std::vector<uint8_t> book);
	void Stock();
	rv::online::Aside Aside();
	void RunFile(const char *name, const rv::online::Person *who);
	bool MayWrite(const std::string &file);
	bool Look(const rv::online::Manage &what, const std::string &done);
	const rv::online::Person *PlayerOf(const std::string &word);
	uint8_t CompanyOf(const std::string &word);
	void OpenControl();
	void Password(const std::string &text);
	bool Run(const std::vector<std::string> &words, const std::string &line, bool here); ///< False: this is no word of the server.
};

} // namespace rvserver
