// Riverfold: generated land, brushes, and land that follows roads and tracks.
#include "rv/map.h"
#include "rv/terrain.h"
#include <bit>
#include <cstring>
#include <map>

namespace rv {

static double Slope(uint32_t h, double x, double y)
{
	/* Eight directions, all of the same length. */
	constexpr double D = 0.70710678118654752;
	switch (h & 7) {
		case 0: return x;
		case 1: return -x;
		case 2: return y;
		case 3: return -y;
		case 4: return (x + y) * D;
		case 5: return (x - y) * D;
		case 6: return (y - x) * D;
		default: return (-x - y) * D;
	}
}

double Noise(double x, double y, uint32_t seed)
{
	double fx = std::floor(x), fy = std::floor(y);
	int32_t ix = int32_t(fx), iy = int32_t(fy);
	double u = x - fx, v = y - fy;
	double su = u * u * u * (u * (u * 6 - 15) + 10), sv = v * v * v * (v * (v * 6 - 15) + 10);
	double a = Slope(Hash(ix, iy, seed), u, v), b = Slope(Hash(ix + 1, iy, seed), u - 1, v);
	double c = Slope(Hash(ix, iy + 1, seed), u, v - 1), d = Slope(Hash(ix + 1, iy + 1, seed), u - 1, v - 1);
	return 1.6 * Lerp(Lerp(a, b, su), Lerp(c, d, su), sv);
}

void NoiseCorners(int x0, int y0, double size, uint32_t seed, double *out)
{
	const double xs[2] = {x0 / size, (x0 + 1) / size}, ys[2] = {y0 / size, (y0 + 1) / size}, fx = std::floor(xs[0]), fy = std::floor(ys[0]);
	if (std::floor(xs[1]) != fx || std::floor(ys[1]) != fy) { for (int k = 0; k < 4; k++) out[k] = Noise(xs[k & 1], ys[k >> 1], seed); return; }
	const int32_t ix = int32_t(fx), iy = int32_t(fy);
	const uint32_t ha = Hash(ix, iy, seed), hb = Hash(ix + 1, iy, seed), hc = Hash(ix, iy + 1, seed), hd = Hash(ix + 1, iy + 1, seed);
	for (int k = 0; k < 4; k++) {
		const double u = xs[k & 1] - fx, v = ys[k >> 1] - fy, su = u * u * u * (u * (u * 6 - 15) + 10), sv = v * v * v * (v * (v * 6 - 15) + 10);
		out[k] = 1.6 * Lerp(Lerp(Slope(ha, u, v), Slope(hb, u - 1, v), su), Lerp(Slope(hc, u, v - 1), Slope(hd, u - 1, v - 1), su), sv);
	}
}

NoiseRow::NoiseRow(int x0, int count, double size, uint32_t seed) : size(size), seed(seed), at(size_t(count))
{
	for (int n = 0; n < count; n++) {
		const double x = (x0 + n) / size, fx = std::floor(x), u = x - fx;
		this->at[size_t(n)] = {int32_t(fx), u, u * u * u * (u * (u * 6 - 15) + 10)};
	}
}

void NoiseRow::Fill(double y0, double *out) const
{
	/* As in Noise, with the corners looked up once for all metres between them. */
	const double y = y0 / this->size, fy = std::floor(y), v = y - fy, sv = v * v * v * (v * (v * 6 - 15) + 10);
	const int32_t iy = int32_t(fy);
	for (size_t n = 0; n < this->at.size();) {
		const int32_t ix = this->at[n].i;
		const uint32_t ha = Hash(ix, iy, this->seed), hb = Hash(ix + 1, iy, this->seed), hc = Hash(ix, iy + 1, this->seed), hd = Hash(ix + 1, iy + 1, this->seed);
		for (; n < this->at.size() && this->at[n].i == ix; n++) {
			const auto &[i, u, su] = this->at[n];
			out[n] = 1.6 * Lerp(Lerp(Slope(ha, u, v), Slope(hb, u - 1, v), su), Lerp(Slope(hc, u, v - 1), Slope(hd, u - 1, v - 1), su), sv);
		}
	}
}

Terrain::Terrain(uint32_t seed) : seed(seed), tiles(size_t(TILE_COUNT) * TILE_COUNT), stamps(size_t(TILE_COUNT) * TILE_COUNT) {}
Terrain::Terrain(std::shared_ptr<const MapPlan> plan) : seed(plan->Choices().seed), map(std::move(plan)), half(map->Half()), tiles(size_t(TILE_COUNT) * TILE_COUNT), stamps(size_t(TILE_COUNT) * TILE_COUNT) {}

double Terrain::RiverY(double x) const
{
	return 2300 * Sin(x / 5400 + 0.4) + 900 * Sin(x / 2150 + 1.9) + 190 * Sin(x / 640);
}

double Terrain::RiverDistance(double x, double y) const
{
	if (this->map) return this->map->RiverDistance(x, y);
	double slope = 2300 / 5400.0 * Cos(x / 5400 + 0.4) + 900 / 2150.0 * Cos(x / 2150 + 1.9) + 190 / 640.0 * Cos(x / 640);
	return std::abs(y - this->RiverY(x)) / std::sqrt(1 + slope * slope);
}

double Terrain::Water(double x, double y, double ground) const
{
	if (this->edited.load(std::memory_order_relaxed)) {
		const int ix = int(std::lround(x)), iy = int(std::lround(y));
		if (const TilePtr tile = this->Find((ix + REGION_HALF) >> 6, (iy + REGION_HALF) >> 6); tile && tile->water) {
			const float level = (*tile->water)[size_t(((iy + REGION_HALF) & (TILE - 1)) * TILE + ((ix + REGION_HALF) & (TILE - 1)))];
			if (level != LandTile::BY_MAP) return level > ground ? double(level) : NO_WATER;
		}
	}
	if (this->map) return this->map->Water(x, y, ground);
	return ground < 0 ? 0 : NO_WATER;
}

double Terrain::Generated(double x, double y) const
{
	if (this->map) return this->map->Height(x, y);
	double river = this->RiverDistance(x, y);
	double broad = Noise(x / 7800, y / 7800, seed) * 0.6 + Noise(x / 3700, y / 3700, seed + 1) * 0.4;
	double mountain = SmoothStep(0.02, 0.55, broad);
	double hills = 58 + 95 * broad + 330 * mountain * mountain;
	double rough = 0.35 + 1.5 * mountain;
	hills += rough * (42 * Noise(x / 1700, y / 1700, seed + 2) + 21 * Noise(x / 780, y / 780, seed + 3) + 9 * Noise(x / 340, y / 340, seed + 4));
	/* Ridges only on mountains. */
	if (mountain > 0) hills += mountain * 70 * (1 - 2 * std::abs(Noise(x / 1150, y / 1150, seed + 5)));
	double fine = 2.4 * Noise(x / 130, y / 130, seed + 6) + 0.7 * Noise(x / 41, y / 41, seed + 7);
	hills += fine * rough;

	/* The valley: a river bed, low meadows, then up to the hills. */
	double width = 48 + 10 * Sin(x / 900);
	double meadow = 3.2 + river * 0.006 + 0.5 * Noise(x / 210, y / 210, seed + 8);
	double valley = Lerp(-6.5, meadow, SmoothStep(width * 0.55, width * 1.35, river));
	double h = Lerp(valley, std::max(hills, 9.0), SmoothStep(700, 3300, river));

	/* A sea along the east side. */
	double coast = x + 13300 + 900 * Noise(y / 2600, 0.5, seed + 9);
	return Lerp(-28, h, SmoothStep(-1500, 1100, coast));
}

TilePtr Terrain::Find(int tx, int ty) const
{
	if (tx < 0 || ty < 0 || tx >= TILE_COUNT || ty >= TILE_COUNT) return nullptr;
	return this->tiles[size_t(ty) * TILE_COUNT + tx].load(std::memory_order_acquire);
}

static int TileOf(int metre) { return (metre + REGION_HALF) >> 6; }
static int InTile(int metre) { return (metre + REGION_HALF) & (TILE - 1); }

float Terrain::Sample(int x, int y) const
{
	TilePtr tile = this->edited.load(std::memory_order_relaxed) == 0 ? nullptr : this->Find(TileOf(x), TileOf(y));
	return tile ? tile->Height(InTile(y) * TILE + InTile(x)) : float(this->Generated(x, y));
}

uint8_t Terrain::Kept(int x, int y) const
{
	TilePtr tile = this->Find(TileOf(x), TileOf(y));
	return tile ? tile->Keep(InTile(y) * TILE + InTile(x)) : 0;
}

double Terrain::Height(double x, double y) const
{
	int ix = int(std::floor(x)), iy = int(std::floor(y));
	double u = x - ix, v = y - iy;
	/* Mostly all four corners lie in one tile. */
	if (const int i = InTile(ix), j = InTile(iy); i < TILE - 1 && j < TILE - 1) {
		const TilePtr tile = this->edited.load(std::memory_order_relaxed) == 0 ? nullptr : this->Find(TileOf(ix), TileOf(iy));
		if (const int at = j * TILE + i; tile) return Lerp(Lerp(tile->Height(at), tile->Height(at + 1), u), Lerp(tile->Height(at + TILE), tile->Height(at + TILE + 1), u), v);
		if (this->map) { double z[4]; this->map->Corners(ix, iy, z); return Lerp(Lerp(float(z[0]), float(z[1]), u), Lerp(float(z[2]), float(z[3]), u), v); }
		return Lerp(Lerp(float(this->Generated(ix, iy)), float(this->Generated(ix + 1, iy)), u), Lerp(float(this->Generated(ix, iy + 1)), float(this->Generated(ix + 1, iy + 1)), u), v);
	}
	return Lerp(Lerp(this->Sample(ix, iy), this->Sample(ix + 1, iy), u), Lerp(this->Sample(ix, iy + 1), this->Sample(ix + 1, iy + 1), u), v);
}

Cover Terrain::CoverAt(double x, double y, double height) const
{
	Cover c{};
	if (this->map) {
		Ground g = this->map->GroundAt(x, y, height);
		return {float(g.forest), float(g.farm), float(g.sand), float(g.town), float(g.rock), float(g.marsh), float(g.snow), float(g.desert), float(g.jungle)};
	}
	c.town = float(1 - SmoothStep(0.75, 1.15, (Vec2{x, y} - this->town).Length() / this->town_radius));
	double woods = Noise(x / 1250, y / 1250, seed + 20) + 0.45 * Noise(x / 310, y / 310, seed + 21) + 0.2 * Noise(x / 90, y / 90, seed + 22);
	double low = 1 - SmoothStep(45, 130, height);
	c.forest = float(SmoothStep(0.06, 0.26, woods + 0.28 * (1 - low)) * (1 - SmoothStep(330, 420, height)) * SmoothStep(2.5, 5, height) * (1 - c.town));
	c.farm = float(low * SmoothStep(-0.25, 0.05, Noise(x / 2400, y / 2400, seed + 23) + 0.15) * (1 - c.forest) * (1 - c.town) * SmoothStep(3, 5, height));
	c.sand = float(1 - SmoothStep(0.6, 2.4, height));
	return c;
}

int32_t LandTile::StepOf(double height)
{
	const double v = std::clamp(height, -double(HIGHEST), double(HIGHEST)) * STEPS;
	return int32_t(std::floor(v + 0.5));
}

LandTile::LandTile(const LandWork &from, const LandTile *like) : water(from.water)
{
	std::array<int32_t, TILE * TILE> steps;
	int32_t high = INT32_MIN;
	this->low = INT32_MAX;
	for (size_t i = 0; i < steps.size(); i++) { steps[i] = StepOf(from.height[i]); this->low = std::min(this->low, steps[i]); high = std::max(high, steps[i]); }
	if (high - this->low > UINT16_MAX) {
		for (int32_t &v : steps) v -= this->low;
		this->above.fill(0);
		this->wide = std::make_shared<const std::array<int32_t, TILE * TILE>>(steps);
	} else for (size_t i = 0; i < steps.size(); i++) this->above[i] = uint16_t(steps[i] - this->low);
	if (like && like->keep && *like->keep == from.keep) this->keep = like->keep;
	else if (std::any_of(from.keep.begin(), from.keep.end(), [](uint8_t v) { return v != 0; })) this->keep = std::make_shared<const std::array<uint8_t, TILE * TILE>>(from.keep);
}

bool LandTile::SameHeights(const LandTile &o) const
{
	return this == &o || (this->low == o.low && this->above == o.above && (this->wide == o.wide || (this->wide && o.wide && *this->wide == *o.wide)));
}

std::shared_ptr<LandWork> Terrain::CopyOrGenerate(int tx, int ty) const
{
	auto tile = std::make_shared<LandWork>();
	if (TilePtr old = this->Find(tx, ty)) {
		for (int i = 0; i < TILE * TILE; i++) { tile->height[size_t(i)] = old->Height(i); tile->keep[size_t(i)] = old->Keep(i); }
		tile->water = old->water;
		tile->old = std::move(old);
		return tile;
	}
	tile->keep.fill(0);
	const int x0 = tx * TILE - REGION_HALF, y0 = ty * TILE - REGION_HALF;
	if (this->map) this->map->Heights(x0, y0, TILE, tile->height.data());
	else for (int i = 0; i < TILE * TILE; i++) tile->height[size_t(i)] = float(this->Generated(x0 + i % TILE, y0 + i / TILE));
	for (float &v : tile->height) v = LandTile::Kept(v);
	return tile;
}

/** Average over a square, along one direction. Outside the array the edge goes on. */
static void Blur(const std::vector<float> &in, std::vector<float> &out, int w, int h, int r, bool along_x, const Parallel &parallel)
{
	int lines = along_x ? h : w, length = along_x ? w : h, step = along_x ? 1 : w, next = along_x ? w : 1;
	parallel(lines, [&](int l) {
		const float *a = in.data() + size_t(l) * next;
		float *b = out.data() + size_t(l) * next;
		auto at = [&](int i) { return double(a[size_t(std::clamp(i, 0, length - 1)) * step]); };
		double sum = 0;
		for (int i = -r; i <= r; i++) sum += at(i);
		for (int i = 0; i < length; i++) {
			b[size_t(i) * step] = float(sum / (2 * r + 1));
			sum += at(i + r + 1) - at(i - r);
		}
	});
}

void Terrain::Apply(Brush brush, double x, double y, double radius, double strength, double seconds, double flat_level, const Parallel &parallel, std::vector<LandChange> &log, const Ramp &ramp, uint32_t when)
{
	/* A long frame must not make a jump. But nothing may be lost of what comes ten times a second: from a guest, from the window of the land and during a long step. */
	seconds = std::clamp(seconds, 0.0, 0.1);
	int r = int(std::ceil(radius)), cx = int(std::lround(x)), cy = int(std::lround(y));
	int hx = int(this->half.x), hy = int(this->half.y);
	LandRect rect{std::max(cx - r, -hx + 1), std::max(cy - r, -hy + 1), std::min(cx + r, hx - 2), std::min(cy + r, hy - 2)};
	if (rect.x0 > rect.x1 || rect.y0 > rect.y1) return;

	int tx0 = TileOf(rect.x0 - 1), ty0 = TileOf(rect.y0 - 1), tx1 = TileOf(rect.x1 + 1), ty1 = TileOf(rect.y1 + 1);
	int nx = tx1 - tx0 + 1, ny = ty1 - ty0 + 1, w = nx * TILE, h = ny * TILE;
	int ox = tx0 * TILE - REGION_HALF, oy = ty0 * TILE - REGION_HALF;
	std::vector<std::shared_ptr<LandWork>> work(size_t(nx) * ny);
	std::vector<float> land(size_t(w) * h);
	parallel(nx * ny, [&](int k) {
		work[k] = this->CopyOrGenerate(tx0 + k % nx, ty0 + k / nx);
		for (int j = 0; j < TILE; j++) std::memcpy(&land[size_t(k / nx * TILE + j) * w + k % nx * TILE], &work[k]->height[j * TILE], TILE * sizeof(float));
	});

	std::vector<float> soft;
	if (brush == Brush::Smooth) {
		int reach = std::max(2, int(radius / 9));
		soft.resize(land.size());
		std::vector<float> half(land.size());
		Blur(land, half, w, h, reach, true, parallel);
		Blur(half, soft, w, h, reach, false, parallel);
	}

	auto weight = [&](int px, int py) {
		double dx = px - x, dy = py - y, q = 1 - (dx * dx + dy * dy) / (radius * radius);
		if (q <= 0) return 0.0;
		int k = (TileOf(py) - ty0) * nx + TileOf(px) - tx0;
		return q * q * (1 - work[k]->keep[InTile(py) * TILE + InTile(px)] / 255.0);
	};
	double rate = strength * (2 + radius * 0.16) * seconds, pull = 1 - Exp(-strength * 5 * seconds);
	const std::vector<float> start = brush == Brush::Flatten || brush == Brush::Slope ? land : std::vector<float>{};
	/* Sides of flattened ground rise from the rim of the brush, which never moves. So the rim cannot become a cliff. */
	const Vec2 along = ramp.b.XY() - ramp.a.XY();
	const double far = along.Dot(along);
	auto flat = [&](int px, int py) {
		double level = flat_level;
		if (brush == Brush::Slope) level = far < 1 ? ramp.a.z : Lerp(ramp.a.z, ramp.b.z, std::clamp((Vec2{double(px), double(py)} - ramp.a.XY()).Dot(along) / far, 0.0, 1.0));
		double dx = px - x, dy = py - y, d = std::sqrt(dx * dx + dy * dy), out = d > 0.5 ? radius / d : 0;
		int qx = std::clamp(int(std::lround(x + dx * out)) - ox, 0, w - 1), qy = std::clamp(int(std::lround(y + dy * out)) - oy, 0, h - 1);
		double rim = start[size_t(qy) * w + qx], room = 0.7 * (radius - d);
		return d > 0.5 ? std::clamp(level, rim - room, rim + room) : level;
	};
	/* The lower part of each step becomes level, the upper part goes to the next one. Ground that is on a level stays there. */
	auto step = [&](double v) {
		const double high = std::max(0.5, flat_level), k = std::floor(v / high), part = v / high - k, from = brush == Brush::Cliff ? 0.45 : 0.35, to = 1 - from;
		const double t = std::clamp((part - from) / (to - from), 0.0, 1.0);
		return (k + t * t * (3 - 2 * t)) * high;
	};
	parallel(rect.y1 - rect.y0 + 1, [&](int row) {
		int py = rect.y0 + row;
		for (int px = rect.x0; px <= rect.x1; px++) {
			double f = weight(px, py);
			if (f <= 0) continue;
			size_t at = size_t(py - oy) * w + (px - ox);
			float &v = land[at];
			switch (brush) {
				case Brush::Raise: v = float(std::min(v + rate * f, 900.0)); break;
				case Brush::Lower: v = float(std::max(v - rate * f, -60.0)); break;
				case Brush::Smooth: v += float((soft[at] - v) * std::min(1.0, pull * f)); break;
				case Brush::Flatten: case Brush::Slope: v += float(std::clamp((flat(px, py) - v) * std::min(1.0, pull * f), -2 * rate, 2 * rate)); break;
				case Brush::Terrace: case Brush::Cliff: v += float(std::clamp((step(v) - v) * std::min(1.0, pull * f), -2 * rate, 2 * rate)); break;
				case Brush::Beach: case Brush::COUNT: break; // The ground only slides.
			}
		}
	});

	/* How much lower the next metre may lie. */
	auto steepest = [&](float a, float b) {
		if (brush == Brush::Cliff) return 3.0f;
		if (brush != Brush::Beach) return 1.0f;
		const float off = std::abs((a + b) * 0.5f - float(flat_level));
		return off < 2 ? 0.08f : std::min(1.0f, 0.08f + (off - 2) * 0.23f);
	};
	/* Ground slides down where it gets steeper than 45 degrees, so no spikes can grow. Pairs of rows and columns do not share cells. */
	if (brush != Brush::Smooth) {
		const float ease = brush == Brush::Beach ? float(std::min(1.0, pull * 2)) : 1.0f;
		for (int pass = 0; pass < (brush == Brush::Beach ? 8 : 4); pass++) {
			bool down = pass & 1;
			for (int odd = 0; odd < 2; odd++) {
				auto slide = [&](int px, int py) {
					double fa = weight(px, py), fb = down ? weight(px, py + 1) : weight(px + 1, py);
					if (fa <= 0 || fb <= 0) return;
					float &a = land[size_t(py - oy) * w + (px - ox)], &b = land[size_t(py - oy + down) * w + (px - ox + !down)];
					float d = a - b, over = std::abs(d) - steepest(a, b);
					if (over <= 0) return;
					float move = 0.5f * over * ease * float(std::min(1.0, 4 * std::min(fa, fb)));
					a -= std::copysign(move, d);
					b += std::copysign(move, d);
				};
				if (down) {
					parallel((rect.y1 - rect.y0 + 1) / 2, [&](int k) {
						int py = rect.y0 + 2 * k + odd;
						if (py < rect.y1) for (int px = rect.x0; px <= rect.x1; px++) slide(px, py);
					});
				} else {
					parallel(rect.y1 - rect.y0 + 1, [&](int k) {
						for (int px = rect.x0 + odd; px < rect.x1; px += 2) slide(px, rect.y0 + k);
					});
				}
			}
		}
	}

	parallel(nx * ny, [&](int k) {
		for (int j = 0; j < TILE; j++) for (int i = 0; i < TILE; i++) {
			float &old = work[k]->height[j * TILE + i];
			const float now = land[size_t(k / nx * TILE + j) * w + k % nx * TILE + i], more = std::abs(now - old) * LandTile::STEPS;
			/* A few steps: what is beyond whole steps is a chance to go one more. On the average the brush is as fast as it should be. */
			if (more == 0) continue;
			if (more >= 8) { old = now; continue; }
			const float whole = std::floor(more);
			const bool one = Hash(ox + k % nx * TILE + i, oy + k / nx * TILE + j, when * 2654435761u + 77) * 0x1p-32 < more - whole;
			old += std::copysign((whole + float(one)) / LandTile::STEPS, now - old);
		}
	});
	for (int k = 0; k < nx * ny; k++) {
		int tx = tx0 + k % nx, ty = ty0 + k / nx;
		if (tx >= 0 && ty >= 0 && tx < TILE_COUNT && ty < TILE_COUNT) this->Put(ty * TILE_COUNT + tx, *work[k], log);
	}
}

LandRect TileRect(int tile)
{
	int x = tile % TILE_COUNT * TILE - REGION_HALF, y = tile / TILE_COUNT * TILE - REGION_HALF;
	return {x, y, x + TILE - 1, y + TILE - 1};
}

/** Puts new land in the map. A second change of the same tile joins the first one in the log. */
void Terrain::Put(int tile, TilePtr now, std::vector<LandChange> &log)
{
	TilePtr before = this->tiles[tile].exchange(now, std::memory_order_acq_rel);
	if (!before && now) this->edited++;
	if (before && !now) this->edited--;
	this->heavy += (now ? now->Heavy() : 0) - (before ? before->Heavy() : 0);
	this->stamps[size_t(tile)] = ++this->stamp;
	for (LandChange &c : log) if (c.tile == tile) { c.after = now; return; }
	log.push_back({tile, before, now});
}

void Terrain::Put(int tile, const LandWork &now, std::vector<LandChange> &log) { this->Put(tile, std::make_shared<const LandTile>(now, now.old.get()), log); }

bool Terrain::Prepare(int tile)
{
	if (this->Find(tile % TILE_COUNT, tile / TILE_COUNT)) return false;
	std::vector<LandChange> log;
	this->Put(tile, *this->CopyOrGenerate(tile % TILE_COUNT, tile / TILE_COUNT), log);
	return true;
}

bool Terrain::Restore(const std::vector<LandChange> &changes, std::vector<int> &changed)
{
	/* Water that ran in since then does not matter. */
	for (const LandChange &c : changes) if (const TilePtr now = this->tiles[c.tile].load(std::memory_order_acquire); now != c.after && !(now && c.after && now->SameHeights(*c.after) && now->SameKeep(*c.after))) return false;
	std::vector<LandChange> log;
	for (const LandChange &c : changes) { this->Put(c.tile, c.before, log); changed.push_back(c.tile); }
	return true;
}

std::vector<std::pair<int, TilePtr>> Terrain::Edited() const
{
	std::vector<std::pair<int, TilePtr>> out;
	out.reserve(this->edited.load());
	for (size_t i = 0; i < this->tiles.size() && out.size() < this->edited.load(); i++) if (TilePtr t = this->tiles[i].load(std::memory_order_acquire)) out.push_back({int(i), t});
	return out;
}

void Terrain::Load(int tile, TilePtr now)
{
	std::vector<LandChange> log;
	this->Put(tile, std::move(now), log);
}

uint64_t Terrain::Digest(size_t first, size_t step) const
{
	uint64_t h = 1469598103934665603ull;
	for (size_t i = first; i < this->tiles.size(); i += step) {
		TilePtr t = this->tiles[i].load(std::memory_order_acquire);
		if (!t) continue;
		h = (h ^ i) * 1099511628211ull;
		for (int k = 0; k < TILE * TILE; k++) h = (h ^ uint32_t(t->Step(k))) * 1099511628211ull;
		for (int k = 0; k < TILE * TILE; k++) h = (h ^ t->Keep(k)) * 1099511628211ull;
		if (t->water) for (float v : *t->water) h = (h ^ std::bit_cast<uint32_t>(v)) * 1099511628211ull;
	}
	return h;
}

static constexpr double REACH = 34; ///< Roads and tracks change the land up to here.

static uint8_t Keep(double from_side) { return uint8_t(255 * (1 - SmoothStep(1, 14, from_side))); }

constexpr double ROOF = 6; ///< Metres of the land above the line in a tunnel that never go away.

void SquareEnds(std::vector<Corridor> &strips, size_t first)
{
	if (strips.size() < first + 2) return;
	const Corridor one = strips[first], other = strips.back();
	for (auto [a, b] : {std::pair{one.line.front(), other.line.front()}, {one.line.back(), other.line.back()}}) {
		Corridor c{{}, {}, one.half_width, one.drop};
		const int parts = std::max(1, int(std::ceil((b.XY() - a.XY()).Length() / 2)));
		for (int i = 0; i <= parts; i++) { const Vec2 p = a.XY() + (b.XY() - a.XY()) * (double(i) / parts); c.line.push_back({p.x, p.y, a.z}); }
		c.bridge.assign(c.line.size(), 0);
		strips.push_back(std::move(c));
	}
}

struct Near { const Corridor *c; size_t i; };
static std::map<int, std::vector<Near>> NearTiles(const std::vector<Corridor> &corridors)
{
	std::map<int, std::vector<Near>> lists;
	for (const Corridor &c : corridors) {
		const double far = std::max(REACH, c.half_width + 20);
		for (size_t i = 0; i < c.line.size(); i++) {
			if (c.old && c.bridge[i] == 1) continue; // Below a bridge the land may change. Above a tunnel it stays.
			const Vec3 &p = c.line[i];
			int x0 = TileOf(int(std::floor(p.x - far))), x1 = TileOf(int(std::ceil(p.x + far)));
			int y0 = TileOf(int(std::floor(p.y - far))), y1 = TileOf(int(std::ceil(p.y + far)));
			for (int ty = std::max(0, y0); ty <= std::min(TILE_COUNT - 1, y1); ty++) {
				for (int tx = std::max(0, x0); tx <= std::min(TILE_COUNT - 1, x1); tx++) lists[ty * TILE_COUNT + tx].push_back({&c, i});
			}
		}
	}
	return lists;
}

std::vector<int> Terrain::TilesAround(const Corridor &corridor)
{
	std::vector<int> out;
	for (auto &[tile, list] : NearTiles({corridor})) out.push_back(tile);
	return out;
}

/** The nearest point of any corridor, and the distance from its side. */
static const Near *Closest(const std::vector<Near> &list, double x, double y, double &best, bool only_new = false)
{
	const Near *near = nullptr;
	best = 1e18;
	for (const Near &q : list) {
		if (only_new && q.c->old) continue;
		double dx = q.c->line[q.i].x - x, dy = q.c->line[q.i].y - y, square = dx * dx + dy * dy, reach = best + q.c->half_width;
		if (near && square >= reach * reach) continue;
		double d = std::sqrt(square) - q.c->half_width;
		if (d < best) { best = d; near = &q; }
	}
	return near;
}

/** The last point on the ground close before this point of a bridge, and how much of the bank there still is here. */
static const Near *Before(const Near &q, double x, double y, double &share, Near &out)
{
	constexpr double END = 5;
	const Corridor &c = *q.c;
	if (c.bridge[q.i] != 1) return nullptr;
	for (size_t k = 1; k <= 3; k++) for (int side : {-1, 1}) {
		const size_t i = side < 0 ? q.i - k : q.i + k;
		if ((side < 0 && k > q.i) || i >= c.line.size() || c.bridge[i]) continue;
		const size_t on = side < 0 ? i + 1 : i - 1;
		const Vec2 at = c.line[i].XY();
		share = 1 - SmoothStep(1, END, (Vec2{x, y} - at).Dot((c.line[on].XY() - at).Unit()));
		out = {q.c, i};
		return share > 0 ? &out : nullptr;
	}
	return nullptr;
}

/** The points that can be the nearest one somewhere in a square of land, in the same order. Empty when all are out of reach. */
static void Within(const std::vector<Near> &list, double x, double y, double size, std::vector<Near> &out)
{
	out.clear();
	const double mx = x + size / 2, my = y + size / 2, round = size * 0.7072 + 0.01;
	double any = 1e18, fresh = 1e18; // The nearest one is at most so far away, everywhere in the square.
	auto far = [&](const Near &q) { double dx = q.c->line[q.i].x - mx, dy = q.c->line[q.i].y - my; return std::sqrt(dx * dx + dy * dy) - q.c->half_width; };
	for (const Near &q : list) { double d = far(q) + round; any = std::min(any, d); if (!q.c->old) fresh = std::min(fresh, d); }
	if (any - 2 * round > REACH) return;
	for (const Near &q : list) if (double d = far(q) - round; d <= any || (!q.c->old && d <= fresh)) out.push_back(q);
}

void Terrain::Shape(const std::vector<Corridor> &corridors, const Parallel &parallel, std::vector<LandChange> &log)
{
	auto lists = NearTiles(corridors);
	std::vector<std::pair<int, const std::vector<Near> *>> jobs;
	for (auto &[key, list] : lists) if (std::any_of(list.begin(), list.end(), [](const Near &q) { return !q.c->old; })) jobs.push_back({key, &list});
	std::vector<std::shared_ptr<LandWork>> made(jobs.size());
	parallel(int(jobs.size()), [&](int n) {
		int tx = jobs[n].first % TILE_COUNT, ty = jobs[n].first / TILE_COUNT;
		auto tile = this->CopyOrGenerate(tx, ty);
		bool changed = false;
		constexpr int SQUARE = 8;
		std::vector<Near> here;
		for (int square = 0; square < (TILE / SQUARE) * (TILE / SQUARE); square++) {
			const int left = square % (TILE / SQUARE) * SQUARE, low = square / (TILE / SQUARE) * SQUARE;
			Within(*jobs[n].second, tx * TILE + left - REGION_HALF, ty * TILE + low - REGION_HALF, SQUARE, here);
			if (!here.empty()) for (int j = low; j < low + SQUARE; j++) for (int i = left; i < left + SQUARE; i++) {
				double x = tx * TILE + i - REGION_HALF, y = ty * TILE + j - REGION_HALF, best;
				Near whole;
				const Near *near = Closest(here, x, y, best);
				if (best > REACH) continue;
				double roof = -1e9; // The land above an old tunnel may rise, but not sink into it.
				double end = 1; // Where a bridge begins the bank ends within a few metres. Straight down it would show the steps of the land.
				if (!near->c->old) {
					if (near->c->bridge[near->i] && !(near = Before(*near, x, y, end, whole))) continue;
				} else {
					/* Beside an old line, and above an old tunnel, the nearest new one still makes its bank. */
					if (near->c->bridge[near->i]) roof = near->c->line[near->i].z + ROOF;
					else if (best <= 0) continue;
					near = Closest(here, x, y, best, true);
					if (!near || best > REACH || near->c->bridge[near->i]) continue;
				}
				float &land = tile->height[j * TILE + i];
				uint8_t &keep = tile->keep[j * TILE + i];
				if (end < 1 && this->Water(x, y, land) != NO_WATER) continue; // Rivers and canals keep their width.
				double level = near->c->line[near->i].z - near->c->drop, change = level - land;
				double bank = std::clamp(std::abs(change) * 2, 5.0, REACH - 6);
				double f = (1 - SmoothStep(0, bank, best)) * end;
				if (best > 0 || end < 1) f *= 1 - keep / 255.0;
				if (f > 0) { land = std::max(float(land + change * f), std::min(land, float(roof))); changed = true; }
				uint8_t own = end < 1 ? 0 : Keep(best);
				if (own > keep) { keep = own; changed = true; }
			}
		}
		if (changed) made[n] = tile;
	});
	for (size_t n = 0; n < jobs.size(); n++) if (made[n]) this->Put(jobs[n].first, *made[n], log);
}

/** The points of canals that can reach each tile. */
static std::map<int, std::vector<const Channel::Point *>> NearChannels(const std::vector<Channel> &canals)
{
	std::map<int, std::vector<const Channel::Point *>> lists;
	double widest = 0;
	for (const Channel &c : canals) for (const Channel::Point &q : c.points) widest = std::max(widest, q.half);
	for (const Channel &c : canals) for (const Channel::Point &q : c.points) {
		if (!q.dig) continue;
		const double reach = widest + 3; // As in AlongChannels, also across the edge of a tile.
		for (int ty = std::max(0, TileOf(int(std::floor(q.p.y - reach)))); ty <= std::min(TILE_COUNT - 1, TileOf(int(std::ceil(q.p.y + reach)))); ty++) for (int tx = std::max(0, TileOf(int(std::floor(q.p.x - reach)))); tx <= std::min(TILE_COUNT - 1, TileOf(int(std::ceil(q.p.x + reach)))); tx++) lists[ty * TILE_COUNT + tx].push_back(&q);
	}
	return lists;
}

/** Runs f(point, distance from the middle of the canal, place in the tile) for each metre of land in or beside a canal. */
template <class F> static void AlongChannels(int tile, const std::vector<const Channel::Point *> &list, const F &f)
{
	const LandRect rect = TileRect(tile);
	std::vector<std::pair<double, const Channel::Point *>> near(TILE * TILE, {1e18, nullptr});
	/* A narrow point next to a wide one must win on its own ground, so all look equally far. */
	double widest = 0;
	for (const Channel::Point *q : list) widest = std::max(widest, q->half);
	for (const Channel::Point *q : list) {
		const double reach = widest + 3;
		for (int y = std::max(rect.y0, int(std::ceil(q->p.y - reach))); y <= std::min(rect.y1, int(std::floor(q->p.y + reach))); y++) for (int x = std::max(rect.x0, int(std::ceil(q->p.x - reach))); x <= std::min(rect.x1, int(std::floor(q->p.x + reach))); x++) {
			const double dx = x - q->p.x, dy = y - q->p.y, square = dx * dx + dy * dy;
			auto &best = near[size_t((y - rect.y0) * TILE + x - rect.x0)];
			if (square < best.first && square <= reach * reach) best = {square, q};
		}
	}
	for (size_t i = 0; i < near.size(); i++) if (near[i].second) f(*near[i].second, std::sqrt(near[i].first), i);
}

void Terrain::Dig(const std::vector<Channel> &canals, const Parallel &parallel, std::vector<LandChange> &log)
{
	const auto lists = NearChannels(canals);
	std::vector<std::pair<int, const std::vector<const Channel::Point *> *>> jobs;
	for (auto &[tile, list] : lists) jobs.push_back({tile, &list});
	std::vector<std::shared_ptr<LandWork>> made(jobs.size());
	parallel(int(jobs.size()), [&](int n) {
		const int number = jobs[size_t(n)].first;
		auto tile = this->CopyOrGenerate(number % TILE_COUNT, number / TILE_COUNT);
		auto water = std::make_shared<LandTile::Levels>();
		if (tile->water) *water = *tile->water; else water->fill(LandTile::BY_MAP);
		bool wet = tile->water != nullptr, changed = false;
		AlongChannels(number, *jobs[size_t(n)].second, [&](const Channel::Point &q, double far, size_t at) {
			/* Flat in the middle, and sides of about 45 degrees. A lock has walls. */
			const double side = q.banks ? std::min(q.half * 0.4, 0.9 * (q.level - q.bed)) : 4, inner = q.half - side;
			const double z = far <= inner ? q.bed : Lerp(q.bed, q.level + 0.3, std::min(1.0, (far - inner) / (side + 0.5)));
			if (far < q.half + q.margin && float(z) < tile->height[at]) { tile->height[at] = float(z); changed = true; }
			if (far > q.half + 1.5) return;
			if (!q.banks) {
				/* Where the shore was dug away the water of the river or lake comes in. */
				const LandRect rect = TileRect(number);
				const double x = rect.x0 + int(at % TILE), y = rect.y0 + int(at / TILE), ground = tile->height[at];
				if (far > q.half + 0.5 || ground >= q.level || (*water)[at] != LandTile::BY_MAP) return;
				/* Its bank may go through the middle of this square metre, so ask at the four corners. */
				bool all = true;
				for (double side_x : {-0.5, 0.5}) for (double side_y : {-0.5, 0.5}) all &= (this->map ? this->map->Water(x + side_x, y + side_y, ground) : ground < 0 ? 0 : NO_WATER) != NO_WATER;
				if (all) return;
			}
			/* Where two canals meet the water is the same, or a lock keeps the lower one here. */
			float &level = (*water)[at];
			if (level != float(q.level)) { level = float(q.level); wet = changed = true; }
		});
		if (!changed) return;
		if (wet) tile->water = water;
		made[size_t(n)] = tile;
	});
	for (size_t n = 0; n < jobs.size(); n++) if (made[n]) this->Put(jobs[n].first, *made[n], log);
}

void Terrain::Drain(const std::vector<Channel> &canals, std::vector<LandChange> &log)
{
	for (auto &[number, list] : NearChannels(canals)) {
		const TilePtr old = this->Find(number % TILE_COUNT, number / TILE_COUNT);
		if (!old || !old->water) continue;
		auto water = std::make_shared<LandTile::Levels>(*old->water);
		auto tile = this->CopyOrGenerate(number % TILE_COUNT, number / TILE_COUNT);
		AlongChannels(number, list, [&](const Channel::Point &q, double far, size_t at) {
			(*water)[at] = LandTile::BY_MAP;
			if (q.banks && far < q.half + q.margin) tile->height[at] = std::max(tile->height[at], float(q.fill));
		});
		if (std::all_of(water->begin(), water->end(), [](float v) { return v == LandTile::BY_MAP; })) tile->water = nullptr; else tile->water = water;
		this->Put(number, *tile, log);
	}
}

void Terrain::Level(const std::vector<Pad> &pads, bool only_keep, const Parallel &parallel, std::vector<LandChange> &log)
{
	constexpr double BANK = 4;
	struct Box { int x0, y0, x1, y1; };
	std::vector<Box> boxes;
	std::map<int, std::vector<size_t>> lists;
	for (size_t n = 0; n < pads.size(); n++) {
		const Pad &p = pads[n];
		double c = std::abs(Cos(p.turn)), s = std::abs(Sin(p.turn)), wide = s * p.half_width + c * p.half_depth + BANK, high = c * p.half_width + s * p.half_depth + BANK;
		boxes.push_back({int(std::floor(p.p.x - wide)), int(std::floor(p.p.y - high)), int(std::ceil(p.p.x + wide)), int(std::ceil(p.p.y + high))});
		const Box &b = boxes.back();
		for (int ty = std::max(0, TileOf(b.y0)); ty <= std::min(TILE_COUNT - 1, TileOf(b.y1)); ty++) for (int tx = std::max(0, TileOf(b.x0)); tx <= std::min(TILE_COUNT - 1, TileOf(b.x1)); tx++) lists[ty * TILE_COUNT + tx].push_back(n);
	}
	std::vector<std::pair<int, const std::vector<size_t> *>> jobs;
	for (auto &[tile, list] : lists) jobs.push_back({tile, &list});
	std::vector<std::shared_ptr<LandWork>> made(jobs.size());
	parallel(int(jobs.size()), [&](int k) {
		auto tile = this->CopyOrGenerate(jobs[k].first % TILE_COUNT, jobs[k].first / TILE_COUNT);
		const LandRect rect = TileRect(jobs[k].first);
		for (size_t n : *jobs[k].second) {
			const Pad &p = pads[n];
			const Box &b = boxes[n];
			const Vec2 f{Cos(p.turn), Sin(p.turn)}, l = f.Left();
			for (int y = std::max(b.y0, rect.y0); y <= std::min(b.y1, rect.y1); y++) for (int x = std::max(b.x0, rect.x0); x <= std::min(b.x1, rect.x1); x++) {
				Vec2 d = Vec2{double(x), double(y)} - p.p;
				double u = std::max(std::abs(d.Dot(l)) - p.half_width, 0.0), v = std::max(std::abs(d.Dot(f)) - p.half_depth, 0.0), far = std::sqrt(u * u + v * v);
				if (far >= BANK) continue;
				const int at = (y - rect.y0) * TILE + (x - rect.x0);
				float &land = tile->height[at];
				uint8_t &keep = tile->keep[at];
				/* Ground never comes up through a floor, also not beside a road that is kept higher. */
				const bool inside = std::abs(d.Dot(l)) < p.half_width - 0.4 && std::abs(d.Dot(f)) < p.half_depth - 0.4;
				if (!only_keep && inside && land > p.z) land = float(p.z);
				if (!only_keep) land = float(land + (p.z - land) * (1 - SmoothStep(0.5, BANK, far)) * (1 - keep / 255.0));
				uint8_t own = uint8_t(255 * (1 - SmoothStep(0.5, BANK, far)));
				keep = std::max(keep, own);
			}
		}
		made[k] = tile;
	});
	for (size_t k = 0; k < jobs.size(); k++) this->Put(jobs[k].first, *made[k], log);
}

void Terrain::Embank(const std::vector<WallBed> &beds, const std::map<int, TilePtr> &before, const std::vector<Corridor> &lines, bool front, const Parallel &parallel, std::vector<LandChange> &log)
{
	struct Spot { const WallBed *bed; size_t i; };
	std::map<int, std::vector<Spot>> lists;
	for (const WallBed &b : beds) {
		const double far = b.wide + REACH + 2;
		for (size_t i = 0; i < b.points.size(); i++) {
			const Vec2 p = b.points[i].p;
			for (int ty = std::max(0, TileOf(int(std::floor(p.y - far)))); ty <= std::min(TILE_COUNT - 1, TileOf(int(std::ceil(p.y + far)))); ty++) {
				for (int tx = std::max(0, TileOf(int(std::floor(p.x - far)))); tx <= std::min(TILE_COUNT - 1, TileOf(int(std::ceil(p.x + far)))); tx++) lists[ty * TILE_COUNT + tx].push_back({&b, i});
			}
		}
	}
	const auto roads = NearTiles(lines);
	std::vector<std::pair<int, const std::vector<Spot> *>> jobs;
	for (auto &[tile, list] : lists) jobs.push_back({tile, &list});
	std::vector<std::shared_ptr<LandWork>> made(jobs.size());
	parallel(int(jobs.size()), [&](int n) {
		const int key = jobs[size_t(n)].first;
		auto tile = this->CopyOrGenerate(key % TILE_COUNT, key / TILE_COUNT);
		const LandRect rect = TileRect(key);
		const auto was = before.find(key);
		const auto road = roads.find(key);
		std::vector<std::pair<const WallBed *, std::vector<const WallBed::Point *>>> here;
		for (const Spot &s : *jobs[size_t(n)].second) {
			if (here.empty() || here.back().first != s.bed) here.push_back({s.bed, {}});
			here.back().second.push_back(&s.bed->points[s.i]);
		}
		bool changed = false;
		for (auto &[bed, points] : here) for (int j = 0; j < TILE; j++) for (int i = 0; i < TILE; i++) {
			const Vec2 q{double(rect.x0 + i), double(rect.y0 + j)};
			const WallBed::Point *near = nullptr;
			double best = 1e18;
			for (const WallBed::Point *p : points) if (const Vec2 d = q - p->p; d.Dot(d) < best) { best = d.Dot(d); near = p; }
			const Vec2 d = q - near->p;
			const double out = d.Dot(near->dir.Left()) * bed->side, along = d.Dot(near->dir);
			if (out <= bed->from || out > bed->wide + REACH) continue;
			if ((near == &bed->points.front() && along < -1.1) || (near == &bed->points.back() && along > 1.1)) continue;
			const int at = j * TILE + i;
			float &land = tile->height[size_t(at)];
			uint8_t &keep = tile->keep[size_t(at)];
			/* What was there before the line. In a tile that the line did not touch that is what is there now. */
			const float old = was == before.end() ? land : was->second ? was->second->Height(at) : float(this->Generated(q.x, q.y));
			const uint8_t held = was == before.end() ? keep : was->second ? was->second->Keep(at) : uint8_t(0);
			if (road != roads.end()) if (double side; Closest(road->second, q.x, q.y, side) && side <= 0.3) continue;
			/* Beyond the end the ground goes down like any bank. */
			const double beyond = near->beyond > 0 ? std::max(0.0, near->beyond + (near->start ? -along : along)) : 0;
			const double share = 1 - SmoothStep(0, std::clamp(std::abs(near->level - old) * 2, 5.0, REACH - 6), beyond);
			if (out <= bed->wide) {
				if (near->joins || front) continue;
				const double f = share * (1 - held / 255.0);
				if (f <= 0) continue;
				land = float(land + (near->level - land) * f);
				keep = std::max(keep, uint8_t(255 * f));
			} else {
				double z = old;
				if (bed->steps && !near->joins && held < 255) {
					/* Down to the water or the ground with a slope of one to two, or up a hill. */
					const double slope = (out - bed->wide) / 2, water = this->Water(q.x, q.y, old);
					if (old > near->level) z = std::min(z, near->level + slope);
					else if (const double step = near->level - slope; water == NO_WATER || step > water + 0.3) z = std::max(z, step);
					z = old + (z - old) * share;
				}
				land = float(z);
				keep = std::max(held, near->beyond == 0 && out < bed->wide + 2 ? uint8_t(255) : uint8_t(0));
			}
			changed = true;
		}
		if (changed) made[size_t(n)] = tile;
	});
	for (size_t n = 0; n < jobs.size(); n++) if (made[n]) this->Put(jobs[n].first, *made[n], log);
}

void Terrain::Release(const std::vector<int> &which, const std::vector<Corridor> &corridors, std::vector<LandChange> &log)
{
	auto lists = NearTiles(corridors);
	for (int tile : which) {
		if (!this->tiles[tile].load(std::memory_order_acquire)) continue;
		auto now = this->CopyOrGenerate(tile % TILE_COUNT, tile / TILE_COUNT);
		auto found = lists.find(tile);
		LandRect rect = TileRect(tile);
		now->keep.fill(0);
		/* In squares, as in Shape. Where nothing is within reach, brushes may work. */
		constexpr int SQUARE = 8;
		std::vector<Near> here;
		if (found != lists.end()) for (int low = 0; low < TILE; low += SQUARE) for (int left = 0; left < TILE; left += SQUARE) {
			Within(found->second, rect.x0 + left, rect.y0 + low, SQUARE, here);
			if (!here.empty()) for (int j = low; j < low + SQUARE; j++) for (int i = left; i < left + SQUARE; i++) {
				double best = 1e18;
				if (Closest(here, rect.x0 + i, rect.y0 + j, best)) now->keep[size_t(j * TILE + i)] = Keep(best);
			}
		}
		this->Put(tile, *now, log);
	}
}

void Terrain::Clear(const std::vector<Triangle> &triangles, double below, std::vector<LandChange> &log)
{
	constexpr double MARGIN = 1.5; // A point of the land also carries the metre beside it.
	struct Open { int tile; TilePtr old; std::shared_ptr<LandWork> now; std::vector<float> made; }; ///< Made: the heights of new land, all at once, because that is quicker than each point for each triangle.
	std::map<int, Open> open;
	Open *last = nullptr; // Triangles lie together, so the tile is mostly the same as before.
	for (const Triangle &t : triangles) {
		Vec2 a = t.a.XY(), b = t.b.XY(), c = t.c.XY();
		double area = (b - a).Cross(c - a);
		if (std::abs(area) < 1e-3) continue;
		double sign = area > 0 ? 1 : -1, ab = (b - a).Length(), bc = (c - b).Length(), ca = (a - c).Length();
		double lowest = std::min({t.a.z, t.b.z, t.c.z}), highest = std::max({t.a.z, t.b.z, t.c.z});
		int x0 = int(std::floor(std::min({a.x, b.x, c.x}) - MARGIN)), x1 = int(std::ceil(std::max({a.x, b.x, c.x}) + MARGIN));
		int y0 = int(std::floor(std::min({a.y, b.y, c.y}) - MARGIN)), y1 = int(std::ceil(std::max({a.y, b.y, c.y}) + MARGIN));
		for (int y = std::max(y0, -REGION_HALF); y <= std::min(y1, REGION_HALF - 1); y++) {
			for (int x = std::max(x0, -REGION_HALF); x <= std::min(x1, REGION_HALF - 1); x++) {
				Vec2 p{double(x), double(y)};
				double u = sign * (b - a).Cross(p - a), v = sign * (c - b).Cross(p - b), w = sign * (a - c).Cross(p - c);
				if (u < -MARGIN * ab || v < -MARGIN * bc || w < -MARGIN * ca) continue;
				double z = std::clamp((t.c.z * u + t.a.z * v + t.b.z * w) / std::abs(area), lowest, highest) - below;
				int tile = TileOf(y) * TILE_COUNT + TileOf(x), at = InTile(y) * TILE + InTile(x);
				if (!last || last->tile != tile) {
					auto [found, fresh] = open.try_emplace(tile);
					last = &found->second;
					if (fresh) {
						last->tile = tile; last->old = this->Find(TileOf(x), TileOf(y));
						if (!last->old && this->map) { const LandRect r = TileRect(tile); last->made.resize(TILE * TILE); this->map->Heights(r.x0, r.y0, TILE, last->made.data()); }
					}
				}
				const float now = last->now ? last->now->height[at] : last->old ? last->old->Height(at) : last->made.empty() ? float(this->Generated(x, y)) : last->made[size_t(at)];
				if (now <= z) continue;
				if (!last->now && last->made.empty()) last->now = this->CopyOrGenerate(TileOf(x), TileOf(y));
				else if (!last->now) {
					last->now = std::make_shared<LandWork>();
					last->now->keep.fill(0);
					for (size_t i = 0; i < last->made.size(); i++) last->now->height[i] = LandTile::Kept(last->made[i]);
				}
				last->now->height[at] = std::min(now, float(z));
			}
		}
	}
	for (auto &[tile, land] : open) if (land.now) this->Put(tile, *land.now, log);
}

} // namespace rv
