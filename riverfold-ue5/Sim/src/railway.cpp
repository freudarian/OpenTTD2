// Riverfold: how trains find and claim their way, and how they drive.
#include "rv/leaf.h"
#include "rv/train.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>
#include <cstdio>
#include <queue>
#include <set>

namespace rv {

using namespace tune;

template <class... T> static std::string Text(const char *format, T... values) { char out[256]; std::snprintf(out, sizeof out, format, values...); return out; }
constexpr double DT = 0.05, LITTLE = 0.01;

/* ---------------------------------------------------------------- Places on the way of a train */

Railway::Spot Railway::At(const RealTrain &t, double at) const
{
	for (size_t i = 0; i < t.way.size(); i++) {
		const Edge *e = this->tracks->net->GetEdge(t.way[i].edge);
		if (at <= e->Length() || i + 1 == t.way.size()) {
			at = std::clamp(at, 0.0, e->Length());
			return {e, t.way[i].forward ? at : e->Length() - at, t.way[i].forward};
		}
		at -= e->Length();
	}
	return {};
}

std::vector<Stretch> Railway::Cover(const RealTrain &t, double from, double to) const
{
	std::vector<Stretch> out;
	double at = 0;
	for (Part p : t.way) {
		const double length = this->tracks->net->GetEdge(p.edge)->Length();
		double a = std::max(from - at, 0.0), b = std::min(to - at, length);
		if (b > a) out.push_back(p.forward ? Stretch{p.edge, a, b, true} : Stretch{p.edge, length - b, length - a, false});
		at += length;
		if (at >= to) break;
	}
	return out;
}
std::vector<Stretch> Railway::ClaimOf(const RealTrain &t) const { return this->Cover(t, t.Tail(), t.claim); }

void Railway::Index(const RealTrain &t, bool add)
{
	std::set<uint32_t> edges;
	for (Part p : t.way) edges.insert(p.edge);
	for (uint32_t e : edges) {
		std::vector<uint32_t> &l = this->on[e];
		if (add) l.insert(std::lower_bound(l.begin(), l.end(), t.id), t.id); else std::erase(l, t.id);
		if (l.empty()) this->on.erase(e);
	}
	std::vector<int> pieces;
	for (const Stretch &s : this->Cover(t, 0, 1e18)) this->tracks->PiecesOf(s, pieces);
	for (int p : pieces) {
		std::vector<uint32_t> &l = this->in[p];
		if (add) l.insert(std::lower_bound(l.begin(), l.end(), t.id), t.id); else std::erase(l, t.id);
		if (l.empty()) this->in.erase(p);
	}
}

/** Gives back the track behind the last wagon. */
void Railway::Release(RealTrain &t)
{
	while (t.way.size() > 1) {
		const double first = this->tracks->net->GetEdge(t.way.front().edge)->Length();
		if (t.Tail() < first) return;
		this->Index(t, false);
		t.way.pop_front();
		t.head -= first; t.claim -= first;
		if (t.stop >= 0) t.stop -= first;
		this->Index(t, true);
	}
}

/* ---------------------------------------------------------------- Free or not */

bool Railway::PieceFree(int piece, uint32_t train, uint32_t *who) const
{
	auto l = this->in.find(piece);
	if (l == this->in.end()) return true;
	for (uint32_t id : l->second) {
		if (id == train) continue;
		std::vector<int> now;
		for (const Stretch &s : this->ClaimOf(rv::ItemOf(this->trains, id))) this->tracks->PiecesOf(s, now);
		if (std::find(now.begin(), now.end(), piece) != now.end()) { if (who) *who = id; return false; }
	}
	return true;
}

/** For an entrance signal: at least one exit behind it is green. */
bool Railway::ExitFree(const Signal &entrance, uint32_t train, int depth) const
{
	struct Open { Part p; double s; };
	std::vector<Open> open{{{entrance.edge, entrance.forward}, entrance.s}};
	std::set<uint32_t> seen_states;
	bool any = false;
	for (size_t i = 0; i < open.size() && i < 400; i++) {
		Open o = open[i];
		if (const Signal *x = this->tracks->NextSignal(o.p, o.s)) {
			if (x->kind != SignalKind::Exit && x->kind != SignalKind::Combined) continue;
			any = true;
			std::vector<int> behind;
			this->tracks->PiecesOf(x->forward ? Stretch{x->edge, x->s, x->s + 1, true} : Stretch{x->edge, x->s - 1, x->s, false}, behind);
			if (!behind.empty() && !this->PieceFree(behind[0], train)) continue;
			if (x->kind == SignalKind::Combined && depth < 4 && !this->ExitFree(*x, train, depth + 1)) continue;
			return true;
		}
		for (Part n : this->tracks->After(o.p)) if (seen_states.insert(n.edge * 2 + n.forward).second) open.push_back({n, n.forward ? 0 : this->tracks->Get(n.edge)->Length()});
	}
	return !any; // Without any exit it is a simple block signal.
}

/** Who keeps a train from claiming these stretches, which begin where its claim ends. 0: nobody. The train itself: its way crosses its own wagons.
 * @param turned The stretches begin at its last wagon. */
uint32_t Railway::Blocker(const RealTrain &t, const std::vector<Stretch> &track, bool turned, double *x, double *y) const
{
	auto found = [&](uint32_t id, const Edge &e, double s) { Vec3 p = e.At(s); if (x) *x = p.x; if (y) *y = p.y; return id; };
	/* Nobody may be on the track itself, or so close beside it that wagons would touch. */
	auto meets = [&](uint32_t edge, double from, double to, double &where) -> uint32_t {
		auto l = this->on.find(edge);
		if (l == this->on.end()) return 0;
		for (uint32_t id : l->second) {
			const RealTrain &o = rv::ItemOf(this->trains, id);
			for (const Stretch &c : id == t.id && turned ? this->Cover(o, o.Tail(), o.head) : this->ClaimOf(o)) {
				if (c.edge != edge || c.to <= from + LITTLE || c.from >= to - LITTLE) continue;
				where = std::max(c.from, from);
				return id;
			}
		}
		return 0;
	};
	double where = 0;
	for (const Stretch &s : track) {
		const Edge &e = *this->tracks->Get(s.edge);
		if (this->leaves && !e.leaves.empty() && this->leaves->ShutOn(s.edge, s.from, s.to)) return found(BRIDGE, e, e.leaves.front().s);
		if (uint32_t id = meets(s.edge, s.from, s.to, where)) return found(id, e, where);
		for (const Foul &f : this->tracks->FoulsOf(s.edge)) {
			if (f.to <= s.from + LITTLE || f.from >= s.to - LITTLE) continue;
			if (uint32_t id = meets(f.other, f.other_from, f.other_to, where); id && id != t.id) return found(id, *this->tracks->Get(f.other), where);
		}
	}
	/* And what the signals ask: behind all but path signals the whole piece must be empty. */
	std::vector<int> pieces;
	for (size_t i = 0; i < track.size(); i++) {
		const Stretch &s = track[i];
		const size_t first = pieces.size();
		this->tracks->PiecesOf(s, pieces);
		const Edge &e = *this->tracks->Get(s.edge);
		for (size_t k = first; k < pieces.size(); k++) {
			bool whole = !this->tracks->ByPath(pieces[k]);
			if (i == 0 && k == first) if (const Signal *g = this->tracks->SignalAt({s.edge, s.forward}, s.forward ? s.from : s.to)) {
				whole = g->kind != SignalKind::Path;
				if ((g->kind == SignalKind::Entrance || g->kind == SignalKind::Combined) && !this->ExitFree(*g, t.id, 0)) {
					/* Any train behind it will do as the reason. */
					uint32_t who = 0;
					this->PieceFree(pieces[k], t.id, &who);
					if (!who) for (auto &[id, o] : this->trains) if (id != t.id && !o.way.empty()) { who = id; break; }
					if (who) return found(who, e, g->s);
				}
			}
			uint32_t who = 0;
			if (whole && !this->PieceFree(pieces[k], t.id, &who)) {
				const RealTrain &o = rv::ItemOf(this->trains, who);
				Spot p = this->At(o, o.head);
				return found(who, *p.edge, p.s);
			}
		}
	}
	return 0;
}

Railway::Light Railway::LightOf(const Signal &g) const
{
	/* Green for a train that has claimed the track on both sides of it, and has not passed it yet. */
	if (auto l = this->on.find(g.edge); l != this->on.end()) for (uint32_t id : l->second) {
		const RealTrain &t = rv::ItemOf(this->trains, id);
		for (const Stretch &c : this->Cover(t, t.head, t.claim)) if (c.edge == g.edge && c.forward == g.forward && (g.forward ? c.to > g.s + LITTLE && c.from <= g.s : c.from < g.s - LITTLE && c.to >= g.s)) return {true, id};
	}
	std::vector<int> behind;
	this->tracks->PiecesOf(g.forward ? Stretch{g.edge, g.s, g.s + 1, true} : Stretch{g.edge, g.s - 1, g.s, false}, behind);
	uint32_t who = 0;
	/* A train that waits here knows best. */
	if (auto l = this->on.find(g.edge); l != this->on.end()) for (uint32_t id : l->second) {
		const RealTrain &t = rv::ItemOf(this->trains, id);
		if (!t.blocker) continue;
		Spot end = this->At(t, t.claim);
		if (end.edge->id == g.edge && end.forward == g.forward && std::abs(end.s - g.s) < LITTLE) return {false, t.blocker};
	}
	if (g.kind == SignalKind::Path || behind.empty()) return {false, 0};
	bool free = this->PieceFree(behind[0], 0, &who);
	if (free && (g.kind == SignalKind::Entrance || g.kind == SignalKind::Combined)) free = this->ExitFree(g, 0, 0);
	return {free, who};
}

/* ---------------------------------------------------------------- The way to a goal */

bool Railway::GoalOf(const RealTrain &t, int32_t order, const Scene &scene, Goal &goal) const
{
	goal.company = t.company;
	if (t.to_depot) { goal.what = Goal::AnyShed; return true; }
	const Order &o = rv::ItemOf(rv::ItemOf(this->lists, t.list).orders, order);
	(void)scene;
	goal.id = o.target; goal.berth = o.berth;
	switch (o.kind) {
		case OrderKind::Station: goal.what = o.pass ? Goal::Pass : Goal::Berths; return true;
		case OrderKind::Waypoint: goal.what = Goal::Point; return true;
		case OrderKind::Depot: goal.what = Goal::Shed; return true;
		case OrderKind::NearestDepot: goal.what = Goal::AnyShed; return true;
		default: return false;
	}
}

/** The cheapest way, in metres, with detours around trains that are in the way now. */
Railway::Route Railway::Find(const RealTrain &t, Part from, double start, const Goal &goal) const
{
	const Tracks &tr = *this->tracks;
	const Network &net = *tr.net;
	Route out;
	/* Where it can end: a cost for each place on an edge and direction. */
	struct End { double s; double extra; uint32_t id; };
	std::map<uint32_t, std::vector<End>> ends; // For each state.
	std::vector<Vec2> aims;
	auto state = [](Part p) { return p.edge * 2 + (p.forward ? 1u : 0u); };
	auto add = [&](Part p, double s, double extra, uint32_t id) { ends[state(p)].push_back({s, extra, id}); aims.push_back(net.GetEdge(p.edge)->path.At(s)); };
	if (goal.what == Goal::Berths || goal.what == Goal::Pass) {
		auto berth = [&](const Berth &b) {
			if (b.station != goal.id || b.kind != StopKind::Rail || !tr.Get(b.edge)) return;
			if (goal.what == Goal::Berths && !goal.berth && this->KeptFrom(b.id, t.list)) return;
			const double extra = goal.what == Goal::Berths && b.Length() + 0.5 < t.made.length ? 700 : 0;
			add({b.edge, true}, b.to, extra, b.id);
			add({b.edge, false}, b.from, extra, b.id);
		};
		if (this->seen) {
			if (auto b = this->seen->berths.find(goal.berth); goal.berth && b != this->seen->berths.end() && b->second.station == goal.id) berth(b->second);
			else for (auto &[id, b2] : this->seen->berths) berth(b2);
		}
	} else if (goal.what == Goal::Point) {
		if (auto w = tr.rails->waypoints.find(goal.id); w != tr.rails->waypoints.end()) { add({w->second.edge, true}, w->second.s, 0, goal.id); add({w->second.edge, false}, w->second.s, 0, goal.id); }
	} else for (auto &[id, d] : tr.rails->depots) {
		if (goal.what == Goal::Shed ? id != goal.id : d.company != goal.company) continue;
		const Node *n = net.GetNode(d.node);
		if (!n || n->edges.empty()) continue;
		const Edge &e = *net.GetEdge(n->edges[0]);
		const bool forward = e.b == d.node;
		add({e.id, forward}, forward ? e.Length() : 0, 0, id);
	}
	if (ends.empty()) return out;
	auto guess = [&](Vec2 p) { double best = 1e18; for (Vec2 a : aims) best = std::min(best, (a - p).Length()); return best * 0.999; };

	/* Each number belongs to one search, so that nothing has to be cleared. */
	struct Mark { uint32_t search = 0; double cost = 0; uint32_t before = 0; bool turned = false, done = false; };
	static thread_local std::vector<Mark> marks;
	static thread_local uint32_t search = 0;
	if (marks.size() < net.edges.size() * 2) marks.assign(net.edges.size() * 2, {});
	if (++search == 0) { marks.assign(marks.size(), {}); search = 1; }

	struct Open {
		double sum; uint32_t state; double cost; uint32_t end; // end: 0, or 1 + the place in ends.
		bool operator<(const Open &o) const { return this->sum != o.sum ? this->sum > o.sum : this->state != o.state ? this->state > o.state : this->end > o.end; }
	};
	std::priority_queue<Open> open;
	const uint8_t left = net.GetEdge(from.edge)->owner; // Who is no longer welcome may drive out.
	const uint32_t inside = tr.ShutAt(from, start); // Closed track: who is in it may drive out.
	auto cut = [&](Part p, double pos, double to) { return tr.Enters(p, pos, to, inside) || (p.forward ? tr.Closed(p, pos, to) : tr.Closed(p, to, pos)); };
	uint32_t before_end = 0; // The state in which it ended. 0 with first: at the start.
	auto look = [&](Part p, double pos, double cost, bool first) {
		const Edge &e = *net.GetEdge(p.edge);
		if (auto f = ends.find(state(p)); f != ends.end()) for (size_t i = 0; i < f->second.size(); i++) {
			const End &g = f->second[i];
			const double way = p.forward ? g.s - pos : pos - g.s;
			if (way < (first ? 0.5 : -LITTLE) || cut(p, pos, g.s)) continue;
			open.push({cost + way + g.extra, state(p) | (first ? 0x80000000u : 0u), cost + way + g.extra, uint32_t(i + 1)});
		}
		const double rest = p.forward ? e.Length() - pos : pos;
		if (cut(p, pos, p.forward ? e.Length() : 0)) return;
		cost += rest;
		auto reach = [&](Part n, double more, bool turned) {
			const uint32_t k = state(n);
			Mark &m = marks[k];
			if (m.search == search && m.cost <= cost + more) return;
			m = {search, cost + more, first ? 0 : state(p), turned, false};
			const Edge &o = *net.GetEdge(n.edge);
			open.push({cost + more + guess((n.forward ? o.line.front() : o.line.back())), k, cost + more, 0});
		};
		std::vector<Part> next = tr.After(p);
		for (Part n : next) {
			const Edge &track = *net.GetEdge(n.edge);
			if (!Carries(track.rail, t.made.needs) || (track.owner != left && !this->Welcome(track.owner, t.company))) continue;
			double more = 0;
			if (auto l = this->on.find(n.edge); l != this->on.end()) for (uint32_t id : l->second) if (id != t.id) {
				/* Behind another one it only waits. Opposite one that comes both would stand for ever. */
				const auto &way = rv::ItemOf(this->trains, id).way;
				more = std::max(more, std::find(way.begin(), way.end(), Part{n.edge, !n.forward}) != way.end() ? HEAD_ON_COST : TAKEN_COST);
			}
			reach(n, more, false);
		}
		if (!next.empty() || (first && rest < SIGNAL_GAP + 1)) return;
		/* The end of the track. It can go back from here when no switch lies below the train. */
		if (tr.DepotAt(tr.EndOf(p))) return;
		double needed = t.made.length + SIGNAL_GAP - e.Length();
		Part at = p;
		while (needed > 0) {
			std::vector<Part> back = tr.After({at.edge, !at.forward});
			if (back.size() != 1) return;
			at = {back[0].edge, !back[0].forward};
			needed -= net.GetEdge(at.edge)->Length();
			if (at == p) return;
		}
		if (!cut({p.edge, !p.forward}, p.forward ? e.Length() : 0, p.forward ? 0 : e.Length())) reach({p.edge, !p.forward}, TURN_COST, true);
	};
	look(from, start, 0, true);
	std::vector<uint32_t> back;
	bool ended = false;
	while (!open.empty() && !ended) {
		Open o = open.top();
		open.pop();
		const bool first = o.state & 0x80000000u;
		const uint32_t k = o.state & 0x7FFFFFFFu;
		if (o.end) {
			out.found = true; out.cost = o.cost; out.goal = ends[k][o.end - 1].id;
			if (!first) before_end = k;
			ended = true;
			break;
		}
		Mark &m = marks[k];
		if (m.done || o.cost > m.cost) continue;
		m.done = true;
		Part p{k / 2, (k & 1) != 0};
		look(p, p.forward ? 0 : net.GetEdge(p.edge)->Length(), o.cost, false);
	}
	if (!ended) return out;
	for (uint32_t k = before_end; k; k = marks[k].before) back.push_back(k);
	out.parts.push_back(from);
	for (size_t i = back.size(); i-- > 0;) {
		if (marks[back[i]].turned) { out.turns = true; break; }
		out.parts.push_back({back[i] / 2, (back[i] & 1) != 0});
	}
	return out;
}

/** The next piece of track that the train needs: up to a signal, its goal, or the end of the track. */
Railway::Ahead Railway::Look(const RealTrain &t, Part from, double start, const Scene &scene) const
{
	Ahead out;
	out.order = t.order;
	const OrderList *list = nullptr;
	if (auto l = this->lists.find(t.list); l != this->lists.end()) list = &l->second;
	Part at = from;
	double pos = start;
	for (int round = 0; round < 8; round++) {
		RealTrain::Trouble trouble;
		if (!t.to_depot && !this->Decide(t, out.order, scene, trouble)) return out;
		Goal goal;
		if (!this->GoalOf(t, out.order, scene, goal)) return out;
		Route route = this->Find(t, at, pos, goal);
		if (!route.found) {
			/* Beyond a waypoint nothing is known: stop there. */
			if (round > 0) { out.back = SIGNAL_GAP; return out; }
			return out;
		}
		if (round == 0) { out.found = true; out.cost = route.cost; }
		const bool calls = !t.to_depot && list && !list->orders.empty() && list->orders[out.order].calls;
		for (size_t i = 0; i < route.parts.size(); i++) {
			const Part p = route.parts[i];
			const Edge &e = *this->tracks->Get(p.edge);
			const bool last = i + 1 == route.parts.size();
			if (i > 0) { out.parts.push_back(p); pos = p.forward ? 0 : e.Length(); }
			double end = p.forward ? e.Length() : 0;
			const Berth *berth = nullptr;
			if (last && !route.turns) {
				if (goal.what == Goal::Berths || goal.what == Goal::Pass) { berth = &rv::ItemOf(this->seen->berths, route.goal); end = p.forward ? berth->to : berth->from; }
				if (goal.what == Goal::Point) end = rv::ItemOf(this->tracks->rails->waypoints, route.goal).s;
			}
			/* A station on the way where it stops too. */
			const Berth *call = nullptr;
			if (calls) if (auto l = this->berths_on.find(p.edge); l != this->berths_on.end()) for (const Berth *b : l->second) {
				if (b->kind != StopKind::Rail || b->station == t.visited || (goal.what <= Goal::Pass && b->station == goal.id) || rv::ItemOf(this->seen->owners, b->station) != t.company) continue;
				double e1 = p.forward ? b->to : b->from;
				if ((p.forward ? e1 - pos : pos - e1) < 0.5 || (p.forward ? e1 > end : e1 < end)) continue;
				if (!call || (p.forward ? e1 < (call->to) : e1 > (call->from))) call = b;
			}
			if (call) end = p.forward ? call->to : call->from;
			auto drive = [&](double to) { if (std::abs(to - pos) > 1e-9) out.track.push_back({p.edge, std::min(pos, to), std::max(pos, to), p.forward}); pos = to; };
			if (const Signal *g = this->tracks->NextSignal(p, pos); g && (p.forward ? g->s < end - LITTLE : g->s > end + LITTLE)) { drive(g->s); return out; }
			drive(end);
			at = p;
			if (call || (berth && goal.what == Goal::Berths)) {
				const Berth &b = call ? *call : *berth;
				out.aim = Aim::Berth; out.goal = b.id; out.calls_at = call ? b.station : 0;
				out.back = b.Length() - Stations::StopAt(b.Length(), t.made.length, call || !list ? 1 : list->orders[out.order].place);
				return out;
			}
		}
		if (route.turns) { out.aim = Aim::TrackEnd; out.back = SIGNAL_GAP; return out; }
		if (goal.what == Goal::Shed || goal.what == Goal::AnyShed) { out.aim = Aim::Depot; out.goal = route.goal; out.back = -(t.made.length + 0.5); return out; }
		/* A waypoint is behind it now. */
		out.order = (out.order + 1) % int(list->orders.size());
	}
	return out;
}

void Railway::Commit(RealTrain &t, const Ahead &step)
{
	this->Index(t, false);
	for (Part p : step.parts) t.way.push_back(p);
	double length = 0;
	for (const Stretch &s : step.track) length += s.to - s.from;
	t.claim += length;
	t.aim = step.aim; t.goal = step.goal; t.calls_at = step.calls_at;
	t.stop = step.aim == Aim::None ? -1 : std::max(t.claim - step.back, t.head);
	if (step.order != t.order) t.visited = 0;
	t.order = step.order;
	t.want.clear();
	t.blocker = 0; t.waiting_since = -1;
	t.may_turn = false; t.wish = Side::Choose;
	this->Index(t, true);
}

uint32_t Railway::Elder(const RealTrain &t, const std::vector<Stretch> &track, int64_t tick) const
{
	const RealTrain *first = nullptr;
	for (auto &[id, o] : this->trains) {
		if (id == t.id || (o.state != TrainState::Driving && o.state != TrainState::InDepot) || o.stopped || o.speed > 0 || o.want.empty() || o.waiting_since < 0 || tick - o.waiting_since < HOLD_TICKS) continue;
		if (o.waiting_since >= (first ? first->waiting_since : t.waiting_since < 0 ? INT64_MAX : t.waiting_since)) continue;
		/* Only while what holds it goes on by itself. Behind one that stands, or this one, nobody would gain. */
		if (auto b = this->trains.find(o.blocker); o.blocker && (o.blocker == t.id || b == this->trains.end() || b->second.speed == 0)) continue;
		bool same = false;
		for (const Stretch &a : track) {
			const std::vector<Foul> &fouls = this->tracks->FoulsOf(a.edge);
			for (const Stretch &b : o.want) same |= a.edge == b.edge || std::any_of(fouls.begin(), fouls.end(), [&](const Foul &f) { return f.other == b.edge && f.to > a.from && f.from < a.to && f.other_to > b.from && f.other_from < b.to; });
		}
		if (same) first = &o;
	}
	return first ? first->id : 0;
}

/** Out of the depot, past the switch, and back the other way. Else a depot that leads away from the first station sends each new train to the other end of the line. */
Railway::Ahead Railway::Shunt(const RealTrain &t, const Ahead &on, const Scene &scene) const
{
	Ahead out;
	Part at = t.way.front(), first{};
	double need = t.made.length + SIGNAL_GAP * 2;
	while (true) {
		const double length = this->tracks->net->GetEdge(at.edge)->Length(), way = first.edge ? std::min(length, need) : length;
		const double from = at.forward ? 0 : length, to = at.forward ? way : length - way;
		if (this->tracks->NextSignal(at, from) || this->tracks->Closed(at, from, to) || this->tracks->Enters(at, from, to, 0)) return out;
		out.track.push_back({at.edge, std::min(from, to), std::max(from, to), at.forward});
		out.cost += way;
		if (first.edge && (need -= way) < LITTLE) break;
		const std::vector<Part> next = this->tracks->After(at);
		if (next.empty() || out.parts.size() > 20) return out;
		at = next[0];
		const Edge &e = *this->tracks->net->GetEdge(at.edge);
		if (!Carries(e.rail, t.made.needs) || !this->Welcome(e.owner, t.company)) return out;
		out.parts.push_back(at);
		if (!first.edge && this->tracks->After({at.edge, !at.forward}).size() > 1) first = at; // Beyond the switch.
	}
	/* From just beyond the switch, where its last car stands then. */
	const double length = this->tracks->net->GetEdge(first.edge)->Length();
	if (length <= SIGNAL_GAP) return out;
	const Ahead home = this->Look(t, {first.edge, !first.forward}, first.forward ? SIGNAL_GAP : length - SIGNAL_GAP, scene);
	if (!home.found || (on.found && out.cost + TURN_COST + home.cost >= on.cost) || (home.aim != Aim::Berth && home.aim != Aim::None)) return out;
	out.found = true; out.clear = home.track; out.order = t.order; out.aim = Aim::TrackEnd; out.back = SIGNAL_GAP;
	return out;
}

/** Claims the next piece of track. False: not now. */
bool Railway::Extend(RealTrain &t, Scene &scene)
{
	const int64_t tick = scene.economy.clock.tick;
	const bool still = t.speed == 0 && t.head > 0;
	const bool early = still && t.claim - SIGNAL_GAP - t.head > 15; // With platform ahead it only decides whether to turn around.
	/* Only when something is free now, or from time to time, a new search. */
	if (!t.want.empty() && !t.force && tick - t.searched < SEARCH_TICKS) {
		t.blocker = this->Blocker(t, t.want, false, &t.block_x, &t.block_y);
		if (!t.blocker) t.blocker = this->Elder(t, t.want, tick);
		if (t.blocker) return false;
	}
	t.searched = tick;
	RealTrain::Trouble trouble = RealTrain::Trouble::None;
	int32_t order = t.order;
	t.want.clear();
	if (!t.to_depot && !this->Decide(t, order, scene, trouble)) { t.blocker = 0; this->Vex(t, trouble, scene); return false; }
	Spot end = this->At(t, t.claim);
	Ahead step = this->Look(t, {end.edge->id, end.forward}, end.s, scene);
	if (t.state == TrainState::InDepot && !t.to_depot) if (Ahead out = this->Shunt(t, step, scene); out.found) step = std::move(out);
	/* The depot for its service lies behind it: it goes on, and turns at a station. */
	if (!step.found && t.to_depot && !t.stay && !t.may_turn) {
		t.to_depot = false;
		if (this->Decide(t, order, scene, trouble)) step = this->Look(t, {end.edge->id, end.forward}, end.s, scene);
		t.to_depot = true;
	}
	/* Standing, it can also go back. */
	if (still && (t.may_turn || !step.found) && t.Tail() > -LITTLE) {
		Spot tail = this->At(t, t.Tail());
		Ahead back = this->Look(t, {tail.edge->id, !tail.forward}, tail.s, scene);
		if (back.found && ((!step.found && (!early || t.may_turn)) || (t.may_turn && t.wish == Side::Turn) || (t.may_turn && t.wish == Side::Choose && step.found && back.cost + TURN_COST < step.cost))) { this->Turn(t); return false; }
	}
	if (early) return false;
	if (!step.found) {
		if (t.to_depot && !t.stay) { t.to_depot = !still; return false; } // The service must wait, when it can't turn here either.
		if (t.waiting_since < 0) t.waiting_since = tick;
		t.blocker = 0;
		this->Vex(t, RealTrain::Trouble::NoWay, scene);
		return false;
	}
	this->Vex(t, RealTrain::Trouble::None, scene);
	std::vector<Stretch> track = step.track;
	track.insert(track.end(), step.clear.begin(), step.clear.end());
	t.blocker = this->Blocker(t, track, false, &t.block_x, &t.block_y);
	if (!t.blocker && !t.force) t.blocker = this->Elder(t, track, tick);
	if (t.blocker) {
		if (t.force && still && t.blocker != BRIDGE) {
			this->Commit(t, step);
			t.force = false; t.sight = true;
			return true;
		}
		t.want = std::move(track);
		if (t.waiting_since < 0) t.waiting_since = tick;
		return false;
	}
	this->Commit(t, step);
	t.force = false;
	if (t.head >= t.claim - 50) t.sight = false;
	return true;
}

void Railway::Forget(Unit &unit)
{
	RealTrain &t = static_cast<RealTrain &>(unit);
	if (t.state == TrainState::InDepot) { t.want.clear(); t.waiting_since = -1; return; }
	if (t.state == TrainState::AtStation || t.state == TrainState::Crashed) return;
	t.want.clear();
	t.waiting_since = -1; t.searched = -1000;
	if (t.aim == Aim::Depot && t.head > t.claim - 1) return; // Already in the door.
	t.aim = Aim::None; t.goal = 0; t.calls_at = 0;
	t.stop = -1;
}

/* ---------------------------------------------------------------- Turning around */

void Railway::Turn(RealTrain &t)
{
	t.state = TrainState::Turning;
	t.timer = TURN_TICKS + (t.made.cab ? TURN_ENGINE : TURN_CAR) * int(t.cars.size());
	t.may_turn = false; t.wish = Side::Choose;
	t.want.clear(); t.blocker = 0; t.waiting_since = -1; t.searched = -1000;
}

void Railway::Flip(RealTrain &t)
{
	this->Index(t, false);
	std::deque<Part> way;
	double at = 0, whole = 0;
	for (Part p : t.way) {
		if (at >= t.head - 1e-9 && !way.empty()) break;
		way.push_front({p.edge, !p.forward});
		at += this->tracks->net->GetEdge(p.edge)->Length();
	}
	whole = at;
	const double head = whole - t.Tail();
	t.way = way;
	t.head = t.claim = head;
	t.aim = Aim::None; t.goal = 0; t.calls_at = 0; t.stop = -1;
	/* Its claim ends inside its last part. */
	while (t.way.size() > 1) {
		const double last = this->tracks->net->GetEdge(t.way.back().edge)->Length();
		if (whole - last < head) break;
		t.way.pop_back(); whole -= last;
	}
	t.flipped = !t.flipped;
	this->Index(t, true);
	this->Release(t);
}

/** Whether the track behind a waiting train is free. @param depot It can only go to a depot there. */
bool Railway::CanBackOut(const RealTrain &t, const Scene &scene, bool &depot) const
{
	if (t.speed != 0 || t.Tail() < 0 || t.way.empty() || t.state != TrainState::Driving) return false;
	Spot tail = this->At(t, t.Tail());
	Ahead back = this->Look(t, {tail.edge->id, !tail.forward}, tail.s, scene);
	depot = !back.found;
	if (!back.found) {
		RealTrain sent = t;
		sent.to_depot = true;
		back = this->Look(sent, {tail.edge->id, !tail.forward}, tail.s, scene);
	}
	return back.found && !this->Blocker(t, back.track, true);
}

/* ---------------------------------------------------------------- Driving */

bool Railway::Leave(RealTrain &t, Scene &scene)
{
	auto d = this->rails->depots.find(t.depot);
	if (d == this->rails->depots.end()) return false;
	const Edge &e = *this->tracks->net->GetEdge(this->tracks->net->GetNode(d->second.node)->edges[0]);
	t.way = {{e.id, e.a == d->second.node}};
	t.head = 0; t.claim = 0; t.stop = -1; t.speed = 0; t.aim = Aim::None; t.flipped = false; t.may_turn = false; t.visited = 0;
	this->Index(t, true);
	if (this->Extend(t, scene)) { t.state = TrainState::Driving; t.left = scene.economy.clock.tick; return true; }
	this->Index(t, false);
	t.way.clear();
	return false;
}

void Railway::Drive(RealTrain &t, Scene &scene)
{
	const Ride &ride = RideOf(t.made.needs);
	const double end = t.aim == Aim::None ? t.claim - SIGNAL_GAP : t.stop;
	const double rest = end - t.head;
	const bool halt = t.stopped || t.state == TrainState::Broken || t.turn_after;
	if (t.speed == 0 && (halt || rest <= LITTLE)) {
		if (t.state == TrainState::Driving && t.turn_after && t.Tail() >= 0) { t.turn_after = false; this->Turn(t); return; }
		if (!halt && t.aim != Aim::None) this->Arrive(t, scene);
		return;
	}
	/* How fast it may go: its own limit, bends below and ahead of it, and where it must stop. */
	const int32_t most = scene.economy.settings[Setting::SlowWagons] ? t.made.kmh : t.made.engine_kmh;
	double allowed = most / 3.6;
	if (auto l = this->lists.find(t.list); l != this->lists.end() && t.order < int(l->second.orders.size()) && l->second.orders[t.order].most_kmh > 0) allowed = std::min(allowed, l->second.orders[t.order].most_kmh / 3.6);
	if (t.sight) {
		allowed = std::min(allowed, SIGHT_SPEED);
		/* The driver sees wagons on the same track. */
		for (const Stretch &s : this->Cover(t, t.head, t.head + SIGHT)) if (auto l = this->on.find(s.edge); l != this->on.end()) for (uint32_t id : l->second) {
			if (id == t.id) continue;
			const RealTrain &o = rv::ItemOf(this->trains, id);
			for (const Stretch &c : this->Cover(o, o.Tail(), o.head)) if (c.edge == s.edge && c.to > s.from && c.from < s.to) {
				double gap = s.forward ? c.from - s.from : s.to - c.to;
				/* The part that lies between, when the stretch does not begin at its head. */
				for (const Stretch &b : this->Cover(t, t.head, t.head + SIGHT)) { if (b.edge == s.edge && b.from == s.from) break; gap += b.to - b.from; }
				allowed = std::min(allowed, std::sqrt(2 * ride.braking * std::max(0.0, gap - 6)));
			}
		}
	}
	const double look = t.speed * t.speed / (2 * ride.braking) + 12;
	double at = 0;
	for (Part p : t.way) {
		const Edge &e = *this->tracks->net->GetEdge(p.edge);
		if (at > t.head + look) break;
		if (at + e.Length() > t.Tail()) {
			double s = 0;
			for (const Arc &a : e.path.arcs) {
				const double from = at + (p.forward ? s : e.Length() - s - a.length);
				s += a.length;
				if (a.curve == 0 || from + a.length < t.Tail() || from > t.head + look) continue;
				const double safe = std::sqrt(ride.bend / std::abs(a.curve)), ahead = from - t.head;
				allowed = std::min(allowed, ahead <= 0 ? safe : std::sqrt(safe * safe + 2 * ride.braking * ahead));
			}
			for (const Tracks::Slow &b : this->tracks->SlowOf(p.edge)) {
				const double from = at + (p.forward ? b.from : e.Length() - b.to), to = from + b.to - b.from;
				if (to < t.Tail() || from > t.head + look) continue;
				const double ahead = from - t.head;
				allowed = std::min(allowed, ahead <= 0 ? b.speed : std::sqrt(b.speed * b.speed + 2 * ride.braking * ahead));
			}
		}
		at += e.Length();
	}
	if (t.aim == Aim::Depot && rest < t.made.length + 60) allowed = std::min(allowed, std::max(DEPOT_SPEED, std::sqrt(DEPOT_SPEED * DEPOT_SPEED + 2 * ride.braking * std::max(0.0, rest - t.made.length))));
	if (t.Tail() < 0) allowed = std::min(allowed, DEPOT_SPEED);
	allowed = std::min(allowed, std::max(0.12, std::sqrt(2 * ride.braking * std::max(0.0, rest))));
	if (rest <= 0) allowed = 0;

	/* Pull against weight, air and hills. */
	Spot front = this->At(t, t.head), back = this->At(t, std::max(0.0, t.Tail()));
	t.climb = (front.edge->Z(front.s) - back.edge->Z(back.s)) / std::max(t.made.length, 1.0);
	const double mass = t.made.mass * this->weight / 100, v = t.speed;
	const double pull = std::min(t.made.pull * 1000.0, t.made.power * 1000 * DRIVE / std::max(v, 1.0));
	const double against = mass * 9.81 * (ride.rolling + t.climb * this->hills / 100) + AIR * v * v;
	const double gain = std::min((pull - against) / (mass * INERTIA), ride.quickest);
	if (halt) t.speed = std::max(0.0, v - ride.braking * DT);
	else if (v > allowed) t.speed = std::max(allowed, v - ride.braking * 1.3 * DT);
	else t.speed = std::clamp(v + gain * DT, std::min({CREEP, allowed, v + ride.quickest / 2 * DT}), allowed);
	if (v <= CREEP + 0.01 && gain <= 0 && allowed > CREEP && !halt) this->Vex(t, RealTrain::Trouble::Heavy, scene);
	else if (t.trouble == RealTrain::Trouble::Heavy) this->Vex(t, RealTrain::Trouble::None, scene);
	double move = t.speed * DT;
	if (move >= rest) { move = std::max(rest, 0.0); t.speed = 0; }
	t.head += move;
	t.travelled += t.flipped ? -move : move;
	this->LookOut(t, t.travelled - (t.flipped ? -move : move), t.travelled, scene);
	this->Release(t);
	if (t.sight) this->CheckCrash(t, scene);
}

void Railway::Arrive(RealTrain &t, Scene &scene)
{
	const Aim aim = t.aim;
	const uint32_t goal = t.goal, call = t.calls_at;
	t.aim = Aim::None; t.goal = 0; t.calls_at = 0; t.stop = -1;
	if (aim == Aim::TrackEnd) { t.may_turn = true; return; }
	if (aim == Aim::Depot) {
		this->Index(t, false);
		t.way.clear();
		t.head = t.claim = 0;
		t.state = TrainState::InDepot;
		t.depot = goal;
		t.timer = DEPOT_TICKS;
		t.flipped = false;
		this->InsideDepot(t, scene);
		return;
	}
	auto b = this->seen->berths.find(goal);
	const auto l = this->lists.find(t.list);
	const Order *o = l != this->lists.end() && t.order < int(l->second.orders.size()) ? &l->second.orders[t.order] : nullptr;
	if (b == this->seen->berths.end() || (!call && (!o || o->kind != OrderKind::Station || o->target != b->second.station))) return; // The plan has changed. It goes on.
	Caller &c = t.caller;
	c.vehicle = t.id; c.company = t.company; c.fleet = Fleet::Trains; c.line = t.list;
	c.stop = call ? -1 : this->StopOf(l->second, t.order);
	c.kmh = scene.economy.settings[Setting::SlowWagons] ? t.made.kmh : t.made.engine_kmh;
	if (!t.cars.empty()) c.ware = this->FirstWare() + t.cars[0].model;
	int32_t built = scene.economy.clock.day;
	for (const RailCar &car : t.cars) built = std::min(built, car.built);
	c.age = (scene.economy.clock.day - built) / 365;
	c.load = call ? Loading::Available : o->load; c.unload = call ? Unloading::Accepted : o->unload; c.refit = call ? NOTHING : o->refit; c.any = !call && o->any ? this->MayBring(t, t.order, scene) : 0;
	scene.stations.Begin(c, goal, this->PlaceHolds(t), t.holds, scene.economy);
	t.state = TrainState::AtStation;
	t.visited = b->second.station;
	if (call) t.calls_at = call; else this->CameTo(t, scene);
}

int32_t Railway::PlaceHolds(RealTrain &t) const
{
	int32_t whole = 0;
	for (const RailCar &car : t.cars) whole += TrainModels()[car.model].length;
	int32_t place = 0;
	size_t h = 0;
	for (size_t i = 0; i < t.cars.size(); i++) {
		const int32_t length = TrainModels()[t.cars[i].model].length;
		if (h < t.holds.size() && t.hold_car[h] == i) { t.holds[h].from = t.flipped ? whole - place - length : place; t.holds[h].to = t.holds[h].from + length; h++; }
		place += length;
	}
	return whole;
}

/** Changes the empty wagons that can carry what the order wants. The others keep what they have. */
void Railway::ChangeHere(RealTrain &t, Scene &scene)
{
	if (t.caller.any) {
		const bool any = this->ChangeAny(t, scene);
		this->PlaceHolds(t);
		scene.stations.Changed(t.caller, t.holds, any);
		return;
	}
	const Cargo kind = t.caller.refit;
	bool any = false, can = false, full = false;
	for (size_t i = 0; i < t.cars.size(); i++) {
		const TrainModel &m = TrainModels()[t.cars[i].model];
		if (m.room <= 0 || !m.Takes(kind)) continue;
		can = true;
		if (t.cars[i].kind == kind) continue;
		bool empty = true;
		for (size_t h = 0; h < t.holds.size(); h++) if (t.hold_car[h] == i) empty = t.holds[h].load.Amount() == 0;
		if (!empty) { full = true; continue; }
		Answer a;
		if (!this->ChangeFor(t, kind, int(i), scene, a, true)) { t.caller.why = a.message; break; }
		any = true;
	}
	if (!can) t.caller.why = std::string("No wagon of this train can carry ") + SpecOf(kind).name + ".";
	else if (full && t.caller.why.empty()) t.caller.why = "Some wagons are not empty, so they were not changed.";
	this->PlaceHolds(t);
	scene.stations.Changed(t.caller, t.holds, any);
}

void Railway::AtStation(RealTrain &t, Scene &scene)
{
	this->NoLonger(t);
	const bool ready = scene.stations.Handle(t.caller, t.holds, scene.economy);
	if (t.caller.phase == Caller::Phase::Changing) this->ChangeHere(t, scene);
	if (!ready) return;
	if (t.stopped || (!t.calls_at && !this->MayGo(t, scene))) return;
	const int64_t earned = t.caller.earned;
	scene.stations.Leave(t.caller, t.holds, scene.economy);
	t.earned += earned;
	t.Refresh();
	t.state = TrainState::Driving;
	t.may_turn = true;
	t.searched = -1000; t.waiting_since = -1;
	if (t.calls_at) { t.calls_at = 0; return; }
	t.left = scene.economy.clock.tick;
	auto l = this->lists.find(t.list);
	if (l != this->lists.end() && t.order < int(l->second.orders.size())) t.wish = l->second.orders[t.order].turn;
	const uint32_t here = t.visited;
	this->NextOrder(t);
	t.visited = here;
	if (this->Due(t, scene.economy) && !t.to_depot) {
		/* Its own idea, unless the orders take it there. */
		bool planned = false;
		for (const Order &o : l->second.orders) planned |= o.kind == OrderKind::Depot || o.kind == OrderKind::NearestDepot;
		if (!planned) {
			Goal goal;
			goal.what = Goal::AnyShed; goal.company = t.company;
			Spot e = this->At(t, t.claim), b = this->At(t, std::max(0.0, t.Tail()));
			Route a = this->Find(t, {e.edge->id, e.forward}, e.s, goal), c = this->Find(t, {b.edge->id, !b.forward}, b.s, goal);
			/* After a long time without any it goes to the nearest one, however far. */
			const double most = this->Due(t, scene.economy, LONG_DUE) ? 1e18 : DEPOT_DETOUR;
			if ((a.found && a.cost < most) || (c.found && c.cost < most)) { t.to_depot = true; t.stay = false; }
		}
	}
}

/* ---------------------------------------------------------------- Accidents and jams */

void Railway::CheckCrash(RealTrain &t, Scene &scene)
{
	if (scene.no_crashes) return;
	uint32_t hit = 0;
	for (const Stretch &s : this->Cover(t, t.Tail(), t.head)) {
		auto meets = [&](uint32_t edge, double from, double to) {
			auto l = this->on.find(edge);
			if (l == this->on.end()) return;
			for (uint32_t id : l->second) {
				if (id == t.id || hit) continue;
				const RealTrain &o = rv::ItemOf(this->trains, id);
				for (const Stretch &c : this->Cover(o, o.Tail(), o.head)) if (c.edge == edge && c.to > from + LITTLE && c.from < to - LITTLE) hit = id;
			}
		};
		meets(s.edge, s.from, s.to);
		for (const Foul &f : this->tracks->FoulsOf(s.edge)) if (f.to > s.from && f.from < s.to) meets(f.other, f.other_from, f.other_to);
	}
	if (hit) this->Crash(t, rv::ItemOf(this->trains, hit), scene);
}

void Railway::Crash(RealTrain &a, RealTrain &b, Scene &scene)
{
	if (a.state == TrainState::Crashed && b.state == TrainState::Crashed) return;
	Vec3 p = this->HeadOf(a);
	int32_t dead = 0;
	Wreck w;
	w.id = this->next++; w.tick = scene.economy.clock.tick; w.p = p; w.first = a.id; w.second = b.id;
	/* Against each other the speeds add up, behind each other they don't. */
	Spot sa = this->At(a, a.head), sb = this->At(b, b.head);
	Vec2 va = sa.edge->path.Direction(sa.s) * (sa.forward ? a.speed : -a.speed), vb = sb.edge->path.Direction(sb.s) * (sb.forward ? b.speed : -b.speed);
	w.speed = (va - vb).Length();
	w.vehicles = int32_t(a.cars.size() + b.cars.size());
	for (RealTrain *t : {&a, &b}) {
		if (t->state == TrainState::Crashed) continue;
		int32_t people = 2; // The driver and the fireman.
		for (const Hold &h : t->holds) people += h.load.Amount(Cargo::People);
		const uint32_t share = 20 + this->random.Below(50);
		dead += std::max<int32_t>(1, int32_t(people * share / 100));
		scene.stations.Vanish(t->caller, t->holds, scene.economy);
		t->state = TrainState::Crashed;
		t->timer = WRECK_TICKS;
		t->speed = 0; t->blocker = 0; t->want.clear(); t->waiting_since = -1;
		t->claim = std::max(t->head, 0.0);
		t->aim = Aim::None; t->stop = -1;
		t->Refresh();
		for (auto &[id, s] : scene.stations.all) if (s.company == t->company) { s.boost = GRIEF; s.boost_until = scene.economy.clock.tick + GRIEF_TICKS; }
	}
	w.dead = dead;
	this->wrecks.push_back(w);
	scene.economy.Tell(NewsKind::Accident, 2, 0, {}, int32_t(std::lround(p.x * 1000)), int32_t(std::lround(p.y * 1000)), a.name + " and " + b.name + " ran into each other.", a.name, a.company, dead);
}

void Railway::FindJams(Scene &scene)
{
	const int64_t tick = scene.economy.clock.tick;
	auto waits = [&](uint32_t id, bool leaves = false) -> uint32_t {
		auto t = this->trains.find(id);
		return t != this->trains.end() && (leaves || t->second.state == TrainState::Driving) && t->second.speed == 0 && t->second.blocker != id && t->second.waiting_since >= 0 && tick - t->second.waiting_since >= JAM_TICKS ? t->second.blocker : 0;
	};
	std::vector<Jam> now;
	std::map<uint32_t, uint32_t> seen_from;
	for (auto &[id, t] : this->trains) {
		uint32_t at = id;
		while (at && !seen_from.contains(at)) { seen_from[at] = id; at = waits(at); }
		if (!at || seen_from[at] != id) continue;
		Jam jam;
		for (uint32_t k = at;;) { jam.trains.push_back(k); k = waits(k); if (k == at) break; }
		std::rotate(jam.trains.begin(), std::min_element(jam.trains.begin(), jam.trains.end()), jam.trains.end());
		now.push_back(std::move(jam));
	}
	for (Jam &jam : now) {
		for (const Jam &old : this->jams) if (old.trains == jam.trains) { jam = old; break; }
		const bool fresh = jam.why.empty();
		int64_t since = 0;
		for (uint32_t id : jam.trains) since = std::max(since, rv::ItemOf(this->trains, id).waiting_since);
		const int64_t stands = tick - since;
		jam.turn = 0;
		for (uint32_t id : jam.trains) if (this->CanBackOut(rv::ItemOf(this->trains, id), scene, jam.depot)) { jam.turn = id; break; }
		if (!fresh && (stands < YEAR_TICKS || stands % YEAR_TICKS >= JAM_TICKS)) continue; // Each year once more: it never ends by itself, and holds up more and more trains.
		std::string names;
		for (size_t i = 0; i < jam.trains.size(); i++) names += (i == 0 ? "" : i + 1 == jam.trains.size() ? " and " : ", ") + rv::ItemOf(this->trains, jam.trains[i]).name;
		bool face = false;
		if (jam.trains.size() == 2) {
			const RealTrain &a = rv::ItemOf(this->trains, jam.trains[0]), &b = rv::ItemOf(this->trains, jam.trains[1]);
			face = this->At(a, a.head).forward != this->At(b, b.head).forward || a.way.back().edge != b.way.back().edge;
		}
		jam.why = names + " wait for each other. " + (face ? "They stand face to face, and there is no place to pass between them." : "Each one stands where another must go. Longer distances between the signals and the switches, or path signals before the switches, prevent this.");
		const RealTrain &first = rv::ItemOf(this->trains, jam.trains[0]);
		int behind = 0;
		for (auto &[id, t] : this->trains) {
			uint32_t at = id;
			auto in = [&] { return std::find(jam.trains.begin(), jam.trains.end(), at) != jam.trains.end(); };
			if (in()) continue;
			for (int k = 0; k < 200 && at && !in(); k++) at = waits(at, true); // Also one that cannot leave its platform.
			behind += at && in();
		}
		const int64_t years = stands / YEAR_TICKS;
		const std::string held = (years == 0 ? "" : years == 1 ? std::string(" This has gone on for a year.") : " This has gone on for " + std::to_string(years) + " years.")
			+ (behind == 0 ? "" : behind == 1 ? std::string(" One more train waits behind them.") : " " + std::to_string(behind) + " more trains wait behind them.");
		std::string way = jam.turn ? " " + rv::ItemOf(this->trains, jam.turn).name + (jam.depot ? " can go back to a depot." : " can turn around.") : "";
		scene.economy.Tell(NewsKind::TrainJam, 1, first.company, {}, int32_t(std::lround(first.block_x * 1000)), int32_t(std::lround(first.block_y * 1000)), jam.why + held + way, first.name, first.company, int32_t(first.id));
	}
	this->jams = std::move(now);
}

/* ---------------------------------------------------------------- One step */

void Railway::Knows(LayoutPtr now, bool waits)
{
	this->berths_on.clear();
	for (auto &[id, b] : now->berths) if (b.kind == StopKind::Rail) this->berths_on[b.edge].push_back(&b);
	this->seen = waits ? std::make_shared<const Layout>() : std::move(now);
}

void Railway::Watch(Scene &scene)
{
	const bool loaded = !this->seen;
	this->seen = scene.stations.Plan();
	this->berths_on.clear();
	for (auto &[id, b] : this->seen->berths) if (b.kind == StopKind::Rail) this->berths_on[b.edge].push_back(&b);
	if (!loaded) std::erase_if(this->kept, [&](auto &k) { return !this->seen->berths.contains(k.first); });
	if (loaded) return; // The trains know everything already.
	for (auto &[id, t] : this->trains) if (t.aim == Aim::Berth && !this->seen->berths.contains(t.goal)) this->Forget(t);
	this->SyncAll(scene);
}

void Railway::Step(Scene &scene)
{
	this->leaves = scene.leaves;
	this->weight = scene.economy.settings[Setting::TrainWeight];
	this->hills = scene.economy.settings[Setting::TrainHills];
	const int64_t tick = scene.economy.clock.tick;
	if (this->seen != scene.stations.Plan()) this->Watch(scene);
	if (int32_t y = DateOf(scene.economy.clock.day).year; y != this->year) { if (this->year) this->YearEnds(scene); this->year = y; }
	this->Makers(this->model_year, false, this->random, scene);
	std::vector<uint32_t> gone;
	for (auto &[id, t] : this->trains) {
		if ((tick + id * 7) % DAY_TICKS == 0) this->Day(t, scene);
		if (t.state == TrainState::Crashed && --t.timer <= 0) gone.push_back(id);
	}
	for (uint32_t id : gone) this->Remove(id, scene);
	std::erase_if(this->wrecks, [&](const Wreck &w) { return tick - w.tick > WRECK_TICKS; });

	/* Who needs more track. The one that has waited longest asks first. */
	std::vector<std::pair<int64_t, uint32_t>> ask;
	for (auto &[id, t] : this->trains) {
		if (t.state == TrainState::InDepot) {
			if (t.timer > 0) { t.timer--; continue; }
			if (t.stopped || !t.WhyNot().empty() || !this->MayGo(t, scene)) continue;
		} else if (t.state != TrainState::Driving || t.aim != Aim::None || t.stopped || t.turn_after) continue;
		/* One that may turn chooses while it stands: a few metres further it could only go on, all the way to the other end for a depot just behind it. */
		else if (!(t.may_turn && t.speed == 0) && t.claim - SIGNAL_GAP - t.head > t.speed * t.speed / (2 * RideOf(t.made.needs).braking) + t.speed * 1.5 + 15) continue;
		ask.push_back({t.waiting_since < 0 ? tick : t.waiting_since, id});
	}
	std::sort(ask.begin(), ask.end());
	for (auto [since, id] : ask) {
		RealTrain &t = rv::ItemOf(this->trains, id);
		if (t.state == TrainState::InDepot) this->Leave(t, scene);
		else if (t.aim == Aim::None && !this->Extend(t, scene) && this->turn_when_stuck && t.state == TrainState::Driving && t.speed == 0 && t.blocker && t.blocker != BRIDGE && tick - t.waiting_since > STUCK_TICKS && (tick + id) % SEARCH_TICKS == 0) {
			bool depot = false;
			if (this->CanBackOut(t, scene, depot)) { t.to_depot |= depot; this->Turn(t); }
		}
	}
	for (auto &[id, t] : this->trains) switch (t.state) {
		case TrainState::Driving: this->Drive(t, scene); break;
		case TrainState::AtStation: this->AtStation(t, scene); break;
		case TrainState::Turning: if (!t.stopped && --t.timer <= 0) { t.state = TrainState::Driving; this->Flip(t); } break;
		case TrainState::Broken: this->Drive(t, scene); if (t.speed == 0 && --t.timer <= 0) t.state = TrainState::Driving; break;
		default: break;
	}
	if (tick % JAM_TICKS == 0) this->FindJams(scene);
}

/* ---------------------------------------------------------------- When the tracks change */

void Railway::SetRails(NetworkPtr net, RailsPtr now, const std::map<uint32_t, std::vector<uint32_t>> &split, const std::map<uint32_t, MovedTo> &joined)
{
	auto next_tracks = std::make_shared<const Tracks>(std::move(net), now, this->tracks.get());
	this->rails = std::move(now);
	for (auto &[id, t] : this->trains) {
		std::deque<Part> way;
		double reached = -1; // Of a joined track, in the direction of the train.
		for (Part p : t.way) {
			if (auto j = joined.find(p.edge); j != joined.end()) {
				const Part q{j->second.edge, p.forward != j->second.turned};
				const double whole = next_tracks->net->GetEdge(q.edge)->Length(), begin = q.forward ? j->second.at : whole - j->second.at - j->second.length;
				if (reached < 0 || way.empty() || !(way.back() == q) || std::abs(begin - reached) > 0.01) {
					/* The way begins further back now, where the joined track begins. */
					if (way.empty()) { t.head += begin; t.claim += begin; if (t.stop >= 0) t.stop += begin; }
					way.push_back(q);
				}
				reached = begin + j->second.length;
				continue;
			}
			reached = -1;
			auto parts = split.find(p.edge);
			if (parts == split.end() || next_tracks->net->GetEdge(p.edge)) { way.push_back(p); continue; }
			if (p.forward) for (uint32_t e : parts->second) way.push_back({e, true});
			else for (size_t i = parts->second.size(); i-- > 0;) way.push_back({parts->second[i], false});
		}
		t.way = std::move(way);
		t.want.clear(); t.searched = -1000;
	}
	this->tracks = next_tracks;
	this->on.clear(); this->in.clear();
	for (auto &[id, t] : this->trains) {
		/* After a division the claim may end before the last part. */
		double whole = 0;
		size_t keep = 0;
		for (; keep < t.way.size(); keep++) { if (keep > 0 && whole >= t.claim - 1e-6 && whole >= t.head) break; whole += this->tracks->net->GetEdge(t.way[keep].edge)->Length(); }
		t.way.resize(keep);
		if (t.claim > whole) t.claim = whole;
		if (!t.way.empty()) { this->Index(t, true); this->Release(t); }
	}
}

bool Railway::Holds(uint32_t edge) const { return this->on.contains(edge); }
uint32_t Railway::Holder(uint32_t edge) const { auto h = this->on.find(edge); return h == this->on.end() || h->second.empty() ? 0 : h->second.front(); }
bool Railway::HoldsDepot(uint32_t depot) const
{
	for (auto &[id, t] : this->trains) if ((t.depot == depot && (t.state == TrainState::InDepot || t.Tail() < 0)) || (t.aim == Aim::Depot && t.goal == depot)) return true;
	return false;
}
Railway::Changed Railway::Changing(const std::vector<uint32_t> &edges, Rail to) const
{
	Changed out;
	const std::set<uint32_t> all(edges.begin(), edges.end());
	std::set<uint32_t> goals, sheds;
	if (this->seen) for (auto &[id, b] : this->seen->berths) if (b.kind == StopKind::Rail && all.contains(b.edge)) goals.insert(b.station);
	for (auto &[id, d] : this->rails->depots) if (const Node *n = this->tracks->net->GetNode(d.node); n && !n->edges.empty() && all.contains(n->edges[0])) sheds.insert(id);
	for (auto &[id, t] : this->trains) {
		if (t.cars.empty() || t.state == TrainState::Crashed || Carries(to, t.made.needs)) continue;
		if (t.state == TrainState::InDepot && sheds.contains(t.depot)) { out.shut.push_back(id); continue; }
		const auto l = this->lists.find(t.list);
		if (l != this->lists.end() && std::any_of(l->second.orders.begin(), l->second.orders.end(), [&](const Order &o) { return (o.kind == OrderKind::Station && goals.contains(o.target)) || (o.kind == OrderKind::Depot && sheds.contains(o.target)); })) out.lost.push_back(id);
	}
	return out;
}
/** "Heron 1, Heron 2 and 5 others." */
std::string Railway::Changed::Names(const std::vector<uint32_t> &trains, const Railway &railway) const
{
	std::string out;
	const size_t shown = trains.size() > 4 ? 3 : trains.size();
	for (size_t i = 0; i < shown; i++) out += (i == 0 ? "" : i + 1 == trains.size() ? " and " : ", ") + rv::ItemOf(railway.trains, trains[i]).name;
	return shown < trains.size() ? out + " and " + std::to_string(trains.size() - shown) + " others" : out;
}

std::string Railway::Danger(const RailsPtr &now) const
{
	/* Signals can always change: a train keeps what it has claimed, and claims nothing that another one holds. */
	for (auto &[id, d] : this->rails->depots) if (!now->depots.contains(id) && this->HoldsDepot(id)) return "There are trains in this depot, or on their way in or out. Sell them or send them away first.";
	return "";
}

/* ---------------------------------------------------------------- To look at */

bool Railway::Welcome(uint8_t owner, uint8_t company) const
{
	if (owner == 0 || owner == company) return true;
	auto h = this->habits.find(owner);
	return h != this->habits.end() && std::binary_search(h->second.guests.begin(), h->second.guests.end(), company);
}

/** The piece of the way of a train that another one wants too: from and to, as its head is counted. From is less than 0 when there is none. */
std::pair<double, double> Railway::Wanted(const RealTrain &o, const std::vector<Stretch> &want) const
{
	double from = -1, end = -1, at = 0;
	for (Part p : o.way) {
		const double length = this->tracks->net->GetEdge(p.edge)->Length();
		auto reach = [&](double a, double b) { if (from < 0) from = at + (p.forward ? a : length - b); end = std::max(end, at + (p.forward ? b : length - a)); };
		for (const Stretch &s : want) {
			if (s.edge == p.edge) reach(s.from, s.to);
			for (const Foul &f : this->tracks->FoulsOf(s.edge)) if (f.other == p.edge && f.to > s.from && f.from < s.to) reach(f.other_from, f.other_to);
		}
		at += length;
	}
	return {from, end};
}

int Railway::FreeIn(const RealTrain &t, const Scene &scene, int depth) const
{
	auto found = this->trains.find(t.blocker);
	if (found == this->trains.end() || found->first == t.id || depth > 6) return -1;
	const RealTrain &o = found->second;
	if (o.state == TrainState::Crashed) return o.timer / 20;
	if (o.way.empty() || o.stopped || o.turn_after || (o.speed < 1 && (o.trouble == RealTrain::Trouble::NoWay || o.trouble == RealTrain::Trouble::NoOrders || o.trouble == RealTrain::Trouble::Endless))) return -1;
	/* The last place on its way that the waiting train wants too. Behind a block signal it is all that it has claimed. */
	double end = this->Wanted(o, t.want).second;
	if (end < 0) end = o.claim;
	double wait = o.state == TrainState::Broken || o.state == TrainState::Turning ? o.timer / 20.0 : 0;
	/* What a stop at a platform takes. Nobody knows when a train is full. */
	auto stop = [&]() -> double {
		auto l = this->lists.find(o.list);
		if (o.calls_at || l == this->lists.end() || o.order >= int(l->second.orders.size())) return STOP_GUESS;
		const Order &order = l->second.orders[o.order];
		if (order.load == Loading::FullAll || order.load == Loading::FullAny) return -1;
		return order.stand > 0 ? order.stand / 20.0 : STOP_GUESS;
	};
	if (o.state == TrainState::AtStation) {
		const double whole = stop();
		if (whole < 0) return -1;
		wait += std::max(3.0, whole - double(scene.economy.clock.tick - o.caller.since) / 20);
	} else if (o.aim == Aim::TrackEnd && o.stop < end + o.made.length) return -1;
	else if (o.aim == Aim::Berth && o.stop < end + o.made.length - 1) {
		const double whole = stop();
		if (whole < 0) return -1;
		wait += whole;
	}
	if (o.blocker && o.speed < 1) {
		const int more = this->FreeIn(o, scene, depth + 1);
		if (more < 0) return -1;
		wait += more;
	}
	const double speed = std::max(o.speed, o.made.kmh / 3.6 * 0.6);
	return int(wait + std::max(0.0, end - o.Tail()) / std::max(speed, 1.0)) + 1;
}

std::string Railway::StatusOf(const RealTrain &t, const Scene &scene) const
{
	const int64_t tick = scene.economy.clock.tick;
	const std::string goal = this->GoalText(t, scene);
	const int kmh = int(std::lround(t.speed * 3.6));
	if (t.state == TrainState::Crashed) return "Wrecked.";
	if (t.state == TrainState::Broken) return "Broken down.";
	if (t.state == TrainState::AtStation) return this->AtStopText(t, scene);
	if (t.state == TrainState::InDepot) {
		if (std::string why = t.WhyNot(); !why.empty()) return why;
		if (t.stopped) return "Stopped in a depot.";
		if (t.timer > 0) return "Being serviced.";
	}
	if (t.state == TrainState::Turning) return "Turning around.";
	if (t.stopped) return t.speed > 0 ? "Stopping." : "Stopped.";
	/* For a moment that is so each time before it turns around at the end of a line. */
	if (t.trouble == RealTrain::Trouble::NoWay && tick - t.trouble_since >= STATUS_TICKS) return "No way to " + goal + (this->rails->shuts.empty() ? "." : ". Some track is closed.");
	if (t.trouble == RealTrain::Trouble::NoOrders) return "No orders.";
	if (t.trouble == RealTrain::Trouble::Endless) return "Its orders never arrive anywhere.";
	if (t.speed == 0 && t.waiting_since >= 0) {
		const int seconds = int((tick - t.waiting_since) / 20);
		if (t.blocker == t.id) return Text("Waiting for %d seconds, because its own wagons are in the way.", seconds);
		if (auto o = this->trains.find(t.blocker); o != this->trains.end()) {
			const int free = this->FreeIn(t, scene);
			return Text("Waiting for a free path for %d seconds, held by %s.", seconds, o->second.name.c_str()) + (free < 0 ? "" : Text(" Probably free in %d seconds.", (free / 5 + 1) * 5));
		}
		if (t.blocker == BRIDGE) return "Waiting for a bridge that is open for a ship.";
		return "Waiting for a free path.";
	}
	if (t.trouble == RealTrain::Trouble::Heavy) return Text("Too heavy for this hill: %d tonnes, %d km/h.", int(t.made.mass / 1000), kmh);
	if (t.sight) return Text("Past a red signal, slowly, %d km/h.", kmh);
	return Text("On the way to %s, %d km/h.", goal.c_str(), kmh);
}

std::string Railway::QueueText(const RealTrain &t) const
{
	auto o = this->trains.find(t.blocker);
	if (t.speed > 0 || t.waiting_since < 0 || o == this->trains.end()) return "";
	/* A queue has one reason, at its front. */
	const RealTrain *last = &t, *front = &o->second;
	for (int k = 0; k < 50 && front->speed < 1 && front->waiting_since >= 0; k++) {
		auto next = this->trains.find(front->blocker);
		if (next == this->trains.end() || next->second.id == t.id || next->second.id == front->id) break;
		last = front;
		front = &next->second;
	}
	std::string text = last == &t ? "" : "The queue begins behind " + front->name + ".";
	/* It took the path through a junction long before it needs it. */
	const double met = this->Wanted(*front, last->want).first, far = met - front->head;
	if (front->speed > 1 && far > 400) text += (text.empty() ? "" : " ") + Text("%s is still %.1f km away. Another signal closer to the junction lets others go first.", front->name.c_str(), far / 1000);
	/* Without signals all the track that hangs together takes one train, also where the two never meet. */
	if (met < 0 && !last->want.empty() && !front->way.empty()) text += (text.empty() ? "" : " ") + Text("%s is not in the way itself, but no signal stands between the two. A signal there lets both drive.", front->name.c_str());
	return text;
}

std::string Railway::HoldText(const RealTrain &t, const Scene &scene) const
{
	const int64_t tick = scene.economy.clock.tick;
	auto waits = [&](const RealTrain &one) { return one.state == TrainState::Driving && one.speed == 0 && one.waiting_since >= 0 && tick - one.waiting_since >= HOLD_TICKS; };
	auto before = [&](const RealTrain &one) -> const RealTrain * {
		auto o = one.blocker == one.id ? this->trains.end() : this->trains.find(one.blocker);
		return o == this->trains.end() || !waits(o->second) ? nullptr : &o->second;
	};
	/* Only the front of a queue: a place to pass behind it helps nobody. */
	if (!waits(t) || t.blocker == t.id || before(t)) return "";
	std::string names;
	int count = 0;
	for (auto &[id, other] : this->trains) {
		if (id == t.id || other.company != t.company || !waits(other)) continue;
		const RealTrain *front = &other;
		for (int k = 0; k < 50 && front != &t; k++) if (!(front = before(*front))) break;
		if (front != &t || this->GoalText(other, scene) == this->GoalText(t, scene)) continue;
		if (++count <= 3) names += (count == 1 ? "" : ", ") + other.name;
	}
	if (!count) return "";
	if (count > 3) names += Text(" and %d more", count - 3);
	return "While it waits, it holds up trains to other places: " + names + ". A loop here, before the branch, lets them pass. Where many trains cross, a bridge for one of the tracks is better.";
}

bool Railway::Pose(const RealTrain &t, int car, double behind, Vec3 &front, Vec3 &back) const
{
	if (t.way.empty()) return false;
	double before = 0;
	for (int i = 0; i < int(t.cars.size()); i++) if (t.flipped ? i > car : i < car) before += TrainModels()[t.cars[i].model].length / 10.0;
	const TrainModel &m = TrainModels()[t.cars[car].model];
	const double middle = t.head - behind - before - m.length / 20.0, pivot = m.pivot / 10.0;
	double whole = 0;
	for (Part p : t.way) whole += this->tracks->net->GetEdge(p.edge)->Length();
	/* Before the start or behind the end of its way lies a depot. A little less than a step only comes from drawing between two steps. */
	if (middle - pivot < -4 || middle + pivot > whole + 4) return false;
	auto at = [&](double s) {
		Spot spot = this->At(t, s);
		Vec3 p = spot.edge->At(spot.s);
		const double over = s < 0 ? s : s > whole ? s - whole : 0;
		Vec2 d = spot.edge->path.Direction(spot.s) * (spot.forward ? over : -over);
		return Vec3{p.x + d.x, p.y + d.y, p.z + RAIL_TOP};
	};
	front = at(middle + pivot);
	back = at(middle - pivot);
	if (this->Turned(t, car)) std::swap(front, back);
	return true;
}

Railway::Front Railway::Where(const RealTrain &t) const
{
	if (t.way.empty()) return {};
	Spot s = this->At(t, t.head);
	return {s.edge->id, s.s, s.forward};
}

Vec3 Railway::HeadOf(const RealTrain &t) const
{
	if (t.way.empty()) { auto d = this->rails->depots.find(t.depot); return d == this->rails->depots.end() ? Vec3{} : d->second.p; }
	Spot s = this->At(t, t.head);
	return s.edge->At(s.s);
}

bool Railway::Claimed(uint32_t edge, double from, double to) const
{
	if (auto l = this->on.find(edge); l != this->on.end()) for (uint32_t id : l->second) for (const Stretch &c : this->ClaimOf(rv::ItemOf(this->trains, id))) if (c.edge == edge && c.from < to && c.to > from) return true;
	return false;
}

bool Railway::Coming(uint32_t edge, double s, double seconds) const
{
	auto l = this->on.find(edge);
	if (l == this->on.end()) return false;
	for (uint32_t id : l->second) {
		const RealTrain &t = rv::ItemOf(this->trains, id);
		for (const Stretch &c : this->Cover(t, t.Tail() - 3, std::min(t.claim, t.head + 6 + t.speed * seconds))) if (c.edge == edge && s >= c.from && s <= c.to) return true;
	}
	return false;
}

/* ---------------------------------------------------------------- Saving */

uint64_t Railway::Digest() const { Hasher h; h(*this); return h.hash; }
std::vector<uint8_t> Railway::Save() const { Saver s; s(*this); return Sealed(std::move(s)); }

bool Railway::Healthy() const
{
	const Network &net = *this->tracks->net;
	auto track = [&](uint32_t id) { const Edge *e = net.GetEdge(id); return e && e->kind == Kind::Track; };
	if (!FitsOn(*this->rails, net)) return false;
	for (auto &[id, x] : this->rails->signals) if (x.id != id) return false;
	for (auto &[id, w] : this->rails->waypoints) if (w.id != id) return false;
	for (auto &[id, d] : this->rails->depots) if (d.id != id) return false;
	for (auto &[id, l] : this->lists) if (l.id != id) return false;
	for (auto &[id, t] : this->trains) {
		if (t.id != id || t.cars.empty() || !this->lists.contains(t.list) || t.holds.size() != t.hold_car.size()) return false;
		for (const RailCar &c : t.cars) if (c.model >= TrainModels().size()) return false;
		for (uint32_t c : t.hold_car) if (c >= t.cars.size()) return false;
		for (Part p : t.way) if (!track(p.edge)) return false;
		for (const Stretch &s : t.want) if (!track(s.edge)) return false;
		if (t.way.empty() != (t.state == TrainState::InDepot)) return false;
		if (const int n = int(rv::ItemOf(this->lists, t.list).orders.size()); t.order < 0 || (n ? t.order >= n : t.order != 0)) return false;
	}
	return true;
}

bool Railway::Loaded(NetworkPtr net)
{
	this->tracks = std::make_shared<const Tracks>(std::move(net), this->rails, nullptr);
	this->on.clear(); this->in.clear(); this->seen = nullptr;
	if (!this->Healthy()) return false;
	for (auto &[id, t] : this->trains) { t.Refresh(); if (!t.way.empty()) this->Index(t, true); }
	return true;
}

bool Railway::Restore(const std::vector<uint8_t> &bytes, NetworkPtr net)
{
	std::vector<uint8_t> inside;
	if (!Unseal(bytes, inside)) return false;
	Railway copy(0);
	Loader l(inside);
	l(copy);
	if (!l.Good() || !l.AtEnd()) return false;
	if (!copy.Loaded(std::move(net))) return false;
	*this = std::move(copy);
	return true;
}

} // namespace rv
