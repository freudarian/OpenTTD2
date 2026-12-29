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

} // namespace

void MakeAdobe(Shape &s, int index)
{
	switch (index) {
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
