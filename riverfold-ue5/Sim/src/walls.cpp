// Riverfold: walls and steps along lines. See walls.h.
#include "rv/walls.h"
#include "rv/around.h"
#include "rv/property.h"
#include "rv/world.h"

namespace rv {

static constexpr double WING = 24; // Metres beyond the end of a line in which the land behind a wall goes down.

bool Wall::Healthy() const
{
	if (this->line.size() < 2 || this->line.size() > 20000 || this->wing_a < 0 || this->wing_b < 0 || size_t(this->wing_a) + size_t(this->wing_b) + 1 > this->line.size()) return false;
	for (Vec2 p : this->line) if (!(std::abs(p.x) <= 20000 && std::abs(p.y) <= 20000)) return false;
	return true;
}

/** To the front, at one point of a wall. */
static Vec2 OutAt(const Wall &w, size_t i)
{
	return (w.line[std::min(i + 1, w.line.size() - 1)] - w.line[i ? i - 1 : 0]).Unit().Left() * -1;
}

WallPlan PlanWalls(const Terrain &land, const Network &net, const Plan &plan, const std::vector<WallRow> &rows, const Surroundings &around)
{
	WallPlan out;
	auto fail = [&](Vec3 where, std::string why) { if (out.problem.empty()) { out.problem = std::move(why); out.where = where; } };
	if (rows.empty() || plan.line.size() < 2) return out;
	const Rules &rules = RulesOf(plan.draft.kind, plan.draft.road);
	const int last = int(plan.line.size()) - 1;
	const double step = plan.length / last;
	double cents = 0;
	for (const WallRow &row : rows) {
		const double side = row.apart < 0 ? -1 : 1, wide = std::abs(row.apart / 1000.0), a = std::max(0, row.cut_a) / 1000.0, b = plan.length - std::max(0, row.cut_b) / 1000.0;
		if (wide < rules.side + 0.2) { fail(plan.line[0], "This layer has a wrong size."); return out; }
		auto way = [&](int i) { return plan.path.Direction(std::clamp(i * step, 0.0, plan.length)); };
		auto level = [&](int i) { return plan.line[size_t(i)].z - rules.drop; };
		std::vector<Vec2> front;
		std::vector<uint8_t> free;
		for (int i = 0; i <= last; i++) {
			const Vec2 p = plan.line[size_t(i)].XY() + way(i).Left() * (side * wide);
			front.push_back(p);
			bool good = plan.state[size_t(i)] == 0 && i * step >= a - 0.01 && i * step <= b + 0.01;
			/* Where another road, track or canal goes through, there is a gap. */
			if (good) for (Kind kind : {Kind::Road, Kind::Track, Kind::Canal}) if (const Hit h = net.Nearest(p, 20, kind); h.edge) {
				const Edge &e = *net.GetEdge(h.edge);
				if (e.On(h.s) == Bed::Ground && h.distance < RulesOf(e).side + 1) good = false;
				if (e.On(h.s) == Bed::Water && h.distance < CANAL_HALF + 3) good = false;
			}
			free.push_back(good);
		}
		for (int from = 0; from <= last; from++) {
			if (!free[size_t(from)]) continue;
			int to = from;
			while (to < last && free[size_t(to) + 1]) to++;
			const int first = from;
			from = to;
			if ((to - first) * step < 8) continue;

			WallBed bed;
			bed.side = side; bed.from = rules.side; bed.wide = wide; bed.steps = row.steps;
			/* Whether an older wall goes on here. */
			auto joins = [&](int i, Vec2 onward) {
				if (!around.lands) return false;
				for (auto &[id, w] : around.lands->walls) for (bool end : {false, true}) {
					const size_t k = end ? w->line.size() - 1 - size_t(w->wing_b) : size_t(w->wing_a);
					if (w->company != around.company || (w->line[k] - front[size_t(i)]).Length() > 3 || OutAt(*w, k).Dot(onward.Left() * side) < 0.8) continue;
					out.joined.push_back({id, end});
					return true;
				}
				return false;
			};
			Wall wall;
			wall.company = around.company;
			wall.steps = row.steps;
			std::vector<Vec2> before, after;
			auto beyond = [&](int end, int turn, std::vector<Vec2> &wing) {
				std::vector<WallBed::Point> more;
				const bool old = joins(end, way(end));
				for (int k = 1; k * step <= (old ? 38.0 : WING); k++) {
					const int i = end + k * turn, on = std::clamp(i, 0, last);
					const Vec2 dir = way(on), p = plan.line[size_t(on)].XY() + dir * ((i - on) * step);
					more.push_back({p, dir, level(on), k * step, old, turn < 0});
					if (!old) wing.push_back(p + dir.Left() * (side * wide));
				}
				return more;
			};
			std::vector<WallBed::Point> start = beyond(first, -1, before), end = beyond(to, 1, after);
			bed.points.assign(start.rbegin(), start.rend());
			wall.line.assign(before.rbegin(), before.rend());
			for (int i = first; i <= to; i++) {
				const Vec2 dir = way(i), left = dir.Left() * side, p = front[size_t(i)];
				const double z = level(i), ahead = land.Height(p.x + left.x * 1.5, p.y + left.y * 1.5), high = std::abs(z - ahead);
				const Vec3 where{p.x, p.y, z};
				bed.points.push_back({plan.line[size_t(i)].XY(), dir, z, 0, false, false});
				wall.line.push_back(p);
				if (high > WALL_HIGH) fail(where, "A wall here would be " + std::to_string(int(std::ceil(high))) + " m high, and " + std::to_string(int(WALL_HIGH)) + " m is the most.");
				if (around.map && !around.map->Inside(p.x, p.y, 40)) fail(where, "This is too close to the edge of the map.");
				if (around.ForeignLand(p, 1)) fail(where, "Somebody else has bought this land.");
				if (const char *what = around.InTheWay(where, 1)) fail(where, std::string(what) + " is in the way of the wall.");
				if (around.OnStation(where, 1)) fail(where, "A station is in the way of the wall.");
				out.highest = std::max(out.highest, high);
				cents += step * (double(WALL_PRICE) + high * double(WALL_HEIGHT_PRICE)) * (row.steps ? 1.5 : 1);
				double earth = 0;
				for (double share : {0.2, 0.5, 0.8}) { const Vec2 q = plan.line[size_t(i)].XY() + left * Lerp(rules.side, wide, share); earth += EarthPrice(std::abs(z - land.Height(q.x, q.y))) / 3; }
				cents += earth * step * (wide - rules.side);
			}
			bed.points.insert(bed.points.end(), end.begin(), end.end());
			wall.line.insert(wall.line.end(), after.begin(), after.end());
			wall.wing_a = int32_t(before.size()); wall.wing_b = int32_t(after.size());
			if (side > 0) { std::reverse(wall.line.begin(), wall.line.end()); std::swap(wall.wing_a, wall.wing_b); }
			out.walls.push_back(std::move(wall));
			out.beds.push_back(std::move(bed));
		}
	}
	if (out.walls.empty()) fail(plan.line[0], "There is no room for a wall here.");
	out.cost = std::llround(cents);
	return out;
}

bool WallBed::Holds(Vec2 q, double &level) const
{
	const Point *near = nullptr;
	double best = (this->wide + 3) * (this->wide + 3);
	for (const Point &p : this->points) if (const Vec2 d = q - p.p; d.Dot(d) < best) { best = d.Dot(d); near = &p; }
	if (!near || near->beyond > 0) return false;
	const double out = (q - near->p).Dot(near->dir.Left()) * this->side;
	level = near->level;
	return out > this->from && out < this->wide;
}

std::vector<WallFace> FacesOf(const Terrain &land, const Wall &wall)
{
	std::vector<WallFace> out;
	for (size_t i = 0; i < wall.line.size(); i++) {
		const Vec2 p = wall.line[i], dir = OutAt(wall, i);
		auto high = [&](double far) { const Vec2 q = p + dir * far; return land.Height(q.x, q.y); };
		WallFace f{p, dir, high(-1.5), high(1.5), 0, false};
		if (wall.steps) {
			/* As far as the land goes on in the slope of steps. */
			const double sign = f.foot > f.top ? 1 : -1;
			while (f.run < 2 * WALL_HIGH && std::abs(high(f.run + 1) - (f.top + sign * (f.run + 1) / 2)) < 0.4) f.run += 1;
			f.foot = high(f.run + 1.5);
		}
		f.seen = std::abs(f.top - f.foot) > 0.4;
		out.push_back(f);
	}
	return out;
}

uint32_t WallAt(const Lands &lands, Vec2 p, double reach)
{
	uint32_t best = 0;
	for (auto &[id, w] : lands.walls) for (Vec2 q : w->line) if (const double d = (q - p).Length(); d < std::max(reach, 0.1)) { reach = d; best = id; }
	return best;
}

/** After the first line of a Build is there, and again after the last one. Without a message and not ok: nothing changed. @param quays Water that must stay, as it was before. */
Result World::PutWalls(uint8_t player, const WallPlan &plan, const std::vector<std::pair<Vec2, double>> &quays, bool again, const Parallel &parallel)
{
	Result r;
	const int64_t cost = again ? 0 : this->economy->Cost(plan.cost);
	if (r.message = this->CannotPay(cost); !r.message.empty()) return r;
	/* The land as it was before the first line. */
	std::map<int, TilePtr> before;
	const auto &list = this->past[player];
	for (size_t i = list.size(); i-- > 0;) {
		for (const LandChange &c : list[i].land) before[c.tile] = c.before;
		if (!list[i].tied) break;
	}
	Vec2 low{1e9, 1e9}, high{-1e9, -1e9};
	for (const WallBed &b : plan.beds) for (const WallBed::Point &p : b.points) { low = {std::min(low.x, p.p.x), std::min(low.y, p.p.y)}; high = {std::max(high.x, p.p.x), std::max(high.y, p.p.y)}; }
	std::vector<Corridor> roads;
	for (uint32_t id : this->net->Near(low.x - 110, low.y - 110, high.x + 110, high.y + 110)) roads.push_back(CorridorOf(*this->net->GetEdge(id)));
	Past p;
	this->land.Embank(plan.beds, before, roads, again, parallel, p.land);
	/* The lines on top of it made banks again, over the wall. */
	if (again) {
		if (p.land.empty()) return r;
		if (const std::string no = this->Stranded(p.land); !no.empty()) { std::vector<int> tiles; this->land.Restore(p.land, tiles); r.message = no; return r; }
		for (const LandChange &c : p.land) r.tiles.push_back(c.tile);
		this->Remember(player, std::move(p));
		r.ok = true;
		return r;
	}
	auto back = [&](std::string why) { std::vector<int> tiles; this->land.Restore(p.land, tiles); r.message = std::move(why); return r; };
	for (auto [q, deep] : quays) if (const double now = this->DepthAt(q); now < deep - 0.05 && now < 12) return back("Ships sail to a dock or a shipyard here, so the water has to stay deep.");
	if (const std::string no = this->Stranded(p.land); !no.empty()) return back(no);
	auto now = std::make_shared<Lands>(*this->lands);
	for (auto [id, end] : plan.joined) if (auto w = now->walls.find(id); w != now->walls.end()) {
		auto shorter = std::make_shared<Wall>(*w->second);
		int32_t &wing = end ? shorter->wing_b : shorter->wing_a;
		if (end) shorter->line.resize(shorter->line.size() - size_t(wing)); else shorter->line.erase(shorter->line.begin(), shorter->line.begin() + wing);
		wing = 0;
		p.walls_gone.push_back(w->second);
		now->walls.erase(w);
		if (shorter->line.size() > 1) this->AddWall(*now, std::move(shorter), p);
	}
	for (const Wall &w : plan.walls) this->AddWall(*now, std::make_shared<Wall>(w), p);
	this->lands = now;
	this->Pay(cost, p, r);
	for (const LandChange &c : p.land) r.tiles.push_back(c.tile);
	this->Remember(player, std::move(p));
	r.ok = true;
	return r;
}

void World::AddWall(Lands &now, std::shared_ptr<Wall> wall, Past &p)
{
	wall->id = now.next_wall++;
	p.walls_made.push_back(wall->id);
	now.walls[wall->id] = std::move(wall);
}

/** Takes walls away, or with a rectangle the parts inside it. The land stays. */
Result World::DropWalls(uint8_t player, const std::vector<uint32_t> &which, Vec2 low, Vec2 high)
{
	Result r;
	Past p;
	auto now = std::make_shared<Lands>(*this->lands);
	double metres = 0;
	for (uint32_t id : which) {
		const auto w = now->walls.find(id);
		if (w == now->walls.end()) continue;
		const WallPtr old = w->second;
		if (r.message = this->NotYours(old->company); !r.message.empty()) return r;
		auto inside = [&](Vec2 q) { return q.x >= low.x && q.x <= high.x && q.y >= low.y && q.y <= high.y; };
		p.walls_gone.push_back(old);
		now->walls.erase(w);
		const size_t n = old->line.size();
		for (size_t from = 0; from < n; from++) {
			if (inside(old->line[from])) { metres += from ? (old->line[from] - old->line[from - 1]).Length() : 0; continue; }
			size_t to = from;
			while (to + 1 < n && !inside(old->line[to + 1])) to++;
			auto part = std::make_shared<Wall>(*old);
			part->line.assign(old->line.begin() + long(from), old->line.begin() + long(to) + 1);
			part->wing_a = std::clamp(old->wing_a - int32_t(from), 0, int32_t(to - from));
			part->wing_b = std::clamp(old->wing_b - int32_t(n - 1 - to), 0, int32_t(to - from) - part->wing_a);
			from = to;
			if (part->line.size() > 3) this->AddWall(*now, std::move(part), p);
		}
	}
	if (p.walls_gone.empty()) { r.message = "There is nothing to remove here."; return r; }
	const int64_t cost = this->economy->Cost(std::llround(metres) * (WALL_PRICE / 4));
	if (r.message = this->CannotPay(cost); !r.message.empty()) return r;
	this->lands = now;
	this->Pay(cost, p, r);
	this->Remember(player, std::move(p));
	r.ok = true;
	return r;
}

} // namespace rv
