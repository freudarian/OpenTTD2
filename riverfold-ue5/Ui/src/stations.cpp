// Riverfold: the list of stations, and one station.
#include "places.h"
#include "rvui/vehicles.h"
#include "rv/addon.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>

namespace rvui {

using namespace rv;

enum Columns : int32_t { NAME = 1, WAITS, CAME, RATING, YEAR };

static const char *const EARNED = "Half of what each ride from here or to here was paid. The other half belongs to the station at the other end";

static Tone Judge(int32_t thousandths) { return thousandths >= 600 ? Tone::Good : thousandths >= 350 ? Tone::Normal : Tone::Bad; }
/** What a station of one's own costs in a year. No vehicle shows it. */
static int64_t CostOf(const World &w, const Station &t) { return w.Money()->Cost(w.Stops()->Parts(t.company, t.id) * tune::STATION_MONTH * 12, Setting::RunningCosts); }
/** What a company has there: the station itself, or its part of one for everybody or of a friend. Null: nothing yet. */
static const Station *Own(const Stations &all, const Station &place, uint8_t company)
{
	if (place.company == company) return &place;
	auto p = all.all.find(all.PartFor(place.id, company));
	return p == all.all.end() ? nullptr : &p->second;
}
static const std::string &StopName(const Stations &all, uint32_t station)
{
	static const std::string gone = "A station that is gone";
	auto s = all.all.find(Stations::PlaceOf(station));
	return s == all.all.end() ? gone : s->second.name;
}
static Cell Goods(Cargo kind) { Cell c = Say(Capital(SpecOf(kind).name)); c.icon = IconOf(kind); return c; }
static std::string Kinds(uint64_t bits)
{
	std::string s;
	for (int k = 0; k < std::min(CargosEnd(), 64); k++) if (bits >> k & 1) s += (s.empty() ? "" : ", ") + std::string(SpecOf(Cargo(k)).name);
	return Capital(s);
}
static Cell Rate(int32_t thousandths) { Cell c = Number(thousandths / 1000.0, Measure::Percent, Judge(thousandths)); c.share = std::clamp(thousandths / 1000.0, 0.0, 1.0); return c; }

Sheet MakeStations(const World &w, const Ask &ask)
{
	const Economy &e = *w.Money();
	const Stations &all = *w.Stops();
	Sheet s;
	s.title = "Stations"; s.icon = "Station"; s.company = ask.company;
	Part tools;
	tools.kind = Part::Kind::Buttons;
	tools.buttons.push_back(Search(1, ask, "a station"));
	tools.buttons.push_back(Choice(2, ask, 0, "Filter", "My stations", "Which stations to show", {{0, "Station", "My stations"}, {1, "Shared", "Where I may stop"}, {2, "List", "All stations"}, {3, "Warning", "With a poor rating"}, {4, "Wait", "Where nobody comes"}}));
	uint64_t used = 0;
	for (auto &[id, t] : all.all) for (auto &[kind, r] : t.rated) if (int(kind) < 64) used |= 1ull << int(kind);
	std::vector<Option> cargo{{0, "", "All cargo"}};
	for (int c = 0; c < std::min(CargosEnd(), 64); c++) if (used >> c & 1) cargo.push_back({c + 1, IconOf(Cargo(c)), Capital(SpecOf(Cargo(c)).name)});
	tools.buttons.push_back(Choice(3, ask, 1, "Goods", "All cargo", "Only stations with this cargo", cargo));
	tools.buttons.push_back(Choice(4, ask, 2, "Station", "Every kind", "Only stations with such a stop", {{0, "", "Every kind"}, {1, "Train", "Trains"}, {2, "Bus", "Buses and trams"}, {3, "Truck", "Trucks"}, {4, "Ship", "Ships"}, {5, "Aircraft", "Aircraft"}}));
	s.parts.push_back(tools);
	std::vector<uint32_t> such;            // Those with the chosen kind of stop.
	if (ask.Filter(2)) {
		const LayoutPtr plan = all.Plan();
		for (auto &[id, b] : plan->berths) if (int(b.kind) == ask.Filter(2) - 1) such.push_back(b.station);
		std::sort(such.begin(), such.end());
	}

	Part list;
	list.kind = Part::Kind::Table; list.empty = ask.Filter(0) == 0 && ask.find.empty() && !ask.Filter(1) ? "You have no stations yet." : "No station fits this choice.";
	const int32_t sort = ask.sort < NAME || ask.sort > YEAR ? int32_t(NAME) : ask.sort;
	const bool down = ask.sort == sort && ask.down;
	Ask shown = ask;
	shown.sort = sort; shown.down = down;
	list.columns = {Title(shown, NAME, "Name", "Upper Longbridge North", false, true), Title(shown, WAITS, "Waiting", "10,000", true, false, "What waits for a vehicle"), Title(shown, CAME, "In a month", "10,000", true, false, "What usually comes to the station in a month"), Title(shown, RATING, "Rating", "Rating v", true, false, "How good your service is, on average"), Title(shown, YEAR, "Last year", "$ 1,000,000", true, false, EARNED)};
	struct Numbers { int32_t waits = 0, came = 0, rating = -1; };
	auto count = [&](const Station *own) {
		Numbers n;
		if (!own) return n;
		int64_t sum = 0, kinds = 0;
		const int32_t only = ask.Filter(1) - 1;
		n.waits = only >= 0 ? own->waiting.Amount(Cargo(only)) : own->waiting.Amount();
		for (auto &[kind, r] : own->rated) if (only < 0 || int(kind) == only) { n.came += r.in_month; sum += r.rating; kinds++; }
		if (kinds) n.rating = int32_t(sum / kinds);
		return n;
	};
	std::vector<Item> items;
	for (auto &[id, t] : all.all) {
		if (t.part_of || !Found(t.name, ask.find)) continue;
		const int32_t which = ask.Filter(0);
		if (ask.Filter(2) && !std::binary_search(such.begin(), such.end(), id)) continue;
		if (which == 1 ? !all.MayStop(id, ask.company) : which != 2 && t.company != ask.company) continue;
		const Station *own = Own(all, t, ask.company);
		if (const int32_t c = ask.Filter(1); c > 0 && (!own || !own->rated.contains(Cargo(c - 1)))) continue;
		const Numbers n = count(own);
		if (which == 3 && (n.rating < 0 || n.rating >= 350)) continue;
		if (which == 4 && n.rating >= 0) continue;
		items.push_back({id, sort == WAITS ? double(n.waits) : sort == CAME ? n.came : sort == RATING ? n.rating : sort == YEAR && own ? double(own->earned_before) : 0, sort == NAME ? Lower(t.name) : ""});
	}
	Choose(items, ask, down, list);
	s.from = list.from;
	for (const Item &it : items) {
		const Station &t = rv::ItemOf(all.all, uint32_t(it.key));
		const Station *own = Own(all, t, ask.company);
		const Numbers n = count(own);
		Row r;
		r.key = t.id;
		Cell name = Say(t.name);
		if (auto c = e.companies.find(t.company); c != e.companies.end() && t.company != ask.company) { name.tone = Tone::Company; name.company = t.company; name.colour = c->second.colours[0]; name.tip = c->second.name; }
		if (!t.company) name.tip = "For everybody";
		r.cells = {name, Number(n.waits, Measure::Count), Number(n.came, Measure::Count), n.rating < 0 ? Say("none", Tone::Dim) : Rate(n.rating), own ? Number(double(own->earned_before), Measure::Money) : Say("")};
		if (t.company == ask.company && own->earned_before < CostOf(w, t) && own->earned < CostOf(w, t)) { r.cells[4].tone = Tone::Warning; r.cells[4].tip = "This does not pay for the station itself"; }
		r.act = Go(OpenAt(ask, Window::Station, t.id));
		r.buttons.push_back(Press(1, "Place", "", "Show " + t.name, Show({t.x / 1000.0, t.y / 1000.0}, 400)));
		list.rows.push_back(std::move(r));
	}
	s.parts.push_back(std::move(list));

	if (e.companies.contains(ask.company) && e.companies.size() > 1) {
		Part share;
		share.kind = Part::Kind::Buttons; share.title = "Who may stop at your stations";
		auto g = all.guests.find(ask.company);
		for (auto &[id, c] : e.companies) {
			if (id == ask.company) continue;
			const bool on = g != all.guests.end() && std::binary_search(g->second.begin(), g->second.end(), id);
			Button b = Press(100 + id, "Shared", c.name, on ? "No longer let the vehicles of " + c.name + " stop at your stations" : "Let the vehicles of " + c.name + " stop at your stations. Each company keeps its own rating", Send(ask, {By(ask, StationCommand{ShareStations{id, !on}})}));
			b.pressed = on;
			share.buttons.push_back(b);
		}
		s.parts.push_back(share);
	}
	return s;
}

/* Ask::tab: one more than the cargo that is looked at. 0: the first one. */
Sheet MakeStation(const World &w, const Ask &ask)
{
	const Economy &e = *w.Money();
	const Stations &all = *w.Stops();
	Sheet s;
	s.back = OpenAt(ask, Window::Stations);
	auto found = all.all.find(Stations::PlaceOf(ask.about));
	if (found == all.all.end()) { s.gone = true; return s; }
	const Station &t = found->second;
	const Station *own = Own(all, t, ask.company);
	const bool mine = t.company == ask.company && ask.company;
	const std::string no = mine ? "" : t.company ? "This station belongs to another company." : "This station is for everybody.";
	s.title = t.name; s.icon = "Station"; s.company = t.company;

	Part facts;
	facts.kind = Part::Kind::Facts;
	if (!mine) {
		auto c = e.companies.find(t.company);
		Cell who = Say(c == e.companies.end() ? "Everybody" : c->second.name, c == e.companies.end() ? Tone::Normal : Tone::Company);
		if (c != e.companies.end()) { who.company = t.company; who.colour = c->second.colours[0]; }
		facts.rows.push_back(Fact("Belongs to", who));
		if (!all.MayStop(t.id, ask.company)) facts.rows.push_back(Fact("Your vehicles", Say("may not stop here", Tone::Dim)));
	}
	if (w.Cities()) if (auto town = w.Cities()->list.find(t.town); town != w.Cities()->list.end()) facts.rows.push_back(Fact("Town", Say(town->second.name)));
	if (own) {
		facts.rows.push_back(Fact("Earned this year", Number(double(own->earned), Measure::Money)));
		facts.rows.push_back(Fact("Earned last year", Number(double(own->earned_before), Measure::Money)));
		for (size_t i = facts.rows.size() - 2; i < facts.rows.size(); i++) facts.rows[i].cells[1].tip = EARNED;
	}
	if (mine) facts.rows.push_back(Fact("Costs in a year", Number(double(CostOf(w, t)), Measure::Money)));
	if (t.homes) { facts.rows.push_back(Fact("People who live close to it", Number(t.homes, Measure::Count))); }
	std::string works;
	for (uint32_t id : t.industries) if (auto i = e.industries.find(id); i != e.industries.end() && (!t.only || t.only == id)) works += (works.empty() ? "" : ", ") + i->second.name;
	if (!works.empty()) facts.rows.push_back(Fact(t.only ? "Serves only" : "Industries", Say(works)));
	facts.rows.push_back(Fact("Takes", t.accepts ? Say(Kinds(t.accepts)) : !t.homes && works.empty() ? Say("nothing: nobody lives or works close enough", Tone::Warning) : Say("nothing yet", Tone::Dim)));
	for (uint32_t id : t.industries) if (auto i = e.industries.find(id); i != e.industries.end() && i->second.state != WorkState::Building && (!t.only || t.only == id)) {
		const Slots &slots = SlotsOf(i->second.kind);
		for (size_t k = 0; k < slots.in.size(); k++) if (e.RoomFor(i->second, int(k)) <= 0) facts.rows.push_back(Fact("No room now", Say(Capital(SpecOf(slots.in[k]).name) + " at " + i->second.name, Tone::Warning)));
	}
	if (w.Cities()) if (auto town = w.Cities()->list.find(t.town); town != w.Cities()->list.end() && w.Cities()->rules.shops) for (int k = 0; k < CargosEnd(); k++) if (const Cargo c = Cargo(k); t.town_takes >> k & 1 && ShopSells(c)) {
		const int32_t full = w.Cities()->ShopFull(town->second, c), pay = ShopPay(full);
		Cell shops = Say(Percent(full / 1000.0) + " full, pays " + Percent(pay / 1000.0), pay < 1000 ? Tone::Warning : Tone::Normal);
		shops.icon = IconOf(c); shops.tip = Capital(SpecOf(c).name) + " in the shops of the town. All companies fill them together";
		facts.rows.push_back(Fact("Shops: " + std::string(SpecOf(c).name), shops));
	}
	if (own && own->boost && e.clock.tick < own->boost_until) facts.rows.push_back(Fact(own->boost > 0 ? "Advertising" : "After an accident", Say((own->boost > 0 ? "better" : "worse") + std::string(" ratings for ") + Count((own->boost_until - e.clock.tick) / tune::DAY_TICKS + 1) + " days", own->boost > 0 ? Tone::Good : Tone::Bad)));
	s.parts.push_back(facts);

	Part what;
	what.kind = Part::Kind::Buttons;
	what.buttons.push_back(Press(1, "Place", "", "Show it", Show({t.x / 1000.0, t.y / 1000.0}, 400)));
	Ask fleet = OpenAt(ask, Window::Fleet).With(3, int32_t(t.id));
	what.buttons.push_back(Press(2, "Train", "Vehicles", "Your vehicles that stop here", Go(fleet)));
	Input name;
	name.need = Need::Text; name.question = "Name of the station"; name.text = t.name;
	Button rename = Press(3, "Sign", "Rename", "Give it another name", name, [ask, id = t.id](const Given &g) { return Send(ask, {By(ask, StationCommand{NameStation{id, g.text}})}); });
	what.buttons.push_back(Grey(rename, no));
	Input label;
	label.need = Need::Place; label.question = "Click where the name should stand";
	Button move = Press(4, "Edit", "Move the name", "Show the name at another place", label, [ask, id = t.id](const Given &g) { return Send(ask, {By(ask, StationCommand{MoveLabel{id, Millimetres(g.place.x), Millimetres(g.place.y)}})}); });
	what.buttons.push_back(Grey(move, no));
	Input look;
	look.need = Need::Pick; look.question = "How it looks";
	for (int k = 0; k < int(Beyond<StationStyle>()); k++) {
		if (k == int(StationStyle::COUNT)) continue;
		const StyleSpec &spec = SpecOf(StationStyle(k));
		if (StationStyle(k) != t.style && (!spec.Free() || e.Today().year < spec.from)) continue; // Rules of its own: only for a new station.
		Option o{k, "", spec.name};
		o.now = StationStyle(k) == t.style;
		look.options.push_back(o);
	}
	Button style = Press(5, "Design", SpecOf(t.style).name, "Another look for the whole station", look, [ask, id = t.id](const Given &g) { return Send(ask, {By(ask, StationCommand{SetStyle{id, StationStyle(g.number)}})}); });
	style.shape = Shape::Arrows;
	what.buttons.push_back(Grey(style, !no.empty() ? no : look.options.size() < 2 ? "There is no other look in this year." : ""));
	if (!t.industries.empty()) {
		Input only;
		only.need = Need::Pick; only.question = "Whom it serves";
		only.options.push_back({0, "Catchment", "Everything in reach"});
		only.options.back().now = !t.only;
		for (uint32_t id : t.industries) if (auto i = e.industries.find(id); i != e.industries.end()) { only.options.push_back({int32_t(id), "Industries", "Only " + i->second.name}); only.options.back().now = t.only == id; }
		Button b = Press(6, "Catchment", t.only ? "One industry" : "Serves all", "Serve everything in reach, or only one industry", only, [ask, id = t.id](const Given &g) { return Send(ask, {By(ask, StationCommand{ServeOnly{id, uint32_t(g.number)}})}); });
		b.shape = Shape::Arrows;
		what.buttons.push_back(Grey(b, no));
	}
	/* An airport can take nobody for a while. */
	const LayoutPtr plan = all.Plan();
	if (w.Air()) for (auto &[id, slab] : plan->slabs) if (slab.station == t.id && slab.field.size) {
		const bool closed = w.Air()->closed.contains(id);
		Button b = Press(200 + int32_t(id), closed ? "Closed" : "Airport", closed ? "Closed for landings" : "Open for landings", closed ? "Let aircraft land again" : "Let nobody land for now. Aircraft on the ground may leave", Send(ask, {By(ask, PlaneCommand{CloseAirport{id, !closed}})}));
		b.pressed = closed;
		what.buttons.push_back(Grey(b, no));
	}
	if (mine) if (std::optional<Button> dig = DeepenFor(w, ask, Deepen{t.id, 0, 0})) what.buttons.push_back(std::move(*dig));
	/* Two stations of one company beside each other can become one. */
	if (mine) {
		Input other;
		other.need = Need::Pick; other.question = "Which one becomes part of " + t.name + "? That can't be undone";
		std::string why;
		for (auto &[id, near] : all.all) if (id != t.id && near.company == t.company && std::hypot(double(near.x - t.x), double(near.y - t.y)) < 3e6 && rv::CannotJoin(*plan, ask.company, t.id, id).empty()) {
			if (std::string no_way = w.CannotJoin(ask.company, t.id, id); !no_way.empty()) why = std::move(no_way);
			else other.options.push_back({int32_t(id), "Station", near.name});
		}
		if (!other.options.empty() || !why.empty()) {
			Button join = Press(8, "Station", "Join with", "Makes one station of this one and one beside it. Travellers and goods change there without a new trip, and vehicles of both follow. It costs nothing", other, [ask, id = t.id](const Given &g) { return Send(ask, {By(ask, StationCommand{JoinStations{id, uint32_t(g.number)}})}, "They are one station now"); });
			what.buttons.push_back(Grey(std::move(join), other.options.empty() ? why : ""));
		}
	}
	s.parts.push_back(what);

	/* What waits, one row for each kind. A click shows more about it. */
	Part waits;
	waits.kind = Part::Kind::Table; waits.title = "Cargo and travellers"; waits.empty = "Nothing waits yet. People and mail come when a first vehicle sets out for this stop, other cargo when it loads here.";
	waits.columns = {Title(ask, 0, "Cargo", "Copper ore", false, true), Title(ask, 0, "Waiting", "10,000", true), Title(ask, 0, "In a month", "10,000", true, false, "What usually comes to the station"), Title(ask, 0, "Went away", "10,000", true, false, "What usually gives up or spoils in a month"), Title(ask, 0, "Rating", "Rating", true, false, "A better rating brings more")};
	const Station::Rated *one = nullptr;
	Cargo kind = NOTHING;
	if (own) for (auto &[k, r] : own->rated) if (!one || int(k) == ask.tab - 1) { one = &r; kind = k; }
	if (own) for (auto &[k, r] : own->rated) {
		Row row;
		row.key = uint64_t(k) + 1;
		row.cells = {Goods(k), Number(own->waiting.Amount(k), Measure::Count), Number(r.in_month, Measure::Count), Number(r.gone_month, Measure::Count, r.gone_month * 5 > r.in_month ? Tone::Warning : Tone::Normal), Rate(r.rating)};
		row.picked = k == kind;
		Ask then = ask;
		then.tab = int32_t(k) + 1;
		row.act = Go(then);
		waits.rows.push_back(std::move(row));
	}
	waits.total = int32_t(waits.rows.size());
	s.parts.push_back(waits);

	if (one) {
		const std::string of = Capital(SpecOf(kind).name);
		Part why;
		why.kind = Part::Kind::Facts; why.title = of + ": what makes the rating";
		for (const Stations::Pull &p : all.ReasonsOf(*own, kind, e.clock.tick)) why.rows.push_back(Fact(p.name, Say((p.points > 0 ? "+" : "") + std::to_string(p.points / 10) + "%", p.points > 0 ? Tone::Good : p.points < 0 ? Tone::Bad : Tone::Dim)));
		s.parts.push_back(why);

		/* Where it wants to go, or in filter 0 where it came from. */
		const bool origin = ask.Filter(0) == 1;
		std::map<uint32_t, int64_t> goals;
		for (const Packet &p : own->waiting.packets) if (p.kind == kind) { const uint32_t o = origin ? (p.left < 0 ? t.id : p.station) : p.goal; goals[o ? Stations::PlaceOf(o) : 0] += p.amount; }
		if (!goals.empty()) {
			Part way;
			way.kind = Part::Kind::Buttons;
			way.buttons.push_back(Choice(20, ask, 0, "Flows", "Where it goes", "Look at the goals of what waits, or at where it came from", {{0, "Next", "Where it goes"}, {1, "Back", "Where it came from"}}));
			s.parts.push_back(way);
			std::vector<std::pair<uint32_t, int64_t>> order(goals.begin(), goals.end());
			std::stable_sort(order.begin(), order.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
			Part to;
			to.kind = Part::Kind::Table; to.title = of + (origin ? ": where it came from" : ": where it wants to go"); to.empty = "Nothing waits.";
			to.columns = {Title(ask, 0, origin ? "From" : "To", "Upper Longbridge North", false, true), Title(ask, 0, "Waiting", "10,000", true)};
			if (!origin) to.columns.push_back(Title(ask, 0, "Travel time", "100:00", true, false, "With waiting and changing, at normal speed"));
			to.total = int32_t(order.size());
			for (size_t k = 0; k < order.size() && k < 12; k++) {
				const uint32_t goal = order[k].first;
				const int64_t ticks = goal && !origin ? all.WayFrom(own->id, goal, kind) : -1;
				Row row;
				row.key = uint64_t(goal) + 1;
				row.cells = {goal == t.id ? Say("Here") : goal ? Say(StopName(all, goal)) : Say("Anywhere"), Number(double(order[k].second), Measure::Count)};
				if (!origin) row.cells.push_back(!goal ? Say("") : ticks < 0 ? Say("no way", Tone::Bad) : Say(Clock(ticks)));
				if (goal != t.id && all.all.contains(goal)) row.act = Go(OpenAt(ask, Window::Station, goal));
				to.rows.push_back(std::move(row));
			}
			s.parts.push_back(to);
		}
		if (one->ratings.size() > 1) {
			Part graph;
			graph.kind = Part::Kind::Graph; graph.title = of + ": rating"; graph.measure = Measure::Percent;
			graph.lines = {{"Rating", Tone::Good, 0, {}}};
			int back = int(one->ratings.size());
			for (int32_t v : one->ratings) { graph.lines[0].values.push_back(v / 1000.0); graph.along.push_back(back % 12 == 0 ? std::to_string(back / 12) + (back == 12 ? " year ago" : " years ago") : ""); back--; }
			s.parts.push_back(graph);
			Part pile;
			pile.kind = Part::Kind::Graph; pile.title = of + ": waiting"; pile.measure = Measure::Count;
			pile.lines = {{"Waiting", Tone::Normal, 0, {}}};
			for (int32_t v : one->piles) pile.lines[0].values.push_back(v);
			pile.along = graph.along;
			if (one->piles.size() == one->ratings.size()) s.parts.push_back(pile);
		}
	}

	s.parts.push_back(BoardOf(w, ask, t));

	/* The lines that call here. */
	Part lines;
	lines.kind = Part::Kind::Table; lines.title = "Your lines"; lines.empty = "None of your lines stops here.";
	lines.columns = {Title(ask, 0, "To", "Upper Longbridge North, Mill End", false, true), Title(ask, 0, "Every", "100:00", true, false, "Time between two vehicles, at normal speed"), Title(ask, 0, "Full", "100%", true, false, "How full vehicles leave this station")};
	for (auto &[id, l] : all.lines) {
		if (l.company != ask.company) continue;
		size_t at = l.stops.size();
		for (size_t k = 0; k < l.stops.size() && at == l.stops.size(); k++) if (Stations::PlaceOf(l.stops[k]) == t.id) at = k;
		if (at == l.stops.size()) continue;
		std::vector<uint32_t> others;
		for (size_t k = 1; k < l.stops.size(); k++) if (const uint32_t o = Stations::PlaceOf(l.stops[(at + k) % l.stops.size()]); o != t.id && std::find(others.begin(), others.end(), o) == others.end()) others.push_back(o);
		std::string to;
		for (size_t k = 0; k < others.size() && k < 4; k++) to += (k ? ", " : "") + StopName(all, others[k]);
		if (others.size() > 4) to += " and " + std::to_string(others.size() - 4) + " more";
		Row row;
		row.key = id;
		row.cells = {to.empty() ? Say("Only here", Tone::Warning) : Say(to), at < l.every.size() && l.every[at] > 0 ? Say(Clock(l.every[at])) : Say("not known", Tone::Dim), at < l.full.size() ? Number(l.full[at] / 1000.0, Measure::Percent) : Say("")};
		if (lines.rows.size() < 20) lines.rows.push_back(std::move(row));
		lines.total++;
	}
	s.parts.push_back(lines);
	return s;
}

} // namespace rvui
