// The tools for makers: every kind of thing in busy worlds, the commands of the console, strange input, and a world that stays the same.
#include "look.h"
#include "rvui/console.h"
#include "rvui/keys.h"
#include "rvui/likes.h"
#include "rvui/makers.h"
#include "rvui/pace.h"
#include "rvui/vehicles.h"
#include "rv/addon.h"
#include "rv/property.h"
#include "rv/woods.h"
#include <deque>

namespace rvui {

static std::shared_ptr<const Taste> On(bool on = true) { auto t = std::make_shared<Taste>(); t->makers = on; return t; }
static Ask First(const World &w, bool on = true) { Ask a; a.taste = On(on); a.company = w.Money()->companies.begin()->first; return a; }

/** Goes from thing to thing over all links. */
static void TestThings(const World &w, const char *name, std::set<int> &kinds)
{
	const uint64_t before = w.Digest();
	const Ask from = First(w);
	std::deque<Ask> todo;
	std::set<std::string> seen;
	std::map<int, int> many, looked;
	auto add = [&](const Ask &a) {
		std::string key = std::to_string(a.kind) + "/" + std::to_string(a.about) + "/" + std::to_string(a.other);
		if (Sort(a.kind) == Sort::Land || Sort(a.kind) == Sort::Object || Sort(a.kind) == Sort::Nothing) key += "/" + std::to_string(a.Filter(0)) + "/" + std::to_string(a.Filter(1));
		if (seen.insert(key).second && many[a.kind]++ < (Sort(a.kind) == Sort::Nothing ? 3000 : 250)) todo.push_back(a);
	};
	/* Where the walk begins: all kinds that can be found without another one. */
	for (auto &[id, c] : w.Money()->companies) add(InspectOf(from, Sort::Company, id));
	for (auto &[id, t] : w.Cities()->list) add(InspectOf(from, Sort::Town, id));
	for (auto &[id, s] : w.Stops()->all) add(InspectOf(from, Sort::Station, id));
	for (auto &[id, t] : w.Rail()->trains) add(InspectOf(from, Sort::Train, id));
	for (auto &[id, t] : w.Roads()->vehicles) add(InspectOf(from, Sort::Road, id));
	for (auto &[id, t] : w.Fleet()->ships) add(InspectOf(from, Sort::Ship, id));
	for (auto &[id, t] : w.Air()->planes) add(InspectOf(from, Sort::Plane, id));
	for (auto &[id, t] : w.Rail()->Plan()->depots) add(InspectOf(from, Sort::Depot, id));
	for (auto &[id, t] : w.Rail()->Plan()->signals) add(InspectOf(from, Sort::Signal, id));
	for (auto &[id, t] : w.Roads()->Plan()->yards) add(InspectOf(from, Sort::Yard, id));
	for (auto &[id, t] : w.Fleet()->Harbour()->yards) add(InspectOf(from, Sort::Shipyard, id));
	for (auto &[id, t] : w.Fleet()->Harbour()->buoys) add(InspectOf(from, Sort::Buoy, id));
	for (auto &[id, t] : w.Bought()->walls) add(InspectOf(from, Sort::Wall, id));
	for (const EdgePtr &e : w.Net()->edges) if (e) add(InspectAt(from, e->path.At(e->Length() / 2)));
	for (const Landmark *l : MarksIn(*w.Map(), w.Bought().get(), {-1e5, -1e5}, {1e5, 1e5})) add(InspectAt(from, l->p));
	int i = 0;
	for (auto &[cell, list] : w.Homes()->Cells()) for (const BuildingPtr &b : *list) if (i++ % 7 == 0) add(InspectAt(from, b->p.XY()));
	for (int x = -10; x <= 10; x++) for (int y = -10; y <= 10; y++) add(InspectAt(from, {x * 390.0, y * 390.0}));

	int gone = 0;
	std::map<std::string, int> wrong;
	double slowest = 0;
	while (!todo.empty()) {
		Ask a = todo.front();
		todo.pop_front();
		const auto start = std::chrono::steady_clock::now();
		const Sheet s = Make(w, a);
		slowest = std::max(slowest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
		if (s.gone) { gone++; if (gone < 5) std::printf("     gone: %d %u %u\n", a.kind, a.about, a.other); continue; }
		if (Sort(a.kind) == Sort::Nothing) { if (!s.is) wrong["nothing found"]++; else { a = *s.is; if (Make(w, a).stamp != s.stamp) wrong["another window when it is found"]++; } }
		if (const std::string bad = Wrong(s, a); !bad.empty()) wrong[std::string("kind ") + std::to_string(a.kind) + ": " + bad]++;
		if (!looked[a.kind]++) { Keep(s, std::string("inspect-") + name + "-" + std::to_string(a.kind)); if (std::getenv("SHOW")) Show(s); }
		kinds.insert(a.kind);
		const std::string text = PlainText(s);
		if (text.size() < 40) wrong["little to copy"]++;
		auto follow = [&](const Act &act) { if (!act.commands.empty()) wrong["a command"]++; if (act.go && act.go->window == Window::Inspect) add(*act.go); else if (act.go && Make(w, *act.go).gone) wrong["its window is gone, kind " + std::to_string(a.kind)]++; };
		for (const Part &p : s.parts) { for (const Button &b : p.buttons) follow(b.act); for (const Row &r : p.rows) { if (r.act) follow(*r.act); for (const Cell &c : r.cells) if (c.act) follow(*c.act); } }
	}
	for (auto &[what, n] : wrong) std::printf("     %d times: %s\n", n, what.c_str());
	std::string all;
	int sum = 0;
	for (auto &[kind, n] : looked) { all += " " + std::to_string(kind) + ":" + std::to_string(n); sum += n; }
	std::printf("     %s:%s, slowest %.1f ms\n", name, all.c_str(), slowest);
	Check(wrong.empty() && !gone, "all things in this world can be looked at", sum);
	Check(w.Digest() == before, "and the world stays the same");

	/* What lies at a place is really that thing. */
	int good = 0, of = 0;
	auto at = [&](Vec2 p, Sort sort, uint32_t id) { of++; const Ask a = Under(w, from, p); good += Sort(a.kind) == sort && a.about == id; };
	for (auto &[id, t] : w.Fleet()->ships) if (t.state != TrainState::InDepot && of < 30) at(t.p, Sort::Ship, id);
	for (auto &[id, t] : w.Air()->planes) if (t.state != TrainState::InDepot && !t.Aloft() && of < 60) at(t.p, Sort::Plane, id);
	for (auto &[id, t] : w.Roads()->vehicles) { Vec3 p; if (of < 130 && w.Roads()->Point(t, t.body / 2, p)) at(p.XY(), Sort::Road, id); }
	for (auto &[id, t] : w.Rail()->trains) { Vec3 a, b; if (of < 200 && t.Moves() && w.Rail()->Pose(t, 0, 0, a, b)) at({(a.x + b.x) / 2, (a.y + b.y) / 2}, Sort::Train, id); }
	Check(good >= of * 0.9, "a click takes the vehicle below it", double(good) / std::max(of, 1));
}

static void TestWindows(const World &w)
{
	const Ask on = First(w), off = First(w, false);
	int buttons = 0, without = 0, bad = 0;
	auto see = [&](Window window, uint8_t kind, uint32_t about, std::vector<int32_t> filter = {}) {
		for (const Ask &first : {on, off}) {
			Ask a = first;
			a.window = window; a.kind = kind; a.about = about; a.filter = filter;
			const Sheet s = Make(w, a);
			if (s.gone) { bad++; std::printf("     gone: window %d\n", int(window)); continue; }
			const Button *found = nullptr;
			for (const Part &p : s.parts) for (const Button &b : p.buttons) if (b.id == INSPECT) found = &b;
			if (&first == &off || a.taste == off.taste) { bad += found != nullptr; without++; continue; }
			if (!found || !found->act.go || Make(w, *found->act.go).gone || !Wrong(s, a).empty()) { bad++; std::printf("     window %d: %s\n", int(window), Wrong(s, a).c_str()); }
			buttons++;
		}
	};
	for (auto &[id, t] : w.Roads()->vehicles) { see(Window::Vehicle, uint8_t(Kind::Road), id); break; }
	for (auto &[id, t] : w.Rail()->trains) { see(Window::Vehicle, uint8_t(Kind::Train), id); break; }
	for (auto &[id, t] : w.Roads()->Plan()->yards) if (t.company == on.company) { see(Window::Shed, uint8_t(Kind::Road), id); break; }
	for (auto &[id, t] : w.Stops()->all) { see(Window::Station, 0, id); break; }
	for (auto &[id, t] : w.Money()->industries) if (!t.gone) { see(Window::Industry, 0, id); break; }
	for (auto &[id, t] : w.Cities()->list) { see(Window::Town, 0, id); see(Window::Here, 0, 0, {t.x, t.y}); break; }
	for (auto &[id, t] : w.Money()->companies) { see(Window::Company, 0, id); break; }
	Check(!bad && buttons >= 6, "usual windows lead to it, and only when the switch is on", buttons + without);
	Check(Make(w, InspectOf(off, Sort::Town, w.Cities()->list.begin()->first)).gone, "without the switch there is no inspector");
	Check(!ActOf(Deed::Inspect, off) && ActOf(Deed::Inspect, on)->go->window == Window::Inspect && KeyText(*on.taste, Deed::Console) == "`", "and its key does nothing");
	Taste t = *On(), back;
	ReadLikes(back, TextOfLikes(t));
	Check(back.makers && !Taste{}.makers && TextOfLikes(Taste{}).find("makers") == std::string::npos, "the switch is off as usual, and it is kept");
	const Sheet begin = Make(w, *ActOf(Deed::Inspect, on)->go);
	const Button &b = begin.parts[1].buttons[0];
	Given g; g.place = w.Cities()->list.begin()->second.Centre();
	Check(b.input.need == Need::Place && !Make(w, *b.Do(g).go).gone, "it asks for a click first");
	Keep(begin, "inspect-begin");

	/* Anything at all. */
	uint32_t seed = 9;
	auto random = [&](uint32_t n) { seed = seed * 1664525 + 1013904223; return (seed >> 8) % n; };
	int gone = 0;
	for (int i = 0; i < 30000; i++) {
		Ask a = on;
		a.window = Window::Inspect; a.kind = uint8_t(random(30)); a.about = random(4) ? random(3000) : random(1 << 24) * 200; a.other = random(5000);
		for (uint32_t k = random(5); k > 0; k--) a.filter.push_back(int32_t(random(1 << 24)) * (random(2) ? 1 : -1) * (random(6) ? 1 : 100));
		const Sheet s = Make(w, a);
		gone += s.gone;
	}
	Check(gone > 1000 && gone < 30000, "30,000 strange questions", gone);
}

/* ---------------------------------------------------------------- The console */

static std::string Last(const Console &c, size_t n = 1) { return c.Lines().size() < n ? "" : c.Lines()[c.Lines().size() - n].text; }

static void TestTyping()
{
	Console c;
	auto type = [&](const char *text) { for (const char *t = text; *t; t++) c.Put(char32_t(uint8_t(*t))); };
	Check(Console::Words("go \"Upper Mill\"  12 \"\" a\"b c\"d") == std::vector<std::string>{"go", "Upper Mill", "12", "", "ab cd"} && Console::Words("  ").empty() && Console::Words("say \"open end") == std::vector<std::string>{"say", "open end"}, "words and quotation marks");
	type("one"); c.Enter(); type("two"); c.Enter(); c.Enter(); type("thr");
	c.Press(Console::Key::Earlier);
	bool good = c.Typed() == "two";
	c.Press(Console::Key::Earlier); c.Press(Console::Key::Earlier); good &= c.Typed() == "one";
	c.Press(Console::Key::Later); good &= c.Typed() == "two"; c.Press(Console::Key::Later); good &= c.Typed() == "thr"; c.Press(Console::Key::Later);
	Check(good && c.Typed() == "thr", "the arrows bring back earlier lines, and what was typed");
	for (int i = 0; i < 3; i++) c.Put(8);
	c.Put(0xE9); c.Put(0x1F600); c.Put(8);
	Check(c.Typed() == "\u00e9", "letters with accents");
	c.Put(8); type("comp"); c.Press(Console::Key::Finish);
	Check(c.Typed() == "companies ", "Tab finishes a word");
	c.Enter();
	for (int i = 0; i < 5000; i++) c.Tell(Voice::Answer, "line " + std::to_string(i));
	c.page = 20;
	c.Press(Console::Key::PageUp);
	const std::string there = Last(c, c.Up() + 1);
	c.Tell(Voice::Warning, "a new one\nand another\n");
	Check(c.Lines().size() == Console::MOST && Last(c, c.Up() + 1) == there && Last(c) == "and another", "the oldest fall off, and who reads older lines stays there", double(c.Up()));
	for (int i = 0; i < 300; i++) c.Press(Console::Key::PageUp);
	Check(c.Up() == Console::MOST - 20, "not further than the oldest"); c.Press(Console::Key::Newest);
	c.Tell(Voice::Chat, std::string("bad \x01\xff text ") + std::string(5000, 'x'));
	Check(Last(c).size() <= Console::LONGEST && IsText(Last(c)), "strange and long texts are cut");
}

static void TestCommands(const World &w)
{
	const uint64_t before = w.Digest();
	const Ask ask = First(w);
	Console c;
	c.version = "Riverfold, version 32";
	int silent = 0;
	auto run = [&](const std::string &line) { const size_t was = c.Lines().size(); c.Run(w, ask, line); silent += c.Lines().size() == was; return Last(c); };
	for (const Console::Command &x : Console::Commands()) if (std::string(x.word) != "clear" && std::string(x.word) != "close" && std::string(x.word) != "inspect") run(x.word);
	Check(!silent, "every command says something", silent);
	if (std::getenv("SHOW")) for (const auto &l : c.Lines()) std::printf("   %d %s\n", int(l.voice), l.text.c_str());
	Check(run("version") == "Riverfold, version 32" && run("helpp").starts_with("There is no command"), "an unknown word gets a friendly answer");
	Check(run("help go") == "Use it like this: go \"a name\", or go 1200 -350", "help for one command");
	run("settings interest");
	const TownData &t = w.Cities()->list.begin()->second;
	Act a = c.Run(w, ask, "go \"" + t.name + "\"");
	Check(a.look && (a.look->p - t.Centre()).Length() < 1, "it goes to a town");
	a = c.Run(w, ask, "go 120 -350");
	Check(a.look && a.look->p.x == 120 && a.look->p.y == -350 && !c.Run(w, ask, "go 120000 5").look, "and to a place, but not beyond the map");
	a = c.Run(w, ask, "inspect " + t.name);
	Check(a.go && a.go->window == Window::Inspect && a.go->about == t.id && !Make(w, *a.go).gone, "it opens the inspector");
	Check(c.Run(w, ask, "picture map").shoot->what == Shoot::What::Map && c.Run(w, ask, "picture screen").shoot->what == Shoot::What::Screen && c.Run(w, ask, "picture heights").keep && c.Run(w, ask, "picture x").Nothing(), "pictures");
	a = c.Run(w, ask, "describe train " + Goods().from[0][0].key);
	Check(a.copy == Goods().Describe(Good::Train, 0) && !a.copy.empty(), "a model in the words of an add-on");
	c.Run(w, ask, "log on"); run("day"); c.Run(w, ask, "log off"); run("day");
	const std::string file = c.Fresh();
	Check(file.find("on the calendar") != std::string::npos && c.Fresh().empty() && file.find("Nothing goes") != std::string::npos, "what goes to a file");
	c.open = true; c.Run(w, ask, "close"); c.Run(w, ask, "clear");
	Check(!c.open && c.Lines().empty(), "wiped and closed");
	/* Looking after a server: the password is never told, kept or written. */
	{
		std::string sent;
		bool password = false;
		c.server = [&](const std::string &line, bool secret) { sent = line; password = secret; return std::string(); };
		c.logs = true; (void)c.Fresh();
		auto enter = [&](const std::string &line) { for (const char l : line) c.Put(char32_t(l)); const std::string got = c.Enter(); Act b = c.Run(w, ask, got); sent.clear(); return b.run ? b.run() : std::string("nothing"); };
		Check(enter("server set \"Growth of towns\" Fast").empty() && sent == "set \"Growth of towns\" Fast" && !password, "a line for the server goes there as it is: " + sent);
		enter("server password");
		for (const char l : std::string("very secret")) c.Put(char32_t(l));
		c.Press(Console::Key::Earlier); c.Press(Console::Key::Finish);
		Check(c.Secret() && c.Typed() == "very secret", "the next line is a password, and the arrows leave it alone");
#ifdef PAGES
		static Atlas atlas;
		PageLook look; look.wide = 900; look.tall = 300;
		bool seen = false;
		for (const Element &e : ConsolePage(c, look, atlas).items) seen |= e.text.find("secret") != std::string::npos;
		Check(!seen, "it is not shown");
#endif
		enter("");
		Check(sent == "very secret" && password && !c.Secret(), "and goes to the server");
		enter("server password very secret");
		Check(c.Secret() && sent.empty(), "behind the word it does not count");
		enter("");
		bool told = c.Fresh().find("secret") != std::string::npos;
		for (const auto &l : c.Lines()) told |= l.text.find("secret") != std::string::npos;
		for (int i = 0; i < 10; i++) { c.Press(Console::Key::Earlier); told |= c.Typed().find("secret") != std::string::npos; }
		while (!c.Typed().empty()) c.Put(8);
		Check(!told, "neither the panel, nor the file, nor the arrows have it");
		c.server = nullptr; c.logs = false;
		c.Run(w, ask, "clear");
	}
	uint32_t seed = 4;
	auto random = [&](size_t n) { seed = seed * 1664525 + 1013904223; return size_t(seed >> 8) % n; };
	static const char *const BITS[] = {"go", "help", "find", "settings", "describe", "train", "house", "\"", " ", " ", " ", "-", "99999999999999999999", "12", "a", "é", "\xff", "picture", "map", "inspect", "log", "notes", "players", "addons", "%s%n", "station"};
	bool commands = false;
	for (int i = 0; i < 4000; i++) { std::string line; for (size_t k = random(8); k > 0; k--) line += BITS[random(std::size(BITS))]; commands |= !c.Run(w, ask, line).commands.empty(); }
	Check(!commands && w.Digest() == before, "4,000 strange lines, and the world stays the same", double(c.Lines().size()));
}

#ifdef PAGES
static void TestPanel(const World &w)
{
	static Atlas atlas;
	const Ask ask = First(w);
	Console c;
	c.version = "Riverfold, version 32";
	PageLook look;
	look.wide = 1700; look.tall = 460;
	std::string bad;
	auto see = [&](const std::string &name) {
		for (const auto mood : {rv::art::Mood::Day, rv::art::Mood::Evening}) {
			atlas.Set(4.0 / 3, mood);
			const Page page = ConsolePage(c, look, atlas);
			if (const std::string x = Crooked(page, nullptr); !x.empty() && bad.empty()) bad = name + ": " + x;
			if (const char *folder = std::getenv("RV_PNG")) {
				Canvas canvas(int((page.wide + 40) * atlas.Scale()), int((page.high + 40) * atlas.Scale()), mood == rv::art::Mood::Day ? 0x8FA76Fu : 0x3B4A3Au);
				Draw(canvas, atlas, page, nullptr, look, int(20 * atlas.Scale()), int(20 * atlas.Scale()));
				canvas.Write(std::string(folder) + "/console-" + name + (mood == rv::art::Mood::Day ? "" : "-dark") + ".png");
			}
		}
	};
	see("empty");
	c.Tell(Voice::Game, "The world is ready: 8 by 8 km, 12 towns");
	auto run = [&](const std::string &line) { for (const char l : line) c.Put(char32_t(uint8_t(l))); c.Run(w, ask, c.Enter()); };
	run("version"); run("map"); run("day"); run("companies"); run("settings loan"); run("halp"); run("find a");
	c.Tell(Voice::Chat, "Sam: shall we share the station at the harbour?");
	c.Tell(Voice::Fault, "Script 2, line 14: there is no town with the number 90");
	c.Tell(Voice::Good, "Picture saved");
	for (const char l : std::string("go \"Upper Mill")) c.Put(char32_t(uint8_t(l)));
	see("used");
	c.Press(Console::Key::PageUp); see("older");
	for (int i = 0; i < 400; i++) c.Put('w');
	c.Tell(Voice::Answer, std::string(990, 'm')); c.Tell(Voice::Answer, std::string(3000, ' '));
	see("long");
	look.wide = 700; look.tall = 200; see("small");
	look.tall = 60; see("tiny");
	Check(bad.empty(), bad.empty() ? "the panel is well laid out" : bad.c_str());
}
#endif

} // namespace rvui

namespace rvui {
/** The measurements. */
static void TestSpeeds()
{
	Ask ask;
	ask.taste = On(false);
	Check(MakeSpeeds(PaceNow(), ask).gone, "without the switch there are no measurements");
	ask.taste = On();
	ask.window = Window::Speeds;
	Pace pace;
	Check(!MakeSpeeds(pace.Now(), ask).gone && Wrong(MakeSpeeds(pace.Now(), ask), ask).empty(), "a window before the first picture");
	/* 300 pictures of 10 ms, and one slow one because of the land. */
	for (int i = 0; i < 300; i++) {
		pace.Spent(Cost::Traffic, 1); pace.Spent(Cost::Traffic, 0.5);
		if (i == 200) pace.Spent(Cost::Land, 90);
		if (i % 3 == 0) pace.Once(Cost::Rules, 7);
		pace.Frame(i == 200 ? 100 : 10, 4, 5, i == 200 ? 9 : 8);
	}
	const PaceNow now = pace.Now();
	Check(now.frames.size() == Pace::KEEP && std::abs(now[Cost::Traffic].mean - 1.5) < 1e-3 && now[Cost::Frame].longest == 100 && now.frames[now.frames.size() - 100] == 100, "what is spent twice in a picture is added up");
	Check(now[Cost::Land].then == 90 && std::abs(now[Cost::Card].then - 9) < 1e-3 && now[Cost::Rules].count == 100 && std::abs(now[Cost::Rules].mean - 7) < 1e-3, "and the slowest picture tells why it was slow");
	const Sheet s = MakeSpeeds(now, ask);
	const std::string bad = Wrong(s, ask), text = PlainText(s);
	Check(bad.empty(), "its window is well-formed " + bad);
	Check(text.find("Land, 0.4 ms, 90 ms, 90 ms") != std::string::npos && text.find("The speed depends on: Graphics card") != std::string::npos, "and tells it in words");
	Keep(s, "speeds");
}
} // namespace rvui

int main()
{
	using namespace rvui;
	std::setvbuf(stdout, nullptr, _IONBF, 0); // Not _IOLBF: with size 0 Windows ends the program.
	std::set<int> kinds;
	TestTyping(); TestSpeeds();
	{ const auto w = Busy(3); TestThings(*w, "all", kinds); TestWindows(*w); TestCommands(*w);
#ifdef PAGES
		TestPanel(*w);
#endif
	}
	{ const auto w = rvui::Rails(3); TestThings(*w, "rails", kinds); }
	{ const auto w = Busy(3, 1, 8, 5); TestThings(*w, "ships", kinds); }
	{ const auto w = Busy(3, 1, 8, 6); TestThings(*w, "aircraft", kinds); }
	std::string none;
	for (int i = 1; i < int(Sort::COUNT); i++) if (!kinds.contains(i)) none += " " + std::to_string(i);
	std::printf("     kinds that these worlds don't have:%s\n", none.c_str());
	std::printf("%d failed\n", failures);
	return failures != 0;
}
