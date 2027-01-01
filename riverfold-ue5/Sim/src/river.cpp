// Riverfold: rivers made deeper and wider for ships.
#include "rv/around.h"
#include "rv/rails.h"
#include "rv/station.h"
#include "rv/map.h"
#include "rv/tuning.h"
#include "rv/world.h"
#include <queue>
#include <set>

namespace rv {

using namespace tune;
void FitLand(Terrain &land, const Network &net, const std::vector<uint32_t> &edges, const std::vector<uint32_t> &nodes, const Parallel &parallel, std::vector<LandChange> &log, const std::vector<Corridor> &pads = {}); // world.cpp

namespace {
struct OnRiver { int river = -1; double at = 0, distance = 1e18; }; ///< At: the number of a point, and how far on the way to the next one.
} // namespace

static OnRiver NearestRiver(const MapPlan &map, Vec2 p)
{
	OnRiver best;
	for (size_t r = 0; r < map.Rivers().size(); r++) {
		const std::vector<RiverPoint> &points = map.Rivers()[r].points;
		for (size_t i = 0; i + 1 < points.size(); i++) {
			const Vec2 a = points[i].p.XY(), way = points[i + 1].p.XY() - a, to = p - a;
			if (std::abs(to.x) > 400 || std::abs(to.y) > 400) continue;
			const double t = Clamp01(to.Dot(way) / std::max(1e-6, way.Dot(way))), d = (to - way * t).Length();
			if (d < best.distance) best = {int(r), double(i) + t, d};
		}
	}
	return best;
}

struct Along { double s, natural; bool lake; }; ///< Metres from its start, half the width that is there already, and whether it is open water.

/** The way that water would find from a down to b: low, along valleys, and never quite straight. */
static std::vector<Vec2> WayDown(const Terrain &land, const Surroundings &around, Vec2 a, Vec2 b, double half)
{
	const double far = (b - a).Length(), cell = std::max(16.0, far / 60);
	const Vec2 x = (b - a).Unit(), y = x.Left();
	const int before = 8, wide = 22, nx = int(std::ceil(far / cell)) + 1 + 2 * before, ny = 2 * wide + 1;
	const Vec2 reach = land.Reach() - Vec2{80, 80};
	/* The last column but those beyond it lies exactly at b. */
	auto at = [&](int k) { return a + x * ((k % nx - before) * far / (nx - 1 - 2 * before)) + y * ((k / nx - wide) * cell); };
	const int start = wide * nx + before, goal = wide * nx + nx - 1 - before;
	std::vector<double> high(size_t(nx) * ny, NAN), cost(high.size(), 1e18);
	std::vector<int> from(high.size(), -1);
	auto height = [&](int k) {
		double &h = high[size_t(k)];
		if (!std::isnan(h)) return h;
		const Vec2 p = at(k);
		if (std::abs(p.x) > reach.x || std::abs(p.y) > reach.y) return h = 1e6;
		h = land.Height(p.x, p.y);
		if (k != start && k != goal && (around.InTheWay({p.x, p.y, h}, half + 6) || around.OnStation({p.x, p.y, h}, half + 6) || around.ForeignLand(p))) h += 1e4;
		return h;
	};
	using Open = std::pair<double, int>;
	std::priority_queue<Open, std::vector<Open>, std::greater<>> open;
	cost[size_t(start)] = 0; open.push({0, start});
	while (!open.empty()) {
		const auto [c, k] = open.top();
		open.pop();
		if (k == goal) break;
		if (c > cost[size_t(k)]) continue;
		const int i = k % nx, j = k / nx;
		for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
			if ((!dx && !dy) || i + dx < 0 || i + dx >= nx || j + dy < 0 || j + dy >= ny) continue;
			const int n = k + dy * nx + dx;
			const Vec2 p = at(n);
			const double metres = (p - at(k)).Length(), up = std::max(0.0, height(n) - height(k));
			const double next = c + metres * (1.4 + Noise(p.x / 170, p.y / 170, 611)) + up * 60;
			if (next < cost[size_t(n)]) { cost[size_t(n)] = next; from[size_t(n)] = k; open.push({next, n}); }
		}
	}
	std::vector<Vec2> rough, fine;
	for (int k = goal; k >= 0; k = from[size_t(k)]) rough.push_back(at(k));
	std::reverse(rough.begin(), rough.end());
	if (rough.size() < 2) return {a, b};
	/* Every 2 m, and without corners. */
	for (size_t i = 0; i + 1 < rough.size(); i++) { const int steps = std::max(1, int(std::ceil((rough[i + 1] - rough[i]).Length() / 2))); for (int k = i ? 1 : 0; k <= steps; k++) fine.push_back(rough[i] + (rough[i + 1] - rough[i]) * (double(k) / steps)); }
	const int most = int(cell * 0.7);
	for (int round = 0; round < 3; round++) {
		std::vector<Vec2> sum(fine.size() + 1), out(fine.size());
		for (size_t i = 0; i < fine.size(); i++) sum[i + 1] = sum[i] + fine[i];
		for (int i = 0; i < int(fine.size()); i++) { const int r = std::min({most, i, int(fine.size()) - 1 - i}); out[size_t(i)] = (sum[size_t(i + r + 1)] - sum[size_t(i - r)]) * (1.0 / (2 * r + 1)); }
		fine = std::move(out);
	}
	return fine;
}

/** A new river, from the higher end to the first water that it meets. Gives what is wrong, or nothing. */
static std::string FreshRiver(const Terrain &land, const Surroundings &around, Vec2 a, Vec2 b, double half, RiverPlan &plan, std::vector<Along> &along)
{
	plan.where = {b.x, b.y, land.Height(b.x, b.y)};
	const double wa = land.Water(a.x, a.y), wb = land.Water(b.x, b.y);
	if (wa == Terrain::NO_WATER && wb == Terrain::NO_WATER) return "A river has to end in the sea, a lake or another river. Let go there.";
	if (wb == Terrain::NO_WATER || (wa != Terrain::NO_WATER && wa < wb)) std::swap(a, b);
	if ((b - a).Length() > 6000) return "Too long. Draw the lower part first, and then the part that runs into it.";
	const std::vector<Vec2> way = WayDown(land, around, a, b, half);
	auto wet = [&](Vec2 p) { return land.Water(p.x, p.y); };
	/* It begins at the shore of the upper water, and ends well inside the lower one. */
	size_t first = 0, last = 0;
	while (first < way.size() && wet(way[first]) != Terrain::NO_WATER) first++;
	for (last = first; last < way.size() && wet(way[last]) == Terrain::NO_WATER; last++) {}
	if (first + 15 > last || last >= way.size()) return "Too short. Make it at least 30 m long.";
	const double end = wet(way[last]), top = first ? wet(way[first - 1]) : 1e9;
	const size_t shore = last, spring = first;
	const size_t inside = size_t(half / 2) + 4;
	for (size_t n = 0; n < inside && last + 1 < way.size() && wet(way[last + 1]) != Terrain::NO_WATER; n++) last++;
	first -= std::min(first, inside);
	double level = top;
	for (size_t i = first; i <= last; i++) {
		if (i > first) plan.length += (way[i] - way[i - 1]).Length();
		const double ground = land.Height(way[i].x, way[i].y);
		if (i >= spring && i < shore) level = std::max(end, std::min(level, ground - 0.8));
		if (i >= shore) level = end;
		if (ground - level > 30) { plan.where = {way[i].x, way[i].y, ground}; return "A hill is in the way: the water would lie more than 30 m below the land. Begin on this side of it."; }
		plan.line.push_back({way[i].x, way[i].y, level});
		along.push_back({plan.length, first || i >= shore ? half : std::min(half, 2 + plan.length * 0.02), i < spring || i >= shore});
	}
	return "";
}

RiverPlan PlanRiver(const Terrain &land, const Network &net, const RiverDraft &draft, const Surroundings &around)
{
	RiverPlan plan;
	const Vec2 a{draft.ax / 1000.0, draft.ay / 1000.0}, b{draft.bx / 1000.0, draft.by / 1000.0};
	auto fail = [&](Vec2 p, const std::string &why) { if (plan.problem.empty()) { plan.problem = why; plan.where = {p.x, p.y, land.Height(p.x, p.y)}; } return plan; };
	const MapPlan *map = land.Map();
	if (!map) return fail(a, "There are no rivers to work on here.");
	if (!map->Inside(a.x, a.y) || !map->Inside(b.x, b.y)) return fail(a, "This is beyond the edge of the map.");
	if (draft.width < RIVER_LEAST || draft.width > RIVER_WIDEST) return fail(a, "A river can be made " + std::to_string(RIVER_LEAST) + " to " + std::to_string(RIVER_WIDEST) + " m wide.");
	if (draft.depth < 10 || draft.depth > RIVER_DEEPEST) return fail(a, "A river can be made 1 to " + std::to_string(RIVER_DEEPEST / 10) + " m deep.");
	const Vec2 reach = land.Reach() - Vec2{60, 60};
	std::vector<Along> along;
	if (draft.fresh) {
		if (!around.free) return fail(a, "New rivers can only be drawn in Creative.");
		if (std::abs(a.x) > reach.x || std::abs(a.y) > reach.y || std::abs(b.x) > reach.x || std::abs(b.y) > reach.y) return fail(a, "This is too close to the edge of the map.");
		if (plan.problem = FreshRiver(land, around, a, b, draft.width / 2.0, plan, along); !plan.problem.empty()) return plan;
	} else {
		OnRiver from = NearestRiver(*map, a), to = NearestRiver(*map, b);
		if (from.river < 0 || from.distance > 60) return fail(a, "There is no river here.");
		if (to.river < 0 || to.distance > 60) return fail(b, "There is no river here.");
		if (from.river != to.river) return fail(b, "This is another river. Do one river at a time.");
		if (from.at > to.at) std::swap(from, to);
		const std::vector<RiverPoint> &points = map->Rivers()[size_t(from.river)].points;

		/* Its middle, in steps of at most 2 m. */
		for (size_t i = size_t(from.at); i + 1 < points.size() && double(i) < to.at; i++) {
			const RiverPoint &p = points[i], &q = points[i + 1];
			const double t0 = std::max(0.0, from.at - double(i)), t1 = std::min(1.0, to.at - double(i)), whole = (q.p.XY() - p.p.XY()).Length();
			if (!(p.lake && q.lake) && p.p.z - q.p.z > whole * RAPIDS) return fail(p.p.XY(), "The river falls too fast here for ships. Dig a canal with locks beside it.");
			const int steps = std::max(1, int(std::ceil(whole * (t1 - t0) / 2)));
			for (int k = along.empty() ? 0 : 1; k <= steps; k++) {
				const double t = Lerp(t0, t1, double(k) / steps);
				const Vec2 at = p.p.XY() + (q.p.XY() - p.p.XY()) * t;
				if (std::abs(at.x) > reach.x || std::abs(at.y) > reach.y) return fail(at, "This is too close to the edge of the map.");
				if (!plan.line.empty()) plan.length += (at - plan.line.back().XY()).Length();
				plan.line.push_back({at.x, at.y, Lerp(p.p.z, q.p.z, t)});
				along.push_back({plan.length, Lerp(p.width, q.width, t) / 2, p.lake && q.lake});
				if (plan.length > 3000) return fail(at, "Too long for one part. Do at most 3 km at once.");
			}
		}
	}
	if (plan.length < 30) return fail(b, "Too short. Make it at least 30 m long.");

	/* It becomes wider and deeper little by little at both ends. */
	const size_t n = plan.line.size();
	double digs = 0;
	for (size_t i = 0; i < n; i++) {
		const double end = SmoothStep(0, 40, std::min(along[i].s, plan.length - along[i].s));
		const double half = Lerp(along[i].natural, std::max(along[i].natural, draft.width / 2.0), end);
		plan.half.push_back(half);
	}
	/* Banks of one width reach only as far as the river is about that wide. */
	std::vector<double> reaches(n);
	double widest = 0;
	for (size_t i = 0; i + 1 < n;) {
		Corridor c{{}, {}, 0, -0.6};
		double least = plan.half[i], most = least;
		size_t k = i;
		for (; k < n; k++) {
			least = std::min(least, plan.half[k]); most = std::max(most, plan.half[k]);
			if (k > i + 1 && most - least > 1.5) break;
			c.line.push_back(plan.line[k]); c.bridge.push_back(along[k].lake);
			c.half_width = most + 3;
		}
		for (size_t j = i; j < k; j++) reaches[j] = std::max(reaches[j], c.half_width);
		widest = std::max(widest, c.half_width);
		plan.banks.push_back(std::move(c));
		i = k - 1;
	}
	for (size_t i = 0; i < n; i++) {
		const Vec3 &p = plan.line[i];
		const double half = plan.half[i];
		const Vec2 way = (plan.line[std::min(i + 1, n - 1)].XY() - plan.line[i ? i - 1 : 0].XY()).Unit(), side = way.Left();
		plan.channel.points.push_back({p.XY(), p.z, p.z - draft.depth / 10.0, half, true, !along[i].lake, p.z + 0.6});
		const double step = i + 1 < n ? along[i + 1].s - along[i].s : 0;
		for (double off = 1.5 - half; off < half; off += 3) {
			const Vec2 q = p.XY() + side * off;
			const double bed = p.z - std::min(draft.depth / 10.0, (half - std::abs(off)) * 1.0);
			digs += std::max(0.0, land.Height(q.x, q.y) - bed) * 3 * step;
		}
		if (i % 3 || along[i].lake) continue;
		for (double off : {-half - 2, -half / 2, 0.0, half / 2, half + 2}) {
			const Vec2 q = p.XY() + side * off;
			if (const char *what = around.InTheWay({q.x, q.y, p.z}, 3)) return fail(q, std::string(what) + " is in the way.");
			if (around.OnStation({q.x, q.y, p.z}, 3)) return fail(q, "A station is in the way.");
			if (around.ForeignLand(q)) return fail(q, "This land belongs to another company.");
		}
		for (uint32_t id : net.Near(p.x - half - 20, p.y - half - 20, p.x + half + 20, p.y + half + 20)) {
			const Edge &e = *net.GetEdge(id);
			if (e.kind == Kind::Canal) continue;
			for (size_t k = 0; k < e.line.size(); k++) if (!e.bridge[k] && (e.line[k] - p.XY()).Length() < reaches[i] + RulesOf(e).side) return fail(e.line[k], std::string(e.kind == Kind::Road ? "A road" : "A track") + " runs too close to the river here for that. Its bridge must begin further from the water.");
		}
	}
	if (digs < 1) return fail(plan.line[n / 2].XY(), "The river is that deep and wide already.");
	std::vector<Vec2> middle;
	for (const Vec3 &p : plan.line) middle.push_back(p.XY());
	plan.trees = around.woods->CountAlong(middle, widest + 3);
	plan.cost = (std::llround(plan.length) * RIVER_PRICE + std::llround(digs * EARTH_PRICE * RIVER_EARTH) + plan.trees * TREE_PRICE) / 1000 * around.rate / 1000;
	plan.ok = true;
	return plan;
}

Result World::Run(uint8_t player, const DeepenRiver &c, const Parallel &parallel)
{
	Result r;
	if (!this->map) { r.message = "There are no rivers to work on here."; return r; }
	const RiverPlan plan = PlanRiver(this->land, *this->net, c.draft, *this->LookAround({std::shared_ptr<void>(), this->woods.get()}, this->payer));
	if (!plan.ok) { r.message = plan.problem; return r; }
	const Vec2 middle = plan.line[plan.line.size() / 2].XY();
	if (r.message = this->Council({(c.draft.ax / 1000.0 + c.draft.bx / 1000.0) / 2, (c.draft.ay / 1000.0 + c.draft.by / 1000.0) / 2}, "digging"); !r.message.empty()) return r;
	if (r.message = this->CannotPay(plan.cost); !r.message.empty()) return r;
	Past p;
	r.end = plan.line.back();
	this->Pay(plan.cost, p, r);
	/* First the banks, then the bed. */
	FitLand(this->land, *this->net, {}, {}, parallel, p.land, plan.banks);
	this->land.Dig({plan.channel}, parallel, p.land);
	this->FreeGround(plan.banks, p.land);
	double widest = 0;
	for (const Corridor &b : plan.banks) widest = std::max(widest, b.half_width);
	if (plan.trees > 0) this->Displease(p, middle, -plan.trees, 150);
	std::vector<Vec2> line;
	for (const Vec3 &q : plan.line) line.push_back(q.XY());
	this->woods->Log(&p.woods);
	this->scars.Log(&p.scars);
	this->woods->ClearAlong(line, widest + 3);
	this->scars.MarkAlong(line, widest + 6, this->woods->month);
	this->woods->Log(nullptr);
	this->scars.Log(nullptr);
	this->woods_copy = nullptr;
	for (const LandChange &change : p.land) r.tiles.push_back(change.tile);
	this->Remember(player, std::move(p));
	r.ok = true;
	return r;
}

/* ---------------------------------------------------------------- Floods */

void World::LetIn(const std::vector<FloodFront> &fronts)
{
	if (std::any_of(fronts.begin(), fronts.end(), [](const FloodFront &f) { return f.level > FLOOD_DEPTH; })) this->flood.left = FLOOD_MOST;
	auto &all = this->flood.fronts;
	all.insert(all.end(), fronts.begin(), fronts.end());
	std::sort(all.begin(), all.end());
	all.erase(std::unique(all.begin(), all.end()), all.end());
}

void World::NextFlood()
{
	if (this->flood.fronts.empty() || ++this->flood.wait < FLOOD_TICKS) return;
	this->flood.wait = 0;
	std::vector<LandChange> log;
	this->flood.fronts = this->land.Spread(this->flood.fronts, this->flood.left, log);
	for (const LandChange &c : log) this->changed.push_back(c.tile);
	/* What stands in the way of the water goes. Stations and industries can stand in it. */
	std::set<uint32_t> lines;
	for (const FloodFront &f : this->flood.fronts) {
		const Vec2 p = MiddleOf(f.block);
		if (const BuildingPtr b = this->towns->buildings.At(p, 1); b && b->great == GreatStep::None) {
			this->Demolish(*b);
			this->towns->Count(b->town, this->economy->clock.day);
		}
		this->woods->ClearAlong({p}, 3);
		for (uint32_t id : this->net->Near(p.x - 4, p.y - 4, p.x + 4, p.y + 4)) {
			const Edge &e = *this->net->GetEdge(id);
			if (e.kind == Kind::Canal || lines.contains(id)) continue;
			for (size_t i = 0; i < e.line.size(); i++) if (!e.bridge[i] && e.z[i] < f.level && (e.line[i] - p).Length() < 4) { lines.insert(id); break; }
		}
	}
	this->woods_copy = nullptr;
	for (uint32_t id : lines) this->WashAway(id);
}

/** A road or track that the water has reached. While somebody is on it, it holds. */
void World::WashAway(uint32_t id)
{
	const EdgePtr e = this->net->edges[id];
	if (!this->InUse(*e, true).empty() || HoldsStop(*this->stations->Plan(), id)) return;
	auto net = std::make_shared<Network>(*this->net);
	std::vector<uint32_t> touched;
	this->DropEdge(*net, *e, touched);
	if (!this->traffic->Danger(*net).empty()) return;
	this->SetNet(net, e->kind == Kind::Track ? WithoutEdge(this->railway->Plan(), id) : nullptr);
	std::vector<LandChange> log;
	this->FreeLand({e}, log);
	for (const LandChange &c : log) this->changed.push_back(c.tile);
}

} // namespace rv
