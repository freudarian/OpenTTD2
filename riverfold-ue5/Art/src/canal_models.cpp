// Riverfold: models of canals, locks and aqueducts. Sides have x to the land and y along the water. z = 0 is the water, unless it says otherwise.
#include "hull.h"
#include "rvart/canal.h"

namespace rv::art {

namespace {

using namespace colour;

const Paint Wall = Made(Surface::Stone, 0xFFFFFF, .85, true), Gravel = Made(Surface::Stone, 0xD8C6A0, .95), Tar = Made(Surface::Wood, 0x3B3430, .7), White_ = Made(Surface::Plain, 0xF6F1E4, .5), Red = Made(Surface::Plain, 0xC23B2C, .5), Rope = Made(Surface::Cloth, 0xCDB183, .9), Steel = Made(Surface::Metal, 0xFFFFFF, .5, true), Concrete = Made(Surface::Stone, 0xFFFFFF, .85, true), Moss = Made(Surface::Leaf, 0x7E9446, .9), Rail_ = Made(Surface::Metal, 0x3E5A52, .45);

/* ---- Canals. ---- */

/** The stones of canals and locks, which DressStone colours for each world. */
Paint Tinted(Paint p) { p.tinted = true; return p; }
const Paint Rough = Tinted(Rubble), Ashlar_ = Tinted(Limestone);

/** 4 m of the edge: long stones, a wall below them, and a path of gravel. */
void Edge(Shape &s, bool old, uint64_t seed)
{
	Random r(seed);
	for (int row = 0; row < 4; row++) {
		const double z1 = .28 - row * .42, z0 = z1 - .42;
		double y = -2;
		while (y < 1.99) {
			double end = y + r.In(.55, 1.05);
			if (2 - end < .35) end = 2;
			s.Box({-.12 - r.In(0, .05), y + .008, z0 + .008}, {.55, end - .008, z1 - .008}, Vary(row > 0 && z0 < .1 ? Rough.Times(.72) : Rough, r, .12), .03);
			y = end;
		}
	}
	for (int i = 0; i < 4; i++) {
		const double y = -2 + i;
		const double drop = old ? r.In(0, .06) : 0, out = old ? r.Around(.04) : 0;
		if (old && i == 2) { s.Box({-.05, y + .02, .22}, {.60, y + .98, .47}, Vary(Ashlar_.Times(.85), r, .08), .05); continue; }
		s.Box({-.20 + out, y + .008, .27 - drop}, {.62 + out, y + .992, .66 - drop}, Vary(old ? Ashlar_.Times(.88) : Ashlar_, r, .06), .05);
	}
	/* The path, a bit higher in its middle, with stones that lie loose on it. */
	const double x[] = {.60, 1.1, 2.0, 2.9, 3.45}, z[] = {.61, .66, .69, .66, .56};
	for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) { const double y0 = -2 + j, y1 = y0 + 1; s.Quad({x[i], y0, z[i]}, {x[i + 1], y0, z[i + 1]}, {x[i + 1], y1, z[i + 1]}, {x[i], y1, z[i]}, Gravel.Times(i == 1 || i == 2 ? 1 : .94)); }
	for (int i = 0; i < 46; i++) { const double px = r.In(.75, 3.3), py = r.Around(1.95), q = r.In(.012, .035); s.Blob({px, py, .67}, {q * 1.3, q, q * .8}, 5, Vary(Gravel, r, .2)); }
	/* Grass that hangs over from the land. */
	for (int i = 0; i < 34; i++) { const V3 p{r.In(3.15, 3.6), r.Around(1.95), .57}; for (int j = 0; j < 4; j++) Leaf(s, p, Norm({r.Around(.6) - .25, r.Around(.6), 1}), {0, 1, 0}, r.In(.12, .28), .022, Vary(Green, r, .2)); }
	if (!old) return;
	for (int i = 0; i < 12; i++) { const V3 p{r.In(-.18, .5), r.Around(1.9), r.Chance(.5) ? .55 : .30}; s.Blob(p, {r.In(.05, .12), r.In(.08, .2), r.In(.03, .07)}, 8, Vary(Moss, r, .15)); }
	for (int i = 0; i < 16; i++) { const V3 p{r.In(-.16, -.10), r.Around(1.9), r.In(.1, .45)}; for (int j = 0; j < 4; j++) Leaf(s, p, Norm({-1, r.Around(.8), r.In(-.2, .9)}), {0, 0, 1}, r.In(.10, .22), .05, Vary(DeepGreen, r, .2)); }
}

/** 4 m of the edge with steps down to the water. */
void Steps(Shape &s)
{
	Random r(9110);
	for (double k : {-1.0, 1.0}) {
		s.Box({-.25, k * 1.65 - .35, -1.4}, {1.75, k * 1.65 + .35, .60}, Vary(Rough, r, .05), .04);
		s.Box({-.30, k * 1.65 - .38, .58}, {1.80, k * 1.65 + .38, .72}, Vary(Ashlar_, r, .05), .04);
		s.Bar({-.05, k * 1.65, .70}, {-.05, k * 1.65, 1.45}, .045, .035, 10, Iron); s.Blob({-.05, k * 1.65, 1.50}, {.075, .075, .075}, 12, Brass);
	}
	for (int i = 0; i < 7; i++) s.Box({-.2 + i * .28, -1.32, -1.4}, {i == 6 ? 1.8 : .14 + i * .28, 1.32, -.95 + (i + 1) * .23}, Vary(Ashlar_.Times(i < 4 ? .75 : 1), r, .05), .03);
	const double x[] = {1.7, 2.3, 2.9, 3.45}, z[] = {.655, .69, .66, .56};
	for (int i = 0; i < 3; i++) s.Quad({x[i], -2, z[i]}, {x[i + 1], -2, z[i + 1]}, {x[i + 1], 2, z[i + 1]}, {x[i], 2, z[i]}, Gravel);
	for (int i = 0; i < 24; i++) { const V3 p{r.In(3.15, 3.6), r.Around(1.95), .57}; for (int j = 0; j < 4; j++) Leaf(s, p, Norm({r.Around(.6) - .25, r.Around(.6), 1}), {0, 1, 0}, r.In(.12, .28), .022, Vary(Green, r, .2)); }
}

void Post(Shape &s)
{
	/* To tie up a boat, with a rope around it. z = 0 is the ground. */
	s.Lathe({0, 0, -.3}, {{.17, 0}, {.17, .3}, {.13, .36}, {.12, .78}, {.17, .84}, {.18, .94}, {.12, 1.0}, {0, 1.02}}, 18, Iron);
	std::vector<V3> rope;
	for (int i = 0; i <= 54; i++) { const double t = i * Pi / 9; rope.push_back({.155 * std::cos(t), .155 * std::sin(t), .14 + .16 * i / 54}); }
	for (int i = 1; i <= 24; i++) { const double t = i * Pi / 12, q = .155 + .012 * i; rope.push_back({q * std::cos(t), q * std::sin(t), std::max(.03, .30 - .05 * i)}); }
	s.Tube(rope, .022, .022, 7, Rope);
}

void Milestone(Shape &s)
{
	/* x looks to the water. */
	std::vector<V3> o{{0, -.19, -.3}, {0, .19, -.3}, {0, .19, .55}};
	for (int i = 1; i < 10; i++) { const double t = Pi * i / 10; o.push_back({0, .19 * std::cos(t), .55 + .19 * std::sin(t)}); }
	o.push_back({0, -.19, .55});
	s.Plate(o, -.09, .09, Limestone);
	s.Box({.085, -.12, .30}, {.10, .12, .56}, White_, .004);
	for (int i = 0; i < 2; i++) s.Box({.099, -.07 + i * .08, .36}, {.106, -.02 + i * .08, .50}, Iron, .002);
}

void Lilies(Shape &s)
{
	Random r(9130);
	for (int i = 0; i < 15; i++) {
		const double a = r.In(0, 2 * Pi), d = std::sqrt(r.Unit()), x = 1.0 * d * std::cos(a), y = 1.5 * d * std::sin(a), q = r.In(.13, .24), t = r.In(0, 2 * Pi);
		const Paint p = Vary(Made(Surface::Leaf, 0x6FA044, .5), r, .15);
		constexpr int N = 14; // A round leaf with a cut in it.
		for (int j = 0; j < N; j++) { const double b = t + .22 + (2 * Pi - .44) * j / N, c = t + .22 + (2 * Pi - .44) * (j + 1) / N, z = .012 + .004 * i / 15; s.Tri({x, y, z}, {x + q * std::cos(b), y + q * std::sin(b), z + .010}, {x + q * std::cos(c), y + q * std::sin(c), z + .010}, p); }
		if (i % 4 == 0) for (int ring = 0; ring < 2; ring++) for (int j = 0; j < 8; j++) { const double b = 2 * Pi * j / 8 + ring * .4; Leaf(s, {x, y, .03 + ring * .02}, Norm({std::cos(b), std::sin(b), .5 + ring * .9}), {0, 0, 1}, .13 - ring * .03, .05, Made(Surface::Leaf, ring == 0 ? 0xF3B9CC : 0xFBE3EA, .6)); }
		if (i % 4 == 0) s.Blob({x, y, .07}, {.025, .025, .03}, 8, Made(Surface::Plain, 0xF2C230, .6));
	}
}

void Duck(Shape &s)
{
	/* It swims to x. Its head takes the tint, so that there are green and brown ones. */
	const Paint body = Made(Surface::Plain, 0xB9A58C, .8), dark = Made(Surface::Plain, 0x6A5344, .8), head = Made(Surface::Plain, 0xFFFFFF, .4, true);
	s.Blob({0, 0, .055}, {.21, .115, .095}, 18, body);
	s.Blob({.12, 0, .075}, {.095, .09, .085}, 14, dark);
	for (double k : {-1.0, 1.0}) { s.Blob({-.03, k * .085, .10}, {.145, .035, .06}, 14, dark.Times(1.2)); s.Box({-.09, k * .115 - .008, .085}, {-.02, k * .115 + .008, .115}, Made(Surface::Plain, 0x3F5FA8, .4), .004); s.Blob({.225, k * .042, .262}, {.009, .006, .009}, 6, Made(Surface::Plain, 0x120E0C, .2)); }
	s.Bar({-.17, 0, .09}, {-.29, 0, .17}, .05, .008, 8, dark);
	s.Bar({.15, 0, .10}, {.19, 0, .22}, .050, .042, 12, head);
	s.Lathe({.166, 0, .150}, {{.049, -.012}, {.053, 0}, {.049, .012}}, 12, White_);
	s.Blob({.205, 0, .250}, {.062, .050, .052}, 14, head);
	s.Beam({.25, 0, .240}, {.325, 0, .232}, {0, 1, 0}, .045, .016, Made(Surface::Plain, 0xE8A93A, .4), .006);
}

/* ---- Locks. The heights of these are given by the rules. ---- */

/** Blocks of a wall, 5 m along y and 2 m high from z = 0. x = 0 is its face, and the water lies at smaller x. */
void LockWall(Shape &s)
{
	Random r(9200);
	for (int row = 0; row < 4; row++) {
		double y = -2.5 + (row % 2 == 0 ? 0 : -.01);
		for (int i = 0; y < 2.49; i++) {
			double end = std::min(y + (row % 2 == 0 ? 1.25 : i == 0 ? .635 : 1.25), 2.5);
			if (2.5 - end < .3) end = 2.5;
			s.Box({r.In(0, .025), std::max(y, -2.5) + .008, row * .5 + .008}, {.75, end - .008, row * .5 + .492}, Vary(Wall, r, .09), .035);
			y = end;
		}
	}
	s.Quad({.06, 2.5, 0}, {.06, -2.5, 0}, {.06, -2.5, 2}, {.06, 2.5, 2}, Wall.Times(.5)); // Mortar.
}
void LockCoping(Shape &s)
{
	/* 5 m along y. z = 0 is its top. */
	Random r(9210);
	for (int i = 0; i < 4; i++) s.Box({-.10, -2.5 + i * 1.25 + .008, -.40}, {.95, -2.5 + (i + 1) * 1.25 - .008, 0}, Vary(Ashlar_, r, .05), .06);
	for (int i = 0; i < 8; i++) for (int j = 0; j < 4; j++) s.Box({.95 + j * .5125 + .006, -2.5 + i * .625 + .006, -.20}, {.95 + (j + 1) * .5125 - .006, -2.5 + (i + 1) * .625 - .006, -.02 + r.In(0, .012)}, Vary(Rough, r, .12), .02);
	for (int i = 0; i < 30; i++) { const V3 p{r.In(2.95, 3.25), r.Around(2.45), -.06}; for (int j = 0; j < 4; j++) Leaf(s, p, Norm({r.Around(.6) - .2, r.Around(.6), 1}), {0, 1, 0}, r.In(.10, .24), .022, Vary(Green, r, .2)); }
}
/** Corner of dressed stone, 1 m high. */
void Quoin(Shape &s)
{
	Random r(9220);
	s.Box({-.06, -.48, .008}, {.80, .48, .492}, Vary(Ashlar_.Times(.93), r, .05), .04);
	s.Box({-.06, -.40, .508}, {.80, .40, .992}, Vary(Ashlar_.Times(.93), r, .05), .04);
}
void Ladder(Shape &s)
{
	/* 1 m of it. x = 0 is the wall. */
	for (double y : {-.21, .21}) { s.Bar({-.09, y, 0}, {-.09, y, 1}, .022, .022, 8, Iron, false); s.Bar({-.09, y, .5}, {.05, y, .5}, .016, .016, 6, Iron); }
	for (int i = 0; i < 3; i++) s.Bar({-.09, -.21, .17 + i * .333}, {-.09, .21, .17 + i * .333}, .017, .017, 8, Iron);
}
void LockFloor(Shape &s)
{
	/* From x = -1 to 1 across, 5 m along y. z = 0 is its top. */
	Random r(9230);
	for (int i = 0; i < 4; i++) for (int j = 0; j < 5; j++) s.Box({-1 + i * .5 + .002, -2.5 + j + .01, -.3}, {-1 + (i + 1) * .5 - .002, -1.5 + j - .01, 0}, Vary(Rough.Times(.6), r, .12), .01);
}

constexpr double LEAF_LONG = 6.677; ///< Of a gate, from its hinge to the other one.
/** 2 m of a gate. x goes from its hinge to its end, y through it, z up. */
void GatePart(Shape &s)
{
	Random r(9240);
	const Paint wood = Made(Surface::Wood, 0x4E3F36, .7);
	for (int i = 0; i < 22; i++) { const double a = .24 + i * (LEAF_LONG - .48) / 22; s.Box({a + .004, -.07, .0}, {a + (LEAF_LONG - .48) / 22 - .004, .07, 2.0}, Vary(wood, r, .14), .012); }
	for (double x : {.12, LEAF_LONG - .13}) s.Box({x - .13, -.18, 0}, {x + .13, .18, 2.0}, Vary(wood.Times(.9), r, .05), .015);
	s.Box({.24, -.16, .85}, {LEAF_LONG - .25, .16, 1.11}, wood.Times(1.1), .02);
	for (double k : {-1.0, 1.0}) {
		for (double z : {.98}) for (double x : {.35, LEAF_LONG - .36}) { s.Box({x - .30, k * .17 - .015, z - .07}, {x + .30, k * .17 + .015, z + .07}, Iron, .006); for (double u : {-.2, 0.0, .2}) s.Bar({x + u, k * .18, z}, {x + u, k * .205, z}, .028, .018, 7, Iron); }
		s.Beam({.4, k * .09, .08}, {LEAF_LONG / 2, k * .09, .86}, {0, 1, 0}, .05, .13, wood.Times(1.15), .01); s.Beam({LEAF_LONG / 2, k * .09, 1.10}, {LEAF_LONG - .4, k * .09, 1.94}, {0, 1, 0}, .05, .13, wood.Times(1.15), .01);
	}
}
/** Its top, with the long beam that is pushed to turn it, and planks to walk over. z = 0 is the ground beside the lock. `side` 1: the rail stands at larger y. */
void GateTop(Shape &s, double side)
{
	Random r(9250);
	s.Box({0, -.19, -.45}, {LEAF_LONG, .19, -.12}, Tar, .02);
	/* Beam: heavier at its end, which is white. */
	s.Beam({LEAF_LONG - .3, 0, .62}, {-.2, 0, .66}, {0, 1, 0}, .24, .26, Tar, .03);
	s.Beam({-.1, 0, .66}, {-4.2, 0, .72}, {0, 1, 0}, .34, .36, Tar, .04);
	s.Beam({-4.18, 0, .72}, {-5.4, 0, .74}, {0, 1, 0}, .42, .44, White_, .04);
	for (double x : {.12, LEAF_LONG - .13}) { s.Box({x - .13, -.16, -.14}, {x + .13, .16, .98}, Tar, .03); s.Box({x - .15, -.18, .96}, {x + .15, .18, 1.02}, White_, .02); }
	/* Planks, on arms at the side of the rail. */
	const double y = side * .52;
	for (int i = 0; i < 15; i++) { const double a = .35 + i * (LEAF_LONG - .7) / 15; s.Box({a + .008, y - .30, .10}, {a + (LEAF_LONG - .7) / 15 - .008, y + .30, .15}, Vary(Pine, r, .12), .008); }
	for (double x : {.7, 2.5, 4.2, 6.0}) { s.Beam({x, 0, -.13}, {x, y + side * .26, .06}, {1, 0, 0}, .07, .08, Iron, .006); s.Bar({x, y + side * .27, .06}, {x, y + side * .27, 1.10}, .022, .022, 8, White_); }
	for (double z : {.60, 1.10}) s.Bar({.6, y + side * .27, z}, {6.1, y + side * .27, z}, .020, .020, 8, White_);
	/* A rack with a wheel that lets the water through. */
	for (double x : {3.35}) { s.Box({x - .05, -.10, .72}, {x + .05, -.02, 1.55}, Iron, .006); for (int i = 0; i < 12; i++) s.Box({x + .04, -.09, .80 + i * .06}, {x + .075, -.03, .83 + i * .06}, Iron, .003); const Placed w(s, AlongY(s.at.Moved({x + .15, -.06, 1.05}))); s.Lathe({0, 0, 0}, {{0, -.05}, {.10, -.05}, {.10, .05}, {0, .05}}, 14, Iron); s.Bar({0, 0, -.05}, {0, 0, -.20}, .02, .02, 8, Iron); s.Bar({0, 0, -.19}, {.30, .12, -.19}, .018, .018, 8, Iron); s.Bar({.30, .12, -.17}, {.30, .12, -.34}, .026, .026, 8, Oak); }
}

void LockLamp(Shape &s)
{
	/* A mast with two lamps that tells ships to wait or to come. x looks at them. */
	s.Lathe({0, 0, -.2}, {{.16, 0}, {.16, .3}, {.09, .38}, {.07, 3.1}, {0, 3.12}}, 16, White_);
	for (int i = 0; i < 3; i++) s.Lathe({0, 0, .55 + i * .7}, {{.092 - i * .004, 0}, {.094 - i * .004, .02}, {.094 - i * .004, .30}, {.088 - i * .004, .32}}, 16, Red);
	s.Box({-.14, -.20, 2.2}, {.12, .20, 3.05}, Iron, .04);
	for (double z : {2.42, 2.82}) { const Placed p(s, FaceForward(s.at.Moved({.12, 0, z}))); s.Lathe({0, 0, 0}, {{.15, 0}, {.16, .02}, {.16, .16}, {.14, .16}, {.13, .02}}, 18, Iron); }
}

/** One broad step of the wall below a lock, with paving. */
void Stair(Shape &s)
{
	/* The same from both sides, so that it fits on both banks. x to the land, 1 m along y, and the next step lies 1/3 m lower. z = 0 is its top. */
	Random r(9260);
	s.Box({-.10, -.494, -.36}, {.62, .494, .14}, Vary(Ashlar_, r, .05), .05);
	for (int i = 0; i < 3; i++) { const double split = i % 2 ? .12 : -.17; for (int j = 0; j < 2; j++) s.Box({-.035 - r.In(0, .025), j ? split + .006 : -.494, -.86 - i * .5 + .008}, {.62, j ? .494 : split - .006, -.86 - i * .5 + .492}, Vary(Rough, r, .10), .035); }
	for (int i = 0; i < 4; i++) s.Box({.63 + i * .69, -.494, -.62 - .01 * i}, {.63 + (i + 1) * .69 - .012, .494, -.012 + r.In(0, .012)}, Vary(Rough, r, .10), .03);
	for (int i = 0; i < 9; i++) { const V3 p{r.In(3.28, 3.5), r.Around(.46), -.16}; for (int j = 0; j < 4; j++) Leaf(s, p, Norm({r.Around(.6) - .2, r.Around(.6), 1}), {0, 1, 0}, r.In(.14, .30), .022, Vary(Green, r, .2)); }
}

void House(Shape &s)
{
	/* Where the keeper lives. x looks at the lock, 3.6 m deep and 5.2 m wide. */
	Random r(9270);
	constexpr double HX = 1.8, HY = 2.6, EAVES = 2.55, TOP = 4.35;
	s.Box({-HX - .08, -HY - .08, -.6}, {HX + .08, HY + .08, .28}, Rubble, .04);
	const Paint wall = Made(Surface::Plaster, 0xFBF3E0, .9), blue = Made(Surface::Plain, 0x3D7A9E, .5);
	s.Box({-HX, -HY, .27}, {HX, HY, EAVES}, wall, .03);
	for (double k : {-1.0, 1.0}) { const Placed p(s, k > 0 ? s.at.Turned(Pi / 2) : s.at.Turned(-Pi / 2)); const V3 o[] = {{0, -HX, EAVES - .02}, {0, HX, EAVES - .02}, {0, 0, TOP - .10}}; s.Plate(o, HY - .20, HY, wall); }
	for (double y : {-HY + .1, HY - .1}) for (double x : {-HX, HX}) for (int i = 0; i < 6; i++) { const double w = i % 2 ? .20 : .30; s.Box({x - (x > 0 ? w : .025), y - (y > 0 ? .30 - w * .3 : .125), .30 + i * .37}, {x + (x > 0 ? .025 : w), y + (y > 0 ? .125 : .30 - w * .3), .66 + i * .37}, Vary(Limestone, r, .06), .02); }
	const double e = .42, rise = (TOP - EAVES) / HX;
	TilePlane(s, {HX + e, -HY - .35, EAVES - e * rise + .05}, {HX + e, HY + .35, EAVES - e * rise + .05}, {0, HY + .35, TOP + .05}, {0, -HY - .35, TOP + .05}, Cover::Pantile, r);
	TilePlane(s, {-HX - e, HY + .35, EAVES - e * rise + .05}, {-HX - e, -HY - .35, EAVES - e * rise + .05}, {0, -HY - .35, TOP + .05}, {0, HY + .35, TOP + .05}, Cover::Pantile, r);
	for (double k : {-1.0, 1.0}) for (double x : {-1.0, 1.0}) s.Beam({x * (HX + e), k * (HY + .33), EAVES - e * rise - .02}, {0, k * (HY + .33), TOP - .02}, {0, 1, 0}, .06, .20, White_, .012);
	RidgeTiles(s, {0, -HY - .35, TOP + .10}, {0, HY + .35, TOP + .10}, Cover::Pantile, r);
	for (double k : {-1.0, 1.0}) for (double x : {-1.0, 1.0}) s.Quad(x * k > 0 ? V3{0, k * (HY + .34), TOP + .0} : V3{x * (HX + e), k * (HY + .34), EAVES - e * rise}, x * k > 0 ? V3{0, k * (HY + .005), TOP + .0} : V3{x * (HX + e), k * (HY + .005), EAVES - e * rise}, x * k > 0 ? V3{x * (HX + e), k * (HY + .005), EAVES - e * rise} : V3{0, k * (HY + .005), TOP}, x * k > 0 ? V3{x * (HX + e), k * (HY + .34), EAVES - e * rise} : V3{0, k * (HY + .34), TOP}, Pine);
	/* Chimney with two pots. */
	s.Box({-.95, 1.2, 3.0}, {-.45, 1.75, 4.75}, RedBrick, .02); s.Box({-1.0, 1.15, 4.72}, {-.40, 1.80, 4.84}, Limestone, .02);
	for (double y : {1.34, 1.61}) s.Lathe({-.70, y, 4.83}, {{.09, 0}, {.075, .22}, {.095, .24}, {.095, .28}, {.06, .28}, {.06, .1}}, 14, Clay);
	/* Front: a blue door below a small roof, two windows with flowers, a clock and a ring. */
	s.Box({HX - .02, -.50, .28}, {HX + .07, .50, 2.38}, White_, .015); s.Box({HX + .05, -.40, .30}, {HX + .10, .40, 2.28}, blue, .012);
	s.Box({HX + .095, -.24, 1.45}, {HX + .115, .24, 2.10}, Glass, .01); s.Box({HX + .11, -.015, 1.45}, {HX + .125, .015, 2.10}, White_, .003); s.Blob({HX + .14, .30, 1.20}, {.035, .035, .035}, 10, Brass);
	s.Box({HX - .05, -.62, .0}, {HX + .62, .62, .16}, Limestone, .03);
	for (double k : {-1.0, 1.0}) {
		const double y = k * 1.55;
		s.Box({HX - .02, y - .50, 1.05}, {HX + .05, y + .50, 2.20}, White_, .015); s.Box({HX + .045, y - .42, 1.13}, {HX + .062, y + .42, 2.12}, Glass, .006);
		s.Box({HX + .055, y - .02, 1.13}, {HX + .075, y + .02, 2.12}, White_, .004); for (double z : {1.46, 1.79}) s.Box({HX + .055, y - .42, z - .015}, {HX + .072, y + .42, z + .015}, White_, .004);
		for (double q : {-1.0, 1.0}) { s.Box({HX, y + q * .66 - .15, 1.05}, {HX + .05, y + q * .66 + .15, 2.20}, blue, .010); for (int i = 0; i < 9; i++) s.Box({HX + .045, y + q * .66 - .11, 1.14 + i * .112}, {HX + .062, y + q * .66 + .11, 1.20 + i * .112}, blue.Times(.85), .004); }
		s.Box({HX + .04, y - .48, .84}, {HX + .28, y + .48, 1.04}, Oak, .015);
		for (int i = 0; i < 12; i++) { const V3 p{HX + r.In(.08, .24), y + r.Around(.43), 1.04}; for (int j = 0; j < 4; j++) Leaf(s, p, Norm({r.Around(.8), r.Around(.8), 1}), {0, 1, 0}, r.In(.08, .16), .05, Vary(Green, r, .15)); Bloom(s, p + V3{0, 0, r.In(.09, .16)}, Norm({.5, r.Around(.5), 1}), .05, Made(Surface::Leaf, i % 3 == 0 ? 0xF6F1E4 : 0xD8433C, .6)); }
	}
	{ const Placed ring(s, FaceForward(s.at.Moved({HX + .06, .0, 2.72}))); s.Lathe({0, 0, 0}, {{0, -.05}, {.20, -.05}, {.22, .03}, {.18, .05}, {0, .04}}, 26, Brass); s.Lathe({0, 0, .045}, {{.175, 0}, {.17, .008}, {0, .009}}, 26, White_); s.Box({-.008, -.01, .05}, {.008, .13, .062}, Iron, .002); s.Box({-.01, -.008, .05}, {.09, .008, .062}, Iron, .002); }
	{ const Placed ring(s, s.at.Moved({.6, HY + .07, 1.45}).Turned(Pi / 2)); std::vector<V3> o; for (int i = 0; i <= 28; i++) { const double t = 2 * Pi * i / 28; o.push_back({0, .30 * std::cos(t), .30 * std::sin(t)}); } s.Tube(o, .075, .075, 10, White_); for (int i = 0; i < 4; i++) { const double t = Pi / 4 + i * Pi / 2; std::vector<V3> band; for (int j = 0; j < 5; j++) { const double u = t + (j - 2) * .09; band.push_back({0, .30 * std::cos(u), .30 * std::sin(u)}); } s.Tube(band, .079, .079, 10, Red); } }
	/* A bench at the side, and a barrel that catches rain. */
	s.Box({-.9, HY + .15, .40}, {.1, HY + .50, .46}, Oak, .012); for (double x : {-.78, -.02}) s.Box({x - .04, HY + .18, -.1}, {x + .04, HY + .47, .41}, Oak, .01);
	s.Lathe({HX - .4, -HY - .42, -.05}, {{.26, 0}, {.32, .22}, {.33, .45}, {.32, .68}, {.27, .90}, {.24, .90}, {.24, .80}, {0, .80}}, 22, Oak); for (double z : {.18, .66}) s.Lathe({HX - .4, -HY - .42, z}, {{.325, 0}, {.338, .01}, {.338, .05}, {.325, .06}}, 22, Iron);
}

/* ---- Aqueducts. Their sides have x = 0 at the outside, and the water begins at x = -1.5. ---- */

constexpr double IN = -1.5, FLOOR = -4;

void SideStone(Shape &s)
{
	Random r(9310);
	s.Box({IN + .02, -2, -5}, {-.12, 2, .30}, Mortar, .005);
	for (int row = 0; row < 11; row++) { const double z = -5 + row * .5; double y = -2; for (int i = 0; y < 1.99; i++) { double end = std::min(2.0, y + (row % 2 && i == 0 ? .5 : 1.0)); s.Box({-.35, y + .008, z + .008}, {r.In(-.03, .0), end - .008, z + .492}, Vary(Limestone.Times(.97), r, .10), .03); y = end; } }
	s.Box({-.5, -2, -4.98}, {.14, 2, -4.70}, Limestone, .04);
	for (int row = 0; row < 5; row++) for (int i = 0; i < 3; i++) s.Box({IN, -2 + i * 4.0 / 3 + .008, .24 - (row + 1) * .5}, {IN + .3, -2 + (i + 1) * 4.0 / 3 - .008, .24 - row * .5 - .016}, Vary(Rubble.Times(row > 0 ? .7 : .9), r, .1), .02);
	for (int i = 0; i < 4; i++) { s.Box({IN - .12, -2 + i + .008, .24}, {IN + .48, -1 + i - .008, .60}, Vary(Limestone, r, .05), .05); s.Box({IN + .48, -2 + i + .006, .24}, {-.36, -1 + i - .006, .56}, Vary(Rubble, r, .09), .02); }
	/* Low wall at the outside. */
	for (int i = 0; i < 3; i++) s.Box({-.36, -2 + i * 4.0 / 3 + .006, .48}, {.02, -2 + (i + 1) * 4.0 / 3 - .006, 1.36}, Vary(Limestone, r, .07), .03);
	for (int i = 0; i < 2; i++) s.Box({-.46, -2 + i * 2 + .006, 1.35}, {.12, i * 2 - .006, 1.54}, Vary(Limestone.Times(1.04), r, .04), .05);
}

/** Path with a rail of iron, for all but the one of stone. */
void Path(Shape &s, const Paint &rail)
{
	Random r(9320);
	for (int i = 0; i < 16; i++) s.Box({IN + .10, -2 + i * .25 + .006, .50}, {-.06, -1.75 + i * .25 - .006, .58}, Vary(Pine.Times(.9), r, .10), .008);
	s.Box({IN - .06, -2, .36}, {IN + .14, 2, .62}, Oak, .02);
	for (double y : {-1.5, .5}) s.Box({-.13, y - .035, .40}, {-.05, y + .035, 1.62}, rail, .012);
	for (double z : {.85, 1.12}) s.Bar({-.09, -2, z}, {-.09, 2, z}, .018, .018, 7, rail, false);
	s.Box({-.14, -2, 1.60}, {-.04, 2, 1.66}, rail, .015);
}

void SideIron(Shape &s)
{
	/* Plates of cast iron with round heads of bolts, and ribs that lean out to carry the path. */
	Random r(9330);
	s.Box({IN + .02, -2, -4.6}, {IN + .10, 2, .40}, Steel.Times(.8), .006);
	for (int i = 0; i < 4; i++) {
		const double y = -1.5 + i;
		s.Box({IN + .08, y - .48, -4.45}, {IN + .14, y + .48, .30}, Steel, .012);
		s.Box({IN + .13, y - .36, -3.6}, {IN + .165, y + .36, -.4}, Steel.Times(.94), .02);
		for (int j = 0; j < 11; j++) for (double e : {-.42, .42}) s.Bar({IN + .13, y + e, -4.3 + j * .45}, {IN + .17, y + e, -4.3 + j * .45}, .030, .018, 6, Steel);
	}
	for (double y : {-1.0, 1.0}) {
		s.Box({IN + .10, y - .05, -4.6}, {IN + .42, y + .05, .30}, Steel.Times(.92), .012);
		std::vector<V3> curve; for (int i = 0; i <= 10; i++) { const double t = Pi / 2 * i / 10; curve.push_back({IN + .35 + 1.10 * (1 - std::cos(t)), y, -.95 + 1.25 * std::sin(t)}); } s.Tube(curve, .05, .05, 8, Steel.Times(.92));
		{ std::vector<V3> ring; for (int i = 0; i <= 20; i++) { const double t = 2 * Pi * i / 20; ring.push_back({IN + .62 + .17 * std::cos(t), y, .02 + .17 * std::sin(t)}); } s.Tube(ring, .025, .025, 6, Steel.Times(.92)); }
	}
	s.Box({IN + .1, -2, .28}, {-.02, 2, .42}, Steel, .015);
	s.Box({IN + .0, -2, -5.0}, {IN + .50, 2, -4.58}, Steel.Times(.9), .02);
	Path(s, Steel.Times(.9));
}
void SideSteel(Shape &s)
{
	/* A girder with a zigzag, and the trough behind it. */
	s.Box({IN + .02, -2, -4.6}, {IN + .08, 2, .40}, Steel.Times(.75), .006);
	for (double y : {-1.0, 0.0, 1.0, 2.0}) s.Box({IN + .07, y - .04, -4.5}, {IN + .22, y + .04, .32}, Steel.Times(.75), .006);
	for (double z : {-4.80, .10}) { s.Box({-.55, -2, z - .20}, {-.10, 2, z + .20}, Steel, .015); for (double e : {-.19, .19}) s.Box({-.66, -2, z + e - .025}, {.0, 2, z + e + .025}, Steel, .008); for (int i = 0; i < 16; i++) for (double e : {-.1, .1}) s.Bar({-.11, -1.875 + i * .25, z + e}, {-.075, -1.875 + i * .25, z + e}, .026, .016, 6, Steel); }
	s.Beam({-.33, -2, -4.6}, {-.33, 0, -.10}, {1, 0, 0}, .30, .24, Steel, .012);
	s.Beam({-.33, 0, -.10}, {-.33, 2, -4.6}, {1, 0, 0}, .30, .24, Steel, .012);
	for (double y : {0.0}) s.Box({-.42, y - .08, -4.6}, {-.24, y + .08, -.1}, Steel, .010);
	for (double z : {-4.45}) for (double k : {-1.0, 1.0}) s.Box({-.13, k * 1.72 - .28, z - .20}, {-.09, k * 1.72 + .28, z + .42}, Steel.Times(.92), .008);
	s.Box({-.13, -.45, -.55}, {-.09, .45, -.08}, Steel.Times(.92), .008);
	s.Box({IN + .08, -2, .30}, {-.02, 2, .42}, Steel.Times(.9), .01);
	Path(s, Steel.Times(1.1));
}
void SideConcrete(Shape &s)
{
	/* A smooth wall that leans out, with a lip. */
	auto wall = [&](const std::vector<V3> &o) { const Placed p(s, s.at.Turned(-Pi / 2)); std::vector<V3> q; for (const V3 &v : o) q.push_back({0, v.x, v.z}); s.Plate(q, -2, 2, Concrete); };
	wall({{IN + .35, 0, -4.98}, {IN + 1.0, 0, -4.2}, {IN + .72, 0, .34}, {IN, 0, .34}, {IN, 0, -4.98}});
	wall({{IN + .7, 0, -.15}, {.0, 0, .30}, {.0, 0, .56}, {IN, 0, .56}, {IN, 0, .30}});
	s.Box({-.20, -2, .54}, {-.02, 2, .78}, Concrete.Times(1.05), .03);
	s.Box({IN - .04, -2, .52}, {IN + .2, 2, .66}, Concrete.Times(1.05), .03);
	for (double y : {-1.5, -.5, .5, 1.5}) s.Box({-.14, y - .03, .76}, {-.08, y + .03, 1.62}, Rail_, .01);
	for (double z : {1.04, 1.32}) s.Bar({-.11, -2, z}, {-.11, 2, z}, .016, .016, 7, Rail_, false);
	s.Bar({-.11, -2, 1.64}, {-.11, 2, 1.64}, .040, .040, 10, Rail_, false);
	s.Box({IN + .96, -1.985, -2.2}, {IN + .985, -1.955, -.5}, Concrete.Times(.6), .002);
}

void Trough(Shape &s)
{
	/* The floor, from x = -1 to 1 across and 4 m along y. */
	s.Box({-1, -2, FLOOR - .30}, {1, 2, FLOOR}, Concrete.Times(.8), .004);
	for (double y : {-1.0, 1.0}) s.Box({-1, y - .16, -4.95}, {1, y + .16, FLOOR - .28}, Concrete.Times(.9), .012);
	for (double x : {-.8, -.4, 0.0, .4, .8}) s.Box({x - .012, -2, -4.85}, {x + .012, 2, FLOOR - .28}, Concrete.Times(.9), .002);
}

void Vaulted(Shape &s)
{
	/* An arch of 16 m along y, across from x = -11.5 to 11.5. z = 0 is its top. The stones of both faces fan out. */
	Random r(9400);
	constexpr double HALF = 11.5, OPEN = 6.7, RISE = 5.2, TOP = -.9, FOOT = TOP - RISE;
	constexpr int N = 22;
	auto on = [&](int i, double grow) { const double t = Pi * i / N; return V3{0, (OPEN + grow) * std::cos(t), FOOT + (RISE + grow) * std::sin(t)}; };
	for (int i = 0; i < N; i++) {
		const V3 a = on(i, 0), b = on(i + 1, 0);
		for (int j = 0; j < 16; j++) { const double x0 = -HALF + j * 2 * HALF / 16, x1 = x0 + 2 * HALF / 16; s.Quad({x0, a.y, a.z}, {x0, b.y, b.z}, {x1, b.y, b.z}, {x1, a.y, a.z}, Vary(Limestone.Times(.8), r, .10)); }
		for (double k : {-1.0, 1.0}) {
			const Placed p(s, k > 0 ? s.at : s.at.Turned(Pi));
			const bool key = i == N / 2 || i == N / 2 - 1;
			const V3 c = on(i + 1, key ? .86 : i % 2 ? .82 : .72), d = on(i, key ? .86 : i % 2 ? .82 : .72);
			const V3 o[] = {Mix(a, b, .02), Mix(d, c, .02), Mix(d, c, .98), Mix(a, b, .98)};
			s.Plate(o, HALF - .4, HALF + (key ? .16 : .06 + r.In(0, .03)), Vary(Limestone.Times(1.03), r, .06));
			/* Wall above, in strips. */
			const V3 u = on(i, .3), v = on(i + 1, .3);
			s.Quad({HALF - .10, v.y, v.z}, {HALF - .10, u.y, u.z}, {HALF - .10, u.y, 0}, {HALF - .10, v.y, 0}, Mortar);
		}
	}
	for (double k : {-1.0, 1.0}) {
		const Placed p(s, k > 0 ? s.at : s.at.Turned(Pi));
		for (double e : {-1.0, 1.0}) { const double a = e * 8, b = e * (OPEN + .28); s.Quad({HALF - .10, std::min(a, b), FOOT}, {HALF - .10, std::max(a, b), FOOT}, {HALF - .10, std::max(a, b), 0}, {HALF - .10, std::min(a, b), 0}, Mortar); }
		for (int row = 0; row < 12; row++) {
			const double z = -(row + 1) * .5, h = (z - .0 - FOOT) / (RISE + .8), hole = h <= 0 ? OPEN + .75 : h >= 1 ? 0 : (OPEN + .8) * std::sqrt(1 - h * h);
			for (double e : {-1.0, 1.0}) for (double y = hole; y < 7.99;) { double end = y + r.In(.7, 1.2); if (8 - end < .4) end = 8; s.Box({HALF - .3, std::min(e * y, e * end) + .008, z + .008}, {HALF + r.In(-.04, .0), std::max(e * y, e * end) - .008, z + .492}, Vary(Limestone.Times(.97), r, .10), .03); y = end; }
		}
	}
}
void PierStone(Shape &s, bool cap)
{
	/* x across the line, -11.5 to 11.5, y from -1.3 to 1.3. 3 m high; the cap ends at z = 0. */
	Random r(cap ? 9411 : 9410);
	if (cap) { s.Box({-11.75, -1.52, -.42}, {11.75, 1.52, -.0}, Limestone, .06); s.Box({-11.65, -1.42, -.62}, {11.65, 1.42, -.40}, Limestone.Times(.95), .04); return; }
	s.Box({-11.4, -1.2, 0}, {11.4, 1.2, 3}, Mortar, .01);
	for (int row = 0; row < 6; row++) {
		for (double k : {-1.0, 1.0}) {
			for (int i = 0; i < 19; i++) { const double w = 23.0 / 19, x = -11.5 + i * w; s.Box({x + .008, k * 1.25 - .10, row * .5 + .008}, {x + w - .008, k * 1.25 + .05 + r.In(0, .03), row * .5 + .492}, Vary(Limestone.Times(.95), r, .10), .03); }
			for (int i = 0; i < 2; i++) { const double cut = row % 2 ? -.35 : .35; s.Box({k * 11.45 - .10, i == 0 ? -1.30 : cut + .008, row * .5 + .008}, {k * 11.45 + .08, i == 0 ? cut - .008 : 1.30, row * .5 + .492}, Vary(Limestone, r, .07), .03); }
		}
	}
}

void RibIron(Shape &s)
{
	/* One of several arches of cast iron: 20 m along y. z = 0 is its top. Rings fill the corners. */
	constexpr double SPAN = 9.6, RISE = 4.4;
	auto z = [&](double y) { return -.55 - RISE * (y / SPAN) * (y / SPAN); };
	constexpr int N = 24;
	for (int i = 0; i < N; i++) { const double a = -SPAN + i * 2 * SPAN / N, b = a + 2 * SPAN / N; s.Beam({0, a, z(a)}, {0, b, z(b)}, {1, 0, 0}, .16, .42, Steel, .012); s.Beam({0, a, z(a) - .22}, {0, b, z(b) - .22}, {1, 0, 0}, .38, .06, Steel, .008); s.Beam({0, a, z(a) + .22}, {0, b, z(b) + .22}, {1, 0, 0}, .38, .06, Steel, .008); }
	s.Box({-.20, -10, -.20}, {.20, 10, 0}, Steel, .015);
	for (double k : {-1.0, 1.0}) {
		double y = 9.35;
		for (int i = 0; i < 6; i++) { double q = 1.6; for (int n = 0; n < 24; n++) { const double c = y - q; q = std::min(q, .5 * (-.24 - (z(c) + .26)) * .98 + .0); } if (q < .16) break; const double c = y - q, m = -.22 - q; std::vector<V3> ring; for (int j = 0; j <= 28; j++) { const double t = 2 * Pi * j / 28; ring.push_back({0, k * (c + (q - .05) * std::cos(t)), m + (q - .05) * std::sin(t)}); } s.Tube(ring, .055, .055, 8, Steel); y -= 2 * q; }
		s.Box({-.14, k * 9.8 - .20, -5.4}, {.14, k * 9.8 + .20, -.1}, Steel, .02);
	}
}
void Columns(Shape &s, bool head)
{
	/* Five pairs of round columns with crosses between them, x across, 4 m high from z = 0. */
	if (head) { s.Box({-11.3, -.75, -.40}, {11.3, .75, 0}, Steel, .03); s.Box({-11.1, -.6, -.62}, {11.1, .6, -.38}, Steel.Times(.92), .02); return; }
	for (int i = 0; i < 5; i++) { const double x = -10 + i * 5; for (double y : {-.45, .45}) s.Lathe({x, y, 0}, {{.32, 0}, {.32, .16}, {.24, .22}, {.21, .30}, {.21, 3.70}, {.24, 3.78}, {.32, 3.84}, {.32, 4.0}}, 18, Steel); s.Box({x - .08, -.45, 1.9}, {x + .08, .45, 2.1}, Steel, .01); }
	for (int i = 0; i < 4; i++) { const double x = -10 + i * 5; for (double k : {-1.0, 1.0}) s.Bar({x + .2, k * .45, k > 0 ? .3 : 3.7}, {x + 4.8, k * .45, k > 0 ? 3.7 : .3}, .05, .05, 8, Steel); s.Bar({x + 2.5, -.5, 2}, {x + 2.5, .5, 2}, .16, .16, 14, Steel); }
	for (double y : {-.45, .45}) for (double z : {.08, 3.92}) s.Box({-10, y - .07, z - .07}, {10, y + .07, z + .07}, Steel, .01);
}
void Shaft(Shape &s, bool head)
{
	/* Two round shafts of concrete, x across, 3 m high from z = 0. The head carries the trough and ends at z = 0. */
	if (!head) { for (double x : {-6.5, 6.5}) s.Lathe({x, 0, 0}, {{1.42, 0}, {1.45, .04}, {1.45, 2.96}, {1.42, 3.0}}, 32, Concrete); return; }
	const Placed p(s, s.at.Turned(-Pi / 2)); // Now y goes across.
	const V3 o[] = {{0, -10.9, 0}, {0, -10.9, -.7}, {0, -8.2, -1.8}, {0, 8.2, -1.8}, {0, 10.9, -.7}, {0, 10.9, 0}};
	s.Plate(o, -1.55, 1.55, Concrete);
	for (double y : {-9.0, -3.0, 3.0, 9.0}) s.Box({-.6, y - .5, -.02}, {.6, y + .5, .10}, Made(Surface::Metal, 0x33363A, .6), .02);
}
void End(Shape &s)
{
	/* Pillar at the end of an aqueduct: x to the outside and y along it. z = 0 is the path. */
	s.Box({-.95, -.95, -5.9}, {.45, .95, .06}, Limestone.Times(.95), .06);
	s.Box({-.80, -.80, .04}, {.30, .80, 1.55}, Limestone, .05);
	s.Box({-.95, -.95, 1.53}, {.45, .95, 1.75}, Limestone.Times(1.04), .06);
	s.Box({-.70, -.70, 1.74}, {.20, .70, 1.92}, Limestone, .06);
	s.Blob({-.25, 0, 2.28}, {.40, .40, .42}, 24, Limestone);
	s.Box({.28, -.45, .45}, {.34, .45, 1.15}, Limestone.Times(1.06), .02);
}

} // namespace

void MakeCanal(Shape &s, int i)
{
	switch (i) {
		case piece::CANAL_EDGE: Edge(s, false, 9100); break;
		case piece::CANAL_EDGE_OLD: Edge(s, true, 9101); break;
		case piece::CANAL_STEPS: Steps(s); break;
		case piece::CANAL_POST: Post(s); break;
		case piece::MILESTONE: Milestone(s); break;
		case piece::LILIES: Lilies(s); break;
		case piece::DUCK: Duck(s); break;
		case piece::LOCK_WALL: LockWall(s); break;
		case piece::LOCK_COPING: LockCoping(s); break;
		case piece::LOCK_QUOIN: Quoin(s); break;
		case piece::LOCK_LADDER: Ladder(s); break;
		case piece::LOCK_FLOOR: LockFloor(s); break;
		case piece::LOCK_GATE: GatePart(s); break;
		case piece::LOCK_GATE_TOP: GateTop(s, 1); break;
		case piece::LOCK_GATE_TOP_RIGHT: GateTop(s, -1); break;
		case piece::LOCK_LAMP: LockLamp(s); break;
		case piece::LOCK_STAIR: Stair(s); break;
		case piece::LOCK_HOUSE: House(s); break;
		case piece::AQUEDUCT_STONE: SideStone(s); break;
		case piece::AQUEDUCT_IRON: SideIron(s); break;
		case piece::AQUEDUCT_STEEL: SideSteel(s); break;
		case piece::AQUEDUCT_CONCRETE: SideConcrete(s); break;
		case piece::AQUEDUCT_FLOOR: Trough(s); break;
		case piece::AQUEDUCT_ARCH: Vaulted(s); break;
		case piece::AQUEDUCT_PIER: PierStone(s, false); break;
		case piece::AQUEDUCT_PIER_CAP: PierStone(s, true); break;
		case piece::AQUEDUCT_RIB: RibIron(s); break;
		case piece::AQUEDUCT_COLUMNS: Columns(s, false); break;
		case piece::AQUEDUCT_COLUMNS_HEAD: Columns(s, true); break;
		case piece::AQUEDUCT_SHAFT: Shaft(s, false); break;
		case piece::AQUEDUCT_SHAFT_HEAD: Shaft(s, true); break;
		default: End(s); break;
	}
}

} // namespace rv::art
