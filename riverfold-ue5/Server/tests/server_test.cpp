// Riverfold: the server without a picture, with real connections on this computer. server_test PART, without a part: all of them.
#include "../../Sim/tests/common.h"
#include "rvserver/server.h"
#include "rvui/loop.h"
#include "rvui/typed.h"
#include <fstream>

namespace rvserver {
namespace on = rv::online;
namespace fs = std::filesystem;

static const char *VERSION = "rules of the test";
static fs::path Folder(const char *name)
{
	const fs::path f = fs::temp_directory_path() / ("rv_server_test_" + std::to_string(uint64_t(std::chrono::steady_clock::now().time_since_epoch().count())) + "_" + name);
	fs::create_directories(f / "addons");
	return f;
}
static void Write(const fs::path &file, const std::string &text) { std::ofstream(file, std::ios::binary) << text; }
static std::string Read(const fs::path &file) { std::ifstream in(file, std::ios::binary); return std::string((std::istreambuf_iterator<char>(in)), {}); }
static bool Has(const std::string &all, const std::string &part) { return all.find(part) != std::string::npos; }
static Plan Small()
{
	Plan p;
	p.name = "Test"; p.port = 0; p.control_port = 0; p.home = false; p.world = 7;
	p.shelf.map.width = p.shelf.map.depth = 2;
	return p;
}

/** Somebody who plays, in a program of their own as far as the server can see. */
struct Player {
	on::Wire wire;
	uint32_t line = 0;
	std::unique_ptr<on::Guest> guest;
	std::string heard, answers;
	Player(uint16_t port, const std::string &name, const std::string &password = {}, const secret::Key &own = secret::RandomKey())
	{
		this->line = this->wire.Dial("127.0.0.1:" + std::to_string(port));
		this->guest = std::make_unique<on::Guest>(VERSION, name, [this](std::vector<uint8_t> b) { this->wire.Send(this->line, std::move(b)); }, Threads, on::Aside(), own);
		if (!password.empty()) this->guest->Password(password);
		this->guest->on_answer = [this](const std::string &t) { this->answers += t + "\n"; };
		this->guest->on_refused = [this](uint32_t, const std::string &t) { this->answers += t + "\n"; };
		this->guest->on_chat = [this](const on::Chat &c) { this->heard += c.name + ": " + c.text + "\n"; };
	}
	void Update(double seconds)
	{
		this->wire.Poll({[this](uint32_t l, std::string) { this->guest->Bond(this->wire.Bond(l)); }, [this](uint32_t, const uint8_t *b, size_t n) { this->guest->Received(b, n); }, [this](uint32_t, std::string) { this->guest->Gone(); }});
		this->guest->Update(seconds);
	}
	bool In() const { return this->guest->Stands() == on::Guest::State::Playing; }
	bool Out() const { return this->guest->Stands() == on::Guest::State::Ended; }
	uint8_t Company() const { for (const on::Person &p : this->guest->People()) if (p.id == this->guest->Me()) return p.company; return 0; }
};

struct Evening {
	std::unique_ptr<Server> server;
	std::vector<std::unique_ptr<Player>> players;
	std::vector<std::unique_ptr<Remote>> remotes;
	std::string told;
	explicit Evening(const fs::path &folder, const Plan &plan) : server(std::make_unique<Server>(folder, plan, VERSION, Threads)) {}
	std::string Begin() { const std::string no = this->server->Begin(); this->told += this->server->Fresh(); return no; }
	void Step()
	{
		if (!this->server->Over()) this->server->Update(0.016);
		this->told += this->server->Fresh();
		for (auto &p : this->players) p->Update(0.016);
		for (auto &r : this->remotes) r->Update();
		std::this_thread::sleep_for(std::chrono::milliseconds(2));
	}
	bool Until(const std::function<bool()> &good, double seconds = 20) { for (const double end = Now() + seconds * 1000; Now() < end;) { this->Step(); if (good()) return true; } return false; }
	void For(int steps) { for (int i = 0; i < steps; i++) this->Step(); }
	/** Gives what it answered. */
	std::string Type(const std::string &line) { this->told.clear(); this->server->Type(line); this->For(3); return this->told; }
	Player &Add(const std::string &name, const std::string &password = {}, const secret::Key &own = secret::RandomKey()) { this->players.push_back(std::make_unique<Player>(this->server->Port(), name, password, own)); return *this->players.back(); }
	Remote &Call(uint16_t port) { this->remotes.push_back(std::make_unique<Remote>("127.0.0.1:" + std::to_string(port))); return *this->remotes.back(); }
	void Stop() { this->server->Stop(); Check(this->Until([&] { return this->server->Over(); }), "the server stops"); }
};

static void PlanFile()
{
	Plan p;
	Check(ReadPlan(FirstPlan(), p).empty(), "the first file is good: " + ReadPlan(FirstPlan(), p));
	const std::string all = AllSettings(p);
	Plan q;
	const std::string no = ReadPlan(all, q);
	Check(no.empty(), "all settings can be read again: " + no);
	Check(AllSettings(q) == all, "and say the same");
	/* Every value of every setting goes there and back. */
	int many = 0, wrong = 0;
	rvui::Shelf shelf = p.shelf;
	for (const rvui::Typed &t : rvui::TypedOf(shelf)) {
		many++;
		const std::string bad = rvui::SetTyped(shelf, t.name, t.value);
		if (!bad.empty()) { wrong++; std::printf("  %s = %s: %s\n", t.name.c_str(), t.value.c_str(), bad.c_str()); }
	}
	Check(!wrong, "each setting takes the text that it shows", many);
	/* None is called like a choice of the server. */
	for (const char *own : {"Name", "Port", "Players", "Companies", "Found at home", "Players find each other", "Pause when empty", "Save every", "Keep", "Again in", "Open", "World", "Add-ons", "Control", "Control port", "Control from everywhere", "Commands in the game", "Log"})
		for (const rvui::Typed &t : rvui::TypedOf(shelf)) if (rvui::Lower(t.name) == rvui::Lower(own)) Check(false, std::string("two things are called ") + own);
	for (const auto &[text, part] : std::vector<std::pair<std::string, std::string>>{
		{"Name = A\nPort = 70000\n", "2"}, {"Name = A\n\nnonsense\n", "3"}, {"Nose = 5\n", "1"}, {"Climate = Hot\n", "1"}, {"Players = many\n", "1"}, {"Control = perhaps\n", "1"}, {"Save every = -5\n", "1"}}) {
		Plan r;
		r.name = "before";
		const std::string why = ReadPlan(text, r);
		Check(Has(why, part) && r.name == "before", "wrong: " + why);
	}
	Plan r;
	Check(ReadPlan("\xEF\xBB\xBF# from Windows\r\nNAME=Evening = lines\r\nplayers = 5\r\nClimate = North, with snow\r\nControl = Yes\r\nAdd-ons = boats, more trees\r\n", r).empty() && r.name == "Evening = lines" && r.players == 5 && r.control && r.addons.size() == 2 && r.addons[1] == "more trees", "a file from Windows, in capitals");
}

static void Sealing()
{
	secret::Key k{};
	k[3] = 9;
	Seal a(k, "to"), b(k, "to"), other(k, "from");
	std::string text;
	const auto one = a.Close("first"), two = a.Close("second"), three = a.Close(std::string(5000, 'x'));
	Check(!other.Open(one, text), "the other way has other keys");
	Check(b.Open(one, text) && text == "first", "what is sealed opens");
	{ Seal c = b; Check(!c.Open(one, text), "not twice"); }
	{ Seal c = b; Check(!c.Open(three, text), "nothing can be left out"); }
	int opened = 0;
	for (size_t i = 0; i < two.size(); i++) { Seal c = b; auto bad = two; bad[i] ^= 1; opened += c.Open(bad, text); }
	{ Seal c = b; opened += c.Open({}, text); auto bad = two; bad.pop_back(); opened += c.Open(bad, text); }
	Check(!opened, "every change is seen", double(two.size()));
	Check(b.Open(two, text) && text == "second" && b.Open(three, text) && text.size() == 5000, "and the rest opens in order");
	Check(!Has(std::string(two.begin(), two.end()), "second"), "nobody can read it");

	const fs::path folder = Folder("control");
	Plan plan = Small();
	plan.control = true;
	{
		Evening e(folder, plan);
		Check(e.Begin().empty(), "a server with control and no password begins");
		Check(e.server->ControlPort() == 0, "it stays closed without a password");
		Check(Has(e.Type("password control"), "Type the password") && e.server->AsksPassword(), "it asks for one");
		Check(Has(e.Type("short"), "too short") && !e.server->AsksPassword(), "a short one is refused");
		e.Type("password control");
		const std::string after = e.Type("a long password");
		Check(Has(after, "The password is set") && !Has(after, "a long password") && e.server->ControlPort(), "a long one opens the door, and is not shown");
		e.Stop();
	}
	Check(!Has(Read(folder / "passwords"), "a long password"), "it does not stand in its file");
#ifndef _WIN32
	Check((fs::status(folder / "passwords").permissions() & (fs::perms::group_all | fs::perms::others_all)) == fs::perms::none, "that only the owner can read");
#endif
	Evening e(folder, plan);
	Check(e.Begin().empty() && e.server->ControlPort(), "the next time it is open by itself");
	const uint16_t port = e.server->ControlPort();
	Remote &r = e.Call(port);
	Check(e.Until([&] { return r.Stands() == Remote::State::NeedsPassword; }), "the other program is asked for the password");
	r.Password("a long password");
	Check(e.Until([&] { return r.Stands() == Remote::State::In; }), "and is in");
	r.Type("say Good evening");
	std::string got;
	auto hears = [&](const std::string &what) { return e.Until([&] { got += r.Fresh(); return Has(got, what); }, 5); };
	Check(hears("> say Good evening") && hears(": Good evening"), "it can speak, and hears itself");
	r.Type("password control");
	Check(hears("only be changed at the server itself") && !e.server->AsksPassword(), "it cannot change passwords");
	e.Type("password control");
	r.Type("status");
	e.For(20);
	Check(e.server->AsksPassword(), "what it types is never taken for the password that somebody types at the server");
	e.Type("");
	Remote &bad = e.Call(port);
	e.Until([&] { return bad.Stands() == Remote::State::NeedsPassword; });
	bad.Password("a wrong password");
	Check(e.Until([&] { return bad.Stands() == Remote::State::Ended; }), "a wrong password: " + bad.Why());
	Player &p = e.Add("Anna");
	Check(e.Until([&] { return p.In(); }), "a player comes in beside it");
	{
		/* Nonsense, and a player's program at the wrong door. */
		on::Wire odd;
		const uint32_t l1 = odd.Dial("127.0.0.1:" + std::to_string(port)), l2 = odd.Dial("127.0.0.1:" + std::to_string(port));
		odd.Send(l1, std::vector<uint8_t>(3000, 0x55));
		odd.Send(l2, on::Packed(ToServer{Told{{1, 2, 3}}}));
		int gone = 0;
		Check(e.Until([&] { odd.Poll({[](uint32_t, std::string) {}, [](uint32_t, const uint8_t *, size_t) {}, [&](uint32_t, std::string) { gone++; }}); return gone == 2; }), "nonsense is sent away");
	}
	for (int i = 0; i < 40; i++) r.Type("status");
	e.For(100);
	Check(r.Stands() == Remote::State::In || r.Stands() == Remote::State::Ended, "a flood of lines does no harm: " + r.Why());
	{
		/* Silent strangers take all places. */
		on::Wire quiet;
		for (int i = 0; i < 12; i++) quiet.Dial("127.0.0.1:" + std::to_string(port));
		e.For(40);
		Remote &owner = e.Call(port);
		e.Until([&] { return owner.Stands() == Remote::State::NeedsPassword; });
		owner.Password("a long password");
		Check(e.Until([&] { return owner.Stands() == Remote::State::In; }), "twelve silent strangers do not keep the owner out: " + owner.Why());
	}
	Remote &last = e.Call(port);
	e.Until([&] { return last.Stands() == Remote::State::NeedsPassword; });
	last.Password("a long password");
	e.Until([&] { return last.Stands() == Remote::State::In; });
	last.Type("stop");
	Check(e.Until([&] { return e.server->Over(); }), "it can stop the server");
	std::string end;
	Check(e.Until([&] { return Has(end += last.Fresh(), "Goodbye"); }, 3), "and hears the end");
}

static void Play()
{
	const fs::path folder = Folder("play");
	Plan plan = Small();
	uint64_t digest = 0, tick = 0;
	secret::Key own{};
	{
		Evening e(folder, plan);
		Check(e.Begin().empty(), "a server begins");
		Check(e.server->Game()->Now().Money()->companies.empty(), "without any company");
		e.For(100);
		Check(e.server->Game()->Now().tick == 0, "time stands still while nobody plays");
		Player &anna = e.Add("Anna");
		Check(e.Until([&] { return anna.In(); }), "a player comes in");
		Check(e.Until([&] { return anna.guest->Now()->tick > 100; }), "and time goes on");
		Command begin;
		begin.what = EconomyCommand{StartCompany{}};
		std::string refused;
		anna.guest->on_refused = [&](uint32_t, const std::string &why) { refused = why; };
		if (!anna.Company()) anna.guest->Do(begin);
		Check(e.Until([&] { return anna.Company() != 0; }), "that player has a company: " + refused, anna.Company());
		Player &bert = e.Add("Bert");
		Check(e.Until([&] { return bert.In(); }), "another one comes in");
		e.For(50);
		if (bert.Company()) { bert.guest->Join(0); }
		Check(e.Until([&] { return bert.Company() == 0; }), "and only watches");
		Check(Has(e.Type("players"), "Anna") && Has(e.told, "watching"), "the owner sees both");
		const std::string anna_company = ItemOf(e.server->Game()->Now().Money()->companies, anna.Company()).name;
		e.Type("move bert \"" + anna_company + "\"");
		Check(e.Until([&] { return bert.Company() == anna.Company(); }), "the owner lets one work for the other");
		e.Type("watch bert");
		Check(e.Until([&] { return bert.Company() == 0; }), "and only watch again");
		Check(Has(e.Type("move bert 77"), "no company"), "not for a company that is not there: " + e.told);
		e.Type("say Dinner is ready"); e.Type("tell anna Your train is late");
		Check(e.Until([&] { return Has(anna.heard, "Dinner") && Has(bert.heard, "Dinner") && Has(anna.heard, "late"); }, 5) && !Has(bert.heard, "late"), "it speaks to everybody, and to one");
		on::Chat c; c.text = "Coming"; bert.guest->Say(c);
		e.told.clear();
		Check(e.Until([&] { return Has(e.told, "Bert: Coming"); }, 5), "and hears what is said");
		Check(Has(e.Type("remove bert because of the noise"), "") && e.Until([&] { return bert.Out(); }), "a player is sent away: " + bert.guest->Text());
		e.Type("pause");
		e.For(30);
		tick = e.server->Game()->Now().tick;
		e.For(60);
		Check(e.server->Game()->Now().tick == tick, "time stands still when the owner says so");
		Check(e.Until([&] { return anna.guest->Now()->tick == tick; }) && anna.guest->Now()->Digest() == e.server->Game()->Now().Digest(), "both worlds are the same");
		e.Type("resume");
		Check(e.Until([&] { return e.server->Game()->Now().tick > tick + 50; }), "and goes on");
		own = anna.guest->Own();
		e.server->Stop();
		e.Until([&] { return e.server->Over(); });
		Check(e.Until([&] { return anna.Out(); }), "players hear that it stops: " + anna.guest->Text());
		tick = e.server->Game()->Now().tick; digest = e.server->Game()->Now().Digest();
	}
	{
		Evening e(folder, plan);
		Check(e.Begin().empty() && e.server->Game()->Now().tick == tick && e.server->Game()->Now().Digest() == digest, "the next time the same world goes on");
		Player &anna = e.Add("Anna", "", own);
		Check(e.Until([&] { return anna.In(); }) && e.Until([&] { return anna.Company() != 0; }, 3), "and the player is back in the own company", anna.Company());
		e.Type("password game"); e.Type("secret");
		Player &late = e.Add("Carl");
		Check(e.Until([&] { return late.guest->Stands() == on::Guest::State::NeedsPassword; }), "with a password others are asked for it");
		late.guest->Password("secret");
		Check(e.Until([&] { return late.In(); }), "and come in with it");
		e.Type("password managers"); e.Type("looks after it");
		late.guest->Manager("looks after it");
		Check(e.Until([&] { for (const on::Person &p : e.server->Game()->People()) if (p.name == "Carl") return p.manager; return false; }), "a manager has a password too");
		e.Type("ban carl");
		Check(e.Until([&] { return late.Out(); }) && Has(e.Type("bans"), "127.0.0.1"), "a ban");
		Player &again = e.Add("Dora", "secret");
		Check(e.Until([&] { return again.Out(); }), "counts for the address: " + again.guest->Text());
		e.Type("allow 127.0.0.1");
		Player &more = e.Add("Dora", "secret");
		Check(e.Until([&] { return more.In(); }), "until it is lifted");
		e.Stop();
	}
}

/** Who could go on when the server stops: it calls there and tells it. */
static void GoOn()
{
	Plan plan = Small();
	plan.introduces = true;
	Evening e(Folder("heirs"), plan);
	Check(e.Begin().empty(), "a server that lets players find each other");
	Player &anna = e.Add("Anna"), &bert = e.Add("Bert");
	Check(e.Until([&] { return anna.In() && bert.In(); }), "two players");
	on::Wire door;                         // Of Anna. Bert's port is shut.
	const secret::Key own = secret::RandomKey();
	door.Own(own);
	Check(door.Listen(0).empty(), "one of them listens");
	secret::Key mark{}, wrong = secret::RandomKey();
	const std::string text = door.Mark();
	std::copy(text.begin(), text.end(), mark.begin());
	anna.guest->BeFound(door.Port(), mark);
	bert.guest->BeFound(door.Port(), wrong);
	auto way = [&](const std::string &name) { for (const on::Heir &h : e.server->Game()->Leaves().list) if (h.name == name) return h.way; return on::Heir::Way::COUNT; };
	Check(e.Until([&] { door.Poll({[](uint32_t, std::string) {}, [](uint32_t, const uint8_t *, size_t) {}, [](uint32_t, std::string) {}}); return way("Anna") == on::Heir::Way::Open && way("Bert") == on::Heir::Way::Shut; }), "it reaches the first, and not somebody who only says to be there");
	Check(anna.In() && bert.In(), "both play on");
	const uint64_t tick = e.server->Game()->Now().tick;
	e.Type("new");
	Check(e.Until([&] { return e.server->Game()->Now().tick < tick && anna.In() && bert.In(); }), "and go along to another world");
	e.Stop();
}

static void Owner()
{
	const fs::path folder = Folder("owner");
	Plan plan = Small();
	plan.empty_pause = false; plan.keep = 2; plan.save_every = 1; plan.log = true;
	Write(folder / "start.txt", "# at the start\r\nset Interest 5%\r\nsay The server is open\r\n");
	Write(folder / "joins.txt", "tell {player} Welcome, {name}\n");
	Evening e(folder, plan);
	Check(e.Begin().empty(), "begins");
	Check(Has(e.told, "The server is open"), "the lines of start.txt run");
	/* All words answer something, also without what they need. */
	for (const Server::Word &w : Server::Words()) {
		if (std::string(w.word) == "stop" || std::string(w.word) == "new" || std::string(w.word) == "password") continue;
		const std::string a = e.Type(w.word);
		Check(a.size() > std::string(w.word).size() + 3 || std::string(w.word) == "history", std::string(w.word) + ": " + a.substr(0, 100));
		Check(!e.Type("help " + std::string(w.word)).empty() && !Has(e.told, "no command"), std::string("help ") + w.word);
	}
	Check(Has(e.Type("Status"), "\"Test\"") && Has(e.Type("nose"), "no command"), "capitals do not matter");
	e.Type("set Interest 7%");
	Check(Has(e.told, "7%"), "a rule: " + e.told);
	Check(Has(e.Type("set changes of production much"), "Lively"), "a wrong value: " + e.told);
	Check(Has(e.Type("set Nose 5"), "no setting"), "a wrong name");
	Check(Has(e.Type("speed 400"), "400%") && Has(e.Type("speed 5"), "Use it like this"), "speed");
	const uint64_t before = e.server->Game()->Now().tick;
	e.For(100);
	Check(e.server->Game()->Now().tick > before + 60, "time goes on without players when the owner wants that", double(e.server->Game()->Now().tick - before));
	const size_t companies = e.server->Game()->Now().Money()->companies.size();
	Check(Has(e.Type("rival"), "begins") && e.server->Game()->Now().Money()->companies.size() == companies + 1, "a company of the computer: " + e.told);
	const std::string name = e.server->Game()->Now().Money()->companies.begin()->second.name;
	Player &p = e.Add("Anna \"the\" first");
	Check(e.Until([&] { return p.In() && Has(p.heard, "Welcome, Anna"); }), "the lines of joins.txt run: " + p.heard);
	Check(Has(e.Type("move 77 1"), "no player"), "nobody");
	const uint8_t id = p.guest->Me();
	Check(Has(e.Type("move " + std::to_string(id) + " \"" + name + "\""), "omputer"), "nobody plays for the computer: " + e.told);
	Check(Has(e.Type("close " + name), "closed") && e.Until([&] { return !e.server->Game()->Now().Money()->companies.contains(1); }), "it closes");
	for (int i = 0; i < 4; i++) { e.Type("save"); e.For(20); }
	Check(e.server->Saves().size() == 2, "it keeps as many as asked", double(e.server->Saves().size()));
	e.Type("save Friday / evening");
	e.For(60);
	Check(Has(e.Type("saves"), "\"Friday / evening\""), "one with a name: " + e.told);
	for (const char *odd : {"save ..", "save autosave-1", "open nothing", "open", "new x", "password", "password nose", "log", "log perhaps", "stop now", "say", "tell", "\"", "\"\"", "help nose", "set", "ban", "allow 1 2"}) Check(!e.Type(odd).empty() && !e.server->Over() && !e.server->AsksPassword(), std::string(odd) + ": " + e.told.substr(0, 90));
	std::string wild;
	for (int i = 0; i < 400; i++) { wild.clear(); for (uint32_t n = 0, h = uint32_t(i) * 2654435761u; n < h % 40; n++) wild += char(32 + (h = h * 1664525u + 1013904223u) % 224); e.server->Type(wild); }
	e.For(3);
	Check(!e.server->Over(), "nonsense does no harm");
	e.Stop();
	const std::string log = Read(folder / "log.txt");
	Check(Has(log, "> speed 400") && Has(log, "Goodbye"), "everything stands in the file", double(log.size()));
}

/** The owner plays too, and types in the console of the game. */
static void Managers()
{
	const fs::path folder = Folder("managers");
	Plan plan = Small();
	plan.log = true;
	auto asks = [](Evening &e, Player &p, const std::string &line, const std::string &what) { e.For(35); p.answers.clear(); p.guest->Order(line); return e.Until([&] { return Has(p.answers, what); }, 4); };
	{
		Evening e(folder, plan);
		e.Begin();
		e.Type("password managers"); e.Type("looks after it");
		Player &p = e.Add("Anna");
		e.Until([&] { return p.In(); });
		p.guest->Manager("looks after it");
		e.For(400);
		Check(asks(e, p, "status", "takes no typed commands"), "off, unless the owner wants it: " + p.answers);
		e.Stop();
	}
	plan.managers_type = true;
	Evening e(folder, plan);
	Check(e.Begin().empty(), "begins with it");
	Player &anna = e.Add("Anna"), &bert = e.Add("Bert");
	Check(e.Until([&] { return anna.In() && bert.In(); }), "two players");
	Check(asks(e, anna, "pause", "password of the managers") && !e.server->Game()->Room().paused, "nothing without the password: " + anna.answers);
	bert.answers.clear();
	bert.guest->Manager("a wrong one");
	Check(e.Until([&] { return Has(e.told, "Bert (127.0.0.1) gave a wrong password"); }), "the owner sees who tried");
	for (int i = 0; i < 4; i++) { bert.answers.clear(); bert.guest->Manager("a wrong one"); e.Until([&] { return !bert.answers.empty(); }); }
	Check(Has(bert.answers, "Too many"), "who goes on trying has to wait: " + bert.answers);
	e.For(1); // The same address: wait until it may again.
	Check(e.Until([&] { if (!Has(anna.answers, "look after this game now")) { if (anna.answers.empty() || Has(anna.answers, "Too many") || Has(anna.answers, "First")) { anna.answers.clear(); anna.guest->Manager("looks after it"); e.Until([&] { return !anna.answers.empty(); }, 5); } return false; } return true; }, 40), "the right one opens it: " + anna.answers);
	Check(Has(e.told, "Anna (127.0.0.1) can look after the game now"), "and the owner sees that too");
	e.told.clear();
	Check(asks(e, anna, "pause", "Time stands still") && e.server->Game()->Room().paused, "a command");
	Check(Has(e.told, "Anna (" + std::to_string(anna.guest->Me()) + ") > pause"), "the owner sees whose: " + e.told);
	Check(!Has(bert.answers, "stands still"), "the answer is only for who asked");
	Check(asks(e, anna, "help", "say:") && asks(e, anna, "settings Interest", "Interest") && asks(e, anna, "nose", "no command"), "help, settings, and what is not there");
	Check(asks(e, anna, "players", "Bert") && !Has(anna.answers, "127.0.0.1"), "without the addresses of the others");
	Check(asks(e, anna, "save A name", "being saved") && asks(e, anna, "save Another", "again in"), "a pause between the saves of a manager: " + anna.answers);
	Check(asks(e, anna, "new", "again in"), "also for a new world");
	e.told.clear();
	e.Type("save Another");
	Check(!Has(e.told, "again in"), "not for the owner");
	for (const char *never : {"password game", "control", "log off", "stop", "move bert 1", "PASSWORD managers none"}) Check(asks(e, anna, never, "at the server itself") && !e.server->Over() && !e.server->AsksPassword(), std::string("not from here: ") + never);
	e.told.clear();
	Check(asks(e, anna, "password game verysecret", "at the server itself") && !Has(e.told, "verysecret"), "a password behind the word is not shown");
	e.Type("password game verysecret");
	Check(!Has(e.told, "verysecret"), "also not at the server");
	anna.answers.clear();
	for (int i = 0; i < 30; i++) anna.guest->Order("status");
	Check(e.Until([&] { return Has(anna.answers, "Not so fast"); }), "not too many at once");
	e.For(300);
	bert.answers.clear(); bert.guest->Order("resume");
	Check(e.Until([&] { return Has(bert.answers, "password of the managers"); }), "still nothing for the other one");
	Check(asks(e, anna, "ban bert", "") && e.Until([&] { return bert.Out(); }), "one player sends another away");
	Check(e.server->Game()->Banned().size() == 1 && e.Until([&] { return Has(anna.answers, "allow with the number"); }, 2) && !Has(anna.answers, "127.0.0.1"), "without the address: " + anna.answers);
	Check(asks(e, anna, "bans", "1. Bert") && !Has(anna.answers, "127.0.0.1"), "also in the list: " + anna.answers);
	e.told.clear(); e.Type("bans");
	Check(Has(e.told, "1. Bert, from 127.0.0.1"), "the owner sees it: " + e.told);
	Check(asks(e, anna, "allow 7", "no number") && asks(e, anna, "allow 1", "Bert may come in") && e.server->Game()->Banned().empty(), "and by its number again: " + anna.answers);
	e.Type("password managers"); e.Type("quite another one");
	e.For(600);
	Check(asks(e, anna, "status", "password of the managers"), "another password ends the rights of now");
	e.Type("password managers none");
	e.Stop();
	const std::string log = Read(folder / "log.txt");
	Check(Has(log, "> pause") && !Has(log, "looks after it") && !Has(log, "verysecret") && !Has(log, "a wrong one") && !Has(log, "quite another"), "no password in the file");
}

static void Worlds()
{
	const fs::path folder = Folder("worlds");
	Write(folder / "server.txt", "From west to east = 2 km\nFrom south to north = 2 km\nWorld = 8\n");
	Evening e(folder, Small());
	Check(e.Begin().empty(), "begins");
	Player &p = e.Add("Anna");
	Check(e.Until([&] { return p.In() && p.guest->Now()->tick > 40; }), "somebody plays");
	e.Type("save Evening");
	e.For(40);
	e.Type("new");
	Check(e.Until([&] { return e.server->Game()->Now().Map()->Choices().seed == 8; }), "a new world with the choices in the file");
	Check(e.Until([&] { return p.In() && p.guest->Now()->Map()->Choices().seed == 8 && p.guest->Now()->tick > 10; }), "and the player goes along");
	Check(e.server->Saves().size() >= 2, "the old one is kept", double(e.server->Saves().size()));
	for (const Saved &s : e.server->Saves()) std::printf("  %s, %s\n", s.file.c_str(), s.card.name.c_str());
	e.Type("open evening");
	Check(e.Until([&] { return e.server->Game() && e.server->Game()->Now().Map()->Choices().seed == 7; }), "an old one is opened");
	Check(e.Until([&] { return p.Out(); }), "the player hears it: " + p.guest->Text());
	Player &q = e.Add("Anna", "", p.guest->Own());
	Check(e.Until([&] { return q.In() && q.guest->Now()->Map()->Choices().seed == 7; }), "and comes back");
	e.Stop();
	{
		Evening f(folder, Small());
		Check(f.Begin().empty() && f.server->Game()->Now().Map()->Choices().seed == 7, "the newest one is opened the next time");
		f.Stop();
	}
	/* Damaged files. */
	const std::vector<Saved> all = e.server->Saves();
	Write(folder / "saves" / (all[0].file + ".riverfold"), "nonsense");
	{
		Evening f(folder, Small());
		Check(f.Begin().empty(), "a damaged save is left out: " + f.told);
		f.Stop();
	}
	std::error_code error;
	for (const auto &f : fs::directory_iterator(folder / "saves")) Write(f.path(), "nonsense");
	{ Evening f(folder, Small()); const std::string no = f.Begin(); Check(Has(no, "No saved game"), "with nothing but damaged ones it stops: " + no); }
	{ Plan plan = Small(); plan.open = "Nothing"; Evening f(folder, plan); const std::string no = f.Begin(); Check(!no.empty(), "a save that is not there: " + no); }
	Write(folder / "passwords", "nonsense");
	{ Evening f(folder, Small()); const std::string no = f.Begin(); Check(Has(no, "passwords"), "damaged passwords never mean: no password. " + no); }
	{
		const fs::path other = Folder("again");
		Plan plan = Small();
		plan.addons = {"not there"};
		Evening f(other, plan); const std::string no = f.Begin(); Check(!no.empty(), "an add-on that is not there: " + no);
		plan.addons.clear();
		Evening g(other, plan);
		Check(g.Begin().empty(), "begins");
		plan.port = g.server->Port();
		Evening h(Folder("same"), plan); const std::string taken = h.Begin(); Check(!taken.empty(), "a port that is taken: " + taken);
		g.Stop();
	}
}

} // namespace rvserver

int main(int count, char **args)
{
	using namespace rvserver;
	const std::string part = count > 1 ? args[1] : "";
	std::setvbuf(stdout, nullptr, _IONBF, 0); // Not _IOLBF: with size 0 Windows ends the program.
	if (part.empty() || part == "plan") PlanFile();
	if (part.empty() || part == "control") Sealing();
	if (part.empty() || part == "play") Play();
	if (part.empty() || part == "goon") GoOn();
	if (part.empty() || part == "owner") Owner();
	if (part.empty() || part == "managers") Managers();
	if (part.empty() || part == "worlds") Worlds();
	std::printf("%d failures\n", failures);
	return failures ? 1 : 0;
}
