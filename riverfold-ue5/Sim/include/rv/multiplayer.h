// Riverfold: several players in one world. See Docs/multiplayer.md.
// The host puts all commands in order. Everybody carries out the same ones between the same steps, so only commands travel.
// None of this knows a network: the game gives it lines that bring bytes to the other side, complete and in order.
#pragma once
#include "rv/addon_files.h"
#include "rv/save.h"
#include "rv/secret.h"
#include "rv/safe.h"
#include <atomic>
#include <deque>
#include <set>

namespace rv::online {

/* ---------------------------------------------------------------- What everybody knows */

enum class Entry : uint8_t { Open, Password, Invited, COUNT }; ///< Who may join a company. Who was in it before may always come back, and so may who is invited.

struct Person {
	uint8_t id = 0;                        ///< The player of its commands.
	std::string name;
	uint8_t company = 0;                   ///< 0: is watching.
	bool host = false, manager = false;
	bool here = false;                     ///< False: is still loading the world.
	int32_t delay = 0;                     ///< Milliseconds there and back.
	int32_t behind = 0;                    ///< Steps.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.name, s.company, s.host, s.manager, s.here, s.delay, s.behind); }
};

/** How a game is played together. Only the host changes it. */
struct HouseRules {
	std::string name = "Riverfold";
	int32_t most_players = 16;             ///< 1 to 250.
	int32_t most_companies = 8;            ///< 1 to 15.
	bool build_paused = true;              ///< Building is possible while the game is paused.
	int32_t pause_below = 0;               ///< Pauses while fewer people than this play. 1: when nobody is there.
	bool pause_joining = false;            ///< Pauses while somebody loads the world.
	bool open_companies = false;           ///< New companies let everybody in. Otherwise only who is invited, until they choose something else.
	int32_t close_unused = 0;              ///< Months after which a company without players closes. 0: never.
	bool close_empty = false;              ///< Closes a company without players and vehicles after a year.
	int32_t again_in = 0;                  ///< In this year the game begins anew. 0: never.
	int32_t keep_every = 10;               ///< Minutes between saving. 0: never.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.name, s.most_players, s.most_companies, s.build_paused, s.pause_below, s.pause_joining, s.open_companies, s.close_unused, s.close_empty, s.again_in, s.keep_every); }
};

struct Chat {
	enum class To : uint8_t { Everybody, Company, Player, Notice, COUNT } to = To::Everybody; ///< Notice: the game itself tells something.
	uint8_t from = 0, target = 0;          ///< Target: a player.
	std::string name, text;                ///< Who says it.
	bool pointing = false;                 ///< At a place on the map.
	int32_t x = 0, y = 0;                  ///< Millimetres.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.to, s.from, s.target, s.name, s.text, s.pointing, s.x, s.y); }
};

/** Who did what. */
struct Deed {
	uint64_t tick = 0;
	uint8_t player = 0, company = 0;
	std::string name, what;                ///< "Anna", "removes something".
	int32_t x = 0, y = 0;                  ///< Millimetres. Both 0: no place.
	int64_t cost = 0;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.tick, s.player, s.company, s.name, s.what, s.x, s.y, s.cost); }
};
std::string TextOf(const Command &command); ///< What somebody does with it: "builds a road".
bool PlaceOf(const Command &command, int32_t &x, int32_t &y);

/** Looking after a game: for the host, and for who knows the password of the manager. */
struct Manage {
	enum class What : uint8_t { Remove, Ban, LiftBan, OnlyWatch, CloseCompany, Pause, Speed, Save, BeginAgain, Rules, Seat, COUNT } what = What::Pause;
	uint8_t who = 0;                       ///< A player or a company.
	int32_t value = 0;                     ///< Pause: 0 or 1. Speed: per cent, 25 to 1000. Seat: the company that the player works for from now on. Only the host itself may do that.
	std::string text;                      ///< Why, or the address of LiftBan.
	HouseRules rules;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.what, s.who, s.value, s.text, s.rules); }
};

/* ---------------------------------------------------------------- What travels */

struct Steps { uint32_t count = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.count); } };
struct Compare { uint32_t number = 0; uint64_t piece = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.number, s.piece); } }; ///< World::Piece at this moment.
using Event = std::variant<Steps, Command, Compare>;

enum class End : uint8_t { Left, Version, Password, Wait, Full, Banned, Removed, Silent, Slow, Differs, Nonsense, Closed, Lost, World, COUNT }; ///< Lost: the line broke. World: the world could not be loaded.

/* From the host. */
struct Greet { uint32_t magic = 0; std::string version, name; bool password = false; secret::Question question; uint64_t game = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.magic, s.version, s.name, s.password, s.question, s.game); } }; ///< Game: Host::Game().
struct Goodbye { End why = End::Left; std::string text; template <class S, class A> static void Fields(S &s, A &a) { a(s.why, s.text); } };
struct Welcome { uint8_t player = 0; secret::Key reply{}; template <class S, class A> static void Fields(S &s, A &a) { a(s.player, s.reply); } };
struct Copying { uint64_t tick = 0; uint32_t handled = 0; uint64_t goods = 0, evening = 0, go = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.tick, s.handled, s.goods, s.evening, s.go); } }; ///< All events after this belong to the copy that comes. What this guest asked up to number `handled` is in it.
struct Copy { uint64_t size = 0, seal = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.size, s.seal); } };
struct Part { std::vector<uint8_t> bytes; template <class S, class A> static void Fields(S &s, A &a) { a(s.bytes); } };
struct Go { uint64_t number = 0; std::vector<Event> events; template <class S, class A> static void Fields(S &s, A &a) { a(s.number, s.events); } }; ///< Number: one more each time.
struct Resumed { uint32_t handled = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.handled); } }; ///< Instead of Copying: the guest keeps its world, and what it has missed follows. Handled: the last command that arrived.
struct Door { uint8_t company = 0; Entry entry = Entry::Invited; template <class S, class A> static void Fields(S &s, A &a) { a(s.company, s.entry); } };
struct Table { std::vector<Person> people; std::vector<Door> doors; HouseRules rules; bool paused = false; int32_t speed = 100; std::string pause_text; template <class S, class A> static void Fields(S &s, A &a) { a(s.people, s.doors, s.rules, s.paused, s.speed, s.pause_text); } };
struct Ping { uint32_t number = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.number); } };
struct AskAgain { secret::Question question; template <class S, class A> static void Fields(S &s, A &a) { a(s.question); } }; ///< The password of a company, or of the manager.
struct Refused { uint32_t number = 0; std::string text; template <class S, class A> static void Fields(S &s, A &a) { a(s.number, s.text); } }; ///< A command. 0: something else.
struct Deeds { std::vector<Deed> list; template <class S, class A> static void Fields(S &s, A &a) { a(s.list); } };
struct Offers { std::vector<FileNote> files; template <class S, class A> static void Fields(S &s, A &a) { a(s.files); } }; ///< Pictures, sounds and languages of the add-ons, for who wants them. The rules of the add-ons come with the world.
struct FilePart { uint32_t number = 0; std::vector<uint8_t> bytes; template <class S, class A> static void Fields(S &s, A &a) { a(s.number, s.bytes); } }; ///< Number: the place in Offers.
struct OwnerSays { std::string text; template <class S, class A> static void Fields(S &s, A &a) { a(s.text); } }; ///< The answer to an OwnerLine, for this guest only.
/** What somebody needs who goes on with this game when the host stops for good: who worked for which company, and how to know them again. */
struct Heir { uint8_t player = 0, company = 0, founded = 0; std::string name; secret::Key key{}; std::string address; secret::Key mark{}; enum class Way : uint8_t { Untried, Open, Shut, COUNT } way = Way::Untried; template <class S, class A> static void Fields(S &s, A &a) { a(s.player, s.company, s.founded, s.name, s.key, s.address, s.mark, s.way); } }; ///< Address: where the others would find this one as the host, with Wire::Mark(). Empty: not here now, or not to be found. Way: whether the host came through to there.
struct Heirs { std::vector<Heir> list; template <class S, class A> static void Fields(S &s, A &a) { a(s.list); } };
using ToGuest = std::variant<Greet, Goodbye, Welcome, Copying, Copy, Part, Go, Table, Ping, AskAgain, Refused, Deeds, Chat, Offers, FilePart, OwnerSays, Resumed, Heirs>;

/* From a guest. */
struct Enter { std::string version, name; secret::Proof proof; secret::Key key{}; secret::Signature signature{}; uint64_t evening = 0, heard = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.version, s.name, s.proof, s.key, s.signature, s.evening, s.heard); } }; ///< Key: who comes, with a signature under WhoFor(). Evening and heard: of the world that it still has, and the last Go. 0: none. ///< Back: the player that it was before.
struct GotParts { uint32_t count = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.count); } };
struct Ready { template <class S, class A> static void Fields(S &, A &) {} };
struct Please { uint32_t number = 0; Command command; template <class S, class A> static void Fields(S &s, A &a) { a(s.number, s.command); } };
struct Here { uint32_t ping = 0; uint64_t tick = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.ping, s.tick); } };
struct Differs { uint64_t tick = 0; uint32_t number = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.tick, s.number); } };
struct Join { uint8_t company = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.company); } }; ///< 0: only watch.
struct BeManager { template <class S, class A> static void Fields(S &, A &) {} };
struct Answered { secret::Proof proof; template <class S, class A> static void Fields(S &s, A &a) { a(s.proof); } }; ///< To AskAgain.
struct SetDoor { Entry entry = Entry::Invited; secret::Lock lock; template <class S, class A> static void Fields(S &s, A &a) { a(s.entry, s.lock); } };
struct Invite { uint8_t player = 0; bool on = true; template <class S, class A> static void Fields(S &s, A &a) { a(s.player, s.on); } };
struct Rename { std::string name; template <class S, class A> static void Fields(S &s, A &a) { a(s.name); } };
struct Fetch { std::vector<uint32_t> files; template <class S, class A> static void Fields(S &s, A &a) { a(s.files); } }; ///< Places in Offers. Each one only once in a visit.
struct GotFiles { uint32_t count = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.count); } }; ///< Parts of files, all together.
struct OwnerLine { std::string text; template <class S, class A> static void Fields(S &s, A &a) { a(s.text); } }; ///< Typed by who looks after the game, for a server that takes such lines.
struct BeFound { uint16_t port = 0; secret::Key mark{}; template <class S, class A> static void Fields(S &s, A &a) { a(s.port, s.mark); } }; ///< This player has agreed that the others get the address, to come there when the host stops. Port 0: not, or no longer.
using ToHost = std::variant<Enter, Goodbye, GotParts, Ready, Please, Here, Differs, Join, BeManager, Answered, SetDoor, Invite, Rename, Chat, Manage, Fetch, GotFiles, OwnerLine, BeFound>;

/** What a proof is for, with the line that it goes over. Somebody between the two ends has two other lines, so what they overhear opens nothing. */
/** Each player has another key in each game, made of the lasting one of their computer: nobody can see that it is the same player, and nothing needs to be kept. */
inline secret::Key KeyFor(const secret::Key &own, uint64_t game) { return secret::Hmac(own.data(), own.size(), "game " + std::to_string(game)); }
inline std::string Bound(std::string what, const secret::Key &bond) { return secret::Same(bond, secret::Key{}) ? what : what + " " + secret::TextOf(bond); }
/** What a player signs. Only good for this question on this line: somebody in between, or another host, can do nothing with it. */
inline std::string WhoFor(const secret::Key &once, const secret::Key &bond) { return Bound("player " + secret::TextOf(once), bond); }
constexpr uint32_t MAGIC = 0x52564631;     ///< Another program that answers is noticed at once.
constexpr uint32_t PART = 32 * 1024;       ///< Bytes of the world in one message.
constexpr size_t MOST_FROM_STRANGER = 2 * 1024, MOST_FROM_GUEST = 64 * 1024, MOST_FROM_HOST = 4 * 1024 * 1024; ///< Bytes in one message.
constexpr uint32_t LONGEST_LIST = 400;    ///< Of things in a list, or bytes in a text, from a guest.
constexpr int32_t COMPARE_EVERY = 10;      ///< Steps.

template <class M> std::vector<uint8_t> Packed(const M &message)
{
	Saver s;
	s.Whole(0, 4);
	s(message);
	const uint32_t size = uint32_t(s.bytes.size() - 4);
	for (int i = 0; i < 4; i++) s.bytes[size_t(i)] = uint8_t(size >> (8 * i));
	return std::move(s.bytes);
}

/** Cuts what arrives into messages, however it was cut on the way. */
class Inbox {
public:
	size_t most = MOST_FROM_STRANGER;
	bool Add(const uint8_t *bytes, size_t count); ///< False: a message is too large.
	bool Next(std::vector<uint8_t> &message);     ///< False: nothing whole has arrived.
private:
	std::vector<uint8_t> bytes;
	size_t at = 0;
	bool TooLarge() const;
};

/** Runs work that takes long, so that the game goes on. As standard at once. The game must finish what it was given before it ends. */
using Aside = SafeFunction<void(SafeFunction<void()> work)>;

/* ---------------------------------------------------------------- What host and guests share */

class Party {
public:
	Party(std::string version, Parallel parallel, Aside aside);
	virtual ~Party() = default;

	std::string version;                   ///< Of the game. All must have the same one.
	/** After each command, on the thread of Update. @param number Of Do() when it was one's own command, or else 0. */
	SafeFunction<void(const Command &, const Result &, uint32_t number)> on_done;
	SafeFunction<void(const Chat &)> on_chat;
	SafeFunction<void()> on_new_world;    ///< Another world: draw everything again.
	SafeFunction<void()> on_old_world;    ///< The world goes in a moment: let go of everything that looks at it. Also when the host or the guest itself goes.

	uint8_t Me() const { return this->me; }
	uint8_t Company() const { const Person *p = this->Find(this->me); return p ? p->company : 0; }
	const std::vector<Person> &People() const { return this->table.people; }
	const Table &Room() const { return this->table; } ///< Rules, speed, pause, and who may join which company.
	const Person *Find(uint8_t player) const { for (const Person &p : this->table.people) if (p.id == player) return &p; return nullptr; }
	const std::deque<Deed> &History() const { return this->deeds; } ///< The newest at the back. Guests only get those of their own company.
	void Mute(uint8_t player, bool on) { if (on) this->muted.insert(player); else this->muted.erase(player); }
	double Between() const { return this->due < 0 ? 0 : this->due > 1 ? 1 : this->due; } ///< Where the time is between the last step and the next one, to draw smoothly.

protected:
	Parallel parallel;
	Aside aside;
	uint8_t me = 0;
	Table table;
	std::deque<Deed> deeds;
	std::set<uint8_t> muted;
	double due = 0;                        ///< Steps that must still be made.

	void Hear(const Chat &chat);
	void Note(const World &world, const Command &command, const Result &result);
};

/* ---------------------------------------------------------------- The host */

class Host : public Party {
public:
	/** What the game gives. A line is a number that the game chooses for a connection. */
	struct Wires {
		SafeFunction<void(uint32_t line, std::vector<uint8_t> bytes)> send; ///< Keeps the order, and may never wait.
		SafeFunction<void(uint32_t line)> close;                            ///< After what was sent before has arrived, or a few seconds later.
	};
	/** @param name Of the player at this computer. Empty: nobody plays here. Then on_chat still tells what everybody may hear. */
	Host(std::unique_ptr<World> world, std::string version, std::string name, Wires wires, Parallel parallel, Aside aside = {});
	~Host() override { if (this->world && this->on_old_world) this->on_old_world(); }

	/* The network tells. All on the thread of the game. */
	/** @param bond Wire::Bond() of this line: a password then only opens on the line that it was given for. */
	void Connected(uint32_t line, std::string address, const secret::Key &bond = {}); ///< The address is used to slow down who tries passwords, and to ban.
	void Received(uint32_t line, const uint8_t *bytes, size_t count);
	void Gone(uint32_t line);

	/** Each frame. @param seconds Since the last time. */
	void Update(double seconds);
	const World &Now() const { return *this->world; }
	World &Now() { return *this->world; }                 ///< Only to empty World::changed.
	Result Do(Command command);                           ///< Of the player at this computer. Happens at once.
	void Say(Chat chat);
	bool Look(const Manage &what, std::string *problem = nullptr); ///< Removing, pausing, rules and so on.
	void Password(const std::string &text, uint32_t rounds = secret::ROUNDS);        ///< Of the game. Empty: none. Takes a part of a second.
	void Password(const secret::Lock &made) { this->lock = made; } ///< The same, when it was made before, beside the game.
	void ManagerPassword(const std::string &text, uint32_t rounds = secret::ROUNDS); ///< For looking after the game from another program. Empty: not possible.
	void Join(uint8_t company);                           ///< The player here joins a company, or watches (0).
	void SetDoor(Entry entry, const std::string &password = {}, uint32_t rounds = secret::ROUNDS); ///< Of one's own company.
	void Invite(uint8_t player, bool on);
	void Change(std::unique_ptr<World> world, const std::vector<uint8_t> &book = {}); ///< Another world. Everybody gets it.
	void Close(const std::string &text = {});             ///< Ends the game for all guests.
	void Give(std::vector<AddOnFile> files);              ///< From StockOf(): guests may ask for these. After Change() it must be done again.

	/** Players, their keys, doors, passwords (not readable) and bans. Save it beside the world, not inside: a saved game may be given away. */
	std::vector<uint8_t> Book() const;
	/** Of somebody who goes on with the game of another host. That player is number 1 now, as at every host. */
	static std::vector<uint8_t> BookOf(const Heirs &heirs, uint8_t me, const HouseRules &rules, uint64_t game);
	uint64_t Game() const { return this->book.game; }    ///< Stays the same on all evenings, also when somebody else goes on with it.
	void Own(const secret::Key &own) { if (this->me) this->book.accounts[this->me].key = secret::SignerOf(KeyFor(own, this->book.game)); } ///< The lasting key of this computer: with it the player here comes back when somebody else goes on with this game.
	bool Recall(const std::vector<uint8_t> &book);       ///< Before anybody comes. False: damaged, nothing changed.
	std::set<std::string> Banned() const { return this->book.banned; }
	size_t Guests() const;                                ///< That have been let in.
	std::string AddressOf(uint8_t player) const;          ///< Where a guest calls from. Empty: this player is not here.
	/** The passwords of the game and of its managers, as they lie in a file. Not Closed(): none. */
	void Locks(const secret::Lock &game, const secret::Lock &managers); ///< Another one for managers: nobody is a manager any more.
	/** Lines of guests with the password of the manager. Without it they are refused. It comes in the middle of Received(): keep the line, and do it after Update(). */
	SafeFunction<void(uint8_t player, const std::string &line)> on_line;
	void Answer(uint8_t player, const std::string &text); ///< To such a line. In lines.
	SafeFunction<void(const std::string &)> on_note;      ///< Only for who runs the host: who became a manager, and who tried.

	Heirs Leaves() const;                                 ///< Everybody of this game, and where who agreed to it would be found as the next host.
	void Tried(uint8_t player, bool open);                ///< The game has called there, to see who could go on when this host stops.
	bool introduces = true;                               ///< Players who agreed to be found get each other's address, for when this host stops.
	SafeFunction<void(std::shared_ptr<const Frozen>, std::vector<uint8_t> book)> on_keep; ///< Time to save.
	SafeFunction<std::unique_ptr<World>()> make_again;   ///< For HouseRules::again_in and Manage::BeginAgain. Runs aside.

private:
	static constexpr uint32_t BOOK = 1002; ///< Form of the book. Another one is not read.
	struct Account {
		std::string name;
		secret::Key key{};                 ///< The open half. All 0: nobody can come back as this one.
		uint8_t company = 0;
		uint64_t seen = 0;                 ///< Goes up with each visit. Who was away longest makes room.
		uint8_t founded = 0;               ///< The company that this player started, as long as it is there.
		template <class S, class A> static void Fields(S &s, A &a) { a(s.name, s.key, s.company, s.seen, s.founded); }
	};
	struct Gate {
		Entry entry = Entry::Invited;
		secret::Lock lock;
		std::set<uint8_t> invited;
		int32_t played = 0;                ///< The last day on which somebody played for it.
		template <class S, class A> static void Fields(S &s, A &a) { std::vector<uint8_t> list(s.invited.begin(), s.invited.end()); a(s.entry, s.lock, list, s.played); if constexpr (!std::is_const_v<S>) s.invited = {list.begin(), list.end()}; }
	};
	struct Records {
		std::map<uint8_t, Account> accounts;
		std::map<uint8_t, Gate> gates;     ///< Of companies.
		std::set<std::string> banned;      ///< Addresses.
		HouseRules rules;
		uint64_t visits = 0, game = secret::RandomNumber();
		template <class S, class A> static void Fields(S &s, A &a) { std::vector<std::string> list(s.banned.begin(), s.banned.end()); a(s.accounts, s.gates, list, s.rules, s.visits, s.game); if constexpr (!std::is_const_v<S>) s.banned = {list.begin(), list.end()}; }
	};
	/** Lets something happen a number of times in a second, and more in a rush. */
	struct Tap {
		double full, each, left;
		Tap(double full, double each) : full(full), each(each), left(full) {}
		bool Take(double amount) { if (this->left < amount) return false; this->left -= amount; return true; }
		void Fill(double seconds) { this->left = std::min(this->full, this->left + this->each * seconds); }
	};
	struct Job { std::atomic<bool> done = false; std::shared_ptr<const std::vector<uint8_t>> bytes; uint64_t seal = 0; std::unique_ptr<World> world; };
	enum class Stage : uint8_t { Stranger, Waiting, Copying, Loading, Playing };
	struct Visitor {
		uint32_t line = 0;
		std::string address;
		secret::Key bond{}, mark{};
		uint16_t port = 0;                 ///< With the mark: how this one would be found as the host. 0: not at all.
		Heir::Way way = Heir::Way::Untried; ///< Whether a call to there came through.
		Stage stage = Stage::Stranger;
		uint8_t player = 0;
		Inbox inbox;
		secret::Question question;         ///< The last one that was asked.
		uint8_t asked = 0;                 ///< What for: a company, or MANAGER.
		bool asking = false;
		bool manager = false;
		bool over = false;                 ///< Goes away as soon as nobody looks at it.
		uint32_t handled = 0;              ///< The last command that was carried out or refused.
		std::deque<Refused> refused;       ///< The last ones: a line can break before they arrive.
		uint64_t heirs = 0;                ///< Seal of the Heirs that it has.
		std::shared_ptr<const std::vector<uint8_t>> copy;
		uint32_t sent = 0, got = 0;        ///< Parts.
		double got_at = 0;                 ///< A large world over a slow line may take long, as long as it goes on.
		std::deque<Please> queue;
		std::set<uint32_t> fetched;        ///< Files that it has asked for.
		std::deque<uint32_t> wants;        ///< Those that are not sent yet.
		uint32_t file_at = 0;              ///< Bytes of the first of them.
		uint32_t files_sent = 0, files_got = 0; ///< Parts.
		Tap files{1e6, 1e6};               ///< Bytes. The game itself goes first.
		double since = 0;                  ///< This stage began.
		double heard = 0;                  ///< The last sign of life.
		double slow_since = -1;            ///< Far behind, and since then no nearer.
		int32_t nearest = 0;               ///< Steps behind at that moment.
		uint32_t ping = 0, answered = 0;
		double ping_at = 0;
		int32_t delay = 0;
		uint64_t tick = 0;                 ///< So far it is.
		int32_t behind = 0;                ///< Steps, when it answered last.
		std::deque<double> differed;
		Tap messages{400, 100}, bytes{2e6, 3e5}, chats{6, 0.7}, lines{10, 2}, time{0.5, 0.25}; ///< Time: seconds of work that its commands may cost.
	};
	struct Past { uint32_t handled = 0; std::deque<Refused> refused; };
	struct Said { uint64_t number = 0; double at = 0; std::vector<uint8_t> bytes; };
	struct Tries { int count = 0; double until = 0; };
	static constexpr uint8_t MANAGER = 255;

	std::unique_ptr<World> world;
	Wires wires;
	std::map<uint32_t, Visitor> guests;
	std::map<std::string, Tries> tries;
	Records book;
	secret::Lock lock, manager_lock;
	double now = 0;                        ///< Seconds since the start.
	double sent_at = 0, table_at = 0, kept_at = 0;
	int32_t month = -1;
	bool table_changed = true;
	bool paused = false;                   ///< By the host.
	int32_t speed = 100;
	std::vector<Event> events;             ///< Not sent yet.
	/* The last minutes, for who comes back after a broken line. */
	uint64_t evening = secret::RandomNumber(), go = 0; ///< Another evening: numbers of before mean nothing. Go: number of the last one.
	std::deque<Said> log;                  ///< Without gaps, up to `go`.
	size_t log_size = 0;
	double left_at = -1e9;                 ///< Somebody who played went away.
	std::map<uint8_t, Past> pasts;         ///< Of who went away.
	std::vector<AddOnFile> stock;
	uint32_t compared = 0;
	uint32_t turn = 0;                     ///< Who may go first.
	std::shared_ptr<Job> copying, making;

	void Send(const Visitor &g, const ToGuest &message);
	void Dismiss(Visitor &g, End why, const std::string &text = {}, const std::string &notice = {});
	void Sweep();
	void Tell(const std::string &text, uint8_t company = 0); ///< A notice for everybody, or for one company.
	void Refuse(Visitor &g, uint32_t number, const std::string &text);
	void On(Visitor &g, Enter &m);
	bool Resume(Visitor &g, const Enter &m);
	void IsIn(Visitor &g);
	void On(Visitor &g, Goodbye &m);
	void On(Visitor &g, GotParts &m);
	void On(Visitor &g, Ready &m);
	void On(Visitor &g, Please &m);
	void On(Visitor &g, Here &m);
	void On(Visitor &g, Differs &m);
	void On(Visitor &g, online::Join &m);
	void On(Visitor &g, BeManager &m);
	void On(Visitor &g, Answered &m);
	void On(Visitor &g, online::SetDoor &m);
	void On(Visitor &g, online::Invite &m);
	void On(Visitor &g, Rename &m);
	void On(Visitor &g, Chat &m);
	void On(Visitor &g, Manage &m);
	void On(Visitor &g, Fetch &m);
	void On(Visitor &g, GotFiles &m);
	void On(Visitor &g, OwnerLine &m);
	void On(Visitor &g, online::BeFound &m) { g.port = m.port; g.mark = m.mark; g.way = Heir::Way::Untried; }
	void ServeFiles();
	Offers Offered() const;
	std::string WhyNot(const Command &command, uint8_t player, bool host) const;
	Result Carry(const Command &command);
	void RunQueues();
	void OneStep();
	void Flush();
	void Refresh();
	void Seat(uint8_t player, uint8_t company);
	void Hands();
	uint8_t CompanyOf(uint8_t player) const { auto a = this->book.accounts.find(player); return a == this->book.accounts.end() ? 0 : a->second.company; }
	void Deliver(Chat chat);
	void MoveOn(Visitor &g, Stage stage) { g.stage = stage; g.since = this->now; this->table_changed = true; }
	void SeeCompanies();
	void MonthOfCompanies();
	void ServeCopies();
	std::string PauseText() const;
	void Keep();
	int TriedToo(const std::string &address);             ///< Seconds that this address still has to wait.
	void WrongPassword(const std::string &address);
};

/* ---------------------------------------------------------------- A guest */

class Guest : public Party {
public:
	enum class State : uint8_t { Connecting, NeedsPassword, Entering, Waiting, Loading, CatchingUp, Playing, Ended };
	/** @param own The lasting key of this computer. With the same one somebody comes back as the same player. @param least Fewer rounds for a password are refused: a false host could ask for few to guess the password from the answer. */
	Guest(std::string version, std::string name, SafeFunction<void(std::vector<uint8_t>)> send, Parallel parallel, Aside aside = {}, const secret::Key &own = secret::RandomKey(), uint32_t least = secret::ROUNDS);
	~Guest() override { this->Give(); }
	std::unique_ptr<World> Give() { if (this->world && this->on_old_world) this->on_old_world(); return std::move(this->world); } ///< For who goes on with it alone. This guest is of no use afterwards.

	void Bond(const secret::Key &key) { this->bond = key; } ///< Wire::Bond() of this line, when it is there and before anything is received.
	void Received(const uint8_t *bytes, size_t count);
	void Gone();                                          ///< The line broke. Again(), or another Guest with the same key, comes back.
	void Again(bool same = false);                        ///< After Gone, on a new line that `send` leads to: knocks as the same player. The world of before can be seen until the next one is there. Same: only if it is still the same game.
	/** Each frame. @param seconds Since the last time. @param work Seconds that steps may take now, for catching up. */
	void Update(double seconds, double work = 0.012);

	State Stands() const { return this->state; }
	double Progress() const { return this->progress; }    ///< Of Loading, 0 to 1.
	std::string Text() const;                             ///< What is happening, or why it ended, for the player.
	End Why() const { return this->why; }
	const World *Now() const { return this->world.get(); } ///< Null until the world is there. on_new_world tells when there is another one.
	World *Now() { return this->world.get(); }            ///< Only to empty World::changed.
	const secret::Key &Own() const { return this->own; }
	/** The others may know the address of this player, to come here when the host stops. Only call it with a port when the player has agreed. @param port Where this one would be the host. 0: not, or no longer. @param mark Wire::Mark(). */
	void BeFound(uint16_t port, const secret::Key &mark);
	uint16_t FoundAt() const { return this->found.port; }
	const std::vector<Heir> &Others() const { return this->heirs.list; } ///< Everybody of this game, also who is not here now.
	const std::string &Password() const { return this->password; } ///< Of the game, as the player gave it.
	uint64_t Game() const { return this->game; }         ///< Host::Game(), once the host has greeted.
	double Silent() const { return this->silent; }       ///< Seconds since the last sign of the host.
	std::vector<uint8_t> Book() const { return Host::BookOf(this->heirs, this->me, this->table.rules, this->game); } ///< For who goes on with this world.

	void Password(const std::string &text);               ///< When NeedsPassword, or before.
	/** Asks the host to do it. Until on_done or on_refused comes, it stands in Hoped(): draw it as if it were there already. */
	uint32_t Do(Command command);
	const std::deque<Please> &Hoped() const { return this->hoped; }
	SafeFunction<void(uint32_t number, const std::string &why)> on_refused; ///< Number 0: not a command, but for instance a company that cannot be joined.
	void Say(Chat chat);
	void Join(uint8_t company, const std::string &password = {}); ///< 0: only watch. For a company of one's own: Do(StartCompany).
	void SetDoor(Entry entry, const std::string &password = {}, uint32_t rounds = secret::ROUNDS);
	void Invite(uint8_t player, bool on);
	void Rename(const std::string &name);
	void Manager(const std::string &password);            ///< Asks for the rights to look after the game.
	void Look(const Manage &what);
	void Order(const std::string &line);                  ///< For a server that takes typed lines, and only after Manager().
	SafeFunction<void(const std::string &)> on_answer;    ///< What it says to that.
	void Leave();
	/** The world that comes has other add-ons than the one that is here, and two such worlds cannot exist together. The guest gives up its own one, and the game must do that too, now. */
	SafeFunction<void()> on_room;
	/* Files of add-ons. */
	const std::vector<FileNote> &Offered() const { return this->offers; }
	SafeFunction<void()> on_offers;
	void Fetch(const std::vector<uint32_t> &numbers);     ///< Places in Offered(). Only when the player wants it.
	double Fetched() const { return this->fetch_size ? double(this->fetch_got) / double(this->fetch_size) : -1; } ///< 0 to 1. Below 0: nothing is coming.
	SafeFunction<void(const FileNote &, std::vector<uint8_t> bytes)> on_file; ///< Not checked yet: give it to PutFile().
	std::string Report() const { return this->report; }   ///< For the makers, when worlds differed.

private:
	struct Job { std::atomic<bool> done = false; std::atomic<double> progress = 0; std::unique_ptr<World> world; std::string problem; ToHost answer; secret::Key reply{}; };

	SafeFunction<void(std::vector<uint8_t>)> send;
	std::string name, password, second;    ///< Second: of the company or the manager.
	std::string purpose;                   ///< Of the second one.
	secret::Key own;
	uint32_t least;
	State state = State::Connecting;
	int arrived = 0;                       ///< The whole copy of a world is here: load it in the next update.
	End why = End::Left;
	std::string text, report;
	double progress = 0;
	Inbox inbox;
	std::unique_ptr<World> world;
	std::deque<Event> events;
	uint64_t known = 0;                    ///< Steps that wait in the events.
	std::deque<Please> hoped;
	struct Other { uint64_t tick; uint8_t player; int32_t x, y; };
	std::deque<Other> others;              ///< What other people did in the last seconds.
	uint32_t number = 0;
	bool copying = false;                  ///< The events belong to a world that is still on its way.
	bool lost = false;                     ///< This world stands still, because another one is coming, or the rest of this one.
	bool resume = false;                   ///< After a broken line: this world is good, and only misses what came later.
	bool same = false;                     ///< Another game is not what it looks for.
	bool gap = false;                      ///< Nobody knows yet what became of the commands of before the line broke.
	uint64_t evening = 0, go = 0, game = 0; ///< Of this world, and the last Go.
	Heirs heirs;
	online::BeFound found;
	std::vector<uint8_t> bytes;
	online::Copy copy;
	uint32_t parts = 0;
	uint64_t goods = 0;                    ///< Catalog::digest of the world that comes.
	std::vector<FileNote> offers;
	std::deque<uint32_t> fetching;
	std::vector<uint8_t> file;             ///< The first of them, as far as it is.
	uint32_t file_parts = 0;
	uint64_t fetch_size = 0, fetch_got = 0; ///< Bytes.
	std::shared_ptr<Job> loading;
	std::vector<std::shared_ptr<Job>> jobs; ///< Work on passwords.
	secret::Question question;
	secret::Key bond{};
	secret::Key expected{};                ///< The host must show that it knows the password too.
	double silent = 0;
	uint64_t spare = UINT64_MAX;           ///< The fewest steps that waited in this while: so much later than needed everything is.
	double spared = 0;                     ///< How long this while has lasted.
	bool hurry = false;

	void Send(const ToHost &message) { this->send(Packed(message)); }
	void Finish(End why, const std::string &text);
	void Take(ToGuest &message);
	void Enter();
	void Load();
	void RunEvent();
};

} // namespace rv::online
