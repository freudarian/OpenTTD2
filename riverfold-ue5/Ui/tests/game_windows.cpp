// Riverfold: tests of the windows about the game itself.
#include "look.h"
#include <bit>
#include "rvui/company.h"
#include "rvui/game.h"
#include "rvui/start.h"

namespace rvui {

static Ask For(Window window, uint8_t company, uint32_t about = 0, int32_t tab = 0) { Ask a; a.window = window; a.company = a.player = company; a.about = about; a.tab = tab; return a; }
static std::string TextIn(const std::string &file) { std::ifstream in(std::string(EXAMPLES) + "/" + file, std::ios::binary); return {std::istreambuf_iterator<char>(in), {}}; }

/** Somebody who clicks. */
struct Player {
	World &w;
	Ask ask;
	std::optional<struct Keep> kept = {};
	bool closed = false;
	int skipped = 0;

	Sheet Now() const { return Make(w, ask); }
	std::string Click(const Button *b, const Given &given)
	{
		if (!b) return "no button";
		if (!b->enabled) return "not enabled: " + b->why;
		if (b->input.need == Need::Pick) { bool there = false; for (const Option &o : b->input.options) if (o.value == given.number) { if (!o.enabled) return "no choice: " + o.why; there = true; } if (!there) return "not one of the choices"; }
		if (b->input.need == Need::Number && (given.number < b->input.least || given.number > b->input.most)) return "outside the limits";
		return Follow(b->Do(given));
	}
	std::string Follow(const Act &a)
	{
		uint32_t made = 0;
		for (const Command &c : a.commands) { const Result r = w.Do(c, Threads); if (!r.ok) return r.message.empty() ? "refused" : r.message; made = r.id; }
		if (a.keep) kept = a.keep;
		closed = a.close;
		if (a.taste) { const int32_t song = ask.taste ? ask.taste->song : -1; ask.taste = std::make_shared<Taste>(*a.taste); Check(ask.taste->song == song, "the song goes on"); }
		skipped += a.next_song;
		if (a.go) { ask = *a.go; if (a.about_new) ask.about = made; }
		return "";
	}
	std::string Press(int32_t id, const Given &given = {}) { const Sheet s = Now(); for (const Part &p : s.parts) for (const Button &b : p.buttons) if (b.id == id) return Click(&b, given); return "no button"; }
	std::string Press(int32_t id, int64_t number) { Given g; g.number = number; return Press(id, g); }
	std::string Write(int32_t id, const std::string &text) { Given g; g.text = text; return Press(id, g); }
	/** A button in a row of the n-th table. */
	std::string InRow(size_t table, uint64_t key, int32_t id, const Given &given = {})
	{
		const Sheet s = Now();
		for (const Part &p : s.parts) if (p.kind == Part::Kind::Table && !table--) for (const Row &r : p.rows) if (r.key == key) for (const Button &b : r.buttons) if (b.id == id) return Click(&b, given);
		return "no row or button";
	}
	std::string InRow(size_t table, uint64_t key, int32_t id, int64_t number) { Given g; g.number = number; return InRow(table, key, id, g); }
	std::string InRow(size_t table, uint64_t key, int32_t id, const std::string &text) { Given g; g.text = text; return InRow(table, key, id, g); }
	bool On(int32_t id) const { const Sheet s = Now(); for (const Part &p : s.parts) for (const Button &b : p.buttons) if (b.id == id) return b.enabled; return false; }
};
/** Its form, and that of everything one click further. */
static void Look(const World &w, const Ask &ask, const std::string &name)
{
	const auto start = std::chrono::steady_clock::now();
	const Sheet s = Make(w, ask);
	const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
	Show(s); Keep(s, name);
	const std::string bad = Wrong(s, ask);
	Check(bad.empty() && !s.gone, name + " " + bad + (s.gone ? "gone" : ""));
	Check(Stamp(w, ask) == s.stamp, name + " gives the same stamp again");
	if (ms > 2) std::printf("     %s: %.2f ms\n", name.c_str(), ms);
	auto further = [&](const Act &a) { if (a.go && !a.about_new && a.commands.empty()) { const std::string next = Wrong(Make(w, *a.go), *a.go); Check(next.empty(), name + ", after a click: " + next); } };
	for (const Part &p : s.parts) { for (const Button &b : p.buttons) if (b.enabled) further(b.act); for (const Row &r : p.rows) { if (r.act) further(*r.act); for (const Button &b : r.buttons) if (b.enabled) further(b.act); } }
	/* A guest sees the same form, and nothing that only the host may do. */
	Ask guest = ask;
	guest.host = false;
	const Sheet g = Make(w, guest);
	const std::string no = Wrong(g, guest);
	Check(no.empty(), name + ", for a guest: " + no);
	auto forbidden = [&](const Act &a) { for (const Command &c : a.commands) if (ForHost(c)) return true; return false; };
	bool ok = true;
	for (const Part &p : g.parts) { for (const Button &b : p.buttons) ok &= !b.enabled || !forbidden(b.act); for (const Row &r : p.rows) for (const Button &b : r.buttons) ok &= !b.enabled || !forbidden(b.act); }
	Check(ok, name + ": a guest can't press what is for the host");
}

static void TestLook()
{
	auto w = Busy(std::getenv("RV_YEARS") ? std::atoi(std::getenv("RV_YEARS")) : 3);
	const uint8_t me = w->Money()->companies.begin()->first;
	for (int i = 1; i < int(SettingsTab::COUNT); i++) { Ask a = For(Window::Settings, me, 0, i); a.count = 100; Look(*w, a, "settings" + std::to_string(i)); }
	auto taste = std::make_shared<Taste>();
	taste->song = 2;
	{ Ask a = For(Window::Settings, me); a.taste = taste; Look(*w, a, "settings-you"); { Ask b = a; auto dark = std::make_shared<Taste>(*taste); dark->dark = true; dark->music_loud = 8; dark->loud = {10, 7, 5, 8, 3}; dark->own = {0, 2, 3, 5}; b.taste = dark; Look(*w, b, "settings-you-dark"); } a.find = "volume"; Look(*w, a, "settings-you-find"); }
	Ask find = For(Window::Settings, me);
	find.find = "town";
	Look(*w, find, "settings-find");
	Look(*w, For(Window::Settings, me).With(0, 1), "settings-changed");
	for (Window v : {Window::Story, Window::Scripts, Window::Rivals, Window::AddOns, Window::Creative}) Look(*w, For(v, me), "game" + std::to_string(int(v)));
	for (int i = 0; i < int(ScenarioTab::COUNT); i++) Look(*w, For(Window::Scenario, me, 0, i), "scenario-empty" + std::to_string(i));
	for (auto &[id, i] : w->Money()->industries) if (SpecOf(i.kind).type == WorksClass::Producer) { Look(*w, For(Window::Creative, me, id), "creative-mine"); break; }
	Check(Make(*w, For(Window::Page, me)).gone && Make(*w, For(Window::GoalMaker, me, 5)).gone && Make(*w, For(Window::PageMaker, me, 5)).gone, "what does not exist is gone");

	/* What is here: stations, industries, houses, and a raster over the land. */
	int n = 0, seen = 0;
	const Place here = w->Here();
	for (auto &[id, b] : w->Stops()->Plan()->berths) if (b.line.size() && (n++ % 40 == 0 || (b.kind == StopKind::Rail && !seen))) {
		/* On the track, and beside it on the platform. */
		const size_t m = b.line.size() / 2;
		const Vec2 along = m ? (b.line[m] - b.line[m - 1]) : Vec2{1, 0}, side = Vec2{-along.y, along.x} * (1 / std::max(0.01, along.Length()));
		for (double d : {0.0, 3.5, -3.5}) {
			const Ask a = HereAt(For(Window::Here, me), b.line[m] + side * d);
			const Sheet s = Make(*w, a);
			const std::string bad = Wrong(s, a);
			Check(bad.empty(), "at a platform: " + bad);
			if (b.kind == StopKind::Rail && s.parts.size() > 2 && !seen++) Look(*w, a, "here-station");
		}
	}
	Check(seen > 0, "a platform says what it serves");
	seen = 0;
	for (const SitePtr &site : *w->Money()->Sites()) { const Ask a = HereAt(For(Window::Here, me), {site->x / 1000.0, site->y / 1000.0}); if (!seen++) Look(*w, a, "here-industry"); const std::string bad = Wrong(Make(*w, a), a); Check(bad.empty(), "at an industry: " + bad); }
	Look(*w, HereAt(For(Window::Here, me), here.towns.front().centre), "here-town");
	for (int x = 200; x < 8000; x += 400) for (int y = 200; y < 8000; y += 400) { const Ask a = HereAt(For(Window::Here, me), {double(x), double(y)}); const Sheet s = Make(*w, a); const std::string bad = Wrong(s, a); if (!bad.empty()) Check(false, "somewhere: " + bad); }
	Check(true, "every place says what it is");
}

static void TestSettings()
{
	auto w = Busy(1, 3);
	Player p{*w, For(Window::Settings, w->Money()->companies.begin()->first)};
	/* What only the player has. */
	{
		Player q{*w, p.ask};
		auto t = std::make_shared<Taste>();
		t->song = 1;
		q.ask.taste = t;
		const uint64_t before = w->Digest();
		Check(q.Press(31, 80).empty() && q.ask.taste->music_loud == 8 && q.Press(30).empty() && !q.ask.taste->music && !q.On(31) && !q.On(32), "music louder, and off");
		Check(q.Press(30).empty() && q.Press(32).empty() && q.skipped == 1, "on again, and the next song");
		for (int i = 0; i < int(rv::SoundGroup::COUNT); i++) Check(q.Press(40 + i, 10 * i).empty() && q.ask.taste->loud[size_t(i)] == i, "a group of sounds");
		Check(q.Press(51).empty() && q.ask.taste->dark && q.Press(50).empty() && !q.ask.taste->dark, "dark, and light");
		const size_t songs = rv::Songs().size();
		for (size_t i = 1; i < songs; i++) Check(q.InRow(0, i, 1).empty() && q.ask.taste->own.size() == songs - i, "one song less");
		Check(!q.InRow(0, songs, 1).empty(), "one song stays");
		for (size_t i = 1; i < songs; i++) Check(q.InRow(0, i, 1).empty(), "one song more");
		Check(q.ask.taste->own.empty() && w->Digest() == before, "all songs again, and the world does not know");
	}
	/* Each setting takes both ends and goes back. */
	std::set<uint64_t> all;
	int refused = 0;
	for (int tab = 1; tab < int(SettingsTab::COUNT); tab++) {
		p.ask.tab = tab; p.ask.count = 200;
		const Sheet s = p.Now();
		for (const Row &r : s.parts.back().rows) {
			Check(all.insert(r.key).second, "a setting stands once");
			const Button &b = r.buttons[0];
			if (!b.enabled) continue;
			std::vector<int64_t> values;
			if (b.input.need == Need::Pick) for (const Option &o : b.input.options) values.push_back(o.value); else if (b.input.need == Need::Number) values = {b.input.least, b.input.most}; else values = {0};
			for (int64_t v : values) if (const std::string no = p.InRow(0, r.key, 1, v); !no.empty()) { std::printf("     %s = %lld: %s\n", r.cells[0].text.c_str(), (long long)v, no.c_str()); refused++; }
			if (const std::string no = p.InRow(0, r.key, 2); !no.empty() && no != "not enabled: This is as usual.") { std::printf("     %s back: %s\n", r.cells[0].text.c_str(), no.c_str()); refused++; }
		}
	}
	Check(refused == 0, "every setting takes its values");
	Check(all.size() >= size_t(Setting::COUNT), "no setting is missing: " + std::to_string(all.size()) + " of " + std::to_string(int(Setting::COUNT)));
	/* Goods with a destination: each kind can be chosen, and they still arrive. */
	auto goods = [&] { int64_t n = 0; for (int c = 0; c < CargosEnd(); c++) if (Cargo(c) != Cargo::People && Cargo(c) != Cargo::Mail) n += w->Money()->delivered[c]; return n; };
	const uint64_t usual = w->Stops()->real;
	p.ask.tab = int(SettingsTab::Land);
	int kinds = 0;
	const Sheet page = p.Now();
	for (const Row &r : page.parts.back().rows) if (r.cells[0].text.find("with a destination") != std::string::npos) kinds += p.InRow(0, r.key, 1, 1).empty();
	Check(kinds > 5 && std::popcount(w->Stops()->real) == kinds + 2, "every kind of goods can have a destination", kinds);
	const Parallel threads = Threads;
	const int64_t before = goods();
	for (int i = 0; i < 6 * World::MONTH; i++) { w->Step(&threads); w->changed.clear(); }
	int aimed = 0;
	for (auto &[id, st] : w->Stops()->all) for (const Packet &x : st.waiting.packets) aimed += x.goal && x.kind != Cargo::People && x.kind != Cargo::Mail;
	Check(goods() > before && aimed, "and goods still arrive", double(goods() - before));
	for (const Row &r : page.parts.back().rows) if (r.cells[0].text.find("with a destination") != std::string::npos) p.InRow(0, r.key, 2);
	Check(w->Stops()->real == usual, "and back to any place");
	for (int l : {0, 2, 1}) { Check(p.Press(22, l).empty(), "a level"); const Sheet s = p.Now(); static const char *const NAMES[] = {"Easy", "Normal", "Hard"}; for (const Button &b : s.parts[1].buttons) if (b.id == 22) Check(b.text == NAMES[l], "it says " + b.text); }
}

static void TestStory()
{
	auto w = Busy(1, 3);
	const uint8_t me = w->Money()->companies.begin()->first;
	Player p{*w, For(Window::Scripts, me)};
	Check(p.Write(1, "nonsense").size() > 3 && p.Write(1, "nonsense") != "refused", "nonsense is refused with a reason: " + p.Write(1, "nonsense"));
	std::string no = p.Write(1, TextIn("Scripted/long-winter.txt"));
	Check(no.empty(), "load a story " + no);
	no = p.Write(1, TextIn("Scripted/coal-baron.txt"));
	Check(no.empty(), "load a rival " + no);
	Look(*w, p.ask, "scripts");
	const uint32_t id = w->Written().all.begin()->first;
	Ask one = p.ask;
	one.other = id;
	Look(*w, one, "script");
	Check(p.InRow(0, id, 1).empty() && w->Written().all.at(id).off && p.InRow(0, id, 1).empty() && !w->Written().all.at(id).off, "stop and start");
	Player q{*w, one};
	no = q.Write(1, TextIn("Scripted/long-winter.txt"));
	Check(no.empty() && w->Written().all.size() == 2, "read it again " + no);
	Check(p.InRow(0, std::prev(w->Written().all.end())->first, 2).empty() && w->Written().all.size() == 1, "take one out");
}

static void TestMaker()
{
	auto w = Busy(1, 3);
	const uint8_t me = w->Money()->companies.begin()->first;
	Player p{*w, For(Window::Scenario, me)};
	const Story &tale = w->Tale();
	auto ok = [&](const std::string &no, const std::string &what) { Check(no.empty(), what + " " + no); };
	ok(p.Write(10, "Two valleys"), "a title"); ok(p.Write(11, "Ida Quill"), "a maker");
	ok(p.Write(12, "Two valleys wait for a railway."), "text"); ok(p.Write(12, "Connect them."), "more text"); ok(p.InRow(0, 1, 1, std::string("Two green valleys wait for a railway.")), "other text"); ok(p.InRow(0, 2, 2), "less text");
	ok(p.Write(13, "Porter"), "a rank"); ok(p.Write(13, "Stationmaster"), "another rank"); ok(p.InRow(1, 2, 1, int64_t(150)), "its points"); ok(p.InRow(1, 1, 2, std::string("Guard")), "its name");
	Check(tale.title == "Two valleys" && tale.about.size() == 1 && tale.ranks.size() == 2 && tale.ranks[0].name == "Guard" && tale.ranks[1].points == 150, "it is all in the story");
	Look(*w, p.ask, "scenario-story");
	/* Every kind of goal. */
	for (int i = 0; i < int(GoalKind::COUNT); i++) {
		p.ask = For(Window::Scenario, me, 0, int(ScenarioTab::Goals));
		ok(p.Press(20 + i), "a new goal");
		Check(p.ask.window == Window::GoalMaker && tale.goals.contains(p.ask.about) && tale.goals.at(p.ask.about).kind == GoalKind(i), "its window opens");
		Look(*w, p.ask, "goal" + std::to_string(i));
	}
	const uint32_t last = p.ask.about;
	auto goal = [&]() -> const Goal & { return tale.goals.at(p.ask.about); };
	p.ask.about = last - 5;
	const auto &towns = w->Here().towns;
	ok(p.Press(1, 500), "how much"); ok(p.Press(2, int64_t(Cargo::Mail)), "which cargo");
	Given at;
	at.place = towns[0].centre;
	ok(p.Press(10, at), "from"); at.place = towns[1].centre; ok(p.Press(11, at), "to");
	Check(goal().amount == 500 && goal().cargo == Cargo::Mail && goal().from.id == towns[0].id && goal().to.id == towns[1].id, "from town to town");
	ok(p.Press(12), "from anywhere"); ok(p.Press(20, 1990), "until"); ok(p.Press(21), "always"); ok(p.Press(20, 1980), "until again"); ok(p.Press(22, 250), "points"); ok(p.Press(23, 50000000), "a reward");
	Check(goal().must, "a new goal is needed"); ok(p.Press(30), "not needed"); Check(!goal().must, "not any more"); ok(p.Press(30), "needed"); Check(goal().must, "it is needed"); ok(p.Press(31), "again"); Check(goal().again && !goal().must, "again, so not needed"); ok(p.Press(31), "once"); ok(p.Press(32), "later"); ok(p.Write(33, "Bring the mail"), "own words"); ok(p.Write(33, ""), "no own words");
	Check(goal().from.type == Party::Type::None && DateOf(goal().until).year == 1980 && goal().waits && goal().reward == 50000000, "all of it is kept");
	Look(*w, p.ask, "goal-mail");
	const uint32_t mail = p.ask.about;
	/* Pages. */
	auto page = [&]() -> const StoryPage & { return tale.pages.at(p.ask.about); };
	p.ask = For(Window::Scenario, me, 0, int(ScenarioTab::Pages));
	ok(p.Press(20), "a page");
	const uint32_t first = p.ask.about;
	Check(page().when == StoryPage::When::Start, "the first page comes at the start");
	p.ask = For(Window::Scenario, me, 0, int(ScenarioTab::Pages));
	ok(p.Press(20), "a second page");
	const uint32_t second = p.ask.about;
	ok(p.Write(1, "Thank you"), "its title");
	for (int i = 0; i < int(StoryPage::When::COUNT); i++) { ok(p.Press(10, i), "when it comes"); Look(*w, p.ask, "page-when" + std::to_string(i)); if (StoryPage::When(i) == StoryPage::When::Done) ok(p.Press(11, int64_t(mail)), "which goal"); if (StoryPage::When(i) == StoryPage::When::Day) { ok(p.Press(12, 1975), "which year"); ok(p.Press(13, 5), "which month"); Check(page().day == DayOf(1975, 5, 1), "that day"); } }
	p.ask.about = first;
	ok(p.Write(1, "Welcome"), "a title"); ok(p.Write(20, "The mail must go through."), "text"); ok(p.Write(20, "Or not."), "text"); ok(p.InRow(0, 2, 2), "less");
	at.place = towns[0].centre;
	ok(p.Press(32, at), "a place"); ok(p.Press(33), "no place"); ok(p.Press(32, at), "a place again");
	Check(!p.Write(30, "this is no picture").empty(), "only a PNG: " + p.Write(30, "this is no picture"));
	ok(p.Write(30, std::string("\x89PNG\r\n\x1a\n", 8) + std::string(1000, 'x')), "a picture");
	ok(p.Write(40, "I'll do it"), "a button"); ok(p.Write(40, "Give me money"), "a second button"); ok(p.Write(40, "Never"), "a third button");
	ok(p.InRow(1, 1, 2, int64_t(second)), "it opens a page"); ok(p.InRow(1, 1, 3, int64_t(mail)), "it brings a goal"); ok(p.InRow(1, 2, 4, int64_t(7000000)), "it gives money"); ok(p.InRow(1, 3, 1, std::string("No")), "another text"); ok(p.InRow(1, 3, 5), "and it goes");
	Look(*w, p.ask, "page-maker");
	Look(*w, For(Window::Scenario, me, 0, int(ScenarioTab::Goals)), "scenario-goals"); Look(*w, For(Window::Scenario, me, 0, int(ScenarioTab::Pages)), "scenario-pages");
	ok(p.Press(2), "look at it"); Check(p.ask.window == Window::Page && !p.Now().gone, "the page as players see it");
	Look(*w, p.ask, "page-before");
	Player r{*w, For(Window::Scenario, me, 0, int(ScenarioTab::Pages))};
	Check(!r.InRow(0, second, 1).empty(), "a page that is needed stays");
	/* It begins. */
	p.ask = For(Window::Scenario, me, 0, int(ScenarioTab::Begin));
	Look(*w, p.ask, "scenario-begin");
	ok(p.Press(10, 1985), "a year"); Check(!p.On(20), "a goal would be over");
	ok(p.Press(10, 1970), "another year"); ok(p.Press(11, 30000000), "a loan"); ok(p.Press(12), "companies stay"); ok(p.Press(20), "begin");
	Check(tale.begun && w->Money()->Today().year == 1970 && p.kept && p.kept->what == Keep::What::Scenario && p.kept->name == "Two valleys" && p.ask.window == Window::Story, "it has begun and is kept");
	Check(w->Money()->settings[Setting::StartLoan] == 300, "with this loan");
	const Parallel threads = Threads;
	w->Step(&threads);
	Look(*w, p.ask, "story");
	p.ask = For(Window::Page, me);
	Look(*w, p.ask, "page");
	ok(p.Press(10), "answer the page"); Check(p.ask.window == Window::Page && p.ask.about == second && tale.careers.at(me).goals.contains(mail), "it brings the goal and the next page");
	Check(Wrong(p.Now(), p.ask).empty(), "the next page");
	ok(p.Press(10), "close it"); Check(p.closed && tale.careers.at(me).open.empty(), "and there is nothing more to read");
	Look(*w, For(Window::Story, me), "story-later");
}

static void TestRivals()
{
	auto w = Busy(1, 3);
	const uint8_t me = w->Money()->companies.begin()->first;
	Player p{*w, For(Window::Rivals, me)};
	const size_t many = w->Money()->companies.size();
	const uint8_t other = std::prev(w->Money()->companies.end())->first;
	const Sheet s = p.Now();
	for (const Part &t : s.parts) if (t.kind == Part::Kind::Table && !t.rows.empty() && t.rows[0].key == other) break;
	std::string no = p.InRow(0, other, 1);
	Check(no.empty() && w->Money()->companies.size() == many - 1, "close a rival " + no);
	no = p.Press(1);
	Check(no.empty() && w->Money()->companies.size() == many, "a new rival " + no);
	Check(!p.On(1), "and no more than the setting allows");

	/* What the host forbids is grey everywhere, with that reason. */
	for (auto [rule, window, about, button] : {std::tuple{Setting::Bribes, Window::Town, w->Cities()->list.begin()->first, 47}, {Setting::TownRights, Window::Town, w->Cities()->list.begin()->first, 46}, {Setting::Gifts, Window::Company, uint32_t(std::prev(w->Money()->companies.end())->first), 42}}) {
		p.ask = For(window, me, about); p.ask.tab = window == Window::Town; // The page of the council.
		const std::string free = p.Press(button);
		w->Do({me, EconomyCommand{ChangeSetting{rule, 0}}, me}, Threads);
		const std::string shut = p.Press(button);
		Check(free.find("in this game") == std::string::npos && free.find("In this game") == std::string::npos && free != "no button" && (shut.find("in this game") != std::string::npos || shut.find("In this game") != std::string::npos), SpecOf(rule).name + std::string(": ") + shut);
		w->Do({me, EconomyCommand{ChangeSetting{rule, 1}}, me}, Threads);
	}
	p.ask = For(Window::Creative, me);
	const int64_t cash = w->Money()->companies.at(me).cash;
	Check(p.Press(2, 100000000).empty() && w->Money()->companies.at(me).cash == cash + 100000000 && w->Tale().used, "money");
	/* As another company: only the command here, because who sits where belongs to Host. */
	for (auto &[id, c] : w->Money()->companies) if (c.computer) { Check(p.Press(8, id).empty() && c.by_hand, "play as " + c.name); p.ask.company = id; Check(p.Press(8, id).empty() && p.Press(8, me).empty(), "and back"); p.ask.company = me; const_cast<Company &>(c).by_hand = false; break; }
	Check(p.Press(3, 1999).empty() && w->Money()->Today().year == 1999, "another year");
	Check(p.Press(1).empty() && w->Money()->settings[Setting::Creative] && p.Press(1).empty() && !w->Money()->settings[Setting::Creative], "all free, and not");
	/* More towns and industries, and undo. */
	Check(!p.On(30) && !p.On(31) && !p.On(32) && !p.On(33), "the world is made only when all is free");
	p.Press(1);
	const size_t towns = w->Cities()->list.size(), works = w->Money()->industries.size();
	no = p.Press(33, 5);
	Check(no.empty() && w->Money()->industries.size() > works, "more industries " + no);
	no = p.Press(32, 5);
	Check(no.empty() && w->Cities()->list.size() > towns, "more towns " + no);
	for (int i = 0; i < 2; i++) { const Result r = w->Do({me, Undo{}, me}, Threads); Check(r.ok, "undo " + r.message); }
	Check(w->Cities()->list.size() == towns && w->Money()->industries.size() == works, "and undo takes them away");
	p.Press(1);
	Check(p.Press(4).empty() && w->Tale().no_crashes && p.Press(5).empty() && w->Tale().remove_all, "no crashes, remove all");
	Given at;
	for (auto &[id, i] : w->Money()->industries) if (SpecOf(i.kind).type == WorksClass::Producer) { for (const SitePtr &site : *w->Money()->Sites()) if (site->id == id) at.place = {site->x / 1000.0, site->y / 1000.0}; Check(p.Press(10, at).empty() && p.ask.about == id, "choose a mine"); Check(p.Press(11, 200).empty() && i.level == 2000, "twice as much"); break; }
	int happened = 0;
	for (int i = 0; i < int(DisasterKind::COUNT); i++) { no = p.Press(6, i); if (no.empty()) happened++; else std::printf("     disaster %d: %s\n", i, no.c_str()); }
	Check(happened > 0, "a disaster");
}

static void TestMenu()
{
	Shelf shelf;
	shelf.addons = {TextIn("AddOns/alpine-valley/addon.txt"), "addon small-extra\nname Small extra\nmaker Ida\nversion 1\nlicense CC0\nneeds alpine-valley 1\nabout More.\n", "this is\nnothing\n"};
	std::vector<Language::Problem> problems;
	Language nl;
	Check(nl.Read(TextIn("AddOns/alpine-valley/texts/nl.txt"), problems), "a language");
	shelf.languages = {nl};
	auto look = [&](const Ask &ask, const std::string &name) { const Sheet s = Make(shelf, ask); Show(s); Keep(s, name); const std::string bad = Wrong(s, ask); Check(!s.gone && bad.empty(), name + " " + bad); return s; };
	auto button = [&](const Sheet &s, int32_t id) { for (const Part &p : s.parts) for (const Button &b : p.buttons) if (b.id == id) return b; return Button{}; };
	auto row = [&](const Sheet &s, size_t table, uint64_t key, int32_t id) { for (const Part &p : s.parts) if (p.kind == Part::Kind::Table && !table--) for (const Row &r : p.rows) if (r.key == key) for (const Button &b : r.buttons) if (b.id == id) return b; return Button{}; };
	Ask ask = For(Window::AddOns, 0);
	Sheet s = look(ask, "addons-none");
	Check(!row(s, 1, 3, 1).enabled && !button(s, 3).enabled, "one that is wrong can't be used, and there is nothing to keep");
	ask = *row(s, 1, 2, 1).act.go;
	s = look(ask, "addons-needs");
	Check(button(s, 4).id == 0, "what it needs is missing");
	ask = *row(s, 1, 1, 1).act.go;
	s = look(ask, "addons-order");
	const std::vector<uint64_t> wrong = ask.picked;
	Check(button(s, 4).id == 4, "the order is wrong");
	ask = *button(s, 4).act.go;
	Check(ask.picked == std::vector<uint64_t>{0, 1}, "and now it is right");
	s = look(ask, "addons");
	Given g;
	g.number = 150;
	ask = *button(s, 100).Do(g).go;
	s = Make(shelf, ask);
	ask = *button(s, 101).act.go;
	s = look(ask, "addons-chosen");
	std::vector<AddOnProblem> no;
	const std::vector<UsedAddOn> used = ChosenOf(shelf, ask);
	Check(used.size() == 2 && used[0].chosen.at("cost") == 150 && used[0].chosen.at("dairy") == 0 && MakeCatalog(used, no), "the game can begin with it");
	g.text = "Mountains";
	const Act keep = button(s, 3).Do(g);
	Preset back;
	Check(keep.keep && keep.keep->name == "Mountains" && ReadPreset(keep.keep->text, back) && WritePreset(back) == WritePreset(PresetOf(shelf, ask, "Mountains")), "keep the list");
	shelf.presets = {back};
	ask = *row(s, 0, 1, 2).act.go;
	Check(ask.picked == std::vector<uint64_t>{1, 0}, "move one down");
	ask = *row(Make(shelf, ask), 0, 1, 3).act.go;
	Check(ask.picked == std::vector<uint64_t>{1}, "take one away");
	g.number = 0;
	ask = *button(Make(shelf, ask), 2).Do(g).go;
	Check(WritePreset(PresetOf(shelf, ask, "Mountains")) == WritePreset(back), "and take the list again");

	ask = For(Window::Languages, 0);
	s = look(ask, "languages");
	Check(s.parts[0].rows[0].picked && s.parts[0].rows[1].act->go->about == 1, "English first");

	for (int i = 1; i < int(SettingsTab::COUNT); i++) look(For(Window::Settings, 0, 0, i), "menu-settings" + std::to_string(i));
	ask = For(Window::Settings, 0);
	ask.count = 300;
	int undone = 0;
	for (int i = 1; i < int(SettingsTab::COUNT); i++) { ask.tab = i; const Sheet all = Make(shelf, ask); for (const Row &r : all.parts.back().rows) { const Button &b = r.buttons[0]; if (!b.enabled) { std::printf("     %s: %s\n", r.cells[0].text.c_str(), b.why.c_str()); continue; } Given v; v.number = b.input.need == Need::Number ? b.input.most : b.input.need == Need::Pick ? b.input.options.back().value : 0; for (const Command &c : b.Do(v).commands) undone += !Do(shelf, c); } }
	Check(undone == 0, "all settings of a new game go to the shelf");
	s = Make(shelf, ask);
	for (const Command &c : button(s, 22).Do(Given{}).commands) undone += !Do(shelf, c);
	Check(undone == 0 && button(Make(shelf, ask), 22).text == "Easy", "an easy game");
	Check(Make(shelf, For(Window::Rivals, 0)).gone, "no other windows without a world");
}

/** The window for a new game: every choice changes the land or the rules, and the picture shows the land that the game then makes. */
static void TestNewGame()
{
	Shelf shelf;
	Ask ask = For(Window::NewGame, 0);
	ask.count = 100;
	auto look = [&](const std::string &name) { const Sheet s = Make(shelf, ask); Keep(s, name); const std::string bad = Wrong(s, ask); Check(!s.gone && bad.empty(), name + " " + bad); return s; };
	auto button = [&](const Sheet &s, int32_t id) { for (const Part &p : s.parts) for (const Button &b : p.buttons) if (b.id == id) return b; return Button{}; };
	auto follow = [&](const Act &a) {
		bool ok = !a.Nothing();
		for (const Command &c : a.commands) ok &= Do(shelf, c);
		if (a.map) shelf.map = *a.map;
		if (a.go) ask = *a.go;
		return ok;
	};
	look("new-drawing");
	Check(button(Make(shelf, ask), 1).enabled, "one need not wait for the picture");
	shelf.sketch = DrawSketch(shelf.map, Threads);
	Check(shelf.sketch && shelf.sketch->image.pixels.size() == size_t(shelf.sketch->image.wide) * size_t(shelf.sketch->image.high), "a picture");
	const auto plan = MapPlan::Make(shelf.map, Threads);
	Check(shelf.sketch->towns == int32_t(plan->Towns().size()), "with the towns of the map");
	Check(shelf.sketch->names.size() == std::min<size_t>(60, plan->Towns().size()) && shelf.sketch->apart > 500 && shelf.sketch->apart < 12000, "with their names, and how far apart they are", shelf.sketch->apart);
	for (const TownPlace &t : plan->Towns()) if (t.name == shelf.sketch->names[0].text) {
		const MapLabel &n = shelf.sketch->names[0];
		const Vec2 half = plan->Half();
		Check(std::abs(n.x - (.5 - t.p.x / half.x / 2)) < .02 && std::abs(n.y - (.5 - t.p.y / half.y / 2)) < .02, "each name at its town");
		for (const TownPlace &o : plan->Towns()) Check(o.people <= t.people, "the largest town comes first");
	}
	look("new-game");
	auto warned = [&](double memory, int32_t side) { Shelf other = shelf; other.memory = memory; other.map.width = other.map.depth = side; const Sheet s = Make(other, ask); for (const Part &p : s.parts) for (const Row &x : p.rows) for (const Cell &c : x.cells) if (c.text.starts_with("This computer has 8 GB")) return button(s, 1).enabled; return false; };
	Check(warned(7.9, 32) && !warned(7.9, 16) && !warned(15.9, 32) && !warned(0, 32), "a map too large for the memory says so, and may be begun all the same");

	Check(button(Make(shelf, ask), 20).pressed, "quick prices, when nothing is chosen");
	for (int i : {1, 2, 0}) Check(follow(button(Make(shelf, ask), 20 + i).act) && button(Make(shelf, ask), 20 + i).pressed && NextWorld(shelf, {}).settings[Setting::BuildingCosts] == (i == 1 ? 165 : i == 2 ? 300 : 100), "prices " + std::to_string(i));
	Check(button(Make(shelf, ask), 24).pressed, "industries that take everything, when nothing is chosen");
	for (int i : {1, 0}) Check(follow(button(Make(shelf, ask), 24 + i).act) && button(Make(shelf, ask), 24 + i).pressed && NextWorld(shelf, {}).settings[Setting::RealStocks] == i, "real stocks " + std::to_string(i));

	/* Ready-made lands: a picture of each, one of them is on, and the size, the world and the year stay. */
	Check(LandOf(shelf.map) == 0 && button(Make(shelf, ask), 40).pressed, "the first land, when nothing is chosen");
	look("new-lands-signs");
	shelf.lands = DrawLands(Threads);
	Check(shelf.lands && shelf.lands->pixels.size() == size_t(shelf.lands->wide) * size_t(shelf.lands->high) && shelf.lands->wide % LANDS == 0, "pictures of the lands");
	shelf.map.width = 4; shelf.map.depth = 2; shelf.map.seed = 77;
	std::set<uint64_t> kinds;
	for (int i = LANDS - 1; i >= 0; i--) {
		Check(follow(button(Make(shelf, ask), 40 + i).act), "a land");
		const Sheet s = Make(shelf, ask);
		int on = 0;
		for (int k = 0; k < LANDS; k++) on += button(s, 40 + k).pressed;
		Check(on == 1 && button(s, 40 + i).pressed && shelf.map.width == 4 && shelf.map.depth == 2 && shelf.map.seed == 77 && shelf.map.Problem().empty(), std::string("the land ") + Lands()[size_t(i)].name);
		kinds.insert(KeyOf(shelf.map));
		const auto land = MapPlan::Make(shelf.map, Threads);
		Check(land && !land->Towns().empty(), std::string("towns in ") + Lands()[size_t(i)].name);
	}
	Check(kinds.size() == size_t(LANDS), "all lands are different");
	shelf.map = UsualMap();
	look("new-lands");
	/* The turning choices, the climates and the names: each step is another land, and the way back is there. */
	for (int32_t id : {50, 51, 52, 53, 54, 55, 56, 64}) {
		const Button b = button(Make(shelf, ask), id);
		const MapChoices before = shelf.map;
		int now = 0;
		for (const Option &o : b.input.options) {
			now += o.now;
			if (o.now) continue;
			Given g; g.number = o.value;
			Check(follow(b.Do(g)) && KeyOf(shelf.map) != KeyOf(before) && shelf.map.Problem().empty(), b.text + ": " + o.text);
			const Button after = button(Make(shelf, ask), id);
			for (const Option &q : after.input.options) Check(q.now == (q.value == o.value), b.text + " stands at " + o.text);
			shelf.map = before;
		}
		Check(now == 1, b.text + " stands somewhere");
	}
	for (int i : {1, 2, 3, 0}) Check(follow(button(Make(shelf, ask), 60 + i).act) && shelf.map.climate == Climate(i) && button(Make(shelf, ask), 60 + i).pressed, "a climate");
	shelf.map.sea = 37; shelf.map.town_number = 120; shelf.map.depth = 2; shelf.map.width = 4;
	{
		const Sheet s = Make(shelf, ask);
		auto at = [&](int32_t id) { const Button b = button(s, id); for (const Option &o : b.input.options) if (o.now) return o.text; return std::string(); };
		Check(at(50) == "37% of the map" && at(52) == "At most 120" && at(56) == "4 by 2 km", "what the other pages chose stands there too: " + at(50) + ", " + at(52) + ", " + at(56));
		Given g; g.number = 3;
		Check(follow(button(s, 52).Do(g)) && shelf.map.towns == rv::Amount::Many && shelf.map.town_number == 0, "and a choice takes its place");
	}

	/* A world as a text. */
	shelf.map.names = NameStyle::Japan; shelf.map.spread = Spread::Groups; shelf.map.site_number = 33; shelf.map.seed = 4294967295u;
	shelf.settings[Setting::FirstYear] = 1955;
	const std::string text = button(Make(shelf, ask), 8).act.copy;
	Check(text.size() > 20 && text.size() < 90, "a short text: " + text, double(text.size()));
	Shelf friends;
	std::swap(shelf, friends);
	{
		const Button paste = button(Make(shelf, ask), 9);
		Given g;
		for (const std::string &bad : {std::string(), std::string("hello"), text.substr(0, text.size() - 2), text.substr(1), "RF-" + text.substr(8), std::string("RF-") + std::string(5000, 'x')}) {
			g.text = bad;
			const Act a = paste.Do(g);
			Check(!a.map && a.run && !a.run().empty(), "not a world: " + bad.substr(0, 20));
		}
		for (size_t i = 3; i < text.size(); i++) { std::string other = text; other[i] = other[i] == 'A' ? 'B' : 'A'; MapChoices out; if (i + 1 < text.size()) Check(!ReadWorld(other, out).empty(), "one wrong letter", double(i)); }
		g.text = "Try this one: " + text + " (it has a lovely bay)";
		Check(follow(paste.Do(g)) && shelf.settings[Setting::FirstYear] == 1955, "the text of a friend, in the middle of a letter");
		friends.map.first_year = 1955;
		Check(KeyOf(shelf.map) == KeyOf(friends.map), "it gives the same land");
	}
	shelf.map.town_wishes.push_back({});
	Check(!button(Make(shelf, ask), 8).enabled, "places of its own don't fit into a text");
	{ auto lands = friends.lands; auto sketch = friends.sketch; shelf = Shelf(); shelf.lands = lands; shelf.sketch = sketch; }

	/* All rows of all pages: each step that a click can take, and the way back. */
	int rows = 0;
	for (int tab = 1; tab < 5; tab++) {
		Check(follow(button(Make(shelf, ask), 10 + tab).act), "to page " + std::to_string(tab));
		const Sheet first = look("new-game" + std::to_string(tab));
		for (const Row &r : first.parts.back().rows) {
			if (r.buttons.empty() || !r.buttons[0].enabled) continue;
			rows++;
			const Shelf before = shelf;
			const Button &b = r.buttons[0];
			auto shown = [&] { const Sheet now = Make(shelf, ask); for (const Row &q : now.parts.back().rows) if (q.key == r.key) return q.buttons[0].text; return std::string("gone"); };
			bool moved = b.input.need != Need::Nothing;
			std::vector<int64_t> tries;
			for (const Option &o : b.input.options) tries.push_back(o.value);
			if (tries.empty()) tries = {b.input.least, b.input.most};
			for (int64_t v : tries) {
				if (b.input.need != Need::Nothing && v == b.input.number) continue;
				if (std::any_of(b.input.options.begin(), b.input.options.end(), [&](const Option &o) { return o.value == v && o.now; })) continue;
				Given g; g.number = v;
				moved = follow(b.Do(g)) && shown() != b.text;
				Check(moved, "a choice that changes nothing: " + r.cells[0].text + " " + std::to_string(v));
				if (tab < 3 || r.key >= 200) Check(KeyOf(shelf.map) != KeyOf(before.map), "the land knows of it: " + r.cells[0].text);
				shelf = before;
			}
			Check(moved, "nothing to choose: " + r.cells[0].text);
			Check(shelf.map.Problem().empty(), "it leaves a map that works: " + r.cells[0].text);
		}
	}
	ask.tab = 0;
	Check(rows > 25, "many choices: " + std::to_string(rows));
	Check(follow(button(Make(shelf, ask), 2).act) && KeyOf(shelf.map) != shelf.sketch->key, "another world");
	look("new-other");
	Given g; g.number = 4711;
	Check(follow(button(Make(shelf, ask), 3).Do(g)) && shelf.map.seed == 4711, "a world by its number");
	shelf.settings[Setting::FirstYear] = 1931;
	Check(button(Make(shelf, ask), 1).act.start && NextWorld(shelf, {}).map.first_year == 1931 && NextWorld(shelf, {}).map.seed == 4711, "and begin");
	shelf.map.width = 3;
	Check(!button(Make(shelf, ask), 1).enabled && !DrawSketch(shelf.map, Threads), "not with a map that can't be made");
	/* The pictures of some other lands, to look at. */
	if (std::getenv("RV_PNG")) for (int i = 0; i < 4; i++) {
		shelf.map = UsualMap(); ask.tab = 0;
		shelf.map.seed = uint32_t(20 + i); shelf.map.width = shelf.map.depth = i == 1 ? 16 : 8;
		UseLand(shelf.map, i == 0 ? 1 : i == 1 ? 4 : i == 2 ? 7 : 8);
		shelf.sketch = DrawSketch(shelf.map, Threads);
		look("new-land" + std::to_string(i));
	}
}

} // namespace rvui

int main(int count, char **args)
{
	const std::string part = count > 1 ? args[1] : "";
	if (part.empty() || part == "look") rvui::TestLook();
	if (part.empty() || part == "settings") rvui::TestSettings();
	if (part.empty() || part == "story") rvui::TestStory();
	if (part.empty() || part == "maker") rvui::TestMaker();
	if (part.empty() || part == "rivals") rvui::TestRivals();
	if (part.empty() || part == "menu") rvui::TestMenu();
	if (part.empty() || part == "new") rvui::TestNewGame();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
