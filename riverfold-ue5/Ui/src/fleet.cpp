// Riverfold: the list of vehicles, and the window of one vehicle.
#include "garage.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace rvui {

using namespace rv;

static constexpr int32_t SECOND = 20;      ///< Ticks at normal speed.

enum Columns : int32_t { NAME = 1, STATE, THIS_YEAR, LAST_YEAR, AGE, TRUST, WORTH, NUMBER, MODEL, ROOM, SPEED, LEFT, LENGTH, LATE, SORTS };
/** The last column shows what the list is sorted by, when that has no column of its own. */
static const char *const SORTED[] = {"", "", "", "", "", "", "Reliable", "Worth", "Number", "Model", "Room", "Top speed", "Years left", "Length", "Late"};
static_assert(std::size(SORTED) == size_t(SORTS));

/** Ticks that it stands on its way, because somebody else is there. */
static int64_t Stood(const World &w, Kind kind, const Unit &u)
{
	if (u.state != TrainState::Driving || u.stopped) return 0;
	const int64_t since = kind == Kind::Train ? (u.speed == 0 ? static_cast<const RealTrain &>(u).waiting_since : -1) : kind == Kind::Road ? static_cast<const RoadVehicle &>(u).waiting : kind == Kind::Ship ? static_cast<const Ship &>(u).waiting : -1;
	return since < 0 ? 0 : w.Money()->clock.tick - since;
}
static bool Troubled(const World &w, Kind k, const Unit &u) { return u.trouble != Unit::Trouble::None || u.state == TrainState::Crashed || u.state == TrainState::Broken || Stood(w, k, u) > 300 * SECOND || !NoRoom(w, k, u).empty(); }
static bool Losing(const Unit &u) { return u.whole_year ? u.earned_before < u.cost_before : u.earned < u.cost && u.cost > 0; }
static bool Passes(const World &w, Kind kind, const Unit &u, FleetState state)
{
	switch (state) {
		case FleetState::Trouble: return Troubled(w, kind, u);
		case FleetState::Losing: return u.whole_year && Losing(u);
		case FleetState::Inside: return u.state == TrainState::InDepot;
		case FleetState::Stopped: return u.stopped;
		case FleetState::Old: return (w.Money()->clock.day - BuiltOf(kind, u)) / 365 >= LifeOf(kind, u) - 1;
		case FleetState::Waiting: return u.state == TrainState::AtStation;
		case FleetState::Jammed: return Stood(w, kind, u) > 60 * SECOND;
		default: return true;
	}
}
static bool Visits(const Dispatch &all, const Unit &u, OrderKind kind, uint32_t target)
{
	auto l = all.lists.find(u.list);
	return l != all.lists.end() && std::any_of(l->second.orders.begin(), l->second.orders.end(), [&](const Order &o) { return o.kind == kind && o.target == target; });
}
static int32_t RoomIn(const Unit &u) { int32_t n = 0; for (const Hold &h : u.holds) n += h.room; return n; }
static double LengthOf(Kind k, const Unit &u) { return k == Kind::Train ? static_cast<const RealTrain &>(u).made.length : ModelOf(k, ModelsIn(k, u)[0]).length / 10.0; }

/** One row for all that share their orders. */
static Part Lines(const World &w, const Ask &ask, const Eyes &eyes, const std::vector<Item> &all, int32_t &from)
{
	struct Line { int many = 0, trouble = 0; int64_t now = 0, before = 0; const Unit *first = nullptr; };
	std::map<uint64_t, Line> lines;
	for (const Item &i : all) {
		const Kind k = KindOf(i.key);
		const Unit &u = *Find(w, k, IdOf(i.key));
		Line &l = lines[KeyOf(k, u.list)];
		l.many++; l.trouble += Troubled(w, k, u); l.now += u.earned - u.cost; l.before += u.earned_before - u.cost_before;
		if (!l.first) l.first = &u;
	}
	auto name = [&](uint64_t key, const Line &l) {
		const Dispatch &d = AllOf(w, KindOf(key));
		const OrderList &o = rv::ItemOf(d.lists, IdOf(key));
		if (!o.name.empty()) return o.name;
		std::string out;
		int stops = 0;
		for (const Order &x : o.orders) if (x.kind == OrderKind::Station) { if (stops++ < 2) out += (out.empty() ? "" : " and ") + d.NameOf(x, eyes.scene); }
		return out.empty() ? l.first->name + ", no stops" : out + (stops > 2 ? ", and " + Count(stops - 2) + " more" : "");
	};
	Part p;
	p.kind = Part::Kind::Table;
	p.empty = "No vehicle fits this choice.";
	p.columns = {Title(ask, 1, "Same orders", "", false, true), Title(ask, 2, "Vehicles", "Vehicles", true), Title(ask, 3, "This year", "- $ 1,000,000", true), Title(ask, 4, "Each", "- $ 100,000", true, false, "This year, on average for one vehicle"), Title(ask, 5, "Last year", "- $ 1,000,000", true)};
	std::vector<Item> items;
	for (auto &[key, l] : lines) {
		Item i{key, 0, {}};
		switch (ask.sort) { case 1: i.text = Natural(name(key, l)); break; case 3: i.number = double(l.now); break; case 4: i.number = double(l.now) / l.many; break; case 5: i.number = double(l.before); break; default: i.number = ask.sort == 2 ? l.many : -l.many; }
		items.push_back(std::move(i));
	}
	Choose(items, ask, ask.sort >= 1 && ask.sort <= 5 && ask.down, p);
	from = p.from;
	for (const Item &i : items) {
		const Line &l = lines[i.key];
		const Kind k = KindOf(i.key);
		Row r;
		r.key = i.key;
		Cell n = Say(name(i.key, l));
		n.icon = IconOf(k, *l.first);
		if (l.trouble) n.tip = Count(l.trouble) + " in trouble";
		r.cells = {n, Number(l.many, Measure::Count, l.trouble ? Tone::Bad : Tone::Normal), Number(double(l.now), Measure::Money, Profit(l.now)), Number(double(l.now / l.many), Measure::Money, Profit(l.now)), Number(double(l.before), Measure::Money, Profit(l.before))};
		Ask to = About(ask, Window::Fleet, k, 0).With(6, int32_t(IdOf(i.key)));
		to.other = ask.other;
		r.act = Go(to);
		if (l.first->company == ask.company) {
			r.buttons.push_back(Press(1, "Orders", "", "Their orders", Go(About(ask, Window::Orders, k, l.first->id))));
			r.buttons.push_back(Press(2, "Timetable", "", "Their timetable", Go(About(ask, Window::Times, k, l.first->id))));
		}
		p.rows.push_back(std::move(r));
	}
	return p;
}

Sheet MakeFleet(const World &w, const Ask &given)
{
	Ask ask = given;
	if (ask.kind >= uint8_t(Kind::COUNT)) ask.kind = 0;
	const Kind kind = Kind(ask.kind);
	const FleetState state = FleetState(std::clamp(ask.Filter(0), 0, int(FleetState::COUNT) - 1));
	const int32_t load = ask.Filter(1);
	const Cargo cargo = load > 0 ? Cargo(load - 1) : NOTHING;
	const uint8_t whose = ask.other && ask.other < 256 ? uint8_t(ask.other) : ask.company; // Those of another company can be looked at.
	const bool mine = whose == ask.company, lines = ask.Filter(7) != 0;
	const uint32_t depot = uint32_t(ask.Filter(4)), point = uint32_t(ask.Filter(5)), shared = uint32_t(ask.Filter(6));
	const uint32_t group = kind == Kind::All || ask.Filter(2) < 0 ? 0 : uint32_t(ask.Filter(2)), station = uint32_t(ask.Filter(3));
	const int32_t day = w.Money()->clock.day;
	Eyes eyes(w);

	std::vector<Item> items;
	std::array<int, 5> many{};
	int all = 0;
	int64_t together = 0;
	int32_t sort = ask.sort;
	bool down = ask.down;
	/* Without a wish: by name, and those in trouble are found with the filter. */
	if (sort < NAME || sort >= SORTS || lines) { sort = NAME; down = false; }
	Each(w, Kind::All, whose, [&](Kind k, const Unit &u) {
		many[size_t(k)]++; all++;
		if (kind != Kind::All && k != kind) return;
		if (state != FleetState::Any && !Passes(w, k, u, state)) return;
		if (cargo != NOTHING && std::none_of(u.holds.begin(), u.holds.end(), [&](const Hold &h) { return h.kind == cargo; })) return;
		if (load == -1 && RoomIn(u)) return;
		if (load == -2 && std::none_of(u.holds.begin(), u.holds.end(), [](const Hold &h) { return h.room > 0 && h.kind != Cargo::People && h.kind != Cargo::Mail; })) return;
		if (kind != Kind::All && ask.Filter(2) < 0 && u.group) return;
		if (group && !Within(AllOf(w, k), u.group, group)) return;
		if (station && !Visits(AllOf(w, k), u, OrderKind::Station, station)) return;
		if (kind != Kind::All && ((depot && !Visits(AllOf(w, k), u, OrderKind::Depot, depot)) || (point && !Visits(AllOf(w, k), u, OrderKind::Waypoint, point)) || (shared && u.list != shared))) return;
		if (!Found(u.name, ask.find)) return;
		Item i{KeyOf(k, u.id), 0, {}};
		switch (sort) {
			case STATE: i.number = Troubled(w, k, u) ? 0 : u.state == TrainState::InDepot ? 3 : u.stopped ? 1 : 2; break;
			case THIS_YEAR: i.number = double(u.earned - u.cost); break;
			case LAST_YEAR: i.number = double(u.earned_before - u.cost_before); break;
			case AGE: i.number = day - BuiltOf(k, u); break;
			case TRUST: i.number = u.reliability; break;
			case WORTH: i.number = double(ValueOf(w, k, u)); break;
			case NUMBER: i.number = u.id; break;
			case MODEL: i.text = AllOf(w, k).ModelName(whose, ModelsIn(k, u).empty() ? 0 : ModelsIn(k, u)[0]); break;
			case ROOM: i.number = RoomIn(u); break;
			case SPEED: i.number = u.kmh; break;
			case LEFT: i.number = LifeOf(k, u) * 365 - (day - BuiltOf(k, u)); break;
			case LENGTH: i.number = LengthOf(k, u); break;
			case LATE: i.number = u.late; break;
			default: i.text = Natural(u.name);
		}
		together += u.earned - u.cost;
		items.push_back(std::move(i));
	});

	std::vector<uint64_t> everybody; // Also those on other pages.
	for (const Item &i : items) everybody.push_back(i.key);
	std::sort(everybody.begin(), everybody.end());

	Sheet s;
	const std::string in = group ? GroupName(w, kind, group) : "";
	s.icon = kind == Kind::Road ? "Bus" : kind == Kind::Ship ? "Ship" : kind == Kind::Plane ? "Aircraft" : "Train";
	s.company = whose;
	s.title = !in.empty() ? in : kind == Kind::All ? "Vehicles" : std::string(kind == Kind::Road ? "Road vehicles" : kind == Kind::Ship ? "Ships" : kind == Kind::Plane ? "Aircraft" : "Trains");
	const int found = int(items.size());
	if (!mine) if (auto c = w.Money()->companies.find(whose); c != w.Money()->companies.end()) s.title += " of " + c->second.name;
	s.title += " (" + Count(found) + ")";

	Part kinds;
	kinds.kind = Part::Kind::Buttons;
	static const char *const ICONS[] = {"List", "Train", "Bus", "Ship", "Aircraft"}, *const NAMES[] = {"All", "Trains", "Road", "Ships", "Aircraft"};
	for (int k = 0; k < 5; k++) {
		Ask then = About(ask, Window::Fleet, Kind(k), 0);
		then.sort = ask.sort; then.down = ask.down; then.find = ask.find; then.filter = ask.filter; then.other = ask.other;
		for (size_t x : {2, 4, 5, 6}) if (then.filter.size() > x) then.filter[x] = 0; // Those numbers belong to one kind.
		Button b = Press(1 + k, ICONS[k], NAMES[k], Count(k ? many[size_t(k)] : all) + " " + Word(Kind(k), true), Go(then));
		b.pressed = kind == Kind(k); b.shape = Shape::Tab;
		kinds.buttons.push_back(b);
	}
	s.parts.push_back(kinds);

	Part sieve;
	sieve.kind = Part::Kind::Buttons;
	sieve.buttons.push_back(Search(10, ask, "a vehicle"));
	sieve.buttons.push_back(Choice(11, ask, 0, "Filter", "All states", "Which vehicles to show", {{0, "", "All states"}, {1, "Warning", "In trouble"}, {2, "Money", "Lost money last year"}, {3, "Depot", "In a depot"}, {4, "Halt", "Stopped"}, {5, "Age", "Old"}, {6, "Station", "At a station"}, {7, "Wait", "Waiting for more than a minute"}}));
	{
		std::vector<Option> o{{0, "", "All cargo"}, {-2, "Goods", "All freight"}, {-1, "Minus", "Carries nothing"}};
		uint64_t used = 0;
		Each(w, kind, whose, [&](Kind, const Unit &u) { for (const Hold &h : u.holds) if (size_t(h.kind) < 64) used |= 1ull << int(h.kind); });
		for (int c = 0; c < 64; c++) if (used >> c & 1) o.push_back({c + 1, IconOf(Cargo(c)), NameOf(Cargo(c))});
		sieve.buttons.push_back(Choice(12, ask, 1, "Goods", "All cargo", "Which cargo they carry", o));
	}
	if (mine) sieve.buttons.push_back(Press(29, kind == Kind::Ship ? "Shipyard" : kind == Kind::Plane ? "Airport" : "Depot", kind == Kind::Ship ? "Shipyards" : kind == Kind::Plane ? "Hangars" : "Depots", "All that you have, and the shop for new vehicles in each", Go(About(ask, Window::Shed, kind, 0))));
	if (kind != Kind::All && mine) {
		std::vector<Option> o{{0, "", "All groups"}, {-1, "Minus", "In no group"}};
		for (auto &[id, g] : AllOf(w, kind).groups) if (g.company == ask.company) o.push_back({id, "Group", g.name, true, "", false, g.colour});
		sieve.buttons.push_back(Choice(13, ask, 2, "Group", "All groups", "Which group to show", o));
		sieve.buttons.push_back(Press(14, "Edit", "Groups", "Make and change groups", Go(About(ask, Window::Groups, kind, 0))));
		sieve.buttons.push_back(Press(15, "Renew", "Replacement", "Renew old vehicles and replace models", Go(About(ask, Window::Replace, kind, 0))));
	}
	if (station) {
		auto t = w.Stops()->all.find(station);
		Button b = Press(16, "Station", t == w.Stops()->all.end() ? "Station" : t->second.name, "Only vehicles that stop here. Click to show all", Go(ask.With(3, 0)));
		b.pressed = true;
		sieve.buttons.push_back(b);
	}
	auto only = [&](int32_t id, size_t filter, const char *icon, OrderKind what, uint32_t target, const std::string &tip) {
		if (!target || kind == Kind::All) return;
		Order o;
		o.kind = what; o.target = target;
		Button b = Press(id, icon, AllOf(w, kind).NameOf(o, eyes.scene), tip + ". Click to show all", Go(ask.With(filter, 0)));
		b.pressed = true; sieve.buttons.push_back(b);
	};
	only(17, 4, "Depot", OrderKind::Depot, depot, "Only vehicles with this depot in their orders");
	only(18, 5, "Waypoint", OrderKind::Waypoint, point, "Only vehicles that go over this point");
	if (shared && kind != Kind::All) {
		auto l = AllOf(w, kind).lists.find(shared);
		Button b = Press(19, "Shared", l == AllOf(w, kind).lists.end() || l->second.name.empty() ? "Same orders" : l->second.name, "Only vehicles that share these orders. Click to show all", Go(ask.With(6, 0)));
		b.pressed = true; sieve.buttons.push_back(b);
	}
	{
		Ask then = ask.With(7, !lines);
		then.sort = 0; then.down = false; then.picked.clear();
		Button b = Press(30, "Shared", "By orders", lines ? "One row for each vehicle again" : "One row for all vehicles that share their orders", Go(then));
		b.pressed = lines; sieve.buttons.push_back(b);
	}
	if (!lines) {
		Input i;
		i.need = Need::Pick; i.question = "Sort by what?";
		static const std::pair<int32_t, const char *> BY[] = {{NAME, "Sign"}, {NUMBER, "List"}, {MODEL, "Train"}, {STATE, "Warning"}, {THIS_YEAR, "Money"}, {LAST_YEAR, "Money"}, {WORTH, "Sell"}, {AGE, "Age"}, {LEFT, "Renew"}, {TRUST, "Service"}, {SPEED, "Speed"}, {ROOM, "Goods"}, {LENGTH, "Wagon"}, {LATE, "Clock"}};
		static const char *const WORDS[] = {"", "Name", "What it does", "Profit this year", "Profit last year", "Age"};
		for (auto [n, icon] : BY) i.options.push_back({n, icon, n < int32_t(std::size(WORDS)) ? WORDS[n] : SORTED[n], true, "", n == sort});
		sieve.buttons.push_back(Press(31, "Sort", "Sort", "Sort the list. Choose the same once more for the other way round", i, [ask, sort, down](const Given &g) { Ask then = ask; then.down = g.number == sort ? !down : g.number != NAME && g.number != NUMBER && g.number != MODEL && g.number != STATE && g.number != LEFT; then.sort = int32_t(g.number); then.from = 0; return Go(then); }));
	}
	s.parts.push_back(sieve);
	if (lines) {
		s.parts.push_back(Lines(w, ask, eyes, items, s.from));
		Part sum;
		sum.kind = Part::Kind::Facts;
		if (found) { sum.rows.push_back(Fact("Together this year", Number(double(together), Measure::Money, Profit(together)))); s.parts.push_back(std::move(sum)); }
		return s;
	}

	Part list;
	list.kind = Part::Kind::Table;
	list.empty = (kind == Kind::All ? all : many[size_t(kind)]) ? std::string("No vehicle fits this choice.") : std::string("You have no ") + Word(kind, true) + " yet. Buy one in a " + ShedWord(kind) + ".";
	list.columns = {Title(ask, 0, "", "", false, false, "Click to choose a vehicle"), Title(ask, NAME, "Name", "Road vehicle 1000", false, false), Title(ask, 0, "", "MM", false, false, "What it carries"), Title(ask, STATE, "What it does", "", false, true), Title(ask, THIS_YEAR, "This year", "- $ 1,000,000", true), Title(ask, LAST_YEAR, "Last year", "- $ 1,000,000", true), Title(ask, AGE, "Age", "Age 25", true, false, "In years"), Title(ask, sort >= WORTH ? sort : int32_t(TRUST), SORTED[sort >= WORTH ? sort : int32_t(TRUST)], sort == MODEL ? "Westland Clipper 200" : sort == WORTH ? "$ 1,000,000" : "Reliable", sort != MODEL)};
	Choose(items, ask, down, list);
	s.from = list.from;
	for (const Item &i : items) {
		const Kind k = KindOf(i.key);
		const Unit &u = *Find(w, k, IdOf(i.key));
		const int64_t now = u.earned - u.cost;
		Cell cargos = Say("");
		if (const Cargo c = KindOf(u); c != NOTHING) {
			cargos.icon = IconOf(c);
			std::set<Cargo> kinds_of;
			for (const Hold &h : u.holds) if (h.room > 0 && kinds_of.insert(h.kind).second) cargos.tip += (cargos.tip.empty() ? "" : ", ") + (cargos.tip.empty() ? NameOf(h.kind) : Lower(NameOf(h.kind)));
		} else cargos.tip = "It has no room for cargo";
		Cell last = Number(u.reliability / 1e6, Measure::Percent, u.reliability < 500000 ? Tone::Warning : Tone::Normal);
		switch (sort) {
			case WORTH: last = Number(i.number, Measure::Money); break;
			case NUMBER: case ROOM: last = Number(i.number, Measure::Count); break;
			case MODEL: last = Say(i.text); break;
			case SPEED: last = Number(i.number, Measure::Speed); break;
			case LEFT: last = Number(std::floor(i.number / 365), Measure::Count, i.number < 365 ? Tone::Warning : Tone::Normal); break;
			case LENGTH: last = Number(i.number, Measure::Metres); break;
			case LATE: last = u.late >= SECOND ? Say(Clock(u.late), Tone::Warning) : Say("On time", Tone::Dim); last.number = u.late; last.measure = Measure::Seconds; break;
			default: break;
		}
		const std::string full = NoRoom(w, k, u);
		Cell does = full.empty() ? Say(StatusOf(eyes, k, u), Troubled(w, k, u) ? Tone::Bad : Tone::Normal) : Say(full, Tone::Warning);
		Row r;
		r.key = i.key; r.picked = Picked(ask, i.key);
		Cell choose = Say("");
		choose.icon = r.picked ? "Check" : ""; choose.picked = r.picked; choose.tip = "Choose this vehicle";
		choose.act = Go(Pick(ask, i.key));
		Cell name = Say(u.name);
		name.icon = IconOf(k, u);
		if (u.group) if (auto g = AllOf(w, k).groups.find(u.group); g != AllOf(w, k).groups.end()) { name.colour = g->second.colour; name.tip = "Group: " + g->second.name; }
		Cell age = Number((day - BuiltOf(k, u)) / 365, Measure::Count, (day - BuiltOf(k, u)) / 365 >= LifeOf(k, u) - 1 ? Tone::Warning : Tone::Normal);
		if (age.tone == Tone::Warning) age.tip = "It is old, and will break down more and more";
		Cell year = Number(double(now), Measure::Money, Profit(now));
		year.rgb = now > 0 ? 0x5C9E4A : now < 0 ? 0xC4452F : 0xB8A88E; // A spot, for who does not read the numbers.
		r.cells = {choose, name, cargos, does, year, Number(double(u.earned_before - u.cost_before), Measure::Money, Profit(u.earned_before - u.cost_before)), age, last};
		if (!mine) { r.cells[0].act.reset(); r.cells[0].tip = "This belongs to another company"; }
		Ask open = About(ask, Window::Vehicle, k, u.id);
		r.act = Go(open);
		Act show;
		show.look = Look{PlaceOf(w, k, u), 300, u.id, uint8_t(k)};
		r.buttons.push_back(Press(1, "Place", "", "Show " + u.name, show));
		if (mine && !full.empty()) r.buttons.push_back(Press(2, "Orders", "", "Change its orders", Go(About(ask, Window::Orders, k, u.id))));
		list.rows.push_back(std::move(r));
	}
	s.parts.push_back(std::move(list));

	if (!mine) return s;
	/* What to do with the chosen ones, or with a whole group. */
	std::vector<uint64_t> chosen;
	for (uint64_t key : ask.picked) if (const Unit *u = KindOf(key) < Kind::COUNT ? Find(w, KindOf(key), IdOf(key)) : nullptr; u && u->company == ask.company) chosen.push_back(key);
	const bool sieved = state != FleetState::Any || load || station || depot || point || shared || ask.Filter(2) < 0 || !ask.find.empty();
	const bool whole = chosen.empty() && kind != Kind::All && !sieved;
	const std::string who = !chosen.empty() ? Count(int64_t(chosen.size())) + (chosen.size() == 1 ? " vehicle" : " vehicles") : group ? "the group " + in : std::string("all your ") + Word(kind, true);
	const std::string none = found == 0 ? "There is no vehicle here." : chosen.empty() && !whole ? "Choose vehicles first: click before their names." : "";
	Part work;
	work.kind = Part::Kind::Buttons;
	work.title = chosen.empty() ? "" : Count(int64_t(chosen.size())) + " chosen";
	auto all_of = [&](GroupRun::What what, auto one) {
		Act a;
		a.each = true;
		if (chosen.empty()) { if (kind != Kind::All) a.commands.push_back(Tell(ask, kind, GroupRun{group, what})); }
		else for (uint64_t key : chosen) if (auto c = one(KindOf(key), *Find(w, KindOf(key), IdOf(key)))) a.commands.push_back(*c);
		return a;
	};
	auto add = [&](int32_t id, const char *icon, const std::string &text, const std::string &tip, Act act, const std::string &nothing) {
		Button b = Press(id, icon, text, tip, std::move(act));
		Grey(b, none);
		if (b.act.commands.empty()) Grey(b, nothing);
		/* Everything at once is easy to do by mistake. */
		if (b.enabled && chosen.empty()) {
			b.input.need = Need::Sure; b.input.question = tip + "?";
			b.then = [act = b.act](const Given &) { return act; };
			b.act = {};
		}
		work.buttons.push_back(b);
	};
	add(20, "Start", "Start", "Start " + who, all_of(GroupRun::Start, [&](Kind k, const Unit &u) -> std::optional<Command> { if (!u.stopped || u.state == TrainState::Crashed) return {}; return Tell(ask, k, RunTrain{u.id, true}); }), "They drive already.");
	add(21, "Halt", "Stop", "Stop " + who, all_of(GroupRun::Stop, [&](Kind k, const Unit &u) -> std::optional<Command> { if (u.stopped || u.state == TrainState::Crashed) return {}; return Tell(ask, k, RunTrain{u.id, false}); }), "They stand still already.");
	add(22, "Service", "Service", "Send " + who + " to a depot for service, and then go on", all_of(GroupRun::Service, [&](Kind k, const Unit &u) -> std::optional<Command> { if (u.to_depot || u.state == TrainState::InDepot || u.state == TrainState::Crashed) return {}; return Tell(ask, k, SendToDepot{u.id, false}); }), "They are in a depot, or on their way to one.");
	{
		Act a;
		a.each = true;
		for (uint64_t key : chosen) if (const Unit &u = *Find(w, KindOf(key), IdOf(key)); u.state != TrainState::InDepot && u.state != TrainState::Crashed && !(u.to_depot && u.stay)) a.commands.push_back(Tell(ask, KindOf(key), SendToDepot{u.id, true}));
		Button b = Press(23, "ToDepot", "To a depot", "Send " + (chosen.empty() ? std::string("the chosen vehicles") : who) + " to a depot, and stay there", a);
		if (chosen.empty()) Grey(b, "Choose vehicles first: click before their names.");
		if (a.commands.empty()) Grey(b, "They are in a depot, or on their way to one.");
		work.buttons.push_back(b);
	}
	{
		Act a;
		a.each = true; a.done = "Sold";
		int64_t worth = 0;
		for (uint64_t key : chosen) if (const Unit &u = *Find(w, KindOf(key), IdOf(key)); NotStanding(KindOf(key), u).empty()) { worth += ValueOf(w, KindOf(key), u); a.commands.push_back(SellAll(ask, KindOf(key), u.id)); }
		const size_t sold = a.commands.size();
		Input i;
		i.need = Need::Sure; i.question = "Sell " + Count(int64_t(sold)) + (sold == 1 ? " vehicle" : " vehicles") + " for " + Cash(worth) + "?" + (sold < chosen.size() ? " The others are not in a depot, and stay." : "");
		Button b = Press(32, "Sell", "Sell", "Sell those of the chosen vehicles that stand still in a depot", i, [a = std::move(a)](const Given &) { return a; });
		b.shape = Shape::Danger;
		if (chosen.empty()) Grey(b, "Choose vehicles first: click before their names.");
		work.buttons.push_back(Grey(std::move(b), sold ? "" : "They must stand still in a depot first. Send them there with the button beside this."));
	}
	/* Groups and orders are for one kind of vehicle. */
	Kind one = chosen.empty() ? kind : KindOf(chosen[0]);
	for (uint64_t key : chosen) if (KindOf(key) != one) one = Kind::All;
	{
		/* One list for all of them: then one change is enough for the whole line. */
		Input i;
		i.need = Need::Vehicle; i.number = int64_t(one); i.question = "Whose orders do they all take? Click on a vehicle, or choose";
		std::set<uint32_t> known;
		std::map<uint32_t, uint32_t> lists;
		if (one != Kind::All) Each(w, one, ask.company, [&](Kind, const Unit &u) { lists[u.id] = u.list; });
		if (one != Kind::All) for (uint64_t key : chosen) {
			const Unit &u = *Find(w, one, IdOf(key));
			const auto l = AllOf(w, one).lists.find(u.list);
			if (l == AllOf(w, one).lists.end() || !known.insert(u.list).second || l->second.orders.empty() || i.options.size() >= 300) continue;
			std::string text = l->second.name.empty() ? u.name : l->second.name;
			int stops = 0;
			for (const Order &o : l->second.orders) if (o.kind == OrderKind::Station && stops < 2) text += (stops++ ? " and " : ": ") + AllOf(w, one).NameOf(o, eyes.scene);
			i.options.push_back({int64_t(u.id), "Shared", text});
		}
		Button b = Press(33, "Shared", "Share orders", "Give the chosen vehicles one list of orders together. A change then holds for all of them", i, [ask, chosen, one, lists](const Given &g) {
			Act a;
			a.each = true; a.done = "They share their orders now";
			const uint32_t from = g.id ? g.id : uint32_t(g.number);
			const auto list = lists.find(from);
			for (uint64_t key : chosen) if (list == lists.end() || rv::ItemOf(lists, IdOf(key)) != list->second) a.commands.push_back(Tell(ask, one, UseOrders{IdOf(key), from, true}));
			return a;
		});
		if (chosen.empty()) Grey(b, "Choose vehicles first: click before their names.");
		work.buttons.push_back(Grey(std::move(b), one == Kind::All ? "Orders are for one kind of vehicle. Choose only trains, for instance." : ""));
	}
	{
		Input i;
		i.need = Need::Pick; i.question = "Put them in which group?";
		i.options.push_back({0, "", "No group"});
		if (one != Kind::All) for (auto &[id, g] : AllOf(w, one).groups) if (g.company == ask.company) i.options.push_back({id, "Group", g.name, true, "", false, g.colour});
		Button b = Press(24, "Group", "Into a group", "Put the chosen vehicles in a group", i, [ask, chosen, one](const Given &g) {
			Act a;
			a.each = true;
			for (uint64_t key : chosen) a.commands.push_back(Tell(ask, one, JoinGroup{IdOf(key), uint32_t(g.number)}));
			return a;
		});
		if (chosen.empty()) Grey(b, "Choose vehicles first: click before their names.");
		if (one == Kind::All) Grey(b, "A group is for one kind of vehicle. Choose only trains, for instance.");
		if (i.options.size() < 2) Grey(b, "You have no groups yet. Make one with the button beside this.");
		work.buttons.push_back(b);
		Input name;
		name.need = Need::Text; name.question = "Name of the new group";
		Button make = Press(27, "Group", "New group", "Make a group of the chosen vehicles", name, [ask, chosen, one](const Given &g) {
			Act a = Send(ask, {Tell(ask, one, MakeGroup{g.text, 0})});
			a.with_new = [ask, chosen, one](uint32_t id) { std::vector<Command> all; for (uint64_t key : chosen) all.push_back(Tell(ask, one, JoinGroup{IdOf(key), id})); return all; };
			return a;
		});
		make.badge = "Plus";
		if (chosen.empty()) Grey(make, "Choose vehicles first: click before their names.");
		work.buttons.push_back(Grey(make, one == Kind::All ? "A group is for one kind of vehicle. Choose only trains, for instance." : ""));
		/* Everybody with the same orders, to put them into a group together for instance. */
		Ask all = ask;
		std::set<uint64_t> those;
		for (uint64_t key : chosen) those.insert(KeyOf(KindOf(key), Find(w, KindOf(key), IdOf(key))->list));
		if (!those.empty()) Each(w, Kind::All, ask.company, [&](Kind k, const Unit &u) { if (those.contains(KeyOf(k, u.list)) && !Picked(all, KeyOf(k, u.id))) all = Pick(all, KeyOf(k, u.id)); });
		work.buttons.push_back(Grey(Press(28, "Shared", "Same orders too", "Choose also all vehicles that share their orders", Go(all)), chosen.empty() ? "Choose vehicles first: click before their names." : all.picked == ask.picked ? "Nobody else shares their orders." : ""));
	}
	{
		Ask then = ask;
		then.picked.clear();
		Button b = Press(25, "Cross", "", "Choose none", Go(then));
		b.icon = "Clear";
		if (ask.picked.empty()) Grey(b, "Nothing is chosen.");
		work.buttons.push_back(b);
		then.picked.clear();
		std::set_union(everybody.begin(), everybody.end(), ask.picked.begin(), ask.picked.end(), std::back_inserter(then.picked));
		Button c = Press(26, "Check", "Choose all", "Choose everything in this list, also on its other pages", Go(then));
		if (then.picked == ask.picked) Grey(c, "They are chosen already.");
		work.buttons.push_back(c);
	}
	s.parts.push_back(std::move(work));
	Part sum;
	sum.kind = Part::Kind::Facts;
	if (found) sum.rows.push_back(Fact("Together this year", Number(double(together), Measure::Money, Profit(together))));
	if (found) s.parts.push_back(std::move(sum));
	return s;
}

} // namespace rvui
