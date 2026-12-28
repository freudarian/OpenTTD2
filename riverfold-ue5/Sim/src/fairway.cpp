// Riverfold: canals as lines for ships, and ways that use them.
#include "rv/fairway.h"
#include "rv/tuning.h"
#include <algorithm>
#include <map>

namespace rv {

using namespace tune;

/* ---------------------------------------------------------------- The lines */

FairwaysPtr Fairways::Make(const Network &net)
{
	auto f = std::make_shared<Fairways>();
	std::map<uint32_t, int> at_node;
	auto spot = [&](uint32_t node, Vec2 p) {
		if (node) if (auto s = at_node.find(node); s != at_node.end()) return s->second;
		const int n = int(f->spots.size());
		f->spots.push_back({node, p, {}, false, {}});
		if (node) at_node[node] = n;
		return n;
	};
	for (const EdgePtr &e : net.edges) {
		if (!e || e->kind != Kind::Canal) continue;
		const double length = e->Length();
		/* Where it lies in natural water, away from its ends. */
		std::vector<double> stops{0};
		double from = -1;
		const int steps = std::max(1, int(length / 8));
		for (int i = 0; i <= steps; i++) {
			const double s = length * i / steps;
			const bool wet = e->On(s) == Bed::Water;
			if (wet && from < 0) from = s;
			if (from >= 0 && (!wet || i == steps)) {
				if (from > 40 && s < length - 40 && s - from > 30) stops.push_back((from + s) / 2);
				from = -1;
			}
		}
		stops.push_back(length);
		int before = spot(e->a, e->path.At(0));
		if (e->On(0) == Bed::Water) f->spots[size_t(before)].wet = true;
		for (size_t k = 1; k < stops.size(); k++) {
			const bool last = k + 1 == stops.size();
			const int next = spot(last ? e->b : 0, e->path.At(stops[k]));
			if (!last || e->On(length) == Bed::Water) f->spots[size_t(next)].wet = true;
			Link l;
			l.edge = e->id; l.a = before; l.b = next; l.length = stops[k] - stops[k - 1];
			const int parts = std::max(1, int(l.length / 8));
			for (int i = 0; i <= parts; i++) l.line.push_back(e->path.At(stops[k - 1] + l.length * i / parts));
			for (const Lock &lock : e->locks) if (lock.s >= stops[k - 1] && lock.s < stops[k]) l.locks.push_back({lock, lock.s - stops[k - 1]});
			f->spots[size_t(before)].links.push_back(int(f->links.size()));
			if (next != before) f->spots[size_t(next)].links.push_back(int(f->links.size()));
			f->links.push_back(std::move(l));
			before = next;
		}
	}
	for (Spot &s : f->spots) if (s.links.size() == 1) {
		const Link &l = f->links[size_t(s.links[0])];
		s.out = (l.b >= 0 && &s == &f->spots[size_t(l.b)] ? l.line.back() - l.line[l.line.size() - 2] : l.line[0] - l.line[1]).Unit();
	}
	return f->links.empty() ? nullptr : f;
}

Vec2 Fairways::PlaceOf(const Link &l, double at) const
{
	const double u = std::clamp(at / std::max(l.length, 1e-6), 0.0, 1.0) * double(l.line.size() - 1);
	const size_t i = std::min(size_t(u), l.line.size() - 2);
	return l.line[i] + (l.line[i + 1] - l.line[i]) * (u - double(i));
}

int Fairways::Find(Vec2 p, double room, double *at) const
{
	int found = -1;
	double best = room;
	for (size_t n = 0; n < this->links.size(); n++) {
		const Link &l = this->links[n];
		const Vec2 end = l.line.back();
		if (std::min((p - l.line[0]).Length(), (p - end).Length()) > l.length + room) continue;
		const double part = l.length / double(l.line.size() - 1);
		for (size_t i = 1; i < l.line.size(); i++) {
			const Vec2 a = l.line[i - 1], d = l.line[i] - a;
			const double u = Clamp01((p - a).Dot(d) / std::max(d.Dot(d), 1e-9)), far = (p - a - d * u).Length();
			if (far < best) { best = far; found = int(n); if (at) *at = part * (double(i - 1) + u); }
		}
	}
	return found;
}

const Lock *Fairways::LockOf(uint32_t id) const
{
	for (const Link &l : this->links) for (const Sluice &s : l.locks) if (s.lock.id == id) return &s.lock;
	return nullptr;
}

/* ---------------------------------------------------------------- Ways */

bool FitsCanals(const ShipSize &size) { return size.beam <= CANAL_BEAM && size.height <= CANAL_HEIGHT && size.draught + KEEL_ROOM <= int(CANAL_DEPTH * 10); }

/** The part of the open water at an end of a canal. -1: none. */
static int PartOf(const Sea &sea, const Fairways::Spot &s)
{
	if (!s.wet) return -1;
	const int i = sea.Nearest(s.p, DOOR_NEAR);
	return i < 0 ? -1 : sea.part[size_t(i)];
}

bool Joined(const Sea &sea, const Fairways *f, int part, int other)
{
	if (part < 0 || other < 0) return false;
	if (part == other) return true;
	if (!f || !FitsCanals(sea.size)) return false;
	/* Spreads out from the first part, over canals and other water. */
	std::vector<uint8_t> been(f->spots.size(), 0);
	std::vector<int> parts(f->spots.size()), open;
	for (size_t i = 0; i < f->spots.size(); i++) parts[i] = PartOf(sea, f->spots[i]);
	auto reach = [&](int now) { for (size_t i = 0; i < parts.size(); i++) if (parts[i] == now && !been[i]) { been[i] = 1; open.push_back(int(i)); } };
	reach(part);
	while (!open.empty()) {
		const int i = open.back();
		open.pop_back();
		if (parts[size_t(i)] == other) return true;
		if (parts[size_t(i)] >= 0) reach(parts[size_t(i)]);
		for (int n : f->spots[size_t(i)].links) { const Fairways::Link &l = f->links[size_t(n)]; for (int to : {l.a, l.b}) if (!been[size_t(to)]) { been[size_t(to)] = 1; open.push_back(to); } }
	}
	return false;
}

/** Adds a piece of a link, in the direction from one place on it to another one. */
static void Follow(Leg &leg, double &length, const Fairways &f, const Fairways::Link &l, double from, double to)
{
	const bool on = to >= from;
	const double begin = length, far = std::abs(to - from);
	const int parts = std::max(1, int(far / 8));
	for (int i = leg.points.empty() ? 0 : 1; i <= parts; i++) leg.points.push_back(f.PlaceOf(l, from + (to - from) * i / parts));
	std::vector<Passage> gates;
	for (const Fairways::Sluice &s : l.locks) if (on ? s.at > from - LOCK_LONG / 2 && s.at < to : s.at < from + LOCK_LONG / 2 && s.at > to) gates.push_back({s.lock.id, true, on ? s.lock.a > s.lock.b : s.lock.b > s.lock.a, false, begin + (on ? s.at - from : from - s.at)});
	std::sort(gates.begin(), gates.end(), [](const Passage &a, const Passage &b) { return a.at < b.at; });
	leg.gates.insert(leg.gates.end(), gates.begin(), gates.end());
	length += far;
}

/** A way over the chart begins and ends at points of the chart. This one goes from place to place. */
static std::vector<Vec2> Trimmed(const Sea &sea, Vec2 p, Vec2 q, const std::vector<Vec2> &all)
{
	std::vector<Vec2> out{p};
	/* The first point may lie behind it. */
	for (size_t i = 0; i < all.size(); i++) if (!(i == 0 && all.size() > 1 && sea.Straight(p, all[1])) && !(i + 1 == all.size() && i > 0 && sea.Straight(all[i - 1], q))) out.push_back(all[i]);
	out.push_back(q);
	return out;
}

Voyage FindVoyage(const Sea &sea, const Fairways *f, const Start &from, Vec2 to, const SeaSearch &search)
{
	Voyage out;
	double at = 0;
	/* Beside the chart: it lies in a canal now. */
	const int inside = f && !sea.Open(from.p) ? f->Find(from.p, CANAL_HALF, &at) : -1;
	const int a = inside >= 0 ? -1 : sea.Nearest(from.p, 60), b = sea.Nearest(to, 60);
	const bool canals = f && FitsCanals(sea.size);
	if (b < 0 || (a < 0 && inside < 0)) return out;
	const int goal_part = sea.part[size_t(b)], part = a < 0 ? -1 : sea.part[size_t(a)];
	auto straight = [&](Vec2 p, Vec2 q) { return sea.Straight(p, q); };
	if (!canals || (inside < 0 && part == goal_part && straight(from.p, to))) {
		if (part != goal_part) return out;
		Leg leg;
		if (straight(from.p, to)) leg.points = {from.p, to};
		else { const SeaWay &w = search(from.p, to); out.looked++; if (!w.ok) return out; leg.points = Trimmed(sea, from.p, to, w.points); out.length = w.length; }
		if (leg.points.size() == 2) out.length = (to - from.p).Length();
		out.legs.push_back(std::move(leg));
		out.ok = true;
		return out;
	}
	/* Spots of the canals, and after them the start and the goal. Ways over open water are guessed by the straight line first, and only searched when the best way uses them. */
	const int n = int(f->spots.size()), start = n, goal = n + 1;
	std::vector<int> parts(size_t(n) + 2);
	for (int i = 0; i < n; i++) parts[size_t(i)] = PartOf(sea, f->spots[size_t(i)]);
	parts[size_t(start)] = part; parts[size_t(goal)] = goal_part;
	auto place = [&](int i) { return i == start ? from.p : i == goal ? to : f->spots[size_t(i)].p; };
	/* A little outside the end, so that it comes in straight. */
	auto outside = [&](int i) { if (i >= n) return place(i); const Fairways::Spot &s = f->spots[size_t(i)]; const Vec2 q = s.p + s.out * DOOR_OUT; return s.out.Length() > 0.5 && sea.Open(q) && sea.Straight(s.p + s.out * (DOOR_OUT / 2), q) ? q : s.p; };
	struct Sail { double length; bool sure, none; };
	std::map<std::pair<int, int>, Sail> sails;
	auto sail = [&](int i, int j) -> Sail & {
		auto [s, fresh] = sails.try_emplace({i, j});
		if (fresh) s->second = {(outside(j) - outside(i)).Length() + 2 * DOOR_OUT, false, false};
		return s->second;
	};
	const Fairways::Link *home = inside >= 0 ? &f->links[size_t(inside)] : nullptr;
	const bool on = home && (f->PlaceOf(*home, at + 4) - f->PlaceOf(*home, at - 4)).Dot(from.dir) >= 0;
	for (int round = 0; round < VOYAGE_ROUNDS; round++) {
		struct Seen { double cost = 1e18; int before = -1, link = -1; bool done = false; };
		std::vector<Seen> seen(size_t(n) + 2);
		seen[size_t(start)].cost = 0;
		for (;;) {
			int i = -1;
			for (int k = 0; k < n + 2; k++) if (!seen[size_t(k)].done && seen[size_t(k)].cost < 1e17 && (i < 0 || seen[size_t(k)].cost < seen[size_t(i)].cost)) i = k;
			if (i < 0 || i == goal) break;
			seen[size_t(i)].done = true;
			const double cost = seen[size_t(i)].cost;
			auto go = [&](int to, double more, int link) { Seen &s = seen[size_t(to)]; if (!s.done && cost + more < s.cost) s = {cost + more, i, link, false}; };
			if (i == start && home) {
				/* Turning around in a canal is the last thing that it does. */
				for (bool forward : {true, false}) go(forward == on ? home->b : home->a, (forward == on ? home->length - at : at) + (forward ? 0 : 1e6) + double(home->locks.size()) * LOCK_COST, inside);
				continue;
			}
			if (i < n) for (int k : f->spots[size_t(i)].links) { const Fairways::Link &l = f->links[size_t(k)]; const double more = l.length + double(l.locks.size()) * LOCK_COST; if (l.a == i && l.b != i) go(l.b, more, k); if (l.b == i && l.a != i) go(l.a, more, k); }
			if (parts[size_t(i)] < 0) continue;
			for (int k = 0; k < n + 2; k++) if (k != i && k != start && parts[size_t(k)] == parts[size_t(i)]) if (const Sail &s = sail(i, k); !s.none) go(k, s.length, -1);
		}
		if (seen[size_t(goal)].cost > 1e17) return out;
		std::vector<int> stops;
		for (int i = goal; i >= 0; i = seen[size_t(i)].before) stops.push_back(i);
		std::reverse(stops.begin(), stops.end());
		bool all = true;
		std::vector<std::vector<Vec2>> found(stops.size());
		for (size_t k = 1; k < stops.size(); k++) {
			const int i = stops[k - 1], j = stops[k];
			if (seen[size_t(j)].link >= 0) continue;
			Sail &s = sail(i, j);
			const Vec2 p = outside(i), q = outside(j);
			std::vector<Vec2> &points = found[k];
			double length = 0;
			if (straight(p, q)) { points = {p, q}; length = (q - p).Length(); }
			else { const SeaWay &w = search(p, q); out.looked++; if (!w.ok) { s.none = s.sure = true; all = false; continue; } points = Trimmed(sea, p, q, w.points); length = w.length; }
			if (!s.sure) { s.sure = true; if (length + 2 * DOOR_OUT > s.length + 1) { s.length = length + 2 * DOOR_OUT; all = false; } }
		}
		if (!all && round + 1 < VOYAGE_ROUNDS) continue;
		if (!all) for (size_t k = 1; k < stops.size(); k++) if (seen[size_t(stops[k])].link < 0 && found[k].empty()) return out;
		/* Put together. */
		out.ok = true; out.length = seen[size_t(goal)].cost;
		double length = 0;
		for (size_t k = 1; k < stops.size(); k++) {
			const int i = stops[k - 1], j = stops[k], n_link = seen[size_t(j)].link;
			if (n_link < 0) {
				Leg leg;
				if (i < n) leg.points.push_back(place(i));
				leg.points.insert(leg.points.end(), found[k].begin(), found[k].end());
				if (j < n) leg.points.push_back(place(j));
				out.legs.push_back(std::move(leg));
				continue;
			}
			if (out.legs.empty() || !out.legs.back().canal) { out.legs.push_back({true, {}, {}}); length = 0; }
			const Fairways::Link &l = f->links[size_t(n_link)];
			const bool forward = l.b == j;
			/* Where canals meet, one at a time. */
			if (i < n && !out.legs.back().points.empty() && f->spots[size_t(i)].links.size() > 2) out.legs.back().gates.push_back({f->spots[size_t(i)].node, false, false, false, length});
			Follow(out.legs.back(), length, *f, l, i == start ? at : forward ? 0 : l.length, forward ? l.length : 0);
		}
		return out;
	}
	return out;
}

} // namespace rv
