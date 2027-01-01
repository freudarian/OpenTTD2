// Riverfold: the list of towns, and the window of one town.
#include "places.h"
#include "firm.h"
#include "toolkit.h"
#include "rvui/map.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>
#include <cmath>

namespace rvui {

using namespace rv;

std::string Capital(std::string text) { if (!text.empty() && text[0] >= 'a' && text[0] <= 'z') text[0] = char(text[0] - 'a' + 'A'); return text; }
std::string MoneyNo(const World &w, uint8_t company, int64_t cents) { return w.Money()->CannotPay(company, cents); }
std::string CouncilNo(const World &w, const TownData &t, uint8_t company, int32_t least)
{
	if (Creative(w) || w.Money()->settings[Setting::Councils] == 0 || t.OpinionOf(company) >= least) return "";
	const std::string now = OpinionWord(t.OpinionOf(company));
	return "The council of " + t.name + " wants a better name from you first. Yours is " + (now == OpinionWord(least) ? "nearly good enough." : now + ".");
}
static std::string CreativeNo(const World &w) { return Creative(w) ? "" : "Only possible in Creative."; }
static Tone Feeling(int32_t opinion) { return opinion < -80 ? Tone::Bad : opinion < 120 ? Tone::Normal : Tone::Good; }
static const char *Smile(int32_t opinion) { return opinion < -80 ? "Sad" : opinion < 120 ? "Fair" : "Happy"; }

enum Columns : int32_t { NAME = 1, PEOPLE, GROWTH, OPINION, TAKEN };

static int64_t PriceOfTown(const World &w, int32_t people) { return w.Money()->Cost(300000000 + 1200000ll * people); }

/** The button that founds a town. Its choices are in the filter: size and pattern. */
static Part Founding(const World &w, const Ask &ask)
{
	Part p;
	p.kind = Part::Kind::Buttons; p.title = "Found a town";
	static constexpr int32_t PEOPLE[] = {200, 80, 400, 600, 1500, 3000};
	static const char *const SIZES[] = {"Village, 200 people", "Hamlet, 80 people", "Large village, 400 people", "Small town, 600 people", "Town, 1,500 people", "Large town, 3,000 people"};
	const int32_t size = std::clamp(ask.Filter(0), 0, Creative(w) ? 5 : 3), pattern = std::clamp(ask.Filter(1), 0, int(Pattern::COUNT) - 1);
	std::vector<Option> sizes;
	for (int i = 0; i < 6; i++) { Option o{i, "", std::string(SIZES[i]) + (Creative(w) ? "" : ", " + Cash(PriceOfTown(w, PEOPLE[i])))}; if (i > 3 && !Creative(w)) { o.enabled = false; o.why = CreativeNo(w); } sizes.push_back(o); }
	const std::string none = w.Cities()->rules.founding || Creative(w) ? "" : "Companies cannot found towns in this game.";
	Button how = Choice(20, ask, 0, "House", SIZES[size], "How large the town begins", sizes);
	Button way = Choice(21, ask, 1, "Street", "Winding streets", "How its streets run", {{0, "", "Winding streets"}, {1, "", "Winding, but well connected"}, {2, "", "Small blocks"}, {3, "", "Large blocks"}});
	Input in;
	in.need = Need::Place; in.question = "Click on dry and fairly flat land, some hundred metres from other towns";
	const int32_t people = PEOPLE[size];
	Button found = Press(22, "Towns", Creative(w) ? "Found" : "Found for " + Cash(PriceOfTown(w, people)), "A new town with its first streets and houses. It gets a name, and its council likes you", in, [ask, people, pattern](const Given &g) {
		Act a = Send(ask, {By(ask, TownCommand{FoundTown{Millimetres(g.place.x), Millimetres(g.place.y), people, Pattern(pattern), ""}})}, "The town is founded.");
		a.go = OpenAt(ask, Window::Town); a.about_new = true;
		return a;
	});
	found.badge = "Plus"; found.shape = Shape::Main;
	Grey(found, none.empty() ? MoneyNo(w, ask.company, Creative(w) ? 0 : PriceOfTown(w, people)) : none);
	p.buttons = {Grey(how, none), Grey(way, none), found};
	return p;
}

Sheet MakeTowns(const World &w, const Ask &ask)
{
	const Towns &all = *w.Cities();
	const int32_t day = w.Money()->clock.day;
	Sheet s;
	int64_t everybody = 0;
	for (auto &[id, t] : all.list) everybody += t.people;
	s.title = "Towns (" + Count(int64_t(all.list.size())) + ", " + Count(everybody) + " people)"; s.icon = "Towns"; s.company = ask.company;
	Part tools;
	tools.kind = Part::Kind::Buttons;
	tools.buttons.push_back(Search(1, ask, "a town"));
	Button served = Choice(2, ask, 2, "Filter", "All towns", "Which towns to show", {{0, "", "All towns"}, {1, "Station", "With a station of yours"}, {2, "Search", "Without any station"}, {3, "Sad", "That don't like you"}});
	tools.buttons.push_back(served);
	tools.buttons.push_back(Press(3, "Design", "Districts", "Say what a part of a town should become", Go(OpenAt(ask, Window::Districts))));
	s.parts.push_back(tools);

	Part list;
	list.kind = Part::Kind::Table; list.empty = all.list.empty() ? "There are no towns yet." : "No town fits this choice.";
	const int32_t sort = ask.sort < NAME || ask.sort > TAKEN ? int32_t(PEOPLE) : ask.sort;
	const bool down = ask.sort == sort ? ask.down : true;
	Ask shown = ask;
	shown.sort = sort; shown.down = down;
	list.columns = {Title(shown, NAME, "Name", "Upper Longbridge Harbour", false, true), Title(shown, PEOPLE, "People", "100,000", true), Title(shown, GROWTH, "Growth", "1,000", true, false, "New buildings in a year"), Title(shown, OPINION, "Of you", "excellent", false, false, "What the council thinks of your company"), Title(shown, TAKEN, "Your passengers", "Your passengers", true, false, "People that left with you last month")};
	auto mine = [&](const TownData &t) { auto v = t.served.find(ask.company); return v == t.served.end() ? 0 : v->second.people_month; };
	std::vector<Item> items;
	for (auto &[id, t] : all.list) {
		if (!Found(t.name, ask.find)) continue;
		const bool stop = std::any_of(t.stops.begin(), t.stops.end(), [&](const auto &o) { return o.second.company == ask.company; });
		if ((ask.Filter(2) == 1 && !stop) || (ask.Filter(2) == 2 && !t.stops.empty()) || (ask.Filter(2) == 3 && t.OpinionOf(ask.company) >= -80)) continue;
		Item i{id, 0, {}};
		switch (sort) {
			case NAME: i.text = Lower(t.name); break;
			case GROWTH: i.number = t.speed; break;
			case OPINION: i.number = t.OpinionOf(ask.company); break;
			case TAKEN: i.number = mine(t); break;
			default: i.number = t.people;
		}
		items.push_back(std::move(i));
	}
	Choose(items, ask, down, list);
	s.from = list.from;
	for (const Item &i : items) {
		const TownData &t = rv::ItemOf(all.list, uint32_t(i.key));
		const int32_t o = t.OpinionOf(ask.company);
		Row r;
		r.key = t.id;
		Cell name = Say(t.name);
		name.icon = t.Size() >= TownPlace::Size::City ? "Towns" : "House";
		if (!all.SpeedOf(t, *w.Map(), day)) name.tip = all.StateOf(t, *w.Map(), day);
		Cell like = Say(OpinionWord(o), Feeling(o));
		like.icon = Smile(o); like.number = o;
		Cell speed = Number(t.speed / 100.0, Measure::Count, t.speed ? Tone::Normal : Tone::Warning);
		if (t.speed && t.speed < 100) speed.text = "< 1";
		r.cells = {name, Number(t.people, Measure::Count), speed, like, Number(mine(t), Measure::Count)};
		r.act = Go(OpenAt(ask, Window::Town, t.id));
		r.buttons.push_back(Press(1, "Place", "", "Show " + t.name, Show(t.Centre(), 900)));
		if (t.great.state != GreatWork::State::None) r.buttons.push_back(Press(2, "NewBuildings", "", t.great.state == GreatWork::State::Wished ? "It looks for a sponsor for a great work" : "It builds a great work", Go(OpenAt(ask, Window::Town, t.id))));
		list.rows.push_back(std::move(r));
	}
	s.parts.push_back(std::move(list));
	s.parts.push_back(Founding(w, ask));
	return s;
}

/** The questions for the council, with everything that would make it say no. */
static Part Council(const World &w, const Ask &ask, const TownData &t)
{
	Part p;
	p.kind = Part::Kind::Buttons; p.title = "Ask the council";
	const int32_t day = w.Money()->clock.day;
	const uint8_t me = ask.company;
	static const char *const ICONS[] = {"News", "News", "News", "Closed", "Headquarters", "House", "Locked", "Money"};
	static const char *const NAMES[] = {"Small adverts", "Adverts", "Large adverts", "Road works", "Statue", "New buildings", "Exclusive rights", "Bribe"};
	static const char *const TIPS[] = {"More people and cargo wait at your stations close to the town, for a while", "The same, further around the town", "The same, far around the town",
		"The streets are dug up for some months. Road vehicles of everybody hardly get through", "A statue of your manager. All your stations here get a better rating for ever", "The town builds much faster for three months", "For a year only you get new passengers and mail here", "The council likes you more, unless somebody finds out. Then it is very angry"};
	for (int k = 0; k < int(Favour::COUNT); k++) {
		const FavourSpec &f = SpecOf(Favour(k));
		const int64_t price = w.Money()->Cost(f.price);
		Act act = Send(ask, {By(ask, TownCommand{AskTown{t.id, Favour(k)}})}, k < 3 ? "The adverts are on the walls." : k == 7 ? "The council smiles." : "The council agrees.");
		Button b;
		if (Favour(k) == Favour::Bribe) {
			Input in;
			in.need = Need::Sure; in.question = "Offer the council " + Cash(price) + "? One time in five somebody finds out, and then your name here is ruined.";
			b = Press(40 + k, ICONS[k], NAMES[k], TIPS[k], in, [act](const Given &) { return act; });
			b.shape = Shape::Danger;
		} else b = Press(40 + k, ICONS[k], NAMES[k], TIPS[k], act);
		b.tip += ". " + Cash(price) + ".";
		std::string no;
		if (const std::string never = Forbidden(w.Money()->settings, Favour(k)); !never.empty()) no = never;
		else if (auto u = t.refused_until.find(me); u != t.refused_until.end() && u->second > day) no = "The council has not forgotten your bribe. It listens again after " + Date(w.Money()->clock.calendar + u->second - day) + ".";
		else if (w.Money()->settings[Setting::Councils] > 0 && t.OpinionOf(me) < f.opinion) {
			const std::string now = OpinionWord(t.OpinionOf(me)), least = OpinionWord(f.opinion);
			no = (now == least ? "Your name is nearly good enough for this." : "For this your name must be at least " + least + ". It is " + now + ".") + " Good service and trees near the town help.";
		}
		else if (Favour(k) == Favour::Statue && std::find(t.statues.begin(), t.statues.end(), me) != t.statues.end()) no = "Your statue stands here already.";
		else if (Favour(k) == Favour::Exclusive && t.exclusive && t.exclusive != me && t.exclusive_until > day) no = "Another company has these rights now.";
		else if (Favour(k) == Favour::RoadWorks && t.works_until > day) no = "There are road works already.";
		else no = MoneyNo(w, me, price);
		p.buttons.push_back(Grey(b, no));
	}
	return p;
}

/** The great work that this town plans or builds: what it costs, what it still needs, and who is the sponsor. */
static void AddGreat(Sheet &s, const World &w, const Ask &ask, const TownData &t)
{
	const GreatWork &g = t.great;
	if (g.state == GreatWork::State::None) return;
	const Economy &e = *w.Money();
	const GreatSpec &spec = GREAT[g.which];
	const int32_t day = e.clock.day;
	const bool asks = g.state == GreatWork::State::Wished;
	const std::string name = std::string("great ") + SpecOf(spec.kind).name;
	const Company *sponsor = Firm(w, g.patron);
	Part say, what;
	say.title = Capital(name); what.kind = Part::Kind::Facts;
	if (asks) say.rows.push_back(Sentence("The town plans a " + name + " and looks for a sponsor. When it opens, everybody here likes the sponsor for good, large adverts are free, and the town grows twice as fast for a while.", Tone::Good));
	else if (sponsor) { Cell c = Say(sponsor->name, Tone::Company); c.company = sponsor->id; c.colour = sponsor->colours[0]; what.rows.push_back(Fact("Sponsor", c)); }
	else say.rows.push_back(Sentence("The sponsor is gone. Another company can take over the project. If nobody does, the town clears the plot in " + Count(std::max(1, (GREAT_GIVEN_UP - (day - g.last)) / 30)) + " months.", Tone::Warning));
	if (sponsor && g.paid < GREAT_PARTS && day - g.last > 60) say.rows.push_back(Sentence("A payment is late. After two years another company can take over, and after four the town clears the plot.", Tone::Warning));
	const int64_t part = e.Cost(g.part);
	Cell paid = Say(std::to_string(g.paid) + " of " + std::to_string(GREAT_PARTS));
	paid.share = double(g.paid) / GREAT_PARTS; paid.tip = "Each payment is " + Cash(part) + ". The next one is due when the work is far enough";
	what.rows.push_back(Fact("Payments of " + Cash(part), paid));
	for (size_t k = 0; k < 2; k++) if (g.kind[k] != NOTHING) {
		Cell c = Say(asks ? CargoText(g.need[k], g.kind[k]) : Count(g.got[k]) + " of " + CargoText(g.need[k], g.kind[k]));
		c.icon = IconOf(g.kind[k]); c.share = g.need[k] ? double(g.got[k]) / g.need[k] : 1; c.tip = "Every company can bring it to a station in the town, and is paid as usual";
		Row r = Fact(Capital(SpecOf(g.kind[k]).name), c);
		const Industry *near = nullptr;
		double far = 1e18;
		for (auto &[id, i] : e.industries) if (i.site && !i.gone && SlotsOf(i.kind).Out(g.kind[k]) >= 0) if (const double d = (i.site->Middle() - t.Centre()).Length(); d < far) { far = d; near = &i; }
		if (near) r.buttons.push_back(Press(1, "Place", "", "Show " + near->name + ", the nearest that makes it", Show(near->site->Middle(), 500)));
		what.rows.push_back(std::move(r));
	}
	if (asks) what.rows.push_back(Fact("Shortest time to build", Number(spec.days, Measure::Days)));
	else { Cell c = Say(Percent(g.Far(day) / 1000.0)); c.share = g.Far(day) / 1000.0; c.tip = "It needs its goods and its time. " + Count(std::max(0, spec.days - (day - g.since))) + " days at least"; what.rows.push_back(Fact("Finished", c)); }
	if (say.rows.empty()) what.title = say.title; else s.parts.push_back(say);
	s.parts.push_back(what);
	Part act;
	act.kind = Part::Kind::Buttons;
	if (asks || (g.paid < GREAT_PARTS && g.patron != ask.company)) {
		Button b = Press(60, "Check", "Become the sponsor", "Pay the first of the payments, " + Cash(part) + ". The town starts to build", Send(ask, {By(ask, TownCommand{BuildGreat{t.id}})}, "You are the sponsor. The town starts to build."));
		b.shape = Shape::Main;
		std::string no = w.Cities()->Refuses(t.id, ask.company, "a great work", e.settings[Setting::Councils]);
		if (no.empty() && !asks && g.patron && day - g.last <= GREAT_UNPAID) no = "Another company is the sponsor.";
		act.buttons.push_back(Grey(b, no.empty() ? MoneyNo(w, ask.company, part) : no));
	}
	act.buttons.push_back(Press(61, "Place", "Show the plot", "Go to the place that the town keeps for it", Show(g.Middle(), 400)));
	s.parts.push_back(act);
}

/** The shelves of its shops, one for each kind that somebody here makes. */
static void AddShops(Sheet &s, const World &w, const Ask &ask, const TownData &t)
{
	const Towns &all = *w.Cities();
	if (!all.rules.shops) return;
	Part p;
	p.kind = Part::Kind::Table; p.title = "Shops"; p.empty = "Nobody here makes anything for shops.";
	p.columns = {Title(ask, 0, "Goods", "Building materials", false, true), Title(ask, 0, "How full", "1,000%", true, false, "All companies together. Full shops with food or goods let the town grow faster"), Title(ask, 0, "In a year", "10,000", true, false, "As much as came lately, for a whole year"), Title(ask, 0, "Pays", "100%", true, false, "Of the usual price. Less when more comes than the shops can sell")};
	for (Cargo c : w.Money()->ShopCargo()) {
		const int32_t full = all.ShopFull(t, c), pay = ShopPay(full);
		const auto came = t.shops.find(c);
		Row r;
		r.key = uint64_t(c) + 1;
		Cell name = Say(Capital(SpecOf(c).name)), much = Say(Percent(full / 1000.0), full > 1000 ? Tone::Warning : full >= 750 ? Tone::Good : Tone::Normal);
		name.icon = IconOf(c);
		much.share = std::min(1.0, full / 1000.0); much.tip = "Full with " + CargoText(all.ShopNeed(t), c) + " in a year";
		r.cells = {name, much, Number(came == t.shops.end() ? 0 : came->second * 2, Measure::Count), Say(Percent(pay / 1000.0), pay < 1000 ? Tone::Warning : Tone::Normal)};
		p.rows.push_back(std::move(r));
	}
	p.total = int32_t(p.rows.size());
	s.parts.push_back(std::move(p));
}

Sheet MakeTown(const World &w, const Ask &ask)
{
	Sheet s;
	s.back = OpenAt(ask, Window::Towns);
	auto found = w.Cities()->list.find(ask.about);
	if (found == w.Cities()->list.end()) { s.gone = true; return s; }
	const TownData &t = found->second;
	const int32_t day = w.Money()->clock.day, tab = std::clamp(ask.tab, 0, 2);
	s.title = t.name; s.icon = "Towns"; s.company = ask.company;

	Part tabs;
	tabs.kind = Part::Kind::Buttons;
	static const char *const ICONS[] = {"Info", "Companies", "Graph"}, *const NAMES[] = {"Town", "Council", "History"}, *const TIPS[] = {"People, houses and how it grows", "What the council thinks, and what it can do for you", "The last years"};
	for (int k = 0; k < 3; k++) { Ask then = ask; then.tab = k; Button b = Press(1 + k, ICONS[k], NAMES[k], TIPS[k], Go(then)); b.shape = Shape::Tab; b.pressed = k == tab; tabs.buttons.push_back(b); }
	s.parts.push_back(tabs);

	if (tab == 0) {
		Part how;
		how.rows.push_back(Sentence(w.Cities()->StateOf(t, *w.Map(), day)));
		AddWishes(how, w, ask, {Party::Type::Town, t.id});
		s.parts.push_back(how);
		AddGreat(s, w, ask, t);
		AddShops(s, w, ask, t);
		Part facts;
		facts.kind = Part::Kind::Facts;
		facts.rows = {Fact("People", Number(t.people, Measure::Count)), Fact("Work in the town", Number(t.jobs, Measure::Count)), Fact("Buildings", Number(t.buildings, Measure::Count))};
		if (t.empty) { Cell c = Number(t.empty, Measure::Count, Tone::Warning); c.tip = "Better service brings people back"; facts.rows.push_back(Fact("Empty houses", c)); }
		int stops = 0, good = t.GoodStops(day);
		for (auto &[id, o] : t.stops) stops += o.company == ask.company;
		facts.rows.push_back(Fact("Stations with regular service", Number(good, Measure::Count, good ? Tone::Good : Tone::Warning)));
		facts.rows.push_back(Fact("Your stations", Number(stops, Measure::Count)));
		auto mine = t.served.find(ask.company);
		facts.rows.push_back(Fact("Your passengers last month", Number(mine == t.served.end() ? 0 : mine->second.people_month, Measure::Count)));
		facts.rows.push_back(Fact("Your mail last month", Number(mine == t.served.end() ? 0 : mine->second.mail_month, Measure::Count)));
		for (auto &[kind, amount] : t.got_month) { Cell c = Number(amount, Measure::Count); c.icon = IconOf(kind); facts.rows.push_back(Fact(Capital(SpecOf(kind).name) + " that came this month", c)); }
		s.parts.push_back(facts);
		if (w.Stops()) {
			Part wish;
			wish.kind = Part::Kind::Table; wish.title = "Where people want to go, and cannot"; wish.empty = "Everybody finds a way to where they want to go.";
			wish.columns = {Title(ask, 0, "Town", "Upper Longbridge Harbour", false, true), Title(ask, 0, "Travellers", "10,000", true, false, "So many would go there each month"), Title(ask, 0, "Far", "100 km", true, false, "As the crow flies")};
			for (const Stations::Wish &x : w.Stops()->WishesOf(t.id, w.Here())) {
				if (wish.rows.size() >= 5) break;
				const TownData &o = rv::ItemOf(w.Cities()->list, x.town);
				Row r;
				r.key = o.id;
				r.cells = {Say(o.name), Number(x.people, Measure::Count), Say(Long((o.Centre() - t.Centre()).Length()))};
				r.cells[0].icon = o.Size() >= TownPlace::Size::City ? "Towns" : "House";
				r.act = Go(OpenAt(ask, Window::Town, o.id));
				r.buttons.push_back(Press(1, "Place", "", "Show " + o.name, Show(o.Centre(), 900)));
				wish.rows.push_back(std::move(r));
			}
			wish.total = int32_t(wish.rows.size());
			s.parts.push_back(std::move(wish));
		}
	} else if (tab == 1) {
		Part facts;
		facts.kind = Part::Kind::Facts; facts.title = "What it thinks";
		for (auto &[id, c] : w.Money()->companies) {
			const int32_t o = t.OpinionOf(id);
			if (id != ask.company && o == 0) continue;
			Row r = Fact(c.name, Say(OpinionWord(o), Feeling(o)));
			r.cells[0].tone = Tone::Company; r.cells[0].company = id; r.cells[0].colour = c.colours[0];
			r.cells[1].icon = Smile(o); r.cells[1].share = (o + 1000) / 2000.0;
			facts.rows.push_back(r);
		}
		if (t.exclusive && t.exclusive_until > day) if (auto c = w.Money()->companies.find(t.exclusive); c != w.Money()->companies.end()) facts.rows.push_back(Fact("Exclusive rights", Say(c->second.name + ", until " + Date(w.Money()->clock.calendar + t.exclusive_until - day), t.exclusive == ask.company ? Tone::Good : Tone::Warning)));
		if (t.works_until > day) facts.rows.push_back(Fact("Road works", Say("until " + Date(w.Money()->clock.calendar + t.works_until - day), Tone::Warning)));
		s.parts.push_back(facts);
		s.parts.push_back(Council(w, ask, t));
	} else {
		Part graph;
		graph.kind = Part::Kind::Graph; graph.title = "People"; graph.measure = Measure::Count;
		Part out = graph;
		out.title = "Passengers and mail that left, with all companies";
		graph.lines = {{"Live here", Tone::Good, 0, {}}, {"Work here", Tone::Dim, 0, {}}};
		out.lines = {{"People", Tone::Good, 0, {}}, {"Mail", Tone::Warning, 0, {}}};
		int32_t back = int32_t(t.past.size());
		for (const TownData::Month &m : t.past) {
			const std::string when = back % 12 == 0 ? std::to_string(back / 12) + (back == 12 ? " year ago" : " years ago") : "";
			back--;
			graph.along.push_back(when); out.along.push_back(when);
			graph.lines[0].values.push_back(m.people); graph.lines[1].values.push_back(m.jobs);
			out.lines[0].values.push_back(m.left_people); out.lines[1].values.push_back(m.left_mail);
		}
		if (t.past.empty()) { Part none; none.rows.push_back(Sentence("After the first month there is something to see here.", Tone::Dim)); s.parts.push_back(none); }
		else { s.parts.push_back(graph); s.parts.push_back(out); }
	}

	Part below;
	below.kind = Part::Kind::Buttons;
	below.buttons.push_back(Press(10, "Place", "", "Show " + t.name, Show(t.Centre(), 900)));
	Input in;
	in.need = Need::Text; in.question = "The new name"; in.text = t.name;
	Button name = Press(11, "Edit", "Rename", "Give the town another name", in, [ask, id = t.id](const Given &g) { return Send(ask, {By(ask, TownCommand{RenameTown{id, g.text}})}); });
	below.buttons.push_back(Grey(name, CreativeNo(w)));
	Button freeze = Press(12, t.frozen ? "Unlocked" : "Locked", t.frozen ? "Let it grow" : "Freeze", t.frozen ? "The town may build again" : "The town builds nothing new, until somebody lets it grow again", Send(ask, {By(ask, TownCommand{FreezeTown{t.id, !t.frozen}})}, t.frozen ? t.name + " may grow again." : t.name + " stays as it is."));
	freeze.pressed = t.frozen;
	below.buttons.push_back(Grey(freeze, CouncilNo(w, t, ask.company, 200)));
	Ask districts = OpenAt(ask, Window::Districts, t.id);
	Ask area = OpenAt(ask, Window::Map, t.id);
	area.tab = int32_t(MapView::Towns);
	below.buttons.push_back(Press(16, "Map", "Council area", "Show on the map where this council decides", Go(area)));
	below.buttons.push_back(Press(13, "Design", "Districts", "Say what a part of the town should become", Go(districts)));
	if (Creative(w)) {
		below.buttons.push_back(Press(14, "Plus", "Grow", "Ten more buildings at once", Send(ask, {By(ask, TownCommand{GrowTown{t.id, 10}})})));
		Input sure;
		sure.need = Need::Sure; sure.question = "Take away " + t.name + " with all its buildings?";
		Button gone = Press(15, "Bin", "Remove", "Take the whole town away", sure, [ask, id = t.id](const Given &) { Act a = Send(ask, {By(ask, TownCommand{RemoveTown{id}})}); a.go = OpenAt(ask, Window::Towns); return a; });
		gone.shape = Shape::Danger;
		below.buttons.push_back(gone);
	}
	s.parts.push_back(below);
	return s;
}

const std::vector<Maker> &PlaceWindows()
{
	static const std::vector<Maker> list{
		{Window::Towns, "Towns", MakeTowns}, {Window::Town, "Town", MakeTown}, {Window::Building, "Building", MakeBuilding}, {Window::Districts, "Districts", MakeDistricts}, {Window::District, "District", MakeDistrict},
		{Window::Waypoint, "Waypoints", MakeWaypoint}, {Window::Industries, "Industries", MakeIndustries}, {Window::Industry, "Industry", MakeIndustry}, {Window::NewIndustry, "New industry", MakeNewIndustry}, {Window::News, "News", MakeNews}, {Window::Station, "Station", MakeStation}, {Window::Stations, "Stations", MakeStations}, {Window::Chain, "Cargo", MakeChain},
	};
	return list;
}

} // namespace rvui
