// Riverfold: the rules for gardens, courts and pavements. Runs in the game.
#include "rvart/yard.h"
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
	for (int i = 0; i < count;) {
		if (!free(i)) { i++; continue; }
		int n = 1;
		if (longer >= 0 && i + 4 <= count) {
			bool straight = true;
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
		fence.frame = frame.Moved({m.x, m.y, (h0 + h1) / 2}).Turned(yaw).Rolled(tilt);
		fence.tint = tint;
		fence.stretch.y = part / unit / std::cos(tilt) * (longer < 0 ? n : 1); // Only along it: else parts of other lengths would have other heights.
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
	if (this->art.clime == Clime::Hot) { constexpr uint32_t MUD[] = {0xF1E2C6, 0xE6CB9C, 0xDDB88C, 0xF4EDDF}; this->fence = piece::MUD_WALL; this->paint = Rgb(MUD[this->r.Below(4)]); }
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
	const double taste = this->r.Unit();
	const bool modern = this->art.year >= 1965 && this->r.Chance(.7);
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
		else if (kind < .65) this->Put(piece::APPLE, x, y, turn, this->r.In(.75, 1.05)); else if (kind < .85) this->Put(piece::BIRCH, x, y, turn, this->r.In(.42, .6)); else this->Put(piece::OAK, x, y, turn, this->r.In(.38, .5));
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
	if (this->Deep() > 6 && this->Find(.75, .5, .7, .7, x, y, .8)) { this->Put(piece::TREE_GRATE, x, y); this->Put(this->r.Chance(.5) ? piece::BIRCH : piece::OAK, x, y, this->r.In(0, 6), this->r.In(.5, .65)); if (this->Find(.6, .55, .5, .9, x, y)) this->Put(piece::BENCH, x, y, 0, 1, Rgb(0x8FB3C4)); }
	this->Plants(std::clamp(static_cast<int>(this->Wide() * this->Deep() / 24), 1, 4));
}

std::vector<Placement> Gardener::Run()
{
	if (this->art.use == YardUse::None || this->Deep() < 2.4 || this->Wide() < 3) return {};
	this->Bounds();
	if (this->art.clime == Clime::Hot) this->Oasis(); else if (this->art.use == YardUse::Court) this->Court(); else this->Garden();
	return std::move(this->out);
}

} // namespace

std::vector<Placement> BuildYard(const YardArt &art) { return Gardener(art).Run(); }

std::vector<Placement> BuildPavement(const PavementArt &art)
{
	std::vector<Placement> out;
	if (!art.along || art.length < 10) return out;
	Random street(art.seed ^ 0x57EE7), r(art.seed * 7 + static_cast<uint64_t>(std::lround(art.length * 100)));
	constexpr int TREES[] = {piece::OAK, piece::BIRCH, piece::POPLAR, piece::BEECH};
	constexpr double SIZE[] = {.62, .72, .62, .60};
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
	for (int i = 0; i <= count; i++) {
		const double s = from + i * step;
		/* A lamp every 20 to 25 m, and at least one on a short street. */
		if (i % 3 == std::min(1, count)) { if (art.lamps) put(piece::STREET_LAMP, s, .42, 0, 1); if (r.Chance(.35)) put(piece::LITTER, s + 1.1, .45, 0, 1, bin); continue; }
		if (i % 3 == 2 && r.Chance(.35)) { if (put(piece::PLANTER, s, .48, 0, .8)) continue; }
		if (!art.trees) continue;
		if (put(piece::TREE_GRATE, s, .50, 0, .62)) {
			put(tree, s, .50, r.In(0, 2 * Pi), grown * r.In(.9, 1.1));
			if (r.Chance(.22)) put(piece::BICYCLE, s + .1, .60, 0, .95, Rgb(std::initializer_list<uint32_t>{0xB23A34, 0x2E5C8A, 0x3E7A3B, 0xD98A2B}.begin()[r.Below(4)]));
		}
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

std::vector<Placement> SampleQuarter(bool rich, uint64_t seed, Clime clime, int year)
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
			h.art.varied = rich; h.art.clime = clime; h.art.year = year;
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
		yard.seed = all[i].art.seed; yard.clime = clime; yard.year = year;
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

} // namespace rv::art
