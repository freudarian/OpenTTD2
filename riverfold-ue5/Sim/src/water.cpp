// Riverfold: the chart of all water, and ways for ships.
#include "rv/station.h"
#include "rv/water.h"
#include "rv/tuning.h"
#include <algorithm>
#include <queue>

namespace rv {

using namespace tune;

/* ---------------------------------------------------------------- The chart */

int Chart::IndexOf(Vec2 p) const
{
	const double x = (p.x - this->low.x) / CELL, y = (p.y - this->low.y) / CELL;
	return x < 0 || y < 0 || x >= this->side || y >= this->side ? -1 : int(y) * this->side + int(x);
}

static double WaterAt(const Place &place, Vec2 p, double &ground)
{
	ground = place.Height(p);
	return place.land ? place.land->Water(p.x, p.y, ground) : place.map->Water(p.x, p.y, ground);
}

void Chart::Fill(const Place &place, int x0, int y0, int x1, int y1)
{
	/* Around the middle too, so that a stream between two points, or a bank in the middle of one, is seen. */
	static constexpr Vec2 AROUND[] = {{0, 0}, {-5, -5}, {5, -5}, {-5, 5}, {5, 5}};
	for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
		const size_t i = size_t(y) * size_t(this->side) + size_t(x);
		double least = 25.5;
		for (Vec2 d : AROUND) {
			double ground;
			const double water = WaterAt(place, this->PointOf(int(i)) + d, ground);
			least = std::min(least, water == Terrain::NO_WATER ? 0.0 : water - ground);
			if (least < 0.1) break;
		}
		this->depth[i] = least < 0.1 ? 0 : uint8_t(std::min(255.0, least * 10));
		this->head[i] = OPEN;
	}
	/* The legs of rigs. */
	if (place.layout) for (auto &[id, s] : place.layout->slabs) if (s.rig) {
		const Vec2 a = s.line.front(), way = s.line.back() - a;
		const double wide = s.width / 2 + 2;
		for (int y = std::max(y0, int((std::min(a.y, a.y + way.y) - wide - this->low.y) / CELL)); y <= std::min(y1 - 1, int((std::max(a.y, a.y + way.y) + wide - this->low.y) / CELL)); y++)
			for (int x = std::max(x0, int((std::min(a.x, a.x + way.x) - wide - this->low.x) / CELL)); x <= std::min(x1 - 1, int((std::max(a.x, a.x + way.x) + wide - this->low.x) / CELL)); x++) {
				const Vec2 to = this->PointOf(y * this->side + x) - a;
				if ((to - way * Clamp01(to.Dot(way) / way.Dot(way))).Length() < wide) this->depth[size_t(y) * size_t(this->side) + size_t(x)] = 0;
			}
	}
	this->Rapids(place, x0, y0, x1, y1);
	this->Bridges(place, x0, y0, x1, y1);
}

/** Where a river falls too fast it is closed. */
void Chart::Rapids(const Place &place, int x0, int y0, int x1, int y1)
{
	const MapPlan *map = place.map ? place.map : place.land ? place.land->Map() : nullptr;
	if (!map) return;
	const Vec2 a = this->low + Vec2{double(x0), double(y0)} * CELL, b = this->low + Vec2{double(x1), double(y1)} * CELL;
	for (const River &r : map->Rivers()) for (size_t i = 1; i < r.points.size(); i++) {
		const RiverPoint &p = r.points[i - 1], &q = r.points[i];
		const double length = (q.p.XY() - p.p.XY()).Length();
		if ((p.lake && q.lake) || p.p.z - q.p.z <= length * RAPIDS) continue;
		const double wide = std::max(p.width, q.width) / 2 + CELL;
		if (std::max(p.p.x, q.p.x) + wide < a.x || std::max(p.p.y, q.p.y) + wide < a.y || std::min(p.p.x, q.p.x) - wide > b.x || std::min(p.p.y, q.p.y) - wide > b.y) continue;
		const Vec2 way = q.p.XY() - p.p.XY();
		const int lx = std::max(x0, int((std::min(p.p.x, q.p.x) - wide - this->low.x) / CELL)), hx = std::min(x1 - 1, int((std::max(p.p.x, q.p.x) + wide - this->low.x) / CELL));
		const int ly = std::max(y0, int((std::min(p.p.y, q.p.y) - wide - this->low.y) / CELL)), hy = std::min(y1 - 1, int((std::max(p.p.y, q.p.y) + wide - this->low.y) / CELL));
		for (int y = ly; y <= hy; y++) for (int x = lx; x <= hx; x++) {
			const int n = y * this->side + x;
			const Vec2 to = this->PointOf(n) - p.p.XY();
			if ((to - way * Clamp01(to.Dot(way) / std::max(way.Dot(way), 1e-9))).Length() < wide) this->depth[size_t(n)] = 0;
		}
	}
}

void Chart::Bridges(const Place &place, int x0, int y0, int x1, int y1)
{
	const Vec2 a = this->low + Vec2{double(x0), double(y0)} * CELL, b = this->low + Vec2{double(x1), double(y1)} * CELL;
	for (uint32_t id : place.net.Near(a.x - CELL, a.y - CELL, b.x + CELL, b.y + CELL)) {
		const Edge &e = *place.net.GetEdge(id);
		const double wide = (e.kind == Kind::Road ? SpecOf(e.road).half + SpecOf(e.road).side : RulesOf(e.kind).side) + CELL / 2.0;
		struct Free { Vec2 p, along; double half; };
		std::vector<Free> open;
		for (const Leaf &l : e.leaves) open.push_back({e.path.At(l.s), e.path.Direction(l.s), l.half - LEAF_PIER});
		for (size_t i = 0; i < e.line.size(); i++) {
			if (e.bridge[i] != uint8_t(Bed::Bridge)) continue;
			const Vec2 p = e.line[i];
			const int lx = std::max(x0, int(std::floor((p.x - wide - this->low.x) / CELL))), hx = std::min(x1 - 1, int(std::floor((p.x + wide - this->low.x) / CELL)));
			const int ly = std::max(y0, int(std::floor((p.y - wide - this->low.y) / CELL))), hy = std::min(y1 - 1, int(std::floor((p.y + wide - this->low.y) / CELL)));
			for (int y = ly; y <= hy; y++) for (int x = lx; x <= hx; x++) {
				const size_t n = size_t(y) * size_t(this->side) + size_t(x);
				if (!this->depth[n]) continue;
				/* Free below the part that opens, except close to its piers. */
				if (std::any_of(open.begin(), open.end(), [&](const Free &f) { const Vec2 to = this->PointOf(int(n)) - f.p; return std::abs(to.Dot(f.along)) <= f.half && std::abs(to.Cross(f.along)) < wide + CELL; })) continue;
				double ground;
				const double water = WaterAt(place, this->PointOf(int(n)), ground), free = e.z[i] - (e.kind == Kind::Canal ? TROUGH : DECK_THICK) - water;
				this->head[n] = std::min(this->head[n], uint8_t(std::clamp(free * 2, 0.0, 254.0)));
			}
		}
	}
}

ChartPtr Chart::Make(const Place &place, Vec2 reach, const Parallel &parallel)
{
	auto c = std::make_shared<Chart>();
	const double half = std::max(reach.x, reach.y);
	c->low = {-half, -half};
	c->side = int(half * 2 / CELL);
	c->depth.assign(size_t(c->side) * size_t(c->side), 0);
	c->head.assign(c->depth.size(), OPEN);
	/* In squares: each looks only at the rivers and roads around it. */
	constexpr int PART = 64;
	const int parts = (c->side + PART - 1) / PART;
	parallel(parts * parts, [&](int n) {
		const int x = n % parts * PART, y = n / parts * PART;
		c->Fill(place, x, y, std::min(c->side, x + PART), std::min(c->side, y + PART));
	});
	return c;
}

ChartPtr Chart::Changed(const Place &place, const std::vector<Area> &areas) const
{
	auto c = std::make_shared<Chart>(*this);
	for (const Area &a : areas) {
		const auto at = [&](double v, double from) { return int(std::floor((v - from) / CELL)); };
		const int x0 = std::max(0, at(a.low.x, this->low.x) - 1), y0 = std::max(0, at(a.low.y, this->low.y) - 1);
		const int x1 = std::min(this->side, at(a.high.x, this->low.x) + 2), y1 = std::min(this->side, at(a.high.y, this->low.y) + 2);
		if (x0 < x1 && y0 < y1) c->Fill(place, x0, y0, x1, y1);
	}
	return *c == *this ? nullptr : c;
}

/* ---------------------------------------------------------------- For one size of ship */

SeaPtr Sea::Make(ChartPtr chart, ShipSize size)
{
	auto s = std::make_shared<Sea>();
	const int side = chart->Side();
	const size_t count = chart->depth.size();
	const int deep = size.draught + KEEL_ROOM, high = (size.height + MAST_ROOM + 4) / 5;
	/* Each point is good for 6 m around it. A wider ship needs those beside it as well. */
	const int wide = size.beam > 120 ? 1 : 0;
	s->room.assign(count, 0);
	std::vector<uint8_t> good(count, 0);
	for (size_t i = 0; i < count; i++) good[i] = chart->depth[i] >= deep && chart->head[i] >= high;
	/* Metres to the shore, as steps in eight directions. */
	auto shrink = [&](const std::vector<uint8_t> &from, std::vector<uint8_t> &to) {
		std::vector<uint8_t> row(count, 0);
		for (int y = 0; y < side; y++) for (int x = 1; x + 1 < side; x++) { const size_t i = size_t(y) * size_t(side) + size_t(x); row[i] = from[i] & from[i - 1] & from[i + 1]; }
		std::fill(to.begin(), to.end(), uint8_t(0));
		for (int y = 1; y + 1 < side; y++) for (int x = 0; x < side; x++) { const size_t i = size_t(y) * size_t(side) + size_t(x); to[i] = row[i] & row[i - size_t(side)] & row[i + size_t(side)]; }
	};
	std::vector<uint8_t> next(count);
	for (int k = 0; k < wide; k++) { shrink(good, next); std::swap(good, next); }
	for (int k = 0; k < SEA_ROOM; k++) {
		for (size_t i = 0; i < count; i++) s->room[i] = uint8_t(s->room[i] + good[i]);
		if (k + 1 < SEA_ROOM) { shrink(good, next); std::swap(good, next); }
	}
	/* What is connected. */
	s->part.assign(count, -1);
	std::vector<int> stack;
	int32_t number = 0;
	for (size_t i = 0; i < count; i++) {
		if (!s->room[i] || s->part[i] >= 0) continue;
		s->part[i] = number;
		stack.push_back(int(i));
		while (!stack.empty()) {
			const int at = stack.back(), x = at % side, y = at / side;
			stack.pop_back();
			auto go = [&](int n) { if (s->room[size_t(n)] && s->part[size_t(n)] < 0) { s->part[size_t(n)] = number; stack.push_back(n); } };
			if (x > 0) go(at - 1);
			if (x + 1 < side) go(at + 1);
			if (y > 0) go(at - side);
			if (y + 1 < side) go(at + side);
		}
		number++;
	}
	s->chart = std::move(chart);
	s->size = size;
	return s;
}

int Sea::Nearest(Vec2 p, double within) const
{
	const int side = this->chart->Side(), steps = int(within / Chart::CELL) + 1;
	int found = -1;
	double best = within;
	for (int dy = -steps; dy <= steps; dy++) for (int dx = -steps; dx <= steps; dx++) {
		const int i = this->chart->IndexOf(p + Vec2{double(dx), double(dy)} * Chart::CELL);
		if (i < 0 || !this->room[size_t(i)]) continue;
		if (double d = (this->chart->PointOf(i) - p).Length(); d < best || (d == best && i < found)) { best = d; found = i; }
	}
	(void)side;
	return found;
}

bool Sea::Straight(Vec2 a, Vec2 b, int least) const
{
	const double length = (b - a).Length();
	const int steps = std::max(1, int(std::ceil(length / (Chart::CELL / 4.0))));
	for (int k = 0; k <= steps; k++) { const int i = this->chart->IndexOf(a + (b - a) * (double(k) / steps)); if (i < 0 || this->room[size_t(i)] < least) return false; }
	return true;
}

SeaWay FindWay(const Sea &sea, Vec2 a, Vec2 b, double reach)
{
	SeaWay out;
	const int from = sea.Nearest(a, reach), to = sea.Nearest(b, reach);
	if (from < 0 || to < 0 || sea.part[size_t(from)] != sea.part[size_t(to)]) return out;
	const int side = sea.chart->Side();
	const size_t count = sea.room.size();
	/* Kept between searches, because clearing it takes longer than most searches. */
	struct Seen { int32_t cost; int32_t before; uint32_t search; };
	static thread_local std::vector<Seen> seen;
	static thread_local uint32_t search = 0;
	if (++search == 0) { seen.clear(); search = 1; }
	if (seen.size() < count) seen.resize(count);
	const int tx = to % side, ty = to / side;
	/* Whole numbers: 10 for a step, 14 for a slanting one. */
	auto still = [&](int i) { const int dx = std::abs(i % side - tx), dy = std::abs(i / side - ty); return 10 * std::max(dx, dy) + 4 * std::min(dx, dy); };
	struct Open { int32_t guess; int32_t cost; int32_t at; bool operator>(const Open &o) const { return this->guess != o.guess ? this->guess > o.guess : this->cost != o.cost ? this->cost < o.cost : this->at > o.at; } };
	std::priority_queue<Open, std::vector<Open>, std::greater<>> open;
	seen[size_t(from)] = {0, -1, search};
	open.push({still(from), 0, from});
	static constexpr int32_t NEAR_SHORE[SEA_ROOM + 1] = {0, 12, 6, 2, 0};
	while (!open.empty()) {
		const Open o = open.top();
		open.pop();
		if (seen[size_t(o.at)].cost < o.cost) continue;
		out.looked++;
		if (o.at == to) { out.ok = true; break; }
		const int x = o.at % side, y = o.at / side;
		for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
			if ((!dx && !dy) || x + dx < 0 || y + dy < 0 || x + dx >= side || y + dy >= side) continue;
			const int n = o.at + dy * side + dx;
			const uint8_t room = sea.room[size_t(n)];
			if (!room || (dx && dy && (!sea.room[size_t(o.at + dx)] || !sea.room[size_t(o.at + dy * side)]))) continue;
			const int32_t cost = o.cost + (dx && dy ? 14 : 10) + NEAR_SHORE[room];
			Seen &s = seen[size_t(n)];
			if (s.search == search && s.cost <= cost) continue;
			s = {cost, o.at, search};
			open.push({cost + still(n), cost, n});
		}
	}
	if (!out.ok) return out;
	std::vector<int> cells;
	for (int i = to; i >= 0; i = seen[size_t(i)].before) cells.push_back(i);
	std::reverse(cells.begin(), cells.end());
	/* Straight lines between the corners, that come no closer to the shore than the way itself. */
	out.points.push_back(sea.chart->PointOf(cells[0]));
	size_t at = 0;
	while (at + 1 < cells.size()) {
		auto fits = [&](size_t k) {
			uint8_t least = SEA_ROOM;
			for (size_t j = at; j <= k; j++) least = std::min(least, sea.room[size_t(cells[j])]);
			return sea.Straight(sea.chart->PointOf(cells[at]), sea.chart->PointOf(cells[k]), least);
		};
		size_t good = at + 1, step = 2;
		while (at + step < cells.size() && fits(at + step)) { good = at + step; step *= 2; }
		for (step /= 2; step > 0; step /= 2) if (good + step < cells.size() && fits(good + step)) good += step;
		out.points.push_back(sea.chart->PointOf(cells[good]));
		at = good;
	}
	for (size_t i = 1; i < out.points.size(); i++) out.length += (out.points[i] - out.points[i - 1]).Length();
	return out;
}

} // namespace rv
