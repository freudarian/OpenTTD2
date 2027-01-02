// Riverfold: the rules for gardens, courts and pavements. Runs in the game.
#include "rvart/yard.h"
#include "rvart/roadside.h"
#include "rvart/local.h"
#include "rvart/safe.h"
#include <algorithm>

namespace rv::art {

YardUse YardUseOf(Town kind)
{
	switch (kind) {
		case Town::GableHouse: case Town::Cottage: case Town::WorkersRow: case Town::Villa: case Town::GardenHouse: case Town::WingHouse: return YardUse::Garden;
		case Town::Merchant: case Town::Shop: case Town::Workshop: case Town::TownFlats: case Town::Inn: case Town::TerracedFlats: return YardUse::Court;
		default: return YardUse::None;
	}
}

constexpr double FENCE_STEEP = .2; ///< About 11 degrees.

void FenceLine(std::vector<Placement> &out, const Frame &frame, V3 a, V3 b, int which, V3 tint, const SafeFunction<double(double x, double y)> &ground, const SafeFunction<bool(double x, double y)> &taken)
{
	const double length = std::hypot(b.x - a.x, b.y - a.y), unit = which == piece::MUD_WALL ? 3 : 1.5;
	const int longer = which == piece::HEDGE ? piece::HEDGE_LONG : which == piece::PICKETS ? piece::PICKETS_LONG : which == piece::PLANK_FENCE ? piece::PLANK_LONG : which == piece::GARDEN_WALL ? piece::WALL_LONG : -1;
	int count = length < .5 ? 0 : std::max(1, static_cast<int>(std::lround(length / unit)));
	const int fours = std::max(1, static_cast<int>(std::lround(length / unit / 4)));
	if (longer >= 0 && length / unit > 3.1 && std::abs(length / unit / 4 / fours - 1) < .3) count = fours * 4; // Only long parts, a bit stretched.
	const double yaw = std::atan2(b.y - a.y, b.x - a.x) - Pi / 2, part = length / std::max(1, count);
	auto high = [&](int i) { const V3 p = Mix(a, b, static_cast<double>(i) / count); return ground ? ground(p.x, p.y) : 0; };
	auto free = [&](int i) { if (!taken) return true; const V3 m = Mix(a, b, (i + .5) / count); return !taken(m.x, m.y); };
	const bool stiff = which != piece::HEDGE && which != piece::MUD_WALL;
	for (int i = 0; i < count;) {
		if (!free(i)) { i++; continue; }
		int n = 1;
		if (longer >= 0 && i + 4 <= count) {
			bool straight = !stiff || std::abs(high(i + 4) - high(i)) < FENCE_STEEP * part * 4;
			for (int k = 1; k < 4; k++) straight = straight && free(i + k) && std::abs(high(i + k) - (high(i) * (4 - k) + high(i + 4) * k) / 4) < .09;
			if (straight) n = 4;
		} else if (which == piece::MUD_WALL) { // Its soft shape can be stretched.
			while (n < 4 && i + n < count && free(i + n)) {
				bool straight = true;
				for (int k = 1; k <= n; k++) straight = straight && std::abs(high(i + k) - (high(i) * (n + 1 - k) + high(i + n + 1) * k) / (n + 1)) < .09;
				if (!straight) break;
				n++;
			}
		}
		const V3 m = Mix(a, b, (i + n / 2.0) / count);
		const double h0 = high(i), h1 = high(i + n), tilt = std::atan2(h1 - h0, part * n);
		Placement fence;
		fence.piece = n == 4 && longer >= 0 ? longer : which;
		const bool steep = stiff && std::abs(tilt) > FENCE_STEEP; // There it goes down in steps: a part that leans makes gaps like a fan.
		fence.frame = frame.Moved({m.x, m.y, steep ? std::min(h0, h1) : (h0 + h1) / 2}).Turned(yaw).Rolled(steep ? 0 : tilt);
		fence.tint = tint;
		fence.stretch.y = part / unit / (steep ? 1 : std::cos(tilt)) * (longer < 0 ? n : 1); // Only along it: else parts of other lengths would have other heights.
		out.push_back(fence);
		i += n;
	}
}

namespace {

/** From a place in the world to a building, and 0 inside it. */
double Away(const Lot &l, const V3 &p)
{
	const V3 d = p - l.frame.o;
	const double x = std::max(0.0, std::abs(Dot(d, l.frame.x)) - l.depth / 2), y = std::max(0.0, std::abs(Dot(d, l.frame.y)) - l.width / 2);
	return std::hypot(x, y);
}

/** How far past the side of a building, along its front. */
double Aside(const Lot &l, const V3 &p) { return std::max(0.0, std::abs(Dot(p - l.frame.o, l.frame.y)) - l.width / 2); }
/** Side by side in one street. The same answer from both. */
bool Neighbours(const Lot &a, const Lot &b)
{
	const V3 way = a.frame.x + b.frame.x;
	return Dot(a.frame.x, b.frame.x) > .85 && std::abs(Dot(a.frame.o - b.frame.o, way)) / Len(way) < 8;
}

} // namespace

YardArt YardOf(const Lot &mine, std::span<const Lot> near, const SafeFunction<bool(double x, double y)> &taken, double most)
{
	YardArt yard;
	yard.frame = mine.frame;
	yard.x1 = -mine.depth / 2;
	yard.side0 = -mine.width / 2;
	yard.side1 = mine.width / 2;
	yard.x0 = yard.x1;
	yard.y0 = yard.side0; yard.y1 = yard.side1;
	if (mine.use == YardUse::None) return yard;
	std::vector<const Lot *> all;
	for (const Lot &l : near) if (Len(l.frame.o - mine.frame.o) < 2 * most + mine.width + l.width + l.depth) all.push_back(&l);
	auto open = [&](double x, double y) {
		const V3 p = mine.frame.At({x, y, 0});
		if (taken && taken(p.x, p.y)) return false;
		const double own = Away(mine, p) - 1e-6;
		return std::none_of(all.begin(), all.end(), [&](const Lot *l) { 
			const double other = Away(*l, p);
			/* Between neighbours the line goes straight back, also when one of them is deeper. */
			return other < .35 || (Neighbours(*l, mine) ? Aside(*l, p) <= Aside(mine, p) - 1e-6 : other < own);
		});
	};
	/* First how wide, by the ground close behind the building, and then how deep. */
	for (int side = 0; side < 2; side++) for (double e : {3.0, 2.2, 1.5, .8, .4}) {
		const double y = side == 0 ? yard.side0 - e : yard.side1 + e;
		bool fits = true;
		for (double x : {0.0, 1.5, 3.0, 4.5}) fits = fits && open(yard.x1 - x, y);
		if (!fits) continue;
		(side == 0 ? yard.y0 : yard.y1) = y;
		break;
	}
	const int across = std::max(3, static_cast<int>((yard.y1 - yard.y0) / 1.5) + 1);
	double step = .8;
	for (double d = step; d <= most + .01; d += step) {
		bool fits = true;
		for (int i = 0; i < across && fits; i++) fits = open(yard.x1 - d, yard.y0 + (yard.y1 - yard.y0) * i / (across - 1));
		if (!fits) { if (step < .1) break; d -= step; step /= 4; continue; } // Up to the line, so that two fences meet.
		yard.x0 = yard.x1 - d;
	}
	yard.x0 += .12;
	if (yard.x1 - yard.x0 < 2.6) return yard;
	yard.use = mine.use;
	const V3 beside = mine.frame.At({(yard.x0 + yard.x1) / 2, yard.y1 + .5, 0});
	for (const Lot *l : all) if (l->use != YardUse::None && Dot(l->frame.x, mine.frame.x) > .95 && Away(*l, beside) < Away(mine, beside) + .6 && Dot(l->frame.o - mine.frame.o, mine.frame.y) > 0) yard.shared = true;
	return yard;
}

namespace {

constexpr V3 WHITE{1, 1, 1};

class Gardener {
public:
	explicit Gardener(const YardArt &art) : art(art), r(art.seed ^ 0x59A2D) {}
	std::vector<Placement> Run();

private:
	const YardArt &art;
	Random r;
	std::vector<Placement> out;
	struct Spot { double x, y, half_x, half_y; };
	std::vector<Spot> used;

	double Ground(double x, double y) const { return this->art.ground ? this->art.ground(x, y) : 0; }
	double Wide() const { return this->art.y1 - this->art.y0; }
	double Deep() const { return this->art.x1 - this->art.x0; }
	Placement &Put(int piece, double x, double y, double yaw = 0, double scale = 1, V3 tint = WHITE)
	{
		this->out.push_back({piece, this->art.frame.Moved({x, y, this->Ground(x, y)}).Turned(yaw), scale, tint});
		return this->out.back();
	}
	bool Free(double x, double y, double hx, double hy, double steep) const
	{
		if (x - hx < this->art.x0 + .25 || x + hx > this->art.x1 - .1 || y - hy < this->art.y0 + .25 || y + hy > this->art.y1 - .25) return false;
		for (const Spot &s : this->used) if (std::abs(s.x - x) < s.half_x + hx && std::abs(s.y - y) < s.half_y + hy) return false;
		double low = 1e9, high = -1e9;
		for (double i : {-1.0, 0.0, 1.0}) for (double k : {-1.0, 0.0, 1.0}) {
			if (this->art.taken && this->art.taken(x + i * hx, y + k * hy)) return false;
			const double g = this->Ground(x + i * hx, y + k * hy);
			low = std::min(low, g); high = std::max(high, g);
		}
		return high - low < steep;
	}
	/** Where there is room, closest to a wished place. u and v go from 0 to 1: from the house to the back, and across. */
	bool Find(double u, double v, double hx, double hy, double &x, double &y, double steep = .4)
	{
		double best = 1e9;
		const int nx = std::max(1, static_cast<int>(this->Deep() / .6)), ny = std::max(1, static_cast<int>(this->Wide() / .6));
		const double wx = this->art.x1 - this->Deep() * u, wy = this->art.y0 + this->Wide() * v;
		for (int i = 0; i <= nx; i++) for (int k = 0; k <= ny; k++) {
			const double px = std::clamp(this->art.x1 - this->Deep() * i / nx, this->art.x0 + hx + .26, this->art.x1 - hx - .11), py = std::clamp(this->art.y0 + this->Wide() * k / ny, this->art.y0 + hy + .26, this->art.y1 - hy - .26);
			const double far = std::hypot(px - wx, py - wy);
			if (far < best - .01 && this->Free(px, py, hx, hy, steep)) { best = far; x = px; y = py; }
		}
		if (best > 1e8) return false;
		this->used.push_back({x, y, hx, hy});
		return true;
	}
	void Fence(V3 a, V3 b, int piece, V3 tint) { FenceLine(this->out, this->art.frame, a, b, piece, tint, this->art.ground, this->art.taken); }
	void Bounds();
	void Garden();
	void Court();
	void Plants(int count);
	void Oasis();
	void Borders();
	int fence = 0;
	V3 paint = WHITE;
};

void Gardener::Bounds()
{
	constexpr uint32_t PAINTS[] = {0xFBF7EA, 0xC79A66, 0x8A6A4C, 0x9BB09A, 0xB88B5C, 0x7F9CAE};
	const bool court = this->art.use == YardUse::Court;
	const double kind = this->r.Unit();
	this->fence = court ? (kind < .55 ? piece::GARDEN_WALL : piece::PLANK_FENCE) : kind < .38 ? piece::HEDGE : kind < .68 ? piece::PLANK_FENCE : kind < .86 ? piece::PICKETS : piece::GARDEN_WALL;
	this->paint = Rgb(PAINTS[this->r.Below(static_cast<int>(std::size(PAINTS)))]);
	if (this->art.clime == Clime::Cold && this->fence == piece::HEDGE) this->fence = piece::PICKETS;
	if (this->art.clime == Clime::Toy) { constexpr uint32_t CANDY[] = {0xF28FB0, 0x7FCBE0, 0xF6D35A, 0x9ADB8C}; this->fence = piece::PICKETS; this->paint = Rgb(CANDY[this->r.Below(4)]); }
	if (this->fence == piece::HEDGE || this->fence == piece::GARDEN_WALL) this->paint = WHITE;
	if (this->art.clime == Clime::Hot && !this->art.dry && !court) { this->fence = kind < .5 ? piece::HEDGE : kind < .8 ? piece::PICKETS : piece::PLANK_FENCE; if (this->fence == piece::HEDGE) this->paint = WHITE; }
	if (this->art.clime == Clime::Hot && this->art.dry) { constexpr uint32_t MUD[] = {0xF1E2C6, 0xE6CB9C, 0xDDB88C, 0xF4EDDF}; this->fence = piece::MUD_WALL; this->paint = Rgb(MUD[this->r.Below(4)]); }
	const double x0 = this->art.x0, x1 = this->art.x1, y0 = this->art.y0 + .06, y1 = this->art.y1 - .06;
	this->Fence({x0, y1, 0}, {x0, y0, 0}, this->fence, this->paint);
	this->Fence({x0, y0, 0}, {x1, y0, 0}, this->fence, this->paint);
	if (!this->art.shared) this->Fence({x1, y1, 0}, {x0, y1, 0}, this->fence, this->paint);
	/* From the corner of the house to the fence, on the sides where there is room, with a gate on one of them. */
	const bool gate_low = this->art.side0 - y0 > .7, gate_high = this->art.y1 - this->art.side1 > .7;
	if (gate_low) { const double w = this->art.side0 - y0; if (w < 1.3) this->Put(piece::GATE, x1 - .05, y0 + w / 2, 0, w, this->paint); else { this->Put(piece::GATE, x1 - .05, this->art.side0 - .52, 0, 1, this->paint); this->Fence({x1, y0, 0}, {x1, this->art.side0 - 1.04, 0}, this->fence, this->paint); } }
	if (gate_high) this->Fence({x1, this->art.side1, 0}, {x1, y1, 0}, this->fence, this->paint);
}

void Gardener::Plants(int count)
{
	for (int i = 0; i < count; i++) {
		/* Along the fences, where people plant. */
		const double t = this->r.Unit(), side = this->r.Unit(), turn = this->r.In(0, 2 * Pi), size = this->r.In(.75, 1.15), kind = this->r.Unit();
		const double x = side < .4 ? this->art.x0 + .62 : this->art.x0 + .6 + t * (this->Deep() - 1.2), y = side < .4 ? this->art.y0 + .6 + t * (this->Wide() - 1.2) : side < .7 ? this->art.y0 + .62 : this->art.y1 - .62;
		if (!this->Free(x, y, .32, .32, .6)) continue;
		this->used.push_back({x, y, .32, .32});
		this->Put(kind < .55 ? piece::FLOWERS : kind < .85 ? piece::BUSH : piece::HAZEL, x, y, turn, kind < .85 ? size : size * .45);
	}
}

void Gardener::Garden()
{
	constexpr uint32_t SHEDS[] = {0xC08D58, 0x8FB3C4, 0xA9BF9A, 0xC96F55, 0x7A5A41, 0xF0E6D0, 0x5E7F78};
	const double area = this->Wide() * this->Deep();
	double x = 0, y = 0;
	/* Sitting in the sun behind the house, and a path to the back. */
	const double door = this->r.In(.3, .7);
	if (this->r.Chance(.75) && this->Find(0, door, 1.2, 1.5, x, y, .5)) {
		this->Put(piece::PATIO, x, y);
		const double what = this->r.Unit();
		if (what < .4) { this->Put(piece::TABLE, x + .1, y, this->r.In(-.3, .3), .8, Rgb(0xF4EFE2)); }
		else if (what < .7) { this->Put(piece::BENCH, x + .75, y - .4, Pi, 1, Rgb(0x8FB3C4)); this->Put(piece::POTS, x + .6, y + 1.0, Pi); }
		else { this->Put(piece::POTS, x + .7, y + 1, Pi); this->Put(piece::POTS, x - .8, y - 1.1, 0, .9); this->Put(piece::BICYCLE, x + 1.0, y - .3, Pi, 1, Rgb(SHEDS[this->r.Below(7)])); }
	}
	const double line = this->art.y0 + this->Wide() * door;
	const bool path = this->Deep() > 5.5 && this->r.Chance(.7);
	if (path) {
		const double from = this->used.empty() ? this->art.x1 - .2 : this->used.back().x - 1.3, to = this->art.x0 + this->r.In(1.5, 2.6);
		for (double q = from - .75; q - .75 > to; q -= 1.5) if (this->Free(q, line, .75, .4, 1.2)) { this->Put(piece::STONE_PATH, q, line); this->used.push_back({q, line, .75, .42}); }
	}
	const int corner = this->r.Below(2);
	if (area > 38 && this->r.Chance(.7) && this->Find(1, corner, .98, 1.3, x, y, .5)) {
		this->Put(piece::GARDEN_SHED, x, y, 0, 1, Rgb(SHEDS[this->r.Below(7)]));
		if (this->r.Chance(.5) && this->Find(.95, corner ? .6 : .4, .55, .55, x, y)) this->Put(piece::COMPOST, x, y, 0);
	}
	if (this->art.clime == Clime::Cold) { // Ready for the winter.
		if (this->Find(.4, corner ? 1 : 0, 1.25, .5, x, y, .4)) this->Put(piece::LOGS, x, y - (corner ? -.45 : .45), corner ? -Pi / 2 : Pi / 2);
		if (this->r.Chance(.6)) this->Put(piece::SLED, this->art.x0 + .1, this->art.y0 + this->Wide() * this->r.In(.2, .8));
	}
	/* What these people like, and later in time also what they buy. */
	const bool village = this->art.folk == Folk::Country;
	const double taste = this->r.Unit() * (village ? .6 : 1);
	const bool modern = this->art.year >= 1965 && this->r.Chance(village ? .3 : .7);
	if (modern) {
		constexpr uint32_t PADS[] = {0x3F8FD0, 0x4E9A5A, 0xD9604C};
		if (this->Find(.05, corner ? .05 : .95, .4, .4, x, y)) this->Put(piece::GRILL, x, y, this->r.In(0, 6));
		if (taste < .45) { if (this->Find(.7, corner ? .2 : .8, 1.6, 1.6, x, y, .35)) this->Put(piece::TRAMPOLINE, x, y, 0, 1, Rgb(PADS[this->r.Below(3)])); }
		else if (this->Find(.5, corner ? .25 : .75, 1.05, 1.05, x, y, .25)) this->Put(piece::PADDLING_POOL, x, y, this->r.In(0, 6));
		if (taste > .7 && this->Find(.6, .5, 1, 1, x, y, .4)) this->Put(piece::PARASOL, x, y, 0, .9, Rgb(PADS[this->r.Below(3)]));
	} else if (taste < .34) { // Vegetables.
		const int beds = std::clamp(static_cast<int>(area / 28), 1, 4);
		for (int i = 0; i < beds; i++) if (this->Find(.55, corner ? .15 : .85, .75, 1.6, x, y, .35)) this->Put(this->r.Chance(.6) ? piece::VEGETABLES : piece::BEANS, x, y);
		if (area > 70 && this->r.Chance(.6) && this->Find(.8, corner ? 0 : 1, 1.6, 1.2, x, y, .35)) this->Put(piece::GLASS_HOUSE, x, y);
		if (this->r.Chance(.4)) for (int i = 0; i < 3; i++) if (this->Find(this->r.In(.3, .9), this->r.Unit(), .3, .3, x, y, .6)) this->Put(piece::HEN, x, y, this->r.In(0, 2 * Pi));
		if (village && this->Find(.5, corner ? .4 : .6, .75, .4, x, y, .35)) this->Put(piece::BARROW, x, y, this->r.In(-.4, .4), 1, Rgb(0x4E7F5A));
	} else if (taste < .6) { // Children and washing.
		if (this->Find(.5, corner ? .2 : .8, 1.2, 2.3, x, y, .5)) this->Put(piece::LAUNDRY, x, y);
		if (this->Find(.7, .5, 1.5, 1.6, x, y, .35)) this->Put(piece::SWING, x, y, Pi / 2);
	} else if (taste < .85) { // Flowers.
		if (path) { const double a = this->art.x0 + this->Deep() * .45; this->Put(piece::ROSE_ARCH, a, line, 0, .9); }
		if (this->Find(.5, corner ? .25 : .75, .35, .35, x, y)) this->Put(piece::BIRD_TABLE, x, y, this->r.In(0, 6));
		if (this->Find(.85, corner ? .1 : .9, .5, .9, x, y)) this->Put(piece::BENCH, x, y, 0, 1, Rgb(0xFBF7EA));
	} else if (this->Find(.5, corner ? .2 : .8, 1.2, 2.3, x, y, .5)) this->Put(piece::LAUNDRY, x, y);
	const int trees = std::clamp(static_cast<int>(area / 45 + this->r.Unit()), 1, 3);
	for (int i = 0; i < trees; i++) if (this->Deep() > 4.5 && this->Find(this->r.In(.5, .95), this->r.Unit(), .55, .55, x, y, 1)) {
		const double kind = this->r.Unit(), turn = this->r.In(0, 2 * Pi);
		if (this->art.clime == Clime::Cold && kind < .6) this->Put(kind < .4 ? piece::SPRUCE : piece::PINE, x, y, turn, this->r.In(.3, .5));
		else if (this->art.clime == Clime::Toy) this->Put(kind < .5 ? piece::LOLLY : piece::CONE, x, y, turn, this->r.In(.45, .7));
		else if (kind < .65) this->Put(PlantOf(piece::APPLE, this->art.clime, this->art.dry), x, y, turn, this->r.In(.75, 1.05)); else if (kind < .85) this->Put(this->art.clime == Clime::Hot ? piece::PALM : piece::BIRCH, x, y, turn, this->r.In(.42, .6)); else this->Put(PlantOf(piece::OAK, this->art.clime, this->art.dry), x, y, turn, this->r.In(.38, .5));
	}
	this->Borders();
	this->Plants(std::clamp(static_cast<int>(area / 16), 2, 5));
}

/** Flowers along the fences, 3 m at a time. */
void Gardener::Borders()
{
	double x = 0, y = 0;
	const int count = 1 + this->r.Below(3);
	for (int i = 0; i < count; i++) {
		const int side = this->r.Below(3);
		const bool back = side == 0;
		if (!this->Find(back ? 1 : this->r.In(.3, .8), side == 1 ? 0 : side == 2 ? 1 : this->r.Unit(), back ? .36 : 1.55, back ? 1.55 : .36, x, y, .3)) continue;
		if (back ? x > this->art.x0 + 1.4 : std::min(y - this->art.y0, this->art.y1 - y) > 1.4) continue; // Not in the middle of the grass.
		const double low = this->Ground(back ? x : x - 1.4, back ? y - 1.4 : y), high = this->Ground(back ? x : x + 1.4, back ? y + 1.4 : y);
		Placement &p = this->Put(piece::BORDER, x, y, back ? 0 : -Pi / 2);
		p.frame = p.frame.Rolled(std::atan2(high - low, 2.8));
	}
}

/** Behind a house of the dry south: shade, water and few plants. */
void Gardener::Oasis()
{
	double x = 0, y = 0;
	constexpr uint32_t CLOTHS[] = {0xC9583C, 0x2F7F8A, 0xE0A63A, 0x7A4A8A};
	const int side = this->r.Below(2);
	if (this->r.Chance(.7) && this->Find(0, side ? .3 : .7, 1.2, 1.5, x, y, .45)) { this->Put(piece::MOSAIC, x, y); if (this->r.Chance(.5)) this->Put(piece::TABLE, x, y, this->r.In(-.3, .3), .8, Rgb(0xF4EFE2)); }
	if (this->r.Chance(.6) && this->Find(.7, side ? .8 : .2, 1.45, 1.65, x, y, .4)) this->Put(piece::SHADE_SEAT, x, y, this->r.Chance(.5) ? Pi : 0, 1, Rgb(CLOTHS[this->r.Below(4)]));
	if (this->r.Chance(.35) && this->Find(.5, side ? .2 : .8, 1.2, 2.3, x, y, .5)) this->Put(piece::LAUNDRY, x, y);
	if (this->Find(0, side ? .9 : .1, .5, .75, x, y, .4)) this->Put(piece::CLAY_JARS, x, y);
	const int trees = std::clamp(static_cast<int>(this->Wide() * this->Deep() / 32), 1, 4);
	for (int i = 0; i < trees; i++) if (this->Find(this->r.In(.4, 1), this->r.Unit(), .5, .5, x, y, 1)) {
		const double kind = this->r.Unit(), turn = this->r.In(0, 2 * Pi);
		if (kind < .45) this->Put(piece::PALM, x, y, turn, this->r.In(.55, .8)); else if (kind < .75) this->Put(this->r.Chance(.5) ? piece::CITRUS : piece::CITRUS_GREEN, x, y, turn, this->r.In(.7, .9)); else this->Put(piece::CACTUS, x, y, turn, this->r.In(.45, .7));
	}
	if (this->r.Chance(.4)) for (int i = 0; i < 3; i++) if (this->Find(this->r.In(.3, .9), this->r.Unit(), .3, .3, x, y, .6)) this->Put(piece::HEN, x, y, this->r.In(0, 2 * Pi));
}

void Gardener::Court()
{
	double x = 0, y = 0;
	constexpr uint32_t BINS[] = {0x3E6B52, 0x3F5A73, 0x5A5F62};
	/* Paved close to the building. */
	const int nx = std::min(3, static_cast<int>((this->Deep() - .3) / 2.4)), ny = std::min(5, static_cast<int>((this->Wide() - .3) / 3));
	const double from = (this->art.y0 + this->art.y1) / 2 - (ny - 1) * 1.5;
	for (int i = 0; i < nx; i++) for (int k = 0; k < ny; k++) {
		const double px = this->art.x1 - .1 - 1.2 - i * 2.4, py = from + k * 3;
		if (this->Free(px, py, 1.05, 1.35, .45)) this->Put(piece::PATIO, px, py, this->r.Chance(.5) ? Pi : 0);
	}
	for (int i = 0; i < 3; i++) if (this->Find(0, .1 + i * .06, .34, .34, x, y, .5)) this->Put(piece::LITTER, x, y, 0, 1.25, Rgb(BINS[this->r.Below(3)]));
	if (this->Find(.1, .8, .5, 1.1, x, y, .4)) { this->Put(piece::BIKE_STAND, x, y); for (double k : {-.62, .2}) if (this->r.Chance(.7)) this->Put(piece::BICYCLE, x - .42, y + k, Pi / 2, .95, Rgb(BINS[this->r.Below(3)]) * 1.6); }
	if (this->r.Chance(.6) && this->Find(1, .95, .98, 1.3, x, y, .5)) this->Put(piece::GARDEN_SHED, x, y, 0, 1, Rgb(0x8A6A4C));
	if (this->r.Chance(.5) && this->Find(.2, .4, .5, .7, x, y)) this->Put(piece::CRATES, x, y);
	if (this->r.Chance(.5) && this->Find(.6, .3, 1.2, 2.3, x, y, .5)) this->Put(piece::LAUNDRY, x, y);
	if (this->Deep() > 6 && this->Find(.75, .5, .7, .7, x, y, .8)) { this->Put(piece::TREE_GRATE, x, y); this->Put(PlantOf(this->r.Chance(.5) ? piece::BIRCH : piece::OAK, this->art.clime, this->art.dry), x, y, this->r.In(0, 6), this->r.In(.5, .65)); if (this->Find(.6, .55, .5, .9, x, y)) this->Put(piece::BENCH, x, y, 0, 1, Rgb(0x8FB3C4)); }
	this->Plants(std::clamp(static_cast<int>(this->Wide() * this->Deep() / 24), 1, 4));
}

std::vector<Placement> Gardener::Run()
{
	if (this->art.use == YardUse::None || this->Deep() < 2.4 || this->Wide() < 3) return {};
	this->Bounds();
	if (this->art.clime == Clime::Hot && this->art.dry) this->Oasis(); else if (this->art.use == YardUse::Court) this->Court(); else this->Garden();
	return std::move(this->out);
}

} // namespace

std::vector<Placement> BuildYard(const YardArt &art) { return Gardener(art).Run(); }

std::vector<Placement> BuildPavement(const PavementArt &art)
{
	std::vector<Placement> out;
	if (!art.along || art.length < 10) return out;
	Random street(art.seed ^ 0x57EE7), r(art.seed * 7 + static_cast<uint64_t>(std::lround(art.length * 100)));
	constexpr int TREES[] = {piece::OAK, piece::BIRCH, piece::BEECH, piece::BEECH}; // No poplars: their leaves begin at the ground, before doors and shop windows.
	constexpr double SIZE[] = {.62, .72, .66, .60};
	const int kind = street.Below(static_cast<int>(std::size(TREES)));
	const bool hot = art.clime == Clime::Hot, cold = art.clime == Clime::Cold, toy = art.clime == Clime::Toy;
	const int tree = hot ? (street.Chance(.6) ? piece::PALM : piece::CITRUS) : toy ? piece::LOLLY : cold ? (street.Chance(.5) ? piece::BIRCH : piece::SPRUCE) : TREES[kind];
	const double grown = tree == piece::PALM ? .75 : tree == piece::CITRUS ? 1 : tree == piece::SPRUCE ? .42 : tree == piece::LOLLY ? .6 : tree == piece::BIRCH ? .72 : SIZE[kind];
	const V3 bin = Rgb(std::initializer_list<uint32_t>{0x3E6B52, 0x9C4438, 0x3F5A73}.begin()[street.Below(3)]);
	const double step = street.In(6.5, 8.5);
	const int count = static_cast<int>((art.length - 6) / step);
	const double from = (art.length - count * step) / 2;
	auto put = [&](int piece, double s, double x, double yaw, double scale, V3 tint = {1, 1, 1}) {
		const Frame f = art.along(s);
		const V3 at = f.At({x, 0, 0});
		if (art.taken && art.taken(at.x, at.y)) return false;
		Frame up; // Things stand upright on a road that climbs.
		up.o = at;
		out.push_back({piece, up.Turned(std::atan2(f.x.y, f.x.x) + yaw), scale, tint});
		return true;
	};
	/* Now and then something that a whole street has once: which side has it follows from where that side lies. */
	const V3 start = art.along(0).o;
	Random side(art.seed ^ static_cast<uint64_t>(std::llround(start.x * 8) * 7919 + std::llround(start.y * 8)));
	const bool office = art.folk == Folk::Office, village = art.folk == Folk::Country;
	const int lamp = LampOf(art.year, art.clime);
	const bool baskets = art.baskets && lamp != piece::LAMP_OIL && lamp != piece::LAMP_TOY && street.Chance(village ? .6 : office ? .45 : .3); // Those two have no room for them.
	const int once = office ? (side.Chance(.25) ? piece::STREET_CLOCK : -1) : village && side.Chance(.08) ? piece::NOTICE_BOARD : -1, where = 3 * (count / 6) + 2;
	for (int i = 0; i <= count; i++) {
		const double s = from + i * step;
		if (i % 3 == 2 && (office || village)) {
			const double pick = side.Unit();
			const V3 paint = Rgb(std::initializer_list<uint32_t>{0x8FB3C4, 0xC96F55, 0x7E9E6E, 0xE0B75A}.begin()[side.Below(4)]);
			if (i == where && once >= 0 && put(once, s, .45, 0, 1)) continue;
			if (office) {
				if (pick < .38) { for (double k : {-1.0, 1.0}) put(piece::BOX_PLANTER, s + k * 1.05, .47, 0, 1); continue; }
				if (pick < .5 && put(piece::BIKE_STAND, s, .47, 0, 1)) { if (pick < .46) put(piece::BICYCLE, s + .3, .47, Pi / 2, .85, paint); continue; }
				if (pick < .65 && put(piece::BENCH, s, .47, 0, 1, Rgb(0x8A6A4C))) { put(piece::BOX_PLANTER, s + 1.8, .47, 0, 1); continue; }
			} else {
				if (pick < .32) { put(piece::FLOWER_TUB, s - .45, .45, side.In(0, 6), 1); if (pick < .2) put(piece::FLOWER_TUB, s + .45, .45, side.In(0, 6), .85); continue; }
				if (pick < .44 && art.year < 1970 && !toy && put(piece::MILK_CANS, s, .47, 0, 1)) continue;
				if (pick < .58 && put(piece::BENCH, s, .47, 0, 1, paint)) { put(piece::FLOWER_TUB, s + 1.3, .45, 0, .85); continue; }
			}
		}
		/* A lamp every 20 to 25 m, and at least one on a short street. */
		if (i % 3 == std::min(1, count)) { if (art.lamps && put(lamp, s, .42, 0, 1) && baskets && put(piece::FLOWER_BASKETS, s, .42, 0, 1.2)) out.back().frame.o.z += 2.5; if (r.Chance(.35)) put(piece::LITTER, s + 1.1, .45, 0, 1, bin); continue; }
		if (i % 3 == 2 && r.Chance(.35)) { if (put(piece::PLANTER, s, .48, 0, .8)) continue; }
		if (!art.trees) continue;
		if (put(piece::TREE_GRATE, s, .50, 0, .62)) {
			put(tree, s, .50, r.In(0, 2 * Pi), grown * r.In(.9, 1.1));
			if (r.Chance(.22)) put(piece::BICYCLE, s + .1, .60, 0, .95, Rgb(std::initializer_list<uint32_t>{0xB23A34, 0x2E5C8A, 0x3E7A3B, 0xD98A2B}.begin()[r.Below(4)]));
		}
	}
	return out;
}

std::vector<Placement> BuildLane(const LaneArt &art)
{
	std::vector<Placement> out;
	if (!art.along || !art.wall || art.length < 12) return out;
	Random r(art.seed ^ 0x1A9E);
	constexpr uint32_t CLOTHS[] = {0xC4623A, 0x3F7F8C, 0xE0A63A, 0xA8443C, 0x5E7F5A};
	const V3 cloth = Rgb(CLOTHS[r.Below(5)]);
	const double L = art.length;
	/** From wall to wall, with its posts away from doors. */
	const auto across = [&](int piece, double s, double half, double clear, V3 tint) {
		if (s < half + 1 || s > L - half - 1) return false;
		LaneWall at[2];
		for (const double e : {-half, half}) for (int k = 0; k < 2; k++) {
			const LaneWall w = art.wall(s + e, k ? 1 : -1);
			if (w.away == 0 || w.away > LANE_WIDE / 2 + .9 || w.away < LANE_WIDE / 2 - .5 || w.door < clear) return false;
			at[k] = w;
		}
		const double wide = at[0].away + at[1].away;
		out.push_back({piece, art.along(s).Moved({0, (at[1].away - at[0].away) / 2, 0}), 1, piece == piece::LANE_ARCH ? at[r.Below(2)].colour : tint, {1, wide / LANE_WIDE, 1}});
		return true;
	};
	double arch = -99;
	if (L > 30 && r.Chance(.55)) { const double want = L * r.In(.25, .75); for (double d = 0; d < L / 2 && arch < 0; d += .3) for (double k : {-1.0, 1.0}) if (arch < 0 && across(piece::LANE_ARCH, want + k * d, .55, .6, {1, 1, 1})) arch = want + k * d; }
	/* Cloth hangs in groups, where people sell and sit. */
	for (double s = r.In(5, 14); s < L - 3; s += r.In(12, 24)) for (int i = 0, n = r.Chance(.45) ? 3 : 1 + r.Below(2); i < n; i++, s += 3.6) {
		const V3 tint = r.Chance(.7) ? cloth : Rgb(CLOTHS[r.Below(5)]);
		for (double d = 0; d < 4; d += .25) if (std::abs(s + d - arch) > 2.6 && across(piece::LANE_CLOTH, s + d, 1.65, .55, tint)) { s += d; break; } // The next place where no pole stands before a door.
	}
	/* A lamp near the corner of a house, left and right in turn, and sometimes jars below it. */
	double last = -6;
	int side = r.Chance(.5) ? 1 : -1;
	for (double s = 2; s < L - 2; s += .4) {
		if (s - last < 9) continue;
		const LaneWall w = art.wall(s, side);
		if (w.away == 0 || w.door < .8 || (w.edge > .9 && s - last < 15) || w.away > LANE_WIDE / 2 + 2 || std::abs(s - arch) < 1) continue;
		const Frame f = art.along(s).Moved({0, side * w.away, 0}).Turned(side > 0 ? -Pi / 2 : Pi / 2);
		out.push_back({piece::WALL_LAMP, f.Moved({.04, 0, 3.0}), 1.25, {1, 1, 1}});
		if (r.Chance(.4)) out.push_back({piece::CLAY_JARS, f.Moved({.34, .3, 0}), .62, {1, 1, 1}});
		last = s; side = -side;
	}
	return out;
}

double PatchRoom(const V3 &at, const SafeFunction<bool(double x, double y)> &taken, double most)
{
	if (!taken) return most;
	if (taken(at.x, at.y)) return 0;
	for (double q = .4; q <= most; q += .4) for (int i = 0; i < 16; i++) if (taken(at.x + q * std::cos(i * Pi / 8), at.y + q * std::sin(i * Pi / 8))) return q - .4;
	return most;
}

std::vector<Placement> BuildPatch(const PatchArt &art)
{
	std::vector<Placement> out;
	if (art.radius < 1) return out;
	Random r(art.seed ^ 0xC0A7E);
	constexpr uint32_t PAINTS[] = {0x3E6B52, 0x9C4438, 0x3F5A73, 0x5B4A6B};
	const V3 paint = Rgb(PAINTS[r.Below(4)]);
	const bool hot = art.clime == Clime::Hot;
	auto put = [&](int piece, double x, double y, double yaw = 0, double scale = 1, V3 tint = V3{1, 1, 1}) { out.push_back({piece, art.frame.Moved({x, y, 0}).Turned(yaw), scale, tint}); };
	const double turn = r.In(0, 2 * Pi), pick = r.Unit();
	const int tree = hot ? piece::PALM : art.clime == Clime::Cold ? piece::SPRUCE : art.clime == Clime::Toy ? piece::LOLLY : pick < .5 ? piece::OAK : piece::BEECH;
	const double grown = hot ? .9 : tree == piece::SPRUCE ? .55 : tree == piece::LOLLY ? .8 : .75;
	if (art.radius >= 5) {
		put(piece::FOUNTAIN, 0, 0, 0, .8);
		for (int i = 0; i < 4; i++) { const double a = Pi / 4 + i * Pi / 2, q = art.radius * .72; put(i % 2 ? tree : piece::BENCH, q * std::cos(a), q * std::sin(a), i % 2 ? turn : a + Pi, i % 2 ? grown * .8 : 1, i % 2 ? V3{1, 1, 1} : paint * 1.6); }
	} else if (art.radius >= 2.6) {
		if (pick < .45) { put(piece::ROUND_BENCH, 0, 0); put(tree, 0, 0, turn, grown); }
		else if (pick < .7 && !hot) { put(piece::KIOSK, 0, 0, 0, std::min(1.0, art.radius / 3)); put(piece::LITTER, art.radius * .6, art.radius * .5, 0, 1, paint); }
		else { put(piece::FLOWER_RING, 0, 0, turn); for (double k : {-1.0, 1.0}) put(piece::BENCH, 0, k * 1.7, k * Pi / 2, 1, paint * 1.6); }
	} else if (art.radius >= 1.5) {
		if (pick < .35) { put(piece::AD_COLUMN, 0, 0, turn, .9); if (art.radius > 2) put(piece::LITTER, .4, 1.2, 0, 1, paint); }
		else if (pick < .65 && art.year < 1965) put(piece::WATER_PUMP, 0, 0, 0, 1, paint);
		else { put(piece::FLOWER_RING, 0, 0, turn); if (pick > .8) put(hot ? piece::PALM : piece::BIRCH, 0, 0, turn, hot ? .7 : .5); }
	} else if (pick < .4) put(piece::POST_BOX, 0, 0);
	else if (hot) put(piece::CLAY_JARS, 0, 0, turn);
	else put(pick < .7 ? piece::BUSH : piece::PLANTER, 0, 0, turn, pick < .7 ? 1 : .8);
	return out;
}

namespace {

/** Puts things on one lawn, and nothing over something else. */
class Greener {
public:
	explicit Greener(const GreenArt &art) : art(art), r(art.seed ^ 0x6EE4A1), what(GreenOf(art)), R(std::min(art.radius, GREEN_MOST)) {}
	std::vector<Placement> Run();

private:
	const GreenArt &art;
	Random r;
	const Green what;
	const double R;
	std::vector<Placement> out;
	struct Spot { double x, y, half; };
	std::vector<Spot> used;

	double Ground(double x, double y) const { return this->art.ground ? this->art.ground(x, y) : 0; }
	/** @param half Free around it. @param steep How much higher one side may be. */
	bool Put(int piece, double x, double y, double half, double yaw = 0, double scale = 1, V3 tint = WHITE, double steep = .45)
	{
		if (std::hypot(x, y) + half > this->R) return false;
		for (const Spot &s : this->used) if (std::hypot(s.x - x, s.y - y) < s.half + half) return false;
		double low = 1e9, high = -1e9;
		for (int i = 0; i < 9; i++) {
			const double q = i ? half * .8 : 0, a = i * Pi / 4, g = this->Ground(x + q * std::cos(a), y + q * std::sin(a));
			if (this->art.taken && this->art.taken(x + q * std::cos(a), y + q * std::sin(a))) return false;
			low = std::min(low, g); high = std::max(high, g);
		}
		if (high - low > steep) return false;
		this->used.push_back({x, y, half});
		this->out.push_back({piece, this->art.frame.Moved({x, y, this->Ground(x, y)}).Turned(yaw), scale, tint});
		return true;
	}
	/** Something on top of what is there already. */
	void Over(int piece, double x, double y, double yaw = 0, double scale = 1, V3 tint = WHITE) { this->out.push_back({piece, this->art.frame.Moved({x, y, this->Ground(x, y)}).Turned(yaw), scale, tint}); }
	/** From the street to `end`, 1.5 m at a time. */
	void Path(double end, double y = 0)
	{
		for (double x = std::sqrt(std::max(0.0, this->R * this->R - y * y)) - .85; x - .7 > end; x -= 1.5) {
			const double lean = std::atan2(this->Ground(x + .7, y) - this->Ground(x - .7, y), 1.4);
			if (!this->Put(piece::STONE_PATH, x, y, .5, 0, 1, WHITE, .3)) continue;
			Frame &f = this->out.back().frame;
			f.x = Norm(f.x + f.z * std::tan(lean)); f.z = Norm(Cross(f.x, f.y));
		}
	}
	/** A tree as people plant it in a town. */
	bool Shade(double x, double y, double grown = 1)
	{
		const double turn = this->r.In(0, 2 * Pi), kind = this->r.Unit(), size = grown * this->r.In(.85, 1.1);
		switch (this->art.clime) {
			case Clime::Hot:
				if (this->art.dry && kind >= .6 && kind < .85) return this->Put(kind < .78 ? piece::ACACIA : piece::CACTUS, x, y, .7, turn, size * .75, WHITE, .7);
				return this->Put(kind < .6 ? piece::PALM : piece::CITRUS_GREEN, x, y, .7, turn, size * (kind < .6 ? .8 : 1), WHITE, .7);
			case Clime::Cold: return this->Put(kind < .6 ? piece::SPRUCE : piece::BIRCH, x, y, .7, turn, size * (kind < .6 ? .5 : .7), WHITE, .7);
			case Clime::Toy: return this->Put(kind < .6 ? piece::LOLLY : piece::CONE, x, y, .7, turn, size * .7, WHITE, .7);
			default: return this->Put(kind < .35 ? piece::OAK : kind < .65 ? piece::BEECH : kind < .85 ? piece::BIRCH : piece::WILLOW, x, y, .7, turn, size * .68, WHITE, .7);
		}
	}
	void Fence(double half_x, double half_y, int which, V3 tint);
	void Plaza(int tile, V3 paint);
	void Wild(int count);
};

/** A fence with a gate to the street. */
void Greener::Fence(double hx, double hy, int which, V3 tint)
{
	auto line = [&](V3 a, V3 b) { FenceLine(this->out, this->art.frame, a, b, which, tint, this->art.ground, this->art.taken); };
	line({-hx, hy, 0}, {-hx, -hy, 0});
	line({-hx, -hy, 0}, {hx, -hy, 0});
	line({hx, hy, 0}, {-hx, hy, 0});
	line({hx, -hy, 0}, {hx, -.55, 0});
	line({hx, .55, 0}, {hx, hy, 0});
	this->Over(piece::GATE, hx, 0, 0, 1.1, tint);
}

/** Paved, as between offices: something in the middle, and planters, benches and trees around it. */
void Greener::Plaza(int tile, V3 paint)
{
	constexpr double X = 2.4, Y = 3;
	const double most = std::min(this->R, 11.0) * std::sqrt(.5);
	const int nx = std::max(1, static_cast<int>(2 * most / X)), ny = std::max(1, static_cast<int>(2 * most / Y));
	const double hx = nx * X / 2, hy = ny * Y / 2;
	const auto tiled = [&](double x, double y, double wide = 1) {
		if (this->art.taken && this->art.taken(x, y)) return;
		this->Over(tile, x, y);
		/* Each part leans with the land. */
		const Frame &f = this->art.frame;
		Frame &p = this->out.back().frame;
		p.z = Norm(f.z - f.x * ((this->Ground(x + X / 2, y) - this->Ground(x - X / 2, y)) / X) - f.y * ((this->Ground(x, y + Y / 2) - this->Ground(x, y - Y / 2)) / Y));
		p.y = Norm(Cross(p.z, f.x)); p.x = Cross(p.y, p.z);
		/* And lies above the grass at its corners. */
		double over = 0;
		for (double u : {-X / 2, X / 2}) for (double v : {-Y / 2, Y / 2}) over = std::max(over, this->Ground(x + u, y + v) - Dot(p.At({u, v, 0}) - f.o, f.z));
		p.o = p.o + f.z * std::min(over, .15);
		this->out.back().stretch.x = wide;
	};
	for (int i = 0; i < nx; i++) for (int k = 0; k < ny; k++) tiled((i + .5) * X - hx, (k + .5) * Y - hy);
	/** A tree in what stands there already. */
	const auto grow = [&](int below, double x, double y, double half, double grown) { if (this->Put(below, x, y, half)) { this->used.pop_back(); this->Shade(x, y, grown); this->used.push_back({x, y, half}); } };
	const double what = this->r.Unit(), room = std::min(hx, hy);
	if (room > 5 && what < .45) this->Put(piece::FOUNTAIN, 0, 0, 2.8, 0, .75);
	else if (room > 4 && what < .65) this->Put(OfWorld(piece::STATUE, this->art.clime, this->art.dry), 0, 0, 1.7, 0, .85);
	else grow(piece::ROUND_BENCH, 0, 0, 1.35, 1.05);
	for (double a : {-1.0, 1.0}) for (double b : {-1.0, 1.0}) if (room > 3.5) grow(piece::TREE_GRATE, a * (hx - 1), b * (hy - 1), .7, .9);
	/* Benches with their backs to the edge, and planters on the sides that lead past the square. */
	for (double a : {-1.0, 1.0}) for (double y = 0; y < hy - 2; y += 2.1) for (double b : {-1.0, 1.0}) if (y > 0 || b > 0) this->Put(piece::BENCH, a * (hx - .5), b * y, .8, a > 0 ? Pi : 0, 1, paint);
	for (double b : {-1.0, 1.0}) for (double x = 1; x < hx - 2; x += 2) for (double a : {-1.0, 1.0}) this->Put(piece::BOX_PLANTER, a * x, b * (hy - .4), .85, Pi / 2);
	/* It belongs to the street: a paved way leads there, and a hedge stands on the other three sides. */
	const double way = this->R + this->art.street - hx;
	const int parts = static_cast<int>(std::ceil(way / X));
	for (int i = 0; i < parts; i++) tiled(hx + (i + .5) * way / parts, 0, way / parts / X);
	const auto hedge = [&](V3 a, V3 b) { FenceLine(this->out, this->art.frame, a, b, this->art.clime == Clime::Hot && this->art.dry ? piece::PICKETS : piece::HEDGE, WHITE, this->art.ground, this->art.taken); };
	const double wx = hx + .3, wy = hy + .3;
	hedge({wx, wy, 0}, {-wx, wy, 0}); hedge({-wx, wy, 0}, {-wx, -wy, 0}); hedge({-wx, -wy, 0}, {wx, -wy, 0});
	if (room > 5) for (double a : {-1.0, 1.0}) if (this->Put(piece::CAFE_SET, a * hx * .45, -a * hy * .5, 1.1, this->r.In(0, 6))) this->Over(piece::PARASOL, a * hx * .45, -a * hy * .5, 0, .8, paint);
}

/** What grows by itself at the edges. */
void Greener::Wild(int count)
{
	const bool hot = this->art.clime == Clime::Hot && this->art.dry;
	for (int i = 0; i < count; i++) {
		const double a = this->r.In(0, 2 * Pi), q = this->R * std::sqrt(this->r.In(.5, .95)), kind = this->r.Unit(), turn = this->r.In(0, 2 * Pi), size = this->r.In(.7, 1.15);
		const int which = hot ? (kind < .42 ? piece::DUNE_GRASS : kind < .62 ? piece::GORSE : kind < .78 ? piece::PEBBLES : kind < .88 ? piece::ROCKS : piece::CACTUS) : kind < .36 ? piece::FLOWERS : kind < .66 ? piece::BUSH : kind < .86 ? piece::FERN : piece::HAZEL;
		this->Put(which, q * std::cos(a), q * std::sin(a), which == piece::HAZEL ? 1 : .6, turn, which == piece::HAZEL || which == piece::ROCKS ? size * .6 : which == piece::CACTUS ? size * .5 : size, WHITE, .7);
	}
}

std::vector<Placement> Greener::Run()
{
	if (this->R < GREEN_LEAST) return {};
	constexpr uint32_t PAINTS[] = {0x8FB3C4, 0xC96F55, 0x7E9E6E, 0xE0B75A, 0xF3EBDD}, SHEDS[] = {0xC08D58, 0x8FB3C4, 0xA9BF9A, 0xC96F55, 0x7A5A41};
	const V3 paint = Rgb(PAINTS[this->r.Below(5)]);
	const double R = this->R;
	const bool hot = this->art.clime == Clime::Hot && this->art.dry, cold = this->art.clime == Clime::Cold;
	const int crossing = hot ? piece::MOSAIC : piece::PATIO;
	switch (this->what) {
		case Green::Tree:
			this->Shade(0, 0, 1.05);
			if (R > 3.2) this->Put(piece::BENCH, 1.6, 0, .8, 0, 1, paint);
			break;
		case Green::Flowers: { // A ring of flowers with a path to it, and benches that look at it.
			this->Put(piece::FLOWER_RING, 0, 0, 1, this->r.In(0, 6), std::min(1.5, R / 3.4));
			this->Path(1.3);
			for (double k : {-1.0, 1.0}) this->Put(piece::BENCH, 0, k * 2.3, .85, -k * Pi / 2, 1, paint);
			for (int i = 0; i < 4; i++) if (R > 5) { const double a = Pi / 4 + i * Pi / 2, q = R * .66; if (i % 2 || !this->Shade(q * std::cos(a), q * std::sin(a), .85)) this->Put(piece::BORDER, q * std::cos(a), q * std::sin(a), 1.4, a + Pi); }
			break;
		}
		case Green::Rest: { // A table in the shade.
			this->Put(crossing, 0, 0, 1.7);
			this->Over(piece::TABLE, 0, 0, this->r.In(-.3, .3), .85, Rgb(0xF4EFE2));
			this->Path(1.8);
			const int trees = R > 7 ? 3 : 2;
			const double from = this->r.In(1.4, 2.4);
			for (int i = 0; i < trees; i++) { const double a = from + i * 2 * Pi / 3; this->Shade(R * .62 * std::cos(a), R * .62 * std::sin(a)); this->Put(piece::BENCH, R * .5 * std::cos(a + 1), R * .5 * std::sin(a + 1), .85, a + 1 + Pi, 1, paint); }
			break;
		}
		case Green::Orchard: {
			const double step = 4.4;
			const int tree = hot ? piece::CITRUS : piece::APPLE;
			const int across = static_cast<int>(R / step);
			int count = 0;
			for (int i = -across; i <= across; i++) for (int k = -across; k <= across; k++) {
				if (count >= 9 || this->r.Chance(.16)) continue;
				count += this->Put(tree, i * step + this->r.Around(.3), k * step + this->r.Around(.3), 1.0, this->r.In(0, 6), this->r.In(.72, 1.02), WHITE, .7);
			}
			this->Put(piece::CRATES, step / 2, step / 2, .8, this->r.In(0, 6));
			this->Put(piece::BENCH, step / 2, -step / 2, .85, 0, 1, paint);
			if (this->art.year < 1970) for (int i = 0; i < 4; i++) this->Put(piece::HEN, this->r.Around(R * .7), this->r.Around(R * .7), .3, this->r.In(0, 6));
			break;
		}
		case Green::Play: {
			const double turn = this->r.Chance(.5) ? 1 : -1;
			this->Put(piece::SANDPIT, 0, 0, 1.9);
			this->Path(2.1);
			this->Put(piece::SWING, -R * .5, turn * R * .38, 2.1, .4 * turn);
			this->Put(piece::SLIDE, -R * .45, -turn * R * .42, 2.6, turn * .9, 1, WHITE);
			this->Put(piece::BENCH, 1.4, turn * 2.9, .85, -turn * Pi / 2, 1, paint);
			this->Put(piece::BENCH, 1.4, -turn * 2.9, .85, turn * Pi / 2, 1, paint);
			if (R > 8) { this->Put(piece::HOPSCOTCH, R * .4, turn * R * .55, 2.4); this->Put(piece::ROUND_BENCH, R * .4, -turn * R * .55, 1.4); if (this->used.back().half == 1.4) this->Over(PlantOf(piece::BIRCH, this->art.clime, this->art.dry), R * .4, -turn * R * .55, turn, .7); }
			this->Shade(-R * .85, 0, .9);
			break;
		}
		case Green::Allotment: { // Rows of beds in a low fence, each half with its own shed.
			const double hx = R * .68, hy = R * .68;
			this->Path(hx + .4);
			for (double x = hx - .9; x > -hx + 1; x -= 1.5) this->Put(piece::STONE_PATH, x, 0, .5, 0, 1, WHITE, .3);
			for (double side : {-1.0, 1.0}) {
				this->Put(piece::GARDEN_SHED, -hx + 1.7, side * (hy - 1.9), 1.7, 0, 1, Rgb(SHEDS[this->r.Below(5)]));
				if (R > 9) this->Put(this->r.Chance(.5) ? piece::GLASS_HOUSE : piece::APPLE, hx - 2.1, side * (hy - 2.1), 1.8, Pi / 2, .9);
				this->Put(piece::COMPOST, -hx + .9, side * 1.4, .6);
				for (double x = hx - 1.3; x > -hx + 3; x -= 2) for (double y = 2.4; y < hy - .7; y += 3.3) this->Put(this->r.Chance(.6) ? piece::VEGETABLES : piece::BEANS, x, side * y, .98, 0, .9, WHITE, .5);
			}
			const bool pickets = this->r.Chance(.5);
			this->Fence(hx, hy, hot ? piece::MUD_WALL : pickets ? piece::PICKETS : piece::HEDGE, hot ? Rgb(0xE6CB9C) : WHITE);
			break;
		}
		case Green::Washing: {
			const double lean = this->r.In(-.5, .5);
			for (double x : {-2.4, .2, 2.8}) this->Put(piece::LAUNDRY, x, this->r.Around(.4), 1.28, lean * .3);
			this->Put(piece::WATER_PUMP, R * .55, -R * .5, .9, 0, 1, Rgb(0x3E6B52));
			this->Put(piece::BENCH, 0, R * .62, .85, -Pi / 2, 1, paint);
			this->Shade(-R * .6, R * .5, .85);
			break;
		}
		case Green::Paddock: { // Somebody still keeps a cow, or two sheep, and some hens. What is listed of an animal is its body: PoseStock.
			const double h = R * .66;
			this->Put(piece::TROUGH, h - 1.4, h - 1.8, 1.1, 0);
			this->Put(piece::HAY, -h + 2.2, h - 2.2, 1.7, this->r.In(0, 6), .8);
			this->Put(piece::GARDEN_SHED, -h + 1.8, -h + 1.9, 1.7, 0, 1, Rgb(SHEDS[this->r.Below(5)]));
			if (!cold && R > 7) this->Put(piece::COW_LYING, h * .2, -h * .5, 1.2, this->r.In(0, 6));
			else for (double k : {-.45, .25}) this->Put(piece::SHEEP, h * k, -h * .4, .7, this->r.In(0, 6), .95);
			for (int i = 0; i < 6; i++) this->Put(piece::HEN, this->r.Around(h * .8), this->r.Around(h * .8), .3, this->r.In(0, 6));
			this->Fence(h, h, hot ? piece::MUD_WALL : piece::PICKETS, Rgb(hot ? 0xDDB88C : 0xB88B5C));
			break;
		}
		case Green::Pond: {
			const double size = std::min(1.0, (R - 2.6) / 7.4), wide = 7.4 * size;
			if (!this->Put(piece::POND, 0, 0, wide, this->r.In(-.4, .4), size, WHITE, .35)) { this->Put(piece::FLOWER_RING, 0, 0, 1, 0, 1.4, WHITE, .6); this->Shade(-R * .5, R * .4); this->Shade(-R * .3, -R * .5); break; }
			const double from = this->r.In(0, 1);
			for (int i = 0; i < 4; i++) { const double a = from + i * Pi / 2 + .5, q = wide + 1.1; if (i == 0) this->Put(piece::BENCH, q * std::cos(a), q * std::sin(a), .85, a + Pi, 1, paint); else if (i < 3) this->Over(PlantOf(piece::WILLOW, this->art.clime, this->art.dry), (R - 1) * std::cos(a), (R - 1) * std::sin(a), a, .55); }
			break;
		}
		case Green::Plaza: this->Plaza(hot ? piece::MOSAIC : piece::PATIO, paint); return std::move(this->out);
		case Green::Pump: { // Where the village fetches its water, and its news.
			this->Put(piece::WATER_PUMP, 0, 0, .8, this->r.In(-.4, .4), 1, Rgb(0x3E6B52));
			this->Path(.9);
			const double side = this->r.Chance(.5) ? 1 : -1;
			if (this->Put(piece::ROUND_BENCH, -R * .3, side * R * .5, 1.35)) this->Over(hot ? piece::PALM : cold ? piece::SPRUCE : this->art.clime == Clime::Toy ? piece::LOLLY : piece::BEECH, -R * .3, side * R * .5, this->r.In(0, 6), .72);
			this->Put(piece::NOTICE_BOARD, R * .55, -side * R * .4, .6);
			this->Put(piece::BENCH, -.4, -side * 2, .85, side * Pi / 2, 1, paint);
			for (double k : {-1.0, 1.0}) this->Put(piece::FLOWER_TUB, R * .72, k * .95, .4, this->r.In(0, 6));
			if (this->art.year < 1970) this->Put(piece::MILK_CANS, .9, side * 1.5, .55, side * .5);
			break;
		}
		case Green::Grove: { // A few trees that nobody planted in a row, with shrubs below them.
			const int count = 3 + static_cast<int>(R / 3);
			for (int i = 0; i < count; i++) { const double a = this->r.In(0, 2 * Pi), q = R * std::sqrt(this->r.In(0, .8)); this->Shade(q * std::cos(a), q * std::sin(a), this->r.In(.9, 1.5)); }
			this->Wild(3 + count / 2);
			break;
		}
		case Green::Goals: { // Two goals and a worn lawn between them.
			const double q = std::min(9.5, R - 2.4);
			for (double k : {-1.0, 1.0}) this->Put(piece::GOAL, 0, k * q, 2.2, k * Pi / 2, .8, WHITE, .6);
			this->used.push_back({0, 0, q - 2.6});
			for (double k : {-1.0, 1.0}) { this->Put(piece::BENCH, -R * .62, k * 1.4, .85, 0, 1, paint); this->Shade(-R * .72, k * R * .5); }
			this->Put(piece::BICYCLE, -R * .55, 3.4, .8, .4, .95, paint);
			break;
		}
		case Green::Music: {
			this->Put(piece::BANDSTAND, 0, 0, 4, 0, .85, WHITE, .5);
			this->Path(4.2);
			for (int i = 0; i < 6; i++) { const double a = (i + .5) * Pi / 3; if (i % 2) this->Shade((R - 1.6) * std::cos(a), (R - 1.6) * std::sin(a)); else this->Put(piece::BENCH, 5.6 * std::cos(a), 5.6 * std::sin(a), .85, a + Pi, 1, paint); }
			for (double a : {Pi / 2, -Pi / 2, Pi}) this->Put(piece::FLOWER_RING, 6.4 * std::cos(a), 6.4 * std::sin(a), 1, a);
			break;
		}
		default: { // A corner that nobody mows.
			const int trees = 1 + static_cast<int>(R / 5);
			for (int i = 0; i < trees; i++) { const double a = this->r.In(0, 2 * Pi), q = R * std::sqrt(this->r.In(0, .5)); this->Shade(q * std::cos(a), q * std::sin(a), 1.1); }
			this->Put(cold || this->r.Chance(.5) ? piece::STUMP : piece::ROCKS, this->r.Around(R * .5), this->r.Around(R * .5), .8, this->r.In(0, 6), .8);
			this->Put(piece::LOG, this->r.Around(R * .5), this->r.Around(R * .5), 1.8, this->r.In(0, 6), .8, WHITE, .3);
			this->Wild(static_cast<int>(R));
			break;
		}
	}
	this->Wild(2 + static_cast<int>(R * (this->art.city ? .3 : .5) * (hot ? 2 : 1))); // Sand is bare without it: there is no grass.
	return std::move(this->out);
}

} // namespace

Green GreenOf(const GreenArt &art)
{
	Random r(art.seed * 31 + 0x6EE4);
	struct Wish { Green what; double least, city, village; };
	const bool old = art.year < 1955, late = art.year >= 1900;
	const Wish ALL[] = {
		{Green::Tree, GREEN_LEAST, art.radius < 5 ? 3. : 0, art.radius < 5 ? 3. : 0}, {Green::Flowers, 3.4, 3, 1.5}, {Green::Rest, 4, 2.5, 1.5}, {Green::Orchard, 6, .3, 3},
		{Green::Play, 6.8, late ? 3. : 1, late ? 2.5 : 1}, {Green::Allotment, 6.5, .5, old ? 4. : 2.5}, {Green::Washing, 5, old ? .6 : .2, old ? 2. : .8},
		{Green::Paddock, 6, 0, old ? 1.8 : .5}, {Green::Pond, 7.5, 1.5, 1}, {Green::Goals, 9.5, late ? 1.5 : 0, late ? 1.5 : 0}, {Green::Music, 9.5, 1.6, .5}, {Green::Meadow, 4, 1.5, 2},
		{Green::Plaza, 4.4, 16, 0}, {Green::Pump, 4.2, 0, .5}, {Green::Grove, 5, 0, 0},
	};
	const auto want = [&](const Wish &w) {
		if (art.edge) switch (w.what) { case Green::Grove: return 8.; case Green::Tree: return art.radius < 5 ? 5. : 0.; case Green::Orchard: return 4.; case Green::Allotment: return old ? 2.5 : 1.5; case Green::Paddock: return old ? 2.5 : 1.; case Green::Pond: return .8; case Green::Meadow: return 1.5; default: return 0.; }
		if (w.what == Green::Plaza) return art.folk == Folk::Office && art.street < PLAZA_NEAR ? w.city : 0.;
		if (art.folk == Folk::Office) return w.city < 1.6 || w.what == Green::Play ? 0. : w.city;
		if (w.what == Green::Pump) return art.folk == Folk::Country ? w.village : 0.;
		return art.city ? w.city : w.village;
	};
	double sum = 0;
	for (const Wish &w : ALL) if (art.radius >= w.least) sum += want(w);
	double pick = r.Unit() * sum;
	for (const Wish &w : ALL) if (art.radius >= w.least && (pick -= want(w)) < 0) return w.what;
	return Green::Tree;
}

std::vector<Placement> BuildGreen(const GreenArt &art) { return Greener(art).Run(); }

std::vector<Placement> SampleGreens(Clime clime, int year)
{
	std::vector<Placement> out;
	for (int k = 0; k < 12; k++) {
		GreenArt a;
		a.clime = clime; a.year = year; a.radius = k < 3 ? 6 : 11;
		a.frame.o = {(k / 4 - 1) * -27., (k % 4 - 1.5) * 27., 0};
		for (a.seed = 1; a.seed < 4000; a.seed++) { a.city = a.seed % 2 != 0; if (GreenOf(a) == static_cast<Green>(k == 0 ? 11 : k)) break; }
		for (const Placement &p : BuildGreen(a)) if (IsStock(p.piece)) PoseStock(StockOf(p), 0, out); else out.push_back(p);
	}
	return out;
}

void Overgrow(std::vector<Placement> &out, const WallFoot &wall, double grass, double vines, uint64_t seed)
{
	Random r(seed ^ 0x6A55);
	const auto open = [&](double y, double half, double low, double high) { return std::none_of(wall.gaps.begin(), wall.gaps.end(), [&](const WallFoot::Gap &g) { return std::abs(g.y - y) < g.half + half && g.z0 < high && g.z1 > low; }); };
	/* A vine is 5.4 m high and 2.3 m wide, ivy 4.6 m and 1.3 m. Both start below the ground. */
	const double want = r.Unit(), size = r.In(.95, 1.35);
	for (int k = 0; k < 28; k++) {
		const double part = r.Around(1), side = r.Unit();
		const bool vine = k < 14;
		const double scale = std::min(size * (.65 + .35 * vines) * (1 - .035 * (k % 14)), (wall.high - .1) / (vine ? 5.4 : 4.6)), half = (vine ? 1.15 : .65) * scale, y = part * (wall.half - half - .1);
		if (want > vines * .6 || scale < .5 || wall.half < half + .1) continue;
		if (!open(y, half, 0, (vine ? 5.3 : 4.5) * scale)) continue;
		out.push_back({vine ? piece::VINE : piece::IVY, wall.at.Moved({0, y, std::min(0.0, wall.ground(y) + .3)}), scale, {1, 1, 1}, {1, side < .5 ? 1.0 : .9, 1}});
		break;
	}
	/* The foot of a wall stands out by 9 cm. */
	for (double y = -wall.half + .5; y < wall.half - .4; y += r.In(.8, 1.25)) {
		const double pick = r.Unit(), kind = r.Unit(), scale = r.In(.7, 1.15);
		if (pick < grass * .6 && open(y, .45 * scale, -9, .4)) out.push_back({kind < .28 ? piece::WALL_WEEDS : piece::WALL_GRASS, wall.at.Moved({.07, y, wall.ground(y)}), scale});
	}
}

V3 RoofTint(uint64_t town, uint64_t seed, bool slate)
{
	/* As clay, brown, dark red, weathered, sand, mossy and orange. The slates: blue, black, purple, green, pale and grey. */
	constexpr uint32_t TILES[] = {0xCF6240, 0x85553C, 0x963F33, 0xA0816A, 0xC99C6C, 0x85804F, 0xDB7A45}, SLATES[] = {0x5E7186, 0x474D57, 0x6E6278, 0x66786A, 0x929BA0, 0x7A7672};
	Random t(town * 977 + 5), r(seed ^ 0x700F);
	const int count = static_cast<int>(slate ? std::size(SLATES) : std::size(TILES)), first = town == 0 ? 0 : t.Below(count), second = town == 0 ? 1 : t.Below(count);
	const double pick = r.Unit();
	const int which = pick < .42 ? first : pick < .64 ? second : r.Below(count);
	const V3 want = Rgb(slate ? SLATES[which] : TILES[which]), has = Rgb(slate ? SLATES[0] : TILES[0]); // The piece already has the first.
	return V3{want.x / has.x, want.y / has.y, want.z / has.z} * r.In(.90, 1.10);
}

std::vector<Placement> SampleQuarter(bool rich, uint64_t seed, Clime clime, int year, bool dry)
{
	std::vector<Placement> out;
	Random r(seed);
	struct House { TownArt art; Lot lot; };
	std::vector<House> all;
	struct Kind { Town kind; double width, depth; };
	constexpr Kind KINDS[] = {{Town::GableHouse, 9, 11}, {Town::Cottage, 11, 9}, {Town::WingHouse, 12, 11}, {Town::Shop, 10, 10}, {Town::WorkersRow, 16, 9}, {Town::Merchant, 10, 12}, {Town::Villa, 12, 11}, {Town::GardenHouse, 13, 9}};
	/* Two streets, 58 m apart, with houses on both sides. */
	for (int row = 0; row < 3; row++) {
		double y = -22 + r.In(0, 3);
		for (int i = 0; y < 78; i++) {
			const Kind &k = KINDS[(i * 3 + row * 5 + i / 8) % 8];
			House h;
			const bool shop = YardUseOf(k.kind) == YardUse::Court;
			h.art.kind = k.kind; h.art.width = k.width; h.art.depth = k.depth;
			h.art.floors = 2; h.art.seed = r.Bits();
			h.art.front = shop ? .3 : r.In(2.4, 3.6);
			h.art.town = rich ? 6 : 0;
			h.art.yard = rich;
			h.art.varied = rich; h.art.clime = clime; h.art.dry = dry; h.art.year = year;
			const double away = 5.4 + h.art.front + k.depth / 2, middle = y + k.width / 2;
			/* Rows: the far side of the street, and two rows with their backs to each other. */
			h.art.frame.o = {row == 0 ? away : row == 1 ? -away : -54 + away, middle, 0};
			if (row != 1 && row != 2) h.art.frame = h.art.frame.Turned(Pi);
			if (row == 2) h.art.frame = h.art.frame.Turned(Pi);
			h.lot = LotOf(h.art);
			all.push_back(h);
			y += k.width + r.In(1.2, 3.4);
		}
	}
	std::vector<Lot> lots;
	for (const House &h : all) lots.push_back(h.lot);
	auto taken = [](double x, double) { return std::abs(x) < 5.4 || x < -48.6 || x > 32; };
	for (size_t i = 0; i < all.size(); i++) {
		const TownLook look = BuildTown(all[i].art);
		out.insert(out.end(), look.still.begin(), look.still.end());
		if (!rich) continue;
		std::vector<Lot> near = lots;
		near.erase(near.begin() + static_cast<long>(i));
		YardArt yard = YardOf(lots[i], near, taken);
		yard.seed = all[i].art.seed; yard.clime = clime; yard.dry = dry; yard.year = year;
		const std::vector<Placement> more = BuildYard(yard);
		out.insert(out.end(), more.begin(), more.end());
	}
	if (rich) for (double side : {-1.0, 1.0}) {
		PavementArt p;
		p.seed = seed;
		p.length = 100; p.clime = clime; p.year = year;
		p.along = [side](double s) { Frame f; f.o = {side * 3, -22 + s, 0}; return side < 0 ? f.Turned(Pi) : f; };
		const std::vector<Placement> more = BuildPavement(p);
		out.insert(out.end(), more.begin(), more.end());
	}
	return out;
}

std::vector<Placement> BuildCoach(const CoachArt &a)
{
	std::vector<Placement> out;
	Random r(a.seed * 3 + 41);
	const int look = a.clime == Clime::Cold ? 1 : a.clime == Clime::Hot ? (a.dry ? 2 : 3) : a.clime == Clime::Toy ? 4 : 0;
	const bool garage = a.year >= COACH_GARAGE;
	constexpr double LIFT = .03, MOST = .35; // The floor lies so much above what drives there, or as much more as the land does.
	const auto over = [&](V3 p) { return a.ground ? std::clamp(a.ground(p.x, p.y) - p.z + LIFT, LIFT, MOST) : LIFT; };
	double floor = LIFT;
	for (double x = -.2; x > -COACH_DEEP; x -= 1) for (double y : {-1.5, 0.0, 1.5}) floor = std::max(floor, over(a.door.At({x, y, 0})));
	const auto pick = [&](std::initializer_list<uint32_t> all) { return Rgb(all.begin()[r.Below(static_cast<int>(all.size()))]); };
	const V3 paint = look == 0 ? (garage ? pick({0xF1E9D8, 0xE7D3B0, 0xD8DDD2, 0xEBCFBD}) : pick({0xC4694A, 0xB45B42, 0xCF7F58})) : look == 1 ? pick({0x9E3B2E, 0xC58A4A, 0x6E4A33, 0x5F7A78}) : look == 2 ? pick({0xF1D9AC, 0xE3B987, 0xF4E8D2})
		: look == 3 ? pick({0x9FD0C2, 0xE8C26A, 0xE79A7C, 0xA9C98A}) : pick({0xF25C54, 0x4F9BE0, 0xFFD166, 0x6CC08B});
	out.push_back({(garage ? piece::GARAGE : piece::COACH_HOUSE) + look, a.door.Moved({0, 0, floor}), 1, paint, {1, 1, 1}});
	/* The way, in pieces of about a metre that follow the land. */
	const V3 to = a.door.o; const double length = Len(to - a.start);
	const int n = std::max(1, static_cast<int>(std::lround(length / 1.2)));
	const V3 gravel = look == 2 ? Rgb(0xD9B98A) : look == 3 ? Rgb(0xB5734A) : look == 4 ? Rgb(0xF2B8C6) : garage ? Rgb(0xB9B4AA) : Rgb(0xB49A78);
	V3 p = a.start; p.z += over(p);
	for (int i = 1; i <= n; i++) {
		V3 q = Mix(a.start, to, static_cast<double>(i) / n); q.z += i == n ? floor : over(q);
		Frame f = a.door; f.o = Mix(p, q, .5); f.x = Norm(p - q); f.z = Norm(Cross(f.x, f.y));
		out.push_back({piece::COACH_WAY, f, 1, gravel, {Len(p - q), 1, 1}});
		p = q;
	}
	return out;
}

} // namespace rv::art
