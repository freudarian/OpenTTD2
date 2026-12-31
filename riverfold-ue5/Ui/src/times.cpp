// Riverfold: the timetable of a vehicle and of all others with the same orders, and the distances between them.
#include "garage.h"
#include <algorithm>
#include <cmath>
#include <optional>

namespace rvui {

using namespace rv;

static constexpr int64_t SECOND = 20; ///< Ticks.
static constexpr int32_t MOST = 2000000;

Sheet MakeTimes(const World &w, const Ask &ask)
{
	Sheet s;
	const Kind kind = Kind(ask.kind);
	s.back = About(ask, Window::Vehicle, kind, ask.about);
	const Unit *found = kind < Kind::COUNT ? Find(w, kind, ask.about) : nullptr;
	if (!found || found->company != ask.company) { s.gone = true; return s; }
	const Unit &u = *found;
	const Dispatch &all = AllOf(w, kind);
	auto l = all.lists.find(u.list);
	if (l == all.lists.end()) { s.gone = true; return s; }
	const OrderList &list = l->second;
	const Eyes eyes(w);
	std::vector<const Unit *> line;
	int driving = 0;
	Each(w, kind, ask.company, [&](Kind, const Unit &x) { if (x.list == u.list) { line.push_back(&x); driving += !x.stopped; } });
	s.title = "Timetable of " + (list.name.empty() ? line.size() > 1 ? u.name + " and " + Count(int64_t(line.size()) - 1) + " more" : u.name : list.name);
	s.icon = "Timetable"; s.company = ask.company;
	const std::string wreck = u.state == TrainState::Crashed ? "It is wrecked." : "", none = list.orders.empty() ? "It has no orders yet." : "";

	bool timed = false;
	int64_t planned = 0;
	int stops = 0;
	for (const Order &o : list.orders) { timed |= o.travel > 0 || o.stand > 0; planned += o.travel + o.stand; stops += o.kind == OrderKind::Station && !o.pass; }

	/* What each planned way has more than it usually takes. Waypoints on the way count with the next stop, and the first stop with the ways at the end of the list. */
	std::vector<std::optional<int64_t>> spare(list.orders.size());
	int64_t spares = 0;
	bool known = false;
	if (const auto line = w.Stops()->lines.find(u.list); stops && line != w.Stops()->lines.end() && int(line->second.stops.size()) == stops) {
		int64_t plan = 0;
		int stop = -1;
		for (size_t k = 0; k < 2 * spare.size(); k++) {
			const Order &o = list.orders[k % spare.size()];
			plan += o.travel;
			if (o.kind != OrderKind::Station || o.pass) { plan += o.stand; continue; }
			const int64_t usual = line->second.ride[size_t((stop + stops) % stops)];
			if (k >= spare.size() && o.travel > 0 && usual > 0) { spare[k % spare.size()] = plan - usual; spares += plan - usual; known = true; }
			stop = (stop + 1) % stops; plan = 0;
		}
	}
	auto spared = [&](int64_t ticks) { return Say(ticks <= -SECOND ? Clock(-ticks) + " short" : ticks < SECOND ? "None" : Clock(ticks), ticks <= -SECOND ? Tone::Bad : ticks < SECOND ? Tone::Warning : Tone::Good); };

	Part top;
	top.kind = Part::Kind::Buttons;
	Button fill = Press(1, "Clock", "Measure", u.fill ? "It writes down its times on this round. Click to stop that" : "It drives one round and writes down how long everything takes", Send(ask, {Tell(ask, kind, FillTimes{u.id, !u.fill})}));
	fill.pressed = u.fill;
	top.buttons.push_back(Grey(Grey(fill, wreck), none));
	Button rides = Press(5, "Road", "Measure rides", "As Measure, but how long it stands at each stop stays as it is", Send(ask, {Tell(ask, kind, FillTimes{u.id, true, true})}));
	rides.icon = "Speed"; rides.pressed = u.fill && list.only_rides;
	top.buttons.push_back(Grey(Grey(Grey(rides, wreck), none), rides.pressed ? "It measures them now." : ""));
	for (int stand = 0; stand < 2; stand++) {
		Input all_of;
		all_of.need = Need::Number; all_of.question = stand ? "Seconds that they stand at every stop. 0: as long as they need" : "Seconds on the way to every stop. 0: no time"; all_of.most = MOST / SECOND; all_of.step = 5; all_of.measure = Measure::Seconds;
		top.buttons.push_back(Grey(Grey(Press(6 + stand, stand ? "Wait" : "Clock", stand ? "Same wait" : "Same ride", stand ? "The same time at all stops" : "The same time on the way to all stops", all_of, [ask, kind, id = u.id, orders = list.orders, stand](const Given &g) {
			std::vector<Order> now = orders;
			for (Order &o : now) if (o.kind == OrderKind::Station && !o.pass) (stand ? o.stand : o.travel) = int32_t(std::clamp<int64_t>(g.number * SECOND, 0, MOST));
			return Send(ask, {Tell(ask, kind, SetOrders{id, now, SealOf(orders)})});
		}), wreck), stops ? "" : "It has no order for a station yet."));
	}
	std::vector<Order> empty = list.orders;
	for (Order &o : empty) o.travel = o.stand = 0;
	top.buttons.push_back(Grey(Grey(Press(2, "Bin", "No times", "Take all times away. They leave as soon as they are ready", Send(ask, {Tell(ask, kind, SetOrders{u.id, empty, SealOf(list.orders)})})), wreck), timed ? "" : "There are no times yet."));
	top.buttons.push_back(Grey(Rename(ask, 3, list.name, "Name of this list of orders", [ask, kind, id = u.id](const std::string &name) { return Tell(ask, kind, NameOrders{id, name}); }), wreck));
	top.buttons.push_back(Press(4, "Orders", "Orders", "Where they go", Go(About(ask, Window::Orders, kind, u.id))));
	s.parts.push_back(std::move(top));

	Part table;
	table.kind = Part::Kind::Table;
	table.empty = "It has no orders yet.";
	table.columns = {Title(ask, 0, "", "10"), Title(ask, 0, "Order", "", false, true), Title(ask, 0, "On the way", "On the way", true, false, "Minutes and seconds at normal speed"), Title(ask, 0, "Stands", "Stands", true, false, "Minutes and seconds at normal speed"), Title(ask, 0, "Spare", "10:00 short", true, false, "How much more time the way has than it usually takes. Who is late makes up for it here"), Title(ask, 0, "Expected", "Expected", true, false, "In how many minutes " + u.name + " comes there, as far as that is known")};
	const std::vector<int64_t> expected = all.Expected(u, eyes.scene);
	const int64_t tick = w.Money()->clock.tick;
	const bool fast = kind == Kind::Train || kind == Kind::Plane;
	table.total = int32_t(list.orders.size());
	const int32_t count = std::clamp(ask.count, 1, 500);
	table.from = std::clamp(ask.from, 0, std::max(0, table.total - count));
	s.from = table.from;
	for (int32_t n = table.from; n < std::min(table.total, table.from + count); n++) {
		const Order &o = list.orders[size_t(n)];
		const bool can = o.kind != OrderKind::If;
		Row r;
		r.key = uint64_t(n) + 1; r.picked = n == u.order;
		Cell name = Say(all.NameOf(o, eyes.scene));
		name.icon = o.kind == OrderKind::Station ? "Station" : o.kind == OrderKind::Waypoint ? "Waypoint" : o.kind == OrderKind::If ? "Condition" : "Depot";
		if (n == u.order) name.tip = u.name + " is on its way there";
		auto time = [&](int32_t ticks) { Cell c = Say(ticks ? Clock(ticks) : "", ticks ? Tone::Normal : Tone::Dim); c.number = double(ticks) / SECOND; c.measure = Measure::Seconds; return c; };
		r.cells = {Say(Count(n + 1), n == u.order ? Tone::Title : Tone::Dim), name, time(o.travel), time(o.stand), Say(""), Say("")};
		if (spare[size_t(n)]) { Cell &c = r.cells[4]; c = spared(*spare[size_t(n)]); c.number = double(*spare[size_t(n)]) / SECOND; c.measure = Measure::Seconds; if (*spare[size_t(n)] <= -SECOND) c.tip = "It usually takes longer than you planned, so everybody comes late"; }
		if (o.most_kmh && fast) { r.cells[2].icon = "Speed"; r.cells[2].tip = "At most " + Count(o.most_kmh) + " km/h"; }
		if (size_t(n) < expected.size() && expected[size_t(n)] >= 0) {
			const int64_t in = expected[size_t(n)] - tick;
			Cell &c = r.cells[5];
			c = in < SECOND ? Say("Now", Tone::Good) : Say(Clock((in + 5 * SECOND - 1) / (5 * SECOND) * 5 * SECOND)); // In steps of five seconds, so that the window stays calm.
			c.number = double(in) / SECOND; c.measure = Measure::Seconds;
			if ((o.travel > 0 || o.stand > 0) && u.late >= SECOND) { c.tone = Tone::Warning; c.tip = Clock(u.late) + " later than planned"; }
		}
		for (int stand = 0; stand < 2; stand++) {
			Input i;
			i.need = Need::Number; i.question = stand ? "Seconds that it stands there. 0: as long as it needs" : "Seconds on the way there. 0: no time"; i.number = (stand ? o.stand : o.travel) / SECOND; i.most = MOST / SECOND; i.step = 5; i.measure = Measure::Seconds;
			Button b = Press(1 + stand, stand ? "Wait" : "Clock", "", stand ? "How long it stands there" : "How long the way there may take", i, [ask, kind, id = u.id, orders = list.orders, n, stand](const Given &g) {
				std::vector<Order> now = orders;
				(stand ? now[size_t(n)].stand : now[size_t(n)].travel) = int32_t(std::clamp<int64_t>(g.number * SECOND, 0, MOST));
				return Send(ask, {Tell(ask, kind, SetOrders{id, now, SealOf(orders)})});
			});
			r.buttons.push_back(Grey(Grey(b, wreck), can ? "" : "A question takes no time."));
		}
		if (fast) {
			Input i;
			const int32_t least = kind == Kind::Plane ? 60 : 5;
			i.need = Need::Number; i.question = "At most how fast on the way there? 0: as fast as it can"; i.number = std::clamp(o.most_kmh, 0, 1000); i.most = 1000; i.step = 5; i.measure = Measure::Speed;
			r.buttons.push_back(Grey(Grey(Press(3, "Speed", "", "The highest speed on the way there", i, [ask, kind, id = u.id, orders = list.orders, n, least](const Given &g) { std::vector<Order> now = orders; now[size_t(n)].most_kmh = g.number <= 0 ? 0 : std::max(int32_t(std::min<int64_t>(g.number, 1000)), least); return Send(ask, {Tell(ask, kind, SetOrders{id, now, SealOf(orders)})}); }), wreck), can ? "" : "A question takes no time."));
		}
		table.rows.push_back(std::move(r));
	}
	s.parts.push_back(std::move(table));

	/* Even distances. */
	Part space;
	space.kind = Part::Kind::Facts; space.title = "Distance between the " + std::string(Word(kind, true));
	space.rows.push_back(Fact("With these orders", Say(Count(int64_t(line.size())) + (driving < int(line.size()) ? ", " + Count(driving) + " of them drive" : ""))));
	space.rows.push_back(Fact("One round takes", Say(list.round ? Clock(list.round) : "Not known before the first round is done", list.round ? Tone::Normal : Tone::Dim)));
	if (planned) space.rows.push_back(Fact("All times together", Say(Clock(planned))));
	if (known) { Cell c = spared(spares); c.tip = spares < SECOND ? "Who is late stays late, unless it can leave a stop sooner than planned" : "Who is late can make up so much in one round. A twentieth of the round is a good reserve"; space.rows.push_back(Fact("Spare time on the way", c)); }
	space.rows.push_back(Fact("One leaves each", Say(list.every ? Clock(list.every) : "No distance is kept", list.every ? Tone::Normal : Tone::Dim)));
	const int32_t even = driving ? int32_t(std::min<int64_t>((list.round / driving + SECOND - 1) / SECOND * SECOND, MOST)) : 0;
	if (list.every && list.round && driving && int64_t(list.every) * driving < list.round * 9 / 10) space.rows.push_back(Fact("", Say("There are too few of them for this distance.", Tone::Warning)));
	const std::string no_stop = stops ? "" : "It has no order for a station yet.";
	Button spread = Press(10, "Sort", "Spread evenly", list.round && driving ? "One leaves the first stop each " + Clock(even) : "Equal distances for all of them", Send(ask, {Tell(ask, kind, Spacing{u.id, even, 0})}));
	spread.shape = Shape::Main;
	Grey(Grey(spread, wreck), no_stop);
	if (!list.round) Grey(spread, "First one of them must drive a whole round.");
	if (!driving) Grey(spread, "None of them drives.");
	else if (even && even == list.every) Grey(spread, "They are spread evenly already.");
	space.buttons.push_back(spread);
	Input i;
	i.need = Need::Number; i.question = "Seconds between two at the first stop. 0: no distance"; i.number = list.every / SECOND; i.most = MOST / SECOND; i.step = 5; i.measure = Measure::Seconds;
	space.buttons.push_back(Grey(Grey(Press(11, "Clock", "Distance", "Choose the time between two of them", i, [ask, kind, id = u.id](const Given &g) { return Send(ask, {Tell(ask, kind, Spacing{id, int32_t(std::clamp<int64_t>(g.number * SECOND, 0, MOST)), 0})}); }), wreck), no_stop));
	{
		Input first;
		first.need = Need::Number; first.question = "In how many seconds must the first one leave?"; first.most = MOST / SECOND; first.step = 5; first.measure = Measure::Seconds;
		first.number = std::clamp<int64_t>((list.start - tick) / SECOND, 0, MOST / SECOND);
		space.buttons.push_back(Grey(Grey(Press(13, "Start", "First one", "When the first one leaves the first stop. The others follow at the distance that you chose", first, [ask, kind, id = u.id, every = list.every](const Given &g) { return Send(ask, {Tell(ask, kind, Spacing{id, every, int32_t(std::clamp<int64_t>(g.number * SECOND, 0, MOST))})}); }), wreck), list.every ? "" : "First choose a distance between them."));
		if (list.every && list.start > tick) space.rows.push_back(Fact("The first one leaves in", Say(Clock((list.start - tick + 5 * SECOND - 1) / (5 * SECOND) * 5 * SECOND))));
	}
	space.buttons.push_back(Grey(Grey(Press(12, "Bin", "", "Keep no distance", Send(ask, {Tell(ask, kind, Spacing{u.id, 0, 0})})), wreck), list.every ? "" : "No distance is kept."));
	s.parts.push_back(std::move(space));

	/* Who is late. The latest first. */
	Part who;
	who.kind = Part::Kind::Facts; who.title = "On time";
	std::stable_sort(line.begin(), line.end(), [](const Unit *a, const Unit *b) { return a->late > b->late; });
	for (size_t k = 0; k < std::min<size_t>(line.size(), 12); k++) {
		const Unit &x = *line[k];
		const bool clock = (timed || list.every) && !x.fill;
		Cell c = x.fill ? Say("Measures now", Tone::Warning) : !clock ? Say("No times yet", Tone::Dim) : x.late >= SECOND ? Say(Clock(x.late) + " late", x.late > 60 * SECOND ? Tone::Bad : Tone::Warning) : x.late <= -SECOND ? Say(Clock(-int64_t(x.late)) + " early", Tone::Good) : Say("On time", Tone::Good);
		c.act = Go(About(ask, Window::Vehicle, kind, x.id));
		who.rows.push_back(Fact(x.name, c));
	}
	if (line.size() > 12) who.rows.push_back(Fact("", Say("and " + Count(int64_t(line.size()) - 12) + " more", Tone::Dim)));
	const bool any = std::any_of(line.begin(), line.end(), [](const Unit *x) { return x->late != 0; });
	who.buttons.push_back(Grey(Grey(Press(20, "Clock", "On time from now", "Forget how late " + u.name + " is", Send(ask, {Tell(ask, kind, ResetLate{u.id, false})})), wreck), u.late ? "" : "It is on time."));
	if (line.size() > 1) who.buttons.push_back(Grey(Grey(Press(21, "Clock", "All of them", "Forget how late everybody with these orders is", Send(ask, {Tell(ask, kind, ResetLate{u.id, true})})), wreck), any ? "" : "All are on time."));
	s.parts.push_back(std::move(who));
	return s;
}

} // namespace rvui
