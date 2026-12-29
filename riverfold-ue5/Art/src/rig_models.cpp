// Riverfold: models of oil rigs, and the round field for helicopters.
#include "ship_kit.h"

namespace rv::art {

namespace {

using colour::Glass, colour::Iron;
const Paint Tint = Made(Surface::Metal, 0xFFFFFF, .45, true), White = Made(Surface::Metal, 0xF8F3E6, .45), Plate = Made(Surface::Metal, 0x9C8F80, .7), Grey = Made(Surface::Metal, 0x8E979C, .5), Yellow = Made(Surface::Metal, 0xF0B32C, .45), Black = Made(Surface::Metal, 0x2B2C31, .5), Orange = Made(Surface::Plain, 0xF07A2C, .5), Silver = Made(Surface::Metal, 0xC3C8CB, .3), Wet = Made(Surface::Metal, 0x5F6F5C, .75);
constexpr double LOW = 12.2; ///< From the landing for ships up to the deck.

/* 10 x 10 m, with its top at z = 0. */
void Deck(Shape &s)
{
	Random r(9901);
	for (int i = 0; i < 5; i++) for (int j = 0; j < 4; j++) s.Box({-5 + i * 2.0 + .008, -5 + j * 2.5 + .008, -.14}, {-3 + i * 2.0 - .008, -2.5 + j * 2.5 - .008, 0}, Vary(Plate, r, .07), .012);
	for (double x : {-3.0, 1.0}) for (double y : {-2.5, 2.5}) for (double k : {1.0, -1.0}) s.Box({x + k * .92 - .03, y - .4, -.02}, {x + k * .92 + .03, y + .4, .012}, Yellow, .004);
	for (double y : {-5 + .3, -1.7, 1.7, 5 - .3}) { s.Box({-5, y - .06, -2.0}, {5, y + .06, -.15}, Grey, .01); s.Box({-5, y - .28, -2.14}, {5, y + .28, -2.0}, Grey, .01); }
	for (double x : {-2.5, 2.5}) { s.Box({x - .2, -5, -2.6}, {x + .2, 5, -2.15}, Grey, .02); }
	for (double x : {-4.2, 3.8}) s.Bar({x, -5, -1.2}, {x, 5, -1.2}, .16, .16, 12, x < 0 ? Yellow : Silver, false);
}
/* 5 m of its side. x is outwards. */
void Edge(Shape &s)
{
	s.Box({-.30, -2.5, -1.5}, {0, 2.5, .02}, Tint, .03); s.Box({-.12, -2.5, -2.6}, {-.02, 2.5, -1.51}, Grey, .01);
	for (double y : {-1.7, 0.0, 1.7}) s.Box({-.02, y - .06, -1.4}, {.07, y + .06, -.1}, Tint, .01);
	for (double y : {-2.0, -.4, 1.2}) s.Bar({-.12, y, 0}, {-.12, y, 1.12}, .035, .035, 8, White);
	for (double z : {.55, .85}) s.Bar({-.12, -2.5, z}, {-.12, 2.5, z}, .024, .024, 8, White, false);
	s.Bar({-.12, -2.5, 1.14}, {-.12, 2.5, 1.14}, .042, .042, 10, Tint, false); s.Box({-.15, -2.5, .02}, {-.09, 2.5, .20}, Tint, .006);
}
/* 10 m down from z = 0. */
void LegDry(Shape &s)
{
	s.Lathe({0, 0, -10}, {{1.55, 0}, {1.55, 9.0}, {1.85, 9.4}, {2.2, 9.7}, {2.2, 10}}, 36, Tint);
	for (int i = 0; i < 4; i++) s.Lathe({0, 0, -9.6 + i * 2.6}, {{1.55, 0}, {1.68, .04}, {1.68, .20}, {1.55, .24}}, 36, Tint);
	for (double z : {-9.0, -7.4}) s.Lathe({0, 0, z}, {{1.552, 0}, {1.565, .01}, {1.565, .69}, {1.552, .7}}, 36, White);
	for (double k : {-.25, .25}) s.Bar({1.85, k, -10}, {1.85, k, -.7}, .04, .04, 8, White, false);
	for (int i = 0; i < 30; i++) s.Bar({1.85, -.25, -9.9 + i * .31}, {1.85, .25, -9.9 + i * .31}, .025, .025, 6, White, false);
}
void LegWet(Shape &s)
{
	Random r(9905);
	s.Lathe({0, 0, -10}, {{1.55, 0}, {1.55, 8.2}}, 36, Wet); s.Lathe({0, 0, -1.8}, {{1.55, 0}, {1.55, 1.8}}, 36, Tint);
	/* Shells and weeds. */
	for (int i = 0; i < 46; i++) { const double a = r.Around(Pi), z = -2.2 - r.Unit() * 5, q = r.In(.12, .30); s.Blob({1.55 * std::cos(a), 1.55 * std::sin(a), z}, {q, q, q * r.In(.6, 1.3)}, 8, Vary(Wet.Times(.75), r, .2)); }
}
void Tube(Shape &s) { s.Bar({-5, 0, 0}, {5, 0, 0}, .50, .50, 22, Tint, false); }
void Lamp(Shape &s) { s.Bar({0, 0, 0}, {0, 0, 4.6}, .07, .05, 12, White); s.Bar({0, 0, 4.55}, {-1.1, 0, 4.75}, .04, .04, 10, White); s.Box({-1.45, -.16, 4.68}, {-.85, .16, 4.80}, Black, .03); s.Box({-1.40, -.13, 4.64}, {-.90, .13, 4.685}, colour::Light, .01); s.Box({-.12, -.12, 0}, {.12, .12, .5}, Yellow, .02); }

void Stairs(Shape &s, V3 a, V3 b, double wide)
{
	/* Open steps with rails, in the plane of x and z. */
	const int n = std::max(2, static_cast<int>(std::lround(std::abs(b.z - a.z) / .21)));
	for (int i = 1; i <= n; i++) { const V3 p = a + (b - a) * (i / double(n)); s.Box({p.x - .15, a.y - wide / 2, p.z - .05}, {p.x + .15, a.y + wide / 2, p.z}, Grey, .008); }
	for (double k : {1.0, -1.0}) { const V3 o{0, k * wide / 2, 0}; s.Beam(a + o, b + o, {0, 1, 0}, .05, .24, Tint, .01); const V3 up{0, k * wide / 2, .98}; s.Bar(a + up, b + up, .03, .03, 8, Tint); for (int i = 0; i <= 4; i++) { const V3 p = a + (b - a) * (i / 4.0); s.Bar(p + o, p + up, .022, .022, 6, White); } }
}
void Stair(Shape &s)
{
	/* From the edge of the deck at y = 0 down to the landing, back and forth. It is 2 m deep. */
	constexpr int N = 4;
	const double step = LOW / N;
	auto landing = [&](double x, double y0, double y1, double z) { s.Box({x - .7, y0, z - .10}, {x + .7, y1, z}, Grey, .01); };
	for (int i = 0; i < N; i++) { const double z1 = -i * step, z0 = z1 - step, way = i % 2 ? -1 : 1; const V3 a{way * -2.2, i % 2 ? 1.55 : .55, z0}, b{way * 2.2, i % 2 ? 1.55 : .55, z1}; Stairs(s, a, b, .85); }
	for (int i = 0; i < N; i++) landing((i % 2 ? -1 : 1) * 2.9, .02, 1.98, -i * step + .0);
	landing(-2.9, .02, 2.1, -LOW + .1 + .0);
	for (double x : {-3.55, 3.55}) for (double y : {.06, 1.94}) s.Bar({x, y, -LOW}, {x, y, x > 0 ? 1.1 : -step + 1.1}, .07, .07, 12, Tint);
	for (int i = 0; i < N; i++) { const double x = (i % 2 ? -1 : 1) * 3.55, z = -i * step; for (double h : {.5, 1.0}) { s.Bar({x, .06, z + h}, {x, 1.94, z + h}, .025, .025, 6, White, false); if (i) s.Bar({x, 1.94, z + h}, {x * .62, 1.94, z + h}, .025, .025, 6, White, false); } }
	for (int i = 0; i < N; i++) for (double x : {-3.55, 3.55}) if (x > 0 || i > 0) s.Bar({x, .06, -i * step - .1}, {x, 1.94, -(i + 1) * step + .1}, .03, .03, 6, Tint, false);
	s.Bar({1.4, 1.94, 1.05}, {3.55, 1.94, 1.05}, .03, .03, 6, White); 
}
/* 10 m of the landing for ships. Its outside is at x = 0, and it is 4 m deep. */
void Pier(Shape &s)
{
	Random r(9910);
	for (int i = 0; i < 5; i++) for (int j = 0; j < 2; j++) s.Box({-4 + j * 1.85 + .006, -5 + i * 2 + .006, -.12}, {-2.15 + j * 1.85 - .006, -3 + i * 2 - .006, 0}, Vary(Plate.Times(1.05), r, .06), .01);
	s.Box({-.30, -5, -1.1}, {0, 5, .06}, Yellow, .03); s.Box({-4.0, -5, -.7}, {-3.8, 5, -.125}, Yellow, .02);
	for (double y : {-2.5, 2.5}) {
		s.Box({-3.8, y - .15, -.75}, {-.3, y + .15, -.13}, Grey, .02);
		for (double x : {-3.3, -.75}) { s.Bar({x, y, -9}, {x, y, -.74}, .32, .32, 16, Yellow, false); s.Bar({x, y, -5}, {x, y, -2.6}, .36, .36, 16, Wet, true); }
		s.Bar({-3.3, y, -1.0}, {-.75, y, -4.0}, .12, .12, 10, Yellow, false);
		/* Fenders. */
		const Placed p(s, AlongY(s.at.Moved({.02, y + 1.2, -.75}))); s.Lathe({0, 0, -.15}, {{.20, .02}, {.36, 0}, {.45, .07}, {.45, .23}, {.36, .30}, {.20, .28}, {.20, .02}}, 22, vehicle::Rubber);
	}
	for (double y : {-4.0, -1.5, 1.0, 3.5}) s.Bar({-3.88, y, 0}, {-3.88, y, 1.1}, .032, .032, 8, White);
	for (double z : {.55, 1.1}) s.Bar({-3.88, -5, z}, {-3.88, 5, z}, .028, .028, 8, z > 1 ? Yellow : White, false);
	s.Bar({-3.45, -5, .18}, {-3.45, 5, .18}, .11, .11, 14, Silver, false);
}
void Arm(Shape &s)
{
	/* Pipe with joints that reaches over to a tanker. */
	s.Lathe({0, 0, 0}, {{.55, 0}, {.55, .12}, {.30, .16}, {.28, 5.4}, {.40, 5.45}, {.40, 5.9}, {0, 5.95}}, 22, Tint);
	s.Bar({0, -.55, 5.7}, {0, .55, 5.7}, .24, .24, 16, Yellow); s.Bar({-1.9, .38, 4.1}, {1.7, .38, 8.6}, .17, .17, 14, White); s.Box({-2.6, .10, 3.3}, {-1.6, .66, 4.4}, Yellow, .05);
	s.Bar({1.7, .10, 8.6}, {1.7, .66, 8.6}, .24, .24, 14, Yellow); s.Bar({1.7, .38, 8.6}, {2.3, .38, 3.6}, .14, .14, 14, White); s.Lathe({2.3, .38, 2.9}, {{.12, 0}, {.26, .02}, {.26, .16}, {.14, .2}, {.14, .8}}, 16, Black);
	s.Bar({0, -.4, .30}, {-1.35, -.4, .30}, .12, .12, 12, Silver); { const Placed w(s, FaceForward(s.at.Moved({.36, 0, 1.3}))); for (int i = 0; i < 12; i++) { const double a = Pi / 6 * i, b = a + Pi / 6; s.Bar({.26 * std::cos(a), .26 * std::sin(a), .1}, {.26 * std::cos(b), .26 * std::sin(b), .1}, .025, .025, 8, Orange, false); } s.Bar({-.26, 0, .1}, {.26, 0, .1}, .018, .018, 6, Orange); s.Bar({0, -.26, .1}, {0, .26, .1}, .018, .018, 6, Orange); s.Bar({0, 0, -.1}, {0, 0, .12}, .03, .03, 8, Iron); }
}

void Quarters(Shape &s)
{
	/* Where the people live: 18 x 14 m, in four floors of boxes, each with its own shade. Its door is at x = 9. */
	Random r(9920);
	constexpr double FLOOR = 3.1;
	const double x0[] = {-9, -9, -9, -9}, x1[] = {8.4, 8.4, 6.2, 3.4}, half[] = {6.6, 6.6, 6.6, 5.2};
	for (int f = 0; f < 4; f++) {
		const double z = f * FLOOR + .1, w = 2.9;
		const int n = static_cast<int>(std::lround((x1[f] - x0[f]) / w));
		const double wide = (x1[f] - x0[f]) / n;
		for (int i = 0; i < n; i++) {
			const double a = x0[f] + i * wide, b = a + wide;
			const bool tinted = (i + f) % 4 == 1;
			const Paint p = tinted ? Tint : Vary(White, r, .03);
			s.Box({a + .015, -half[f], z}, {b - .015, half[f], z + FLOOR - .14}, p, .05);
			for (double k : {1.0, -1.0}) {
				for (double q : {.18, .82}) s.Box({a + wide * q - .03, k * half[f] - .04, z + .15}, {a + wide * q + .03, k * half[f] + .05, z + FLOOR - .3}, p, .01);
				const double m = (a + b) / 2, y = k * half[f];
				s.Box({m - .50, y - .05, z + 1.0}, {m + .50, y + .06, z + 2.1}, tinted ? White : Tint, .02); s.Box({m - .42, y - .05, z + 1.08}, {m + .42, y + .075, z + 2.02}, Glass, .01); s.Box({m - .02, y - .09, z + 1.08}, {m + .02, y + .09, z + 2.02}, White, .005);
			}
		}
		for (double y = -half[f] + 1.5; y < half[f] - 1; y += 2.55) for (double k : {1.0, -1.0}) { if (k > 0 && f == 0 && std::abs(y) < 1.6) continue; const double x = k > 0 ? x1[f] : x0[f]; s.Box({x - .06, y - .5, z + 1.0}, {x + .06, y + .5, z + 2.1}, Tint, .02); s.Box({x - .075, y - .42, z + 1.08}, {x + .075, y + .42, z + 2.02}, Glass, .01); }
		s.Box({x0[f] - .12, -half[f] - .12, z + FLOOR - .14}, {x1[f] + .12, half[f] + .12, z + FLOOR - .02}, Grey, .02);
		if (f >= 1) { std::vector<V3> v; const double zt = z + FLOOR - .03, e = f == 1 ? x1[1] : f == 2 ? x1[2] : x1[3], back = f == 1 ? x1[2] + .3 : f == 2 ? x1[3] + .3 : x0[3]; const double h = half[f]; v = {{back, -h, zt}, {e, -h, zt}, {e, -h * .33, zt}, {e, h * .33, zt}, {e, h, zt}, {back, h, zt}}; Railing(s, v, 1.0, Yellow, 2); }
	}
	/* Door with a lamp and a roof. */
	s.Box({8.35, -.95, .1}, {8.52, .95, 2.6}, Tint, .02); s.Box({8.4, -.8, .1}, {8.56, .8, 2.45}, White, .02); for (double k : {1.0, -1.0}) s.Box({8.5, k * .4 - .25, 1.2}, {8.575, k * .4 + .25, 2.1}, Glass, .01); s.Box({8.4, -1.3, 2.72}, {9.7, 1.3, 2.84}, Tint, .03); s.Box({9.2, -.3, 2.66}, {9.5, .3, 2.73}, colour::Light, .01);
	/* Lifeboats like capsules on one side, ready to slide down. */
	for (double x : {-5.6, 1.2}) { const Placed p(s, s.at.Moved({x, 7.2, 3.7})); s.Blob({0, 0, 0}, {2.5, .98, .95}, 28, Orange); s.Box({-2.0, -1.0, -.06}, {2.0, 1.0, .06}, White, .02); s.Blob({-1.1, 0, .85}, {.6, .55, .45}, 18, Orange); s.Box({-.62, -.25, .82}, {-.52, .25, 1.05}, Glass, .01); for (double q : {-1.7, 1.7}) { s.Beam({q, -1.0, -1.4}, {q, .2, 1.9}, {1, 0, 0}, .14, .14, Yellow, .02); s.Beam({q, .2, 1.9}, {q, .5, 1.9}, {1, 0, 0}, .14, .14, Yellow, .02); s.Bar({q, .35, .7}, {q, .35, 1.85}, .025, .025, 6, Iron, false); } }
	/* On the roof: masts, domes and boxes for air. */
	const double top = 4 * FLOOR + .08;
	s.Blob({-6.4, 2.8, top + .9}, {1.0, 1.0, 1.0}, 26, White); s.Lathe({-6.4, 2.8, top}, {{.6, 0}, {.55, .4}}, 20, Grey); s.Blob({-6.8, -2.6, top + .6}, {.65, .65, .65}, 22, White); s.Lathe({-6.8, -2.6, top}, {{.4, 0}, {.38, .3}}, 18, Grey);
	Mast(s, {-2.6, 0, top}, 5.5, .10, White); s.Bar({-2.6, -1.1, top + 3.6}, {-2.6, 1.1, top + 3.6}, .03, .03, 8, White); for (double y : {-1.0, -.5, .5, 1.0}) s.Bar({-2.6, y, top + 3.6}, {-2.6, y, top + 5.0}, .018, .012, 6, White);
	for (double y : {-3.0, .8}) { s.Box({.2, y, top}, {2.0, y + 1.7, top + 1.1}, Grey, .05); s.Lathe({1.1, y + .85, top + 1.09}, {{.62, 0}, {.62, .08}, {.52, .10}, {0, .10}}, 20, Black); }
	/* Stairs outside at the back. */
	for (int f = 0; f < 3; f++) { const double z = f * FLOOR + (f ? .06 : 0); const Placed p(s, s.at.Moved({f * .05, -7.35 - f * .02, 0})); const double w = f % 2 ? -1 : 1; Stairs(s, {-w * 2.2 - 3, 0, z}, {w * 2.2 - 3, 0, (f + 1) * FLOOR + .06}, .8); s.Box({w * 2.2 - 3 - (w > 0 ? .1 : 1.1), -.42, (f + 1) * FLOOR - .04}, {w * 2.2 - 3 + (w > 0 ? 1.1 : .1), .75, (f + 1) * FLOOR + .06}, Grey, .01); }
}

void Derrick(Shape &s)
{
	/* 11 x 11 m and 42 m high. */
	constexpr double FOOT = 4.2, TOP = 40.2;
	for (double x : {-4.6, 4.6}) for (double y : {-4.6, 4.6}) { s.Box({x - .4, y - .4, 0}, {x + .4, y + .4, FOOT - .4}, Tint, .04); s.Beam({x, y, .3}, {x * .1, y, FOOT - .6}, {0, 1, 0}, .22, .22, Tint, .02); s.Beam({x, y, .3}, {x, y * .1, FOOT - .6}, {1, 0, 0}, .22, .22, Tint, .02); }
	s.Box({-5.5, -5.5, FOOT - .4}, {5.5, 5.5, FOOT}, Grey, .04);
	{ const V3 v[] = {{5.35, -1.6, FOOT}, {5.35, -5.35, FOOT}, {0, -5.35, FOOT}, {-5.35, -5.35, FOOT}, {-5.35, 0, FOOT}, {-5.35, 5.35, FOOT}, {0, 5.35, FOOT}, {5.35, 5.35, FOOT}, {5.35, .2, FOOT}}; Railing(s, v, 1.05, Yellow, 2); }
	{ const Placed p(s, s.at.Moved({6.0, -.7, 0})); Stairs(s, {3.4, 0, 0}, {-.6, 0, FOOT}, .9); }
	/* The tower. */
	auto half = [&](double z) { return 4.3 + (1.15 - 4.3) * (z - FOOT) / (TOP - FOOT); };
	constexpr int N = 9;
	for (int i = 0; i < N; i++) {
		const double z0 = FOOT + (TOP - FOOT) * (1 - std::pow(1 - i / double(N), 1.25)), z1 = FOOT + (TOP - FOOT) * (1 - std::pow(1 - (i + 1) / double(N), 1.25)), a = half(z0), b = half(z1);
		const Paint p = i % 2 ? White : Tint;
		for (double x : {-1.0, 1.0}) for (double y : {-1.0, 1.0}) s.Beam({x * a, y * a, z0}, {x * b, y * b, z1}, {0, 1, 0}, .34, .34, p, .03);
		for (int q = 0; q < 4; q++) { const Placed t(s, s.at.Turned(q * Pi / 2)); if (i == 0 && q == 0) { s.Beam({a, -a, z0 + 2.8}, {b, 0, z1}, {1, 0, 0}, .16, .16, p, .02); s.Beam({a, a, z0 + 2.8}, {b, 0, z1}, {1, 0, 0}, .16, .16, p, .02); } else { s.Beam({a, -a, z0}, {b, b, z1}, {1, 0, 0}, .15, .15, p, .02); s.Beam({a - .12, a, z0}, {b - .12, -b, z1}, {1, 0, 0}, .15, .15, p, .02); } s.Beam({b, -b, z1}, {b, b, z1}, {1, 0, 0}, .18, .18, p, .02); }
	}
	/* On top: wheels for the cables, and a light. */
	s.Box({-1.6, -1.6, TOP}, {1.6, 1.6, TOP + .2}, Grey, .03); { const V3 v[] = {{1.5, -1.5, TOP + .2}, {1.5, 1.5, TOP + .2}, {-1.5, 1.5, TOP + .2}, {-1.5, -1.5, TOP + .2}, {1.5, -1.5, TOP + .2}}; Railing(s, v, .9, Yellow, 2, false); }
	for (double y : {-.35, 0.0, .35}) { const Placed w(s, AlongY(s.at.Moved({0, y, TOP + .75}))); s.Lathe({0, 0, -.10}, {{0, 0}, {.55, 0}, {.55, .05}, {.47, .10}, {.55, .15}, {.55, .20}, {0, .20}}, 24, Yellow); }
	s.Bar({.9, .9, TOP + .2}, {.9, .9, TOP + 1.6}, .05, .04, 8, White); s.Blob({.9, .9, TOP + 1.68}, {.14, .14, .14}, 12, Made(Surface::Lamp, 0xE8402E, .3));
	/* Pipes that stand ready, the board where a man guides them, and the cabin. */
	for (int i = 0; i < 6; i++) for (int j = 0; j < 3; j++) s.Bar({-2.7 + i * .32, 2.0 + j * .36 - .0, FOOT}, {-2.0 + i * .22, 1.35 + j * .22, 24.5}, .085, .085, 8, (i + j) % 5 == 0 ? Silver : Grey, true);
	s.Box({-2.5, .7, 22.6}, {.3, 2.35, 22.72}, Yellow, .02);
	{ Hull c; c.levels = {{FOOT, -1.9, -5.1, 1.35, .15}, {FOOT + 2.6, -1.9, -5.1, 1.35, .15}, {FOOT + 2.75, -2.0, -5.0, 1.25, .15}}; const Placed p(s, s.at.Moved({0, -3.6, 0})); c.Skin(s, [&](double z) { return z > FOOT + 2.6 ? Tint : White; }); for (double k : {1.0, -1.0}) for (double x : {-4.6, -3.4}) c.Window(s, k, x, x + .95, FOOT + 1.1, FOOT + 2.1, .06, Tint); c.EndWindow(s, false, -.9, .9, FOOT + 1.0, FOOT + 2.2, .06, Tint); }
	s.Lathe({0, 0, FOOT}, {{.9, 0}, {.9, .18}, {.55, .22}, {.5, .35}, {0, .36}}, 28, Black); s.Bar({0, 0, FOOT + .3}, {0, 0, 9.4}, .10, .10, 12, Silver);
	{ const Placed p(s, AlongY(s.at.Moved({3.0, 3.4, FOOT + .9}))); s.Lathe({0, 0, -1.0}, {{0, 0}, {.85, 0}, {.85, .10}, {.5, .12}, {.5, 1.88}, {.85, 1.90}, {.85, 2.0}, {0, 2.0}}, 26, Yellow); s.Lathe({0, 0, -.86}, {{.505, 0}, {.60, .05}, {.60, 1.67}, {.505, 1.72}}, 26, Iron); }
	s.Bar({3.0, 3.4, FOOT + 1.4}, {.2, 0, TOP + .7}, .025, .025, 6, Iron, false);
}
void Block(Shape &s)
{
	for (double y : {-.25, .25}) { s.Bar({-.2, y, .8}, {-.2, y, 1.6}, .02, .02, 6, Iron, false); s.Bar({.2, y, .8}, {.2, y, 1.6}, .02, .02, 6, Iron, false); }
	s.Box({-.45, -.5, -.5}, {.45, .5, .95}, Tint, .10); for (int i = 0; i < 3; i++) s.Box({-.46, -.51, -.35 + i * .42}, {.46, .51, -.20 + i * .42}, Black, .02);
	s.Lathe({0, 0, -1.9}, {{.16, 0}, {.30, .05}, {.30, .75}, {.18, .85}, {.18, 1.45}}, 18, Silver); s.Bar({0, 0, -7}, {0, 0, -1.88}, .10, .10, 12, Silver);
}
void Tank(Shape &s)
{
	/* 8 m across and high. */
	constexpr double R = 3.7, H = 7.0;
	s.Lathe({0, 0, 0}, {{R + .15, 0}, {R + .15, .25}, {R, .3}, {R, H}, {R * .7, H + .45}, {0, H + .72}}, 48, White);
	for (double z : {1.9, 3.6, 5.3}) s.Lathe({0, 0, z}, {{R, 0}, {R + .05, .02}, {R + .05, .12}, {R, .14}}, 48, White);
	s.Lathe({0, 0, 5.6}, {{R + .001, 0}, {R + .03, .02}, {R + .03, .98}, {R + .001, 1.0}}, 48, Tint);
	/* Stairs around it. */
	std::vector<V3> in, out; constexpr int N = 34;
	for (int i = 0; i <= N; i++) { const double a = -.6 + 2.6 * i / N, z = .2 + 6.75 * i / N; const V3 d{std::cos(a), std::sin(a), 0}, t{-d.y, d.x, 0}; if (i) s.Beam(d * (R + .04) + V3{0, 0, z}, d * (R + .72) + V3{0, 0, z}, t, .30, .04, Grey, .006); out.push_back(d * (R + .74) + V3{0, 0, z + .95}); in.push_back(d * (R + .74) + V3{0, 0, z}); if (i % 4 == 0) s.Bar(in.back(), out.back(), .02, .02, 6, Yellow); }
	s.Tube(out, .03, .03, 8, Yellow); s.Tube(in, .035, .035, 8, Yellow);
	std::vector<V3> ring; for (int i = 0; i <= 16; i++) { const double a = 2 * Pi * i / 16; ring.push_back({3.3 * std::cos(a), 3.3 * std::sin(a), H + .08}); } Railing(s, ring, .9, Yellow, 2, false);
	s.Lathe({.0, 0, H + .6}, {{.4, 0}, {.4, .35}, {.5, .37}, {.5, .45}, {0, .48}}, 20, Grey); s.Bar({-R, -.8, .7}, {-R - .32, -.8, .7}, .18, .18, 12, Orange);
}
void Crane(Shape &s)
{
	s.Lathe({0, 0, 0}, {{1.7, 0}, {1.7, .2}, {1.25, .5}, {1.15, 8.6}, {1.6, 9.2}, {1.7, 9.5}, {1.7, 10.0}, {0, 10.0}}, 36, Tint);
	s.Lathe({0, 0, 5.4}, {{1.2, 0}, {1.24, .02}, {1.24, 1.1}, {1.2, 1.12}}, 36, White);
	for (double k : {-.22, .22}) s.Bar({1.5, k, 0}, {1.55, k, 9.4}, .035, .035, 8, White);
	for (int i = 1; i < 30; i++) s.Bar({1.5, -.22, i * .31}, {1.5, .22, i * .31}, .022, .022, 6, White, false);
}
void CraneTop(Shape &s)
{
	/* Turns around z on top of the foot. Its arm goes to (21, 0, 9). */
	Hull c; c.levels = {{.05, 1.8, -3.2, 1.55, .15}, {2.3, 1.8, -3.2, 1.55, .15}, {2.55, 1.6, -3.0, 1.35, .15}}; c.Skin(s, [&](double) { return Tint; }); for (int i = 0; i < 5; i++) for (double k : {1.0, -1.0}) s.Box({-2.9 + i * .3, k * 1.55 - .03, .7}, {-2.72 + i * .3, k * 1.55 + .03, 1.8}, Black, .006);
	{ Hull d; d.levels = {{.2, 3.0, 1.2, .65, .10}, {2.4, 2.8, 1.2, .65, .10}}; const Placed q(s, s.at.Moved({0, 1.1, 0})); d.Skin(s, [&](double) { return White; }); s.Box({1.2, -.65, 2.38}, {2.9, .65, 2.48}, Tint, .03); d.EndWindow(s, false, -.5, .5, .6, 2.15, .05, White); for (double k : {1.0, -1.0}) d.Window(s, k, 1.6, 2.6, .9, 2.1, .05, White); }
	Lattice(s, {1.6, -.5, 1.0}, {21, 0, 9}, {0, 1, 0}, 1.3, .5, .13, Tint);
	for (double k : {1.0, -1.0}) { s.Beam({-2.4, k * .9, 2.4}, {-.9, k * .3, 7.2}, {0, 1, 0}, .2, .2, Tint, .02); s.Beam({.9, k * .9, 2.4}, {-.9, k * .3, 7.2}, {0, 1, 0}, .2, .2, Tint, .02); s.Bar({-.9, k * .25, 7.2}, {20.8, k * .2, 9.2}, .03, .03, 6, Iron, false); }
	{ const Placed w(s, AlongY(s.at.Moved({21, 0, 9.0}))); s.Lathe({0, 0, -.14}, {{0, 0}, {.38, 0}, {.38, .05}, {.30, .09}, {.30, .19}, {.38, .23}, {.38, .28}, {0, .28}}, 22, Black); }
	s.Bar({21.3, 0, -1.4}, {21.3, 0, 9.0}, .03, .03, 6, Iron, false); s.Box({21.05, -.25, -2.0}, {21.55, .25, -1.3}, Black, .06); const V3 hook[] = {{21.3, 0, -2}, {21.3, 0, -2.3}, {21.5, 0, -2.5}, {21.4, 0, -2.75}, {21.2, 0, -2.75}, {21.1, 0, -2.55}}; s.Tube(hook, .07, .04, 10, Iron);
}
void Flare(Shape &s)
{
	/* An arm that leans out over the water along x, to (17, 0, 26). */
	s.Box({-1.5, -1.5, 0}, {1.5, 1.5, .5}, Grey, .05); s.Box({-1.1, -1.1, .48}, {1.1, 1.1, .9}, Tint, .04);
	const V3 a{0, 0, .7}, b{16.4, 0, 24.2}; constexpr int N = 5;
	for (int i = 0; i < N; i++) Lattice(s, a + (b - a) * (i / double(N)), a + (b - a) * ((i + 1) / double(N)), {0, 1, 0}, 1.7 - i * .2, 1.7 - (i + 1) * .2, .13, i % 2 ? White : Tint);
	s.Bar({.3, 0, .9}, b + V3{.2, 0, 0}, .13, .13, 12, Silver); s.Bar({0, .3, .9}, b + V3{0, .3, 0}, .06, .06, 8, Yellow);
	s.Bar(b, {17, 0, 24.9}, .22, .22, 14, Black); s.Lathe({17, 0, 24.7}, {{.22, 0}, {.26, .5}, {.55, .8}, {.55, 1.3}, {.44, 1.3}, {.42, .85}, {0, .8}}, 22, Black);
	for (double k : {1.0, -1.0}) s.Bar({0, k * 1.1, .9}, a + (b - a) * .32 + V3{0, k * .55, 0}, .09, .09, 10, Tint);
}
void Pipes(Shape &s)
{
	/* 10 m of pipes in a rack along x. */
	for (double x : {-4.0, 0.0, 4.0}) { for (double y : {-.75, .75}) s.Box({x - .07, y - .07, 0}, {x + .07, y + .07, 1.75}, Yellow, .015); for (double z : {.55, 1.15, 1.7}) s.Box({x - .06, -.75, z - .05}, {x + .06, .75, z + .05}, Yellow, .01); }
	const Paint p[] = {Silver, Orange, Silver, White, Made(Surface::Metal, 0x3F8A6A, .45), Silver, Yellow, Made(Surface::Metal, 0x2E6E93, .45)};
	int i = 0; for (double z : {.55, 1.15, 1.7}) for (double y : z > 1.6 ? std::vector<double>{-.35, .35} : std::vector<double>{-.48, 0, .48}) { const double r = z < 1 ? .17 : z < 1.5 ? .13 : .19; const Paint &c = p[i++ % 8]; s.Bar({-5, y, z + .05 + r}, {5, y, z + .05 + r}, r, r, 14, c, false); for (double x : {-2.6 + y, 2.2 - y}) s.Bar({x - .07, y, z + .05 + r}, {x + .07, y, z + .05 + r}, r * 1.4, r * 1.4, 14, c); }
	for (double x : {-1.6, 1.7}) { const Placed w(s, s.at.Moved({x, -.35, 2.14})); s.Bar({0, 0, 0}, {0, 0, .42}, .03, .03, 8, Iron); for (int k = 0; k < 12; k++) { const double a = Pi / 6 * k, b = a + Pi / 6; s.Bar({.24 * std::cos(a), .24 * std::sin(a), .42}, {.24 * std::cos(b), .24 * std::sin(b), .42}, .025, .025, 8, Orange, false); } s.Bar({-.24, 0, .42}, {.24, 0, .42}, .016, .016, 6, Orange); }
}

/* ---- For helicopters. ---- */

void Pad(Shape &s)
{
	/* 24 m across, with its top at z = 0. A net is around it. */
	constexpr int N = 72;
	const Paint green = Made(Surface::Plain, 0x3E7A5C, .85), white = Made(Surface::Plain, 0xF6F1E4, .7), yellow = Made(Surface::Plain, 0xF2C230, .6);
	auto at = [](double r, int i, double z) { const double a = 2 * Pi * i / N; return V3{r * std::cos(a), r * std::sin(a), z}; };
	const struct { double r0, r1; const Paint *p; } rings[] = {{0, 5.4, &green}, {5.4, 6.0, &yellow}, {6.0, 11.1, &green}, {11.1, 11.5, &white}, {11.5, 12, &green}};
	for (const auto &q : rings) for (int i = 0; i < N; i++) { if (q.r0 == 0) s.Tri({0, 0, 0}, at(q.r1, i, 0), at(q.r1, i + 1, 0), *q.p); else s.Quad(at(q.r0, i, 0), at(q.r1, i, 0), at(q.r1, i + 1, 0), at(q.r0, i + 1, 0), *q.p); }
	for (int i = 0; i < N; i++) { s.Quad(at(12, i, -.4), at(12, i + 1, -.4), at(12, i + 1, 0), at(12, i, 0), White); s.Tri({0, 0, -.4}, at(12, i + 1, -.4), at(12, i, -.4), Grey); }
	for (double y : {-1.5, 1.5}) s.Box({-2.3, y - .32, -.01}, {2.3, y + .32, .012}, white, .004);
	s.Box({-.32, -1.17, -.01}, {.32, 1.17, .0125}, white, .004);
	/* Lamps on the edge, and the net. */
	for (int i = 0; i < 12; i++) { const V3 p = at(11.8, i * 6 + 3, 0); s.Lathe(p, {{.13, 0}, {.12, .05}, {.08, .08}}, 12, Black); s.Blob(p + V3{0, 0, .09}, {.075, .075, .07}, 10, Made(Surface::Lamp, 0x57D98A, .3)); }
	for (int i = 0; i < N; i += 3) { const V3 a = at(12, i, -.15), b = at(13.1, i, .12); s.Bar(a, b, .035, .03, 8, White); for (double u : {.25, .5, .75}) s.Bar(a + (b - a) * u, at(12, i + 3, -.15) + (at(13.1, i + 3, .12) - at(12, i + 3, -.15)) * u, .012, .012, 5, Iron, false); for (int k = 1; k < 5; k++) { const V3 c = a + (at(12, i + 3, -.15) - a) * (k / 5.0), d = b + (at(13.1, i + 3, .12) - b) * (k / 5.0); s.Bar(c, d, .012, .012, 5, Iron, false); } s.Bar(b, at(13.1, i + 3, .12), .03, .03, 8, White, false); }
	for (double y : {-7.0, 0.0, 7.0}) { const double h = std::sqrt(144 - y * y) - .3; s.Box({-h, y - .15, -1.1}, {h, y + .15, -.41}, Grey, .02); }
	for (double x : {-6.0, 6.0}) s.Box({x - .12, -9.8, -1.0}, {x + .12, 9.8, -.42}, Grey, .02);
}
void PadLegs(Shape &s)
{
	/* From the end of the deck, at x = -13 and 6 m lower, to the pad at the origin. */
	for (double y : {-7.0, 7.0}) {
		s.Bar({-13.2, y, -7.5}, {5.0, y, -1.1}, .40, .32, 20, Tint); s.Bar({-13.2, y, -7.5}, {-6.5, y, -1.1}, .26, .26, 18, Tint); s.Bar({-13.4, y, -8.2}, {-13.4, y, -1.0}, .36, .36, 18, Tint); s.Bar({-13.4, y, -.75}, {-9.0, y, -.75}, .22, .22, 14, Tint); s.Bar({-4.2, y, -4.35}, {-2.0, y, -1.1}, .18, .18, 14, Tint);
	}
	s.Bar({-13.4, -7, -1.3}, {-13.4, 7, -7.0}, .16, .16, 12, Tint); s.Bar({-13.4, 7, -1.3}, {-13.4, -7, -7.0}, .16, .16, 12, Tint); s.Bar({-2.0, -7, -3.6}, {-2.0, 7, -3.6}, .2, .2, 14, Tint);
	/* Stairs from the deck. */
	const Placed p(s, s.at.Moved({-14.3, 10.2, 0}).Turned(-Pi / 2)); Stairs(s, {-.0, 0, -6}, {8.4, 0, 0}, .95); s.Box({8.3, -.55, -.10}, {9.8, 2.9, 0}, Grey, .01);
}
void SockPole(Shape &s) { s.Box({-.3, -.3, 0}, {.3, .3, .15}, White, .02); s.Bar({0, 0, .1}, {0, 0, 6.05}, .075, .045, 14, White); for (int i = 0; i < 3; i++) s.Bar({0, 0, 1.0 + i * 1.6}, {0, 0, 1.75 + i * 1.6}, .082, .076, 14, Orange); s.Blob({0, 0, 6.12}, {.09, .09, .09}, 12, Made(Surface::Lamp, 0xE8402E, .3)); }
void Sock(Shape &s)
{
	/* It hangs from the pole at the origin, and the wind blows along x. */
	const Paint o = Made(Surface::Cloth, 0xF07A2C, .85), w = Made(Surface::Cloth, 0xF8F3E6, .85);
	constexpr int N = 15, M = 20;
	auto at = [&](int i, int j, double in) { const double u = i / double(N), a = 2 * Pi * j / M, r = .42 - .20 * u + .015 * std::sin(u * 20) - in; return V3{.30 + 2.9 * u, r * std::cos(a), -.45 * u * u + .05 * std::sin(u * 7) + r * std::sin(a)}; };
	for (int i = 0; i < N; i++) for (int j = 0; j < M; j++) for (double in : {0.0, .012}) { auto n = [&](int q) { const double a = 2 * Pi * q / M, k = in > 0 ? -1 : 1; return V3{0, k * std::cos(a), k * std::sin(a)}; }; Facing(s, at(i, j, in), at(i + 1, j, in), at(i + 1, j + 1, in), at(i, j + 1, in), n(j), n(j), n(j + 1), n(j + 1), i / 3 % 2 ? w : o); }
	for (int j = 0; j < M; j++) s.Bar(at(0, j, 0), at(0, j + 1, 0), .022, .022, 6, White, false);
	for (int j : {0, 5, 10, 15}) s.Bar({0, 0, 0}, at(0, j, 0), .012, .012, 5, Iron, false);
}

} // namespace

void MakeRig(Shape &s, int index)
{
	switch (index) {
		case piece::RIG_DECK: Deck(s); break;
		case piece::RIG_EDGE: Edge(s); break;
		case piece::RIG_LEG: LegDry(s); break;
		case piece::RIG_LEG_WET: LegWet(s); break;
		case piece::RIG_TUBE: Tube(s); break;
		case piece::RIG_LAMP: Lamp(s); break;
		case piece::RIG_STAIR: Stair(s); break;
		case piece::RIG_PIER: Pier(s); break;
		case piece::RIG_ARM: Arm(s); break;
		case piece::RIG_HOUSE: Quarters(s); break;
		case piece::RIG_DERRICK: Derrick(s); break;
		case piece::RIG_BLOCK: Block(s); break;
		case piece::RIG_TANK: Tank(s); break;
		case piece::RIG_CRANE: Crane(s); break;
		case piece::RIG_CRANE_TOP: CraneTop(s); break;
		case piece::RIG_FLARE: Flare(s); break;
		case piece::RIG_PIPES: Pipes(s); break;
		case piece::RIG_PAD_LEGS: PadLegs(s); break;
		case piece::HELIPAD: Pad(s); break;
		case piece::WINDSOCK_POLE: SockPole(s); break;
		case piece::WINDSOCK: Sock(s); break;
		default: break;
	}
}

} // namespace rv::art
