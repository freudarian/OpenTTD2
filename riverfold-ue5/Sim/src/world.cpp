// Riverfold: commands, steps, undo and the first region.
#include "rv/surface.h"
#include "rv/world.h"
#include <bit>
#include <set>

namespace rv {

static std::vector<Triangle> TrianglesOf(const RoadSurface &s)
{
	std::vector<Triangle> out;
	for (const Surface *m : {&s.asphalt, &s.pavement}) {
		for (size_t i = 0; i < m->indices.size(); i += 3) out.push_back({m->vertices[m->indices[i]].p, m->vertices[m->indices[i + 1]].p, m->vertices[m->indices[i + 2]].p});
	}
	return out;
}

/** Takes away land that comes through these roads, tracks and crossings. */
static void Uncover(Terrain &land, const Network &net, const std::set<uint32_t> &edges, std::set<uint32_t> crossings, std::vector<LandChange> &log)
{
	RoadSurface surface;
	std::vector<Triangle> beds;
	for (uint32_t id : edges) {
		const Edge &e = *net.GetEdge(id);
		if (e.kind == Kind::Road) { AddRoad(surface, e); crossings.insert(e.a); crossings.insert(e.b); continue; }
		for (size_t i = 0; i + 1 < e.line.size(); i++) {
			Vec2 a = e.line[i], b = e.line[i + 1], side = (b - a).Unit().Left() * 2.2;
			Vec3 p{a.x + side.x, a.y + side.y, e.z[i]}, q{a.x - side.x, a.y - side.y, e.z[i]}, r{b.x + side.x, b.y + side.y, e.z[i + 1]}, t{b.x - side.x, b.y - side.y, e.z[i + 1]};
			beds.push_back({p, q, r});
			beds.push_back({q, t, r});
		}
	}
	for (uint32_t id : crossings) AddCrossing(surface, net, id);
	land.Clear(TrianglesOf(surface), 0.15, log);
	land.Clear(beds, 0.35, log);
}

/** Fits the land to new roads, tracks and crossings. */
static void FitLand(Terrain &land, const Network &net, const std::vector<uint32_t> &edges, const std::vector<uint32_t> &nodes, const Parallel &parallel, std::vector<LandChange> &log)
{
	std::vector<Corridor> corridors;
	std::set<uint32_t> beside(edges.begin(), edges.end()), crossings(nodes.begin(), nodes.end());
	for (uint32_t id : nodes) if (const Node *n = net.GetNode(id)) beside.insert(n->edges.begin(), n->edges.end());
	for (uint32_t id : edges) corridors.push_back(CorridorOf(*net.GetEdge(id)));

	/* The banks of the new part may not cover or undermine what lies beside it. */
	for (const Corridor &c : corridors) {
		for (size_t i = 0; i < c.line.size(); i += 8) {
			const Vec3 &p = c.line[i];
			for (uint32_t id : net.Near(p.x - 24, p.y - 24, p.x + 24, p.y + 24)) {
				if (beside.contains(id)) continue;
				for (Vec2 q : net.GetEdge(id)->line) if (std::abs(q.x - p.x) < 28 && std::abs(q.y - p.y) < 28) { beside.insert(id); break; }
			}
		}
	}
	std::set<uint32_t> fresh(edges.begin(), edges.end());
	if (!edges.empty()) {
		for (uint32_t id : beside) if (!fresh.contains(id)) { corridors.push_back(CorridorOf(*net.GetEdge(id))); corridors.back().old = true; }
		land.Shape(corridors, parallel, log);
	}
	Uncover(land, net, beside, crossings, log);
}

static void AddTiles(Result &r, const std::vector<LandChange> &log) { for (const LandChange &c : log) r.tiles.push_back(c.tile); }

Result World::Do(const Command &command, const Parallel &parallel)
{
	return std::visit([&](const auto &c) { return this->Run(command.player, c, parallel); }, command.what);
}

void World::Remember(uint8_t player, Past &&now)
{
	auto &list = this->past[player];
	list.push_back(std::move(now));
	if (list.size() > 40) list.pop_front();
}

Result World::Run(uint8_t player, const Sculpt &c, const Parallel &parallel)
{
	Result r;
	if (this->map && !this->map->Inside(c.x / 1000.0, c.y / 1000.0)) { r.message = "This is beyond the edge of the map."; return r; }
	if (c.radius < 1000 || c.radius > 400000 || c.strength < 0 || c.strength > 10000 || c.microseconds < 0) return r;
	std::vector<LandChange> log;
	this->land.Apply(c.brush, c.x / 1000.0, c.y / 1000.0, c.radius / 1000.0, c.strength / 1000.0, c.microseconds / 1e6, c.level / 1000.0, parallel, log);
	/* Brushes work below bridges, but the ground may not come up through them. */
	double x = c.x / 1000.0, y = c.y / 1000.0, reach = c.radius / 1000.0 + 3;
	std::set<uint32_t> bridges;
	if (!log.empty() && c.brush != Brush::Lower) for (uint32_t id : this->net->Near(x - reach, y - reach, x + reach, y + reach)) {
		const Edge &e = *this->net->GetEdge(id);
		for (size_t i = 0; i < e.line.size(); i++) if (e.bridge[i] && (e.line[i] - Vec2{x, y}).Length() < reach) { bridges.insert(id); break; }
	}
	if (!bridges.empty()) Uncover(this->land, *this->net, bridges, {}, log);
	AddTiles(r, log);
	r.ok = true;
	auto &list = this->past[player];
	if (!list.empty() && c.stroke != 0 && list.back().stroke == c.stroke) {
		for (LandChange &change : log) {
			auto &all = list.back().land;
			auto old = std::find_if(all.begin(), all.end(), [&](const LandChange &o) { return o.tile == change.tile; });
			if (old != all.end() && old->after == change.before) old->after = change.after; else all.push_back(change);
		}
	} else {
		Past p;
		p.stroke = c.stroke;
		p.land = std::move(log);
		this->Remember(player, std::move(p));
	}
	return r;
}

Result World::Run(uint8_t player, const Build &c, const Parallel &parallel)
{
	Result r;
	Plan plan = MakePlan(this->land, *this->net, *this->houses, c.draft, this->woods.get());
	if (!plan.ok) { r.message = plan.problem; return r; }
	r.end = plan.line.back();
	Past p;
	p.net_before = this->net;
	p.net_after = this->net = plan.after;
	p.cost = plan.cost;
	this->spent += r.cost = plan.cost;
	FitLand(this->land, *this->net, plan.fresh, plan.touched, parallel, p.land);
	if (this->woods) {
		this->woods->Log(&p.woods);
		this->scars.Log(&p.scars);
		for (uint32_t id : plan.fresh) {
			const Edge &e = *this->net->GetEdge(id);
			this->woods->ClearAlong(e.line, TreeRoom(e.kind));
			std::vector<Vec2> ground;
			for (size_t i = 0; i < e.line.size(); i++) if (!e.bridge[i]) ground.push_back(e.line[i]);
			this->scars.MarkAlong(ground, RulesOf(e.kind).flat + 7, this->woods->month);
		}
		this->woods->Log(nullptr);
		this->scars.Log(nullptr);
		this->woods_copy = nullptr;
	}
	/* Trains on a track that got a switch now stand on its parts. */
	for (Train &t : this->trains) {
		std::deque<Train::Part> path;
		for (Train::Part part : t.path) {
			auto split = plan.split.find(part.edge);
			if (split == plan.split.end()) { path.push_back(part); continue; }
			std::vector<uint32_t> parts = split->second;
			if (!part.forward) std::reverse(parts.begin(), parts.end());
			for (uint32_t id : parts) path.push_back({id, part.forward});
		}
		t.path = path;
	}
	AddTiles(r, p.land);
	this->Remember(player, std::move(p));
	r.ok = true;
	return r;
}

bool World::TrainOn(uint32_t edge) const
{
	for (const Train &t : this->trains) for (Train::Part p : t.path) if (p.edge == edge) return true;
	return false;
}

Target FindTarget(const Network &net, const std::vector<House> &houses, Vec2 p)
{
	Hit road = net.Nearest(p, 8, Kind::Road), track = net.Nearest(p, 5, Kind::Track);
	Target t;
	double near = 9;
	if (road.distance > ROAD_HALF + PAVEMENT && track.distance > 3) for (size_t i = 0; i < houses.size(); i++) {
		double d = (houses[i].p.XY() - p).Length();
		if (d < near) { near = d; t.house = int(i); }
	}
	if (t.house < 0) t.edge = track.distance <= road.distance ? track.edge : road.edge;
	return t;
}

Result World::Run(uint8_t player, const Remove &c, const Parallel &parallel)
{
	Result r;
	Vec2 at{c.x / 1000.0, c.y / 1000.0};
	Target target = FindTarget(*this->net, *this->houses, at);
	if (target.edge == 0 && target.house < 0) { r.message = "There is nothing to remove here."; return r; }
	Past p;
	p.net_before = p.net_after = this->net;
	p.houses_before = p.houses_after = this->houses;
	if (target.house >= 0) {
		auto left = std::make_shared<std::vector<House>>(*this->houses);
		left->erase(left->begin() + target.house);
		this->houses = p.houses_after = left;
		p.cost = 800000;
		if (this->woods) { this->scars.Log(&p.scars); this->scars.MarkAlong({(*p.houses_before)[target.house].p.XY()}, 12, this->woods->month); this->scars.Log(nullptr); }
	} else {
		EdgePtr e = this->net->edges[target.edge];
		if (e->kind == Kind::Track && this->TrainOn(e->id)) { r.message = "A train is on this track, or on its way there. Try again when it has passed."; return r; }
		auto now = std::make_shared<Network>(*this->net);
		now->RemoveEdge(e->id);
		std::vector<uint32_t> touched;
		if (e->kind == Kind::Road) {
			for (uint32_t node : {e->a, e->b}) if (now->GetNode(node)) { UpdateCuts(*now, node); touched.push_back(node); }
		} else {
			/* Roads that crossed this track are ordinary roads again. */
			Vec2 lo = e->line[0], hi = lo;
			for (Vec2 q : e->line) { lo = {std::min(lo.x, q.x), std::min(lo.y, q.y)}; hi = {std::max(hi.x, q.x), std::max(hi.y, q.y)}; }
			for (uint32_t id : now->Near(lo.x, lo.y, hi.x, hi.y)) {
				const Edge &other = *now->GetEdge(id);
				if (other.crossings.empty()) continue;
				auto copy = std::make_shared<Edge>(other);
				std::erase_if(copy->crossings, [&](double s) {
					Vec2 q = other.path.At(s);
					for (Vec2 v : e->line) if ((v - q).Length() < 2.5) return true;
					return false;
				});
				if (copy->crossings.size() != other.crossings.size()) now->Replace(copy);
			}
		}
		this->net = p.net_after = now;
		std::vector<int> tiles = Terrain::TilesAround(CorridorOf(*e));
		std::vector<Corridor> around;
		Vec2 lo = e->line[0], hi = lo;
		for (Vec2 q : e->line) { lo = {std::min(lo.x, q.x), std::min(lo.y, q.y)}; hi = {std::max(hi.x, q.x), std::max(hi.y, q.y)}; }
		for (uint32_t id : now->Near(lo.x - 200, lo.y - 200, hi.x + 200, hi.y + 200)) { around.push_back(CorridorOf(*now->GetEdge(id))); around.back().old = true; }
		this->land.Release(tiles, around, p.land);
		FitLand(this->land, *now, {}, touched, parallel, p.land);
		p.cost = std::llround(e->Length()) * 5000;
		if (this->woods) { this->scars.Log(&p.scars); this->scars.MarkAlong(e->line, RulesOf(e->kind).flat + 3, this->woods->month); this->scars.Log(nullptr); }
	}
	this->spent += r.cost = p.cost;
	AddTiles(r, p.land);
	this->Remember(player, std::move(p));
	r.ok = true;
	return r;
}

Result World::Run(uint8_t player, const PlaceTrain &c, const Parallel &)
{
	Result r;
	Hit hit = this->net->Nearest({c.x / 1000.0, c.y / 1000.0}, 12, Kind::Track);
	if (hit.edge == 0) { r.message = "Put the train on a track."; return r; }
	Train t;
	t.random.state = this->tick * 1000003 + player;
	t.path = {{hit.edge, true}};
	double known = this->net->GetEdge(hit.edge)->Length();
	/* Look behind and ahead until the train fits. */
	auto grow = [&](bool front) {
		Train::Part at = front ? t.path.back() : t.path.front();
		const Edge &e = *this->net->GetEdge(at.edge);
		uint32_t node = at.forward == front ? e.b : e.a;
		Vec2 way = e.Away(node) * -1;
		for (uint32_t id : this->net->GetNode(node)->edges) {
			const Edge &next = *this->net->GetEdge(id);
			bool used = false;
			for (Train::Part p : t.path) used |= p.edge == id;
			if (used || next.kind != Kind::Track || next.Away(node).Dot(way) < 0.98) continue;
			if (front) t.path.push_back({id, next.a == node}); else { t.path.push_front({id, next.b == node}); hit.s += next.Length(); }
			known += next.Length();
			return true;
		}
		return false;
	};
	while (hit.s < Train::LENGTH + 3 && grow(false)) {}
	while (known < Train::LENGTH + 6 && grow(true)) {}
	if (known < Train::LENGTH + 6) { r.message = "The track is too short for this train. It needs 68 m."; return r; }
	t.head = std::clamp(hit.s, Train::LENGTH + 3, known - 3);
	auto [place, fresh] = this->train_of.try_emplace(player, this->trains.size());
	if (fresh) this->trains.push_back(t); else this->trains[place->second] = t;
	r.ok = true;
	return r;
}

Result World::Run(uint8_t player, const Undo &, const Parallel &)
{
	Result r;
	auto &list = this->past[player];
	if (list.empty()) { r.message = "There is nothing to undo."; return r; }
	Past &p = list.back();
	if ((p.net_after && p.net_after != this->net) || (p.houses_after && p.houses_after != this->houses)) { r.message = "Something else was built after this, so it cannot be undone any more."; return r; }
	if (p.net_after && p.net_after != p.net_before) {
		for (const Train &t : this->trains) for (Train::Part part : t.path) {
			if (part.edge >= p.net_before->edges.size() || p.net_before->edges[part.edge] != this->net->edges[part.edge]) { r.message = "A train is on this track. Try again when it has passed."; return r; }
		}
	}
	if (!this->land.Restore(p.land, r.tiles)) { r.message = "The land has changed after this, so it cannot be undone any more."; return r; }
	if (p.net_before) this->net = p.net_before;
	if (p.houses_before) this->houses = p.houses_before;
	if (this->woods && !p.woods.empty()) { this->woods->Undo(p.woods); this->woods_copy = nullptr; }
	this->scars.Undo(p.scars);
	this->spent -= p.cost;
	r.cost = -p.cost;
	list.pop_back();
	r.ok = true;
	return r;
}

void World::Step()
{
	for (Train &t : this->trains) t.Step(*this->net);
	this->tick++;
	if (this->woods && this->tick % MONTH == 0) this->NextMonth();
}

/* ---------------------------------------------------------------- Trees */

std::shared_ptr<const Woods> World::Trees() const
{
	if (this->woods && !this->woods_copy) this->woods_copy = std::make_shared<const Woods>(*this->woods);
	return this->woods_copy;
}

bool World::FreeForTree(Vec2 p) const
{
	if (!this->map->Inside(p.x, p.y, 10) || this->land.Kept(int(std::floor(p.x)), int(std::floor(p.y))) > 20) return false;
	double z = this->land.Height(p.x, p.y);
	if (z < 0.8 || this->land.Water(p.x, p.y, z) != Terrain::NO_WATER) return false;
	for (Kind kind : {Kind::Road, Kind::Track}) if (this->net->Nearest(p, TreeRoom(kind), kind).edge != 0) return false;
	for (const House &h : *this->houses) if (std::abs(h.p.x - p.x) < 11 && std::abs(h.p.y - p.y) < 11) return false;
	return true;
}

void World::NextMonth()
{
	this->woods->NextMonth([this](Vec2 p) { return this->FreeForTree(p); });
	this->scars.NextMonth(this->woods->month);
	this->woods_copy = nullptr;
}

static bool GoodCircle(const MapPlan *map, int32_t x, int32_t y, int32_t radius, Result &r)
{
	if (!map) r.message = "There are no woods to work in here.";
	else if (radius < 1000 || radius > 400000) r.message = "This circle has a wrong size.";
	else if (!map->Inside(x / 1000.0, y / 1000.0)) r.message = "This is beyond the edge of the map.";
	return r.message.empty();
}

Result World::Run(uint8_t player, const PlantTrees &c, const Parallel &)
{
	Result r;
	if (!GoodCircle(this->map.get(), c.x, c.y, c.radius, r)) return r;
	if ((c.kind >= TreeKind::COUNT && c.kind != TreeKind::Mix) || c.thick < 1 || c.thick > 100) return r;
	Past p;
	this->woods->Log(&p.woods);
	int n = this->woods->Plant({c.x / 1000.0, c.y / 1000.0}, c.radius / 1000.0, c.kind, c.thick, [this](Vec2 q) { return this->FreeForTree(q); });
	this->woods->Log(nullptr);
	if (n == 0) { r.message = "There is no room for more trees here."; return r; }
	this->woods_copy = nullptr;
	this->spent += r.cost = p.cost = n * PLANT_PRICE;
	this->Remember(player, std::move(p));
	r.ok = true;
	return r;
}

Result World::Run(uint8_t player, const FellTrees &c, const Parallel &)
{
	Result r;
	if (!GoodCircle(this->map.get(), c.x, c.y, c.radius, r)) return r;
	Past p;
	this->woods->Log(&p.woods);
	int n = this->woods->Fell({c.x / 1000.0, c.y / 1000.0}, c.radius / 1000.0);
	this->woods->Log(nullptr);
	if (n == 0) { r.message = "There are no trees here."; return r; }
	this->woods_copy = nullptr;
	this->spent += r.cost = p.cost = n * TREE_PRICE;
	this->Remember(player, std::move(p));
	r.ok = true;
	return r;
}

uint64_t World::Digest() const
{
	uint64_t h = this->land.Digest();
	auto add = [&](uint64_t v) { h = (h ^ v) * 1099511628211ull; h ^= h >> 29; };
	auto real = [&](double v) { add(std::bit_cast<uint64_t>(v)); };
	add(this->tick);
	add(uint64_t(this->spent));
	for (const NodePtr &n : this->net->nodes) if (n) { add(n->id); real(n->p.x); real(n->p.y); real(n->p.z); for (uint32_t e : n->edges) add(e); }
	for (const EdgePtr &e : this->net->edges) {
		if (!e) continue;
		add(e->id); add(uint64_t(e->kind)); add(e->a); add(e->b); real(e->cut_a); real(e->cut_b);
		for (const Arc &a : e->path.arcs) { real(a.start.x); real(a.start.y); real(a.dir.x); real(a.dir.y); real(a.curve); real(a.length); }
		for (double z : e->z) real(z);
		for (uint8_t b : e->bridge) add(b);
		for (double s : e->crossings) real(s);
	}
	for (const House &p : *this->houses) { real(p.p.x); real(p.p.y); real(p.p.z); real(p.turn); add(p.kind); }
	for (const Train &t : this->trains) { real(t.head); real(t.speed); add(t.pushing); add(uint64_t(t.wait)); add(t.random.state); for (Train::Part p : t.path) add(p.edge * 2 + p.forward); }
	if (this->map) { add(this->map_digest); add(this->woods->Digest()); add(this->scars.Digest()); }
	return h;
}

/* ---------------------------------------------------------------- The first region */

static std::vector<House> HousesAlong(const Network &net)
{
	std::vector<House> out;
	for (const EdgePtr &r : net.edges) {
		if (!r || r->kind != Kind::Road) continue;
		for (int side = -1; side <= 1; side += 2) {
			double s = r->cut_a + 9;
			for (int n = 0; s < r->Length() - r->cut_b - 9; n++) {
				Vec2 out_way = r->path.Direction(s).Left() * side;
				uint32_t seed = r->id * 1000 + uint32_t(n) * 2 + (side > 0);
				int kind = int(Hash(int(seed), 1, 7) % 4);
				double width = kind == 3 ? 15 : 11, back = ROAD_HALF + PAVEMENT + 7.5 + 2.5 * Hash01(int(seed), 2, 7), z = r->Z(s);
				Vec2 p = r->path.At(s) + out_way * back;
				s += width + 1.5 + 5 * Hash01(int(seed), 3, 7);
				bool free = net.Nearest(p, 40, Kind::Road).distance > back - 1.5;
				for (const House &h : out) free &= (h.p.XY() - p).Length() > (kind == 3 || h.kind == 3 ? 17.5 : 14.5);
				if (free) out.push_back({{p.x, p.y, z + 0.05}, float(Atan2(-out_way.y, -out_way.x)), 1.0f, uint8_t(kind)});
			}
		}
	}
	return out;
}

/** Smooths a closed row of values. */
static void Relax(std::vector<double> &v, int reach, int times)
{
	int n = int(v.size());
	std::vector<double> next(n);
	for (int k = 0; k < times; k++) {
		double sum = 0;
		for (int i = -reach; i <= reach; i++) sum += v[(i + n) % n];
		for (int i = 0; i < n; i++) {
			next[i] = sum / (2 * reach + 1);
			sum += v[(i + reach + 1) % n] - v[(i - reach + n) % n];
		}
		v.swap(next);
	}
}

World::World(uint32_t seed, const Parallel &parallel) : land(seed) { this->MakeRegion(parallel); }

World::World(std::shared_ptr<const MapPlan> plan) : land(plan), map(std::move(plan)), map_digest(map->Digest()), woods(std::make_unique<Woods>(map))
{
	this->net = std::make_shared<Network>();
	this->houses = std::make_shared<const std::vector<House>>();
	if (!this->map->Towns().empty()) this->town = this->map->Towns()[0].p;
}

void World::MakeRegion(const Parallel &parallel)
{
	auto made = std::make_shared<Network>();
	Network &net = *made;
	this->town = {900, this->land.RiverY(900) + 760};
	this->land.SetTown(this->town, 470);

	/* The town. */
	auto node = [&](double x, double y) {
		Vec2 p = this->town + Vec2{x, y};
		double sum = 0;
		for (int dy = -24; dy <= 24; dy += 8) for (int dx = -24; dx <= 24; dx += 8) sum += this->land.Generated(p.x + dx, p.y + dy);
		return net.AddNode({p.x, p.y, std::max(sum / 49, 3.5)});
	};
	auto road = [&](uint32_t a, uint32_t b, double leave_a, double leave_b) {
		auto dir = [](double degrees) { double turn = degrees * PI / 180; return Vec2{Cos(turn), Sin(turn)}; };
		Path path = Path::Join(net.GetNode(a)->p.XY(), dir(leave_a), net.GetNode(b)->p.XY(), dir(leave_b) * -1);
		const Rules &rules = RulesOf(Kind::Road);
		int count = int(std::ceil(path.length / 2)) + 1;
		ProfileWish wish;
		wish.spacing = path.length / (count - 1);
		wish.limit = rules.grade;
		wish.soft = rules.soft;
		for (Vec2 p : path.Points(count)) wish.ground.push_back(std::max(this->land.Generated(p.x, p.y) + rules.drop, rules.water));
		wish.fixed = {{0, net.GetNode(a)->p.z}, {count - 1, net.GetNode(b)->p.z}};
		wish.has_start = wish.has_end = true;
		net.AddEdge(Kind::Road, a, b, path, Profile(wish), std::vector<uint8_t>(count, 0));
	};
	uint32_t square = node(0, 0), east = node(210, 30), north = node(30, 215), west = node(-225, 45), south = node(-20, -190);
	uint32_t ne = node(330, 270), nw = node(-250, 260), se = node(260, -170), sw = node(-260, -150), fork = node(125, 330), mid = node(-120, 178);
	road(square, east, -12, 200); road(square, north, 75, -110); road(square, west, 150, -15); road(square, south, -80, 100);
	road(square, mid, 112, -50); road(mid, nw, 135, -25); road(east, north, 110, -10); road(north, mid, 165, 30); road(mid, west, 215, 55);
	road(west, south, -75, 170); road(south, east, -5, -80); road(east, ne, 20, -85); road(ne, fork, 150, -5); road(north, fork, 70, -115);
	road(fork, nw, 165, 35); road(east, se, -35, 75); road(se, south, -160, -50); road(south, sw, -140, -20); road(sw, west, 95, -130); road(west, nw, 130, -95);
	std::vector<uint32_t> nodes;
	for (uint32_t id = 1; id < net.nodes.size(); id++) { UpdateCuts(net, id); nodes.push_back(id); }
	this->houses = std::make_shared<const std::vector<House>>(HousesAlong(net));

	/* A closed railway through some places, with heights that are smooth all the way round. */
	double river = this->land.RiverY(900) - 900;
	std::vector<Vec2> through{{2000, this->land.RiverY(2000) + 420}, {1750, this->town.y + 600}, {800, this->town.y + 780}, {-250, this->town.y + 560}, {-900, this->land.RiverY(-900) + 380},
		{-1150, this->land.RiverY(-1150) - 420}, {-300, std::min(river, this->land.RiverY(-300) - 750)}, {900, river}, {1900, this->land.RiverY(1900) - 620}, {2350, this->land.RiverY(2350) - 200}};
	size_t n = through.size();
	std::vector<Vec2> ways;
	for (size_t i = 0; i < n; i++) {
		/* The direction of the circle through this place and the ones beside it. */
		Vec2 before = through[i] - through[(i + n - 1) % n], after = through[(i + 1) % n] - through[i];
		ways.push_back((before * (after.Length() / before.Length()) + after * (before.Length() / after.Length())).Unit());
	}
	std::vector<Path> paths;
	std::vector<double> z;
	std::vector<int> starts;
	for (size_t i = 0; i < n; i++) {
		paths.push_back(Path::Join(through[i], ways[i], through[(i + 1) % n], ways[(i + 1) % n]));
		starts.push_back(int(z.size()));
		int count = int(std::ceil(paths[i].length / 2)) + 1;
		std::vector<Vec2> points = paths[i].Points(count);
		for (int k = 0; k + 1 < count; k++) z.push_back(std::max(this->land.Generated(points[k].x, points[k].y), 11.0));
	}
	Relax(z, 130, 3);
	std::vector<uint32_t> stops;
	for (size_t i = 0; i < n; i++) stops.push_back(net.AddNode({through[i].x, through[i].y, z[starts[i]]}));
	Train train;
	std::vector<uint32_t> edges;
	for (size_t i = 0; i < n; i++) {
		int from = starts[i], to = i + 1 < n ? starts[i + 1] : int(z.size());
		std::vector<double> heights(z.begin() + from, z.begin() + to);
		heights.push_back(z[to % z.size()]);
		std::vector<Vec2> points = paths[i].Points(int(heights.size()));
		std::vector<uint8_t> bridge;
		for (size_t k = 0; k < points.size(); k++) { double ground = this->land.Generated(points[k].x, points[k].y); bridge.push_back(ground < 0.8 || heights[k] - 0.55 - ground > 6); }
		uint32_t id = net.AddEdge(Kind::Track, stops[i], stops[(i + 1) % n], paths[i], heights, bridge);
		if (i == 0) { train.path.push_back({id, true}); train.head = Train::LENGTH + 10; }
	}
	for (uint32_t id = 1; id < net.edges.size(); id++) edges.push_back(id);
	this->net = made;
	this->trains.push_back(train);
	std::vector<LandChange> log;
	FitLand(this->land, net, edges, nodes, parallel, log);
}

} // namespace rv
