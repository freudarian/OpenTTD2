// Riverfold: several copies of the game in one program, with a pretended network between them.
// online_test PART runs one part. The parts are in main(). See Docs/multiplayer.md.
#include "common.h"
#include "rv/multiplayer.h"

namespace on = rv::online;
namespace key = rv::secret;
static constexpr uint32_t FEW = 1000;      ///< Rounds for a password. A test need not be safe.
static const char *VERSION = "test 1";
using Bytes = std::vector<uint8_t>;

static std::shared_ptr<const MapPlan> MapOf(uint32_t seed, int size) { MapChoices c; c.seed = seed; c.width = c.depth = size; return MapPlan::Make(c, Threads); }
static std::unique_ptr<World> NewWorld(uint32_t seed, int size)
{
	static std::map<std::pair<uint32_t, int>, std::shared_ptr<const MapPlan>> made;
	auto &map = made[{seed, size}];
	if (!map) map = MapOf(seed, size);
	NewGame g;
	g.map = map;
	g.settings[Setting::Unlimited] = 1;
	g.towns.growth = 4;
	return std::make_unique<World>(g, Threads);
}

/** A host, its guests, and lines that are slow and cut everything in odd pieces. */
struct Net {
	struct Letter { double at; bool up; Bytes bytes; };
	struct End {
		std::unique_ptr<on::Guest> guest;
		std::deque<Letter> letters;
		double delay = 0.05;
		bool cut = false, closed = false;
		std::string address = "home";
		std::vector<std::string> refused, heard;
		int done = 0, failed = 0;
		uint64_t received = 0;
	};
	std::map<uint32_t, std::shared_ptr<End>> ends;
	uint32_t next = 1;
	double time = 0, longest = 0;
	Random r{77};
	std::vector<std::string> heard;
	std::vector<std::thread> threads;
	bool threaded = false;
	on::Host host;

	explicit Net(std::unique_ptr<World> world, std::string name = "Joris", bool threaded = false) : threaded(threaded), host(std::move(world), VERSION, name, {
		[this](uint32_t line, Bytes b) { if (auto e = this->ends.find(line); e != this->ends.end()) e->second->letters.push_back({this->time + e->second->delay, false, std::move(b)}); },
		[this](uint32_t line) { if (auto e = this->ends.find(line); e != this->ends.end()) e->second->closed = true; }}, Threads, this->Beside())
	{
		this->host.on_chat = [this](const on::Chat &c) { this->heard.push_back(c.name + ": " + c.text); };
	}
	~Net() { for (std::thread &t : this->threads) t.join(); }
	on::Aside Beside() { if (!this->threaded) return {}; return [this](std::function<void()> work) { this->threads.emplace_back(std::move(work)); }; }

	uint32_t Call(const std::string &name, const std::string &password = "", const key::Key &own = key::RandomKey(), const std::string &address = "home", const char *version = VERSION)
	{
		const uint32_t line = this->next++;
		auto e = this->ends[line] = std::make_shared<End>();
		End *raw = e.get();
		e->address = address;
		e->guest = std::make_unique<on::Guest>(version, name, [this, raw](Bytes b) { raw->letters.push_back({this->time + raw->delay, true, std::move(b)}); }, Threads, this->Beside(), own, FEW);
		if (!password.empty()) e->guest->Password(password);
		e->guest->on_refused = [raw](uint32_t, const std::string &why) { raw->refused.push_back(why); };
		e->guest->on_chat = [raw](const on::Chat &c) { raw->heard.push_back(c.name + ": " + c.text); };
		e->guest->on_done = [raw](const Command &, const Result &r, uint32_t mine) { if (mine) (r.ok ? raw->done : raw->failed)++; };
		this->host.Connected(line, address);
		return line;
	}
	on::Guest &At(uint32_t line) { return *this->ends.at(line)->guest; }
	void Frame(double seconds = 1.0 / 30)
	{
		this->time += seconds;
		for (auto &[line, e] : this->ends) {
			for (size_t n = e->letters.size(); n-- > 0;) {
				if (e->letters.front().at > this->time || e->cut) break;
				Letter l = std::move(e->letters.front());
				e->letters.pop_front();
				/* In pieces of any size. */
				for (size_t at = 0; at < l.bytes.size();) {
					const size_t part = std::min<size_t>(l.bytes.size() - at, 1 + this->r.Below(this->r.Below(3) ? 40000 : 20));
					if (l.up) this->host.Received(line, l.bytes.data() + at, part); else { e->received += part; e->guest->Received(l.bytes.data() + at, part); }
					at += part;
				}
			}
			if (e->closed && !e->cut && std::none_of(e->letters.begin(), e->letters.end(), [](const Letter &l) { return !l.up; })) e->guest->Gone();
		}
		const double t = Now();
		this->host.Update(seconds);
		this->longest = std::max(this->longest, Now() - t);
		for (auto &[line, e] : this->ends) e->guest->Update(seconds, 0.05);
	}
	void Run(double seconds, const std::function<void()> &each = {}) { for (double until = this->time + seconds; this->time < until;) { if (each) each(); this->Frame(); } }
	/** Runs until it is true. */
	bool Until(const std::function<bool()> &good, double seconds = 60)
	{
		for (double until = this->time + seconds; this->time < until;) { if (good()) return true; if (this->threaded) std::this_thread::sleep_for(std::chrono::milliseconds(5)); this->Frame(); }
		return good();
	}
	bool Plays(uint32_t line, double seconds = 60) { return this->Until([&] { return this->At(line).Stands() == on::Guest::State::Playing || this->At(line).Stands() == on::Guest::State::Ended; }, seconds) && this->At(line).Stands() == on::Guest::State::Playing; }
	/** Stops the time, lets everybody arrive there, and compares the whole worlds. */
	void Compare(const std::string &what)
	{
		this->host.Look({on::Manage::What::Pause, 0, 1, "", {}});
		const bool there = this->Until([&] { for (auto &[line, e] : this->ends) if (e->guest->Stands() != on::Guest::State::Ended && (!e->guest->Now() || e->guest->Now()->tick != this->host.Now().tick || !e->guest->Hoped().empty())) return false; return true; }, 300); // A slow computer needs its time.
		this->Run(1); // The last command of somebody with a quick line is perhaps still under way to one with a slow line.
		if (!there) std::printf("  somebody is still not there, which is not a difference\n");
		const uint64_t digest = this->host.Now().Digest();
		int same = 0, all = 0;
		for (auto &[line, e] : this->ends) if (e->guest->Stands() != on::Guest::State::Ended) { all++; same += e->guest->Now() && e->guest->Now()->Digest() == digest; if (!e->guest->Report().empty()) std::printf("%s\n", e->guest->Report().c_str()); }
		Check(there && same == all, what + ": " + std::to_string(same) + " of " + std::to_string(all) + " worlds are equal to that of the host", double(this->host.Now().tick));
		this->host.Look({on::Manage::What::Pause, 0, 0, "", {}});
	}
};
static bool Has(const std::vector<std::string> &list, const char *text) { for (const std::string &s : list) if (s.find(text) != std::string::npos) return true; return false; }

/* ---------------------------------------------------------------- Passwords */

static void TestSecrets()
{
	auto hex = [](const key::Key &k) { return key::TextOf(k); };
	auto sha = [&](const std::string &s) { return hex(key::Sha256(reinterpret_cast<const uint8_t *>(s.data()), s.size())); };
	/* Examples of FIPS 180-4, RFC 4231 and RFC 7914. */
	Check(sha("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" && sha("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", "SHA-256 of short texts");
	Check(sha("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1" && sha(std::string(1000000, 'a')) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0", "SHA-256 of long texts");
	const std::string jefe = "Jefe";
	Check(hex(key::Hmac(reinterpret_cast<const uint8_t *>(jefe.data()), 4, "what do ya want for nothing?")) == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843", "HMAC");
	const double t = Now();
	const key::Lock lock = key::LockFor("open sesame");
	std::printf("  a lock takes %.0f ms\n", Now() - t);
	const key::Question q = key::Ask(lock);
	key::Key mine, theirs;
	const key::Proof p = key::Prove("open sesame", q, "game", &mine);
	Check(key::Opens(lock, q, p, "game", &theirs) && key::Same(mine, theirs), "the right password opens, and the host proves that it knows it");
	Check(!key::Opens(lock, key::Ask(lock), p, "game") && !key::Opens(lock, q, p, "company 3") && !key::Opens(lock, q, key::Prove("open sesam", q, "game"), "game"), "an old answer, one for something else and a wrong password do not");
	{
		const key::Key own = key::RandomKey(), here = on::KeyFor(own, 5), open = key::SignerOf(here), once = key::RandomKey(), bond = key::RandomKey();
		const key::Signature sign = key::Sign(here, on::WhoFor(once, bond));
		Check(key::Signed(open, sign, on::WhoFor(once, bond)) && key::Same(open, key::SignerOf(on::KeyFor(own, 5))), "a player proves who they are");
		Check(!key::Signed(open, sign, on::WhoFor(once, key::RandomKey())) && !key::Signed(open, sign, on::WhoFor(key::RandomKey(), bond)), "a host can't use that on a line of its own, nor another time");
		Check(!key::Signed(key::SignerOf(on::KeyFor(own, 6)), sign, on::WhoFor(once, bond)), "and in another game the same player has another key");
	}
	Saver s;
	s(lock, q, p);
	Check(std::string(s.bytes.begin(), s.bytes.end()).find("sesame") == std::string::npos, "nothing readable is kept or sent");
	Check(IsText("Aan de Rivier, \xC3\xA9\xE2\x82\xAC\xF0\x9F\x9A\x82") && !IsText("a\nb") && !IsText("\xC0\x80") && !IsText("\xED\xA0\x80") && !IsText("a\xE2\x80\xAE") && !IsText("\xF0\x9F"), "good and bad text");
	{
		/* A name of a vehicle or a depot: never half a letter, because a saved game with that would not open. */
		const std::string train = std::string(39, 'a') + "\xC3\xA9";
		Check(ShortText(train, 40) == std::string(39, 'a') && ShortText(train, 41) == train && ShortText("a\nb\xC3", 40) == "ab" && ShortText("\xC3\xA9\x80", 40).empty() && ShortText("", 40).empty(), "a short name has whole letters");
		uint32_t dice = 1;
		bool all = true;
		for (int k = 0; k < 20000 && all; k++) {
			std::string any;
			for (int n = 0; n < 24; n++) { dice = dice * 1664525u + 1013904223u; const uint8_t b = uint8_t(dice >> 24); any += char(k & 1 ? b : (b & 3) ? 0x80 | (b & 0x3F) : 0xC0 | (b & 0x3F)); }
			const std::string is = ShortText(any, 16);
			all = is.size() <= 16 && IsText(is);
		}
		Check(all, "whatever comes in");
	}
}

/* PBKDF2 with an own salt of 32 bytes cannot use the examples of the RFC, so this is compared with what Python's hashlib gives. */
static void TestStretch()
{
	key::Key salt;
	for (size_t i = 0; i < salt.size(); i++) salt[i] = uint8_t(i);
	Check(key::TextOf(key::Stretch("password", salt, 1000)) == "cee31d9e95839a8331ce1b8cf2b38ef5c26729d96a0c004dd8a1e4b9f7335664", "PBKDF2");
}

/* ---------------------------------------------------------------- Joining and leaving */

static void TestJoin()
{
	Net net(NewWorld(5, 2));
	net.host.Password("river", FEW);
	net.Run(5);
	const uint32_t anna = net.Call("Anna", "river"), bob = net.Call("Bob");
	Check(net.Plays(anna), "Anna comes in with the password: " + net.At(anna).Text());
	Check(net.At(bob).Stands() == on::Guest::State::NeedsPassword, "Bob is asked for it");
	net.At(bob).Password("river");
	Check(net.Plays(bob) && net.host.People().size() == 3, "and comes in too", double(net.host.People().size()));
	net.Run(3);
	Check(net.At(anna).People().size() == 3 && net.At(anna).Find(net.At(bob).Me())->name == "Bob" && net.At(anna).Company() == 0, "everybody sees who is there");
	Check(net.At(anna).Find(net.At(anna).Me())->delay >= 90, "the delay is measured", net.At(anna).Find(net.At(anna).Me())->delay);
	net.Compare("three play");
	/* Wrong ones. */
	auto ends = [&](uint32_t line, on::End why, const char *what) { net.Until([&] { return net.At(line).Stands() == on::Guest::State::Ended; }); Check(net.At(line).Stands() == on::Guest::State::Ended && net.At(line).Why() == why, std::string(what) + ": " + net.At(line).Text()); };
	ends(net.Call("Old", "river", key::RandomKey(), "home", "test 0"), on::End::Version, "another version");
	for (int i = 0; i < 3; i++) ends(net.Call("Eve", "lake", key::RandomKey(), "far"), on::End::Password, "a wrong password");
	ends(net.Call("Eve", "lake", key::RandomKey(), "far"), on::End::Wait, "the fourth time");
	ends(net.Call("Eve", "river", key::RandomKey(), "far"), on::End::Wait, "also the right one has to wait");
	Check(net.Plays(net.Call("Zoe", "river")), "others do not have to wait");
	net.Run(5);
	Check(net.Plays(net.Call("Eve", "river", key::RandomKey(), "far")), "and later it is possible");
	/* A cable is pulled out. */
	net.At(anna).Do({0, EconomyCommand{StartCompany{}}});
	net.Run(2);
	const uint8_t company = net.At(anna).Company(), player = net.At(anna).Me();
	Check(company > 1, "Anna starts a company", company);
	net.ends.at(anna)->cut = true;
	net.Run(10);
	net.ends.at(anna)->cut = false;
	Check(net.Plays(anna, 5), "after ten seconds without a line Anna goes on");
	net.Compare("after that");
	net.Run(50); // In the first minute after loading the host has more patience.
	net.ends.at(anna)->cut = true;
	net.Run(20);
	Check(net.At(anna).Stands() == on::Guest::State::Ended && !net.host.Find(player), "after twenty Anna is gone: " + net.At(anna).Text());
	const uint32_t back = net.Call("Anna", "river", net.At(anna).Own());
	Check(net.Plays(back) && net.At(back).Me() == player, "and comes back as the same player");
	net.Run(1);
	Check(net.At(back).Company() == company, "with the same company", net.At(back).Company());
	key::Key false_one = net.At(back).Own();
	false_one[3] ^= 1;
	const uint32_t thief = net.Call("Anna", "river", false_one);
	Check(net.Plays(thief) && net.At(thief).Me() != player && net.At(thief).Company() == 0, "another key gives nothing");
	Check(net.host.Find(net.At(thief).Me())->name == "Anna 2", "nor the same name");
	/* The book brings everything back after the host has stopped. */
	const Bytes book = net.host.Book();
	Net again(NewWorld(5, 2));
	Check(again.host.Recall(book), "the book can be read");
	Bytes damaged = book;
	damaged[damaged.size() / 2] ^= 4;
	Check(!again.host.Recall(damaged), "not when it is damaged");
	const uint32_t there = again.Call("Anna", "river", net.At(back).Own());
	Check(again.Plays(there), "and knows the password and the players: " + again.At(there).Text());
	Check(again.host.Find(player) != nullptr, "of who was there before");
	/* Full, and gone. */
	on::HouseRules rules = net.host.Room().rules;
	rules.most_players = int32_t(net.host.People().size());
	net.host.Look({on::Manage::What::Rules, 0, 0, "", rules});
	ends(net.Call("Late", "river"), on::End::Full, "a full game");
	net.host.Close();
	ends(back, on::End::Closed, "the host stops");
}

/* ---------------------------------------------------------------- Building together */

/** One player who builds all the time, as a person would. */
struct Builder {
	uint32_t line;
	Random r;
	Vec2 middle;
	void Act(Net &net)
	{
		on::Guest &g = net.At(this->line);
		if (!g.Now() || g.Stands() != on::Guest::State::Playing || g.Company() == 0 || g.Hoped().size() > 3 || this->r.Below(100) >= 12) return;
		Command c = Wild(*g.Now(), this->r, this->middle, 400);
		if (std::holds_alternative<PlaceTrain>(c.what)) c.what = Undo{};
		const uint32_t what = this->r.Below(100);
		if (what < 8) c.what = PlantTrees{Mm(this->middle.x), Mm(this->middle.y), Mm(50 + this->r.Below(100)), TreeKind::Mix, 40};
		else if (what < 12) c.what = PutSign{0, Mm(this->middle.x), Mm(this->middle.y), "Here", false};
		else if (what < 15) c.what = BuyLand{Mm(this->middle.x + this->r.Below(300)), Mm(this->middle.y), Mm(this->middle.x + 340), Mm(this->middle.y + 60), false};
		else if (what < 30) {
			const double x = this->r.Below(600);
			const double y = this->r.Below(600);
			const Vec2 p = this->middle + Vec2{x - 300, y - 300};
			if (Hit h = g.Now()->Net()->Nearest(p, 300, Kind::Road); h.edge) {
				const Edge &e = *g.Now()->Net()->GetEdge(h.edge);
				const Vec2 at = e.path.At(e.Length() / 2);
				StationDraft d;
				d.kind = StopKind::Bus; d.ax = Mm(at.x); d.ay = Mm(at.y);
				c.what = BuildStation{d};
			}
		} else if (what < 33) c.what = EconomyCommand{Paint{uint8_t(this->r.Below(16)), uint8_t(this->r.Below(16)), Livery::COUNT, false}};
		else if (what < 45) {
			/* A depot beside a road, a bus in it, a wider road, a roundabout. */
			const double x = this->r.Below(600);
			const double y = this->r.Below(600);
			const Hit h = g.Now()->Net()->Nearest(this->middle + Vec2{x - 300, y - 300}, 300, Kind::Road);
			if (h.edge) {
				const Edge &e = *g.Now()->Net()->GetEdge(h.edge);
				const Vec2 at = e.path.At(e.Length() / 2), beside = at + e.path.Direction(e.Length() / 2).Left() * 6;
				if (what < 37) c.what = BuildRoads{{RoadTool::Yard, Mm(beside.x), Mm(beside.y), Rule::Auto}};
				else if (what < 41) c.what = ChangeRoad{Mm(at.x), Mm(at.y), Mm(at.x), Mm(at.y), ChangeRoad::What::Type, int8_t(RoadKind::Avenue), true};
				else if (what < 42) { const Vec2 end = e.path.At(0); c.what = BuildRing{{Mm(end.x), Mm(end.y), 0, true}}; }
			}
			if (what >= 42) for (auto &[id, y2] : g.Now()->Roads()->Plan()->yards) if (y2.company == g.Company()) c.what = TrafficCommand{BuyRoad{id, uint16_t(this->r.Below(6))}};
		}
		g.Do(c);
	}
};

static void TestTogether(uint32_t seed)
{
	Net net(NewWorld(seed, 4));
	std::vector<Builder> builders;
	std::vector<Vec2> places;
	for (auto &[id, t] : net.host.Now().Cities()->list) places.push_back(t.Centre());
	for (int i = 0; i < 4; i++) {
		const uint32_t line = net.Call("Player " + std::string(1, char('A' + i)));
		net.ends.at(line)->delay = 0.02 + 0.06 * i;
		Check(net.Plays(line), "a player comes in");
		/* The first two are rivals, the others work for the first one. */
		if (i < 2) net.At(line).Do({0, EconomyCommand{StartCompany{}}});
		else { net.At(builders[0].line).Invite(net.At(line).Me(), true); net.Run(1); net.At(line).Join(net.At(builders[0].line).Company()); }
		net.Run(1);
		Check(net.At(line).Company() == (i < 2 ? i + 2 : 2), "and has a company", net.At(line).Company());
		builders.push_back({line, Random{seed * 100 + uint64_t(i)}, places[size_t(i % 2) % places.size()]});
	}
	Random own{seed + 5};
	auto act = [&] { for (Builder &b : builders) b.Act(net); if (own.Below(100) < 5) { Command c = Wild(net.host.Now(), own, places[0], 400); net.host.Do(c); } };
	for (int round = 0; round < 3; round++) {
		net.Run(60, act);
		/* Somebody joins in the middle of everything. */
		const uint32_t late = net.Call("Late " + std::to_string(round));
		net.Run(10, act);
		Check(net.At(late).Stands() == on::Guest::State::Playing, "somebody joins while all others build");
		net.Compare("after " + std::to_string(int(net.time)) + " s");
	}
	int done = 0, failed = 0;
	for (Builder &b : builders) { done += net.ends.at(b.line)->done; failed += net.ends.at(b.line)->failed; Check(net.At(b.line).Report().empty(), "no world was ever different"); }
	std::printf("  %d commands of guests carried out, %d not possible, %.0f KB to each, longest frame of the host %.0f ms\n", done, failed, double(net.ends.at(builders[0].line)->received) / 1024, net.longest);
	Check(done > 200 && Has(net.ends.at(builders[1].line)->refused, "") == false, "and nothing was refused by the host", done);
	const auto &history = net.At(builders[2].line).History();
	bool others = false, mine = false;
	for (const on::Deed &d : history) { mine |= d.player == net.At(builders[2].line).Me(); others |= d.name == "Player A"; if (d.company != 2) others = false; }
	Check(mine && others, "who works together sees who did what", double(history.size()));
	if (!history.empty()) std::printf("  %s %s\n", history.back().name.c_str(), history.back().what.c_str());
}

/* ---------------------------------------------------------------- Companies, talking, looking after a game */

/** The host goes on as another company, with guests in the game. */
static void TestHands()
{
	Net net(NewWorld(6, 2));
	const uint32_t anna = net.Call("Anna");
	net.Plays(anna);
	net.host.Do({0, EconomyCommand{ChangeSetting{Setting::Rivals, 2}}});
	for (int i = 0; i < 2; i++) net.host.Do({0, EconomyCommand{StartCompany{true}}});
	net.Run(1);
	std::vector<uint8_t> computers;
	for (auto &[id, c] : net.host.Now().Money()->companies) if (c.computer) computers.push_back(id);
	Check(computers.size() == 2, "two rivals", double(computers.size()));
	if (computers.size() < 2) return;
	const uint8_t mine = net.host.Company(), one = computers[0], two = computers[1];
	auto play = [&](uint8_t id) { return net.host.Do({0, StoryCommand{Sandbox{Sandbox::What::Play, id, 1}}}).ok; };
	auto hands = [&](uint8_t id) { return net.host.Now().Money()->companies.at(id).by_hand; };
	net.At(anna).Do({0, StoryCommand{Sandbox{Sandbox::What::Play, one, 1}}});
	net.Run(1);
	Check(net.At(anna).Company() == 0 && !hands(one) && Has(net.ends.at(anna)->refused, "Only"), "a guest cannot");
	Check(play(one) && net.host.Company() == one && hands(one), "the host plays a rival");
	const int64_t loan = net.host.Now().Money()->companies.at(one).loan;
	Check(net.host.Do({0, EconomyCommand{Borrow{}}}).ok && net.host.Now().Money()->companies.at(one).loan > loan, "and borrows money for it");
	Check(play(two) && net.host.Company() == two && hands(two) && !hands(one), "then another one: the computer has the first one back");
	net.host.Join(0);
	Check(net.host.Company() == 0 && !hands(two), "who only watches gives it back too");
	Check(play(mine) && net.host.Company() == mine, "and back to the own company");
	net.Compare("with the companies changed");
}

static void TestCompanies()
{
	Net net(NewWorld(6, 2));
	const uint32_t anna = net.Call("Anna"), bob = net.Call("Bob"), cleo = net.Call("Cleo", "", key::RandomKey(), "far");
	for (uint32_t l : {anna, bob, cleo}) net.Plays(l);
	auto refused = [&](uint32_t line, const char *text) { auto &list = net.ends.at(line)->refused; net.Until([&] { return !list.empty(); }, 5); const bool ok = Has(list, text); Check(ok, std::string("refused: ") + (list.empty() ? "nothing" : list.back())); list.clear(); };
	net.At(bob).Do(Line(Kind::Road, {0, 0}, {100, 0}));
	refused(bob, "watching");
	net.At(anna).Do({0, EconomyCommand{StartCompany{}}});
	net.Run(1);
	const uint8_t company = net.At(anna).Company();
	net.At(anna).Do({0, EconomyCommand{StartCompany{}}});
	refused(anna, "already have");
	net.At(bob).Join(company);
	refused(bob, "invited");
	Check(Has(net.ends.at(anna)->heard, "Bob would like to join") && !Has(net.ends.at(cleo)->heard, "Bob would like"), "Anna hears that, and nobody else");
	net.At(anna).SetDoor(on::Entry::Password, "tram", FEW);
	net.Run(1);
	net.At(bob).Join(company, "bus");
	refused(bob, "not right");
	net.At(bob).Join(company, "tram");
	net.Run(1);
	Check(net.At(bob).Company() == company, "with the password Bob comes in");
	Check(net.host.Room().doors.size() == 2 && net.At(cleo).Room().doors[1].entry == on::Entry::Password, "all see that there is a password");
	/* One rival cannot touch the other. */
	const Vec2 town = net.host.Now().Cities()->list.begin()->second.Centre();
	bool built = false;
	Random r{3};
	for (int i = 0; i < 60 && !built; i++) { const double x = r.Below(1200), y = r.Below(1200); const Vec2 p = town + Vec2{x - 600, y - 600}; net.At(anna).Do(Line(Kind::Track, p, p + Vec2{150, 0})); net.Run(0.4); built = net.ends.at(anna)->done > 1; if (built) { net.At(cleo).Do({0, EconomyCommand{StartCompany{}}}); net.Run(1); net.At(cleo).Do({0, Remove{Mm(p.x + 75), Mm(p.y)}}); net.Run(1); Check(net.ends.at(cleo)->failed == 1, "a rival cannot remove a track"); net.At(bob).Do({0, Remove{Mm(p.x + 75), Mm(p.y)}}); net.Run(1); Check(net.ends.at(bob)->done == 1, "somebody of the same company can"); } }
	Check(built, "a track is built");
	/* Only the host changes rules. */
	net.At(cleo).Do({0, EconomyCommand{ChangeSetting{Setting::Unlimited, 0}}});
	refused(cleo, "Only the host");
	net.At(cleo).Look({on::Manage::What::Pause, 0, 1, "", {}});
	refused(cleo, "Only the host");
	Command false_one{net.At(anna).Me(), EconomyCommand{Borrow{}}, company};
	const int64_t cash = net.host.Now().Money()->companies.at(company).cash;
	net.At(cleo).Do(false_one);
	net.Run(1);
	Check(net.host.Now().Money()->companies.at(company).cash <= cash, "nobody can act for another company");
	/* Talking. */
	for (auto &[l, e] : net.ends) e->heard.clear();
	net.Run(10);
	on::Chat c;
	c.text = "Hello \xF0\x9F\x9A\x82"; net.At(anna).Say(c);
	c.text = "secret plan"; c.to = on::Chat::To::Company; net.At(anna).Say(c);
	c.text = "only you"; c.to = on::Chat::To::Player; c.target = net.At(cleo).Me(); net.At(anna).Say(c);
	net.At(cleo).Mute(net.At(bob).Me(), true);
	c.text = "blah"; c.to = on::Chat::To::Everybody; net.At(bob).Say(c);
	net.Run(1);
	auto &a = net.ends.at(anna)->heard, &b = net.ends.at(bob)->heard, &d = net.ends.at(cleo)->heard;
	Check(Has(a, "Hello") && Has(b, "Hello") && Has(d, "Anna: Hello") && Has(net.heard, "Hello"), "everybody hears a message to all");
	Check(Has(b, "secret") && !Has(d, "secret") && !Has(net.heard, "secret"), "one to the company stays there");
	Check(!Has(b, "only you") && Has(d, "only you"), "and one to a player too");
	Check(Has(a, "blah") && !Has(d, "blah"), "muted players are not heard");
	for (int i = 0; i < 20; i++) net.At(bob).Say(c);
	refused(bob, "Not so fast");
	/* Looking after the game from another program. */
	net.host.ManagerPassword("boss", FEW);
	net.At(cleo).Manager("chef");
	refused(cleo, "not right");
	net.At(cleo).Manager("boss");
	net.Run(3);
	Check(net.At(cleo).Find(net.At(cleo).Me())->manager, "Cleo may look after the game");
	net.At(cleo).Look({on::Manage::What::Pause, 0, 1, "", {}});
	net.Run(1);
	const uint64_t tick = net.host.Now().tick;
	net.Run(2);
	Check(net.host.Now().tick == tick && net.At(anna).Text().find("paused") != std::string::npos, "and pauses it: " + net.At(anna).Text());
	net.At(cleo).Look({on::Manage::What::Pause, 0, 0, "", {}});
	net.At(cleo).Look({on::Manage::What::Speed, 0, 400, "", {}});
	net.Run(1);
	const uint64_t from = net.host.Now().tick;
	net.Run(10);
	Check(std::abs(double(net.host.Now().tick - from) - 800) < 20, "four times as fast", double(net.host.Now().tick - from));
	net.Compare("at a high speed");
	net.At(cleo).Look({on::Manage::What::CloseCompany, company, 0, "", {}});
	net.Run(1);
	Check(net.At(anna).Company() == 0 && !net.host.Now().Money()->companies.contains(company), "a company is closed, and its players watch");
	net.At(cleo).Look({on::Manage::What::Ban, net.At(bob).Me(), 0, "too loud", {}});
	net.Run(1);
	Check(net.At(bob).Why() == on::End::Banned, net.At(bob).Text());
	const uint32_t again = net.Call("Bob");
	net.Run(1);
	Check(net.At(again).Why() == on::End::Banned, "and does not come back");
	/* Another world for everybody. */
	int fresh = 0;
	net.At(cleo).on_new_world = [&] { fresh++; };
	net.host.make_again = [] { return NewWorld(9, 2); };
	net.At(cleo).Look({on::Manage::What::BeginAgain, 0, 0, "", {}});
	net.Run(5);
	Check(fresh == 1 && net.At(cleo).Now()->Map() != nullptr, "the game begins anew for all");
	net.Compare("in the new world");
	/* Pauses by itself, and closes what nobody plays. */
	on::HouseRules rules = net.host.Room().rules;
	rules.pause_below = 4; rules.build_paused = false; rules.close_unused = 1;
	net.host.Look({on::Manage::What::Rules, 0, 0, "", rules});
	net.Run(1);
	Check(net.host.Room().paused, net.host.Room().pause_text);
	net.At(cleo).Do({0, EconomyCommand{StartCompany{}}});
	net.ends.at(cleo)->refused.clear();
	refused(cleo, "paused");
	rules.pause_below = 0;
	net.host.Look({on::Manage::What::Rules, 0, 0, "", rules});
	net.At(cleo).Do({0, EconomyCommand{StartCompany{}}});
	net.Run(1);
	const uint8_t left = net.At(cleo).Company();
	net.At(cleo).Join(0);
	net.Run(1);
	net.ends.at(cleo)->refused.clear();
	net.At(cleo).Do({0, EconomyCommand{StartCompany{}}});
	refused(cleo, "Join it again");
	net.host.Look({on::Manage::What::Speed, 0, 1000, "", {}});
	net.Until([&] { return !net.host.Now().Money()->companies.contains(left); }, 40);
	Check(left && !net.host.Now().Money()->companies.contains(left) && net.host.Now().Money()->companies.contains(1), "an unused company closes by itself, and a used one does not");
	net.Compare("at the end");
}

/* ---------------------------------------------------------------- Trouble */

static void TestTrouble()
{
	Net net(NewWorld(7, 2));
	const uint32_t anna = net.Call("Anna"), bob = net.Call("Bob");
	net.Plays(anna);
	net.Plays(bob);
	int fresh = 0;
	net.At(anna).on_new_world = [&] { fresh++; };
	/* A world that becomes different is replaced by itself. */
	auto spoil = [&] { net.At(anna).Now()->Do({1, EconomyCommand{Borrow{}}}, Threads); net.At(anna).Now()->Do({1, EconomyCommand{Repay{}}}, Threads); net.At(anna).Now()->Do({200, EconomyCommand{StartCompany{}}}, Threads); };
	for (int i = 0; i < 3; i++) {
		spoil();
		net.Until([&] { return fresh == i + 1; }, 20);
		net.Run(2);
		Check(fresh == i + 1 && net.At(anna).Stands() == on::Guest::State::Playing, "a different world is replaced", fresh);
	}
	net.Compare("after that");
	Check(!net.At(anna).Report().empty() && net.At(bob).Report().empty(), "there is a report for the makers");
	spoil();
	net.Run(5);
	Check(net.At(anna).Why() == on::End::Differs, net.At(anna).Text());
	/* Each kind of change is noticed soon. */
	const uint32_t cleo = net.Call("Cleo");
	net.Plays(cleo);
	int seen = 0;
	net.At(cleo).on_new_world = [&] { seen++; };
	const Vec2 town = net.host.Now().Cities()->list.begin()->second.Centre();
	/* Towards the middle of the map, or it could be beyond the edge. */
	Check(net.At(cleo).Now()->Do({200, Sculpt{Brush::Raise, Mm(town.x * 0.3), Mm(town.y * 0.3), 30000, 1000, 500000, 0, 0}, 1}, Threads).ok, "earth is moved in one copy only");
	const double t = net.time;
	net.Until([&] { return seen > 0; }, 80);
	Check(seen == 1, "also some earth in one place, after so many seconds", net.time - t);
	/* A program that does nothing, and one that is too slow. */
	const uint32_t dead = net.Call("Dead");
	net.ends.at(dead)->cut = true;
	net.Plays(bob);
	net.Run(125);
	Check(net.host.People().size() == 3, "who does not answer is not in the list", double(net.host.People().size()));
	net.Compare("at the end");
}

static void TestBroken()
{
	Net net(NewWorld(7, 2));
	uint32_t anna = net.Call("Anna");
	net.Plays(anna);
	net.At(anna).Do({0, EconomyCommand{StartCompany{}}});
	net.Run(1);
	const uint8_t company = net.At(anna).Company();
	const World *before = net.At(anna).Now();
	/* A key of zeros is nobody's, and one in four of these signatures would fit it. */
	const size_t inside = net.host.People().size();
	on::Enter nobody{VERSION, "Nobody"};
	nobody.signature[0] = 1;
	for (uint32_t line = 5000; line < 5040; line++) {
		net.host.Connected(line, "home");
		const Bytes b = on::Packed(on::ToHost{nobody});
		net.host.Received(line, b.data(), b.size());
	}
	Check(net.host.People().size() == inside, "a key of zeros does not come in", double(net.host.People().size()));
	/* The cable is out. What was done just before arrives later, and undo stays, because the world is not loaded again. */
	auto end = net.ends.at(anna);
	auto refused = [&](const char *text) { return std::count_if(end->refused.begin(), end->refused.end(), [&](const std::string &s) { return s.find(text) != std::string::npos; }); };
	auto out = [&](double seconds) {
		end->cut = true;
		net.At(anna).Do({0, EconomyCommand{Borrow{}}});
		net.Run(seconds);
	};
	/* The same guest, on another line. */
	auto again = [&] {
		net.ends.erase(anna);
		end->cut = end->closed = false;
		end->letters.clear();
		anna = net.next++;
		net.ends[anna] = end;
		end->guest->Again();
		net.At(anna).Do({0, EconomyCommand{Borrow{}}});
		Check(refused("no connection") > 0 && net.At(anna).Now() == before && net.At(anna).Company() == company, "it knocks, still sees its world, and can do nothing yet");
		net.host.Connected(anna, "home");
		Check(net.Plays(anna) && net.At(anna).Company() == company && net.host.People().size() == 2, "and is back with the same company: " + net.At(anna).Text());
		net.Run(2);
	};
	auto loan = [&] { return net.host.Now().Money()->companies.at(company).loan; };
	const int64_t owed = loan();
	int done = end->done + end->failed;
	net.At(anna).Do({0, EconomyCommand{Borrow{}}}); // Under way while the line breaks: it may arrive, but its answer does not.
	net.Run(0.08);
	out(6);
	Check(net.At(anna).Text().find("has not answered for") != std::string::npos, net.At(anna).Text());
	net.Run(12);
	Check(net.At(anna).Stands() == on::Guest::State::Ended && net.At(anna).Now() == before, "the line is given up, and the world can still be seen");
	again();
	Check(net.At(anna).Now() == before && end->done + end->failed == done + 2 && net.At(anna).Hoped().empty() && loan() > owed, "the same world went on, and both commands were done, once each", end->done - done);
	net.Compare("after a broken line");
	const int64_t one = (loan() - owed) / 2;
	Check(loan() == owed + 2 * one && one > 0, "not twice", double(loan() - owed) / 100);
	/* Twice in a row, and once without waiting for anything. */
	for (int i = 0; i < 2; i++) { out(3 * i); net.At(anna).Gone(); again(); }
	Check(net.At(anna).Now() == before, "again and again");
	net.Compare("after that");
	/* Too long: the whole world comes. */
	done = end->done + end->failed;
	out(130);
	again();
	Check(net.At(anna).Now() != before && end->done + end->failed == done && refused("did not arrive") == 1 && net.At(anna).Hoped().empty(), "after two minutes the world is loaded, and what was asked is told to be gone");
	net.Compare("after a long time");

	/* The host stops for good, and Anna goes on. The others come back with what they had. */
	{
		const uint32_t bob = net.Call("Bob");
		net.Plays(bob);
		net.At(bob).Do({0, EconomyCommand{StartCompany{}}});
		const key::Key own = key::RandomKey();
		net.host.Own(own);
		net.Run(4);
		const uint8_t his = net.At(bob).Company(), first = net.host.Company();
		Net next(NewWorld(7, 2), "Anna");
		for (int i = 0; i < 2; i++) next.host.Now().Do({1, EconomyCommand{StartCompany{}}}, Threads);
		Check(next.host.Recall(net.At(anna).Book()) && next.host.Game() == net.host.Game() && next.host.Company() == company, "Anna goes on with her company", next.host.Company());
		const uint32_t joris = next.Call("Joris", "", own), other = next.Call("Bobby", "", net.At(bob).Own()), eve = next.Call("Bob", "", key::RandomKey());
		Check(next.Plays(joris) && next.Plays(other) && next.Plays(eve), "three come: " + next.At(joris).Text());
		next.Run(1);
		Check(next.At(joris).Company() == first && first && next.At(other).Company() == his && his, "each gets the own company", next.At(joris).Company());
		Check(next.At(eve).Company() == 0, "and a name alone gives nothing");
		const uint32_t later = next.Call("Joris", "", next.At(joris).Own());
		Check(next.Plays(later) && next.At(later).Company() == first, "also the next time");
	}

	/* Somebody else is quicker at the same place. */
	const Vec2 town = net.host.Now().Cities()->list.begin()->second.Centre();
	const Command dig{0, Sculpt{Brush::Raise, Mm(town.x * 0.3), Mm(town.y * 0.3), 30000, 1000, 500000, 0, 0}};
	Check(net.host.Do(dig).ok, "the host builds");
	std::string why;
	const auto old = net.At(anna).on_done;
	net.At(anna).on_done = [&](const Command &, const Result &r, uint32_t mine) { if (mine) why = r.ok ? "done" : r.message; };
	Draft bad;
	bad.kind = Kind::Road;
	bad.ax = bad.bx = std::get<Sculpt>(dig.what).x; bad.ay = bad.by = std::get<Sculpt>(dig.what).y;
	net.At(anna).Do({0, Build{bad}});
	net.Run(1);
	Check(why.starts_with("Joris was building here just before you. ") && why.size() > 45, why);
	net.At(anna).on_done = old;

	/* One that is far behind and comes nearer may stay, and one that does not has to go. Its answers are written here. */
	net.Until([&] { return net.host.Now().tick > 2000; }, 200);
	end->cut = true;
	double behind = 1600, each = -10;
	on::Inbox inbox;
	auto answer = [&](double seconds) {
		for (double until = net.time + seconds; net.time < until && !end->closed;) {
			net.Frame();
			behind += each / 30;
			for (auto &l : end->letters) if (!l.up) inbox.Add(l.bytes.data(), l.bytes.size());
			end->letters.clear();
			std::vector<uint8_t> message;
			while (inbox.Next(message)) {
				Loader l(message);
				on::ToGuest m;
				l(m);
				if (const on::Ping *p = std::get_if<on::Ping>(&m)) { const Bytes b = on::Packed(on::ToHost{on::Here{p->number, net.host.Now().tick - uint64_t(behind)}}); net.host.Received(anna, b.data(), b.size()); }
			}
		}
	};
	inbox.most = on::MOST_FROM_HOST;
	answer(100);
	Check(!end->closed && behind > 500, "far behind, but nearer all the time: may stay", behind);
	each = 0;
	answer(70);
	Check(end->closed, "far behind, and no nearer: has to go");
}

/* ---------------------------------------------------------------- Strangers */

/** Fills everything with chance, for commands that no window would ever make. */
class Dice : public Archive<Dice> {
public:
	Random r;
	Vec2 middle;
	explicit Dice(uint64_t seed, Vec2 middle) : r{seed}, middle(middle) {}
	void Bad() {}
	void Text(std::string &v) { v = "x" + std::to_string(this->r.Below(100)); }
	template <class T> void Number(T &v)
	{
		const uint32_t how = this->r.Below(100);
		if constexpr (std::is_enum_v<T>) v = T(this->r.Below(uint32_t(T::COUNT)));
		else if constexpr (std::is_same_v<T, bool>) v = how < 50;
		else if constexpr (sizeof(T) == 1) v = T(how < 90 ? this->r.Below(21) : this->r.Below(256));
		else if (how < 45) v = T(this->r.Below(12));
		else if (how < 85) { const int64_t near = int64_t(how % 2 ? this->middle.x : this->middle.y) * 1000 + int64_t(this->r.Below(1200000)) - 600000; v = T(near); }
		else if (how < 90) v = std::numeric_limits<T>::max();
		else if (how < 95) v = std::numeric_limits<T>::min();
		else v = T(uint64_t(this->r.Next()) << 32 | this->r.Next());
	}
	template <class T> void Size(T &v) { v.clear(); v.resize(this->r.Below(20) ? this->r.Below(5) : this->r.Below(400)); }
};

static void TestNonsense(uint32_t seed)
{
	Net net(NewWorld(seed, 2));
	const uint32_t anna = net.Call("Anna"), eve = net.Call("Eve");
	net.Plays(anna);
	net.Plays(eve);
	for (uint32_t l : {anna, eve}) net.At(l).Do({0, EconomyCommand{StartCompany{}}});
	net.Run(1);
	const Vec2 town = net.host.Now().Cities()->list.begin()->second.Centre();
	Dice dice(seed, town);
	Builder builder{anna, Random{seed}, town};
	double worst = 0;
	std::string what;
	std::map<size_t, int> kinds;
	/* Commands with impossible values, thousands of them. */
	for (int i = 0; i < 4000 && net.At(eve).Stands() == on::Guest::State::Playing; i++) {
		Command c;
		dice(c);
		if (std::holds_alternative<Settle>(c.what)) continue;
		if (getenv("LOUD")) { std::printf("%d kind %zu\n", i, c.what.index()); std::fflush(stdout); }
		kinds[c.what.index()]++;
		net.At(eve).Do(c);
		if (net.At(eve).Company() == 0) net.At(eve).Do({0, EconomyCommand{StartCompany{}}});
		if (i % 4 == 0) {
			builder.Act(net);
			const double t = Now();
			net.host.Update(0);
			net.Frame(0.05);
			if (Now() - t > worst) { worst = Now() - t; what = on::TextOf(c); }
		}
		/* On a slow computer the host needs more time. Too much at once is another test. */
		for (int wait = 0; wait < 2000 && net.At(eve).Stands() == on::Guest::State::Playing && net.At(eve).Hoped().size() > 60; wait++) { net.host.Update(0); net.Frame(0.05); }
	}
	std::printf("  %zu kinds, %d carried out, %d not possible, %zu refused, slowest frame %.0f ms (%s)\n", kinds.size(), net.ends.at(eve)->done, net.ends.at(eve)->failed, net.ends.at(eve)->refused.size(), worst, what.c_str());
	Check(net.At(eve).Stands() == on::Guest::State::Playing, "commands with impossible values do no harm " + net.At(eve).Text());
	Check(net.ends.at(anna)->done > 10, "the others go on building", net.ends.at(anna)->done);
	net.Compare("after nonsense");
	Check(net.At(anna).Report().empty(), "no world was ever different");
	/* And the game can still be saved. */
	std::string problem;
	auto copy = Unpack(Pack(*net.host.Now().Freeze(), {}, 1, Threads), Threads, problem, {}, net.host.Now().Map());
	Check(copy && copy->Digest() == net.host.Now().Digest(), "and the game can still be saved " + problem);
}

/** Bytes that no game would ever send. */
static void TestStrangers()
{
	Net net(NewWorld(8, 2));
	const uint32_t anna = net.Call("Anna");
	net.Plays(anna);
	net.At(anna).Do({0, EconomyCommand{StartCompany{}}});
	Builder builder{anna, Random{3}, net.host.Now().Cities()->list.begin()->second.Centre()};
	Random r{5};
	uint32_t line = 1000;
	double worst = 0;
	/* Real messages to start from. */
	std::vector<Bytes> real;
	real.push_back(on::Packed(on::ToHost{on::Enter{VERSION, "Eve"}}));
	Dice dice(9, builder.middle);
	for (int i = 0; i < 60; i++) { on::ToHost m; dice(m); real.push_back(on::Packed(m)); }
	for (int i = 0; i < 3000; i++) {
		if (i % 3 == 0) line++;
		if (i % 3 == 0) net.host.Connected(line, "street " + std::to_string(line % 7));
		Bytes b;
		switch (r.Below(4)) {
			case 0: for (uint32_t n = r.Below(3000); n-- > 0;) b.push_back(uint8_t(r.Below(256))); break;
			case 1: b = {255, 255, 255, 255, 1}; break;
			case 2: b = real[0]; [[fallthrough]];
			default: { const Bytes &m = real[r.Below(uint32_t(real.size()))]; b.insert(b.end(), m.begin(), m.end()); for (uint32_t n = r.Below(4); n-- > 0;) b[r.Below(uint32_t(b.size()))] = uint8_t(r.Below(256)); if (r.Below(5) == 0) b.resize(r.Below(uint32_t(b.size()) + 1)); }
		}
		const double t = Now();
		net.host.Received(line, b.data(), b.size());
		if (r.Below(6) == 0) net.host.Gone(line);
		if (i % 5 == 0) { builder.Act(net); net.Frame(); }
		worst = std::max(worst, Now() - t);
	}
	Check(net.At(anna).Stands() == on::Guest::State::Playing && net.ends.at(anna)->done > 5, "strangers who send nonsense do no harm", net.ends.at(anna)->done);
	std::printf("  slowest %.0f ms\n", worst);
	/* A guest who floods. */
	const uint32_t eve = net.Call("Eve");
	Check(net.Plays(eve), "Eve comes in");
	net.At(eve).Do({0, EconomyCommand{StartCompany{}}});
	net.Run(1);
	const Bytes giant(3000000, 7);
	const int before = net.ends.at(anna)->done;
	for (int i = 0; i < 100; i++) for (int k = 0; k < 40; k++) { net.At(eve).Do({0, FellTrees{Mm(builder.middle.x), Mm(builder.middle.y), 500000}}); if (k == 0) { builder.Act(net); net.Frame(); } }
	Check(net.At(eve).Stands() == on::Guest::State::Ended, "who sends thousands of commands is put out: " + net.At(eve).Text());
	net.Run(10, [&] { builder.Act(net); });
	Check(net.ends.at(anna)->done > before + 5, "and the others go on", net.ends.at(anna)->done - before);
	const uint32_t mallory = net.Call("Mallory");
	net.Plays(mallory);
	net.host.Received(mallory, giant.data(), giant.size());
	net.Run(1);
	Check(net.At(mallory).Why() == on::End::Nonsense, "and so is who sends one giant message");
	net.Compare("at the end");
	/* The other way: a host that is not one. */
	int bad = 0;
	for (int i = 0; i < 2000; i++) {
		on::Guest g(VERSION, "Anna", [](Bytes) {}, Serial, {}, {}, 1);
		on::ToGuest m;
		for (int k = 0; k < 6; k++) { dice(m); Bytes b = on::Packed(m); if (k == 0) b = on::Packed(on::ToGuest{on::Greet{on::MAGIC, VERSION, "x", false, {}}}); if (k == 1 && i % 2) b = on::Packed(on::ToGuest{on::Welcome{3, {}}}); if (r.Below(4) == 0) b[r.Below(uint32_t(b.size()))] ^= uint8_t(1 << r.Below(8)); g.Received(b.data(), b.size()); g.Update(0.1); }
		bad += g.Stands() == on::Guest::State::Ended;
	}
	Check(bad > 1000, "a false host does no harm to a guest", bad);
}

/** A large game over an ordinary line, with loading on other threads. */
/** Pictures and sounds of add-ons: only for who asks, each one once, and beside the game. */
static void TestFiles()
{
	Net net(NewWorld(8, 2));
	const uint32_t anna = net.Call("Anna"), eve = net.Call("Eve");
	net.Plays(anna); net.Plays(eve);
	std::vector<AddOnFile> all;
	for (uint32_t size : {5u, on::PART, 700000u}) {
		auto b = std::make_shared<Bytes>(size);
		for (uint32_t i = 0; i < size; i++) (*b)[i] = uint8_t(i * 7 + size);
		all.push_back({{"horns", "x" + std::to_string(size) + ".ogg", size, secret::Sha256(b->data(), b->size())}, b});
	}
	std::map<std::string, Bytes> got;
	int extra = 0;
	net.At(anna).on_file = [&](const FileNote &n, Bytes b) { got[n.path] = std::move(b); };
	net.At(eve).on_file = [&](const FileNote &, Bytes) { extra++; };
	net.host.Give(all);
	net.Run(1);
	Check(net.At(anna).Offered().size() == 3 && got.empty(), "offered, and nothing comes by itself");
	net.At(anna).Fetch({2, 0, 1, 1, 77});
	net.At(anna).Fetch({0});
	net.Run(4);
	bool same = got.size() == 3;
	for (const AddOnFile &f : all) same = same && got[f.note.path] == *f.bytes;
	Check(same && !extra && net.At(anna).Fetched() < 0, "three files, only for who asked", double(got.size()));
	got.clear();
	net.At(anna).Fetch({0});
	net.Run(2);
	Check(got.empty() && net.At(anna).Stands() == on::Guest::State::Playing, "not a second time in one visit");
	/* A part that nobody asked for. */
	const Bytes bad = on::Packed(on::ToGuest{on::FilePart{1, {1, 2, 3}}});
	net.At(eve).Received(bad.data(), bad.size());
	Check(net.At(eve).Stands() == on::Guest::State::Ended, "a file that nobody asked for ends it");
	net.Compare("beside the files");
}

static void TestLarge()
{
	Net net(NewWorld(12, 16), "Joris", true);
	net.host.Look({on::Manage::What::Speed, 0, 1000, "", {}});
	net.Run(60);
	net.host.Look({on::Manage::What::Speed, 0, 100, "", {}});
	const uint32_t anna = net.Call("Anna");
	Check(net.Plays(anna, 120), "Anna joins");
	net.longest = 0;
	const double t = net.time;
	const uint32_t bob = net.Call("Bob");
	double shown = 0;
	int steps = 0;
	net.Until([&] { const double p = net.At(bob).Progress(); if (p > shown + 0.01) { shown = p; steps++; } return net.At(bob).Stands() == on::Guest::State::Playing; }, 120);
	Check(net.At(bob).Stands() == on::Guest::State::Playing && steps > 5, "Bob too, and sees how far it is", steps);
	std::printf("  %.1f MB, %.0f s in the game, longest frame of the host %.0f ms\n", double(net.ends.at(bob)->received) / 1048576, net.time - t, net.longest);
	net.Compare("in a large world");
	double worst = 0, total = 0;
	for (uint32_t i = 0; i < World::PIECES; i++) { const double a = Now(); (void)net.host.Now().Piece(i); worst = std::max(worst, Now() - a); total += Now() - a; }
	std::printf("  comparing a piece takes %.2f ms, at most %.2f ms\n", total / World::PIECES, worst);
}

int main(int count, char **words)
{
	struct Part { const char *name; std::function<void()> run; } parts[] = {{"secrets", TestSecrets}, {"stretch", TestStretch}, {"join", TestJoin}, {"files", TestFiles}, {"companies", TestCompanies}, {"hands", TestHands}, {"trouble", TestTrouble}, {"broken", TestBroken}, {"strangers", TestStrangers}, {"together1", [] { TestTogether(21); }}, {"together2", [] { TestTogether(22); }}, {"nonsense1", [] { TestNonsense(31); }}, {"nonsense2", [] { TestNonsense(32); }}, {"large", TestLarge}};
	for (const Part &p : parts) if (count < 2 || !std::strcmp(words[1], p.name)) p.run();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
