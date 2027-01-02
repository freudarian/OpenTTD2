// Riverfold: two copies of the whole of playing together, over a real line inside this computer, used only through their windows.
#include "look.h"
#include "rvui/together.h"
#include "../../Sim/tests/pretend_router.h"
#include "../../Sim/tests/pretend_service.h"

namespace rvui {

static bool Until(const std::function<bool()> &good, double seconds = 30)
{
	for (const double end = Now() + seconds * 1000; Now() < end;) { if (good()) return true; std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
	return good();
}
struct Player {
	Together t{"test 1", Threads};
	std::vector<std::string> told;
	int fresh = 0, done = 0, kept = 0;
	Player()
	{
		this->t.tell = [this](std::string s) { this->told.push_back(s); };
		this->t.fresh = [this] { this->fresh++; };
		this->t.done = [this](const Command &, const Result &r, bool mine) { this->done += mine && r.ok; };
		this->t.keep = [this](std::shared_ptr<const Frozen>, std::vector<uint8_t>) { this->kept++; };
	}
	Ask For(Window w) { Ask a; a.window = w; a.company = this->t.Company(); a.player = this->t.Player(); a.count = 10; return a; }
	Sheet See(Window w, bool show = false, const std::string &name = "")
	{
		const Ask a = this->For(w);
		const Sheet s = this->t.Make(a);
		const std::string bad = Wrong(s, a);
		if (!bad.empty() || s.gone) Check(false, "window " + std::to_string(int(w)) + ": " + bad);
		if (show) Show(s);
		if (!name.empty()) Keep(s, name);
		return s;
	}
	/** Clicks. Gives what went wrong. */
	std::string Press(Window w, const std::string &text, const Given &g = {}, uint64_t row = 0)
	{
		const Sheet s = this->See(w);
		for (const Part &p : s.parts) {
			std::vector<const Button *> all;
			if (!row) for (const Button &b : p.buttons) all.push_back(&b);
			for (const Row &r : p.rows) if (row && r.key == row) for (const Button &b : r.buttons) all.push_back(&b);
			for (const Button *b : all) if (b->text == text || b->icon == text || b->tip == text) {
				if (!b->enabled) return b->why;
				const Act a = b->Do(g);
				if (a.run) if (std::string no = a.run(); !no.empty()) return no;
				for (const Command &c : a.commands) if (const auto r = this->t.Do(c); !r.sent && !r.result.ok) return r.result.message;
				return "";
			}
		}
		return "no button " + text;
	}
};
static std::unique_ptr<World> Small() { MapChoices c; c.seed = 5; c.width = c.depth = 4; NewGame g; g.map = MapPlan::Make(c, Threads); return std::make_unique<World>(g, Threads); }
static Given Text(const std::string &t) { Given g; g.text = t; return g; }

static void TestPlay()
{
	auto world = Busy(1, 2, 4);
	auto anna = std::make_unique<Player>(), bob = std::make_unique<Player>();
	Player &a = *anna;
	auto frame = [&](double seconds = 0.004) { a.t.Update(seconds); if (bob) bob->t.Update(seconds); };
	a.See(Window::Play, true);
	Check(!a.Press(Window::Play, "Open at home").empty(), "nothing to open yet");
	Check(a.Press(Window::Play, "How others see you", Text("Anna")).empty(), "a name");
	Check(bob->Press(Window::Play, "How others see you", Text("Bob")).empty() && !bob->Press(Window::Play, "How others see you", Text("")).empty(), "another name, and not an empty one");
	a.t.Begin(std::move(world), 1);
	Check(a.fresh == 1 && a.t.Now() && a.t.Is() == Together::Role::Alone, "a game alone");
	const uint64_t tick = a.t.Now()->tick;
	Until([&] { frame(); return a.t.Now()->tick >= tick + 5; });
	Check(a.t.Now()->tick >= tick + 5, "time runs");
	Given port;
	port.number = 28475;
	Check(a.Press(Window::Play, "Only to change when another program uses this number", port).empty() && a.Press(Window::Play, "Name of the game", Text("x")).size(), "a port");
	Check(a.Press(Window::Play, "The name of the game, for who looks for it", Text("The valley")).empty(), "a name for the game");
	Check(a.Press(Window::Play, "Only who knows the password can come in. Empty: none", Text("sesame")).empty(), "a password");
	const std::string no = a.Press(Window::Play, "Open at home");
	Check(no.empty() && a.t.Is() == Together::Role::Open, "the game is open " + no);
	a.See(Window::Play, true, "play-open");

	/* Bob finds it with the port that he has chosen too. */
	bob->Press(Window::Play, "Only to change when another program uses this number", port);
	const std::string never = bob->Press(Window::Play, "Join a game with an invitation, or with its address, such as 192.168.1.20", Text("a b"));
	Check(!never.empty() && bob->t.Is() == Together::Role::Nothing, never);
	Check(bob->Press(Window::Play, "Join a game with an invitation, or with its address, such as 192.168.1.20", Text("127.0.0.1:28475")).empty(), "knocking");
	Until([&] { frame(); return bob->Press(Window::Play, "Password", Text("wrong")).empty(); });
	Until([&] { frame(); return bob->t.Is() == Together::Role::Nothing; });
	Check(bob->t.Is() == Together::Role::Nothing && !bob->told.empty(), "a wrong password: " + (bob->told.empty() ? "" : bob->told.back()));
	bob->See(Window::Play, true, "play-join");
	/* An invitation of Anna, and one of another computer that says it is there. */
	Check(a.Press(Window::Play, "Address at home", Text("a b")).size() && a.Press(Window::Play, "Address at home", Text("127.0.0.1")).empty(), "an address for friends");
	const std::string word = a.t.Invitation(), false_one = rv::online::Invitation("127.0.0.1:28475", std::string(32, 'x'));
	std::string at, must;
	Check(rv::online::ReadInvitation(word, at, must) && at == "127.0.0.1:28475", "an invitation: " + word);
	bob->told.clear();
	bob->Press(Window::Play, "Join a game with an invitation, or with its address, such as 192.168.1.20", Text(false_one));
	Until([&] { frame(); return bob->t.Is() == Together::Role::Nothing; });
	Check(bob->t.Is() == Together::Role::Nothing && !bob->told.empty() && bob->told.back() == rv::online::Wire::OTHER, "the invitation of another one: " + (bob->told.empty() ? "" : bob->told.back()));
	bob->Press(Window::Play, "Join a game with an invitation, or with its address, such as 192.168.1.20", Text(word));
	Until([&] { frame(); return bob->Press(Window::Play, "Password", Text("sesame")).empty(); });
	bob->See(Window::Play, true, "play-joining");
	Until([&] { frame(); return bob->t.Is() == Together::Role::Guest && bob->t.Now() && bob->t.Hoped().empty() && bob->t.Status().empty(); }, 60);
	Check(bob->t.Is() == Together::Role::Guest && bob->t.Now(), "Bob is in " + bob->t.Status());
	Check(bob->fresh == 1 && bob->t.Company() == 0, "and watches");
	for (Window w : {Window::Play, Window::Players, Window::Chat, Window::HouseRules}) { a.See(w); bob->See(w); }

	/* A company, its door, and changing places. */
	Check(bob->Press(Window::Players, "New company").empty(), "asking for a company");
	Until([&] { frame(); return bob->t.Company() != 0 && bob->done; }, 5);
	const uint8_t his = bob->t.Company();
	Check(his > 1 && bob->done == 1, "Bob has a company, and " + std::to_string(bob->done) + " answers", his);
	Check(bob->Press(Window::Players, "With a password", Text("rails")).empty(), "a door with a password");
	auto door = [&](uint8_t c) { const Sheet s = a.See(Window::Players); for (const Row &r : s.parts.at(2).rows) if (r.key == c) return r.cells.at(2).text; return std::string(); };
	Until([&] { frame(); return door(his) == "With a password"; });
	Check(door(his) == "With a password", "Anna sees it: " + door(his));
	a.See(Window::Players, true, "players-host");
	bob->See(Window::Players, true, "players-guest");
	Check(bob->Press(Window::Players, "Only watch").empty() && Until([&] { frame(); return bob->t.Company() == 0; }), "only watching");
	Check(bob->Press(Window::Players, "Join", Text(""), his).empty() && Until([&] { frame(); return bob->t.Company() == his; }), "and back again");

	bob->t.Do({0, EconomyCommand{NameCompany{"Bob and friends"}}});
	auto past = [&](Player &who) { std::string all; const Sheet s = who.See(Window::Players); for (const Part &p : s.parts) if (p.title == "Who did what in your company") for (const Row &r : p.rows) all += r.cells.at(0).text + " " + r.cells.at(1).text + "\n"; return all; };
	Until([&] { frame(); return past(*bob).starts_with("Bob "); });
	Check(past(*bob).starts_with("Bob ") && past(a).find("Bob") == std::string::npos, "who did what, and only in one's own company: " + past(*bob));

	/* Talking. */
	bob->Press(Window::Chat, "Say something", Text("Hello Anna"));
	Until([&] { frame(); return a.t.Unread() > 0; });
	Check(a.t.Unread() == 1, "Anna has a message", a.t.Unread());
	Given here;
	here.place = {120, -300};
	a.Press(Window::Chat, "Point", here);
	Until([&] { frame(); return bob->t.Unread() > 0; });
	const Sheet talk = bob->See(Window::Chat, true, "chat");
	Check(talk.parts.at(1).rows.back().act && std::abs(talk.parts[1].rows.back().act->look->p.x - 120) < 0.01, "a place to look at");
	a.See(Window::Chat);
	Check(a.t.Unread() == 0, "Anna has read it");
	a.Press(Window::Players, "Don't show what Bob writes", {}, 2);
	bob->Press(Window::Chat, "Say something", Text("Anybody?"));
	for (int i = 0; i < 60; i++) { frame(); std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
	Check(a.t.Unread() == 0, "Anna does not hear Bob now", a.t.Unread());

	/* The rules. */
	Check(!bob->Press(Window::HouseRules, "Pause").empty(), "Bob cannot pause");
	Check(a.Press(Window::HouseRules, "Of the manager", Text("boss")).empty() && bob->Press(Window::Players, "Look after this game", Text("boss")).empty(), "but he may learn how");
	Until([&] { frame(); return bob->Press(Window::HouseRules, "Pause").empty(); });
	Until([&] { frame(); return a.t.Paused(); });
	Check(a.t.Paused(), "now he can");
	Until([&] { frame(); return bob->t.Paused() && bob->t.Now()->tick == a.t.Now()->tick; });
	Check(bob->t.Now()->Digest() == a.t.Now()->Digest(), "both worlds are the same");
	a.See(Window::HouseRules, true, "rules");
	Check(a.Press(Window::HouseRules, "Wait for who joins").empty(), "a rule");
	Check(a.Press(Window::HouseRules, "Save").empty() && a.kept == 1, "saving", a.kept);
	bob->t.Pause(false);
	Until([&] { frame(); return !a.t.Paused(); });
	Check(!a.t.Paused(), "time runs again");

	/* What is remembered. */
	const std::vector<uint8_t> file = bob->t.Remember();
	std::vector<uint8_t> broken = file;
	broken[broken.size() / 2] ^= 1;
	Together other("test 1", Threads);
	Check(other.Recall(file) && other.Remember() == file && !other.Recall(broken), "names and tickets are remembered");
	for (const std::string word : {"sesame", "boss", "rails"}) Check(std::search(file.begin(), file.end(), word.begin(), word.end()) == file.end(), "without the password " + word);

	/* Leaving, and coming back as the same player. */
	bob = std::make_unique<Player>();
	bob->t.Recall(file);
	Until([&] { frame(); return a.See(Window::Players).parts.at(1).rows.size() == 1; });
	bob->See(Window::Play, true, "play-known");
	Check(bob->Press(Window::Play, "Come back", {}, 1).empty(), "coming back");
	Until([&] { frame(); return bob->Press(Window::Play, "Password", Text("sesame")).empty(); });
	Until([&] { frame(); return bob->t.Is() == Together::Role::Guest && bob->t.Company() == his; }, 60);
	Check(bob->t.Company() == his, "he has his company again", bob->t.Company());
	a.Press(Window::Play, "Close for others");
	Until([&] { frame(); return bob->t.Is() == Together::Role::Guest && !bob->told.empty(); });
	Check(a.t.Is() == Together::Role::Alone && !bob->told.empty(), bob->told.empty() ? "" : bob->told.back());
	bob->See(Window::Play, true, "play-ended");
	Check(!bob->t.Do({0, EconomyCommand{Borrow{}}}).result.ok, "nothing more can be done there");
	/* The game opens again, and Bob comes back into it. His world stays until then. */
	Check(bob->Press(Window::Play, "Come back").empty() && bob->t.Now() && bob->t.Status() == "The connection is broken. Coming back by itself.", "Bob tries again: " + bob->t.Status());
	for (int i = 0; i < 100; i++) frame();
	Check(bob->t.Now() && !bob->t.Do({0, EconomyCommand{Borrow{}}}).result.ok, "and still sees the world");
	const int worlds = bob->fresh;
	Check(a.Press(Window::Play, "Open at home").empty(), "Anna opens it again");
	Until([&] { frame(0.02); return !bob->t.Ended() && bob->t.Status().empty(); }, 60);
	Check(bob->fresh == worlds && !bob->t.Ended() && bob->t.Company() == his, "and Bob is there by himself, in his company, without loading the world again", bob->fresh);
	bob->told.clear();
	a.Press(Window::Play, "Close for others");
	Until([&] { frame(); return !bob->told.empty(); });
	const std::string alone = bob->Press(Window::Play, "Go on alone");
	Check(alone.empty() && bob->t.Is() == Together::Role::Alone && bob->t.Company() == his && bob->t.Do({0, EconomyCommand{Borrow{}}}).result.ok, "but Bob can go on alone " + alone);

	/* Anna stops for good. Bob opens the game, and Anna finds her company there. */
	const uint8_t hers = a.t.Company();
	a.t.End();
	Check(bob->Press(Window::Play, "Open at home").empty() && bob->t.Is() == Together::Role::Open, "Bob opens it");
	Check(a.t.Join("127.0.0.1:28475").empty(), "Anna knocks");
	Until([&] { frame(); return a.t.Is() == Together::Role::Guest && a.t.Company(); }, 60);
	Check(a.t.Is() == Together::Role::Guest && a.t.Company() == hers && hers && hers != his, "and has her company again: " + (a.told.empty() ? a.t.Status() : a.told.back()) + " " + std::to_string(int(a.t.Is())), a.t.Company());
}

/* ---------------------------------------------------------------- The next host */

static void TestFollow()
{
	Player p[3];
	const char *names[3] = {"Anna", "Bob", "Cleo"};
	auto frame = [&] { for (Player &q : p) q.t.Update(0.004); };
	auto in = [&](Player &q) { return q.t.Is() == Together::Role::Guest && !q.t.Ended() && q.t.Company() && q.t.Status().empty(); };
	auto host = [&](Player &q) { const Sheet s = q.See(Window::Players); for (const Row &r : s.parts.at(1).rows) if (std::string_view(r.cells[0].icon) == "Host") return r.cells[0].text; return std::string(); };
	for (int i = 0; i < 3; i++) {
		Given port;
		port.number = 28480 + i;
		p[i].Press(Window::Play, "How others see you", Text(names[i]));
		p[i].Press(Window::Play, "Only to change when another program uses this number", port);
	}
	p[0].Press(Window::Play, "The name of the game, for who looks for it", Text("The valley"));
	p[0].t.Begin(Busy(1, 2, 4), 1);
	p[0].Press(Window::Play, "Only who knows the password can come in. Empty: none", Text("sesame"));
	Check(p[0].Press(Window::Play, "Open at home").empty(), "Anna opens a game with a password");
	for (int i = 1; i < 3; i++) {
		p[i].t.Join("127.0.0.1:28480");
		Until([&] { frame(); return p[i].t.NeedsPassword(); });
		p[i].Press(Window::Play, "Password", Text("sesame"));
		Until([&] { frame(); return p[i].t.Is() == Together::Role::Guest && p[i].t.Status().empty(); });
		p[i].t.Do({0, EconomyCommand{StartCompany{}}});
		Until([&] { frame(); return in(p[i]); });
	}
	const uint8_t bobs = p[1].t.Company(), cleos = p[2].t.Company();
	Check(bobs && cleos && bobs != cleos, "Bob and Cleo play with her");
	auto wait = [&] { const double t = Now(); Until([&] { frame(); return Now() > t + 3000; }); }; // Everybody hears where the others are.
	auto finds = [&](Player &q, const std::string &name) {
		const Sheet s = q.See(Window::Play);
		for (const Part &part : s.parts) for (const Row &r : part.rows) for (const Cell &c : r.cells) if (c.text.find("Also here: ") != std::string::npos && c.text.find(name) != std::string::npos) return true;
		return false;
	};
	auto says = [&](Player &q, const std::string &text) { for (const Part &part : q.See(Window::Play).parts) for (const Row &r : part.rows) { std::string line; for (const Cell &c : r.cells) line += c.text + " "; if (line.find(text) != std::string::npos) return true; } return false; };
	auto gone = [&](Player &q) { return std::string(q.Press(Window::Play, "Follow the others")); };
	wait();
	/* Nobody has agreed to be found, so nobody has an address. */
	p[1].See(Window::Play, true, "play-let-find");
	{
		const std::vector<uint8_t> kept = p[2].t.Remember();
		Check(p[2].Press(Window::Play, "Let the others find you").empty() && p[2].t.Remember() != kept, "Cleo agrees to be found");
		wait();
		Check(p[2].Press(Window::Play, "The others can find you").empty() && p[2].t.Remember() == kept, "and takes it back");
		wait();
	}
	p[0].t.End();
	Until([&] { frame(); return p[1].t.Ended() && p[2].t.Ended(); });
	p[1].See(Window::Play, true, "play-nobody-to-follow");
	Check(!finds(p[1], "Cleo") && gone(p[1]) == "None of the others can be found.", "without that nobody can be followed: " + gone(p[1]));
	Check(p[2].Press(Window::Play, "Go on as the host").empty(), "Cleo goes on all the same");
	p[2].See(Window::Play, true, "play-hidden-host");
	p[1].t.Join("127.0.0.1:28482");
	Until([&] { frame(); return p[1].t.NeedsPassword(); });
	p[1].Press(Window::Play, "Password", Text("sesame"));
	Until([&] { frame(); return in(p[1]); });
	p[0].t.Join("127.0.0.1:28482");
	Until([&] { frame(); return p[0].t.NeedsPassword(); });
	p[0].Press(Window::Play, "Password", Text("sesame"));
	Until([&] { frame(); return in(p[0]); });
	Check(p[1].t.Company() == bobs && p[2].t.Company() == cleos, "and with her address Bob comes as himself");
	wait();
	p[2].t.End();
	Until([&] { frame(); return p[0].t.Ended() && p[1].t.Ended(); });
	/* Anna is the host again. */
	Check(p[0].Press(Window::Play, "Go on as the host").empty(), "Anna is the host again");
	for (int i = 1; i < 3; i++) {
		p[i].t.Join("127.0.0.1:28480");
		Until([&] { frame(); return p[i].t.NeedsPassword(); });
		p[i].Press(Window::Play, "Password", Text("sesame"));
		Until([&] { frame(); return in(p[i]); });
		Check(p[i].t.Company() == (i == 1 ? bobs : cleos) && p[i].Press(Window::Play, "Let the others find you").empty(), "each has the own company, and now both agree to be found", p[i].t.Company());
		if (i == 1) {
			/* The port of Cleo belongs to another computer, as behind a router that sends the calls elsewhere. */
			Player wrong;
			Given port;
			port.number = 28482;
			wrong.Press(Window::Play, "Only to change when another program uses this number", port);
			wrong.t.Begin(Small(), 0);
			Check(wrong.Press(Window::Play, "Open at home").empty(), "something else has the port of Cleo");
			p[2].t.Join("127.0.0.1:28480");
			Until([&] { frame(); return p[2].t.NeedsPassword(); });
			p[2].Press(Window::Play, "Password", Text("sesame"));
			Until([&] { frame(); return in(p[2]); });
			p[2].Press(Window::Play, "Let the others find you");
			Until([&] { frame(); wrong.t.Update(0.004); return says(p[2], "could not reach this computer"); });
			Check(says(p[2], "could not reach this computer") && says(p[1], "The host has tried it: this computer can be reached") && says(p[0], "Can go on as the host when you stop Bob "), "the host tries who can be reached, and tells them");
			p[2].See(Window::Play, true, "play-not-reached"); p[0].See(Window::Play, true, "play-who-can");
			p[2].Press(Window::Play, "The others can find you");
			wrong.t.End();
			wait();
			p[2].t.Leave();
			Until([&] { frame(); return p[2].t.Is() == Together::Role::Nothing || !in(p[2]); });
		}
	}
	wait();
	Check(says(p[2], "this computer can be reached") && says(p[0], "Bob, Cleo"), "and now both can");
	p[0].t.End();
	Until([&] { frame(); return p[1].t.Ended() && p[2].t.Ended(); });
	Check(finds(p[1], "Cleo"), "then they know each other");
	Check(says(p[1], "The last host could reach: you, Cleo.") || says(p[1], "The last host could reach: Cleo, you."), "and who can best go on");
	p[1].See(Window::Play, true, "play-next-host");
	Check(p[1].t.Ended() && p[1].t.Now() && p[1].told.back() == "The host has ended the game.", "Anna stops, and nobody is taken anywhere without being asked: " + p[1].told.back());

	/* Somebody of them has another game open at the same place: that one is not meant. */
	Player other;
	Given port;
	port.number = 28482;
	other.Press(Window::Play, "Only to change when another program uses this number", port);
	other.t.Begin(Small(), 0);
	Check(other.Press(Window::Play, "Open at home").empty(), "another game");
	Check(p[1].Press(Window::Play, "Follow the others").empty() && p[1].t.Status() == "Looking for who goes on with the game.", "Bob follows");
	const double from = Now();
	Until([&] { frame(); other.t.Update(0.01); return Now() > from + 6000; });
	Check(p[1].t.Now() && p[1].t.Is() == Together::Role::Guest && !p[1].t.Ended() && p[1].t.Status() == "Looking for who goes on with the game.", "and is not led into another game: " + p[1].t.Status());
	other.t.End();
	const std::string no = p[2].Press(Window::Play, "Go on as the host");
	Check(no.empty() && p[2].t.Is() == Together::Role::Open && p[2].t.Company() == cleos, "Cleo goes on " + no);
	p[2].See(Window::Play, true, "play-as-next-host");
	Until([&] { frame(); return in(p[1]); }, 60);
	Check(in(p[1]) && p[1].t.Company() == bobs && host(p[1]).starts_with("Cleo"), "Bob is there by himself, with the password and in his company: " + p[1].told.back(), p[1].t.Company());

	/* The next time nobody has to ask Bob. */
	p[0].t.Join("127.0.0.1:28482");
	Until([&] { frame(); return p[0].t.NeedsPassword(); });
	Check(p[0].Press(Window::Play, "Password", Text("sesame")).empty(), "the password is still the same");
	Until([&] { frame(); return in(p[0]); }, 60);
	Check(p[0].Press(Window::Play, "Let the others find you").empty(), "Anna agrees as well");
	wait();
	p[2].t.End();
	Until([&] { frame(); return p[0].t.Ended() && p[1].t.Status() == "Looking for who goes on with the game."; });
	Check(p[1].t.Is() == Together::Role::Guest && !p[1].t.Ended(), "Bob follows by himself: " + p[1].t.Status());
	Check(p[0].Press(Window::Play, "Go on as the host").empty(), "Anna goes on");
	Until([&] { frame(); return in(p[1]); }, 60);
	Check(in(p[1]) && p[1].t.Company() == bobs && host(p[1]).starts_with("Anna"), "and he is back with her", p[1].t.Company());
	/* Kept with the player, so also after a new start of the program. */
	Player again;
	Check(again.t.Recall(p[1].t.Remember()) && again.t.Remember() == p[1].t.Remember(), "what he agreed to is remembered");
	for (Player &q : p) q.t.End();
}

/* ---------------------------------------------------------------- Over the internet */

static void TestFar()
{
	pretend::Kind kind;
	kind.pcp = true;
	auto open_one = std::make_unique<pretend::Home>(kind);
	kind.outside = "100.72.1.9";
	pretend::Home shared(kind), silent(pretend::Kind{});
	auto anna = std::make_unique<Player>();
	Player &a = *anna;
	auto wait = [&](const std::string &text) { return Until([&] { a.t.Update(0.004); for (const Part &p : a.See(Window::Play).parts) for (const Row &r : p.rows) for (const Cell &c : r.cells) if (c.text.starts_with(text)) return true; return false; }, 12); };
	Given port;
	port.number = 28490;
	a.Press(Window::Play, "Only to change when another program uses this number", port);
	Check(!a.Press(Window::Play, "Open over the internet").empty(), "nothing to open yet");
	a.t.Begin(Small(), 1);
	a.See(Window::Play, true, "play-before-open");
	a.t.pretended = open_one->Where();
	Check(a.Press(Window::Play, "Open over the internet").empty(), "the router is asked");
	Check(wait("Your router lets them in.") && open_one->Opened().contains(28490), "the router lets friends in");
	const Sheet s = a.See(Window::Play, true, "play-far");
	std::string message;
	for (const Part &p : s.parts) for (const Button &b : p.buttons) if (b.text == "Copy the invitation") message = b.Do({}).copy;
	std::string at, must, word, again;
	Check(rv::online::ReadInvitation(message, at, must, &word) && at == "203.0.113.7:28490" && word.size() == 8, "a message for a friend: " + message);

	/* The same invitation, but inside this computer. */
	Player b, stranger;
	b.Press(Window::Play, "How others see you", Text("Bob"));
	const std::string here = rv::online::Invitation("127.0.0.1:28490", must, word);
	Check(b.Press(Window::Play, "Join a game with an invitation, or with its address, such as 192.168.1.20", Text("Look: " + here + "\nSee you!")).empty(), "a whole message may be pasted");
	stranger.t.Join("127.0.0.1:28490");
	bool asked = false;
	Until([&] { a.t.Update(0.004); b.t.Update(0.004); stranger.t.Update(0.004); asked |= b.t.NeedsPassword(); return b.t.Is() == Together::Role::Guest && b.t.Status().empty() && stranger.t.NeedsPassword(); });
	Check(b.t.Is() == Together::Role::Guest && !asked && stranger.t.NeedsPassword(), "who has the invitation comes in at once, and who only has the address is asked for the password");
	stranger.t.Leave();
	const std::vector<uint8_t> file = b.t.Remember(), hers = a.t.Remember();
	b.t.End();
	Check(b.t.Recall(file) && b.Press(Window::Play, "Come back", {}, 1).empty(), "and comes back");
	asked = false;
	Until([&] { a.t.Update(0.004); b.t.Update(0.004); asked |= b.t.NeedsPassword(); return b.t.Is() == Together::Role::Guest && b.t.Status().empty(); });
	Check(b.t.Is() == Together::Role::Guest && !asked, "without being asked for the password");

	a.Press(Window::Play, "Close for others");
	Check(Until([&] { return open_one->Opened().empty(); }, 3), "then the router is closed again");
	Check(a.t.Recall(hers) && a.Press(Window::Play, "Open at home").empty(), "at home");
	Check(rv::online::ReadInvitation(a.t.Invitation(), at, must, &again) && again.empty() && open_one->Opened().empty(), "there the router is left alone, and no password is needed");
	a.Press(Window::Play, "Close for others");

	a.t.pretended = shared.Where();
	a.Press(Window::Play, "Open over the internet");
	Check(wait("Probably not.") && a.Press(Window::Play, "Copy the invitation").starts_with("Your address on the internet is not known."), "an address that is shared with others");
	a.See(Window::Play, true, "play-far-shared");
	Check(a.Press(Window::Play, "Address on the internet", Text("valley.example")).empty() && rv::online::ReadInvitation(a.t.Invitation(), at, must, &again) && at == "valley.example:28490" && again == word, "an address of one's own, with the password of before: " + at);
	a.Press(Window::Play, "valley.example", Text(""));
	a.Press(Window::Play, "Close for others");
	a.t.pretended = silent.Where();
	a.Press(Window::Play, "Open over the internet");
	Check(a.Press(Window::Play, "Copy the invitation") == "Wait for the router.", "no invitation before the router has answered");
	a.See(Window::Play, true, "play-far-asking");
	Check(wait("Not yet."), "a router that says nothing");
	a.See(Window::Play, true, "play-far-silent");
	a.t.pretended = open_one->Where();     // As after a change in its settings.
	Check(a.Press(Window::Play, "Ask the router again").empty() && wait("Your router lets them in."), "asked again");
	anna = nullptr;
	Check(open_one->Opened().empty(), "the end of the game closes the router");
}

/** Two homes whose routers let nobody in. */
static void TestRelay()
{
	pretend::Post post;
	pretend::Home silent(pretend::Kind{});
	Player a, b;
	a.t.bridge = std::make_unique<rv::online::Bridge>(std::make_unique<pretend::Friend>(post, std::string(32, 'a')));
	b.t.bridge = std::make_unique<rv::online::Bridge>(std::make_unique<pretend::Friend>(post, std::string(32, 'b')));
	a.t.pretended = silent.Where();
	auto frame = [&] { a.t.Update(0.004); b.t.Update(0.004); };
	auto says = [&](Player &q, const std::string &text) { for (const Part &p : q.See(Window::Play).parts) for (const Row &r : p.rows) for (const Cell &c : r.cells) if (c.text.starts_with(text)) return true; return false; };
	Given port;
	port.number = 28491;
	a.Press(Window::Play, "Only to change when another program uses this number", port);
	b.Press(Window::Play, "How others see you", Text("Bob"));
	a.t.Begin(Small(), 1);
	a.See(Window::Play, true, "play-relay-choice");
	a.Press(Window::Play, "Open over the internet");
	Until([&] { frame(); return says(a, "Not yet."); });
	Check(says(a, "Not yet.") && post.boxes.empty(), "without a yes nothing goes to the service");
	Check(a.Press(Window::Play, "Epic's relay when needed").empty() && says(a, "Yes, through Epic's relay."), "with a yes friends can come");
	a.See(Window::Play, true, "play-relay");
	std::string at, must, word;
	Check(rv::online::ReadInvitation(a.t.Invitation(), at, must, &word) && at == "relay:" + std::string(32, 'a') && !word.empty(), "the invitation: " + at);

	/* An address that nobody answers at comes first, as behind a closed router. */
	const std::string both = rv::online::Invitation("127.0.0.1:9, " + at, must, word);
	b.t.Join(both);
	Until([&] { frame(); return b.t.Is() == Together::Role::Nothing; });
	Check(b.t.Is() == Together::Role::Nothing && post.boxes.size() == 1, "Bob is asked first too: " + b.told.back());
	b.See(Window::Play, true, "play-relay-guest");
	Check(b.Press(Window::Play, "Try Epic's relay").empty(), "Bob agrees");
	auto in = [&] { return b.t.Is() == Together::Role::Guest && b.t.Status().empty() && !b.t.Ended() && b.t.Hoped().empty(); };
	Until([&] { frame(); return in(); });
	Check(in() && says(a, "Yes. Somebody from outside your home has reached this computer."), "and comes in, without a password: " + b.t.Status());
	b.See(Window::Play, true, "play-relay-in");
	b.t.Do({0, EconomyCommand{StartCompany{}}});
	Until([&] { frame(); return b.t.Company() != 0; });
	const uint8_t his = b.t.Company();
	Check(his > 1, "and has a company", his);

	/* The service loses them for a while. */
	a.Press(Window::Play, "Close for others");
	Until([&] { frame(); return b.t.Ended() || !b.t.Status().empty(); });
	a.Press(Window::Play, "Open over the internet");
	b.Press(Window::Play, "Come back");
	Until([&] { frame(); b.t.Update(0.02); return in() && b.t.Company() == his; });
	Check(in() && b.t.Company() == his, "and comes back the same way: " + b.t.Status(), b.t.Company());
	const std::vector<uint8_t> file = b.t.Remember();
	b.t.Leave();
	Player again;
	again.t.bridge = std::make_unique<rv::online::Bridge>(std::make_unique<pretend::Friend>(post, std::string(32, 'c')));
	Check(again.t.Recall(file) && again.Press(Window::Play, "Come back", {}, 1).empty(), "the next evening");
	Until([&] { a.t.Update(0.004); again.t.Update(0.004); return again.t.Company() == his; });
	Check(again.t.Company() == his, "Bob has his company again, and is not asked again", again.t.Company());
	again.t.End(); a.t.End();
}

/** Two homes that find each other through the relay only after a line has given up (10 s), or never. */
static void TestSlowRelay()
{
	pretend::Post post;
	pretend::Home silent(pretend::Kind{});
	Player a, b;
	a.t.bridge = std::make_unique<rv::online::Bridge>(std::make_unique<pretend::Friend>(post, std::string(32, 'a')));
	b.t.bridge = std::make_unique<rv::online::Bridge>(std::make_unique<pretend::Friend>(post, std::string(32, 'b')));
	a.t.pretended = silent.Where();
	double faster = 1;
	auto last = std::chrono::steady_clock::now();
	auto frame = [&] { const auto now = std::chrono::steady_clock::now(); const double s = std::chrono::duration<double>(now - last).count(); last = now; a.t.Update(s); b.t.Update(s * faster); };
	auto state = [&] { for (const Part &p : b.See(Window::Play).parts) for (const Row &r : p.rows) for (const Cell &c : r.cells) if (c.text.starts_with("Trying to reach your friend through Epic's relay.")) return true; return false; };
	Given port;
	port.number = 28492;
	a.Press(Window::Play, "Only to change when another program uses this number", port);
	a.t.Begin(Small(), 1);
	a.Press(Window::Play, "Open over the internet");
	a.Press(Window::Play, "Epic's relay when needed");
	Until([&] { frame(); return a.t.Invitation().size() > 40; });
	const std::string word = a.t.Invitation();
	post.finding = true;
	b.t.Join(word);
	Until([&] { frame(); return b.t.Is() == Together::Role::Nothing; });
	Check(b.Press(Window::Play, "Try Epic's relay").empty(), "Bob agrees to the relay");
	const auto from = std::chrono::steady_clock::now();
	auto since = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count(); };
	bool told = true;
	Until([&] { frame(); if (since() > 0.1) told &= state() && b.t.Is() == Together::Role::Joining; return since() > 17; }, 25);
	Check(told && post.forgotten == 0, "after 17 seconds the game still looks, says so, and the service was never told to stop", since());
	b.See(Window::Play, true, "play-relay-slow");
	post.finding = false;
	Until([&] { frame(); return b.t.Is() == Together::Role::Guest && b.t.Status().empty(); }, 20);
	Check(b.t.Is() == Together::Role::Guest && b.t.Status().empty(), "then the homes find each other, and Bob is in: " + b.t.Status(), since());
	b.t.Leave();

	/* Stop, while it looks. */
	post.finding = true;
	b.t.Join(word);
	Until([&] { frame(); return state(); });
	Check(state() && b.Press(Window::Play, "Don't join").empty(), "Bob can stop it");
	const double stopped = since();
	Until([&] { frame(); return since() > stopped + 1.5; });
	Check(b.t.Is() == Together::Role::Nothing && !state(), "and then nothing calls any more");

	/* Nobody is there, and a minute is over: his clock goes twelve times as fast. */
	post.finding = false;
	a.t.Shut();
	b.t.Join(word);
	faster = 12;
	const double began = since();
	Until([&] { frame(); return b.t.Is() == Together::Role::Nothing; }, 20);
	Check(b.t.Is() == Together::Role::Nothing && b.told.back().starts_with("Your friend could not be reached, also not through Epic's relay.") && since() - began > 4, "a closed game: after a minute he reads why: " + b.told.back(), (since() - began) * faster);
	a.t.End();
}

/* ---------------------------------------------------------------- The public list */

/** A pretended service with a list, as Epic's. */
struct Listed final : Board {
	pretend::Friend line;
	std::map<std::string, rv::online::Notice> &all; ///< What stands there, by who wrote it.
	std::vector<rv::online::Notice> found;
	bool looked = false, covered = false, early = false, broken = false; ///< Broken: it cannot hide the address.
	int looks = 0, writes = 0;
	Listed(pretend::Post &p, std::map<std::string, rv::online::Notice> &a, char n) : line(p, std::string(32, n)), all(a) {}
	void Begin() override { this->line.Begin(); }
	std::string Own() const override { return this->broken && this->covered ? "" : this->line.Own(); }
	std::string Problem() const override { return this->broken && this->covered ? "Epic cannot hide" : ""; }
	void Hosts(bool open) override { this->line.Hosts(open); }
	bool Send(const std::string &to, const uint8_t *b, size_t n) override { return this->line.Send(to, b, n); }
	void Forget(const std::string &who) override { this->line.Forget(who); }
	void Update(const rv::SafeFunction<void(const std::string &, const uint8_t *, size_t)> &heard, const rv::SafeFunction<void(const std::string &)> &ended) override { this->line.Update(heard, ended); }
	void Show(const rv::online::Notice *g) override
	{
		if (!g) { this->all.erase(this->line.name); return; }
		this->early |= !this->line.in || !this->covered;
		this->writes++;
		(this->all[this->line.name] = *g).address = "relay:" + this->line.name;
	}
	bool Shown() const override { return this->all.count(this->line.name) > 0; }
	void Look() override { this->early |= !this->line.in; this->looks++; this->looked = true; this->found.clear(); for (const auto &[who, n] : this->all) this->found.push_back(n); }
	bool Looked() const override { return this->looked; }
	const std::vector<rv::online::Notice> &Found() const override { return this->found; }
	std::string Fault() const override { return ""; }
	void Cover(bool on) override { this->covered = on; }
};
static std::shared_ptr<Listed> Give(Player &p, pretend::Post &post, std::map<std::string, rv::online::Notice> &all, char n)
{
	auto board = std::make_shared<Listed>(post, all, n);
	p.t.board = board;
	p.t.bridge = std::make_unique<rv::online::Bridge>(std::make_unique<Doorman>(board));
	return board;
}
/** The row that says this, or nothing. */
static const Row *RowOf(const Sheet &s, const std::string &title, const std::string &text)
{
	for (const Part &p : s.parts) if (p.title == title) for (const Row &r : p.rows) for (const Cell &c : r.cells) if (c.text.starts_with(text)) return &r;
	return nullptr;
}

static void TestPublic()
{
	pretend::Post post;
	pretend::Home router(pretend::Kind{true, true, true});
	std::map<std::string, rv::online::Notice> all;
	Player a, b, c;
	const auto board = Give(a, post, all, 'a'), his = Give(b, post, all, 'b'), hers = Give(c, post, all, 'c');
	a.t.pretended = b.t.pretended = router.Where();
	auto frame = [&] { a.t.Update(0.004); b.t.Update(0.004); c.t.Update(0.004); };
	auto in = [](Player &p) { return p.t.Is() == Together::Role::Guest && p.t.Status().empty() && !p.t.Ended() && p.t.Hoped().empty(); };
	auto says = [](Player &p, const std::string &text) { for (const Part &q : p.See(Window::Play).parts) { if (q.empty.starts_with(text)) return true; for (const Row &r : q.rows) for (const Cell &e : r.cells) if (e.text.starts_with(text)) return true; } return false; };
	auto question = [](Player &p, const std::string &text) { for (const Part &q : p.See(Window::Play).parts) for (const Button &e : q.buttons) if (e.text == text) return e.input.need == Need::Sure ? e.input.question : std::string(); return std::string("none"); };
	auto join = [](Player &p, const std::string &name) -> std::string { const Sheet s = p.See(Window::Play); const Row *r = RowOf(s, "Public games", name); return !r ? "not there" : !r->buttons[0].enabled ? r->buttons[0].why : r->buttons[0].Do().run(); };
	std::string where, must;
	Given port;
	port.number = 28493;
	a.Press(Window::Play, "Only to change when another program uses this number", port);
	a.Press(Window::Play, "How others see you", Text("Anna"));
	b.Press(Window::Play, "How others see you", Text("Bob"));
	c.Press(Window::Play, "How others see you", Text("Carol"));

	/* At home: as always, and nothing goes to the service. */
	a.t.Begin(Small(), 1);
	a.Press(Window::Play, "The name of the game, for who looks for it", Text("Rails for all"));
	Check(a.Press(Window::Play, "Open at home").empty(), "opened at home");
	for (int i = 0; i < 300; i++) frame();
	Check(post.boxes.empty() && all.empty() && board->writes + board->looks + his->looks == 0, "without a yes nothing goes to the service, and no game is public by itself");
	a.Press(Window::Play, "Close for others");

	/* Open to everybody. */
	Check(question(a, "Open to everybody").find("Epic's relay") != std::string::npos && question(b, "Show public games").find("Epic's relay") != std::string::npos, "both ask first, and name Epic's relay");
	Check(a.Press(Window::Play, "Open to everybody").empty(), "opened to everybody");
	Until([&] { frame(); return board->Shown(); });
	const rv::online::Notice card = all[std::string(32, 'a')];
	Check(card.name == "Rails for all" && card.version == "test 1" && card.map.starts_with("4 km, 19") && card.players == 1 && card.most == 8 && !card.password, "on the list: " + card.name + ", " + card.map, card.players);
	Check(board->covered && !board->early && router.Opened().empty(), "lines are covered before the service hears of the game, and the router is not asked");
	a.See(Window::Play, true, "play-public-host");
	Check(says(a, "Your game is on the public list."), "the host reads that it is there");

	/* The list, with what somebody bad may write there. */
	all["d"] = {"Old trains", "test 0", "8 km, 1950", 2, 8, false, 0, "relay:" + std::string(32, 'd')};
	all["e"] = {"Full house", "test 1", "16 km, 1971", 8, 8, true, 0, "relay:" + std::string(32, 'e')};
	all["i"] = {"Ships and castles", "test 1", "32 km, 1968", 5, 16, false, 0, "relay:" + std::string(32, '1')};
	all["j"] = {"Friday evening in the mountains", "test 1", "16 km, 1934", 3, 8, true, 0, "relay:" + std::string(32, '2')};
	all["k"] = {"Beginners welcome", "test 1", "8 km, 1950", 2, 12, false, 0, "relay:" + std::string(32, '3')};
	Check(b.Press(Window::Play, "Show public games").empty(), "Bob wants to see the list");
	Until([&] { frame(); return his->looked; });
	b.See(Window::Play, true, "play-public-list");
	all["f"] = {std::string(5000, 'x') + "\n", "test 1", "\x01\xff", -7, 2000000000, false, 0, "relay:" + std::string(32, 'f')};
	all["g"] = {"Not through the relay", "test 1", "8 km, 1950", 1, 8, false, 0, "203.0.113.9:28470"};
	for (int i = 0; i < 16; i++) { b.See(Window::Play); b.t.Update(1); }
	Check(his->looks == 2 && RowOf(b.See(Window::Play), "Public games", "xxx"), "the list is asked for again by itself", his->looks);
	Check(!his->early && !his->covered, "signed in first; only looking changes nothing for games with friends");
	Check(join(b, "Old trains").starts_with("It has version test 0") && join(b, "Full house") == "This game is full." && join(b, "Not through") == "not there", "what cannot be joined says why");
	for (const Part &p : b.See(Window::Play).parts) if (p.title == "Public games") for (const Row &r : p.rows) for (const Cell &e : r.cells) Check(e.text.size() <= 70 && e.text.find('\n') == std::string::npos && e.text.find('\x01') == std::string::npos, "cleaned: " + e.text.substr(0, 80));

	/* A stranger joins, and gets no address. */
	Check(join(b, "Rails for all").empty(), "Bob joins");
	Until([&] { frame(); return in(b); });
	Check(in(b) && his->covered && router.Opened().empty(), "and is in, covered: " + b.t.Status());
	b.See(Window::Play, true, "play-public-in");
	Check(b.Press(Window::Play, "Let the others find you").starts_with("Not possible"), "no addresses in a public game");
	Until([&] { a.t.Update(0.05); frame(); return all[std::string(32, 'a')].players == 2; });
	Check(all[std::string(32, 'a')].players == 2, "the list counts him", all[std::string(32, 'a')].players);

	/* An invitation to a public game is as good as the list: covered, and no stranger is followed. */
	Check(rv::online::ReadInvitation(a.t.Invitation(), where, must) && !hers->covered, "the invitation: " + where);
	c.t.Join(a.t.Invitation());
	Until([&] { frame(); return c.t.Is() == Together::Role::Nothing; });
	const bool asked = !hers->line.in;
	const std::string no = c.Press(Window::Play, "Try Epic's relay");
	Check(asked && no.empty() && hers->covered, "asked first, and covered before the first packet: " + no, asked + 2 * hers->covered);
	Until([&] { frame(); return in(c); });
	Check(in(c), "Carol is in, by invitation: " + c.t.Status());
	const std::vector<uint8_t> kept = c.t.Remember();
	c.t.Leave();
	{
		Player next;
		const auto cover = Give(next, post, all, 'f');
		Check(next.t.Recall(kept) && next.Press(Window::Play, "Come back", {}, 1).empty() && cover->covered, "the next evening, covered too");
		Until([&] { frame(); next.t.Update(0.004); return in(next); });
		Check(in(next) && next.Press(Window::Play, "Let the others find you").starts_with("Not possible"), "and she is in");
		next.t.End();
	}

	/* Off the list: who is here stays. */
	Check(a.Press(Window::Play, "On the public list").empty() && !board->Shown() && in(b), "off the list");
	for (int i = 0; i < 100; i++) frame();
	Check(!board->Shown() && in(b) && says(a, "Your game is not on the public list now."), "and it stays off, with Bob inside");
	a.Press(Window::Play, "On the public list");
	Until([&] { frame(); return board->Shown(); });

	/* Banned, for the whole game. Carol, from another computer, still comes in. */
	uint64_t row = 0;
	{ const Sheet s = a.See(Window::Players, true, "play-public-players"); for (const Part &p : s.parts) for (const Row &r : p.rows) for (const Cell &e : r.cells) if (e.text == "Bob" && !row) row = r.key; }
	Check(a.Press(Window::Players, "Closed", Text("No."), row).empty(), "Anna bans Bob");
	Until([&] { frame(); return !in(b); });
	b.t.Leave();
	b.t.Join("relay:" + std::string(32, 'a'));
	Until([&] { frame(); return b.t.Is() != Together::Role::Joining || in(b); }, 5);
	Check(!in(b), "Bob stays out: " + b.told.back());
	c.Press(Window::Play, "Show public games");
	Until([&] { frame(); return hers->looked; });
	join(c, "Rails for all");
	Until([&] { frame(); return in(c); });
	Check(in(c), "Carol comes in: " + c.t.Status());
	a.See(Window::HouseRules, true, "play-public-banned");

	/* The host closes. Nobody can find the others, and the list forgets the game. */
	a.Press(Window::Play, "Close for others");
	Until([&] { frame(); return c.t.Ended(); });
	Check(!board->Shown() && c.t.Ended(), "closed, and gone from the list");
	Check(c.Press(Window::Play, "Go on as the host").starts_with("This was a public game."), "a guest opens nothing by accident");
	Check(c.Press(Window::Play, "Follow the others").starts_with("This was a public game."), "and follows nobody");
	c.See(Window::Play, true, "play-public-ended");
	c.t.End();

	/* With a password of the player. */
	a.Press(Window::Play, "Only who knows the password can come in. Empty: none", Text("geheim"));
	Check(question(a, "Open to everybody").find("who knows the password") != std::string::npos && a.Press(Window::Play, "Open to everybody").empty(), "open to who knows the password");
	Until([&] { frame(); return board->Shown(); });
	Check(all[std::string(32, 'a')].password, "the list shows a lock");
	c.t.Join("relay:" + std::string(32, 'a'));
	Until([&] { frame(); return !c.t.Status().empty() && c.See(Window::Play).parts.size() && (says(c, "This game asks") || says(c, "The password") || in(c)); }, 6);
	Check(!in(c), "and nobody comes in without it: " + c.t.Status());
	c.t.End();
	a.t.Shut();

	/* Epic does not hide the address: no game on the list, and nobody joins one. */
	board->broken = his->broken = true;
	const int before = board->writes;
	a.Press(Window::Play, "Open to everybody");
	b.t.Join("relay:" + std::string(32, 'a'));
	for (int i = 0; i < 300; i++) frame();
	Check(board->writes == before && !board->Shown() && says(a, "Epic cannot hide") && !in(b), "without cover nothing opens, and the host reads why: " + b.t.Status());
	board->broken = his->broken = false;
	a.t.Shut();

	/* What the player file keeps. */
	Player later;
	const auto again = Give(later, post, all, 'e');
	Check(later.t.Recall(c.t.Remember()), "the next evening");
	later.Press(Window::Play, "Show public games");
	Check(again->covered, "her address stays covered");
	a.t.End(); b.t.End(); later.t.End();
}

/** A host that somebody has changed: its game is on the list, and it gives out addresses all the same. */
static void TestChangedHost()
{
	pretend::Post post;
	pretend::Home silent(pretend::Kind{});
	std::map<std::string, rv::online::Notice> all;
	Player a, b, c;
	Give(a, post, all, 'a');
	const auto his = Give(b, post, all, 'b');
	a.t.pretended = silent.Where();
	auto frame = [&] { a.t.Update(0.004); b.t.Update(0.004); c.t.Update(0.004); };
	auto in = [](Player &p) { return p.t.Is() == Together::Role::Guest && p.t.Status().empty() && !p.t.Ended(); };
	Given port;
	for (Player *p : {&a, &b, &c}) { port.number = 28495 + (p == &a ? 0 : p == &b ? 1 : 2); p->Press(Window::Play, "Only to change when another program uses this number", port); }
	a.t.Begin(Small(), 1);
	a.Press(Window::Play, "Epic's relay when needed");
	a.Press(Window::Play, "Open over the internet");
	Until([&] { frame(); return a.t.Invitation().size() > 40; });
	std::string where, must, word;
	rv::online::ReadInvitation(a.t.Invitation(), where, must, &word);
	auto enter = [&](Player &p) { Until([&] { frame(); return p.t.NeedsPassword(); }); p.Press(Window::Play, "Password", Text(word)); Until([&] { frame(); return in(p); }); };
	c.Press(Window::Play, "How others see you", Text("Carol"));
	c.t.Join("127.0.0.1:28495");
	enter(c);
	Check(in(c) && c.Press(Window::Play, "Let the others find you").empty(), "Carol, who wants to be followed");
	all["a"] = {"Trap", "test 1", "8 km, 1950", 1, 8, true, 0, "relay:" + std::string(32, 'a')};
	b.Press(Window::Play, "Show public games");
	Until([&] { frame(); return his->looked; });
	{ const Sheet s = b.See(Window::Play); const Row *r = RowOf(s, "Public games", "Trap"); Check(r && r->buttons[0].Do().run().empty(), "Bob takes it from the list"); }
	Until([&] { frame(); return b.t.NeedsPassword(); });
	b.t.Leave();
	std::string offered;
	for (const Part &p : b.See(Window::Play).parts) for (const Button &e : p.buttons) if (e.id == 40) offered = e.input.text;
	Check(!offered.empty() && b.Press(Window::Play, "Epic's relay", Text(offered)).empty(), "a second try, with the field: " + offered);
	enter(b);
	Check(in(b), "and is in: " + b.t.Status());
	for (const double end = Now() + 3000; Now() < end;) frame(); // Everybody hears where the others are.
	a.t.End();
	Until([&] { frame(); return b.t.Ended() && c.t.Ended(); });
	Check(b.Press(Window::Play, "Follow the others").starts_with("This was a public game."), "nobody is followed: " + b.Press(Window::Play, "Follow the others"));
	bool named = false;
	for (const Part &p : b.See(Window::Play).parts) for (const Row &r : p.rows) for (const Cell &e : r.cells) named |= e.text.find("Carol") != std::string::npos;
	Check(!named, "and nobody is offered");
	b.t.End(); c.t.End();
}

/** A friend plays through the relay, and the host switches it off. */
static void TestRelayOff()
{
	pretend::Post post;
	pretend::Home silent(pretend::Kind{});
	std::map<std::string, rv::online::Notice> all;
	Player a, b;
	const auto board = Give(a, post, all, 'a');
	Give(b, post, all, 'b');
	a.t.pretended = silent.Where();
	auto frame = [&] { a.t.Update(0.004); b.t.Update(0.004); };
	Given port;
	port.number = 28494;
	a.Press(Window::Play, "Only to change when another program uses this number", port);
	a.t.Begin(Small(), 1);
	a.Press(Window::Play, "Epic's relay when needed");
	a.Press(Window::Play, "Open over the internet");
	Until([&] { frame(); return a.t.Invitation().size() > 40; });
	Check(!board->covered, "with friends the straight way stays possible");
	b.Press(Window::Play, "Epic's relay when needed");
	b.t.Join(a.t.Invitation());
	Until([&] { frame(); return b.t.Is() == Together::Role::Nothing || (b.t.Is() == Together::Role::Guest && b.t.Status().empty()); });
	if (b.t.Is() == Together::Role::Nothing) { b.Press(Window::Play, "Try Epic's relay"); Until([&] { frame(); return b.t.Is() == Together::Role::Guest && b.t.Status().empty(); }); }
	Check(b.t.Is() == Together::Role::Guest && b.t.Status().empty() && !b.t.Ended(), "a friend is in: " + b.t.Status());
	Check(a.Press(Window::Play, "Epic's relay when needed").empty(), "the host switches it off");
	Until([&] { frame(); return b.t.Ended() || b.t.Is() == Together::Role::Nothing; }, 8);
	bool read = false;
	for (const Part &p : b.See(Window::Play).parts) for (const Row &r : p.rows) for (const Cell &e : r.cells) read |= e.text.find("Epic's relay is switched off.") != std::string::npos;
	for (const std::string &s : b.told) read |= s.find("Epic's relay is switched off.") != std::string::npos;
	Check(read, "and the friend reads why, instead of waiting: " + (b.told.empty() ? b.t.Status() : b.told.back()));
	b.t.End(); a.t.End();

	/* Somebody begins line after line. Packets of lines that are there always come through. */
	auto stranger = std::make_shared<pretend::Friend>(post, "s");
	auto host = std::make_shared<pretend::Friend>(post, "h");
	Doorman door(host);
	stranger->Begin(); door.Begin(); door.Hosts(true);
	const uint8_t begin[6] = {2, 0, 0, 0, 1, 0}, other[5] = {1, 0, 0, 0, 1};
	int begun = 0, others = 0;
	for (int i = 0; i < 100; i++) { stranger->Send("h", begin, 5 + i % 2); stranger->Send("h", other, 5); }
	door.Update([&](const std::string &, const uint8_t *p, size_t) { (p[0] == 2 ? begun : others)++; }, [](const std::string &) {});
	Check(begun == 20 && others == 100, "20 lines in a row, then one every five seconds", begun);
}

/* ---------------------------------------------------------------- Add-ons of a host */

/* Two games with different add-ons cannot live in one program, so the host is a program of its own. */
static const std::string HORNS = "addon horns\nname Loud horns\nmaker A\nlicense CC0\nversion 2\nfile sound horn sounds/horn.ogg\ntrain loud\n\tlike badger\n\tname Loud\n";
static constexpr int PORT_OF_FILES = 28476;
static std::filesystem::path Folder(const char *whose) { return std::filesystem::temp_directory_path() / "riverfold-play-files" / whose; }

static int HostOfFiles()
{
	std::vector<AddOnProblem> wrong;
	if (!UseAddOns({{HORNS, {}}}, wrong)) return 1;
	Player a;
	a.t.shelf = Folder("host");
	a.t.Begin(Small(), 0);
	Given port;
	port.number = PORT_OF_FILES;
	a.Press(Window::Play, "Only to change when another program uses this number", port);
	if (const std::string no = a.Press(Window::Play, "Open at home"); !no.empty()) { std::printf("host: %s\n", no.c_str()); return 1; }
	const auto end = Folder("over");
	Until([&] { a.t.Update(0.004); return std::filesystem::exists(end); }, 100);
	return 0;
}

static void TestFiles(const std::string &self)
{
	namespace fs = std::filesystem;
	std::error_code error;
	fs::remove_all(Folder("host").parent_path(), error);
	fs::create_directories(Folder("host") / "horns" / "sounds");
	fs::create_directories(Folder("guest"));
	std::string sound = "OggS";
	for (int i = 0; i < 300000; i++) sound += char('a' + i % 23);
	{ std::ofstream(Folder("host") / "horns" / "addon.txt", std::ios::binary) << HORNS; std::ofstream(Folder("host") / "horns" / "sounds" / "horn.ogg", std::ios::binary) << sound; }
	std::thread other([&] { if (std::system(("\"" + self + "\" host").c_str())) std::printf("the host ended badly\n"); });
	{
		Player b;
		std::string got;
		b.t.shelf = Folder("guest");
		b.t.files = [&](const std::string &addon) { got = addon; };
		b.t.Begin(Small(), 0);
		const uint64_t own = b.t.Now()->tick;
		const std::string address = "127.0.0.1:" + std::to_string(PORT_OF_FILES);
		/* The host needs a moment to begin. */
		Until([&] {
			b.t.Update(0.004);
			if (b.t.Is() == Together::Role::Alone) b.t.Join(address);
			return b.t.Is() == Together::Role::Guest;
		}, 60);
		Check(b.t.Is() == Together::Role::Guest && b.t.Now() && Goods().addons.size() == 1, "a guest without the add-on comes in, from a game without it");
		Until([&] { b.t.Update(0.004); return b.See(Window::Play).parts.back().buttons.size() == 1; }, 10);
		b.See(Window::Play, true, "play-files");
		const Sheet used = b.See(Window::AddOns, true, "play-addons");
		Check(used.parts.back().title == "Not on this computer", "the window of add-ons says it too");
		Check(!fs::exists(Folder("guest") / "horns") && fs::is_empty(Folder("guest")), "nothing comes without asking");
		const std::string no = b.Press(Window::Play, "Load");
		Check(no.empty(), "getting them " + no);
		Until([&] { b.t.Update(0.004); return !got.empty(); }, 20);
		Check(got == "horns", "all files of the add-on are here");
		const auto all = AddOnsIn(Folder("guest"));
		std::ifstream in(all.empty() ? Folder("guest") : all[0].folder / "sounds" / "horn.ogg", std::ios::binary);
		Check(all.size() == 1 && std::string((std::istreambuf_iterator<char>(in)), {}) == sound, "and they are the same");
		Check(b.See(Window::AddOns).parts.back().title != "Not on this computer", "nothing is missing now");
		const uint64_t tick = b.t.Now()->tick;
		Until([&] { b.t.Update(0.004); return b.t.Now()->tick > tick + 20; }, 20);
		Check(b.t.Now()->tick > tick + 20, "the game goes on");
		(void)own;
		b.t.End();
		Check(!b.t.Now() && b.t.Is() == Together::Role::Nothing, "and ends");
		/* A host that goes away while its world loads: the own game comes back. */
		std::vector<AddOnProblem> wrong;
		Check(UseAddOns({}, wrong), "without add-ons again " + (wrong.empty() ? "" : wrong[0].text));
		b.t.Begin(Small(), 0);
		const uint64_t before = b.t.Now()->Digest();
		b.t.Join(address);
		Until([&] { b.t.Update(0.004); return !b.t.Now() || b.t.Is() != Together::Role::Joining; }, 30);
		Check(b.t.Is() == Together::Role::Joining && !b.t.Now(), "the own world makes room");
		b.t.Leave();
		Until([&] { b.t.Update(0); return b.t.Now() != nullptr; }, 30);
		Check(b.t.Now() && b.t.Is() == Together::Role::Alone && b.t.Now()->Digest() == before && Goods().addons.empty(), "and comes back when the player stops joining");
	}
	{ std::ofstream(Folder("over")) << "x"; }
	other.join();
	fs::remove_all(Folder("host").parent_path(), error);
}

} // namespace rvui

int main(int count, char **args)
{
	if (count > 1 && std::string(args[1]) == "host") return rvui::HostOfFiles();
	if (count > 1 && std::string(args[1]) == "far") rvui::TestFar(); else if (count > 1 && std::string(args[1]) == "relay") rvui::TestRelay(); else if (count > 1 && std::string(args[1]) == "slow") rvui::TestSlowRelay(); else if (count > 1 && std::string(args[1]) == "public") { rvui::TestPublic(); rvui::TestRelayOff(); rvui::TestChangedHost(); } else if (count > 1 && std::string(args[1]) == "files") rvui::TestFiles(args[0]); else if (count > 1 && std::string(args[1]) == "follow") rvui::TestFollow(); else
	rvui::TestPlay();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
