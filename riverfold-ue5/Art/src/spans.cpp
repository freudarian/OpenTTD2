// Riverfold: models of larger bridges, tunnels and overhead wires.
#include "kit.h"
#include "rvart/line.h"

namespace rv::art {

namespace {

using namespace colour;

const Paint Steel = Made(Surface::Metal, 0xFFFFFF, .5, true), Black = Made(Surface::Metal, 0x3A3D42, .5), Concrete = Made(Surface::Stone, 0xFFFFFF, .85, true), Glass_ = Made(Surface::Glass, 0x9FC4CF, .08), Whites = Made(Surface::Metal, 0xF3F1EA, .4), Porcelain = Made(Surface::Tile, 0x8A4B32, .25);

/* ---- Steel. ---- */

void Truss(Shape &s)
{
	/* 5 m of the side of a bridge that the traffic goes through, up to 7.5 m. x = 0 is its outside. Slanting bars cross twice. */
	constexpr double LOW = -1.35, HIGH = 7.45;
	for (double z : {LOW, HIGH}) {
		s.Box({-.34, -2.5, z - .22}, {-.02, 2.5, z + .22}, Steel, .012);
		for (double e : {-.21, .21}) s.Box({-.42, -2.5, z + e - .03}, {.04, 2.5, z + e + .03}, Steel, .008);
	}
	s.Box({-.30, -2.62, LOW + .1}, {-.06, -2.38, HIGH - .1}, Steel, .012);
	s.Box({-.28, -.09, LOW + .1}, {-.08, .09, HIGH - .1}, Steel, .010);
	const double mid = (LOW + HIGH) / 2;
	for (int half = 0; half < 2; half++) {
		const double z0 = half == 0 ? LOW : mid, z1 = half == 0 ? mid : HIGH;
		for (double k : {-1.0, 1.0}) s.Beam({-.18 + k * .055, -2.45 * k, z0 + .1}, {-.18 + k * .055, 2.45 * k, z1 - .1}, {1, 0, 0}, .09, .20, Steel.Times(.96), .008);
		s.Bar({-.27, 0, (z0 + z1) / 2}, {-.03, 0, (z0 + z1) / 2}, .24, .24, 12, Steel);
	}
	s.Box({-.24, -2.4, mid - .08}, {-.12, 2.4, mid + .08}, Steel, .008);
	/* Plates with rivets where bars meet. */
	for (double z : {LOW + .30, mid, HIGH - .30}) {
		const V3 o[] = {{0, -2.5, z - .55}, {0, -1.95, z - .28}, {0, -1.95, z + .28}, {0, -2.5, z + .55}}, q[] = {{0, 2.5, z - .55}, {0, 1.95, z - .28}, {0, 1.95, z + .28}, {0, 2.5, z + .55}};
		s.Plate(o, -.05, -.02, Steel.Times(.92));
		s.Plate(q, -.05, -.02, Steel.Times(.92));
		for (double k : {-1.0, 1.0}) for (int i = 0; i < 5; i++) for (int j = 0; j < 2; j++) s.Bar({-.025, k * (2.36 - j * .2), z - .32 + i * .16 + j * .02}, {.005, k * (2.36 - j * .2), z - .32 + i * .16 + j * .02}, .024, .016, 6, Steel);
	}
	/* A rail for people who look out. */
	for (double z : {.55, 1.05}) s.Bar({-.46, -2.5, z}, {-.46, 2.5, z}, .03, .03, 8, Steel);
}

void TrussTop(Shape &s)
{
	/* 5 m of the top between both sides, x from -1 to 1. */
	constexpr double Z = 7.42;
	s.Box({-1, -2.62, Z - .20}, {1, -2.38, Z + .12}, Steel, .01);
	for (double k : {-1.0, 1.0}) s.Beam({-.97, k * -2.4, Z + k * .05}, {.97, k * 2.4, Z + k * .05}, {0, 0, 1}, .08, .14, Steel, .008);
	/* Slanting bars in the corners, above the traffic. */
	for (double k : {-1.0, 1.0}) s.Beam({k * .96, -2.5, 6.85}, {k * .72, -2.5, Z - .15}, {0, 1, 0}, .12, .10, Steel, .008);
}

void Portal(Shape &s)
{
	/* Front of such a bridge: x across from -1 to 1. */
	for (double z : {6.95, 7.45}) s.Box({-1, -.16, z - .06}, {1, .16, z + .06}, Steel, .01);
	for (int i = 0; i < 8; i++) { const double a = -.98 + i * .245; s.Beam({a, 0, i % 2 == 0 ? 7.0 : 7.4}, {a + .245, 0, i % 2 == 0 ? 7.4 : 7.0}, {0, 1, 0}, .12, .06, Steel, .006); }
	for (double k : {-1.0, 1.0}) { const V3 o[] = {{0, k * .99, 6.92}, {0, k * .99, 6.2}, {0, k * .93, 6.45}, {0, k * .84, 6.72}, {0, k * .70, 6.92}}; const Placed placed(s, s.at.Turned(-Pi / 2)); s.Plate(o, -.07, .07, Steel); }
	s.Box({-.22, -.20, 7.52}, {.22, .20, 7.95}, Steel, .02);
	for (double k : {-1.0, 1.0}) s.Bar({0, k * .19, 7.73}, {0, k * .23, 7.73}, .15, .15, 20, Brass);
}

void Rib(Shape &s)
{
	/* 5 m of an arch: a box of plates. x = 0 is its middle. */
	s.Box({-.30, -2.5, -.40}, {.30, 2.5, .40}, Steel, .015);
	for (double z : {-.40, .40}) s.Box({-.38, -2.5, z - .035}, {.38, 2.5, z + .035}, Steel, .01);
	s.Box({-.33, 2.38, -.44}, {.33, 2.62, .47}, Steel.Times(.9), .015);
	for (double y : {-1.2, 0.0, 1.2}) for (double k : {-1.0, 1.0}) s.Box({k * .32 - .03, y - .05, -.37}, {k * .32 + .03, y + .05, .37}, Steel, .01);
}

void Hanger(Shape &s)
{
	/* 1 m high, and made longer. */
	for (double k : {-1.0, 1.0}) s.Bar({0, k * .07, 0}, {0, k * .07, 1}, .042, .042, 8, Steel);
}

void Brace(Shape &s)
{
	/* From x = -1 to 1. */
	for (double z : {-.22, .22}) s.Bar({-1, 0, z}, {1, 0, z}, .09, .09, 10, Steel, false);
	for (int i = 0; i < 8; i++) { const double a = -.96 + i * .24; s.Bar({a, 0, i % 2 == 0 ? -.22 : .22}, {a + .24, 0, i % 2 == 0 ? .22 : -.22}, .04, .04, 6, Steel, false); }
}

void Cable(Shape &s) { s.Bar({0, -.505, 0}, {0, .505, 0}, .15, .15, 12, Steel); }

void TowerLeg(Shape &s)
{
	/* 6 m of a leg. */
	s.Box({-.62, -.48, 0}, {.62, .48, 6}, Steel, .06);
	for (double k : {-1.0, 1.0}) { s.Box({-.42, k * .47 - .05, .25}, {.42, k * .47 + .05, 5.75}, Steel.Times(.93), .03); s.Box({k * .61 - .05, -.30, .25}, {k * .61 + .05, .30, 5.75}, Steel.Times(.93), .03); }
	s.Box({-.68, -.54, -.06}, {.68, .54, .06}, Steel.Times(.9), .02);
}

void TowerTop(Shape &s)
{
	s.Box({-.74, -.60, 0}, {.74, .60, .28}, Steel, .04);
	s.Box({-.50, -.40, .27}, {.50, .40, .62}, Steel.Times(.95), .05);
	s.Lathe({0, 0, .60}, {{.16, 0}, {.16, .10}, {.10, .14}, {.07, .5}, {0, .52}}, 12, Steel);
	s.Blob({0, 0, 1.20}, {.13, .13, .15}, 12, Made(Surface::Lamp, 0xFF5A48, .3)); // A light for aircraft.
}

void TowerBeam(Shape &s)
{
	/* From x = -1 to 1, with slanting corners below it. */
	s.Box({-1, -.36, -.40}, {1, .36, .50}, Steel, .02);
	s.Box({-1, -.42, .42}, {1, .42, .56}, Steel, .02);
	for (double k : {-1.0, 1.0}) { s.Box({-.9, k * .36 - .04, -.22}, {.9, k * .36 + .04, .32}, Steel.Times(.92), .02); const V3 o[] = {{0, k * .999, -.38}, {0, k * .999, -1.3}, {0, k * .92, -.85}, {0, k * .80, -.38}}; const Placed placed(s, s.at.Turned(-Pi / 2)); s.Plate(o, -.28, .28, Steel); }
}

/* ---- Concrete. ---- */

void ConcreteDeck(Shape &s)
{
	/* 4 m along y, 4.4 m wide and 1.9 m deep: a slab on a hollow beam that is narrow below. */
	const V3 o[] = {{-2.2, 0, -.03}, {-2.2, 0, -.34}, {-1.25, 0, -.62}, {-.85, 0, -1.88}, {.85, 0, -1.88}, {1.25, 0, -.62}, {2.2, 0, -.34}, {2.2, 0, -.03}};
	constexpr int N = 8;
	for (int i = 0; i < N; i++) {
		const V3 a = o[i], b = o[(i + 1) % N], y0{0, -2, 0}, y1{0, 2, 0};
		s.Quad(a + y0, a + y1, b + y1, b + y0, Concrete.Times(i == N - 1 ? .7 : 1));
		if (i > 0 && i + 1 < N) { s.Tri(o[0] + y1, b + y1, a + y1, Concrete); s.Tri(o[0] + y0, a + y0, b + y0, Concrete); }
	}
	/* A band of tiles along the edge. */
	{
		const Paint tiles[] = {Made(Surface::Plaster, 0x3E7F95, .35), Made(Surface::Plaster, 0xF4E8CF, .4), Made(Surface::Plaster, 0xD9774E, .4), Made(Surface::Plaster, 0xF4E8CF, .4)};
		for (double k : {-1.0, 1.0}) for (int i = 0; i < 12; i++) { const double a = -1.97 + i * 3.94 / 12, b = a + 3.94 / 12 - .02; s.Box({std::min(k * 2.23, k * 2.262), a, -.31}, {std::max(k * 2.23, k * 2.262), b, .03}, tiles[i % 4], .004); }
	}
	/* A seam with a dark line, and an edge that drips. */
	for (double k : {-1.0, 1.0}) { s.Box({k * 2.2 - .05, -1.99, -.40}, {k * 2.2 + .05, 1.99, .12}, Concrete.Times(1.04), .02); s.Box({k * 1.9 - .02, -1.985, -.475}, {k * 1.9 + .02, 1.985, -.40}, Concrete.Times(.8), .006); }
}

void ConcretePier(Shape &s, bool head)
{
	/* x across the line. Round at both ends. */
	auto ring = [](double half, double deep) { std::vector<V3> o; for (int i = 0; i <= 10; i++) { const double t = -Pi / 2 + Pi * i / 10; o.push_back({half - deep + deep * std::cos(t), deep * std::sin(t), 0}); } for (int i = 0; i <= 10; i++) { const double t = Pi / 2 + Pi * i / 10; o.push_back({-half + deep + deep * std::cos(t), deep * std::sin(t), 0}); } return o; };
	auto wall = [&](const std::vector<V3> &a, double za, const std::vector<V3> &b, double zb) { for (size_t i = 0; i < a.size(); i++) { const size_t j = (i + 1) % a.size(); s.Quad({a[i].x, a[i].y, za}, {a[j].x, a[j].y, za}, {b[j].x, b[j].y, zb}, {b[i].x, b[i].y, zb}, Concrete); } };
	auto lid = [&](const std::vector<V3> &a, double z, bool up) { for (size_t i = 1; i + 1 < a.size(); i++) { const V3 p{a[0].x, a[0].y, z}, q{a[i].x, a[i].y, z}, r{a[i + 1].x, a[i + 1].y, z}; if (up) s.Tri(p, q, r, Concrete); else s.Tri(p, r, q, Concrete); } };
	if (!head) {
		const auto a = ring(1.25, .55), b = ring(1.21, .51);
		wall(a, 0, a, PIER_TALL - .05);
		wall(b, PIER_TALL - .05, b, PIER_TALL);
		lid(a, PIER_TALL - .05, true);
		lid(a, 0, false);
		return;
	}
	const auto a = ring(1.25, .55), b = ring(2.0, .68);
	wall(a, -1.5, b, -.45);
	wall(b, -.45, b, 0);
	lid(b, 0, true);
	lid(a, -1.5, false);
	for (double x : {-1.1, 1.1}) s.Box({x - .28, -.3, -.02}, {x + .28, .3, .06}, Black, .01);
}

void RailPlain(Shape &s)
{
	/* 2 m of a plain modern rail, .17 m inside the edge. */
	constexpr double X = -.17;
	s.Box({-.34, -1, -.04}, {.02, 1, .16}, Made(Surface::Stone, 0xE8DECB, .85), .02);
	s.Box({X - .05, -.05, .14}, {X + .05, .05, 1.04}, Whites, .012);
	s.Bar({X, -1.002, 1.06}, {X, 1.002, 1.06}, .045, .045, 12, Whites);
	for (double z : {.36, .58, .80}) s.Bar({X, -1.002, z}, {X, 1.002, z}, .018, .018, 8, Whites, false);
}

/* ---- Timber. ---- */

void Bent(Shape &s)
{
	/* A frame of 4 m high, x across from -1 to 1. More of them stand on each other. */
	Random r(8300);
	for (double x : {-.88, -.32, .32, .88}) s.Box({x - .055, -.17, .16}, {x + .055, .17, 3.72}, Vary(Oak, r, .12), .01);
	s.Box({-1.04, -.21, 3.70}, {1.04, .21, 4.0}, Vary(Oak, r, .10), .01);
	s.Box({-1.04, -.20, 0}, {1.04, .20, .18}, Vary(DarkOak, r, .10), .01);
	for (double k : {-1.0, 1.0}) s.Beam({-.92, k * .215, k > 0 ? .3 : 3.6}, {.92, k * .215, k > 0 ? 3.6 : .3}, {0, 1, 0}, .08, .24, Vary(Pine.Times(.8), r, .12), .006);
	for (double x : {-.88, -.32, .32, .88}) for (double k : {-1.0, 1.0}) s.Bar({x, k * .20, 3.85}, {x, k * .235, 3.85}, .03, .02, 6, Iron);
	for (double k : {-1.0, 1.0}) s.Box({-1.0, k * .21 - .045, 1.88}, {1.0, k * .21 + .045, 2.08}, Vary(Oak, r, .12), .008);
}

void TimberDeck(Shape &s)
{
	/* 4 m along y, up to z = -.03. */
	Random r(8310);
	for (int i = 0; i < 5; i++) { const double x = -1.95 + i * .975; s.Box({x - .10, -2, -.70}, {x + .10, 2, -.18}, Vary(Oak, r, .10), .012); }
	constexpr int PLANKS = 14;
	for (int i = 0; i < PLANKS; i++) { const double y = -2 + i * 4.0 / PLANKS; s.Box({-2.25 + r.Around(.03), y + .006, -.19}, {2.25 + r.Around(.03), y + 4.0 / PLANKS - .006, -.03}, Vary(Pine.Times(.85), r, .13), .010); }
}

void RailTimber(Shape &s)
{
	Random r(8320);
	constexpr double X = -.12;
	for (double y : {-1.0 + .09, .09}) { s.Box({X - .07, y - .07, -.55}, {X + .07, y + .07, 1.12}, Vary(Oak, r, .12), .015); s.Beam({X + .1, y, -.12}, {X + .02, y, .5}, {0, 1, 0}, .07, .07, Vary(Oak, r, .12), .008); }
	s.Box({X - .10, -1, 1.10}, {X + .10, 1, 1.18}, Vary(Pine, r, .08), .015);
	s.Box({X - .11, -1, .58}, {X - .06, 1, .74}, Vary(Pine, r, .10), .010);
	for (int i = 0; i < 2; i++) { const double y = -1 + i; for (double k : {-1.0, 1.0}) s.Beam({X - .085 + k * .012, y + .5 - k * .40, .02}, {X - .085 + k * .012, y + .5 + k * .40, .56}, {1, 0, 0}, .022, .09, Vary(Pine, r, .12), .004); }
}

/* ---- Tube. ---- */

void Tube(Shape &s, bool road)
{
	/* 5 m of a bridge in a light tube: hoops, glass on the sides, and open above, so that the traffic can be seen. */
	const double W = road ? 7.25 : 3.05, LOW = -1.95, HIGH = road ? 7.3 : 7.5, mid = (LOW + HIGH) / 2, H = (HIGH - LOW) / 2;
	auto on = [&](double t, double grow) { const double c = std::cos(t), q = std::sin(t); return V3{(W + grow) * (c < 0 ? -1 : 1) * std::pow(std::abs(c), .72), 0, mid + (H + grow) * (q < 0 ? -1 : 1) * std::pow(std::abs(q), .82)}; };
	constexpr int N = 40;
	for (double y : {-1.25, 1.25}) {
		std::vector<V3> hoop;
		for (int i = 0; i <= N; i++) { V3 p = on(2 * Pi * i / N + .4, .02); p.y = y; hoop.push_back(p); }
		s.Tube(hoop, .13, .13, 8, Whites);
	}
	/* Rails along it, and glass between them. */
	for (double t : {-.12, .30, .80, 1.25}) for (double k : {0.0, 1.0}) { const V3 p = on(k > 0 ? Pi - t : t, 0); s.Bar({p.x, -2.502, p.z}, {p.x, 2.502, p.z}, .055, .055, 8, Whites, false); }
	for (double k : {0.0, 1.0}) for (int i = 0; i < 4; i++) {
		const double a = -.12 + .42 * i / 4, b = -.12 + .42 * (i + 1) / 4;
		V3 p = on(k > 0 ? Pi - a : a, -.02), q = on(k > 0 ? Pi - b : b, -.02);
		for (int n = 0; n < 2; n++) { // Seen from both sides.
			const double in = n == 0 ? 0 : (k > 0 ? .03 : -.03), y0 = -2.46, y1 = 2.46;
			const V3 A{p.x + in, y0, p.z}, B{p.x + in, y1, p.z}, C{q.x + in, y1, q.z}, D{q.x + in, y0, q.z};
			if ((k > 0) == (n == 0)) s.Quad(D, C, B, A, Glass_); else s.Quad(A, B, C, D, Glass_);
		}
	}
	/* The floor is a smooth hull. */
	std::vector<V3> hull;
	const double E = road ? 6.95 : 2.75;
	for (int i = 0; i <= 14; i++) { const double t = Pi + Pi * i / 14; hull.push_back({E * std::cos(t), 0, -.35 + 1.5 * std::sin(t)}); }
	for (size_t i = 0; i + 1 < hull.size(); i++) { const V3 a = hull[i], b = hull[i + 1], y0{0, -2.5, 0}, y1{0, 2.5, 0}; const V3 na = Norm({a.x / (E * E), 0, (a.z + .35) / 2.25}), nb = Norm({b.x / (E * E), 0, (b.z + .35) / 2.25}); s.Quad({a + y0, a + y1, b + y1, b + y0}, {na, na, nb, nb}, Whites); }
	s.Box({-E - .06, -2.5, -.36}, {E + .06, 2.5, -.03}, Whites.Times(.92), .01);
	for (double k : {-1.0, 1.0}) s.Box({k * (E - .25) - .05, -2.5, .02}, {k * (E - .25) + .05, 2.5, .09}, Made(Surface::Lamp, 0xBFE9FF, .3), .01); // A line of light on both sides.
}

/* ---- Tunnels. ---- */

using Bore = TunnelArt::Kind;

/** Inside of a tunnel, from the floor on the right over the top to the left. */
std::vector<V3> Vault(Bore bore, double grow, int parts)
{
	const double w = TunnelHalf(bore) + grow, h = TunnelHigh(bore) + grow, spring = bore == Bore::Road ? 2.2 : bore == Bore::Double ? 3.0 : h - w;
	std::vector<V3> o{{0, w, -.6}, {0, w, spring}};
	for (int i = 1; i < parts; i++) { const double t = Pi * i / parts; o.push_back({0, w * std::cos(t), spring + (h - spring) * std::sin(t)}); }
	o.push_back({0, -w, spring});
	o.push_back({0, -w, -.6});
	return o;
}

void Lining(Shape &s, Bore bore)
{
	/* 4 m along y. The faces look inwards. */
	const bool road = bore == Bore::Road;
	Random r(road ? 8410 : 8400);
	const auto o = Vault(bore, 0, 20);
	const Frame turned = s.at.Turned(Pi / 2); // x along the line now.
	const Placed placed(s, turned);
	const Paint wall = road ? Made(Surface::Tile, 0xE6DEC8, .35) : Made(Surface::Brick, 0x8A5A48, .95);
	constexpr int LONG = 4;
	for (size_t i = 0; i + 1 < o.size(); i++) for (int k = 0; k < LONG; k++) {
		const double x0 = -2 + k, x1 = x0 + 1;
		const V3 a{x0, o[i].y, o[i].z}, b{x1, o[i].y, o[i].z}, c{x1, o[i + 1].y, o[i + 1].z}, d{x0, o[i + 1].y, o[i + 1].z};
		const bool side = i == 0 || i + 2 == o.size();
		s.Quad(a, b, c, d, Vary(road && !side ? Made(Surface::Stone, 0x9A9184, .9) : wall, r, .10));
	}
	const auto rib = Vault(bore, -.09, 20);
	std::vector<V3> p(rib.begin() + 1, rib.end() - 1);
	for (V3 &q : p) q.x = -2 + .12;
	s.Tube(p, .10, .10, 6, road ? Made(Surface::Stone, 0xB5AB9A, .9) : Made(Surface::Brick, 0xA86A52, .9));
	for (double k : {-1.0, 1.0}) {
		const double w = TunnelHalf(bore);
		s.Tube(std::vector<V3>{{-2, k * (w - .10), 2.35}, {0, k * (w - .10), 2.28}, {2, k * (w - .10), 2.35}}, .04, .04, 6, Black); // Cable that sags.
	}
	s.Box({-.55, -.14, TunnelHigh(bore) - .30}, {.55, .14, TunnelHigh(bore) - .14}, Black, .02);
	s.Box({-.48, -.10, TunnelHigh(bore) - .335}, {.48, .10, TunnelHigh(bore) - .295}, Light, .01);
}

void Mouth(Shape &s, Bore bore)
{
	/* The wall around a mouth, across the line: x points out of the hill, y along the wall. */
	const bool road = bore == Bore::Road, twin = bore == Bore::Double;
	Random r(road ? 8430 : twin ? 8440 : 8420);
	const double half = road ? 10.4 : twin ? 8.5 : 5.9, top = road ? 9.1 : twin ? 9.7 : 9.3, w = TunnelHalf(bore);
	const auto o = Vault(bore, 0, 20);
	/* Wall with the hole, in strips up to the top. */
	auto vault = [&](double y) { double z = -1e9; for (size_t i = 0; i + 1 < o.size(); i++) { const V3 a = o[i], b = o[i + 1]; if (std::abs(a.y - b.y) < 1e-9 || (y - a.y) * (y - b.y) > 0) continue; z = std::max(z, a.z + (b.z - a.z) * (y - a.y) / (b.y - a.y)); } return z; };
	std::vector<double> cuts{-half, half, -w, w};
	for (const V3 &p : o) cuts.push_back(p.y);
	std::sort(cuts.begin(), cuts.end());
	for (size_t i = 0; i + 1 < cuts.size(); i++) {
		const double a = cuts[i], b = cuts[i + 1];
		if (b - a < 1e-6) continue;
		const bool gap = std::abs(a + b) / 2 < w;
		const double za = gap ? vault(a) : -3, zb = gap ? vault(b) : -3;
		s.Quad({0, a, za}, {0, b, zb}, {0, b, top}, {0, a, top}, Dyed(Mortar));
		s.Quad({-1.2, b, zb}, {-1.2, a, za}, {-1.2, a, top}, {-1.2, b, top}, Dyed(Mortar));
		if (gap) s.Quad({-1.2, a, za}, {-1.2, b, zb}, {0, b, zb}, {0, a, za}, Dyed(Rubble).Times(.85));
	}
	for (double k : {-1.0, 1.0}) { const V3 a{0, k * w, -.6}, b{0, k * w, o[1].z}, in{-1.2, 0, 0}; if (k < 0) s.Quad(a + in, b + in, b, a, Dyed(Rubble).Times(.85)); else s.Quad(a, b, b + in, a + in, Dyed(Rubble).Times(.85)); }
	/* Rough stones in rows, cut off by the ring. */
	const double ring = road || twin ? .85 : .7;
	const auto outer = Vault(bore, ring * .7, 40);
	auto open = [&](double z) { double y = 0; for (size_t i = 0; i + 1 < outer.size() / 2 + 1; i++) { const V3 a = outer[i], b = outer[i + 1]; if ((z - a.z) * (z - b.z) <= 0 && std::abs(b.z - a.z) > 1e-9) y = std::max(y, a.y + (b.y - a.y) * (z - a.z) / (b.z - a.z)); } return y; };
	for (double z = -3; z < top - .1;) {
		const double tall = z < -.6 ? .8 : r.In(.36, .50), z1 = std::min(z + tall, top), hole = z < outer.back().z ? w + ring * .7 : std::max(open(z), z1 < TunnelHigh(bore) + ring * .7 ? open(z1) : 0);
		for (double k : {-1.0, 1.0}) for (double y = hole; y < half - .02;) {
			double end = y + r.In(.55, 1.15);
			if (half - end < .35) end = half;
			s.Box({-.05, std::min(k * y, k * end) + .008, z + .008}, {r.In(.04, .10), std::max(k * y, k * end) - .008, z1 - .008}, Vary(Dyed(r.Chance(.12) ? Limestone.Times(.9) : Rubble), r, .13), .035);
			y = end;
		}
		z = z1;
	}
	/* Ring of long stones around the mouth. */
	const auto in = Vault(bore, -.02, 27), out = Vault(bore, ring, 27);
	for (size_t i = 1; i + 2 < in.size(); i++) {
		const bool key = i == in.size() / 2 - 1;
		const double grow = key ? 1.35 : i % 2 == 0 ? 1 : .88;
		const V3 a = in[i], b = in[i + 1], c = Mix(in[i + 1], out[i + 1], grow), d = Mix(in[i], out[i], grow);
		const V3 p[] = {Mix(a, b, .015), Mix(d, c, .015), Mix(d, c, .985), Mix(a, b, .985)};
		s.Plate(p, -.35, key ? .30 : .19 + r.In(0, .03), Vary(Limestone, r, .06));
	}
	for (double k : {-1.0, 1.0}) { int n = 0; for (double z = -1; z < in[1].z - .05; n++) { const double z1 = std::min(z + .52, in[1].z), g = n % 2 == 0 ? ring : ring * .75; s.Box({-.35, std::min(k * (w - .02), k * (w + g)), z + .005}, {.19 + r.In(0, .03), std::max(k * (w - .02), k * (w + g)), z1 - .005}, Vary(Limestone, r, .06), .025); z = z1; } }
	/* Pillars at both ends, a ledge, and a low wall above it. */
	for (double k : {-1.0, 1.0}) {
		for (int i = 0; i < 24; i++) { const double z = -3 + i * (top + 3) / 24; s.Box({-.9, k * half - .62, z + .006}, {.34 - (i % 2) * .05, k * half + .62, z + (top + 3) / 24 - .006}, Vary(Limestone.Times(.96), r, .06), .03); }
		s.Box({-1.05, k * half - .78, top}, {.5, k * half + .78, top + .34}, Limestone, .04);
		s.Box({-.85, k * half - .58, top + .33}, {.3, k * half + .58, top + 1.25}, Limestone.Times(.97), .04);
		s.Box({-1.0, k * half - .72, top + 1.24}, {.45, k * half + .72, top + 1.46}, Limestone, .04);
		s.Blob({-.28, k * half, top + 1.78}, {.36, .36, .38}, 18, Limestone);
	}
	const int blocks = road ? 20 : twin ? 16 : 11;
	for (int i = 0; i < blocks; i++) {
		const double a = -half + .8 + (2 * half - 1.6) * i / blocks, b = a + (2 * half - 1.6) / blocks;
		s.Box({-1.2, a + .006, top - .02}, {.36, b - .006, top + .26}, Vary(Limestone, r, .06), .035);
		s.Box({-.05, (a + b) / 2 - .16, top - .34}, {.25, (a + b) / 2 + .16, top - .01}, Vary(Limestone, r, .06), .03);
		s.Box({-1.0, a + .004, top + .25}, {.08, b - .004, top + .92}, Vary(Dyed(Rubble), r, .10), .03);
		s.Box({-1.08, a + .004, top + .91}, {.18, b - .004, top + 1.08}, Vary(Limestone, r, .06), .03);
	}
	/* A stone with a wreath above the key. The year or a name can stand on it. */
	s.Box({-.02, -.95, top - .02}, {.42, .95, top + 1.30}, Limestone, .04);
	s.Box({.40, -.78, top + .30}, {.455, .78, top + 1.0}, Limestone.Times(1.05), .02);
	/* Walls that hold the hill on both sides of the cutting. They go down outwards. */
	for (double k : {-1.0, 1.0}) {
		const Placed placed(s, s.at.Moved({.2, k * (half - .1), 0}));
		constexpr int STEPS = 9;
		for (int i = 0; i < STEPS; i++) {
			const double x0 = i * 1.05, x1 = x0 + 1.05, high = top - .5 - i * (top - .9) / STEPS;
			const double lean = k * (.32 * x0), lean1 = k * (.32 * x1);
			for (double z = -3; z < high - .05;) {
				const double z1 = std::min(z + (z < -.6 ? .8 : .45), high);
				s.Beam({x0 + .006, lean + k * .3, (z + z1) / 2}, {x1 - .006, lean1 + k * .3, (z + z1) / 2}, {0, 0, 1}, z1 - z - .012, .6 + r.In(0, .06), Vary(Dyed(r.Chance(.12) ? Limestone.Times(.9) : Rubble), r, .12), .035);
				z = z1;
			}
			s.Beam({x0 + .004, lean + k * .3, high + .08}, {x1 - .004, lean1 + k * .3, high + .08}, {0, 0, 1}, .17, .78, Vary(Limestone, r, .06), .03);
		}
	}
	/* Ferns and moss in the wet corners would be plants: the game puts HAZEL and FERN there. */
	if (!road) return;
	for (double k : {-1.0, 1.0}) { s.Bar({.1, k * (w + 1.7), 4.6}, {.45, k * (w + 1.7), 4.75}, .03, .03, 8, Iron); Lantern(s, {.45, k * (w + 1.7), 4.72}, 1.3); }
}

/* ---- Overhead wire. ---- */

void Mast(Shape &s)
{
	/* A light mast of two bars with a zigzag between them, 7.2 m above the track. x points to the track. */
	s.Box({-.32, -.32, -1.8}, {.32, .32, -.05}, Rubble, .04);
	for (double k : {-1.0, 1.0}) s.Beam({-.02, k * .17, -.1}, {-.02, k * .09, 7.25}, {0, 1, 0}, .05, .13, Zinc, .008);
	for (int i = 0; i < 13; i++) { const double z = .1 + i * .54, a = .17 - .08 * z / 7.35, b = .17 - .08 * (z + .54) / 7.35, k = i % 2 == 0 ? 1 : -1; for (double x : {-.07, .03}) s.Beam({x, k * a, z}, {x, -k * b, z + .54}, {1, 0, 0}, .015, .045, Zinc, .003); }
	s.Box({-.11, -.13, 7.22}, {.07, .13, 7.30}, Zinc, .012);
	s.Box({-.13, -.16, 1.5}, {-.10, .16, 1.9}, Made(Surface::Plain, 0xF2C230, .5), .004); // Sign with its number.
}

void Insulator(Shape &s, V3 a, V3 b)
{
	const V3 d = b - a;
	s.Bar(a, b, .022, .022, 8, Porcelain, false);
	for (int i = 0; i < 5; i++) { const V3 p = a + d * ((i + .5) / 5); s.Bar(p - d * .055, p + d * .055, .062, .040, 12, Porcelain); }
}

void MastArm(Shape &s)
{
	/* z = 0 is the height of the wire, and x = 0 the mast. The track lies at x = MAST_BESIDE. */
	constexpr double X = MAST_BESIDE;
	Insulator(s, {.05, 0, 1.38}, {.42, 0, 1.36});
	s.Bar({.42, 0, 1.36}, {X + .12, 0, 1.22}, .024, .024, 8, Zinc);
	Insulator(s, {.05, 0, .24}, {.40, 0, .40});
	s.Bar({.40, 0, .40}, {X - .35, 0, 1.24}, .024, .024, 8, Zinc);
	s.Bar({.95, 0, .665}, {X + .32, 0, .36}, .018, .018, 8, Zinc);
	const V3 steady[] = {{X + .30, 0, .365}, {X + .30, 0, .18}, {X + .18, 0, .10}, {X - .22, 0, .02}};
	s.Tube(steady, .013, .013, 6, Zinc);
	s.Bar({X, -.06, 1.20}, {X, .06, 1.20}, .04, .04, 10, Black);
	for (double z : {.24, 1.38}) s.Box({-.08, -.13, z - .06}, {.07, .13, z + .06}, Black, .01);
}

void MastDrop(Shape &s)
{
	/* From the roof of a tunnel or a bridge. z = 0 is the wire. */
	s.Box({-.16, -.16, 1.55}, {.16, .16, 1.75}, Black, .02);
	s.Bar({0, 0, 1.30}, {0, 0, 1.56}, .035, .035, 10, Zinc);
	Insulator(s, {0, .001, .92}, {0, 0, 1.30});
	s.Bar({0, -.45, .90}, {0, .45, .90}, .025, .025, 8, Zinc);
	s.Bar({0, 0, .02}, {0, 0, .90}, .016, .016, 8, Zinc);
}

void Wire(Shape &s)
{
	/* From one mast to the next, 1 m long and stretched. The upper wire hangs through, and thin ones carry the lower. */
	const Paint copper = Made(Surface::Metal, 0x7A5A45, .45);
	s.Bar({0, -.5, 0}, {0, .5, 0}, .018, .018, 6, copper, false);
	auto high = [](double y) { return .42 + .78 * 4 * y * y; };
	constexpr int PARTS = 16;
	for (int i = 0; i < PARTS; i++) { const double a = -.5 + static_cast<double>(i) / PARTS, b = a + 1.0 / PARTS; s.Bar({0, a, high(a)}, {0, b, high(b)}, .016, .016, 6, copper, false); }
	/* A span is up to 48 m, so along the line these must be very thin here. */
	for (int i = 0; i < 7; i++) { const double y = -.43 + i * .86 / 6; s.Box({-.006, y - .00015, 0}, {.006, y + .00015, high(y)}, copper, 0); }
}

} // namespace

void MakeSpan(Shape &s, int i)
{
	switch (i) {
		case piece::TRUSS: Truss(s); break;
		case piece::TRUSS_TOP: TrussTop(s); break;
		case piece::PORTAL: Portal(s); break;
		case piece::RIB: Rib(s); break;
		case piece::HANGER: Hanger(s); break;
		case piece::BRACE: Brace(s); break;
		case piece::CABLE: Cable(s); break;
		case piece::TOWER_LEG: TowerLeg(s); break;
		case piece::TOWER_BEAM: TowerBeam(s); break;
		case piece::TOWER_TOP: TowerTop(s); break;
		case piece::CONCRETE_DECK: ConcreteDeck(s); break;
		case piece::CONCRETE_PIER: ConcretePier(s, false); break;
		case piece::CONCRETE_HEAD: ConcretePier(s, true); break;
		case piece::RAIL_PLAIN: RailPlain(s); break;
		case piece::BENT: Bent(s); break;
		case piece::TIMBER_DECK: TimberDeck(s); break;
		case piece::RAIL_TIMBER: RailTimber(s); break;
		case piece::TUBE_TRACK: Tube(s, false); break;
		case piece::TUBE_ROAD: Tube(s, true); break;
		case piece::MOUTH_TRACK: Mouth(s, Bore::Track); break;
		case piece::MOUTH_ROAD: Mouth(s, Bore::Road); break;
		case piece::LINING_TRACK: Lining(s, Bore::Track); break;
		case piece::LINING_ROAD: Lining(s, Bore::Road); break;
		case piece::MOUTH_DOUBLE: Mouth(s, Bore::Double); break;
		case piece::LINING_DOUBLE: Lining(s, Bore::Double); break;
		case piece::MAST: Mast(s); break;
		case piece::MAST_ARM: MastArm(s); break;
		case piece::MAST_DROP: MastDrop(s); break;
		default: Wire(s); break;
	}
}

} // namespace rv::art
