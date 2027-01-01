// Riverfold: bought land, signs, and clearing a whole area at once.
#include "rv/property.h"
#include "rv/tuning.h"
#include "rv/world.h"
#include "rv/safe.h"

namespace rv {

void FitLand(Terrain &land, const Network &net, const std::vector<uint32_t> &edges, const std::vector<uint32_t> &nodes, const Parallel &parallel, std::vector<LandChange> &log, const std::vector<Corridor> &pads = {}); // world.cpp

int32_t Lands::PlaceOf(Vec2 p)
{
	const int x = int(std::floor(p.x / SQUARE)) + COUNT / 2, y = int(std::floor(p.y / SQUARE)) + COUNT / 2;
	return x < 0 || y < 0 || x >= COUNT || y >= COUNT ? -1 : y * COUNT + x;
}
Vec2 Lands::MiddleOf(int32_t place) { return {(place % COUNT - COUNT / 2 + 0.5) * SQUARE, (place / COUNT - COUNT / 2 + 0.5) * SQUARE}; }
uint8_t OwnerOf(const Lands *lands, Vec2 p) { return lands ? lands->At(p) : 0; }
bool Lands::Healthy() const { for (auto [place, company] : this->owner) if (place < 0 || place >= COUNT * COUNT || company == 0) return false; for (auto &[id, w] : this->walls) if (w->id != id || id >= this->next_wall || !w->Healthy()) return false; for (auto &[key, l] : this->marks) if (KeyOf(*l) != key || l->id == 0 || l->id >= this->next_mark || !Known(l->kind) || !(std::abs(l->p.x) < 1e5 && std::abs(l->p.y) < 1e5 && std::abs(l->z) < 1e4 && std::abs(l->turn) < 100 && l->height > 0 && l->height < 1000) || l->name.size() > 200 || !IsText(l->name)) return false; return true; }

bool Surroundings::ForeignLand(Vec2 p, double room) const
{
	if (!this->company && MarkAt(this->map.get(), this->lands.get(), p, room + 4)) return true; // Towns ask only this.
	if (!this->lands || this->lands->owner.empty()) return false;
	auto foreign = [&](Vec2 q) { const uint8_t owner = this->lands->At(q); return owner != 0 && owner != this->company; };
	return foreign(p) || (room > 0 && (foreign(p + Vec2{room, 0}) || foreign(p - Vec2{room, 0}) || foreign(p + Vec2{0, room}) || foreign(p - Vec2{0, room})));
}

/* ---------------------------------------------------------------- Clearing */

namespace {
struct Box {
	Vec2 low, high;
	Box(int32_t ax, int32_t ay, int32_t bx, int32_t by) : low{std::min(ax, bx) / 1000.0, std::min(ay, by) / 1000.0}, high{std::max(ax, bx) / 1000.0, std::max(ay, by) / 1000.0} {}
	bool Has(Vec2 p) const { return p.x >= this->low.x && p.y >= this->low.y && p.x <= this->high.x && p.y <= this->high.y; }
	bool Large() const { return this->high.x - this->low.x > CLEAR_MOST || this->high.y - this->low.y > CLEAR_MOST; }
};
}

/** Without everything that is not the line itself. */
static Clear OnlyLine(Clear c) { if (c.along) c.stations = c.buildings = c.trees = false; return c; }

/** The part of each edge between both places, or nothing. */
static std::map<uint32_t, std::pair<double, double>> PartsAlong(const Network &net, const Clear &c, std::string &problem)
{
	const Vec2 a{c.ax / 1000.0, c.ay / 1000.0}, b{c.bx / 1000.0, c.by / 1000.0};
	std::map<uint32_t, std::pair<double, double>> out;
	Hit from;
	Kind kind = Kind::Road;
	for (Kind k : {Kind::Track, Kind::Road, Kind::Canal}) if (k == Kind::Road ? c.roads : k == Kind::Track ? c.tracks : c.canals) if (const Hit h = net.Nearest(a, 14, k, true); h.edge && h.distance < from.distance) { from = h; kind = k; }
	if (!from.edge) { problem = "There is no line here. Begin on a road, a track or a canal."; return out; }
	const Hit to = net.Nearest(b, 14, kind, true);
	if (!to.edge) { problem = "End on the same line."; return out; }
	const std::vector<std::pair<uint32_t, bool>> way = WayAlong(net, from, to, kind, ALONG_MOST, kind == Kind::Track);
	if (way.empty()) { problem = "No line goes from the first place to this one, or it is longer than 10 km."; return out; }
	for (size_t i = 0; i < way.size(); i++) {
		const Edge &e = *net.GetEdge(way[i].first);
		const double first = i ? way[i].second ? 0 : e.Length() : from.s, last = i + 1 < way.size() ? way[i].second ? e.Length() : 0 : to.s;
		out[e.id] = {std::min(first, last), std::max(first, last)};
	}
	return out;
}

ClearPlan PlanClear(const Network &net, const Surroundings &around, const Clear &draft)
{
	ClearPlan plan;
	const Clear c = OnlyLine(draft);
	const std::map<uint32_t, std::pair<double, double>> parts = c.along ? PartsAlong(net, c, plan.problem) : std::map<uint32_t, std::pair<double, double>>{};
	if (!plan.problem.empty()) return plan;
	Box box(c.ax, c.ay, c.bx, c.by);
	for (auto &[id, part] : parts) for (Vec2 p : net.GetEdge(id)->line) { box.low = {std::min(box.low.x, p.x), std::min(box.low.y, p.y)}; box.high = {std::max(box.high.x, p.x), std::max(box.high.y, p.y)}; }
	if (!c.along && box.Large()) { plan.problem = "This area is too large. Clear at most 2 km at once."; return plan; }
	auto keep = [&](const char *why) { plan.skipped++; if (plan.why.empty()) plan.why = why; };
	static const char *const FOREIGN = "Some of it belongs to another company.";

	/* Platforms and stops. */
	std::map<uint32_t, bool> berth_goes;
	if (around.layout) {
		const Layout &l = *around.layout;
		std::map<uint32_t, int> used;
		for (auto &[id, s] : l.slabs) for (uint32_t b : {s.left, s.right}) if (b) used[b]++;
		auto take = [&](uint32_t id, uint32_t station, Vec2 middle, int64_t cost) {
			if (!c.stations || !box.Has(middle)) return false;
			if (rv::ItemOf(l.owners, station) != around.company) { keep(FOREIGN); return false; }
			plan.platforms.push_back(id);
			plan.cost += cost;
			return true;
		};
		for (auto &[id, s] : l.slabs) if (take(id, s.station, s.At(s.Length() / 2).XY(), PlanRemoval(around.layout, around.company, s.At(s.Length() / 2).XY(), around.rate).cost)) for (uint32_t b : {s.left, s.right}) if (b && --used[b] == 0) berth_goes[b] = true;
		for (auto &[id, b] : l.berths) if (b.yard && std::find(plan.platforms.begin(), plan.platforms.end(), b.yard) != plan.platforms.end()) berth_goes[id] = true;
		for (auto &[id, b] : l.berths) if (b.kind != StopKind::Rail && !b.yard && take(id, b.station, b.line[b.line.size() / 2], tune::STOP_PRICE / 10 / 1000 * around.rate / 1000)) berth_goes[id] = true;
	}
	if (around.rails && c.stations) for (auto &[id, d] : around.rails->depots) if (box.Has(d.p.XY() + d.in * (tune::SHED / 2))) {
		if (d.company != around.company) { keep(FOREIGN); continue; }
		plan.depots.push_back(id);
		plan.cost += tune::DEPOT_PRICE / 10 / 1000 * around.rate / 1000;
	}
	if (around.streets && c.stations) for (auto &[id, y] : around.streets->yards) if (box.Has(y.p.XY() + y.in * (tune::YARD_DEEP / 2))) {
		if (y.company != around.company) { keep(FOREIGN); continue; }
		plan.yards.push_back(id);
		plan.cost += tune::YARD_PRICE / 10 / 1000 * around.rate / 1000;
	}
	if (around.harbours && c.stations) {
		for (auto &[id, y] : around.harbours->yards) if (box.Has(y.p - y.out * (Shipyard::BACK / 2))) {
			if (y.company != around.company) { keep(FOREIGN); continue; }
			plan.harbours.push_back(id);
			plan.cost += tune::SHIPYARD_PRICE / 10 / 1000 * around.rate / 1000;
		}
		for (auto &[id, b] : around.harbours->buoys) if (box.Has(b.p)) { plan.harbours.push_back(id); plan.cost += tune::BUOY_PRICE / 4 / 1000 * around.rate / 1000; }
	}
	if (around.buildings && c.buildings) for (const BuildingPtr &b : around.buildings->Near(box.low, box.high)) if (box.Has(b->p.XY())) {
		if (b->great != GreatStep::None) { keep("A great work of a town stays."); continue; }
		plan.buildings.push_back(b->id);
		plan.cost += (400000 + 60000 * int64_t(b->Homes() + b->Jobs())) / 1000 * around.rate / 1000;
	}

	if (around.lands && c.roads && !c.along) for (auto &[id, w] : around.lands->walls) {
		double metres = 0;
		for (size_t i = 1; i < w->line.size(); i++) if (box.Has(w->line[i])) metres += (w->line[i] - w->line[i - 1]).Length();
		if (metres == 0) continue;
		if (w->company && w->company != around.company) { keep(FOREIGN); continue; }
		plan.walls.push_back(id);
		plan.cost += std::llround(metres) * (WALL_PRICE / 4) / 1000 * around.rate / 1000;
	}

	if (c.buildings && around.map) for (const Landmark *l : MarksIn(*around.map, around.lands.get(), box.low, box.high)) if (box.Has(l->p)) {
		if (const std::string no = KeepsMark(*l, around.company, around.free); !no.empty()) { plan.skipped++; if (plan.why.empty()) plan.why = no; continue; }
		plan.marks.push_back(l->p);
		if (!around.free) plan.cost += MarkGone(*l) / 1000 * around.rate / 1000;
	}

	/* Roads and tracks. */
	for (uint32_t id : net.Near(box.low.x, box.low.y, box.high.x, box.high.y)) {
		const Edge &e = *net.GetEdge(id);
		if (!(e.kind == Kind::Road ? c.roads : e.kind == Kind::Canal ? c.canals : c.tracks)) continue;
		std::vector<ClearPlan::Piece> mine;
		const double step = e.Spacing(), whole = e.Length();
		if (c.along) {
			const auto part = parts.find(id);
			if (part == parts.end()) continue;
			for (size_t i = 0; i < e.line.size(); i++) {
				const double s = double(i) * step;
				if (s < part->second.first - step || s > part->second.second + step || e.InTunnel(s)) continue;
				const double at = std::clamp(s, part->second.first, part->second.second);
				if (!mine.empty() && mine.back().to > s - step * 2.5) mine.back().to = at; else mine.push_back({id, at, at});
			}
		} else for (size_t i = 0; i < e.line.size(); i++) {
			if (!box.Has(e.line[i]) || e.InTunnel(double(i) * step)) continue;
			const double s = double(i) * step;
			if (!mine.empty() && mine.back().to > s - step * 1.5) mine.back().to = s; else mine.push_back({id, s, s});
		}
		if (mine.empty()) continue;
		if (e.owner != 0 && e.owner != around.company) { keep(FOREIGN); continue; }

		/* A cut needs an ordinary place, or it moves outwards until there is one. */
		std::vector<std::pair<double, double>> never;
		for (double s : e.crossings) never.push_back({s - 9, s + 9});
		for (const Lock &l : e.locks) never.push_back({l.s - LOCK_ROOM / 2 - 40, l.s + LOCK_ROOM / 2 + 40});
		for (const Leaf &l : e.leaves) never.push_back({l.s - l.half - 12, l.s + l.half + 12});
		if (e.kind == Kind::Track) for (uint32_t other : net.Near(box.low.x - 300, box.low.y - 300, box.high.x + 300, box.high.y + 300)) {
			const Edge &road = *net.GetEdge(other);
			for (double s : road.crossings) if (Hit h = NearestOf(e, road.path.At(s)); h.distance < 1) never.push_back({h.s - 9, h.s + 9});
		}
		if (around.layout) for (auto &[b, berth] : around.layout->berths) if (berth.edge == id) never.push_back({berth.from - 1, berth.to + 1});
		if (around.rails) {
			for (auto &[n, x] : around.rails->signals) if (x.edge == id) never.push_back({x.s - 4, x.s + 4});
			for (auto &[n, w] : around.rails->waypoints) if (w.edge == id) never.push_back({w.s - 4, w.s + 4});
		}
		if (around.streets) {
			for (auto &[n, y] : around.streets->yards) if (y.edge == id) never.push_back({y.s - tune::YARD_CLEAR, y.s + tune::YARD_CLEAR});
			for (auto &[n, w] : around.streets->points) if (w.edge == id) never.push_back({w.s - 4, w.s + 4});
		}
		const double from = e.cut_a + 14, to = whole - e.cut_b - 14;
		auto cut = [&](double s, int way) {
			for (bool moved = true; moved;) {
				moved = false;
				if (s < from) return 0.0;
				if (s > to) return whole;
				if (e.On(s) != Bed::Ground || e.On(s - 3) != Bed::Ground || e.On(s + 3) != Bed::Ground) { s += way * 2; moved = true; }
				for (auto [a, b] : never) if (s > a && s < b) { s = way < 0 ? a - 0.01 : b + 0.01; moved = true; }
			}
			return s;
		};
		std::vector<ClearPlan::Piece> good;
		for (ClearPlan::Piece p : mine) {
			p.from = cut(p.from, -1); p.to = cut(p.to, 1);
			if (!good.empty() && p.from < good.back().to + 14) good.back().to = std::max(good.back().to, p.to); else good.push_back(p);
		}
		for (const ClearPlan::Piece &p : good) {
			bool held = false;
			if (around.layout) for (auto &[b, berth] : around.layout->berths) held |= berth.edge == id && !berth_goes.contains(b) && berth.to > p.from && berth.from < p.to;
			if (held) { keep("There is a platform or a stop on it."); continue; }
			if (around.rails) {
				for (auto &[n, w] : around.rails->waypoints) held |= w.edge == id && w.s >= p.from && w.s <= p.to;
				for (auto &[n, d] : around.rails->depots) held |= ((p.from == 0 && d.node == e.a) || (p.to == whole && d.node == e.b)) && std::find(plan.depots.begin(), plan.depots.end(), n) == plan.depots.end();
			}
			if (around.streets) {
				for (auto &[n, w] : around.streets->points) held |= w.edge == id && w.s >= p.from && w.s <= p.to;
				for (auto &[n, y] : around.streets->yards) held |= y.edge == id && y.s >= p.from && y.s <= p.to && std::find(plan.yards.begin(), plan.yards.end(), n) == plan.yards.end();
			}
			if (held) { keep("There is a depot or a waypoint on it."); continue; }
			if (p.to - p.from < 1) continue;
			plan.pieces.push_back(p);
			plan.cost += std::llround(p.to - p.from) * 5000 / 1000 * around.rate / 1000;
		}
	}
	plan.ok = !plan.pieces.empty() || !plan.platforms.empty() || !plan.depots.empty() || !plan.yards.empty() || !plan.buildings.empty() || !plan.walls.empty() || !plan.marks.empty() || !plan.harbours.empty() || c.trees;
	if (!plan.ok) plan.problem = plan.why.empty() ? "There is nothing to clear here." : plan.why;
	return plan;
}

/** Simple trains on a track that was divided now stand on its parts. */
void World::FollowTrains(const std::map<uint32_t, std::vector<uint32_t>> &split)
{
	for (Train &t : this->trains) {
		std::deque<Train::Part> path;
		for (Train::Part part : t.path) {
			auto now = split.find(part.edge);
			if (now == split.end()) { path.push_back(part); continue; }
			std::vector<uint32_t> parts = now->second;
			if (!part.forward) std::reverse(parts.begin(), parts.end());
			for (uint32_t id : parts) path.push_back({id, part.forward});
		}
		t.path = path;
	}
}

/** Takes away pieces of roads and tracks, as one step for undo. Pieces with a vehicle stay. */
Result World::DropPieces(uint8_t player, std::vector<ClearPlan::Piece> pieces, int &kept, const Parallel &parallel)
{
	Result r;
	std::map<uint32_t, std::vector<Stretch>> claimed;
	for (auto &[id, t] : this->railway->trains) for (const Stretch &s : this->railway->ClaimOf(t)) claimed[s.edge].push_back(s);
	const size_t all = pieces.size();
	std::erase_if(pieces, [&](const ClearPlan::Piece &p) {
		for (const Train &t : this->trains) for (Train::Part part : t.path) if (part.edge == p.edge) return true;
		for (const Stretch &s : claimed[p.edge]) if (s.to > p.from - 1 && s.from < p.to + 1) return true;
		return false;
	});
	if (pieces.size() < all) { kept += int(all - pieces.size()); r.message = "A train is on this track, or on its way there. Try again when it has passed."; }
	const size_t still = pieces.size();
	std::erase_if(pieces, [&](const ClearPlan::Piece &p) { return this->traffic->Holds(p.edge); });
	if (pieces.size() < still) { kept += int(still - pieces.size()); r.message = "A vehicle is on this road. Try again when it has passed."; }
	int64_t cost = 0;
	for (const ClearPlan::Piece &p : pieces) cost += std::llround(p.to - p.from) * 5000;
	cost = this->economy->Cost(cost);
	if (pieces.empty()) return r;
	if (std::string no = this->CannotPay(cost); !no.empty()) { kept += int(pieces.size()); r.message = no; return r; }

	/* Divide. */
	auto now = std::make_shared<Network>(*this->net);
	std::map<uint32_t, std::vector<uint32_t>> split;
	std::vector<uint32_t> gone;
	for (size_t i = 0; i < pieces.size();) {
		const uint32_t edge = pieces[i].edge;
		const double whole = this->net->GetEdge(edge)->Length();
		std::vector<double> at;
		std::vector<Vec2> middle;
		size_t k = i;
		for (; k < pieces.size() && pieces[k].edge == edge; k++) {
			if (pieces[k].from > 0) at.push_back(pieces[k].from);
			if (pieces[k].to < whole) at.push_back(pieces[k].to);
		}
		if (at.empty()) { gone.push_back(edge); i = k; continue; }
		std::vector<uint32_t> nodes, &parts = split[edge];
		now->Split(edge, at, nodes, parts);
		double s = 0;
		for (uint32_t part : parts) {
			const double length = now->GetEdge(part)->Length(), m = s + length / 2;
			for (size_t n = i; n < k; n++) if (m > pieces[n].from && m < pieces[n].to) gone.push_back(part);
			s += length;
		}
		i = k;
	}
	LayoutPtr platforms = this->stations->Plan();
	RailsPtr rails = this->railway->Plan();
	StreetsPtr streets = this->traffic->Plan();
	if (!split.empty()) {
		platforms = FollowSplit(platforms, *this->net, *now, split);
		rails = platforms ? FollowSplit(rails, *now, split) : nullptr;
		streets = rails ? FollowSplit(streets, *now, split) : nullptr;
		if (!streets) { kept += int(pieces.size()); r.message = "There is a signal, a platform or a depot in the way."; return r; }
	}
	Past p;
	p.net_before = this->net;
	p.rails_before = this->railway->Plan();
	if (streets != this->traffic->Plan()) { p.streets_before = this->traffic->Plan(); p.streets_after = streets; }
	if (!split.empty()) {
		p.Cut(split, *now);
		this->SetNet(now, rails, split, streets);
		this->FollowTrains(split);
		if (platforms != this->stations->Plan()) { p.layout_before = this->stations->Plan(); p.layout_after = platforms; this->Platforms(platforms); }
		now = std::make_shared<Network>(*now);
	}

	/* Take away. */
	std::vector<uint32_t> touched;
	std::vector<EdgePtr> dropped;
	for (uint32_t id : gone) {
		const EdgePtr e = now->edges[id];
		if (std::string why = this->InUse(*e, true); !why.empty()) { kept++; r.message = why; continue; }
		this->DropEdge(*now, *e, touched);
		rails = e->kind == Kind::Track ? WithoutEdge(rails, id) : rails;
		dropped.push_back(e);
	}
	p.net_after = now;
	p.rails_after = rails;
	if (rails == p.rails_before) p.rails_before = p.rails_after = nullptr;
	this->SetNet(now, rails);
	int town = 0;
	for (const EdgePtr &e : dropped) { town += e->kind == Kind::Road && e->owner == 0; r.end = e->At(e->Length() / 2); }
	if (town) this->Displease(p, r.end.XY(), -25 * town, 0);
	this->Pay(cost, p, r);
	this->FreeLand(dropped, p.land);
	FitLand(this->land, *now, {}, touched, parallel, p.land);
	this->scars.Log(&p.scars);
	for (const EdgePtr &e : dropped) this->scars.MarkAlong(e->Open(), RulesOf(*e).flat + 3, this->woods->month);
	this->scars.Log(nullptr);
	for (const LandChange &change : p.land) r.tiles.push_back(change.tile);
	this->Remember(player, std::move(p));
	r.ok = true;
	return r;
}

Result World::Run(uint8_t player, const Clear &c, const Parallel &parallel)
{
	Result r;
	if (!this->map) { r.message = "This is only possible on a map."; return r; }
	auto look = [&] { return this->LookAround({std::shared_ptr<void>(), this->woods.get()}, this->payer); };
	ClearPlan plan = PlanClear(*this->net, *look(), c);
	if (!plan.ok) { r.message = plan.problem; return r; }
	int kept = 0, done = 0;
	std::string why = plan.why;
	auto add = [&](const Result &one) {
		if (!one.ok) return;
		if (done++ > 0) this->past[player].back().tied = true;
		r.cost += one.cost;
		r.tiles.insert(r.tiles.end(), one.tiles.begin(), one.tiles.end());
	};
	auto one = [&](const auto &command) {
		const Result now = this->Run(player, command, parallel);
		add(now);
		if (!now.ok) { kept++; if (why.empty()) why = now.message; }
		return now.ok;
	};
	auto here = [](Vec2 p) { return Remove{int32_t(std::lround(p.x * 1000)), int32_t(std::lround(p.y * 1000))}; };
	for (uint32_t id : plan.platforms) {
		const LayoutPtr l = this->stations->Plan();
		if (auto s = l->slabs.find(id); s != l->slabs.end()) one(here(s->second.At(s->second.Length() / 2).XY()));
		else if (auto b = l->berths.find(id); b != l->berths.end()) one(here(b->second.line[b->second.line.size() / 2]));
	}
	for (uint32_t id : plan.depots) {
		const Depot &d = rv::ItemOf(this->railway->Plan()->depots, id);
		one(here(d.p.XY() + d.in * (tune::SHED / 2)));
	}
	for (uint32_t id : plan.buildings) {
		BuildingPtr b;
		const Box box(c.ax, c.ay, c.bx, c.by);
		for (const BuildingPtr &x : this->towns->buildings.Near(box.low, box.high)) if (x->id == id) b = x;
		if (b && !one(here(b->p.XY()))) { kept += int(plan.buildings.end() - std::find(plan.buildings.begin(), plan.buildings.end(), id)) - 1; break; } // The council is angry, or the money is gone.
	}
	for (uint32_t id : plan.yards) {
		const Yard &y = rv::ItemOf(this->traffic->Plan()->yards, id);
		one(here(y.p.XY() + y.in * (tune::YARD_DEEP / 2)));
	}
	for (uint32_t id : plan.harbours) {
		const HarboursPtr h = this->ships->Harbour();
		const auto y = h->yards.find(id);
		one(here(y != h->yards.end() ? y->second.p - y->second.out * (Shipyard::BACK / 2) : rv::ItemOf(h->buoys, id).p));
	}
	for (Vec2 p : plan.marks) if (const Landmark *l = MarkAt(this->map.get(), this->lands.get(), p, 0)) {
		const Result now = this->DropMark(player, *l);
		add(now);
		if (!now.ok) { kept++; if (why.empty()) why = now.message; }
	}
	if (!plan.walls.empty()) {
		const Box box(c.ax, c.ay, c.bx, c.by);
		const Result walls = this->DropWalls(player, plan.walls, box.low, box.high);
		add(walls);
		if (!walls.ok) { kept += int(plan.walls.size()); if (why.empty()) why = walls.message; }
	}
	const bool town = std::any_of(plan.pieces.begin(), plan.pieces.end(), [&](const ClearPlan::Piece &p) { const Edge *e = this->net->GetEdge(p.edge); return e && e->kind == Kind::Road && e->owner == 0; });
	const std::string council = town ? this->Council({(c.ax / 1000.0 + c.bx / 1000.0) / 2, (c.ay / 1000.0 + c.by / 1000.0) / 2}, "demolishing") : "";
	/* What is still there now has kept its place, so its track or road stays as well. */
	Clear rest = c;
	rest.stations = rest.buildings = false;
	plan = PlanClear(*this->net, *look(), rest);
	kept += plan.skipped;
	if (!council.empty()) kept += int(std::erase_if(plan.pieces, [&](const ClearPlan::Piece &p) { const Edge &e = *this->net->GetEdge(p.edge); return e.kind == Kind::Road && e.owner == 0; }));
	if (!council.empty() && why.empty()) why = council;
	if (!plan.pieces.empty()) {
		const Result roads = this->DropPieces(player, plan.pieces, kept, parallel);
		add(roads);
		if (why.empty()) why = roads.message;
	}
	if (c.trees && !c.along) {
		/* The trees of a rectangle, line by line. */
		const Box box(c.ax, c.ay, c.bx, c.by);
		Past p;
		this->woods->Log(&p.woods);
		const std::shared_ptr<const Woods> before = this->Trees();
		const int n = this->woods->Clear(box.low, box.high, [&](Vec2 q) { return box.Has(q); });
		this->woods->Log(nullptr);
		this->woods_copy = nullptr;
		const int64_t cost = this->economy->Cost(n * TREE_PRICE);
		if (n > 0) {
			if (std::string no = this->CannotPay(cost); !no.empty()) { *this->woods = *before; kept++; if (why.empty()) why = no; }
			else {
				Result trees;
				this->Pay(cost, p, trees);
				this->Displease(p, (box.low + box.high) * 0.5, -n, 150);
				this->Remember(player, std::move(p));
				trees.ok = true;
				add(trees);
			}
		}
	}
	r.ok = done > 0;
	if (kept) r.message = r.ok ? (kept == 1 ? std::string("One thing stays. ") : std::to_string(kept) + " things stay. ") + why : why;
	else if (!r.ok) r.message = "There is nothing to clear here.";
	return r;
}

/* ---------------------------------------------------------------- Land */

Result World::Run(uint8_t player, const BuyLand &c, const Parallel &)
{
	Result r;
	if (!this->map) { r.message = "This is only possible on a map."; return r; }
	const Box box(c.ax, c.ay, c.bx, c.by);
	if (box.Large()) { r.message = "This area is too large. Choose at most 2 km at once."; return r; }
	const Place place = this->Here();
	const Vec2 far{LONGEST + Lands::SQUARE, LONGEST + Lands::SQUARE};
	const std::vector<Paved> paved = PavedIn(place.layout, place.rails, place.streets, box.low - far, box.high + far);
	const int64_t money = this->economy->settings[Setting::Unlimited] || this->Creative() ? INT64_MAX : rv::ItemOf(this->economy->companies, this->payer).cash;
	int64_t cost = 0;
	int taken = 0, full = 0, poor = 0;
	Past p;
	auto now = std::make_shared<Lands>(*this->lands);
	const Vec2 square{Lands::SQUARE, Lands::SQUARE};
	const Vec2 start = Lands::MiddleOf(std::max(0, Lands::PlaceOf(box.low)));
	for (double y = start.y; y - Lands::SQUARE / 2.0 <= box.high.y; y += Lands::SQUARE) for (double x = start.x; x - Lands::SQUARE / 2.0 <= box.high.x; x += Lands::SQUARE) {
		const Vec2 m{x, y}, low = m - square * 0.5, high = m + square * 0.5;
		const int32_t at = Lands::PlaceOf(m);
		if (at < 0 || !this->map->Inside(x, y, 8)) continue;
		if (!c.sell && MarkAt(this->map.get(), this->lands.get(), m, 8)) { full++; continue; }
		const uint8_t owner = this->lands->At(m);
		int64_t price = LAND_PRICE;
		for (const TownSpot &t : this->spots) if ((t.centre - m).Length() < t.radius + 30) { price *= 5; break; }
		if (c.sell) {
			if (owner != this->payer) continue;
			now->owner.erase(at);
			cost -= LAND_PRICE / 2; // Not of the price inside a town, or land beside it would give a profit when the town has grown.
		} else {
			if (owner == this->payer) continue;
			bool free = owner == 0 && !place.Wet(m);
			auto inside = [&](Vec2 q, double room) { return q.x > low.x - room && q.y > low.y - room && q.x < high.x + room && q.y < high.y + room; };
			if (free) for (uint32_t id : this->net->Near(low.x - 11, low.y - 11, high.x + 11, high.y + 11)) {
				const Edge &e = *this->net->GetEdge(id);
				if (e.owner == this->payer) continue; // Land around one's own things.
				for (size_t i = 0; i < e.line.size() && free; i++) free = e.bridge[i] || !inside(e.line[i], RulesOf(e).side);
			}
			if (free) for (const BuildingPtr &b : this->towns->buildings.Near(low - far, high + far)) free &= b->Distance(m) > Lands::SQUARE * 0.71;
			if (free) for (const SitePtr &s : *this->economy->Sites()) free &= s->Distance(m) > Lands::SQUARE * 0.71;
			if (free) for (const Paved &q : paved) free &= (q.p - m).Length() > q.radius + Lands::SQUARE * 0.71;
			if (!free) { full++; continue; }
			if (this->economy->Cost(cost + price) > money) { poor++; continue; }
			now->owner[at] = this->payer;
			cost += price;
		}
		p.squares.push_back({at, owner});
		taken++;
	}
	cost = this->economy->Cost(cost);
	if (taken == 0) { r.message = c.sell ? "You own no land here." : poor ? "You cannot pay for this land." : full ? "This land is not empty, or it belongs to somebody." : "You own this land already."; return r; }
	p.square_owner = c.sell ? 0 : this->payer;
	this->lands = now;
	r.end = {box.high.x, box.high.y, 0};
	this->Pay(cost, p, r);
	this->Remember(player, std::move(p));
	r.ok = true;
	if (poor) r.message = "There is no money for " + std::to_string(poor) + " more squares.";
	else if (full) r.message = std::to_string(full) + " squares were left out: they are not empty, or belong to somebody.";
	return r;
}

/* ---------------------------------------------------------------- Signs */

Result World::Run(uint8_t, const PutSign &c, const Parallel &)
{
	Result r;
	if (!this->map) { r.message = "This is only possible on a map."; return r; }
	std::string text = c.text;
	while (!text.empty() && text.back() == ' ') text.pop_back();
	while (!text.empty() && text.front() == ' ') text.erase(0, 1);
	if (text.size() > 60) { r.message = "A sign has at most 60 letters."; return r; }
	if (!IsText(text)) { r.message = "A sign has one line, without special signs."; return r; }
	const Vec2 p{c.x / 1000.0, c.y / 1000.0};
	if (c.id) {
		auto s = this->signs.find(c.id);
		if (s == this->signs.end()) { r.message = "This sign no longer exists."; return r; }
		if (s->second.company != this->payer) { r.message = "This sign belongs to another company."; return r; }
		if (text.empty()) { this->signs.erase(s); r.ok = true; return r; }
	} else {
		int count = 0;
		for (auto &[id, s] : this->signs) count += s.company == this->payer;
		if (text.empty()) { r.message = "Write something on the sign."; return r; }
		if (count >= 1000) { r.message = "A company can have 1,000 signs."; return r; }
	}
	if (!this->map->Inside(p.x, p.y)) { r.message = "This is beyond the edge of the map."; return r; }
	if (c.colour > COLOURS) { r.message = "This colour does not exist."; return r; }
	const uint32_t id = c.id ? c.id : this->next_sign++;
	this->signs[id] = {id, this->payer, c.x, c.y, text, c.own, c.colour};
	r.id = id;
	r.end = {p.x, p.y, this->land.Height(p.x, p.y)};
	r.ok = true;
	return r;
}

/* ---------------------------------------------------------------- Drafts for later */

Result World::Run(uint8_t, const KeepDrafts &c, const Parallel &)
{
	Result r;
	if (!this->map) { r.message = "This is only possible on a map."; return r; }
	auto old = this->kept.find(c.id);
	if (c.id) {
		if (old == this->kept.end()) { r.message = "This drawing no longer exists."; return r; }
		if (old->second.company != this->payer) { r.message = "This drawing belongs to another company."; return r; }
		if (c.drafts.empty()) { this->kept.erase(old); r.ok = true; return r; }
	} else {
		int count = 0;
		for (auto &[id, k] : this->kept) count += k.company == this->payer;
		if (c.drafts.empty()) { r.message = "Draw something first."; return r; }
		if (count >= KEPT_MOST) { r.message = "A company can keep " + std::to_string(KEPT_MOST) + " drawings. Throw one away first."; return r; }
	}
	if (c.drafts.size() > size_t(KEPT_DRAFTS)) { r.message = "This drawing has too many parts. Keep it in two."; return r; }
	if (c.name.size() > 60 || (!c.name.empty() && !IsText(c.name))) { r.message = "A name has one line, and at most 60 letters."; return r; }
	for (const Draft &d : c.drafts) if (d.kind >= Kind::COUNT || !this->map->Inside(d.ax / 1000.0, d.ay / 1000.0) || !this->map->Inside(d.bx / 1000.0, d.by / 1000.0)) { r.message = "This is beyond the edge of the map."; return r; }
	for (const Draft &d : c.drafts) if (!Known(d.bridge) || !Known(d.rail) || !Known(d.road) || !Known(d.wish) || !Known(d.beside)) { r.message = "This kind of line does not exist."; return r; }
	const uint32_t id = c.id ? c.id : this->next_sign++;
	std::string name = !c.name.empty() ? c.name : c.id ? old->second.name : "Drawing " + std::to_string(id);
	this->kept[id] = {id, this->payer, name, c.drafts};
	r.id = id;
	r.ok = true;
	return r;
}

/** Another company takes over land and signs. To 0: nobody does. */
void World::PassProperty(uint8_t from, uint8_t to)
{
	auto now = std::make_shared<Lands>(*this->lands);
	if (to) { for (auto &[at, owner] : now->owner) if (owner == from) owner = to; } else std::erase_if(now->owner, [&](const auto &o) { return o.second == from; });
	for (auto &[id, w] : now->walls) if (w->company == from) { auto other = std::make_shared<Wall>(*w); other->company = to; w = other; }
	for (auto &[key, l] : now->marks) if (l->company == from) { auto other = std::make_shared<Landmark>(*l); other->company = to; l = other; }
	this->lands = now;
	if (to) { for (auto &[id, k] : this->kept) if (k.company == from) k.company = to; } else std::erase_if(this->kept, [&](const auto &k) { return k.second.company == from; });
	if (to) { for (auto &[id, s] : this->signs) if (s.company == from) s.company = to; } else std::erase_if(this->signs, [&](const auto &s) { return s.second.company == from; });
}

} // namespace rv
