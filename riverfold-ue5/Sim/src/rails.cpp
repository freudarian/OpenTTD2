// Riverfold: signals, depots and waypoints, and the pieces of track between signals.
#include "rv/rails.h"
#include "rv/hinder.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <cstdio>
#include <numeric>
#include <set>

namespace rv {

using namespace tune;

/* ---------------------------------------------------------------- What follows from the network */

/** Places where two tracks lie too close together, from both rows of points. */
static void FindFouls(const Edge &e, const Edge &o, std::vector<Foul> &out)
{
	/* Points of the other one in squares, because both can be kilometres long. */
	constexpr double CELL = 16;
	auto key = [&](double x, double y) { return int64_t(std::floor(x / CELL)) * 1000003 + int64_t(std::floor(y / CELL)); };
	double x0 = 1e18, y0 = 1e18, x1 = -1e18, y1 = -1e18;
	for (Vec2 p : o.line) { x0 = std::min(x0, p.x); y0 = std::min(y0, p.y); x1 = std::max(x1, p.x); y1 = std::max(y1, p.y); }
	std::map<int64_t, std::vector<uint32_t>> cells;
	bool filled = false;
	const double es = e.Spacing(), os = o.Spacing();
	Foul now{0, 0, o.id, 0, 0};
	bool open = false;
	auto close = [&] {
		if (!open) return;
		open = false;
		/* A point can lie half a step from the real end of the zone, and a little more for safety. */
		now.from = std::max(0.0, now.from - 2.5); now.to = std::min(e.Length(), now.to + 2.5);
		now.other_from = std::max(0.0, now.other_from - 2.5); now.other_to = std::min(o.Length(), now.other_to + 2.5);
		out.push_back(now);
	};
	const double reach = TOUCH + 0.2;
	for (size_t i = 0; i < e.line.size(); i++) {
		Vec2 p = e.line[i];
		if (p.x < x0 - reach || p.x > x1 + reach || p.y < y0 - reach || p.y > y1 + reach) { close(); continue; }
		if (!filled) { filled = true; for (size_t k = 0; k < o.line.size(); k++) cells[key(o.line[k].x, o.line[k].y)].push_back(uint32_t(k)); }
		double lo = 1e18, hi = -1;
		for (int dx = -1; dx <= 1; dx++) for (int dy = -1; dy <= 1; dy++) {
			auto c = cells.find(key(p.x + dx * CELL, p.y + dy * CELL));
			if (c == cells.end()) continue;
			for (uint32_t k : c->second) {
				Vec2 d = o.line[k] - p;
				/* The distance to the line, not to its points. */
				Vec2 way = (k + 1 < o.line.size() ? o.line[k + 1] - o.line[k] : o.line[k] - o.line[k - 1]).Unit();
				if (std::abs(d.Dot(way)) > os * 0.6 + 0.01 || std::abs(d.Cross(way)) > TOUCH || std::abs(o.z[k] - e.z[i]) > OVER) continue;
				lo = std::min(lo, k * os); hi = std::max(hi, k * os);
			}
		}
		if (hi < 0) { close(); continue; }
		/* The same place on the other track must follow, or it is another meeting. */
		if (open && (lo > now.other_to + 12 || hi < now.other_from - 12)) close();
		if (!open) { open = true; now = {i * es, i * es, o.id, lo, hi}; }
		now.to = i * es; now.other_from = std::min(now.other_from, lo); now.other_to = std::max(now.other_to, hi);
	}
	close();
}

/** One of them goes on from the end of the other: trains drive from one to the other there, and touch nothing. */
static bool GoesOn(const Edge &e, const Edge &o, const Foul &f)
{
	for (uint32_t n : {e.a, e.b}) {
		if (n != o.a && n != o.b) continue;
		bool here = n == e.a ? f.from < 0.01 : f.to > e.Length() - 0.01, there = n == o.a ? f.other_from < 0.01 : f.other_to > o.Length() - 0.01;
		if (here && there && e.Away(n).Dot(o.Away(n)) < 0) return true;
	}
	return false;
}

Tracks::Tracks(NetworkPtr now, RailsPtr on_it, const Tracks *before) : net(std::move(now)), rails(std::move(on_it))
{
	/* A change of roads only: nothing of the tracks is different. */
	if (before && before->rails == this->rails) {
		bool other = false;
		this->net->edges.Differences(before->net->edges, [&](size_t id) { other |= this->Get(uint32_t(id)) || before->Get(uint32_t(id)); });
		if (!other) { this->found = before->found; return; }
	}
	const size_t count = this->net->edges.size();
	const auto made = std::make_shared<Follows>();
	this->found = made;
	auto on = [&](uint32_t id) -> OnEdge & { return made->on[made->PlaceOf(id)]; };
	auto same = [&](uint32_t id) { return before && id < count && id < before->net->edges.size() && before->net->edges[id] == this->net->edges[id]; };
	/* Most of a large world is roads, and most tracks are as they were. */
	made->place.resize(count);
	for (uint32_t id = 1; id < count; id++) if (same(id) ? before->found->PlaceOf(id) != 0 : this->Get(id) != nullptr) { made->ids.push_back(id); made->place[id] = uint32_t(made->ids.size()); }
	made->on.resize(made->ids.size() + 1);
	/* Places where tracks touch. Only pairs with a new track take work. */
	std::vector<std::shared_ptr<std::vector<Foul>>> fresh(count);
	auto mine = [&](uint32_t id) -> std::vector<Foul> & {
		if (!fresh[id]) {
			fresh[id] = std::make_shared<std::vector<Foul>>();
			if (same(id) && before->On(id).fouls) for (const Foul &f : *before->On(id).fouls) if (same(f.other)) fresh[id]->push_back(f);
		}
		return *fresh[id];
	};
	/* After an undo there are fewer than before: what touched the ones at the end must forget them too. */
	for (uint32_t id = 1; id < std::max(count, before ? before->net->edges.size() : 0); id++) {
		if (same(id)) continue;
		/* Whatever touched the old one must forget it. */
		if (before && before->On(id).fouls) for (const Foul &f : *before->On(id).fouls) if (this->Get(f.other)) mine(f.other);
		const Edge *e = this->Get(id);
		if (!e) continue;
		double x0 = 1e18, y0 = 1e18, x1 = -1e18, y1 = -1e18;
		for (Vec2 p : e->line) { x0 = std::min(x0, p.x); y0 = std::min(y0, p.y); x1 = std::max(x1, p.x); y1 = std::max(y1, p.y); }
		for (uint32_t other : this->net->Near(x0 - 5, y0 - 5, x1 + 5, y1 + 5)) {
			if (other == id || !this->Get(other) || (other < id && !same(other))) continue; // Two new ones meet once.
			const Edge &o = *this->Get(other);
			std::vector<Foul> found;
			/* Always from the lower number to the higher one, so that a loaded game finds exactly the same. */
			const Edge &low = id < other ? *e : o, &high = id < other ? o : *e;
			FindFouls(low, high, found);
			for (const Foul &f : found) {
				if (GoesOn(low, high, f)) continue;
				mine(low.id).push_back(f);
				mine(high.id).push_back({f.other_from, f.other_to, low.id, f.from, f.to});
			}
		}
	}
	for (uint32_t id : made->ids) {
		if (fresh[id]) {
			std::sort(fresh[id]->begin(), fresh[id]->end(), [](const Foul &a, const Foul &b) { return a.other != b.other ? a.other < b.other : a.from != b.from ? a.from < b.from : a.other_from < b.other_from; });
			on(id).fouls = fresh[id];
		} else if (same(id)) on(id).fouls = before->On(id).fouls;
	}

	for (uint32_t id : made->ids) if (const Edge *e = this->Get(id); e->rail > Rail::Electric) if (const int32_t kmh = SpecOf(e->rail).kmh) on(id).slow.push_back({0, e->Length(), kmh / 3.6});
	for (uint32_t id : made->ids) if (const Edge *e = this->Get(id); e->bridge_kind != BridgeKind::Auto) {
		std::vector<Slow> &slow = on(id).slow;
		const size_t first = slow.size(); // That of the track itself stays apart.
		const double step = e->Spacing();
		for (size_t i = 0; i < e->bridge.size(); i++) {
			if (e->bridge[i] != uint8_t(Bed::Bridge)) continue;
			const double from = std::max(0.0, (double(i) - 0.5) * step), to = std::min(e->Length(), (double(i) + 0.5) * step);
			if (slow.size() > first && slow.back().to > from - 0.01) slow.back().to = to; else slow.push_back({from, to, SpecOf(e->bridge_kind).speed / 3.6});
		}
	}

	/* Signals divide the track into pieces, and switches join them. */
	for (auto &[id, s] : this->rails->signals) if (this->Get(s.edge)) on(s.edge).signals.push_back(&s);
	for (auto &[id, x] : this->rails->shuts) if (this->Get(x.edge)) on(x.edge).shuts.push_back(&x);
	for (auto &[id, d] : this->rails->depots) made->depot_at[d.node] = id;
	std::vector<int> parent;
	SafeFunction<int(int)> root = [&](int p) { while (parent[p] != p) p = parent[p] = parent[parent[p]]; return p; };
	for (uint32_t id : made->ids) {
		OnEdge &o = on(id);
		std::sort(o.signals.begin(), o.signals.end(), [](const Signal *a, const Signal *b) { return a->s != b->s ? a->s < b->s : a->id < b->id; });
		for (const Signal *s : o.signals) if (o.cuts.empty() || s->s > o.cuts.back()) o.cuts.push_back(s->s);
		for (size_t i = 0; i <= o.cuts.size(); i++) { o.pieces.push_back(int(parent.size())); parent.push_back(int(parent.size())); }
	}
	std::vector<int> first(this->net->nodes.size(), -1); // Of the pieces that end at each node.
	for (uint32_t id : made->ids) {
		const Edge &e = *this->Get(id);
		for (int end = 0; end < 2; end++) {
			const int p = end ? on(id).pieces.back() : on(id).pieces.front();
			int &f = first[end ? e.b : e.a];
			if (f < 0) f = p; else { const int x = root(p), y = root(f); parent[std::max(x, y)] = std::min(x, y); }
		}
	}

	std::vector<int> number(parent.size(), -1);
	int pieces = 0;
	for (OnEdge &o : made->on) for (int &p : o.pieces) { int r = root(p); if (number[r] < 0) number[r] = pieces++; p = number[r]; }
	made->by_path.assign(pieces, 0);
	for (auto &[id, s] : this->rails->signals) {
		if (s.kind != SignalKind::Path || !this->Get(s.edge)) continue;
		const OnEdge &o = on(s.edge);
		size_t i = std::lower_bound(o.cuts.begin(), o.cuts.end(), s.s) - o.cuts.begin();
		made->by_path[o.pieces[s.forward ? i + 1 : i]] = 1;
	}
}

std::vector<Part> Tracks::After(Part p) const
{
	std::vector<Part> out;
	const Edge &e = *this->net->GetEdge(p.edge);
	const uint32_t node = this->EndOf(p);
	const Vec2 way = (p.forward ? e.path.Direction(e.Length()) : e.path.Direction(0) * -1);
	for (uint32_t id : this->net->GetNode(node)->edges) {
		const Edge *n = this->Get(id);
		if (!n || id == p.edge) continue;
		if (n->a == node && n->path.Direction(0).Dot(way) > SMOOTH) out.push_back({id, true});
		if (n->b == node && n->path.Direction(n->Length()).Dot(way) < -SMOOTH) out.push_back({id, false});
	}
	std::sort(out.begin(), out.end(), [](Part a, Part b) { return a.edge != b.edge ? a.edge < b.edge : a.forward > b.forward; });
	return out;
}

const std::vector<Foul> &Tracks::FoulsOf(uint32_t edge) const { static const std::vector<Foul> none; return this->On(edge).fouls ? *this->On(edge).fouls : none; }
const std::vector<const Signal *> &Tracks::SignalsOf(uint32_t edge) const { return this->On(edge).signals; }

constexpr double SAME = 0.001; ///< Metres.

const Signal *Tracks::NextSignal(Part p, double s) const
{
	const auto &all = this->SignalsOf(p.edge);
	if (p.forward) { for (const Signal *x : all) if (x->forward && x->s > s + SAME) return x; }
	else for (auto x = all.rbegin(); x != all.rend(); ++x) if (!(*x)->forward && (*x)->s < s - SAME) return *x;
	return nullptr;
}
const Signal *Tracks::SignalAt(Part p, double s) const
{
	for (const Signal *x : this->SignalsOf(p.edge)) if (x->forward == p.forward && std::abs(x->s - s) <= SAME) return x;
	return nullptr;
}
bool Tracks::Closed(Part p, double from, double to) const
{
	for (const Signal *x : this->SignalsOf(p.edge)) if (x->one_way && x->forward != p.forward && x->s > from + SAME && x->s < to - SAME) return true;
	return false;
}

uint32_t Tracks::ShutAt(Part p, double s) const
{
	for (const Shut *x : this->On(p.edge).shuts) if (p.forward ? s > x->from + SAME && s < x->to + SAME : s < x->to - SAME && s > x->from - SAME) return x->row;
	return 0;
}
bool Tracks::Enters(Part p, double from, double to, uint32_t row) const
{
	for (const Shut *x : this->On(p.edge).shuts) if (x->row != row && (p.forward ? from < x->from + SAME && to > x->from + SAME : from > x->to - SAME && to < x->to - SAME)) return true;
	return false;
}

int Tracks::PieceAt(uint32_t edge, double s) const
{
	const OnEdge &o = this->On(edge);
	return o.pieces[std::upper_bound(o.cuts.begin(), o.cuts.end(), s + SAME) - o.cuts.begin()];
}
void Tracks::PiecesOf(const Stretch &t, std::vector<int> &out) const
{
	const OnEdge &o = this->On(t.edge);
	if (t.to - t.from <= 2 * SAME) return;
	size_t lo = std::upper_bound(o.cuts.begin(), o.cuts.end(), t.from + SAME) - o.cuts.begin(), hi = std::lower_bound(o.cuts.begin(), o.cuts.end(), t.to - SAME) - o.cuts.begin();
	auto add = [&](int p) { if (std::find(out.begin(), out.end(), p) == out.end()) out.push_back(p); };
	if (t.forward) for (size_t i = lo; i <= hi; i++) add(o.pieces[i]);
	else for (size_t i = hi + 1; i-- > lo;) add(o.pieces[i]);
}

bool Tracks::Fouled(uint32_t edge, double s) const
{
	for (const Foul &f : this->FoulsOf(edge)) if (s > f.from && s < f.to) return true;
	return false;
}

double Tracks::RoomBehind(Part p, double s) const
{
	double gone = 0;
	for (int k = 0; k < 40 && gone < 1000; k++) {
		const Edge &e = *this->Get(p.edge);
		double best = 1e18;
		for (const Foul &f : this->FoulsOf(p.edge)) {
			if (p.forward ? f.from >= s : f.to <= s) best = std::min(best, p.forward ? f.from - s : s - f.to);
		}
		if (best < 1e17) return gone + best;
		gone += p.forward ? e.Length() - s : s;
		std::vector<Part> next = this->After(p);
		if (next.size() != 1) return next.empty() ? 1e9 : gone;
		p = next[0];
		s = p.forward ? 0 : this->Get(p.edge)->Length();
	}
	return 1e9;
}

/* ---------------------------------------------------------------- Planning */

namespace {

struct RailBuilder {
	const Place &place;
	const Tracks &tracks;
	const Layout &stations;
	uint8_t company;
	const RailDraft &draft;
	const Surroundings *around;
	double longest;
	RailPlan plan;
	std::shared_ptr<Rails> now;
	Reds reds{false};

	bool Fail(Vec3 where, const std::string &text) { if (this->plan.problem.empty()) { this->plan.problem = text; this->plan.where = where; } return false; }
	Vec2 A() const { return {this->draft.ax / 1000.0, this->draft.ay / 1000.0}; }
	Vec2 B() const { return {this->draft.bx / 1000.0, this->draft.by / 1000.0}; }

	bool Mine(const Edge &e) const { return e.owner == 0 || e.owner == this->company; }
	/** Why no signal can stand here. Null when it can. */
	const char *NoSignal(uint32_t edge, double s) const
	{
		const Edge &e = *this->tracks.Get(edge);
		if (!this->Mine(e)) return "This track belongs to another company.";
		if (s < 3 || s > e.Length() - 3) return "Too close to the end of the track, or to a switch.";
		if (this->tracks.Fouled(edge, s)) return "Too close to a switch or crossing: a waiting train would block the other track.";
		for (double c : e.crossings) if (std::abs(c - s) < 9) return "Too close to a level crossing.";
		for (auto &[id, b] : this->stations.berths) if (b.kind == StopKind::Rail && b.edge == edge && s > b.from + 2 && s < b.to - 2) return "Not beside a platform. Put it at the end of it.";
		return nullptr;
	}
	/** Signals close to a place. */
	std::vector<uint32_t> SignalsNear(uint32_t edge, double s, double reach) const
	{
		std::vector<uint32_t> out;
		double best = 1e18;
		for (auto &[id, x] : this->now->signals) if (x.edge == edge) best = std::min(best, std::abs(x.s - s));
		if (best > reach) return out;
		for (auto &[id, x] : this->now->signals) if (x.edge == edge && std::abs(std::abs(x.s - s) - best) < 0.01) out.push_back(id);
		return out;
	}
	uint32_t Put(uint32_t edge, double s, bool forward, bool one_way)
	{
		Signal x;
		x.id = this->now->next++; x.company = this->company; x.kind = this->draft.kind; x.look = this->draft.look; x.edge = edge; x.s = s; x.forward = forward; x.one_way = one_way;
		this->now->signals[x.id] = x;
		this->plan.fresh.push_back(x.id);
		this->plan.cost += SIGNAL_PRICE;
		return x.id;
	}

	/** Changes a signal that is there. Going on clicking gives: the other direction, one-way, one-way for the other direction, both directions. */
	bool Cycle(const std::vector<uint32_t> &ids)
	{
		Signal &x = rv::ItemOf(this->now->signals, ids[0]);
		const Vec3 p = this->tracks.Get(x.edge)->At(x.s);
		for (uint32_t id : ids) if (rv::ItemOf(this->now->signals, id).company != this->company) return this->Fail(p, "This signal belongs to another company.");
		this->plan.cost += SIGNAL_PRICE / 5;
		if (x.kind != this->draft.kind || x.look != this->draft.look) {
			for (uint32_t id : ids) { Signal &y = rv::ItemOf(this->now->signals, id); y.kind = this->draft.kind; y.look = this->draft.look; this->plan.fresh.push_back(id); }
			return true;
		}
		if (ids.size() > 1) { // Back to the first form.
			for (uint32_t id : ids) if (!rv::ItemOf(this->now->signals, id).forward) this->now->signals.erase(id);
			for (uint32_t id : ids) if (auto y = this->now->signals.find(id); y != this->now->signals.end()) { y->second.one_way = false; this->plan.fresh.push_back(id); }
			return true;
		}
		this->plan.fresh.push_back(x.id);
		if (x.forward && !x.one_way) { x.forward = false; return true; }
		if (!x.forward && !x.one_way) { x.forward = true; x.one_way = true; return true; }
		if (x.forward) { x.forward = false; return true; }
		x.one_way = false;
		const uint32_t edge = x.edge;
		const double s = x.s;
		this->plan.cost += SIGNAL_PRICE;
		this->Put(edge, s, true, false);
		return true;
	}

	/** The shortest way over tracks from one place to another. */
	bool Between(Hit a, Hit b, std::vector<Stretch> &out) const
	{
		struct Open { double cost; uint32_t state; bool operator<(const Open &o) const { return this->cost != o.cost ? this->cost < o.cost : this->state < o.state; } };
		auto state = [](Part p) { return p.edge * 2 + (p.forward ? 1 : 0); };
		std::set<Open> open;
		std::map<uint32_t, std::pair<double, uint32_t>> best;
		const double la = this->tracks.Get(a.edge)->Length();
		if (a.edge == b.edge) { out.push_back({a.edge, std::min(a.s, b.s), std::max(a.s, b.s), b.s >= a.s}); return true; }
		for (bool f : {true, false}) { Part p{a.edge, f}; double cost = f ? la - a.s : a.s; best[state(p)] = {cost, 0}; open.insert({cost, state(p)}); }
		while (!open.empty()) {
			Open o = *open.begin();
			open.erase(open.begin());
			Part p{o.state / 2, (o.state & 1) != 0};
			if (o.cost > 20000) return false;
			if (p.edge == b.edge) {
				std::vector<Part> way;
				for (uint32_t s = o.state; s; s = rv::ItemOf(best, s).second) way.push_back({s / 2, (s & 1) != 0});
				std::reverse(way.begin(), way.end());
				for (size_t i = 0; i < way.size(); i++) {
					const double length = this->tracks.Get(way[i].edge)->Length();
					Stretch t{way[i].edge, 0, length, way[i].forward};
					if (i == 0) (t.forward ? t.from : t.to) = a.s;
					if (i + 1 == way.size()) (t.forward ? t.to : t.from) = b.s;
					out.push_back(t);
				}
				return true;
			}
			const std::vector<Part> next = this->tracks.After(p);
			/* Of two ways that are about as long the one straight on, so that it does not change over to a track beside it. */
			auto turn = [&](Part n) { const Path &y = this->tracks.Get(n.edge)->path; const double near_by = std::min(40.0, y.length); const Vec2 from = y.At(n.forward ? 0 : y.length); return std::abs(y.Direction(n.forward ? 0 : y.length).Cross(y.At(n.forward ? near_by : y.length - near_by) - from)); };
			double straight = 1e18;
			for (Part n : next) straight = std::min(straight, turn(n));
			for (Part n : next) {
				double cost = o.cost + this->tracks.Get(n.edge)->Length() + (turn(n) > straight ? 60 : 0);
				auto f = best.find(state(n));
				if (f != best.end() && f->second.first <= cost) continue;
				if (f != best.end()) open.erase({f->second.first, state(n)});
				best[state(n)] = {cost, o.state};
				open.insert({cost, state(n)});
			}
		}
		return false;
	}

	/** Over a platform, close to the end where these trains leave, that end is meant. Often it lies on the next piece of track. */
	void ToPlatformEnd(Hit &a, bool &forward) const
	{
		for (auto &[id, b] : this->stations.berths) {
			if (b.kind != StopKind::Rail || b.edge != a.edge || a.s <= b.from + 2 || a.s >= b.to - 2 || (forward ? b.to - a.s : a.s - b.from) > 60) continue;
			const double length = this->tracks.Get(a.edge)->Length();
			if ((forward ? length - b.to : b.from) > 4) { a.s = forward ? b.to + 1 : b.from - 1; return; }
			const std::vector<Part> next = this->tracks.After({a.edge, forward});
			if (next.size() != 1) return;
			forward = next[0].forward;
			a = {next[0].edge, forward ? 4 : this->tracks.Get(next[0].edge)->Length() - 4, a.distance};
			return;
		}
	}

	/** Short track between two switches, with a choice at both ends: trains to and from a branch need it in the other direction too. */
	bool BothWays(uint32_t edge) const
	{
		double length = -this->tracks.Get(edge)->Length();
		for (bool forward : {true, false}) {
			Part p{edge, forward};
			for (int k = 0;; k++) {
				length += this->tracks.Get(p.edge)->Length();
				const std::vector<Part> next = this->tracks.After(p);
				if (next.size() > 1) break;
				if (next.empty() || k > 40 || length > 500) return false;
				p = next[0];
			}
		}
		return length <= 500;
	}

	bool Signals()
	{
		Hit a = this->tracks.net->Nearest(this->A(), 6, Kind::Track);
		if (!a.edge) return this->Fail({this->A().x, this->A().y, 0}, "Put a signal beside a track.");
		const Edge &e = *this->tracks.Get(a.edge);
		const Vec3 p = e.At(a.s);
		if (!this->Mine(e)) return this->Fail(p, "This track belongs to another company.");
		/* The mouse is on the right side of the trains that it is for. Left() is that side on the screen, see Vec2. */
		bool forward = e.path.Direction(a.s).Cross(this->A() - p.XY()) >= 0;
		if (!this->draft.drag && !this->draft.fill) {
			this->ToPlatformEnd(a, forward);
			if (std::vector<uint32_t> old = this->SignalsNear(a.edge, a.s, 8); !old.empty()) return this->Cycle(old);
			if (const char *why = this->NoSignal(a.edge, a.s)) return this->Fail(p, why);
			this->Put(a.edge, a.s, forward, this->draft.one_way && !this->draft.both);
			if (this->draft.both) this->Put(a.edge, a.s, !forward, false);
			return true;
		}
		std::vector<Stretch> way;
		if (this->draft.fill) {
			Part at{a.edge, forward};
			double from = a.s;
			for (int k = 0; k < 200; k++) {
				double length = this->tracks.Get(at.edge)->Length();
				way.push_back(at.forward ? Stretch{at.edge, from, length, true} : Stretch{at.edge, 0, from, false});
				auto next = this->tracks.After(at);
				/* A second track that joins here is a switch too, although this train sees only one way on. */
				if (next.size() != 1 || this->tracks.net->GetNode(this->tracks.EndOf(at))->edges.size() > 2) break;
				at = next[0];
				from = at.forward ? 0 : this->tracks.Get(at.edge)->Length();
				if (at.edge == a.edge) break;
			}
		} else {
			Hit b = this->tracks.net->Nearest(this->B(), 40, Kind::Track);
			if (!b.edge || !this->Between(a, b, way)) return this->Fail({this->B().x, this->B().y, 0}, "No track leads from there to here.");
		}
		const double every = std::clamp<double>(this->draft.every, 20, 2000);
		double to_next = 0;
		for (const Stretch &t : way) {
			double at = to_next;
			const double length = t.to - t.from;
			const bool one_way = this->draft.one_way && !this->draft.both && !this->BothWays(t.edge);
			while (at <= length) {
				double s = t.forward ? t.from + at : t.to - at;
				std::vector<uint32_t> old = this->SignalsNear(t.edge, s, std::min(every * 0.45, 40.0));
				if (!old.empty()) {
					for (uint32_t id : old) {
						Signal &x = rv::ItemOf(this->now->signals, id);
						if (x.company != this->company) continue;
						if (x.kind != this->draft.kind || x.look != this->draft.look) { x.kind = this->draft.kind; x.look = this->draft.look; this->plan.cost += SIGNAL_PRICE / 5; this->plan.fresh.push_back(id); }
					}
					at += every;
				} else if (this->NoSignal(t.edge, s)) {
					at += 4; // As soon as there is room again.
				} else {
					this->Put(t.edge, s, t.forward, one_way);
					if (this->draft.both) this->Put(t.edge, s, !t.forward, false);
					at += every;
				}
			}
			to_next = at - length;
		}
		if (this->plan.fresh.empty()) return this->Fail(p, "There is no room for signals here, or they are there already.");
		return true;
	}

	/** A place on a track, seen by who drives away from a junction. */
	struct Exit {
		Part p;
		double s = 0;
		bool free = false;      ///< A signal can stand here. Not: a platform begins here.
		double room = 0;        ///< Metres from here to the next switch or crossing.
	};
	/** So many metres further away. */
	std::pair<Vec2, Vec2> Further(Part p, double s, double ahead, bool *platform = nullptr) const
	{
		for (int k = 0;; k++) {
			const Edge &e = *this->tracks.Get(p.edge);
			if (platform) *platform |= HoldsStop(this->stations, p.edge);
			const double left = p.forward ? e.Length() - s : s;
			const std::vector<Part> next = this->tracks.After(p);
			if (ahead <= left || next.size() != 1 || k > 40) {
				s = std::clamp(p.forward ? s + ahead : s - ahead, 0.0, e.Length());
				return {e.path.At(s), e.path.Direction(s) * (p.forward ? 1 : -1)};
			}
			ahead -= left;
			p = next[0];
			s = p.forward ? 0 : this->tracks.Get(p.edge)->Length();
		}
	}
	/** From all switches and crossings around this one, away to where a whole train can wait. */
	std::vector<Exit> ExitsOf(uint32_t edge, double middle) const
	{
		const double fits = this->longest > 0 ? std::max(this->longest, 60.0) : 160; // Without a train yet: an engine and seven wagons.
		std::vector<Exit> out;
		std::vector<std::pair<Part, double>> open{{{edge, true}, middle}, {{edge, false}, middle}};
		std::set<std::pair<uint32_t, bool>> begun{{edge, true}, {edge, false}};
		std::set<std::pair<uint32_t, double>> zones;
		for (size_t i = 0; i < open.size() && i < 200; i++) {
			auto [p, s] = open[i];
			const Edge &e = *this->tracks.Get(p.edge);
			auto ahead = [&](double at) { return p.forward ? at - s : s - at; };
			/* The first place without a switch near it, or where a platform begins. */
			double best = 1e18;
			bool place = false;
			std::vector<const Berth *> platforms;
			for (auto &[id, b] : this->stations.berths) if (b.kind == StopKind::Rail && b.edge == p.edge) platforms.push_back(&b);
			const double end = p.forward ? e.Length() : 0;
			for (double d = 0; d <= ahead(end) && best > 1e17; d += 2) {
				const double at = p.forward ? s + d : s - d;
				for (const Berth *b : platforms) if (at > b->from && at < b->to) best = d;
				if (best > 1e17 && !this->tracks.Fouled(p.edge, at) && !this->NoSignal(p.edge, at) && this->tracks.RoomBehind(p, at) >= fits) { best = d; place = true; }
			}
			/* The other tracks that it touches on the way there. */
			for (const Foul &f : this->tracks.FoulsOf(p.edge)) if (ahead(p.forward ? f.to : f.from) > 0 && ahead(p.forward ? f.from : f.to) < best && zones.insert({f.other, f.other_from}).second) {
				for (bool forward : {true, false}) open.push_back({{f.other, forward}, (f.other_from + f.other_to) / 2});
			}
			if (best < 1e17) {
				const double at = p.forward ? s + best : s - best;
				if (std::none_of(out.begin(), out.end(), [&](const Exit &x) { return x.p == p && std::abs(x.s - at) < 5; })) out.push_back({p, at, place, this->tracks.RoomBehind(p, at)});
			} else for (const Part &n : this->tracks.After(p)) if (begun.insert({n.edge, n.forward}).second) open.push_back({n, n.forward ? 0 : this->tracks.Get(n.edge)->Length()});
		}
		return out;
	}

	/** Trains wait before the switches of a junction, and never on them. A single track gets no signal, because a train that waits there meets the one that wants to leave, unless it is the only one at a line with two directions. */
	bool Junction()
	{
		const Vec2 mouse = this->A();
		const Vec3 here{mouse.x, mouse.y, 0};
		double best = 60, middle = 0;
		uint32_t edge = 0;
		for (uint32_t id : this->tracks.net->Near(mouse.x - best, mouse.y - best, mouse.x + best, mouse.y + best)) if (const Edge *e = this->tracks.Get(id)) for (const Foul &f : this->tracks.FoulsOf(id)) {
			const double at = (f.from + f.to) / 2, off = (e->path.At(at) - mouse).Length();
			if (off < best) { best = off; edge = id; middle = at; }
		}
		if (!edge) return this->Fail(here, "Click on a switch, or where tracks cross.");
		const std::vector<Exit> exits = this->ExitsOf(edge, middle);
		const Exit *single = nullptr;
		bool pairs = true, directions = false; // All others are two tracks beside each other, and some have a direction.
		for (const Exit &x : exits) {
			if (!x.free) { pairs = false; continue; } // The end of a platform is a place to wait too.
			/* Tracks that go along with this one, here and further on: how far to the left of it. */
			bool platform = false;
			auto along = [&](double ahead) {
				const auto [q, out_there] = this->Further(x.p, x.s, ahead, &platform);
				std::vector<double> found;
				for (uint32_t id : this->tracks.net->Near(q.x - 20, q.y - 20, q.x + 20, q.y + 20)) if (const Edge *o = this->tracks.Get(id); o && this->Mine(*o)) {
					double off = 20, left = 0;
					for (size_t k = 0; k < o->line.size(); k++) if (const Vec2 r = o->line[k] - q; r.Length() < off && std::abs(o->path.Direction(double(k) * o->Spacing()).Dot(out_there)) > 0.9) { off = r.Length(); left = out_there.Cross(r); }
					if (std::abs(left) < 3) continue; // This one itself, or how it goes on.
					found.push_back(left);
					platform |= HoldsStop(this->stations, id);
				}
				return found;
			};
			const double look = std::min(300.0, x.room * 0.7);
			std::vector<double> beside = along(look / 2);
			if (std::vector<double> later = along(look); later.size() < beside.size()) beside = later;
			/* What stands there already, and the direction that it leaves. */
			bool in = false, out = false, one_way = false;
			Part p = x.p;
			double s = x.s, gone = 0;
			for (int k = 0; k < 40 && gone < std::min(x.room, 1000.0); k++) {
				const double length = this->tracks.Get(p.edge)->Length();
				for (const Signal *y : this->tracks.SignalsOf(p.edge)) if (const double ahead = gone + (p.forward ? y->s - s : s - y->s); ahead > -20 && ahead < x.room) {
					const bool away = y->forward == p.forward;
					one_way |= away && y->one_way;
					if (ahead < 100) (away ? out : in) = true;
				}
				gone += p.forward ? length - s : s;
				const std::vector<Part> next = this->tracks.After(p);
				if (next.size() != 1) break;
				p = next[0];
				s = p.forward ? 0 : this->tracks.Get(p.edge)->Length();
			}
			directions |= one_way;
			if (beside.empty()) { this->plan.single++; if (!in) single = &x; continue; }
			pairs &= !platform;
			if (in || one_way) continue;
			/* Of two tracks beside each other each gets its own direction, and trains keep right. */
			const bool own = this->draft.one_way && !out && beside.size() == 1 && !platform && !this->BothWays(x.p.edge);
			directions |= own;
			if (!own || beside[0] > 0) this->Put(x.p.edge, x.s, !x.p.forward, own);
		}
		/* A branch of a line with two tracks: who waits there leaves on the track of its own direction, and meets nobody. */
		if (single && this->plan.single == 1 && pairs && directions) { this->Put(single->p.edge, single->s, !single->p.forward, false); this->plan.single = 0; }
		if (this->plan.fresh.empty()) return this->Fail(here, this->plan.single ? "No signal is missing here. A single track gets none: two trains that wait at them would meet." : "No signal is missing here.");
		return true;
	}

	bool PutDepot()
	{
		const Network &net = *this->tracks.net;
		Hit h = net.Nearest(this->A(), 30, Kind::Track);
		const Vec3 mouse{this->A().x, this->A().y, 0};
		if (!h.edge) return this->Fail(mouse, "Draw a track first. A depot stands at the end of a track.");
		const Edge &e = *this->tracks.Get(h.edge);
		if (!this->Mine(e)) return this->Fail(e.At(h.s), "This track belongs to another company.");
		uint32_t node = 0;
		double best = 45;
		for (uint32_t n : {e.a, e.b}) if (net.GetNode(n)->edges.size() == 1) if (double d = (net.GetNode(n)->p.XY() - this->A()).Length(); d < best) { best = d; node = n; }
		if (!node) return this->Fail(e.At(h.s), "A depot stands at the end of a track.");
		if (this->tracks.DepotAt(node)) return this->Fail(net.GetNode(node)->p, "There is a depot here already.");
		Depot d;
		d.id = this->now->next++; d.company = this->company; d.node = node; d.p = net.GetNode(node)->p; d.in = e.Away(node) * -1;
		this->plan.outline = Outline::Of(d.p.XY() + d.in * (SHED / 2), d.in * -1, SHED_HALF * 2, SHED, d.p.z);
		for (auto &[id, b] : this->stations.berths) if (b.edge == e.id && (node == e.a ? b.from < 5 : b.to > e.Length() - 5)) return this->Fail(d.p, "There is a platform here. A depot needs a piece of track of its own.");
		if (std::abs(e.Slope(node == e.a ? 0 : e.Length() - 0.01)) > 0.02) return this->Fail(d.p, "The track is too steep for a depot.");
		bool good = true;
		for (double at = 0; at <= SHED; at += SHED / 8) {
			Vec2 p = d.p.XY() + d.in * at;
			Vec3 q{p.x, p.y, d.p.z};
			double ground = this->place.Height(p);
			auto red = [&](const std::string &why, Hindrance::Why kind) { good = this->Fail(q, why); return this->reds.Spot(q, d.in, SHED / 8, SHED_HALF * 2, kind); };
			if (this->place.Wet(p)) if (!red("There is water where the depot would stand.", Hindrance::Why::Water)) return false;
			if (std::abs(ground + RulesOf(Kind::Track).drop - d.p.z) > STATION_CUT) if (!red("The ground is too high or too low here for a depot.", Hindrance::Why::Steep)) return false;
			for (uint32_t id : net.Near(p.x - 12, p.y - 12, p.x + 12, p.y + 12)) {
				if (id == e.id && at < 12) continue;
				const Edge &o = *net.GetEdge(id);
				for (size_t i = 0; i < o.line.size(); i++) if (const Vec2 l = o.line[i]; (l - p).Length() < SHED_HALF + RulesOf(o).side && !(id == e.id && (l - d.p.XY()).Length() < 12)) if (good = this->Fail(q, o.kind == Kind::Road ? "There is a road where the depot would stand." : o.kind == Kind::Canal ? "There is a canal where the depot would stand." : "There is a track where the depot would stand."); !this->reds.Line(o, i)) return false;
			}
			for (const House &house : this->place.houses) if (std::abs(house.p.x - p.x) < 40 && (house.p.XY() - p).Length() < SHED_HALF + 7 * house.size) if (good = this->Fail(q, "There is a house where the depot would stand."); !this->reds.House(house)) return false;
			if (OnPlatform(this->stations, p, SHED_HALF)) if (!red("There is a platform where the depot would stand.", Hindrance::Why::Station)) return false;
			if (OnDepot(*this->now, p, 2.2)) if (!red("There is another depot here.", Hindrance::Why::Station)) return false;
			if (this->around && this->around->ForeignLand(p, SHED_HALF)) if (!red("This land belongs to another company.", Hindrance::Why::Foreign)) return false;
			if (this->around) if (const char *what = this->around->InTheWay({p.x, p.y, d.p.z}, SHED_HALF)) if (good = this->Fail(q, std::string(what) + " is in the way of the depot."); !this->reds.Thing(*this->around, q, SHED_HALF, d.in, SHED / 8, SHED_HALF * 2)) return false;
		}
		if (!good) return false;
		d.name = this->NameFor(d.p.XY(), "Depot");
		this->now->depots[d.id] = d;
		this->plan.fresh = {d.id};
		this->plan.cost = DEPOT_PRICE;
		this->plan.pads = PadsOf(d);
		return true;
	}

	std::string NameFor(Vec2 p, const char *what) const
	{
		const TownSpot *near = nullptr;
		double best = 1e18;
		for (const TownSpot &t : this->place.towns) if (double d = (t.centre - p).Length(); d < best) { best = d; near = &t; }
		std::string base = near ? near->name + " " + what : what, name = base;
		auto used = [&] {
			for (auto &[id, d] : this->now->depots) if (d.name == name) return true;
			for (auto &[id, w] : this->now->waypoints) if (w.name == name) return true;
			return false;
		};
		for (int n = 2; used(); n++) name = base + " " + std::to_string(n);
		return name;
	}

	/** The track that the player means: from a to b, or the whole edge. */
	bool Meant(std::vector<Stretch> &way)
	{
		const Vec3 mouse{this->A().x, this->A().y, 0};
		Hit a = this->tracks.net->Nearest(this->A(), 8, Kind::Track);
		if (!a.edge) return this->Fail(mouse, "There is no track here.");
		if (this->draft.drag) {
			Hit b = this->tracks.net->Nearest(this->B(), 40, Kind::Track);
			if (!b.edge || !this->Between(a, b, way)) return this->Fail(mouse, "No track leads from there to here.");
		} else way = {{a.edge, 0, this->tracks.Get(a.edge)->Length(), true}};
		for (const Stretch &t : way) if (!this->Mine(*this->tracks.Get(t.edge))) return this->Fail(this->tracks.Get(t.edge)->At(t.from), "This track belongs to another company.");
		std::erase_if(way, [](const Stretch &t) { return t.to - t.from < 1; });
		return !way.empty() || this->Fail(mouse, "This is too short.");
	}
	bool Close()
	{
		std::vector<Stretch> way;
		if (!this->Meant(way)) return false;
		std::set<uint32_t> joined; // Rows that become one with this one.
		const uint32_t row = this->now->next;
		bool news = false;
		for (const Stretch &t : way) {
			Shut x;
			x.id = this->now->next++; x.company = this->company; x.row = row; x.edge = t.edge; x.from = t.from; x.to = t.to;
			bool covered = false;
			for (auto &[id, o] : this->now->shuts) {
				if (o.edge != x.edge || o.to < t.from - 1 || o.from > t.to + 1) continue;
				if (o.company != this->company) return this->Fail(this->tracks.Get(t.edge)->At(t.from), o.company ? "Another company has closed this track." : "Something stands on this track.");
				covered |= o.from <= t.from + 0.5 && o.to >= t.to - 0.5;
				x.from = std::min(x.from, o.from); x.to = std::max(x.to, o.to);
				joined.insert(o.row);
			}
			news |= !covered;
			std::erase_if(this->now->shuts, [&](auto &o) { return o.second.edge == x.edge && o.second.to >= x.from && o.second.from <= x.to; });
			this->now->shuts[x.id] = x;
			this->plan.fresh.push_back(x.id);
		}
		if (!news) return this->Fail(this->tracks.Get(way[0].edge)->At(way[0].from), "This track is closed already.");
		for (auto &[id, o] : this->now->shuts) if (joined.contains(o.row)) o.row = row;
		return true;
	}
	bool Open()
	{
		std::vector<Stretch> way;
		if (!this->Meant(way)) return false;
		/* One click opens everything that was closed together. */
		if (!this->draft.drag) {
			Hit a = this->tracks.net->Nearest(this->A(), 8, Kind::Track);
			uint32_t row = 0;
			for (auto &[id, o] : this->now->shuts) if (o.edge == a.edge && o.company == this->company && (!row || (a.s >= o.from && a.s <= o.to))) row = o.row;
			if (row) { std::erase_if(this->now->shuts, [&](auto &o) { return o.second.row == row && o.second.company == this->company; }); return true; }
			return this->Fail(this->tracks.Get(a.edge)->At(a.s), "This track is not closed by you.");
		}
		bool any = false;
		for (const Stretch &t : way) {
			std::vector<Shut> found;
			for (auto &[id, o] : this->now->shuts) if (o.edge == t.edge && o.company == this->company && o.to > t.from && o.from < t.to) found.push_back(o);
			for (const Shut &o : found) {
				any = true;
				this->now->shuts.erase(o.id);
				Shut left = o, right = o;
				left.to = t.from; right.from = t.to;
				if (left.to - left.from >= 1) { left.id = this->now->next++; this->now->shuts[left.id] = left; this->plan.fresh.push_back(left.id); }
				if (right.to - right.from >= 1) { right.id = this->now->next++; this->now->shuts[right.id] = right; this->plan.fresh.push_back(right.id); }
			}
		}
		return any || this->Fail(this->tracks.Get(way[0].edge)->At(way[0].from), "This track is not closed by you.");
	}

	bool PutWaypoint()
	{
		Hit h = this->tracks.net->Nearest(this->A(), 8, Kind::Track);
		if (!h.edge) return this->Fail({this->A().x, this->A().y, 0}, "Put a waypoint on a track.");
		const Edge &e = *this->tracks.Get(h.edge);
		if (!this->Mine(e)) return this->Fail(e.At(h.s), "This track belongs to another company.");
		for (auto &[id, w] : this->now->waypoints) if (w.edge == h.edge && std::abs(w.s - h.s) < 20) return this->Fail(e.At(h.s), "There is a waypoint here already.");
		Waypoint w;
		w.id = this->now->next++; w.company = this->company; w.edge = h.edge; w.s = std::clamp(h.s, 1.0, e.Length() - 1);
		w.name = this->NameFor(e.At(h.s).XY(), "Waypoint");
		this->now->waypoints[w.id] = w;
		this->plan.fresh = {w.id};
		this->plan.cost = WAYPOINT_PRICE;
		return true;
	}

	bool Remove()
	{
		const Vec3 mouse{this->A().x, this->A().y, 0};
		if (this->draft.drag) {
			Hit a = this->tracks.net->Nearest(this->A(), 8, Kind::Track), b = this->tracks.net->Nearest(this->B(), 40, Kind::Track);
			std::vector<Stretch> way;
			if (!a.edge || !b.edge || !this->Between(a, b, way)) return this->Fail(mouse, "No track leads from there to here.");
			int gone = 0;
			for (const Stretch &t : way) gone += int(std::erase_if(this->now->signals, [&](auto &x) { return x.second.company == this->company && x.second.edge == t.edge && x.second.s >= t.from - 1 && x.second.s <= t.to + 1; }));
			if (!gone) return this->Fail(mouse, "There are no signals of yours here.");
			this->plan.cost = gone * SIGNAL_PRICE / 10;
			return true;
		}
		for (auto &[id, d] : this->now->depots) {
			Vec2 to = this->A() - d.p.XY();
			double along = to.Dot(d.in);
			if (along < -2 || along > SHED + 1 || std::abs(to.Cross(d.in)) > SHED_HALF + 1) continue;
			if (d.company != this->company) return this->Fail(d.p, "This depot belongs to another company.");
			this->plan.cost = DEPOT_PRICE / 10;
			this->plan.fresh = {id};
			this->now->depots.erase(id);
			return true;
		}
		Hit h = this->tracks.net->Nearest(this->A(), 8, Kind::Track);
		if (h.edge) {
			if (std::vector<uint32_t> ids = this->SignalsNear(h.edge, h.s, 8); !ids.empty()) {
				for (uint32_t id : ids) if (rv::ItemOf(this->now->signals, id).company != this->company) return this->Fail(mouse, "This signal belongs to another company.");
				for (uint32_t id : ids) this->now->signals.erase(id);
				this->plan.cost = int64_t(ids.size()) * SIGNAL_PRICE / 10;
				return true;
			}
			for (auto &[id, w] : this->now->waypoints) {
				if (w.edge != h.edge || std::abs(w.s - h.s) > 12) continue;
				if (w.company != this->company) return this->Fail(mouse, "This waypoint belongs to another company.");
				this->plan.cost = WAYPOINT_PRICE / 10;
				this->now->waypoints.erase(id);
				return true;
			}
		}
		return this->Fail(mouse, "There is no signal, depot or waypoint here.");
	}
};

} // namespace

RailPlan PlanRails(const Place &place, const TracksPtr &tracks, const LayoutPtr &stations, uint8_t company, const RailDraft &draft, double longest, const Surroundings *around, bool show)
{
	RailBuilder b{place, *tracks, *stations, company, draft, around, longest, {}, std::make_shared<Rails>(*tracks->rails), Reds{show}};
	bool ok = false;
	switch (draft.tool) {
		case RailTool::Signal: ok = b.Signals(); break;
		case RailTool::Depot: ok = b.PutDepot(); break;
		case RailTool::Waypoint: ok = b.PutWaypoint(); break;
		case RailTool::Remove: ok = b.Remove(); break;
		case RailTool::Close: ok = b.Close(); break;
		case RailTool::Open: ok = b.Open(); break;
		case RailTool::Junction: ok = b.Junction(); break;
		default: b.Fail({}, "Unknown tool."); break;
	}
	RailPlan &plan = b.plan;
	if (show && !ok && draft.tool == RailTool::Depot) plan.outline.blocked = b.reds.Take(plan.where, b.A());
	if (!ok) return plan;
	if (draft.tool == RailTool::Signal || draft.tool == RailTool::Junction) for (uint32_t id : plan.fresh) {
		/* A train that waits at the next signal behind a switch stands on that switch when there is too little room. */
		const Signal &x = rv::ItemOf(b.now->signals, id);
		plan.room = std::min(plan.room, tracks->RoomBehind({x.edge, !x.forward}, x.s));
	}
	plan.tight = plan.room < longest;
	if (around) plan.cost = plan.cost / 1000 * around->rate / 1000;
	plan.rails = b.now;
	plan.ok = true;
	return plan;
}

RailsPtr FollowSplit(const RailsPtr &rails, const Network &after, const std::map<uint32_t, std::vector<uint32_t>> &split)
{
	std::shared_ptr<Rails> now;
	auto follow = [&](uint32_t &edge, double &s, double room, bool moves) {
		auto parts = split.find(edge);
		if (parts == split.end()) return true;
		double at = 0;
		for (uint32_t part : parts->second) {
			double length = after.GetEdge(part)->Length();
			if (s <= at + length + 0.001) {
				s = std::clamp(s - at, 0.0, length);
				edge = part;
				if (moves && length > 2 * room) s = std::clamp(s, part == parts->second.front() ? 0.0 : room, part == parts->second.back() ? length : length - room);
				return (s >= room || part == parts->second.front()) && (s <= length - room || part == parts->second.back());
			}
			at += length;
		}
		return false;
	};
	for (auto &[id, x] : rails->signals) if (split.contains(x.edge)) { if (!now) now = std::make_shared<Rails>(*rails); Signal &y = rv::ItemOf(now->signals, id); if (!follow(y.edge, y.s, 3, true)) return nullptr; }
	for (auto &[id, w] : rails->waypoints) if (split.contains(w.edge)) { if (!now) now = std::make_shared<Rails>(*rails); Waypoint &y = rv::ItemOf(now->waypoints, id); if (!follow(y.edge, y.s, 0.5, false)) return nullptr; }
	for (auto &[id, x] : rails->shuts) {
		auto parts = split.find(x.edge);
		if (parts == split.end()) continue;
		if (!now) now = std::make_shared<Rails>(*rails);
		now->shuts.erase(id);
		double at = 0;
		for (uint32_t part : parts->second) {
			const double length = after.GetEdge(part)->Length();
			Shut y = x;
			y.edge = part; y.from = std::max(0.0, x.from - at); y.to = std::min(length, x.to - at);
			at += length;
			/* The last bit of a millimetre must not open a gap at the new switch. */
			if (y.from < 0.001) y.from = 0;
			if (y.to > length - 0.001) y.to = length;
			if (y.to - y.from < 0.5) continue;
			y.id = now->next++;
			now->shuts[y.id] = y;
		}
	}
	for (auto &[id, d] : rails->depots) { const Node *n = after.GetNode(d.node); if (!n || n->edges.size() != 1) return nullptr; }
	return now ? RailsPtr(now) : rails;
}

RailsPtr FollowJoin(const RailsPtr &rails, const std::map<uint32_t, MovedTo> &joined)
{
	if (joined.empty()) return rails;
	auto now = std::make_shared<Rails>(*rails);
	for (auto &[id, x] : now->signals) if (auto j = joined.find(x.edge); j != joined.end()) { x.edge = j->second.edge; x.s = j->second.Of(x.s); x.forward ^= j->second.turned; }
	for (auto &[id, w] : now->waypoints) if (auto j = joined.find(w.edge); j != joined.end()) { w.edge = j->second.edge; w.s = j->second.Of(w.s); }
	for (auto &[id, x] : now->shuts) if (auto j = joined.find(x.edge); j != joined.end()) {
		x.edge = j->second.edge;
		const double a = j->second.Of(x.from), b = j->second.Of(x.to);
		x.from = std::min(a, b); x.to = std::max(a, b);
	}
	return now;
}

std::vector<Corridor> PadsOf(const Depot &d)
{
	Corridor c{{}, {}, SHED_HALF + 1.5, RulesOf(Kind::Track).drop};
	for (int i = 0; i <= int(SHED / 2); i++) { Vec2 p = d.p.XY() + d.in * (i * 2.0); c.line.push_back({p.x, p.y, d.p.z}); c.bridge.push_back(0); }
	return {c};
}

bool InDepot(const Depot &d, Vec2 p, double room)
{
	const Vec2 to = p - d.p.XY();
	const double along = to.Dot(d.in);
	return along > -1 && along < SHED + room && std::abs(to.Cross(d.in)) < SHED_HALF + room;
}

bool OnDepot(const Rails &rails, Vec2 p, double room)
{
	for (auto &[id, d] : rails.depots) if (InDepot(d, p, room)) return true;
	return false;
}

bool HoldsRails(const Rails &rails, const Network &net, uint32_t edge)
{
	const Edge *e = net.GetEdge(edge);
	if (!e) return false;
	for (auto &[id, d] : rails.depots) if (d.node == e->a || d.node == e->b) return true;
	for (auto &[id, w] : rails.waypoints) if (w.edge == edge) return true;
	return false;
}

RailsPtr WithoutEdge(const RailsPtr &rails, uint32_t edge)
{
	auto now = std::make_shared<Rails>(*rails);
	std::erase_if(now->signals, [&](auto &x) { return x.second.edge == edge; });
	std::erase_if(now->shuts, [&](auto &x) { return x.second.edge == edge; });
	return now;
}

RailsPtr RailsWithout(const RailsPtr &now, const Rails &before, const Rails &after)
{
	auto out = std::make_shared<Rails>(*now);
	bool possible = true;
	auto print = [](const auto &x) { Hasher h; h(x); return h.hash; };
	auto undo = [&](auto &have, const auto &was, const auto &became) {
		for (auto &[id, x] : was) {
			auto y = became.find(id);
			if (y != became.end() && print(y->second) == print(x)) continue;
			/* Changed or removed then. It must still be so. */
			auto h = have.find(id);
			possible &= (h == have.end()) == (y == became.end()) && (h == have.end() || print(h->second) == print(y->second));
			have.insert_or_assign(id, x);
		}
		for (auto &[id, x] : became) if (!was.contains(id)) { auto h = have.find(id); possible &= h != have.end() && print(h->second) == print(x); have.erase(id); }
	};
	undo(out->signals, before.signals, after.signals);
	undo(out->depots, before.depots, after.depots);
	undo(out->waypoints, before.waypoints, after.waypoints);
	undo(out->shuts, before.shuts, after.shuts);
	return possible ? RailsPtr(out) : nullptr;
}

bool FitsOn(const Rails &rails, const Network &net)
{
	auto track = [&](uint32_t id, double s) { const Edge *e = net.GetEdge(id); return e && e->kind == Kind::Track && s >= 0 && s <= e->Length(); };
	for (auto &[id, x] : rails.signals) if (!track(x.edge, x.s)) return false;
	for (auto &[id, w] : rails.waypoints) if (!track(w.edge, w.s)) return false;
	for (auto &[id, x] : rails.shuts) if (!track(x.edge, x.from) || !track(x.edge, x.to) || !(x.from < x.to)) return false;
	for (auto &[id, d] : rails.depots) { const Node *n = net.GetNode(d.node); if (!n || n->edges.size() != 1 || !net.GetEdge(n->edges[0]) || net.GetEdge(n->edges[0])->kind != Kind::Track) return false; }
	return true;
}

} // namespace rv
