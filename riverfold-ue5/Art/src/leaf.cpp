// Riverfold: rules for bridges that open for ships.
#include "rvart/leaf.h"
#include "rvart/road.h"
#include "rvart/ship.h"
#include "rvart/train.h"
#include "rvart/way.h"
#include <algorithm>

namespace rv::art {

namespace {

constexpr V3 PLAIN{1, 1, 1};
constexpr double DECK_TOP = -.03, BOTTOM = 1.13; ///< Of the bridge beside it, and the width of a pier beside the bridge.

void Add(std::vector<Placement> &out, int piece, const Frame &f, V3 tint = PLAIN, V3 stretch = {1, 1, 1}, double scale = 1) { out.push_back({piece, f, scale, tint, stretch}); }

struct End {
	Frame hinge;   ///< At the edge of the gap: x into it, y to its left and z up, square to the road.
	Frame up;      ///< The same, but upright.
	double way;    ///< 1 at the first end.
	double slope;  ///< Of x.
	double long_;  ///< Metres of the leaf that turns here, or 0.
	bool left, right; ///< Seen along x.
};
void Ends(const LeafArt &a, End (&ends)[2])
{
	const V3 p = a.along(a.s - a.half).o, q = a.along(a.s + a.half).o;
	const double all = Len(q - p);
	const bool one = 2 * a.half <= LEAF_SINGLE;
	for (int i = 0; i < 2; i++) {
		End &e = ends[i];
		Frame f;
		f.o = i == 0 ? p : q;
		f.x = Norm(i == 0 ? q - p : p - q);
		f.y = Norm(Cross({0, 0, 1}, f.x));
		f.z = Cross(f.x, f.y);
		e.hinge = f;
		e.up = f;
		e.up.x = Norm({f.x.x, f.x.y, 0}); e.up.z = {0, 0, 1};
		e.way = i == 0 ? 1 : -1;
		e.slope = f.x.z / std::max(1e-6, std::hypot(f.x.x, f.x.y));
		e.long_ = one ? (i == 0 ? all : 0) : all / 2;
		e.left = i == 0 ? a.left : a.right; e.right = i == 0 ? a.right : a.left;
	}
}

struct Look { V3 paint; int rail; V3 rail_tint; int house; V3 wall; };
Look LookOf(const LeafArt &a)
{
	using Style = BridgeArt::Style;
	const int rail = piece::RAILING;
	switch (a.style) {
		case Style::Timber: { const V3 c = Rgb(0x8E4B36); return {c, rail, c, piece::LEAF_HOUSE_WOOD, Rgb(0xB9573F)}; }
		case Style::Steel: { const V3 c = Rgb(0x9C4A3A); return {c, rail, c, piece::LEAF_HOUSE_WOOD, Rgb(0xE9DFC8)}; }
		case Style::Concrete: return {Rgb(0x7FA9B5), piece::RAIL_PLAIN, PLAIN, piece::LEAF_HOUSE, Rgb(0xF3EDE0)};
		case Style::Stone: { const V3 c = Rgb(0x3F6E7A); return {c, rail, c, piece::LEAF_HOUSE, Rgb(0xF0DDB4)}; }
		default: { const V3 c = Rgb(0x4F7D70); return {c, rail, c, piece::LEAF_HOUSE, Rgb(0xF2E6CC)}; }
	}
}
/** What people walk on beside the gap. */
double Level(const LeafArt &a) { return a.road ? a.kerb : DECK_TOP - .10; }
/** The hinge lies as high as the highest thing that ends at the gap, so that nothing turns into the bridge behind it. */
double PivotOf(const LeafArt &a) { return a.road ? std::max(a.kerb, .02) : a.way == Way::Beam ? RAIL_HIGH + BEAM_HIGH : RAIL_HIGH; }

} // namespace

WorksLook BuildLeaf(const LeafArt &a)
{
	WorksLook out;
	End ends[2];
	Ends(a, ends);
	const double half = a.Side(), level = Level(a), sink = a.road ? 0 : -.10;
	const Look look = LookOf(a);
	auto ground = [&](V3 p) { const double z = a.ground ? a.ground(p.x, p.y) : -1e9; return z > -1e8 ? z : p.z - 12; };
	auto add = [&](int piece, const Frame &f, V3 tint = PLAIN, V3 stretch = {1, 1, 1}) { Add(out.still, piece, f, tint, stretch); };
	for (int n = 0; n < 2; n++) {
		const End &e = ends[n];
		const Frame &f = e.hinge, &u = e.up;
		const double drop = std::abs(e.slope) * 4.2 + .05;
		double low = -5.4;
		for (double x : {-LEAF_BACK, LEAF_FRONT}) for (double y : {-half - BOTTOM, 0.0, half + BOTTOM}) { const V3 p = u.At({x, y, 0}); low = std::min(low, ground(p) - f.o.z - 1.5); }
		/** Stone from `low` up to a height. */
		auto stack = [&](int piece, const Frame &at, double top, double foot, V3 size) {
			const int parts = std::max(1, static_cast<int>(std::lround((top - foot) / PIER_TALL)));
			for (int i = 0; i < parts; i++) add(piece, at.Moved({0, 0, foot + i * (top - foot) / parts}), PLAIN, {size.x, size.y, (top - foot) / parts / PIER_TALL});
		};
		const int across = std::max(1, static_cast<int>(std::lround(2 * half / PIER_WIDE)));
		const double wide = 2 * (half + .03) / across;
		const Frame turned = u.Turned(Pi / 2); // x across the bridge.
		const double brow = e.long_ > 0 ? -2.95 : -1.42; // Below the girders, or below the tip that rests here.
		for (int i = 0; i < across; i++) {
			const double y = (i + .5 - across / 2.0) * wide;
			stack(piece::PIER, turned.Moved({y, -(LEAF_FRONT - .5), 0}), brow, low, {wide / PIER_WIDE, .62, 1});
			add(piece::PIER_CAP, turned.Moved({y, -(LEAF_FRONT - .5), brow}), PLAIN, {wide / PIER_WIDE, .58, 1});
			stack(piece::PIER, turned.Moved({y, LEAF_BACK - .52, 0}), sink - .48 - std::abs(e.slope) * 6, low, {wide / PIER_WIDE, .62, 1});
			if (!std::isnan(a.water)) { const double w = a.water - f.o.z, tall = std::min(1.0, (-3.25 - w) / 1.5); if (tall > .3) add(piece::LEAF_FENDER, turned.Moved({y, -LEAF_FRONT - .06, w}), PLAIN, {wide / PIER_WIDE, 1, tall}); }
		}
		add(piece::LEAF_PIT, u.Moved({-1.8, 0, std::max(low, -5.35)}), PLAIN, {1, 2 * (half + .02), 1});
		/* The bridge goes on above it. */
		add(piece::BRIDGE_FLOOR, f.Turned(-Pi / 2).Moved({0, -LEAF_BACK / 2, sink}), PLAIN, {(half + .02) / 2.2, LEAF_BACK / FLOOR_LONG, .3});
		add(piece::LEAF_TIP, f.Moved({-.02, 0, sink}), look.paint, {1, (half - .05) / 2.2, .55});
		if (a.road) add(piece::LEAF_JOINT, f, PLAIN, {1, 2 * a.asphalt / 4.4, 1});
		for (double k : {1.0, -1.0}) {
			if (a.road) add(piece::LEAF_SILL, f.Moved({0, k * (a.asphalt + (half - a.asphalt) / 2), a.kerb}), PLAIN, {1, half - a.asphalt, 1});
			const bool room = k > 0 ? e.left : e.right;
			/** On the edge of the bridge, or on that of the pier: x outwards. */
			auto edge = [&](double x, double y, double z) { Frame g = f.Moved({x, k * y, z}); return g.Turned(k * Pi / 2); };
			if (!room) { for (int i = 0; i < 3; i++) add(look.rail, edge(-5 + i * 2, half, sink), look.rail_tint); continue; }
			const Frame wall = u.Moved({-1.8, k * (half + .03 + .55), 0});
			stack(piece::LEAF_WALL, k > 0 ? wall : wall.Turned(Pi), level - drop, low, {1, 1, 1});
			const Frame top = f.Moved({-1.8, k * (half + .03 + .55), level});
			add(piece::LEAF_COPING, k > 0 ? top : top.Turned(Pi));
			const bool house = n == (a.right ? 0 : 1) && k < 0;
			const double out_ = half + BOTTOM;
			for (int i = 0; i < 4; i++) { const double x = -4.9 + i * 2; if (house && x > -3.8 && x < -.2) continue; add(piece::PARAPET, edge(x, out_, level + .07), PLAIN, {1, .985, 1}); }
			for (double x : {-LEAF_BACK + .05, LEAF_FRONT - .30}) add(piece::PARAPET_POST, edge(x, out_, level));
			/* Across both ends of it. */
			for (double x : {-LEAF_BACK, LEAF_FRONT}) add(piece::PARAPET, f.Moved({x, k * (half + .38), level + .07}).Turned(x < 0 ? Pi : 0), PLAIN, {1, .34, 1});
			const Frame light = edge(LEAF_FRONT - .30, out_ - .18, level + 1.46);
			add(piece::LEAF_LIGHT, light);
			const double post = half + .40;
			if (a.road) add(piece::GATE_POST, k > 0 ? u.Moved({-4, post, level}).Turned(Pi) : u.Moved({-4, -post, level}));
			add(piece::LEAF_WARN, u.Moved({-4.75, k * post, level}).Turned(Pi));
			if (house) {
				const Frame home = u.Moved({-1.9, -(out_ + 1.72), 0});
				double foot = low;
				for (double x : {-1.7, 1.7}) for (double y : {-1.7, 1.7}) foot = std::min(foot, ground(home.At({x, y, 0})) - f.o.z - 1.5);
				stack(piece::PIER, home, level - .25, foot, {3.3 / PIER_WIDE, 3.3 / 1.6, 1});
				add(piece::PIER_CAP, home.Moved({0, 0, level - .25}), PLAIN, {3.3 / PIER_WIDE, 3.3 / 1.6, 1});
				add(look.house, home.Moved({0, 0, level}).Turned(Pi / 2), look.wall);
				out.marks.push_back({Mark::Kind::Lamp, home.At({0, 0, level + 2.1}), 8});
				out.marks.push_back({Mark::Kind::Lamp, home.At({-.95, 1.8, level + 2.2}), 6});
			}
		}
		if (!a.road) continue;
		/* Lanterns where the bridge meets the pier. */
		for (double k : {1.0, -1.0}) if (k > 0 ? e.left : e.right) { add(piece::PARAPET_LAMP, f.Moved({-LEAF_BACK + .05, k * (half + BOTTOM - .17), level + 1.47})); out.marks.push_back({Mark::Kind::Lamp, f.At({-LEAF_BACK + .05, k * (half + BOTTOM - .17), level + 3.3}), 12}); }
	}
	return out;
}

void PoseLeaf(const LeafArt &a, double up, double shut, double time, std::vector<Placement> &out)
{
	End ends[2];
	Ends(a, ends);
	const Look look = LookOf(a);
	const double half = a.Side(), sink = a.road ? 0 : -.10, pivot = PivotOf(a), t = std::clamp(up, 0.0, 1.0), angle = LEAF_ANGLE * t * t * (3 - 2 * t), arm = std::clamp(shut, 0.0, 1.0);
	auto add = [&](int piece, const Frame &f, V3 tint = PLAIN, V3 stretch = {1, 1, 1}, double scale = 1) { Add(out, piece, f, tint, stretch, scale); };
	const bool one = ends[1].long_ == 0;
	for (const End &e : ends) if (e.long_ > 0) {
		const Frame f = e.hinge.Moved({0, 0, pivot}).Tipped(-angle).Moved({0, 0, -pivot});
		const double L = e.long_ - (one ? .03 : .015);
		const double deep = std::clamp(L / 22, .62, 1.05);
		/** Pieces that follow each other. */
		auto row = [&](int piece, double unit, double x0, double y, double z, V3 tint, double wide) { const int count = std::max(1, static_cast<int>(std::lround((L - x0) / unit))); for (int i = 0; i < count; i++) add(piece, f.Moved({x0 + (i + .5) * (L - x0) / count, y, z}), tint, {(L - x0) / count / unit, wide, 1}); };
		row(piece::LEAF_CROSS, 4, 0, 0, sink, look.paint, half / 2.2);
		for (double k : {1.0, -1.0}) {
			add(piece::LEAF_GIRDER, f.Moved({0, k * (half - .32), sink}), look.paint, {L / 22, 1, deep});
			add(piece::LEAF_TAIL, f.Moved({0, k * (half - .32), 0}), look.paint);
			const int rails = std::max(1, static_cast<int>(std::lround((L - 1) / RAIL_LONG)));
			for (int i = 0; i < rails; i++) {
				const double x = 1 + (i + .5) * (L - 1) / rails;
				const Frame g = f.Moved({x, k * half, sink}).Turned(k * Pi / 2);
				add(look.rail, g, look.rail_tint, {1, (L - 1) / rails / RAIL_LONG, 1});
				if (look.rail == piece::RAILING) add(piece::RAILING_POST, g.Moved({0, k * (L - 1) / rails / 2 * (i == 0 ? .96 : 1), 0}), look.rail_tint);
			}
		}
		add(piece::LEAF_WEIGHT, f, look.paint, {1, 2 * (half - .62), 1});
		add(piece::LEAF_TIP, f.Moved({L, 0, sink}), look.paint, {1, (half - .1) / 2.2, 1});
		if (a.road) {
			row(piece::LEAF_ROAD, 4, 0, 0, 0, a.surface, a.asphalt);
			for (double k : {1.0, -1.0}) row(piece::LEAF_WALK, 4, 0, k * (a.asphalt + (half - a.asphalt) / 2), a.kerb, PLAIN, half - a.asphalt);
			for (double y : a.lines) row(piece::LEAF_LINE, 4, 0, y * e.way, 0, PLAIN, 1);
			for (double y : a.dashes) { const int count = std::max(1, static_cast<int>(std::lround(L / 6))); for (int i = 0; i < count; i++) add(piece::LEAF_LINE, f.Moved({(i + .5) * L / count, y * e.way, 0}), PLAIN, {.6, 1, 1}); }
			for (double y : a.rails) row(piece::LEAF_TRAM, 4, 0, y * e.way, 0, PLAIN, 1);
		} else if (a.way == Way::Rails) row(piece::LEAF_RAILS, 4, 0, 0, 0, PLAIN, 1);
		else if (a.way == Way::Beam) { const int count = std::max(1, static_cast<int>(std::lround(L / 2))); for (int i = 0; i < count; i++) add(piece::LIFT_BEAM, f.Moved({(i + .5) * L / count, 0, RAIL_HIGH}), PLAIN, {L / count, 1, 1}); }
		else row(piece::LEAF_GLIDE, 4, 0, 0, RAIL_HIGH, PLAIN, 1);
	}
	/* Barriers, their lamps, and those for ships. */
	const bool on = shut > .01, first = std::fmod(time, 1.0) < .5, open = up > .995;
	const V3 red = Rgb(0xFF4A38), green = Rgb(0x4CFF9A), no_red = Rgb(0x55201B), no_green = Rgb(0x1E4A34);
	const double level = Level(a), post = half + .40;
	for (const End &e : ends) for (double k : {1.0, -1.0}) {
		if (!(k > 0 ? e.left : e.right)) continue;
		if (a.road) { const Frame g = k > 0 ? e.up.Moved({-4, post, level}).Turned(Pi) : e.up.Moved({-4, -post, level}); add(piece::GATE_ARM, g.Moved({0, 0, 1.12}).Rolled((1 - arm) * Pi * .47), PLAIN, {1, (post - .2) / 6.75, 1}); }
		const Frame warn = e.up.Moved({-4.75, k * post, level}).Turned(Pi);
		for (int i = 0; i < 2; i++) add(piece::ROAD_LENS, warn.Moved({.09, i ? .17 : -.17, 2.25}), on && (i == 0) == first ? red : no_red);
		const Frame light = e.hinge.Moved({LEAF_FRONT - .30, k * (half + BOTTOM - .18), level + 1.46}).Turned(k * Pi / 2);
		add(piece::ROAD_LENS, light.Moved({.165, 0, 1.02}), open ? green : no_green, {1, 1, 1}, 1.25);
		add(piece::ROAD_LENS, light.Moved({.165, 0, 1.38}), open ? no_red : red, {1, 1, 1}, 1.25);
	}
}

/* ---- Samples. ---- */

std::vector<Placement> SampleLeaf(int which, Shape &body)
{
	using Style = BridgeArt::Style;
	std::vector<Placement> out;
	const Paint water = Made(Surface::Glass, 0x4F8FA0, .12), bank = Made(Surface::Plain, 0x7FA552, .95), bed = Made(Surface::Plain, 0x6E7A5C, .95), stone = Made(Surface::Stone, 0x9C9182, .95), steel = Made(Surface::Metal, 0x9A9590, .35), wood = Made(Surface::Wood, 0x6B5240, .9), asphalt = Made(Surface::Stone, 0x8D867C, .95), pavement = Made(Surface::Stone, 0xCBB896, .92), white = Made(Surface::Plain, 0xF1EEE4, .8);
	auto land = [](double, double y) { const double d = std::abs(y), t = std::clamp((d - 42) / 18, 0.0, 1.0); return -9 + 8.7 * t * t * (3 - 2 * t) + (t > .99 ? 0 : .3 * std::sin(y * .4)); };
	for (int i = 0; i < 40; i++) for (int j = 0; j < 60; j++) {
		const double x0 = -80 + i * 4, x1 = x0 + 4, y0 = -90 + j * 3, y1 = y0 + 3;
		body.Quad({x0, y0, land(x0, y0)}, {x1, y0, land(x1, y0)}, {x1, y1, land(x1, y1)}, {x0, y1, land(x0, y1)}, land(x0, (y0 + y1) / 2) > -4.6 ? bank : bed);
	}
	body.Quad({-80, -60, -5}, {80, -60, -5}, {80, 60, -5}, {-80, 60, -5}, water);
	auto bridge = [&](double x, LeafArt a, Style style, double up, double shut) {
		a.style = style;
		a.along = [=](double s) { Frame f; f.o = {x, s, .3}; f.x = {0, 1, 0}; f.y = {-1, 0, 0}; return f; };
		a.water = -5; a.ground = land;
		BridgeArt b;
		b.road = a.road; b.style = style; b.along = a.along; b.from = -56; b.to = 56; b.ground = land; b.half = a.Side(); b.gaps = {{a.s, a.half}};
		for (const Placement &p : BuildBridge(b).still) out.push_back(p);
		for (const Placement &p : BuildLeaf(a).still) out.push_back(p);
		PoseLeaf(a, up, shut, .2, out);
		for (double k : {-1.0, 1.0}) {
			const double from = k < 0 ? -88 : a.s + a.half, to = k < 0 ? a.s - a.half : 88;
			auto strip = [&](double y0, double y1, double z, const Paint &p) { const Frame f = a.along(from), g = a.along(to); body.Quad(f.At({0, y0, z}), g.At({0, y0, z}), g.At({0, y1, z}), f.At({0, y1, z}), p); };
			if (a.road) {
				strip(-a.asphalt, a.asphalt, 0, asphalt);
				for (double q : {-1.0, 1.0}) { strip(q > 0 ? a.asphalt : -a.asphalt - a.side, q > 0 ? a.asphalt + a.side : -a.asphalt, a.kerb, pavement); const Frame f = a.along(from), g = a.along(to); const V3 p0 = f.At({0, q * a.asphalt, 0}), p1 = g.At({0, q * a.asphalt, 0}), h{0, 0, a.kerb}; if (q > 0) body.Quad(p0, p0 + h, p1 + h, p1, pavement); else body.Quad(p1, p1 + h, p0 + h, p0, pavement); }
				for (double y : a.rails) for (double q : {-.77, .77}) strip(y + q - .035, y + q + .035, .012, steel);
				for (double y : a.lines) strip(y - .06, y + .06, .008, white);
				for (double s = from; s + 2 < to; s += 6) for (double y : a.dashes) { const Frame f = a.along(s), g = a.along(s + 2); body.Quad(f.At({0, y - .06, .008}), g.At({0, y - .06, .008}), g.At({0, y + .06, .008}), f.At({0, y + .06, .008}), white); }
			} else {
				strip(-2.1, 2.1, -.12, stone);
				if (a.way == Way::Rails) {
					for (double q : {-.75, .75}) body.Beam(a.along(from).At({0, q, .07}), a.along(to).At({0, q, .07}), {1, 0, 0}, .07, .16, steel, .012);
					for (double s = from + .3; s < to; s += .65) body.Beam(a.along(s).At({0, -1.3, -.08}), a.along(s).At({0, 1.3, -.08}), {0, 1, 0}, .26, .13, wood, .015);
				} else { WayArt w; w.way = a.way; w.along = a.along; w.from = from; w.to = to; w.bed = [](double) { return WayBed::Bridge; }; PaveWay(w, body); for (const Placement &p : DressWay(w)) out.push_back(p); }
			}
		}
	};
	const double up = which == 0 ? 0 : which == 1 ? .5 : 1;
	LeafArt street; street.road = true; street.half = 13;
	LeafArt track; track.half = 24;
	if (which < 3) { bridge(-16, street, Style::Stone, up, which ? 1 : 0); bridge(12, track, Style::Iron, up, which ? 1 : 0); }
	else if (which == 3) { LeafArt avenue; avenue.road = true; avenue.half = 26; avenue.asphalt = 7; avenue.side = 3; avenue.dashes = {-3.5, 3.5}; avenue.lines = {-.12, .12}; avenue.rails = {-1.75, 1.75}; bridge(-8, avenue, Style::Steel, .8, 1); LeafArt path; path.road = true; path.asphalt = 1.1; path.side = .3; path.kerb = .02; path.dashes = {}; path.half = 12; bridge(24, path, Style::Timber, .35, 1); }
	else { LeafArt country; country.road = true; country.asphalt = 3.6; country.side = 1.2; country.kerb = .02; country.half = 14; bridge(-16, country, Style::Timber, 1, 1); LeafArt mono; mono.way = Way::Beam; mono.half = 20; bridge(6, mono, Style::Concrete, .6, 1); LeafArt glide = mono; glide.way = Way::Glide; bridge(28, glide, Style::Concrete, 0, 0); }
	Random r(31);
	for (int i = 0; i < 60; i++) { const double x = r.Around(76), y = r.In(62, 88) * (i % 2 ? 1 : -1), size = r.In(.7, 1.1); constexpr int WHAT[] = {piece::OAK, piece::BIRCH, piece::HAZEL, piece::HAZEL, piece::ROCKS}; const int pick = r.Below(5); if ((x > -27 && x < 33)) continue; Frame f; f.o = {x, y, land(x, y)}; Add(out, WHAT[pick], f.Turned(x), PLAIN, {1, 1, 1}, size); }
	return out;
}

} // namespace rv::art
