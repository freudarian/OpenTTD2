// Riverfold: the chart of all water, and ways for ships.
#include "rv/station.h"
#include "rv/water.h"
#include "rv/tuning.h"
#include <algorithm>
#include <cstring>
#include <array>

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

void Chart::Fill(const Place &place, Piece &out) const
{
	const auto [x0, y0, x1, y1] = std::array{out.x0, out.y0, out.x1, out.y1};
	out.depth.assign(size_t(x1 - x0) * size_t(y1 - y0), 0);
	out.head.assign(out.depth.size(), OPEN);
	/* Around the middle too, so that a stream between two points, or a bank in the middle of one, is seen. */
	static constexpr Vec2 AROUND[] = {{0, 0}, {-5, -5}, {5, -5}, {-5, 5}, {5, 5}};
	for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
		const int i = y * this->side + x;
		double least = 25.5;
		for (Vec2 d : AROUND) {
			double ground;
			const double water = WaterAt(place, this->PointOf(i) + d, ground);
			least = std::min(least, water == Terrain::NO_WATER ? 0.0 : water - ground);
			if (least < 0.1) break;
		}
		out.depth[out.At(x, y)] = least < 0.1 ? 0 : uint8_t(std::min(255.0, least * 10));
	}
	/* The legs of rigs. */
	if (place.layout) for (auto &[id, s] : place.layout->slabs) if (s.rig) {
		const Vec2 a = s.line.front(), way = s.line.back() - a;
		const double wide = s.width / 2 + 2;
		for (int y = std::max(y0, int((std::min(a.y, a.y + way.y) - wide - this->low.y) / CELL)); y <= std::min(y1 - 1, int((std::max(a.y, a.y + way.y) + wide - this->low.y) / CELL)); y++)
			for (int x = std::max(x0, int((std::min(a.x, a.x + way.x) - wide - this->low.x) / CELL)); x <= std::min(x1 - 1, int((std::max(a.x, a.x + way.x) + wide - this->low.x) / CELL)); x++) {
				const Vec2 to = this->PointOf(y * this->side + x) - a;
				if ((to - way * Clamp01(to.Dot(way) / way.Dot(way))).Length() < wide) out.depth[out.At(x, y)] = 0;
			}
	}
	this->Rapids(place, out);
	this->Bridges(place, out);
}

/** Where a river falls too fast it is closed. */
void Chart::Rapids(const Place &place, Piece &out) const
{
	const auto [x0, y0, x1, y1] = std::array{out.x0, out.y0, out.x1, out.y1};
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
			const Vec2 to = this->PointOf(y * this->side + x) - p.p.XY();
			if ((to - way * Clamp01(to.Dot(way) / std::max(way.Dot(way), 1e-9))).Length() < wide) out.depth[out.At(x, y)] = 0;
		}
	}
}

void Chart::Bridges(const Place &place, Piece &out) const
{
	const auto [x0, y0, x1, y1] = std::array{out.x0, out.y0, out.x1, out.y1};
	const Vec2 a = this->low + Vec2{double(x0), double(y0)} * CELL, b = this->low + Vec2{double(x1), double(y1)} * CELL;
	std::vector<double> waters(out.depth.size(), 1e30); ///< So far. The points of a bridge lie close together and ask for the same places.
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
				const int n = y * this->side + x;
				if (!out.depth[out.At(x, y)]) continue;
				/* Free below the part that opens, except close to its piers. */
				if (std::any_of(open.begin(), open.end(), [&](const Free &f) { const Vec2 to = this->PointOf(n) - f.p; return std::abs(to.Dot(f.along)) <= f.half && std::abs(to.Cross(f.along)) < wide + CELL; })) continue;
				double &water = waters[out.At(x, y)], ground;
				if (water == 1e30) water = WaterAt(place, this->PointOf(n), ground);
				const double free = e.z[i] - (e.kind == Kind::Canal ? TROUGH : DECK_THICK) - water;
				uint8_t &head = out.head[out.At(x, y)];
				head = std::min(head, uint8_t(std::clamp(free * 2, 0.0, 254.0)));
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
		Piece piece{x, y, std::min(c->side, x + PART), std::min(c->side, y + PART)};
		c->Fill(place, piece);
		c->Put(piece);
	});
	return c;
}

bool Chart::Same(const Piece &piece) const
{
	const size_t wide = size_t(piece.x1 - piece.x0);
	for (int y = piece.y0; y < piece.y1; y++) {
		const size_t to = size_t(y) * size_t(this->side) + size_t(piece.x0), from = piece.At(piece.x0, y);
		if (std::memcmp(this->depth.data() + to, piece.depth.data() + from, wide) || std::memcmp(this->head.data() + to, piece.head.data() + from, wide)) return false;
	}
	return true;
}
void Chart::Put(const Piece &piece)
{
	const size_t wide = size_t(piece.x1 - piece.x0);
	for (int y = piece.y0; y < piece.y1; y++) {
		const size_t to = size_t(y) * size_t(this->side) + size_t(piece.x0), from = piece.At(piece.x0, y);
		std::memcpy(this->depth.data() + to, piece.depth.data() + from, wide);
		std::memcpy(this->head.data() + to, piece.head.data() + from, wide);
	}
}

ChartPtr Chart::Changed(const Place &place, const std::vector<Area> &areas, const Parallel *parallel) const
{
	/* The chart of a large map has millions of points, and most work near water changes none of them. So it is copied only when it must be. */
	std::shared_ptr<Chart> c;
	std::vector<Piece> pieces;
	for (const Area &a : areas) {
		const auto at = [&](double v, double from) { return int(std::floor((v - from) / CELL)); };
		const int x0 = std::max(0, at(a.low.x, this->low.x) - 1), y0 = std::max(0, at(a.low.y, this->low.y) - 1);
		const int x1 = std::min(this->side, at(a.high.x, this->low.x) + 2), y1 = std::min(this->side, at(a.high.y, this->low.y) + 2);
		if (x0 >= x1 || y0 >= y1) continue;
		pieces.push_back({x0, y0, x1, y1});
	}
	const auto fill = [&](int i) { this->Fill(place, pieces[size_t(i)]); };
	if (parallel && pieces.size() > 1) (*parallel)(int(pieces.size()), fill); else for (size_t i = 0; i < pieces.size(); i++) fill(int(i));
	for (const Piece &piece : pieces) {
		if ((c ? *c : *this).Same(piece)) continue;
		if (!c) c = std::make_shared<Chart>(*this);
		c->Put(piece);
	}
	return c;
}

/* ---------------------------------------------------------------- For one size of ship */

/** Which points are deep and high enough for a ship. */
struct Enough {
	const Chart &chart;
	int deep, high;
	Enough(const Chart &chart, const ShipSize &size) : chart(chart), deep(size.draught + KEEL_ROOM), high((size.height + MAST_ROOM + 4) / 5) {}
	bool operator()(size_t i) const { return this->chart.depth[i] >= this->deep && this->chart.head[i] >= this->high; }
};

/** Steps to the nearest closed point in eight directions, for the points in this square. Outside the map all is closed. */
static void Shores(const Enough &good, int wide, int x0, int y0, int x1, int y1, std::vector<uint8_t> &room)
{
	const int side = good.chart.Side(), most = SEA_ROOM + wide, near = most - 1;
	const int left = std::max(0, x0 - near), right = std::min(side, x1 + near), width = right - left;
	/* First along each row, then the least over the rows around it. */
	std::vector<uint8_t> rows(size_t(width) * size_t(most + near), 0), best(static_cast<size_t>(width));
	const auto row = [&](int y) { return rows.data() + size_t(width) * size_t((y + most + near) % (most + near)); };
	const auto fill = [&](int y) {
		uint8_t *to = row(y);
		if (y < 0 || y >= side) { std::fill(to, to + width, uint8_t(0)); return; }
		const size_t from = size_t(y) * size_t(side) + size_t(left);
		int d = left == 0 ? 0 : near;
		for (int x = 0; x < width; x++) { d = good(from + size_t(x)) ? std::min(most, d + 1) : 0; to[x] = uint8_t(d); }
		d = right == side ? 0 : near;
		for (int x = width - 1; x >= 0; x--) { d = std::min<int>(to[x], d + 1); to[x] = uint8_t(d); }
	};
	for (int y = y0 - near; y < y0 + near; y++) fill(y);
	for (int y = y0; y < y1; y++) {
		fill(y + near);
		const uint8_t *mid = row(y);
		std::copy(mid, mid + width, best.begin());
		for (int k = 1; k <= near; k++) {
			const uint8_t *up = row(y - k), *down = row(y + k);
			for (int x = 0; x < width; x++) { const uint8_t a = std::min(up[x], down[x]), b = std::max(a, uint8_t(k)); best[size_t(x)] = std::min(best[size_t(x)], b); }
		}
		uint8_t *to = room.data() + size_t(y) * size_t(side);
		for (int x = x0; x < x1; x++) to[x] = uint8_t(std::max(0, best[size_t(x - left)] - wide));
	}
}

/** What is connected. Numbered in the order of the first point of each water. */
static std::vector<int32_t> Waters(const std::vector<uint8_t> &room, int side)
{
	/* Whole pieces of rows, joined with those of the row before. */
	struct Run { int from, to; int32_t water; };
	std::vector<Run> runs;
	const auto head = [&](int32_t n) { while (runs[size_t(n)].water != n) n = runs[size_t(n)].water = runs[size_t(runs[size_t(n)].water)].water; return n; };
	size_t before = 0, until = 0;
	for (int y = 0; y < side; y++) {
		const uint8_t *r = room.data() + size_t(y) * size_t(side), *end = r + side;
		const size_t first = runs.size();
		size_t up = before;
		for (const uint8_t *p = r; p < end; ) {
			p = std::find_if(p, end, [](uint8_t v) { return v != 0; });
			if (p == end) break;
			const uint8_t *q = std::find(p, end, uint8_t(0));
			const int a = int(p - room.data()), b = int(q - room.data());
			const int32_t me = int32_t(runs.size());
			runs.push_back({a, b, me});
			while (up < until && runs[up].to + side <= a) up++;
			for (size_t k = up; k < until && runs[k].from + side < b; k++) {
				const int32_t one = head(int32_t(k)), two = head(me);
				runs[size_t(std::max(one, two))].water = std::min(one, two);
			}
			p = q;
		}
		before = first; until = runs.size();
	}
	std::vector<int32_t> part(room.size(), -1), number(runs.size(), -1);
	int32_t count = 0;
	for (size_t n = 0; n < runs.size(); n++) {
		int32_t &is = number[size_t(head(int32_t(n)))];
		if (is < 0) is = count++;
		std::fill(part.begin() + runs[n].from, part.begin() + runs[n].to, is);
	}
	return part;
}

/** Each point is good for 6 m around it. A wider ship needs those beside it as well. */
static int WideOf(const ShipSize &size) { return size.beam > 120 ? 1 : 0; }

SeaPtr Sea::Make(ChartPtr chart, ShipSize size)
{
	auto s = std::make_shared<Sea>();
	std::vector<uint8_t> room(chart->depth.size(), 0);
	/* Most of a map is land. That is found quickly in squares, and only the others are looked at point by point. */
	constexpr int PART = 64;
	const Enough good(*chart, size);
	const int side = chart->Side();
	const auto any = [&](int x0, int y0, int x1, int y1) {
		for (int y = y0; y < y1; y++) {
			const uint8_t *depth = chart->depth.data() + size_t(y) * size_t(side), *head = chart->head.data() + size_t(y) * size_t(side);
			uint8_t found = 0;
			for (int x = x0; x < x1; x++) found |= uint8_t((depth[x] >= good.deep) & (head[x] >= good.high));
			if (found) return true;
		}
		return false;
	};
	for (int y = 0; y < side; y += PART) {
		const int y1 = std::min(side, y + PART);
		int from = -1;
		for (int x = 0; x < side + PART; x += PART) {
			const bool water = x < side && any(x, y, std::min(side, x + PART), y1);
			if (water && from < 0) from = x;
			if (!water && from >= 0) { Shores(good, WideOf(size), from, y, std::min(side, x), y1, room); from = -1; }
		}
	}
	s->part = Waters(room, chart->Side());
	s->room = std::move(room);
	s->chart = std::move(chart);
	s->size = size;
	return s;
}

SeaPtr Sea::After(const Sea &old, ChartPtr chart)
{
	if (old.chart->Side() != chart->Side()) return Make(std::move(chart), old.size);
	auto s = std::make_shared<Sea>(old);
	const Enough was(*old.chart, old.size), is(*chart, old.size);
	const int side = chart->Side(), near = SEA_ROOM + WideOf(old.size) - 1;
	struct Square { int x0, y0, x1, y1; };
	std::vector<Square> changed;
	for (int y = 0; y < side; y++) {
		const size_t from = size_t(y) * size_t(side), n = size_t(side);
		if (!std::memcmp(&was.chart.depth[from], &is.chart.depth[from], n) && !std::memcmp(&was.chart.head[from], &is.chart.head[from], n)) continue;
		int a = side, b = 0;
		for (int x = 0; x < side; x++) if (was(from + size_t(x)) != is(from + size_t(x))) { a = std::min(a, x); b = x + 1; }
		if (a >= b) continue;
		a = std::max(0, a - near); b = std::min(side, b + near);
		if (!changed.empty() && changed.back().y1 >= y - near) { Square &c = changed.back(); c.x0 = std::min(c.x0, a); c.x1 = std::max(c.x1, b); c.y1 = std::min(side, y + 1 + near); }
		else changed.push_back({a, std::max(0, y - near), b, std::min(side, y + 1 + near)});
	}
	if (!changed.empty()) {
		std::vector<uint8_t> room = old.room.All();
		bool shape = false;
		for (const Square &c : changed) {
			Shores(is, WideOf(old.size), c.x0, c.y0, c.x1, c.y1, room);
			for (int y = c.y0; y < c.y1; y++) for (int x = c.x0; x < c.x1; x++) { const size_t i = size_t(y) * size_t(side) + size_t(x); shape |= !room[i] != !old.room[i]; }
		}
		if (shape) s->part = Waters(room, side);
		s->room = std::move(room);
	}
	s->chart = std::move(chart);
	return s;
}

int Sea::Nearest(Vec2 p, double within) const
{
	const int side = this->chart->Side(), steps = int(within / Chart::CELL) + 1;
	const Vec2 at = (p - this->chart->PointOf(0)) * (1.0 / Chart::CELL);
	const int cx = int(std::floor(at.x + 0.5)), cy = int(std::floor(at.y + 0.5));
	int found = -1;
	double best = within;
	const uint8_t *all = this->room.All().data();
	/* From this row to the outside: one that is further away than the best point so far can't have a nearer one. Most rows are land from one end to the other. */
	for (int n = 0; n <= steps * 2; n++) {
		const int dy = n % 2 ? -(n + 1) / 2 : n / 2, y = cy + dy;
		if ((std::abs(dy) - 1) * Chart::CELL > best) break;
		if (y < 0 || y >= side) continue;
		const int reach = std::min(steps, int(best / Chart::CELL) + 1), first = std::max(0, cx - reach), end = std::min(side, cx + reach + 1);
		const uint8_t *row = all + size_t(y) * size_t(side);
		for (int x = first; x < end; x++) {
			for (uint64_t eight; x + 8 <= end && (std::memcpy(&eight, row + x, 8), !eight);) x += 8;
			if (x >= end || !row[x]) continue;
			const int i = y * side + x;
			if (const double d = (this->chart->PointOf(i) - p).Length(); d < best || (d == best && i < found)) { best = d; found = i; }
		}
	}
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
	/* No step makes the guess smaller, or more than 40 larger, so a ring of 64 lists is always in order. The last one that came in goes first: it is the nearest to the end. */
	struct Open { int32_t cost; int32_t at; };
	static thread_local std::array<std::vector<Open>, 64> ring;
	for (auto &list : ring) list.clear();
	int32_t guess = still(from);
	size_t waiting = 1;
	seen[size_t(from)] = {0, -1, search};
	ring[size_t(guess % 64)].push_back({0, from});
	static constexpr int32_t NEAR_SHORE[SEA_ROOM + 1] = {0, 12, 6, 2, 0};
	while (waiting) {
		std::vector<Open> &now = ring[size_t(guess % 64)];
		if (now.empty()) { guess++; continue; }
		const Open o = now.back();
		now.pop_back(); waiting--;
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
			ring[size_t((cost + still(n)) % 64)].push_back({cost, n}); waiting++;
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
