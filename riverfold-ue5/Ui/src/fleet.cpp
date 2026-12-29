// Riverfold: the list of vehicles, and the window of one vehicle.
#include "garage.h"
#include "rv/tuning.h"
#include <algorithm>
#include <cmath>

namespace rvui {

using namespace rv;

enum Columns : int32_t { NAME = 1, STATE, THIS_YEAR, LAST_YEAR, AGE, TRUST, WORTH };

static bool Troubled(const Unit &u) { return u.trouble != Unit::Trouble::None || u.state == TrainState::Crashed || u.state == TrainState::Broken; }
static bool Losing(const Unit &u) { return u.whole_year ? u.earned_before < u.cost_before : u.earned < u.cost && u.cost > 0; }
static bool Passes(const World &w, Kind kind, const Unit &u, FleetState state)
{
	switch (state) {
		case FleetState::Trouble: return Troubled(u);
		case FleetState::Losing: return u.whole_year && Losing(u);
		case FleetState::Inside: return u.state == TrainState::InDepot;
		case FleetState::Stopped: return u.stopped;
		case FleetState::Old: return (w.Money()->clock.day - BuiltOf(kind, u)) / 365 >= LifeOf(kind, u) - 1;
		case FleetState::Waiting: return u.state == TrainState::AtStation;
		default: return true;
	}
}
static bool StopsAt(const Dispatch &all, const Unit &u, uint32_t station)
{
	auto l = all.lists.find(u.list);
	return l != all.lists.end() && std::any_of(l->second.orders.begin(), l->second.orders.end(), [&](const Order &o) { return o.kind == OrderKind::Station && o.target == station; });
}
static Tone Profit(int64_t cents) { return cents < 0 ? Tone::Bad : cents > 0 ? Tone::Good : Tone::Dim; }

Sheet MakeFleet(const World &w, const Ask &given)
{
	Ask ask = given;
	if (ask.kind >= uint8_t(Kind::COUNT)) ask.kind = 0;
	const Kind kind = Kind(ask.kind);
	const FleetState state = FleetState(std::clamp(ask.Filter(0), 0, int(FleetState::COUNT) - 1));
	const Cargo cargo = ask.Filter(1) > 0 ? Cargo(ask.Filter(1) - 1) : NOTHING;
	const uint32_t group = kind == Kind::All ? 0 : uint32_t(ask.Filter(2)), station = uint32_t(ask.Filter(3));
	const int32_t day = w.Money()->clock.day;
	Eyes eyes(w);

	std::vector<Item> items;
	std::array<int, 5> many{};
	int all = 0;
	int64_t together = 0;
	int32_t sort = ask.sort;
	bool down = ask.down;
	/* Without a wish: by name, and those in trouble are found with the filter. */
	if (sort < NAME || sort > WORTH) { sort = NAME; down = false; }
	Each(w, Kind::All, ask.company, [&](Kind k, const Unit &u) {
		many[size_t(k)]++; all++;
		if (kind != Kind::All && k != kind) return;
		if (state != FleetState::Any && !Passes(w, k, u, state)) return;
		if (cargo != NOTHING && std::none_of(u.holds.begin(), u.holds.end(), [&](const Hold &h) { return h.kind == cargo; })) return;
		if (group && !Within(AllOf(w, k), u.group, group)) return;
		if (station && !StopsAt(AllOf(w, k), u, station)) return;
		if (!Found(u.name, ask.find)) return;
		Item i{KeyOf(k, u.id), 0, {}};
		switch (sort) {
			case STATE: i.number = Troubled(u) ? 0 : u.state == TrainState::InDepot ? 3 : u.stopped ? 1 : 2; break;
			case THIS_YEAR: i.number = double(u.earned - u.cost); break;
			case LAST_YEAR: i.number = double(u.earned_before - u.cost_before); break;
			case AGE: i.number = day - BuiltOf(k, u); break;
			case TRUST: i.number = u.reliability; break;
			case WORTH: i.number = double(ValueOf(w, k, u)); break;
			default: i.text = Natural(u.name);
		}
		together += u.earned - u.cost;
		items.push_back(std::move(i));
	});

	Sheet s;
	const std::string in = group ? GroupName(w, kind, group) : "";
	s.icon = kind == Kind::Road ? "Bus" : kind == Kind::Ship ? "Ship" : kind == Kind::Plane ? "Aircraft" : "Train";
	s.company = ask.company;
	s.title = !in.empty() ? in : kind == Kind::All ? "Vehicles" : std::string(kind == Kind::Road ? "Road vehicles" : kind == Kind::Ship ? "Ships" : kind == Kind::Plane ? "Aircraft" : "Trains");
	const int found = int(items.size());
	s.title += " (" + Count(found) + ")";

	Part kinds;
	kinds.kind = Part::Kind::Buttons;
	static const char *const ICONS[] = {"List", "Train", "Bus", "Ship", "Aircraft"}, *const NAMES[] = {"All", "Trains", "Road", "Ships", "Aircraft"};
	for (int k = 0; k < 5; k++) {
		Ask then = About(ask, Window::Fleet, Kind(k), 0);
		then.sort = ask.sort; then.down = ask.down; then.find = ask.find; then.filter = ask.filter;
		if (then.filter.size() > 2) then.filter[2] = 0;
		Button b = Press(1 + k, ICONS[k], NAMES[k], Count(k ? many[size_t(k)] : all) + " " + Word(Kind(k), true), Go(then));
		b.pressed = kind == Kind(k); b.shape = Shape::Tab;
		kinds.buttons.push_back(b);
	}
	s.parts.push_back(kinds);

	Part sieve;
	sieve.kind = Part::Kind::Buttons;
	sieve.buttons.push_back(Search(10, ask, "a vehicle"));
	sieve.buttons.push_back(Choice(11, ask, 0, "Filter", "All states", "Which vehicles to show", {{0, "", "All states"}, {1, "Warning", "In trouble"}, {2, "Money", "Lost money last year"}, {3, "Depot", "In a depot"}, {4, "Halt", "Stopped"}, {5, "Age", "Old"}, {6, "Station", "At a station"}}));
	{
		std::vector<Option> o{{0, "", "All cargo"}};
		uint64_t used = 0;
		Each(w, kind, ask.company, [&](Kind, const Unit &u) { for (const Hold &h : u.holds) if (size_t(h.kind) < 64) used |= 1ull << int(h.kind); });
		for (int c = 0; c < 64; c++) if (used >> c & 1) o.push_back({c + 1, IconOf(Cargo(c)), SpecOf(Cargo(c)).name});
		sieve.buttons.push_back(Choice(12, ask, 1, "Goods", "All cargo", "Which cargo they carry", o));
	}
	if (kind != Kind::All) {
		std::vector<Option> o{{0, "", "All groups"}};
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
	s.parts.push_back(sieve);

	Part list;
	list.kind = Part::Kind::Table;
	list.empty = (kind == Kind::All ? all : many[size_t(kind)]) ? std::string("No vehicle fits this choice.") : std::string("You have no ") + Word(kind, true) + " yet. Buy one in a " + ShedWord(kind) + ".";
	list.columns = {Title(ask, 0, "", "", false, false, "Click to choose a vehicle"), Title(ask, NAME, "Name", "Road vehicle 1000", false, false), Title(ask, STATE, "What it does", "", false, true), Title(ask, THIS_YEAR, "This year", "- $ 1,000,000", true), Title(ask, LAST_YEAR, "Last year", "- $ 1,000,000", true), Title(ask, AGE, "Age", "Age 25", true, false, "In years"), Title(ask, TRUST, "Reliable", "Reliable", true)};
	Choose(items, ask, down, list);
	s.from = list.from;
	for (const Item &i : items) {
		const Kind k = KindOf(i.key);
		const Unit &u = *Find(w, k, IdOf(i.key));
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
		r.cells = {choose, name, Say(StatusOf(eyes, k, u), Troubled(u) ? Tone::Bad : Tone::Normal), Number(double(u.earned - u.cost), Measure::Money, Profit(u.earned - u.cost)), Number(double(u.earned_before - u.cost_before), Measure::Money, Profit(u.earned_before - u.cost_before)), age, Number(u.reliability / 1e6, Measure::Percent, u.reliability < 500000 ? Tone::Warning : Tone::Normal)};
		Ask open = About(ask, Window::Vehicle, k, u.id);
		r.act = Go(open);
		Act show;
		show.look = Look{PlaceOf(w, k, u), 300, u.id, uint8_t(k)};
		r.buttons.push_back(Press(1, "Place", "", "Show " + u.name, show));
		list.rows.push_back(std::move(r));
	}
	s.parts.push_back(std::move(list));

	/* What to do with the chosen ones, or with a whole group. */
	std::vector<uint64_t> chosen;
	for (uint64_t key : ask.picked) if (const Unit *u = KindOf(key) < Kind::COUNT ? Find(w, KindOf(key), IdOf(key)) : nullptr; u && u->company == ask.company) chosen.push_back(key);
	const bool sieved = state != FleetState::Any || cargo != NOTHING || station || !ask.find.empty();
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
		/* Groups are for one kind of vehicle. */
		Kind one = chosen.empty() ? kind : KindOf(chosen[0]);
		for (uint64_t key : chosen) if (KindOf(key) != one) one = Kind::All;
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
		if (i.options.size() < 2) Grey(b, "You have no groups yet. Make one in the window for groups.");
		work.buttons.push_back(b);
	}
	{
		Ask then = ask;
		then.picked.clear();
		Button b = Press(25, "Cross", "", "Choose none", Go(then));
		b.icon = "Clear";
		if (ask.picked.empty()) Grey(b, "Nothing is chosen.");
		work.buttons.push_back(b);
		for (const Row &r : s.parts.back().rows) if (!Picked(then, r.key)) then = Pick(then, r.key);
		for (uint64_t key : ask.picked) if (!Picked(then, key)) then = Pick(then, key);
		Button c = Press(26, "Check", "", "Choose all that you see", Go(then));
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
