// Riverfold: generated land, brushes, and land that follows roads and tracks.
#include "rv/terrain.h"
#include <cstring>
#include <unordered_map>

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

Terrain::Terrain(uint32_t seed) : seed(seed), tiles(size_t(TILE_COUNT) * TILE_COUNT) {}

double Terrain::RiverY(double x) const
{
	return 2300 * std::sin(x / 5400 + 0.4) + 900 * std::sin(x / 2150 + 1.9) + 190 * std::sin(x / 640);
}

double Terrain::RiverDistance(double x, double y) const
{
	double slope = 2300 / 5400.0 * std::cos(x / 5400 + 0.4) + 900 / 2150.0 * std::cos(x / 2150 + 1.9) + 190 / 640.0 * std::cos(x / 640);
	return std::abs(y - this->RiverY(x)) / std::sqrt(1 + slope * slope);
}

double Terrain::Generated(double x, double y) const
{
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
	double width = 48 + 10 * std::sin(x / 900);
	double meadow = 3.2 + river * 0.006 + 0.5 * Noise(x / 210, y / 210, seed + 8);
	double valley = Lerp(-6.5, meadow, SmoothStep(width * 0.55, width * 1.35, river));
	double h = Lerp(valley, std::max(hills, 9.0), SmoothStep(700, 3300, river));

	/* A sea along the west side. */
	double coast = x + 13300 + 900 * Noise(y / 2600, 0.5, seed + 9);
	return Lerp(-28, h, SmoothStep(-1500, 1100, coast));
}

Terrain::TilePtr Terrain::Find(int tx, int ty) const
{
	if (tx < 0 || ty < 0 || tx >= TILE_COUNT || ty >= TILE_COUNT) return nullptr;
	return this->tiles[size_t(ty) * TILE_COUNT + tx].load(std::memory_order_acquire);
}

static int TileOf(int metre) { return (metre + REGION_HALF) >> 6; }
static int InTile(int metre) { return (metre + REGION_HALF) & (TILE - 1); }

float Terrain::Sample(int x, int y) const
{
	TilePtr tile = this->edited.load(std::memory_order_relaxed) == 0 ? nullptr : this->Find(TileOf(x), TileOf(y));
	return tile ? tile->height[InTile(y) * TILE + InTile(x)] : float(this->Generated(x, y));
}

uint8_t Terrain::Kept(int x, int y) const
{
	TilePtr tile = this->Find(TileOf(x), TileOf(y));
	return tile ? tile->keep[InTile(y) * TILE + InTile(x)] : 0;
}

double Terrain::Height(double x, double y) const
{
	int ix = int(std::floor(x)), iy = int(std::floor(y));
	double u = x - ix, v = y - iy;
	return Lerp(Lerp(this->Sample(ix, iy), this->Sample(ix + 1, iy), u), Lerp(this->Sample(ix, iy + 1), this->Sample(ix + 1, iy + 1), u), v);
}

Cover Terrain::CoverAt(double x, double y, double height) const
{
	Cover c{};
	c.town = float(1 - SmoothStep(0.75, 1.15, (Vec2{x, y} - this->town).Length() / this->town_radius));
	double woods = Noise(x / 1250, y / 1250, seed + 20) + 0.45 * Noise(x / 310, y / 310, seed + 21) + 0.2 * Noise(x / 90, y / 90, seed + 22);
	double low = 1 - SmoothStep(45, 130, height);
	c.forest = float(SmoothStep(0.06, 0.26, woods + 0.28 * (1 - low)) * (1 - SmoothStep(330, 420, height)) * SmoothStep(2.5, 5, height) * (1 - c.town));
	c.farm = float(low * SmoothStep(-0.25, 0.05, Noise(x / 2400, y / 2400, seed + 23) + 0.15) * (1 - c.forest) * (1 - c.town) * SmoothStep(3, 5, height));
	c.sand = float(1 - SmoothStep(0.6, 2.4, height));
	return c;
}

std::shared_ptr<LandTile> Terrain::CopyOrGenerate(int tx, int ty) const
{
	if (TilePtr old = this->Find(tx, ty)) return std::make_shared<LandTile>(*old);
	auto tile = std::make_shared<LandTile>();
	tile->keep.fill(0);
	for (int j = 0; j < TILE; j++) {
		for (int i = 0; i < TILE; i++) tile->height[j * TILE + i] = float(this->Generated(tx * TILE + i - REGION_HALF, ty * TILE + j - REGION_HALF));
	}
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

LandRect Terrain::Apply(Brush brush, double x, double y, double radius, double strength, double seconds, double level, const Parallel &parallel)
{
	/* A long frame must not make a jump. */
	seconds = std::clamp(seconds, 0.0, 0.05);
	int r = int(std::ceil(radius)), cx = int(std::lround(x)), cy = int(std::lround(y));
	LandRect rect{std::max(cx - r, -REGION_HALF + 1), std::max(cy - r, -REGION_HALF + 1), std::min(cx + r, REGION_HALF - 2), std::min(cy + r, REGION_HALF - 2)};
	if (rect.x0 > rect.x1 || rect.y0 > rect.y1) return {0, 0, -1, -1};

	int tx0 = TileOf(rect.x0 - 1), ty0 = TileOf(rect.y0 - 1), tx1 = TileOf(rect.x1 + 1), ty1 = TileOf(rect.y1 + 1);
	int nx = tx1 - tx0 + 1, ny = ty1 - ty0 + 1, w = nx * TILE, h = ny * TILE;
	int ox = tx0 * TILE - REGION_HALF, oy = ty0 * TILE - REGION_HALF;
	std::vector<std::shared_ptr<LandTile>> work(size_t(nx) * ny);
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
	double rate = strength * (2 + radius * 0.16) * seconds, pull = 1 - std::exp(-strength * 5 * seconds);
	const std::vector<float> start = brush == Brush::Flatten ? land : std::vector<float>{};
	/* Sides of flattened ground rise from the rim of the brush, which never moves. So the rim cannot become a cliff. */
	auto flat = [&](int px, int py) {
		double dx = px - x, dy = py - y, d = std::sqrt(dx * dx + dy * dy), out = d > 0.5 ? radius / d : 0;
		int qx = std::clamp(int(std::lround(x + dx * out)) - ox, 0, w - 1), qy = std::clamp(int(std::lround(y + dy * out)) - oy, 0, h - 1);
		double rim = start[size_t(qy) * w + qx], room = 0.7 * (radius - d);
		return d > 0.5 ? std::clamp(level, rim - room, rim + room) : level;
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
				case Brush::Flatten: v += float(std::clamp((flat(px, py) - v) * std::min(1.0, pull * f), -2 * rate, 2 * rate)); break;
			}
		}
	});

	/* Ground slides down where it gets steeper than 45 degrees, so no spikes can grow. Pairs of rows and columns do not share cells. */
	if (brush != Brush::Smooth) {
		for (int pass = 0; pass < 4; pass++) {
			bool down = pass & 1;
			for (int odd = 0; odd < 2; odd++) {
				auto slide = [&](int px, int py) {
					double fa = weight(px, py), fb = down ? weight(px, py + 1) : weight(px + 1, py);
					if (fa <= 0 || fb <= 0) return;
					float &a = land[size_t(py - oy) * w + (px - ox)], &b = land[size_t(py - oy + down) * w + (px - ox + !down)];
					float d = a - b, over = std::abs(d) - 1.0f;
					if (over <= 0) return;
					float move = 0.5f * over * float(std::min(1.0, 4 * std::min(fa, fb)));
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
		int tx = tx0 + k % nx, ty = ty0 + k / nx;
		if (tx < 0 || ty < 0 || tx >= TILE_COUNT || ty >= TILE_COUNT) return;
		for (int j = 0; j < TILE; j++) std::memcpy(&work[k]->height[j * TILE], &land[size_t(k / nx * TILE + j) * w + k % nx * TILE], TILE * sizeof(float));
		if (!this->tiles[size_t(ty) * TILE_COUNT + tx].exchange(work[k], std::memory_order_acq_rel)) this->edited++;
	});
	return rect;
}

void Terrain::Shape(const std::vector<Corridor> &corridors, const Parallel &parallel)
{
	constexpr double REACH = 34;
	struct Near { const Corridor *c; const Vec3 *p; };
	std::unordered_map<int, std::vector<Near>> lists;
	for (const Corridor &c : corridors) {
		for (const Vec3 &p : c.line) {
			int x0 = TileOf(int(std::floor(p.x - REACH))), x1 = TileOf(int(std::ceil(p.x + REACH)));
			int y0 = TileOf(int(std::floor(p.y - REACH))), y1 = TileOf(int(std::ceil(p.y + REACH)));
			for (int ty = std::max(0, y0); ty <= std::min(TILE_COUNT - 1, y1); ty++) {
				for (int tx = std::max(0, x0); tx <= std::min(TILE_COUNT - 1, x1); tx++) lists[ty * TILE_COUNT + tx].push_back({&c, &p});
			}
		}
	}
	std::vector<std::pair<int, const std::vector<Near> *>> jobs;
	for (auto &[key, list] : lists) jobs.push_back({key, &list});
	parallel(int(jobs.size()), [&](int n) {
		int tx = jobs[n].first % TILE_COUNT, ty = jobs[n].first / TILE_COUNT;
		auto tile = this->CopyOrGenerate(tx, ty);
		for (int j = 0; j < TILE; j++) {
			for (int i = 0; i < TILE; i++) {
				double x = tx * TILE + i - REGION_HALF, y = ty * TILE + j - REGION_HALF;
				double best = 1e18;
				const Near *near = nullptr;
				for (const Near &q : *jobs[n].second) {
					double dx = q.p->x - x, dy = q.p->y - y, d = std::sqrt(dx * dx + dy * dy) - q.c->half_width;
					if (d < best) { best = d; near = &q; }
				}
				float &land = tile->height[j * TILE + i];
				double level = near->p->z - near->c->drop, change = level - land;
				if (near->c->bridges && (change > 6 || land < 0.8)) continue;
				double bank = std::clamp(std::abs(change) * 2, 5.0, REACH - 6);
				double f = 1 - SmoothStep(0, bank, best);
				if (f <= 0) continue;
				land = float(land + change * f);
				uint8_t &keep = tile->keep[j * TILE + i];
				keep = std::max(keep, uint8_t(255 * (1 - SmoothStep(1, 14, best))));
			}
		}
		if (!this->tiles[jobs[n].first].exchange(tile, std::memory_order_acq_rel)) this->edited++;
	});
}

} // namespace rv
