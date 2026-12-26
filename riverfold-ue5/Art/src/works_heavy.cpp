// Riverfold: models for factories, steelworks, refineries, food works and fishing grounds.
#include "kit.h"
#include "rvart/industry.h"

namespace rv::art {

namespace {

using namespace colour;

const Paint Steel = Made(Surface::Metal, 0xFFFFFF, .5, true), Black = Made(Surface::Metal, 0x3A3D42, .5), Painted = Made(Surface::Brick, 0xFFFFFF, .9, true), Yellow = Made(Surface::Metal, 0xE8B23A, .5), Hot = Made(Surface::Lamp, 0xFF8A2A, .5), Stuff = Made(Surface::Stone, 0xFFFFFF, .88, true), Hull = Made(Surface::Wood, 0xFFFFFF, .6, true), Net = Made(Surface::Cloth, 0x4F7F78, .95), Tin = Made(Surface::Metal, 0xC9CFD2, .3), Pipe = Made(Surface::Metal, 0xD8DCDC, .35);

/** Flat rail with posts around a round floor. */
void RoundFloor(Shape &s, double z, double inner, double outer, double t0, double t1)
{
	constexpr int N = 24;
	std::vector<V3> hand, knee;
	for (int i = 0; i < N; i++) {
		const double a = t0 + (t1 - t0) * i / N, b = t0 + (t1 - t0) * (i + 1) / N;
		const V3 p{std::cos(a), std::sin(a), 0}, q{std::cos(b), std::sin(b), 0}, up{0, 0, z}, low{0, 0, z - .09};
		s.Quad(p * inner + up, p * outer + up, q * outer + up, q * inner + up, Black);
		s.Quad(q * inner + low, q * outer + low, p * outer + low, p * inner + low, Black);
		s.Quad(p * outer + low, q * outer + low, q * outer + up, p * outer + up, Steel);
		if (i % 3 == 0) { s.Bar(p * (outer - .05) + up, p * (outer - .05) + up + V3{0, 0, 1.05}, .024, .024, 6, Yellow, false); s.Beam(p * inner + V3{0, 0, z - .75}, p * (outer - .1) + low, {-p.y, p.x, 0}, .06, .08, Steel, .006); }
		hand.push_back(p * (outer - .05) + up + V3{0, 0, 1.05});
		knee.push_back(p * (outer - .05) + up + V3{0, 0, .55});
	}
	const V3 e{std::cos(t1), std::sin(t1), 0};
	hand.push_back(e * (outer - .05) + V3{0, 0, z + 1.05});
	knee.push_back(e * (outer - .05) + V3{0, 0, z + .55});
	s.Tube(hand, .028, .028, 6, Yellow);
	s.Tube(knee, .018, .018, 6, Yellow);
}

void Ladder(Shape &s, double x, double z0, double z1)
{
	for (double y : {-.22, .22}) s.Bar({x, y, z0}, {x, y, z1}, .025, .025, 6, Yellow);
	for (double z = z0 + .15; z < z1 - .05; z += .30) s.Bar({x, -.22, z}, {x, .22, z}, .015, .015, 5, Yellow, false);
	for (double z = z0 + 2.2; z < z1; z += .9) { const V3 hoop[] = {{x, -.24, z}, {x + .35, -.34, z}, {x + .66, -.14, z}, {x + .66, .14, z}, {x + .35, .34, z}, {x, .24, z}}; s.Tube(hoop, .015, .015, 5, Yellow); }
}

/* ---- Factory. ---- */

void SawTooth(Shape &s)
{
	/* 4 m along y and 13 m along x: a roof that rises to y = 2 and ends in a wall of glass. 2.3 m high. */
	Random r(8710);
	constexpr double W = 6.5, LOW = .15, TOP = 2.12;
	TilePlane(s, {-W - .12, -1.98, LOW}, {W + .12, -1.98, LOW}, {W + .12, 1.92, TOP}, {-W - .12, 1.92, TOP}, Cover::Slate, r);
	/* The ends, in bricks. */
	for (double k : {-1.0, 1.0}) {
		const V3 a{k * W, -2, -.02}, b{k * W, 2, -.02}, c{k * W, 2, TOP - .02}, d{k * W, -2, LOW - .04};
		if (k > 0) s.Quad(a, b, c, d, Painted); else s.Quad(d, c, b, a, Painted);
		s.Beam({k * (W + .06), -2, LOW + .02}, {k * (W + .06), 1.98, TOP + .06}, {1, 0, 0}, .20, .16, Limestone, .015);
	}
	/* Glass, facing y. */
	s.Box({-W, 1.86, -.02}, {W, 2.0, .34}, Painted, .01);
	s.Box({-W - .1, 1.80, TOP - .10}, {W + .1, 2.10, TOP + .12}, White, .02);
	s.Quad({W, 1.90, .33}, {-W, 1.90, .33}, {-W, 1.90, TOP - .08}, {W, 1.90, TOP - .08}, Glass);
	for (int i = 0; i <= 13; i++) s.Box({-W + i * 1.0 - (i == 13 ? .06 : i == 0 ? 0 : .03), 1.90, .33}, {-W + i * 1.0 + (i == 0 ? .06 : i == 13 ? 0 : .03), 1.96, TOP - .09}, White, .006);
	s.Box({-W, 1.90, 1.20}, {W, 1.95, 1.25}, White, .005);
	/* Gutter, and a vent on every tooth. */
	s.Box({-W, -2.0, LOW - .16}, {W, -1.78, LOW + .01}, Zinc, .02);
	const double x = 2.2;
	s.Lathe({x, .2, 1.0}, {{.26, 0}, {.26, .75}, {.42, .78}, {.36, .95}, {0, 1.08}}, 16, Zinc);
}

void SteelStack(Shape &s)
{
	/* Beams and sheets, about 5 x 2 m. */
	Random r(8720);
	for (double x : {-1.8, 0.0, 1.8}) s.Box({x - .08, -1.0, -.02}, {x + .08, 1.0, .14}, Vary(DarkOak, r, .1), .01);
	for (int row = 0; row < 3; row++) for (int i = 0; i < 4 - row; i++) {
		const double y = -.95 + i * .36 + row * .18, z = .14 + row * .34, a = r.Around(.15);
		const Paint p = Vary(Made(Surface::Metal, 0x7E5A4A, .7), r, .12);
		for (double q : {0.0, .28}) s.Box({-2.6 + a, y, z + q}, {2.6 + a, y + .30, z + q + .045}, p, .006);
		s.Box({-2.6 + a, y + .125, z + .04}, {2.6 + a, y + .175, z + .29}, p, .004);
	}
	for (int i = 0; i < 6; i++) { const double a = r.Around(.05); s.Box({-1.7 + a, .58, .14 + i * .05}, {1.6 + a, 1.45, .18 + i * .05}, Vary(Zinc, r, .08), .005); }
}

/* ---- Steelworks. ---- */

void Furnace(Shape &s)
{
	/* 14 m wide and 36 m high. The iron runs out at +y, and the rails for the wagons come up at +x. */
	Random r(8730);
	s.Box({-6.6, -6.6, -1.5}, {6.6, 6.6, .12}, Rubble, .05);
	s.Lathe({0, 0, .1}, {{4.0, 0}, {4.0, 3.6}, {3.5, 4.1}, {3.55, 5.6}, {4.0, 8.4}, {3.9, 9.4}, {2.55, 23.4}, {2.9, 23.5}, {2.9, 24.1}, {2.2, 24.2}, {1.9, 26.6}, {1.2, 28.2}, {1.2, 29.0}, {0, 29.0}}, 48, Steel);
	for (double z : {1.2, 2.6, 3.5, 9.0, 11.6, 14.2, 16.8, 19.4, 21.8}) {
		const double q = z < 4 ? 4.0 : z < 9.5 ? 3.97 : 3.9 - (z - 9.5) / 14.0 * 1.35;
		s.Lathe({0, 0, z}, {{q - .1, 0}, {q + .10, .02}, {q + .10, .30}, {q - .1, .32}}, 48, Steel.Times(.85));
		for (int i = 0; i < 36; i++) { const double t = 2 * Pi * i / 36; const V3 p{std::cos(t), std::sin(t), 0}; s.Bar(p * (q + .08) + V3{0, 0, z + .16}, p * (q + .14) + V3{0, 0, z + .16}, .05, .03, 6, Steel); }
	}
	/* Big ring pipe with small ones that blow hot air in. */
	std::vector<V3> ring;
	for (int i = 0; i <= 40; i++) ring.push_back({4.75 * std::cos(Pi * i / 20), 4.75 * std::sin(Pi * i / 20), 6.4});
	s.Tube(ring, .42, .42, 14, Steel.Times(.92));
	for (int i = 0; i < 12; i++) { const double t = 2 * Pi * (i + .5) / 12; const V3 p{std::cos(t), std::sin(t), 0}, bend[] = {p * 4.6 + V3{0, 0, 6.1}, p * 4.4 + V3{0, 0, 5.2}, p * 3.9 + V3{0, 0, 4.7}, p * 3.4 + V3{0, 0, 4.6}}; s.Tube(bend, .17, .13, 8, Black); }
	/* Legs and floors. */
	for (int i = 0; i < 8; i++) { const double t = 2 * Pi * (i + .5) / 8; const V3 p{std::cos(t), std::sin(t), 0}; s.Bar(p * 5.3 + V3{0, 0, .1}, p * 5.3 + V3{0, 0, 10.0}, .20, .17, 12, Steel); s.Bar(p * 5.3 + V3{0, 0, .1}, p * 5.3 + V3{0, 0, .5}, .36, .36, 12, Black); }
	RoundFloor(s, 10.05, 3.85, 5.7, 0, 2 * Pi);
	RoundFloor(s, 17.0, 3.15, 4.4, 0, 2 * Pi);
	RoundFloor(s, 24.2, 2.6, 4.4, 0, 2 * Pi);
	/* Mouth where the iron runs out, with a channel of sand. */
	{
		const Placed placed(s, s.at.Turned(Pi / 2));
		s.Box({3.7, -1.0, .1}, {4.25, 1.0, 2.4}, Made(Surface::Brick, 0xB5654A, .9), .06);
		s.Bar({4.2, 0, 1.0}, {4.29, 0, 1.0}, .55, .55, 20, Hot);
		for (double y : {-.55, .55}) s.Box({4.2, y - .16, .1}, {6.5, y + .16, .52}, Made(Surface::Stone, 0xB89A6A, .95), .05);
		s.Box({4.2, -.40, .11}, {6.5, .40, .30}, Hot, .02);
		s.Beam({4.1, -1.5, 2.95}, {5.9, -1.5, 2.55}, {0, 0, 1}, .10, .12, Black, .01);
		s.Beam({4.1, 1.5, 2.95}, {5.9, 1.5, 2.55}, {0, 0, 1}, .10, .12, Black, .01);
		s.Beam({4.0, 0, 3.05}, {6.2, 0, 2.55}, {0, 1, 0}, 3.6, .10, Steel, .01);
		for (double y : {-1.55, 1.55}) s.Bar({5.85, y, .1}, {5.85, y, 2.6}, .08, .08, 8, Black);
	}
	/* Towers beside it that heat the air. */
	for (double y : {-4.7, 4.7}) {
		const double x = -5.0;
		s.Lathe({x, y, .1}, {{1.55, 0}, {1.55, .5}, {1.38, .55}, {1.38, 14.6}, {1.30, 15.2}, {1.0, 15.8}, {.5, 16.2}, {0, 16.3}}, 32, Steel.Times(1.04));
		for (double z = 2.4; z < 14.6; z += 2.4) s.Lathe({x, y, z}, {{1.33, 0}, {1.45, .02}, {1.45, .20}, {1.33, .22}}, 32, Steel.Times(.85));
		const V3 pipe[] = {{x, y, 15.9}, {x, y, 17.0}, {x + .3, y * .9, 17.6}, {x + 1.3, y * .62, 17.7}, {x + 2.0, y * .42, 17.3}};
		s.Tube(pipe, .34, .34, 12, Steel.Times(.92));
	}
	{ const V3 pipe[] = {{-5.0, -3.4, 6.4}, {-5.0, -2.0, 6.4}, {-4.75, -.6, 6.4}}; s.Tube(pipe, .36, .36, 12, Steel.Times(.92)); }
	/* Gas goes up through four pipes and down through a large one. */
	for (double x : {-1.0, 1.0}) for (double y : {-1.0, 1.0}) { const V3 up[] = {{x * 1.0, y * 1.0, 26.6}, {x * 1.35, y * 1.35, 28.0}, {x * 1.35, y * 1.35, 31.5}, {x * .8, y * .9, 33.4}, {0, y * .3, 34.0}}; s.Tube(up, .36, .36, 12, Steel.Times(.92)); }
	{ const V3 down[] = {{.1, 0, 34.1}, {-1.6, 0, 34.1}, {-3.2, 0, 33.2}, {-4.3, 0, 31.0}, {-5.2, 0, 22.0}, {-5.4, 0, 12.6}}; s.Tube(down, .56, .56, 16, Steel.Times(.92)); }
	s.Lathe({-5.4, 0, .1}, {{.3, 1.8}, {.45, 2.0}, {1.35, 4.8}, {1.35, 10.8}, {.75, 12.6}, {.55, 12.9}, {0, 12.9}}, 28, Steel.Times(1.04));
	for (int i = 0; i < 4; i++) { const double t = Pi / 4 + i * Pi / 2; s.Bar({-5.4 + 1.15 * std::cos(t), 1.15 * std::sin(t), .1}, {-5.4 + 1.15 * std::cos(t), 1.15 * std::sin(t), 5.2}, .12, .12, 8, Black); }
	/* Leaning bridge for the wagons: rails from (6.6, 0, 1) to (2, 0, 27.6). */
	const V3 low{6.75, 0, .2}, high{1.75, 0, 29.1};
	for (double y : {-.75, .75}) {
		s.Beam(low + V3{0, y, 0}, high + V3{0, y, 0}, {0, 1, 0}, .16, .34, Steel, .012);
		s.Beam(low + V3{1.05, y, .6}, high + V3{1.05, y, -.4}, {0, 1, 0}, .12, .16, Steel, .012);
		for (int i = 0; i < 14; i++) { const double t = i / 14.0, u = (i + 1) / 14.0; s.Bar(Mix(low, high, t) + V3{i % 2 == 0 ? .1 : 1.05, y, .3}, Mix(low, high, u) + V3{i % 2 == 0 ? 1.05 : .1, y, 0}, .045, .045, 6, Steel, false); }
	}
	for (int i = 0; i <= 14; i++) { const V3 p = Mix(low, high, i / 14.0); s.Bar(p + V3{1.05, -.75, .1}, p + V3{1.05, .75, .1}, .05, .05, 6, Steel, false); }
	for (double t : {.36, .68}) { const V3 p = Mix(low, high, t); s.Beam(p + V3{0, .4, 0}, {3.4 - t * 1.0, .4, p.z}, {0, 1, 0}, .14, .18, Steel, .01); s.Beam(p + V3{0, -.4, 0}, {3.4 - t * 1.0, -.4, p.z}, {0, 1, 0}, .14, .18, Steel, .01); }
	/* House with the wheel at the top. */
	s.Box({.9, -1.1, 29.0}, {3.3, 1.1, 30.9}, Steel, .04);
	s.Beam({2.1, -1.25, 31.0}, {2.1, 1.25, 31.0}, {1, 0, 0}, 2.8, .14, Slate, .03);
	for (double k : {-1.0, 1.0}) s.Box({1.5, k * 1.1 - .04, 29.7}, {2.7, k * 1.1 + .04, 30.5}, Glass, .01);
	/* Lamps on the floors. */
	for (double z : {10.05, 17.0, 24.2}) for (int i = 0; i < 4; i++) { const double t = Pi / 4 + i * Pi / 2, q = z < 11 ? 5.6 : 4.3; s.Blob({q * std::cos(t), q * std::sin(t), z + 1.2}, {.12, .12, .14}, 10, Light); }
	for (int i = 0; i < 20; i++) { const double x = r.Around(6.2), y = -r.In(4.5, 6.3), size = r.In(.08, .22); s.Blob({x, y, .16}, {size, size, size * .7}, 7, Vary(Stuff.Times(.5), r, .2)); }
}

void Skip(Shape &s)
{
	/* Open wagon that rolls along y. */
	Random r(8740);
	for (double k : {-1.0, 1.0}) s.Box({k * .55 - .04, -.95, .30}, {k * .55 + .04, .95, 1.10}, Black, .015);
	for (double k : {-1.0, 1.0}) s.Box({-.55, k * .93 - .04, .30}, {.55, k * .93 + .04, 1.10}, Black, .015);
	s.Box({-.55, -.93, .26}, {.55, .93, .36}, Black, .01);
	for (double y : {-.6, .6}) for (double k : {-1.0, 1.0}) s.Bar({k * .60, y, .22}, {k * .70, y, .22}, .20, .20, 14, Iron);
	for (int i = 0; i < 34; i++) { const double x = r.Around(.42), y = r.Around(.80), size = r.In(.10, .19), t = r.In(0, 3); const Placed placed(s, s.at.Moved({x, y, .98}).Turned(t).Tipped(t * .3)); s.Box({-size, -size * .8, -size * .8}, {size, size * .7, size * .7}, Vary(Stuff, r, .15), size * .3); }
}

/* ---- Refinery. ---- */

void ColumnFoot(Shape &s)
{
	/* 4 m high. The column is 1.7 m thick. */
	s.Lathe({0, 0, -1.4}, {{2.9, 0}, {2.9, 1.55}, {2.8, 1.62}, {0, 1.62}}, 32, Limestone.Times(.93));
	s.Lathe({0, 0, .2}, {{2.15, 0}, {2.15, .14}, {1.75, .16}, {1.70, 1.0}, {1.70, 3.8}}, 40, Steel);
	for (int i = 0; i < 12; i++) { const double t = 2 * Pi * i / 12; const V3 p{std::cos(t), std::sin(t), 0}; s.Bar(p * 1.98 + V3{0, 0, .3}, p * 1.98 + V3{0, 0, .52}, .06, .06, 6, Black); const Placed placed(s, s.at.Turned(t + .26)); const V3 fin[] = {{0, 1.68, .34}, {0, 2.08, .34}, {0, 1.68, 1.1}}; const Placed turned(s, s.at.Turned(-Pi / 2)); s.Plate(fin, -.03, .03, Steel); }
	s.Bar({0, 1.6, 1.5}, {0, 1.86, 1.5}, .42, .42, 20, Steel.Times(.9));
	/* Pumps with pipes at the foot. */
	for (double k : {-1.0, 1.0}) {
		s.Bar({-2.3, k * 1.55 - .45, .62}, {-2.3, k * 1.55 + .30, .62}, .27, .27, 16, Made(Surface::Metal, 0x46708A, .5));
		s.Bar({-2.3, k * 1.55 + .30, .62}, {-2.3, k * 1.55 + .48, .62}, .36, .36, 16, Black);
		s.Box({-2.55, k * 1.55 - .5, .2}, {-2.05, k * 1.55 + .5, .36}, Black, .02);
		const V3 pipe[] = {{-2.3, k * 1.55 + .39, .9}, {-2.3, k * 1.55 + .39, 1.7}, {-2.2, k * 1.45 + .3, 2.0}, {-1.5, k * .9 + .2, 2.05}};
		s.Tube(pipe, .10, .10, 10, Pipe);
	}
}

void ColumnRing(Shape &s)
{
	/* 6 m of the column, with a floor halfway around it, a ladder, and pipes along it. */
	s.Bar({0, 0, 0}, {0, 0, 6}, 1.70, 1.70, 40, Steel, false);
	for (double z : {.02, 3.0}) s.Lathe({0, 0, z}, {{1.65, 0}, {1.80, .02}, {1.80, .18}, {1.65, .20}}, 40, Steel.Times(.88));
	RoundFloor(s, 1.0, 1.75, 2.85, -2.0, 1.9);
	Ladder(s, 2.0, 1.0, 6.0);
	for (int i = 0; i < 3; i++) { const double t = 2.25 + i * .30; const V3 p{std::cos(t), std::sin(t), 0}; s.Bar(p * 2.05, p * 2.05 + V3{0, 0, 6}, .13 - i * .02, .13 - i * .02, 12, i == 1 ? Made(Surface::Metal, 0xE8B23A, .4) : Pipe, false); for (double z : {1.4, 4.4}) s.Beam(p * 1.68 + V3{0, 0, z}, p * 2.1 + V3{0, 0, z}, {-p.y, p.x, 0}, .20, .06, Black, .006); }
	s.Bar({0, -1.6, 2.2}, {0, -1.92, 2.2}, .36, .36, 18, Steel.Times(.9));
	for (int i = 0; i < 8; i++) { const double t = 2 * Pi * i / 8; s.Bar({.29 * std::cos(t), -1.90, 2.2 + .29 * std::sin(t)}, {.29 * std::cos(t), -1.96, 2.2 + .29 * std::sin(t)}, .03, .03, 6, Black); }
	s.Blob({2.75 * std::cos(1.8), 2.75 * std::sin(1.8), 2.15}, {.10, .10, .12}, 10, Light);
}

void ColumnTop(Shape &s)
{
	/* 4 m: a round end with a pipe that bends down. */
	s.Lathe({0, 0, 0}, {{1.70, 0}, {1.70, 1.2}, {1.62, 1.7}, {1.32, 2.15}, {.8, 2.42}, {.3, 2.5}, {0, 2.5}}, 40, Steel);
	RoundFloor(s, 1.0, 1.72, 2.85, 0, 2 * Pi);
	const V3 pipe[] = {{0, 0, 2.4}, {0, 0, 3.2}, {-.25, .28, 3.6}, {-.9, 1.05, 3.6}, {-1.24, 1.45, 3.2}, {-1.29, 1.55, 2.4}, {-1.29, 1.55, 0}};
	s.Tube(pipe, .22, .13, 14, Pipe);
	s.Bar({.5, 0, 2.3}, {.5, 0, 3.9}, .035, .025, 6, Black);
	s.Blob({.5, 0, 3.95}, {.09, .09, .11}, 10, Made(Surface::Lamp, 0xFF5A48, .3));
}

void Pipes(Shape &s)
{
	/* 4 m along y: a frame with pipes on two floors, 4.4 m high. */
	for (double x : {-.85, .85}) { s.Box({x - .09, -.09, -1.4}, {x + .09, .09, 4.5}, Steel, .012); s.Box({x - .24, -.24, -.3}, {x + .24, .24, .14}, Limestone.Times(.93), .02); }
	for (double z : {3.2, 4.3}) s.Box({-1.0, -.08, z - .16}, {1.0, .08, z}, Steel, .01);
	const Paint colours[] = {Pipe, Made(Surface::Metal, 0xE8B23A, .4), Pipe, Made(Surface::Metal, 0xC2622E, .45), Made(Surface::Metal, 0x5E9A80, .45), Pipe};
	const double at[] = {-.62, -.18, .34, -.55, .02, .52}, size[] = {.16, .10, .20, .12, .18, .11};
	for (int i = 0; i < 6; i++) { const double z = (i < 3 ? 3.2 : 4.3) + size[i]; s.Bar({at[i], -2, z}, {at[i], 2, z}, size[i], size[i], 14, colours[i], false); s.Bar({at[i], 1.1, z}, {at[i], 1.2, z}, size[i] + .06, size[i] + .06, 14, Black); }
	for (double k : {-1.0, 1.0}) s.Bar({k * .85, .05, 2.0}, {k * -.85, .05, 3.1}, .03, .03, 6, Steel, false);
}

void FlareTop(Shape &s)
{
	s.Bar({0, 0, -1.5}, {0, 0, 2.6}, .22, .22, 14, Black);
	s.Lathe({0, 0, 2.5}, {{.22, 0}, {.42, .15}, {.42, .60}, {.34, .70}, {0, .55}}, 18, Zinc);
	for (int i = 0; i < 4; i++) { const double t = i * Pi / 2 + .78; s.Beam({.62 * std::cos(t), .62 * std::sin(t), 0}, {.18 * std::cos(t), .18 * std::sin(t), 1.6}, {-std::sin(t), std::cos(t), 0}, .06, .06, Black, .006); }
	s.Box({-.8, -.8, -.06}, {.8, .8, .02}, Black, .01);
	s.Bar({.36, 0, 2.2}, {.36, 0, 3.05}, .025, .025, 6, Zinc);
}

/* ---- Food. ---- */

void GiantCan(Shape &s)
{
	/* A can of 3.4 m as a sign, on a round stone foot. Its label shows a fish, an ear of grain and a fruit. x is its front. */
	Random r(8760);
	s.Lathe({0, 0, -.5}, {{1.75, 0}, {1.75, .85}, {1.65, .92}, {0, .92}}, 32, Limestone);
	s.Lathe({0, 0, .42}, {{1.28, 0}, {1.36, .04}, {1.36, .16}, {1.28, .20}, {1.28, 2.9}, {1.36, 2.94}, {1.36, 3.06}, {1.28, 3.10}, {1.24, 3.02}, {0, 3.02}}, 48, Tin);
	s.Lathe({0, 0, .75}, {{1.28, 0}, {1.31, .01}, {1.31, 2.42}, {1.28, 2.43}}, 48, Steel);
	s.Lathe({0, 0, .92}, {{1.31, 0}, {1.33, .01}, {1.33, .14}, {1.31, .15}}, 48, Made(Surface::Plain, 0xF6E3B0, .5));
	s.Lathe({0, 0, 2.86}, {{1.31, 0}, {1.33, .01}, {1.33, .14}, {1.31, .15}}, 48, Made(Surface::Plain, 0xF6E3B0, .5));
	/* A lid that is a bit open. */
	{ const Placed placed(s, s.at.Moved({-1.0, 0, 3.55}).Tipped(-.55)); s.Lathe({1.1, 0, 0}, {{1.20, 0}, {1.24, .03}, {1.20, .06}, {0, .06}}, 40, Tin); }
	for (int i = 0; i < 9; i++) { const double t = r.In(0, 6.2), q = r.In(.1, .85), size = r.In(.26, .34); s.Blob({q * std::cos(t), q * std::sin(t), 3.42}, {size, size, size}, 14, Vary(Made(Surface::Plain, i % 3 == 0 ? 0xE8862E : i % 3 == 1 ? 0xD9483A : 0xF0B83C, .45), r, .08)); }
	/* The picture: a white oval with a fish. */
	auto on = [&](double y, double z, double out) { const double t = y / 1.31; return V3{(1.31 + out) * std::cos(t), (1.31 + out) * std::sin(t), z}; };
	constexpr int N = 32;
	const Paint paper = Made(Surface::Plain, 0xFBF3DC, .5), fish = Made(Surface::Plain, 0x3F7A9A, .45);
	for (int side = 0; side < 2; side++) {
		const Placed placed(s, s.at.Turned(side * Pi));
		for (int row = 0; row < 4; row++) for (int i = 0; i < N; i++) {
			const double t = 2 * Pi * i / N, u = 2 * Pi * (i + 1) / N, a = row / 4.0, b = (row + 1) / 4.0;
			const V3 p = on(.92 * a * std::cos(t), 1.98 + .62 * a * std::sin(t), .02), q = on(.92 * b * std::cos(t), 1.98 + .62 * b * std::sin(t), .02), v = on(.92 * b * std::cos(u), 1.98 + .62 * b * std::sin(u), .02), w = on(.92 * a * std::cos(u), 1.98 + .62 * a * std::sin(u), .02);
			if (row > 0) s.Quad(p, q, v, w, paper); else s.Tri(p, q, v, paper);
		}
		s.Blob({1.30, -.08, 1.98}, {.09, .50, .24}, 20, fish);
		const V3 tail[] = {{0, .34, 1.98}, {0, .68, 1.74}, {0, .60, 1.98}, {0, .68, 2.22}};
		const V3 upper[] = {tail[0], tail[2], tail[3]}, lower[] = {tail[0], tail[1], tail[2]};
		s.Plate(upper, 1.16, 1.36, fish);
		s.Plate(lower, 1.16, 1.36, fish);
		s.Blob({1.385, -.38, 2.05}, {.025, .045, .045}, 10, White);
	}
	for (int i = 0; i < 10; i++) { const double t = 2 * Pi * i / 10; s.Blob({1.5 * std::cos(t), 1.5 * std::sin(t), .50}, {.16, .16, .14}, 8, Vary(Green, r, .15)); Bloom(s, {1.52 * std::cos(t), 1.52 * std::sin(t), .64}, {0, 0, 1}, .09, Made(Surface::Leaf, i % 2 == 0 ? 0xF0B83C : 0xE36A5A, .6)); }
}

/* ---- Fishing. ---- */

void Boat(Shape &s)
{
	/* Boat of planks, 6 m along x, on two blocks. */
	Random r(8770);
	constexpr int N = 22, ROWS = 7;
	auto at = [](double t, double q) { // t from the stern at 0 to the bow at 1, q from the keel at 0 to the edge at 1.
		const double wide = .98 * std::pow(std::sin(Pi * std::min(1.0, .24 + t * .76)), .62) * (t > .999 ? .10 : 1), x = -2.8 + 5.7 * t + .35 * q * t * t, sheer = 1.0 + .42 * std::pow(std::abs(t - .42) * 1.7, 2.2);
		return V3{x, wide * std::pow(std::sin(q * Pi / 2), .72), .42 + sheer * (1 - std::cos(q * Pi / 2)) + .12 * t * t * t * (1 - q)};
	};
	for (double k : {-1.0, 1.0}) for (int row = 0; row < ROWS; row++) for (int i = 0; i < N; i++) {
		const double t0 = static_cast<double>(i) / N, t1 = (i + 1.0) / N, q0 = static_cast<double>(row) / ROWS, q1 = (row + 1.0) / ROWS;
		const double lap = .03;
		auto side = [&](V3 p, double out) { return V3{p.x, k * (p.y + std::max(out, -p.y * .6)), p.z}; };
		const V3 a = side(at(t0, q0), lap), b = side(at(t1, q0), lap), c = side(at(t1, q1), 0), d = side(at(t0, q1), 0);
		const Paint p = (row < 3 ? Made(Surface::Wood, 0x8A3A2E, .6) : row == ROWS - 1 ? White : Hull).Times(1 - .05 * (row % 2));
		if (k > 0) { s.Tri(b, a, d, p); s.Tri(b, d, c, p); } else { s.Tri(a, b, d, p); s.Tri(b, c, d, p); } // The planks twist at the bow.
		/* Inside. */
		const V3 e = side(at(t0, q0), -.03), f = side(at(t1, q0), -.03), g = side(at(t1, q1), -.05), h = side(at(t0, q1), -.05);
		if (k > 0) { s.Tri(e, f, h, Pine); s.Tri(f, g, h, Pine); } else { s.Tri(f, e, h, Pine); s.Tri(f, h, g, Pine); }
	}
	/* Flat stern. */
	std::vector<V3> stern;
	for (int i = 0; i <= 8; i++) { const V3 p = at(0, i / 8.0); stern.push_back({0, -p.y, p.z}); }
	for (int i = 8; i > 0; i--) { const V3 p = at(0, i / 8.0); stern.push_back({0, p.y, p.z}); }
	{ const Placed placed(s, s.at.Turned(Pi)); s.Plate(stern, 2.74, 2.82, Hull.Times(.9)); }
	std::vector<V3> left, right;
	for (int i = 0; i <= N; i++) { const V3 p = at(static_cast<double>(i) / N, 1); left.push_back({p.x, p.y + .01, p.z + .01}); right.push_back({p.x, -p.y - .01, p.z + .01}); }
	s.Tube(left, .055, .055, 6, Oak);
	s.Tube(right, .055, .055, 6, Oak);
	s.Beam({-2.85, 0, .36}, {2.75, 0, .40}, {0, 1, 0}, .10, .18, DarkOak, .015);
	{ const V3 stem[] = {{2.75, 0, .42}, {2.98, 0, .9}, {3.24, 0, 1.72}, {3.34, 0, 2.02}}; s.Tube(stem, .08, .07, 8, DarkOak); }
	for (double x : {-1.7, -.2, 1.3}) { const double t = (x + 2.8) / 5.7, w = at(t, .8).y; s.Box({x - .14, -w, 1.10}, {x + .14, w, 1.16}, Vary(Pine, r, .08), .01); }
	s.Box({-2.5, -.45, .70}, {2.0, .45, .76}, Pine.Times(.8), .01);
	/* Mast, folded sail, oars, and blocks below. */
	s.Bar({.75, 0, .7}, {.80, 0, 5.3}, .075, .045, 10, Pine);
	s.Bar({.72, 0, 1.9}, {-2.4, .15, 2.15}, .05, .04, 8, Pine);
	{ const V3 sail[] = {{.60, .02, 2.05}, {-.4, .06, 2.16}, {-1.4, .10, 2.21}, {-2.2, .14, 2.26}}; s.Tube(sail, .16, .09, 10, Made(Surface::Cloth, 0xB4573A, .95)); }
	for (int i = 0; i < 5; i++) { const double x = .3 - i * .55; s.Bar({x, .05 - (x - .6) * .042, 2.08 - (x - .6) * .07}, {x - .06, .05 - (x - .66) * .042, 2.08 - (x - .66) * .07}, .18 - i * .012, .18 - i * .012, 10, Made(Surface::Cloth, 0x8A6E4A, .9)); }
	s.Bar({.80, 0, 5.2}, {3.25, 0, 2.0}, .012, .012, 5, Black, false);
	s.Bar({.80, 0, 5.2}, {-2.75, 0, 1.75}, .012, .012, 5, Black, false);
	for (double k : {-1.0, 1.0}) { s.Bar({-1.9, k * .45, 1.22}, {1.2, k * .38, 1.22}, .03, .03, 6, Pine); s.Box({-2.5, k * .45 - .09, 1.20}, {-1.85, k * .45 + .09, 1.24}, Pine, .01); }
	for (double x : {-1.6, 1.5}) { s.Box({x - .14, -.85, -.2}, {x + .14, .85, .30}, Vary(DarkOak, r, .1), .02); for (double k : {-1.0, 1.0}) s.Beam({x, k * .80, .05}, {x, k * .55, .88}, {1, 0, 0}, .12, .10, Oak, .012); }
}

void NetRack(Shape &s)
{
	/* 4.4 m along x: a net hangs over poles to dry, with floats. */
	Random r(8780);
	for (double x : {-2.1, 0.0, 2.1}) { s.Bar({x, 0, -.5}, {x + r.Around(.04), 0, 2.25}, .06, .05, 8, Vary(Oak, r, .12)); s.Bar({x, .75, -.2}, {x, 0, 1.5}, .035, .035, 6, Vary(Oak, r, .12)); }
	s.Bar({-2.35, 0, 2.2}, {2.35, 0, 2.2}, .045, .045, 8, Pine);
	auto hang = [](double x, double t) { const double wave = std::sin(x * 2.6) * .10 + std::sin(x * 6.1) * .04, down = .25 + .22 * std::sin(x * 1.4 + .8); return V3{x, -.07 - wave * t - .30 * t * t, 2.24 - (2.0 - down) * t}; };
	for (double x = -2.1; x <= 2.101; x += .14) { std::vector<V3> line; for (int i = 0; i <= 8; i++) line.push_back(hang(x + .10 * ((i % 2) - .5), i / 8.0)); s.Tube(line, .011, .011, 4, Net); }
	for (int i = 0; i <= 14; i++) { std::vector<V3> line; for (int k = 0; k <= 20; k++) line.push_back(hang(-2.1 + 4.2 * k / 20, i / 14.0)); s.Tube(line, .011, .011, 4, Net); }
	for (int i = 0; i < 11; i++) { const double x = -2.0 + i * .4; const V3 p = hang(x, 1); s.Blob(p, {.075, .075, .095}, 10, Made(Surface::Plain, i % 2 == 0 ? 0xE07A3A : 0xF1E4C4, .5)); }
	const V3 coil[] = {{1.2, .5, .06}, {1.5, .7, .08}, {1.3, .95, .10}, {1.0, .8, .12}, {1.15, .55, .15}, {1.42, .72, .17}, {1.25, .88, .19}};
	s.Tube(coil, .035, .035, 6, Made(Surface::Cloth, 0xC9A26A, .95));
}

void FishBoxes(Shape &s)
{
	/* Boxes with fish on ice, and two pots for lobsters. */
	Random r(8790);
	auto box = [&](V3 at, double turn, bool full) {
		const Placed placed(s, s.at.Moved(at).Turned(turn));
		const Paint wood = Vary(Pine, r, .12);
		s.Box({-.45, -.30, 0}, {.45, .30, .04}, wood, .006);
		for (double k : {-1.0, 1.0}) { for (int i = 0; i < 2; i++) s.Box({-.45, k * .29 - .015, .04 + i * .12}, {.45, k * .29 + .015, .14 + i * .12}, wood, .005); s.Box({k * .44 - .015, -.29, .03}, {k * .44 + .015, .29, .27}, wood.Times(.92), .005); }
		if (!full) return;
		s.Box({-.42, -.27, .10}, {.42, .27, .19}, Made(Surface::Glass, 0xDCECF0, .3), .02);
		for (int i = 0; i < 6; i++) { const double x = -.33 + i * .13, y = r.Around(.05); const Paint p = Vary(Made(Surface::Metal, i % 3 == 0 ? 0xC98A6A : 0x8FA9B8, .3), r, .08); s.Blob({x, y, .22}, {.05, .18, .045}, 10, p); const V3 a{x, y + .16, .22}; s.Tri(a, a + V3{.06, .09, .01}, a + V3{-.06, .09, .01}, p); }
	};
	for (int i = 0; i < 3; i++) box({-.6 + r.Around(.03), -.35, i * .275}, r.Around(.08), i == 2);
	for (int i = 0; i < 2; i++) box({.45 + r.Around(.03), -.30, i * .275}, r.Around(.08), i == 1);
	box({-.1, .45, 0}, .3, true);
	for (int n = 0; n < 2; n++) {
		const Placed placed(s, s.at.Moved({1.45, -.3 + n * .75, 0}).Turned(.2 - n * .3));
		s.Box({-.40, -.28, 0}, {.40, .28, .05}, Oak, .008);
		for (int i = 0; i < 5; i++) { const double x = -.38 + i * .19; std::vector<V3> arc; for (int k = 0; k <= 8; k++) arc.push_back({x, .27 * std::cos(Pi * k / 8), .05 + .38 * std::sin(Pi * k / 8)}); s.Tube(arc, .015, .015, 5, Pine); }
		for (int k = 1; k < 8; k++) s.Bar({-.39, .275 * std::cos(Pi * k / 8), .05 + .385 * std::sin(Pi * k / 8)}, {.39, .275 * std::cos(Pi * k / 8), .05 + .385 * std::sin(Pi * k / 8)}, .010, .010, 5, Net);
	}
}

} // namespace

void MakeWorksHeavy(Shape &s, int i)
{
	switch (i) {
		case piece::SAW_TOOTH: SawTooth(s); break;
		case piece::FURNACE: Furnace(s); break;
		case piece::SKIP: Skip(s); break;
		case piece::COLUMN_FOOT: ColumnFoot(s); break;
		case piece::COLUMN_RING: ColumnRing(s); break;
		case piece::COLUMN_TOP: ColumnTop(s); break;
		case piece::PIPES: Pipes(s); break;
		case piece::FLARE_TOP: FlareTop(s); break;
		case piece::GIANT_CAN: GiantCan(s); break;
		case piece::BOAT: Boat(s); break;
		case piece::NET_RACK: NetRack(s); break;
		case piece::FISH_BOXES: FishBoxes(s); break;
		default: SteelStack(s); break;
	}
}

} // namespace rv::art
