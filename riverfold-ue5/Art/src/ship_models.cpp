// Riverfold: models of ships.
#include "ship_kit.h"
#include "ship_plan.h"

namespace rv::art {

namespace shipyard {

using namespace ship;
const Paint DeckBlue = Made(Surface::Metal, 0x7FA9B8, .7);

void Funnels(Shape &s, const ShipPlan &p) { for (const Stack &f : p.funnels) Funnel(s, f.at, f.r, f.high, f.lean, f.flat, f.modern); }
/** Pole for a radar, up to where it turns. */
void RadarFoot(Shape &s, V3 top, double low) { s.Lathe({top.x, top.y, low}, {{.16, 0}, {.11, .1}, {.09, top.z - low - .12}, {.16, top.z - low - .10}, {.16, top.z - low}, {0, top.z - low}}, 14, White); }
void Bows(Shape &s, const Keel &k, double x, double size, double up = 0)
{
	const double z = k.Deck(x) + up;
	Winch(s, {x, 0, z}, 0, size);
	for (double e : {1.0, -1.0}) Bitts(s, {x - 1.8 * size, e * k.Half(x - 1.8 * size, k.edge) * .72, z}, 0, size);
}

void Otter(Shape &s)
{
	Random r(9601);
	const ShipPlan &p = PlanOf(Boat::Otter);
	const Keel k{.length = 25.6, .beam = 5.6, .draught = 1.2, .edge = 1.5, .bow = .65, .stern = .35, .rake = .5, .over = .9, .fore = 6, .aft = 4.5, .closed = 1, .wall = .6, .full = .35};
	k.Skin(s, {.boot = .22, .line_high = .12, .top_high = .16});
	k.Strake(s, -11.5, 11.8, .28, .08, colour::Oak);
	const Hold &h = p.holds[0];
	Hatch(s, h.x0, h.x1, h.half, h.z, .75, colour::Oak);
	DeckHouse(s, {.x0 = -8.6, .x1 = -1.6, .half = 1.75, .z = .92, .high = 1.65, .round = .3, .window = 1.3, .sill = .75, .holes = true, .front = false, .doors = false, .body = Livery, .roof = Teak, .lip = .12});
	Bridge(s, -4.6, -2.5, 1.15, 2.65, 2.05, 0, Trim);
	Funnels(s, p);
	Mast(s, {9.8, 0, .9}, 4.9, .10, colour::Oak);
	s.Bar({9.65, 0, 1.6}, {1.2, .35, 4.4}, .075, .05, 10, colour::Oak); Stay(s, {9.8, 0, 5.6}, {1.4, .34, 4.36}); Stay(s, {9.8, 0, 5.6}, {12.5, 0, 2.2}); Stay(s, {1.3, .35, 4.35}, {1.3, .35, 2.4}); s.Blob({1.3, .35, 2.3}, {.10, .06, .14}, 8, Black);
	Bows(s, k, 11.0, .55); Anchor(s, k, 11.2, 1.25, .5);
	Vent(s, {-7.4, .9, 2.72}, .16, .5, .3); Vent(s, {-7.4, -.9, 2.72}, .16, .5, -.3);
	LifeRing(s, {-3.4, 1.22, 3.05}, Pi / 2, .24); LifeRing(s, {-3.4, -1.22, 3.05}, -Pi / 2, .24);
	Pots(s, {-1.85, -1.0, 2.70}, 1, .5, r); Pots(s, {-1.85, 1.0, 2.70}, 1, .5, r);
	Tyres(s, k, -6, 7, 3.2, .85);
	ShipFlag(s, {-12.1, 0, 1.75}, 1.7, 1.3);
	Person(s, {-9.8, .5, 1.35}, Made(Surface::Cloth, 0x3F6FA0, .85), Made(Surface::Cloth, 0x2B3140, .85), true); s.Box({-10.1, .1, .9}, {-9.6, .9, 1.35}, colour::Pine, .03);
	Pennants(s, {9.8, 0, 5.55}, {-2.7, 0, 4.85}, 16);
}

void Beaver(Shape &s)
{
	Random r(9602);
	const ShipPlan &p = PlanOf(Boat::Beaver);
	const Keel k{.length = 53.6, .beam = 5.7, .draught = 1.2, .edge = 1.55, .bow = .75, .stern = .25, .rake = .9, .over = 1.0, .fore = 5.5, .aft = 4.5, .closed = 1, .wall = .35, .full = 1};
	k.Skin(s, {.top = Livery, .deck = DeckBlue, .boot = .22, .line_high = .12, .top_high = .16});
	k.Strake(s, -25.5, 24.5, .24, .09, Trim);
	for (const Hold &h : p.holds) Hatch(s, h.x0, h.x1, h.half, h.z, .75, Rust);
	/* The home of the family, with curtains and flowers. */
	DeckHouse(s, {.x0 = -24.2, .x1 = -18.2, .half = 2.2, .z = 1.2, .high = 2.05, .round = .45, .window = 1.35, .wide = .75, .tall = .7, .sill = .85, .front = false, .doors = false, .roof = Teak, .frame = Livery});
	DeckHouse(s, {.x0 = -18.3, .x1 = -14.8, .half = 1.95, .z = 1.2, .high = 1.75, .round = .3, .window = 0, .doors = false, .body = Livery, .lip = .1});
	Bridge(s, -18.0, -15.1, 1.75, 3.05, 2.15, 0, Trim);
	RadarFoot(s, p.radars[0], 5.2);
	Funnels(s, p);
	Mast(s, {22.6, 0, 1.4}, 4.2, .08, White);
	Bows(s, k, 24.0, .6); Anchor(s, k, 24.0, 1.3, .55);
	Pots(s, {-23.6, 1.7, 3.36}, 4, .55, r); Pots(s, {-23.6, -1.7, 3.36}, 3, .6, r);
	Bench(s, {-23.2, 0, 3.38}, .8, -1); LifeRing(s, {-21, 2.24, 2.55}, Pi / 2, .22); LifeRing(s, {-21, -2.24, 2.55}, -Pi / 2, .22);
	/* The washing dries in the wind. */
	s.Bar({-19.0, -1.2, 3.35}, {-19.0, -1.2, 4.75}, .025, .025, 6, White); s.Bar({-23.8, -.9, 3.35}, {-23.8, -.9, 4.75}, .025, .025, 6, White); s.Bar({-19.0, -1.2, 4.7}, {-23.8, -.9, 4.7}, .010, .010, 5, Rope, false);
	constexpr uint32_t CLOTHS[] = {0xF6F1E4, 0xD8433C, 0x3D7A9E, 0xF6F1E4, 0xE0B04A, 0x7FA9B8};
	for (int i = 0; i < 6; i++) { const double x = -19.5 - i * .68, y = -1.2 + (x + 19.0) / -4.8 * .3, w = r.In(.2, .28), h = r.In(.5, .85), sway = r.In(.03, .12); const Paint c = Made(Surface::Cloth, CLOTHS[i], .85); for (double e : {1.0, -1.0}) { const V3 o{0, e * .008, 0}; const V3 n{0, e, 0}; Facing(s, V3{x - w, y, 4.69} + o, V3{x + w, y, 4.69} + o, V3{x + w, y + sway, 4.69 - h} + o, V3{x - w, y + sway, 4.69 - h} + o, n, n, n, n, c); } }
	DeckRails(s, k, -26, -24.4, 0, .75, White);
	Tyres(s, k, -13, 21, 5.6, .85);
	ShipFlag(s, {-26.4, 0, 1.6}, 2.2, 1.7);
}

/** Roof of cloth with stripes, on thin posts. */
void Awning(Shape &s, double x0, double x1, double half, double z, double foot, double rise, double step)
{
	const int n = std::max(2, static_cast<int>(std::lround((x1 - x0) / .55)));
	const Paint one = Made(Surface::Cloth, 0xFFFFFF, .85, true), two = Made(Surface::Cloth, 0xFBF6EA, .85);
	constexpr int M = 8;
	for (int i = 0; i < n; i++) {
		const double a = x0 + (x1 - x0) * i / n, b = x0 + (x1 - x0) * (i + 1) / n;
		const Paint &p = i % 2 ? one : two;
		auto on = [&](double x, int j, double d) { const double y = half * (1 - 2.0 * j / M); return V3{x, y, z + rise * (1 - (y / half) * (y / half)) + d}; };
		for (int j = 0; j < M; j++) for (double e : {1.0, -1.0}) { const V3 q0 = on(a, j, e * .012), q1 = on(b, j, e * .012), q2 = on(b, j + 1, e * .012), q3 = on(a, j + 1, e * .012); V3 m = Norm(Cross(q1 - q0, q3 - q0)); if (m.z * e < 0) m = -m; Facing(s, q0, q1, q2, q3, m, m, m, m, p); }
		for (double k : {1.0, -1.0}) { const double m = (a + b) / 2; s.Tri({a, k * half + k * .004, z}, k > 0 ? V3{m, k * half + .004, z - .30} : V3{b, k * half - .004, z}, k > 0 ? V3{b, k * half + .004, z} : V3{m, k * half - .004, z - .30}, p); s.Tri({a, k * half - k * .004, z}, k > 0 ? V3{b, k * half - .004, z} : V3{m, k * half + .004, z - .30}, k > 0 ? V3{m, k * half - .004, z - .30} : V3{b, k * half + .004, z}, p); }
	}
	for (double x = x0 + .2; x < x1; x += step) for (double k : {1.0, -1.0}) s.Bar({x, k * (half - .10), foot}, {x, k * (half - .10), z}, .045, .04, 8, White);
	for (double k : {1.0, -1.0}) s.Bar({x0, k * (half - .10), z - .02}, {x1, k * (half - .10), z - .02}, .035, .035, 6, White, false);
}

void Duckling(Shape &s)
{
	Random r(9603);
	const ShipPlan &p = PlanOf(Boat::Duckling);
	const Keel k{.length = 23.6, .beam = 5.6, .draught = 1.1, .edge = 1.4, .bow = .55, .stern = .5, .rake = .8, .over = .8, .fore = 7, .aft = 7, .closed = 1, .wall = .5, .full = .2};
	k.Skin(s, {.boot = .22, .line_high = .12, .top_high = .18});
	k.Strake(s, -10.8, 10.8, .3, .08, colour::Oak);
	for (int i = 0; i < 8; i++) { const double x = -7.0 + i * 1.75; SeatedRow(s, {x, 1.3, .9}, .85, i % 2 ? 1 : -1, r, .7); SeatedRow(s, {x, -1.3, .9}, .85, i % 2 ? 1 : -1, r, .7); }
	Awning(s, -8.2, 7.4, 2.55, 3.05, .9, .28, 2.55);
	s.Box({-1.9, -.5, 3.18}, {4.0, .5, 3.38}, Teak, .03); s.Box({1.2, -1.3, 3.2}, {4.1, 1.3, 3.42}, White, .03);
	Bridge(s, 1.5, 3.7, 1.1, 3.40, 1.90, 0, Trim);
	Funnels(s, p);
	DeckRails(s, k, -10.6, -7.6, 0, .55, White); DeckRails(s, k, 7.0, 10.6, 0, .55, White);
	LifeRing(s, {8.4, 1.9, 1.75}, Pi / 2 - .5, .24); LifeRing(s, {-8.6, -1.9, 1.75}, -Pi / 2 - .5, .24);
	LifeRing(s, {2.4, 1.17, 3.85}, Pi / 2, .22); LifeRing(s, {2.4, -1.17, 3.85}, -Pi / 2, .22);
	Bitts(s, {9.4, 0, k.Deck(9.4)}, Pi / 2, .6); Bitts(s, {-9.4, 0, k.Deck(-9.4)}, Pi / 2, .6);
	Pennants(s, {11.3, 0, 2.2}, {3.4, 0, 5.5}, 12); Pennants(s, {1.2, 0, 5.5}, {-10.9, 0, 3.4}, 16);
	ShipFlag(s, {-10.6, 0, 1.7}, 1.7, 1.2);
	Tyres(s, k, -6.4, 6.4, 3.2, .75);
	s.Bar({2.6, 0, 5.4}, {2.6, 0, 5.75}, .04, .03, 8, White); s.Blob({2.6, 0, 5.78}, {.08, .08, .10}, 10, colour::Light);
}

void Puffin(Shape &s)
{
	Random r(9604);
	const ShipPlan &p = PlanOf(Boat::Puffin);
	const Keel k{.length = 45.6, .beam = 6.8, .draught = 2.4, .edge = 2.6, .bow = 1.0, .stern = .6, .rake = .6, .over = 1.8, .fore = 13, .aft = 9, .closed = 1, .wall = .9};
	k.Skin(s, {.top = Buff, .boot = .3, .line_high = .16, .top_high = .28});
	for (double x = -17; x < 16; x += 2.2) if (std::abs(x) > 5) k.Porthole(s, x, 1.15, .16);
	DeckHouse(s, {.x0 = -16.4, .x1 = 12.6, .half = 2.75, .z = 1.72, .high = 2.6, .round = 1.2, .window = 1.45, .wide = .95, .tall = 1.05, .sill = 1.0, .roof = Teak, .frame = colour::Oak, .lip = .35});
	/* Boxes over the wheels, with a fan of openings and a golden sun. */
	constexpr double IN = 3.05, OUT = 5.42, R = 3.15, Z = 1.75;
	for (double e : {1.0, -1.0}) {
		constexpr int N = 28;
		for (int i = 0; i < N; i++) {
			const double a = Pi * i / N, b = Pi * (i + 1) / N;
			auto on = [&](double q, double t, double y) { return V3{q * std::cos(t), e * y, Z + q * std::sin(t)}; };
			const V3 na{std::cos(a), 0, std::sin(a)}, nb{std::cos(b), 0, std::sin(b)}, side{0, e, 0};
			Facing(s, on(R, a, IN), on(R, b, IN), on(R, b, OUT), on(R, a, OUT), na, nb, nb, na, White);
			Facing(s, on(R - .06, a, IN), on(R - .06, b, IN), on(R - .06, b, OUT), on(R - .06, a, OUT), -na, -nb, -nb, -na, Dark);
			Facing(s, on(R + .10, a, OUT - .02), on(R + .10, b, OUT - .02), on(R + .10, b, OUT + .05), on(R + .10, a, OUT + .05), na, nb, nb, na, Buff);
			for (int ring = 0; ring < 3; ring++) { const double q0[] = {0, .95, 2.55}, q1[] = {.95, 2.55, R + .10}; const bool open = ring == 1 && i % 2 == 0; Facing(s, on(q0[ring], a, open ? OUT - .05 : OUT + .05), on(q0[ring], b, open ? OUT - .05 : OUT + .05), on(q1[ring], b, open ? OUT - .05 : OUT + .05), on(q1[ring], a, open ? OUT - .05 : OUT + .05), side, side, side, side, open ? Dark : ring == 1 ? White : Livery); }
			if (i % 2 == 0) s.Beam(on(1.0, a, OUT + .055), on(2.5, a, OUT + .055), {0, 1, 0}, .02, .05, Buff, .004);
		}
		{ const Placed c(s, s.at.Moved({0, e * (OUT + .05), Z}).Turned(e * Pi / 2)); for (int i = 0; i < 9; i++) { const double t = Pi * (i + .5) / 9, d = Pi / 22; const V3 ray[] = {{0, .40 * std::cos(t - d), .40 * std::sin(t - d)}, {0, .86 * std::cos(t), .86 * std::sin(t)}, {0, .40 * std::cos(t + d), .40 * std::sin(t + d)}}; s.Plate(ray, -.01, .05, colour::Brass); } std::vector<V3> disc; for (int i = 0; i <= 16; i++) disc.push_back({0, .40 * std::cos(Pi * i / 16), .40 * std::sin(Pi * i / 16)}); s.Plate(disc, -.01, .08, colour::Brass); }
		{ const Placed c(s, s.at.Moved({0, e * IN, Z}).Turned(-e * Pi / 2)); std::vector<V3> disc; for (int i = 0; i <= 28; i++) disc.push_back({0, R * std::cos(Pi * i / 28), R * std::sin(Pi * i / 28)}); s.Plate(disc, -.03, .0, White); }
		/* Platforms before and behind them, and the name on a board. */
		for (double q : {1.0, -1.0}) { const V3 o[] = {{q * (R - .02), e * 2.9, 0}, {q * (R - .02), e * OUT, 0}, {q * (R + 1.6), e * OUT * .97, 0}, {q * 9.6, e * 3.2, 0}, {q * 9.6, e * 2.9, 0}}; for (double z : {2.62, 2.40}) for (int i = 1; i < 4; i++) { const V3 up{0, 0, z > 2.5 ? 1.0 : -1.0}, d{0, 0, z}; Facing(s, o[0] + d, o[i] + d, o[i + 1] + d, o[0] + d, up, up, up, up, z > 2.5 ? Teak : Black); } for (int i = 1; i < 3; i++) { const V3 a = o[i], b = o[i + 1], n = Norm(V3{(b.y - a.y), -(b.x - a.x), 0} * ((b.y - a.y) * 0 - (b.x - a.x) * e > 0 ? 1.0 : -1.0)); Facing(s, a + V3{0, 0, 2.40}, b + V3{0, 0, 2.40}, b + V3{0, 0, 2.62}, a + V3{0, 0, 2.62}, n, n, n, n, Buff); } const std::vector<V3> rail{o[1] * .985 + V3{0, 0, 2.62}, o[2] * .985 + V3{0, 0, 2.62}, Mix(o[2], o[3], .5) * .985 + V3{0, 0, 2.62}, o[3] * .985 + V3{0, 0, 2.62}}; Railing(s, rail, 1.0, White); s.Beam({q * (R + .6), e * 3.3, .9}, {q * (R + .6), e * (OUT - .2), 2.38}, {1, 0, 0}, .14, .14, White, .02); }
	}
	/* The deck above, with benches. */
	for (double e : {1.0, -1.0}) { std::vector<V3> rail; for (int i = 0; i <= 18; i++) rail.push_back({-15.4 + i * 27.0 / 18, e * 3.0, 4.42}); Railing(s, rail, 1.0, White); }
	{ std::vector<V3> rail; for (int i = 0; i <= 5; i++) rail.push_back({-16.6, -2.0 + i * .8, 4.42}); Railing(s, rail, 1.0, White); for (V3 &v : rail) v.x = 12.8; Railing(s, rail, 1.0, White); }
	for (int i = 0; i < 5; i++) for (double e : {1.0, -1.0}) SeatedRow(s, {-14.6 + i * 1.8, e * 1.35, 4.44}, 1.05, i % 2 ? 1 : -1, r, .55);
	for (int i = 0; i < 2; i++) for (double e : {1.0, -1.0}) SeatedRow(s, {8.6 + i * 1.9, e * 1.3, 4.44}, 1.0, 1, r, .6);
	Awning(s, -15.6, -6.0, 2.75, 6.85, 4.42, .3, 2.35);
	Bridge(s, 3.4, 5.8, 1.5, 4.45, 2.4, 1.75, colour::Oak);
	Funnels(s, p);
	for (double e : {1.0, -1.0}) { Vent(s, {2.3, e * 1.5, 4.44}, .26, 1.5, 0); LifeBoat(s, {-3.2, e * 2.45, 5.55}, 4.6, false, e); LifeRing(s, {-1.0, e * 3.08, 4.95}, e * Pi / 2, .26); }
	Mast(s, {14, 0, 2.0}, 13.4, .17, colour::Oak); Mast(s, {-17.2, 0, 1.9}, 12.6, .15, colour::Oak, false);
	Pennants(s, {14, 0, 14.6}, {.3, 0, 12.4}, 16); Pennants(s, {-.4, 0, 12.4}, {-17.2, 0, 13.8}, 20); Pennants(s, {21.6, 0, 3.7}, {14, 0, 14.6}, 14); Stay(s, {-17.2, 0, 14.2}, {-21.5, 0, 3.2});
	for (double e : {1.0, -1.0}) { Stay(s, {14, 0, 11.4}, {12.4, e * 2.4, 2.6}); Stay(s, {-17.2, 0, 10.8}, {-15.8, e * 2.7, 2.6}); }
	Bows(s, k, 17.5, .75); Anchor(s, k, 19.2, 2.2, .8);
	s.Bar({22.4, 0, 3.45}, {24.0 - 1.2, 0, 3.75}, .10, .05, 10, colour::Brass);
	ShipFlag(s, {-22.2, 0, 3.0}, 2.6, 2.2);
}

/** People and parasols on a sun deck. */
void SunDeck(Shape &s, double x0, double x1, double half, double z, Random &r)
{
	constexpr uint32_t PARASOLS[] = {0xD8433C, 0xF2C230, 0x3D7A9E, 0x4E9A5B};
	for (double x = x0; x < x1; x += 2.6) for (double y = -half; y <= half + .01; y += 2 * half / std::max(1.0, std::floor(2 * half / 2.8))) {
		const double way = r.Chance(.5) ? 1 : -1;
		SeatedRow(s, {x, y, z}, .8, way, r, .6);
		if (!r.Chance(.6)) continue;
		const Paint one = Made(Surface::Cloth, PARASOLS[r.Below(4)], .8), two = Made(Surface::Cloth, 0xFBF6EA, .8);
		const V3 c{x + 1.0, y, z};
		s.Bar(c, c + V3{0, 0, 2.3}, .03, .025, 8, White); s.Lathe(c, {{.26, 0}, {.26, .06}, {.06, .10}}, 14, Grey);
		constexpr int N = 12;
		for (int i = 0; i < N; i++) { const double a = 2 * Pi * i / N, b = 2 * Pi * (i + 1) / N; const V3 t = c + V3{0, 0, 2.38}, p = c + V3{1.15 * std::cos(a), 1.15 * std::sin(a), 1.95}, q = c + V3{1.15 * std::cos(b), 1.15 * std::sin(b), 1.95}; s.Tri(t, p, q, i % 2 ? one : two); const V3 d{0, 0, -.015}; s.Tri(t + d, q + d, p + d, i % 2 ? one : two); }
	}
}
void HouseRails(Shape &s, double x0, double x1, double half, double z, bool front, bool back, double high = 1.0)
{
	auto line = [&](V3 a, V3 b, bool ends) { std::vector<V3> v; const int n = std::max(1, static_cast<int>(std::lround(Len(b - a) / 1.6))); for (int i = 0; i <= n; i++) v.push_back(Mix(a, b, static_cast<double>(i) / n)); Railing(s, v, high, White, 3, ends); };
	for (double k : {1.0, -1.0}) line({x0, k * half, z}, {x1, k * half, z}, true);
	if (front) line({x1, -half, z}, {x1, half, z}, false);
	if (back) line({x0, -half, z}, {x0, half, z}, false);
}

void Gannet(Shape &s)
{
	Random r(9605);
	const ShipPlan &p = PlanOf(Boat::Gannet);
	const Keel k{.length = 57.6, .beam = 10.6, .draught = 2.9, .edge = 3.4, .bow = 1.3, .stern = .4, .rake = 2.4, .over = 1.6, .fore = 17, .aft = 9, .closed = 1, .wall = .9, .full = .1};
	k.Skin(s, {.boot = .35, .line_high = .18, .top_high = .5});
	for (double x = -20; x < 18; x += 2.0) k.Porthole(s, x, 1.75, .19);
	k.Strake(s, -26, 25, .62, .10, Trim);
	DeckHouse(s, {.x0 = -21.5, .x1 = 15.0, .half = 4.45, .z = 2.52, .high = 2.65, .round = 1.6, .window = 2.0, .wide = 1.4, .tall = 1.05, .sill = 1.0, .lip = .3});
	DeckHouse(s, {.x0 = -16, .x1 = 11.6, .half = 3.45, .z = 5.27, .high = 2.6, .round = 1.3, .window = 1.75, .wide = 1.25, .tall = 1.1, .sill = .95, .lip = .5});
	HouseRails(s, -21.2, 14.6, 4.55, 5.30, true, true); HouseRails(s, -15.9, 7.0, 3.75, 7.98, false, true);
	Bridge(s, 7.4, 10.8, 3.0, 8.0, 2.6, 1.3, Trim);
	Funnels(s, p); RadarFoot(s, p.radars[0], 10.6);
	Mast(s, {6.6, 0, 8.0}, 7.6, .16, White);
	for (double e : {1.0, -1.0}) { LifeBoat(s, {1.6, e * 4.2, 6.35}, 5.6, false, e); LifeBoat(s, {-6.2, e * 4.2, 6.35}, 5.6, false, e); Vent(s, {3.2, e * 2.0, 8.02}, .3, 1.3, 0); LifeRing(s, {-12, e * 4.62, 5.85}, e * Pi / 2); LifeRing(s, {9.4, e * 4.62, 5.85}, e * Pi / 2); Stay(s, {6.6, 0, 14.6}, {3.0, e * 3.4, 8.1}); }
	SunDeck(s, -14.6, -6.6, 2.3, 8.02, r);
	DeckStairs(s, {-20.6, 1.4, 5.3}, {-16.8, 1.4, 7.98}, .9, White); DeckStairs(s, {-25.2, -1.4, 2.55}, {-21.9, -1.4, 5.28}, .9, White);
	Pennants(s, {27.0, 0, 5.2}, {6.6, 0, 15.4}, 22); Pennants(s, {6.6, 0, 15.4}, {-24.6, 0, 5.4}, 30);
	Bows(s, k, 20.4, .85); Anchor(s, k, 23.4, 3.2, .95); Bitts(s, {-24.4, 2.4, k.Deck(-24.4)}, 0, .9); Bitts(s, {-24.4, -2.4, k.Deck(-24.4)}, 0, .9);
	ShipFlag(s, {-28.0, 0, 3.7}, 3.0, 2.6);
}

void Albatross(Shape &s)
{
	Random r(9606);
	const ShipPlan &p = PlanOf(Boat::Albatross);
	const Keel k{.length = 107.6, .beam = 17.4, .draught = 5.6, .edge = 6.2, .bow = 2.0, .stern = .2, .rake = 6.5, .over = 2.6, .fore = 32, .aft = 14, .closed = .18, .wall = 1.0, .full = .2};
	k.Skin(s, {.body = White, .top = Livery, .deck = DeckBlue, .boot = .5, .line_high = .9, .top_high = 1.6});
	k.Strake(s, -53, 48, 1.62, .09, Buff);
	for (double x = -44; x < 34; x += 2.4) k.Porthole(s, x, 2.7, .28);
	/* Doors for cars at the stern. */
	s.Box({-53.9, -4.4, 1.5}, {-53.45, 4.4, 5.1}, Grey, .06); for (int i = 0; i < 5; i++) s.Box({-53.98, -4.1 + i * 1.7, 1.7}, {-53.88, -2.7 + i * 1.7, 4.9}, Grey.Times(.85), .02);
	DeckHouse(s, {.x0 = -47, .x1 = 32, .half = 8.05, .z = 5.22, .high = 2.8, .round = 2.8, .window = 2.5, .wide = 1.9, .tall = 1.2, .sill = 1.0, .roof = DeckBlue, .lip = .3});
	DeckHouse(s, {.x0 = -43.5, .x1 = 28.5, .half = 7.3, .z = 8.13, .high = 2.75, .round = 2.6, .window = 2.1, .wide = 1.5, .tall = 1.2, .sill = .95, .roof = DeckBlue, .lip = .7});
	DeckHouse(s, {.x0 = -36, .x1 = 25, .half = 6.2, .z = 11.0, .high = 2.8, .round = 2.4, .window = 2.3, .wide = 1.8, .tall = 1.3, .sill = .9, .roof = Teak, .lip = .6});
	HouseRails(s, -46, 30, 8.2, 8.15, false, true); HouseRails(s, -42.8, 27, 7.85, 11.02, false, true); HouseRails(s, -36, 16, 6.65, 13.92, false, true);
	Bridge(s, 17.5, 24.0, 6.0, 13.95, 2.9, 2.3, Trim);
	/* Round room with a view, behind. */
	DeckHouse(s, {.x0 = -14, .x1 = 6, .half = 4.4, .z = 13.93, .high = 2.7, .round = 2.2, .window = 1.25, .wide = 1.1, .tall = 1.6, .sill = .6, .roof = DeckBlue, .lip = .5});
	s.Lathe({12, 0, 13.93}, {{1.5, 0}, {1.5, 1.2}, {1.25, 1.25}}, 24, White); s.Blob({12, 0, 16.0}, {1.25, 1.25, 1.25}, 28, White);
	Funnels(s, p);
	for (double e : {1.0, -1.0}) s.Beam({-25.8, e * 1.6, 18.6}, {-26.2, e * 5.0, 19.3}, {1, 0, 0}, 1.9, .22, Livery, .06); // Small wings at the funnel.
	RadarFoot(s, p.radars[0], 16.9); RadarFoot(s, p.radars[1], 20.6); Mast(s, {17.2, 0, 13.9}, 7.0, .30, White, false); s.Bar({17.2, 0, 20.5}, {17.2, 0, 26.6}, .10, .05, 10, White); s.Box({16.9, -2.2, 19.6}, {17.5, 2.2, 19.8}, White, .04);
	for (double e : {1.0, -1.0}) { for (double x : {-31.0, -20.0, -9.0, 2.0, 13.0}) LifeBoat(s, {x, e * 7.55, 12.2}, 7.4, true, e); for (double x = -40; x < 28; x += 11.3) LifeRing(s, {x, e * 8.28, 8.75}, e * Pi / 2, .38); }
	SunDeck(s, -34.5, -27.5, 5.0, 13.95, r);
	DeckStairs(s, {-46.6, 3, 8.15}, {-43.0, 3, 11.0}, 1.2, White); DeckStairs(s, {-42.4, -3, 11.02}, {-37.0, -3, 13.9}, 1.2, White);
	Bows(s, k, 41, 1.3); Anchor(s, k, 44.5, 5.4, 1.5); for (double e : {1.0, -1.0}) Bitts(s, {-51, e * 5, k.Deck(-51)}, 0, 1.3);
	Pennants(s, {51, 0, 8.2}, {17.2, 0, 26.2}, 34); Pennants(s, {17.2, 0, 26.2}, {-28, 0, 21.6}, 40);
	ShipFlag(s, {-53.0, 0, 6.3}, 4.4, 4.2);
}

void Skimmer(Shape &s)
{
	Random r(9607);
	const ShipPlan &p = PlanOf(Boat::Skimmer);
	/* The skirt: cloth full of air, in folds. */
	constexpr int N = 96, M = 7;
	auto skirt = [&](int j, int i) {
		const double t = 2 * Pi * j / N, v = i / double(M), c = std::cos(t), q = std::sin(t), e = .42, fold = .10 * std::abs(std::sin(j * Pi / 2)) * (1 - v);
		const double out = .55 * std::sin(Pi * (.25 + .75 * v)) - .15 - fold;
		return V3{(19.2 + out) * std::copysign(std::pow(std::abs(c), e), c), (6.75 + out) * std::copysign(std::pow(std::abs(q), e), q), .03 + v * 1.9};
	};
	for (int j = 0; j < N; j++) for (int i = 0; i < M; i++) { const V3 a = skirt(j, i), b = skirt(j + 1, i), c = skirt(j + 1, i + 1), d = skirt(j, i + 1); V3 n = Norm(Cross(b - a, d - a)); if (Dot(n, V3{a.x * .3, a.y, 0}) < 0) n = -n; Facing(s, a, b, c, d, n, n, n, n, vehicle::Rubber.Times(1.25)); }
	Hull deck; deck.levels = {{1.85, 19.4, -19.4, 6.95, 3.6}, {2.25, 19.4, -19.4, 6.95, 3.6}, {2.35, 19.2, -19.2, 6.75, 3.4}}; deck.Skin(s, [](double z) { return z > 2.24 ? Grey : Buff; });
	Hull b; b.levels = {{2.3, 16.6, -14.0, 5.6, 2.6}, {3.2, 16.8, -14.0, 5.7, 2.7}, {3.45, 16.7, -14.0, 5.7, 2.7}, {5.0, 14.6, -13.6, 5.4, 2.4}}; b.Top(.55, 1.6, 5);
	b.Skin(s, [](double z) { return z < 3.2 ? Livery : Trim; });
	b.Band(s, 3.22, 3.42, .012, Buff);
	for (double k : {1.0, -1.0}) { for (int i = 0; i < 10; i++) b.Window(s, k, -9.2 + i * 2.05, -7.6 + i * 2.05, 3.75, 4.75, .22, White); Doorway(s, b, k, -11.6, 1.1, 2.6, 4.7); }
	for (int i = -2; i <= 2; i++) b.EndWindow(s, false, i * 1.25 - .52, i * 1.25 + .52, 3.75, 4.8, .15, White);
	Bridge(s, 8.6, 12.0, 2.3, 5.45, 2.2, 0, Livery);
	RadarFoot(s, p.radars[0], 7.7);
	for (const V3 &w : p.screws) {
		/* A ring around the propeller, on a foot, with rudders behind it. */
		const Placed c(s, FaceForward(s.at.Moved(w)));
		s.Lathe({0, 0, -.9}, {{2.50, 0}, {2.72, .05}, {2.84, .35}, {2.84, .8}, {2.70, 1.7}, {2.62, 1.8}, {2.52, 1.7}, {2.48, .9}, {2.50, 0}}, 48, Livery);
		s.Lathe({0, 0, -.75}, {{0, -.55}, {.25, -.4}, {.42, 0}, {.42, .45}, {0, .5}}, 20, White);
		for (int i = 0; i < 4; i++) { const double a = Pi / 4 + i * Pi / 2; s.Beam({.38 * std::cos(a), .38 * std::sin(a), -.6}, {2.52 * std::cos(a), 2.52 * std::sin(a), -.6}, {0, 0, 1}, .4, .10, White, .02); }
	}
	for (const V3 &w : p.screws) { s.Beam({w.x, w.y, 5.0}, {w.x, w.y, w.z - 2.6}, {1, 0, 0}, 1.7, .55, White, .1); for (double y : {-1.0, 0.0, 1.0}) s.Box({w.x - 2.3, w.y + y - .05, w.z - 2.1}, {w.x - 1.1, w.y + y + .05, w.z + 2.1}, y == 0 ? Livery : White, .03); for (double z : {-2.12, 2.12}) s.Box({w.x - 2.0, w.y - 1.2, w.z + z - .06}, {w.x - .7, w.y + 1.2, w.z + z + .06}, White, .02); }
	std::vector<V3> rail; for (int i = 0; i <= 20; i++) rail.push_back({-15 + i * 1.45, 6.45, 2.33}); Railing(s, rail, .95, White, 2); for (V3 &v : rail) v.y = -v.y; Railing(s, rail, .95, White, 2);
	for (double k : {1.0, -1.0}) { LifeRing(s, {4, k * 5.55, 3.0}, k * Pi / 2, .26); s.Lathe({17.6, k * 2.4, 2.3}, {{.75, 0}, {.75, .4}, {.62, .45}, {.60, .2}, {0, .2}}, 22, White); }
	s.Bar({8, 0, 7.5}, {8, 0, 9.0}, .07, .04, 10, White);
	ShipFlag(s, {-18.6, 0, 2.3}, 2.2, 1.8);
	for (int i = 0; i < 4; i++) Vent(s, {-4.0 + i * 2.6, (i % 2 ? 1 : -1) * 2.6, 5.45}, .22, .25, 0);
	(void)r;
	/* On the roof: two broad stripes, windows for light, rafts in barrels and a rail. On its sides: the bird that skims over the water. */
	for (double e : {1.0, -1.0}) {
		s.Box({-12.6, e * 2.15 - .28, 5.50}, {7.8, e * 2.15 + .28, 5.575}, Livery, .01); s.Box({-12.6, e * 1.66 - .07, 5.50}, {7.8, e * 1.66 + .07, 5.572}, Buff, .01);
		std::vector<V3> edge; for (int i = 0; i <= 14; i++) edge.push_back({-12.4 + i * 1.42, e * 3.7, 5.50}); Railing(s, edge, .85, White, 2);
		for (double x : {-10.2, -3.4, 4.6}) {
			const Placed lie(s, FaceForward(s.at.Moved({x, e * 3.05, 5.98}))); s.Lathe({0, 0, -.75}, {{0, 0}, {.26, .02}, {.34, .10}, {.34, 1.40}, {.26, 1.48}, {0, 1.50}}, 20, White);
			for (double z : {-.42, .42}) s.Lathe({0, 0, z}, {{.338, -.05}, {.352, -.05}, {.352, .05}, {.338, .05}}, 20, Made(Surface::Metal, 0xC23B2C, .5));
		}
		for (double x : {-10.2, -3.4, 4.6}) for (double q : {-.45, .45}) s.Box({x + q - .06, e * 3.05 - .30, 5.52}, {x + q + .06, e * 3.05 + .30, 5.74}, Grey, .01);
		Bitts(s, {15.8, e * 5.0, 2.34}, 0, .7); Bitts(s, {-17.2, e * 4.2, 2.34}, 0, .7);
	}
	for (int i = 0; i < 7; i++) { const double x = -11.2 + i * 2.6; s.Box({x - .85, -.85, 5.50}, {x + .85, .85, 5.70}, White, .04); s.Box({x - .70, -.70, 5.68}, {x + .70, .70, 5.735}, colour::Glass, .02); s.Box({x - .03, -.72, 5.69}, {x + .03, .72, 5.76}, White, .008); }
	{
		Painting side = PaintingOn(b, .4); side.lift = .02;
		side.Swift(s, {12.75, 4.25, 0}, 2.2, .12, Livery);
		b.Band(s, 4.86, 4.95, .014, Livery);
		for (double k : {1.0, -1.0}) for (int i = 0; i < 12; i++) b.Side(s, k, -10.4 + i * 2.05, -10.36 + i * 2.05, 2.5, 3.2, 0, .012, Livery.Times(.72));
	}
	for (int i = 0; i < 22; i++) for (double k : {1.0, -1.0}) { const double x = -15.6 + i * 1.46; s.Box({x - .05, k * 7.0 - .115, .42}, {x + .05, k * 7.0 + .115, 1.86}, vehicle::Rubber.Times(2.2), .02); } // Straps of the skirt.
}

/** Paint on the hull of a ship. */
Painting OnHull(const Keel &k, double step)
{
	Painting p; p.step = step; p.lift = .03;
	p.on = [&k](double x, double z, double side, V3 *out) { *out = k.Out(x, z, side); return k.On(x, z, side); };
	return p;
}
/** Marks that say how deep the ship lies in the water. */
void DepthMarks(Shape &s, const Painting &side, double x, double z0, double z1)
{
	for (double z = z0; z < z1; z += .5) { const V3 mark[] = {{x - .28, z, .07}, {x + (int(z / .5) % 2 ? .10 : .28), z, .07}}; side.Line(s, mark, White); }
	const V3 post[] = {{x - .36, z0 - .1, .035}, {x - .36, z1 - .1, .035}}; side.Line(s, post, White);
}
/** Door in the hull with a ladder of rope for the pilot. */
void PilotDoor(Shape &s, const Painting &side, double x, double z)
{
	const V3 door[] = {{x, z, .62}, {x, z + 1.9, .62}}; side.Line(s, door, Livery.Times(.62));
	Painting over = side; over.lift += .02;
	for (double e : {-.62, .62}) { const V3 post[] = {{x + e, z - .06, .06}, {x + e, z + 1.96, .06}}; over.Line(s, post, White); }
	for (double q : {z - .03, z + 1.93}) { const V3 bar[] = {{x - .66, q, .06}, {x + .66, q, .06}}; over.Line(s, bar, White); }
	for (double e : {-.22, .22}) { const V3 rope[] = {{x + e, .75, .025}, {x + e, z, .025}}; over.Line(s, rope, Teak); }
	for (double q = .85; q < z; q += .32) { const V3 step[] = {{x - .24, q, .035}, {x + .24, q, .035}}; over.Line(s, step, Teak); }
}

/** Mast with booms, for ships that load with their own ropes. */
void Derrick(Shape &s, double x, double z, double high, double reach, double half, bool both)
{
	for (double k : {1.0, -1.0}) s.Bar({x, k * half, z}, {x, k * half * .35, z + high * .78}, .20, .15, 12, Buff);
	s.Box({x - .2, -half * .8, z + high * .74}, {x + .2, half * .8, z + high * .80}, Buff, .03); s.Bar({x, 0, z + high * .78}, {x, 0, z + high}, .10, .05, 10, Buff); s.Blob({x, 0, z + high}, {.1, .1, .1}, 8, colour::Brass);
	for (double way : {1.0, -1.0}) {
		if (!both && way < 0) continue;
		for (double k : {1.0, -1.0}) { const V3 a{x + way * .3, k * half * .85, z + 1.3}, b{x + way * reach, k * half * .55, z + 4.6}; s.Bar(a, b, .11, .08, 10, Buff); Stay(s, {x, k * half * .5, z + high * .77}, b); Stay(s, b, b - V3{0, 0, 1.6}); s.Blob(b - V3{0, 0, 1.7}, {.13, .08, .18}, 8, Black); }
	}
	for (double k : {1.0, -1.0}) Winch(s, {x, k * half * .45, z}, 0, .8);
}

/** A house at the stern in floors, each a bit smaller, with the bridge on top. */
void SternHouse(Shape &s, double x0, double x1, double half, double z, int floors, double high, double wing, const Paint &roof, bool holes)
{
	for (int i = 0; i < floors; i++) {
		const double in = i * .012 * (x1 - x0) * 3, b = x0 + in * 1.2, f = x1 - i * .35, h = half - i * .12;
		DeckHouse(s, {.x0 = b, .x1 = f, .half = h, .z = z, .high = high, .round = .7, .window = holes ? 1.5 : 1.75, .wide = .95, .tall = .95, .sill = 1.0, .holes = holes, .roof = roof, .lip = .45});
		if (i + 1 < floors) { HouseRails(s, b - .2, f + .1, h + .28, z + high + .12, false, true); }
		z += high + .12;
	}
	const double f = x1 - floors * .35 - .1, w = half - floors * .12;
	Bridge(s, f - std::min(6.0, (x1 - x0) * .36), f, w - .35, z + .02, high, wing, Trim);
	HouseRails(s, x0 + 1, f - std::min(6.0, (x1 - x0) * .36) - .3, w, z + .03, false, true);
}

void Walrus(Shape &s)
{
	Random r(9608);
	const ShipPlan &p = PlanOf(Boat::Walrus);
	const Keel k{.length = 55.6, .beam = 10.6, .draught = 2.9, .edge = 3.3, .bow = 1.0, .stern = .5, .rake = .8, .over = 2.2, .fore = 13, .aft = 10, .closed = 1, .wall = .9, .full = .45};
	k.Skin(s, {.body = Black, .top = Livery, .deck = Rust, .boot = .4, .line_high = .18, .top_high = .55});
	k.Raise(s, 19.5, 28, 1.15, Livery, Teak, White); k.Raise(s, -28, -12.6, 1.15, White, Teak, White);
	DeckRails(s, k, 19.7, 26.8, 1.15, .95, White); DeckRails(s, k, -26.8, -12.8, 1.15, .95, White);
	for (const Hold &h : p.holds) Hatch(s, h.x0, h.x1, h.half, h.z, 1.1, Rust);
	Derrick(s, 2.7, 2.4, 12.4, 7.2, 2.6, true);
	SternHouse(s, -23.6, -13.6, 3.7, 4.5, 1, 2.6, 1.2, Teak, true);
	Funnels(s, p);
	for (double e : {1.0, -1.0}) { Vent(s, {-17.7, e * 1.9, 7.3}, .32, 1.9, 0); LifeBoat(s, {-21.4, e * 3.6, 8.2}, 5.0, false, e); LifeRing(s, {-19, e * 4.0, 5.6}, e * Pi / 2); for (double x = 6; x < 17; x += 5) Stay(s, {2.7, e * 1.0, 11.8}, {2.7 + (x - 6) * .3 + 1, e * 4.9, 3.3}); }
	Winch(s, {23.0, 0, 4.75}, 0, 1.0); for (double e : {1.0, -1.0}) { Bitts(s, {21.0, e * 2.6, 4.6}, 0, .9); Bitts(s, {-25.4, e * 2.0, 4.75}, 0, .9); }
	Anchor(s, k, 23.6, 3.1, 1.0);
	for (double x = -22; x < -13; x += 1.9) k.Porthole(s, x, 2.1, .18);
	DeckStairs(s, {-10.4 - .2, 4.0, 2.42}, {-12.7, 4.0, 4.45}, .8, White);
	Stay(s, {2.7, 0, 14.6}, {26.6, 0, 5.6}); Stay(s, {2.7, 0, 14.6}, {-14.4, 0, 9.8});
	for (int i = 0; i < 4; i++) { const double y = (i < 2 ? 1 : -1) * 4.2; s.Lathe({-1.0 + (i % 2) * 3.5, y, 2.4}, {{.26, 0}, {.32, .22}, {.33, .45}, {.32, .68}, {.27, .90}, {0, .90}}, 18, colour::Oak); }
	s.Bar({24.8, 0, 4.7}, {24.8, 0, 8.4}, .09, .05, 10, Buff); s.Blob({24.8, 0, 8.45}, {.10, .10, .14}, 10, colour::Light);
	Pots(s, {-13.4, -2.6, 7.30}, 1, .5, r);
	ShipFlag(s, {-26.8, 0, 4.9}, 3.0, 2.5);
}

void Narwhal(Shape &s)
{
	const ShipPlan &p = PlanOf(Boat::Narwhal);
	const Keel k{.length = 97.6, .beam = 17.4, .draught = 5.7, .edge = 5.4, .bow = 1.8, .stern = .7, .rake = 4.0, .over = 3.2, .fore = 24, .aft = 16, .closed = 1, .wall = 1.0, .full = .4};
	k.Skin(s, {.deck = Rust, .boot = .6, .line_high = .3, .top_high = .6});
	k.Raise(s, 37.5, 49, 2.2, Livery, Rust, White); k.Raise(s, -49, -24.5, 1.6, White, Rust, White);
	DeckRails(s, k, 37.8, 47.2, 2.2, 1.0, White); DeckRails(s, k, -47.4, -24.8, 1.6, 1.0, White);
	for (const Hold &h : p.holds) Hatch(s, h.x0, h.x1, h.half, h.z, 1.1, Rust.Times(1.15));
	for (const V3 &c : p.cranes) { s.Lathe({c.x, c.y, 4.4}, {{1.15, 0}, {1.15, .3}, {.85, .5}, {.80, c.z - 4.4 - .35}, {1.0, c.z - 4.4 - .2}, {1.0, c.z - 4.4}, {0, c.z - 4.4}}, 24, White); for (double z = 4.9; z < c.z - .4; z += .35) s.Bar({c.x - .16, 1.0, z}, {c.x + .16, 1.0, z}, .022, .022, 6, Grey); for (double e : {1.0, -1.0}) Winch(s, {c.x, e * 6.2, 4.4}, 0, .9); }
	SternHouse(s, -43.6, -26.4, 7.2, 7.05, 2, 2.8, 1.6, Teak, false);
	Funnels(s, p); RadarFoot(s, p.radars[0], 15.8);
	Mast(s, {-31.2, 0, 15.6}, 9.6, .22, White);
	for (double e : {1.0, -1.0}) { LifeBoat(s, {-38.4, e * 7.3, 11.4}, 7.0, false, e); Vent(s, {-35.8, e * 3.2, 12.95}, .42, 1.8, 0); LifeRing(s, {-30, e * 7.75, 10.6}, e * Pi / 2, .38); Bitts(s, {40.5, e * 4.5, 8.05}, 0, 1.3); Bitts(s, {-46, e * 4, 7.35}, 0, 1.3); DeckStairs(s, {-22.6, e * 7.0, 4.42}, {-24.6, e * 7.0, 7.0}, .9, White); }
	Winch(s, {42.5, 0, 8.15}, 0, 1.5); Anchor(s, k, 41.5, 5.0, 1.6);
	for (double x = -42; x < -26; x += 2.4) k.Porthole(s, x, 3.7, .24);
	Mast(s, {44.8, 0, 8.3}, 7.5, .18, Buff);
	Stay(s, {-31.2, 0, 24.8}, {-39.8, 0, 20}); Stay(s, {44.8, 0, 15.6}, {21.5, 0, 14.0});
	ShipFlag(s, {-47.6, 0, 7.6}, 4.0, 3.8);
}

void BlueWhale(Shape &s)
{
	const ShipPlan &p = PlanOf(Boat::BlueWhale);
	const Keel k{.length = 184.4, .beam = 25.4, .draught = 8.4, .edge = 7.5, .bow = 1.6, .stern = .3, .rake = 5, .over = 4.5, .fore = 30, .aft = 24, .closed = .35, .wall = 1.1, .full = .9};
	k.Skin(s, {.deck = Rust, .boot = .9, .line_high = .45, .top_high = .5});
	k.Raise(s, 79.5, 93, 2.4, Livery, Rust, White);
	DeckRails(s, k, 79.8, 90.6, 2.4, 1.1, White); DeckRails(s, k, -91, -56, 0, .5, White);
	for (const Hold &h : p.holds) { Hatch(s, h.x0, h.x1, h.half, h.z, 1.1, Rust.Times(1.18)); for (double e : {1.0, -1.0}) { s.Box({h.x1 + .5, e * 5 - .7, h.z}, {h.x1 + 2.2, e * 5 + .7, h.z + 1.7}, Rust.Times(1.1), .06); Vent(s, {h.x1 + 1.3, e * 8.4, h.z}, .36, 1.4, 0); } }
	/* Pipes and a path along both sides. */
	for (double e : {1.0, -1.0}) for (int i = 0; i < 3; i++) s.Bar({-54, e * (9.7 + i * .42), 6.75}, {78, e * (9.7 + i * .42), 6.75}, .13, .13, 8, i == 0 ? Made(Surface::Metal, 0xC23B2C, .5) : i == 1 ? Buff : Grey);
	for (double x = -50; x < 78; x += 6) for (double e : {1.0, -1.0}) s.Box({x - .1, e * 10.1 - .75, 6.4}, {x + .1, e * 10.1 + .75, 6.66}, Grey, .02);
	SternHouse(s, -82, -62, 10.8, 6.45, 6, 2.8, 1.6, DeckBlue, false);
	Funnels(s, p); RadarFoot(s, p.radars[0], 26.9); Mast(s, {-67, 0, 26.8}, 4.3, .32, White, false); s.Bar({-67, 0, 31.2}, {-67, 0, 34.2}, .10, .05, 10, White); s.Box({-67.3, -2.6, 29.4}, {-66.7, 2.6, 29.6}, White, .04); RadarFoot(s, p.radars[1], 30.9);
	for (double e : {1.0, -1.0}) { LifeRing(s, {-70, e * 11.2, 10.2}, e * Pi / 2, .45); LifeBoat(s, {-74, e * 11.6, 13.4}, 8.4, true, e); Bitts(s, {-87, e * 8, 6.6}, 0, 1.7); Bitts(s, {82.5, e * 6, 11}, 0, 1.7); }
	{
		/* A whale on its hull: folds below its mouth, an eye, a wave along the side and the tail behind. */
		const Painting side = OnHull(k, 2.2);
		for (int i = 0; i < 5; i++) { const double z = 1.55 + i * .52; const V3 fold[] = {{84.0 - i * .4, z + .25, .02}, {78, z + .06, .13}, {66, z, .15}, {54 - i * 2.0, z, .12}, {44 - i * 3.0, z + .10, .02}}; side.Line(s, fold, White); }
		const V3 mouth[] = {{85.6, 4.75, .05}, {80, 4.35, .13}, {72, 4.25, .15}, {66, 4.45, .14}, {62.5, 5.05, .04}}; side.Line(s, mouth, White);
		side.Spot(s, {66.5, 5.75, 0}, .95, .62, White, 0, 24);
		Painting over = side; over.lift = .06; over.Spot(s, {66.8, 5.75, 0}, .46, .46, Black, 0, 20); over.lift = .09; over.Spot(s, {66.98, 5.92, 0}, .14, .14, White, 0, 12);
		std::vector<V3> wave; for (int i = 0; i <= 60; i++) { const double x = -58 + i * 1.62; wave.push_back({x, 3.55 + .55 * std::sin(i * .42), .16 * std::sin(Pi * std::clamp(i / 60.0, .02, .98)) + .03}); } side.Line(s, wave, White);
		for (double e : {1.0, -1.0}) { const V3 fluke[] = {{-66.5 - (e > 0 ? 0 : 2.6), 3.9, .30}, {-69.0, 4.2 + e * .25, .55}, {-71.4, 4.3 + e * .95, .52}, {-73.6, 4.35 + e * 1.55, .30}, {-75.4, 4.4 + e * 1.75, .02}}; side.Line(s, fluke, White); }
		{ const V3 stem[] = {{-59.5, 3.55, .06}, {-63, 3.7, .24}, {-67.5, 4.0, .48}}; side.Line(s, stem, White); }
		DepthMarks(s, side, -82.5, 1.3, 5.8); DepthMarks(s, side, 0, 1.3, 2.7); PilotDoor(s, side, -46, 5.0);
		for (double x = -81; x < -61; x += 2.4) k.Porthole(s, x, 6.6, .26);
		for (double x : {-40.0, 20.0, 50.0}) { const V3 tug[] = {{x - .5, 6.5, .05}, {x, 5.7, .42}}; side.Line(s, tug, White); } // Where tugs may push.
	}
	Winch(s, {85.0, 2.4, 11.05}, 0, 1.8); Winch(s, {85.0, -2.4, 11.05}, 0, 1.8); Anchor(s, k, 80, 6.6, 2.2);
	Mast(s, {87.5, 0, 11.3}, 10, .26, White);
	ShipFlag(s, {-91.0, 0, 7.8}, 5.5, 5.2);
}

/** Pipes on the deck of a tanker, with wheels to close them. */
void DeckPipes(Shape &s, double x0, double x1, double z, double half, double q, int many)
{
	const Paint reds = Made(Surface::Metal, 0xC8503C, .5), white = White.Times(.92);
	for (int i = 0; i < many; i++) { const double y = (i - (many - 1) / 2.0) * q * 2.9; s.Bar({x0, y, z + .55}, {x1, y, z + .55}, q, q, 12, i % 2 ? white : Buff); }
	for (double x = x0 + 1; x < x1; x += 5) s.Box({x - .10, -many * q * 1.5, z}, {x + .10, many * q * 1.5, z + .55 - q * .8}, Grey, .02);
	/* Where hoses are joined: pipes to both sides, in the middle of the ship. */
	const double m = (x0 + x1) / 2;
	for (int i = 0; i < many; i++) { const double x = m + (i - (many - 1) / 2.0) * q * 5; s.Bar({x, -half, z + .95}, {x, half, z + .95}, q, q, 12, reds); for (double e : {1.0, -1.0}) { const Placed w(s, AlongY(s.at.Moved({x, e * half, z + .95}))); s.Lathe({0, 0, -.06}, {{0, 0}, {q * 1.6, 0}, {q * 1.6, .12}, {0, .12}}, 16, Grey); } const V3 v{x, half * .72, z + .95}; s.Bar(v, v + V3{0, 0, .55}, .05, .05, 8, Grey); s.Lathe(v + V3{0, 0, .5}, {{.10, 0}, {.26, .02}, {.26, .07}, {.10, .06}}, 16, reds); }
	for (double e : {1.0, -1.0}) s.Box({m - many * q * 3.2, e * (half - .9) - .6, z + .02}, {m + many * q * 3.2, e * (half - .9) + .6, z + .16}, Black, .03);
}
void TankLids(Shape &s, double x0, double x1, double y, double z, double r, int many)
{
	for (int i = 0; i < many; i++) for (double e : {1.0, -1.0}) { const V3 c{x0 + (x1 - x0) * (i + .5) / many, e * y, z}; s.Lathe(c, {{r, 0}, {r, .65}, {r * 1.12, .68}, {r * 1.12, .80}, {r * .7, .92}, {0, .95}}, 22, White); s.Bar(c + V3{r * .7, 0, .85}, c + V3{r * 1.4, 0, .85}, .04, .04, 6, Grey); for (int j = 0; j < 6; j++) { const double a = Pi / 3 * j; s.Blob(c + V3{r * 1.12 * std::cos(a), r * 1.12 * std::sin(a), .74}, {.06, .06, .08}, 6, Grey); } }
}
/** Path on posts from the house to the bow. */
void Catwalk(Shape &s, double x0, double x1, double y, double z, double foot)
{
	const int n = static_cast<int>((x1 - x0) / 2.4);
	s.Box({x0, y - .55, z - .07}, {x1, y + .55, z}, Teak, .01);
	for (double e : {1.0, -1.0}) { std::vector<V3> rail; for (int i = 0; i <= n; i++) rail.push_back({x0 + (x1 - x0) * i / n, y + e * .52, z}); Railing(s, rail, 1.0, White); }
	for (int i = 0; i <= n; i += 2) for (double e : {1.0, -1.0}) { const double x = x0 + (x1 - x0) * i / n; s.Bar({x, y + e * .45, foot}, {x, y + e * .45, z - .05}, .05, .05, 8, White); }
}

void Herring(Shape &s)
{
	const ShipPlan &p = PlanOf(Boat::Herring);
	const Keel k{.length = 53.6, .beam = 10.6, .draught = 2.9, .edge = 3.0, .bow = .9, .stern = .5, .rake = .9, .over = 2.2, .fore = 13, .aft = 10, .closed = 1, .wall = .25, .full = .45};
	k.Skin(s, {.top = Buff, .deck = Sea, .boot = .4, .line_high = .18, .top_high = .3});
	k.Raise(s, 18.5, 27, 1.4, Livery, Teak, White); k.Raise(s, -27, -11.6, 1.4, White, Teak, White);
	DeckRails(s, k, 18.7, 25.8, 1.4, .95, White); DeckRails(s, k, -25.8, -11.8, 1.4, .95, White); DeckRails(s, k, -11.4, 18.3, 0, .9, White);
	s.Box({-10.6, -3.4, 2.7}, {17.4, 3.4, 3.4}, Sea.Times(1.12), .08);
	TankLids(s, -10, 17, 2.2, 3.4, .75, 4); DeckPipes(s, -10, 16.5, 3.4, 4.6, .15, 2);
	Catwalk(s, -11.5, 18.4, 0, 4.7, 3.35);
	Mast(s, {6, 0, 3.4}, 12.0, .18, Buff); s.Bar({6.2, .75, 5.0}, {12.5, 1.6, 8.2}, .10, .07, 10, Buff); Stay(s, {6, 0, 12}, {12.4, 1.6, 8.2}); Stay(s, {12.4, 1.6, 8.2}, {12.4, 1.6, 6.4}); s.Blob({12.4, 1.6, 6.3}, {.12, .08, .17}, 8, Black);
	SternHouse(s, -22.8, -12.6, 3.7, 4.42, 1, 2.45, 1.1, Teak, true);
	Funnels(s, p);
	for (double e : {1.0, -1.0}) { Vent(s, {-16.9, e * 1.9, 7.0}, .32, 1.9, 0); LifeBoat(s, {-20.6, e * 3.6, 7.9}, 5.0, false, e); LifeRing(s, {-18.4, e * 4.0, 5.5}, e * Pi / 2); Bitts(s, {20.2, e * 2.6, 4.75}, 0, .9); Bitts(s, {-24.4, e * 2.0, 4.8}, 0, .9); Stay(s, {6, 0, 12}, {5, e * 4.9, 3.0}); }
	Winch(s, {22.0, 0, 4.85}, 0, 1.0); Anchor(s, k, 22.6, 2.8, 1.0);
	for (double x = -21; x < -12; x += 1.9) k.Porthole(s, x, 1.7, .18);
	Stay(s, {6, 0, 15.2}, {25.6, 0, 5.3}); Stay(s, {6, 0, 15.2}, {-13.6, 0, 9.4});
	ShipFlag(s, {-25.8, 0, 4.8}, 3.0, 2.5);
}

void Sturgeon(Shape &s)
{
	const ShipPlan &p = PlanOf(Boat::Sturgeon);
	const Keel k{.length = 123.6, .beam = 17.4, .draught = 5.8, .edge = 4.8, .bow = 1.4, .stern = .6, .rake = 3.5, .over = 3.5, .fore = 24, .aft = 18, .closed = .35, .wall = .3, .full = .75};
	k.Skin(s, {.deck = Sea, .boot = .6, .line_high = .3, .top_high = .3});
	k.Raise(s, 50, 62, 2.4, Livery, Sea, White); k.Raise(s, -62, -35.5, 2.4, White, Sea, White);
	DeckRails(s, k, 50.3, 60, 2.4, 1.0, White); DeckRails(s, k, -60, -35.8, 2.4, 1.0, White); DeckRails(s, k, -35, 49.6, 0, 1.0, White);
	TankLids(s, -34, 49, 5.2, 4.5, 1.0, 9); DeckPipes(s, -34, 48, 4.5, 7.8, .24, 4);
	Catwalk(s, -35.4, 50, 0, 6.9, 4.5);
	for (double x = -28; x < 48; x += 15) { s.Bar({x, 3.4, 4.5}, {x, 3.4, 9.5}, .12, .10, 10, White); s.Lathe({x, 3.4, 9.4}, {{.25, 0}, {.25, .3}, {0, .4}}, 12, White); }
	/* Two small cranes that lift the hoses. */
	for (double e : {1.0, -1.0}) { const V3 c{4, e * 5.6, 4.5}; s.Lathe(c, {{.75, 0}, {.55, .3}, {.50, 5}, {.7, 5.1}, {.7, 5.5}, {0, 5.6}}, 18, Buff); s.Beam(c + V3{.2, 0, 5.2}, c + V3{8.6, 0, 6.8}, {0, 1, 0}, .5, .5, Buff, .05); s.Bar(c + V3{.7, 0, 3}, c + V3{4.2, 0, 5.7}, .12, .10, 10, Grey); Stay(s, c + V3{8.5, 0, 6.6}, c + V3{8.5, 0, 4.2}); s.Blob(c + V3{8.5, 0, 4.0}, {.2, .14, .26}, 10, Black); }
	SternHouse(s, -56.5, -38, 7.3, 7.3, 3, 2.75, 1.5, Sea, false);
	Funnels(s, p); RadarFoot(s, p.radars[0], 18.8); Mast(s, {-43.5, 0, 18.6}, 3.9, .28, White, false); s.Bar({-43.5, 0, 22.5}, {-43.5, 0, 26.6}, .10, .05, 10, White); s.Box({-43.8, -2, 20.6}, {-43.2, 2, 20.8}, White, .04);
	for (double e : {1.0, -1.0}) { LifeBoat(s, {-50.5, e * 7.5, 14.6}, 7.4, true, e); LifeRing(s, {-42, e * 7.8, 10.8}, e * Pi / 2, .4); Bitts(s, {52.8, e * 4.5, 7.75}, 0, 1.4); Bitts(s, {-58.5, e * 4.4, 7.7}, 0, 1.4); Vent(s, {-46.6, e * 3.4, 15.9}, .4, 1.6, 0); }
	{
		/* The row of plates that a sturgeon has along its side, with its eye and its barbels in front. */
		const Painting side = OnHull(k, 1.6);
		Painting over = side; over.lift = .05;
		for (int i = 0; i < 24; i++) {
			const double x = -37 + i * 3.55, q = .55 + .45 * std::sin(Pi * (i + 2) / 27.0);
			const V3 plate[] = {{x + 1.45 * q, 2.75, 0}, {x, 2.75 + .72 * q, 0}, {x - 1.45 * q, 2.75, 0}, {x, 2.75 - .72 * q, 0}}, heart[] = {{x + .80 * q, 2.75, 0}, {x, 2.75 + .38 * q, 0}, {x - .80 * q, 2.75, 0}, {x, 2.75 - .38 * q, 0}};
			side.Patch(s, {x, 2.75, 0}, plate, White); over.Patch(s, {x, 2.75, 0}, heart, Livery.Times(.78));
		}
		side.Spot(s, {51.2, 3.55, 0}, .52, .40, White, 0, 20); over.Spot(s, {51.35, 3.55, 0}, .26, .26, Black, 0, 16);
		for (int i = 0; i < 3; i++) { const V3 barbel[] = {{56.5 - i * 1.3, 2.4, .09}, {56.2 - i * 1.3, 1.9, .06}, {55.5 - i * 1.3, 1.25, .01}}; side.Line(s, barbel, White); }
		DepthMarks(s, side, -54.6, 1.0, 4.0); DepthMarks(s, side, 4, 1.0, 1.9); PilotDoor(s, side, -45.5, 2.6);
	}
	Winch(s, {55, 0, 7.95}, 0, 1.6); Anchor(s, k, 54, 4.6, 1.7); Mast(s, {57.4, 0, 8.1}, 8, .2, White);
	for (double x = -54; x < -37; x += 2.4) k.Porthole(s, x, 3.2, .26);
	ShipFlag(s, {-61, 0, 7.6}, 4.4, 4.0);
}

/* ---- What moves. ---- */

void PaddleWheel(Shape &s)
{
	/* It turns around y. */
	const Placed w(s, AlongY(s.at));
	const Paint red = Made(Surface::Metal, 0xC23B2C, .5);
	s.Lathe({0, 0, -1.0}, {{0, 0}, {.16, 0}, {.16, 2.0}, {0, 2.0}}, 14, Black);
	for (double z : {-.72, .72}) {
		s.Lathe({0, 0, z - .06}, {{.42, 0}, {.42, .12}, {0, .12}}, 18, Black);
		for (double q : {1.75, 2.35}) { std::vector<V3> ring; for (int i = 0; i <= 40; i++) { const double a = 2 * Pi * i / 40; ring.push_back({q * std::cos(a), q * std::sin(a), z}); } s.Tube(ring, .05, .05, 6, red); }
		for (int i = 0; i < 12; i++) { const double a = 2 * Pi * i / 12; s.Bar({.38 * std::cos(a), .38 * std::sin(a), z}, {2.62 * std::cos(a), 2.62 * std::sin(a), z}, .05, .04, 8, red, false); }
	}
	for (int i = 0; i < 12; i++) { const double a = 2 * Pi * i / 12, c = std::cos(a), q = std::sin(a); s.Beam({2.36 * c, 2.36 * q, -.95}, {2.36 * c, 2.36 * q, .95}, {c, q, 0}, .62, .06, colour::Oak, .01); }
}
void AirScrew(Shape &s)
{
	/* It turns around x. */
	const Placed w(s, FaceForward(s.at));
	s.Lathe({0, 0, -.2}, {{.30, 0}, {.32, .3}, {.22, .55}, {0, .72}}, 20, Livery);
	for (int i = 0; i < 4; i++) {
		const double a = Pi / 2 * i; const V3 out{std::cos(a), std::sin(a), 0}, side{-std::sin(a), std::cos(a), 0};
		constexpr int N = 8;
		auto at = [&](int j, double e, double lift) { const double t = j / double(N), q = .25 + (AIR_SCREW_R - .25) * t, wide = .16 + .20 * std::sin(Pi * std::min(1.0, t * .8 + .15)), twist = .9 - .6 * t; const V3 way = side * std::cos(twist) + V3{0, 0, std::sin(twist)}, up = Cross(out, way); return out * q + way * (e * wide) + up * lift; };
		for (int j = 0; j < N; j++) for (double f : {1.0, -1.0}) { const V3 p0 = at(j, -1, f * .015), p1 = at(j + 1, -1, f * .015), p2 = at(j + 1, 1, f * .015), p3 = at(j, 1, f * .015); V3 n = Norm(Cross(p1 - p0, p3 - p0)); if (Dot(n, at(j, 0, f) - at(j, 0, 0)) < 0) n = -n; Facing(s, p0, p1, p2, p3, n, n, n, n, j >= N - 1 ? Made(Surface::Plain, 0xF2C230, .5) : Black); }
	}
}
void Radar(Shape &s)
{
	s.Lathe({0, 0, 0}, {{.14, 0}, {.14, .10}, {0, .11}}, 14, Grey);
	s.Box({-.08, -.85, .10}, {.10, .85, .30}, White, .04); s.Box({.095, -.75, .14}, {.115, .75, .26}, Livery, .01);
}
void ShipCrane(Shape &s)
{
	/* Turns around z. Its arm lies along x. */
	s.Lathe({0, 0, 0}, {{1.0, 0}, {1.0, .25}, {0, .25}}, 24, Grey);
	Hull c; c.levels = {{.22, .95, -1.35, .95, .15}, {2.6, .95, -1.35, .95, .15}, {3.6, .15, -1.25, .8, .12}};
	c.Skin(s, [](double) { return Buff; });
	c.EndWindow(s, false, -.55, .55, 1.0, 2.2, .08, White); for (double k : {1.0, -1.0}) c.Window(s, k, -.4, .6, 1.0, 2.2, .08, White);
	s.Box({-1.8, -.7, .5}, {-1.3, .7, 1.7}, Livery, .05);
	const V3 foot{.9, 0, .7}, tip{12.6, 0, 3.6};
	for (double k : {1.0, -1.0}) s.Beam(foot + V3{0, k * .75, 0}, tip + V3{0, k * .28, 0}, {0, 1, 0}, .18, .42, Buff, .03);
	for (int i = 1; i < 9; i++) { const double t = i / 9.0; const V3 p = Mix(foot, tip, t); const double h = .75 - .47 * t; s.Bar(p + V3{0, -h, 0}, p + V3{0, h, 0}, .05, .05, 7, Buff); }
	s.Box({tip.x - .3, -.40, tip.z - .28}, {tip.x + .25, .40, tip.z + .28}, Livery, .05);
	for (double k : {.35, -.35}) Stay(s, {-.6, k, 3.5}, tip + V3{-.2, k * .6, .2});
	for (double k : {.12, -.12}) s.Bar(tip + V3{0, k, -.2}, tip + V3{0, k, -3.0}, .02, .02, 5, Black, false);
	s.Box(tip + V3{-.18, -.2, -3.5}, tip + V3{.18, .2, -2.95}, Made(Surface::Plain, 0xF2C230, .5), .05); const V3 hook[] = {tip + V3{0, 0, -3.5}, tip + V3{0, 0, -3.8}, tip + V3{.14, 0, -4.0}, tip + V3{0, 0, -4.15}, tip + V3{-.16, 0, -4.02}}; s.Tube(hook, .05, .035, 8, Black);
}
void HatchCover(Shape &s)
{
	/* 2.4 m long along x, and 2.4 m to each side. */
	s.Box({-1.19, -2.42, -.02}, {1.19, 2.42, .16}, Rust.Times(1.2), .04);
	for (double x : {-.6, 0.0, .6}) s.Box({x - .05, -2.3, .15}, {x + .05, 2.3, .22}, Rust.Times(1.1), .015);
	for (double k : {1.0, -1.0}) for (double x : {-.7, .7}) s.Lathe({x, k * 2.05, .15}, {{.07, 0}, {.07, .10}, {0, .11}}, 10, Grey);
}

} // namespace shipyard

using namespace shipyard;

void MakeShip(Shape &s, int i)
{
	switch (i) {
		case piece::OTTER: Otter(s); break;
		case piece::BEAVER: Beaver(s); break;
		case piece::DUCKLING: Duckling(s); break;
		case piece::PUFFIN: Puffin(s); break;
		case piece::GANNET: Gannet(s); break;
		case piece::ALBATROSS: Albatross(s); break;
		case piece::SKIMMER: Skimmer(s); break;
		case piece::WALRUS: Walrus(s); break;
		case piece::NARWHAL: Narwhal(s); break;
		case piece::BLUE_WHALE: BlueWhale(s); break;
		case piece::HERRING: Herring(s); break;
		case piece::STURGEON: Sturgeon(s); break;
		case piece::PADDLE_WHEEL: PaddleWheel(s); break;
		case piece::AIR_SCREW: AirScrew(s); break;
		case piece::RADAR: Radar(s); break;
		case piece::SHIP_CRANE: ShipCrane(s); break;
		case piece::HATCH_COVER: HatchCover(s); break;
		default: MakeShipNew(s, i); break;
	}
}

} // namespace rv::art
