// Riverfold: pieces of headquarters: the badge, the board beside the path, banners, and the frame below a landing.
#include "kit.h"
#include "rvart/head.h"

namespace rv::art {

namespace {

using namespace colour;

const Paint Field = Made(Surface::Metal, 0xFFFFFF, .4, true), Ivory = Made(Surface::Plain, 0xFBF3DF, .5), Gold = Made(Surface::Metal, 0xE2AE45, .3);

/** A sun that rises above a track. It looks along x and is 2 m across, with its middle at the origin. */
void Badge(Shape &s)
{
	constexpr int N = 48;
	auto at = [](double r, int i, double x) { const double a = 2 * Pi * i / N; return V3{x, r * std::cos(a), r * std::sin(a)}; };
	for (int i = 0; i < N; i++) {
		s.Tri({.06, 0, 0}, at(.86, i, .06), at(.86, i + 1, .06), Field);
		s.Quad(at(.86, i, .06), at(.90, i, .13), at(.90, i + 1, .13), at(.86, i + 1, .06), Gold);
		s.Quad(at(.90, i, .13), at(.97, i, .13), at(.97, i + 1, .13), at(.90, i + 1, .13), Gold);
		s.Quad(at(.97, i, .13), at(1, i, .09), at(1, i + 1, .09), at(.97, i + 1, .13), Gold);
		s.Quad(at(1, i, .09), at(1, i, -.08), at(1, i + 1, -.08), at(1, i + 1, .09), Gold);
		s.Tri({-.08, 0, 0}, at(1, i + 1, -.08), at(1, i, -.08), Iron);
	}
	/* The sun, half above the line of the land. */
	constexpr int HALF = 18;
	std::vector<V3> sun;
	for (int i = 0; i <= HALF; i++) { const double a = Pi * i / HALF; sun.push_back({0, .30 * std::cos(a), .02 + .30 * std::sin(a)}); }
	s.Plate(sun, .061, .10, Gold);
	for (int i = 0; i < 7; i++) {
		const double a = Pi * (i + .5) / 7, c = std::cos(a), z = std::sin(a);
		const V3 ray[] = {{0, .38 * c + .035 * z, .02 + .38 * z - .035 * c}, {0, .70 * c, .02 + .70 * z}, {0, .38 * c - .035 * z, .02 + .38 * z + .035 * c}};
		s.Plate(ray, .061, .09, Gold);
	}
	/* The track comes to the viewer. */
	for (double k : {-1.0, 1.0}) { const V3 a{0, k * .05, -.03}, b{0, k * .30, -.74}; const V3 rail[] = {a + V3{0, -.014, 0}, b + V3{0, -.045, 0}, b + V3{0, .045, 0}, a + V3{0, .014, 0}}; s.Plate(rail, .061, .11, Ivory); }
	double z = -.11;
	for (int i = 0; i < 5; i++) { const double t = (-.03 - z) / .71, half = .09 + t * .33, tall = .018 + t * .035; const V3 q[] = {{0, half, z}, {0, -half, z}, {0, -half, z - tall}, {0, half, z - tall}}; s.Plate(std::vector<V3>{q[1], q[2], q[3], q[0]}, .061, .085, Ivory); z -= .08 + t * .10; }
}

/** A stone beside the path, with the badge and lines of letters. 2.6 m wide. */
void Board(Shape &s)
{
	s.Box({-.42, -1.55, -.5}, {.42, 1.55, .22}, Limestone, .03);
	s.Box({-.24, -1.32, .22}, {.24, 1.32, 1.42}, Limestone, .04);
	s.Box({-.32, -1.42, 1.42}, {.32, 1.42, 1.56}, Limestone, .03);
	for (double k : {-1.0, 1.0}) {
		const Placed p(s, s.at.Turned(k > 0 ? 0 : Pi));
		s.Box({.241, -1.16, .38}, {.27, 1.16, 1.28}, Field, .008);
		s.Box({.26, -.30, .92}, {.29, 1.02, 1.06}, Gold, .008);
		s.Box({.26, -.30, .70}, {.285, .78, .78}, Ivory, .006); s.Box({.26, -.30, .54}, {.285, .92, .62}, Ivory, .006);
		{ Placed q(s, s.at.Moved({.27, -.74, .83})); constexpr int N = 28; std::vector<V3> c; for (int i = 0; i < N; i++) c.push_back({0, .33 * std::cos(2 * Pi * i / N), .33 * std::sin(2 * Pi * i / N)}); s.Plate(c, -.01, .03, Gold); std::vector<V3> d; for (int i = 0; i < N; i++) d.push_back({0, .27 * std::cos(2 * Pi * i / N), .27 * std::sin(2 * Pi * i / N)}); s.Plate(d, .031, .04, Field); std::vector<V3> h; for (int i = 0; i <= 12; i++) h.push_back({0, .14 * std::cos(Pi * i / 12), .14 * std::sin(Pi * i / 12)}); s.Plate(h, .041, .055, Gold); for (double y : {-.05, .05}) s.Box({.041, y - .012, -.2}, {.055, y + .012, -.02}, Ivory, .003); }
	}
	Random r(5);
	for (double k : {-1.0, 1.0}) for (int i = 0; i < 26; i++) { const double y = r.In(-1.4, 1.4), x = k * r.In(.48, .66), a = r.In(0, 6.28); Leaf(s, {x, y, .0}, Norm({std::cos(a) * .5, std::sin(a) * .5, 1}), {std::cos(a), std::sin(a), 0}, r.In(.16, .3), .06, Vary(i % 2 ? Green : DeepGreen, r, .2)); if (i % 3 == 0) Bloom(s, {x, y, r.In(.2, .28)}, {0, 0, 1}, .06, Made(Surface::Leaf, i % 2 ? 0xF2C84B : 0xF7F0E2, .8)); }
}

/** Cloth on a wall that looks along x: 1.0 m wide, from the origin 4.6 m down, with a tail. */
void Banner(Shape &s)
{
	const Paint cloth = Made(Surface::Cloth, 0xFFFFFF, .85, true);
	s.Bar({.02, 0, .06}, {.36, 0, .06}, .025, .025, 10, Iron); s.Bar({.30, -.62, .03}, {.30, .62, .03}, .024, .024, 12, Gold);
	for (double k : {-1.0, 1.0}) s.Blob({.30, k * .66, .03}, {.05, .05, .05}, 12, Gold);
	constexpr int NY = 10, NZ = 18;
	auto low = [](double y) { return -4.0 - .62 * (1 - std::abs(y) / .5); };
	auto at = [&](int i, int k, double x) { const double y = -.5 + i / double(NY), t = k / double(NZ), z = t * low(y); return V3{.29 + x + .035 * std::sin(y * 14 + t * 2) * (.3 + t) - .10 * std::sin(t * 1.4), y, z}; };
	for (int i = 0; i < NY; i++) for (int k = 0; k < NZ; k++) {
		const bool hem = i == 0 || i == NY - 1 || k >= NZ - 1;
		const Paint &p = hem ? Gold : cloth;
		const Paint q = hem ? Made(Surface::Cloth, 0xE6BC5C, .8) : p;
		s.Quad(at(i, k + 1, .008), at(i + 1, k + 1, .008), at(i + 1, k, .008), at(i, k, .008), q);
		s.Quad(at(i, k, -.008), at(i + 1, k, -.008), at(i + 1, k + 1, -.008), at(i, k + 1, -.008), q);
	}
	/* A ring with a dot, sewn on. */
	constexpr int N = 24;
	auto x = [&](double y, double z) { const double t = z / low(y); return .29 + .012 + .035 * std::sin(y * 14 + t * 2) * (.3 + t) - .10 * std::sin(t * 1.4) + .012; };
	auto ring = [&](double r, int i) { const double a = 2 * Pi * i / N, y = r * std::cos(a), z = -1.5 + r * std::sin(a); return V3{x(y, z), y, z}; };
	const Paint pale = Made(Surface::Cloth, 0xFBF3DF, .85);
	for (int i = 0; i < N; i++) { s.Quad(ring(.24, i), ring(.32, i), ring(.32, i + 1), ring(.24, i + 1), pale); s.Tri({x(0, -1.5), 0, -1.5}, ring(.12, i), ring(.12, i + 1), pale); }
}

/** Steel below a landing on a low building: its top is at z = 0, and it goes 12 m down. The stairs are at -x. */
void PadFrame(Shape &s)
{
	const Paint steel = Made(Surface::Metal, 0xFFFFFF, .45, true), grate = Made(Surface::Metal, 0x8F989C, .5);
	constexpr double E = 9, D = -12;
	for (double x : {-E, E}) for (double y : {-E, E}) {
		s.Bar({x, y, D}, {x, y, -.05}, .26, .22, 20, steel);
		s.Lathe({x, y, -11.0}, {{.55, -.6}, {.55, .12}, {.42, .22}, {.27, .30}}, 20, Limestone);
		for (int way = 0; way < 2; way++) { const V3 u = way ? V3{-x / E, 0, 0} : V3{0, -y / E, 0}; s.Bar({x, y, -3.4}, V3{x, y, -.55} + u * 2.6, .12, .12, 14, steel); }
	}
	auto girder = [&](V3 a, V3 b, double h) { const V3 side = Norm(Cross(b - a, {0, 0, 1})); s.Beam(a + V3{0, 0, -.03}, b + V3{0, 0, -.03}, side, .34, .06, steel, .008); s.Beam(a + V3{0, 0, -h + .03}, b + V3{0, 0, -h + .03}, side, .34, .06, steel, .008); s.Beam(a + V3{0, 0, -h / 2}, b + V3{0, 0, -h / 2}, side, .07, h - .13, steel, .004); };
	for (double k : {-1.0, 1.0}) { girder({k * E, -E + .27, -.01}, {k * E, E - .27, -.01}, .55); girder({-E + .27, k * E, -.012}, {E - .27, k * E, -.012}, .55); }
	for (double y : {-6.0, -3.0, 0.0, 3.0, 6.0}) girder({-E + .18, y, -.02}, {E - .18, y, -.02}, .42);
	/* Winding stairs around a pole. */
	const double cx = -10.95, R = 1.25, rise = .2, turn = Pi / 7;
	const int steps = 55;
	s.Bar({cx, 0, D}, {cx, 0, 1.2}, .10, .10, 16, steel);
	std::vector<V3> hand;
	for (int i = 0; i < steps; i++) {
		const double a = -(steps - i) * turn, b = a + turn * 1.08, z = -11 + (i + 1) * rise - .02;
		auto p = [&](double r, double q, double h) { return V3{cx + r * std::cos(q), r * std::sin(q), h}; };
		const V3 t[4] = {p(.09, a, z), p(R, a, z), p(R, b, z), p(.09, b, z)};
		s.Quad(t[0], t[1], t[2], t[3], grate);
		const V3 d{0, 0, -.045};
		s.Quad(t[3] + d, t[2] + d, t[1] + d, t[0] + d, grate); s.Quad(t[0] + d, t[1] + d, t[1], t[0], steel); s.Quad(t[1] + d, t[2] + d, t[2], t[1], steel); s.Quad(t[2] + d, t[3] + d, t[3], t[2], steel);
		const V3 foot = p(R - .03, a + turn / 2, z);
		s.Bar(foot, foot + V3{0, 0, .98}, .014, .014, 8, steel);
		hand.push_back(foot + V3{0, 0, 1.0});
	}
	s.Tube(hand, .025, .025, 10, steel);
	s.Box({cx + .1, -.6, -.06}, {-E - .2, .9, .0}, grate, .006);
}

} // namespace

void MakeHead(Shape &s, int i)
{
	switch (i) {
		case piece::HEAD_BADGE: Badge(s); break;
		case piece::HEAD_BOARD: Board(s); break;
		case piece::HEAD_BANNER: Banner(s); break;
		case piece::HEAD_FRAME: PadFrame(s); break;
		default: break;
	}
}

} // namespace rv::art
