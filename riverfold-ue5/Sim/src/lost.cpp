// Riverfold: why a vehicle finds no way. See rv/lost.h.
// The same roads are looked through again, but now what is forbidden is only expensive. The way with the fewest of such places shows what is in the way.
#include "rv/lost.h"
#include "rv/safe.h"
#include <algorithm>
#include <queue>
#include <set>

namespace rv {

namespace {

enum class Bar : uint8_t { None, Signal, Shut, Wires, Kind, Owner, Turn, Long, OneWay, Works, NoCars, NoTram, Corner, COUNT };

struct Step { uint32_t to = 0; int cost = 0; Bar bar = Bar::None; Vec2 place; uint8_t owner = 0; };
struct Trail { bool found = false; Bar bar = Bar::None; Vec2 place; uint8_t owner = 0; int bars = 0; std::set<uint32_t> edges; };

uint32_t StateOf(uint32_t edge, bool forward) { return edge * 2 + (forward ? 1u : 0u); }
Vec2 EndPoint(const Edge &e, bool forward) { return forward ? e.line.back() : e.line.front(); }

/** The way with the fewest bars, and the first one on it. Edges: all that it came to. */
template <class Next> Trail Walk(const std::vector<Step> &from, const std::set<uint32_t> &goals, const Next &next)
{
	struct Seen { int cost = 0; uint32_t before = 0; Step step; bool done = false; };
	std::map<uint32_t, Seen> seen;
	using Open = std::pair<int, uint32_t>;
	std::priority_queue<Open, std::vector<Open>, std::greater<>> open;
	auto reach = [&](const Step &s, int cost, uint32_t before) {
		auto [i, fresh] = seen.try_emplace(s.to);
		if (!fresh && i->second.cost <= cost) return;
		i->second = {cost, before, s, false};
		open.push({cost, s.to});
	};
	for (const Step &s : from) reach(s, s.cost, 0);
	Trail out;
	while (!open.empty()) {
		const auto [cost, state] = open.top();
		open.pop();
		Seen &here = rv::ItemOf(seen, state);
		if (here.done || cost > here.cost) continue;
		here.done = true;
		out.edges.insert(state / 2);
		if (goals.contains(state / 2)) {
			out.found = true;
			for (uint32_t k = state; k;) { const Seen &s = rv::ItemOf(seen, k); if (s.step.bar != Bar::None) { out.bar = s.step.bar; out.place = s.step.place; out.owner = s.step.owner; out.bars++; } k = s.before; }
			return out;
		}
		next(state, [&](const Step &s) { reach(s, cost + s.cost, state); });
	}
	return out;
}

std::string Metres(double far) { return far >= 1000 ? std::to_string(int(std::lround(far / 100)) / 10) + "." + std::to_string(int(std::lround(far / 100)) % 10) + " km" : std::to_string(std::max(1, int(std::lround(far)))) + " m"; }

/** Nothing leads there at all: where the two pieces come closest. */
LostWhy GapBetween(const Network &net, const std::set<uint32_t> &here, const std::set<uint32_t> &there, const std::set<uint32_t> &goals, const std::string &goal, Kind kind)
{
	const bool track = kind == Kind::Track;
	const std::string what = track ? "track" : "road";
	LostWhy out;
	double best = 1e18;
	bool joint = false;
	/* From each loose end to the other piece, both ways. Farther than this it is no gap any more. */
	constexpr double AROUND = 300;
	auto look = [&](const std::set<uint32_t> &from, const std::set<uint32_t> &to) {
		for (uint32_t id : from) {
			const Edge *e = net.GetEdge(id);
			if (!e) continue;
			for (uint32_t node : {e->a, e->b}) {
				const Node *n = net.GetNode(node);
				if (!n) continue;
				const Vec2 p = n->p.XY();
				for (uint32_t o : n->edges) if (to.contains(o)) { if (best > 0) { best = 0; out.place = p; joint = true; } }
				if (n->edges.size() > 1) continue;
				const double r = std::min(AROUND, best);
				for (uint32_t o : net.Near(p.x - r, p.y - r, p.x + r, p.y + r)) if (to.contains(o)) if (const double d = NearestOf(*net.GetEdge(o), p).distance; d < best) { best = d; out.place = p; joint = false; }
			}
		}
	};
	look(here, there);
	look(there, here);
	if (best < AROUND) {
		out.at = true;
		if (joint) out.text = track ? "Two tracks meet here at a corner that is too sharp for a train. Join them with a bend." : "These roads meet, but nobody can turn from one into the other here.";
		else if (best < 1) out.text = "The " + what + " ends beside another one, but they are not joined.";
		else out.text = "The " + what + " ends here. " + Metres(best) + " are missing.";
		return out;
	}
	/* Whole lines are missing: from the place that lies nearest to the goal. */
	Vec2 aim;
	for (uint32_t id : goals) if (const Edge *e = net.GetEdge(id)) { aim = e->path.At(e->Length() / 2); break; }
	for (uint32_t id : here) if (const Edge *e = net.GetEdge(id)) for (Vec2 p : {e->line.front(), e->line.back()}) if (const double d = (p - aim).Length(); d < best) { best = d; out.place = p; }
	out.at = !here.empty();
	out.text = "No " + what + " leads to " + goal + ". It comes no nearer than " + Metres(best) + ".";
	return out;
}

std::string NameOf(const World &w, uint8_t company)
{
	if (w.Money()) if (auto c = w.Money()->companies.find(company); c != w.Money()->companies.end()) return c->second.name;
	return "somebody else";
}

/** The last answers of this thread. It holds what they belong to, so that nothing new can get the same address. */
struct Kept { NetworkPtr net; std::shared_ptr<const void> plan; uint32_t unit = 0, at = 0, target = 0; uint8_t kind = 0; LostWhy why; LayoutPtr stops; };
template <class Work> LostWhy Remembered(Kept key, const Work &work)
{
	static thread_local std::vector<Kept> kept;
	for (const Kept &k : kept) if (k.net == key.net && k.plan == key.plan && k.stops == key.stops && k.unit == key.unit && k.at == key.at && k.target == key.target && k.kind == key.kind) return k.why;
	key.why = work();
	if (kept.size() >= 8) kept.erase(kept.begin());
	kept.push_back(key);
	return key.why;
}

} // namespace

/* ---------------------------------------------------------------- Trains */

LostWhy WhyLost(const World &w, const RealTrain &t)
{
	const Railway *rail = w.Rail();
	if (!rail || !w.Stops() || !w.Money()) return {};
	const TracksPtr map = rail->Map();
	const Tracks &tr = *map;
	const Network &net = *tr.net;
	const Order *o = nullptr;
	if (auto l = rail->lists.find(t.list); l != rail->lists.end() && t.order >= 0 && size_t(t.order) < l->second.orders.size()) o = &l->second.orders[size_t(t.order)];
	const bool shed = t.to_depot || (o && o->kind == OrderKind::NearestDepot);
	if (!o && !shed) return {};
	if (!shed && o->kind == OrderKind::If) return {};

	std::vector<Step> from;
	auto begin = [&](Part p) { if (tr.Get(p.edge)) from.push_back({StateOf(p.edge, p.forward), 0, Bar::None, {}, 0}); };
	if (!t.way.empty()) {
		const Part last = t.way.back();
		begin(last);
		/* A signal between the train and the end of its own track. */
		double before = 0;
		for (size_t i = 0; i + 1 < t.way.size(); i++) if (const Edge *e = net.GetEdge(t.way[i].edge)) before += e->Length();
		if (const Edge *e = tr.Get(last.edge); e && !from.empty()) {
			const double length = e->Length(), front = std::clamp(t.head - before, 0.0, length), a = last.forward ? front : length - front, b = last.forward ? length : 0;
			if (tr.Closed(last, std::min(a, b), std::max(a, b))) {
				from[0].cost = 10; from[0].bar = Bar::Signal;
				for (const Signal *x : tr.SignalsOf(last.edge)) if (x->one_way && x->forward != last.forward && (last.forward ? x->s > a : x->s < a)) { from[0].place = e->path.At(x->s); break; }
			}
		}
		 begin({t.way.front().edge, !t.way.front().forward}); }
	else if (auto d = tr.rails->depots.find(t.depot); d != tr.rails->depots.end()) if (const Node *n = net.GetNode(d->second.node)) for (uint32_t id : n->edges) if (const Edge *e = tr.Get(id)) begin({id, e->a == d->second.node});
	if (from.empty()) return {};

	return Remembered({w.Net(), tr.rails, t.id, from[0].to, shed ? 0 : o->target * 8 + uint32_t(o->kind) + (o->berth << 16), 1, {}, w.Stops()->Plan()}, [&]() -> LostWhy {
		std::set<uint32_t> goals;
		std::string goal = "the goal";
		int kept = 0, all = 0;
		if (shed || o->kind == OrderKind::Depot) {
			goal = shed ? "a depot of yours" : "the depot";
			for (auto &[id, d] : tr.rails->depots) if (shed ? d.company == t.company : id == o->target) { if (const Node *n = net.GetNode(d.node)) for (uint32_t e : n->edges) goals.insert(e); if (!shed) goal = d.name; }
			if (goals.empty()) return {shed ? "There is no depot where it can go." : "That depot is not there any more.", false, {}};
		} else if (o->kind == OrderKind::Waypoint) {
			if (auto p = tr.rails->waypoints.find(o->target); p != tr.rails->waypoints.end()) { goals.insert(p->second.edge); goal = p->second.name; }
			else return {"That waypoint is not there any more.", false, {}};
		} else {
			if (auto s = w.Stops()->all.find(o->target); s != w.Stops()->all.end()) goal = s->second.name;
			for (auto &[id, b] : w.Stops()->Plan()->berths) {
				if (b.station != o->target || b.kind != StopKind::Rail || !tr.Get(b.edge)) continue;
				all++;
				if (!o->pass && !o->berth && rail->KeptFrom(id, t.list)) { kept++; continue; }
				if (!o->berth || o->berth == id) goals.insert(b.edge);
			}
			if (!w.Stops()->all.contains(o->target)) return {"The station that it was sent to is not there any more.", false, {}};
			if (!all) return {goal + " has no platform for trains.", false, {}};
			if (goals.empty()) return {kept ? "All platforms of " + goal + " are kept for other lines." : "The platform that it was sent to is not there any more.", false, {}};
		}
		std::set<uint32_t> stops; // Trains turn around there.
		for (auto &[id, b] : w.Stops()->Plan()->berths) if (b.kind == StopKind::Rail) stops.insert(b.edge);

		auto passes = [&](const Edge &e) { return Carries(e.rail, t.made.needs); };
		auto next = [&](uint32_t state, const auto &go) {
			const Part p{state / 2, (state & 1) != 0};
			const Edge &e = *tr.Get(p.edge);
			const Vec2 end = EndPoint(e, p.forward);
			const std::vector<Part> after = tr.After(p);
			for (Part n : after) {
				const Edge &to = *tr.Get(n.edge);
				Step s{StateOf(n.edge, n.forward), 0, Bar::None, end, to.owner};
				const double a = n.forward ? 0 : to.Length(), b = n.forward ? to.Length() : 0;
				if (!passes(to)) { s.cost = passes(e) ? 10 : 1; s.bar = to.rail == Rail::Plain && t.made.needs == Rail::Electric ? Bar::Wires : Bar::Kind; }
				else if (!rail->Welcome(to.owner, t.company)) { s.cost = rail->Welcome(e.owner, t.company) ? 10 : 1; s.bar = Bar::Owner; }
				else if (n.forward ? tr.Closed(n, a, b) : tr.Closed(n, b, a)) {
					s.cost = 10; s.bar = Bar::Signal;
					for (const Signal *x : tr.SignalsOf(n.edge)) if (x->one_way && x->forward != n.forward) { s.place = to.path.At(x->s); break; }
				} else if (tr.Enters(n, a, b, 0)) { s.cost = 10; s.bar = Bar::Shut; }
				go(s);
			}
			/* Around: at stations and at the end of the track, when it fits there. */
			Step s{StateOf(p.edge, !p.forward), 10, Bar::Turn, end, 0};
			if (stops.contains(p.edge)) { s.cost = 0; s.bar = Bar::None; }
			else if (after.empty() && !tr.DepotAt(tr.EndOf(p))) {
				double room = e.Length();
				for (Part at = p; room < t.made.length + 20;) {
					const std::vector<Part> back = tr.After({at.edge, !at.forward});
					if (back.size() != 1) break;
					at = {back[0].edge, !back[0].forward};
					if (at == p) break;
					room += tr.Get(at.edge)->Length();
				}
				if (room >= t.made.length + 20) { s.cost = 0; s.bar = Bar::None; } else s.bar = Bar::Long;
			}
			go(s);
		};
		const Trail way = Walk(from, goals, next);
		if (!way.found) {
			std::vector<Step> back;
			for (uint32_t id : goals) for (bool f : {true, false}) back.push_back({StateOf(id, f), 0, Bar::None, {}, 0});
			return GapBetween(net, way.edges, Walk(back, {}, next).edges, goals, goal, Kind::Track);
		}
		LostWhy out;
		out.at = way.bar != Bar::None; out.place = way.place;
		switch (way.bar) {
			case Bar::Signal: out.text = "A one-way signal faces the wrong way here. Click it to turn it, or let trains pass in both directions."; break;
			case Bar::Shut: out.text = "The track is closed here. Open it again."; break;
			case Bar::Wires: out.text = "The wires end here, and this train needs them. Make it electric track all the way."; break;
			case Bar::Kind: out.text = "Another kind of track begins here, on which this train cannot run."; break;
			case Bar::Owner: out.text = "The track of " + NameOf(w, way.owner) + " begins here, and your trains may not go there."; break;
			case Bar::Turn: out.text = "It would have to turn around here. Trains only do that in stations and at the end of a track. Add a bend that leads the right way."; break;
			case Bar::Long: out.text = "It would have to turn around at the end of this track, but it is too long for that. Make the track longer, or the train shorter."; break;
			default: out.at = false;
		}
		return out;
	});
}

/* ---------------------------------------------------------------- Buses, trucks and trams */

LostWhy WhyLost(const World &w, const RoadVehicle &v)
{
	const Traffic *roads = w.Roads();
	if (!roads || !w.Stops() || !w.Money()) return {};
	const LanesPtr map = roads->Map();
	const Lanes &l = *map;
	const Network &net = *l.net;
	const Order *o = nullptr;
	if (auto i = roads->lists.find(v.list); i != roads->lists.end() && v.order >= 0 && size_t(v.order) < i->second.orders.size()) o = &i->second.orders[size_t(v.order)];
	const bool shed = v.to_depot || (o && o->kind == OrderKind::NearestDepot), tram = v.Model().tram;
	if (!o && !shed) return {};
	if (!shed && o->kind == OrderKind::If) return {};
	const char *const what = tram ? "tram" : "vehicle";

	std::vector<Step> from;
	auto begin = [&](uint32_t edge, bool forward) { if (l.Of(edge)) from.push_back({StateOf(edge, forward), 0, Bar::None, {}, 0}); };
	for (auto s = v.way.rbegin(); s != v.way.rend() && from.empty(); ++s) if (s->type == Strip::Type::Lane) begin(s->lane.edge, s->lane.forward); else if (s->type == Strip::Type::Out) begin(s->to.edge, s->to.forward);
	if (from.empty()) if (auto y = l.streets->yards.find(v.depot); y != l.streets->yards.end()) for (bool f : {true, false}) if (l.LanesOf({y->second.edge, f})) begin(y->second.edge, f);
	if (from.empty()) return {};

	return Remembered({w.Net(), l.streets, v.id, from[0].to, shed ? 0 : o->target * 8 + uint32_t(o->kind), 2, {}, w.Stops()->Plan()}, [&]() -> LostWhy {
		std::set<uint32_t> goals;
		std::string goal = "the goal";
		if (shed || o->kind == OrderKind::Depot) {
			goal = shed ? "a depot of yours" : "the depot";
			for (auto &[id, y] : l.streets->yards) if (y.tram == tram && (shed ? y.company == v.company : id == o->target)) { goals.insert(y.edge); if (!shed) goal = y.name; }
			if (goals.empty()) return {shed ? "There is no depot where it can go." : "That depot is not there any more.", false, {}};
		} else if (o->kind == OrderKind::Waypoint) {
			if (auto p = l.streets->points.find(o->target); p != l.streets->points.end()) { goals.insert(p->second.edge); goal = p->second.name; }
			else return {"That waypoint is not there any more.", false, {}};
		} else {
			if (auto s = w.Stops()->all.find(o->target); s != w.Stops()->all.end()) goal = s->second.name;
			const StopKind kind = v.Model().load == Cargo::People ? StopKind::Bus : StopKind::Truck;
			int others = 0;
			for (auto &[id, b] : w.Stops()->Plan()->berths) {
				if (b.station != o->target || (b.kind != StopKind::Bus && b.kind != StopKind::Truck) || !l.Of(b.edge)) continue;
				if (b.kind == kind && !(b.yard && b.rails != tram)) goals.insert(b.edge); else others++;
			}
			if (!w.Stops()->all.contains(o->target)) return {"The station that it was sent to is not there any more.", false, {}};
			if (goals.empty()) return {goal + (kind == StopKind::Bus ? " has no stop for people where this " : " has no stop for cargo where this ") + what + " can halt." + (others ? " The stops there are of another kind." : ""), false, {}};
		}
		auto next = [&](uint32_t state, const auto &go) {
			const Way p{state / 2, (state & 1) != 0};
			const Edge &e = l.Get(p.edge);
			const uint32_t node = l.EndOf(p);
			const Node *n = net.GetNode(node);
			if (!n) return;
			const Crossing *c = l.At(node);
			for (uint32_t id : n->edges) {
				const Street *to = l.Of(id);
				if (!to) continue;
				const Edge &x = l.Get(id);
				for (bool f : {true, false}) {
					if ((f ? x.a : x.b) != node) continue;
					const Way way{id, f};
					Step s{StateOf(id, f), 0, Bar::None, n->p.XY(), x.owner};
					bool turn = false;
					if (c) for (const Turn &k : c->turns) if (static_cast<const Way &>(k.from) == p && static_cast<const Way &>(k.to) == way && (tram ? to->tram && !k.back : to->cars && !k.rails)) { turn = true; break; }
					if (id == p.edge && !turn) { /* Around in its own street. */
						bool rails = false;
						if (c && tram) for (const Turn &k : c->turns) rails |= static_cast<const Way &>(k.from) == p && !k.back && l.Of(k.to.edge)->tram;
						if (tram && v.Model().cab && !rails && l.LanesOf(way) && to->to - to->from > v.body + 3) { go(s); continue; }
						s.cost = 30; s.bar = Bar::Turn;
					} else if (tram ? !to->tram : !to->cars) { s.cost = (tram ? l.Of(p.edge)->tram : l.Of(p.edge)->cars) ? 10 : 1; s.bar = tram ? Bar::NoTram : Bar::NoCars; }
					else if (!l.LanesOf(way)) { s.cost = l.LanesOf(p) ? 10 : 1; s.bar = Bar::OneWay; }
					else if (l.streets->works.contains(id) && id != p.edge) { s.cost = 10; s.bar = Bar::Works; }
					else if (!turn && l.LanesOf(p)) { s.cost = 12; s.bar = Bar::Corner; }
					go(s);
				}
			}
			(void)e;
		};
		const Trail way = Walk(from, goals, next);
		if (!way.found) {
			std::vector<Step> back;
			for (uint32_t id : goals) for (bool f : {true, false}) back.push_back({StateOf(id, f), 0, Bar::None, {}, 0});
			return GapBetween(net, way.edges, Walk(back, {}, next).edges, goals, goal, Kind::Road);
		}
		LostWhy out;
		out.at = way.bar != Bar::None; out.place = way.place;
		switch (way.bar) {
			case Bar::OneWay: out.text = "A one-way road begins here, in the wrong direction."; break;
			case Bar::Works: out.text = "The street is closed here for road works. It opens again by itself."; break;
			case Bar::NoTram: out.text = "The rails for trams end here."; break;
			case Bar::NoCars: out.text = "This way is only for trams, or for people on foot."; break;
			case Bar::Turn: out.text = tram ? "The tram would have to turn around here. It needs a loop, or a stop with bays, unless it has a cab at both ends." : "It would have to turn around here, and there is no room for that."; break;
			case Bar::Corner: out.text = std::string("No ") + what + " can turn here from one road into the other."; break;
			default: out.at = false;
		}
		return out;
	});
}

} // namespace rv
