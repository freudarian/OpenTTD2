// Riverfold: parts for houses of the south: thick pale walls with soft edges, small openings and flat roofs.
#include "kit.h"
#include "rvart/adobe.h"

namespace rv::art {

namespace {

using namespace colour;

const Paint Mud = Made(Surface::Plaster, 0xFFFFFF, .95, true), TintedWood = Made(Surface::Wood, 0x3E8FA6, .65), Carved = Made(Surface::Wood, 0x96603A, .7), Beam = Made(Surface::Wood, 0x7A5236, .85);

/** A wall 3 m wide with one opening. `top` gives its upper edge, and x = 0 is the outside. */
template <class F> void Wall(Shape &s, double half, double low, F top, double deep)
{
	constexpr double W = ADOBE_BAY / 2, H = ADOBE_FLOOR;
	constexpr int N = 12;
	auto front = [&](double y0, double y1, double z0, double z1, double z2, double z3) { s.Quad({0, y0, z0}, {0, y1, z1}, {0, y1, z2}, {0, y0, z3}, Mud); };
	front(-W, -half, 0, 0, H, H);
	front(half, W, 0, 0, H, H);
	if (low > 0) { front(-half, half, 0, 0, low, low); s.Quad({0, -half, low}, {0, half, low}, {-deep, half, low}, {-deep, -half, low}, Mud); }
	s.Quad({0, -half, low}, {-deep, -half, low}, {-deep, -half, top(-half)}, {0, -half, top(-half)}, Mud.Times(.92));
	s.Quad({-deep, half, low}, {0, half, low}, {0, half, top(half)}, {-deep, half, top(half)}, Mud.Times(.92));
	for (int i = 0; i < N; i++) {
		const double a = -half + 2 * half * i / N, b = -half + 2 * half * (i + 1) / N;
		front(a, b, top(a), top(b), H, H);
		s.Quad({-deep, a, top(a)}, {-deep, b, top(b)}, {0, b, top(b)}, {0, a, top(a)}, Mud.Times(.85));
	}
}

/** Pointed round arch. */
auto Arch(double half, double spring, double rise) { return [=](double y) { const double u = std::min(1.0, std::abs(y) / half); return spring + rise * std::pow(1 - u * u, .55) * (1 - .06 * u); }; }

/** Plastered by hand: a bit uneven, but straight at its edges. */
void Blank(Shape &s)
{
	constexpr int N = 6, M = 5;
	auto at = [](int i, int k) { const double u = static_cast<double>(i) / N, v = static_cast<double>(k) / M; return V3{.035 * std::sin(Pi * u) * std::sin(Pi * v) * std::sin(i * 2.7 + k * 1.9), (u - .5) * ADOBE_BAY, v * ADOBE_FLOOR}; };
	auto way = [&](int i, int k) { if (i == 0 || k == 0 || i == N || k == M) return V3{1, 0, 0}; return Norm(Cross(at(i + 1, k) - at(i - 1, k), at(i, k + 1) - at(i, k - 1))); };
	for (int i = 0; i < N; i++) for (int k = 0; k < M; k++) s.Quad({at(i, k), at(i + 1, k), at(i + 1, k + 1), at(i, k + 1)}, {way(i, k), way(i + 1, k), way(i + 1, k + 1), way(i, k + 1)}, Mud);
}

/** Beams of the floor above stick out of the wall. */
void Beams(Shape &s, double z) { Random r(2301); for (int i = 0; i < 4; i++) { const double y = -1.12 + i * .75 + r.Around(.03); s.Bar({-.1, y, z + r.Around(.01)}, {.28 + r.Around(.05), y, z + r.Around(.01)}, .06, .055, 9, Vary(Beam, r, .15)); } }

void Window(Shape &s)
{
	constexpr double HALF = .42, LOW = 1.05;
	const auto top = Arch(HALF, 1.85, .42);
	Wall(s, HALF, LOW, top, .3);
	s.Quad({-.28, -HALF, LOW}, {-.28, HALF, LOW}, {-.28, HALF, 2.3}, {-.28, -HALF, 2.3}, Glass);
	/* Shutters stand open, and a lattice in the round part. */
	for (double k : {-1.0, 1.0}) { const Placed placed(s, s.at.Moved({.0, k * (HALF + .02), 0}).Turned(k * -.25)); s.Box({.01, k > 0 ? .0 : -.40, LOW - .02}, {.045, k > 0 ? .40 : .0, 1.88}, TintedWood, .008); for (double z : {LOW + .06, 1.42}) s.Box({.045, k > 0 ? .05 : -.35, z}, {.06, k > 0 ? .35 : -.05, z + .34}, TintedWood.Times(.85), .008); }
	s.Box({-.22, -HALF, 1.83}, {-.14, HALF, 1.89}, TintedWood, .008);
	s.Box({-.20, -.025, LOW}, {-.15, .025, 2.22}, TintedWood, .006);
	s.Box({-.05, -HALF - .10, LOW - .09}, {.10, HALF + .10, LOW - .005}, Mud.Times(1.06), .025);
	Beams(s, 2.80);
}

/** A bay of carved wood that lets the wind through. */
void Screen(Shape &s)
{
	Blank(s);
	constexpr double D = .62, W = .85, LOW = .75, HIGH = 2.45;
	s.Box({-.05, -W + .06, LOW + .06}, {D - .08, W - .06, HIGH - .04}, Made(Surface::Plain, 0x3A2A20, .95), 0);
	for (double z : {LOW, LOW + .58, HIGH - .06}) s.Box({-.05, -W, z}, {D, W, z + .07}, Carved, .012);
	for (double y : {-W + .035, 0.0, W - .035}) s.Box({D - .07, y - .035, LOW}, {D - .005, y + .035, HIGH}, Carved, .01);
	auto lattice = [&](auto at, double wide, double z0, double z1) { // Bars that cross each other.
		const int n = static_cast<int>(wide / .13), m = static_cast<int>((z1 - z0) / .13);
		for (int i = 1; i < n; i++) { const double u = wide * i / n; s.Bar(at(u, z0), at(u, z1), .011, .011, 4, Carved.Times(.9), false); }
		for (int i = 1; i < m; i++) { const double z = z0 + (z1 - z0) * i / m; s.Bar(at(0, z), at(wide, z), .011, .011, 4, Carved.Times(.9), false); }
	};
	lattice([&](double u, double z) { return V3{D - .035, -W + u, z}; }, 2 * W, LOW + .64, HIGH - .06);
	for (double k : {-1.0, 1.0}) lattice([&](double u, double z) { return V3{D - u, k * (W - .035), z}; }, D, LOW + .64, HIGH - .06);
	for (int i = 0; i < 4; i++) s.Box({D - .035, -W + .10 + i * .40, LOW + .13}, {D - .005, -W + .42 + i * .40, LOW + .52}, Carved.Times(.8), .015);
	for (double k : {-1.0, 1.0}) s.Box({.05, k * (W - .02) - .015, LOW + .07}, {D - .06, k * (W - .02) + .015, LOW + .58}, Carved.Times(.8), .006);
	s.Beam({-.05, 0, HIGH + .22}, {D + .16, 0, HIGH + .03}, {0, 1, 0}, 2 * W + .28, .05, Carved, .012);
	for (double y : {-W + .12, 0.0, W - .12}) s.Beam({.0, y, LOW - .42}, {D - .06, y, LOW}, {0, 1, 0}, .09, .09, Beam, .015);
}

void Door(Shape &s)
{
	constexpr double HALF = .68;
	const auto top = Arch(HALF, 1.95, .55);
	Wall(s, HALF, 0, top, .36);
	/* A frame of coloured tiles. */
	Random r(2309);
	constexpr uint32_t TILES[] = {0x2F7F9A, 0xF4EBD6, 0xE0A63A};
	for (double k : {-1.0, 1.0}) for (int i = 0; i < 13; i++) s.Box({0, k * (HALF + .11) - .075, .02 + i * .155}, {.02, k * (HALF + .11) + .075, .165 + i * .155}, Vary(Made(Surface::Tile, TILES[i % 3], .35), r, .1), .006);
	for (int i = 0; i < 11; i++) { const double a = Pi * (i + .5) / 11, y = (HALF + .11) * std::cos(a), z = 2.05 + .66 * std::sin(a); const Placed placed(s, s.at.Moved({0, y, z}).Rolled(a)); s.Box({0, -.075, -.085}, {.02, .075, .085}, Vary(Made(Surface::Tile, TILES[i % 3], .35), r, .1), .006); }
	for (double k : {-1.0, 1.0}) {
		for (int i = 0; i < 3; i++) { const double a = k * (.012 + i * .222), b = k * (.225 + i * .222); s.Box({-.33, std::min(a, b), 0}, {-.28, std::max(a, b), 2.5 - i * .14}, Vary(Carved, r, .06), .006); }
		for (double z : {.35, 1.0, 1.65}) for (int i = 0; i < 4; i++) s.Blob({-.275, k * (.10 + i * .16), z}, {.02, .025, .025}, 8, Brass);
		s.Lathe({-.26, k * .10, 1.22}, {{.045, -.01}, {.055, 0}, {.045, .01}}, 12, Brass);
	}
	s.Box({-.34, -HALF - .1, -.4}, {.36, HALF + .1, .05}, Limestone, .02);
}

/** Large doors for carts, in a wall 3 m wide. */
void Gate(Shape &s)
{
	constexpr double HALF = 1.18;
	const auto top = Arch(HALF, 1.95, .85);
	Wall(s, HALF, 0, top, .36);
	Random r(2317);
	for (double k : {-1.0, 1.0}) {
		for (int i = 0; i < 6; i++) { const double a = k * (.012 + i * .194), b = k * (.200 + i * .194); s.Box({-.33, std::min(a, b), 0}, {-.28, std::max(a, b), top(std::abs(b)) + .03}, Vary(TintedWood, r, .07), .006); }
		for (double z : {.35, 1.15, 1.95}) s.Box({-.29, std::min(k * .03, k * 1.16), z - .07}, {-.245, std::max(k * .03, k * 1.16), z + .07}, TintedWood.Times(.82), .008);
		for (double z : {.35, 1.95}) for (int i = 0; i < 5; i++) s.Blob({-.24, k * (.14 + i * .22), z}, {.02, .025, .025}, 8, Iron);
		s.Lathe({.05, k * (HALF + .05), 0}, {{.17, 0}, {.15, .4}, {.08, .62}, {0, .66}}, 12, Limestone);
	}
	s.Box({-.34, -HALF - .05, -.4}, {.12, HALF + .05, .04}, Limestone, .02);
	Beams(s, 2.95);
}

/** Round roof along y, 4 m wide and 4 m long. */
void Vault(Shape &s)
{
	constexpr int N = 20;
	constexpr double W = 2.0, H = 1.55;
	auto at = [&](double t, double q) { return V3{(W + q) * std::cos(t), 0, (H + q) * std::sin(t)}; };
	auto way = [&](double t) { return Norm(V3{H * std::cos(t), 0, W * std::sin(t)}); };
	for (int i = 0; i < N; i++) {
		const double a = Pi * i / N, b = Pi * (i + 1) / N;
		const V3 l{0, -2, 0}, h{0, 2, 0};
		s.Quad({at(b, 0) + l, at(a, 0) + l, at(a, 0) + h, at(b, 0) + h}, {way(b), way(a), way(a), way(b)}, Mud.Times(1.03));
	}
}

/** What closes a vault, looking along x. y = -2 to 2, and a small round window of stone lattice. */
void VaultEnd(Shape &s)
{
	constexpr int N = 20;
	constexpr double W = 2.0, H = 1.55;
	auto on = [&](double t, double q) { return V3{0, (W + q) * std::cos(t), (H + q) * std::sin(t)}; };
	const V3 mid{0, 0, .70}, in{-.2, 0, 0};
	auto hole = [&](double t) { return mid + V3{0, .36 * std::cos(t), .36 * std::sin(t)}; };
	for (int i = 0; i < N * 2; i++) { // The wall between the round window and the edge.
		const double a = Pi * i / N, b = Pi * (i + 1) / N;
		auto edge = [&](double t) { return t <= Pi ? on(t, 0) : V3{0, W * std::cos(t), 0}; };
		s.Quad(hole(a), edge(a), edge(b), hole(b), Mud);
		s.Quad(hole(b), hole(b) + in, hole(a) + in, hole(a), Mud.Times(.85));
	}
	s.Quad({-.19, -.4, .3}, {-.19, .4, .3}, {-.19, .4, 1.1}, {-.19, -.4, 1.1}, Made(Surface::Plain, 0x2E2620, .95));
	for (int i = 0; i < 4; i++) { const double t = Pi * i / 4 + .2; s.Bar(mid + V3{-.08, .36 * std::cos(t), .36 * std::sin(t)}, mid - V3{.08, .36 * std::cos(t), .36 * std::sin(t)}, .03, .03, 6, Mud.Times(1.05), false); }
	/* A raised edge. */
	std::vector<V3> bow; for (int i = 0; i <= N; i++) bow.push_back(on(Pi * i / N, .02) + V3{-.04, 0, .02}); s.Tube(bow, .12, .12, 8, Mud.Times(1.05));
}

/** An open shop front with goods in sacks and bowls. */
void Shop(Shape &s)
{
	constexpr double HALF = 1.15;
	const auto top = Arch(HALF, 1.75, .75);
	Wall(s, HALF, .55, top, .35);
	Random r(2311);
	s.Quad({-1.3, -HALF - .1, .5}, {-1.3, HALF + .1, .5}, {-1.3, HALF + .1, 2.7}, {-1.3, -HALF - .1, 2.7}, Made(Surface::Plaster, 0xD9B07A, .95));
	const Paint side = Made(Surface::Plaster, 0xC99F6C, .95);
	s.Quad({-.35, -HALF, .5}, {-1.3, -HALF, .5}, {-1.3, -HALF, 2.7}, {-.35, -HALF, 2.7}, side);
	s.Quad({-1.3, HALF, .5}, {-.35, HALF, .5}, {-.35, HALF, 2.7}, {-1.3, HALF, 2.7}, side);
	s.Quad({-1.3, -HALF, 2.6}, {-1.3, HALF, 2.6}, {-.35, HALF, 2.6}, {-.35, -HALF, 2.6}, side);
	s.Quad({-.35, -HALF, 1.7}, {-.35, -HALF, 2.7}, {-.35, HALF, 2.7}, {-.35, HALF, 1.7}, side);
	s.Box({-1.3, -HALF, .45}, {.16, HALF, .60}, TintedWood, .015);
	for (double z : {1.35, 1.85}) s.Box({-1.28, -HALF + .02, z}, {-1.0, HALF - .02, z + .04}, Beam, .006);
	constexpr uint32_t GOODS[] = {0xE0A63A, 0xC9442E, 0x7A8F3A, 0xD8792E, 0xF0E0C0, 0x8A4A2C};
	for (int row = 0; row < 2; row++) for (int i = 0; i < 6; i++) { const V3 at{-.08 - row * .42, -.95 + i * .38, .60}; s.Lathe(at, {{0, 0}, {.14, 0}, {.17, .16}, {.15, .17}, {.0, .15}}, 14, Made(Surface::Cloth, 0xD9C39A, .95)); s.Blob(at + V3{0, 0, .15}, {.14, .14, .10}, 12, Vary(Made(Surface::Plain, GOODS[(i + row * 2) % 6], .85), r, .1)); }
	for (double z : {1.39, 1.89}) for (int i = 0; i < 8; i++) s.Lathe({-1.14, -.98 + i * .28, z}, {{0, 0}, {.05, 0}, {.09, .08}, {.07, .2}, {.04, .24}, {.05, .27}, {0, .27}}, 12, Vary(Made(Surface::Metal, i % 3 ? 0xC98A3C : 0x8A9AA0, .35), r, .15));
	for (int i = 0; i < 3; i++) { const V3 at{-.5, -.7 + i * .7, 2.36 - (i == 1 ? 0 : .22)}; s.Bar(at, at + V3{0, 0, .4}, .005, .005, 4, Iron, false); s.Lathe(at - V3{0, 0, .16}, {{0, 0}, {.05, .02}, {.09, .09}, {.05, .15}, {0, .17}}, 10, Light); }
}

/** Soft corner between two walls, at the height of a floor. Its outside edge would be at the origin. */
void Corner(Shape &s, double low, double high)
{
	constexpr int N = 12;
	constexpr double Q = ADOBE_ROUND;
	for (int i = 0; i < N; i++) {
		const double a = Pi / 2 * i / N, b = Pi / 2 * (i + 1) / N;
		const V3 na{std::cos(a), std::sin(a), 0}, nb{std::cos(b), std::sin(b), 0}, c{-Q, -Q, 0}, up{0, 0, high}, down{0, 0, low};
		s.Quad({c + na * Q + down, c + nb * Q + down, c + nb * Q + up, c + na * Q + up}, {na, nb, nb, na}, Mud);
	}
}

/** What stands on the edge of the roof: a low wall with a round top. */
void Top(Shape &s)
{
	constexpr double W = ADOBE_BAY / 2, H = .55, T = .30;
	constexpr int N = 10;
	s.Quad({0, -W, 0}, {0, W, 0}, {0, W, H}, {0, -W, H}, Mud);
	s.Quad({-T, W, 0}, {-T, -W, 0}, {-T, -W, H}, {-T, W, H}, Mud);
	for (int i = 0; i < N; i++) { const double a = Pi * i / N, b = Pi * (i + 1) / N; const V3 na{std::cos(a), 0, std::sin(a)}, nb{std::cos(b), 0, std::sin(b)}, c{-T / 2, 0, H}, l{0, -W, 0}, r{0, W, 0}; s.Quad({c + na * (T / 2) + l, c + na * (T / 2) + r, c + nb * (T / 2) + r, c + nb * (T / 2) + l}, {na, na, nb, nb}, Mud); }
}

/** 4 x 4 m of flat roof. */
void Roof(Shape &s) { s.Box({-2, -2, -.12}, {2, 2, .05}, Mud.Times(.9), .01); }

/** 3 m wide. */
void Dome(Shape &s)
{
	s.Lathe({0, 0, -.1}, {{1.62, 0}, {1.62, .55}, {1.55, .62}, {1.44, .64}, {1.42, .95}, {1.32, 1.35}, {1.10, 1.72}, {.78, 2.0}, {.38, 2.17}, {0, 2.22}}, 32, Made(Surface::Plaster, 0xFFFFFF, .85, true));
	s.Lathe({0, 0, 2.08}, {{.10, 0}, {.05, .08}, {.09, .18}, {.04, .27}, {.02, .5}, {0, .52}}, 12, Brass);
	for (int i = 0; i < 8; i++) { const Placed placed(s, s.at.Turned(i * Pi / 4 + Pi / 8).Moved({1.622, 0, 0})); s.Box({-.02, -.10, .10}, {.004, .10, .40}, Glass, .02); }
}

/** Small pillar where two parapets meet. The corner of the house is at the origin. */
void Post(Shape &s)
{
	const Placed placed(s, s.at.Moved({-.25, -.25, 0}));
	s.Box({-.29, -.29, 0}, {.29, .29, .72}, Mud, .08);
	s.Lathe({0, 0, .70}, {{.24, 0}, {.20, .10}, {.10, .19}, {0, .22}}, 14, Mud);
}

void Cloth(Shape &s)
{
	const Paint cloth = Made(Surface::Cloth, 0xFFFFFF, .85, true), pale = Made(Surface::Cloth, 0xF6E9CE, .9);
	constexpr int N = 8, M = 5;
	auto at = [](int i, int k) { const double t = static_cast<double>(k) / M, y = -1.35 + 2.7 * i / N; return V3{.02 + 1.6 * t, y, .30 - .45 * t - .12 * std::sin(Pi * t) - .03 * std::cos(y * 4) * t}; };
	for (int i = 0; i < N; i++) for (int k = 0; k < M; k++) { const Paint &p = i % 2 ? pale : cloth; s.Quad(at(i, k), at(i, k + 1), at(i + 1, k + 1), at(i + 1, k), p); const V3 d{0, 0, -.015}; s.Quad(at(i + 1, k) + d, at(i + 1, k + 1) + d, at(i, k + 1) + d, at(i, k) + d, p.Times(.7)); }
	for (int i : {0, N}) { const V3 top = at(i, M); s.Bar({top.x, top.y, -2.9}, top + V3{0, 0, .06}, .03, .025, 7, Pine); }
	s.Bar({.03, -1.4, .30}, {.03, 1.4, .30}, .025, .025, 7, Pine);
}

/* ---- Houses of the rainforest. ---- */

const Paint Boarding = Made(Surface::Wood, 0xFFFFFF, .75, true), Trim = Made(Surface::Wood, 0xF3EDDD, .7), Dark = Made(Surface::Plain, 0x2A2420, .95), Deck = Made(Surface::Wood, 0xA98B68, .85);

/** Boards that lie over each other, from y0 to y1 and z0 to z1. */
void Weathered(Shape &s, double y0, double y1, double z0, double z1, Random &r)
{
	if (y1 - y0 < .01) return;
	const int rows = std::max(1, static_cast<int>(std::lround((z1 - z0) / .19)));
	const double high = (z1 - z0) / rows;
	for (int i = 0; i < rows; i++) {
		const double a = z0 + i * high, b = a + high;
		const Paint p = Vary(Boarding, r, .07);
		s.Quad({.035, y0, a}, {.035, y1, a}, {.008, y1, b}, {.008, y0, b}, p);
		s.Quad({0, y0, a}, {0, y1, a}, {.035, y1, a}, {.035, y0, a}, p.Times(.6));
	}
}
/** The wall around an opening, with what closes it at the back. */
void HutWall(Shape &s, double half, double low, double high, Random &r, double deep = .16)
{
	constexpr double W = HUT_BAY / 2, H = HUT_FLOOR;
	if (half <= 0) Weathered(s, -W, W, .10, H - .12, r);
	else {
		Weathered(s, -W, -half, .10, H - .12, r); Weathered(s, half, W, .10, H - .12, r);
		if (low > .12) Weathered(s, -half, half, .10, low, r);
		Weathered(s, -half, half, high, H - .12, r);
		s.Quad({-deep, -half, low}, {-deep, half, low}, {-deep, half, high}, {-deep, -half, high}, Dark);
		s.Quad({.01, -half, low}, {-deep, -half, low}, {-deep, -half, high}, {.01, -half, high}, Boarding.Times(.5));
		s.Quad({-deep, half, low}, {.01, half, low}, {.01, half, high}, {-deep, half, high}, Boarding.Times(.5));
		for (double k : {-1.0, 1.0}) s.Box({-.02, std::min(k * half, k * (half + .09)), low - .02}, {.055, std::max(k * half, k * (half + .09)), high + .02}, Trim, .008);
		s.Box({-.02, -half - .13, high}, {.075, half + .13, high + .10}, Trim, .01);
		if (low > .12) s.Box({-.04, -half - .12, low - .08}, {.10, half + .12, low}, Trim, .01);
	}
	s.Box({-.06, -W, -.06}, {.05, W, .12}, Trim, .008);
	s.Box({-.06, -W, H - .13}, {.05, W, H + .0}, Trim, .008);
	s.Quad({-.02, W, 0}, {-.02, -W, 0}, {-.02, -W, H}, {-.02, W, H}, Boarding.Times(.6));
}
/** A shutter of slats, from its hinge at the origin to +y. */
void Slats(Shape &s, double wide, double high, const Paint &p)
{
	for (double y : {0.0, wide - .05}) s.Box({0, y, 0}, {.035, y + .05, high}, p, .005);
	for (double z : {0.0, high / 2 - .025, high - .05}) s.Box({0, .04, z}, {.034, wide - .04, z + .05}, p);
	for (double z = .07; z < high - .07; z += .062) s.Quad({.032, .05, z}, {.032, wide - .05, z}, {.004, wide - .05, z + .058}, {.004, .05, z + .058}, p.Times(.93));
}

void HutWindow(Shape &s)
{
	Random r(2351);
	constexpr double HALF = .46, LOW = .85, HIGH = 2.05;
	HutWall(s, HALF, LOW, HIGH, r);
	s.Quad({-.07, -HALF, LOW}, {-.07, HALF, LOW}, {-.07, HALF, HIGH}, {-.07, -HALF, HIGH}, Glass);
	s.Box({-.07, -.02, LOW}, {-.03, .02, HIGH}, Trim); for (double z : {LOW + .4, LOW + .8}) s.Box({-.07, -HALF, z - .015}, {-.035, HALF, z + .015}, Trim);
	/* The shutters stand open. */
	const Paint shutter = Boarding.Times(.55);
	for (double k : {-1.0, 1.0}) { const Placed placed(s, s.at.Moved({.06, k * (HALF + .10), LOW - .01}).Turned(k > 0 ? -.22 : Pi + .22)); if (k < 0) { const Placed flip(s, s.at.Moved({-.035, 0, 0})); Slats(s, .48, HIGH - LOW, shutter); } else Slats(s, .48, HIGH - LOW, shutter); }
}

void HutDoor(Shape &s)
{
	Random r(2357);
	constexpr double HALF = .56, HIGH = 2.12;
	HutWall(s, HALF, .02, HIGH, r);
	const Paint door = Boarding.Times(.5);
	for (double k : {-1.0, 1.0}) { const Placed placed(s, s.at.Moved({-.06, k > 0 ? .005 : -.545, .04})); s.Box({0, 0, 0}, {.03, .54, .95}, door, .006); s.Box({.028, .09, .14}, {.042, .45, .82}, door.Times(.85), .01); const Placed up(s, s.at.Moved({0, 0, .97})); Slats(s, .54, HIGH - 1.04, door); }
	s.Blob({-.005, .07, 1.02}, {.03, .03, .03}, 8, Brass);
	/* Fretwork lets the air in above it. */
	for (int i = 0; i < 9; i++) { const double y = -.48 + i * .12; s.Bar({.03, y, 2.27}, {.03, y, 2.52}, .014, .014, 5, Trim, false); s.Blob({.03, y, 2.40}, {.012, .036, .036}, 8, Trim); }
	s.Box({.0, -.60, 2.52}, {.06, .60, 2.57}, Trim, .006);
}

void HutShop(Shape &s)
{
	Random r(2371);
	constexpr double HALF = .98, LOW = .92, HIGH = 2.10;
	HutWall(s, HALF, LOW, HIGH, r, .7);
	s.Quad({-.7, HALF, HIGH}, {-.7, -HALF, HIGH}, {0, -HALF, HIGH}, {0, HALF, HIGH}, Boarding.Times(.4));
	s.Box({-.7, -HALF, LOW - .06}, {.26, HALF + .0, LOW}, Deck, .012);
	/* The hatch is held up by two sticks. */
	{ const Placed placed(s, s.at.Moved({.06, 0, HIGH + .05}).Tipped(-1.15)); for (int i = 0; i < 8; i++) s.Box({0, -HALF + i * .245, -1.05}, {.03, -HALF + .235 + i * .245, 0}, Vary(Boarding.Times(.85), r, .06), .004); }
	for (double k : {-1.0, 1.0}) s.Bar({.05, k * .9, LOW + .25}, {.92, k * .9, HIGH - .36}, .014, .014, 5, Deck, false);
	/* Fruit in crates. */
	constexpr uint32_t FRUIT[] = {0xE8B32E, 0xE07A2E, 0x8DB23C, 0xC8402E, 0xF0D25A};
	for (int i = 0; i < 4; i++) {
		const double y = -.72 + i * .48;
		s.Box({-.18, y - .20, LOW}, {.20, y + .20, LOW + .12}, Pine, .008);
		for (int n = 0; n < 16; n++) s.Blob({-.13 + (n % 4) * .092 + r.Around(.01), y - .14 + (n / 4) * .093 + r.Around(.01), LOW + .14 + r.Unit() * .03}, {.047, .047, .045}, 7, Vary(Made(Surface::Plain, FRUIT[(i * 3) % 5], .6), r, .15));
	}
	for (int i = 0; i < 9; i++) s.Lathe({-.55, -.8 + i * .2, LOW}, {{.05, 0}, {.055, .16}, {.025, .22}, {.025, .28}, {0, .28}}, 9, Vary(Made(Surface::Glass, i % 2 ? 0x6C8F4A : 0xB8742E, .3), r, .2));
	s.Bar({-.1, .3, HIGH}, {-.1, .3, HIGH - .18}, .006, .006, 4, Iron, false);
	for (int i = 0; i < 14; i++) { const double a = i * 2.4, z = HIGH - .2 - i * .014; s.Bar({-.1 + .04 * std::cos(a), .3 + .04 * std::sin(a), z}, {-.1 + .10 * std::cos(a), .3 + .10 * std::sin(a), z + .10}, .018, .012, 6, Vary(Made(Surface::Plain, 0xE9C738, .6), r, .1), true); } // Bananas.
}

/** One bay of the veranda. x = 0 is the wall. The posts come from the builder. */
void HutDeck(Shape &s, bool open)
{
	Random r(open ? 2377 : 2381);
	constexpr double W = HUT_BAY / 2, D = HUT_DEEP;
	for (int i = 0; i < 11; i++) s.Box({.02 + i * .154, -W, -.05}, {.165 + i * .154, W, .025}, Vary(Deck, r, .09), .006);
	s.Box({D - .14, -W, -.20}, {D - .04, W, -.05}, Trim, .008);
	for (double y : {-W + .3, W - .3}) s.Box({0, y - .04, -.18}, {D - .1, y + .04, -.05}, Deck.Times(.7));
	if (!open) {
		for (double z : {.12, .84}) s.Box({D - .13, -W, z}, {D - .07, W, z + .055}, Trim, .008);
		for (int i = 0; i < 9; i++) { const double y = -W + .133 + i * .267; s.Beam({D - .10, y - .11, .17}, {D - .10, y + .11, .84}, {1, 0, 0}, .022, .022, Trim); s.Beam({D - .10, y + .11, .17}, {D - .10, y - .11, .84}, {1, 0, 0}, .022, .022, Trim); }
	}
	/* Cut boards hang below the edge above it. */
	s.Box({D - .13, -W, HUT_FLOOR - .22}, {D - .07, W, HUT_FLOOR - .06}, Trim, .008);
	for (int i = 0; i < 12; i++) { const double y = -W + .1 + i * .2; s.Lathe({D - .10, y, HUT_FLOOR - .34}, {{0, 0}, {.03, .03}, {.05, .08}, {.02, .13}}, 6, Trim); }
	for (double k : {-1.0, 1.0}) s.Beam({D - .10, k * W, HUT_FLOOR - .62}, {D - .10, k * (W - .40), HUT_FLOOR - .20}, {1, 0, 0}, .05, .05, Trim, .008);
	s.Quad({D, -W, HUT_FLOOR - .06}, {0, -W, HUT_FLOOR - .06}, {0, W, HUT_FLOOR - .06}, {D, W, HUT_FLOOR - .06}, Trim.Times(.8));
}

/** Four sides of a roof over 8 x 8 m, with the ridge along y. `side(half eave, half ridge, frame, length up the slope)`: y along the eave, z up the slope and x out. */
template <class F> void Hipped(Shape &s, double high, double ridge, F side)
{
	for (int i = 0; i < 4; i++) {
		const bool end = i % 2 != 0; // The short sides are triangles.
		const double in = end ? 4 - ridge : 4, up = std::hypot(in, high);
		const Placed turned(s, s.at.Turned(i * Pi / 2));
		const V3 z = Norm(V3{-in, 0, high}), y{0, 1, 0};
		const Frame f{{4, 0, 0}, Cross(y, z), y, z};
		const Placed placed(s, Frame{s.at.At(f.o), s.at.Way(f.x), s.at.Way(f.y), s.at.Way(f.z)});
		side(4.0, end ? 0.0 : ridge, up);
	}
}

void PalmRoof(Shape &s)
{
	Random r(2389);
	constexpr double HIGH = 3.0, RIDGE = 1.7;
	const Paint body = Made(Surface::Cloth, 0x9C7F50, .95, true), below = Made(Surface::Cloth, 0x6F5A3A, .95, true), straw = Made(Surface::Leaf, 0xCBAC70, .95, true), old = Made(Surface::Leaf, 0xA88A56, .95, true), fresh = Made(Surface::Leaf, 0xDEC68A, .95, true);
	Hipped(s, HIGH, RIDGE, [&](double low, double top, double up) {
		constexpr int ROWS = 7;
		auto half = [&](double z) { return low + (top - low) * std::clamp(z / up, 0.0, 1.0); };
		for (int row = 0; row < ROWS; row++) {
			const double z0 = up * row / ROWS - .10, z1 = up * (row + 1) / ROWS, a = half(z0) + .05, b = half(z1) + .02;
			s.Quad({.17, -a, z0}, {.17, a, z0}, {.04, b, z1}, {.04, -b, z1}, Vary(body, r, .06));
			s.Quad({0, -a, z0}, {0, a, z0}, {.17, a, z0}, {.17, -a, z0}, below);
			/* Loose leaves hang over each edge. */
			for (double y = -a; y < a; y += .075) for (int n = 0; n < 3; n++) {
				const double at = y + r.Around(.04), z = z0 + r.In(.10, .66);
				if (std::abs(at) > half(z) - .02) continue;
				Leaf(s, {.17 - (z - z0) * .12 + .012, at, z}, {.10 + r.Around(.06), r.Around(.22), -1}, {1, 0, 0}, r.In(.26, .48), r.In(.035, .06), Vary(r.Chance(.25) ? fresh : r.Chance(.35) ? old : straw, r, .12));
			}
		}
	});
	/* A thick ridge, tied with sticks, and rolls along the corners. */
	const V3 a{0, -RIDGE - .15, HIGH + .10}, b{0, RIDGE + .15, HIGH + .10};
	s.Bar(a, b, .20, .20, 10, body.Times(.9), true);
	for (int i = 0; i < 6; i++) { const double y = -1.5 + i * .6; for (double k : {-1.0, 1.0}) s.Bar({-k * .12, y - .1, HIGH + .40}, {k * .42, y + .1, HIGH - .12}, .025, .02, 6, below, true); }
	for (double x : {-1.0, 1.0}) for (double y : {-1.0, 1.0}) s.Bar({x * 4.02, y * 4.02, .03}, {0, y * RIDGE, HIGH + .06}, .12, .13, 8, body.Times(.92), true);
	s.Quad({-3.98, 3.98, -.02}, {3.98, 3.98, -.02}, {3.98, -3.98, -.02}, {-3.98, -3.98, -.02}, below.Times(.8));
}

void TinRoof(Shape &s)
{
	Random r(2393);
	constexpr double HIGH = 2.6, RIDGE = 1.8, WAVE = .16;
	const Paint tin = Made(Surface::Metal, 0xFFFFFF, .5, true), rim = Trim;
	Hipped(s, HIGH, RIDGE, [&](double low, double top, double up) {
		auto reach = [&](double y) { return up * std::clamp((low - std::abs(y)) / (low - top), 0.0, 1.0); };
		const int n = static_cast<int>(std::lround(2 * low / (WAVE / 2)));
		for (int i = 0; i < n; i++) {
			const double y0 = -low + i * WAVE / 2, y1 = y0 + WAVE / 2, x0 = i % 2 ? .055 : .02, x1 = i % 2 ? .02 : .055;
			/* Each sheet is .8 m wide, and some are newer or have rust. */
			Random own(static_cast<uint64_t>(i / 10 + 77 + static_cast<int>(top * 100)));
			const double old = own.Unit();
			Paint p = tin.Times(own.In(.86, 1.08)); if (old < .22) p.rgb = {p.rgb.x * .86, p.rgb.y * .62, p.rgb.z * .48};
			const double z0 = reach(y0), z1 = reach(y1);
			if (std::max(z0, z1) <= .01) continue;
			s.Quad({x0, y0, -.12}, {x1, y1, -.12}, {x1, y1, z1}, {x0, y0, z0}, p);
		}
		for (double z = up / 3; z < up - .2; z += up / 3) { const double h = low + (top - low) * z / up; s.Box({.02, -h + .1, z - .012}, {.062, h - .1, z + .012}, tin.Times(.7)); }
		s.Box({-.06, -low, -.20}, {.0, low, -.02}, rim, .008);
	});
	s.Bar({0, -RIDGE, HIGH + .05}, {0, RIDGE, HIGH + .05}, .09, .09, 8, tin.Times(.85), true);
	for (double x : {-1.0, 1.0}) for (double y : {-1.0, 1.0}) s.Bar({x * 4, y * 4, .02}, {0, y * RIDGE, HIGH + .05}, .06, .07, 7, tin.Times(.85), true);
	s.Quad({-3.98, 3.98, -.08}, {3.98, 3.98, -.08}, {3.98, -3.98, -.08}, {-3.98, -3.98, -.08}, Trim.Times(.75));
}

} // namespace

void MakeAdobe(Shape &s, int index)
{
	switch (index) {
		case piece::HUT_BLANK: { Random r(2347); HutWall(s, 0, 0, 0, r); break; }
		case piece::HUT_WINDOW: HutWindow(s); break;
		case piece::HUT_DOOR: HutDoor(s); break;
		case piece::HUT_SHOP: HutShop(s); break;
		case piece::HUT_POST: s.Box({-.075, -.075, 0}, {.075, .075, 1}, Made(Surface::Wood, 0xFFFFFF, .75, true), .012); break;
		case piece::HUT_DECK: HutDeck(s, false); break;
		case piece::HUT_DECK_OPEN: HutDeck(s, true); break;
		case piece::HUT_STEPS:
			for (int i = 0; i < 3; i++) s.Box({.02 + i * .27, -.55, -.21 - i * .19}, {.31 + i * .27, .55, -.15 - i * .19}, Made(Surface::Wood, 0xE8DCC8, .85, true), .008);
			for (double k : {-1.0, 1.0}) s.Beam({-.02, k * .56, -.14}, {.98, k * .56, -.86}, {0, 1, 0}, .05, .16, Made(Surface::Wood, 0xC4B49C, .85, true), .008);
			break;
		case piece::HUT_THATCH: PalmRoof(s); break;
		case piece::HUT_TIN: TinRoof(s); break;
		case piece::ADOBE_BLANK: Blank(s); break;
		case piece::ADOBE_WINDOW: Window(s); break;
		case piece::ADOBE_SCREEN: Screen(s); break;
		case piece::ADOBE_DOOR: Door(s); break;
		case piece::ADOBE_SHOP: Shop(s); break;
		case piece::ADOBE_GATE: Gate(s); break;
		case piece::VAULT: Vault(s); break;
		case piece::VAULT_END: VaultEnd(s); break;
		case piece::ADOBE_CORNER: Corner(s, 0, ADOBE_FLOOR); break;
		case piece::ADOBE_FOOT: s.Box({-.3, -ADOBE_BAY / 2, -2}, {.05, ADOBE_BAY / 2, .16}, Mud.Times(.82), .02); break;
		case piece::ADOBE_TOP: Top(s); break;
		case piece::ADOBE_ROOF: Roof(s); break;
		case piece::ADOBE_DOME: Dome(s); break;
		case piece::ADOBE_POST: Post(s); break;
		case piece::SHADE_CLOTH: Cloth(s); break;
		default: break;
	}
}

} // namespace rv::art
