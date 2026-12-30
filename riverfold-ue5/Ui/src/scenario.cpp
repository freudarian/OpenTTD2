// Riverfold: the editor of scenarios: the story, its goals and pages, and the moment when it begins.
#include "firm.h"
#include "rvui/game.h"
#include "rv/safe.h"
#include <algorithm>
#include <cmath>

namespace rvui {

using namespace rv;

static const char *const ONLY_HOST = "Only the host can do this.";
static const char *const KINDS[] = {"Carry cargo", "Connect two places", "Worth", "Own money", "People", "Performance"};
static const char *const KIND_ICONS[] = {"Goods", "Flows", "Companies", "Money", "People", "League"};
static_assert(std::size(KINDS) == size_t(GoalKind::COUNT) && std::size(KIND_ICONS) == size_t(GoalKind::COUNT));
static const char *const WHENS[] = {"At the start", "On a day", "Goal reached", "Goal failed", "Won", "Lost", "By a button"};
static_assert(std::size(WHENS) == size_t(StoryPage::When::COUNT));

/* ---------------------------------------------------------------- Pieces */

using Tell = rv::SafeFunction<rv::Command(const Given &)>;
static rv::SafeFunction<Act(const Given &)> Sending(Tell make) { return [make](const Given &g) { Act a; a.commands = {make(g)}; return a; }; }

/** A field that shows what is in it. */
static Button Write(int32_t id, const char *icon, const std::string &empty, const std::string &now, std::string tip, Tell make)
{
	Input in;
	in.need = Need::Text; in.question = tip; in.text = now;
	Button b = Press(id, icon, now.empty() ? empty : now.size() > 60 ? now.substr(0, now.find(' ', 50)) + "..." : now, std::move(tip), in, Sending(std::move(make)));
	b.shape = Shape::Field;
	return b;
}
static Button Amount(int32_t id, const char *icon, std::string text, std::string tip, int64_t now, int64_t least, int64_t most, int64_t step, Measure measure, Tell make)
{
	Input in;
	in.need = Need::Number; in.question = tip; in.number = std::clamp(now, least, most); in.least = least; in.most = most; in.step = step; in.measure = measure;
	return Press(id, icon, std::move(text), std::move(tip), in, Sending(std::move(make)));
}
static Button Switch(int32_t id, const char *icon, std::string text, std::string tip, bool now, rv::Command command)
{
	Act a;
	a.commands = {std::move(command)};
	Button b = Press(id, icon, std::move(text), std::move(tip), a);
	b.pressed = now; b.badge = now ? "Check" : "";
	return b;
}
static Button Drop(int32_t id, std::string tip, std::string question, Act act)
{
	Input sure;
	sure.need = Need::Sure; sure.question = std::move(question);
	Button b = Press(id, "Bin", "", std::move(tip), sure, [act](const Given &) { return act; });
	b.shape = Shape::Danger;
	return b;
}
static Act One(rv::Command c) { Act a; a.commands = {std::move(c)}; return a; }
static void Host(const Ask &ask, Sheet &s)
{
	if (ask.host) return;
	/* What only shows another page still works for guests. */
	auto grey = [](Button &b) { if (b.then || !b.act.commands.empty()) Grey(b, ONLY_HOST); };
	for (Part &p : s.parts) { for (Button &b : p.buttons) grey(b); for (Row &r : p.rows) for (Button &b : r.buttons) grey(b); }
}
static Ask Edit(const Ask &ask, Window window, uint32_t about, ScenarioTab tab) { Ask a = Open(ask, window, about); if (window == Window::Scenario) a.tab = int32_t(tab); return a; }

/* ---------------------------------------------------------------- The first page: what it is about */

static SetStory Now(const Story &t) { return {t.title, t.maker, t.about, t.ranks}; }

static void About(const World &w, const Ask &ask, Sheet &s)
{
	const SetStory now = Now(w.Tale());
	auto put = [ask](SetStory next) { return By(ask, StoryCommand{std::move(next)}); };
	Part names;
	names.kind = Part::Kind::Buttons;
	names.buttons.push_back(Write(10, "Story", "Title", now.title, "The title of the scenario", [=](const Given &g) { SetStory n = now; n.title = g.text; return put(n); }));
	names.buttons.push_back(Write(11, "Person", "Made by", now.maker, "Who made it", [=](const Given &g) { SetStory n = now; n.maker = g.text; return put(n); }));
	s.parts.push_back(std::move(names));

	Part text;
	text.kind = Part::Kind::Table; text.title = "What it is about"; text.empty = "Nothing yet. Players see this before they begin.";
	text.columns.resize(1);
	text.columns[0].grows = true;
	for (size_t i = 0; i < now.about.size(); i++) {
		Row r;
		r.key = i + 1;
		r.cells = {Say(now.about[i])};
		Button edit = Write(1, "Edit", "", now.about[i], "Change this text", [=](const Given &g) { SetStory n = now; n.about[i] = g.text; return put(n); });
		edit.text.clear(); edit.shape = Shape::Normal;
		r.buttons.push_back(edit);
		SetStory less = now;
		less.about.erase(less.about.begin() + std::ptrdiff_t(i));
		r.buttons.push_back(Drop(2, "Take this text away", "Take this text away?", One(put(less))));
		text.rows.push_back(std::move(r));
	}
	text.total = int32_t(text.rows.size());
	Button add = Write(12, "Edit", "Text", "", "Add a piece of text", [=](const Given &g) { SetStory n = now; n.about.push_back(g.text); return put(n); });
	add.badge = "Plus"; add.shape = Shape::Normal;
	text.buttons.push_back(Grey(add, now.about.size() >= 40 ? "There can be at most 40." : ""));
	s.parts.push_back(std::move(text));

	Part ranks;
	ranks.kind = Part::Kind::Table; ranks.title = "Ranks"; ranks.empty = "No ranks. They give players a title for their points.";
	ranks.columns.resize(2);
	ranks.columns[0].title = "From"; ranks.columns[0].widest = "1,000 points"; ranks.columns[0].right = true;
	ranks.columns[1].title = "Rank"; ranks.columns[1].grows = true;
	for (size_t i = 0; i < now.ranks.size(); i++) {
		Row r;
		r.key = i + 1;
		r.cells = {Number(now.ranks[i].points, Measure::Count), Say(now.ranks[i].name)};
		r.buttons.push_back(Amount(1, "League", "", "From how many points", now.ranks[i].points, -100000, 1000000, 10, Measure::Count, [=](const Given &g) { SetStory n = now; n.ranks[i].points = int32_t(g.number); return put(n); }));
		Button edit = Write(2, "Edit", "", now.ranks[i].name, "Another name", [=](const Given &g) { SetStory n = now; n.ranks[i].name = g.text; return put(n); });
		edit.text.clear(); edit.shape = Shape::Normal;
		r.buttons.push_back(edit);
		SetStory less = now;
		less.ranks.erase(less.ranks.begin() + std::ptrdiff_t(i));
		r.buttons.push_back(Drop(3, "Take this rank away", "Take this rank away?", One(put(less))));
		ranks.rows.push_back(std::move(r));
	}
	ranks.total = int32_t(ranks.rows.size());
	const int32_t next = now.ranks.empty() ? 0 : std::min(now.ranks.back().points, 900000) + 100;
	Button more = Write(13, "League", "Rank", "", "Add a rank, from " + Count(next) + " points", [=](const Given &g) { SetStory n = now; n.ranks.push_back({next, g.text}); return put(n); });
	more.badge = "Plus"; more.shape = Shape::Normal;
	ranks.buttons.push_back(Grey(more, now.ranks.size() >= 20 ? "There can be at most 20." : ""));
	s.parts.push_back(std::move(ranks));
}

/* ---------------------------------------------------------------- Goals */

/** Towns and industries with their places, to find what a click on the map means. */
using Places = std::shared_ptr<const std::vector<std::pair<Party, Vec2>>>;
static Places PlacesOf(const World &w, bool towns_only)
{
	auto out = std::make_shared<std::vector<std::pair<Party, Vec2>>>();
	for (const TownSpot &t : w.Here().towns) out->emplace_back(Party{Party::Type::Town, t.id}, t.centre);
	if (!towns_only) for (const SitePtr &s : *w.Money()->Sites()) if (w.Money()->industries.contains(s->id)) out->emplace_back(Party{Party::Type::Industry, s->id}, Vec2{s->x / 1000.0, s->y / 1000.0});
	return out;
}
/** An industry must be hit nearly, because towns are larger. */
static Party At(const std::vector<std::pair<Party, Vec2>> &places, Vec2 p)
{
	Party out;
	double best = 1e18;
	for (auto &[party, q] : places) {
		const double d = std::max(0.0, (q - p).Length() - (party.type == Party::Type::Industry ? 120 : 0));
		if (d < best) { best = d; out = party; }
	}
	return out;
}
static Goal Fresh(const World &w, GoalKind kind)
{
	Goal g;
	g.kind = kind; g.points = 100;
	const auto &towns = w.Here().towns;
	switch (kind) {
		case GoalKind::Carry: g.amount = 1000; break;
		case GoalKind::Connect: g.amount = 200; g.cargo = Cargo::People; if (towns.size() > 1) { g.from = {Party::Type::Town, towns[0].id}; g.to = {Party::Type::Town, towns[1].id}; } break;
		case GoalKind::Value: g.amount = 100000000000 / 10; break;
		case GoalKind::Cash: g.amount = 100000000000 / 20; break;
		case GoalKind::People: g.amount = 5000; if (!towns.empty()) { g.to = {Party::Type::Town, towns[0].id}; g.amount = std::max<int64_t>(1000, (towns[0].people * 3 / 2 + 999) / 1000 * 1000); } break;
		default: g.amount = 500;
	}
	return g;
}
static void Goals(const World &w, const Ask &ask, Sheet &s)
{
	const Story &tale = w.Tale();
	const Place place = w.Here();
	Part list;
	list.kind = Part::Kind::Table; list.empty = "No goals yet. A scenario without goals is only a story.";
	list.columns.resize(3);
	list.columns[0].title = "Goal"; list.columns[0].grows = true;
	list.columns[1].title = "For"; list.columns[1].widest = "Needed to win";
	list.columns[2].title = "Points"; list.columns[2].widest = "1,000"; list.columns[2].right = true;
	list.total = int32_t(tale.goals.size());
	list.from = s.from = std::clamp(ask.from, 0, std::max(0, list.total - std::max(1, ask.count)));
	int32_t n = -1;
	for (auto &[id, g] : tale.goals) {
		if (++n < list.from) continue;
		if (n >= list.from + std::max(1, ask.count)) break;
		Row r;
		r.key = id;
		Cell what = Say(tale.TextOf(g, *w.Money(), place.towns));
		what.icon = KIND_ICONS[size_t(g.kind)];
		r.cells = {what, Say(g.must ? "Needed to win" : g.again ? "Points each time" : "Points", Tone::Dim), Number(g.points, Measure::Count)};
		r.act = Go(Open(ask, Window::GoalMaker, id));
		PutGoal drop;
		drop.goal.id = id; drop.drop = true;
		r.buttons.push_back(Drop(1, "Take this goal away", "Take this goal away?", One(By(ask, StoryCommand{drop}))));
		list.rows.push_back(std::move(r));
	}
	s.parts.push_back(std::move(list));
	Part add;
	add.kind = Part::Kind::Buttons; add.title = "New goal";
	const bool full = tale.goals.size() >= 100;
	for (int i = 0; i < int(GoalKind::COUNT); i++) {
		PutGoal put;
		put.goal = Fresh(w, GoalKind(i));
		Act a = One(By(ask, StoryCommand{put}));
		a.go = Open(ask, Window::GoalMaker); a.about_new = true;
		Button b = Press(20 + i, KIND_ICONS[i], KINDS[i], std::string("A new goal: ") + Lower(KINDS[i]), a);
		b.badge = "Plus";
		Grey(b, full ? "There can be at most 100 goals." : "");
		add.buttons.push_back(Grey(b, GoalKind(i) == GoalKind::Connect && w.Here().towns.size() < 2 ? "The map needs two towns for this." : ""));
	}
	s.parts.push_back(std::move(add));
}

Sheet MakeGoalMaker(const World &w, const Ask &ask)
{
	const Story &tale = w.Tale();
	Sheet s;
	auto found = tale.goals.find(ask.about);
	if (found == tale.goals.end()) { s.gone = true; return s; }
	const Goal g = found->second;
	const Place place = w.Here();
	const Economy &e = *w.Money();
	auto put = [ask, g](auto change) { return [ask, g, change](const Given &given) { PutGoal p; p.goal = g; change(p.goal, given); return By(ask, StoryCommand{p}); }; };
	auto now = [&](auto change) { return put([change](Goal &x, const Given &) { change(x); })({}); };
	s.title = KINDS[size_t(g.kind)]; s.icon = KIND_ICONS[size_t(g.kind)]; s.company = ask.company;
	s.back = Edit(ask, Window::Scenario, 0, ScenarioTab::Goals);
	Part words;
	words.rows.push_back(Sentence(tale.TextOf(g, e, place.towns), Tone::Title));
	s.parts.push_back(std::move(words));

	Part what;
	what.kind = Part::Kind::Buttons;
	const bool money = g.kind == GoalKind::Value || g.kind == GoalKind::Cash;
	const int64_t most = g.kind == GoalKind::Rating ? 1000 : money ? 100000000000000 : 100000000, step = g.kind == GoalKind::Rating ? 10 : money ? 100000000 : 100;
	what.buttons.push_back(Amount(1, "Goals", money ? Cash(g.amount) : Count(g.amount), "How much", g.amount, 1, std::max(most, g.amount), step, money ? Measure::Money : Measure::Count, put([](Goal &x, const Given &v) { x.amount = v.number; })));
	if (g.kind == GoalKind::Carry || g.kind == GoalKind::Connect) {
		Input in;
		in.need = Need::Pick; in.question = "Which cargo";
		in.options.push_back({-1, "", "All cargo", true, "", g.cargo == NOTHING});
		for (int i = 0; i < CargosEnd(); i++) if (Cargo(i) != NOTHING) in.options.push_back({i, rvui::IconOf(Cargo(i)), CargoName(Cargo(i)), true, "", g.cargo == Cargo(i)});
		what.buttons.push_back(Press(2, g.cargo == NOTHING ? "Goods" : rvui::IconOf(g.cargo), g.cargo == NOTHING ? "All cargo" : CargoName(g.cargo), "Which cargo", in, Sending(put([](Goal &x, const Given &v) { x.cargo = v.number < 0 ? NOTHING : Cargo(v.number); }))));
	}
	s.parts.push_back(std::move(what));
	if (g.kind == GoalKind::Carry || g.kind == GoalKind::Connect || g.kind == GoalKind::People) {
		Part where;
		where.kind = Part::Kind::Buttons; where.title = "Where";
		const Places places = PlacesOf(w, g.kind == GoalKind::People);
		for (const bool to : {false, true}) {
			if (!to && g.kind == GoalKind::People) continue;
			const Party &party = to ? g.to : g.from;
			const bool any = party.type == Party::Type::None;
			Input in;
			in.need = Need::Place; in.question = g.kind == GoalKind::People ? "Click a town" : "Click a town or an industry";
			Button b = Press(to ? 11 : 10, party.type == Party::Type::Town ? "Towns" : any ? "Place" : "Industries", (to ? "To " : "From ") + (any ? g.kind == GoalKind::People ? std::string("the whole map") : std::string("anywhere") : e.NameOf(party, place)), to ? "Choose where it goes" : "Choose where it comes from", in, Sending(put([places, to](Goal &x, const Given &v) { (to ? x.to : x.from) = At(*places, v.place); })));
			if (g.kind == GoalKind::People) b.text = any ? "The whole map" : e.NameOf(party, place), b.tip = "Choose the town that must grow";
			where.buttons.push_back(Grey(b, places->empty() ? "There are no towns." : ""));
			if (g.kind != GoalKind::Connect) {
				Button clear = Press(to ? 13 : 12, "Undo", "", g.kind == GoalKind::People ? "The whole map" : "Anywhere", One(now([to](Goal &x) { (to ? x.to : x.from) = {}; })));
				where.buttons.push_back(Grey(clear, any ? "It is so already." : ""));
			}
		}
		s.parts.push_back(std::move(where));
	}

	Part until;
	until.kind = Part::Kind::Buttons; until.title = "Time and reward";
	const int32_t year = g.until ? DateOf(g.until).year : e.Today().year + 10;
	until.buttons.push_back(Amount(20, "Calendar", g.until ? "Before " + Date(g.until) : "Always time", "Before 1 January of which year", std::clamp(year, 1800, 3000), 1800, 3000, 1, Measure::None, put([](Goal &x, const Given &v) { x.until = DayOf(int32_t(v.number), 1, 1); })));
	Button always = Press(21, "Undo", "", "There is always time", One(now([](Goal &x) { x.until = 0; })));
	until.buttons.push_back(Grey(always, g.until ? "" : "It is so already."));
	until.buttons.push_back(Amount(22, "League", Count(g.points) + " points", "How many points", g.points, -1000000, 1000000, 10, Measure::Count, put([](Goal &x, const Given &v) { x.points = int32_t(v.number); })));
	until.buttons.push_back(Amount(23, "Money", Cash(g.reward), "Money for who reaches it", g.reward, 0, 100000000000, 10000000, Measure::Money, put([](Goal &x, const Given &v) { x.reward = v.number; })));
	s.parts.push_back(std::move(until));

	Part how;
	how.kind = Part::Kind::Buttons;
	how.buttons.push_back(Switch(30, "Goals", "Needed to win", "Without this goal nobody wins. When it fails the scenario is lost", g.must, now([](Goal &x) { x.must = !x.must; if (x.must) x.again = false; })));
	how.buttons.push_back(Switch(31, "Renew", "Again and again", "It never ends, and gives points each time", g.again, now([](Goal &x) { x.again = !x.again; if (x.again) x.must = false; })));
	how.buttons.push_back(Switch(32, "Wait", "Comes later", "It is not there until a button on a page brings it", g.waits, now([](Goal &x) { x.waits = !x.waits; })));
	how.buttons.push_back(Write(33, "Edit", "Own words", g.text, "The goal in your own words. Empty: the sentence above", put([](Goal &x, const Given &v) { x.text = v.text; })));
	PutGoal drop;
	drop.goal.id = g.id; drop.drop = true;
	Act gone = One(By(ask, StoryCommand{drop}));
	gone.go = s.back;
	how.buttons.push_back(Drop(34, "Take this goal away", "Take this goal away?", gone));
	s.parts.push_back(std::move(how));
	Host(ask, s);
	return s;
}

/* ---------------------------------------------------------------- Pages */

static std::string TitleOf(const StoryPage &p) { return p.title.empty() ? "Page " + std::to_string(p.id) : p.title; }

static void Pages(const World &w, const Ask &ask, Sheet &s)
{
	const Story &tale = w.Tale();
	Part list;
	list.kind = Part::Kind::Table; list.empty = "No pages yet. They tell the story.";
	list.columns.resize(3);
	list.columns[0].title = "Page"; list.columns[0].grows = true;
	list.columns[1].title = "Comes"; list.columns[1].widest = "1 Jan 1950";
	list.columns[2].title = "Buttons"; list.columns[2].widest = "6"; list.columns[2].right = true;
	list.total = int32_t(tale.pages.size());
	list.from = s.from = std::clamp(ask.from, 0, std::max(0, list.total - std::max(1, ask.count)));
	int32_t n = -1;
	for (auto &[id, p] : tale.pages) {
		if (++n < list.from) continue;
		if (n >= list.from + std::max(1, ask.count)) break;
		Row r;
		r.key = id;
		Cell name = Say(TitleOf(p));
		name.icon = "Story";
		r.cells = {name, Say(p.when == StoryPage::When::Day ? Date(p.day) : WHENS[size_t(p.when)], Tone::Dim), Number(double(p.buttons.size()), Measure::Count)};
		r.act = Go(Open(ask, Window::PageMaker, id));
		PutPage drop;
		drop.page.id = id; drop.drop = true;
		r.buttons.push_back(Drop(1, "Take this page away", "Take the page \"" + TitleOf(p) + "\" away?", One(By(ask, StoryCommand{drop}))));
		list.rows.push_back(std::move(r));
	}
	s.parts.push_back(std::move(list));
	Part add;
	add.kind = Part::Kind::Buttons;
	PutPage put;
	put.page.title = "A new page";
	put.page.when = tale.pages.empty() ? StoryPage::When::Start : StoryPage::When::Called;
	Act a = One(By(ask, StoryCommand{put}));
	a.go = Open(ask, Window::PageMaker); a.about_new = true;
	Button b = Press(20, "Story", "New page", "Write a new page", a);
	b.badge = "Plus";
	add.buttons.push_back(Grey(b, tale.pages.size() >= 200 ? "There can be at most 200 pages." : ""));
	s.parts.push_back(std::move(add));
}

Sheet MakePageMaker(const World &w, const Ask &ask)
{
	const Story &tale = w.Tale();
	Sheet s;
	auto found = tale.pages.find(ask.about);
	if (found == tale.pages.end()) { s.gone = true; return s; }
	/* Shared, because a picture can be large and every button keeps the page. */
	const auto page = std::make_shared<const StoryPage>(found->second);
	const StoryPage &p = *page;
	const Place place = w.Here();
	const Economy &e = *w.Money();
	auto put = [ask, page](auto change) { return [ask, page, change](const Given &given) { PutPage c; c.page = *page; change(c.page, given); return By(ask, StoryCommand{std::move(c)}); }; };
	/* A question before it is also why the picture is only copied for a click, and not each time that the window is drawn. */
	auto drop = [&](int32_t id, const char *icon, std::string tip, auto change) {
		Input sure;
		sure.need = Need::Sure; sure.question = tip + "?";
		Button b = Press(id, icon, "", std::move(tip), sure, Sending(put([change](StoryPage &x, const Given &) { change(x); })));
		b.shape = Shape::Danger;
		return b;
	};
	s.title = TitleOf(p); s.icon = "Story"; s.company = ask.company;
	s.back = Edit(ask, Window::Scenario, 0, ScenarioTab::Pages);

	Part top;
	top.kind = Part::Kind::Buttons;
	top.buttons.push_back(Write(1, "Story", "Title", p.title, "The title of this page", put([](StoryPage &x, const Given &v) { x.title = v.text; })));
	top.buttons.push_back(Press(2, "Seen", "Look at it", "See this page as players do", Go(Open(ask, Window::Page, p.id))));
	Grey(top.buttons.back(), tale.begun ? "The story has begun." : "");
	s.parts.push_back(std::move(top));

	Part when;
	when.kind = Part::Kind::Buttons; when.title = "When it comes";
	Input at;
	at.need = Need::Pick; at.question = "When this page comes";
	const uint32_t first = tale.goals.empty() ? 0 : tale.goals.begin()->first;
	for (int i = 0; i < int(StoryPage::When::COUNT); i++) {
		Option o{i, "", WHENS[i]};
		o.now = int(p.when) == i;
		if ((StoryPage::When(i) == StoryPage::When::Done || StoryPage::When(i) == StoryPage::When::Failed) && !first) { o.enabled = false; o.why = "Make a goal first."; }
		at.options.push_back(o);
	}
	const int32_t today = e.clock.calendar;
	when.buttons.push_back(Press(10, "Clock", WHENS[size_t(p.when)], "When this page comes", at, Sending(put([first, today](StoryPage &x, const Given &v) {
		x.when = StoryPage::When(v.number);
		const bool goal = x.when == StoryPage::When::Done || x.when == StoryPage::When::Failed;
		if (goal && !x.goal) x.goal = first;
		if (!goal) x.goal = 0;
		if (x.when == StoryPage::When::Day && !x.day) x.day = DayOf(DateOf(today).year + 1, 1, 1);
	}))));
	auto goals = [&](uint32_t now, bool none) {
		Input in;
		in.need = Need::Pick; in.question = "Which goal";
		if (none) in.options.push_back({0, "", "No goal", true, "", !now});
		for (auto &[id, g] : tale.goals) in.options.push_back({id, KIND_ICONS[size_t(g.kind)], tale.TextOf(g, e, place.towns), true, "", now == id});
		return in;
	};
	if (p.when == StoryPage::When::Done || p.when == StoryPage::When::Failed) {
		auto g = tale.goals.find(p.goal);
		when.buttons.push_back(Press(11, "Goals", g == tale.goals.end() ? "Which goal" : tale.TextOf(g->second, e, place.towns), "Which goal", goals(p.goal, false), Sending(put([](StoryPage &x, const Given &v) { x.goal = uint32_t(v.number); }))));
	}
	if (p.when == StoryPage::When::Day) {
		const rv::Date d = DateOf(p.day);
		when.buttons.push_back(Amount(12, "Calendar", std::to_string(d.year), "Which year", std::clamp(d.year, 1800, 3000), 1800, 3000, 1, Measure::None, put([d](StoryPage &x, const Given &v) { x.day = DayOf(int32_t(v.number), d.month, 1); })));
		when.buttons.push_back(Amount(13, "Calendar", "Month " + std::to_string(d.month), "Which month", d.month, 1, 12, 1, Measure::None, put([d](StoryPage &x, const Given &v) { x.day = DayOf(d.year, int32_t(v.number), 1); })));
	}
	s.parts.push_back(std::move(when));

	Part text;
	text.kind = Part::Kind::Table; text.title = "Text"; text.empty = "Nothing yet.";
	text.columns.resize(1);
	text.columns[0].grows = true;
	for (size_t i = 0; i < p.text.size(); i++) {
		Row r;
		r.key = i + 1;
		r.cells = {Say(p.text[i])};
		Button edit = Write(1, "Edit", "", p.text[i], "Change this text", put([i](StoryPage &x, const Given &v) { x.text[i] = v.text; }));
		edit.text.clear(); edit.shape = Shape::Normal;
		r.buttons.push_back(edit);
		r.buttons.push_back(drop(2, "Bin", "Take this text away", [i](StoryPage &x) { x.text.erase(x.text.begin() + std::ptrdiff_t(i)); }));
		text.rows.push_back(std::move(r));
	}
	text.total = int32_t(text.rows.size());
	Button add = Write(20, "Edit", "Text", "", "Add a piece of text", put([](StoryPage &x, const Given &v) { x.text.push_back(v.text); }));
	add.badge = "Plus"; add.shape = Shape::Normal;
	text.buttons.push_back(Grey(add, p.text.size() >= 40 ? "There can be at most 40." : ""));
	s.parts.push_back(std::move(text));

	Part show;
	show.kind = Part::Kind::Buttons; show.title = "To look at";
	Input file;
	file.need = Need::File; file.question = "Choose a PNG of at most 300 kilobytes"; file.text = "png";
	show.buttons.push_back(Press(30, "Camera", p.picture.empty() ? "Picture" : "Another picture", "Choose a picture for this page: a PNG of at most 300 kilobytes", file, Sending(put([](StoryPage &x, const Given &v) { x.picture.assign(v.text.begin(), v.text.end()); }))));
	if (!p.picture.empty()) show.buttons.push_back(drop(31, "Bin", "Take the picture away", [](StoryPage &x) { x.picture.clear(); }));
	Input where;
	where.need = Need::Place; where.question = "Click what this page is about";
	Button spot = Press(32, "Place", p.look ? "Another place" : "Place", "The camera goes to this place", where, Sending(put([](StoryPage &x, const Given &v) { x.look = true; x.x = int32_t(std::lround(v.place.x * 1000)); x.y = int32_t(std::lround(v.place.y * 1000)); })));
	spot.pressed = p.look;
	show.buttons.push_back(spot);
	if (p.look) { show.buttons.push_back(drop(33, "Undo", "Let the camera stay where it is", [](StoryPage &x) { x.look = false; x.x = x.y = 0; })); show.buttons.back().shape = Shape::Normal; }
	s.parts.push_back(std::move(show));

	Part answers;
	answers.kind = Part::Kind::Table; answers.title = "Buttons"; answers.empty = "Without buttons there is only one to close the page.";
	answers.columns.resize(4);
	static const char *const TITLES[] = {"Button", "Opens", "Brings", "Money"}, *const WIDEST[] = {"", "A page", "A goal", "- $ 100,000"};
	for (size_t i = 0; i < 4; i++) { answers.columns[i].title = TITLES[i]; answers.columns[i].widest = WIDEST[i]; }
	answers.columns[0].grows = true; answers.columns[3].right = true;
	for (size_t i = 0; i < p.buttons.size(); i++) {
		const PageButton &q = p.buttons[i];
		Row r;
		r.key = i + 1;
		auto next = tale.pages.find(q.page);
		r.cells = {Say(q.text), Say(next == tale.pages.end() ? "" : TitleOf(next->second), Tone::Dim), Say(q.goal ? "A goal" : "", Tone::Dim), q.money ? Number(double(q.money), Measure::Money, Gain(q.money)) : Say("")};
		Button edit = Write(1, "Edit", "", q.text, "Change the text of this button", put([i](StoryPage &x, const Given &v) { x.buttons[i].text = v.text; }));
		edit.text.clear(); edit.shape = Shape::Normal;
		r.buttons.push_back(edit);
		Input to;
		to.need = Need::Pick; to.question = "Which page it opens";
		to.options.push_back({0, "", "No page", true, "", !q.page});
		for (auto &[id, other] : tale.pages) if (id != p.id) to.options.push_back({id, "Story", TitleOf(other), true, "", q.page == id});
		r.buttons.push_back(Press(2, "Story", "", "Which page it opens", to, Sending(put([i](StoryPage &x, const Given &v) { x.buttons[i].page = uint32_t(v.number); }))));
		r.buttons.push_back(Press(3, "Goals", "", "Which goal it brings", goals(q.goal, true), Sending(put([i](StoryPage &x, const Given &v) { x.buttons[i].goal = uint32_t(v.number); }))));
		r.buttons.push_back(Amount(4, "Money", "", "Money that it gives, or costs", q.money, -100000000000, 100000000000, 1000000, Measure::Money, put([i](StoryPage &x, const Given &v) { x.buttons[i].money = v.number; })));
		r.buttons.push_back(drop(5, "Bin", "Take this button away", [i](StoryPage &x) { x.buttons.erase(x.buttons.begin() + std::ptrdiff_t(i)); }));
		answers.rows.push_back(std::move(r));
	}
	answers.total = int32_t(answers.rows.size());
	Button more = Write(40, "Check", "Button", "", "Add a button that players can press", put([](StoryPage &x, const Given &v) { x.buttons.push_back({v.text}); }));
	more.badge = "Plus"; more.shape = Shape::Normal;
	answers.buttons.push_back(Grey(more, p.buttons.size() >= 6 ? "There can be at most six." : ""));
	s.parts.push_back(std::move(answers));
	Host(ask, s);
	return s;
}

/* ---------------------------------------------------------------- It begins */

/** Ask::filter: 0 the year, 1 one more than the loan at the start in thousands, 2: 1 when companies keep what they have. */
static void Begin(const World &w, const Ask &ask, Sheet &s)
{
	const Economy &e = *w.Money();
	const Story &tale = w.Tale();
	const SettingSpec &years = SpecOf(Setting::FirstYear), &loans = SpecOf(Setting::StartLoan);
	const int32_t year = std::clamp(ask.Filter(0) ? ask.Filter(0) : e.Today().year, years.least, years.most);
	const int32_t loan = std::clamp(ask.Filter(1) ? ask.Filter(1) - 1 : e.settings[Setting::StartLoan], loans.least, loans.most);
	const bool keep = ask.Filter(2) != 0;
	Part words;
	words.rows.push_back(Sentence("The world as it is now becomes the start. Before that nothing counts, so take your time."));
	if (tale.begun) { words.rows.push_back(Sentence("This scenario has begun already. You can begin again.", Tone::Warning)); words.rows.back().cells[0].icon = "Warning"; }
	s.parts.push_back(std::move(words));
	Part choose;
	choose.kind = Part::Kind::Buttons;
	Input when;
	when.need = Need::Number; when.question = "In which year it begins"; when.number = year; when.least = years.least; when.most = years.most;
	choose.buttons.push_back(Press(10, "Calendar", std::to_string(year), "It begins on 1 January of this year", when, [ask](const Given &g) { return Go(ask.With(0, int32_t(g.number))); }));
	Input much;
	much.need = Need::Number; much.question = "Loan at the start"; much.measure = Measure::Money; much.number = loan * 100000ll; much.least = loans.least * 100000ll; much.most = loans.most * 100000ll; much.step = 25000000;
	choose.buttons.push_back(Press(11, "Loan", Cash(loan * 100000ll), "Money that a company borrows at the start", much, [ask](const Given &g) { return Go(ask.With(1, int32_t(g.number / 100000) + 1)); }));
	Button clean = Press(12, "Clear", "Empty land", keep ? "Companies keep all they have. Click for a start without companies, stations and tracks" : "All companies, vehicles, stations and tracks go. Roads and canals stay", Go(ask.With(2, !keep)));
	clean.pressed = !keep; clean.badge = keep ? "" : "Check";
	choose.buttons.push_back(clean);
	s.parts.push_back(std::move(choose));
	/* A goal that would be over before it begins is refused. */
	std::string no;
	for (auto &[id, g] : tale.goals) if (g.until && g.until <= DayOf(year, 1, 1) && no.empty()) no = "A goal would be over before " + std::to_string(year) + ".";
	Part go;
	go.kind = Part::Kind::Buttons;
	Input sure;
	sure.need = Need::Sure; sure.question = keep ? "Begin the scenario? All books start again." : "Begin the scenario? All companies and what they built disappear.";
	BeginStory begin;
	begin.year = year; begin.clean = !keep; begin.rules = {{Setting::StartLoan, loan}};
	Button start = Press(20, "Play", "Begin", "Make this the start, and save it as a scenario", sure, [ask, begin, name = tale.title.empty() ? std::string("Scenario") : tale.title](const Given &) {
		Act a = One(By(ask, StoryCommand{begin}));
		a.done = "The scenario is ready.";
		a.keep = Keep{Keep::What::Scenario, name, ""};
		a.go = Open(ask, Window::Story);
		return a;
	});
	start.shape = Shape::Main;
	go.buttons.push_back(Grey(start, no));
	s.parts.push_back(std::move(go));
}

Sheet MakeScenario(const World &w, const Ask &given)
{
	static const char *const ICONS[] = {"Story", "Goals", "List", "Play"}, *const NAMES[] = {"Story", "Goals", "Pages", "Begin"}, *const TIPS[] = {"Title, text and ranks", "What players have to do", "What players read", "Make it a scenario"};
	Ask ask = given;
	ask.tab = std::clamp(ask.tab, 0, int32_t(ScenarioTab::COUNT) - 1);
	const Story &tale = w.Tale();
	Sheet s;
	s.title = tale.title.empty() ? "Scenario" : tale.title; s.icon = "Edit"; s.company = ask.company;
	Part tabs;
	tabs.kind = Part::Kind::Buttons;
	for (int i = 0; i < int(ScenarioTab::COUNT); i++) {
		Button b = Press(1 + i, ICONS[i], NAMES[i], TIPS[i], Go(Edit(ask, Window::Scenario, 0, ScenarioTab(i))));
		b.pressed = ask.tab == i; b.shape = Shape::Tab;
		tabs.buttons.push_back(b);
	}
	s.parts.push_back(std::move(tabs));
	switch (ScenarioTab(ask.tab)) {
		case ScenarioTab::Goals: Goals(w, ask, s); break;
		case ScenarioTab::Pages: Pages(w, ask, s); break;
		case ScenarioTab::Begin: Begin(w, ask, s); break;
		default: About(w, ask, s);
	}
	Host(ask, s);
	return s;
}

} // namespace rvui
