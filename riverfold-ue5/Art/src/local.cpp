// Riverfold: the rules for buildings that belong to their region. Runs in the game. What makes each region different is written down in Docs/look.md, "Buildings that belong to their region".
#include "rvart/local.h"
#include "rvart/adobe.h"
#include "rvart/airport.h"
#include "rvart/industry.h"
#include "rvart/safe.h"
#include <algorithm>
#include <array>

namespace rv::art {

namespace {

constexpr V3 WHITE{1, 1, 1};
enum class Use : uint8_t { Home, Shop, Flats, Office, Hall, Tower, Station, Plant, None };

Use UseOf(Town kind)
{
	switch (kind) {
		case Town::GableHouse: case Town::Cottage: case Town::WingHouse: case Town::Villa: case Town::GardenHouse: case Town::WorkersRow: case Town::Farmhouse: return Use::Home;
		case Town::Shop: case Town::Merchant: case Town::Inn: case Town::Workshop: case Town::Supermarket: return Use::Shop;
		case Town::TownFlats: case Town::ModernFlats: case Town::TerracedFlats: return Use::Flats;
		case Town::Offices: case Town::DepartmentStore: return Use::Office;
		case Town::TownHall: case Town::School: case Town::PostOffice: case Town::Museum: case Town::Theatre: case Town::Hospital: case Town::FireStation: case Town::MarketHall: return Use::Hall;
		case Town::GlassTower: return Use::Tower;
		default: return Use::None;
	}
}

/** The same wall without an opening. */
constexpr int ClosedOf(int p)
{
	if (p == piece::NORTH_BOARDS || p == piece::NORTH_PANE) return piece::NORTH_BOARDS;
	if (p >= piece::NORTH_GABLE) return p == piece::SUN_FINS ? piece::MODERN_WALL : p == piece::LOUVRES ? piece::HUT_BLANK : piece::ADOBE_BLANK;
	if (p == piece::ADOBE_GATE || (p >= piece::ADOBE_BLANK && p <= piece::ADOBE_SHOP)) return piece::ADOBE_BLANK;
	if (p >= piece::HUT_BLANK && p <= piece::HUT_DECK_OPEN) return piece::HUT_BLANK;
	if (p >= piece::BASE_BLANK && p <= piece::BASE_GATE) return piece::BASE_BLANK;
	if (p >= piece::CITY_WALL && p < piece::CITY_WALL + 12) return p - (p - piece::CITY_WALL) % 4;
	if (p >= piece::MODERN_BASE && p < piece::MODERN_WALL) return piece::MODERN_BASE;
	if (p >= piece::MODERN_WALL && p < piece::MODERN_CORNER) return piece::MODERN_WALL;
	return p == piece::LOG_WINDOW ? piece::LOG_BLANK : p == piece::WOOD_WINDOW ? piece::WOOD_BLANK : p;
}

/** Width and height for which a part of a wall was made. */
struct Native { double wide, high; };
constexpr Native NativeOf(int p)
{
	if (p >= piece::NORTH_GABLE) return p == piece::LOUVRES || p == piece::SUN_FINS ? Native{HUT_BAY, HUT_FLOOR} : Native{LOCAL_BAY, 3.1};
	if (p == piece::ADOBE_GATE || (p >= piece::ADOBE_BLANK && p <= piece::ADOBE_SHOP)) return {ADOBE_BAY, ADOBE_FLOOR};
	if (p >= piece::HUT_BLANK && p <= piece::HUT_DECK_OPEN) return {HUT_BAY, HUT_FLOOR};
	if (p >= piece::BASE_BLANK && p <= piece::BASE_GATE) return {CITY_BAY, CITY_BASE};
	if (p >= piece::MODERN_BASE && p < piece::MODERN_WALL) return {CITY_BAY, CITY_BASE};
	if (p >= piece::CITY_WALL && p < piece::CITY_WALL + 12) return {CITY_BAY, CITY_FLOOR};
	if (p >= piece::MODERN_WALL && p < piece::MODERN_CORNER) return {CITY_BAY, CITY_FLOOR};
	if (p == piece::GLASS_WALL) return {CITY_BAY, CITY_FLOOR};
	return {BAY_WIDE, STOREY};
}

V3 HallPaint(Clime clime, bool dry, uint64_t seed)
{
	constexpr uint32_t ALL[3][3] = {{0x6A4034, 0x8C6A4A, 0x5A504A}, {0xDDB48A, 0xE8CDA6, 0xCF9C70}, {0xB07A4A, 0x9A6840, 0xC08F5C}};
	return Rgb(ALL[clime == Clime::Cold ? 0 : dry ? 1 : 2][Random(seed ^ 0x10CA1).Below(3)]);
}

using Choose = SafeFunction<int(int side, int floor, int i, int count)>; ///< Which part of a wall, or -1 for none. Side 0 looks to the street.

struct Box {
	double x0, x1, y0, y1, z;
	int floors;
	double bay, high; ///< Of its floors.
	V3 tint;
	unsigned shut = 0; ///< A bit for each side without a wall.
	double edge = 0;   ///< Free at the corners: for round ones.
	double Top() const { return this->z + this->floors * this->high; }
};

class Local {
public:
	Local(const TownArt &art, Use use, double floor = 0) : art(art), use(use), floor(floor), r(art.seed ^ 0x10CA1), period(art.year < 1950 ? 0 : art.year < 1985 ? 1 : 2) {}
	TownLook out;
	V3 accent = Rgb(0x2F6B5E);

	void Run()
	{
		if (this->art.clime == Clime::Cold) this->North(); else if (this->art.dry) this->Desert(); else this->Forest();
		if (this->use == Use::Station) this->Signs(); else if (this->use != Use::Home && this->use != Use::Flats) this->Board();
	}

	/** A steep roof of dark steel with strips of glass, and its gables. */
	void Sheet(double x0, double x1, double y0, double y1, double z, double rise, bool glass, V3 paint)
	{
		constexpr double SPAN = 6.5, RISE = 1.35; // Of SHED_ROOF.
		const double run = x1 - x0 + .5;
		const int parts = std::max(1, static_cast<int>(std::lround(run / (1.4 * BAY_WIDE))));
		const Frame ridge = this->At({(x0 + x1) / 2, (y0 + y1) / 2, z - .07 * rise / RISE}, Pi / 2);
		for (int i = 0; i < parts; i++) this->Add(piece::SHED_ROOF, ridge.Moved({0, (i + .5 - parts / 2.0) * run / parts, 0}), Rgb(0x59616A), {(y1 - y0) / SPAN, run / parts / BAY_WIDE, rise / RISE});
		for (int side = 0; side < 2; side++) this->Add(glass ? piece::NORTH_GABLE_GLASS : piece::NORTH_GABLE, this->At({side ? x0 : x1, (y0 + y1) / 2, z}, side * Pi), paint, {1, (y1 - y0) / LOCAL_SPAN, rise / LOCAL_RISE});
	}

	/** Depots and hangars. */
	void Hall(const LocalHall &h, bool own = false)
	{
		const double x0 = -h.depth, y0 = -h.width / 2, y1 = h.width / 2, top = h.wall;
		const int n = std::max<int>(h.doors.size() > 1 ? static_cast<int>(h.doors.size()) : 1, static_cast<int>(std::lround(h.width / h.span))), floors = std::max(2, static_cast<int>(std::lround(top / 4.2)));
		const double each = h.width / n, step = top / floors, bay = std::max(3.0, top * .45);
		const bool cold = h.clime == Clime::Cold, dry = !cold && h.dry;
		const V3 tint = own ? V3{-1, -1, -1} : HallPaint(h.clime, h.dry, h.seed);
		const int plain = cold ? piece::NORTH_BOARDS : dry ? piece::ADOBE_BLANK : piece::HUT_BLANK, open = cold ? piece::NORTH_PANE : dry ? piece::CLAUSTRA : piece::LOUVRES;
		/* One sees the walls from inside when the doors are open. */
		const V3 inside = tint * .55;
		this->Cube(x0 + .05, x0 + .25, y0 + .05, y1 - .05, 0, top, inside); this->Cube(x0 + .05, -.1, y0 + .05, y0 + .25, 0, top, inside); this->Cube(x0 + .05, -.1, y1 - .25, y1 - .05, 0, top, inside);
		const V3 foot = Rgb(dry ? 0xD8C09A : 0xB8B2A8);
		this->Cube(x0 - .08, x0 + .2, y0 - .08, y1 + .08, -1, .5, foot); for (double y : {y0, y1}) this->Cube(x0, .05, y - .08, y + .08, -1, .5, foot);
		this->Walls({x0, 0, y0, y1, 0, floors, bay, step, tint, 1}, [&](int, int level, int i, int) { return level == floors - 1 && (!dry || i % 2) ? open : plain; });
		/* The front: closed parts between the doors, and a beam above them. */
		double from = y0;
		for (size_t i = 0; i <= h.doors.size(); i++) {
			const double to = i < h.doors.size() ? h.doors[i] - h.half : y1, w = to - from;
			this->Cube(-.25, .06, from, to, -1, .5, foot); this->Cube(-.3, -.06, from + .05, to - .05, 0, h.high, inside);
			for (int k = 0; k < 2; k++) this->Add(plain, this->At({0, (from + to) / 2, k * h.high / 2}), tint, {1, w / NativeOf(plain).wide, h.high / 2 / NativeOf(plain).high});
			if (i < h.doors.size()) from = h.doors[i] + h.half;
		}
		this->Cube(-.3, .1, y0 - .03, y1 + .03, h.high, top, cold ? Rgb(0xB98A5A) : tint);
		if (cold) for (int i = 0; i < n; i++) this->Sheet(x0, .05, y0 + i * each, y0 + (i + 1) * each, top, each * .82, i % 2 != 0 || n < 3, i % 2 != 0 || n < 3 ? Rgb(0xB98A5A) : tint);
		else if (dry) {
			this->Vaults(x0, .1, y0, y1, top, n, tint);
			for (double y : {y0, y1}) this->Cube(x0, .1, y - .2, y + .2, top, top + .35, tint);
			const double wide = std::min(2.0, .7 + h.width / 40);
			this->Catcher(x0 + 1.5 * wide, y1 - 1.5 * wide, top, tint, wide, wide * .9);
		} else this->Float(x0 - .9, 1.8, y0, y1, top, n, .8 + h.width * .014, false);
	}

	/** Terminals, a bay at a time. `end`: only the wall that closes it. */
	void Bay(const LocalBay &b, bool end = false)
	{
		constexpr double W = TERMINAL_BAY, y0 = -W / 2, y1 = W / 2;
		const bool cold = b.clime == Clime::Cold, dry = !cold && b.dry;
		constexpr V3 OWN{-1, -1, -1}; // Of the company in a large one, and the colour of the clay in the others.
		const V3 wood = Rgb(0xB98A5A), clay = b.large ? Rgb(0xF1DFC0) : OWN, pale = Rgb(0xF6EEDA), teak = Rgb(0xB07A4A);
		const double top = b.large ? 14 : 9.28, x0 = b.large ? -TERMINAL_DEEP : -21.15, x1 = b.large ? 0 : 1.15;
		if (b.large) {
			const double floor = (top - .7) / 3;
			const auto wall = [&](int side, int level, int i, int) { return dry && level > 0 && (side % 2 || i != 1) ? static_cast<int>(piece::CLAUSTRA) : !dry && !cold && level == 1 ? static_cast<int>(piece::LOUVRES) : static_cast<int>(piece::GLASS_WALL); };
			if (end) { this->Walls({x0, x1, -W, .08, .7, 3, W / 3, floor, dry ? clay : cold ? wood : teak, 13}, wall); this->Cube(x0, x1, -.2, .12, 4.7, 5.3, OWN); this->Cube(x0, x1, -.3, .1, -.5, .7, Rgb(0xE9DCC3)); for (double x : {x0, x1}) this->Cube(x - .12, x + .12, -.12, .12, .7, top, dry ? clay : cold ? wood : teak); return; }
			this->Cube(x0 - .1, x1 + .1, y0, y1, -.5, .7, Rgb(0xE9DCC3));
			this->Cube(x0 + .3, x1 - .3, y0, y1, .7, top, Rgb(0x2C4452));
			this->Walls({x0, x1, y0, y1, .7, 3, W / 3, floor, dry ? clay : cold ? wood : teak, 10}, wall);
			for (double x : {x0, x1}) { this->Cube(x - .12, x + .2, y0, y1, 4.7, 5.3, OWN); this->Add(piece::MODERN_BASE + 2, this->At({x, 0, .1}, x < x1 ? Pi : 0), OWN); }
		}
		if (cold) {
			this->Sheet(x0, x1, y0, y1, top, W * (b.large ? .8 : .62), true, wood);
			for (double x : {x0, x1}) for (double k : {-1.0, 1.0}) this->Cube(x - .35, x + .35, k > 0 ? y1 - .28 : y0, k > 0 ? y1 : y0 + .28, 0, top + .1, wood); // Posts of wood carry it.
		} else if (dry) {
			this->Vaults(x0, x1, y0, y1, top, b.large ? 1 : 2, clay);
			for (int side = 0; side < 2; side++) {
				const double x = side ? x0 + (b.large ? 0 : 1.15) : x1 - (b.large ? 0 : 1.15);
				for (int i = 0; i < 4 && !b.large; i++) if (i % 2 != side) this->Add(piece::CLAUSTRA, this->At({side ? x - .2 : x + .2, y0 + (i + .5) * W / 4, 5.1}, side * Pi), clay, {1, W / 4 / LOCAL_BAY, 2.75 / 3.1});
				if (side && b.porch) continue;
				for (int i = 0; i < 4; i++) this->Add(piece::ARCADE, this->At({x, y0 + (i + .5) * W / 4, 0}, side * Pi), clay, {1, W / 4 / LOCAL_BAY, b.large ? 1.35 : 1.2});
			}
		} else {
			this->Float(x0 - (b.large ? 2 : .6), x1 + (b.large ? 4 : 2.4), y0, y1, top, 1, (b.large ? 2.0 : 2.6) + (b.high ? .9 : 0), b.high);
			for (int i = 0; i < 4; i++) this->Add(piece::GREEN_EDGE, this->At({b.large ? .25 : 1.3, y0 + (i + .5) * W / 4, b.large ? 5.3 : 4.3}), pale, {1, W / 4 / HUT_BAY, 1});
			if (b.large) for (double x : {x0 - 1.2, x1 + 3}) this->Posts(x, y0 + .4, y1 - .4, 0, top + 1.9, 2, .42, teak);
		}
	}


private:
	const TownArt &art;
	const Use use;
	const double floor;  ///< Height of the lowest floor in `frame`.
	Random r;
	const int period;    ///< 0 until 1950, 1 until 1985, 2 after that.
	double door_y = 0; ///< Of the last door in a row of gables: where a porch belongs.
	double sign_x = 0, sign_z = 2.9, sign_y = 0; ///< Where the name is.

	void Add(int piece, const Frame &f, V3 tint = WHITE, V3 stretch = WHITE, double scale = 1) { this->out.still.push_back({piece, f, scale, tint, stretch}); }
	Frame At(V3 p, double yaw = 0) const { return this->art.frame.Moved(p).Turned(yaw); }
	double Land(double x, double y) const { return this->art.ground ? this->art.ground(x, y) : 0; }
	void Stand(int piece, double x, double y, double yaw = 0, double scale = 1, V3 tint = WHITE) { this->Add(piece, this->At({x, y, this->Land(x, y)}, yaw), tint, WHITE, scale); }
	template <size_t N> V3 Pick(const uint32_t (&all)[N]) { return Rgb(all[this->r.Below(static_cast<int>(N))]); }
	void Lamp(V3 at, double size = 7) { this->out.marks.push_back({Mark::Kind::Lamp, this->art.frame.At(at), size}); }
	double Down() const { return this->art.base + this->floor + .4; } ///< How far walls go below the lowest floor.

	void Cube(double x0, double x1, double y0, double y1, double z0, double z1, V3 tint) { this->Add(piece::PLAIN_BLOCK, this->At({(x0 + x1) / 2, (y0 + y1) / 2, z0}), tint, {x1 - x0, y1 - y0, z1 - z0}); }
	void Posts(double x, double y0, double y1, double z0, double z1, int n, double thick, V3 tint) { for (int i = 0; i <= n; i++) this->Add(piece::HUT_POST, this->At({x, y0 + (y1 - y0) * i / n, z0}), tint, {thick / .15, thick / .15, z1 - z0}); }

	/** Chance for a window. High buildings have them above each other, as built, and then they are fewer pieces. */
	bool Some(double chance, int side, int i) { return this->art.floors <= 3 ? this->r.Chance(chance) : Random(this->art.seed * 977 + side * 64 + i).Chance(chance); }

	/** Closed walls above each other are one, from `first` on. */
	void Stack(size_t first)
	{
		auto &all = this->out.still;
		for (size_t i = first; i < all.size(); i++) {
			if (all[i].piece != piece::ADOBE_BLANK && all[i].piece != piece::NORTH_BOARDS) continue;
			const double floor = all[i].stretch.z, high = NativeOf(all[i].piece).high;
			for (size_t k = i + 1; k < all.size() && all[i].stretch.z < 3.5 * floor;) {
				const bool above = all[k].piece == all[i].piece && std::abs(all[k].stretch.y - all[i].stretch.y) < 1e-3 && Len(all[k].frame.o - all[i].frame.At({0, 0, all[i].stretch.z * high})) < 1e-3;
				if (above) { all[i].stretch.z += all[k].stretch.z; all.erase(all.begin() + static_cast<std::ptrdiff_t>(k)); } else k++;
			}
		}
	}

	void Walls(const Box &b, const Choose &pick)
	{
		for (int side = 0; side < 4; side++) {
			if (b.shut >> side & 1) continue;
			const double yaw = side * Pi / 2, mx = (b.x0 + b.x1) / 2, my = (b.y0 + b.y1) / 2, length = (side % 2 ? b.x1 - b.x0 : b.y1 - b.y0) - 2 * b.edge;
			const V3 at = side == 0 ? V3{b.x1, my, b.z} : side == 1 ? V3{mx, b.y1, b.z} : side == 2 ? V3{b.x0, my, b.z} : V3{mx, b.y0, b.z};
			const Frame f = this->At(at, yaw);
			const bool against = (side == 1 && this->art.right && b.y1 > this->art.width / 2 - .25) || (side == 3 && this->art.left && b.y0 < .25 - this->art.width / 2); // A neighbour touches it.
			const int count = std::max(1, static_cast<int>(std::lround(length / b.bay)));
			const double w = length / count;
			const size_t first = this->out.still.size();
			for (int level = 0; level < b.floors; level++) {
				int last = -1;
				const bool hidden = against && b.z + level * b.high < (side == 1 ? this->art.right_high : this->art.left_high) - .3; // Above a lower neighbour there are windows.
				for (int i = 0; i < count; i++) {
					int asked = pick(side, level, i, count);
					if (b.z + level * b.high > this->floor + 2 && (asked == piece::WOOD_BLANK || asked == piece::WOOD_WINDOW)) asked = asked == piece::WOOD_BLANK ? piece::NORTH_BOARDS : piece::NORTH_PANE; // No stones up there.
					const int what = hidden && asked >= 0 ? ClosedOf(asked) : asked;
					/* Closed parts beside each other are one. */
					const bool plain = what == piece::ADOBE_BLANK || what == piece::HUT_BLANK;
					if (plain && what == last && this->out.still.back().stretch.y * NativeOf(what).wide < 2.5 * w) { Placement &p = this->out.still.back(); p.frame = p.frame.Moved({0, w / 2, 0}); p.stretch.y += w / NativeOf(what).wide; continue; }
					last = what;
					if (what < 0) continue;
					const Native n = NativeOf(what);
					this->Add(what, f.Moved({0, (i + .5) * w - length / 2, level * b.high}), what == piece::BASE_SHOP || what == piece::MODERN_BASE + 2 ? this->accent : b.tint, {1, w / n.wide, b.high / n.high});
					if (side == 0 && level == 0 && (what == piece::BASE_SHOP || what == piece::ADOBE_SHOP || what == piece::HUT_SHOP)) this->Lamp({b.x1 + 1, b.y0 + b.edge + (i + .5) * w, b.z + 2.6}, 6);
				}
			}
			this->Stack(first);
		}
	}

	/* ---- The cold: steep roofs with their gables to the street, wood above stone, galleries and porches. ---- */

	/** A roof of which both ends are gables: they look along x, or along y when `along`. */
	void Steep(double x0, double x1, double y0, double y1, double z, double rise, bool along, int cover, V3 tiles, int front, V3 paint, unsigned shut = 0)
	{
		const double span = along ? x1 - x0 : y1 - y0, run = (along ? y1 - y0 : x1 - x0) + .5;
		const Frame ridge = this->At({(x0 + x1) / 2, (y0 + y1) / 2, z}, along ? 0 : Pi / 2);
		const int parts = std::max(1, static_cast<int>(std::lround(run / (1.4 * BAY_WIDE)))); // Wider slates: a roof is thousands of triangles.
		for (int i = 0; i < parts; i++) this->Add(cover, ridge.Moved({0, (i + .5 - parts / 2.0) * run / parts, 0}), tiles, {span / SPAN_SMALL, run / parts / BAY_WIDE, rise / (SPAN_SMALL / 2 * WORKS_PITCH)});
		for (int side = along ? 1 : 0; side < 4; side += 2) if (!(shut >> side & 1)) {
			const V3 at[] = {{x1, (y0 + y1) / 2, z}, {(x0 + x1) / 2, y1, z}, {x0, (y0 + y1) / 2, z}, {(x0 + x1) / 2, y0, z}};
			this->Add(front, this->At(at[side], side * Pi / 2), paint, {1, span / LOCAL_SPAN, rise / LOCAL_RISE});
		}
	}
	/** Rubble under the walls. */
	void Plinth(double x0, double x1, double y0, double y1, double top)
	{
		const double down = top - this->floor + this->Down();
		for (int side = 0; side < 4; side++) {
			const double length = side % 2 ? x1 - x0 : y1 - y0;
			const V3 at[] = {{x1, (y0 + y1) / 2, top}, {(x0 + x1) / 2, y1, top}, {x0, (y0 + y1) / 2, top}, {(x0 + x1) / 2, y0, top}};
			const int n = std::max(1, static_cast<int>(std::lround(length / CITY_BAY)));
			for (int i = 0; i < n; i++) this->Add(piece::CITY_FOOT, this->At(at[side], side * Pi / 2).Moved({.06, (i + .5) * length / n - length / 2, 0}), Rgb(0xC9C4BC), {1, length / n / CITY_BAY, down / 2});
		}
	}

	struct Lodge {
		int walls = piece::LOG_BLANK;
		int cover = piece::SHINGLE_SMALL;
		int gable = piece::NORTH_GABLE;
		V3 paint, tiles;
		double steep = .78;  ///< Height of the roof for its width.
		int gables = 1;
		int stone = 0;       ///< Floors of stone below the wood.
		bool shop = false, door = true;
		unsigned galleries = 0; ///< A bit for each floor.
	};
	/** Walls with a row of gables to the street. Gives the height of the ridge. */
	double Row(const Lodge &l, double x0, double x1, double y0, double y1, double z, int floors, unsigned shut = 0)
	{
		const double high = 3.05;
		const bool late = this->period == 2;
		const int panes = this->r.Below(2);
		const auto upper = [&, late, panes](int side, int, int i, int count) { const bool side_wall = side % 2 != 0; return late ? (side_wall ? l.walls + (i % 3 == 1) : (i + panes) % 2 ? piece::MODERN_WALL + 2 : l.walls + 1) : l.walls + (this->Some(side_wall ? .45 : .85, side, i) && count > 0 ? 1 : 0); };
		this->Plinth(x0, x1, y0, y1, z);
		if (l.stone > 0) {
			Box b{x0, x1, y0, y1, z, l.stone, 3.1, high + .15, Rgb(0xCFC8BC), shut};
			this->Walls(b, [&](int side, int level, int i, int count) {
				if (level == 0 && side == 0 && i == count / 2) this->door_y = y0 + (i + .5) * (y1 - y0) / count;
				if (level == 0 && side == 0) return l.door && i == count / 2 ? static_cast<int>(piece::BASE_DOOR) : l.shop ? static_cast<int>(piece::BASE_SHOP) : piece::CITY_WALL + 2 * 4 + 1;
				return piece::CITY_WALL + 2 * 4 + (this->Some(side % 2 ? .4 : .9, side, i) ? 1 : 0);
			});
			z = b.Top();
		}
		const int rest = floors - l.stone;
		if (rest > 0) {
			this->Walls({x0, x1, y0, y1, z, rest, 2.9, high, l.paint, shut}, [&](int side, int level, int i, int count) {
				if (side == 0 && level == 0 && l.stone == 0) { if (i == count / 2) this->door_y = y0 + (i + .5) * (y1 - y0) / count; if (l.door && i == count / 2) return l.walls + 2; if (l.shop) return static_cast<int>(piece::BASE_SHOP); }
				return upper(side, level, i, count);
			});
			if (!late) for (double x : {x0, x1}) for (double y : {y0, y1}) this->Add(l.walls + 4, this->At({x, y, z}, x > x0 ? (y > y0 ? 0 : -Pi / 2) : y > y0 ? Pi / 2 : Pi), l.paint, {1, 1, rest * high / STOREY});
			z += rest * high;
		}
		const double each = (y1 - y0) / l.gables;
		for (int g = 0; g < l.gables; g++) {
			const double a = y0 + g * each;
			for (int level = 0; level < floors; level++) if (l.galleries >> level & 1) {
				const int n = std::max(1, static_cast<int>(each / 3.1));
				for (int i = 0; i < n; i++) this->Add(piece::NORTH_GALLERY, this->At({x1, a + each / 2 + (i + .5 - n / 2.0) * (each - .5) / n, z - (floors - level) * high}), WHITE, {1, (each - .5) / n / LOCAL_BAY, 1});
			}
			const bool glass = l.gable == piece::NORTH_GABLE_GLASS && (!late || this->r.Chance(.5)); // Of the late ones half are closed.
			this->Steep(x0, x1, a, a + each, z, each * l.steep, false, l.cover, l.tiles, l.gable == piece::NORTH_GABLE_GLASS && !glass ? static_cast<int>(piece::NORTH_GABLE) : l.gable, glass ? Rgb(0xB98A5A) : l.paint);
		}
		return z + each * l.steep;
	}
	void Chimney(double x, double y, double z) { this->Add(piece::CHIMNEY + this->r.Below(2), this->At({x, y, z}, Pi / 2), WHITE, {1, 1, 1.5}); this->out.marks.push_back({Mark::Kind::Smoke, this->art.frame.At({x, y, z + 3}), .25}); }
	/** A pointed roof on a slim tower. */
	void Spire(double x, double y, double wide, double z, int floors, const Lodge &l, double high)
	{
		const double h = wide / 2;
		this->Walls({x - h, x + h, y - h, y + h, z, floors, wide, 3.05, l.paint}, [&](int, int level, int, int) { return l.walls + (level == floors - 1 ? 1 : 0); });
		const double top = z + floors * 3.05;
		for (double a : {-h, h}) for (double b : {-h, h}) this->Add(l.walls + 4, this->At({x + a, y + b, z}, a > 0 ? (b > 0 ? 0 : -Pi / 2) : b > 0 ? Pi / 2 : Pi), l.paint, {1, 1, floors * 3.05 / STOREY});
		for (int side = 0; side < 4; side++) { const Frame f = this->At({x, y, top}, side * Pi / 2).Moved({h, 0, 0}); this->Add(piece::NORTH_GABLE, f, l.paint, {1, wide / LOCAL_SPAN, wide * .55 / LOCAL_RISE}); }
		this->Add(piece::NORTH_SPIRE, this->At({x, y, top + .1}), l.tiles * .8, {wide, wide, high});
	}

	void North()
	{
		constexpr uint32_t LOGS[] = {0xC08A55, 0xA06B40, 0x8A5A3A, 0xA83A2C, 0xB5482F, 0xD9A441}, PAINTS[] = {0xB5402E, 0xE0B04A, 0x5C86A0, 0x4F7F62, 0xE8DCC4}, TAR[] = {0x5A504A, 0xC29A6A, 0xA8A49A, 0x8C6A4A, 0x6A4034};
		constexpr uint32_t WOODEN[] = {0x8A7460, 0x746456, 0x9A8068}, SLATE[] = {0x6C7480, 0x5A626C, 0x7C7A78};
		const double w = this->art.width, d = this->art.depth, y0 = -w / 2 + (this->art.left ? 0 : .5), y1 = w / 2 - (this->art.right ? 0 : .5), wide = y1 - y0;
		const int floors = std::max(this->use == Use::Tower ? 5 : 1, this->art.floors);
		Lodge l;
		l.paint = this->period == 0 ? this->Pick(LOGS) : this->period == 1 ? this->Pick(PAINTS) : this->Pick(TAR);
		l.tiles = this->period == 0 ? this->Pick(WOODEN) * 1.5 : this->Pick(SLATE);
		if (this->period > 0) { l.walls = piece::WOOD_BLANK; l.cover = piece::WORKS_ROOF + static_cast<int>(Cover::Slate); }
		if (this->period == 2) { l.gable = piece::NORTH_GABLE_GLASS; l.tiles = Rgb(0x4A5058); l.steep = .95; }
		const double x0 = -d / 2 + .2;
		double x1 = d / 2;
		const auto fit = [&](double size) { return std::max(1, static_cast<int>(std::lround(wide / size))); };
		switch (this->use) {
			case Use::Home: {
				const bool open = this->art.front > 2.6;
				const double z = this->floor + (open ? .9 : .25);
				if (open) x1 -= 1.2;
				if (this->period == 1 && wide > 8) { // All roof, down to the ground.
					l.gable = piece::NORTH_GABLE_GLASS;
					const double m = std::min(wide, 9.5), a = this->r.Chance(.5) ? y0 : y1 - m;
					this->Plinth(x0, x1, a, a + m, z);
					this->Cube(x0, x1, a + .3, a + m - .3, z - .05, z + .05, Rgb(0xCFC8BC));
					this->Steep(x0, x1, a, a + m, z, m * .98, false, l.cover, l.tiles, l.gable, l.paint);
					this->Add(l.walls + 2, this->At({x1 + .14, a + m / 2, z}), l.paint, {1, .72, 2.9 / STOREY});
					for (int i = 0; i < 2; i++) this->Add(piece::NORTH_GALLERY, this->At({x1, a + m / 2 + (i - .5) * 2.1, z + 3.1}), l.paint, {1, .7, 1});
					this->Add(piece::HUT_STEPS, this->At({x1 + 1.2, a + m / 2, z + .02}), WHITE, {1, 1.5, 1.2});
					this->Cube(x1, x1 + 1.25, a + 1, a + m - 1, z - .12, z, Rgb(0xB08A62));
					this->Chimney((x0 + x1) / 2 - 1, a + m / 2 + .8, z + m * .98 - 1.4);
					return;
				}
				if (wide > 8.5) {
					/* A high part with its gable to the street, and a lower one beside it. */
					const double m = this->period == 2 ? wide * .5 : std::min(6.6, wide * .62), k = this->r.Chance(.5) ? 1 : -1, a = k > 0 ? y1 - m : y0;
					if (floors > 1) l.galleries = 2;
					if (this->period == 2) l.galleries = 0;
					l.door = this->period < 2;
					const double ridge = this->Row(l, x0, x1, a, a + m, z, floors), door = this->door_y;
					const double c0 = k > 0 ? y0 : y0 + m, c1 = k > 0 ? y1 - m : y1;
					Lodge low = l; low.galleries = 0; low.gables = 1; low.door = false;
					if (this->period == 2) this->Row(low, x0 - .0, x1 - 2.2, c0 + .2, c1, z, 1);
					else { this->Plinth(x0 + .6, x1 - 1, c0, c1, z); this->Walls({x0 + .6, x1 - 1, c0, c1, z, 1, 2.9, 3.05, l.paint, k > 0 ? 2u : 8u}, [&](int, int, int, int) { return l.walls + (this->r.Chance(.7) ? 1 : 0); }); this->Steep(x0 + .6, x1 - 1, c0, c1, z + 3.05, (x1 - x0 - 1.6) * .7, true, l.cover, l.tiles, l.gable, l.paint, k > 0 ? 2u : 8u); }
					if (this->period < 2) { this->Add(piece::NORTH_PORCH, this->At({x1, door, z})); this->Lamp({x1 + 1.7, door, z + 2.1}, 6); } else { this->Add(piece::MODERN_BASE + 2, this->At({x1 + .05, a + m / 2, z}), this->accent, {1, .6, .7}); this->Add(piece::HUT_STEPS, this->At({x1 + .1, a + m / 2, z}), WHITE, {1, 1.3, 1.1}); }
					this->Chimney((x0 + x1) / 2, a + m / 2 + .7, ridge - 1.5);
				} else {
					l.galleries = floors > 1 && this->period < 2 ? 1u << (floors - 1) : 0;
					l.stone = floors > 2 ? 1 : 0;
					const double ridge = this->Row(l, x0, x1 - (l.galleries ? 1.2 : 0), y0, y1, z, std::max(1, floors));
					this->Chimney((x0 + x1) / 2, .7, ridge - 1.5);
				}
				if (this->art.front > 3) { this->Stand(piece::SPRUCE, x1 + 2.6, y0 + .8, this->r.In(0, 6), .45); if (this->period == 0) this->Stand(piece::LOG_STACK, x0 + 1.6, y1 + .2, Pi / 2, .3); }
				break;
			}
			case Use::Shop: {
				l.shop = true;
				l.galleries = floors > 1 && this->period < 2 ? 1u << (floors - 1) : 0;
				l.door = wide > 4.4;
				l.gables = this->period == 2 && wide > 7 ? 2 : 1;
				if (this->period == 1) l.paint = this->Pick(PAINTS);
				const double ridge = this->Row(l, x0, x1 - (l.galleries ? 1.2 : 0), y0, y1, this->floor + .1, std::max(1, floors - (floors > 2 ? 1 : 0)), 0);
				this->Chimney(0, wide / l.gables / 2 - .7, ridge - 2.2);
				this->sign_x = x1 - (l.galleries ? 1.2 : 0); this->sign_z = this->floor + 2.95;
				break;
			}
			case Use::Flats: case Use::Office: {
				const bool office = this->use == Use::Office;
				const double z = this->floor + .1;
				l.gables = fit(this->period == 2 ? 5.2 : this->period == 0 ? 7.5 : 17);
				l.stone = this->period == 0 ? (office ? 2 : 1) : 1;
				l.shop = office;
				const int walls = std::max(l.stone + 1, floors - 1); // The highest floors are below the roof.
				const bool deep = this->period < 2;
				if (this->period == 0) l.galleries = office ? 1u << (walls - 1) : 3u << (walls - 2);
				if (this->period == 1) { l.galleries = ((1u << walls) - 1) & ~1u; l.steep = .62; l.gable = office ? piece::NORTH_GABLE_GLASS : piece::NORTH_GABLE; }
				const double front = x1 - (deep ? 1.2 : 0);
				double ridge = 0;
				if (this->period == 2) { // Each house of the row stands a bit before or behind the next one.
					const double each = wide / l.gables;
					Lodge one = l; one.gables = 1;
					for (int i = 0; i < l.gables; i++) { one.paint = this->Pick(TAR); ridge = this->Row(one, x0, front - (i % 2 ? 1.3 : 0), y0 + i * each + .04, y0 + (i + 1) * each - .04, z, walls + (i % 3 == 1 ? 1 : 0), 0); }
				} else ridge = this->Row(l, x0, front, y0, y1, z, walls, 0);
				if (office && this->period == 0) this->Spire(front - 1.2, y1 - 2.0, 4.2, z, walls + 1, l, 9);
				for (int i = 0; i < l.gables && this->period < 2; i++) this->Chimney(-1, y0 + (i + .5) * wide / l.gables + .8, ridge - 2.2);
				this->sign_x = front; this->sign_z = z + 3.0;
				break;
			}
			case Use::Hall: {
				/* Roofs above roofs, and a pointed tower. */
				const double z = this->floor + .9, mid = std::min(wide * .5, 11.0), front = x1 - 1.5;
				l.stone = this->period == 1 ? 0 : 1;
				if (this->period == 0) l.paint = this->Pick({0xA83A2C, 0x8A5A3A});
				if (this->period == 1) { // One great roof down to the ground.
					l.gable = piece::NORTH_GABLE_GLASS;
					this->Plinth(x0, front, -wide * .32, wide * .32, z);
					this->Cube(x0, front, -wide * .31, wide * .31, z - .05, z + .05, Rgb(0xCFC8BC));
					this->Steep(x0, front, -wide * .32, wide * .32, z, wide * .58, false, l.cover, l.tiles, l.gable, l.paint);
					for (double k : {-1.0, 1.0}) this->Add(l.walls + 2, this->At({front + .14, k * 1.1 + .6, z}), l.paint, {1, .76, 2.9 / STOREY});
					Lodge low = l; low.gable = piece::NORTH_GABLE; low.steep = .9; low.door = false;
					this->Row(low, x0 + 1, front - 2.5, y0, y0 + wide * .24, z, 1); this->Row(low, x0 + 1, front - 2.5, y1 - wide * .24, y1, z, 1);
					this->Spire(front - 1.2, y1 - 2.6, 2.6, z, 3, l, 8);
				} else if (this->period == 2) {
					const double each = wide / 3;
					l.door = false; l.stone = 0;
					for (int i = 0; i < 3; i++) { l.steep = i == 1 ? 1.3 : .95; this->Row(l, x0 + (i == 1 ? 0 : 1.5), front - (i == 1 ? 0 : 1.5), y0 + i * each + .05, y0 + (i + 1) * each - .05, z, i == 1 ? 3 : 2); }
					this->Add(piece::MODERN_BASE + 2, this->At({front + .06, 0, z}), this->accent, {1, 1, .76});
				} else {
					Lodge wing = l; wing.gables = 1; wing.door = false; wing.stone = 1;
					this->Plinth(x0 + 1, front - 1.5, y0, y1, z);
					this->Walls({x0 + 1, front - 1.5, y0, y1, z, 2, 2.9, 3.05, l.paint}, [&](int side, int level, int, int) { return (level == 0 ? piece::CITY_WALL + 2 * 4 : l.walls) + (this->r.Chance(side % 2 ? .5 : .9) ? 1 : 0); });
					this->Steep(x0 + 1, front - 1.5, y0, y1, z + 6.1, (front - x0 - 2.5) * .62, true, l.cover, l.tiles, l.gable, l.paint);
					l.galleries = 2;
					const double ridge = this->Row(l, x0, front, -mid / 2, mid / 2, z, 3), door = this->door_y;
					this->Spire(0, 0, 3.4, ridge - 3.2, 2, l, 9);
					this->Add(piece::NORTH_PORCH, this->At({front, door, z}), WHITE, {1, 1.25, 1.1});
				}
				this->sign_x = front; this->sign_z = z + (this->period == 0 ? 6.0 : 3.1); this->sign_y = 0;
				break;
			}
			case Use::Tower: {
				/* Slim houses that grew together, each with a steep roof of its own, and bands of wood. */
				const double z = this->floor;
				const int n = this->period == 2 ? 3 : 2;
				const double each = wide / n;
				for (int i = 0; i < n; i++) {
					const int f = std::max(4, floors - (i == (n == 3 ? 1 : 0) ? 0 : 3));
					const double front = x1 - (i % 2 ? 1.5 : 0);
					const V3 paint = this->period == 2 ? this->Pick(TAR) : this->Pick(PAINTS);
					Box b{x0, front, y0 + i * each + (i ? .05 : 0), y0 + (i + 1) * each, z, f, CITY_BAY, 3.2, this->period == 2 ? Rgb(0xB98A5A) : Rgb(0xE8DCC4)};
					this->Plinth(x0, front, b.y0, b.y1, z);
					this->Walls(b, [&](int side, int level, int k, int count) { return level == 0 && side == 0 ? (k == count / 2 ? static_cast<int>(piece::BASE_DOOR) : static_cast<int>(piece::BASE_SHOP)) : side % 2 ? (k % 2 ? piece::MODERN_WALL : piece::WOOD_BLANK) : k == 0 || k == count - 1 ? piece::WOOD_BLANK + 1 : piece::MODERN_WALL + 3; });
					this->Steep(x0, front, b.y0, b.y1, b.Top(), each * 1.15, false, l.cover, l.tiles, piece::NORTH_GABLE_GLASS, paint);
				}
				this->sign_x = x1; this->sign_z = z + 3;
				break;
			}
			case Use::Station: {
				const double z = this->floor;
				if (this->period == 0) {
					l.door = true;
					l.galleries = 2; l.stone = 1;
					const double ridge = this->Row(l, x0, 1.7, -4, 4, z, 2);
					Lodge low = l; low.galleries = 0; low.stone = 0; low.door = false;
					for (double s : {-1.0, 1.0}) { const double a = s > 0 ? 4.0 : -11.2, b = s > 0 ? 11.2 : -4.0; this->Plinth(x0 + .4, .9, a, b, z); this->Walls({x0 + .4, .9, a, b, z, 1, 2.9, 3.05, l.paint, s > 0 ? 8u : 2u}, [&](int side, int, int i, int) { return side == 0 && s < 0 && i == 1 ? l.walls + 2 : l.walls + (i % 2 ? 0 : 1); }); this->Steep(x0 + .4, .9, a, b, z + 3.05, 4.2, true, l.cover, l.tiles, l.gable, l.paint, s > 0 ? 8u : 2u); }
					this->Spire(-1.2, 9.4, 3.2, z, 3, l, 7);
					this->Chimney(-1.5, .9, ridge - 1.6);
					this->Add(piece::NORTH_PORCH, this->At({.9, -5.8, z}));
					this->sign_x = 1.7;
				} else {
					/* A row of sharp roofs, like the hills behind it. */
					l.gables = this->period == 1 ? 3 : 5; l.door = true; l.stone = 0;
					l.gable = piece::NORTH_GABLE_GLASS; l.steep = this->period == 1 ? .62 : 1.15;
					this->Row(l, x0, 2.6, -11.2, 11.2, z, 1);
					this->sign_x = 2.6;
				}
				this->sign_z = z + 2.95;
				break;
			}
			case Use::Plant: {
				const double z = this->floor;
				const int n = fit(this->period == 2 ? 9 : 8);
				l.gables = n; l.stone = this->period == 0 && floors > 1 ? 1 : 0; l.door = false; l.steep = this->period == 0 ? .75 : .85;
				if (this->period == 0) l.paint = this->Pick({0xA83A2C, 0x8A5A3A, 0xA06B40});
				const double ridge = this->Row(l, x0, x1, y0, y1, z, floors);
				for (int i = 0; i < n; i++) if (i % 2 == 0) this->Add(piece::MODERN_BASE + 4, this->At({x1 + .07, y0 + (i + .5) * wide / n, z}), this->accent, {1, 1.15, 1});
				for (int i = 0; i < n; i++) if (this->period == 0) { // A small raised roof on the ridge lets the steam out.
					const double y = y0 + (i + .5) * wide / n;
					this->Steep(-d * .22, d * .22, y - .8, y + .8, ridge - .9, 1.5, false, l.cover, l.tiles, piece::NORTH_GABLE, l.paint);
				}
				this->sign_x = x1; this->sign_z = z + floors * 3.05 - .2; this->sign_y = y0 + wide / n;
				break;
			}
			default: break;
		}
	}
	V3 Pick(std::initializer_list<uint32_t> all) { return Rgb(all.begin()[this->r.Below(static_cast<int>(all.size()))]); }

	/* ---- The desert: thick closed walls, arches with shade, vaults and domes, towers that catch the wind. ---- */

	enum class Lid { Flat, Vaults, None };
	/** A block of clay. */
	double Mud(double x0, double x1, double y0, double y1, double z, int floors, V3 tint, const Choose &pick, Lid lid = Lid::Flat, unsigned shut = 0, double vault = 4)
	{
		const double down = z - this->floor + this->Down(), top = z + floors * ADOBE_FLOOR;
		this->Walls({x0, x1, y0, y1, z, floors, ADOBE_BAY, ADOBE_FLOOR, tint, 0, ADOBE_ROUND}, pick);
		const bool ground = z < this->floor + .5;
		for (int side = 0; side < 4; side++) {
			const double yaw = side * Pi / 2, whole = side % 2 ? x1 - x0 : y1 - y0;
			const V3 at[] = {{x1, (y0 + y1) / 2, z}, {(x0 + x1) / 2, y1, z}, {x0, (y0 + y1) / 2, z}, {(x0 + x1) / 2, y0, z}};
			const Frame f = this->At(at[side], yaw);
			if (!(shut >> side & 1)) {
				if (ground) this->Add(piece::ADOBE_FOOT, f, tint, {1, (whole - 2 * ADOBE_ROUND) / ADOBE_BAY, down / 2});
				if (lid == Lid::Flat || (lid == Lid::Vaults && side % 2)) this->Add(piece::ADOBE_TOP, f.Moved({0, 0, top - z}), tint, {1, (whole - 2 * ADOBE_ROUND) / ADOBE_BAY, lid == Lid::Flat ? 1 : .35});
			}
			if (floors > 0) this->Add(piece::ADOBE_CORNER, f.Moved({0, whole / 2, ground ? -down : 0}), tint, {1, 1, (top - z + (ground ? down : 0)) / ADOBE_FLOOR});
			if (lid == Lid::Flat && this->period == 0) this->Add(piece::ADOBE_POST, f.Moved({0, whole / 2, top - z}), tint);
		}
		if (lid == Lid::Flat) { this->Add(piece::ADOBE_ROOF, this->At({(x0 + x1) / 2, (y0 + y1) / 2, top + .08}), tint, {(x1 - x0 - .3) / 4, (y1 - y0 - .3) / 4, 1}); return top; }
		if (lid == Lid::None) return top;
		const int n = std::max(1, static_cast<int>(std::lround((y1 - y0) / vault)));
		this->Vaults(x0, x1, y0, y1, top, n, tint);
		return top + 1.55 * (y1 - y0) / n / 4 * 1.12;
	}
	/** Shade along the street: arches before the wall at x. Gives the front of them. */
	double Shade(double x, double y0, double y1, double z, V3 tint, double bay = LOCAL_BAY)
	{
		const int n = std::max(1, static_cast<int>(std::lround((y1 - y0) / bay)));
		const double k = (y1 - y0) / n / LOCAL_BAY;
		for (int i = 0; i < n; i++) this->Add(piece::ARCADE, this->At({x, y0 + (i + .5) * (y1 - y0) / n, z}), tint, {1, k, 1});
		return x + LOCAL_SHADE;
	}
	/** Round roofs beside each other, along x. */
	void Vaults(double x0, double x1, double y0, double y1, double z, int n, V3 tint)
	{
		const double each = (y1 - y0) / n, rise = 1.55 * each / 4 * 1.12;
		for (int i = 0; i < n; i++) {
			const double y = y0 + (i + .5) * each;
			this->Add(piece::VAULT, this->At({(x0 + x1) / 2, y, z}, Pi / 2), tint, {each / 4, (x1 - x0 - .1) / 4, rise / 1.55});
			for (double k : {1.0, -1.0}) this->Add(piece::VAULT_END, this->At({k > 0 ? x1 + .01 : x0 - .01, y, z}, k > 0 ? 0 : Pi), tint, {1, each / 4, rise / 1.55});
		}
	}
	void Catcher(double x, double y, double z, V3 tint, double wide = 1, double high = 1) { this->Add(piece::WIND_TOWER, this->At({x, y, z}), tint, {wide, wide, high}); }
	void Dome(double x, double y, double z, double wide, V3 tint) { this->Add(piece::ADOBE_DOME, this->At({x, y, z + .1}), tint, WHITE, wide / 3.3); }

	void Desert()
	{
		constexpr uint32_t OLD[] = {0xF1DFC0, 0xE6CBA0, 0xDDB78C, 0xF4EAD6, 0xE3BE9C}, NEW[] = {0xFBF2DE, 0xF7E6C8, 0xF6DCC0, 0xEFE6CC}, CLAY[] = {0xCF9C70, 0xDDB48A, 0xC48A62, 0xE8CDA6}, CLOTHS[] = {0xC9583C, 0x2F7F8A, 0xE0A63A}, CAPS[] = {0x4F9AA8, 0xF4EBD6, 0x3E8E7A};
		const double w = this->art.width, d = this->art.depth, y0 = -w / 2 + (this->art.left ? 0 : .3), y1 = w / 2 - (this->art.right ? 0 : .3), wide = y1 - y0, x0 = -d / 2, x1 = d / 2, z = this->floor;
		const int floors = std::max(this->use == Use::Tower ? 5 : 1, this->art.floors);
		const V3 wall = this->period == 0 ? this->Pick(OLD) : this->period == 1 ? this->Pick(NEW) : this->Pick(CLAY), cloth = this->Pick(CLOTHS), cap = this->Pick(CAPS);
		const V3 other = this->period == 2 ? this->Pick(CLAY) * 1.12 : wall;
		const int deep = this->period == 0 ? piece::ADOBE_SCREEN : this->period == 1 ? piece::SUN_GRID : piece::CLAUSTRA;
		/* Few openings, and most of them high up. */
		const auto shy = [&](int side, int level, int i, int count) { return side == 0 && level == 0 && i == count / 2 ? static_cast<int>(piece::ADOBE_DOOR) : side == 0 && level > 0 && this->Some(.6, side, i) ? deep : this->Some(side == 0 ? .25 : .2, side + 4, i) ? static_cast<int>(piece::ADOBE_WINDOW) : static_cast<int>(piece::ADOBE_BLANK); };
		const auto open = [&](int side, int level, int i, int count) { return side == 0 ? (level == 0 ? (i == count / 2 ? static_cast<int>(piece::ADOBE_DOOR) : static_cast<int>(piece::ADOBE_SHOP)) : deep) : side == 2 ? (i % 2 ? static_cast<int>(piece::ADOBE_WINDOW) : static_cast<int>(piece::ADOBE_BLANK)) : this->Some(.3, side, i) ? static_cast<int>(piece::ADOBE_WINDOW) : static_cast<int>(piece::ADOBE_BLANK); };
		const auto upper = [&](int side, int, int i, int) { return side == 0 ? (this->period == 0 && i % 3 == 1 ? static_cast<int>(piece::ADOBE_BLANK) : deep) : side % 2 && this->period > 0 && i % 2 ? deep : this->Some(.35, side, i) ? static_cast<int>(piece::ADOBE_WINDOW) : static_cast<int>(piece::ADOBE_BLANK); };
		const auto blind = [](int, int, int, int) { return static_cast<int>(piece::ADOBE_BLANK); };
		switch (this->use) {
			case Use::Home: {
				if (wide > 8.5) {
					if (this->period == 1) {
						double top = z;
						if (floors > 1) top = this->Mud(x0, x1 - LOCAL_SHADE, y0, y1, z, floors - 1, wall, shy, Lid::None, 0);
						else { this->Mud(x0, x1 - LOCAL_SHADE, y0, y1, z, 1, wall, [&](int side, int, int i, int count) { return side == 0 ? (i == count / 2 ? static_cast<int>(piece::ADOBE_DOOR) : deep) : static_cast<int>(piece::ADOBE_BLANK); }, Lid::Vaults, 0, 3.6); this->Shade(x1 - LOCAL_SHADE, y0, y1, z, wall, 3.6); break; }
						this->Shade(x1 - LOCAL_SHADE, y0, y1, z, wall, 3.6);
						this->Mud(x0, x1, y0, y1, top, 1, wall, upper, Lid::Vaults, 0, 3.6);
						break;
					}
					/* Closed to the street, around a court with a tree. */
					const double back = x0 + d * .55, k = this->r.Chance(.5) ? 1 : -1, side = std::min(4.4, wide * .42), s0 = k > 0 ? y1 - side : y0;
					const double top = this->Mud(x0, back, y0, y1, z, floors, wall, shy);
					const double low = this->Mud(back - .2, x1, s0, s0 + side, z, this->period == 2 ? std::max(1, floors) : 1, other, this->period == 2 ? Choose(upper) : Choose(shy), Lid::Flat, 4);
					const double c0 = k > 0 ? y0 : s0 + side, c1 = k > 0 ? s0 : y1;
					this->Walls({x1 - .5, x1, c0, c1, z, 1, 2.9, 2.5, wall}, [&](int s, int, int i, int count) { return s % 2 ? -1 : s == 0 && i == count / 2 ? static_cast<int>(piece::ADOBE_DOOR) : static_cast<int>(piece::ADOBE_BLANK); });
					this->Cube(x1 - .5, x1, c0, c1, z + 2.45, z + 2.6, wall);
					this->Add(piece::ADOBE_FOOT, this->At({x1, (c0 + c1) / 2, z}), wall, {1, (c1 - c0) / 3, this->Down() / 2});
					this->Stand(piece::PALM, (back + x1) / 2, (c0 + c1) / 2, this->r.In(0, 6), .75);
					this->Catcher(x0 + 1.7, k > 0 ? y0 + 1.8 : y1 - 1.8, top, wall, .8, .75);
					if (this->period == 0) this->Dome((back + x1) / 2, s0 + side / 2, low, std::min(side, x1 - back) * .8, wall);
				} else {
					/* A high narrow house against its neighbours, with a terrace on the roof. */
					const double top = this->Mud(x0, x1, y0, y1, z, floors, wall, this->period == 1 ? Choose([&](int side, int level, int i, int count) { return side == 0 && level == 0 && i == count / 2 ? static_cast<int>(piece::ADOBE_DOOR) : upper(side, level, i, count); }) : Choose(shy), this->period == 1 ? Lid::Vaults : Lid::Flat, 0, 3.3);
					if (this->period != 1) { this->Mud(x0, x0 + d * .5, y0, y1, top, 1, other, blind, Lid::Flat, 0); this->Catcher(x0 + 1.6, this->r.Chance(.5) ? y0 + 1.5 : y1 - 1.5, top + ADOBE_FLOOR, wall, .8, .7); this->Add(piece::SHADE_SEAT, this->At({x1 - 2.2, 0, top + .13}), cloth, WHITE, .8); }
				}
				if (this->art.front > 3) this->Stand(this->r.Chance(.5) ? piece::CACTUS : piece::PALM, x1 + 2, y0 + 1.2, this->r.In(0, 6), .6);
				break;
			}
			case Use::Shop: {
				const double front = x1 - LOCAL_SHADE;
				this->Mud(x0, front, y0, y1, z, 1, wall, open, Lid::None, 0);
				this->Shade(front, y0, y1, z, wall);
				if (floors == 1) this->Mud(x0, front, y0, y1, z + ADOBE_FLOOR, 0, wall, blind, Lid::Vaults, 0, 3.4);
				else {
					const double top = this->Mud(x0, x1, y0, y1, z + ADOBE_FLOOR, floors - 1 - (this->period == 0 && floors > 2 ? 1 : 0), wall, upper, this->period == 1 ? Lid::Vaults : Lid::Flat, 0, 3.4);
					if (this->period == 0 && floors > 2) { const double t = this->Mud(x0, x0 + d * .55, y0, y1, top, 1, wall, shy, Lid::Flat, 0); this->Catcher(x0 + 1.7, y1 - 1.9, t, wall, .8, .8); }
					else if (this->period != 1) this->Add(piece::SHADE_SEAT, this->At({0, 0, top + .13}), cloth);
				}
				this->sign_x = x1 + .02; this->sign_z = z + 2.95;
				break;
			}
			case Use::Flats: case Use::Office: {
				const bool office = this->use == Use::Office;
				const double front = x1 - LOCAL_SHADE;
				this->Mud(x0, front, y0, y1, z, 1, wall, open, Lid::None, 0);
				this->Shade(front, y0, y1, z, wall, office ? 3.6 : 3);
				const double low = z + ADOBE_FLOOR;
				if (this->period == 0) {
					/* Each floor is smaller than the one below it. */
					const int body = std::max(1, floors - 2);
					const double top = this->Mud(x0, x1, y0, y1, low, body, wall, upper, Lid::Flat, 0);
					const double k = this->r.Chance(.5) ? 1 : -1, part = wide * .62, a = k > 0 ? y1 - part : y0;
					const double high = this->Mud(x0, x1 - 3.4, a, a + part, top, 1, wall, upper);
					this->Catcher(x0 + 2, k > 0 ? y0 + 2 : y1 - 2, top, wall, 1, 1.05);
					this->Catcher(x0 + 2, k > 0 ? y1 - 2 : y0 + 2, high, wall, .9, .8);
					if (office) this->Dome((x0 + x1 - 3.4) / 2, a + part / 2, high, 5, cap); else this->Add(piece::SHADE_SEAT, this->At({x1 - 2, a + part / 2, top + .13}), cloth);
				} else if (this->period == 1) {
					this->Mud(x0, x1, y0, y1, low, std::max(1, floors - 1), wall, [&](int side, int, int i, int count) { return side % 2 == 0 || (i > 0 && i < count - 1) ? deep : static_cast<int>(piece::ADOBE_BLANK); }, Lid::Vaults, 0, office ? 6 : 4);
				} else {
					const double cut = y0 + wide * (office ? .58 : .5);
					const double a = this->Mud(x0, x1, y0, cut - .5, low, std::max(1, floors - 2), wall, upper), b = this->Mud(x0, x1 - 1.2, cut + .5, y1, low, std::max(1, floors - 1), other, upper);
					this->Cube(x0 + 1, x1 - 2.5, cut - .6, cut + .6, low, a - 1.5, wall * .8);
					for (int i = 0; i < 2; i++) this->Add(piece::SHADE_SEAT, this->At({x1 - 3.5 - i * 4, (y0 + cut) / 2, a + .13}), cloth);
					this->Catcher(x0 + 2.2, y1 - 2.2, b, other, 1.1, 1);
				}
				this->sign_x = x1 + .02; this->sign_z = z + 2.95;
				break;
			}
			case Use::Hall: {
				const double front = x1 - LOCAL_SHADE, half = std::min(5.5, wide * .24);
				const int body = std::max(1, floors - 1);
				if (this->period == 1) {
					this->Mud(x0, front, y0, y1, z, body, wall, [&](int side, int level, int i, int count) { return level == 0 && side == 0 && i == count / 2 ? static_cast<int>(piece::ADOBE_GATE) : side % 2 == 0 ? deep : static_cast<int>(piece::ADOBE_BLANK); }, Lid::Vaults, 0, 5.5);
					this->Shade(front, y0, y1, z, wall, 4);
					this->Catcher(front - 2, y1 - 2, z + body * ADOBE_FLOOR, wall, 1.1, 1.9);
				} else {
					const double top = this->Mud(x0, front, y0, y1, z, body, wall, [&](int side, int level, int i, int) { return side == 0 && level == 0 ? (i % 2 ? static_cast<int>(piece::ADOBE_WINDOW) : static_cast<int>(piece::ADOBE_BLANK)) : upper(side, level, i, 0); });
					this->Shade(front, y0, -half, z, wall); this->Shade(front, half, y1, z, wall);
					const double high = this->Mud(std::max(front - 7, x0 + .5), x1 + .3, -half, half, z, body + 1, other, [&](int side, int level, int i, int count) { return side == 0 && level == 0 ? (i == count / 2 ? static_cast<int>(piece::ADOBE_GATE) : static_cast<int>(piece::ADOBE_BLANK)) : side == 0 && level == 1 ? deep : static_cast<int>(piece::ADOBE_BLANK); });
					if (this->period == 0) { this->Dome(front - 2.2, 0, high, half * 1.5, cap); for (double k : {-1.0, 1.0}) this->Catcher(x0 + 2.2, k > 0 ? y1 - 2.2 : y0 + 2.2, top, wall, 1, 1); }
					else { this->Catcher(front - 4, 0, high, other, 1.7, 1.2); for (double k : {-1.0, 1.0}) this->Add(piece::SHADE_SEAT, this->At({0, k * wide * .36, top + .13}), cloth, WHITE, 1.2); }
				}
				for (double k : {-1.0, 1.0}) if (this->art.front > 2) this->Stand(piece::PALM, x1 + 1.6, k * (half + 2), this->r.In(0, 6), .85);
				this->sign_x = x1 + (this->period == 1 ? .02 : .32); this->sign_z = z + 3.4;
				break;
			}
			case Use::Tower: {
				const double front = x1 - LOCAL_SHADE, low = z + ADOBE_FLOOR;
				this->Mud(x0, front, y0, y1, z, 1, wall, open, Lid::None);
				this->Shade(front, y0, y1, z, wall, 3.6);
				const auto sun = [&](int side, int, int i, int count) { return i == 0 || i == count - 1 ? static_cast<int>(piece::ADOBE_BLANK) : side == 3 && this->period == 2 ? static_cast<int>(piece::ADOBE_BLANK) : deep; };
				if (this->period == 1) { this->Mud(x0, x1, y0, y1, low, floors - 1, wall, sun, Lid::Vaults, 0, 5); }
				else {
					/* Blocks that step back, and heads that catch the wind. */
					const double step = std::min({3.0, wide * .17, d * .22});
					const int a = (floors - 1) / 3, b = (floors - 1) / 3, c = floors - 1 - a - b;
					const double t1 = this->Mud(x0, x1, y0, y1, low, a, wall, sun), t2 = this->Mud(x0, x1 - step, y0 + step, y1, t1, b, other, sun), t3 = this->Mud(x0, x1 - 2 * step, y0 + 2 * step, y1, t2, c, wall, sun);
					this->Catcher((x0 + x1) / 2 - step, (y0 + y1) / 2 + step, t3, other, 2.2, 1.3);
					this->Stand(piece::PALM, x1 + .8, y0 + 1, 0, .8);
					this->Add(piece::SHADE_SEAT, this->At({x1 - 1.6, (y0 + y1) / 2, t1 + .13}), cloth);
				}
				this->sign_x = x1 + .02; this->sign_z = z + 2.95;
				break;
			}
			case Use::Station: {
				const double front = .1;
				const auto hall = [&](int side, int level, int i, int count) { return side % 2 == 0 && level == 0 ? (i == count / 2 ? static_cast<int>(piece::ADOBE_GATE) : i % 2 ? static_cast<int>(piece::ADOBE_WINDOW) : static_cast<int>(piece::ADOBE_BLANK)) : side % 2 == 0 && level > 0 ? deep : static_cast<int>(piece::ADOBE_BLANK); };
				if (this->period == 1) { this->Mud(x0, front, -11.2, 11.2, z, 1, wall, [&](int side, int, int i, int count) { return side % 2 ? static_cast<int>(piece::ADOBE_BLANK) : i == count / 2 ? static_cast<int>(piece::ADOBE_GATE) : deep; }, Lid::Vaults, 0, 4.5); this->Shade(front, -11.2, 11.2, z, wall, 4.5); this->Catcher(-2, 9.6, z + 3.1, wall, 1, 1.35); }
				else {
					this->Mud(x0, front, -11.2, 11.2, z, 1, wall, hall, this->period == 0 ? Lid::Vaults : Lid::Flat, 0, 3.7);
					this->Shade(front, -11.2, -3.6, z, wall); this->Shade(front, 3.6, 11.2, z, wall);
					const double top = this->Mud(x0 - .05, 2.9, -3.6, 3.6, z, 2, other, hall);
					if (this->period == 0) this->Dome((x0 + 2.9) / 2, 0, top, 5.2, cap); else this->Catcher((x0 + 2.9) / 2, 0, top, other, 1.7, 1.1);
					if (this->period == 0) this->Catcher(-2.2, 9.5, z + 3.1, wall, .95, 1.1);
				}
				this->sign_x = 2.9; this->sign_z = z + 3.35;
				break;
			}
			case Use::Plant: {
				/* Long vaults side by side, with shade before the gates. */
				const double front = x1 - (d > 9 ? LOCAL_SHADE : 0);
				const int n = std::max(1, static_cast<int>(std::lround(wide / 7)));
				const double top = this->Mud(x0, front, y0, y1, z, floors, wall, [&](int side, int level, int i, int) { return side == 0 && level == 0 ? (i % 3 == 1 ? static_cast<int>(piece::ADOBE_GATE) : static_cast<int>(piece::ADOBE_BLANK)) : level == floors - 1 && i % 2 && floors > 1 ? deep : static_cast<int>(piece::ADOBE_BLANK); }, this->period == 2 ? Lid::Flat : Lid::Vaults, 0, 7);
				if (front < x1) this->Shade(front, y0, y1, z, wall, 4);
				const double roof = z + floors * ADOBE_FLOOR;
				if (this->period == 2) for (int i = 0; i < n; i++) for (int k = 0; k < 2; k++) this->Catcher(x0 + d * (.25 + .35 * k), y0 + (i + .5) * wide / n, roof, other, 1.1, .7);
				else if (this->period == 0) for (int i = 0; i <= n; i += 2) this->Catcher(x0 + 2, std::clamp(y0 + i * wide / n, y0 + 1.6, y1 - 1.6), roof, wall, 1, .95);
				(void)top;
				this->sign_x = x1 + .02; this->sign_z = z + 2.95; this->sign_y = y0 + wide * .3;
				break;
			}
			default: break;
		}
	}

	/* ---- The rainforest: open houses on posts, galleries around them, and wide roofs above each other. ---- */

	/** Hipped roof over a plan, with eaves. */
	double Hat(double x0, double x1, double y0, double y1, double z, double over, double high, bool tin, V3 tint, double left = -1, double right = -1)
	{
		const double a = y0 - (left < 0 ? over : left), b = y1 + (right < 0 ? over : right), dx = x1 - x0 + 2 * over, dy = b - a;
		const bool turned = dx > dy;
		this->Add(tin ? piece::HUT_TIN : piece::HUT_THATCH, this->At({(x0 + x1) / 2, (a + b) / 2, z - .02}, turned ? Pi / 2 : 0), tint, {(turned ? dy : dx) / 8, (turned ? dx : dy) / 8, high / (tin ? 2.6 : 3.0)});
		return z + high;
	}
	/** Two roofs above each other: warm air leaves between them. */
	double Hats(double x0, double x1, double y0, double y1, double z, double over, bool tin, V3 tint, double left = -1, double right = -1)
	{
		const double small = std::min(x1 - x0, y1 - y0), high = std::max(1.3, small * .30), in = small * .27;
		this->Hat(x0, x1, y0, y1, z, over, high, tin, tint, left, right);
		const double a0 = x0 + in, a1 = x1 - in, b0 = y0 + in, b1 = y1 - in, up = z + high * .52;
		if (a1 - a0 < 1 || b1 - b0 < 1) return z + high;
		this->Cube(a0, a1, b0, b1, z + .3, up + .75, Rgb(0x3A2E26));
		for (double x : {a0, a1}) this->Posts(x, b0, b1, up, up + .8, std::max(2, static_cast<int>((b1 - b0) / 1.3)), .14, Rgb(0xF4EEDF));
		for (double y : {b0, b1}) for (int i = 1, n = std::max(2, static_cast<int>((a1 - a0) / 1.3)); i < n; i++) this->Posts(a0 + (a1 - a0) * i / n, y, y, up, up + .8, 1, .14, Rgb(0xF4EEDF));
		return this->Hat(a0, a1, b0, b1, up + .78, over * .75, std::min(a1 - a0, b1 - b0) * .42 + .5, tin, tint);
	}
	/** Galleries along a side, on every floor. */
	void Decks(int side, double at, double a, double b, double z, int floors, double high, V3 trim, bool open)
	{
		const int n = std::max(1, static_cast<int>(std::lround((b - a) / HUT_BAY)));
		const double w = (b - a) / n, yaw = side * Pi / 2;
		for (int level = 0; level < floors; level++) for (int i = 0; i < n; i++) {
			const double m = a + (i + .5) * w;
			this->Add(open && level == 0 && i == n / 2 ? piece::HUT_DECK_OPEN : piece::HUT_DECK, this->At(side % 2 ? V3{m, at, z + level * high} : V3{at, m, z + level * high}, yaw), trim, {1, w / HUT_BAY, high / HUT_FLOOR});
		}
	}
	/** A flat roof that leans a bit and floats above the house. */
	void Plate(double x0, double x1, double y0, double y1, double z, double lean, V3 tint, double thick = .22)
	{
		const Frame f = this->At({(x0 + x1) / 2, (y0 + y1) / 2, z}).Tipped(lean);
		this->Add(piece::PLAIN_BLOCK, f, tint, {x1 - x0, y1 - y0, thick});
		this->Add(piece::PLAIN_BLOCK, f.Moved({0, 0, -.06}), Rgb(0xB98A5A), {x1 - x0 - .5, y1 - y0 - .5, .08});
	}

	/** Thin roofs beside each other on posts, `gap` above the walls. */
	void Float(double x0, double x1, double y0, double y1, double z, int n, double gap, bool other)
	{
		const double each = (y1 - y0) / n, lean = .035 * std::min(1.0, 18 / (x1 - x0));
		this->Cube(x0 + 1.2, x1 - 2, y0 + .02, y1 - .02, z - .05, z + .12, Rgb(0xE6DCC6)); // The ceiling below.
		for (int i = 0; i < n; i++) {
			const double a = y0 + i * each, up = (i % 2) * .7, over = n == 1 ? (other ? .7 : -.06) : i % 2 || i == 0 || i == n - 1 ? .8 : -.06; const int k = (i % 2 != 0) != other ? -1 : 1;
			for (double x : {x0 + 1.6, x1 - 2.4}) this->Posts(x, a + .4, a + each - .4, z, z + gap + up + .08 - ((x0 + x1) / 2 - x) * k * -lean, 2, .2, Rgb(0xF4EEDF));
			this->Plate(x0, x1, a - over, a + each + over, z + gap + up, k * lean, i % 2 ? Rgb(0xA98A62) : Rgb(0xD8D4CA), .26);
		}
	}

	void Forest()
	{
		constexpr uint32_t WOOD[] = {0x86C2B8, 0xF2D48A, 0xEBA78C, 0xB3CB92, 0xA4BFD6, 0xD2A67A}, SHUTTER[] = {0x5F9C88, 0x6A9CB0, 0xC9785A, 0xE3BC70, 0xF4EEDF}, TIN[] = {0xB5533C, 0x8E5A44, 0x7F9C8E, 0xC27A4E}, CONCRETE[] = {0xF6EEDA, 0xF0E4C8, 0xF4E2CC}, PASTEL[] = {0xF2D48A, 0xB9D8C8, 0xEBB79C, 0xC4D6DA, 0xF6EEDA, 0xC6D6A4}, TEAK[] = {0xB07A4A, 0x9A6840, 0xC08F5E};
		const double w = this->art.width, d = this->art.depth, y0 = -w / 2 + (this->art.left ? 0 : .6), y1 = w / 2 - (this->art.right ? 0 : .6), wide = y1 - y0, x0 = -d / 2 + .5, x1 = d / 2;
		const int floors = std::max(this->use == Use::Tower ? 5 : 1, this->art.floors);
		const V3 wall = this->Pick(WOOD), blind = this->period == 2 ? this->Pick(TEAK) : this->Pick(SHUTTER), roof = this->Pick(TIN), pale = this->Pick(CONCRETE), soft = this->Pick(PASTEL), trim = Rgb(0xF4EEDF), post = Rgb(0xC9A77E);
		const bool tin = this->use != Use::Home || this->r.Chance(.5);
		const V3 straw = tin ? roof : WHITE;
		const double eave = 1.1, el = this->art.left ? 0 : eave, er = this->art.right ? 0 : eave, high = HUT_FLOOR;
		const bool solo = !this->art.left && !this->art.right;
		const auto boards = [&](int side, int level, int i, int count) { return side == 0 && level == 0 && i == count / 2 ? static_cast<int>(piece::HUT_DOOR) : side % 2 == 0 ? static_cast<int>(piece::LOUVRES) : this->Some(.5, side, i) ? static_cast<int>(piece::LOUVRES) : static_cast<int>(piece::HUT_BLANK); };
		const auto shop = [&](int side, int level, int i, int count) { return side == 0 && level == 0 ? (i == count / 2 ? static_cast<int>(piece::HUT_DOOR) : static_cast<int>(piece::HUT_SHOP)) : boards(side, level, i, count); };
		const auto stone = [&](int side, int level, int i, int count) { return side == 0 && level == 0 ? (i == count / 2 ? static_cast<int>(piece::MODERN_BASE + 2) : static_cast<int>(piece::BASE_SHOP)) : this->Some(.3, side, i) ? piece::MODERN_WALL + 1 : piece::MODERN_WALL; };
		const auto fins = [&](int side, int, int i, int) { return side % 2 == 0 ? static_cast<int>(piece::SUN_FINS) : i % 2 ? piece::MODERN_WALL : piece::MODERN_WALL + 1; };
		const auto screens = [&](int side, int, int i, int) { return side % 2 == 0 || i % 2 ? static_cast<int>(piece::LOUVRES) : static_cast<int>(piece::HUT_BLANK); };
		const double z = this->floor;
		/* A house whose upper floors stand on posts, with the lowest one set back below them. */
		const auto lifted = [&](double a0, double a1, double b0, double b1, int all, bool business, bool plants) {
			const double back = 2.2, ground = business ? 3.0 : 2.5;
			this->Walls({a0, a1 - back, b0, b1, z, 1, 2.9, ground, pale}, stone);
			this->Cube(a0, a1 + .1, b0, b1, z - this->Down(), z + .02, pale * .9);
			this->Posts(a1 - .3, b0 + .3, b1 - .3, z, z + ground, std::max(1, static_cast<int>(std::lround((b1 - b0) / 4))), .28, pale);
			const double low = z + ground;
			this->Cube(a0, a1, b0, b1, low - .14, low + .02, pale);
			this->Walls({a0, a1 - (this->period == 1 ? 1.1 : .9), b0, b1, low, all - 1, HUT_BAY, 2.95, this->period == 1 ? soft : blind}, this->period == 1 ? Choose(fins) : Choose(screens));
			const double top = low + (all - 1) * 2.95;
			for (int i = 1; i < all; i++) {
				const double at = low + (i - 1) * 2.95;
				if (this->period == 2) { this->Cube(a0, a1, b0, b1, at - .12, at + .03, pale); if (plants) { const int n = std::max(1, static_cast<int>(std::lround((b1 - b0) / HUT_BAY))); for (int k = 0; k < n; k++) if ((k + i) % 3) this->Add(piece::GREEN_EDGE, this->At({a1, b0 + (k + .5) * (b1 - b0) / n, at}), pale, {1, (b1 - b0) / n / HUT_BAY, 1}); } }
			}
			this->Cube(a0, a1 - .2, b0, b1, top - .05, top + .1, pale);
			/* Air between the house and its roof. */
			for (double x : {a0 + .4, a1 - 1.3}) this->Posts(x, b0 + .4, b1 - .4, top, top + 1.15, std::max(1, static_cast<int>(std::lround((b1 - b0) / 4))), .12, trim);
			this->Plate(a0 - .9, a1 + .9, b0 - el, b1 + er, top + 1.12, this->period == 1 ? -.07 : .07, this->period == 1 ? pale : Rgb(0xD8D4CA));
			return top;
		};
		switch (this->use) {
			case Use::Home: {
				if (this->period > 0 && floors > 1) { lifted(x0, x1, y0, y1, floors, false, this->period == 2); break; }
				/* High on posts: the water and the air go below it. */
				const double up = z + (this->art.front > 3 ? 1.5 : .6), front = x1 - HUT_DEEP, a = y0 + (this->art.left || wide < 8 ? 0 : 1.2), b = y1 - (this->art.right || wide < 8 ? 0 : 1.2);
				const V3 tint = this->period == 0 ? wall : pale;
				for (double x : {x0 + .2, (x0 + front) / 2, x1 - .12}) this->Posts(x, a + .1, b - .1, z - this->Down(), up, std::max(2, static_cast<int>((b - a) / 2.4)), .22, post);
				this->Walls({x0, front, a, b, up, floors, HUT_BAY, high, tint}, [&](int side, int level, int i, int count) { const int p = boards(side, level, i, count); return p; });
				const double top = up + floors * high;
				this->Decks(0, front, a, b, up, floors, high, trim, true);
				if (solo && wide >= 8) { this->Decks(1, b, x0, front, up, 1, high, trim, false); this->Decks(3, a, x0, front, up, 1, high, trim, false); }
				this->Posts(x1 - .1, a + .08, b - .08, up, top, std::max(2, static_cast<int>(std::lround((b - a) / HUT_BAY))), .14, trim);
				if (this->period > 0) { this->Plate(x0 - .9, x1 + 1, y0 - el * .5, y1 + er * .5, top + .6, .10, Rgb(0xD8D4CA)); this->Posts(x0 + .3, a + .2, b - .2, top, top + 1.1, 3, .12, trim); this->Posts(front, a + .2, b - .2, top, top + .5, 3, .12, trim); }
				else if (d > 7.5 && solo) this->Hats(x0, x1, a - (wide >= 8 ? 1.2 : 0), b + (wide >= 8 ? 1.2 : 0), top, .8, tin, straw);
				else this->Hat(x0, x1, y0, y1, top, .8, std::min(d, wide) * .36, tin, straw, el * .7, er * .7);
				const int n = static_cast<int>((up - z) / .55) + 1;
				for (int i = 0; i < n; i++) this->Add(piece::HUT_STEPS, this->At({x1 + i * .8, (a + b) / 2, up - i * .55}), post);
				if (this->art.front > 3) for (double y : {y0 + .6, y1 - .6}) { this->Stand(piece::PALM, x1 + 2.4, y, this->r.In(0, 6), .7); this->Stand(piece::FERN, x1 + 1.3, y * .8, 0, 1.5); }
				break;
			}
			case Use::Shop: case Use::Flats: case Use::Office: {
				const bool office = this->use == Use::Office;
				if (this->period > 0) { const double top = lifted(x0, x1, y0, y1, std::max(2, floors), true, this->use != Use::Shop || this->period == 2); this->sign_x = x1 - .1; this->sign_z = z + 2.95; (void)top; break; }
				/* A covered way under the upper floors, and galleries above it. */
				const double ground = 3.1, back = x1 - 2.3, low = z + ground;
				this->Cube(x0, x1 + .05, y0, y1, z - this->Down(), z + .02, Rgb(0xCDBFA8));
				this->Walls({x0, back, y0, y1, z, 1, HUT_BAY, ground, wall}, shop);
				this->Posts(x1 - .2, y0 + .2, y1 - .2, z, low, std::max(1, static_cast<int>(std::lround(wide / 2.6))), .24, trim);
				const int upper = std::max(1, floors - 1);
				const bool deck = this->use != Use::Shop;
				const double front = deck ? x1 - HUT_DEEP : x1 - .1;
				this->Cube(x0, x1, y0, y1, low - .16, low, trim);
				this->Walls({x0, front, y0, y1, low, upper, HUT_BAY, high, wall}, [&](int side, int, int i, int) { return side % 2 == 0 ? static_cast<int>(piece::LOUVRES) : i % 2 ? static_cast<int>(piece::HUT_BLANK) : static_cast<int>(piece::LOUVRES); });
				const double top = low + upper * high;
				if (deck) { this->Decks(0, front, y0, y1, low, upper, high, trim, false); this->Posts(x1 - .1, y0 + .1, y1 - .1, low, top, std::max(2, static_cast<int>(std::lround(wide / HUT_BAY))), .14, trim); }
				if (office || solo) this->Hats(x0, x1, y0, y1, top, eave, true, roof, el, er); else this->Hat(x0, x1, y0, y1, top, .9, std::min(d, wide) * .34, true, roof, el, er);
				this->sign_x = x1 + .02; this->sign_z = z + 2.95;
				break;
			}
			case Use::Hall: {
				if (this->period > 0) {
					/* One great roof on slender posts, and open halls below it. */
					const double top = z + .8 + 2 * 3.1;
					this->Cube(x0, x1, y0, y1, z - this->Down(), z + .7, pale * .92);
					this->Walls({x0 + 2, x1 - 3.5, y0 + 2.5, y1 - 2.5, z + .7, 2, this->period == 1 ? HUT_BAY : 2.6, 3.1, this->period == 1 ? soft : blind}, [&](int side, int level, int i, int count) { return side == 0 && level == 0 && i == count / 2 ? static_cast<int>(piece::MODERN_BASE + 2) : this->period == 1 ? fins(side, level, i, count) : screens(side, level, i, count); });
					for (double x : {x0 + .5, x1 - .5}) this->Posts(x, y0 + .5, y1 - .5, z + .7, top + 1.3, static_cast<int>(wide / 4), .26, this->period == 1 ? pale : blind);
					if (this->period == 1) { this->Plate(x0 - 1.2, 0, y0 - 1, y1 + 1, top + 1.5, .12, pale, .3); this->Plate(0, x1 + 1.2, y0 - 1, y1 + 1, top + 1.5, -.12, pale, .3); }
					else this->Hats(x0, x1, y0, y1, top + 1.2, 1.2, true, Rgb(0x8E7A62));
					for (int i = 0; i < 2; i++) this->Add(piece::HUT_STEPS, this->At({x1 + i * .8, 0, z + .7 - i * .45}), pale, {1, 4, 1});
					this->sign_x = x1 - 3.4; this->sign_z = z + 3.9;
				} else {
					const double up = z + 1.1, a = y0 + HUT_DEEP, b = y1 - HUT_DEEP, c0 = x0 + HUT_DEEP, c1 = x1 - HUT_DEEP, top = up + 2 * high;
					for (double x : {x0 + .2, c0, 0.0, c1, x1 - .15}) this->Posts(x, y0 + .2, y1 - .2, z - this->Down(), up, static_cast<int>(wide / 2.8), .24, post);
					this->Walls({c0, c1, a, b, up, 2, HUT_BAY, high, wall}, boards);
					this->Decks(0, c1, a, b, up, 2, high, trim, true); this->Decks(1, b, c0, c1, up, 2, high, trim, false); this->Decks(3, a, c0, c1, up, 2, high, trim, false);
					this->Posts(x1 - .1, y0 + .1, y1 - .1, up, top, static_cast<int>(wide / HUT_BAY), .16, trim);
					const double peak = this->Hats(x0, x1, y0, y1, top, 1.2, true, roof);
					/* A high middle with a third roof. */
					const double small = std::min(d, wide) * .14;
					this->Walls({-small, small, -small, small, peak - 1.3, 1, HUT_BAY, 2.3, wall}, [](int, int, int, int) { return static_cast<int>(piece::LOUVRES); });
					this->Hat(-small, small, -small, small, peak + 1, .9, small * 1.8, true, roof);
					for (int i = 0; i < 2; i++) this->Add(piece::HUT_STEPS, this->At({x1 + i * .8, 0, up - i * .55}), post, {1, 3, 1});
					this->sign_x = x1; this->sign_z = up + high - .2;
				}
				if (this->art.front > 2) for (double y : {y0 + 2, y1 - 2}) this->Stand(piece::PALM, x1 + 1.8, y, this->r.In(0, 6), .9);
				break;
			}
			case Use::Tower: {
				/* Every few floors a garden in the open air. */
				const double ground = 4, step = 3.1;
				this->Cube(x0, x1, y0, y1, z - this->Down(), z + .02, pale * .9);
				this->Walls({x0 + 2, x1 - 3, y0 + 1.5, y1 - 1.5, z, 1, 3.2, ground, pale}, stone);
				for (double x : {x0 + .4, x1 - .4}) this->Posts(x, y0 + .4, y1 - .4, z, z + ground, 4, .4, pale);
				double at = z + ground;
				for (int level = 1; level < floors; level++) {
					this->Cube(x0, x1, y0, y1, at - .15, at + .03, pale);
					const int n = static_cast<int>(std::lround(wide / HUT_BAY));
					if (level % 5 == 0) {
						for (double x : {x0 + .4, x1 - .4}) this->Posts(x, y0 + .4, y1 - .4, at, at + step, 4, .3, pale);
						for (double y : {y0 + 2, 0.0, y1 - 2}) for (double x : {x0 + 1.8, x1 - 1.8}) this->Add(piece::PALM, this->At({x, y, at}, y), WHITE, WHITE, .38);
						for (int i = 0; i < n; i++) this->Add(piece::GREEN_EDGE, this->At({x1, y0 + (i + .5) * wide / n, at}), pale, {1, wide / n / HUT_BAY, 1});
						this->Cube(-2, 2, -2.5, 2.5, at, at + step, pale * .9);
					} else {
						this->Walls({x0 + 1, x1 - 1, y0 + .8, y1 - .8, at, 1, HUT_BAY, step, this->period == 1 ? soft : blind}, [&](int side, int, int i, int) { return this->period == 1 ? static_cast<int>(piece::SUN_FINS) : (i + level + side) % 3 ? static_cast<int>(piece::LOUVRES) : piece::MODERN_WALL + 2; });
						if (this->period == 2 && level % 2) for (int i = 0; i < n; i++) if ((i + level) % 3) this->Add(piece::GREEN_EDGE, this->At({x1, y0 + (i + .5) * wide / n, at}), pale, {1, wide / n / HUT_BAY, 1});
					}
					at += step;
				}
				this->Cube(x0, x1, y0, y1, at - .1, at + .1, pale);
				for (double x : {x0 + .6, x1 - .6}) this->Posts(x, y0 + .6, y1 - .6, at, at + 2.2, 4, .25, pale);
				this->Plate(x0 - 1.4, x1 + 1.4, y0 - 1.4, y1 + 1.4, at + 2.3, .06, this->period == 1 ? pale : Rgb(0xB98A5A), .3);
				this->sign_x = x1 - 2.9; this->sign_z = z + 3.3;
				break;
			}
			case Use::Station: {
				const double top = z + 3.2;
				if (this->period == 0) {
					this->Walls({x0, .3, -9.6, 9.6, z, 1, HUT_BAY, 3.2, wall}, [&](int side, int, int i, int count) { return side % 2 == 0 && i == count / 2 ? static_cast<int>(piece::HUT_DOOR) : static_cast<int>(piece::LOUVRES); });
					this->Decks(0, .3, -11.2, 11.2, z, 1, 3.2, trim, true);
					this->Posts(1.9, -11.1, 11.1, z - this->Down(), top, 9, .18, trim); for (double y : {-11.1, 11.1}) this->Posts(x0 + .1, y, y, z - this->Down(), top, 1, .18, trim);
					this->Hat(x0, 1.95, -11.2, 11.2, top, 1.15, 2.1, true, roof);
					/* The middle is higher. */
					this->Cube(x0 + .9, .9, -3.6, 3.6, top, top + 2.3, Rgb(0x3A2E26));
					this->Walls({x0 + .8, 1.0, -3.7, 3.7, top + .7, 1, HUT_BAY, 1.7, wall}, [](int, int, int, int) { return static_cast<int>(piece::LOUVRES); });
					this->Hats(x0 + .8, 1.0, -3.7, 3.7, top + 2.4, 1.1, true, roof);
				} else {
					this->Walls({x0 + .2, -.2, -8.5, 8.5, z, 1, HUT_BAY, 3.1, this->period == 1 ? soft : blind}, [&](int side, int, int i, int count) { return side % 2 == 0 && i == count / 2 ? static_cast<int>(piece::MODERN_BASE + 2) : this->period == 1 && side == 0 ? static_cast<int>(piece::SUN_FINS) : this->period == 1 ? piece::MODERN_WALL + 1 : static_cast<int>(piece::LOUVRES); });
					for (double x : {x0 + .1, 2.6}) this->Posts(x, -11, 11, z - this->Down(), top + 1.4, this->period == 1 ? 4 : 7, this->period == 1 ? .32 : .2, this->period == 1 ? pale : blind);
					this->Cube(x0, 2.9, -11.2, 11.2, z - .2, z, pale * .92);
					if (this->period == 1) { this->Plate(x0 - 1.2, -.5, -12, 12, top + 1.4, .16, pale, .28); this->Plate(-.5, 3.6, -12, 12, top + 1.4, -.16, pale, .28); }
					else { this->Plate(x0 - 1.2, 3.6, -12, 12, top + 1.5, .10, Rgb(0xA98A62), .24); for (int i = 0; i < 9; i++) this->Add(piece::GREEN_EDGE, this->At({2.95, (i - 4) * 2.4, z - .1}), pale); }
				}
				this->sign_x = this->period == 0 ? 1.95 : 2.75; this->sign_z = z + 2.9;
				break;
			}
			case Use::Plant: {
				/* Long roofs, each with a second one that lets the heat out. Below them the walls are mostly air. */
				const int n = std::max(1, static_cast<int>(std::lround(wide / 9)));
				const double each = wide / n, front = x1 - (d > 9 ? 1.9 : 0), top = z + floors * 3.1;
				this->Cube(x0, x1, y0, y1, z - this->Down(), z + .03, Rgb(0xCDBFA8));
				this->Walls({x0, front, y0, y1, z, floors, HUT_BAY, 3.1, this->period == 0 ? wall : this->period == 1 ? soft : blind}, [&](int side, int level, int i, int) { return level == 0 && side == 0 && i % 4 == 1 ? static_cast<int>(piece::BASE_GATE) : level == floors - 1 ? (this->period == 1 && side % 2 == 0 ? static_cast<int>(piece::SUN_FINS) : static_cast<int>(piece::LOUVRES)) : static_cast<int>(piece::HUT_BLANK); });
				if (front < x1) this->Posts(x1 - .1, y0 + .1, y1 - .1, z, top, n * 3, .2, this->period == 1 ? pale : trim);
				for (int i = 0; i < n; i++) {
					const double a = y0 + i * each, b = a + each;
					if (this->period == 0) this->Hats(x0, x1, a, b, top, 1.0, true, roof, i ? .05 : 1, i < n - 1 ? .05 : 1);
					else { for (double x : {x0 + .5, x1 - .5}) this->Posts(x, a + .5, b - .5, top, top + 1.3, 2, .2, trim); this->Cube(x0 + .2, front - .2, a, b, top - .02, top + .1, pale); this->Plate(x0 - 1, x1 + 1.2, a + .15, b - .15, top + 1.3 + (i % 2) * .7, (i % 2 ? -1 : 1) * .05, this->period == 1 ? pale : roof * 1.1, .24); }
				}
				this->sign_x = x1; this->sign_z = top - .5; this->sign_y = y0 + each / 2;
				break;
			}
			default: break;
		}
	}

	/* ---- All of them. ---- */

	void Board()
	{
		if (this->sign_x == 0) return;
		this->Add(piece::NAME_SIGN, this->At({this->sign_x + .12, this->sign_y, this->sign_z}), this->accent, WHITE, std::min(1.1, this->art.width / 9));
	}
	void Signs()
	{
		for (double s : {1.0, -1.0}) {
			const double x = s > 0 ? this->sign_x + .12 : -4.15, yaw = s > 0 ? 0 : Pi;
			this->Add(piece::NAME_SIGN, this->At({x, 0, this->sign_z - (s > 0 ? 0 : .1)}, yaw), this->accent);
			const Frame f = this->At({x, 3.1, this->sign_z + .1}, yaw);
			this->Add(piece::WALL_CLOCK, f, WHITE, WHITE, .9); this->Add(piece::HAND_HOUR, f.Moved({.13, 0}), WHITE, WHITE, .9); this->Add(piece::HAND_MINUTE, f.Moved({.14, 0}), WHITE, WHITE, .9);
			this->Lamp({x + s * .6, 0, this->floor + 2.6});
		}
	}
};

} // namespace

bool HasLocal(const TownArt &art) { return art.local && (art.clime == Clime::Cold || art.clime == Clime::Hot) && UseOf(art.kind) != Use::None; }

TownLook BuildLocal(const TownArt &art)
{
	Local l(art, UseOf(art.kind));
	l.Run();
	return std::move(l.out);
}

double LocalTop(const TownArt &art)
{
	double top = CITY_BASE;
	for (const Placement &p : BuildLocal(art).still) {
		const V3 d = p.frame.o - art.frame.o;
		const bool wall = p.piece == piece::NORTH_BOARDS || p.piece == piece::WOOD_WINDOW || p.piece == piece::LOG_WINDOW || p.piece == piece::CLAUSTRA || p.piece == piece::SUN_GRID || p.piece == piece::SUN_FINS || p.piece == piece::LOUVRES || p.piece == piece::GLASS_WALL || p.piece == piece::BASE_SHOP || ClosedOf(p.piece) != p.piece
			|| p.piece == piece::WOOD_BLANK || p.piece == piece::LOG_BLANK || p.piece == piece::ADOBE_BLANK || p.piece == piece::HUT_BLANK || p.piece == piece::BASE_BLANK || p.piece == piece::MODERN_BASE || (p.piece >= piece::CITY_WALL && p.piece < piece::CITY_WALL + 12) || (p.piece >= piece::MODERN_WALL && p.piece < piece::MODERN_CORNER);
		if (wall && std::abs(Dot(p.frame.x, art.frame.y)) > .9 && std::abs(Dot(d, art.frame.y)) > art.width / 2 - .8) top = std::max(top, d.z + NativeOf(p.piece).high * p.stretch.z);
	}
	return top;
}

TownLook BuildLocalStation(const StationArt &a)
{
	TownArt art;
	art.seed = a.seed * 4 + 1; art.frame = a.frame; art.ground = a.ground; art.year = a.year; art.clime = a.clime; art.dry = a.dry; art.width = 22.4; art.depth = 8;
	double low = 0;
	for (int i = -4; i <= 4; i++) for (int k = -6; k <= 6; k++) low = std::min(low, a.ground ? a.ground(i, k * 1.95) : 0.0);
	art.base = -low + .3;
	Local l(art, Use::Station, a.floor + .12);
	l.accent = a.accent;
	l.Run();
	return std::move(l.out);
}

TownLook BuildLocalHall(const LocalHall &h)
{
	TownArt art;
	art.seed = h.seed; art.frame = h.frame; art.year = 2000; art.clime = h.clime; art.dry = h.dry;
	Local l(art, Use::None);
	l.Hall(h);
	return std::move(l.out);
}

/* The pieces: first the hangars of the cold, the desert and the rainforest, in three sizes each. Then the bays, for the two sizes of terminals each: one of the cold, two of the desert, without and with a porch, and two of the rainforest, low and high. Then the ends. */
static int WorldOf3(Clime clime, bool dry) { return clime == Clime::Cold ? 0 : dry ? 1 : 2; }
static V3 BayPaint(const LocalBay &b, uint64_t airport, V3 company)
{
	constexpr uint32_t CLAY[] = {0xE8CDA6, 0xF1DFC0, 0xDDB48A};
	return b.large ? company : b.clime == Clime::Hot && b.dry ? Rgb(CLAY[Random(airport ^ 0x10CA1).Below(3)]) : WHITE;
}
Placement PlaceLocalBay(const LocalBay &b, const Frame &frame, uint64_t airport, V3 company, double wide)
{
	const int world = WorldOf3(b.clime, b.dry), which = world == 0 ? 0 : world == 1 ? 1 + b.porch : 3 + b.high;
	return {piece::LOCAL_BAYS + (b.large ? 5 : 0) + which, frame, 1, BayPaint(b, airport, company), {1, wide / TERMINAL_BAY, 1}};
}
void AddLocalEnd(std::vector<Placement> &out, const LocalBay &b, const Frame &frame, uint64_t airport, V3 company)
{
	const int world = WorldOf3(b.clime, b.dry);
	if (b.large) out.push_back({piece::LOCAL_ENDS + world, frame, 1, company, WHITE});
	const double size = b.large ? 2 : 1.5;
	if (world == 1) out.push_back({piece::WIND_TOWER, frame.Moved({-16, -3, b.large ? 14 : 9.28}), 1, b.large ? Rgb(0xF1DFC0) : BayPaint(b, airport, company), {size, size, b.large ? 1.9 : 1.5}});
}
Placement PlaceLocalHangar(int size, Clime clime, bool dry, const Frame &frame, uint64_t airport) { return {piece::LOCAL_HANGAR + WorldOf3(clime, dry) * 3 + std::clamp(size, 0, 2), frame, 1, HallPaint(clime, dry, airport), WHITE}; }

std::vector<Placement> PartsOfLocal(int i)
{
	TownArt art;
	art.year = 2000;
	const auto world = [&](int w) { art.clime = w ? Clime::Hot : Clime::Cold; art.dry = w < 2; };
	if (i < piece::LOCAL_BAYS) {
		const int size = (i - piece::LOCAL_HANGAR) % 3;
		world((i - piece::LOCAL_HANGAR) / 3);
		const HangarSize z = SizeOfHangar(size);
		LocalHall h; h.width = z.wide; h.depth = z.deep; h.wall = z.door + 1.5; h.half = z.wide / 2 - 1.55; h.high = z.door; h.span = size == 2 ? 13 : 11; h.clime = art.clime; h.dry = art.dry;
		Local l(art, Use::None);
		l.Hall(h, true);
		l.out.still.push_back({piece::PLAIN_BLOCK, Frame().Moved({-z.deep / 2, 0, .01}), 1, Rgb(0xA9B3AE), {z.deep - .2, z.wide - .2, .1}}); // Its floor.
		return std::move(l.out.still);
	}
	LocalBay b;
	const bool end = i >= piece::LOCAL_ENDS;
	const int which = (i - piece::LOCAL_BAYS) % 5;
	world(end ? i - piece::LOCAL_ENDS : (which + 1) / 2);
	b.large = end || i - piece::LOCAL_BAYS >= 5; b.porch = which == 2; b.high = which == 4; b.clime = art.clime; b.dry = art.dry;
	Local l(art, Use::None);
	l.Bay(b, end);
	return std::move(l.out.still);
}
double LocalBayTop(const LocalBay &b)
{
	const double top = b.large ? 14 : 9.28;
	return top + (b.clime == Clime::Cold ? TERMINAL_BAY * (b.large ? .8 : .62) - .2 : b.dry ? 1.736 * TERMINAL_BAY / (b.large ? 4 : 8) : (b.large ? 2.5 : 3.1) + (b.high ? .9 : 0));
}

TownLook BuildLocalPlant(const PlantArt &a)
{
	TownArt art;
	art.seed = a.office ? a.seed : a.works * 2 + 1; art.frame = a.frame; art.ground = a.ground; art.year = a.year; art.clime = a.clime; art.dry = a.dry; art.width = a.width; art.depth = a.depth;
	art.floors = std::max(1, static_cast<int>(a.height * (a.clime == Clime::Cold ? .55 : .8) / 3.05));
	art.base = 1.2;
	for (double x : {-a.depth / 2, a.depth / 2}) for (double y : {-a.width / 2, 0.0, a.width / 2}) if (a.ground) art.base = std::clamp(-a.ground(x, y), art.base, 6.0);
	Local l(art, a.office ? Use::Office : Use::Plant);
	l.accent = a.accent * 1.25;
	l.Run();
	return std::move(l.out);
}

} // namespace rv::art
