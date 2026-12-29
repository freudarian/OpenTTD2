// Riverfold: the stadium, and things for squares and parks.
#include "kit.h"
#include "rvart/town.h"

namespace rv::art {

namespace {

using namespace colour;

const Paint Tinted = Made(Surface::Plain, 0xFFFFFF, .5, true), Cloth = Made(Surface::Cloth, 0xFFFFFF, .9, true), Stone = Made(Surface::Stone, 0xEADFCB, .88), Bronze = Made(Surface::Metal, 0x7A8F78, .5), Gilt = Made(Surface::Metal, 0xE0AC45, .3), Dark = Made(Surface::Plain, 0x2A2420, .95), Water = Made(Surface::Glass, 0x4FA0B8, .06), Steel = Made(Surface::Metal, 0xC9D2D4, .4);

/** Bricks on a flat face at x = `x`, looking along x. */
void Face(Shape &s, double x, double y0, double y1, double z0, double z1, Random &r)
{
	s.Quad({x, y0, z0}, {x, y1, z0}, {x, y1, z1}, {x, y0, z1}, Mortar);
	const int rows = std::max(1, static_cast<int>(std::lround((z1 - z0) / .2)));
	const double tall = (z1 - z0) / rows;
	for (int k = 0; k < rows; k++) for (double y = y0 - (k % 2) * .25; y < y1; y += .5) {
		const double a = std::max(y, y0) + .008, b = std::min(y + .5, y1) - .008, z = z0 + k * tall;
		if (b - a > .06) s.Box({x - .02, a, z + .008}, {x + .022, b, z + tall - .008}, Vary(k % 12 == 11 ? PaleBrick : RedBrick, r, .10), .012);
	}
}

/** 6 m of a stand. x = 0 is its lower edge at the field, and it goes back to -12.3 m. */
void Stand(Shape &s)
{
	Random r(14000);
	constexpr double HALF = 3;
	constexpr int ROWS = 11;
	/* Low wall with boards at the field. */
	s.Box({-.25, -HALF, -.1}, {0, HALF, .95}, White, .015);
	for (int i = 0; i < 2; i++) s.Box({-.01, -HALF + .12 + i * 3, .12}, {.03, i * 3 - .12, .82}, i == 0 ? Tinted : Made(Surface::Plain, 0xF6D36B, .5), .012);
	auto row = [](int i) { return V3{-1.1 - i * .92, 0, .55 + i * .46}; };
	for (int i = 0; i < ROWS; i++) {
		const V3 p = row(i);
		s.Box({p.x - .92, -HALF, p.z - .5}, {p.x, HALF, p.z}, Limestone.Times(.8 + .02 * (i % 2)), .01);
		for (int n = 0; n < 11; n++) {
			const double y = -HALF + .27 + n * .546;
			if (n == 5) { s.Box({p.x - .02, y - .24, p.z - .46}, {p.x + .40, y + .24, p.z - .23}, Limestone, .01); continue; } // Steps between the seats.
			const Paint seat = r.Chance(.12) ? Tinted.Times(.86) : Tinted;
			s.Box({p.x - .66, y - .21, p.z + .36}, {p.x - .24, y + .21, p.z + .41}, seat, .018);
			s.Box({p.x - .70, y - .21, p.z + .38}, {p.x - .64, y + .21, p.z + .80}, seat, .018);
			s.Box({p.x - .60, y - .03, p.z}, {p.x - .45, y + .03, p.z + .37}, Iron, .006);
		}
	}
	/* Wall at the back, with arches. */
	const double back = -12.3, high = 7.2;
	{
		const Placed placed(s, s.at.Moved({back, 0, 0}).Turned(Pi));
		Face(s, 0, -HALF, HALF, .9, high, r);
		s.Box({-.3, -HALF, -.1}, {.12, HALF, .9}, Stone, .02);
		s.Box({-.3, -HALF, high}, {.20, HALF, high + .28}, Stone, .025);
		for (double y : {-1.5, 1.5}) {
			std::vector<V3> hole;
			hole.push_back({0, y - .95, .5}); hole.push_back({0, y + .95, .5});
			for (int i = 0; i <= 12; i++) { const double t = Pi * i / 12; hole.push_back({0, y + .95 * std::cos(t), 3.6 + .95 * std::sin(t)}); }
			s.Plate(hole, -.05, .035, Dark);
			for (int i = 0; i < 9; i++) { const double t = Pi * (i + .5) / 9; const Placed stone(s, s.at.Moved({0, y + 1.1 * std::cos(t), 3.6 + 1.1 * std::sin(t)}).Rolled(t - Pi / 2)); s.Box({-.02, -.17, -.15}, {.08, .17, .17}, Vary(Stone, r, .05), .02); }
			for (int i = 0; i < 9; i++) { const double g = y - .88 + i * .22; s.Bar({.06, g, .9}, {.06, g, 3.6 + std::sqrt(std::max(0.0, .9 - (g - y) * (g - y))) - .02}, .02, .02, 6, Tinted); }
			for (double z : {1.3, 3.5}) s.Box({.045, y - .95, z - .03}, {.075, y + .95, z + .03}, Tinted, .006);
			s.Box({.02, y - .8, 5.3}, {.05, y + .8, 6.5}, Glass, .01);
			for (double e : {-.84, -.28, .28, .84}) s.Box({.02, y + e - .04, 5.24}, {.08, y + e + .04, 6.56}, White, .008);
			for (double z : {5.27, 6.53}) s.Box({.02, y - .88, z - .04}, {.085, y + .88, z + .04}, White, .008);
		}
		for (double k : {-1.0, 1.0}) s.Box({-.02, k > 0 ? HALF - .22 : -HALF, .9}, {.13, k > 0 ? HALF : -HALF + .22, high}, RedBrick.Times(.9), .015);
	}
	s.Quad({back + .02, HALF, 5.1}, {back + .02, -HALF, 5.1}, {back + .02, -HALF, high + .28}, {back + .02, HALF, high + .28}, Stone.Times(.8));
	s.Box({back, -HALF, 4.9}, {row(ROWS - 1).x - .9, HALF, 5.15}, Limestone, .01);
	/* Roof on slim posts, that leans to the back. */
	for (double k : {-1.0, 1.0}) {
		const double y = k * (HALF - .06);
		s.Bar({-7.5, y, 3.2}, {-7.5, y, 9.1}, .07, .06, 12, White);
		s.Bar({back + .3, y, high}, {back + .3, y, 9.0}, .07, .06, 12, White);
		s.Beam({back - .2, y, 9.05}, {-1.2, y, 9.95}, {0, 1, 0}, .10, .28, White, .015);
		s.Bar({-7.5, y, 7.6}, {-4.6, y, 9.5}, .04, .04, 8, White);
		s.Bar({-7.5, y, 7.6}, {-10.2, y, 9.1}, .04, .04, 8, White);
	}
	for (int i = 0; i < 10; i++) { const double y = -HALF + i * .6; s.Beam({back - .5, y + .3, 9.22}, {-.9, y + .3, 10.17}, {0, 1, 0}, .588, .09, i % 2 == 0 ? Tinted : White, .012); }
	s.Box({-1.0, -HALF, 9.82}, {-.82, HALF, 10.36}, Tinted, .02);
	for (int i = 0; i < 12; i++) { const double y = -HALF + .25 + i * .5; s.Tri({-.90, y - .24, 9.83}, {-.90, y, 9.55}, {-.90, y + .24, 9.83}, White); s.Tri({-.91, y + .24, 9.83}, {-.91, y, 9.55}, {-.91, y - .24, 9.83}, White); }
}

/** Corner of a stadium: a brick block of 12 m with a roof to stand on. */
void StandCorner(Shape &s)
{
	Random r(14010);
	constexpr double Q = 6.05;
	for (int side = 0; side < 4; side++) {
		const Placed placed(s, s.at.Turned(side * Pi / 2));
		Face(s, Q, -Q, Q, .9, 5.1, r);
		s.Box({Q - .3, -Q + .1, -.1}, {Q + .12, Q + .12, .9}, Stone, .02);
		s.Box({Q - .3, -Q + .1, 5.1}, {Q + .22, Q + .22, 5.35}, Stone, .025);
		s.Box({Q - .28, -Q + .28, 5.35}, {Q + .03, Q + .03, 6.2}, RedBrick, .015);
		s.Box({Q - .33, -Q + .33, 6.2}, {Q + .09, Q + .09, 6.34}, Stone, .02);
		for (double y : {-3.4, 0.0, 3.4}) {
			s.Box({Q - .02, y - .7, 1.7}, {Q + .05, y + .7, 4.1}, y == 0 ? Tinted : Glass, .01);
			s.Box({Q - .02, y - .95, 4.1}, {Q + .13, y + .95, 4.42}, Stone, .02);
			s.Box({Q - .02, y - .9, 1.52}, {Q + .16, y + .9, 1.7}, Stone, .02);
			if (y == 0) { s.Box({Q + .04, -.42, 2.2}, {Q + .075, .42, 3.6}, White, .02); s.Blob({Q + .08, 0, 2.95}, {.05, .24, .24}, 16, Dark); for (int i = 0; i < 5; i++) { const double t = 2 * Pi * i / 5 + .3; s.Blob({Q + .11, .15 * std::cos(t), 2.95 + .15 * std::sin(t)}, {.03, .06, .06}, 8, White); } }
			else for (double e : {-.7, 0.0, .7}) s.Box({Q + .0, y + e - .04, 1.7}, {Q + .09, y + e + .04, 4.1}, White, .008);
		}
	}
	s.Box({-Q + .2, -Q + .2, 4.9}, {Q - .2, Q - .2, 5.2}, Made(Surface::Plaster, 0xA39A8B, .95), .01);
	s.Box({-Q + .05, -Q + .05, -.1}, {Q - .05, Q - .05, 4.95}, RedBrick.Times(.7), .01);
}

void LightMast(Shape &s)
{
	/* 17 m, with lamps that look along x. */
	for (double a : {-1.0, 1.0}) for (double b : {-1.0, 1.0}) s.Bar({a * .7, b * .7, -.1}, {a * .28, b * .28, 15}, .06, .045, 8, Steel);
	for (int i = 0; i < 9; i++) {
		const double z0 = i * 1.66, z1 = z0 + 1.66, q0 = .7 - z0 * .028, q1 = .7 - z1 * .028;
		for (int side = 0; side < 4; side++) { const Placed placed(s, s.at.Turned(side * Pi / 2)); s.Bar({q0, i % 2 == 0 ? -q0 : q0, z0}, {q1, i % 2 == 0 ? q1 : -q1, z1}, .025, .025, 6, Steel); s.Bar({q1, -q1, z1}, {q1, q1, z1}, .025, .025, 6, Steel); }
	}
	s.Box({.1, -1.8, 14.6}, {.24, 1.8, 17.2}, Steel, .02);
	for (int i = 0; i < 5; i++) for (int k = 0; k < 4; k++) { const double y = -1.44 + i * .72, z = 14.92 + k * .64; s.Bar({.2, y, z}, {.42, y, z - .05}, .17, .27, 16, Steel); s.Bar({.40, y, z - .05}, {.435, y, z - .055}, .24, .24, 16, Light); }
}

void Goal(Shape &s)
{
	/* Looks along x. 5.4 m wide. */
	for (double k : {-1.0, 1.0}) { s.Bar({0, k * 2.7, -.05}, {0, k * 2.7, 2.2}, .06, .06, 12, White); s.Bar({0, k * 2.7, 2.2}, {-1.1, k * 2.7, 1.9}, .025, .025, 6, White); s.Bar({-1.1, k * 2.7, 1.9}, {-1.7, k * 2.7, 0}, .025, .025, 6, White); }
	s.Bar({0, -2.76, 2.2}, {0, 2.76, 2.2}, .06, .06, 12, White);
	for (int i = 0; i <= 18; i++) { const double y = -2.7 + i * .3; s.Bar({-.02, y, 2.2}, {-1.1, y, 1.9}, .006, .006, 4, White, false); s.Bar({-1.1, y, 1.9}, {-1.7, y, .02}, .006, .006, 4, White, false); }
	for (int i = 0; i < 10; i++) { const double t = i / 9.0; const V3 p = t < .33 ? Mix({0, 0, 2.2}, {-1.1, 0, 1.9}, t * 3) : Mix({-1.1, 0, 1.9}, {-1.7, 0, .02}, (t - .33) * 1.5); if (i > 0) s.Bar({p.x, -2.7, p.z}, {p.x, 2.7, p.z}, .006, .006, 4, White, false); }
}

void Lawn(Shape &s)
{
	/* 8 x 8 m of short grass. */
	Random r(14040);
	constexpr int N = 8;
	double high[N + 1][N + 1];
	for (auto &row : high) for (double &h : row) h = r.Around(.006);
	for (int i = 0; i <= N; i++) high[0][i] = high[N][i] = high[i][0] = high[i][N] = 0;
	for (int i = 0; i < N; i++) for (int k = 0; k < N; k++) {
		auto at = [&](int a, int b) { return V3{-4.0 + a, -4.0 + b, .03 + high[a][b]}; };
		const Paint p = Vary(Made(Surface::Cloth, 0x6FA544, .95, true), r, .035);
		s.Tri(at(i, k), at(i + 1, k), at(i + 1, k + 1), p); s.Tri(at(i, k), at(i + 1, k + 1), at(i, k + 1), p);
	}
}

void Circle(Shape &s)
{
	constexpr int N = 64;
	for (int i = 0; i < N; i++) { const double a = 2 * Pi * i / N, b = 2 * Pi * (i + 1) / N; auto at = [](double t, double q) { return V3{q * std::cos(t), q * std::sin(t), .012}; }; s.Quad(at(a, 5.95), at(a, 6.05), at(b, 6.05), at(b, 5.95), White); }
	s.Lathe({0, 0, 0}, {{.16, .0}, {.15, .013}, {0, .014}}, 16, White);
}

void ScoreBoard(Shape &s)
{
	for (double k : {-1.0, 1.0}) s.Bar({0, k * 2.4, -.2}, {0, k * 2.4, 3.6}, .09, .09, 12, Steel);
	s.Box({-.2, -3.2, 1.0}, {.15, 3.2, 3.6}, Made(Surface::Plain, 0x22303A, .6), .04);
	s.Box({-.24, -3.3, 3.6}, {.22, 3.3, 4.15}, Tinted, .04);
	for (int i = 0; i < 5; i++) s.Box({.21, -1.7 + i * .7, 3.72}, {.24, -1.3 + i * .7, 4.03}, White, .01);
	/* Numbers of small lamps: 2 and 1. */
	const char *digit[2][5] = {{"111", "001", "111", "100", "111"}, {"010", "110", "010", "010", "111"}};
	for (int d = 0; d < 2; d++) for (int row = 0; row < 5; row++) for (int c = 0; c < 3; c++) if (digit[d][row][c] == '1') s.Blob({.16, (d == 0 ? -2.3 : 1.2) + c * .42, 3.2 - row * .42}, {.04, .16, .16}, 10, Light);
	for (double z : {1.9, 2.7}) s.Blob({.16, .0, z}, {.04, .13, .13}, 10, Light);
}

void Fountain(Shape &s)
{
	/* Basin of 6 m, with two bowls. */
	Random r(14070);
	constexpr int N = 8;
	for (int i = 0; i < N; i++) {
		const Placed placed(s, s.at.Turned(2 * Pi * i / N));
		const double flat = 2.9 * std::cos(Pi / N), w = 2.9 * std::sin(Pi / N);
		s.Box({flat - .32, -w - .06, -.4}, {flat, w + .06, .52}, Vary(Stone, r, .03), .03);
		s.Box({flat - .42, -w - .10, .52}, {flat + .10, w + .10, .66 + .004 * (i % 2)}, Stone, .035);
		s.Box({flat - .02, -w * .62, .10}, {flat + .04, w * .62, .42}, Stone.Times(.92), .03);
		s.Box({flat - .05, w - .16, -.4}, {flat + .16, w + .18, .73}, Stone, .03);
		s.Box({flat, -w, -.5}, {flat + .75, w + .3, .06 + .001 * i}, Vary(Limestone.Times(.92), r, .04), .02);
	}
	s.Lathe({0, 0, .44}, {{2.62, 0}, {0, .001}}, 40, Water);
	s.Lathe({0, 0, .1}, {{.95, 0}, {.95, .5}, {.55, .62}, {.32, .75}, {.26, 1.2}, {.36, 1.32}, {.30, 1.42}, {1.35, 1.72}, {1.48, 1.86}, {1.44, 1.93}, {1.30, 1.88}}, 40, Stone);
	s.Lathe({0, 0, 1.94}, {{1.36, 0}, {0, .001}}, 32, Water);
	s.Lathe({0, 0, 1.9}, {{.26, 0}, {.18, .15}, {.15, .5}, {.22, .58}, {.62, .74}, {.70, .84}, {.66, .88}, {.10, .84}, {.12, 1.0}, {.2, 1.1}, {.1, 1.3}, {0, 1.36}}, 32, Stone);
	/* Water that falls from the bowls. */
	for (int i = 0; i < 16; i++) {
		const double t = 2 * Pi * i / 16;
		std::vector<V3> fall;
		for (int k = 0; k <= 8; k++) { const double u = k / 8.0, q = 1.46 + .34 * u; fall.push_back({q * std::cos(t), q * std::sin(t), 2.0 - 1.55 * u * u}); }
		s.Tube(fall, .022, .045, 6, Made(Surface::Glass, 0xBFE4EC, .08));
		if (i % 2 == 0) { fall.clear(); for (int k = 0; k <= 6; k++) { const double u = k / 6.0, q = .68 + .22 * u; fall.push_back({q * std::cos(t), q * std::sin(t), 2.76 - .82 * u * u}); } s.Tube(fall, .016, .03, 6, Made(Surface::Glass, 0xBFE4EC, .08)); }
		s.Lathe({1.8 * std::cos(t), 1.8 * std::sin(t), .445}, {{.17, 0}, {.12, .035}, {.05, .01}, {0, .03}}, 12, Made(Surface::Glass, 0xE4F4F6, .15));
	}
}

void Spout(Shape &s)
{
	/* Water that jumps up from the top of a fountain. */
	const Paint p = Made(Surface::Glass, 0xD6EFF4, .08);
	for (int i = 0; i < 9; i++) {
		const double t = 2 * Pi * i / 9, far = i == 0 ? 0 : .42;
		std::vector<V3> jet;
		for (int k = 0; k <= 10; k++) { const double u = k / 10.0; jet.push_back({far * u * std::cos(t), far * u * std::sin(t), .7 + 1.5 * u - (i == 0 ? .6 : 1.75) * u * u}); }
		s.Tube(jet, .025, .012, 6, p);
	}
}

void Statue(Shape &s)
{
	/* A person with a hat and a small engine in one hand, on a stone block. */
	Random r(14080);
	s.Box({-1.4, -1.4, -.4}, {1.4, 1.4, .18}, Limestone, .03);
	s.Box({-1.1, -1.1, .18}, {1.1, 1.1, .36}, Limestone, .03);
	s.Box({-.80, -.80, .36}, {.80, .80, .60}, Stone, .05);
	s.Box({-.66, -.66, .60}, {.66, .66, 1.95}, Stone, .03);
	s.Box({-.82, -.82, 1.95}, {.82, .82, 2.15}, Stone, .05);
	s.Box({.64, -.45, .95}, {.70, .45, 1.6}, Gilt, .02);
	for (int i = 0; i < 3; i++) s.Box({.69, -.33 + i * .04, 1.42 - i * .16}, {.71, .33 - i * .04, 1.48 - i * .16}, Dark, .004);
	/* Legs, coat, arms and head. */
	for (double k : {-1.0, 1.0}) { s.Bar({k * .10, k * .15, 2.2}, {.0, k * .13, 3.05}, .10, .13, 14, Bronze); s.Blob({k * .10 + .08, k * .15, 2.21}, {.20, .10, .09}, 12, Bronze); }
	s.Lathe({0, 0, 2.75}, {{.36, 0}, {.30, .3}, {.24, .55}, {.30, .95}, {.29, 1.1}, {.12, 1.22}}, 20, Bronze);
	const V3 left[] = {{0, .27, 3.82}, {.08, .42, 3.5}, {.34, .38, 3.36}, {.52, .30, 3.42}}, right[] = {{0, -.27, 3.82}, {-.05, -.44, 3.5}, {.0, -.40, 3.15}, {.05, -.38, 3.0}};
	s.Tube(left, .10, .07, 12, Bronze); s.Tube(right, .10, .07, 12, Bronze);
	s.Bar({.0, 0, 3.92}, {.02, 0, 4.08}, .08, .08, 12, Bronze);
	s.Blob({.03, 0, 4.22}, {.155, .14, .18}, 18, Bronze);
	s.Blob({.19, 0, 4.20}, {.04, .025, .035}, 8, Bronze);
	s.Lathe({.02, 0, 4.30}, {{.27, 0}, {.27, .025}, {.165, .035}, {.17, .36}, {.0, .37}}, 22, Bronze);
	s.Bar({.10, -.38, 2.16}, {.05, -.38, 3.05}, .02, .025, 8, Bronze);
	/* The engine. */
	s.Bar({.42, .08, 3.56}, {.42, .50, 3.56}, .07, .07, 14, Gilt);
	s.Box({.34, .40, 3.48}, {.50, .56, 3.72}, Gilt, .01);
	s.Bar({.42, .14, 3.60}, {.42, .14, 3.74}, .025, .035, 10, Gilt);
	for (double x : {.35, .49}) for (double y : {.13, .27, .45}) s.Bar({x - .012, y, 3.49}, {x + .012, y, 3.49}, .05, .05, 12, Gilt);
	for (int i = 0; i < 4; i++) { const Placed placed(s, s.at.Turned(i * Pi / 2 + Pi / 4)); for (int k = 0; k < 24; k++) { const double y = r.Around(.7); Bloom(s, {1.32 + r.Around(.14), y, .30 + r.Around(.05)}, {.2, r.Around(.3), 1}, .11, Made(Surface::Leaf, k % 3 == 0 ? 0xE9566A : k % 3 == 1 ? 0xF6D36B : 0xF6EEE0, .7)); Leaf(s, {1.32 + r.Around(.16), y, .20}, Norm({r.Around(1), r.Around(1), .9}), {0, 0, 1}, .2, .07, Vary(Green, r, .15)); } }
}

void Bandstand(Shape &s)
{
	/* Eight sides, 6.4 m wide. */
	Random r(14090);
	constexpr int N = 8;
	constexpr double Q = 3.1;
	const double step = Pi / N, w = Q * std::sin(step), flat = Q * std::cos(step);
	for (int i = 0; i < N; i++) {
		const Placed placed(s, s.at.Turned(2 * Pi * i / N));
		s.Box({flat - .3, -w - .03, -.5}, {flat + .02, w + .03, .72}, RedBrick, .015);
		for (int k = 0; k < 5; k++) s.Box({flat, -w + .04, .06 + k * .13}, {flat + .035, w - .04, .06 + k * .13 + .118}, Vary(RedBrick, r, .08), .01);
		s.Tri({0, 0, .82}, {flat - .10, -w * (flat - .10) / flat, .82}, {flat - .10, w * (flat - .10) / flat, .82}, Pine);
		s.Box({flat - .2, -w - .06, .72}, {flat + .13, w + .06, .80 + .004 * (i % 2)}, Stone, .02);
		const Placed corner(s, s.at.Turned(step));
		s.Bar({Q - .12, 0, .8}, {Q - .12, 0, 3.9}, .07, .055, 12, Tinted);
		s.Lathe({Q - .12, 0, .8}, {{.13, 0}, {.13, .25}, {.08, .35}}, 12, Tinted);
		s.Lathe({Q - .12, 0, 3.55}, {{.06, 0}, {.13, .22}, {.13, .30}}, 12, Tinted);
		const V3 edge{Q + .45, 0, 3.95}, top{.35, 0, 5.75};
		s.Bar(edge + V3{0, 0, .1}, top + V3{0, 0, .1}, .05, .05, 8, Tinted);
		s.Lathe(edge + V3{-.05, 0, .06}, {{.09, 0}, {.05, .08}, {.1, .2}, {.02, .42}, {0, .43}}, 10, Gilt);
	}
	for (int i = 0; i < N; i++) {
		const Placed placed(s, s.at.Turned(2 * Pi * i / N));
		const double e = Q + .45, ex = e * std::cos(step), ey = e * std::sin(step), tx = .35 * std::cos(step), ty = .35 * std::sin(step);
		/* The roof bends a little. */
		for (int k = 0; k < 6; k++) {
			auto at = [&](double u, double side) { const double x = ex + (tx - ex) * u, y = (ey + (ty - ey) * u) * side; return V3{x, y, 3.95 + 1.8 * std::pow(u, .8)}; };
			const double u0 = k / 6.0, u1 = (k + 1) / 6.0;
			s.Quad(at(u0, -1), at(u0, 1), at(u1, 1), at(u1, -1), Vary(k % 2 == 0 ? Made(Surface::Metal, 0x6FB3A0, .6) : Made(Surface::Metal, 0x7BBDAA, .6), r, .03));
			s.Quad(at(u1, -1) - V3{0, 0, .05}, at(u1, 1) - V3{0, 0, .05}, at(u0, 1) - V3{0, 0, .05}, at(u0, -1) - V3{0, 0, .05}, Pine);
		}
		s.Box({ex - .06, -ey, 3.72}, {ex + .04, ey, 3.97}, Tinted, .012);
		for (int k = 0; k < 7; k++) { const double y = -w + .28 + k * (2 * w - .56) / 6; s.Bar({flat - .14, y, 3.38}, {flat - .10, y, 3.38}, .13, .13, 14, Tinted); }
		s.Box({flat - .16, -w + .1, 3.52}, {flat - .08, w - .1, 3.62}, Tinted, .01);
		if (i == 0) { for (int k = 0; k < 4; k++) s.Box({flat + .1, -.9, -.4 - k * .02}, {flat + .1 + (4 - k) * .28, .9, .0 + k * .19}, Vary(Limestone, r, .04), .015); continue; }
		s.Box({flat - .15, -w + .1, 1.62}, {flat - .09, w - .1, 1.69}, Tinted, .01);
		for (int k = 0; k < 9; k++) { const double y = -w + .22 + k * (2 * w - .44) / 8; s.Bar({flat - .12, y, .82}, {flat - .12, y, 1.63}, .014, .014, 6, Tinted); }
	}
	s.Lathe({0, 0, 5.7}, {{.42, 0}, {.42, .14}, {.24, .2}, {.24, .6}, {.38, .68}, {.18, .95}, {.05, 1.2}, {.03, 1.7}, {0, 1.72}}, 16, Gilt);
	for (int i = 0; i < 5; i++) { const double t = 1.2 + i * .95; s.Lathe({1.5 * std::cos(t), 1.5 * std::sin(t), .80}, {{.2, .42}, {.21, .46}, {0, .47}}, 14, Pine); for (int k = 0; k < 3; k++) { const double a = 2 * Pi * k / 3; s.Bar({1.5 * std::cos(t) + .18 * std::cos(a), 1.5 * std::sin(t) + .18 * std::sin(a), .80}, {1.5 * std::cos(t) + .1 * std::cos(a), 1.5 * std::sin(t) + .1 * std::sin(a), 1.23}, .015, .015, 6, Iron); } }
	Lantern(s, {0, 0, 5.3}, 1.4);
}

void Kiosk(Shape &s)
{
	/* Small house with papers and ice, 2.4 m wide, open along x. */
	Random r(14100);
	s.Box({-1.1, -1.25, -.3}, {1.1, 1.25, .12}, Limestone, .02);
	s.Box({-1.0, -1.15, .12}, {.95, 1.15, 1.05}, Tinted, .02);
	for (int i = 0; i < 4; i++) s.Box({.94, -1.05 + i * .53, .22}, {.98, -1.05 + i * .53 + .46, .95}, Tinted.Times(1.15), .02);
	s.Box({-.99, -1.14, 1.04}, {-.9, 1.14, 2.5}, Tinted, .01);
	for (double k : {-1.0, 1.0}) { s.Box({-1.0, k * 1.1 - .045, 1.03}, {-.1, k * 1.1 + .05, 2.5}, Tinted, .01); s.Box({.85, k * 1.1 - .05, 1.05}, {.95, k * 1.1 + .05, 2.5}, White, .01); }
	s.Box({.55, -1.2, 1.05}, {1.25, 1.2, 1.12}, Pine, .015);
	s.Box({-1.05, -1.2, 2.45}, {1.05, 1.2, 2.72}, White, .02);
	s.Lathe({0, 0, 2.72}, {{1.55, 0}, {1.5, .06}, {1.1, .4}, {.55, .62}, {.12, .72}, {.1, .9}, {.16, 1.0}, {0, 1.12}}, 8, Made(Surface::Metal, 0x6FB3A0, .6));
	for (int i = 0; i < 12; i++) { const double a = -1.32 + i * .22, b = a + .22; const Paint p = i % 2 == 0 ? Cloth : Made(Surface::Cloth, 0xFBF3E2, .9); s.Quad({1.75, a, 2.08}, {1.75, b, 2.08}, {.98, b, 2.52}, {.98, a, 2.52}, p); s.Quad({.98, a, 2.50}, {.98, b, 2.50}, {1.75, b, 2.06}, {1.75, a, 2.06}, p.Times(.8)); s.Tri({1.755, a, 2.08}, {1.755, (a + b) / 2, 1.92}, {1.755, b, 2.08}, p); }
	const uint32_t covers[] = {0xE9566A, 0xF5B93A, 0x4FB3A6, 0x5A8FE0, 0xF6EEE0, 0xA66FD0};
	for (int i = 0; i < 6; i++) { const double y = -1.0 + i * .36; const Placed placed(s, s.at.Moved({.95, y, 1.16}).Tipped(-.5)); s.Box({-.01, 0, 0}, {.01, .27, .34}, Made(Surface::Plain, covers[i], .6), .003); s.Box({.01, .03, .22}, {.013, .24, .30}, White, .001); }
	for (int i = 0; i < 12; i++) s.Box({-.88, -1.0 + (i % 6) * .34, 1.3 + (i / 6) * .5}, {-.84, -1.0 + (i % 6) * .34 + .26, 1.3 + (i / 6) * .5 + .36}, Made(Surface::Plain, covers[(i * 5 + 2) % 6], .6), .004);
	/* A large ice cream on the roof. */
	s.Lathe({.75, 0, 2.95}, {{.05, 0}, {.27, .75}, {.29, .78}}, 16, Made(Surface::Cloth, 0xE2A65A, .8));
	s.Blob({.75, .11, 3.86}, {.23, .22, .22}, 16, Made(Surface::Plain, 0xF7C6D4, .5)); s.Blob({.75, -.13, 3.86}, {.23, .22, .22}, 16, Made(Surface::Plain, 0xFBF1DC, .5)); s.Blob({.75, 0, 4.12}, {.22, .22, .22}, 16, Made(Surface::Plain, 0x9ED8B8, .5)); s.Blob({.75, .02, 4.36}, {.07, .07, .07}, 10, Made(Surface::Plain, 0xD9304A, .3));
}

void AdColumn(Shape &s)
{
	Random r(14110);
	s.Lathe({0, 0, -.2}, {{.72, 0}, {.72, .45}, {.66, .52}, {.60, .56}, {.60, 2.9}, {.70, 2.96}, {.82, 3.08}, {.82, 3.2}, {.60, 3.35}, {.42, 3.75}, {.12, 4.0}, {.10, 4.15}, {.18, 4.25}, {0, 4.45}}, 32, Made(Surface::Metal, 0x2F5D50, .5));
	const uint32_t paper[] = {0xF6EEE0, 0xE9566A, 0xF5B93A, 0x4FB3A6, 0xF6EEE0, 0x5A8FE0, 0xF08A3C};
	for (int i = 0; i < 7; i++) {
		const double t = 2 * Pi * i / 7, half = .38, z0 = .55 + .08 * (i % 3), z1 = 2.35 + .12 * (i % 2);
		constexpr int N = 4;
		for (int k = 0; k < N; k++) { const double a = t - half + 2 * half * k / N, b = a + 2 * half / N, q = .614 + .001 * i; s.Quad({q * std::cos(a), q * std::sin(a), z0}, {q * std::cos(b), q * std::sin(b), z0}, {q * std::cos(b), q * std::sin(b), z1}, {q * std::cos(a), q * std::sin(a), z1}, Made(Surface::Cloth, paper[i], .9)); }
		const Placed placed(s, s.at.Turned(t));
		s.Blob({.615, 0, (z0 + z1) / 2 + .15}, {.02, .15, .22 + .04 * (i % 2)}, 14, Made(Surface::Plain, paper[(i + 3) % 7], .8));
		for (int k = 0; k < 3; k++) s.Box({.60, -.14 + .02 * k, z0 + .12 + k * .12}, {.632, .14 - .02 * k, z0 + .18 + k * .12}, Dark, .004);
	}
	for (int i = 0; i < 8; i++) { const double t = 2 * Pi * i / 8; s.Blob({.83 * std::cos(t), .83 * std::sin(t), 2.94}, {.05, .05, .05}, 8, Light); }
}

void RoundBench(Shape &s)
{
	/* Around a tree. */
	Random r(14120);
	constexpr int N = 8;
	for (int i = 0; i < N; i++) {
		const Placed placed(s, s.at.Turned(2 * Pi * i / N));
		for (int k = 0; k < 3; k++) { const double q = .92 + k * .17, w = q * std::tan(Pi / N) - .012; s.Box({q - .075, -w, .42}, {q + .075, w, .47}, Vary(Pine, r, .08), .012); }
		for (int k = 0; k < 2; k++) { const double q = .80 - k * .04, w = q * std::tan(Pi / N) - .01; s.Box({q - .025, -w, .60 + k * .17}, {q + .02, w, .72 + k * .17}, Vary(Pine, r, .08), .012); }
		const Placed corner(s, s.at.Turned(Pi / N));
		s.Box({.80, -.03, -.05}, {.86, .03, .90}, Iron, .008); s.Box({1.30, -.03, -.05}, {1.36, .03, .42}, Iron, .008); s.Box({.81, -.025, .35}, {1.35, .025, .415}, Iron, .008);
	}
}

void Slide(Shape &s)
{
	const Paint red = Made(Surface::Plain, 0xE24B3C, .35), blue = Made(Surface::Plain, 0x3E8FD0, .35), yellow = Made(Surface::Plain, 0xF5B93A, .35);
	for (double x : {-.6, .6}) for (double y : {-.6, .6}) s.Bar({x, y, -.1}, {x, y, 2.55}, .06, .06, 10, Pine);
	s.Box({-.65, -.65, 1.35}, {.65, .65, 1.44}, Pine, .015);
	for (double k : {-1.0, 1.0}) { s.Box({-.6, k * .6 - .025, 1.55}, {.6, k * .6 + .025, 2.05}, k > 0 ? blue : yellow, .02); }
	for (int side = 0; side < 4; side++) { const Placed placed(s, s.at.Turned(side * Pi / 2)); s.Tri({.85, -.85, 2.5}, {.85, .85, 2.5}, {0, 0, 3.3}, red); s.Tri({.85, .85, 2.48}, {.85, -.85, 2.48}, {0, 0, 3.26}, red.Times(.8)); }
	s.Blob({0, 0, 3.36}, {.1, .1, .1}, 12, yellow);
	/* The slide itself. */
	auto at = [](double t) { return V3{.62 + 2.5 * t, 0, t < .82 ? 1.44 - 1.5 * t : 1.44 - 1.5 * .82 - .25 * (t - .82)}; };
	for (int i = 0; i < 14; i++) {
		const V3 a = at(i / 14.0), b = at((i + 1) / 14.0), w{0, .30, 0}, d{0, 0, -.03};
		s.Quad(a - w, b - w, b + w, a + w, yellow); s.Quad(a + w + d, b + w + d, b - w + d, a - w + d, yellow.Times(.8));
		for (double k : {-1.0, 1.0}) s.Beam(a + V3{0, k * .32, .08}, b + V3{0, k * .32, .08}, {0, 1, 0}, .04, .20, red, .01);
	}
	for (double k : {-1.0, 1.0}) s.Bar({2.7, k * .3, -.1}, {2.7, k * .3, .2}, .03, .03, 8, Iron);
	/* Ladder. */
	for (double k : {-1.0, 1.0}) s.Bar({-1.25, k * .28, -.05}, {-.62, k * .28, 2.2}, .035, .035, 8, Pine);
	for (int i = 0; i < 5; i++) { const double t = (i + .7) / 7.6; s.Bar({-1.25 + .63 * t, -.28, 2.25 * t - .05}, {-1.25 + .63 * t, .28, 2.25 * t - .05}, .025, .025, 8, blue); }
}

void Sandpit(Shape &s)
{
	Random r(14140);
	for (int i = 0; i < 4; i++) { const Placed placed(s, s.at.Turned(i * Pi / 2)); s.Bar({1.4, -1.48, .1}, {1.4, 1.48, .1}, .13, .13, 12, Vary(Pine, r, .08)); }
	const Paint sand = Made(Surface::Plaster, 0xE9CF95, .95);
	constexpr int N = 10;
	auto high = [](double x, double y) { return .10 + .20 * std::exp(-((x - .4) * (x - .4) + (y + .3) * (y + .3)) * 4) + .02 * std::sin(x * 7) * std::cos(y * 6); };
	for (int i = 0; i < N; i++) for (int k = 0; k < N; k++) { auto at = [&](int a, int b) { const double x = -1.35 + a * .27, y = -1.35 + b * .27; return V3{x, y, high(x, y)}; }; const Paint p = Vary(sand, r, .03); s.Tri(at(i, k), at(i + 1, k), at(i + 1, k + 1), p); s.Tri(at(i, k), at(i + 1, k + 1), at(i, k + 1), p); }
	s.Lathe({-.6, .4, .08}, {{.12, 0}, {.16, .24}, {.17, .25}, {.14, .22}}, 14, Made(Surface::Plain, 0xE24B3C, .35));
	s.Lathe({.4, -.3, .26}, {{.17, 0}, {.13, .16}, {0, .17}}, 14, sand);
	s.Bar({.4, -.3, .42}, {.4, -.3, .66}, .008, .008, 5, Pine);
	s.Tri({.4, -.3, .65}, {.4, -.3, .53}, {.4, -.12, .59}, Made(Surface::Cloth, 0x3E8FD0, .9)); s.Tri({.396, -.12, .59}, {.396, -.3, .53}, {.396, -.3, .65}, Made(Surface::Cloth, 0x3E8FD0, .9));
	s.Bar({-.1, .6, .12}, {.25, .75, .16}, .015, .015, 6, Pine); s.Blob({.32, .78, .16}, {.09, .07, .02}, 10, Made(Surface::Plain, 0xF5B93A, .4));
}

void RoseArch(Shape &s)
{
	/* One can walk through it along x. */
	Random r(14150);
	std::vector<V3> path;
	for (int i = 0; i <= 8; i++) path.push_back({0, -1.0, i * .2});
	for (int i = 1; i < 14; i++) { const double t = Pi - Pi * i / 14; path.push_back({0, 1.0 * std::cos(t), 1.6 + .95 * std::sin(t)}); }
	for (int i = 8; i >= 0; i--) path.push_back({0, 1.0, i * .2});
	for (double x : {-.35, .35}) { std::vector<V3> bow; for (const V3 &p : path) bow.push_back(p + V3{x, 0, -.05}); s.Tube(bow, .025, .025, 8, White); }
	for (size_t i = 1; i < path.size(); i += 2) s.Bar(path[i] + V3{-.35, 0, -.05}, path[i] + V3{.35, 0, -.05}, .014, .014, 6, White);
	for (size_t i = 0; i < path.size(); i++) {
		const V3 p = path[i], out = p.z <= 1.6 ? V3{0, p.y > 0 ? 1.0 : -1.0, 0} : Norm({0, p.y, p.z - 1.6});
		const int count = 46;
		for (int k = 0; k < count; k++) { const V3 at = p + out * r.In(.02, .16) + V3{r.Around(.46), r.Around(.10), r.Around(.10)}; const V3 way = Norm(out + V3{r.Around(.8), r.Around(.6), r.Around(.6)}); Leaf(s, at, way, out, r.In(.10, .16), .07, Vary(k % 4 == 0 ? DeepGreen : Green, r, .16)); }
		for (int k = 0; k < 7; k++) { const V3 at = p + out * r.In(.16, .24) + V3{r.Around(.42), r.Around(.10), r.Around(.10)}; const Paint rose = Made(Surface::Leaf, k % 3 == 0 ? 0xF7D9E0 : k % 3 == 1 ? 0xE9566A : 0xD9304A, .7); Bloom(s, at, Norm(out + V3{r.Around(.5), r.Around(.3), r.Around(.3)}), .12, rose); }
	}
}

} // namespace

void MakeCityPark(Shape &s, int i)
{
	switch (i) {
		case piece::STAND: Stand(s); break;
		case piece::STAND_CORNER: StandCorner(s); break;
		case piece::LIGHT_MAST: LightMast(s); break;
		case piece::GOAL: Goal(s); break;
		case piece::LAWN: Lawn(s); break;
		case piece::CIRCLE: Circle(s); break;
		case piece::SCORE_BOARD: ScoreBoard(s); break;
		case piece::FOUNTAIN: Fountain(s); break;
		case piece::STATUE: Statue(s); break;
		case piece::BANDSTAND: Bandstand(s); break;
		case piece::KIOSK: Kiosk(s); break;
		case piece::AD_COLUMN: AdColumn(s); break;
		case piece::ROUND_BENCH: RoundBench(s); break;
		case piece::SLIDE: Slide(s); break;
		case piece::SANDPIT: Sandpit(s); break;
		case piece::ROSE_ARCH: RoseArch(s); break;
		default: Spout(s); break;
	}
}

} // namespace rv::art
