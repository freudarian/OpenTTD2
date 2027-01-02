// Riverfold: the whole of playing together: a game alone, open to others, or at somebody else's. With its windows. See Docs/together.md.
// The game keeps one of these as long as the program runs, and does everything with the world through it. All on the thread of the game.
#pragma once
#include "rv/multiplayer.h"
#include "rv/router.h"
#include "rv/bridge.h"
#include "rv/wire.h"
#include "rvui/board.h"
#include "rvui/sheet.h"
#include "rv/safe.h"
#include <atomic>
#include <filesystem>
#include <list>
#include <thread>

namespace rvui {

class Together {
public:
	/** @param version Changes with every change of the rules, such as the number of the commit. Only equal ones can play together. */
	Together(std::string version, rv::Parallel parallel);
	~Together();
	Together(const Together &) = delete;
	Together &operator=(const Together &) = delete;

	/* ---- The world */
	/** A new or a loaded game. Others can only come in after Open. @param company Which one the player here has. @param book What `keep` gave with this save, or nothing. */
	void Begin(std::unique_ptr<rv::World> world, uint8_t company = 1, const std::vector<uint8_t> &book = {});
	const rv::World *Now() const;          ///< The world to draw, or null. Ask again in each frame.
	rv::World *Now();                      ///< Only to empty World::changed.
	double Between() const;                ///< 0 to 1: the time since the last step, to draw smoothly.
	uint8_t Company() const;               ///< 0: only watches.
	uint8_t Player() const;
	/** Of the player here. In one's own game it is done at once, and the result is good. As a guest it only asks: `sent`, and the result comes with `done`. */
	struct Answer { bool sent = false; uint32_t number = 0; rv::Result result; };
	Answer Do(const rv::Command &command);
	const std::deque<rv::online::Please> &Hoped() const; ///< What a guest has asked and what is still under way: draw it as if it were there.
	/** Each frame, also in a menu, with a pause and without the focus. @param seconds Real ones. It makes the steps of the world. */
	void Update(double seconds);
	/** One's own game, or with the right to look after the game of somebody else. */
	void Pause(bool on);
	void Speed(int per_cent);              ///< 25 to 1000.
	bool Paused() const;
	int Speed() const;
	/** Ends everything: guests go, `keep` gets the own world, and Now() is null. Do it before loading a game with other add-ons, because two worlds with different ones cannot exist together. */
	void End();
	void Save();                           ///< Calls `keep` now, when the world is one's own. Else it does nothing.

	/* ---- What the game wants to hear. All may be empty. */
	rv::SafeFunction<void(const rv::Command &, const rv::Result &, bool mine)> done; ///< After each command, of everybody. Draw result.tiles again.
	rv::SafeFunction<void()> fresh;           ///< Another world: draw everything again.
	rv::SafeFunction<void()> leaving;         ///< The world of now goes in a moment: stop every thread that looks at it, and forget it. `fresh` comes when there is another one, or none.
	rv::SafeFunction<void(uint32_t number, const rv::Result &)> answered; ///< Of a guest: what became of the command with this number from Answer. `done` comes for it too, when the host has not refused it.
	rv::SafeFunction<void(const std::string &addon)> files; ///< All that a host gave for this add-on is on the disk now: load its pictures and sounds, and read the add-ons of Shelf again.
	rv::SafeFunction<void(std::string)> tell; ///< A sentence for the player: why something was refused, that the line broke.
	rv::SafeFunction<void(const rv::online::Chat &)> said; ///< For a line on the screen.
	rv::SafeFunction<void(const std::string &)> server_said; ///< The answer of a server to ToServer. For the console.
	/** A line for the server that this player is on, or the password of its managers. Gives what is wrong, or nothing. See Docs/server.md, "From inside the game". */
	std::string ToServer(const std::string &line, bool password);
	int32_t save_every = 10;               ///< Minutes between saving by itself, at most a day. 0: never.
	rv::SafeFunction<void(std::shared_ptr<const rv::Frozen>, std::vector<uint8_t> book)> keep; ///< Save this, beside the thread of the game. Now and then, and before another world comes.

	/* ---- Others */
	enum class Role : uint8_t { Nothing, Alone, Open, Joining, Guest };
	Role Is() const;
	std::string Differed() const { return this->guest ? this->guest->Report() : std::string(); } ///< Where the world of this guest became different from the host's, for the makers. Empty: never.
	/** Lets others in, with the choices of the window. Gives what went wrong, or nothing.
	 *  @param far Also friends outside this home: the router is asked to let them in. @param guarded Then without a password of the player the game makes one, which stands in the invitation. */
	std::string Open(bool far = false, bool guarded = true);
	std::string OpenToAll();               ///< On the public list, for strangers too. The player has agreed. They come through the relay only, so nobody learns the address of this home.
	std::unique_ptr<rv::online::Bridge> bridge; ///< Given by the game: Epic's relay, for homes whose router lets nobody in. Empty: this build has none. Nothing goes to Epic before the player has said yes (Wishes::relay).
	std::shared_ptr<Board> board;          ///< The same service, when it also keeps the public list. Empty: no public games.
	rv::online::Router::Where pretended;   ///< For a test: another router than the one of this home.
	void Shut();                           ///< The guests go, and the game goes on.
	std::string Invitation() const;        ///< One word for a friend. Empty: this game is not open, or has no address that the friend could reach.
	std::string Join(const std::string &address); ///< An address, or an invitation. Asks to come in. One's own world stays until the other one is there.
	void Leave();                          ///< Of somebody else's game, or stops asking.
	std::string Status() const;            ///< For a line on the screen while joining, or why the game stands still. May be empty.
	bool hold = false;                     ///< The own world stands still, such as behind the main menu. Not while it is open to others.
	bool Steady() const;                   ///< The next Update cannot bring another world, so it may run on another thread while the picture looks at the land.
	bool Ended() const { return this->inside && this->over; } ///< The game of somebody else has ended. Its last world can still be seen.
	bool NeedsPassword() const;            ///< The game that one wants to join asks for its password: open the window Play.
	double Progress() const;               ///< Of loading, 0 to 1. Below 0: nothing loads.
	int Unread() const { return this->unread; } ///< Lines of chat since the window was open.

	/** The folder with one folder for each add-on. Set it before Begin. What a host gives comes in here, after the player has agreed. Empty: nothing is given or taken. */
	std::filesystem::path shelf;
	rv::SafeFunction<void()> show_file;    ///< Shows the folder of player.dat, where the game keeps what Remember() gives, in the file window of the computer. The path itself is never said: the name of the user can stand in it.
	/** Any window: those of playing together, and all others about the world of now. */
	Sheet Make(const Ask &ask);
	/** Name, choices, addresses and the lasting key of this player. The game keeps it in a file of its own: with that key somebody comes back as the same player. */
	std::vector<uint8_t> Remember() const;
	bool Recall(const std::vector<uint8_t> &bytes); ///< False: damaged, and nothing has changed.
	void SeeLacking(bool tell);            ///< Looks again which add-ons of this world are not on the disk. Call it with false when some came or went.

private:
	struct Known { std::string address, name; rv::secret::Key seen{}; std::string word; bool open = false; template <class S, class A> static void Fields(S &s, A &a)
		{
			a(s.address, s.name);
			if (a.version < 4) { uint8_t player = 0; rv::secret::Key ticket{}; a(player, ticket); } // Read and left out.
			a.Since(2, s.seen);
			if (a.version == 3) { uint64_t game = 0; a(game); }
			a.Since(6, s.word);
			a.Since(8, s.open);
		}

		std::string Mark() const { return rv::secret::Same(this->seen, rv::secret::Key{}) ? std::string() : std::string(this->seen.begin(), this->seen.end()); } }; ///< Seen: Wire::MarkOf(), as numbers. Word: the password that came with the invitation. Open: from the public list.
	struct Wishes {
		std::string name = "Player", game = "Riverfold", address;
		int32_t port = rv::online::PORT, most = 8;
		bool open_companies = false;
		std::vector<Known> known;          ///< The last one first.
		rv::secret::Key own = rv::secret::RandomKey(); ///< The lasting key of this computer: guests know it again by this.
		std::vector<uint64_t> agreed;      ///< Games whose next host this player follows without being asked again. The last one first.
		std::vector<uint64_t> found;       ///< Games in which the others may have the address of this player.
		std::string outside;               ///< The address that friends outside this home use. Empty: the one that the router tells, or the one at home.
		std::string word;                  ///< The password that the game makes for friends outside. It stays the same, so that an invitation of yesterday still works.
		bool relay = false;                ///< The player has agreed to use Epic's relay.
		bool met = false;                  ///< This player was in a public game. From then on strangers know the name of this computer at the service, so lines there never show the address of this home again.
		template <class S, class A> static void Fields(S &s, A &a) { a(s.name, s.game, s.address, s.port, s.most, s.open_companies, s.known); a.Since(2, s.own); a.Since(2, s.outside); a.Since(4, s.agreed); a.Since(5, s.found); a.Since(6, s.word); a.Since(7, s.relay); a.Since(8, s.met); }
	};
	struct Work { std::thread thread; std::shared_ptr<std::atomic<bool>> over; };

	std::string version;
	rv::Parallel parallel;
	Wishes wishes;
	std::string password;                  ///< Of the own game. Never kept in a file.
	std::list<Work> works;
	rv::online::Wire wire;
	rv::online::Router router;
	bool far = false;                      ///< The own game is open for friends outside this home.
	bool guarded = false;                  ///< With `wishes.word` as its password.
	struct Locking { rv::secret::Lock lock; std::atomic<bool> over{false}; };
	std::shared_ptr<Locking> locking;      ///< The lock for that password. Making one takes half a second, so it begins when the window is seen.
	std::string called;                    ///< What the player gave to Join(): with a mark and a password, when it was an invitation.
	std::string must;                      ///< The mark for this call.
	double relaying = 0;                   ///< Seconds since the relay was asked to call the host. 0: not. Below 0: so long until the next call.
	double sought = 0;                     ///< Seconds that this call has looked for the host through the relay.
	bool relayed = false;                  ///< The line to the host goes through it.
	double ending = 0;                     ///< Seconds that the relay still goes on after it was switched off, for the last words.
	bool public_game = false;              ///< The own game was opened to everybody: the router is not asked, and who plays here gets no addresses.
	bool listed = false;                   ///< It stands on the public list, or will in a moment.
	rv::online::Notice posted;             ///< What was written there last.
	double posted_at = 0;                  ///< Seconds since then.
	bool browsing = false;                 ///< The player wants to see the public list.
	double browse = 0;                     ///< Seconds until it is asked for again.
	bool strange = false;                  ///< The guest is in a public game, or on the way there.
	Door door;
	std::map<std::string, std::string> barred; ///< Names for the list of banned addresses. They are not kept.
	bool came = false;                     ///< Somebody from outside has reached this computer.
	uint32_t echo = 0;                     ///< A call to the own address on the internet, to see whether it comes back in. 0: not tried.
	bool echoed = false;                   ///< It did. When it does not, that says nothing: many routers cannot do this.
	std::string given;                     ///< The password that came with the invitation.
	std::unique_ptr<rv::online::Beacon> beacon;
	rv::online::Finder finder;
	std::unique_ptr<rv::online::Host> host;
	std::unique_ptr<rv::online::Guest> guest;
	uint32_t line = 0;                     ///< Of the guest.
	std::string address;                   ///< Where the guest is.
	std::string mark;                      ///< Of the host there.
	bool invited = false;                  ///< It was called with an invitation.
	std::string problem;                   ///< Why the last game with somebody else ended.
	bool open = false, inside = false, lost = false, over = false; ///< Over: the player knows that it ended.
	struct Place { std::string name, address, mark; };
	std::vector<Place> places;             ///< Where the game may go on. The first one: where it was.
	size_t turn = 0;                       ///< Which of them is called next.
	bool following = false;                ///< Coming back means: to whoever goes on.
	std::vector<std::string> expected;     ///< Who was here with the host of before, when the player here went on as the next one.
	bool hidden = false;                   ///< They did not get the address of this computer, so they can't come by themselves.
	double opened = 0;                     ///< Seconds since then.
	bool hearing = false;                  ///< A guest who agreed to be found listens, so that the host can try whether a call comes through.
	uint32_t trying = 0;                   ///< The line on which the host looks whether a guest could be reached as the next host. 0: none.
	uint8_t tried = 0;                     ///< Who that is.
	double away = 0, knock = 0;            ///< Seconds since the line broke, while the guest comes back by itself, and until it knocks again. Away 0: it does not.
	std::deque<rv::online::Chat> chat;
	int unread = 0;
	/* Add-ons. */
	struct Loading { std::atomic<bool> over = false; std::vector<rv::AddOnFile> stock; std::vector<std::string> left; std::string addon, problem; };
	std::shared_ptr<Loading> stocking;     ///< What the host can give is being read.
	std::vector<std::shared_ptr<Loading>> storing; ///< Files on their way to the disk.
	std::map<std::string, int> still;      ///< How many files of each add-on are not on the disk yet.
	std::vector<rv::LackingAddOn> lacking; ///< Of the world of now.
	struct Packed { std::vector<uint8_t> bytes, book; uint8_t company = 0; };
	std::optional<Packed> waiting;         ///< The own world, packed, because one with other add-ons may come. It returns when that fails.
	std::set<uint8_t> silent;              ///< Players whose chat is not shown.
	double looking = 0, asked = 1e9;       ///< Seconds: so long the list of games is still wanted, and since the last call.

	rv::online::Aside Aside();
	void Hear(const rv::online::Chat &c);
	void Tell(const std::string &text) { if (this->tell && !text.empty()) this->tell(text); }
	void Arrive();
	std::string ComeBack();
	void MakeRoom();
	void Return();
	void Stock();
	std::vector<uint32_t> Missing(uint64_t &size) const; ///< Of what the host offers.
	void Took(const rv::FileNote &note, std::vector<uint8_t> bytes);
	std::string Take();
	void PartOfAddOns(Sheet &s, const Ask &ask);
	void Remember(const Known &one);
	const rv::online::Party *Who() const;
	bool Rules() const;                    ///< May look after the game.
	std::string Look(const rv::online::Manage &what);
	std::string Follow();                  ///< To the next host, whoever that is. The player has agreed.
	std::string BeFound(bool on);          ///< In this game. On: the player has agreed.
	bool Found() const { return !this->relayed && std::count(this->wishes.found.begin(), this->wishes.found.end(), this->guest->Game()) > 0; }
	std::string Able(const std::vector<rv::online::Heir> &all, uint8_t me) const; ///< The names of those whom the host could reach. Player `me` is "you".
	std::string GoOn();                    ///< As the next host.
	std::string Alone();                   ///< Goes on alone with the world where one was a guest.
	rv::online::Guest *Asking() const { return this->guest.get(); }

	Part PartOfRouter() const;
	void MakeLock();
	bool ByRelay() const;                  ///< Still looking for the host through it, before the first world has come.
	bool Relays() const { return this->bridge && this->wishes.relay; }
	std::string UseRelay(bool on);         ///< The choice of the player.
	void BeginRelay();
	std::string List(bool on);             ///< The own public game: on the list, or off it.
	std::string Meet(const std::string &address); ///< Joins a game from the public list.
	rv::online::Notice Card() const;       ///< What others can read about the own game.
	std::vector<rv::online::Notice> Publics() const; ///< The public list, for the window.
	Part PartOfPublic() const;
	Part PartOfList(const Ask &ask);
	Button AskRelay(int32_t id, const std::string &text, const std::string &tip, bool again);
	void Call(const std::string &must);    ///< The host at `address`.
	bool CallByRelay(const std::string &why); ///< When nobody answered. False: that is not possible, or was tried.
	Sheet MakePlay(const Ask &ask);
	Sheet MakePlayers(const Ask &ask);
	Sheet MakeChat(const Ask &ask);
	Sheet MakeRules(const Ask &ask);
};

} // namespace rvui
