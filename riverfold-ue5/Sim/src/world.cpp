// Riverfold: commands, steps, undo and the first region.
#include "rv/surface.h"
#include "rv/tuning.h"
#include "rv/world.h"
#include "rv/route.h"
#include "rv/airfield.h"
#include "rv/safe.h"
#include "rv/footprints.h"
#include <bit>
#include <set>

namespace rv {

static std::vector<Triangle> TrianglesOf(const RoadSurface &s)
{
	std::vector<Triangle> out;
	for (const Surface *m : {&s.asphalt, &s.pavement, &s.verge}) {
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
		if (e.kind == Kind::Road) {
			for (uint32_t node : {e.a, e.b}) if (!e.InTunnel(node == e.a ? 0 : e.Length())) crossings.insert(node);
			if (e.Open().size() == e.line.size()) { AddRoad(surface, e); continue; }
			/* The land above a tunnel stays. */
			RoadSurface part;
			AddRoad(part, e);
			for (const Triangle &t : TrianglesOf(part)) {
				const Vec2 middle = (t.a.XY() + t.b.XY() + t.c.XY()) * (1 / 3.0);
				size_t near = 0;
				for (size_t i = 1; i < e.line.size(); i++) if ((e.line[i] - middle).Length() < (e.line[near] - middle).Length()) near = i;
				bool mouth = false;
				for (size_t i = near - std::min<size_t>(near, 1); i < std::min(e.bridge.size(), near + 2); i++) mouth |= e.bridge[i] == uint8_t(Bed::Tunnel);
				if (!mouth) beds.push_back({{t.a.x, t.a.y, t.a.z + 0.2}, {t.b.x, t.b.y, t.b.z + 0.2}, {t.c.x, t.c.y, t.c.z + 0.2}});
			}
			continue;
		}
		if (e.kind == Kind::Canal) {
			/* Only an aqueduct has something below it. */
			for (size_t i = 0; i + 1 < e.line.size(); i++) if (e.OnBridge(double(i) * e.Spacing()) && e.OnBridge(double(i + 1) * e.Spacing())) {
				const Vec2 a = e.line[i], b = e.line[i + 1], side = (b - a).Unit().Left() * (CANAL_HALF + 2.5);
				const double z = e.z[i] - TROUGH;
				beds.push_back({{a.x + side.x, a.y + side.y, z}, {a.x - side.x, a.y - side.y, z}, {b.x + side.x, b.y + side.y, z}});
				beds.push_back({{a.x - side.x, a.y - side.y, z}, {b.x - side.x, b.y - side.y, z}, {b.x + side.x, b.y + side.y, z}});
			}
			continue;
		}
		for (size_t i = 0; i + 1 < e.line.size(); i++) {
			if (e.bridge[i] == uint8_t(Bed::Tunnel) || e.bridge[i + 1] == uint8_t(Bed::Tunnel)) continue;
			Vec2 a = e.line[i], b = e.line[i + 1], side = (b - a).Unit().Left() * 2.2;
			Vec3 p{a.x + side.x, a.y + side.y, e.z[i]}, q{a.x - side.x, a.y - side.y, e.z[i]}, r{b.x + side.x, b.y + side.y, e.z[i + 1]}, t{b.x - side.x, b.y - side.y, e.z[i + 1]};
			beds.push_back({p, q, r});
			beds.push_back({q, t, r});
		}
	}
	for (uint32_t id : crossings) if (net.GetNode(id)) {
		const Edge &e = *net.GetEdge(net.GetNode(id)->edges[0]);
		if (!e.InTunnel(e.a == id ? 0 : e.Length())) AddCrossing(surface, net, id);
	}
	land.Clear(TrianglesOf(surface), 0.15, log);
	land.Clear(beds, 0.35, log);
}

/** Fits the land to new roads, tracks and crossings. */
void FitLand(Terrain &land, const Network &net, const std::vector<uint32_t> &edges, const std::vector<uint32_t> &nodes, const Parallel &parallel, std::vector<LandChange> &log, const std::vector<Corridor> &pads = {})
{
	std::vector<Corridor> corridors = pads;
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
	if (!corridors.empty()) {
		for (uint32_t id : beside) if (!fresh.contains(id)) { corridors.push_back(CorridorOf(*net.GetEdge(id))); corridors.back().old = true; }
		land.Shape(corridors, parallel, log);
	}
	std::vector<Channel> canals;
	for (uint32_t id : edges) if (const Edge &e = *net.GetEdge(id); e.kind == Kind::Canal) canals.push_back(ChannelOf(e));
	/* A bank may have come into a canal near by, where that lies in the sea or a river. It gets its depth back. */
	for (uint32_t id : beside) if (const Edge &e = *net.GetEdge(id); e.kind == Kind::Canal && !fresh.contains(id)) canals.push_back(ChannelOf(e));
	if (!canals.empty()) land.Dig(canals, parallel, log);
	Uncover(land, net, beside, crossings, log);
}

static void AddTiles(Result &r, const std::vector<LandChange> &log) { for (const LandChange &c : log) r.tiles.push_back(c.tile); }

bool ForHost(const Command &command)
{
	if (std::holds_alternative<Settle>(command.what)) return true;
	if (const EconomyCommand *e = std::get_if<EconomyCommand>(&command.what)) {
		const StartCompany *s = std::get_if<StartCompany>(e);
		return std::holds_alternative<ChangeSetting>(*e) || std::holds_alternative<CloseCompany>(*e) || (s && s->computer);
	}
	if (const StoryCommand *s = std::get_if<StoryCommand>(&command.what)) return !std::holds_alternative<PressButton>(*s);
	if (std::holds_alternative<ScriptCommand>(command.what)) return true;
	if (const TownCommand *t = std::get_if<TownCommand>(&command.what)) return std::holds_alternative<ChangeTownRules>(*t);
	if (const StationCommand *s = std::get_if<StationCommand>(&command.what)) return std::holds_alternative<GoalRule>(*s);
	if (const TrainCommand *t = std::get_if<TrainCommand>(&command.what)) return std::holds_alternative<ChooseTurning>(*t);
	if (const TrafficCommand *t = std::get_if<TrafficCommand>(&command.what)) return std::holds_alternative<CarsRule>(*t);
	return std::holds_alternative<DriveSide>(command.what);
}

Result World::Do(const Command &command, const Parallel &parallel)
{
	const size_t old = this->changed.size();
	this->payer = command.company;
	if (const EconomyCommand *e = std::get_if<EconomyCommand>(&command.what); this->economy && !e && !ForHost(command) && !this->economy->companies.contains(this->payer)) { Result r; r.message = "This company does not exist."; return r; }
	this->workers = &parallel;
	const NetworkPtr before = this->net;
	const uint64_t made = this->remembered;
	this->running = &command;
	Result r = std::visit([&](const auto &c) { return this->Run(command.player, c, parallel); }, command.what);
	this->running = nullptr;
	/* After something new, what was undone cannot come back. */
	if (this->remembered != made && !std::holds_alternative<Redo>(command.what)) this->again.erase(command.player);
	this->workers = nullptr;
	/* A bridge changes no land, but trees go away below it. */
	if (r.ok && before != this->net) for (size_t i = 0; i < std::max(before->edges.size(), this->net->edges.size()); i++) {
		const Edge *old = before->GetEdge(uint32_t(i)), *now = this->net->GetEdge(uint32_t(i));
		if (old == now) continue;
		for (const Edge *e : {old, now}) if (e) for (size_t k = 0; k < e->line.size(); k += 4) if (e->bridge[k] == uint8_t(Bed::Bridge)) {
			auto cell = [](double v) { return std::clamp((int(std::floor(v)) + REGION_HALF) / TILE, 0, TILE_COUNT - 1); };
			for (double dx : {-10.0, 10.0}) for (double dy : {-10.0, 10.0}) if (int tile = cell(e->line[k].y + dy) * TILE_COUNT + cell(e->line[k].x + dx); std::find(r.tiles.begin(), r.tiles.end(), tile) == r.tiles.end()) r.tiles.push_back(tile);
		}
	}
	/* An industry that a company founds changes the land as well. */
	if (r.ok) { r.tiles.insert(r.tiles.end(), this->changed.begin() + long(old), this->changed.end()); this->changed.resize(old); }
	this->FollowWater(r.tiles);
	if (r.ok) this->SquaresNear(r.tiles);
	return r;
}

void World::Remember(uint8_t player, Past &&now)
{
	auto &list = this->past[player];
	now.tick = this->tick;
	now.company = this->payer;
	if (this->running && !now.tied) now.commands = {*this->running};
	this->remembered++;
	list.push_back(std::move(now));
	/* The oldest steps go, but always everything that belongs together, and never the last step. */
	while (list.size() > 60) {
		size_t next = 1;
		while (next < list.size() && list[next].tied) next++;
		if (next >= list.size() || list.size() - next < 2) break;
		list.erase(list.begin(), list.begin() + long(next));
	}
}

/** Metres of water, 0 on land. */
double World::DepthAt(Vec2 p) const
{
	const double z = this->land.Height(p.x, p.y), water = this->land.Water(p.x, p.y, z);
	return water == Terrain::NO_WATER ? 0 : std::max(0.0, water - z);
}

/** Places near p where ships lie at docks, come out of shipyards, and turn in front of them. With the depth that they have now. */
std::vector<std::pair<Vec2, double>> World::QuaysNear(Vec2 p, double reach) const
{
	constexpr double OUT = 90; // Metres of water that stay free in front of them.
	std::vector<std::pair<Vec2, double>> out;
	auto add = [&](Vec2 q) { if ((q - p).Length() < reach) if (const double deep = this->DepthAt(q); deep > 0) out.push_back({q, deep}); };
	auto field = [&](Vec2 middle, Vec2 way, double half) {
		if ((middle - p).Length() > reach + half + OUT) return;
		for (double far = 0; far <= OUT; far += 10) for (double side = -half; side <= half + 0.1; side += half / std::ceil(half / 10)) add(middle + way * far + way.Left() * side);
	};
	if (this->ships) for (auto &[id, y] : this->ships->Harbour()->yards) field(y.Gate() - y.out * 8, y.out, Shipyard::HALF);
	if (this->stations) for (auto &[id, b] : this->stations->Plan()->berths) if (b.kind == StopKind::Dock) {
		const double length = DockLength(b);
		const Mooring m = MooringAt(b, length / 2, 8);
		field(m.at, (m.before - m.at).Unit(), length / 2);
	}
	return out;
}

Result World::Run(uint8_t player, const Sculpt &c, const Parallel &parallel)
{
	Result r;
	if (this->map && !this->map->Inside(c.x / 1000.0, c.y / 1000.0)) { r.message = "This is beyond the edge of the map."; return r; }
	if (r.message = this->Council({c.x / 1000.0, c.y / 1000.0}, "digging"); !r.message.empty()) return r;
	if (c.brush >= Brush::COUNT || c.radius < 1000 || c.radius > 400000 || c.strength < 0 || c.strength > 10000 || c.microseconds < 0) return r;
	if ((c.brush == Brush::Terrace || c.brush == Brush::Cliff) && (c.level < 1000 || c.level > 40000)) { r.message = "Choose steps of 1 to 40 m."; return r; }
	if (this->land.Full()) { r.message = "So much land has been dug away in this world that no more can be shaped."; return r; }
	/* Others may not shape land that was bought. */
	if (!this->lands->owner.empty()) for (double dy = -c.radius / 1000.0; dy < c.radius / 1000.0 + Lands::SQUARE; dy += Lands::SQUARE) for (double dx = -c.radius / 1000.0; dx < c.radius / 1000.0 + Lands::SQUARE; dx += Lands::SQUARE) {
		const Vec2 q{std::min(dx, c.radius / 1000.0), std::min(dy, c.radius / 1000.0)};
		if (q.Length() > c.radius / 1000.0) continue;
		if (r.message = this->NotYours(this->lands->At(q + Vec2{c.x / 1000.0, c.y / 1000.0})); !r.message.empty()) return r;
	}
	const Ramp ramp{{c.from_x / 1000.0, c.from_y / 1000.0, c.level / 1000.0}, {c.to_x / 1000.0, c.to_y / 1000.0, c.to_level / 1000.0}};
	const std::vector<std::pair<Vec2, double>> quays = c.brush == Brush::Lower ? std::vector<std::pair<Vec2, double>>{} : this->QuaysNear({c.x / 1000.0, c.y / 1000.0}, c.radius / 1000.0 + 3);
	std::vector<LandChange> log;
	this->land.Apply(c.brush, c.x / 1000.0, c.y / 1000.0, c.radius / 1000.0, c.strength / 1000.0, c.microseconds / 1e6, c.level / 1000.0, parallel, log, ramp, uint32_t(this->tick));
	/* Brushes work below bridges, but the ground may not come up through them. */
	double x = c.x / 1000.0, y = c.y / 1000.0, reach = c.radius / 1000.0 + 3;
	std::set<uint32_t> bridges;
	if (!log.empty() && c.brush != Brush::Lower) for (uint32_t id : this->net->Near(x - reach, y - reach, x + reach, y + reach)) {
		const Edge &e = *this->net->GetEdge(id);
		for (size_t i = 0; i < e.line.size(); i++) if (e.bridge[i] == uint8_t(Bed::Bridge) && (e.line[i] - Vec2{x, y}).Length() < reach) { bridges.insert(id); break; }
	}
	if (!bridges.empty()) Uncover(this->land, *this->net, bridges, {}, log);
	/* The ground above a tunnel has to stay. */
	if (!log.empty() && c.brush != Brush::Raise) for (uint32_t id : this->net->Near(x - reach, y - reach, x + reach, y + reach)) {
		const Edge &e = *this->net->GetEdge(id);
		for (size_t i = 0; i < e.line.size(); i++) {
			if (e.bridge[i] != uint8_t(Bed::Tunnel) || (e.line[i] - Vec2{x, y}).Length() > reach || this->land.Height(e.line[i].x, e.line[i].y) > e.z[i] + TUNNEL_DEPTH - 1.5) continue;
			std::vector<int> back;
			this->land.Restore(log, back);
			r.message = "There is a tunnel just below.";
			return r;
		}
	}
	/* No hill where aircraft come down. */
	if (!log.empty() && this->stations && c.brush != Brush::Lower && std::any_of(this->stations->Plan()->slabs.begin(), this->stations->Plan()->slabs.end(), [](auto &s) { return s.second.field.size != 0; })) {
		const double step = std::max(4.0, reach / 12);
		for (double dy = -reach; dy <= reach; dy += step) for (double dx = -reach; dx <= reach; dx += step) {
			const Vec2 q{x + dx, y + dy};
			if (dx * dx + dy * dy > reach * reach || this->land.Height(q.x, q.y) <= FreeAbove(*this->stations->Plan(), q)) continue;
			std::vector<int> back;
			this->land.Restore(log, back);
			r.message = "Aircraft come down and go up here, so the land may not be higher.";
			return r;
		}
	}
	/* In front of docks and shipyards ships need their water, whoever they belong to. */
	if (!log.empty()) for (auto [q, before] : quays) if (const double now = this->DepthAt(q); now < before - 0.05 && now < 12) {
		std::vector<int> back;
		this->land.Restore(log, back);
		r.message = "Ships sail to a dock or a shipyard here, so the water has to stay deep.";
		return r;
	}
	/* Where a canal goes through a river or the sea, the water has to stay deep enough. */
	if (!log.empty() && c.brush != Brush::Lower) for (uint32_t id : this->net->Near(x - reach - CANAL_HALF, y - reach - CANAL_HALF, x + reach + CANAL_HALF, y + reach + CANAL_HALF)) {
		const Edge &e = *this->net->GetEdge(id);
		if (e.kind != Kind::Canal) continue;
		for (size_t i = 0; i < e.line.size(); i++) {
			if (e.bridge[i] != uint8_t(Bed::Water) || (e.line[i] - Vec2{x, y}).Length() > reach + CANAL_HALF) continue;
			const Vec2 side = e.path.Direction(double(i) * e.Spacing()).Left();
			bool shallow = false;
			for (double off : {-5.0, 0.0, 5.0}) { const Vec2 q = e.line[i] + side * off; shallow |= this->land.Height(q.x, q.y) > e.z[i] - (off == 0 ? 3.8 : 2.8); }
			if (!shallow) continue;
			std::vector<int> back;
			this->land.Restore(log, back);
			r.message = "A canal goes through the water here.";
			return r;
		}
	}
	/* The shore moves with the land. */
	std::vector<FloodFront> fronts;
	if (this->map && !log.empty()) {
		this->land.Shore(parallel, fronts, log);
		if (!this->economy->settings[Setting::Flooding]) fronts.clear();
		if (std::any_of(fronts.begin(), fronts.end(), [](const FloodFront &f) { return f.level > FLOOD_DEPTH; })) {
			Flood high;
			for (const FloodFront &f : fronts) if (f.level > FLOOD_DEPTH) high.fronts.push_back(f);
			if (FloodAhead(this->land, high).away) {
				std::vector<int> back;
				this->land.Restore(log, back);
				r.message = "The water would run away over the land from here. Keep the bank as it is.";
				return r;
			}
		}
	}
	if (!log.empty()) if (r.message = this->Stranded(log); !r.message.empty()) { std::vector<int> back; this->land.Restore(log, back); return r; }
	const int64_t cost = this->economy ? this->EarthPrice(log) : 0;
	if (cost > 0) if (std::string no = this->CannotPay(cost); !no.empty()) { std::vector<int> back; this->land.Restore(log, back); r.message = no; return r; }
	AddTiles(r, log);
	r.ok = true;
	if (!fronts.empty()) { r.message = "Water runs in here."; this->LetIn(fronts); }
	Past p;
	if (this->economy) this->Pay(cost, p, r);
	auto &list = this->past[player];
	if (!list.empty() && c.stroke != 0 && list.back().stroke == c.stroke && list.back().company == this->payer) {
		Past &before = list.back();
		before.cost += cost;
		before.tick = this->tick;
		if (this->running) before.commands.push_back(*this->running);
		this->remembered++;
		for (LandChange &change : log) {
			auto &all = before.land;
			auto old = std::find_if(all.begin(), all.end(), [&](const LandChange &o) { return o.tile == change.tile; });
			if (old != all.end() && (old->after == change.before || (old->after && change.before && old->after->SameHeights(*change.before) && old->after->SameKeep(*change.before)))) old->after = change.after; else all.push_back(change);
		}
	} else {
		p.stroke = c.stroke;
		p.land = std::move(log);
		this->Remember(player, std::move(p));
	}
	return r;
}

/** What a brush has moved. In water and beside it the work is three times as much. */
int64_t World::EarthPrice(const std::vector<LandChange> &log) const
{
	int64_t cents = 0;
	constexpr int SQUARE = 8;
	for (const LandChange &c : log) {
		const LandRect rect = TileRect(c.tile);
		for (int j = 0; j < TILE; j += SQUARE) for (int i = 0; i < TILE; i += SQUARE) {
			int64_t moved = 0;
			for (int b = j; b < j + SQUARE; b++) for (int a = i; a < i + SQUARE; a++) {
				const float now = c.after->Height(b * TILE + a);
				const float old = c.before ? c.before->Height(b * TILE + a) : LandTile::Kept(this->land.Generated(rect.x0 + a, rect.y0 + b));
				if (now != old) moved += std::llround(std::abs(double(now) - double(old)) * 1000);
			}
			if (moved == 0) continue;
			const double x = rect.x0 + i + SQUARE / 2, y = rect.y0 + j + SQUARE / 2, z = c.after->Height((j + SQUARE / 2) * TILE + i + SQUARE / 2);
			/* How far it is from the land as the map was made says what it costs. For a small square its middle is good enough. */
			const int at = (j + SQUARE / 2) * TILE + i + SQUARE / 2;
			const double made = this->land.Generated(rect.x0 + i + SQUARE / 2, rect.y0 + j + SQUARE / 2), a = z - made, b = c.before ? c.before->Height(at) - made : 0;
			const double rate = EARTH_PRICE * (1 + (a * a + a * b + b * b) / (3 * EARTH_TWICE * EARTH_TWICE));
			cents += std::llround(double(moved) / 1000 * rate) * (z < 1 || this->land.Water(x, y, z) != Terrain::NO_WATER ? 3 : 1);
		}
	}
	return this->economy->Cost(cents);
}

std::string World::NotYours(uint8_t owner) const
{
	if (!this->economy || owner == 0 || owner == this->payer) return "";
	auto c = this->economy->companies.find(owner);
	return c == this->economy->companies.end() ? "" : "This belongs to " + (c->second.name.empty() ? "another company" : c->second.name) + ".";
}

Result World::Run(uint8_t player, const Build &c, const Parallel &parallel)
{
	Plan first;
	if (const std::string wrong = this->WrongRows(c.rows); !wrong.empty()) { Result no; no.message = wrong; return no; }
	if (const std::string wrong = this->WrongPlots(c.plots); !wrong.empty()) { Result no; no.message = wrong; return no; }
	for (const WallRow &w : c.walls) if (std::abs(w.apart / 1000.0) < RulesOf(c.draft.kind, c.draft.road).side + 0.2) { Result no; no.message = "This layer has a wrong size."; return no; }
	if (!c.walls.empty() && (!this->map || c.walls.size() > 2)) { Result no; no.message = "There can be one wall on each side."; return no; }
	WallPlan walls;
	std::vector<std::pair<Vec2, double>> quays;
	if (!c.walls.empty()) {
		const Vec2 a{c.draft.ax / 1000.0, c.draft.ay / 1000.0}, b{c.draft.bx / 1000.0, c.draft.by / 1000.0};
		quays = this->QuaysNear((a + b) * 0.5, std::min(4000.0, (b - a).Length() + 200));
	}
	/* The land follows when all pieces lie there. Else the earth of one piece is in the way of the next, and what the preview showed is refused. */
	std::pair<std::vector<uint32_t>, std::vector<uint32_t>> shape;
	const bool together = !c.more.empty() && c.walls.empty();
	const size_t count = std::min(c.more.size(), size_t(LINE_MOST - 1));
	/* So all of them can be planned before the first one lies there, as the preview does it. A refusal then changes nothing: taking back can fail, for instance while a vehicle is on a road that was cut. */
	std::vector<Plan> ready;
	if (together) {
		Surroundings around = *this->LookAround({std::shared_ptr<void>(), this->woods.get()}, this->payer);
		int64_t cost = 0;
		for (size_t i = 0; i <= count; i++) {
			Plan plan = MakePlan(this->land, i ? *ready.back().after : *this->net, *this->houses, i ? c.more[i - 1] : c.draft, &around);
			Result no;
			if (!plan.ok) no.message = plan.problem;
			else if (no.message = this->CannotPay(cost += plan.cost); no.message.empty() && this->ships && !this->ships->ships.empty() && plan.draft.kind != Kind::Canal) no.message = this->LocksIn(this->ChartFor({}, *plan.after));
			if (!no.message.empty()) return no;
			if (plan.layout) around.layout = plan.layout;
			if (plan.rails) around.rails = plan.rails;
			if (plan.streets) around.streets = plan.streets;
			ready.push_back(std::move(plan));
		}
	}
	Result r = this->Lay(player, c.draft, parallel, c.rows.empty() && c.plots.empty() ? nullptr : &first, c.walls.empty() ? nullptr : &c.walls, &walls, together ? &shape : nullptr, together ? &ready[0] : nullptr);
	if (!r.ok || (c.more.empty() && c.rows.empty() && c.walls.empty() && c.plots.empty())) return r;
	/* All or nothing. */
	auto refuse = [&](Result no) {
		if (const Result back = this->TakeBack(player); !back.ok) no.message += " A part is built already and stays: " + back.message;
		no.tiles = r.tiles;
		no.cost = 0;
		return no;
	};
	/* First the land behind the walls, for everything that stands on it. */
	if (!c.walls.empty()) {
		Result now = this->PutWalls(player, walls, quays, false, parallel);
		if (!now.message.empty()) return refuse(now);
		if (now.ok) this->past[player].back().tied = true;
		r.tiles.insert(r.tiles.end(), now.tiles.begin(), now.tiles.end());
		r.cost += now.cost;
	}
	for (size_t i = 0; i < count; i++) {
		const Result next = this->Lay(player, c.more[i], parallel, nullptr, nullptr, nullptr, together ? &shape : nullptr, together ? &ready[i + 1] : nullptr);
		if (!next.ok) return refuse(next);
		this->past[player].back().tied = true;
		r.tiles.insert(r.tiles.end(), next.tiles.begin(), next.tiles.end());
		r.cost += next.cost;
		r.end = next.end;
	}
	if (together) {
		std::vector<LandChange> &land_log = this->past[player].back().land;
		FitLand(this->land, *this->net, shape.first, shape.second, parallel, land_log);
		AddTiles(r, land_log);
		/* The whole line is one thing to undo. In pieces, a vehicle on the third one from the end left the others without their land. */
		auto &list = this->past[player];
		for (size_t i = 0; i < count; i++) {
			Past last = std::move(list.back());
			list.pop_back();
			Past &p = list.back();
			auto both = [](auto &before, auto &after, auto &later_before, auto &later_after) { if (!later_after) return; if (!after) before = later_before; after = later_after; };
			both(p.net_before, p.net_after, last.net_before, last.net_after);
			for (auto [id, m] : last.joined) {
				if (auto whole = p.joined.find(m.edge); whole != p.joined.end()) { m.at += whole->second.at; m.edge = whole->second.edge; }
				p.joined[id] = m;
			}
			both(p.layout_before, p.layout_after, last.layout_before, last.layout_after);
			both(p.rails_before, p.rails_after, last.rails_before, last.rails_after);
			both(p.streets_before, p.streets_after, last.streets_before, last.streets_after);
			auto add = [](auto &to, auto &more) { to.insert(to.end(), more.begin(), more.end()); };
			add(p.land, last.land); add(p.woods, last.woods); add(p.scars, last.scars); add(p.opinions, last.opinions);
			p.cost += last.cost;
		}
	}
	if (!c.walls.empty() && !c.more.empty()) {
		Result now = this->PutWalls(player, walls, quays, true, parallel);
		if (!now.message.empty()) return refuse(now);
		if (now.ok) this->past[player].back().tied = true;
		r.tiles.insert(r.tiles.end(), now.tiles.begin(), now.tiles.end());
		r.cost += now.cost;
	}
	if (!c.plots.empty()) {
		Result plots = this->PutPlots(player, first, c.plots);
		if (!plots.ok) return refuse(plots);
		this->past[player].back().tied = true;
	}
	if (!c.rows.empty()) {
		Result trees = this->PlantRows(player, first, c.rows);
		if (!trees.message.empty()) return refuse(trees);
		if (trees.ok) this->past[player].back().tied = true;
		r.cost += trees.cost;
	}
	return r;
}

int World::PlantRow(Woods &woods, const Plan &line, const TreeRow &row, const Network *net) const
{
	const double apart = row.apart / 1000.0, half = row.wide / 2000.0;
	const double a = std::max(0, row.cut_a) / 1000.0, b = line.path.length - std::max(0, row.cut_b) / 1000.0;
	if (b - a < 1) return 0;
	/* A wide strip has more rows, and their trees stand in turn. */
	const int rows = std::max(1, row.wide / 9000);
	int n = 0;
	for (int k = 0; k < rows; k++) {
		const Path way = line.path.Part(a, b).Beside(apart + (k + 0.5 - rows / 2.0) * 2 * half / rows);
		if (way.arcs.empty()) continue;
		std::vector<Vec2> places;
		for (double s = k % 2 ? 8 : 3; s < way.length - 2; s += 10) places.push_back(way.At(s));
		n += woods.PlantRow(places, row.kind, [&](Vec2 p) { return this->FreeForTree(p, net, 1.2); });
	}
	return n;
}

/** Why these rows of trees are not possible, or nothing. */
std::string World::WrongRows(const std::vector<TreeRow> &rows) const
{
	if (rows.empty()) return "";
	if (!this->map) return "There are no woods to work in here.";
	if (rows.size() > 24) return "A line can have at most 12 layers on each side.";
	for (const TreeRow &t : rows) if (std::abs(int64_t(t.apart)) > MOST_BESIDE || t.wide < 1000 || t.wide > MOST_BESIDE || (t.kind >= TreeKind::COUNT && t.kind != TreeKind::Mix)) return "This layer has a wrong size.";
	return "";
}

/** Without a message and not ok: there was no room for a tree. */
Result World::PlantRows(uint8_t player, const Plan &line, const std::vector<TreeRow> &rows)
{
	Result r;
	if (r.message = this->WrongRows(rows); !r.message.empty()) return r;
	Past p;
	this->woods->Log(&p.woods);
	const std::shared_ptr<const Woods> before = this->Trees();
	int n = 0;
	for (const TreeRow &t : rows) n += this->PlantRow(*this->woods, line, t, nullptr);
	this->woods->Log(nullptr);
	if (n == 0) return r;
	const int64_t cost = this->economy->Cost(n * PLANT_PRICE);
	if (r.message = this->CannotPay(cost); !r.message.empty()) { *this->woods = *before; return r; }
	this->woods_copy = nullptr;
	this->Pay(cost, p, r);
	this->Displease(p, line.line[line.line.size() / 2].XY(), n / 3, 250);
	this->Remember(player, std::move(p));
	r.ok = true;
	return r;
}

World::Preview World::Try(const Build &build, uint8_t company) const
{
	Preview out;
	const auto around = this->Around(company);
	out.plans = MakePlans(this->land, *this->net, *this->houses, {build.draft}, around.get());
	Surroundings now;
	if (around) now = *around;
	const Plan &first = out.plans.front();
	if (first.ok && this->map && !build.walls.empty()) {
		out.walls = PlanWalls(this->land, *this->net, first, build.walls, *around);
		out.cost += this->economy->Cost(out.walls.cost);
		if (!out.walls.problem.empty()) { out.problem = out.walls.problem; out.where = out.walls.where; }
		now.strips = std::make_shared<const std::vector<WallBed>>(out.walls.beds);
	}
	if (first.ok && !build.more.empty()) {
		if (first.layout) now.layout = first.layout;
		if (first.rails) now.rails = first.rails;
		if (first.streets) now.streets = first.streets;
		std::vector<Plan> rest = MakePlans(this->land, *first.after, *this->houses, build.more, around ? &now : nullptr);
		out.plans.insert(out.plans.end(), std::make_move_iterator(rest.begin()), std::make_move_iterator(rest.end()));
	}
	for (const Plan &p : out.plans) { out.cost += p.cost; if (!p.ok && out.problem.empty()) { out.problem = p.problem; out.where = p.where; } }
	if (!out.problem.empty() || !this->map) return out;
	if (!build.plots.empty()) out.plots = this->PlotsFor(first, build.plots, out.problem);
	if (build.rows.empty() || !out.problem.empty()) return out;
	Woods woods = *this->Trees();
	for (const TreeRow &t : build.rows) if (t.wide >= 1000 && t.wide <= MOST_BESIDE && std::abs(int64_t(t.apart)) <= MOST_BESIDE) out.trees += this->PlantRow(woods, out.plans.front(), t, out.plans.back().after.get());
	out.cost += this->economy->Cost(out.trees * PLANT_PRICE);
	return out;
}

Result World::Lay(uint8_t player, const Draft &draft, const Parallel &parallel, Plan *keep, const std::vector<WallRow> *rows, WallPlan *walls, std::pair<std::vector<uint32_t>, std::vector<uint32_t>> *shape, Plan *ready)
{
	Result r;
	Plan plan = ready ? std::move(*ready) : MakePlan(this->land, *this->net, *this->houses, draft, this->LookAround({std::shared_ptr<void>(), this->woods.get()}, this->payer).get());
	if (!plan.ok) { r.message = plan.problem; return r; }
	if (rows) {
		*walls = PlanWalls(this->land, *this->net, plan, *rows, *this->LookAround({std::shared_ptr<void>(), this->woods.get()}, this->payer));
		if (!walls->problem.empty()) { r.message = walls->problem; return r; }
	}
	if (r.message = this->CannotPay(plan.cost); !r.message.empty()) return r;
	if (this->ships && !this->ships->ships.empty() && draft.kind != Kind::Canal) if (r.message = this->LocksIn(this->ChartFor({}, *plan.after)); !r.message.empty()) return r;
	r.end = plan.line.back();
	Past p;
	p.net_before = this->net;
	p.net_after = plan.after;
	if (plan.rails && plan.rails != this->railway->Plan()) { p.rails_before = this->railway->Plan(); p.rails_after = plan.rails; }
	if (plan.streets && plan.streets != this->traffic->Plan()) { p.streets_before = this->traffic->Plan(); p.streets_after = plan.streets; }
	p.Cut(plan.split, *plan.after);
	this->SetNet(plan.after, plan.rails, plan.split, plan.streets);
	if (plan.layout && plan.layout != this->stations->Plan()) { p.layout_before = this->stations->Plan(); p.layout_after = plan.layout; this->Platforms(plan.layout); }
	this->Pay(plan.cost, p, r);
	if (shape) {
		auto &[edges, nodes] = *shape;
		for (auto &[old, parts] : plan.split) if (std::erase(edges, old)) for (uint32_t id : parts) if (std::find(plan.fresh.begin(), plan.fresh.end(), id) == plan.fresh.end()) edges.push_back(id);
		edges.insert(edges.end(), plan.fresh.begin(), plan.fresh.end());
		nodes.insert(nodes.end(), plan.touched.begin(), plan.touched.end());
	} else FitLand(this->land, *this->net, plan.fresh, plan.touched, parallel, p.land);
	if (keep) *keep = plan;
	if (this->woods) {
		if (plan.trees > 0) this->Displease(p, plan.line[plan.line.size() / 2].XY(), -plan.trees, 150);
		this->woods->Log(&p.woods);
		this->scars.Log(&p.scars);
		for (uint32_t id : plan.fresh) {
			const Edge &e = *this->net->GetEdge(id);
			this->woods->ClearAlong(e.Open(), TreeRoom(e));
			std::vector<Vec2> ground;
			for (size_t i = 0; i < e.line.size(); i++) if (!e.bridge[i]) ground.push_back(e.line[i]);
			this->scars.MarkAlong(ground, RulesOf(e).flat + 7, this->woods->month);
		}
		this->woods->Log(nullptr);
		this->scars.Log(nullptr);
		this->woods_copy = nullptr;
	}
	this->FollowTrains(plan.split);
	AddTiles(r, p.land);
	this->Remember(player, std::move(p));
	r.ok = true;
	return r;
}

bool World::TrainOn(uint32_t edge) const
{
	for (const Train &t : this->trains) for (Train::Part p : t.path) if (p.edge == edge) return true;
	return this->railway && this->railway->Holds(edge);
}

Target FindTarget(const Network &net, const std::vector<House> &houses, Vec2 p, const Surroundings *around)
{
	if (around && around->buildings) if (BuildingPtr b = around->buildings->At(p, 0.5)) { Target t; t.building = b->id; return t; }
	if (around && around->layout) if (uint32_t part = PartAt(*around->layout, p, 0.3)) { Target t; t.platform = part; return t; }
	if (around && around->rails) for (auto &[id, d] : around->rails->depots) if (InDepot(d, p, 0.3)) { Target t; t.depot = id; return t; }
	if (around && around->streets) for (auto &[id, y] : around->streets->yards) if (InYard(y, p, 0.3)) { Target t; t.yard = id; return t; }
	if (around && around->harbours) {
		for (auto &[id, y] : around->harbours->yards) { Harbours one; one.yards[id] = y; if (OnHarbour(one, p, 0.3)) { Target t; t.harbour = id; return t; } }
		for (auto &[id, b] : around->harbours->buoys) if ((b.p - p).Length() < 8) { Target t; t.harbour = id; return t; }
	}
	Hit road = net.Nearest(p, 11, Kind::Road, true), track = net.Nearest(p, 5, Kind::Track, true);
	if (around && around->lands && !(road.edge && road.distance <= RulesOf(*net.GetEdge(road.edge)).side) && track.distance > 2.3) if (const uint32_t wall = WallAt(*around->lands, p, 1.6)) { Target t; t.wall = wall; return t; }
	const Hit canal = net.Nearest(p, CANAL_HALF + 3, Kind::Canal);
	const double beside = road.edge ? RulesOf(*net.GetEdge(road.edge)).side : 0;
	if (road.distance > std::max(8.0, beside)) road = {};
	Target t;
	double near = 9;
	if (road.distance > beside && track.distance > 3) for (size_t i = 0; i < houses.size(); i++) {
		double d = (houses[i].p.XY() - p).Length();
		if (d < near) { near = d; t.house = int(i); }
	}
	if (t.house < 0) t.edge = track.distance <= road.distance ? track.edge : road.edge;
	if (t.house < 0 && !t.edge) t.edge = canal.edge; // A bridge above it comes first.
	return t;
}

void World::DropEdge(Network &now, const Edge &e, std::vector<uint32_t> &touched) const
{
	now.RemoveEdge(e.id);
	if (e.kind == Kind::Road) {
		for (uint32_t node : {e.a, e.b}) if (now.GetNode(node)) { UpdateCuts(now, node); touched.push_back(node); }
		return;
	}
	/* Roads that crossed this track are ordinary roads again. */
	Vec2 lo = e.line[0], hi = lo;
	for (Vec2 q : e.line) { lo = {std::min(lo.x, q.x), std::min(lo.y, q.y)}; hi = {std::max(hi.x, q.x), std::max(hi.y, q.y)}; }
	for (uint32_t id : now.Near(lo.x, lo.y, hi.x, hi.y)) {
		const Edge &other = *now.GetEdge(id);
		if (other.crossings.empty()) continue;
		auto copy = std::make_shared<Edge>(other);
		std::erase_if(copy->crossings, [&](double s) {
			Vec2 q = other.path.At(s);
			for (Vec2 v : e.line) if ((v - q).Length() < 2.5) return true;
			return false;
		});
		if (copy->crossings.size() != other.crossings.size()) now.Replace(copy);
	}
}

/** Brushes may work again where these lines were. */
void World::FreeLand(const std::vector<EdgePtr> &gone, std::vector<LandChange> &log)
{
	std::vector<Channel> dry;
	std::set<uint32_t> joined;
	std::map<uint32_t, double> ends; ///< Crossings and ends of bridges, and how far the ground around them was not that of the lines alone.
	for (const EdgePtr &e : gone) {
		this->FreeGround({CorridorOf(*e)}, log);
		if (e->kind != Kind::Canal) for (const bool first : {true, false}) {
			const size_t n = e->bridge.size();
			const double cut = first ? e->cut_a : e->cut_b;
			bool bridge = false;
			for (size_t k = 0; k < std::min<size_t>(3, n); k++) bridge |= e->bridge[first ? k : n - 1 - k] == uint8_t(Bed::Bridge);
			if (cut > 0 || bridge) { double &far = ends[first ? e->a : e->b]; far = std::max(far, cut + 12); }
		}
		if (e->kind != Kind::Canal) continue;
		dry.push_back(ChannelOf(*e));
		for (Vec2 q : {e->line.front(), e->line.back()}) for (uint32_t id : this->net->Near(q.x - 30, q.y - 30, q.x + 30, q.y + 30)) if (this->net->GetEdge(id)->kind == Kind::Canal) joined.insert(id);
	}
	/* The surface of a crossing can lie lower than its lines, and the end of a bridge has no ground. What stays there gets ground of its own again. */
	std::vector<Corridor> bare;
	std::vector<uint32_t> nodes;
	for (auto [node, far] : ends) if (const Node *at = this->net->GetNode(node)) {
		nodes.push_back(node);
		for (uint32_t id : at->edges) {
			const Edge &e = *this->net->GetEdge(id);
			if (e.kind == Kind::Canal) continue;
			const Corridor all = CorridorOf(e);
			for (const bool first : {true, false}) {
				if ((first ? e.a : e.b) != node) continue;
				const double cut = first ? e.cut_a : e.cut_b;
				Corridor c{{}, {}, all.half_width, all.drop};
				for (size_t k = 0; k < all.line.size() && double(k) * e.Spacing() < far; k++) if (double(k) * e.Spacing() >= cut) {
					const size_t i = first ? k : all.line.size() - 1 - k;
					c.line.push_back(all.line[i]);
					c.bridge.push_back(all.bridge[i]);
				}
				if (!c.line.empty()) bare.push_back(std::move(c));
			}
		}
	}
	if (!bare.empty()) FitLand(this->land, *this->net, {}, nodes, this->Workers(), log, bare);
	if (dry.empty()) return;
	this->land.Drain(dry, log);
	/* The canals that it joined keep their water. */
	std::vector<Channel> wet;
	for (uint32_t id : joined) wet.push_back(ChannelOf(*this->net->GetEdge(id)));
	this->land.Dig(wet, this->Workers(), log);
}

/** A house of a town, after its council has agreed. */
Result World::PullDown(uint8_t player, BuildingPtr b)
{
	Result r;
	const Vec2 at = b->p.XY();
	const int64_t cost = this->economy->Cost(PullPrice(*b));
	if (b->great != GreatStep::None) { r.message = b->great == GreatStep::Wished ? "The town keeps this place free for its great work." : "Nobody can take down a great work."; return r; }
	if (r.message = this->CannotPay(cost); !r.message.empty()) return r;
	Past p;
	p.building = b;
	for (int y = (int(b->p.y - LONGEST) + REGION_HALF) / TILE; y <= (int(b->p.y + LONGEST) + REGION_HALF) / TILE; y++) for (int x = (int(b->p.x - LONGEST) + REGION_HALF) / TILE; x <= (int(b->p.x + LONGEST) + REGION_HALF) / TILE; x++) p.ground.push_back({y * TILE_COUNT + x, this->land.At(y * TILE_COUNT + x)});
	this->scars.Log(&p.scars);
	this->Demolish(*b);
	this->scars.Log(nullptr);
	this->towns->Count(b->town, this->economy->clock.day);
	this->Displease(p, at, -30 - (b->Homes() + b->Jobs()) - (SpecOf(b->kind).once ? 150 : 0), 0);
	this->Pay(cost, p, r);
	this->Remember(player, std::move(p));
	r.ok = true;
	return r;
}

Result World::Run(uint8_t player, const Remove &c, const Parallel &parallel)
{
	Result r;
	Vec2 at{c.x / 1000.0, c.y / 1000.0};
	auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, this->payer);
	Target target = FindTarget(*this->net, *this->houses, at, around.get());
	if (this->story.remove_all) if (const uint8_t owner = this->OwnerOf(target); owner && owner != this->payer && this->economy->companies.contains(owner)) {
		/* In the name of the owner, who also pays. */
		const uint8_t me = this->payer;
		this->payer = owner;
		r = this->Run(player, c, parallel);
		this->payer = me;
		return r;
	}
	if (target.platform) return this->RemovePlatform(player, target.platform, at);
	if (target.depot) { BuildRails b; b.draft.tool = RailTool::Remove; b.draft.ax = c.x; b.draft.ay = c.y; return this->Run(player, b, parallel); }
	if (target.yard) { BuildRoads b; b.draft.tool = RoadTool::Remove; b.draft.x = c.x; b.draft.y = c.y; return this->Run(player, b, parallel); }
	if (target.harbour) return this->Run(player, BuildHarbour{{HarbourTool::Remove, c.x, c.y}}, parallel);
	if (target.building) {
		if (r.message = this->Council(at, "demolishing"); !r.message.empty()) return r;
		return this->PullDown(player, this->towns->buildings.Find(target.building, at));
	}
	if (target.wall) return this->DropWalls(player, {target.wall}, {-1e9, -1e9}, {1e9, 1e9});
	if (target.edge == 0 && target.house < 0) {
		if (const Landmark *l = MarkAt(this->map.get(), this->lands.get(), at, 0)) return this->DropMark(player, *l);
		r.message = "There is nothing to remove here.";
		return r;
	}
	if (target.edge) if (r.message = this->NotYours(this->net->GetEdge(target.edge)->owner); !r.message.empty()) return r;
	if (target.edge && this->stations && HoldsStop(*this->stations->Plan(), target.edge)) { r.message = "There is a platform or a stop here. Remove that first."; return r; }
	if (target.edge && this->towns && this->net->GetEdge(target.edge)->kind == Kind::Road && this->net->GetEdge(target.edge)->owner == 0) if (r.message = this->Council(at, "demolishing"); !r.message.empty()) return r;
	int64_t cost = 0;
	if (this->economy) {
		cost = this->economy->Cost(target.house >= 0 ? 800000 : std::llround(this->net->GetEdge(target.edge)->Length()) * 5000);
		if (r.message = this->CannotPay(cost); !r.message.empty()) return r;
	}
	Past p;
	p.net_before = p.net_after = this->net;
	p.houses_before = p.houses_after = this->houses;
	if (target.house >= 0) {
		auto left = std::make_shared<std::vector<House>>(*this->houses);
		left->erase(left->begin() + target.house);
		this->houses = p.houses_after = left;
		if (!this->economy) cost = 800000;
		if (this->woods) { this->scars.Log(&p.scars); this->scars.MarkAlong({(*p.houses_before)[target.house].p.XY()}, 12, this->woods->month); this->scars.Log(nullptr); }
	} else {
		EdgePtr e = this->net->edges[target.edge];
		if (r.message = this->InUse(*e, true); !r.message.empty()) return r;
		auto now = std::make_shared<Network>(*this->net);
		std::vector<uint32_t> touched;
		this->DropEdge(*now, *e, touched);
		p.net_after = now;
		RailsPtr rails;
		if (this->railway && e->kind == Kind::Track) if (rails = WithoutEdge(this->railway->Plan(), e->id); rails->signals.size() == this->railway->Plan()->signals.size() && rails->shuts.size() == this->railway->Plan()->shuts.size()) rails = nullptr;
		if (rails) { p.rails_before = this->railway->Plan(); p.rails_after = rails; }
		this->SetNet(now, rails);
		this->FreeLand({e}, p.land);
		if (this->towns && e->kind == Kind::Road && e->owner == 0) this->Displease(p, at, -25, 0);
		FitLand(this->land, *now, {}, touched, parallel, p.land);
		if (!this->economy) cost = std::llround(e->Length()) * 5000;
		if (this->woods) { this->scars.Log(&p.scars); this->scars.MarkAlong(e->Open(), RulesOf(*e).flat + 3, this->woods->month); this->scars.Log(nullptr); }
	}
	this->Pay(cost, p, r);
	AddTiles(r, p.land);
	this->Remember(player, std::move(p));
	r.ok = true;
	return r;
}

/** Changes some edges without moving them, as one step for undo. */
void World::Change(uint8_t player, const std::vector<std::shared_ptr<Edge>> &now, int64_t cost, Result &r)
{
	Past p;
	p.net_before = this->net;
	auto net = std::make_shared<Network>(*this->net);
	for (const auto &e : now) net->Replace(e);
	p.net_after = net;
	this->SetNet(net);
	this->Pay(cost, p, r);
	this->Remember(player, std::move(p));
	r.ok = true;
}

Result World::Run(uint8_t player, const NewBridge &c, const Parallel &)
{
	Result r;
	const Vec2 at{c.x / 1000.0, c.y / 1000.0};
	Hit hit;
	for (Kind kind : {Kind::Road, Kind::Track}) if (Hit h = this->net->Nearest(at, 9, kind); h.edge && this->net->GetEdge(h.edge)->OnBridge(h.s) && (hit.edge == 0 || this->net->GetEdge(h.edge)->Z(h.s) > this->net->GetEdge(hit.edge)->Z(hit.s))) hit = h;
	if (hit.edge == 0) { r.message = "There is no bridge here."; return r; }
	auto e = std::make_shared<Edge>(*this->net->GetEdge(hit.edge));
	if (r.message = this->NotYours(e->owner); !r.message.empty()) return r;
	if (c.kind == BridgeKind::Auto || !Known(c.kind)) { r.message = "Choose a kind of bridge."; return r; }
	if (c.kind == e->bridge_kind) { r.message = "This bridge is of that kind already."; return r; }
	if (this->economy && e->owner == 0 && SpecOf(c.kind).speed < SpecOf(e->bridge_kind).speed) { r.message = "The town does not want a worse bridge."; return r; }
	double longest = 0, highest = 0, metres = 0;
	std::vector<Vec3> high_line;
	for (size_t i = 0; i < e->line.size(); i++) high_line.push_back({e->line[i].x, e->line[i].y, e->z[i]});
	const Rules &rules = RulesOf(*e);
	for (size_t i = 0, from = 0; i < e->line.size(); i++) {
		if (e->bridge[i] != uint8_t(Bed::Bridge)) { from = i + 1; continue; }
		const double high = e->z[i] - rules.drop - this->land.Height(e->line[i].x, e->line[i].y);
		longest = std::max(longest, double(i - from + 1) * e->Spacing());
		highest = std::max(highest, high);
		metres += e->Spacing() * (0.68 + 0.04 * std::max(0.0, high));
	}
	if (r.message = Unfit(c.kind, this->economy ? this->economy->Today().year : 1930, longest, highest, RoomBeside(*this->net, DeckHalf(e->kind, e->road), high_line, e->bridge, e->id)); !r.message.empty()) return r;
	int64_t cost = std::llround(metres) * rules.bridge / 1000 * SpecOf(c.kind).price;
	if (this->economy) cost = this->economy->Cost(cost);
	if (r.message = this->CannotPay(cost); !r.message.empty()) return r;
	if (!e->leaves.empty() && !CanOpen(c.kind)) { r.message = std::string(SpecOf(c.kind).name) + " cannot open for ships."; return r; }
	e->bridge_kind = c.kind;
	this->Change(player, {e}, cost, r);
	return r;
}

Result World::Run(uint8_t player, const ChangeRail &c, const Parallel &)
{
	Result r;
	const RailSpec &spec = SpecOf(c.rail);
	if (spec.from == 0) { r.message = std::string(spec.name) + " is not possible yet."; return r; }
	if (this->economy && this->economy->Today().year < spec.from) { r.message = std::string(spec.name) + ": not before " + std::to_string(spec.from) + "."; return r; }
	const Vec2 low{std::min(c.ax, c.bx) / 1000.0, std::min(c.ay, c.by) / 1000.0}, high{std::max(c.ax, c.bx) / 1000.0, std::max(c.ay, c.by) / 1000.0};
	std::vector<std::shared_ptr<Edge>> now;
	int foreign = 0, busy = 0;
	int64_t cost = 0;
	auto take = [&](const Edge &e) {
		if (e.kind != Kind::Track || e.rail == c.rail) return;
		if (!this->NotYours(e.owner).empty()) { foreign++; return; }
		/* Wires can go up above running trains. */
		if (!Carries(c.rail, e.rail) && this->TrainOn(e.id)) { busy++; return; }
		now.push_back(std::make_shared<Edge>(e));
		now.back()->rail = c.rail;
		cost += std::llround(e.Length()) * (std::abs(spec.extra - SpecOf(e.rail).extra) + 5000);
	};
	if ((high - low).Length() < 3) { if (Hit h = this->net->Nearest(low, 5, Kind::Track, true); h.edge) take(*this->net->GetEdge(h.edge)); }
	else for (uint32_t id : this->net->Near(low.x, low.y, high.x, high.y)) {
		const Edge &e = *this->net->GetEdge(id);
		if (std::any_of(e.line.begin(), e.line.end(), [&](Vec2 p) { return p.x >= low.x && p.y >= low.y && p.x <= high.x && p.y <= high.y; })) take(e);
	}
	if (now.empty()) { r.message = foreign ? "This track belongs to another company." : busy ? "A train is on this track, or on its way there. Try again when it has passed." : "There is no other track here."; return r; }
	/* Trains that stand in a depot there could never come out again. Others may lose a place where they have to go. */
	Railway::Changed changed;
	std::string warning;
	if (this->railway) {
		std::vector<uint32_t> edges;
		for (const auto &e : now) edges.push_back(e->id);
		changed = this->railway->Changing(edges, c.rail);
		if (!changed.shut.empty()) { r.message = "In a depot on this track, trains would be shut in: " + changed.Names(changed.shut, *this->railway) + ". Sell them first, or leave the depot out."; return r; }
		if (!changed.lost.empty()) warning = "Trains that cannot use this track any more and have orders here: " + changed.Names(changed.lost, *this->railway) + ".";
	}
	if (this->economy) cost = this->economy->Cost(cost);
	if (r.message = this->CannotPay(cost); !r.message.empty()) return r;
	this->Change(player, now, cost, r);
	if (!r.ok) return r;
	if (busy) r.message = std::to_string(busy) + " stretches were left out, because trains are on them.";
	if (!warning.empty()) r.message += (r.message.empty() ? "" : " ") + warning;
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
	auto &list = this->past[player];
	/* Things that were built together also go together. */
	std::vector<Command> commands;
	for (size_t i = list.size(); i-- > 0;) if (!list[i].tied) { commands = list[i].commands; break; }
	Result r = this->TakeBack(player);
	if (r.ok && !commands.empty()) this->again[player].push_back({this->tick, std::move(commands)});
	return r;
}

Result World::Run(uint8_t player, const Redo &, const Parallel &parallel)
{
	Result r;
	auto &list = this->again[player];
	if (list.empty()) { r.message = "There is nothing to do again."; return r; }
	if (this->map && this->tick - list.back().tick > UNDO_STEPS) { list.clear(); r.message = "It is too late to do this again."; return r; }
	const Again now = list.back();
	list.pop_back();
	for (const Command &c : now.commands) {
		if (c.company != this->payer) { r.message = "Another company built this."; return r; }
		this->running = &c;
		Result next = std::visit([&](const auto &what) { return this->Run(player, what, parallel); }, c.what);
		r.ok |= next.ok;
		r.cost += next.cost;
		r.tiles.insert(r.tiles.end(), next.tiles.begin(), next.tiles.end());
		r.end = next.end;
		if (!next.ok) { r.message = next.message; break; }
	}
	return r;
}

/** Undoes the last thing, with everything that is tied to it. */
/** Remembers what was cut, so that whoever is on it can stay there when this is undone. After: with all pieces of it. */
void World::Past::Cut(const std::map<uint32_t, std::vector<uint32_t>> &split, const Network &after)
{
	for (auto &[id, parts] : split) {
		/* A piece of a longer line may cut what an earlier one has cut. */
		const auto cut = this->joined.find(id);
		const uint32_t whole = cut == this->joined.end() ? id : cut->second.edge;
		double at = cut == this->joined.end() ? 0 : cut->second.at;
		for (uint32_t part : parts) if (const Edge *e = after.GetEdge(part)) { this->joined[part] = {whole, at, e->Length(), false}; at += e->Length(); }
	}
}

Result World::TakeBack(uint8_t player)
{
	Result r;
	auto &list = this->past[player];
	if (list.empty()) { r.message = "There is nothing to undo."; return r; }
	if (this->map && this->tick - list.back().tick > UNDO_STEPS) { list.clear(); r.message = "It is too late to undo this. Demolish it if it has to go."; return r; }
	Past &p = list.back();
	if (this->map && p.company != this->payer) { r.message = "Another company built this."; return r; }
	/* Towns and other players go on building. That does not matter, as long as nothing depends on what goes. */
	NetworkPtr back = p.net_before;
	if (p.net_after && p.net_after != this->net && this->map) back = p.net_after == p.net_before ? this->net : this->net->Without(*p.net_before, *p.net_after);
	if (p.building) for (const BuildingPtr &o : this->towns->buildings.Near(p.building->p.XY() - Vec2{LONGEST * 2, LONGEST * 2}, p.building->p.XY() + Vec2{LONGEST * 2, LONGEST * 2})) if (Overlap(*o, *p.building, -0.1)) { r.message = "Something else was built here, so it cannot be undone any more."; return r; }
	std::vector<Vec2> lines;
	if (p.building) for (uint32_t id : this->net->Near(p.building->p.x - LONGEST, p.building->p.y - LONGEST, p.building->p.x + LONGEST, p.building->p.y + LONGEST)) {
		const Edge &e = *this->net->GetEdge(id);
		for (size_t i = 0; i < e.line.size(); i++) if (!e.bridge[i]) lines.push_back(e.line[i]);
		for (size_t i = 0; i < e.line.size(); i++) if (!e.bridge[i] && p.building->Distance(e.line[i]) < RulesOf(e).side) { r.message = "Something else was built here, so it cannot be undone any more."; return r; }
	}
	const bool same = std::all_of(p.ground.begin(), p.ground.end(), [&](const auto &g) { return this->land.At(g.first) == g.second; });
	if (p.building && !same) {
		/* Its ground is made anew. A road or track that came beside it meanwhile must keep its own. */
		std::vector<double> was;
		for (Vec2 q : lines) was.push_back(this->land.Height(q.x, q.y));
		std::vector<LandChange> log;
		this->land.Level({PadOf(*p.building)}, false, this->Workers(), log);
		bool moved = false;
		for (size_t i = 0; i < lines.size(); i++) moved |= std::abs(this->land.Height(lines[i].x, lines[i].y) - was[i]) > 0.05;
		std::vector<int> tiles;
		this->land.Restore(log, tiles);
		if (moved) { r.message = "Something else was built here, so it cannot be undone any more."; return r; }
	}
	if ((p.net_after && p.net_after != this->net && (!this->map || !back)) || (p.houses_after && p.houses_after != this->houses)) { r.message = "Something else was built after this, so it cannot be undone any more."; return r; }
	LayoutPtr platforms = this->stations ? this->stations->Plan() : nullptr;
	if (p.layout_after) {
		platforms = LayoutWithout(platforms, *p.layout_before, *p.layout_after);
		if (!platforms) { r.message = "The station has changed after this, so it cannot be undone any more."; return r; }
		for (auto &[id, b] : this->stations->Plan()->berths) if (!platforms->berths.contains(id) && this->stations->Busy(id)) { r.message = "A vehicle stands at this station. Try again when it has left."; return r; }
		if (r.message = this->traffic->Danger(*platforms); !r.message.empty()) return r;
		if (r.message = this->ships->Danger(*platforms); !r.message.empty()) return r;
		if (r.message = this->planes->Danger(*platforms); !r.message.empty()) return r;
		for (auto &[id, s] : platforms->slabs) if (s.field.size && !this->stations->Plan()->slabs.contains(id)) {
			auto around = this->LookAround(nullptr, rv::ItemOf(platforms->owners, s.station));
			around->year = FieldOf(s.field.size).from;
			const FieldGround ground = GroundFor(this->Here(), around.get(), {(s.line.front() + s.line.back()) * 0.5, (s.line.back() - s.line.front()).Unit(), s.field, s.field.mirror});
			if (!ground.problem.empty()) { r.message = "Something else was built here, so it cannot be undone any more."; return r; }
		}
		for (auto &[id, b] : platforms->berths) if (!this->stations->Plan()->berths.contains(id) && !this->economy->companies.contains(rv::ItemOf(platforms->owners, b.station))) { r.message = "This company no longer exists."; return r; }
	}
	if (back && platforms && !this->Holds(*platforms, back == p.net_before && !p.net_before ? *this->net : *back)) { r.message = "There is a platform or a stop here. Remove that first."; return r; }
	RailsPtr rails = this->railway ? this->railway->Plan() : nullptr;
	if (p.rails_after) {
		rails = RailsWithout(rails, *p.rails_before, *p.rails_after);
		if (!rails) { r.message = "The signals or depots have changed after this, so it cannot be undone any more."; return r; }
		if (r.message = this->railway->Danger(rails); !r.message.empty()) return r;
		for (auto &[id, d] : rails->depots) if (!this->economy->companies.contains(d.company)) { r.message = "This company no longer exists."; return r; }
		/* The ground of a depot that comes back must still be free. */
		for (auto &[id, d] : rails->depots) if (!this->railway->Plan()->depots.contains(id)) if (!this->FreeForDepot(d)) { r.message = "Something else was built here, so it cannot be undone any more."; return r; }
	}
	StreetsPtr streets = this->traffic ? this->traffic->Plan() : nullptr;
	if (p.streets_after) {
		streets = StreetsWithout(streets, *p.streets_before, *p.streets_after);
		if (!streets) { r.message = "The depots have changed after this, so it cannot be undone any more."; return r; }
		if (r.message = this->traffic->Danger(streets); !r.message.empty()) return r;
		for (auto &[id, y] : streets->yards) if (!this->economy->companies.contains(y.company)) { r.message = "This company no longer exists."; return r; }
		for (auto &[id, y] : streets->yards) if (!this->traffic->Plan()->yards.contains(id)) if (!this->FreeForYard(y)) { r.message = "Something else was built here, so it cannot be undone any more."; return r; }
	}
	if (streets && !FitsOn(*streets, p.net_before && back ? *back : *this->net)) { r.message = "There is a waypoint or a depot here. Remove that first."; return r; }
	if (rails && !FitsOn(*rails, p.net_before && back ? *back : *this->net)) { r.message = "There is a signal, a waypoint or a depot here. Remove that first."; return r; }
	HarboursPtr harbours;
	if (p.harbours_after) {
		harbours = HarboursWithout(this->ships->Harbour(), *p.harbours_before, *p.harbours_after);
		if (!harbours) { r.message = "The shipyards have changed after this, so it cannot be undone any more."; return r; }
		if (r.message = this->ships->Danger(*harbours); !r.message.empty()) return r;
		for (auto &[id, y] : harbours->yards) if (!this->economy->companies.contains(y.company)) { r.message = "This company no longer exists."; return r; }
		for (auto &[id, y] : harbours->yards) if (!this->ships->Harbour()->yards.contains(id)) if (!this->FreeForShipyard(y)) { r.message = "Something else was built here, so it cannot be undone any more."; return r; }
	}
	/* Whoever is on a road or track that was cut stays there: only the new pieces have to be empty. */
	std::map<uint32_t, MovedTo> joined;
	if (back) for (auto &[id, m] : p.joined) if (this->net->GetEdge(id) && !back->GetEdge(id) && back->GetEdge(m.edge)) joined[id] = m;
	if (p.net_after && p.net_after != p.net_before) {
		if (this->map) for (size_t id = 1; id < p.net_after->edges.size(); id++) if (EdgePtr e = p.net_after->edges[id]; e && id >= p.net_before->edges.size() && e->kind == Kind::Road && this->net->edges[id] != e) { r.message = "Something else was built after this, so it cannot be undone any more."; return r; }
		for (const Train &t : this->trains) for (Train::Part part : t.path) {
			if (part.edge >= back->edges.size() || back->edges[part.edge] != this->net->edges[part.edge]) { r.message = "A train is on this track. Try again when it has passed."; return r; }
		}
		if (this->ships) if (r.message = this->ships->Danger(*back); !r.message.empty()) return r;
		if (this->railway) for (size_t id = 1; id < this->net->edges.size(); id++) {
			const EdgePtr &e = this->net->edges[id];
			if (!e || (id < back->edges.size() && back->edges[id] == e) || (e->kind == Kind::Track && joined.contains(uint32_t(id)))) continue;
			/* Another kind of bridge below the same track came while trains were on it, so it may go that way too. */
			if (const Edge *old = back->GetEdge(uint32_t(id)); old && old->bridge_kind != e->bridge_kind && old->rail == e->rail && old->bridge == e->bridge && old->line == e->line && old->z == e->z) continue;
			if (r.message = this->InUse(*e, false); !r.message.empty()) return r;
		}
		if (this->traffic) {
			if (r.message = this->traffic->Danger(*back, &joined); !r.message.empty()) return r;
		}
	}
	/* A road that was made narrower needs its old room again. */
	if (p.net_after && back) for (size_t id = 1; id < std::min(this->net->edges.size(), back->edges.size()); id++) {
		const EdgePtr &now = this->net->edges[id], &old = back->edges[id];
		if (!now || !old || now == old || old->kind != Kind::Road) continue;
		Vec3 where;
		if (platforms && !StopsFit(*platforms, *old)) { r.message = "A stop was built here, so it cannot be undone any more."; return r; }
		if (RulesOf(*old).side > RulesOf(*now).side && NoRoom(*back, *this->houses, *old, this->LookAround({std::shared_ptr<void>(), this->woods.get()}, this->payer).get(), where)) { r.message = "Something else was built here, so it cannot be undone any more."; return r; }
	}
	if (!p.marks_made.empty() || !p.marks_gone.empty() || !p.marks_map.empty()) {
		for (const MarkPtr &l : p.marks_made) if (!this->lands->marks.contains(Lands::KeyOf(*l))) { r.message = "This is gone already, so it cannot be undone any more."; return r; }
		const auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, this->payer);
		auto free = [&](const Landmark &l) { return MarkProblem(this->Here(), *around, l.kind, l.p).empty(); };
		for (const MarkPtr &l : p.marks_gone) {
			if (l->company && !this->economy->companies.contains(l->company)) { r.message = "This company no longer exists."; return r; }
			if (!free(*l)) { r.message = "Something else was built here, so it cannot be undone any more."; return r; }
		}
		for (uint32_t i : p.marks_map) if (!free(this->map->Landmarks()[i])) { r.message = "Something else was built here, so it cannot be undone any more."; return r; }
	}
	for (auto [at, owner] : p.squares) if (this->lands->At(Lands::MiddleOf(at)) != p.square_owner || (owner && !this->economy->companies.contains(owner))) { r.message = "This land has another owner now, so it cannot be undone any more."; return r; }
	std::vector<LandChange> again_land;
	for (const LandChange &c : p.land) again_land.push_back({c.tile, c.before, this->land.At(c.tile)});
	if (!this->land.Restore(p.land, r.tiles)) { r.message = "The land has changed after this, so it cannot be undone any more."; return r; }
	if (r.message = this->Stranded(p.land, p.net_before ? back.get() : nullptr); !r.message.empty()) {
		for (LandChange &c : again_land) this->land.Load(c.tile, c.after);
		r.tiles.clear();
		return r;
	}
	if (harbours) this->SetHarbours(harbours);
	if (this->map && this->economy->settings[Setting::Flooding]) {
		std::vector<FloodFront> fronts;
		this->land.Refill(r.tiles, fronts);
		this->LetIn(fronts);
	}
	if (p.net_before || p.rails_after || p.streets_after) this->SetNet(p.net_before ? back : this->net, rails, {}, streets, joined);
	if (p.layout_after) this->Platforms(platforms);
	if (p.building) {
		if (same) this->Stand(*p.building); else this->Raise(*p.building);
		this->towns->Count(p.building->town, this->economy->clock.day);
	}
	if (!p.squares.empty()) {
		auto now = std::make_shared<Lands>(*this->lands);
		for (auto [at, owner] : p.squares) if (owner) now->owner[at] = owner; else now->owner.erase(at);
		this->lands = now;
	}
	if (!p.walls_made.empty() || !p.walls_gone.empty()) {
		auto now = std::make_shared<Lands>(*this->lands);
		for (uint32_t id : p.walls_made) now->walls.erase(id);
		for (const WallPtr &w : p.walls_gone) now->walls[w->id] = w;
		this->lands = now;
	}
	if (!p.marks_made.empty() || !p.marks_gone.empty() || !p.marks_map.empty()) {
		auto now = std::make_shared<Lands>(*this->lands);
		for (const MarkPtr &l : p.marks_made) now->marks.erase(Lands::KeyOf(*l));
		for (const MarkPtr &l : p.marks_gone) now->marks[Lands::KeyOf(*l)] = l;
		for (uint32_t i : p.marks_map) now->gone.erase(i);
		this->lands = now;
	}
	if (!p.plots.empty()) std::erase_if(this->towns->districts, [&](const District &d) { return std::find(p.plots.begin(), p.plots.end(), d.id) != p.plots.end(); });
	for (auto [town, change] : p.opinions) this->towns->Judge(town, p.company, -change);
	if (p.houses_before) this->houses = p.houses_before;
	if (this->woods && !p.woods.empty()) { this->woods->Undo(p.woods); this->woods_copy = nullptr; }
	this->scars.Undo(p.scars);
	if (!p.paint.empty()) {
		/* Where somebody painted again after it, that stays. */
		const auto was = this->map->Repainted();
		std::map<int32_t, uint8_t> at;
		for (size_t k = p.paint.size(); k-- > 0;) {
			const Painted::Change &c = p.paint[k];
			const auto known = at.find(c.cell);
			const uint8_t here = known != at.end() ? known->second : was ? was->At(c.cell % (2 * Painted::HALF) - Painted::HALF, c.cell / (2 * Painted::HALF) - Painted::HALF) : uint8_t(0);
			if (here == c.after) at[c.cell] = c.before;
		}
		std::vector<Painted::Change> back;
		for (auto [cell, v] : at) back.push_back({cell, 0, v});
		this->map->Repaint(Painted::With(was.get(), back));
		this->RedrawGround(back, r.tiles);
		this->woods_copy = nullptr;
	}
	if (!p.towns.empty() || !p.works.empty()) this->Unfill(p, r.tiles);
	if (this->economy) this->economy->Post(p.company, Row::Building, -(r.cost = -p.cost)); else this->spent += r.cost = -p.cost;
	const bool tied = p.tied;
	list.pop_back();
	r.ok = true;
	if (tied) {
		Result rest = this->TakeBack(player);
		rest.tiles.insert(rest.tiles.end(), r.tiles.begin(), r.tiles.end());
		rest.cost += r.cost;
		return rest;
	}
	return r;
}

void World::Step(const Parallel *parallel)
{
	this->workers = parallel;
	const size_t old = this->changed.size();
	auto done = [&](Gauge::Part part) { if (this->gauge) this->gauge->Done(part); };
	if (this->gauge) this->gauge->Begin();
	for (Train &t : this->trains) t.Step(*this->net);
	this->tick++;
	if (this->economy) {
		this->economy->Step(*this);
		done(Gauge::Part::Economy);
		this->stations->Step(*this->economy, this->Here());
		for (auto &[id, s] : this->stations->all) if (!s.part_of && (this->tick + id * 37) % MONTH == 0) this->MonthOfSquare(s);
		done(Gauge::Part::Stations);
		this->StepTrains();
		done(Gauge::Part::Traffic);
		this->locks.Step();
		this->NextFlood();
		this->StepDisasters();
		done(Gauge::Part::Water);
		this->StepStory();
		done(Gauge::Part::Story);
		/* Vehicles that load and unload come here. */
		this->TellTowns();
		this->StepTowns();
		done(Gauge::Part::Towns);
		this->StepRivals();
		this->StepScripts();
		done(Gauge::Part::Rivals);
	}
	if (this->woods && this->tick >= MONTH && this->tick % MONTH < WOOD_PARTS) this->NextMonth(int(this->tick % MONTH));
	this->FollowWater({this->changed.begin() + long(old), this->changed.end()});
	done(Gauge::Part::Woods);
	if (this->gauge) this->gauge->End();
	this->workers = nullptr;
}

/* ---------------------------------------------------------------- Money and industries */

void World::Pay(int64_t cents, Past &p, Result &r, Row row)
{
	r.cost = p.cost = cents;
	p.company = this->payer;
	if (!this->economy) { this->spent += cents; return; }
	this->economy->Post(this->payer, row, -cents);
	/* The first thing that a company builds gives it a name. */
	const TownSpot *near = nullptr;
	for (const TownSpot &t : this->spots) if (!near || (t.centre - r.end.XY()).Length() < (near->centre - r.end.XY()).Length()) near = &t;
	if (near && p.net_after) this->economy->Settle(this->payer, near->name);
}

Result World::Run(uint8_t, const EconomyCommand &c, const Parallel &)
{
	Result r;
	if (!this->economy) { r.message = "There is no money here."; return r; }
	Answer a = this->economy->Do(this->payer, c, *this);
	if (a.ok && std::holds_alternative<ChangeSetting>(c)) this->FollowSettings();
	r.ok = a.ok; r.message = a.message; r.cost = a.cost; r.id = a.id;
	return r;
}

Place World::Here() const { return {&this->land, *this->net, *this->houses, this->spots, this->map.get(), this->towns ? &this->towns->buildings : nullptr, this->stations ? this->stations->Plan().get() : nullptr, this->railway ? this->railway->Plan().get() : nullptr, this->traffic ? this->traffic->Plan().get() : nullptr, this->lands.get(), this->ships ? this->ships->Water().get() : nullptr}; }

int World::Fell(Vec2 middle, double radius, int most)
{
	this->woods_copy = nullptr;
	return this->woods->Fell(middle, radius, most, true);
}

/** Headquarters as a site with one part, for everything that has to go around it. */
static SitePtr SiteOf(const Company &c)
{
	auto site = std::make_shared<WorksSite>();
	site->x = c.head.x; site->y = c.head.y; site->turn = c.head.turn; site->id = c.id;
	site->parts.push_back({PartKind::Office, {c.head.x / 1000.0, c.head.y / 1000.0, c.head.z}, c.head.turn, 2 * Headquarters::HALF, 2 * Headquarters::HALF, 10});
	return site;
}

void World::SiteChanged(const Party &party)
{
	SitePtr site;
	if (party.type == Party::Type::Industry) { if (auto i = this->economy->industries.find(party.id); i != this->economy->industries.end()) site = i->second.site; }
	if (party.type == Party::Type::Head) { if (auto c = this->economy->companies.find(uint8_t(party.id)); c != this->economy->companies.end() && c->second.head.built) site = SiteOf(c->second); }
	/* Ships moor at oil rigs. */
	if (party.type == Party::Type::Industry) if (LayoutPtr now = WithRigs(this->stations->Plan(), *this->economy->Sites()); now != this->stations->Plan()) this->Platforms(std::move(now));
	/* Helicopters land on headquarters. */
	if (party.type == Party::Type::Head && this->stations) {
		std::vector<std::pair<uint8_t, Vec2>> heads;
		for (auto &[id, c] : this->economy->companies) if (c.head.built) heads.push_back({id, {c.head.x / 1000.0, c.head.y / 1000.0}});
		if (LayoutPtr now = WithRoofs(this->stations->Plan(), heads); now != this->stations->Plan()) this->Platforms(std::move(now));
	}
	/* What is gone leaves its flat ground behind. */
	if (!site) return;
	std::vector<LandChange> log;
	const Parallel serial = [](int count, const SafeFunction<void(int)> &work) { for (int i = 0; i < count; i++) work(i); };
	this->land.Shape(PadsOf(*site), this->workers ? *this->workers : serial, log);
	for (const LandChange &c : log) this->changed.push_back(c.tile);
	bool head = party.type == Party::Type::Head;
	Vec2 half = head ? Vec2{Headquarters::HALF, Headquarters::HALF} : Vec2{double(SpecOf(site->kind).half_width), double(SpecOf(site->kind).half_depth)};
	double round = half.Length() + 4;
	auto inside = [&](Vec2 p) {
		if (!head) return site->Distance(p) < 3;
		Vec2 q = p - site->Middle(), way{Cos(site->turn), Sin(site->turn)};
		return std::abs(q.Dot(way)) < half.x + 3 && std::abs(q.Dot(way.Left())) < half.y + 3;
	};
	this->woods->Clear(site->Middle() - Vec2{round, round}, site->Middle() + Vec2{round, round}, inside);
	this->scars.Mark(site->Middle() - Vec2{round, round}, site->Middle() + Vec2{round, round}, this->woods->month, inside);
	this->woods_copy = nullptr;
}

std::vector<Corridor> World::PadsNear(Vec2 low, Vec2 high) const
{
	std::vector<Corridor> out;
	if (!this->economy) return out;
	auto add = [&](const SitePtr &s) {
		Vec2 p = s->Middle();
		if (p.x < low.x || p.y < low.y || p.x > high.x || p.y > high.y) return;
		for (Corridor &c : PadsOf(*s)) { c.old = true; out.push_back(std::move(c)); }
	};
	for (const SitePtr &s : *this->economy->Sites()) add(s);
	if (this->map) for (const Landmark *l : MarksIn(*this->map, this->lands.get(), low, high)) for (Corridor &c : PadsOf(*this->map, *l)) { c.old = true; out.push_back(std::move(c)); }
	for (auto &[id, c] : this->economy->companies) if (c.head.built) add(SiteOf(c));
	for (auto &[id, s] : this->stations->Plan()->slabs) {
		const Vec2 p = s.line.front(), far{tune::PLATFORM_MOST, tune::PLATFORM_MOST};
		if (p.x < low.x - far.x || p.y < low.y - far.y || p.x > high.x + far.x || p.y > high.y + far.y) continue;
		for (Corridor &c : PadsOf(s)) { c.old = true; out.push_back(std::move(c)); }
	}
	for (auto &[id, d] : this->railway->Plan()->depots) if (d.p.x > low.x - 40 && d.p.y > low.y - 40 && d.p.x < high.x + 40 && d.p.y < high.y + 40) for (Corridor &c : PadsOf(d)) { c.old = true; out.push_back(std::move(c)); }
	for (auto &[id, y] : this->traffic->Plan()->yards) if (y.p.x > low.x - 40 && y.p.y > low.y - 40 && y.p.x < high.x + 40 && y.p.y < high.y + 40) for (Corridor &c : PadsOf(y)) { c.old = true; out.push_back(std::move(c)); }
	if (this->ships) for (auto &[id, y] : this->ships->Harbour()->yards) if (y.p.x > low.x - 60 && y.p.y > low.y - 60 && y.p.x < high.x + 60 && y.p.y < high.y + 60) for (Corridor &c : PadsOf(y)) { c.old = true; out.push_back(std::move(c)); }
	return out;
}

std::shared_ptr<Surroundings> World::LookAround(std::shared_ptr<const Woods> trees, uint8_t company) const
{
	const bool trees_are_a_copy = trees && trees == this->woods_copy;
	if (!this->map) return nullptr;
	auto out = std::make_shared<Surroundings>();
	out->map = this->map;
	out->company = company;
	out->woods = std::move(trees);
	out->sites = this->economy->Sites();
	if (this->towns) out->buildings = trees_are_a_copy ? this->Homes() : std::shared_ptr<const Buildings>(std::shared_ptr<void>(), &this->towns->buildings);
	for (auto &[id, c] : this->economy->companies) {
		if (c.head.built) out->heads.push_back(SiteOf(c));
		if (company && id != company && this->railway->Welcome(id, company)) out->hosts.insert(id);
	}
	out->layout = this->stations->Plan();
	out->rails = this->railway->Plan();
	out->streets = this->traffic->Plan();
	if (this->ships) out->harbours = this->ships->Harbour();
	if (const Footprints *s = this->footprints.get(); !s || s->of_sites != out->sites || s->of_rails != out->rails || s->of_streets != out->streets || s->of_layout != out->layout) this->footprints = std::make_shared<const Footprints>(out->sites, out->rails, out->streets, out->layout);
	out->footprints = this->footprints;
	out->lands = this->lands;
	out->free = this->Creative();
	out->stops_for_all = this->economy->settings[Setting::StopsForAll] != 0;
	out->level_crossings = this->economy->settings[Setting::LevelCrossings] != 0;
	out->year = this->economy->Today().year;
	out->rate = this->economy->Cost(1000000);
	out->workers = this->workers;
	return out;
}

std::shared_ptr<const Surroundings> World::Around(uint8_t company) const
{
	auto out = this->LookAround(this->Trees(), company);
	if (out) out->workers = nullptr; // It may live longer than they do.
	return out;
}

const char *Surroundings::InTheWay(Vec3 at, double room) const
{
	const Vec2 p = at.XY();
	if (this->buildings && this->buildings->Any(p - Vec2{LONGEST + room, LONGEST + room}, p + Vec2{LONGEST + room, LONGEST + room}, [&](const Building &b) { return b.Closer(p, room) && at.z < b.p.z + 4 + 3.3 * b.floors; })) return "A house";
	const Footprints *quick = room <= Footprints::ROOM ? this->footprints.get() : nullptr;
	auto works = [&](const WorksSite &s) { return std::abs(s.x / 1000.0 - p.x) < 150 && std::abs(s.y / 1000.0 - p.y) < 150 && s.Distance(p) < room; };
	if (quick && quick->of_sites == this->sites) { if (quick->sites.Any(p, works)) return "An industry"; }
	else for (const SitePtr &s : *this->sites) if (works(*s)) return "An industry";
	for (const SitePtr &s : this->heads) {
		Vec2 q = p - s->Middle(), way{Cos(s->turn), Sin(s->turn)};
		if (std::max(std::abs(q.Dot(way)), std::abs(q.Dot(way.Left()))) < Headquarters::HALF + room) return "The headquarters of a company";
	}
	if (const Landmark *l = MarkAt(this->map.get(), this->lands.get(), p, room)) return WhatIs(l->kind);
	auto shed = [&](const Depot &d) { return at.z < d.p.z + 9 && InDepot(d, p, room); };
	if (quick && quick->of_rails == this->rails) { if (quick->depots.Any(p, shed)) return "A depot"; }
	else if (this->rails) for (auto &[id, d] : this->rails->depots) if (shed(d)) return "A depot";
	auto yard = [&](const Yard &y) { return at.z < y.p.z + 9 && InYard(y, p, room); };
	if (quick && quick->of_streets == this->streets) { if (quick->yards.Any(p, yard)) return "A depot"; }
	else if (this->streets) for (auto &[id, y] : this->streets->yards) if (yard(y)) return "A depot";
	if (this->layout && at.z + 5 > FreeAbove(quick && quick->of_layout == this->layout ? *quick->air : *this->layout, p)) return "The free air of an airport";
	if (this->harbours && !this->harbours->yards.empty()) for (auto &[id, y] : this->harbours->yards) if (at.z < y.z + 25 && (p - y.p).Length() < 200 + room) { Harbours one; one.yards[id] = y; if (OnHarbour(one, p, room)) return "A shipyard"; }
	return nullptr;
}

/* ---------------------------------------------------------------- Trees */

std::shared_ptr<const Woods> World::Trees() const
{
	if (this->woods && !this->woods_copy) {
		auto copy = std::make_shared<Woods>(*this->woods);
		copy->Log(nullptr); // The record belongs to the command that runs now. A copy that is put back later must not write in it.
		this->woods_copy = copy;
	}
	return this->woods_copy;
}

bool World::FreeForTree(Vec2 p, const Network *net, double beside) const
{
	if (!net) net = this->net.get();
	if (!this->map->Inside(p.x, p.y, 10) || (!beside && this->land.Kept(int(std::floor(p.x)), int(std::floor(p.y))) > 20)) return false;
	if (beside && this->stations && OnPlatform(*this->stations->Plan(), p, 2.5)) return false;
	double z = this->land.Height(p.x, p.y);
	if (z < 0.8 || this->land.Water(p.x, p.y, z) != Terrain::NO_WATER) return false;
	for (uint32_t id : net->Near(p.x - 15, p.y - 15, p.x + 15, p.y + 15)) if (const Edge &e = *net->GetEdge(id); NearestOf(e, p, false).distance <= (beside ? RulesOf(e).side + beside : TreeRoom(e))) return false;
	for (const House &h : *this->houses) if (std::abs(h.p.x - p.x) < 11 && std::abs(h.p.y - p.y) < 11) return false;
	if (MarkAt(this->map.get(), this->lands.get(), p, 2)) return false;
	for (const SitePtr &s : *this->economy->Sites()) if (s->Distance(p) < 3) return false;
	if (this->towns->buildings.At(p, 2.5) || OnDepot(*this->railway->Plan(), p, 2.5) || OnYard(*this->traffic->Plan(), p, 2.5) || (this->ships && OnHarbour(*this->ships->Harbour(), p, 2.5))) return false;
	return true;
}

void World::NextMonth(int part)
{
	this->woods->NextMonth([this](Vec2 p) { return this->FreeForTree(p); }, part, WOOD_PARTS);
	if (part == 0) this->scars.NextMonth(this->woods->month);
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
	if (r.message = this->NotYours(this->lands->At({c.x / 1000.0, c.y / 1000.0})); !r.message.empty()) return r;
	if ((c.kind >= TreeKind::COUNT && c.kind != TreeKind::Mix) || c.thick < 1 || c.thick > 100) return r;
	Past p;
	this->woods->Log(&p.woods);
	const std::shared_ptr<const Woods> before = this->Trees();
	int n = this->woods->Plant({c.x / 1000.0, c.y / 1000.0}, c.radius / 1000.0, c.kind, c.thick, [this](Vec2 q) { return this->FreeForTree(q); });
	this->woods->Log(nullptr);
	if (n == 0) { r.message = "There is no room for more trees here."; return r; }
	const int64_t cost = this->economy->Cost(n * PLANT_PRICE);
	if (r.message = this->CannotPay(cost); !r.message.empty()) { *this->woods = *before; return r; }
	this->woods_copy = nullptr;
	this->Pay(cost, p, r);
	this->Displease(p, {c.x / 1000.0, c.y / 1000.0}, n / 3, 250 + c.radius / 1000.0);
	this->Remember(player, std::move(p));
	r.ok = true;
	return r;
}

Result World::Run(uint8_t player, const PaintGround &c, const Parallel &)
{
	Result r;
	if (!GoodCircle(this->map.get(), c.x, c.y, c.radius, r)) return r;
	if (!this->Creative()) { r.message = "The ground can only be painted in Creative."; return r; }
	if (!Known(c.paint)) return r; // The list of colours in map_view.cpp and the loader of saved games know no others.
	const Vec2 p{c.x / 1000.0, c.y / 1000.0};
	const double radius = c.radius / 1000.0;
	const auto old = this->map->Repainted();
	const int i0 = int(std::floor(p.x / Painted::CELL)), j0 = int(std::floor(p.y / Painted::CELL)), far = int(radius / Painted::CELL) + 1;
	Past now;
	for (int j = j0 - far; j <= j0 + far; j++) for (int i = i0 - far; i <= i0 + far; i++) {
		const Vec2 q{(i + 0.5) * Painted::CELL, (j + 0.5) * Painted::CELL};
		if ((q - p).Length() > radius || !this->map->Inside(q.x, q.y)) continue;
		const uint8_t was = old ? old->At(i, j) : uint8_t(0);
		if (was != uint8_t(c.paint)) now.paint.push_back({(j + Painted::HALF) * 2 * Painted::HALF + i + Painted::HALF, was, uint8_t(c.paint)});
	}
	r.ok = true;
	if (now.paint.empty()) return r; // It is like that already.
	this->map->Repaint(Painted::With(old.get(), now.paint));
	if (c.paint == GroundPaint::Desert || c.paint == GroundPaint::Rock) { this->woods->Log(&now.woods); this->woods->Fell(p, radius); this->woods->Log(nullptr); }
	this->woods_copy = nullptr;
	this->RedrawGround(now.paint, r.tiles);
	auto &list = this->past[player];
	if (!list.empty() && c.stroke != 0 && list.back().stroke == c.stroke && list.back().company == this->payer) {
		Past &before = list.back();
		before.tick = this->tick;
		if (this->running) before.commands.push_back(*this->running);
		this->remembered++;
		before.paint.insert(before.paint.end(), now.paint.begin(), now.paint.end());
		before.woods.insert(before.woods.end(), now.woods.begin(), now.woods.end());
	} else {
		now.stroke = c.stroke;
		this->Remember(player, std::move(now));
	}
	return r;
}

void World::RedrawGround(const std::vector<Painted::Change> &cells, std::vector<int> &tiles) const
{
	std::set<int> all;
	for (const Painted::Change &c : cells) {
		/* The edge moves a little, see MapPlan::GroundAt. */
		const int x = (c.cell % (2 * Painted::HALF) - Painted::HALF) * Painted::CELL, y = (c.cell / (2 * Painted::HALF) - Painted::HALF) * Painted::CELL;
		for (const int a : {x - 24, x + 32}) for (const int b : {y - 24, y + 32}) if (const int tx = (a + REGION_HALF) / TILE, ty = (b + REGION_HALF) / TILE; tx >= 0 && ty >= 0 && tx < TILE_COUNT && ty < TILE_COUNT) all.insert(ty * TILE_COUNT + tx);
	}
	tiles.insert(tiles.end(), all.begin(), all.end());
}

Result World::Run(uint8_t player, const FellTrees &c, const Parallel &)
{
	Result r;
	if (!GoodCircle(this->map.get(), c.x, c.y, c.radius, r)) return r;
	if (r.message = this->NotYours(this->lands->At({c.x / 1000.0, c.y / 1000.0})); !r.message.empty()) return r;
	Past p;
	this->woods->Log(&p.woods);
	const std::shared_ptr<const Woods> before = this->Trees();
	int n = this->woods->Fell({c.x / 1000.0, c.y / 1000.0}, c.radius / 1000.0);
	this->woods->Log(nullptr);
	if (n == 0) { r.message = "There are no trees here."; return r; }
	const int64_t cost = this->economy->Cost(n * TREE_PRICE);
	if (r.message = this->CannotPay(cost); !r.message.empty()) { *this->woods = *before; return r; }
	this->woods_copy = nullptr;
	this->Pay(cost, p, r);
	this->Displease(p, {c.x / 1000.0, c.y / 1000.0}, -n, 250 + c.radius / 1000.0);
	this->Remember(player, std::move(p));
	r.ok = true;
	return r;
}

/** What makes up a line or a node, for the fingerprints. */
static void AddTo(Hasher &h, const Node &n) { h.Add(n.id); for (double v : {n.p.x, n.p.y, n.p.z}) h.Number(v); for (uint32_t e : n.edges) h.Add(e); }
static void AddTo(Hasher &h, const Edge &edge)
{
	const Edge *e = &edge;
	auto add = [&](uint64_t v) { h.Add(v); };
	auto real = [&](double v) { h.Number(v); };
	add(e->id); add(uint64_t(e->kind)); add(e->a); add(e->b); if (e->owner) add(e->owner); if (e->rail != Rail::Plain) add(1000 + uint64_t(e->rail)); if (e->bridge_kind != BridgeKind::Auto) add(2000 + uint64_t(e->bridge_kind)); if (e->road != RoadKind::Street || e->one_way || e->tram) add(3000 + uint64_t(e->road) * 6 + uint64_t(e->one_way + 1) * 2 + e->tram); if (e->toll) add(4000 + e->toll); real(e->cut_a); real(e->cut_b);
	for (const Arc &a : e->path.arcs) { real(a.start.x); real(a.start.y); real(a.dir.x); real(a.dir.y); real(a.curve); real(a.length); }
	for (double z : e->z) real(z);
	for (uint8_t b : e->bridge) add(b);
	for (double s : e->crossings) real(s);
	for (const Leaf &l : e->leaves) { add(l.id); real(l.s); real(l.half); real(l.room); }
}

uint64_t World::Digest() const
{
	uint64_t h = this->land.Digest();
	auto add = [&](uint64_t v) { h = (h ^ v) * 1099511628211ull; h ^= h >> 29; };
	auto real = [&](double v) { add(std::bit_cast<uint64_t>(v)); };
	add(this->tick);
	add(uint64_t(this->spent));
	Hasher net{};
	net.hash = h;
	for (const NodePtr &n : this->net->nodes) if (n) AddTo(net, *n);
	for (const EdgePtr &e : this->net->edges) if (e) AddTo(net, *e);
	h = net.hash;
	for (const House &p : *this->houses) { real(p.p.x); real(p.p.y); real(p.p.z); real(p.turn); add(p.kind); }
	for (const Train &t : this->trains) { real(t.head); real(t.speed); add(t.pushing); add(uint64_t(t.wait)); add(t.random.state); for (Train::Part p : t.path) add(p.edge * 2 + p.forward); }
	if (this->map) if (const auto paint = this->map->Repainted()) for (auto &[n, square] : paint->squares) { add(uint64_t(n)); for (uint8_t v : *square) add(v); }
	if (this->map) { add(this->map_digest); add(this->woods->Digest()); add(this->scars.Digest()); add(this->economy->Digest()); add(this->towns->Digest()); add(this->stations->Digest()); add(this->railway->Digest()); add(this->traffic->Digest()); add(this->ships->Digest()); add(this->planes->Digest()); { Hasher more; more(this->story, this->disasters, this->rivals); add(more.hash); } if (!this->scripts.all.empty()) { Hasher more; more(this->scripts); add(more.hash); } if (!this->lands->owner.empty() || this->next_sign > 1) { Hasher more; more(*this->lands, this->signs, this->next_sign); if (!this->kept.empty()) more(this->kept); add(more.hash); } if (!this->locks.chambers.empty() || !this->flood.fronts.empty()) { Hasher more; more(this->locks, this->flood); add(more.hash); } if (!this->leaves.states.empty()) { Hasher more; more(this->leaves); add(more.hash); } }
	return h;
}

uint64_t World::Piece(uint32_t number) const
{
	Hasher h;
	h.Add(this->tick);
	const uint32_t n = number % PIECES;
	for (size_t i = n; i < this->net->nodes.size(); i += PIECES) if (this->net->nodes[i]) AddTo(h, *this->net->nodes[i]);
	for (size_t i = n; i < this->net->edges.size(); i += PIECES) if (this->net->edges[i]) AddTo(h, *this->net->edges[i]);
	h.Add(this->land.Digest(n, PIECES));
	if (!this->map) return h.hash;
	for (const auto &[id, c] : this->economy->companies) { h.Add(id); h.Add(uint64_t(c.cash)); h.Add(uint64_t(c.loan)); }
	h.Add(this->economy->random.state);
	if (n % 8 == 0) h.Add(this->economy->Digest());
	if (n % 8 == 2) h.Add(this->towns->Digest());
	if (n % 8 == 4) h.Add(this->stations->Digest());
	if (n % 8 == 6) h.Add(this->railway->Digest());
	if (n % 8 == 7) h.Add(this->traffic->Digest());
	if (n % 8 == 1) h.Add(this->ships->Digest());
	if (n % 8 == 3) h.Add(this->planes->Digest());
	if (n == 1) if (const auto paint = this->map->Repainted()) for (auto &[k, square] : paint->squares) { h.Add(uint64_t(k)); for (uint8_t v : *square) h.Add(v); }
	if (n == 1) { h.Add(this->woods->Digest()); h.Add(this->scars.Digest()); }
	if (n == 3) { h(*this->lands, this->signs, this->next_sign); if (!this->kept.empty()) h(this->kept); }
	if (n == 5) { h(this->locks, this->flood); if (!this->leaves.states.empty()) h(this->leaves); }
	if (n % 16 == 9) { h(this->story, this->disasters, this->rivals); if (!this->scripts.all.empty()) h(this->scripts); }
	return h.hash;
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

World::World(const NewGame &game, const Parallel &parallel) : land(game.map), map(game.map), map_digest(map->Digest()), woods(std::make_unique<Woods>(map))
{
	this->map->Repaint(nullptr); // Of a game before this one on the same map.
	this->net = std::make_shared<Network>();
	this->houses = std::make_shared<const std::vector<House>>();
	Settings settings = game.settings;
	settings[Setting::Climate] = int32_t(this->map->Choices().climate);
	Vec2 half = this->map->Half();
	this->economy = std::make_unique<Economy>(this->map->Choices().seed, settings, Area{-half.x, -half.y, half.x, half.y});
	this->stations = std::make_unique<Stations>(uint64_t(this->map->Choices().seed) * 2654435761u + 5);
	this->railway = std::make_unique<Railway>(uint64_t(this->map->Choices().seed) * 2654435761u + 6);
	this->traffic = std::make_unique<Traffic>(uint64_t(this->map->Choices().seed) * 2654435761u + 7);
	this->workers = &parallel;
	std::vector<LandChange> log;
	for (const Landmark &l : this->map->Landmarks()) {
		this->land.Shape(PadsOf(*this->map, l), parallel, log);
		const Vec2 room{l.Round() + 2, l.Round() + 2};
		this->woods->Clear(l.p - room, l.p + room, [&](Vec2 p) { return (p - l.p).Length() < room.x; });
	}
	this->MakeTowns(game, parallel);
	this->SetNet(this->net);
	this->ships = std::make_unique<Ships>(uint64_t(this->map->Choices().seed) * 2654435761u + 8);
	this->planes = std::make_unique<Planes>(uint64_t(this->map->Choices().seed) * 2654435761u + 9);
	this->railway->Heed(*this->economy); this->traffic->Heed(*this->economy); this->ships->Heed(*this->economy); this->planes->Heed(*this->economy); // For windows that look before the first step.
	this->ships->SetWater(Chart::Make(this->Here(), this->land.Reach(), parallel));
	this->charted = this->net;
	this->charted_layout = this->stations->Plan();
	if (!this->spots.empty()) this->town = this->spots[0].centre;
	this->economy->Do(1, StartCompany{}, *this);
	this->FollowSettings();
	this->disasters.random.state = uint64_t(this->map->Choices().seed) * 2654435761u + 9;
	this->rivals.random.state = uint64_t(this->map->Choices().seed) * 2654435761u + 10;
	this->workers = nullptr;
	this->changed.clear();
}

NewGame TheFirstGame(const Parallel &parallel)
{
	FirstMap first = TheRiverBend();
	NewGame game;
	game.map = MapPlan::Make(first.choices, parallel);
	game.settings[Setting::FirstYear] = first.choices.first_year;
	game.first = {{Works::Farm, first.farm}, {Works::Mill, first.mill}, {Works::ExportPort, first.port}};
	return game;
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
