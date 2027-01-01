// Riverfold: one building with its plot, and the districts that players draw.
#include "places.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>
#include <cmath>

namespace rvui {

using namespace rv;

Ask AboutBuilding(const Ask &ask, const Building &b)
{
	Ask a = OpenAt(ask, Window::Building, b.id);
	a.filter = {Millimetres(b.p.x), Millimetres(b.p.y)};
	return a;
}

Sheet MakeBuilding(const World &w, const Ask &ask)
{
	Sheet s;
	const BuildingPtr b = w.Cities()->buildings.Find(ask.about, {ask.Filter(0) / 1000.0, ask.Filter(1) / 1000.0});
	if (!b) { s.gone = true; return s; }
	const BuildingSpec &spec = SpecOf(b->kind);
	const Economy &e = *w.Money();
	auto town = w.Cities()->list.find(b->town);
	if (town == w.Cities()->list.end()) { s.gone = true; return s; }
	const TownData &t = town->second;
	s.title = Capital(rv::NameOf(*b)); s.icon = "House"; s.company = ask.company;
	s.back = OpenAt(ask, Window::Town, t.id);

	Part why;
	why.title = "Why it stands here";
	why.rows.push_back(Sentence(w.Cities()->WhyOf(*b, e.clock.day)));
	s.parts.push_back(why);
	if (const std::string next = w.Cities()->MoreOf(*b, e.clock.day, e.Today().year); !next.empty()) {
		Part more;
		more.title = "What comes after it";
		more.rows.push_back(Sentence(next));
		s.parts.push_back(more);
	}

	static const char *const ZONES[] = {"The heart of the town", "Centre", "Between centre and edge", "Edge", "Where the town ends"};
	Part facts;
	facts.kind = Part::Kind::Facts;
	Cell in = Say(t.name);
	in.act = Go(OpenAt(ask, Window::Town, t.id));
	facts.rows = {Fact("Town", in), Fact("Where", Say(ZONES[std::min(int(b->zone), 4)])), Fact("Built in", Say(std::to_string(b->year))), Fact("Floors", Number(b->floors, Measure::Count))};
	if (b->Homes()) facts.rows.push_back(Fact("Room for people", Number(b->Homes(), Measure::Count)));
	if (b->Jobs()) facts.rows.push_back(Fact("Work", Number(b->Jobs(), Measure::Count)));
	std::string kept_by;
	if (b->kept) if (auto c = e.companies.find(b->kept); c != e.companies.end()) {
		Row r = Fact(b->great == GreatStep::None ? "Protected by" : "Sponsor", Say(c->second.name, Tone::Company));
		r.cells[1].company = c->first; r.cells[1].colour = c->second.colours[0];
		facts.rows.push_back(r);
		if (b->kept != ask.company && !Creative(w)) kept_by = c->second.name + " protects this building.";
	}
	s.parts.push_back(facts);

	/* The plot. All changes together would need a window of their own, so each is one command. */
	const std::string no = b->great != GreatStep::None ? "Nobody can change a great work." : !kept_by.empty() ? kept_by : CouncilNo(w, t, ask.company, 200);
	const int64_t metre = Creative(w) ? 0 : e.Cost(int64_t(b->width * b->depth) * tune::PLOT_METRE);
	Part plot;
	plot.kind = Part::Kind::Buttons; plot.title = "Change the plot";
	const ChangePlot now{b->id, Millimetres(b->p.x), Millimetres(b->p.y), -1, 0, 0, BuildingKind::COUNT};
	auto change = [ask](const ChangePlot &c) { return Send(ask, {By(ask, TownCommand{c})}, "The house stands differently now."); };
	auto number = [&](int32_t id, const char *icon, const char *text, std::string tip, Input q, rv::SafeFunction<ChangePlot(const Given &)> make, int64_t cost, const std::string &never = {}) {
		q.need = Need::Number;
		if (cost) tip += ". About " + Cash(cost) + ".";
		Button k = Press(id, icon, text, tip, q, [change, make](const Given &g) { return change(make(g)); });
		plot.buttons.push_back(Grey(k, !never.empty() ? never : no.empty() ? MoneyNo(w, ask.company, cost) : no));
	};
	Input q;
	q.question = "How many floors?"; q.number = b->floors; q.least = std::min(b->floors, spec.least_floors); q.most = std::max(b->floors, spec.most_floors);
	number(1, "Up", "Floors", "Make it higher or lower", q, [now](const Given &g) { ChangePlot c = now; c.floors = int32_t(g.number); return c; }, metre * b->floors, q.least == q.most ? "This kind of building is always this high." : "");
	q = {}; q.question = "How many metres between the pavement and the house?"; q.number = 3; q.least = 0; q.most = 40; q.measure = Measure::Metres;
	number(2, "Trees", "Front garden", "Move the house away from the street, or closer", q, [now](const Given &g) { ChangePlot c = now; c.back = int32_t(g.number) * 1000; return c; }, metre * b->floors);
	q = {}; q.question = "How many degrees away from the street?"; q.number = 0; q.least = -45; q.most = 45; q.step = 5;
	number(3, "TurnRound", "Turn", "Turn the house a little", q, [now](const Given &g) { ChangePlot c = now; c.turn = int32_t(g.number) * 1000; return c; }, metre * b->floors);
	if (Creative(w)) {
		Input kind;
		kind.need = Need::Pick; kind.question = "What should stand here?";
		for (int k = 0; k < BuildingsEnd(); k++) if (k != BUILDINGS) { Option o{k, "", Capital(SpecOf(BuildingKind(k)).name)}; o.now = BuildingKind(k) == b->kind; kind.options.push_back(o); }
		plot.buttons.push_back(Press(4, "House", "Another building", "Put something else on this plot", kind, [now, change](const Given &g) { ChangePlot c = now; c.kind = BuildingKind(g.number); return change(c); }));
	}
	s.parts.push_back(plot);

	Part below;
	below.kind = Part::Kind::Buttons;
	below.buttons.push_back(Press(10, "Place", "", "Show it", Show(b->p.XY(), 120)));
	Button keep = Press(11, b->kept ? "Unlocked" : "Locked", b->kept ? "Release" : "Protect", b->kept ? "The town may change or replace it again" : "The town leaves this building alone", Send(ask, {By(ask, TownCommand{Protect{b->id, now.x, now.y, !b->kept}})}, b->kept ? "The town may change it again." : "It is protected."));
	keep.pressed = b->kept != 0;
	below.buttons.push_back(Grey(keep, b->great != GreatStep::None ? no : !kept_by.empty() ? kept_by : CouncilNo(w, t, ask.company, 0)));
	s.parts.push_back(below);
	return s;
}

/* ---------------------------------------------------------------- Districts */

static const char *const WISHES[] = {"Mixed", "Homes", "Shops", "Workshops", "Offices", "Park", "Nothing"};
static const char *const WISH_ICONS[] = {"Towns", "House", "Goods", "Industries", "Headquarters", "Trees", "Clear"};
static const char *const WISH_TIPS[] = {"As the town likes", "Only houses to live in", "Mostly shops", "Workshops and warehouses", "Mostly offices", "A park", "The town builds nothing here"};
static Vec2 MiddleOf(const District &d) { Vec2 p; const size_t n = d.corners.size() / 2; for (size_t i = 0; i < n; i++) p = p + Vec2{d.corners[2 * i] / 1000.0, d.corners[2 * i + 1] / 1000.0} * (1.0 / double(n)); return p; }
static double Hectares(const District &d)
{
	double twice = 0;
	const size_t n = d.corners.size() / 2;
	for (size_t i = 0; i < n; i++) { const size_t j = (i + 1) % n; twice += d.corners[2 * i] / 1000.0 * (d.corners[2 * j + 1] / 1000.0) - d.corners[2 * j] / 1000.0 * (d.corners[2 * i + 1] / 1000.0); }
	return std::abs(twice) / 20000;
}

Sheet MakeDistricts(const World &w, const Ask &ask)
{
	const Towns &all = *w.Cities();
	Sheet s;
	auto only = all.list.find(ask.about);
	const TownData *town = only == all.list.end() ? nullptr : &only->second;
	s.title = town ? "Districts of " + town->name : "Districts"; s.icon = "Design"; s.company = ask.company;
	s.back = town ? OpenAt(ask, Window::Town, town->id) : OpenAt(ask, Window::Towns);
	Part help;
	help.rows.push_back(Sentence("Draw an area and say what it should become. The town follows it when it builds something new. What stands there now stays.", Tone::Dim));
	s.parts.push_back(help);

	Part draw;
	draw.kind = Part::Kind::Buttons; draw.title = "Draw a new one";
	const std::string no = town ? CouncilNo(w, *town, ask.company, 200) : "";
	for (int k = 0; k < int(Wish::COUNT); k++) {
		Input in;
		in.need = Need::Area; in.question = "Click on the corners of the area, near a town";
		Button b = Press(20 + k, WISH_ICONS[k], WISHES[k], std::string(WISH_TIPS[k]) + ". Draw the area on the map", in, [ask, k](const Given &g) {
			District d;
			d.wish = Wish(k);
			for (const Vec2 &p : g.area) { d.corners.push_back(Millimetres(p.x)); d.corners.push_back(Millimetres(p.y)); }
			Act a = Send(ask, {By(ask, TownCommand{DrawDistrict{d, false}})}, "The town knows what you want here.");
			a.go = OpenAt(ask, Window::District); a.about_new = true;
			return a;
		});
		draw.buttons.push_back(Grey(b, no));
	}
	s.parts.push_back(draw);

	Part list;
	list.kind = Part::Kind::Table; list.empty = "Nobody has drawn a district yet.";
	const int32_t sort = ask.sort < 1 || ask.sort > 3 ? 1 : ask.sort;
	const bool down = ask.sort == sort && ask.down;
	Ask shown = ask;
	shown.sort = sort; shown.down = down;
	list.columns = {Title(shown, 1, "Town", "Upper Longbridge", false, true), Title(shown, 2, "Should become", "Workshops"), Title(shown, 3, "Size", "1,000 ha", true)};
	std::vector<Item> items;
	for (const District &d : all.districts) {
		if (d.plots) continue;             // Plots beside a road belong to that road.
		const TownData *t = all.At(MiddleOf(d), 400);
		if (town && t != town) continue;
		Item i{d.id, 0, {}};
		if (sort == 1) i.text = t ? t->name : ""; else i.number = sort == 2 ? double(d.wish) : Hectares(d);
		items.push_back(i);
	}
	Choose(items, ask, down, list);
	s.from = list.from;
	for (const Item &i : items) {
		const District &d = *std::find_if(all.districts.begin(), all.districts.end(), [&](const District &o) { return o.id == i.key; });
		const TownData *t = all.At(MiddleOf(d), 400);
		Row r;
		r.key = d.id;
		Cell wish = Say(WISHES[int(d.wish)]);
		wish.icon = WISH_ICONS[int(d.wish)];
		Cell size = Say(Count(std::max<int64_t>(1, std::llround(Hectares(d)))) + " ha");
		size.measure = Measure::Count; size.number = Hectares(d);
		r.cells = {Say(t ? t->name : "No town"), wish, size};
		r.act = Go(OpenAt(ask, Window::District, d.id));
		r.buttons.push_back(Press(1, "Place", "", "Show it", Show(MiddleOf(d), 700)));
		list.rows.push_back(r);
	}
	s.parts.push_back(list);
	return s;
}

Sheet MakeDistrict(const World &w, const Ask &ask)
{
	Sheet s;
	const Towns &all = *w.Cities();
	auto found = std::find_if(all.districts.begin(), all.districts.end(), [&](const District &d) { return d.id == ask.about; });
	s.back = OpenAt(ask, Window::Districts);
	if (found == all.districts.end()) { s.gone = true; return s; }
	const District &d = *found;
	const TownData *t = all.At(MiddleOf(d), 400);
	s.title = t ? "District in " + t->name : "District"; s.icon = "Design"; s.company = ask.company;
	const std::string no = t ? CouncilNo(w, *t, ask.company, 200) : "There is no town near this area any more.";
	auto change = [&](const District &now) { return Send(ask, {By(ask, TownCommand{DrawDistrict{now, false}})}); };

	Part what;
	what.kind = Part::Kind::Buttons; what.title = "What it should become";
	for (int k = 0; k < int(Wish::COUNT); k++) {
		District now = d;
		now.wish = Wish(k);
		Button b = Press(1 + k, WISH_ICONS[k], WISHES[k], WISH_TIPS[k], change(now));
		b.pressed = Wish(k) == d.wish;
		what.buttons.push_back(Grey(b, no));
	}
	s.parts.push_back(what);

	Part how;
	how.kind = Part::Kind::Buttons; how.title = "How it is built";
	auto pick = [&](int32_t id, const char *icon, const std::string &tip, std::vector<Option> options, rv::SafeFunction<void(District &, int64_t)> set) {
		Input in;
		in.need = Need::Pick; in.question = tip; in.options = std::move(options);
		std::string text;
		for (const Option &o : in.options) if (o.now) text = o.text;
		Button b = Press(id, icon, text, tip, in, [ask, d, set](const Given &g) { District now = d; set(now, g.number); return Send(ask, {By(ask, TownCommand{DrawDistrict{now, false}})}); });
		b.shape = Shape::Arrows;
		how.buttons.push_back(Grey(b, no));
	};
	std::vector<Option> floors;
	for (int k : {0, 1, 2, 3, 4, 6, 8, 12, 20}) floors.push_back({k, "", k ? "At most " + std::to_string(k) + (k == 1 ? " floor" : " floors") : "Any height", true, "", k == d.floors});
	if (std::none_of(floors.begin(), floors.end(), [](const Option &o) { return o.now; })) floors.push_back({d.floors, "", "At most " + std::to_string(d.floors) + " floors", true, "", true});
	pick(10, "Up", "How high houses may be", floors, [](District &o, int64_t n) { o.floors = uint8_t(n); });
	pick(11, "House", "How close together they stand", {{0, "", "Loose", true, "", d.dense == 0}, {1, "", "As usual", true, "", d.dense == 1}, {2, "", "Tight", true, "", d.dense == 2}}, [](District &o, int64_t n) { o.dense = uint8_t(n); });
	std::vector<Option> roads{{0, "", "Streets as the town likes", true, "", d.road == 0}};
	for (int k = 0; k < int(RoadKind::COUNT); k++) if (HasDoors(RoadKind(k))) roads.push_back({k + 1, "", Capital(SpecOf(RoadKind(k)).name), true, "", d.road == k + 1});
	pick(12, "Street", "Which kind of new streets the town builds here", roads, [](District &o, int64_t n) { o.road = uint8_t(n); });
	s.parts.push_back(how);

	Part below;
	below.kind = Part::Kind::Buttons;
	below.buttons.push_back(Press(20, "Place", "", "Show it", Show(MiddleOf(d), 700)));
	District other = d;
	other.frozen = !d.frozen;
	Button freeze = Press(21, d.frozen ? "Unlocked" : "Locked", d.frozen ? "Let it change" : "Freeze", d.frozen ? "The town may build here again" : "Nothing changes here any more", change(other));
	freeze.pressed = d.frozen;
	below.buttons.push_back(Grey(freeze, no));
	Input area;
	area.need = Need::Area; area.question = "Click on the new corners";
	Button again = Press(22, "Edit", "New corners", "Draw the area again", area, [ask, d](const Given &g) { District now = d; now.corners.clear(); for (const Vec2 &p : g.area) { now.corners.push_back(Millimetres(p.x)); now.corners.push_back(Millimetres(p.y)); } return Send(ask, {By(ask, TownCommand{DrawDistrict{now, false}})}); });
	below.buttons.push_back(Grey(again, no));
	Act gone = Send(ask, {By(ask, TownCommand{DrawDistrict{d, true}})}, "The town decides here again.");
	gone.go = OpenAt(ask, Window::Districts);
	Button remove = Press(23, "Bin", "Remove", "The town decides here again. Nothing is pulled down", gone);
	remove.shape = Shape::Danger;
	below.buttons.push_back(Grey(remove, no));
	s.parts.push_back(below);
	return s;
}

} // namespace rvui
