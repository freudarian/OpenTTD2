// Riverfold: pieces for building sites, road works, feasts, statues and waypoints. All designs are our own.
#include "plane_kit.h"
#include "rvart/build.h"
#include <array>

namespace rv::art {

namespace {

using namespace colour;

const Paint Dyed = Made(Surface::Cloth, 0xFFFFFF, .8, true), Tint = Made(Surface::Metal, 0xFFFFFF, .42, true), Flat = Made(Surface::Plain, 0xFFFFFF, .6, true), Rope = Made(Surface::Cloth, 0xC9AE7C, .95), Steel = Made(Surface::Metal, 0xA9B1B5, .45);
const Paint Black = Made(Surface::Metal, 0x2A2B2F, .55), Rubber = Made(Surface::Plain, 0x2B292A, .9), Red = Made(Surface::Plain, 0xD8432F, .5), Paper = Made(Surface::Plain, 0xF8F2E4, .55), Earth = Made(Surface::Plain, 0x8A6242, .95), Deep = Made(Surface::Plain, 0x5F422E, .95), Sand = Made(Surface::Plain, 0xD9BB82, .95), Board = Made(Surface::Wood, 0xD0A063, .8), Tar = Made(Surface::Plain, 0x3B3A3E, .9), Bronze = Made(Surface::Metal, 0x7F9A78, .5), Gilt = Made(Surface::Metal, 0xE7B64A, .3);

/** A round heap with a rough skin. */
void Heap(Shape &s, V3 at, double wide, double deep, double high, const Paint &paint, Random &r)
{
	constexpr int N = 22, ROWS = 6;
	double bump[ROWS + 1][N];
	for (auto &row : bump) for (double &b : row) b = r.In(.88, 1.12);
	auto p = [&](int q, int n) { n %= N; const double t = 2 * Pi * n / N, k = q / double(ROWS) * (q ? bump[q][n] : 1); return at + V3{k * wide * std::cos(t), k * deep * std::sin(t), q == ROWS ? -.12 : high * (1 - std::pow(q / double(ROWS), 1.35)) * (q ? bump[q][n] : 1)}; };
	for (int q = 0; q < ROWS; q++) for (int n = 0; n < N; n++) { const Paint c = Vary(paint, r, .07); s.Tri(p(q, n), p(q + 1, n), p(q + 1, n + 1), c); if (q) s.Tri(p(q, n), p(q + 1, n + 1), p(q, n + 1), c); }
}

/* ---- The site. ---- */

/** 10 x 10 m, .1 m high in the middle and lower at its edge. */
void SiteGround(Shape &s)
{
	Random r(9100);
	constexpr int N = 24;
	double z[N + 1][N + 1];
	for (int i = 0; i <= N; i++) for (int k = 0; k <= N; k++) { const double edge = std::min({i, k, N - i, N - k}) / 2.0; const double rut = std::abs(k - 8) == 1 || std::abs(k - 13) == 1 ? -.05 : 0; z[i][k] = edge <= 0 ? -.30 : std::min(1.0, .4 + edge * .4) * .08 + r.Around(.018) + (edge > 1 ? rut : 0); }
	auto p = [&](int i, int k) { return V3{-5 + 10.0 * i / N, -5 + 10.0 * k / N, z[i][k]}; };
	for (int i = 0; i < N; i++) for (int k = 0; k < N; k++) { const Paint c = Vary(z[i][k] < .05 ? Earth.Times(.86) : Earth, r, .05); s.Tri(p(i, k), p(i + 1, k), p(i + 1, k + 1), c); s.Tri(p(i, k), p(i + 1, k + 1), p(i, k + 1), c); }
	for (int i = 0; i < 40; i++) { const double q = r.In(.04, .13); s.Blob({r.Around(4.7), r.Around(4.7), .07}, {q, q * r.In(.7, 1.2), q * .6}, 7, Vary(i % 3 ? Rubble : Deep, r, .1)); }
}
/** Foot of a wall, 2 m along y, with its outside at x = 0 and its top at z = 0. */
void SiteFoot(Shape &s)
{
	s.Box({-.50, -1, -.75}, {.06, 1, .02}, Made(Surface::Stone, 0xD2C8B4, .95), .015);
	for (int i = 0; i < 4; i++) { const double y = -.75 + i * .5; s.Bar({-.13, y, 0}, {-.13, y, .42}, .014, .014, 6, Made(Surface::Metal, 0x9A5A3A, .8)); s.Bar({-.33, y, 0}, {-.33, y, .34}, .014, .014, 6, Made(Surface::Metal, 0x9A5A3A, .8)); }
}
/** 2.6 m of string between pegs with boards, along y. */
void SiteString(Shape &s)
{
	for (double k : {1.0, -1.0}) { for (double x : {-.28, .28}) s.Beam({x, k * 1.25, -.2}, {x, k * 1.25, .72}, {1, 0, 0}, .05, .05, Pine, .006); s.Box({-.36, k * 1.25 - .035, .52}, {.36, k * 1.25 - .01, .66}, Board, .006); }
	const V3 sag[] = {{0, -1.24, .67}, {0, -.5, .645}, {0, .5, .645}, {0, 1.24, .67}}; s.Tube(sag, .008, .008, 5, Paper);
	s.Box({-.01, -.12, .55}, {.01, .10, .645}, Red, .002);
}
/** Unfinished wall: 2 m along y, .24 m thick, its outside at x = 0, about 1.1 m high with a stepped top. */
void BrickRun(Shape &s)
{
	Random r(9120);
	int top[8]; for (int i = 0; i < 8; i++) top[i] = 10 + r.Below(5) - (i > 5 ? 2 * (i - 5) : 0);
	for (int z = 0; z < 15; z++) for (int i = 0; i < 8; i++) if (z < top[i]) {
		const double y0 = std::max(-1.0, -1 + i * .25 - (z % 2) * .125), y1 = i == 7 ? 1.0 : -1 + (i + 1) * .25 - (z % 2) * .125;
		s.Box({-.235, y0 + .006, z * .078 + .006}, {-r.In(.0, .008), y1 - .006, z * .078 + .074}, Vary(Made(Surface::Brick, 0xFFFFFF, .9, true), r, .10), .006);
	}
	for (int i = 0; i < 8; i++) s.Box({-.225, -1 + i * .25, 0}, {-.012, -.75 + i * .25, top[i] * .078 - .03}, Mortar, .002);
	s.Beam({-.05, .55, top[6] * .078 + .02}, {-.2, .75, top[6] * .078 + .03}, {0, 0, 1}, .10, .015, Steel, .003);
}
void Post(Shape &s, bool steel)
{
	/* 1 m high. */
	if (!steel) { s.Box({-.09, -.09, 0}, {.09, .09, 1}, Pine, .012); return; }
	const Paint rust = Made(Surface::Metal, 0xB4523A, .6);
	for (double k : {1.0, -1.0}) s.Box({k * .13 - .016, -.13, 0}, {k * .13 + .016, .13, 1}, rust, .003);
	s.Box({-.115, -.012, 0}, {.115, .012, 1}, rust, .002);
}
void Joist(Shape &s, bool steel)
{
	/* 1 m along y, with its top at z = 0. */
	if (!steel) { s.Box({-.075, -.5, -.20}, {.075, .5, 0}, Pine.Times(1.06), .01); return; }
	const Paint rust = Made(Surface::Metal, 0xC05C40, .6);
	for (double z : {-.02, -.30}) s.Box({-.11, -.5, z - .015}, {.11, .5, z + .015}, rust, .003);
	s.Box({-.01, -.5, -.29}, {.01, .5, -.03}, rust, .002);
}
/** Slanted timber in the plane of y and z, from the foot of a post up along +y. */
void Knee(Shape &s) { s.Beam({0, .06, .05}, {0, .95, .95}, {1, 0, 0}, .10, .12, Pine.Times(.93), .008); }
/** Floor of 1 x 1 m with its top at z = .04. */
void Boards(Shape &s) { Random r(9130); for (int i = 0; i < 5; i++) s.Box({-.5 + i * .2 + .006, -.5, 0}, {-.3 + i * .2 - .006, .5, .04}, Vary(Board, r, .08), .005); }
/** Slab of concrete, 1 x 1 m with its top at z = .04. */
void Slab(Shape &s) { s.Box({-.5, -.5, -.18}, {.5, .5, .04}, Made(Surface::Stone, 0xC9C2B4, .95), .006); }
/** Two rafters and a tie: 2 m wide along x and 1 m high. */
void Rafters(Shape &s)
{
	for (double k : {1.0, -1.0}) s.Beam({k * 1.06, 0, -.06}, {0, 0, 1}, {0, 1, 0}, .09, .11, Pine, .008);
	s.Box({-.55, -.03, .42}, {.55, .03, .52}, Pine.Times(.93), .006); s.Box({-.05, -.5, .93}, {.05, .5, 1.05}, Pine.Times(1.05), .006);
}

/** One bay of a scaffold: 2.5 m along y and 2 m high. The wall is at x = 0, and the boards lie at z = 2. `end` has only the two poles that close a row. */
void Scaffold(Shape &s, bool end)
{
	Random r(9140);
	const double y0 = -1.25;
	for (double x : {.28, 1.12}) { s.Bar({x, y0, 0}, {x, y0, 2.02}, .032, .032, 9, Flat); s.Bar({x, y0, .94}, {x, y0, 1.06}, .045, .045, 9, Black); }
	s.Bar({.16, y0, 1.94}, {1.24, y0, 1.94}, .026, .026, 8, Flat);
	if (end) { s.Bar({.28, y0, 1.0}, {1.12, y0, 1.0}, .022, .022, 8, Flat); return; }
	for (double x : {.28, 1.12}) s.Bar({x, y0, 1.94}, {x, 1.25, 1.94}, .026, .026, 8, Flat);
	for (double z : {.52, 1.0}) s.Bar({1.12, y0, z}, {1.12, 1.25, z}, .020, .020, 8, Flat);
	s.Bar({1.15, y0, .05}, {1.15, 1.25, 1.90}, .020, .020, 8, Flat);
	for (int i = 0; i < 4; i++) { const double x = .24 + i * .235; s.Box({x, y0 - .03 * r.Unit(), 1.965}, {x + .222, 1.25, 2.0}, Vary(Board, r, .09), .006); }
	s.Box({1.13, y0, 2.0}, {1.155, 1.25, 2.15}, Board.Times(.92), .005);
}
void ScaffoldLadder(Shape &s)
{
	for (double k : {1.0, -1.0}) s.Bar({.38, k * .20 - .5, 0}, {.98, k * .20 - .5, 2.75}, .028, .024, 8, Pine);
	for (int i = 0; i < 9; i++) { const double t = (i + .6) / 10; s.Bar({.38 + .60 * t, -.70, 2.75 * t}, {.38 + .60 * t, -.30, 2.75 * t}, .017, .017, 7, Pine.Times(.9)); }
}
/** Cloth before one bay. */
void ScaffoldNet(Shape &s)
{
	constexpr int N = 16, M = 8;
	auto p = [&](int i, int k) { const double y = i / double(N), z = k / double(M); return V3{1.19 + .045 * std::sin(y * 6 * Pi) * (1 - .5 * z) + .10 * std::sin(Pi * y) * std::sin(Pi * z), -1.25 + 2.5 * y, .04 + 1.96 * z}; };
	for (int i = 0; i < N; i++) for (int k = 0; k < M; k++) { const Paint c = Dyed.Times(i % 4 ? 1 : .93); s.Quad(p(i, k), p(i + 1, k), p(i + 1, k + 1), p(i, k + 1), c); s.Quad(p(i, k + 1), p(i + 1, k + 1), p(i + 1, k), p(i, k), c); }
	for (int i = 0; i <= 5; i++) { const V3 a = p(i * 3, M); s.Bar(a + V3{-.10, 0, -.06}, a + V3{.02, 0, .03}, .012, .012, 5, Rope); }
}
/** On top of a scaffold: an arm with a wheel, 1.5 m outwards along x. Its rope and bucket are separate. */
void HoistArm(Shape &s)
{
	s.Bar({.9, 0, 0}, {.9, 0, 2.2}, .045, .045, 10, Pine); s.Bar({.9, 0, 2.1}, {2.35, 0, 2.35}, .045, .04, 10, Pine); s.Bar({.9, 0, 1.2}, {1.75, 0, 2.2}, .032, .032, 8, Pine);
	const Placed p(s, AlongY(s.at.Moved({2.25, 0, 2.12}))); s.Lathe({0, 0, -.05}, {{0, 0}, {.17, 0}, {.17, .02}, {.12, .05}, {.17, .08}, {.17, .10}, {0, .10}}, 18, Red);
}
/** A bucket with bricks that hangs on 1.2 m of rope. */
void Bucket(Shape &s)
{
	s.Bar({0, 0, .55}, {0, 0, 1.75}, .012, .012, 6, Rope); s.Lathe({0, 0, 0}, {{0, 0}, {.17, .01}, {.23, .40}, {.245, .41}, {.215, .42}, {.17, .1}, {0, .1}}, 18, Steel);
	std::vector<V3> v; for (int i = 0; i <= 8; i++) { const double a = Pi * i / 8; v.push_back({0, .23 * std::cos(a), .36 + .22 * std::sin(a)}); } s.Tube(v, .010, .010, 6, Black);
	for (int i = 0; i < 4; i++) s.Box({-.12 + (i % 2) * .13, -.12 + (i / 2) * .12, .28}, {-.02 + (i % 2) * .13, -.02 + (i / 2) * .12, .50}, RedBrick, .01);
}
/** 1.1 x .9 m on a wooden pallet, about .9 m high. */
void Bricks(Shape &s)
{
	Random r(9150);
	for (int i = 0; i < 3; i++) s.Box({-.55, -.42 + i * .37, 0}, {.55, -.32 + i * .37, .09}, Pine.Times(.85), .006);
	for (int i = 0; i < 6; i++) s.Box({-.56 + i * .19, -.45, .09}, {-.41 + i * .19, .45, .115}, Pine, .005);
	for (int z = 0; z < 9; z++) for (int i = 0; i < 4; i++) for (int k = 0; k < 7; k++) { if (z == 8 && (i > 1 || k > 4)) continue; if (z == 7 && i == 3 && k > 3) continue; const double x = -.51 + i * .255, y = -.42 + k * .12; s.Box({x + .003, y + .003, .115 + z * .078}, {x + .25, y + .115, .190 + z * .078}, Vary(Made(Surface::Brick, 0xFFFFFF, .9, true), r, .10), .006); }
}
/** 4 m along x and 2.4 m deep, with its door to -y. */
void SiteHut(Shape &s)
{
	Random r(9160);
	for (double x : {-1.5, 1.5}) s.Box({x - .15, -1.1, -.4}, {x + .15, 1.1, .25}, Limestone, .02);
	s.Box({-2, -1.15, .22}, {2, 1.15, 2.55}, Flat, .03);
	for (int i = 0; i < 20; i++) for (double k : {1.0, -1.0}) s.Box({-1.96 + i * .2, k * 1.16 - .018, .26}, {-1.79 + i * .2, k * 1.16 + .018, 2.5}, Vary(Flat, r, .05), .004);
	s.Beam({0, -1.35, 2.52}, {0, 1.35, 2.80}, {1, 0, 0}, 4.35, .07, Made(Surface::Plain, 0x4A4B50, .9), .015); s.Box({-2.0, .4, 2.4}, {2.0, 1.15, 2.70}, Flat, .01);
	s.Box({.55, -1.24, .28}, {1.45, -1.16, 2.25}, Paper, .015); s.Box({.63, -1.26, .36}, {1.37, -1.17, 2.17}, Pine, .01); s.Blob({.74, -1.29, 1.2}, {.04, .04, .04}, 8, Brass);
	s.Box({-1.4, -1.24, 1.05}, {-.1, -1.16, 2.0}, Paper, .015); s.Box({-1.32, -1.26, 1.13}, {-.18, -1.17, 1.92}, Glass, .005); s.Box({-.77, -1.27, 1.13}, {-.73, -1.17, 1.92}, Paper, .004); s.Box({-1.5, -1.36, .98}, {0, -1.15, 1.05}, Paper, .01);
	s.Box({.45, -1.85, -.1}, {1.55, -1.18, .16}, Pine, .015); Lantern(s, {1.68, -1.32, 2.35}, .30); s.Bar({1.68, -1.14, 2.36}, {1.68, -1.34, 2.36}, .015, .015, 6, Black);
	/* Boots, a kettle in the window and a chimney. */
	for (int i = 0; i < 2; i++) { s.Box({1.72 + i * .13, -1.45, 0}, {1.82 + i * .13, -1.18, .10}, Black, .03); s.Bar({1.77 + i * .13, -1.24, .08}, {1.77 + i * .13, -1.24, .36}, .05, .06, 9, Black); }
	s.Bar({-1.4, .6, 2.6}, {-1.4, .6, 3.35}, .07, .07, 12, Black); s.Lathe({-1.4, .6, 3.4}, {{.14, 0}, {.02, .10}, {0, .10}}, 12, Black);
}
/** 2.5 m along y, with its front at +x. */
void SiteFence(Shape &s)
{
	Random r(9170);
	for (double k : {-1.0, 0.0, 1.0}) s.Box({-.09, k * 1.15 - .045, -.35}, {-.005, k * 1.15 + .045, 1.28}, Pine.Times(.8), .008);
	for (double z : {.35, .95}) s.Box({-.05, -1.25, z}, {0, 1.25, z + .09}, Pine.Times(.9), .006);
	for (int i = 0; i < 16; i++) { const double y = -1.245 + i * .156, h = 1.30 + r.Around(.05); s.Box({.0, y, .06}, {.028, y + .148, h}, i % 4 < 2 ? Vary(Flat, r, .05) : Vary(Paper, r, .04), .006); }
}
/** Picture of the new house on two posts. Its front is at +x, 2.4 m wide. */
void SiteBoard(Shape &s)
{
	for (double k : {1.0, -1.0}) s.Box({-.12, k * .95 - .05, -.4}, {-.02, k * .95 + .05, 2.75}, Pine.Times(.85), .01);
	s.Box({-.02, -1.2, 1.15}, {.05, 1.2, 2.72}, Pine, .015); s.Box({.045, -1.13, 1.22}, {.062, 1.13, 2.65}, Made(Surface::Plain, 0xBFE0E6, .6), .004);
	s.Box({.06, -1.13, 1.22}, {.07, 1.13, 1.55}, Made(Surface::Plain, 0x8FB85A, .6), .003);
	s.Box({.065, -.55, 1.48}, {.085, .35, 2.02}, Paper, .004); { const V3 roof[] = {{0, -.66, 2.0}, {0, .46, 2.0}, {0, .25, 2.40}, {0, -.45, 2.40}}; s.Plate(roof, .065, .092, Flat); }
	for (int i = 0; i < 3; i++) s.Box({.08, -.46 + i * .28, 1.70}, {.093, -.30 + i * .28, 1.90}, Glass, .002);
		s.Box({.08, .02, 1.48}, {.094, .16, 1.68}, Oak, .002);
	{ Placed p(s, FaceForward(s.at.Moved({.066, .78, 1.75}))); s.Lathe({0, 0, 0}, {{.21, 0}, {.20, .02}, {0, .02}}, 18, Made(Surface::Leaf, 0x5C9A42, .7)); } s.Box({.064, .75, 1.40}, {.08, .81, 1.6}, Bark, .003);
	s.Box({-.10, -1.32, 2.70}, {.14, 1.32, 2.77}, Flat, .01);
}
void Barrow(Shape &s)
{
	/* Its wheel is at x = .75. */
	{ Placed p(s, AlongY(s.at.Moved({.75, 0, .20}))); s.Lathe({0, 0, -.045}, {{0, .02}, {.13, .02}, {.14, 0}, {.20, .01}, {.20, .08}, {.14, .09}, {.13, .07}, {0, .07}}, 20, Rubber); }
	for (double k : {1.0, -1.0}) { s.Beam({.80, k * .12, .20}, {-.95, k * .30, .62}, {0, 1, 0}, .045, .05, Pine, .008); s.Beam({-.30, k * .23, .46}, {-.42, k * .26, 0}, {0, 1, 0}, .04, .05, Pine.Times(.9), .006); }
	const Placed p(s, s.at.Moved({.12, 0, .42}).Tipped(-.10));
	const V3 low[4] = {{-.38, -.22, 0}, {.30, -.20, 0}, {.30, .20, 0}, {-.38, .22, 0}}, high[4] = {{-.52, -.36, .34}, {.62, -.32, .36}, {.62, .32, .36}, {-.52, .36, .34}};
	s.Quad(low[3], low[2], low[1], low[0], Tint); for (int i = 0; i < 4; i++) { const int j = (i + 1) % 4; s.Quad(low[i], low[j], high[j], high[i], Tint); s.Quad(high[i], high[j], low[j], low[i], Tint.Times(.7)); s.Bar(high[i], high[j], .018, .018, 6, Black); }
	Random r(9180); Heap(s, {.04, 0, .27}, .48, .30, .20, Sand, r);
}
/** A small tower for the toilet of the workers, 1.1 m square, with its door at +x. */
void Privy(Shape &s)
{
	Random r(9190);
	for (int side = 0; side < 4; side++) { const Placed p(s, s.at.Turned(side * Pi / 2)); for (int i = 0; i < 7; i++) s.Box({.50, -.55 + i * .157, .06}, {.54, -.40 + i * .157, 2.15}, Vary(Flat, r, .06), .005); }
	s.Box({-.52, -.52, 0}, {.52, .52, .12}, Pine.Times(.7), .01);
	s.Beam({-.68, 0, 2.30}, {.72, 0, 2.38}, {0, 1, 0}, 1.4, .05, Made(Surface::Plain, 0x4A4B50, .9), .01);
	s.Box({.535, -.38, .15}, {.565, .38, 2.02}, Paper, .008);
	{ Placed p(s, FaceForward(s.at.Moved({.566, 0, 1.68}))); s.Lathe({0, 0, 0}, {{.10, 0}, {.10, .008}, {0, .008}}, 16, Black); s.Lathe({.045, -.02, .004}, {{.085, 0}, {.085, .008}, {0, .008}}, 16, Paper); }
	s.Blob({.59, .30, 1.05}, {.03, .03, .03}, 8, Brass);
}
/** Lies level, 2.2 m along x: bags of cement below a cloth. */
void Bags(Shape &s)
{
	Random r(9195);
	for (int z = 0; z < 4; z++) for (int i = 0; i < 3 - z / 2; i++) for (int k = 0; k < 2; k++) s.Box({-.95 + i * .62 + z * .06 + r.Around(.03), -.40 + k * .42 + r.Around(.02), z * .15}, {-.37 + i * .62 + z * .06, .0 + k * .42, z * .15 + .16}, Vary(Made(Surface::Cloth, 0xE6DCC6, .95), r, .05), .06);
	s.Box({-.90, -.1, .12}, {-.60, .2, .121}, Red, .001);
}

/* ---- Machines. ---- */

void DiggerTracks(Shape &s)
{
	for (double k : {1.0, -1.0}) {
		std::vector<V3> v; for (int i = 0; i <= 36; i++) { const double t = i / 36.0 * 2 * Pi, x = 1.10 * std::clamp(std::cos(t) * 1.6, -1.0, 1.0); v.push_back({x + .30 * std::cos(t), 0, .34 + .30 * std::sin(t)}); }
		for (int i = 0; i < 36; i++) { const V3 a = v[i], b = v[i + 1]; s.Beam({a.x, k * .88, a.z}, {b.x, k * .88, b.z}, {0, 1, 0}, .42, .07, i % 2 ? Rubber : Rubber.Times(1.5), .008); }
		for (int i = 0; i < 5; i++) { const Placed p(s, AlongY(s.at.Moved({-1.05 + i * .525, k * .88, .33}))); s.Lathe({0, 0, -.18}, {{0, 0}, {i % 4 ? .17 : .24, 0}, {i % 4 ? .17 : .24, .36}, {0, .36}}, 18, Tint.Times(.8)); s.Lathe({0, 0, -.20}, {{0, 0}, {.07, 0}, {.07, .40}, {0, .40}}, 10, Black); }
	}
	s.Box({-.75, -.72, .30}, {.75, .72, .55}, Black, .03); s.Lathe({0, 0, .5}, {{.55, 0}, {.55, .22}, {0, .22}}, 24, Black);
	s.Beam({1.45, 0, .05}, {1.62, 0, .48}, {0, 1, 0}, 2.15, .05, Tint, .015); for (double k : {.4, -.4}) s.Beam({.6, k, .36}, {1.5, k, .28}, {0, 1, 0}, .10, .10, Black, .01);
}
/** Turns around z, .72 m above the ground. The arm is fixed at (.95, -.25, .55). */
void DiggerBody(Shape &s)
{
	Hull h; h.step = .2; h.levels = {{0, 1.05, -1.60, 1.02, .30}, {.12, 1.10, -1.70, 1.08, .34}, {.75, 1.05, -1.72, 1.08, .34}, {.95, .95, -1.60, 1.0, .34}}; h.Top(.10, .25); h.Skin(s, [](double) { return Tint; }); h.Band(s, .10, .22, .02, Black);
	s.Box({-1.0, -1.1, .35}, {-.35, -1.06, .72}, Black, .01); for (int i = 0; i < 4; i++) s.Box({-.98, -1.115, .40 + i * .08}, {-.37, -1.08, .44 + i * .08}, Steel, .004);
	/* The cabin, with its driver. */
	const double x0 = -.35, x1 = .98, y0 = .12, y1 = .98, z1 = 2.05;
	for (double x : {x0, x1}) for (double y : {y0, y1}) s.Beam({x, y, .8}, {x - (x > 0 ? .12 : 0), y, z1}, {0, 1, 0}, .07, .07, Tint, .012);
	s.Box({x0 - .10, y0 - .10, z1}, {x1 + .08, y1 + .08, z1 + .10}, Tint, .04); s.Box({x0, y0, .8}, {x1, y1, 1.05}, Tint, .03);
	Person(s, {.18, .55, 1.15}, Made(Surface::Cloth, 0xE07B2C, .9), Made(Surface::Plain, 0xF1C644, .5), true); s.Box({-.15, .30, .95}, {.35, .80, 1.13}, Black, .04);
	s.Box({x0 - .02, y0 + .06, 1.15}, {x0 + .01, y1 - .06, z1 - .08}, Glass, .004);
	RoundLamp(s, {1.02, .28, z1 - .05}, .07, .06, Black, Light); RoundLamp(s, {1.02, .82, z1 - .05}, .07, .06, Black, Light);
	s.Bar({-1.2, -.55, .95}, {-1.2, -.55, 1.55}, .05, .05, 10, Black); s.Bar({-1.2, -.55, 1.53}, {-1.32, -.55, 1.64}, .05, .055, 10, Black);
	s.Lathe({.2, .55, z1 + .1}, {{.07, 0}, {.07, .10}, {.03, .15}, {0, .15}}, 12, Made(Surface::Lamp, 0xF7A02E, .4));
	for (double y : {-.38, -.12}) s.Box({.75, y - .03, .2}, {1.12, y + .03, .75}, Tint.Times(.85), .02);
}
/** Bent arm along x, 2.6 m from joint to joint. */
void DiggerBoom(Shape &s)
{
	s.Beam({-.08, 0, 0}, {1.25, 0, .42}, {0, 1, 0}, .20, .28, Tint, .02); s.Beam({1.15, 0, .42}, {2.66, 0, 0}, {0, 1, 0}, .19, .24, Tint, .02);
	s.Bar({.25, 0, -.28}, {.95, 0, .10}, .065, .065, 10, Black); s.Bar({.9, 0, .08}, {1.35, 0, .32}, .035, .035, 8, Steel); s.Bar({1.2, 0, .68}, {2.0, 0, .55}, .06, .06, 10, Black); s.Bar({1.95, 0, .56}, {2.62, 0, .28}, .032, .032, 8, Steel);
	for (double x : {0.0, 2.6}) { const Placed p(s, AlongY(s.at.Moved({x, 0, 0}))); s.Lathe({0, 0, -.15}, {{0, 0}, {.09, 0}, {.09, .30}, {0, .30}}, 12, Black); }
	for (double k : {.105, -.105}) s.Tube(std::array<V3, 4>{V3{.1, k, .16}, {1.2, k, .60}, {1.4, k, .58}, {2.5, k, .20}}, .014, .014, 6, Rubber);
}
/** 1.5 m along x, from the boom to the scoop. */
void DiggerStick(Shape &s)
{
	s.Beam({-.35, 0, .16}, {1.55, 0, 0}, {0, 1, 0}, .16, .22, Tint, .02); s.Beam({-.42, 0, .17}, {-.05, 0, .0}, {0, 1, 0}, .15, .2, Tint, .02);
	s.Bar({.0, 0, .24}, {.65, 0, .23}, .05, .05, 10, Black); s.Bar({.62, 0, .23}, {1.25, 0, .20}, .028, .028, 8, Steel); s.Bar({1.25, 0, .20}, {1.62, 0, .16}, .03, .03, 8, Black);
}
/** Hangs on its joint; x points to its teeth, and it is open towards -z. */
void DiggerScoop(Shape &s)
{
	constexpr int N = 9; constexpr double W = .36;
	std::vector<V3> o; for (int i = 0; i <= N; i++) { const double t = i / double(N) * Pi * .80; o.push_back({.05 + .34 * (1 - std::cos(t)), 0, .02 + .30 * std::sin(t)}); }
	for (int i = 0; i < N; i++) { const V3 a = o[i], b = o[i + 1]; s.Beam(a, b, {0, 1, 0}, 2 * W, .035, Black.Times(1.5), .005); for (double k : {1.0, -1.0}) { const V3 mid{.36, k * W, -.02}, p{a.x, k * W, a.z}, q{b.x, k * W, b.z}; s.Tri(p, q, mid, Black.Times(1.4)); const V3 in{0, k * -.008, 0}; s.Tri(q + in, p + in, mid + in, Black.Times(1.4)); } }
	for (int i = 0; i < 5; i++) s.Beam({o[N].x - .02, -.30 + i * .15, o[N].z + .02}, {o[N].x + .10, -.30 + i * .15, o[N].z - .10}, {0, 1, 0}, .06, .03, Steel, .006);
	Random r(9200); s.Blob({.36, 0, .10}, {.26, .30, .15}, 12, Earth);
	const Placed p(s, AlongY(s.at)); s.Lathe({0, 0, -.16}, {{0, 0}, {.08, 0}, {.08, .32}, {0, .32}}, 12, Black);
}
/** Its drums turn on their own: they are at x = 1.05 and -1.05, .55 m above the ground. */
void RollerBody(Shape &s)
{
	s.Box({-.95, -.62, .72}, {.95, .62, 1.05}, Tint, .05); s.Box({.12, -.55, 1.03}, {1.0, .55, 1.55}, Tint, .08); for (int i = 0; i < 5; i++) s.Box({1.0, -.42, 1.12 + i * .075}, {1.02, .42, 1.16 + i * .075}, Black, .004);
	for (double x : {1.05, -1.05}) for (double k : {1.0, -1.0}) { s.Box({x - .10, k * .72 - .03, .47}, {x + .10, k * .72 + .03, 1.02}, Black, .02); s.Beam({x, k * .66, .95}, {x * .6, k * .60, .95}, {0, 0, 1}, .14, .10, Black, .01); }
	Person(s, {-.52, 0, 1.28}, Made(Surface::Cloth, 0xE07B2C, .9), Made(Surface::Plain, 0xF1C644, .5), true); s.Box({-.85, -.26, 1.05}, {-.35, .26, 1.27}, Black, .04);
	for (double x : {-.92, .20}) for (double k : {1.0, -1.0}) s.Bar({x, k * .55, 1.0}, {x, k * .55, 2.55}, .028, .028, 8, Black);
	s.Box({-1.15, -.70, 2.55}, {.42, .70, 2.63}, Tint, .03); for (int i = 0; i < 8; i++) s.Box({-1.16, -.69 + i * .175, 2.44}, {-1.13, -.53 + i * .175, 2.58}, i % 2 ? Paper : Red, .01);
	s.Bar({.55, .3, 1.5}, {.55, .3, 2.15}, .04, .04, 10, Black); RoundLamp(s, {1.02, .42, 1.42}, .08, .06, Black, Light); RoundLamp(s, {1.02, -.42, 1.42}, .08, .06, Black, Light);
	s.Bar({-.08, 0, 1.3}, {.12, 0, 1.55}, .02, .02, 6, Black); { const Placed p(s, s.at.Moved({-.10, 0, 1.58}).Tipped(-.6)); std::vector<V3> v; for (int i = 0; i <= 16; i++) v.push_back({.17 * std::cos(Pi * i / 8), .17 * std::sin(Pi * i / 8), 0}); s.Tube(v, .016, .016, 6, Black); }
}
void RollerDrum(Shape &s)
{
	const Placed p(s, AlongY(s.at));
	s.Lathe({0, 0, -.64}, {{0, .06}, {.46, .06}, {.50, 0}, {.55, .02}, {.55, 1.26}, {.50, 1.28}, {.46, 1.22}, {0, 1.22}}, 32, Steel);
	for (double z : {-.60, .60}) for (int i = 0; i < 6; i++) { const double a = i * Pi / 3; s.Bar({.10 * std::cos(a), .10 * std::sin(a), z}, {.44 * std::cos(a), .44 * std::sin(a), z}, .03, .03, 6, Tint, true); }
}

/* ---- Road works. ---- */

void Cone(Shape &s) { s.Box({-.19, -.19, 0}, {.19, .19, .04}, Rubber, .012); s.Lathe({0, 0, .04}, {{.13, 0}, {.10, .16}}, 18, Red); s.Lathe({0, 0, .20}, {{.10, 0}, {.072, .15}}, 18, Paper); s.Lathe({0, 0, .35}, {{.072, 0}, {.03, .22}, {.02, .24}, {0, .24}}, 18, Red); }
/** Three-cornered sign on legs, with a person who digs. Its front is at +x. */
void WorksSign(Shape &s)
{
	auto tri = [&](double q, double x0, double x1, const Paint &p) { const V3 c[] = {{0, -q, .55 + (.72 - q) * .55}, {0, q, .55 + (.72 - q) * .55}, {0, 0, .55 + (.72 - q) * .55 + q * 1.72}}; s.Plate(c, x0, x1, p); };
	tri(.72, .0, .03, Red); tri(.52, .03, .042, Made(Surface::Plain, 0xF6D36A, .55));
	const Paint ink = Black; auto bar = [&](double y0, double z0, double y1, double z1, double w) { s.Beam({.046, y0, z0}, {.046, y1, z1}, {0, z1 - z0, y0 - y1}, w, .012, ink, .003); };
	{ const Placed p(s, FaceForward(s.at.Moved({.04, .03, 1.17}))); s.Lathe({0, 0, 0}, {{.065, 0}, {.065, .012}, {0, .012}}, 14, ink); }
	bar(.05, 1.10, .10, .88, .09); bar(.10, .88, .20, .70, .06); bar(.09, .88, .02, .70, .06); bar(.05, 1.06, -.12, .92, .045); bar(.02, 1.0, -.24, .74, .025); for (int i = 0; i < 3; i++) s.Blob({.045, -.26 - i * .04, .70 + (i == 1) * .03}, {.01, .06, .05}, 8, ink);
	for (double k : {1.0, -1.0}) { s.Beam({-.01, k * .42, .95}, {.12, k * .50, 0}, {0, 1, 0}, .05, .03, Steel, .004); s.Beam({-.02, k * .30, 1.1}, {-.50, k * .40, 0}, {0, 1, 0}, .05, .03, Steel, .004); }
	s.Blob({-.18, 0, .10}, {.20, .32, .12}, 12, Made(Surface::Cloth, 0xD9C08E, .95));
}
/** Striped tent over a hole, 2.4 m square, open at +x. */
void WorksTent(Shape &s)
{
	for (double x : {-1.1, 1.1}) for (double k : {1.0, -1.0}) s.Bar({x, k * 1.1, 0}, {x, k * 1.1, 1.75}, .03, .03, 8, Pine);
	constexpr int N = 8;
	for (int side = 0; side < 4; side++) {
		const Placed p(s, s.at.Turned(side * Pi / 2));
		for (int i = 0; i < N; i++) {
			const Paint c = i % 2 ? Made(Surface::Cloth, 0xF8F0DC, .85) : Dyed; const double y0 = -1.18 + i * 2.36 / N, y1 = y0 + 2.36 / N;
			auto roof = [&](double y, double t) { return V3{1.18 * (1 - t), y * (1 - t), 1.75 + .85 * t - .10 * std::sin(Pi * t)}; };
			for (int q = 0; q < 5; q++) { const V3 a = roof(y0, q / 5.0), b = roof(y1, q / 5.0), d = roof(y0, (q + 1) / 5.0), e = roof(y1, (q + 1) / 5.0); s.Quad(a, b, e, d, c); { const V3 in{-.004, 0, -.006}; s.Quad(d + in, e + in, b + in, a + in, c.Times(.8)); } }
			const double bottom = side == 0 ? 1.52 : .10; s.Quad({1.18, y0, bottom}, {1.18, y1, bottom}, {1.18, y1, 1.75}, {1.18, y0, 1.75}, c); s.Quad({1.175, y1, bottom}, {1.175, y0, bottom}, {1.175, y0, 1.75}, {1.175, y1, 1.75}, c.Times(.8));
		}
	}
	s.Bar({0, 0, 2.5}, {0, 0, 2.85}, .02, .02, 6, Pine); { const V3 f[] = {{0, 0, 2.62}, {0, .30, 2.72}, {0, 0, 2.84}}; s.Plate(f, -.006, .006, Red); }
	s.Lathe({0, 0, .0}, {{.62, 0}, {.62, .06}, {.45, .08}, {.42, .03}, {0, .03}}, 24, Black);
	Lantern(s, {.4, 0, 2.1}, .30); s.Box({-.9, -.8, 0}, {-.5, -.4, .35}, Red, .02); s.Box({-.88, -.62, .35}, {-.52, -.58, .45}, Black, .01);
}
/** Six tubes of clay on two beams, 3 m along x. */
void Tubes(Shape &s)
{
	for (double x : {-1.0, 1.0}) s.Box({x - .07, -.95, 0}, {x + .07, .95, .10}, Pine, .01);
	for (int i = 0; i < 6; i++) {
		const int row = i < 3 ? 0 : i < 5 ? 1 : 2; const double y = (i - (row == 0 ? 1.0 : row == 1 ? 3.5 : 5.0)) * .52; const Placed p(s, FaceForward(s.at.Moved({(i % 2) * .08 - .04, y, .36 + row * .45})));
		s.Lathe({0, 0, -1.5}, {{.20, 0}, {.255, 0}, {.255, 2.75}, {.31, 2.80}, {.31, 3.0}, {.24, 3.0}, {.20, 2.7}, {.20, 0}}, 24, Clay.Times(.9 + .05 * (i % 3)));
	}
}
void EarthHeap(Shape &s) { Random r(9220); Heap(s, {0, 0, 0}, 1.7, 1.25, 1.0, Earth, r); for (int i = 0; i < 12; i++) { const double a = r.In(0, 2 * Pi), d = r.In(.9, 1.9), q = r.In(.06, .15); s.Blob({d * std::cos(a), d * .75 * std::sin(a), q * .3 + std::max(0.0, .35 - .2 * d)}, {q, q, q * .7}, 7, i % 2 ? Deep : Rubble); } s.Bar({.3, .1, .8}, {-.35, .35, 1.75}, .02, .02, 8, Pine); s.Bar({-.44, .29, 1.72}, {-.26, .41, 1.78}, .02, .02, 8, Pine); }
/** A pot of hot tar on two wheels. Its chimney ends at (-.45, 0, 1.75). */
void TarPot(Shape &s)
{
	for (double k : {1.0, -1.0}) { const Placed p(s, AlongY(s.at.Moved({0, k * .55, .36}))); s.Lathe({0, 0, -.05}, {{0, 0}, {.10, 0}, {.30, .03}, {.36, 0}, {.36, .10}, {.30, .07}, {.10, .10}, {0, .10}}, 24, Red); }
	s.Bar({0, -.6, .36}, {0, .6, .36}, .035, .035, 8, Black); { const Placed p(s, FaceForward(s.at.Moved({0, 0, .75}))); s.Lathe({0, 0, -.75}, {{0, 0}, {.25, .02}, {.38, .12}, {.40, .75}, {.38, 1.38}, {.25, 1.48}, {0, 1.50}}, 28, Black.Times(1.3)); for (double z : {-.45, .45}) s.Lathe({0, 0, z - .03}, {{.395, 0}, {.42, 0}, {.42, .06}, {.395, .06}}, 28, Brass); }
	s.Bar({-.45, 0, 1.0}, {-.45, 0, 1.70}, .06, .06, 12, Black); s.Lathe({-.45, 0, 1.68}, {{.06, 0}, {.10, .05}, {.10, .08}, {.05, .08}}, 14, Black); s.Beam({.6, 0, .5}, {1.6, 0, .15}, {0, 1, 0}, .07, .07, Black, .01); s.Box({.05, -.18, 1.10}, {.40, .18, 1.17}, Black, .02); s.Bar({.55, .42, .55}, {.9, .60, 1.35}, .018, .018, 6, Pine);
	s.Bar({.70, .2, .65}, {.92, .2, .60}, .03, .03, 8, Brass); s.Lathe({.92, .2, 0}, {{.0, .01}, {.14, .01}, {.18, .30}, {.16, .30}, {.12, .25}, {0, .25}}, 16, Steel);
}

/* ---- Tools and instruments. In a hand: the hand is at the origin and x points forward. ---- */

void Hammer(Shape &s) { s.Bar({-.10, 0, 0}, {.28, 0, 0}, .017, .015, 8, Pine); s.Box({.24, -.03, -.09}, {.31, .03, .07}, Black, .008); }
void Shovel(Shape &s) { s.Bar({-.55, 0, 0}, {.72, 0, 0}, .018, .018, 8, Pine); s.Bar({-.55, -.08, 0}, {-.55, .08, 0}, .02, .02, 8, Pine); const V3 o[] = {{0, -.12, .70}, {0, .12, .70}, {0, .13, .92}, {0, 0, 1.04}, {0, -.13, .92}}; Frame f = s.at; const Frame g = f; f.x = g.z; f.y = g.y * -1.0; f.z = g.x; const Placed p(s, f); s.Plate(o, -.012, .012, Steel); }
void Broom(Shape &s) { s.Bar({-.60, 0, 0}, {.85, 0, 0}, .017, .017, 8, Pine); s.Box({.83, -.22, -.03}, {.90, .22, .03}, Oak, .01); Random r(9230); for (int i = 0; i < 18; i++) s.Bar({.90, -.21 + i * .0247, 0}, {1.05, -.22 + i * .026, r.Around(.02)}, .012, .009, 4, Rope); }
void Trumpet(Shape &s) { s.Bar({-.10, 0, .02}, {.30, 0, .02}, .012, .012, 10, Gilt); { const Placed p(s, FaceForward(s.at.Moved({.30, 0, .02}))); s.Lathe({0, 0, 0}, {{.012, 0}, {.025, .08}, {.08, .17}, {.085, .17}, {.06, .15}, {0, .05}}, 20, Gilt); } const V3 bow[] = {{.25, 0, .02}, {.30, 0, -.03}, {.25, 0, -.08}, {.0, 0, -.08}, {-.05, 0, -.03}, {0, 0, .02}}; s.Tube(bow, .012, .012, 8, Gilt); for (int i = 0; i < 3; i++) s.Bar({.07 + i * .05, 0, -.08}, {.07 + i * .05, 0, .07}, .012, .012, 8, Gilt); }
/** Hangs before a person whose feet are at the origin. */
void Drum(Shape &s)
{
	const Placed p(s, s.at.Moved({.42, 0, .98}).Tipped(.10)); s.Lathe({0, 0, -.24}, {{0, 0}, {.27, 0}, {.27, .05}}, 26, Paper); s.Lathe({0, 0, -.19}, {{.255, 0}, {.255, .34}}, 26, Dyed); s.Lathe({0, 0, .10}, {{.27, 0}, {.28, .02}, {.28, .06}, {.25, .07}, {0, .07}}, 26, Paper); s.Lathe({0, 0, -.24}, {{.262, 0}, {.285, 0}, {.285, .05}, {.262, .05}}, 26, Gilt); s.Lathe({0, 0, .09}, {{.262, 0}, {.285, 0}, {.285, .05}, {.262, .05}}, 26, Gilt);
	for (int i = 0; i < 12; i++) { const double a = i * Pi / 6, b = a + Pi / 12; s.Bar({.262 * std::cos(a), .262 * std::sin(a), -.18}, {.262 * std::cos(b), .262 * std::sin(b), .09}, .006, .006, 4, Paper); s.Bar({.262 * std::cos(a + Pi / 6), .262 * std::sin(a + Pi / 6), -.18}, {.262 * std::cos(b), .262 * std::sin(b), .09}, .006, .006, 4, Paper); }
}
void DrumStick(Shape &s) { s.Bar({-.08, 0, 0}, {.30, 0, 0}, .012, .009, 7, Pine); s.Blob({.31, 0, 0}, {.022, .02, .02}, 8, Pine); }
/** Paper flag on a stick in a hand. */
void HandFlag(Shape &s) { s.Bar({0, 0, -.12}, {0, 0, .42}, .010, .008, 7, Pine); for (int i = 0; i < 6; i++) { auto z = [](double t) { return .030 * std::sin(t * 5); }; const double a = i / 6.0, b = (i + 1) / 6.0; const V3 p{a * .34, z(a), .18}, q{b * .34, z(b), .18}, u{b * .34, z(b), .41}, v{a * .34, z(a), .41}; const Paint c = i == 2 || i == 3 ? Paper : Dyed; s.Quad(p, q, u, v, c); s.Quad(v, u, q, p, c); } }

/* ---- Feasts. ---- */

/** Rope with 13 flags, 5 m along y; both ends are at z = 0 and it hangs down .45 m. */
void Bunting(Shape &s)
{
	auto at = [](double t) { return V3{0, -2.5 + 5 * t, -.45 * 4 * t * (1 - t)}; };
	std::vector<V3> v; for (int i = 0; i <= 20; i++) v.push_back(at(i / 20.0)); s.Tube(v, .010, .010, 5, Rope);
	const Paint all[] = {Dyed, Paper.Times(1), Made(Surface::Cloth, 0xE9B23C, .8), Dyed, Made(Surface::Cloth, 0xD8503C, .8)};
	Random r(9240);
	for (int i = 0; i < 13; i++) { const V3 p = at((i + .5) / 13); const double lean = r.Around(.08); const Paint &c = all[i % 5]; const V3 a = p + V3{0, -.145, 0}, b = p + V3{0, .145, 0}, d = p + V3{lean, 0, -.40}, e = p + V3{lean * .5 + .03, 0, -.18}; for (auto [x, y, z] : {std::array<V3, 3>{a, b, e}, {b, d, e}, {d, a, e}}) { s.Tri(x, y, z, c); const V3 in{-.005, 0, 0}; s.Tri(y + in, x + in, z + in, c.Times(.9)); } }
}
/** Pole of 3.6 m with stripes and a golden ball, for buntings at z = 3.4. */
void FeastPole(Shape &s)
{
	s.Lathe({0, 0, 0}, {{.24, 0}, {.24, .10}, {.14, .16}, {.06, .20}}, 20, Paper);
	constexpr int N = 14, M = 40;
	for (int k = 0; k < M; k++) for (int i = 0; i < N; i++) { auto p = [&](int a, int b) { const double t = 2 * Pi * a / N + b * .16; return V3{.052 * std::cos(t), .052 * std::sin(t), .18 + b * 3.4 / M}; }; s.Quad(p(i, k), p(i + 1, k), p(i + 1, k + 1), p(i, k + 1), i % N < N / 2 ? Dyed : Made(Surface::Cloth, 0xF8F2E4, .8)); }
	s.Blob({0, 0, 3.66}, {.10, .10, .10}, 18, Gilt); s.Lathe({0, 0, 3.52}, {{.05, 0}, {.09, .03}, {.05, .06}}, 14, Gilt);
	for (int i = 0; i < 3; i++) { const double a = i * 2.1; const V3 v[] = {{.05 * std::cos(a), .05 * std::sin(a), 3.45}, {.22 * std::cos(a + .3), .22 * std::sin(a + .3), 3.2}, {.12 * std::cos(a + .7), .12 * std::sin(a + .7), 2.85}, {.24 * std::cos(a + 1), .24 * std::sin(a + 1), 2.5}}; for (int k = 0; k < 3; k++) { s.Beam(v[k], v[k + 1], {-std::sin(a), std::cos(a), 0}, .07, .006, i == 1 ? Made(Surface::Cloth, 0xE9B23C, .8) : Dyed, .001); } }
}
/** Arch of leaves and flowers, 3.2 m wide along y and 3.3 m high, with a shield in the colour of the company. */
void FlowerArch(Shape &s)
{
	Random r(9250);
	auto at = [](double t) { const double a = Pi * t; return t < .0 ? V3{} : V3{0, 1.6 * std::cos(a) * (1 + .0 * a), 1.75 + 1.45 * std::sin(a)}; };
	auto place = [&](double u) { return u < .28 ? V3{0, 1.6, u / .28 * 1.75} : u > .72 ? V3{0, -1.6, (1 - u) / .28 * 1.75} : at((u - .28) / .44); };
	std::vector<V3> v; for (int i = 0; i <= 50; i++) v.push_back(place(i / 50.0)); s.Tube(v, .06, .06, 9, Pine);
	const uint32_t petals[] = {0xE2553F, 0xF6D36A, 0xFFF6E4, 0xE98AAE, 0xE8873A};
	for (int i = 0; i < 520; i++) { const V3 p = place(r.Unit()); const V3 out = Norm({r.Around(1), r.Around(1), r.Around(1)}); Leaf(s, p + out * .05, Norm(out + V3{0, 0, .2}), {.3, .2, 1}, r.In(.12, .22), .07, Vary(i % 3 ? Green : DeepGreen, r, .2)); }
	for (int i = 0; i < 90; i++) { const V3 p = place((i + r.Unit()) / 90); const V3 out = Norm({r.Around(1) + (i % 2 ? .8 : -.8), r.Around(.7), r.Around(.7)}); Bloom(s, p + out * .16, out, r.In(.06, .10), Made(Surface::Leaf, petals[r.Below(5)], .6)); }
	const V3 shield[] = {{0, -.34, 3.52}, {0, -.30, 3.10}, {0, 0, 2.86}, {0, .30, 3.10}, {0, .34, 3.52}}; s.Plate(shield, -.10, .10, Gilt); const V3 inner[] = {{0, -.27, 3.46}, {0, -.24, 3.13}, {0, 0, 2.94}, {0, .24, 3.13}, {0, .27, 3.46}}; s.Plate(inner, -.115, .115, Flat);
}
void ConfettiPiece(Shape &s) { constexpr int N = 6; auto p = [](int i, double y, double low) { const double t = i / double(N); return V3{-.05 + .1 * t, y, .012 * std::cos(t * Pi) * std::cos(t * Pi) - low}; }; for (int i = 0; i < N; i++) { s.Quad(p(i, -.03, 0), p(i + 1, -.03, 0), p(i + 1, .03, 0), p(i, .03, 0), Dyed); s.Quad(p(i, .03, .001), p(i + 1, .03, .001), p(i + 1, -.03, .001), p(i, -.03, .001), Dyed); } }

/* ---- Statue and waypoints. ---- */

/** The same person in the toy world: of painted wood, with a key in its back. */
void ToyOwner(Shape &s)
{
	WorldPlinth(s, 3);
	const Placed up(s, s.at.Moved({0, 0, 2.10}));
	const Paint wood = Made(Surface::Plain, 0xF4C79A, .45), dark = Made(Surface::Plain, 0x2C3550, .4), white = Made(Surface::Plain, 0xFFF8EA, .4);
	for (double k : {1.0, -1.0}) { s.Blob({.07, k * .15, .08}, {.22, .12, .10}, 14, dark); s.Bar({0, k * .15, .1}, {0, k * .15, .85}, .115, .125, 16, white); }
	s.Lathe({0, 0, .80}, {{0, 0}, {.30, 0}, {.33, .06}, {.33, .12}, {.30, .16}, {.29, .80}, {.33, .90}, {.27, 1.02}, {.10, 1.06}, {0, 1.06}}, 26, Flat); s.Lathe({0, 0, 1.18}, {{.303, 0}, {.315, .02}, {.315, .08}, {.300, .10}}, 26, ToyPaint(2));
	for (int i = 0; i < 3; i++) s.Blob({.29, 0, 1.08 + (i ? .14 + i * .14 : 0)}, {.03, .045, .045}, 10, ToyPaint(2));
	const V3 point[] = {{0, -.32, 1.72}, {.35, -.42, 1.80}, {.72, -.44, 1.98}}, hold[] = {{0, .32, 1.72}, {.04, .44, 1.45}, {.16, .42, 1.18}};
	s.Tube(point, .10, .085, 14, Flat); s.Tube(hold, .10, .085, 14, Flat); s.Blob({.80, -.44, 2.02}, {.11, .10, .10}, 14, white); s.Blob({.19, .42, 1.10}, {.10, .10, .11}, 14, white);
	s.Blob({0, 0, 2.12}, {.27, .27, .28}, 24, wood); s.Blob({.27, 0, 2.11}, {.05, .045, .045}, 10, ToyPaint(0));
	for (double k : {1.0, -1.0}) { s.Blob({.245, k * .095, 2.17}, {.025, .03, .045}, 10, dark); s.Blob({.225, k * .155, 2.06}, {.03, .05, .04}, 10, Made(Surface::Plain, 0xF08C7C, .5)); }
	s.Lathe({0, 0, 2.30}, {{0, -.02}, {.36, -.02}, {.37, .02}, {.235, .04}, {.215, .42}, {.235, .46}, {.22, .48}, {0, .48}}, 26, dark); s.Lathe({0, 0, 2.34}, {{.236, 0}, {.245, .02}, {.24, .09}, {.23, .10}}, 26, ToyPaint(2));
	/* The key. */
	s.Bar({-.30, 0, 1.42}, {-.58, 0, 1.42}, .035, .035, 10, Gilt);
	for (double k : {1.0, -1.0}) { V3 ring[13]; for (int i = 0; i < 13; i++) { const double a = i * Pi / 6; ring[i] = {-.60, k * .16 + .13 * std::cos(a), 1.42 + .13 * std::sin(a)}; } s.Tube(ring, .035, .035, 8, Gilt); }
}
/** The owner of a company, who points to where the rails go. It looks along x and is 4.9 m high. */
void OwnerStatue(Shape &s, int world = -1)
{
	if (world == 3) { ToyOwner(s); return; }
	if (world >= 0) WorldPlinth(s, world); else
	{ const Placed turned(s, s.at.Turned(Pi / 8)); // A flat side to the front.
	s.Lathe({0, 0, -.4}, {{1.55, 0}, {1.55, .55}, {1.50, .60}, {1.25, .60}, {1.25, .78}, {1.20, .82}, {0, .82}}, 8, Limestone);
	s.Lathe({0, 0, .42}, {{.95, 0}, {.95, .18}, {.80, .28}, {.76, 1.35}, {.92, 1.48}, {.92, 1.62}, {.70, 1.68}, {0, 1.68}}, 8, Made(Surface::Stone, 0xCFC3B0, .8)); }
	{ const Placed front(s, s.at.Moved({world == 0 ? .23 : world == 1 ? .06 : world == 2 ? .08 : 0, 0, 0}));
	s.Box({.66, -.30, .80}, {.76, .30, 1.50}, Gilt, .02); s.Box({.755, -.25, .86}, {.77, .25, 1.44}, Flat, .008); { const Placed p(s, FaceForward(s.at.Moved({.77, 0, 1.22}))); s.Lathe({0, 0, 0}, {{.13, 0}, {.13, .012}, {.09, .016}, {.09, .006}, {0, .006}}, 20, Gilt); } for (int i = 0; i < 2; i++) s.Box({.77, -.17 + i * .04, .98 - i * .07}, {.78, .17 - i * .04, 1.01 - i * .07}, Gilt, .003); }
	const Placed up(s, s.at.Moved({0, 0, 2.10}));
	/* Shoes, legs and a long coat that blows back. */
	for (double k : {1.0, -1.0}) { const double x = k > 0 ? .20 : -.14; s.Blob({x + .07, k * .14, .06}, {.19, .085, .08}, 14, Bronze); const V3 leg[] = {{x, k * .14, .08}, {x * .8 + .03, k * .14, .55}, {0, k * .11, 1.05}}; s.Tube(leg, .085, .13, 14, Bronze); }
	s.Lathe({0, 0, .72}, {{.36, 0}, {.30, .28}, {.235, .55}, {.27, .85}, {.28, .98}, {.17, 1.10}, {.10, 1.16}, {0, 1.16}}, 24, Bronze);
	if (world <= 1) for (int i = 0; i < 5; i++) s.Beam({-.12 - i * .02, -.22 + i * .11, 1.3}, {-.52 - .05 * (i % 2), -.30 + i * .15, .58 + .05 * (i % 2)}, {0, 1, 0}, .15, .05, Bronze, .02);
	for (int i = 0; i < 4; i++) s.Blob({.255 - .01 * i, 0, 1.15 + i * .14}, {.02, .022, .022}, 8, Gilt);
	const V3 point[] = {{.0, -.27, 1.72}, {.22, -.40, 1.66}, {.55, -.44, 1.80}, {.86, -.42, 1.96}}, hold[] = {{0, .27, 1.72}, {-.02, .42, 1.45}, {.14, .36, 1.22}, {.30, .24, 1.24}};
	s.Tube(point, .095, .06, 12, Bronze); s.Tube(hold, .095, .06, 12, Bronze); s.Blob({.92, -.42, 1.99}, {.07, .05, .05}, 10, Bronze); s.Bar({.94, -.42, 2.0}, {1.07, -.42, 2.05}, .018, .014, 7, Bronze);
	/* A rolled map below the other arm, a chin, a nose, hair and a tall hat. */
	s.Bar({.10, .10, 1.24}, {.46, .42, 1.28}, .055, .055, 12, Gilt);
	s.Blob({.02, 0, 2.05}, {.135, .12, .165}, 20, Bronze); s.Blob({.155, 0, 2.04}, {.035, .025, .035}, 10, Bronze); s.Blob({.08, 0, 1.93}, {.075, .07, .05}, 12, Bronze); s.Blob({-.05, 0, 2.02}, {.125, .135, .14}, 16, Bronze.Times(.9));
	for (double k : {1.0, -1.0}) s.Blob({.135, k * .045, 1.99}, {.03, .05, .02}, 10, Bronze.Times(.9));
	if (world == 0) {
		/* A fur hat with flaps, a fur collar and the edge of a fur coat. */
		s.Lathe({0, 0, 2.10}, {{.17, 0}, {.215, .04}, {.225, .12}, {.20, .22}, {.13, .29}, {0, .31}}, 18, Bronze.Times(.8)); s.Blob({.12, 0, 2.20}, {.10, .15, .08}, 12, Bronze.Times(.9));
		for (double k : {1.0, -1.0}) s.Blob({-.01, k * .145, 2.02}, {.075, .05, .14}, 10, Bronze.Times(.8));
		for (int i = 0; i < 10; i++) { const double a = i * Pi / 5; s.Blob({.15 * std::cos(a), .19 * std::sin(a), 1.82}, {.09, .09, .075}, 8, Bronze.Times(.8)); }
		s.Lathe({0, 0, .70}, {{.34, 0}, {.40, .03}, {.41, .09}, {.37, .14}, {.33, .15}}, 20, Bronze.Times(.8));
	} else if (world == 1 || world == 2) {
		/* A wide hat against the sun, of cloth or of straw, and a cloth around the neck. */
		const Placed p(s, s.at.Moved({0, 0, 2.15}).Tipped(-.08)); const double wide = world == 1 ? .40 : .34;
		s.Lathe({0, 0, 0}, {{0, -.01}, {wide, world == 1 ? -.05 : .02}, {wide + .01, world == 1 ? -.03 : .04}, {.17, .03}, {.155, .14}, {.12, .20}, {0, .21}}, 26, world == 1 ? Bronze : Gilt); s.Lathe({0, 0, .03}, {{.172, 0}, {.175, .01}, {.168, .05}, {.16, .06}}, 24, Flat);
		const V3 neck[] = {{.12, 0, -.34}, {.0, .15, -.30}, {-.13, 0, -.27}, {.0, -.15, -.30}, {.12, 0, -.34}}; s.Tube(neck, .05, .05, 8, Flat);
	} else
	{ const Placed p(s, s.at.Moved({.0, 0, 2.16}).Tipped(-.10)); s.Lathe({0, 0, 0}, {{0, -.01}, {.24, -.02}, {.25, .01}, {.15, .03}, {.145, .28}, {.16, .33}, {.15, .35}, {0, .35}}, 26, Bronze); s.Lathe({0, 0, .03}, {{.15, 0}, {.158, .01}, {.156, .06}, {.148, .07}}, 26, Gilt); }
	/* A small engine at the feet. */
	const Placed e(s, s.at.Moved({.36, .34, 0}).Turned(-.35)); s.Box({-.25, -.08, .06}, {.22, .08, .12}, Gilt, .008); s.Bar({-.08, 0, .19}, {.20, 0, .19}, .068, .068, 14, Gilt); s.Box({-.25, -.085, .11}, {-.08, .085, .33}, Gilt, .01); s.Box({-.28, -.10, .33}, {-.05, .10, .35}, Gilt, .006); s.Bar({.13, 0, .24}, {.13, 0, .36}, .022, .03, 10, Gilt); for (double k : {1.0, -1.0}) for (int i = 0; i < 3; i++) { const Placed w(s, AlongY(s.at.Moved({-.17 + i * .15, k * .085, .055}))); s.Lathe({0, 0, -.012}, {{0, 0}, {.055, 0}, {.055, .024}, {0, .024}}, 14, Gilt); }
}
/** Ring of flowers around a statue. */
void StatueBed(Shape &s)
{
	Random r(9260); s.Lathe({0, 0, -.3}, {{2.0, 0}, {2.0, .42}, {1.96, .46}, {1.86, .46}, {1.84, .38}, {1.3, .38}}, 32, Limestone); s.Lathe({0, 0, .06}, {{1.85, 0}, {1.5, .07}, {1.2, .08}}, 32, Soil);
	const uint32_t petals[] = {0xE2553F, 0xF6D36A, 0xFFF6E4, 0xE98AAE};
	for (int i = 0; i < 170; i++) { const double a = r.In(0, 2 * Pi), d = r.In(1.62, 1.82); const V3 p{d * std::cos(a), d * std::sin(a), .10}; Leaf(s, p, Norm({r.Around(1), r.Around(1), 1.4}), {std::cos(a), std::sin(a), 0}, r.In(.12, .2), .06, Vary(Green, r, .2)); if (i % 2) { const V3 q = p + V3{r.Around(.04), r.Around(.04), r.In(.12, .20)}; s.Bar(p, q, .006, .005, 4, Green); Bloom(s, q, Norm({r.Around(.4), r.Around(.4), 1}), r.In(.05, .075), Made(Surface::Leaf, petals[(i / 2) % 4], .6)); } }
}
/** Board with a name on two posts, looking to both sides of x. */
void WayBoard(Shape &s)
{
	for (double k : {1.0, -1.0}) { s.Box({-.07, k * .92 - .07, -.6}, {.07, k * .92 + .07, 3.0}, Paper, .012); s.Lathe({0, k * .92, 3.0}, {{.09, 0}, {.10, .04}, {.05, .07}, {.08, .14}, {.05, .21}, {0, .22}}, 14, Flat); s.Box({-.13, k * .92 - .13, -.1}, {.13, k * .92 + .13, .22}, Limestone, .02); }
	s.Box({-.05, -1.12, 2.22}, {.05, 1.12, 2.88}, Flat, .02); s.Box({-.062, -1.03, 2.31}, {.062, 1.03, 2.79}, Paper, .01);
	for (double k : {1.0, -1.0}) s.Bar({0, k * .30, 2.86}, {0, k * .16, 3.02}, .02, .02, 7, Black);
	/* A round sign above it: a line that goes through a point. */
	const Placed p(s, FaceForward(s.at.Moved({0, 0, 3.32}))); s.Lathe({0, 0, -.05}, {{0, 0}, {.36, 0}, {.38, .03}, {.38, .07}, {.36, .10}, {0, .10}}, 32, Flat); for (double z : {-.056, .050}) { s.Lathe({0, 0, z}, {{0, 0}, {.30, 0}, {.30, .006}, {0, .006}}, 28, Paper); }
	for (double z : {-.064, .056}) { s.Box({-.045, -.30, z}, {.045, .30, z + .008}, Flat, .001); s.Lathe({0, 0, z - .002}, {{0, 0}, {.13, 0}, {.13, .012}, {0, .012}}, 20, Red); s.Lathe({0, 0, z - .004}, {{0, 0}, {.065, 0}, {.065, .016}, {0, .016}}, 16, Paper); }
}
/** Small house for the one who writes down what passes: 2 x 1.8 m, with its window to +x. Beside rails only. */
void WayHut(Shape &s)
{
	Random r(9270);
	s.Box({-.9, -1.0, -.6}, {.9, 1.0, .18}, Limestone, .02);
	for (int side = 0; side < 4; side++) { const Placed p(s, s.at.Turned(side * Pi / 2)); const double d = side % 2 ? .95 : .85, w = side % 2 ? .85 : .95; for (int i = 0; i < 12; i++) s.Box({d - .05, -w, .18 + i * .165}, {d + .01, w, .34 + i * .165}, Vary(Paper, r, .04), .008); s.Box({d - .06, w - .06, .18}, {d + .06, w + .06, 2.2}, Flat, .01); }
	for (double k : {1.0, -1.0}) { s.Beam({0, 0, 2.82}, {0, k * 1.25, 2.12}, {1, 0, 0}, 2.25, .08, Clay, .02); for (double x : {.84, -.84}) { const V3 g[] = {{0, -.96, 2.15}, {0, .96, 2.15}, {0, 0, 2.72}}; if (k > 0) s.Plate(g, x - .03, x + .03, Paper); } }
	s.Bar({-1.12, 0, 2.88}, {1.12, 0, 2.88}, .06, .06, 10, Clay.Times(.85));
	s.Box({.85, -.62, .95}, {.90, .62, 1.85}, Flat, .01); s.Box({.86, -.55, 1.02}, {.912, .55, 1.78}, Glass, .005); for (double y : {-.18, .18}) s.Box({.87, y - .02, 1.02}, {.92, y + .02, 1.78}, Paper, .003);
	s.Box({.86, -.66, .70}, {1.08, .66, .90}, Pine.Times(.8), .015); const uint32_t petals[] = {0xE2553F, 0xF6D36A, 0xF3EFE4}; for (int i = 0; i < 9; i++) { const V3 p{.98, -.56 + i * .14, .90}; Leaf(s, p, Norm({.4, r.Around(.8), 1}), {1, 0, 0}, .16, .07, Vary(Green, r, .2)); Bloom(s, p + V3{.04, 0, .13}, Norm({.6, 0, 1}), .055, Made(Surface::Leaf, petals[i % 3], .6)); }
	s.Box({-.35, -1.0, .2}, {.35, -.945, 1.95}, Flat, .01); s.Blob({.24, -1.02, 1.05}, {.03, .03, .03}, 8, Brass); Lantern(s, {.5, -1.12, 2.05}, .26); s.Bar({-.45, .5, 2.4}, {-.45, .5, 3.2}, .06, .05, 10, Black); s.Lathe({-.45, .5, 3.22}, {{.12, 0}, {.02, .08}, {0, .08}}, 12, Black);
}

/* ---- Goods that wait. ---- */

/** Open box for heaps, 1.3 m along x and 1.2 m wide. */
void LoadBox(Shape &s)
{
	Random r(9280);
	for (double k : {1.0, -1.0}) for (int i = 0; i < 3; i++) { s.Box({-.66, k * .60 - .025, .02 + i * .19}, {.66, k * .60 + .025, .195 + i * .19}, Vary(Pine, r, .1), .008); s.Box({k * .64 - .025, -.60, .02 + i * .19}, {k * .64 + .025, .60, .195 + i * .19}, Vary(Pine, r, .1), .008); }
	for (double k : {1.0, -1.0}) for (double q : {1.0, -1.0}) s.Box({k * .60 - .05, q * .56 - .05, 0}, {k * .60 + .05, q * .56 + .05, .70}, Pine.Times(.75), .01);
}
/** Pen for two animals, 2.5 x 1.25 m, with straw. */
void LoadPen(Shape &s)
{
	Random r(9290);
	for (double x : {-1.22, 0.0, 1.22}) for (double k : {1.0, -1.0}) s.Box({x - .045, k * .60 - .045, 0}, {x + .045, k * .60 + .045, 1.12}, Pine.Times(.8), .01);
	for (double z : {.35, .68, 1.0}) { for (double k : {1.0, -1.0}) { s.Box({-1.25, k * .60 - .02, z - .05}, {1.25, k * .60 + .02, z + .05}, Vary(Pine, r, .08), .008); s.Box({k * 1.22 - .02, -.60, z - .05}, {k * 1.22 + .02, .60, z + .05}, Vary(Pine, r, .08), .008); } }
	s.Box({-1.18, -.56, 0}, {1.18, .56, .03}, Made(Surface::Plain, 0xE2C06A, .95), .01);
	for (int i = 0; i < 60; i++) { const double a = r.In(0, Pi); const V3 p{r.Around(1.1), r.Around(.5), .035}; s.Bar(p, p + V3{.14 * std::cos(a), .14 * std::sin(a), .02}, .008, .006, 4, Made(Surface::Plain, 0xF0D486, .9)); }
}
/** Chest with iron bands and a lock at -y, .55 m wide. */
void StrongBox(Shape &s)
{
	s.Box({-.28, -.20, .03}, {.28, .20, .30}, Oak, .012);
	for (int i = 0; i < 6; i++) { const double a = Pi * i / 6, b = Pi * (i + 1) / 6; s.Quad({-.28, .20 * std::cos(a), .30 + .15 * std::sin(a)}, {-.28, .20 * std::cos(b), .30 + .15 * std::sin(b)}, {.28, .20 * std::cos(b), .30 + .15 * std::sin(b)}, {.28, .20 * std::cos(a), .30 + .15 * std::sin(a)}, Oak.Times(1.1)); }
	for (double k : {1.0, -1.0}) { std::vector<V3> v; for (int i = 0; i <= 12; i++) v.push_back({k * .272, .20 * std::cos(Pi * i / 12), .30 + .15 * std::sin(Pi * i / 12)}); for (int i = 0; i < 12; i++) { const V3 m{k * .272, 0, .30}; if (k > 0) s.Tri(m, v[i], v[i + 1], Oak); else s.Tri(m, v[i + 1], v[i], Oak); } }
	for (double x : {-.20, 0.0, .20}) { std::vector<V3> v; v.push_back({x, .208, .03}); for (int i = 0; i <= 10; i++) v.push_back({x, .208 * std::cos(Pi * i / 10), .30 + .158 * std::sin(Pi * i / 10)}); v.push_back({x, -.208, .03}); for (size_t i = 0; i + 1 < v.size(); i++) s.Beam(v[i], v[i + 1], {1, 0, 0}, .05, .012, Tint, .002); }
	s.Box({-.06, -.225, .22}, {.06, -.205, .36}, Gilt, .008); s.Blob({0, -.228, .28}, {.014, .01, .02}, 8, Black);
	for (double k : {1.0, -1.0}) { std::vector<V3> v; for (int i = 0; i <= 8; i++) v.push_back({k * (.285 + .05 * std::sin(Pi * i / 8)), -.09 + .18 * i / 8, .24}); s.Tube(v, .010, .010, 6, Black); }
}

} // namespace

void MakeBuild(Shape &s, int i)
{
	switch (i) {
		case piece::SITE_GROUND: SiteGround(s); break;
		case piece::SITE_FOOT: SiteFoot(s); break;
		case piece::SITE_STRING: SiteString(s); break;
		case piece::BRICK_RUN: BrickRun(s); break;
		case piece::POST_WOOD: Post(s, false); break;
		case piece::POST_STEEL: Post(s, true); break;
		case piece::JOIST_WOOD: Joist(s, false); break;
		case piece::JOIST_STEEL: Joist(s, true); break;
		case piece::KNEE_WOOD: Knee(s); break;
		case piece::SITE_BOARDS: Boards(s); break;
		case piece::SITE_SLAB: Slab(s); break;
		case piece::RAFTERS: Rafters(s); break;
		case piece::SCAFFOLD: Scaffold(s, false); break;
		case piece::SCAFFOLD_END: Scaffold(s, true); break;
		case piece::SCAFFOLD_LADDER: ScaffoldLadder(s); break;
		case piece::SCAFFOLD_NET: ScaffoldNet(s); break;
		case piece::HOIST_ARM: HoistArm(s); break;
		case piece::HOIST_BUCKET: Bucket(s); break;
		case piece::BRICK_PALLET: Bricks(s); break;
		case piece::SITE_HUT: SiteHut(s); break;
		case piece::SITE_FENCE: SiteFence(s); break;
		case piece::SITE_BOARD: SiteBoard(s); break;
		case piece::BARROW: Barrow(s); break;
		case piece::PRIVY: Privy(s); break;
		case piece::CEMENT_BAGS: Bags(s); break;
		case piece::DIGGER_TRACKS: DiggerTracks(s); break;
		case piece::DIGGER_BODY: DiggerBody(s); break;
		case piece::DIGGER_BOOM: DiggerBoom(s); break;
		case piece::DIGGER_STICK: DiggerStick(s); break;
		case piece::DIGGER_SCOOP: DiggerScoop(s); break;
		case piece::ROLLER_BODY: RollerBody(s); break;
		case piece::ROLLER_DRUM: RollerDrum(s); break;
		case piece::ROAD_CONE: Cone(s); break;
		case piece::WORKS_SIGN: WorksSign(s); break;
		case piece::WORKS_TENT: WorksTent(s); break;
		case piece::CLAY_TUBES: Tubes(s); break;
		case piece::EARTH_HEAP: EarthHeap(s); break;
		case piece::TAR_POT: TarPot(s); break;
		case piece::HAMMER: Hammer(s); break;
		case piece::SHOVEL: Shovel(s); break;
		case piece::BROOM: Broom(s); break;
		case piece::TRUMPET: Trumpet(s); break;
		case piece::DRUM: Drum(s); break;
		case piece::DRUM_STICK: DrumStick(s); break;
		case piece::HAND_FLAG: HandFlag(s); break;
		case piece::BUNTING: Bunting(s); break;
		case piece::FEAST_POLE: FeastPole(s); break;
		case piece::FLOWER_ARCH: FlowerArch(s); break;
		case piece::CONFETTO: ConfettiPiece(s); break;
		case piece::OWNER_STATUE: OwnerStatue(s); break;
		case piece::OWNER_STATUE_COLD: case piece::OWNER_STATUE_DESERT: case piece::OWNER_STATUE_RAIN: case piece::OWNER_STATUE_TOY: OwnerStatue(s, i - piece::OWNER_STATUE_COLD); break;
		case piece::STATUE_BED: StatueBed(s); break;
		case piece::WAY_BOARD: WayBoard(s); break;
		case piece::WAY_HUT: WayHut(s); break;
		case piece::LOAD_BOX: LoadBox(s); break;
		case piece::LOAD_PEN: LoadPen(s); break;
		case piece::STRONG_BOX: StrongBox(s); break;
		default: break;
	}
}

} // namespace rv::art
