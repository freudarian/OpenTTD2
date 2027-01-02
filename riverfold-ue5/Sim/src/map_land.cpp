// Riverfold: the land and water of a new map.
//
// 1. Broad shapes say where the ground rises and where the sea is.
// 2. Rain wears the land down along the way that water flows, first on a coarse grid and then on finer ones.
//    (Flow over all land: "priority flood". Wearing down: slope times the root of the area above, solved from the mouth up.)
// 3. Lakes are dug into valleys and fill up to the lowest edge.
// 4. Rivers follow the flow. Their lines are smoothed and get bends, and the land beside them becomes a valley floor.
#include "map_maker.h"
#include <bit>
#include <queue>

namespace rv {

static const int DX[8] = {1, 0, -1, 0, 1, -1, -1, 1}, DY[8] = {0, 1, 0, -1, 1, 1, -1, -1};
static constexpr double DIAGONAL = 1.41421356237309505;
static constexpr double WAY[8] = {1, 1, 1, 1, DIAGONAL, DIAGONAL, DIAGONAL, DIAGONAL};

std::string MapChoices::Problem() const
{
	auto size = [](int v) { return v == 2 || v == 4 || v == 8 || v == 16 || v == 32; };
	if (!size(this->width) || !size(this->depth)) return "Each side of the map must be 2, 4, 8, 16 or 32 km.";
	if (this->roughness > 100 || this->variety > 100 || this->sea > 100 || this->snow > 100 || this->desert > 100) return "A share must be from 0 to 100.";
	if (this->town_number > MOST_TOWNS) return "A map has at most " + std::to_string(MOST_TOWNS) + " towns.";
	if (this->site_number > MOST_SITES) return "A map has at most " + std::to_string(MOST_SITES) + " places for industries.";
	if (!Known(this->spread)) return "There is no such way to spread the towns.";
	if (!Known(this->names)) return "These names for towns are not here. An add-on may be missing.";
	if (this->rules < 1 || this->rules > RULES) return "This map was made by a newer version of Riverfold.";
	if (this->picture) {
		const HeightPicture &p = *this->picture;
		if (p.width < 2 || p.height < 2 || p.width > 16384 || p.height > 16384) return "The picture must be from 2 to 16,384 points wide and high.";
		if (p.grey.size() != size_t(p.width) * p.height) return "The picture is not complete.";
		if (p.highest < 1 || p.highest > 3000) return "The highest point must be from 1 to 3,000 m.";
		if (p.sea_level == 65535) return "With this sea level there is no land.";
	}
	return "";
}

/* ---------------------------------------------------------------- The broad shapes */

/** Chooses the sides with sea and the scale of the hills. */
void MapMaker::Begin()
{
	const MapChoices &c = this->plan.choices;
	this->random.state = c.seed * 0x9E3779B97F4A7C15ull + 77;
	this->seed = this->random.Next();
	this->plan.half = {c.width * 500.0, c.depth * 500.0};
	auto cells = [](double half) { return 4 * int(std::ceil((2 * half + 2048) / 128)); };
	this->plan.w = cells(this->plan.half.x) + 1;
	this->plan.h = cells(this->plan.half.y) + 1;
	this->plan.corner = {-(this->plan.w - 1) * 16.0, -(this->plan.h - 1) * 16.0};
	this->side = std::min(this->plan.half.x, this->plan.half.y) * 2;

	this->sides = c.sea_sides;
	if (c.sea_sides & MapChoices::ANY_SIDES) {
		/* One side, a corner, a bay of three, sometimes an island. */
		uint32_t first = this->random.Below(4), pick = this->random.Below(100);
		static const uint8_t ROUND[4] = {MapChoices::EAST, MapChoices::NORTH, MapChoices::WEST, MapChoices::SOUTH};
		int count = pick < 30 ? 1 : pick < 75 ? 2 : pick < 88 ? 3 : 4;
		if (c.sea > 60) count = std::max(count, 3);
		if (c.sea < 12) count = 1;
		this->sides = 0;
		for (int i = 0; i < count; i++) this->sides |= ROUND[(first + i) % 4];
	}
	if (c.sea == 0 || c.empty) this->sides = 0;

	static const double PEAK[] = {34, 190, 470, 860};
	/* A small map has no room for the highest mountains. */
	this->peak = std::min(PEAK[int(c.relief)], 30 + this->side * (c.relief == Relief::HighMountains ? 0.075 : 0.05));
	this->warp = this->random.Next();
	/* Smooth bays, ordinary coasts, or ragged ones with many inlets. */
	if (c.rules >= 7) { static const double RAGGED[] = {0.55, 1, 1, 1.7, 2.4}; this->ragged = RAGGED[Hash(int(c.seed & 0xffff), int(c.seed >> 16), this->seed + 30) % 5]; }
}

/** Metres from the coast, below 0 in the sea. */
double MapMaker::Coast(double x, double y) const
{
	const MapChoices &c = this->plan.choices;
	if (this->sides == 0) return 1e6;
	Vec2 half = this->plan.half;
	double reach = this->sea_reach;
	double bend = std::min(this->side * 0.22, 3600.0);
	double wave = bend * Noise(x / (bend * 2.3), y / (bend * 2.3), this->seed + 31) + this->ragged * bend * 0.42 * Noise(x / (bend * 0.8), y / (bend * 0.8), this->seed + 32)
		+ this->ragged * bend * 0.15 * Noise(x / (bend * 0.3), y / (bend * 0.3), this->seed + 33) + 70 * Noise(x / 330, y / 330, this->seed + 34);
	double d = 1e6;
	/* Two sides meet in a round corner. */
	auto add = [&](double v) { double k = this->side * 0.12, t = Clamp01(0.5 + (d - v) / (2 * k)); d = Lerp(d, v, t) - k * t * (1 - t); };
	if (this->sides & MapChoices::EAST) add(x + half.x - reach);
	if (this->sides & MapChoices::WEST) add(half.x - x - reach);
	if (this->sides & MapChoices::SOUTH) add(y + half.y - reach);
	if (this->sides & MapChoices::NORTH) add(half.y - y - reach);
	d += wave;
	/* Islands and inlets, more of them with more sea. */
	double loose = Noise(x / 2900, y / 2900, this->seed + 35) + 0.4 * Noise(x / 1100, y / 1100, this->seed + 36);
	if (d < 0) d += std::max(0.0, loose - 0.62) * 5200 * SmoothStep(-2600, -500, d);
	if (c.sea > 50) d -= std::max(0.0, -loose - 0.35 + (c.sea - 50) * 0.004) * 9000;
	return d;
}

/** Moves the coast until the sea has the share that the player wants. */
void MapMaker::FitSea()
{
	const MapChoices &c = this->plan.choices;
	if (this->sides == 0) return;
	double want = c.sea / 100.0, low = -this->side * 0.4, high = this->side * 0.75;
	Vec2 half = this->plan.half;
	for (int k = 0; k < 12; k++) {
		this->sea_reach = (low + high) / 2;
		int sea = 0;
		for (int j = 0; j < 48; j++) for (int i = 0; i < 48; i++) sea += this->Coast((i + 0.5) / 24 * half.x - half.x, (j + 0.5) / 24 * half.y - half.y) < 0;
		if (sea < want * 48 * 48) low = this->sea_reach; else high = this->sea_reach;
	}
}

/** How fast the ground rises here, from 0 to about 1.3. */
double MapMaker::Rise(double x, double y, double coast) const
{
	const MapChoices &c = this->plan.choices;
	double variety = c.variety / 100.0;
	/* Regions are a few kilometres wide on a small map and larger on a big one. */
	double scale = std::clamp(this->side * 0.30, 1500.0, 6800.0);
	double wx = x + scale * 0.35 * Noise(x / scale, y / scale, this->warp), wy = y + scale * 0.35 * Noise(x / scale, y / scale, this->warp + 1);
	double region = 0.5 + 0.62 * Noise(wx / scale, wy / scale, this->warp + 2) + 0.20 * Noise(wx / scale * 2.3, wy / scale * 2.3, this->warp + 3);
	/* Ranges: long and narrow, where the noise is near 0. */
	double range = 1 - std::abs(Noise(wx / (scale * 1.2), wy / (scale * 1.2), this->warp + 4)) * 2.4;
	double high = std::max(SmoothStep(0.44, 0.88, region), 0.95 * SmoothStep(0.5, 0.95, range) * SmoothStep(0.22, 0.6, region));
	/* Plains stay nearly level. Also in the mountains there are some. */
	double plain = c.relief == Relief::Flat ? 0.25 : c.relief == Relief::Hilly ? 0.10 : 0.055;
	double even = c.relief == Relief::Flat ? 0.6 : 0.52;
	if (c.rules >= 7 && c.relief == Relief::Flat) { plain = 0.12; even = 0.5; high = std::min(1.35, 1.35 * high); } // Low ridges between real plains, not one even slope.
	double rise = Lerp(even, Lerp(plain, 1.12, high), 0.25 + 0.75 * variety);
	rise *= 1 + 0.45 * Noise(x / 1300, y / 1300, this->warp + 5) + 0.25 * Noise(x / 520, y / 520, this->warp + 6);
	/* Some coasts have cliffs, others beaches and marshes. */
	double wild = SmoothStep(-0.15, 0.35, Noise(x / (scale * 0.6), y / (scale * 0.6), this->warp + 7));
	double shore = std::min(1700.0, this->side * 0.12);
	return std::max(0.015, rise) * Lerp(0.12, 1.0, SmoothStep(Lerp(120, -100, wild), Lerp(shore, 160, wild), coast));
}

/* ---------------------------------------------------------------- Flowing water */

/** Finds the way of the water from every point, and the order from the mouths up. */
void MapMaker::Flood(Level &l, bool keep_filled)
{
	const int n = l.w * l.h;
	l.to.assign(n, -1);
	l.order.clear();
	l.order.reserve(n);
	std::vector<uint8_t> state(n, 0); // 1: waits, 2: done.
	std::vector<float> &level = l.filled;
	level.resize(n);
	struct Wait { float z; int at; bool operator<(const Wait &o) const { return this->z > o.z || (this->z == o.z && this->at > o.at); } };
	std::vector<Wait> store;
	store.reserve(n / 8);
	std::priority_queue<Wait> open(std::less<Wait>(), std::move(store));
	for (int j = 0; j < l.h; j++) for (int i = 0; i < l.w; i++) {
		int at = j * l.w + i;
		if (l.kind[at] == LAND) continue;
		level[at] = std::max(l.z[at], l.kind[at] == SEA ? 0.0f : l.z[at]);
		if (l.kind[at] == SEA) {
			bool beside = false;
			for (int k = 0; k < 8; k++) { int a = i + DX[k], b = j + DY[k]; beside |= a >= 0 && b >= 0 && a < l.w && b < l.h && l.kind[b * l.w + a] != SEA; }
			if (!beside) { state[at] = 2; continue; }
		}
		state[at] = 1;
		open.push({level[at], at});
	}
	while (!open.empty()) {
		int at = open.top().at;
		open.pop();
		state[at] = 2;
		l.order.push_back(at);
		int i = at % l.w, j = at / l.w;
		double best = l.to[at] >= 0 ? 0 : 1e9;
		for (int k = 0; k < 8; k++) {
			int a = i + DX[k], b = j + DY[k];
			if (a < 0 || b < 0 || a >= l.w || b >= l.h) continue;
			int o = b * l.w + a;
			if (state[o] == 2) {
				/* A little chance in the choice, or all valleys would follow the directions of the grid. */
				double drop = (double(level[at]) - level[o]) / WAY[k] * (0.72 + 0.56 * Hash01(at, k, this->seed));
				if (drop > best) { best = drop; l.to[at] = o; }
			} else if (state[o] == 0) {
				state[o] = 1;
				l.to[o] = at;
				level[o] = std::max(l.z[o], level[at]);
				open.push({level[o], o});
			}
		}
	}
	if (!keep_filled) for (int at : l.order) l.z[at] = level[at];
}

/** Adds up the rain, in square kilometres of ordinary land. */
void MapMaker::Gather(Level &l) const
{
	const double cell = l.cell * l.cell / 1e6;
	l.water.assign(l.z.size(), 0);
	for (int at : l.order) l.water[at] += float(cell);
	for (const Inflow &in : this->inflows) {
		int i = std::clamp(int((in.p.x - this->plan.corner.x) / l.cell + 0.5), 0, l.w - 1), j = std::clamp(int((in.p.y - this->plan.corner.y) / l.cell + 0.5), 0, l.h - 1);
		if (l.kind[j * l.w + i] == LAND) l.water[j * l.w + i] += float(in.water);
	}
	for (size_t k = l.order.size(); k-- > 0;) { int at = l.order[k]; if (l.to[at] >= 0) l.water[l.to[at]] += l.water[at]; }
}

void MapMaker::Creep(Level &l, const Parallel &parallel)
{
	std::vector<float> next = l.z;
	parallel(l.h, [&](int j) {
		if (j == 0 || j == l.h - 1) return;
		for (int i = 1; i + 1 < l.w; i++) {
			size_t at = size_t(j) * l.w + i;
			if (l.kind[at] != LAND) continue;
			/* Strong rivers carry the soil away. */
			double k = 0.75 / (1 + 2.2 * l.water[at]);
			const float *z = l.z.data() + at;
			double mean = (2.0 * (double(z[-1]) + z[1] + z[-l.w] + z[l.w]) + z[-l.w - 1] + z[-l.w + 1] + z[l.w - 1] + z[l.w + 1]) / 12;
			next[at] = float(std::max(0.2, Lerp(z[0], mean, k)));
		}
	});
	l.z.swap(next);
}

void MapMaker::Wear(Level &l, int times, double steepest, int soft, const Parallel &parallel)
{
	const double strength = this->peak / 6.2;
	for (int t = 0; t < times; t++) {
		this->Flood(l, true);
		this->Gather(l);
		for (int at : l.order) {
			int to = l.to[at];
			if (to < 0 || l.kind[at] != LAND) continue;
			bool slanted = at % l.w != to % l.w && at / l.w != to / l.w;
			double way = l.cell * (slanted ? DIAGONAL : 1);
			double f = 1.6 * std::sqrt(l.water[at] * 1e6 + 26000) / way;
			double z = (l.z[at] + 1.6 * strength * l.rise[at] + f * l.z[to]) / (1 + f);
			l.z[at] = float(std::clamp(z, l.z[to] + 1e-4, l.z[to] + steepest * way));
		}
		/* Soil creeps down. This makes round hills, and leaves out gullies that are too small. */
		for (int k = 0; k < soft; k++) this->Creep(l, parallel);
	}
}

void MapMaker::Setup(Level &l, int cell, const Parallel &parallel)
{
	l.cell = cell;
	l.w = (this->plan.w - 1) * MapPlan::CELL / cell + 1;
	l.h = (this->plan.h - 1) * MapPlan::CELL / cell + 1;
	size_t n = size_t(l.w) * l.h;
	l.z.resize(n); l.rise.resize(n); l.kind.resize(n); l.coast.resize(n);
	parallel(l.h, [&](int j) {
		for (int i = 0; i < l.w; i++) {
			size_t at = size_t(j) * l.w + i;
			double x = this->plan.corner.x + i * cell, y = this->plan.corner.y + j * cell;
			double coast = this->Coast(x, y);
			l.coast[at] = float(coast);
			l.rise[at] = float(this->Rise(x, y, coast));
			bool edge = i == 0 || j == 0 || i == l.w - 1 || j == l.h - 1;
			l.kind[at] = coast < 0 ? SEA : edge && this->Leaves(x, y) ? MOUTH : LAND;
			if (l.kind[at] == SEA) l.z[at] = float(std::max(-34.0, coast * 0.02 - 1.2));
			else if (l.kind[at] == MOUTH) l.z[at] = float(this->peak * 0.03 + 4);
		}
	});
}

/** Whether water may leave the map at this point of the edge. */
bool MapMaker::Leaves(double x, double y) const
{
	/* With a sea, nearly all rivers go there. */
	double limit = this->sides != 0 ? 0.62 : 0.30;
	return Noise(x / 2300 + 0.5, y / 2300 + 0.5, this->seed + 40) > limit || (this->sides == 0 && std::abs(x - this->way_out.x) + std::abs(y - this->way_out.y) < 500);
}

/** Large rivers that come from beyond the map, so that a small map also has one. */
void MapMaker::ChooseInflows()
{
	const MapChoices &c = this->plan.choices;
	Vec2 end{-this->plan.corner.x, -this->plan.corner.y};
	uint32_t turn = this->random.Below(4);
	auto edge = [&](uint32_t s, double t) { return s == 0 ? Vec2{-end.x, t * end.y} : s == 1 ? Vec2{t * end.x, end.y} : s == 2 ? Vec2{end.x, t * end.y} : Vec2{t * end.x, -end.y}; };
	this->way_out = edge(turn, 0.3);
	if (c.rivers == Amount::None) return;
	int count = c.rivers == Amount::Few ? 1 : c.rivers == Amount::Normal ? 2 : 3;
	if (this->side < 6000) count = 1;
	for (int k = 0; k < count; k++) {
		Vec2 best{};
		double far = 0;
		for (int i = 0; i < 24; i++) {
			uint32_t s = this->random.Below(4);
			double t = this->random.Below(1601) / 1000.0 - 0.8;
			Vec2 p = edge(s, t);
			double d = std::min(this->Coast(p.x, p.y), this->sides == 0 ? (p - this->way_out).Length() : 1e9);
			for (const Inflow &o : this->inflows) d = std::min(d, (o.p - p).Length() * 0.8);
			d *= 0.7 + this->random.Below(1000) / 1600.0;
			if (d > far) { far = d; best = p; }
		}
		if (far > this->side * 0.2) this->inflows.push_back({best, (k == 0 ? 260.0 : 70.0) * (0.7 + this->random.Below(1000) / 1400.0)});
	}
}

/** Goes to a finer grid. */
static std::vector<float> Finer(const std::vector<float> &z, int w, int h)
{
	int fw = 2 * (w - 1) + 1, fh = 2 * (h - 1) + 1;
	std::vector<float> out(size_t(fw) * fh);
	for (int j = 0; j < fh; j++) for (int i = 0; i < fw; i++) {
		int a = i / 2, b = j / 2, c = std::min(a + (i & 1), w - 1), d = std::min(b + (j & 1), h - 1);
		out[size_t(j) * fw + i] = float((double(z[size_t(b) * w + a]) + z[size_t(b) * w + c] + z[size_t(d) * w + a] + z[size_t(d) * w + c]) / 4);
	}
	return out;
}

bool MapMaker::MakeLand(const Parallel &parallel, const MapProgress &progress)
{
	const MapChoices &c = this->plan.choices;
	double steepest = 0.34 + 0.30 * c.roughness / 100.0;
	Level coarse;
	this->Setup(coarse, 128, parallel);
	for (size_t i = 0; i < coarse.z.size(); i++) if (coarse.kind[i] == LAND) coarse.z[i] = float(2 + this->peak * 0.1 * coarse.rise[i] + this->peak * 0.12 * Hash01(int(i), 5, this->seed));
	if (progress && !progress("Raising hills", 0.05)) return false;
	this->Wear(coarse, 26, steepest * 0.7, 1, parallel);
	Level middle;
	this->Setup(middle, 64, parallel);
	std::vector<float> z = Finer(coarse.z, coarse.w, coarse.h);
	for (size_t i = 0; i < z.size(); i++) if (middle.kind[i] == LAND) middle.z[i] = std::max(z[i], 0.3f) * float(0.96 + 0.08 * Hash01(int(i), 6, this->seed));
	if (progress && !progress("Rain wears down the land", 0.2)) return false;
	this->Wear(middle, 9, steepest * 0.85, 2 + int(this->peak / 300), parallel);
	Level &l = this->land;
	this->Setup(l, MapPlan::CELL, parallel);
	z = Finer(middle.z, middle.w, middle.h);
	for (size_t i = 0; i < z.size(); i++) if (l.kind[i] == LAND) l.z[i] = std::max(z[i], 0.3f) * float(0.98 + 0.04 * Hash01(int(i), 7, this->seed));
	if (progress && !progress("Rain wears down the land", 0.4)) return false;
	this->Wear(l, 3, steepest, 4 + int(this->peak / 90), parallel);
	return true;
}

/** The land of a picture. It stays as it is: only holes without a way out become lakes or are filled. */
void MapMaker::PictureLand(const Parallel &parallel)
{
	const HeightPicture &p = *this->plan.choices.picture;
	Level &l = this->land;
	l.cell = MapPlan::CELL; l.w = this->plan.w; l.h = this->plan.h;
	size_t n = size_t(l.w) * l.h;
	l.z.resize(n); l.rise.assign(n, 0.4f); l.kind.resize(n); l.coast.assign(n, 1e6f);
	Vec2 half = this->plan.half;
	auto grey = [&](int i, int j) { return double(p.grey[size_t(std::clamp(j, 0, p.height - 1)) * p.width + std::clamp(i, 0, p.width - 1)]); };
	parallel(l.h, [&](int j) {
		for (int i = 0; i < l.w; i++) {
			double u = (this->plan.corner.x + i * l.cell + half.x) / (2 * half.x), v = 1 - (this->plan.corner.y + j * l.cell + half.y) / (2 * half.y);
			if (this->plan.choices.rules >= 6) u = 1 - u; // West is where x is large. Older maps were turned over.
			u = Clamp01(u); v = Clamp01(v);
			for (int t = 0; t < p.turns % 4; t++) { double old = u; u = 1 - v; v = old; }
			/* The average of the points that this cell covers, or between the nearest ones. */
			double px = u * (p.width - 1), py = v * (p.height - 1);
			double rx = std::max(1.0, p.width * l.cell / (2 * half.x)), ry = std::max(1.0, p.height * l.cell / (2 * half.y));
			if (p.turns & 1) { rx = std::max(1.0, p.width * l.cell / (2 * half.y)); ry = std::max(1.0, p.height * l.cell / (2 * half.x)); }
			double sum = 0, weight = 0;
			for (int b = int(std::ceil(py - ry)); b <= int(std::floor(py + ry)); b++) for (int a = int(std::ceil(px - rx)); a <= int(std::floor(px + rx)); a++) {
				double k = (1 - std::abs(a - px) / rx) * (1 - std::abs(b - py) / ry);
				if (k > 0) { sum += k * grey(a, b); weight += k; }
			}
			double g = weight > 0 ? sum / weight : grey(int(std::lround(px)), int(std::lround(py)));
			double z = g >= p.sea_level ? (g - p.sea_level) / (65535.0 - p.sea_level) * p.highest + 0.5 : -1.5 - 30 * (p.sea_level - g) / p.sea_level;
			size_t at = size_t(j) * l.w + i;
			bool edge = i == 0 || j == 0 || i == l.w - 1 || j == l.h - 1;
			l.z[at] = float(z);
			l.kind[at] = z < 0 ? SEA : edge ? MOUTH : LAND;
		}
	});
}

/* ---------------------------------------------------------------- Lakes */

void MapMaker::DigLakes()
{
	const MapChoices &c = this->plan.choices;
	if (c.lakes == Amount::None || c.picture) return;
	Level &l = this->land;
	this->Flood(l, true);
	this->Gather(l);
	double area = this->plan.half.x * this->plan.half.y * 4 / 1e6, km = std::sqrt(area);
	double many = c.lakes == Amount::Few ? 0.4 : c.lakes == Amount::Normal ? 1 : 2.4;
	const bool flat = c.rules >= 7 && c.relief == Relief::Flat; // Its land is low everywhere, and has little else to look at.
	if (flat) many *= 1.8;
	const double least = flat ? 3.5 : 7;
	int want = int(many * (0.8 + 0.35 * km + 0.018 * area) + this->random.Below(1000) / 1000.0);
	std::vector<Vec2> done;
	for (int tries = 0; tries < want * 60 && int(done.size()) < want; tries++) {
		int at = l.order[this->random.Below(uint32_t(l.order.size()))];
		if (l.kind[at] != LAND || l.water[at] < 0.25 || l.water[at] > 60 || l.z[at] < least) continue;
		Vec2 p = this->At(l, at);
		/* Lake districts have many of them. */
		double here = Noise(p.x / 4200, p.y / 4200, this->seed + 50);
		if (this->random.Below(1000) > 1000 * SmoothStep(-0.25, 0.45, here)) continue;
		bool near = false;
		double size = 0.35 + this->random.Below(1000) / 1000.0;
		size *= size;
		double radius = 110 + 330 * size * std::min(1.0, this->side / 9000 + 0.2);
		int length = int((2 + this->random.Below(14)) * radius / 130);
		for (Vec2 o : done) near |= (o - p).Length() < 900 + radius * 2;
		if (near) continue;
		/* Down along the water. A long valley gives a long lake. */
		std::vector<int> way{at};
		while (int(way.size()) < length && l.to[way.back()] >= 0 && l.kind[l.to[way.back()]] == LAND && l.z[way.back()] > l.z[at] - 22) way.push_back(l.to[way.back()]);
		Vec2 end = this->At(l, way.back());
		if (!this->plan.Inside(p.x, p.y, radius + 100) || !this->plan.Inside(end.x, end.y, radius + 100) || l.kind[way.back()] != LAND) continue;
		double level = l.z[way.back()];
		if (level < least - (flat ? 0.5 : 1)) continue;
		double deep = 5 + 14 * size;
		int r = int(radius * 1.5 / l.cell) + 1;
		std::vector<std::pair<int, float>> cut;
		for (size_t s = 0; s + 2 < std::max<size_t>(way.size(), 3); s += 2) {
			int q = way[std::min(s, way.size() - 1)], qi = q % l.w, qj = q / l.w;
			for (int j = std::max(0, qj - r); j <= std::min(l.h - 1, qj + r); j++) for (int i = std::max(0, qi - r); i <= std::min(l.w - 1, qi + r); i++) {
				int o = j * l.w + i;
				if (l.kind[o] != LAND) continue;
				double d = std::sqrt(double((i - qi) * (i - qi) + (j - qj) * (j - qj))) * l.cell / radius;
				Vec2 v = this->At(l, o);
				d *= 1 + 0.45 * Noise(v.x / 420, v.y / 420, this->seed + 51) + 0.22 * Noise(v.x / 160, v.y / 160, this->seed + 52);
				if (d > 1.45) continue;
				/* A bowl, with a shore that rises slowly. */
				double z = d < 1 ? level - deep * (1 - d * d) : level + (d - 1) * radius * 0.16;
				double k = (1 - SmoothStep(0.95, 1.45, d)) * (1 - SmoothStep(9, 38, l.z[o] - level)); // Lakes follow the valley.
				if (z < l.z[o]) cut.push_back({o, float(Lerp(l.z[o], z, k))});
			}
		}
		for (auto [o, z] : cut) l.z[o] = std::min(l.z[o], z);
		done.push_back(p);
	}
}

/** Water stands where it has no way out. */
void MapMaker::FillLakes()
{
	Level &l = this->land;
	this->Flood(l, true);
	this->plan.lake_of.assign(l.z.size(), -1);
	std::vector<int> stack, cells;
	std::vector<uint8_t> seen(l.z.size(), 0);
	bool dry = this->plan.choices.lakes == Amount::None;
	for (int first : l.order) {
		if (seen[first] || l.kind[first] != LAND || l.filled[first] < l.z[first] + 0.05f) continue;
		float level = l.filled[first];
		cells.clear();
		stack.assign(1, first);
		seen[first] = 1;
		double deep = 0;
		Vec2 low = this->At(l, first), high = low;
		while (!stack.empty()) {
			int at = stack.back();
			stack.pop_back();
			cells.push_back(at);
			deep = std::max(deep, double(level - l.z[at]));
			Vec2 p = this->At(l, at);
			low = {std::min(low.x, p.x), std::min(low.y, p.y)}; high = {std::max(high.x, p.x), std::max(high.y, p.y)};
			for (int k = 0; k < 8; k++) {
				int a = at % l.w + DX[k], b = at / l.w + DY[k];
				if (a < 0 || b < 0 || a >= l.w || b >= l.h) continue;
				int o = b * l.w + a;
				if (seen[o] || l.kind[o] != LAND || l.filled[o] != level || l.z[o] >= level) continue;
				seen[o] = 1;
				stack.push_back(o);
			}
		}
		if (dry || cells.size() < 9 || deep < 2) { for (int at : cells) l.z[at] = level; continue; }
		int id = int(this->plan.lakes.size());
		for (int at : cells) { this->plan.lake_of[at] = id; l.z[at] = std::min(l.z[at], level - 0.8f); }
		double edge = l.cell * 1.5;
		this->plan.lakes.push_back({level, {low.x - edge, low.y - edge}, {high.x + edge, high.y + edge}, int(cells.size())});
	}
	this->Gather(l);
}

/* ---------------------------------------------------------------- Rivers */

/** Rivers become level near the sea, so that ships can sail in. */
static double Calm(double z) { return z <= 0 ? 0 : z < 12 ? 12 * std::max(0.0, (z / 12 - 0.22) / 0.78) * SmoothStep(0.15, 1, z / 12 + 0.15) : z; }

void MapMaker::DrawRivers()
{
	const MapChoices &c = this->plan.choices;
	if (c.rivers == Amount::None || c.empty) return;
	Level &l = this->land;
	double least = c.rivers == Amount::Few ? 9 : c.rivers == Amount::Normal ? 3.6 : 1.7;
	least *= std::clamp(this->side / 12000, 0.12, 1.0);
	if (c.climate == Climate::South) least *= 1.5;
	auto &rivers = this->plan.rivers;
	auto is_river = [&](int at) { return l.kind[at] != SEA && l.water[at] >= least; };
	/* The largest of the rivers that come together keeps its name. */
	std::vector<int> main(l.z.size(), -1);
	for (int at : l.order) if (is_river(at) && l.to[at] >= 0) { int &m = main[l.to[at]]; if (m < 0 || l.water[at] > l.water[m] || (l.water[at] == l.water[m] && at < m)) m = at; }
	struct Spot { int river = -1, point = -1; };
	std::vector<Spot> spot(l.z.size());
	for (int mouth : l.order) {
		if (!is_river(mouth)) continue;
		int to = l.to[mouth];
		bool joins = to >= 0 && l.kind[to] != SEA;
		if (joins && (main[to] == mouth || spot[to].river < 0)) continue;
		std::vector<int> cells;
		if (to >= 0) cells.push_back(to);
		for (int at = mouth; at >= 0; at = main[at]) cells.push_back(at);
		if (cells.size() < (joins ? 9u : 5u)) continue;
		int n = int(cells.size());

		/* Heights, from the mouth up. */
		std::vector<double> z(n), wide(n);
		std::vector<uint8_t> lake(n);
		for (int i = 0; i < n; i++) {
			int at = cells[i];
			lake[i] = this->plan.lake_of[at] >= 0;
			double w = std::min(5 + 4.2 * std::sqrt(double(l.water[at])), 120.0);
			wide[i] = l.kind[at] == SEA && n > 1 ? 0 : w;
			z[i] = lake[i] ? this->plan.lakes[this->plan.lake_of[at]].level : l.kind[at] == SEA ? 0 : Calm(l.filled[at] - 0.6 - std::min(2.0, w * 0.03));
		}
		/* Out of a lake it falls gently, as far as the land allows. */
		double lake_level = -1, since = 0;
		for (int i = n - 1; i > 0; i--) {
			if (lake[i]) { lake_level = z[i]; since = 0; continue; }
			since += l.cell;
			if (lake_level > 0 && l.kind[cells[i]] != SEA) z[i] = std::max(z[i], std::min(l.filled[cells[i]] - 0.6, lake_level - 0.015 * since));
		}
		if (wide[0] == 0) wide[0] = wide[1] * 1.35;
		Spot end{};
		if (joins) { end = spot[to]; z[0] = rivers[end.river].points[end.point].p.z; wide[0] = wide[1]; }
		for (int i = 1; i < n; i++) z[i] = std::max(z[i], z[i - 1]);
		std::vector<double> soft = z;
		for (int i = 1; i + 1 < n; i++) {
			if (lake[i]) continue;
			int r = 0;
			while (r < 7 && i - r - 1 >= 0 && i + r + 1 < n && !lake[i - r - 1] && !lake[i + r + 1]) r++;
			double sum = 0;
			for (int k = -r; k <= r; k++) sum += z[i + k];
			soft[i] = sum / (2 * r + 1);
		}
		z[0] = soft[0];
		for (int i = 1; i < n; i++) z[i] = lake[i] ? z[i] : std::max(soft[i], z[i - 1]);
		/* Beside a lake the river has the height of the lake, on both sides. */
		std::vector<double> flat = z;
		for (int i = 0; i < n; i++) {
			if (lake[i] || (joins && i == 0)) continue;
			if (i > 0 && lake[i - 1]) flat[i] = z[i - 1];
			for (int k = 1; k <= 2 && i + k < n; k++) if (lake[i + k]) { flat[i] = z[i + k] - 0.02 * k; break; }
		}
		z.swap(flat);
		for (int i = n - 2; i >= 0; i--) z[i] = std::max(0.0, std::min(z[i], z[i + 1]));

		/* The line: first smooth, then with bends on level land. */
		std::vector<Vec2> p(n);
		for (int i = 0; i < n; i++) p[i] = this->At(l, cells[i]);
		if (joins) p[0] = rivers[end.river].points[end.point].p.XY();
		for (int t = 0; t < 14; t++) {
			std::vector<Vec2> q = p;
			for (int i = 1; i + 1 < n; i++) q[i] = p[i] * 0.5 + (p[i - 1] + p[i + 1]) * 0.25;
			p.swap(q);
		}
		std::vector<Vec2> q = p;
		double phase = this->random.Below(6283) / 1000.0;
		for (int i = 1; i + 1 < n; i++) {
			int a = std::max(0, i - 6), b = std::min(n - 1, i + 6);
			double fall = (z[b] - z[a]) / ((b - a) * 36.0);
			double wave = std::max(200.0, 11 * wide[i]);
			phase += 2 * PI * 34 / wave * (0.8 + 0.5 * Noise(i / 9.0, 0.3, this->seed + uint32_t(mouth)));
			double calm = (1 - SmoothStep(0.0015, 0.012, fall)) * SmoothStep(0, 9, std::min(i, n - 1 - i));
			for (int k = std::max(0, i - 3); k <= std::min(n - 1, i + 3); k++) if (lake[k]) calm = 0;
			Vec2 side = (p[i + 1] - p[i - 1]).Unit().Left();
			q[i] = p[i] + side * (calm * wave * 0.17 * Sin(phase));
		}
		p.swap(q);
		for (int t = 0; t < 2; t++) for (int i = 1; i + 1 < n; i++) p[i] = p[i] * 0.6 + (p[i - 1] + p[i + 1]) * 0.2;

		River r;
		r.into = joins ? end.river : -1;
		r.to_sea = to >= 0 && l.kind[to] == SEA;
		int id = int(rivers.size());
		/* Between two points of the grid comes one more. */
		for (int i = n - 1; i >= 0; i--) {
			r.points.push_back({{p[i].x, p[i].y, z[i]}, float(wide[i]), lake[i] != 0});
			if (i > 0 || !joins) spot[cells[i]] = {id, int(r.points.size()) - 1};
			if (i == 0) break;
			Vec2 a = p[std::min(n - 1, i + 1)], b = p[i], d = p[i - 1], e = p[std::max(0, i - 2)];
			Vec2 half = (b + d) * 0.5625 - (a + e) * 0.0625;
			r.points.push_back({{half.x, half.y, (z[i] + z[i - 1]) / 2}, float((wide[i] + wide[i - 1]) / 2), lake[i] && lake[i - 1]});
		}
		/* The line may have moved off the lake or off the grid. */
		for (RiverPoint &q : r.points) {
			q.p.x = std::clamp(q.p.x, this->plan.corner.x + 1, -this->plan.corner.x - 1);
			q.p.y = std::clamp(q.p.y, this->plan.corner.y + 1, -this->plan.corner.y - 1);
			if (q.lake) q.lake = this->LakesAround(q.p.XY()) == 4;
		}
		/* Where it reaches the banks of a larger river, it has the same height. Before that it falls gently. */
		if (joins) {
			const std::vector<RiverPoint> &main_line = rivers[end.river].points;
			int from = std::max(0, end.point - 40), until = std::min(int(main_line.size()), end.point + 41), last = int(r.points.size()) - 1;
			bool reached = false;
			for (int i = std::max(0, last - 60); i <= last; i++) {
				for (int k = from; k < until && !reached; k++) reached = (main_line[k].p.XY() - r.points[i].p.XY()).Length() < main_line[k].width * 0.5 + r.points[i].width * 0.5 + 14;
				if (reached) { r.points[i].p.z = r.points[last].p.z; r.points[i].lake = r.points[last].lake; }
			}
		}
		/* No falls: a steep river cuts deeper. Beside a lake it already has the height of the lake. */
		for (int i = int(r.points.size()) - 2; i >= 0; i--) if (!r.points[i].lake) r.points[i].p.z = std::min(r.points[i].p.z, std::max(r.points[i + 1].p.z + 0.14 * (r.points[i].p.XY() - r.points[i + 1].p.XY()).Length(), this->LakeNear(r.points[i].p.XY()) - 0.05));
		/* A spring beside a lake that lies higher would drain it. */
		size_t dry = 0;
		while (dry + 8 < r.points.size() && !r.points[dry].lake && this->LakeNear(r.points[dry].p.XY()) > r.points[dry].p.z + 0.3) dry++;
		if (dry > 0) {
			r.points.erase(r.points.begin(), r.points.begin() + long(dry));
			for (int at : cells) if (spot[at].river == id) { spot[at].point -= int(dry); if (spot[at].point < 0) spot[at] = {}; }
		}
		/* A larger stream that comes in makes it wider, but not at once. */
		for (size_t i = 1; i < r.points.size(); i++) r.points[i].width = std::min(r.points[i].width, r.points[i - 1].width + 0.22f * float((r.points[i].p.XY() - r.points[i - 1].p.XY()).Length()));
		/* A spring is narrow. */
		if (l.water[cells[n - 1]] < least * 6) for (size_t i = 0; i < std::min<size_t>(r.points.size(), 24); i++) r.points[i].width *= float(0.35 + 0.65 * i / 24.0);
		rivers.push_back(std::move(r));
	}
}

/** How many of the four points of the grid around this place lie in a lake. */
int MapMaker::LakesAround(Vec2 p) const
{
	int i = std::clamp(int((p.x - this->plan.corner.x) / this->land.cell), 0, this->land.w - 2), j = std::clamp(int((p.y - this->plan.corner.y) / this->land.cell), 0, this->land.h - 2), n = 0;
	for (int k = 0; k < 4; k++) n += this->plan.lake_of[size_t(j + (k >> 1)) * this->land.w + i + (k & 1)] >= 0;
	return n;
}

/** The level of the highest lake within some 40 m, or a very low number. */
double MapMaker::LakeNear(Vec2 p) const
{
	double level = -1e9;
	int i = int((p.x - this->plan.corner.x) / this->land.cell), j = int((p.y - this->plan.corner.y) / this->land.cell);
	for (int b = std::max(0, j - 1); b <= std::min(this->land.h - 1, j + 2); b++) for (int a = std::max(0, i - 1); a <= std::min(this->land.w - 1, i + 2); a++) {
		int id = this->plan.lake_of[size_t(b) * this->land.w + a];
		if (id >= 0) level = std::max(level, this->plan.lakes[id].level);
	}
	return level;
}

/** Makes level ground beside the rivers. */
void MapMaker::ShapeValleys()
{
	Level &l = this->land;
	size_t n = l.z.size();
	std::vector<float> sum(n, 0), weight(n, 0), share(n, 0);
	auto &away = this->plan.river_away;
	away.assign(n, 1500);
	for (const River &r : this->plan.rivers) {
		int count = int(r.points.size());
		for (int i = 0; i < count; i += 2) {
			const RiverPoint &p = r.points[i];
			int ci = int((p.p.x - this->plan.corner.x) / l.cell + 0.5), cj = int((p.p.y - this->plan.corner.y) / l.cell + 0.5);
			if (ci >= 0 && cj >= 0 && ci < l.w && cj < l.h) away[size_t(cj) * l.w + ci] = 0;
			if (p.lake) continue;
			const RiverPoint &up = r.points[std::max(0, i - 24)], &down = r.points[std::min(count - 1, i + 24)];
			double fall = (up.p.z - down.p.z) / std::max(50.0, (up.p.XY() - down.p.XY()).Length());
			double calm = 1 - SmoothStep(0.002, 0.025, fall);
			double flat = p.width * (0.5 + 1.6 * calm) + 14 + 40 * calm, reach = flat * 2.2 + 70 + 110 * calm;
			int k = int(reach / l.cell) + 1;
			for (int j = std::max(0, cj - k); j <= std::min(l.h - 1, cj + k); j++) for (int a = std::max(0, ci - k); a <= std::min(l.w - 1, ci + k); a++) {
				size_t at = size_t(j) * l.w + a;
				if (l.kind[at] == SEA || this->plan.lake_of[at] >= 0) continue;
				double d = (this->At(l, int(at)) - p.p.XY()).Length();
				if (d >= reach) continue;
				double q = (1 - d / reach) * (1 - d / reach) / (d + 10);
				q *= q;
				sum[at] += float(q * (p.p.z + 1.1 + 0.012 * d));
				weight[at] += float(q);
				share[at] = std::max(share[at], float(1 - SmoothStep(flat, reach, d)));
			}
		}
	}
	for (size_t i = 0; i < n; i++) if (share[i] > 0) l.z[i] = float(Lerp(l.z[i], double(sum[i]) / weight[i], share[i]));
	/* Land beside a lake is always above it. */
	for (int j = 0; j < l.h; j++) for (int i = 0; i < l.w; i++) {
		int id = this->plan.lake_of[size_t(j) * l.w + i];
		if (id < 0) continue;
		for (int b = std::max(0, j - 2); b <= std::min(l.h - 1, j + 2); b++) for (int a = std::max(0, i - 2); a <= std::min(l.w - 1, i + 2); a++) {
			size_t at = size_t(b) * l.w + a;
			if (this->plan.lake_of[at] >= 0 || l.kind[at] == SEA) continue;
			bool beside = std::abs(a - i) < 2 && std::abs(b - j) < 2;
			l.z[at] = std::max(l.z[at], float(this->plan.lakes[id].level + (beside ? 1.6 : 0.9)));
		}
	}
	for (size_t i = 0; i < n; i++) if (l.kind[i] != SEA && this->plan.lake_of[i] < 0) l.z[i] = std::max(l.z[i], 0.6f);
	Spread(away, l.w, l.h, l.cell, 1500);
}

/** Distances to the nearest 0, in two passes. */
void MapMaker::Spread(std::vector<float> &d, int w, int h, double cell, double most)
{
	float one = float(cell), slanted = float(cell * DIAGONAL);
	auto pull = [&](int i, int j, int a, int b, float way) { if (a >= 0 && b >= 0 && a < w && b < h) d[size_t(j) * w + i] = std::min(d[size_t(j) * w + i], d[size_t(b) * w + a] + way); };
	for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) { pull(i, j, i - 1, j, one); pull(i, j, i, j - 1, one); pull(i, j, i - 1, j - 1, slanted); pull(i, j, i + 1, j - 1, slanted); }
	for (int j = h - 1; j >= 0; j--) for (int i = w - 1; i >= 0; i--) { pull(i, j, i + 1, j, one); pull(i, j, i, j + 1, one); pull(i, j, i + 1, j + 1, slanted); pull(i, j, i - 1, j + 1, slanted); }
	for (float &v : d) v = std::min(v, float(most));
}

/** Keeps what the finished map needs. */
void MapMaker::Finish(const Parallel &parallel)
{
	MapPlan &m = this->plan;
	Level &l = this->land;
	const MapChoices &c = m.choices;
	size_t n = l.z.size();
	/* The floor of the sea sinks slowly. */
	std::vector<float> off(n);
	for (size_t i = 0; i < n; i++) off[i] = l.kind[i] == SEA ? 1e6f : 0;
	Spread(off, l.w, l.h, l.cell, 3000);
	if (!c.picture) for (size_t i = 0; i < n; i++) if (l.kind[i] == SEA) l.z[i] = float(-1.0 - (c.rules >= 2 ? 9 * SmoothStep(0, 180, off[i]) : 0) - 36 * SmoothStep(-250, 2200, off[i]) - off[i] * 0.004 + 36 * SmoothStep(-250, 2200, 0));
	std::vector<float> water(n); // Metres to any water.
	for (size_t i = 0; i < n; i++) water[i] = l.kind[i] == SEA || m.lake_of[i] >= 0 ? 0 : m.river_away.empty() ? 1500 : m.river_away[i];
	Spread(water, l.w, l.h, l.cell, 1500);
	if (m.river_away.empty()) m.river_away.assign(n, 1500);
	m.shore = std::vector<float>(n);
	for (size_t i = 0; i < n; i++) m.shore[i] = l.kind[i] == SEA || (m.lake_of[i] >= 0) ? 0 : 200;
	Spread(m.shore, l.w, l.h, l.cell, 200);
	m.height = l.z;
	m.bumps.resize(n);
	m.wet.resize(n);
	m.ground_seed = this->seed;
	double bump = 0.25 + 1.5 * c.roughness / 100.0;
	m.highest = 0;
	for (float z : m.height) m.highest = std::max(m.highest, double(z));
	parallel(l.h, [&](int j) {
		for (int i = 0; i < l.w; i++) {
			size_t at = size_t(j) * l.w + i;
			Vec2 p = this->At(l, int(at));
			double sx = l.z[size_t(j) * l.w + std::min(i + 1, l.w - 1)] - l.z[size_t(j) * l.w + std::max(i - 1, 0)], sy = l.z[size_t(std::min(j + 1, l.h - 1)) * l.w + i] - l.z[size_t(std::max(j - 1, 0)) * l.w + i];
			double slope = std::sqrt(sx * sx + sy * sy) / (2 * l.cell);
			m.bumps[at] = c.empty ? 0 : float(bump * (0.35 + 9 * std::min(slope, 0.5)) * SmoothStep(20, 160, water[at]));
			double wet = 0.5 + 0.55 * Noise(p.x / 5200, p.y / 5200, this->seed + 60) + 0.25 * Noise(p.x / 1700, p.y / 1700, this->seed + 61) + 0.25 * (1 - SmoothStep(60, 900, water[at])) - 0.08;
			m.wet[at] = float(Clamp01(wet));
		}
	});

	/* Deserts and snow take the share that the player wants. */
	std::vector<float> list;
	auto inside = [&](size_t at) { Vec2 p = this->At(l, int(at)); return l.kind[at] != SEA && m.Inside(p.x, p.y); };
	auto share = [&](double part) { if (list.empty()) return 0.0; size_t k = std::min(list.size() - 1, size_t(list.size() * part)); std::nth_element(list.begin(), list.begin() + k, list.end()); return double(list[k]); };
	if (c.climate == Climate::South) {
		double scale = std::clamp(this->side * 0.35, 1800.0, 8000.0);
		m.dry.resize(n);
		parallel(l.h, [&](int j) { for (int i = 0; i < l.w; i++) {
			size_t at = size_t(j) * l.w + i;
			Vec2 p = this->At(l, int(at));
			m.dry[at] = float(Noise(p.x / scale, p.y / scale, this->seed + 62) + 0.3 * Noise(p.x / scale * 3, p.y / scale * 3, this->seed + 63) - 0.45 * (1 - SmoothStep(20, 420, water[at])));
		} });
		for (size_t i = 0; i < n; i++) if (inside(i)) list.push_back(m.dry[i]);
		double limit = c.desert == 0 ? 1e6 : share(1 - c.desert / 100.0);
		for (float &v : m.dry) v = float(v - limit);
		m.dry_scale = scale; m.dry_limit = limit;
	} else if (c.climate == Climate::North && c.snow > 0) {
		for (size_t i = 0; i < n; i++) if (inside(i)) list.push_back(l.z[i]);
		m.snow_line = std::max(share(1 - c.snow / 100.0), 1.0);
	}

	/* Pieces of river, found by squares of 64 m. */
	for (River &r : m.rivers) {
		for (RiverPoint &p : r.points) if (p.lake) p.lake = m.Land(p.p.x, p.p.y) < p.p.z - 0.6;
		int count = int(r.points.size());
		for (int i = 0; i + 1 < count; i++) {
			const RiverPoint &a = r.points[i], &b = r.points[i + 1];
			if (a.lake && b.lake) continue;
			/* Banks end softly at the mouth. */
			auto quiet = [&](int k) { return float(r.points[k].lake || (k + 1 < count && r.points[k + 1].lake) || (k + 2 < count && r.points[k + 2].lake) ? 0 : r.to_sea ? SmoothStep(0, 6, count - 1 - k) : 1); };
			m.reaches.push_back({a.p.XY(), b.p.XY(), float(a.p.z), float(b.p.z), a.width, b.width, a.lake, b.lake, quiet(i), quiet(i + 1)});
		}
	}
	m.bw = (m.w - 1) / 2 + 1; m.bh = (m.h - 1) / 2 + 1;
	std::vector<std::pair<uint32_t, uint32_t>> found;
	for (uint32_t k = 0; k < m.reaches.size(); k++) {
		const MapPlan::Reach &r = m.reaches[k];
		double far = std::max(r.wa, r.wb) * 0.5 + RIVER_BANK;
		int i0 = std::max(0, int((std::min(r.a.x, r.b.x) - far - m.corner.x) / 64)), i1 = std::min(m.bw - 1, int((std::max(r.a.x, r.b.x) + far - m.corner.x) / 64));
		int j0 = std::max(0, int((std::min(r.a.y, r.b.y) - far - m.corner.y) / 64)), j1 = std::min(m.bh - 1, int((std::max(r.a.y, r.b.y) + far - m.corner.y) / 64));
		for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) found.push_back({uint32_t(j * m.bw + i), k});
	}
	std::sort(found.begin(), found.end());
	m.bucket_start.assign(size_t(m.bw) * m.bh + 1, 0);
	for (auto [b, k] : found) { m.bucket_start[b + 1]++; m.bucket.push_back(k); }
	for (size_t i = 1; i < m.bucket_start.size(); i++) m.bucket_start[i] += m.bucket_start[i - 1];
}

std::shared_ptr<const MapPlan> MapPlan::Make(const MapChoices &choices, const Parallel &parallel, const MapProgress &progress)
{
	auto plan = std::make_shared<MapPlan>();
	plan->choices = choices;
	MapMaker maker(*plan);
	auto go = [&](const char *step, double done) { return !progress || progress(step, done); };
	maker.Begin();
	if (!go("Raising hills", 0)) return nullptr;
	if (choices.empty) {
		Level &l = maker.land;
		l.cell = CELL; l.w = plan->w; l.h = plan->h;
		size_t n = size_t(l.w) * l.h;
		l.z.assign(n, 6); l.kind.assign(n, LAND);
		plan->lake_of.assign(n, -1);
	} else if (choices.picture) {
		maker.PictureLand(parallel);
	} else {
		maker.FitSea();
		maker.ChooseInflows();
		if (!maker.MakeLand(parallel, progress)) return nullptr;
	}
	if (!choices.empty) {
		if (!go("Lakes fill up", 0.6)) return nullptr;
		maker.DigLakes();
		maker.FillLakes();
		if (!go("Rivers find their way", 0.75)) return nullptr;
		maker.DrawRivers();
		maker.ShapeValleys();
	}
	maker.Finish(parallel);
	if (!go("People settle", 0.85)) return nullptr;
	maker.PlaceTowns(parallel);
	if (!go("Farms, woods and mines", 0.95)) return nullptr;
	maker.PlaceSites();
	maker.PlaceLandmarks();
	go("Ready", 1);
	return plan;
}

} // namespace rv
