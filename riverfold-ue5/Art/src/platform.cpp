// Riverfold: the rules that place things on a platform. Runs in the game.
#include "rvart/station.h"
#include <algorithm>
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
	for (double s : site.stairs) put(piece::STAIRS, s, 0, 0, site.accent);
	for (double s : site.stairs_back) put(piece::STAIRS, s, 0, Pi, site.accent);
	return out;
}

std::vector<Placement> BuildFootbridge(const Frame &a, const Frame &b, V3 accent)
{
	/* The landings are 1.8 m square, at the end of the stairs. */
	constexpr double PART = 2, LANDING = STAIRS_LENGTH - .9;
	const V3 p = a.At({0, LANDING, BRIDGE_HEIGHT}), q = b.At({0, LANDING, BRIDGE_HEIGHT}), way = Norm(q - p);
	const double length = Len(q - p) - 1.8;
	const int count = std::max(1, static_cast<int>(std::ceil(length / PART)));
	std::vector<Placement> out;
	for (int i = 0; i < count; i++) {
		Placement part;
		part.piece = piece::FOOTBRIDGE;
		part.frame.y = way;
		part.frame.x = Norm(Cross(way, {0, 0, 1}));
		part.frame.z = Cross(part.frame.x, part.frame.y);
		/* Parts overlap a little, each second one a hair higher. */
		part.frame.o = p + way * (.9 + length * (i + .5) / count) + V3{0, 0, i % 2 * .004};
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
	const Paint slab = Made(Surface::Stone, 0xD8C6A6, .92), wall = Made(Surface::Brick, 0xB9684C, .9), cap = Made(Surface::Stone, 0xE3D7C0, .9);
	const V3 t = Mix(slab.rgb, site.accent, .8);
	Paint runner = Made(Surface::Stone, 0xC98F6C, .92), border = Made(Surface::Stone, 0xE6D9BE, .92), tile = slab;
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
	return s;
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
	more = BuildFootbridge(side.along(80), island.along(80), side.accent);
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
