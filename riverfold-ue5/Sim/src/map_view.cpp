// Riverfold: reading a finished map: heights, water, ground and pictures.
#include "map_maker.h"
#include <bit>

namespace rv {

double MapPlan::Between(const std::vector<float> &grid, double x, double y) const
{
	double u = std::clamp((x - this->corner.x) / CELL, 0.0, this->w - 1.001), v = std::clamp((y - this->corner.y) / CELL, 0.0, this->h - 1.001);
	int i = int(u), j = int(v);
	u -= i; v -= j;
	const float *a = grid.data() + size_t(j) * this->w + i, *b = a + this->w;
	return Lerp(Lerp(a[0], a[1], u), Lerp(b[0], b[1], u), v);
}

static void SplineShares(double t, double *k) { double s = 1 - t; k[0] = s * s * s / 6; k[1] = (3 * t * t * t - 6 * t * t + 4) / 6; k[3] = t * t * t / 6; k[2] = 1 - k[0] - k[1] - k[3]; }

/** Smooth in height and slope, and never beyond the points of the grid around it. */
double MapPlan::Spline(const std::vector<float> &grid, double x, double y) const
{
	double u = std::clamp((x - this->corner.x) / CELL, 0.0, this->w - 1.001), v = std::clamp((y - this->corner.y) / CELL, 0.0, this->h - 1.001);
	int i = int(u), j = int(v);
	u -= i; v -= j;
	double kx[4], ky[4];
	SplineShares(u, kx); SplineShares(v, ky);
	double sum = 0;
	for (int b = 0; b < 4; b++) {
		const float *row = grid.data() + size_t(std::clamp(j + b - 1, 0, this->h - 1)) * this->w;
		double line = 0;
		if (i >= 1 && i + 2 < this->w) line = kx[0] * row[i - 1] + kx[1] * row[i] + kx[2] * row[i + 1] + kx[3] * row[i + 2];
		else for (int a = 0; a < 4; a++) line += kx[a] * row[std::clamp(i + a - 1, 0, this->w - 1)];
		sum += ky[b] * line;
	}
	return sum;
}

double MapPlan::Land(double x, double y) const
{
	double z = this->Spline(this->height, x, y);
	double bump = this->Between(this->bumps, x, y);
	if (bump > 0) z += bump * (Noise(x / 88, y / 88, this->choices.seed + 101) + 0.42 * Noise(x / 35, y / 35, this->choices.seed + 102)) * SmoothStep(0, 5, std::abs(z));
	return z;
}

/** As in a mirror at the edge. */
Vec2 MapPlan::Mirror(Vec2 p) const
{
	auto fold = [](double v, double most) {
		if (std::abs(v) <= most) return v;
		const double round = 4 * most, at = v + most - std::floor((v + most) / round) * round;
		return at < 2 * most ? at - most : 3 * most - at;
	};
	return {fold(p.x, this->half.x + EDGE), fold(p.y, this->half.y + EDGE)};
}

double MapPlan::Outland(double x, double y) const
{
	const double out = std::max(std::abs(x) - this->half.x, std::abs(y) - this->half.y) - EDGE;
	if (out <= 0) return this->Height(x, y);
	/* First as in a mirror, so that there is no seam. Then hills of its own, because a small map would be seen again and again. */
	const uint32_t s = this->choices.seed;
	const double bend = std::min(out * 0.8, 900.0); // An island at the edge must not lie there twice.
	const Vec2 q = this->Mirror({x + bend * Noise(x / 1900, y / 1900, s + 135), y + bend * Noise(x / 1900, y / 1900, s + 136)});
	const double broad = Noise(x / 7100, y / 7100, s + 131) + 0.5 * Noise(x / 2900, y / 2900, s + 132) + 0.6 - 1.2 * this->choices.sea / 100.0;
	const double land = broad * this->highest * 0.5 + Clamp01(broad + 0.2) * this->highest * (0.22 * Noise(x / 1300, y / 1300, s + 133) + 0.09 * Noise(x / 480, y / 480, s + 134));
	const double seam = Lerp(this->Height(q.x, q.y), this->Land(q.x, q.y), SmoothStep(0, 60, out)); // Rivers have no water out here, so their beds end.
	/* Far out a coast of its own, or the land would end in a straight line where the picture stops: all is sea from ONLY_SEA on. */
	const Vec2 past{std::max(std::abs(x) - this->half.x - EDGE, 0.0), std::max(std::abs(y) - this->half.y - EDGE, 0.0)};
	const double coast = SmoothStep(4500, 10000, past.Length() + 1800 * Noise(x / 5200, y / 5200, s + 137) + 700 * Noise(x / 1500, y / 1500, s + 138));
	/* Not everywhere as wide, or a sea at the edge would get a straight shore. */
	const double wide = 2000 + 1500 * Noise(x / 2300, y / 2300, s + 140) + 500 * Noise(x / 900, y / 900, s + 141);
	return Lerp(Lerp(seam, std::max(land, -40.0), SmoothStep(0, std::max(wide, 900.0), out)), -40.0, coast);
}

double MapPlan::Height(double x, double y) const { return this->Shaped(x, y, this->Land(x, y)); }

void MapPlan::Corners(int x, int y, double *out) const
{
	/* The same sums as in Land. All four mostly lie in one square of the grid. */
	const double u = (x - this->corner.x) / CELL, v = (y - this->corner.y) / CELL, us[2] = {u, (x + 1 - this->corner.x) / CELL}, vs[2] = {v, (y + 1 - this->corner.y) / CELL};
	const int i = int(std::floor(u)), j = int(std::floor(v));
	if (i < 1 || j < 1 || i + 3 > this->w || j + 3 > this->h || us[1] >= i + 1 || vs[1] >= j + 1) { for (int k = 0; k < 4; k++) out[k] = this->Height(x + (k & 1), y + (k >> 1)); return; }
	double line[2][4], ky[2][4], bump[4];
	for (int a = 0; a < 2; a++) {
		double kx[4];
		SplineShares(us[a] - i, kx); SplineShares(vs[a] - j, ky[a]);
		for (int b = 0; b < 4; b++) {
			const float *row = this->height.data() + size_t(j + b - 1) * this->w;
			line[a][b] = kx[0] * row[i - 1] + kx[1] * row[i] + kx[2] * row[i + 1] + kx[3] * row[i + 2];
		}
	}
	const float *low = this->bumps.data() + size_t(j) * this->w + i, *high = low + this->w;
	bool any = false;
	for (int k = 0; k < 4; k++) { bump[k] = Lerp(Lerp(low[0], low[1], us[k & 1] - i), Lerp(high[0], high[1], us[k & 1] - i), vs[k >> 1] - j); any |= bump[k] > 0; }
	double wide[4], small[4];
	if (any) { NoiseCorners(x, y, 88, this->choices.seed + 101, wide); NoiseCorners(x, y, 35, this->choices.seed + 102, small); }
	for (int k = 0; k < 4; k++) {
		double z = 0;
		for (int b = 0; b < 4; b++) z += ky[k >> 1][b] * line[k & 1][b];
		if (bump[k] > 0) z += bump[k] * (wide[k] + 0.42 * small[k]) * SmoothStep(0, 5, std::abs(z));
		out[k] = this->Shaped(x + (k & 1), y + (k >> 1), z);
	}
}

void MapPlan::Heights(int x0, int y0, int size, float *out) const
{
	/* The same sums as in Spline and Between. What is the same for all metres of a row or a column is done once. */
	struct Along { int i; double u, k[4]; };
	std::vector<Along> xs(static_cast<size_t>(size));
	for (int n = 0; n < size; n++) {
		Along &a = xs[size_t(n)];
		a.u = std::clamp((x0 + n - this->corner.x) / CELL, 0.0, this->w - 1.001);
		a.i = int(a.u); a.u -= a.i;
		SplineShares(a.u, a.k);
	}
	struct Row { int j = -1; std::vector<double> of; };
	std::array<Row, 4> smooth;
	std::array<Row, 2> straight;
	auto spline = [&](int j) -> const double * {
		Row &r = smooth[size_t(j & 3)];
		if (r.j == j) return r.of.data();
		r.j = j; r.of.resize(xs.size());
		const float *row = this->height.data() + size_t(j) * this->w;
		for (size_t n = 0; n < xs.size(); n++) {
			const auto &[i, u, kx] = xs[n];
			double line = 0;
			if (i >= 1 && i + 2 < this->w) line = kx[0] * row[i - 1] + kx[1] * row[i] + kx[2] * row[i + 1] + kx[3] * row[i + 2];
			else for (int a = 0; a < 4; a++) line += kx[a] * row[std::clamp(i + a - 1, 0, this->w - 1)];
			r.of[n] = line;
		}
		return r.of.data();
	};
	auto between = [&](int j) -> const double * {
		Row &r = straight[size_t(j & 1)];
		if (r.j == j) return r.of.data();
		r.j = j; r.of.resize(xs.size());
		const float *row = this->bumps.data() + size_t(j) * this->w;
		for (size_t n = 0; n < xs.size(); n++) r.of[n] = Lerp(row[xs[n].i], row[xs[n].i + 1], xs[n].u);
		return r.of.data();
	};
	const NoiseRow wide(x0, size, 88, this->choices.seed + 101), small(x0, size, 35, this->choices.seed + 102);
	std::vector<double> bumps_wide(xs.size()), bumps_small(xs.size());
	for (int m = 0; m < size; m++) {
		const double y = y0 + m;
		wide.Fill(y, bumps_wide.data()); small.Fill(y, bumps_small.data());
		double v = std::clamp((y - this->corner.y) / CELL, 0.0, this->h - 1.001), ky[4];
		const int j = int(v), bj = int(std::floor((y - this->corner.y) / 64));
		v -= j;
		SplineShares(v, ky);
		const double *rows[4];
		for (int b = 0; b < 4; b++) rows[b] = spline(std::clamp(j + b - 1, 0, this->h - 1));
		const double *low = between(j), *high = between(j + 1);
		for (int n = 0; n < size; n++) {
			const double x = x0 + n;
			double z = 0;
			for (int b = 0; b < 4; b++) z += ky[b] * rows[b][n];
			const double bump = Lerp(low[n], high[n], v);
			if (bump > 0) z += bump * (bumps_wide[size_t(n)] + 0.42 * bumps_small[size_t(n)]) * SmoothStep(0, 5, std::abs(z));
			if (const int bi = int(std::floor((x - this->corner.x) / 64)); bi >= 0 && bj >= 0 && bi < this->bw && bj < this->bh) if (const size_t b = size_t(bj) * this->bw + bi; this->bucket_start[b] != this->bucket_start[b + 1]) z = this->Shaped(x, y, z);
			*out++ = float(z);
		}
	}
}

/** The land with the banks and beds of rivers. */
double MapPlan::Shaped(double x, double y, double z) const
{
	/* Close to a river: first banks that hold the water, then the bed. */
	int bi = int(std::floor((x - this->corner.x) / 64)), bj = int(std::floor((y - this->corner.y) / 64));
	if (bi < 0 || bj < 0 || bi >= this->bw || bj >= this->bh) return z;
	size_t b = size_t(bj) * this->bw + bi;
	double lift = -1e9, cut = 1e9;
	for (uint32_t k = this->bucket_start[b]; k < this->bucket_start[b + 1]; k++) {
		const Reach &r = this->reaches[this->bucket[k]];
		Vec2 way = r.b - r.a, from = Vec2{x, y} - r.a;
		double t = Clamp01(from.Dot(way) / std::max(1e-6, way.Dot(way)));
		double d = (from - way * t).Length(), half = Lerp(r.wa, r.wb, t) / 2, level = Lerp(r.za, r.zb, t), quiet = Lerp(r.quiet_a, r.quiet_b, t);
		if (d > half + RIVER_BANK) continue;
		if (quiet > 0.01) lift = std::max(lift, level + 0.9 * quiet - 0.2 - std::max(0.0, d - half - 14) * 0.10 - (1 - quiet) * 4);
		double deep = std::min(5.5, 0.7 + half * 0.10);
		/* The water ends at half: there the bed is exactly at its level. */
		double q = d / half;
		cut = std::min(cut, q < 1 ? level - deep * (1 - q * q) : level + (d - half) * 0.30 + (d - half) * (d - half) * 0.012);
	}
	if (lift > z) {
		/* Banks may not grow into a lake. */
		double lake = this->LakeAt(x, y);
		z += (lift - z) * (lake == NO_WATER ? 1 : SmoothStep(0, 0.6, z - lake));
	}
	return std::min(z, cut);
}

/** The level of the lake in this square of the grid, also where its shore is higher. */
double MapPlan::LakeAt(double x, double y) const
{
	double level = NO_WATER;
	if (this->lakes.empty()) return level;
	int i = std::clamp(int((x - this->corner.x) / CELL), 0, this->w - 2), j = std::clamp(int((y - this->corner.y) / CELL), 0, this->h - 2);
	for (int k = 0; k < 4; k++) if (int id = this->lake_of[size_t(j + (k >> 1)) * this->w + i + (k & 1)]; id >= 0) level = std::max(level, this->lakes[id].level);
	return level;
}

double MapPlan::Water(double x, double y, double ground) const
{
	double level = NO_WATER;
	int bi = int(std::floor((x - this->corner.x) / 64)), bj = int(std::floor((y - this->corner.y) / 64));
	if (bi >= 0 && bj >= 0 && bi < this->bw && bj < this->bh) {
		size_t b = size_t(bj) * this->bw + bi;
		double near = 1;
		for (uint32_t k = this->bucket_start[b]; k < this->bucket_start[b + 1]; k++) {
			const Reach &r = this->reaches[this->bucket[k]];
			Vec2 way = r.b - r.a, from = Vec2{x, y} - r.a;
			double t = Clamp01(from.Dot(way) / std::max(1e-6, way.Dot(way)));
			double q = (from - way * t).Length() / (Lerp(r.wa, r.wb, t) / 2);
			if (q < near) { near = q; level = Lerp(r.za, r.zb, t); }
		}
	}
	if (double lake = this->LakeAt(x, y); lake != NO_WATER && lake > this->Land(x, y)) level = std::max(level, lake);
	if (ground < 0 && level < 0) level = 0;
	return level > ground ? level : NO_WATER;
}

bool MapPlan::MayBeWet(double x0, double y0, double size) const
{
	if (!this->lakes.empty()) {
		const int i0 = std::max(0, int(std::floor((x0 - this->corner.x) / CELL))), i1 = std::min(this->w - 1, int((x0 + size - this->corner.x) / CELL) + 1);
		const int j0 = std::max(0, int(std::floor((y0 - this->corner.y) / CELL))), j1 = std::min(this->h - 1, int((y0 + size - this->corner.y) / CELL) + 1);
		for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) if (this->lake_of[size_t(j) * size_t(this->w) + size_t(i)] >= 0) return true;
	}
	const int a0 = std::max(0, int(std::floor((x0 - this->corner.x) / 64))), a1 = std::min(this->bw - 1, int(std::floor((x0 + size - this->corner.x) / 64)));
	const int b0 = std::max(0, int(std::floor((y0 - this->corner.y) / 64))), b1 = std::min(this->bh - 1, int(std::floor((y0 + size - this->corner.y) / 64)));
	for (int b = b0; b <= b1; b++) for (int a = a0; a <= a1; a++) if (const size_t n = size_t(b) * size_t(this->bw) + size_t(a); this->bucket_start[n] != this->bucket_start[n + 1]) return true;
	return false;
}

WaterShape MapPlan::WaterIn(double x0, double y0, double size) const
{
	WaterShape out;
	auto here = [&](double x, double y) { return x >= x0 && y >= y0 && x < x0 + size && y < y0 + size; };
	auto quad = [&](uint32_t a) { for (uint32_t k : {0u, 1u, 2u, 2u, 1u, 3u}) out.indices.push_back(a + k); };
	int i0 = std::max(0, int(std::floor((x0 - this->corner.x) / CELL)) - 1), i1 = std::min(this->w - 2, int((x0 + size - this->corner.x) / CELL) + 1);
	int j0 = std::max(0, int(std::floor((y0 - this->corner.y) / CELL)) - 1), j1 = std::min(this->h - 2, int((y0 + size - this->corner.y) / CELL) + 1);
	for (int j = j0; j <= j1 && !this->lakes.empty(); j++) for (int i = i0; i <= i1; i++) {
		double x = this->corner.x + i * CELL, y = this->corner.y + j * CELL;
		if (!here(x, y)) continue;
		double level = this->LakeAt(x + 0.5, y + 0.5);
		if (level == NO_WATER) continue;
		uint32_t a = uint32_t(out.points.size());
		for (int k = 0; k < 4; k++) { out.points.push_back({x + (k & 1) * CELL, y + (k >> 1) * CELL, level}); out.flow.push_back({}); }
		quad(a);
	}
	for (const River &r : this->rivers) {
		int n = int(r.points.size());
		/* The water reaches a little into the bank. */
		auto side = [&](int i) { return (r.points[std::min(i + 1, n - 1)].p.XY() - r.points[std::max(i - 1, 0)].p.XY()).Unit().Left() * (r.points[i].width * 0.5 + 0.4); };
		for (int i = 0; i + 1 < n; i++) {
			const RiverPoint &a = r.points[i], &b = r.points[i + 1];
			if (!here(a.p.x, a.p.y) || (a.lake && b.lake)) continue;
			uint32_t first = uint32_t(out.points.size());
			Vec2 way = b.p.XY() - a.p.XY();
			double speed = std::min(3.0, 0.35 + 22 * (a.p.z - b.p.z) / std::max(1.0, way.Length()));
			for (int k = 0; k < 4; k++) {
				const RiverPoint &p = k & 2 ? b : a;
				Vec2 at = p.p.XY() + side(k & 2 ? i + 1 : i) * (k & 1 ? 1 : -1);
				/* A hair below a lake or the sea, so that the two never fight for the same place. */
				out.points.push_back({at.x, at.y, p.p.z - 0.01});
				out.flow.push_back(way.Unit() * speed);
			}
			/* Seen along the river: right, left, right ahead, left ahead. */
			for (uint32_t k : {0u, 2u, 1u, 1u, 2u, 3u}) out.indices.push_back(first + k);
		}
	}
	return out;
}

double MapPlan::RiverDistance(double x, double y) const { return this->Between(this->river_away, x, y); }

double MapPlan::Slope(double x, double y) const
{
	double e = CELL;
	double sx = this->Spline(this->height, x + e, y) - this->Spline(this->height, x - e, y), sy = this->Spline(this->height, x, y + e) - this->Spline(this->height, x, y - e);
	return std::sqrt(sx * sx + sy * sy) / (2 * e);
}

/** The town here. @p share is 1 in the middle and 0 outside. */
const TownPlace *MapPlan::TownNear(double x, double y, double &share) const
{
	share = 0;
	const TownPlace *best = nullptr;
	int i = int(std::floor((x - this->corner.x) / 512)), j = int(std::floor((y - this->corner.y) / 512));
	if (i < 0 || j < 0 || i >= this->pw || j >= this->ph) return nullptr;
	for (uint16_t id : this->town_near[size_t(j) * this->pw + i]) {
		const TownPlace &t = this->towns[id];
		double s = 1 - (Vec2{x, y} - t.p).Length() / t.radius;
		if (s > share) { share = s; best = &t; }
	}
	return best;
}

double MapPlan::SnowRange() const { return std::max(12.0, this->highest * 0.06); }

/** In the depth of the winter the line comes down to the sea, when low land gets snow too. */
static double Lower(double winter, double low) { return low > 0 ? low * SmoothStep(0.35, 0.85, winter) : 0; }

double MapPlan::SnowFrom(double x, double y, double winter, double low) const
{
	if (this->snow_line > 1e8) return 1e9;
	const double range = this->SnowRange();
	return this->snow_line - range * (0.8 * Noise(x / 1500, y / 1500, this->choices.seed + 113) + 1.6 * winter) - Lower(winter, low) * (this->snow_line + 3 * range);
}

double MapPlan::SnowAt(double x, double y, double z, double winter, double low) const
{
	if (this->snow_line > 1e8) return 0;
	const uint32_t s = this->choices.seed;
	double range = this->SnowRange(), broad = Noise(x / 1500, y / 1500, s + 113), small = Noise(x / 92, y / 92, s + 112);
	/* On level land every small bump of the noise would show as a spot. */
	const double spots = this->choices.rules < 7 ? 0.3 : 0.3 * Clamp01((this->highest - 40) / 160);
	double over = (z - this->snow_line) / range + 0.8 * broad + spots * small + 1.6 * winter;
	if (this->choices.rules >= 7) over += 0.5 * (0.3 - spots) * Noise(x / 420, y / 420, s + 115);
	if (const double down = Lower(winter, low); down > 0) over += down * (this->snow_line / range + 3);
	return SmoothStep(-0.35, 0.35, over);
}

double GroundCost(const Ground &g)
{
	/* Fields must be bought, trees felled, rock blasted, and marsh filled up. */
	return 1 + 0.25 * g.farm + 0.25 * g.forest + 0.6 * g.jungle * g.forest + 0.9 * g.rock + 0.8 * g.marsh + 0.2 * g.sand + 0.15 * g.desert + 0.25 * g.snow;
}

Ground MapPlan::GroundAt(double x, double y, double z) const
{
	Ground g{};
	const MapChoices &c = this->choices;
	const uint32_t s = c.seed;
	/* Beyond the edge, only for the picture: at first as in a mirror, so that there is no seam, and soon ground of its own. */
	const double out = std::max(std::abs(x) - this->half.x, std::abs(y) - this->half.y) - EDGE, own = SmoothStep(0, 700, out);
	const Vec2 q = out > 0 ? this->Mirror({x, y}) : Vec2{x, y};
	double slope = this->Slope(q.x, q.y), wet = this->Between(this->wet, q.x, q.y), river = this->Between(this->river_away, q.x, q.y);
	if (out > 0) {
		const double sx = this->Outland(x + CELL, y) - this->Outland(x - CELL, y), sy = this->Outland(x, y + CELL) - this->Outland(x, y - CELL);
		slope = Lerp(slope, std::sqrt(sx * sx + sy * sy) / (2 * CELL), own);
		wet = Lerp(wet, Clamp01(0.42 + 0.55 * Noise(x / 5200, y / 5200, this->ground_seed + 60) + 0.25 * Noise(x / 1700, y / 1700, this->ground_seed + 61)), own); // As in the map, without its rivers.
		river = Lerp(river, 1500, own);
	}
	double patch = Noise(x / 330, y / 330, s + 111), small = Noise(x / 92, y / 92, s + 112), broad = Noise(x / 1500, y / 1500, s + 113);
	double town;
	this->TownNear(x, y, town);
	g.town = float(SmoothStep(0.0, 0.22, town));
	double free = 1 - g.town;
	g.rock = float(SmoothStep(0.42, 0.62, slope + 0.10 * small));
	double shore = this->Between(this->shore, q.x, q.y);
	if (out > 0) shore = Lerp(shore, std::min(200.0, std::max(z, 0.0) / std::max(slope, 0.01)), own);
	g.sand = float((1 - SmoothStep(0.7, 2.4, z)) * (1 - SmoothStep(30, 75, shore + 25 * small)) * (1 - g.rock));
	if (z < 0.2 && shore < 100) g.sand = float(1 - g.rock);

	if (!this->dry.empty()) {
		double dry = this->Between(this->dry, q.x, q.y);
		if (out > 0) dry = Lerp(dry, Noise(x / this->dry_scale, y / this->dry_scale, this->ground_seed + 62) + 0.3 * Noise(x / this->dry_scale * 3, y / this->dry_scale * 3, this->ground_seed + 63) - this->dry_limit, own);
		dry += 0.05 * patch;
		g.desert = float(SmoothStep(-0.03, 0.05, dry));
		g.jungle = float((1 - SmoothStep(-0.52, -0.34, dry)) * SmoothStep(0.35, 0.6, wet));
	}
	g.snow = float(this->SnowAt(x, y, z, 0) * (1 - 0.6 * SmoothStep(0.6, 0.85, slope)));
	/* Marsh: low and level, close to water. */
	if (c.wetlands != Amount::None) {
		double much = c.wetlands == Amount::Few ? 0.30 : c.wetlands == Amount::Normal ? 0.08 : -0.18;
		double soft = Noise(x / 2600, y / 2600, s + 114) + 0.45 * patch;
		g.marsh = float(SmoothStep(much, much + 0.25, soft) * (1 - SmoothStep(0.012, 0.035, slope)) * (1 - SmoothStep(110, 420, river + (z < 6 ? 0 : 60))) * free * (1 - g.desert) * (1 - g.sand));
	}

	/* Fields lie around farms and towns, never on slopes, sand or marsh. */
	double field = 0, wood = 0;
	int i = int(std::floor((x - this->corner.x) / 512)), j = int(std::floor((y - this->corner.y) / 512));
	if (i >= 0 && j >= 0 && i < this->pw && j < this->ph) {
		for (uint16_t id : this->site_near[size_t(j) * this->pw + i]) {
			const Site &site = this->sites[id];
			double d = (Vec2{x, y} - site.p).Length() / site.radius + 0.22 * patch;
			if (site.use == Use::Farm || site.use == Use::Plantation) field = std::max(field, 1 - SmoothStep(0.82, 0.92, d));
			if (site.use == Use::Forest) wood = std::max(wood, 1 - SmoothStep(0.7, 1.05, d));
		}
		for (uint16_t id : this->town_near[size_t(j) * this->pw + i]) {
			const TownPlace &t = this->towns[id];
			double d = ((Vec2{x, y} - t.p).Length() - t.radius) / (170 + t.radius * 0.35) + 0.5 * patch;
			field = std::max(field, 0.9 * (1 - SmoothStep(0.55, 0.8, d)) * SmoothStep(0.25, 0.45, wet));
		}
	}
	/* Beyond the edge no farm is known, so there are fields where a farm would like to be. */
	if (out > 0) field = SmoothStep(0.12, 0.2, Noise(x / 1900, y / 1900, s + 139) + 0.22 * patch) * SmoothStep(0.25, 0.45, wet) * own;
	double good = (1 - SmoothStep(0.055, 0.10, slope)) * (1 - g.sand) * (1 - g.marsh) * (1 - SmoothStep(0.3, 0.7, g.snow)) * free;
	g.farm = float(field * good * SmoothStep(16, 30, river) * (1 - 0.9 * g.desert * (1 - SmoothStep(150, 420, river))));

	/* Woods like wet land and slopes that nobody ploughs. */
	double many = c.trees == Amount::None ? -9 : c.trees == Amount::Few ? -0.26 : c.trees == Amount::Normal ? 0 : 0.26;
	double woods = 0.75 * broad + 0.42 * patch + 0.18 * small + 0.75 * (wet - 0.5) + 0.9 * std::min(slope, 0.35) - 0.10 + many;
	if (c.rules >= 7 && c.relief == Relief::Flat && c.trees != Amount::None) woods += 0.13 + 0.25 * broad; // There are no slopes for them, so they stand in larger woods.
	if (!this->dry.empty()) woods += 0.9 * g.jungle - 0.22 - 1.4 * g.desert * SmoothStep(25, 130, river);
	double line = c.climate == Climate::North ? this->snow_line + this->highest * 0.30 : 420 + 90 * broad;
	double top = 1 - SmoothStep(line, line + 80, z);
	woods = std::max(SmoothStep(0.04, 0.20, woods), c.trees == Amount::None ? 0 : wood * SmoothStep(-0.45, -0.25, small));
	g.forest = float(woods * top * (1 - g.farm) * (1 - g.sand) * free * (1 - 0.8 * g.rock) * (1 - 0.75 * g.marsh) * SmoothStep(0.5, 2.5, z));
	if (const auto painted = this->Repainted()) {
		/* Between the middles of four cells, and with an edge that is not quite straight. */
		const double u = (x + 9 * small + 7 * patch) / Painted::CELL - 0.5, v = (y + 9 * patch - 7 * small) / Painted::CELL - 0.5;
		const int i0 = int(std::floor(u)), j0 = int(std::floor(v));
		std::array<double, size_t(GroundPaint::COUNT)> much{};
		for (int k = 0; k < 4; k++) much[painted->At(i0 + k % 2, j0 + k / 2)] += (k % 2 ? u - i0 : 1 - u + i0) * (k / 2 ? v - j0 : 1 - v + j0);
		const double green = much[size_t(GroundPaint::Green)], desert = much[size_t(GroundPaint::Desert)], rock = much[size_t(GroundPaint::Rock)], rest = 1 - green - desert - rock;
		auto less = [](float &of, double by) { of = float(of * by); };
		for (float *of : {&g.forest, &g.farm}) less(*of, 1 - desert - rock);
		for (float *of : {&g.rock, &g.marsh, &g.desert, &g.jungle}) less(*of, rest);
		less(g.sand, 1 - rock);
		g.desert += float(desert); g.rock += float(rock);
		if (c.climate == Climate::South) g.jungle += float(green);
	}
	return g;
}

/* ---------------------------------------------------------------- Paint */

uint8_t Painted::At(int i, int j) const
{
	i += HALF; j += HALF;
	if (i < 0 || j < 0 || i >= 2 * HALF || j >= 2 * HALF) return 0;
	const auto s = this->squares.find(j / SIDE * SQUARES + i / SIDE);
	return s == this->squares.end() ? uint8_t(0) : (*s->second)[size_t(j % SIDE * SIDE + i % SIDE)];
}

std::shared_ptr<const Painted> Painted::With(const Painted *old, const std::vector<Change> &cells)
{
	auto out = old ? std::make_shared<Painted>(*old) : std::make_shared<Painted>();
	std::map<int32_t, std::shared_ptr<Square>> open;
	for (const Change &c : cells) {
		const int i = c.cell % (2 * HALF), j = c.cell / (2 * HALF), n = j / SIDE * SQUARES + i / SIDE;
		auto &square = open[n];
		if (!square) { const auto was = out->squares.find(n); square = was == out->squares.end() ? std::make_shared<Square>() : std::make_shared<Square>(*was->second); }
		(*square)[size_t(j % SIDE * SIDE + i % SIDE)] = c.after;
	}
	for (auto &[n, square] : open) if (std::all_of(square->begin(), square->end(), [](uint8_t v) { return v == 0; })) out->squares.erase(n); else out->squares[n] = square;
	return out;
}

void Painted::Save(Saver &s) const
{
	s.Size(this->squares);
	for (auto &[n, square] : this->squares) { s.Number(n); s.bytes.insert(s.bytes.end(), square->begin(), square->end()); }
}

bool Painted::Load(Loader &l)
{
	uint32_t count = 0;
	l.Number(count);
	for (uint32_t k = 0; k < count && l.Good(); k++) {
		int32_t n = 0;
		l.Number(n);
		auto square = std::make_shared<Square>();
		for (uint8_t &v : *square) { l.Number(v); if (v >= uint8_t(GroundPaint::COUNT)) return false; }
		if (n < 0 || n >= SQUARES * SQUARES || !this->squares.emplace(n, square).second) return false;
	}
	return l.Good();
}

uint64_t MapPlan::Digest() const
{
	uint64_t h = 1469598103934665603ull;
	auto add = [&](uint64_t v) { h = (h ^ v) * 1099511628211ull; h ^= h >> 29; };
	auto real = [&](double v) { add(std::bit_cast<uint64_t>(v)); };
	for (const auto *grid : {&this->height, &this->bumps, &this->river_away, &this->wet, &this->dry}) for (float v : *grid) add(std::bit_cast<uint32_t>(v));
	for (const River &r : this->rivers) for (const RiverPoint &p : r.points) { real(p.p.x); real(p.p.y); real(p.p.z); real(p.width); add(p.lake); }
	for (const Lake &l : this->lakes) { real(l.level); add(uint64_t(l.cells)); }
	for (const TownPlace &t : this->towns) { real(t.p.x); real(t.p.y); real(t.radius); add(uint64_t(t.people)); for (char ch : t.name) add(uint8_t(ch)); }
	for (const Site &s : this->sites) { add(uint64_t(s.use)); real(s.p.x); real(s.p.y); real(s.radius); }
	real(this->snow_line);
	for (const Landmark &l : this->landmarks) { add(uint64_t(l.kind)); real(l.p.x); real(l.p.y); real(l.turn); add(l.seed); for (char ch : l.name) add(uint8_t(ch)); }
	return h;
}

/* ---------------------------------------------------------------- Pictures */

struct Paint { double r, g, b; };
static Paint Mix(Paint a, Paint b, double t) { return {Lerp(a.r, b.r, t), Lerp(a.g, b.g, t), Lerp(a.b, b.b, t)}; }

std::vector<uint8_t> MapPlan::Picture(Vec2 low, Vec2 high, int width, int height, const Parallel &parallel, bool dots) const
{
	std::vector<uint8_t> out(size_t(width) * height * 3);
	double sx = (high.x - low.x) / width, sy = (high.y - low.y) / height;
	const Climate climate = this->choices.climate;
	parallel(height, [&](int row) {
		for (int col = 0; col < width; col++) {
			double x = (col + 0.5) * sx + low.x, y = high.y - (row + 0.5) * sy;
			double z = this->Height(x, y), water = this->Water(x, y);
			Paint c;
			/* A river stays visible from far away. */
			double e = std::max(12.0, sx * 0.75);
			if (water == NO_WATER && sx > 10 && this->RiverDistance(x, y) < 60) for (int k = 0; k < 4 && water == NO_WATER; k++) water = this->Water(x + (k == 0 ? sx : k == 1 ? -sx : 0) * 0.4, y + (k == 2 ? sy : k == 3 ? -sy : 0) * 0.4);
			if (water != NO_WATER) {
				c = Mix({104, 160, 178}, {38, 86, 122}, Clamp01((water - z) / 22));
			} else {
				Ground g = this->GroundAt(x, y, z);
				double up = Clamp01(z / std::max(120.0, this->highest));
				c = Mix({142, 168, 92}, {172, 166, 112}, up);
				if (climate == Climate::South) c = Mix({186, 176, 98}, {176, 150, 100}, up);
				if (climate == Climate::Toy) c = Mix({150, 208, 110}, {236, 186, 206}, up);
				c = Mix(c, {78, 130, 88}, g.marsh * 0.7);
				c = Mix(c, {226, 200, 144}, g.desert);
				if (g.farm > 0.05) {
					int32_t fi = int32_t(std::floor((x + 0.35 * y) / 170)), fj = int32_t(std::floor((y - 0.35 * x) / 120));
					double pick = Hash01(fi, fj, 9);
					Paint crop = pick < 0.35 ? Paint{218, 194, 104} : pick < 0.6 ? Paint{168, 186, 88} : pick < 0.8 ? Paint{166, 134, 92} : Paint{192, 204, 108};
					c = Mix(c, crop, g.farm);
				}
				c = Mix(c, climate == Climate::North ? Paint{62, 96, 74} : climate == Climate::Toy ? Paint{220, 120, 160} : g.jungle > 0.4 ? Paint{40, 104, 52} : Paint{74, 112, 60}, g.forest * 0.92);
				c = Mix(c, {234, 238, 244}, g.snow * (1 - 0.35 * g.forest));
				c = Mix(c, {148, 138, 126}, g.rock * 0.85);
				c = Mix(c, {232, 216, 168}, g.sand);
				c = Mix(c, {196, 122, 98}, g.town * 0.85);
				/* Light from the upper left corner of the screen: x goes to the left there. */
				double dx = this->Height(x + e, y) - this->Height(x - e, y), dy = this->Height(x, y + e) - this->Height(x, y - e);
				double light = std::clamp(1 + (dy + dx) / (2 * e) * 1.5, 0.45, 1.4);
				c = {c.r * light, c.g * light, c.b * light};
			}
			uint8_t *p = out.data() + (size_t(row) * width + col) * 3;
			p[0] = uint8_t(std::clamp(c.r, 0.0, 255.0)); p[1] = uint8_t(std::clamp(c.g, 0.0, 255.0)); p[2] = uint8_t(std::clamp(c.b, 0.0, 255.0));
		}
	});
	if (!dots) return out;
	auto dot = [&](Vec2 at, int size, Paint c) {
		int cx = int(std::floor((at.x - low.x) / sx)), cy = int(std::floor((high.y - at.y) / sy));
		for (int j = -size; j <= size; j++) for (int i = -size; i <= size; i++) {
			int a = cx + i, b = cy + j;
			if (a < 0 || b < 0 || a >= width || b >= height || i * i + j * j > size * size + 1) continue;
			bool edge = i * i + j * j > (size - 1) * (size - 1);
			uint8_t *p = out.data() + (size_t(b) * width + a) * 3;
			p[0] = edge ? 30 : uint8_t(c.r); p[1] = edge ? 30 : uint8_t(c.g); p[2] = edge ? 30 : uint8_t(c.b);
		}
	};
	static const Paint COLOUR[] = {{60, 60, 60}, {150, 150, 150}, {120, 70, 160}, {240, 210, 60}, {240, 150, 60}, {40, 170, 60}, {220, 90, 40}, {60, 130, 240}, {250, 250, 120}, {20, 230, 230}};
	for (const Site &s : this->sites) dot(s.p, 3, COLOUR[int(s.use)]);
	for (const TownPlace &t : this->towns) dot(t.p, 2 + int(t.size) * 2, {255, 255, 255});
	return out;
}

HeightPicture MapPlan::Heights(int width, int height, const Parallel &parallel) const
{
	HeightPicture out;
	out.width = width; out.height = height;
	out.grey.resize(size_t(width) * height);
	/* A tenth of the greys for the sea. */
	constexpr double SEA_GREY = 6554, DEEP = 40;
	out.highest = std::max(1, int(std::ceil(this->highest + 4)));
	out.sea_level = uint16_t(SEA_GREY);
	parallel(height, [&](int row) {
		for (int col = 0; col < width; col++) {
			double x = this->half.x - col * 2 * this->half.x / std::max(1, width - 1), y = this->half.y - row * 2 * this->half.y / std::max(1, height - 1);
			double z = this->Height(x, y), grey = z >= 0 ? SEA_GREY + z / out.highest * (65535 - SEA_GREY) : SEA_GREY - 1 + std::max(z, -DEEP) / DEEP * (SEA_GREY - 1);
			out.grey[size_t(row) * width + col] = uint16_t(std::clamp(grey, 0.0, 65535.0));
		}
	});
	return out;
}

} // namespace rv
