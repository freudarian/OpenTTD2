// Riverfold: the rules that place things on a platform. Runs in the game.
#include "rvart/station.h"
#include <algorithm>
#include <array>
#include <tuple>

namespace rv::art {

double EdgeDistance(double radius)
{
	constexpr double WIDE = 3, LONG = 20, BOGIES = 14, GAP = .08;
	return WIDE / 2 + GAP + std::max(BOGIES * BOGIES, LONG * LONG - BOGIES * BOGIES) / (8 * radius);
}

std::vector<Placement> BuildPlatform(const PlatformSite &site)
{
	constexpr double BAY = 5, END = 8; // Nothing stands on the ramps at the ends.
	std::vector<Placement> out;
	Random r(site.seed);
	const double half = site.width / 2;
	auto put = [&](int piece, double s, double x, double yaw, V3 tint, double z = 0) { out.push_back({piece, site.along(s).Moved({x, 0, z}).Turned(yaw), 1, tint}); };
	const V3 white{1, 1, 1};
	V3 wood = Rgb(0xB5793F);
	/* What all platforms of a station share. */
	Random own(site.station ^ 0x9E37);
	const bool toy = site.varied && site.clime == Clime::Toy, cold = site.varied && site.clime == Clime::Cold, hot = site.varied && site.clime == Clime::Hot, dry = hot && site.dry, mild = site.varied && site.clime == Clime::Mild;
	CanopyLook look = CanopyLook::Slate;
	const int special = own.Below(4);
	int green = piece::TUB, stand = piece::PLATFORM_BENCH;
	if (site.varied) {
		auto one = [&](std::initializer_list<CanopyLook> all) { return all.begin()[own.Below(static_cast<int>(all.size()))]; };
		look = toy ? one({CanopyLook::Cloth, CanopyLook::Glass}) : cold ? one({CanopyLook::Shingle, CanopyLook::Shingle, CanopyLook::Slate}) : dry ? one({CanopyLook::Cloth, CanopyLook::Tile, CanopyLook::Cloth}) : hot ? one({CanopyLook::Thatch, CanopyLook::Thatch, CanopyLook::Cloth}) : one({CanopyLook::Slate, CanopyLook::Tile, CanopyLook::Glass});
		constexpr uint32_t WOODS[] = {0xB5793F, 0x8A5A3A, 0xD2A56E, 0x5D7A5A, 0x7C3A34, 0x3F6480};
		wood = toy ? Rgb(own.Chance(.5) ? 0xF29BB8 : 0xF4C95D) : Rgb(WOODS[own.Below(6)]);
		green = dry ? piece::CLAY_JARS : mild && own.Chance(.4) ? piece::PLANTER : piece::TUB;
	}
	const int cover = look == CanopyLook::Slate ? (site.width < 5.5 ? piece::CANOPY_SLIM : piece::CANOPY) : piece::CANOPY_TILE + static_cast<int>(look) - 1 + (site.width < 5.5 ? CANOPY_LOOKS - 1 : 0);

	for (int i = 0; i < static_cast<int>(site.length); i++) {
		const double s = i + .5;
		if (s < 6 || s > site.length - 6) continue;
		if (site.right) put(piece::EDGE, s, half, 0, white);
		if (site.left) put(piece::EDGE, s, -half, Pi, white);
	}

	/* Bays of the roof, as one or more rows around the stairs. */
	const bool slim = site.width < 5.5;
	const double middle = site.length / 2, covered = std::min(site.length - 2 * END, site.length * site.canopy);
	const int bays = static_cast<int>(covered / BAY);
	auto blocked = [&](double from, double to) { return std::any_of(site.stairs.begin(), site.stairs.end(), [&](double a) { return to > a - 1 && from < a + STAIRS_LENGTH + .5; }) || std::any_of(site.stairs_back.begin(), site.stairs_back.end(), [&](double a) { return from < a + 1 && to > a - STAIRS_LENGTH - .5; }); };
	std::vector<bool> roof(bays);
	std::vector<double> taken; // Middles of things that stand on the platform.
	for (int i = 0; i < bays; i++) roof[i] = !blocked(middle + (i - bays / 2.0) * BAY, middle + (i + 1 - bays / 2.0) * BAY);
	auto start = [&](int i) { return middle + (i - bays / 2.0) * BAY; };
	for (int i = 0; i < bays; i++) {
		if (!roof[i]) continue;
		/* Every second bay lies a bit lower, so that they can overlap in a bend. */
		put(cover, start(i), 0, 0, site.accent, i % 2 == 0 ? 0 : -.03);
		put(slim ? piece::CANOPY_SLIM_POSTS : piece::CANOPY_POSTS, start(i), 0, 0, site.accent);
		if (i == 0 || !roof[i - 1]) put(slim ? piece::CANOPY_SLIM_END : piece::CANOPY_END, start(i), 0, Pi, site.accent);
		if (i + 1 == bays || !roof[i + 1]) {
			put(slim ? piece::CANOPY_SLIM_END : piece::CANOPY_END, start(i + 1), 0, 0, site.accent);
			put(slim ? piece::CANOPY_SLIM_POSTS : piece::CANOPY_POSTS, start(i + 1), 0, 0, site.accent);
		}
		const double s = start(i) + BAY / 2;
		switch (r.Below(5)) { // Between the posts.
			case 0: put(piece::TIMETABLE, s, 0, Pi / 2, site.accent); break;
			case 1: put(piece::LUGGAGE, s, 0, r.Around(.3) + (slim ? 0 : Pi / 2), wood); break;
			case 2: put(green, s - .9, 0, green == piece::PLANTER ? Pi / 2 : 0, white); put(piece::BIN, s + .8, 0, 0, site.accent); break;
			default: put(piece::PLATFORM_BENCH, s, 0, 0, wood); break;
		}
	}
	const double low = bays > 0 ? start(0) : middle, high = bays > 0 ? start(bays) : middle;

	/* One clock beside the roof, and boards with the name near both ends. */
	auto open = [&](double s, double room) {
		if (s < END || s > site.length - END || (s > low - .8 && s < high + .8) || blocked(s - room, s + room)) return false;
		return std::none_of(taken.begin(), taken.end(), [&](double t) { return std::abs(t - s) < room; });
	};
	auto place = [&](double wish, double room) { // The nearest free spot.
		for (double d = 0; d < 14; d += .5) for (double k : {1.0, -1.0}) if (open(wish + k * d, room)) { taken.push_back(wish + k * d); return wish + k * d; }
		return -1.0;
	};
	if (const double s = place(high + 2.5, 1.5); s > 0) {
		put(piece::CLOCK, s, 0, Pi / 2, site.accent);
		for (double k : {-1.0, 1.0}) { // Hands on both sides. The game turns them around their x axis.
			out.push_back({piece::HAND_HOUR, site.along(s).Turned(k * Pi / 2).Moved({.13, 0, 3.0}).Rolled(-1.05), .72, white});
			out.push_back({piece::HAND_MINUTE, site.along(s).Turned(k * Pi / 2).Moved({.14, 0, 3.0}).Rolled(1.05), .72, white});
		}
	}
	const double away = site.right ? 0 : Pi; // Boards look at the track.
	for (double wish : {END + 5, site.length - END - 5}) if (const double s = place(wish, 2); s > 0) put(piece::NAME_BOARD, s, slim && site.left != site.right ? (site.right ? -half + .35 : half - .35) : 0, away, site.accent);
	for (double wish = END + 1; wish < site.length - END; wish += 13) if (const double s = place(wish, 1.1); s > 0) put(piece::PLATFORM_LAMP, s, 0, 0, site.accent);
	for (double wish = END + 7; wish < site.length - END; wish += r.In(8, 13)) {
		const double s = place(wish, 1.7);
		const int what = r.Below(6);
		if (s < 0) continue;
		if (site.varied && r.Chance(.35)) {
			/* Something that only this station has. */
			if (special == 0) { put(piece::STOP_SHELTER, s, 0, away, site.accent); continue; }
			if (special == 1 && !slim) { put(piece::KIOSK, s, 0, away, white); continue; }
			if (special == 2) { put(piece::LUGGAGE, s, 0, r.Around(.3), wood); continue; }
			if (special == 3 && !slim) { put(toy ? piece::LOLLY : hot ? piece::PALM : piece::ROUND_BENCH, s, 0, r.In(0, 2 * Pi), white); if (toy || hot) out.back().scale = .5; continue; }
		}
		if (what < 3) put(stand, s, 0, 0, wood);
		else put(what < 5 ? green : piece::BIN, s, 0, what < 5 && green == piece::PLANTER ? Pi / 2 : 0, what < 5 ? white : site.accent);
	}
	/* Where the ramps begin: flowers at both sides, so that the end doesn't look unfinished. */
	for (double s : {6.9, site.length - 6.9}) {
		if (half < 1.8 || site.length < 30 || blocked(s - 1, s + 1)) continue;
		const V3 at = site.along(s).o;
		if (std::any_of(out.begin(), out.end(), [&](const Placement &p) { return p.piece != piece::EDGE && Len(p.frame.o - at) < 2.6; })) continue;
		for (double k : {-1.0, 1.0}) put(piece::TUB, s + k * .45, k * (half - .95), 0, white);
	}
	const int stairs = site.varied ? OfWorld(piece::STAIRS, site.clime, site.dry) : piece::STAIRS;
	for (double s : site.stairs) put(stairs, s, 0, 0, site.accent);
	for (double s : site.stairs_back) put(stairs, s, 0, Pi, site.accent);
	return out;
}

std::vector<Placement> BuildFootbridge(const Frame &a, const Frame &b, V3 accent, Clime clime, bool dry)
{
	/* The landings are 1.8 m square, at the end of the stairs. */
	constexpr double PART = 2, LANDING = STAIRS_LENGTH - .9;
	const V3 p = a.At({0, LANDING, BRIDGE_HEIGHT}), q = b.At({0, LANDING, BRIDGE_HEIGHT}), way = Norm(q - p);
	const double length = Len(q - p) - 1.8;
	const int count = std::max(1, static_cast<int>(std::ceil(length / PART)));
	std::vector<Placement> out;
	for (int i = 0; i < count; i++) {
		Placement part;
		part.piece = OfWorld(piece::FOOTBRIDGE, clime, dry);
		part.frame.y = way;
		part.frame.x = Norm(Cross(way, {0, 0, 1}));
		part.frame.z = Cross(part.frame.x, part.frame.y);
		/* Each second part is a hair higher. */
		part.frame.o = p + way * (.9 + length * (i + .5) / count) + V3{0, 0, i % 2 * .004};
		part.stretch.y = length / count / PART;
		part.tint = accent;
		out.push_back(part);
	}
	return out;
}

Shape PlatformBody(const PlatformSite &site)
{
	Shape s;
	Random r(site.seed + 99);
	constexpr double RAMP = 6, DEEP = -2.4, STONE = 1.0;
	/* Mild, north, desert, rainforest, toy world. */
	constexpr struct { uint32_t slab, wall, cap, runner, border; } WORLDS[] = {{0xD8C6A6, 0xB9684C, 0xE3D7C0, 0xC98F6C, 0xE6D9BE}, {0xA9B0B5, 0x6E7780, 0xC9CED0, 0x7E8C99, 0xC4CACD}, {0xE0B982, 0xD39A5C, 0xF0D9AE, 0xB9613E, 0xEFD3A0}, {0xA5946F, 0x6B4A30, 0x8C6A45, 0x7A5638, 0xB8AA84}, {0xF6E7C8, 0xF28FB0, 0xFFF6E6, 0x7FCBE0, 0xF6D35A}};
	const auto &world = WORLDS[!site.varied || site.clime == Clime::Mild ? 0 : site.clime == Clime::Cold ? 1 : site.clime == Clime::Toy ? 4 : site.dry ? 2 : 3];
	const Paint slab = Made(Surface::Stone, world.slab, .92), wall = Made(&world == WORLDS + 3 ? Surface::Wood : Surface::Brick, world.wall, .9), cap = Made(Surface::Stone, world.cap, .9);
	const V3 t = Mix(slab.rgb, site.accent, .8);
	Paint runner = Made(Surface::Stone, world.runner, .92), border = Made(Surface::Stone, world.border, .92), tile = slab;
	tile.rgb = t;
	const double half = site.width / 2, down = PLATFORM_HEIGHT + .05;
	const int rows = std::max(2, static_cast<int>(std::lround(site.length / STONE))), across = std::max(4, static_cast<int>(std::lround(site.width / .7)));
	auto fall = [&](double u) { const double t = std::clamp(std::min(u, site.length - u) / RAMP, 0.0, 1.0); return -down * (1 - t); };
	auto on = [&](double u, double x, double z) { return site.along(u).At({x, 0, z}); };
	auto vary = [&](const Paint &p, double size) { const double f = 1 + r.Around(size); return p.Times(f); };
	for (int i = 0; i < rows; i++) {
		const double a = site.length * i / rows, b = site.length * (i + 1) / rows, za = fall(a), zb = fall(b);
		const int cross = i % 8; // A runner of warm bricks along the middle, with a star in the colour of the station every eight metres.
		for (int k = 0; k < across; k++) { // Slabs with a narrow joint, which is only darker.
			const double x0 = -half + site.width * k / across, x1 = -half + site.width * (k + 1) / across, j = .012;
			s.Quad(on(a, x0, za), on(a, x1, za), on(b, x1, zb), on(b, x0, zb), slab.Times(.62));
			s.Quad(on(a + j, x0 + j, za + .008), on(a + j, x1 - j, za + .008), on(b - j, x1 - j, zb + .008), on(b - j, x0 + j, zb + .008), vary([&] {
				const double at = std::abs((k + .5) - across / 2.0);
				const int from = std::abs(cross - 4);
				if (from + at < 1.8 + (across % 2 ? .0 : .2)) return tile;
				if (at < 1.6) return runner;
				return at > across / 2.0 - 1 ? border : slab;
			}(), .06));
		}
		for (double k : {-1.0, 1.0}) {
			const double e = k * half;
			auto side = [&](double out, double z0, double z1, const Paint &p, double u, double v) {
				const V3 c0 = on(u, e + k * out, za + z0), c1 = on(v, e + k * out, zb + z0), d0 = on(u, e + k * out, za + z1), d1 = on(v, e + k * out, zb + z1);
				if (k > 0) s.Quad(c0, c1, d1, d0, p); else s.Quad(c1, c0, d0, d1, p);
			};
			side(-.10, DEEP, -.16, wall.Times(.7), a, b);
			/* Rows of bricks. */
			for (int row = 0; row < 6; row++) for (int half_row = 0; half_row < 3; half_row++) {
				const double u = a + (b - a) * (half_row + row % 2 * .5) / 3, v = std::min(b, u + (b - a) / 3 - .012), z1 = -.17 - row * .135;
				if (v - u < .05) continue;
				const V3 c0 = on(u + .006, e - k * .08, fall(u) + z1 - .12), c1 = on(v, e - k * .08, fall(v) + z1 - .12), d0 = on(u + .006, e - k * .08, fall(u) + z1), d1 = on(v, e - k * .08, fall(v) + z1);
				if (k > 0) s.Quad(c0, c1, d1, d0, vary(wall, .13)); else s.Quad(c1, c0, d0, d1, vary(wall, .13));
			}
			/* The stone along the top sticks out a bit. */
			side(0, -.16, 0, vary(cap, .05), a, b);
			const V3 f0 = on(a, e, za - .16), f1 = on(b, e, zb - .16), g0 = on(a, e - k * .10, za - .16), g1 = on(b, e - k * .10, zb - .16);
			if (k > 0) s.Quad(f0, g0, g1, f1, cap.Times(.7)); else s.Quad(g0, f0, f1, g1, cap.Times(.7));
		}
	}
	/* The ends: a wall of bricks, and steps down to the land. They lie on the side away from the track. */
	if (site.land) for (int end = 0; end < 2; end++) {
		const double u = end ? site.length : 0, z = fall(u);
		Frame f = site.along(u);
		if (!end) f = f.Turned(Pi); // y points away from the platform, and x to one of its sides.
		f = f.Moved({0, 0, z});
		const double gap = f.o.z - site.land(f.At({0, .5, 0}));
		auto quad = [&](V3 a, V3 b, V3 c, V3 d, const Paint &p) { s.Quad(f.At(a), f.At(b), f.At(c), f.At(d), p); };
		/* It looks along y: from its right to its left. */
		quad({half - .06, -.10, DEEP}, {-half + .06, -.10, DEEP}, {-half + .06, -.10, -.14}, {half - .06, -.10, -.14}, wall.Times(.7));
		const int bricks = std::max(4, static_cast<int>(site.width / .34));
		for (int row = 0; row < std::min(16, static_cast<int>((gap + .3) / .135)); row++) for (int i = 0; i < bricks; i++) { const double w = (site.width - .16) / bricks, x0 = -half + .08 + (i + row % 2 * .5) * w, x1 = std::min(half - .08, x0 + w - .012), z1 = -.17 - row * .135; if (x1 - x0 > .06) quad({x1, -.08, z1 - .12}, {x0, -.08, z1 - .12}, {x0, -.08, z1}, {x1, -.08, z1}, vary(wall, .13)); }
		quad({half, 0, -.16}, {-half, 0, -.16}, {-half, 0, 0}, {half, 0, 0}, cap); quad({-half, 0, -.16}, {half, 0, -.16}, {half, -.10, -.16}, {-half, -.10, -.16}, cap.Times(.7));
		if (gap < .22 || gap > 2.3) continue;
		const bool low = end ? site.left : site.right, high = end ? site.right : site.left; // A track beside -x or x of `f`.
		const double middle = low == high ? 0 : low ? half * .3 : -half * .3, wide = std::min(1.1, half - .35);
		const int steps = std::max(1, static_cast<int>(std::ceil(gap / .19)));
		for (int i = 1; i < steps; i++) {
			const double y0 = (i - 1) * .32, top = -gap * i / steps;
			auto box = [&](double x0, double x1, double y1, double z0, double z1, const Paint &p) {
				quad({x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}, p); quad({x1, y1, z0}, {x0, y1, z0}, {x0, y1, z1}, {x1, y1, z1}, p.Times(.82));
				quad({x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, {x1, y0, z1}, p.Times(.75)); quad({x0, y1, z0}, {x0, y0, z0}, {x0, y0, z1}, {x0, y1, z1}, p.Times(.75));
			};
			box(middle - wide, middle + wide, y0 + .335, -gap - .5, top, vary(cap, .06));
		}
	}
	return s;
}

std::vector<Placement> PlantPlatform(const PlatformSite &site, const SafeFunction<bool(V3)> &free)
{
	std::vector<Placement> out;
	if (!site.land) return out;
	Random r(site.seed * 2 + 811);
	const bool desert = site.clime == Clime::Hot && site.dry, toy = site.clime == Clime::Toy;
	auto plant = [&](double u, double x) {
		Frame f = site.along(u);
		const V3 p = f.At({x, 0, 0});
		if (free && !free(p)) return;
		const double z = site.land(p);
		if (f.o.z - z > 3 || f.o.z - z < .3) return; // Not on a bridge or in a cutting.
		constexpr int MILD[] = {piece::GRASS, piece::MEADOW, piece::MEADOW, piece::FERN, piece::BUSH, piece::GRASS, piece::FLOWERS, piece::SEDGE}, DRY[] = {piece::DUNE_GRASS, piece::GORSE, piece::GRASS, piece::DUNE_GRASS, piece::ROCKS, piece::GRASS, piece::DUNE_GRASS, piece::GORSE}, SWEET[] = {piece::FLOWERS, piece::BUSH, piece::MEADOW, piece::FLOWERS, piece::GRASS, piece::MEADOW, piece::BUSH, piece::FLOWERS};
		f.o = {p.x, p.y, z - .03};
		out.push_back({(desert ? DRY : toy ? SWEET : MILD)[r.Below(8)], f.Turned(r.In(0, 2 * Pi)), r.In(.75, 1.25), {1, 1, 1}, {1, 1, 1}});
	};
	/* In groups: a wall with a plant every metre looks like a planter. */
	for (double k : {-1.0, 1.0}) if (!(k < 0 ? site.left : site.right)) for (double u = r.In(1, 6); u < site.length - 1; u += r.In(4.5, 11)) for (int i = r.Below(3) + 1; i > 0; i--) plant(std::clamp(u + r.Around(1.6), .5, site.length - .5), k * (site.width / 2 + r.In(.45, 1.1)));
	return out;
}

void CourtFit(CourtArt &a)
{
	constexpr double DEEP[] = {8.2, 8.2, 16, 26}, WIDE[] = {21, 21, 32, 46};
	const int size = std::clamp(a.size, 0, 3);
	a.x1 = a.x0 + DEEP[size]; a.half = WIDE[size] / 2;
}

/** The land below the paving. Where the land bends at the edge of the station, a large square goes over it, or grass would come through. */
static double CourtLand(const CourtArt &a, double x, double y)
{
	if (!a.ground) return 0;
	const double z = a.ground(x, y);
	return a.size > 0 ? std::max({z, a.ground(x - .6, y), a.ground(x + .6, y)}) : z;
}

/** Beds of grass in a square of our time: the middle, and half the length and width of each. In the way of walking there is none. */
static std::vector<std::array<double, 4>> CourtBeds(const CourtArt &a)
{
	if (a.year < 1985) return {};
	const double deep = a.x1 - a.x0, x = a.x0 + deep * .58, h = (a.seed + a.year / 25) % 2 ? a.half : -a.half; // Mirrored at one of two.
	if (a.size < 2) return {{x, -h * .58, deep * .22, a.half * .26}, {x, h * .58, deep * .22, a.half * .26}};
	if (a.size == 2) return {{x - 1, -h * .62, 3.6, 4.4}, {x + 1, h * .62, 3.6, 4.4}};
	return {{x - 5, -h * .68, 4.2, 5.2}, {x + 5, -h * .44, 3.6, 5.6}, {x + 5, h * .68, 4.2, 5.2}, {x - 5, h * .48, 3.6, 5.6}};
}

Shape PaveCourt(const CourtArt &a)
{
	Shape s;
	Random r(a.seed * 2 + 821);
	const bool desert = a.clime == Clime::Hot && a.dry;
	const Paint slab = Made(Surface::Stone, desert ? 0xD9BE8E : 0xC9BCA6, .92), dark = Made(Surface::Stone, desert ? 0xB99A6C : 0xA2968A, .92), kerb = Made(Surface::Stone, 0xDDD2BC, .9), gravel = Made(Surface::Stone, desert ? 0xCDAF7E : 0xC2B08E, .95);
	auto on = [&](double x, double y, double up) { return a.frame.At({x, y, CourtLand(a, x, y) + up}); };
	/* In parts of a metre, so that it follows the land and no grass comes through. */
	auto quad = [&](double x0, double x1, double y0, double y1, double up, const Paint &p) {
		const int n = std::max(1, static_cast<int>(std::ceil((x1 - x0) / 1.2))), m = std::max(1, static_cast<int>(std::ceil((y1 - y0) / 1.2)));
		for (int i = 0; i < n; i++) for (int j = 0; j < m; j++) {
			const double xa = x0 + (x1 - x0) * i / n, xb = x0 + (x1 - x0) * (i + 1) / n, ya = y0 + (y1 - y0) * j / m, yb = y0 + (y1 - y0) * (j + 1) / m;
			s.Quad(on(xa, ya, up), on(xb, ya, up), on(xb, yb, up), on(xa, yb, up), p);
		}
	};
	const double UP = a.Up();
	/* Until 1950 small stones with a lozenge, then large slabs in two tones, and since 1985 long strips that run to the door. */
	const int period = a.year < 1950 ? 0 : a.year < 1985 ? 1 : 2;
	const double stone_x = period == 0 ? 1.05 : period == 1 ? 2 : 3.2, stone_y = period == 0 ? 1.05 : period == 1 ? 2 : .8;
	const int nx = std::max(2, static_cast<int>(std::lround((a.x1 - a.x0) / stone_x))), ny = std::max(4, static_cast<int>(std::lround(a.half * 2 / stone_y)));
	const Paint pale = Made(Surface::Stone, desert ? 0xE6D2AC : period == 1 ? 0xD3CCBE : 0xD9D6CE, .85), grey = Made(Surface::Stone, desert ? 0xCBA877 : period == 1 ? 0xAFA497 : 0xB4B4B0, .85), line = Made(Surface::Stone, desert ? 0x9C7B52 : 0x77787A, .7);
	const double dx = (a.x1 - a.x0) / nx, dy = a.half * 2 / ny;
	for (int i = 0; i < nx; i++) for (int j = 0; j < ny; j++) {
		const double x0 = a.x0 + i * dx, y0 = -a.half + j * dy, cut = .012;
		quad(x0, x0 + dx, y0, y0 + dy, UP - .012, slab.Times(.6));
		if (period > 0) {
			const Paint p = period == 1 ? ((i + j) % 2 ? pale : grey) : j % 7 == 3 ? line : r.Chance(.28) ? grey : pale;
			quad(x0 + cut, x0 + dx - cut, y0 + cut, y0 + dy - cut, UP, p.Times(r.In(.95, 1.04)));
			continue;
		}
		/* A lozenge of darker stones in the middle, and a border. */
		const double at = std::abs(i + .5 - nx / 2.0) / (nx / 2.0) + std::abs(j + .5 - ny / 2.0) / (ny / 4.0);
		const bool rim = i == 0 || j == 0 || i == nx - 1 || j == ny - 1;
		quad(x0 + cut, x0 + dx - cut, y0 + cut, y0 + dy - cut, UP, (rim || (at > .7 && at < 1.05) ? dark : slab).Times(r.In(.93, 1.05)));
	}
	/* Its edge goes into the ground. */
	auto edge = [&](double x0, double y0, double x1, double y1) {
		const int n = std::max(1, static_cast<int>(std::hypot(x1 - x0, y1 - y0) / 1.05));
		const double l = std::hypot(x1 - x0, y1 - y0), ox = (y1 - y0) / l, oy = -(x1 - x0) / l; // Outwards, when one walks around it with the square at the left.
		for (int i = 0; i < n; i++) {
			const double xa = x0 + (x1 - x0) * i / n, ya = y0 + (y1 - y0) * i / n, xb = x0 + (x1 - x0) * (i + 1) / n, yb = y0 + (y1 - y0) * (i + 1) / n, w = .16;
			s.Quad(on(xa, ya, UP + .03), on(xa + ox * w, ya + oy * w, UP + .03), on(xb + ox * w, yb + oy * w, UP + .03), on(xb, yb, UP + .03), kerb.Times(r.In(.95, 1.03)));
			s.Quad(on(xa + ox * w, ya + oy * w, -.3), on(xb + ox * w, yb + oy * w, -.3), on(xb + ox * w, yb + oy * w, UP + .03), on(xa + ox * w, ya + oy * w, UP + .03), kerb.Times(.85));
		}
	};
	edge(a.x0, -a.half, a.x1, -a.half); edge(a.x1, -a.half, a.x1, a.half); edge(a.x1, a.half, a.x0, a.half);
	/* Beds: a low rim of pale stone to sit on, with a gentle hill of grass in it. */
	for (const auto &[bx, by, rx, ry] : CourtBeds(a)) {
		constexpr int N = 28, M = 3;
		const Paint grass = Made(Surface::Leaf, desert ? 0xC7A873 : a.clime == Clime::Hot ? 0x6FA544 : 0x86AE55, .95), rim = Made(Surface::Stone, 0xF1EDE4, .8);
		auto round = [&](int i, double f, double up) { const double t = 2 * Pi * i / N, c = std::cos(t), q = std::sin(t); return on(bx + rx * f * std::copysign(std::pow(std::abs(c), .7), c), by + ry * f * std::copysign(std::pow(std::abs(q), .7), q), up); };
		for (int i = 0; i < N; i++) {
			s.Quad(round(i, 1, 0), round(i + 1, 1, 0), round(i + 1, 1, .46), round(i, 1, .46), rim.Times(.94));
			s.Quad(round(i, 1, .46), round(i + 1, 1, .46), round(i + 1, .89, .46), round(i, .89, .46), rim);
			for (int m = 0; m < M; m++) { const double f0 = .89 * (M - m) / M, f1 = .89 * (M - m - 1) / M, z0 = .40 + .45 * m / M, z1 = .40 + .45 * (m + 1) / M; if (m < M - 1) s.Quad(round(i, f0, z0), round(i + 1, f0, z0), round(i + 1, f1, z1), round(i, f1, z1), grass); else s.Tri(round(i, f0, z0), round(i + 1, f0, z0), round(i, 0, z1), grass); }
		}
	}
	/* The path: gravel, with an uneven edge. */
	double gone = 0;
	for (size_t i = 0; i + 1 < a.path.size(); i++) {
		const V3 p = a.path[i], q = a.path[i + 1];
		const double l = std::hypot(q.x - p.x, q.y - p.y);
		const int n = std::max(1, static_cast<int>(std::ceil(l / 1.2)));
		if (l < .05) continue;
		const double sx = -(q.y - p.y) / l, sy = (q.x - p.x) / l;
		auto wide = [&](double u) { return 1.15 + .12 * std::sin(u * 1.7 + 1) + .08 * std::sin(u * 4.1); };
		for (int k = 0; k < n; k++) {
			const double u0 = l * k / n, u1 = l * (k + 1) / n, w0 = wide(gone + u0), w1 = wide(gone + u1), xa = p.x + (q.x - p.x) * k / n, ya = p.y + (q.y - p.y) * k / n, xb = p.x + (q.x - p.x) * (k + 1) / n, yb = p.y + (q.y - p.y) * (k + 1) / n;
			for (int m = 0; m < 4; m++) { const double v0 = -1 + m * .5, v1 = v0 + .5, z0 = m == 0 ? -.03 : .05, z1 = m == 3 ? -.03 : .05; s.Quad(on(xa + sx * v0 * w0, ya + sy * v0 * w0, z0), on(xb + sx * v0 * w1, yb + sy * v0 * w1, z0), on(xb + sx * v1 * w1, yb + sy * v1 * w1, z1), on(xa + sx * v1 * w0, ya + sy * v1 * w0, z1), gravel.Times(r.In(.93, 1.04) * (m == 0 || m == 3 ? .93 : 1))); }
		}
		gone += l;
	}
	return s;
}

TownLook BuildCourt(const CourtArt &a)
{
	TownLook out;
	Random r(a.seed * 2 + 823);
	const bool desert = a.clime == Clime::Hot && a.dry;
	const V3 white{1, 1, 1};
	auto put = [&](int which, double x, double y, double yaw, V3 tint, double scale, double up = -1) { if (up < 0) up = a.Up(); out.still.push_back({which, a.frame.Moved({x, y, CourtLand(a, x, y) + up}).Turned(yaw), scale, tint, {1, 1, 1}}); };
	const int tree = a.clime == Clime::Toy ? piece::LOLLY : a.clime == Clime::Hot ? piece::PALM : a.clime == Clime::Cold ? piece::BIRCH : r.Chance(.5) ? piece::BEECH : piece::APPLE;
	const int period = a.year < 1950 ? 0 : a.year < 1985 ? 1 : 2;
	const double x = a.x1 - 1.5, deep = a.x1 - a.x0, h = a.half;
	const bool warm = a.clime != Clime::Cold;
	auto lamp = [&](int which, double px, double py, double high) { put(which, px, py, 0, a.accent, 1); out.marks.push_back({Mark::Kind::Lamp, a.frame.At({px, py, CourtLand(a, px, py) + high}), 11}); };
	if (period == 0 && a.size < 2) {
		/* Two trees with a seat, a lamp at each corner, and the way in the middle stays free. */
		for (double k : {-1.0, 1.0}) {
			put(tree, x, k * (a.half - 4.2), r.In(0, 6), white, r.In(.8, .95)); put(piece::ROUND_BENCH, x, k * (a.half - 4.2), 0, white, 1);
			put(piece::PLATFORM_LAMP, a.x1 - .7, k * (a.half - .8), 0, a.accent, 1);
			out.marks.push_back({Mark::Kind::Lamp, a.frame.At({a.x1 - .7, k * (a.half - .8), (a.ground ? a.ground(a.x1 - .7, k * (a.half - .8)) : 0) + 3.2}), 11});
			put(r.Chance(.5) ? piece::PLANTER : piece::TUB, a.x1 - .8, k * 2.3, 0, white, 1);
			/* A hedge or flowers along the outside. */
			for (int i = 0; i < 3; i++) { const double at = a.x0 + 1.6 + i * (a.x1 - a.x0 - 3) / 2; put(desert ? piece::CLAY_JARS : i % 2 ? piece::FLOWERS : piece::BUSH, at, k * (a.half + .85), r.In(0, 6), white, r.In(.8, 1.1), 0); }
		}
		put(r.Chance(.5) ? piece::BIKE_STAND : piece::CART, a.x0 + 2.6, (r.Chance(.5) ? 1 : -1) * (a.half - 1.7), Pi / 2, white, 1);
	} else if (period == 0) {
		/* Something beautiful in the middle, trees with seats around it, and stalls at the sides. */
		const double mx = a.x0 + deep * .55;
		put(a.size == 3 ? piece::FOUNTAIN : OfWorld(piece::STATUE, a.clime, a.dry), mx, 0, 0, white, 1);
		const int rows = a.size == 3 ? 3 : 2;
		for (double k : {-1.0, 1.0}) {
			for (int i = 0; i < rows; i++) for (int j = 0; j < 2; j++) {
				const double px = a.x0 + 3 + (deep - 5.5) * i / (rows - 1), py = k * (h - 3.4 - j * (a.size == 3 ? 7.5 : 6));
				put(tree, px, py, r.In(0, 6), white, r.In(.85, 1.05)); put(piece::ROUND_BENCH, px, py, 0, white, 1);
			}
			for (double px : {a.x0 + 1.2, a.x1 - .8}) for (double py : {h - .8, h * .42}) lamp(piece::STREET_LAMP, px, k * py, 3.4);
			for (double px = a.x0 + 2; px < a.x1 - 1; px += 2.6) put(desert ? piece::CLAY_JARS : r.Chance(.5) ? piece::FLOWERS : piece::BUSH, px, k * (h + .7), r.In(0, 6), white, r.In(.8, 1.1), 0);
			for (int i = 0; i < 2; i++) put(piece::TUB, mx + (i ? 3.4 : -3.4), k * 3.6, 0, white, 1);
		}
		put(piece::AD_COLUMN, a.x1 - 2, h * .22, 0, white, 1);
		put(piece::KIOSK, a.x0 + deep * .5, -h * .42, Pi / 2, a.accent * 1.4, 1);
		if (a.size == 3) put(piece::CART, a.x0 + 4, h * .3, .6, white, 1);
	} else if (period == 1) {
		/* Trees in straight rows, long boxes of flowers, a clock, and seats in the sun. */
		const int n = a.size < 2 ? 2 : a.size == 2 ? 3 : 4;
		for (double k : {-1.0, 1.0}) {
			for (int i = 0; i < n; i++) { const double py = k * (h - 2 - i * (a.size < 2 ? std::min(4.5, h - 5) : 4.4)); put(tree, x - .2, py, r.In(0, 6), white, .62); put(piece::TREE_GRATE, x - .2, py, 0, white, 1); if (i + 1 < n) put(piece::BENCH, x - .4, py - k * 2.2, Pi, a.accent, 1); }
			if (a.size >= 2) for (double px = a.x0 + deep * .3; px < a.x1 - 4; px += 3.6) { put(piece::BOX_PLANTER, px, k * h * .48, Pi / 2, white, 1); put(piece::BOX_PLANTER, px, k * (h - 1), Pi / 2, white, 1); }
			for (double px = a.x0 + 1.4; px < a.x1; px += 7.2) lamp(piece::LAMP_SLIM, px, k * (h * .74), 5);
		}
		put(piece::STREET_CLOCK, a.x0 + deep * .6, 3.4, 0, white, 1);
		if (a.size >= 2) { put(piece::KIOSK, a.x0 + deep * .5, -h * .74, Pi / 2, a.accent * 1.4, 1); put(piece::AD_COLUMN, a.x0 + deep * .45, h * .3, 0, white, 1); }
		if (a.size == 3) put(piece::FOUNTAIN, a.x0 + deep * .55, 0, 0, white, 1);
		if (a.size >= 2 && warm) for (int i = 0; i < a.size * 2; i++) { const double px = a.x0 + 3 + i % 3 * 3.2, py = h * .6 + i / 3 * 3.2; put(piece::TABLE, px, py, r.In(0, 6), white, 1); put(piece::PARASOL, px, py, 0, a.accent * 1.4, 1); }
	} else {
		/* Hills of grass with light trees, low water jets that one may walk through, bicycles and tables. */
		const auto beds = CourtBeds(a);
		const int slim = a.clime == Clime::Toy ? piece::LOLLY : a.clime == Clime::Hot ? piece::PALM : piece::BIRCH;
		for (const auto &[bx, by, rx, ry] : beds) {
			const int trees = a.size < 2 ? 1 : 3;
			for (int i = 0; i < trees; i++) { const double t = i * 2.1 + by, f = trees == 1 ? 0 : .48; put(slim, bx + rx * f * std::cos(t), by + ry * f * std::sin(t), r.In(0, 6), white, r.In(.7, 1), .6); }
			for (int i = 0; i < (a.size < 2 ? 6 : 14); i++) { const double t = r.In(0, 2 * Pi), f = r.In(.3, .8); put(desert ? piece::DUNE_GRASS : i % 3 ? piece::MEADOW : piece::FLOWERS, bx + rx * f * std::cos(t), by + ry * f * std::sin(t), r.In(0, 6), white, r.In(.8, 1.2), .46); }
		}
		for (double k : {-1.0, 1.0}) {
			for (double px = a.x0 + 1.5; px < a.x1; px += 8) lamp(piece::LAMP_FLAT, px, k * 3.6, 5);
			for (int i = 0; i < 1 + a.size; i++) put(piece::BIKE_STAND, a.x0 + 1.2, k * (h - 1.5 - i * 1.6), 0, white, 1);
			if (a.size >= 2) for (int i = 0; i < 3; i++) { const double px = a.x1 - 2.6 - i * 2.9, py = k * (a.size == 3 ? 6.4 : 5.6); if (k > 0 && warm) { put(piece::TABLE, px, py, r.In(0, 6), white, 1); put(piece::PARASOL, px, py, 0, i % 2 ? white : a.accent * 1.4, 1); } }
		}
		if (a.size == 3) for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) put(piece::SPOUT, a.x0 + deep * .5 + (i - 1) * 2.1, (j - 1) * 2.1, 0, white, 1);
	}
	/* Lamps along a longer path. */
	double gone = 0;
	for (size_t i = 0; i + 1 < a.path.size(); i++) { const V3 p = a.path[i], q = a.path[i + 1]; const double l = std::hypot(q.x - p.x, q.y - p.y); if (l < .05) continue; for (double u = std::max(0.0, 12 - gone); u < l - 3; u += 16) { const double px = p.x + (q.x - p.x) * u / l - (q.y - p.y) / l * 1.7, py = p.y + (q.y - p.y) * u / l + (q.x - p.x) / l * 1.7; put(piece::PLATFORM_LAMP, px, py, std::atan2(q.y - p.y, q.x - p.x), a.accent, 1, 0); out.marks.push_back({Mark::Kind::Lamp, a.frame.At({px, py, CourtLand(a, px, py) + 3.1}), 11}); } gone += l; }
	return out;
}

std::vector<Placement> SampleStation(Shape &body, StationLook look, bool varied, uint64_t seed, Clime clime, bool dry)
{
	/* The middle between the first two tracks bends from y = 0 with its centre far to the left. */
	constexpr double RADIUS = 300, LENGTH = 110, TRACKS = 4.2, RAIL = .30;
	auto line = [](double x, double z) {
		return [x, z](double s) {
			const double a = (s - LENGTH / 2) / RADIUS;
			Frame f;
			f.o = {(RADIUS + x) * std::cos(a) - RADIUS, (RADIUS + x) * std::sin(a) + LENGTH / 2, z};
			return f.Turned(a);
		};
	};
	const double edge = EdgeDistance(RADIUS), top = RAIL + PLATFORM_HEIGHT;
	PlatformSite side, island;
	side.length = island.length = LENGTH;
	side.width = 4;
	island.width = 7;
	side.along = line(-TRACKS / 2 - edge - 2, top);
	island.along = line(TRACKS / 2 + edge + 3.5, top);
	island.left = true;
	side.canopy = .3;
	island.canopy = .6;
	side.seed = 5;
	island.seed = 6;
	side.stairs = island.stairs = {80};
	for (PlatformSite *p : {&side, &island}) if (varied) { p->varied = true; p->station = seed; p->clime = clime; p->dry = dry; p->accent = StationAccent(seed, clime); p->seed += seed * 16; }
	std::vector<Placement> all = BuildPlatform(side), more = BuildPlatform(island);
	all.insert(all.end(), more.begin(), more.end());
	more = BuildFootbridge(side.along(80), island.along(80), side.accent, varied ? clime : Clime::Mild, dry);
	all.insert(all.end(), more.begin(), more.end());

	StationArt site;
	site.look = look;
	site.seed = seed; site.varied = varied; site.clime = clime; site.dry = dry; site.accent = side.accent;
	const Frame at = side.along(LENGTH / 2);
	site.frame = at.Moved({-2 - 4.12, 0, -top}).Turned(Pi);
	site.floor = top - .12;
	const TownLook house = BuildStation(site);
	all.insert(all.end(), house.still.begin(), house.still.end());
	for (const Mover &m : house.moving) { Placement p = m.part; p.frame = MovedAt(m, 3.1); all.push_back(p); }
	for (const auto &[piece, s, x] : {std::tuple{static_cast<int>(piece::OAK), 24.0, -9.0}, {piece::BIRCH, 34, -13}, {piece::APPLE, 84, -9}, {piece::OAK, 96, -14}, {piece::POPLAR, 12, -14}, {piece::SPRUCE, 20, 24}, {piece::BIRCH, 45, 26}, {piece::OAK, 70, 27}, {piece::PINE, 95, 25}, {piece::HAZEL, 28, -7}, {piece::HAZEL, 88, 19}}) {
		/* Trees that grow there. */
		const int k = static_cast<int>(s) % 3; const bool bush = piece == piece::HAZEL;
		const int there = !varied || clime == Clime::Mild ? piece : clime == Clime::Cold ? (bush ? piece : k == 1 ? static_cast<int>(piece::SPRUCE) : k == 2 ? static_cast<int>(piece::PINE) : static_cast<int>(piece::BIRCH)) : clime == Clime::Toy ? (k ? static_cast<int>(piece::LOLLY) : static_cast<int>(piece::CONE)) : dry ? (k ? static_cast<int>(piece::CACTUS) : static_cast<int>(piece::PALM)) : k ? static_cast<int>(piece::PALM) : static_cast<int>(piece::JUNGLE);
		all.push_back({there, line(x - 6, 0)(s), bush && there != piece ? .6 : 1, {1, 1, 1}});
	}

	for (const PlatformSite &p : {side, island}) {
		const Shape b = PlatformBody(p);
		body.triangles.insert(body.triangles.end(), b.triangles.begin(), b.triangles.end());
	}
	/* Paving between the building and the platform, and simple tracks. */
	const Paint stone = Made(Surface::Stone, 0xCBB896, .92), ballast = Made(Surface::Stone, 0x8E8376, .95), sleeper = Made(Surface::Wood, 0x5B4636, .9), steel = Made(Surface::Metal, 0x9A9590, .35);
	for (int i = 0; i < 26; i++) {
		const double u = LENGTH / 2 - 13 + i, v = u + 1;
		auto on = [&](double s, double x) { return side.along(s).At({x, 0, 0}); };
		const V3 a = on(u, -7), b = on(v, -7), c = on(v, -2), d = on(u, -2), low{0, 0, -1.4};
		body.Quad(a, d, c, b, stone);
		body.Quad(b, b + low, a + low, a, stone.Times(.7));
	}
	for (double x : {-TRACKS / 2, TRACKS / 2, TRACKS / 2 + 2 * edge + 7}) {
		const auto track = line(x, 0);
		for (double s = -40; s < LENGTH + 40; s += 1) {
			auto on = [&](double u, double w, double z) { return track(u).At({w, 0, z}); };
			body.Quad(on(s, -1.45, .06), on(s, 1.45, .06), on(s + 1, 1.45, .06), on(s + 1, -1.45, .06), ballast);
			for (double k : {-.75, .75}) body.Beam(on(s, k, .23), on(s + 1, k, .23), {1, 0, 0}, .07, .14, steel, .01);
		}
		for (double s = -40; s < LENGTH + 40; s += .62) { const Frame f = track(s); body.Beam(f.At({-1.25, 0, .10}), f.At({1.25, 0, .10}), {0, 1, 0}, .25, .13, sleeper, .015); }
	}
	return all;
}

} // namespace rv::art
