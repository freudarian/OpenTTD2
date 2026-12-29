// Riverfold: small boats and things along the water. z = 0 is the water, and x points to the bow or to the water.
#include "ship_kit.h"

namespace rv::art {

namespace {

using namespace colour;
const Paint Livery = Made(Surface::Wood, 0xFFFFFF, .5, true), Rope = Made(Surface::Cloth, 0xD8C49A, .95), Cork = Made(Surface::Plain, 0xE0613A, .5);
Paint Coat(uint32_t hex) { return Made(Surface::Cloth, hex, .9); }

/** An open boat of planks. */
struct Open {
	double length, beam, high, deep, sheer = .22, stern = .7;
	V3 On(double t, double q) const ///< t from the stern at 0 to the bow at 1, and q from the keel at 0 to the edge at 1.
	{
		const double full = t < .45 ? this->stern + (1 - this->stern) * std::sin(t / .45 * Pi / 2) : std::pow(std::max(0.0, std::cos((t - .45) / .55 * Pi / 2)), .72);
		const double edge = this->high + this->sheer * std::pow(std::abs(t - .4) * 1.6, 2), keel = -this->deep * (1 - .75 * std::pow(t, 4));
		return {(t - .5) * this->length + .16 * q * t * t, std::max(.012, this->beam / 2 * full * std::pow(std::sin(q * Pi / 2), .7)), keel + (edge - keel) * (1 - std::cos(q * Pi / 2))};
	}
	void Make(Shape &s, const Paint &below, const Paint &side, const Paint &top, const Paint &inside) const
	{
		constexpr int N = 18, ROWS = 7;
		for (double k : {-1.0, 1.0}) for (int row = 0; row < ROWS; row++) for (int i = 0; i < N; i++) {
			const double t0 = static_cast<double>(i) / N, t1 = (i + 1.0) / N, q0 = static_cast<double>(row) / ROWS, q1 = (row + 1.0) / ROWS;
			auto at = [&](double t, double q, double out) { const V3 p = this->On(t, q); return V3{p.x, k * std::max(.004, p.y + out), p.z}; };
			const V3 a = at(t0, q0, .018), b = at(t1, q0, .018), c = at(t1, q1, 0), d = at(t0, q1, 0), e = at(t0, q0, -.02), f = at(t1, q0, -.02), g = at(t1, q1, -.035), h = at(t0, q1, -.035);
			const Paint p = (row < 3 ? below : row == ROWS - 1 ? top : side).Times(1 - .05 * (row % 2));
			if (k > 0) { s.Tri(b, a, d, p); s.Tri(b, d, c, p); s.Tri(e, f, h, inside); s.Tri(f, g, h, inside); } else { s.Tri(a, b, d, p); s.Tri(b, c, d, p); s.Tri(f, e, h, inside); s.Tri(f, h, g, inside); }
		}
		std::vector<V3> flat, left, right;
		for (int i = 0; i <= 8; i++) { const V3 p = this->On(0, i / 8.0); flat.push_back({0, -p.y, p.z}); }
		for (int i = 8; i > 0; i--) { const V3 p = this->On(0, i / 8.0); flat.push_back({0, p.y, p.z}); }
		{ const Placed placed(s, s.at.Turned(Pi)); s.Plate(flat, this->length / 2 - .03, this->length / 2 + .02, side.Times(.92)); }
		for (int i = 0; i <= N; i++) { const V3 p = this->On(static_cast<double>(i) / N, 1); left.push_back({p.x, p.y, p.z}); right.push_back({p.x, -p.y, p.z}); }
		s.Tube(left, .032, .032, 6, Oak); s.Tube(right, .032, .032, 6, Oak);
		const V3 low = this->On(1, .15), high = this->On(1, 1); s.Bar({low.x - .02, 0, low.z}, {high.x + .02, 0, high.z + .06}, .035, .03, 8, Oak);
	}
	void Seat(Shape &s, double x, double z, double deep = .13) const { const double t = x / this->length + .5; double q = 0; while (q < 1 && this->On(t, q).z < z) q += .04; const double w = this->On(t, q).y - .02; s.Box({x - deep, -w, z - .035}, {x + deep, w, z}, Pine, .008); }
	/** Closed from side to side, or the water of the game shows inside the boat. */
	void Floor(Shape &s, double z) const
	{
		constexpr int N = 20;
		auto wide = [&](double t) { double q = 0; while (q < 1 && this->On(t, q).z < z) q += .02; return std::max(.0, this->On(t, q).y - .01); };
		for (int i = 0; i < N; i++) {
			const double t0 = .97 * i / N, t1 = .97 * (i + 1) / N, x0 = this->On(t0, .3).x, x1 = this->On(t1, .3).x, a = wide(t0), b = wide(t1);
			for (int j = -3; j < 3; j++) s.Quad({x0, a * j / 3, z}, {x1, b * j / 3, z}, {x1, b * (j + 1) / 3, z}, {x0, a * (j + 1) / 3, z}, Pine.Times(j % 2 ? .80 : .72));
		}
	}
};

/** Person that sits, with the coat of its instance or an own one. The seat is at `at`. */
void Sits(Shape &s, V3 at, double yaw, const Paint &coat, uint32_t hat, bool cap) { const Placed p(s, s.at.Moved(at).Turned(yaw)); Person(s, {0, 0, 0}, coat, Coat(hat), cap); }

void RowBoat(Shape &s)
{
	const Open b{4.2, 1.45, .40, .16};
	b.Make(s, Made(Surface::Wood, 0x7F3B2E, .6), Livery, White, Pine.Times(.92));
	b.Floor(s, .09);
	for (double x : {-1.55, -.15, 1.1}) b.Seat(s, x, .36);
	for (double k : {-1.0, 1.0}) { const double y = k * b.On(.5 + .22 / 4.2, 1).y; s.Bar({.22, y, .40}, {.22, y, .50}, .02, .016, 6, Zinc); }
	const V3 rope[] = {{1.75, 0, .36}, {1.55, .10, .22}, {1.38, -.06, .20}, {1.45, -.16, .20}, {1.62, -.05, .21}}; s.Tube(rope, .016, .016, 5, Rope);
}
/** It turns at its lock, and reaches out along y. */
void Oar(Shape &s)
{
	s.Bar({0, -.62, 0}, {0, 1.35, 0}, .022, .018, 8, Pine);
	s.Bar({0, -.10, 0}, {0, .10, 0}, .03, .03, 8, Oak);
	const V3 blade[] = {{0, 1.30, -.03}, {0, 1.45, -.07}, {0, 1.92, -.08}, {0, 1.96, 0}, {0, 1.92, .08}, {0, 1.45, .07}, {0, 1.30, .03}};
	std::vector<V3> turned(blade, blade + 7); std::reverse(turned.begin(), turned.end());
	s.Plate(turned, -.012, .012, Made(Surface::Wood, 0xF6F1E4, .6));
}
void Rower(Shape &s) { Sits(s, {0, 0, 0}, 0, Made(Surface::Cloth, 0xFFFFFF, .9, true), 0xE7CF93, false); }

void Dinghy(Shape &s)
{
	const Open b{4.8, 1.75, .46, .18, .20, .8};
	b.Make(s, White, Livery, White, Pine);
	b.Floor(s, .15);
	/* Foredeck, with the mast through it. */
	std::vector<V3> deck; for (int i = 0; i <= 8; i++) { const V3 p = b.On(.66 + .335 * i / 8, 1); deck.push_back({p.x, -p.y + .02, p.z}); }
	for (int i = 0; i + 1 < static_cast<int>(deck.size()); i++) { const V3 a = deck[i], c = deck[i + 1]; s.Quad(a, c, {c.x, -c.y, c.z}, {a.x, -a.y, a.z}, ship::Teak); }
	b.Seat(s, -.35, .40); b.Seat(s, -1.95, .40, .18);
	s.Bar({1.0, 0, 0}, {1.0, 0, 5.6}, .045, .028, 10, Pine);
	Stay(s, {1.0, 0, 5.3}, {2.42, 0, .62}); for (double k : {-1.0, 1.0}) Stay(s, {1.0, 0, 5.0}, {.75, k * .82, .48});
	/* Rudder and tiller. */
	s.Box({-2.60, -.02, -.35}, {-2.42, .02, .62}, Oak, .01); s.Bar({-2.5, 0, .60}, {-1.75, .18, .66}, .02, .016, 6, Pine);
	s.Beam({1.0, 0, 5.62}, {.62, 0, 5.62}, {0, 0, 1}, .16, .008, Coat(0xD9483B), .002);
}
/** Sail with its boom, which reaches back along -x from the mast at the origin, .75 m above the water. The belly is on the left for k = 1. */
void Sail(Shape &s, double k)
{
	constexpr int N = 10, M = 12;
	constexpr double FOOT = 2.75, HIGH = 4.55;
	const Paint cloth = Made(Surface::Cloth, 0xFFFFFF, .85, true), light = Made(Surface::Cloth, 0xFBF6EA, .85);
	auto at = [&](int i, int j, double off) {
		const double u = static_cast<double>(i) / N, v = static_cast<double>(j) / M, wide = FOOT * std::pow(1 - v, .82) + .04;
		return V3{-.06 - u * wide, k * (.42 * std::sin(Pi * std::pow(u, .75)) * std::sin(Pi * (.12 + .88 * v)) * (1 - .4 * v)) + off, .10 + v * HIGH + .10 * u * (1 - v)};
	};
	for (int j = 0; j < M; j++) for (int i = 0; i < N; i++) {
		const Paint &p = j >= 3 && j <= 4 ? light : cloth;
		const Paint q = j % 3 == 0 && i > 0 ? p.Times(.95) : p;
		s.Quad(at(i, j, .006), at(i, j + 1, .006), at(i + 1, j + 1, .006), at(i + 1, j, .006), q);
		s.Quad(at(i, j, -.006), at(i + 1, j, -.006), at(i + 1, j + 1, -.006), at(i, j + 1, -.006), q);
	}
	s.Bar({-.02, 0, .06}, {-2.95, 0, .10}, .035, .028, 8, Pine);
	Stay(s, {-2.6, 0, .08}, {-2.7, 0, -.30});
}

void FishingBoat(Shape &s)
{
	Random r(9911);
	const Keel k{.length = 8.6, .beam = 3.0, .draught = .7, .edge = .85, .bow = .75, .stern = .18, .rake = .7, .over = .5, .fore = 3.4, .aft = 1.6, .closed = .35, .wall = .42, .full = .3};
	k.Skin(s, {.boot = .10, .line_high = .07, .top_high = .12});
	k.Strake(s, -3.9, 3.6, .22, .06, Oak);
	DeckHouse(s, {.x0 = .3, .x1 = 2.2, .half = .88, .z = .5, .high = 1.75, .round = .18, .window = .62, .wide = .48, .tall = .5, .sill = .98, .doors = false, .body = White, .roof = ship::Livery, .lip = .10});
	Mast(s, {.55, 0, 2.3}, 2.0, .045, Pine, true);
	s.Bar({.5, 0, 2.6}, {-2.7, 0, 3.7}, .04, .03, 8, Pine); Stay(s, {.55, 0, 4.1}, {-2.7, 0, 3.7}); Stay(s, {.55, 0, 4.1}, {3.9, 0, 1.55});
	/* Nets over the stern, boxes with fish, and somebody at work. */
	{ const V3 net[] = {{-2.6, 0, 3.6}, {-2.75, .1, 2.4}, {-2.7, -.05, 1.2}, {-3.0, .15, .75}}; s.Tube(net, .10, .34, 10, Made(Surface::Cloth, 0x3E8078, .95)); }
	for (int i = 0; i < 7; i++) s.Blob({-2.7 + r.Around(.4), r.Around(.4), 1.0 + r.In(0, 1.1)}, {.06, .06, .06}, 8, Cork);
	for (int i = 0; i < 3; i++) { const double x = -1.2 + (i % 2) * .5, y = -.72, z = .46 + (i / 2) * .24; s.Box({x - .22, y - .17, z}, {x + .22, y + .17, z + .22}, Made(Surface::Wood, i == 1 ? 0xD9A441 : 0x6FA3B8, .7), .015); s.Blob({x, y, z + .21}, {.17, .11, .05}, 8, Made(Surface::Metal, 0xC9D2D6, .3)); }
	s.Box({-.95, .35, .44}, {-.45, .85, .76}, Pine, .02); Sits(s, {-.7, .6, .76}, Pi, Coat(0xE8C23A), 0xE8C23A, false);
	LifeRing(s, {1.2, .92, 1.0}, Pi / 2, .19); LifeRing(s, {1.2, -.92, 1.0}, -Pi / 2, .19);
	Tyres(s, k, -2.6, 1.8, 1.45, .48);
}

void Canoe(Shape &s)
{
	/* Two pointed ends, with two people and their paddles. */
	constexpr int N = 24, ROWS = 6;
	auto at = [](double t, double q, double out) { const double a = std::abs(t * 2 - 1), w = .40 * std::pow(std::max(0.0, 1 - std::pow(a, 2.4)), .8); return V3{(t - .5) * 4.9 + (t - .5) * .3 * q, std::max(.006, w * std::pow(std::sin(q * Pi / 2), .6) + out), -.10 + .10 * std::pow(a, 4) + (.42 + .24 * std::pow(a, 5)) * (1 - std::cos(q * Pi / 2))}; };
	for (double k : {-1.0, 1.0}) for (int row = 0; row < ROWS; row++) for (int i = 0; i < N; i++) {
		const double t0 = static_cast<double>(i) / N, t1 = (i + 1.0) / N, q0 = static_cast<double>(row) / ROWS, q1 = (row + 1.0) / ROWS;
		auto on = [&](double t, double q, double out) { V3 p = at(t, q, out); p.y *= k; return p; };
		const V3 a = on(t0, q0, 0), b = on(t1, q0, 0), c = on(t1, q1, 0), d = on(t0, q1, 0), e = on(t0, q0, -.018), f = on(t1, q0, -.018), g = on(t1, q1, -.018), h = on(t0, q1, -.018);
		if (k > 0) { s.Quad(b, a, d, c, Livery); s.Quad(e, f, g, h, Pine); } else { s.Quad(a, b, c, d, Livery); s.Quad(f, e, h, g, Pine); }
	}
	for (double k : {-1.0, 1.0}) { std::vector<V3> edge; for (int i = 0; i <= N; i++) { V3 p = at(static_cast<double>(i) / N, 1, 0); p.y *= k; edge.push_back(p); } s.Tube(edge, .02, .02, 6, Oak); }
	for (int i = 0; i < N; i++) { auto half = [&](double t) { double q = 0; while (q < 1 && at(t, q, 0).z < .06) q += .02; return V3{at(t, q, 0).x, at(t, q, 0).y - .012, .06}; }; const V3 a = half(static_cast<double>(i) / N), b = half((i + 1.0) / N); if (a.y > 0 && b.y > 0) s.Quad({a.x, -a.y, .06}, {b.x, -b.y, .06}, b, a, Pine.Times(.75)); }
	for (double x : {-1.15, .95}) s.Box({x - .12, -.33, .23}, {x + .12, .33, .26}, Pine, .006);
	Sits(s, {-1.15, 0, .26}, 0, Coat(0xD9603B), 0xE7CF93, false); Sits(s, {.95, 0, .26}, 0, Coat(0x3F7FA8), 0x2F4858, true);
	for (double k : {-1.0, 1.0}) { const double x = k > 0 ? 1.32 : -.78; s.Bar({x, k * .02, .72}, {x + .10, k * .62, .02}, .016, .016, 6, Pine); s.Beam({x + .09, k * .58, .08}, {x + .15, k * .82, -.22}, {1, 0, .2}, .14, .018, Oak, .005); }
}

void SwanBoat(Shape &s)
{
	/* A swan with two seats, for the toy world and for lakes in parks. */
	const Paint swan = Made(Surface::Plain, 0xFFFFFF, .4, true);
	s.Blob({0, 0, .28}, {1.55, .88, .50}, 28, swan);
	{ const V3 tail[] = {{-1.2, 0, .45}, {-1.6, 0, .75}, {-1.78, 0, 1.0}}; s.Tube(tail, .32, .04, 14, swan); }
	{ const V3 neck[] = {{1.15, 0, .45}, {1.55, 0, .95}, {1.50, 0, 1.45}, {1.28, 0, 1.85}, {1.40, 0, 2.18}, {1.62, 0, 2.22}}; s.Tube(neck, .26, .13, 16, swan); }
	s.Blob({1.66, 0, 2.22}, {.22, .16, .16}, 18, swan); s.Bar({1.80, 0, 2.20}, {2.08, 0, 2.12}, .08, .015, 12, Made(Surface::Plain, 0xF08A3A, .4)); s.Blob({1.83, 0, 2.28}, {.05, .05, .05}, 10, ship::Black);
	for (double k : {-1.0, 1.0}) {
		s.Blob({1.72, k * .13, 2.27}, {.03, .02, .035}, 10, ship::Black);
		s.Blob({-.15, k * .80, .55}, {1.0, .16, .36}, 20, swan.Times(.95)); s.Blob({-.55, k * .86, .50}, {.75, .12, .24}, 16, swan.Times(.89));
	}
	s.Box({-.62, -.55, .62}, {.42, .55, .82}, Made(Surface::Plain, 0xE0475A, .5), .05); s.Box({-.80, -.55, .70}, {-.60, .55, 1.30}, Made(Surface::Plain, 0xE0475A, .5), .05);
	Sits(s, {-.38, .27, .82}, 0, Coat(0x4E9FC0), 0xF6D35A, false); Sits(s, {-.38, -.27, .82}, 0, Coat(0xF0A050), 0x9ADB8C, true);
}

void Angler(Shape &s)
{
	/* On a small stool, with the feet at z = 0. The float lies 3 m before them, .7 m lower. */
	for (double k : {-1.0, 1.0}) for (double q : {-1.0, 1.0}) s.Bar({k * .14, q * .15, 0}, {-k * .14, q * .15, .33}, .014, .014, 6, Oak);
	s.Box({-.18, -.18, .31}, {.18, .18, .36}, Coat(0x4E7F5A), .015);
	Sits(s, {0, 0, .36}, 0, Made(Surface::Cloth, 0xFFFFFF, .9, true), 0xC9AD72, false);
	const V3 rod[] = {{.22, .10, .55}, {.9, .08, 1.0}, {1.7, .05, 1.42}, {2.35, .02, 1.62}, {2.75, 0, 1.62}}; s.Tube(rod, .016, .005, 6, Made(Surface::Wood, 0x7A4A2A, .5));
	s.Bar({2.75, 0, 1.62}, {3.0, 0, -.66}, .004, .004, 4, ship::White, false); s.Blob({3.0, 0, -.68}, {.045, .045, .07}, 10, Cork); s.Bar({.38, .10, .60}, {.38, .10, .72}, .035, .035, 10, Zinc);
	s.Lathe({-.05, -.55, 0}, {{.10, 0}, {.135, .24}, {.125, .24}, {.09, .02}, {0, .02}}, 16, Made(Surface::Metal, 0x5E8FB0, .4)); s.Box({-.35, .35, 0}, {.05, .60, .18}, Made(Surface::Wood, 0xC2603C, .6), .02);
}

/** Planks on piles, from x = 0 to `length`, .7 m above the water. */
void Jetty(Shape &s, double length, double half, bool head)
{
	Random r(head ? 9921 : 9920);
	for (double x = 0; x < length - .01; x += .2) s.Box({x + .008, -half - r.In(0, .05), .64}, {x + .192, half + r.In(0, .05), .70 + r.Around(.006)}, Vary(Made(Surface::Wood, 0xA98D6C, .9), r, .14), .008);
	for (double k : {-1.0, 1.0}) {
		s.Box({0, k * (half - .18) - .05, .46}, {length, k * (half - .18) + .05, .638}, Vary(DarkOak, r, .1), .01);
		for (double x = length - .3; x > .2; x -= 2) { const double up = head ? 1.35 : .95; s.Bar({x, k * (half + .02), -3.2}, {x, k * (half + .02), up}, .10, .09, 10, Vary(Oak, r, .12)); s.Bar({x, k * (half + .02), up - .16}, {x, k * (half + .02), up - .08}, .105, .105, 10, Rope); }
	}
	if (!head) return;
	s.Box({length + .02, -.24, -.7}, {length + .07, -.18, 1.1}, Oak, .01); s.Box({length + .02, .18, -.7}, {length + .07, .24, 1.1}, Oak, .01);
	for (double z = -.5; z < .7; z += .26) s.Bar({length + .045, -.2, z}, {length + .045, .2, z}, .022, .022, 8, Oak);
	Stay(s, {length - .3, half, 1.0}, {length - .3, half + .35, .3});
	{ const V3 coil[] = {{.7, -half + .45, .72}, {.95, -half + .5, .72}, {.95, -half + .75, .73}, {.68, -half + .75, .74}, {.70, -half + .48, .76}, {.92, -half + .52, .78}}; s.Tube(coil, .025, .025, 6, Rope); }
}

void BoatHut(Shape &s)
{
	/* A boat rests inside. Origin: the middle of its front, at the water. It stands half on the bank. */
	Random r(9930);
	const Paint board = Made(Surface::Wood, 0xFFFFFF, .75, true), dark = Made(Surface::Plain, 0x2A221C, .95);
	constexpr double DEEP = 6.2, HALF = 2.0, FLOOR = .55, EAVE = 2.7, TOP = 4.35;
	for (double x : {-.25, -3.1, -5.95}) for (double k : {-1.0, 1.0}) s.Bar({x, k * (HALF - .1), -3.0}, {x, k * (HALF - .1), FLOOR}, .13, .12, 10, Oak);
	for (double k : {-1.0, 1.0}) {
		s.Box({-DEEP, k * HALF - .04, FLOOR - .2}, {0, k * HALF + .04, EAVE}, dark, .01);
		for (double x = -DEEP; x < -.05; x += .22) s.Box({x + .006, k > 0 ? HALF + .03 : -HALF - .075, FLOOR - .25}, {x + .214, k > 0 ? HALF + .075 : -HALF - .03, EAVE}, Vary(board, r, .07), .008);
		s.Box({-.10, k * HALF - .10, FLOOR - .3}, {.10, k * HALF + .10, EAVE}, White, .015); s.Box({-DEEP - .1, k * HALF - .10, FLOOR - .3}, {-DEEP + .1, k * HALF + .10, EAVE}, White, .015);
		/* Doors that stand open. */
		{ const Placed p(s, s.at.Moved({.06, k * (HALF - .12), 0}).Turned(k * -.45)); s.Box({0, k > 0 ? .02 : -.08, FLOOR - .15}, {1.55, k > 0 ? .08 : -.02, EAVE - .1}, board.Times(.94), .012); s.Beam({.08, k * .10, FLOOR}, {1.47, k * .10, EAVE - .25}, {0, 1, 0}, .03, .14, White, .008); }
	}
	auto gable = [&](double x0, double x1, const Paint &p) { const V3 tri[] = {{0, -HALF - .02, EAVE}, {0, HALF + .02, EAVE}, {0, 0, TOP - .05}}; s.Plate(tri, x0, x1, p); };
	gable(-.05, .05, board); gable(-DEEP - .05, -DEEP + .05, board);
	s.Box({-DEEP - .04, -HALF, FLOOR - .2}, {-DEEP + .04, HALF, EAVE}, board, .01);
	s.Box({-DEEP, -HALF, FLOOR - .12}, {-1.2, HALF, FLOOR}, Pine.Times(.7), .01);
	for (double k : {-1.0, 1.0}) {
		const V3 low{0, k * (HALF + .38), EAVE - .30}, high{0, 0, TOP + .02}, d = high - low, up = Norm(Cross({k > 0 ? 1.0 : -1.0, 0, 0}, d));
		const double l = Len(d); const int rows = static_cast<int>(l / .26);
		s.Beam(low + V3{-DEEP / 2, 0, 0}, high + V3{-DEEP / 2, 0, 0}, {1, 0, 0}, DEEP + .7, .05, Pine, .008);
		for (int j = 0; j < rows; j++) for (double x = -DEEP - .36; x < .30; x += .30) { const V3 a = low + d * (static_cast<double>(j) / rows - .01) + up * .055, b = low + d * ((j + 1.12) / rows) + up * .035; s.Beam(a + V3{x + .15, 0, 0}, b + V3{x + .15, 0, 0}, {1, 0, 0}, .285, .02, Vary(Made(Surface::Tile, 0x7E6650, .9), r, .16), .004); }
		s.Beam(low + V3{.37, 0, .02}, high + V3{.37, 0, .02}, {1, 0, 0}, .05, .18, White, .01);
	}
	s.Beam({-DEEP - .36, 0, TOP + .07}, {.36, 0, TOP + .07}, {0, 1, 0}, .24, .06, Oak, .015);
	LifeRing(s, {.06, 0, 3.35}, 0, .27);
	{ const Placed p(s, s.at.Moved({-3.4, 0, FLOOR + .22})); const Open b{4.2, 1.45, .40, .16}; b.Make(s, Made(Surface::Wood, 0x7F3B2E, .6), Made(Surface::Wood, 0x4E8FA8, .5), White, Pine); }
}

void BeachHut(Shape &s)
{
	/* The door looks to the water. z = 0 is the sand. */
	Random r(9931);
	const Paint stripe = Made(Surface::Wood, 0xFFFFFF, .6, true);
	constexpr double H = .95, D = 2.1, Z0 = .28, Z1 = 2.25, TOP = 3.0;
	for (double x : {-.12, -1.98}) for (double k : {-1.0, 1.0}) s.Box({x - .08, k * .8 - .08, -.8}, {x + .08, k * .8 + .08, Z0}, Oak, .01);
	s.Box({-D, -H, Z0 - .1}, {.55, H, Z0}, Pine, .015); s.Box({.55, -.45, .06}, {.82, .45, .13}, Pine, .01); s.Box({-D + .04, -H + .05, Z0}, {-.04, H - .05, Z1}, White, .01);
	for (int i = 0; i < 8; i++) for (double k : {-1.0, 1.0}) { const double x = -D + i * D / 8; s.Box({x + .003, k > 0 ? H - .05 : -H, Z0}, {x + D / 8 - .003, k > 0 ? H : -H + .05, Z1}, i % 2 ? White : stripe, .006); }
	for (int i = 0; i < 8; i++) { const double y = -H + i * H / 4, m = y + H / 8, up = Z1 + (TOP - Z1) * (1 - std::abs(m) / H) - .06; if (i > 1 && i < 6) s.Box({-.045, y + .003, 2.2}, {.0, y + H / 4 - .003, up}, i % 2 ? White : stripe, .005); else s.Box({-.045, y + .003, Z0}, {.0, y + H / 4 - .003, up}, i % 2 ? White : stripe, .005); s.Box({-D - .001, y + .003, Z0}, {-D + .045, y + H / 4 - .003, up}, i % 2 ? White : stripe, .005); }
	s.Box({-.02, -.42, Z0}, {.03, .42, 2.18}, stripe.Times(.82), .01); s.Blob({.05, .30, 1.2}, {.03, .035, .035}, 10, Brass); s.Bar({.03, 0, 1.72}, {.05, 0, 1.72}, .16, .16, 18, White); s.Bar({.045, 0, 1.72}, {.06, 0, 1.72}, .12, .12, 18, Glass);
	for (double k : {-1.0, 1.0}) { s.Beam({-D / 2 + .1, k * (H + .22), Z1 - .15}, {-D / 2 + .1, 0, TOP + .04}, {1, 0, 0}, D + .6, .06, Made(Surface::Tile, 0x5F7F93, .7), .012); s.Beam({.43, k * (H + .22), Z1 - .13}, {.43, 0, TOP + .06}, {1, 0, 0}, .04, .14, White, .01); }
	for (int i = 0; i < 6; i++) s.Blob({.28 + r.Around(.02), -.75 + i * .02, Z0 + .06 + i * .03}, {.12, .10, .03}, 10, Made(Surface::Cloth, i % 2 ? 0xE0785A : 0xF4E6C8, .95));
}

void DeckChair(Shape &s)
{
	for (double k : {-1.0, 1.0}) { s.Beam({-.55, k * .30, .02}, {.50, k * .30, .42}, {0, 1, 0}, .035, .05, Pine, .008); s.Beam({.45, k * .27, .02}, {-.62, k * .27, .98}, {0, 1, 0}, .035, .05, Pine, .008); }
	for (double x : {-.62, .48}) s.Bar({x, -.32, x < 0 ? .98 : .41}, {x, .32, x < 0 ? .98 : .41}, .02, .02, 8, Pine);
	constexpr int N = 10; auto at = [](double t) { return V3{-.62 + 1.10 * t, 0, .98 - .57 * t - .34 * std::sin(Pi * t)}; };
	for (int i = 0; i < N; i++) for (int j = 0; j < 5; j++) { const V3 a = at(static_cast<double>(i) / N), b = at((i + 1.0) / N); const double y0 = -.25 + j * .1, y1 = y0 + .1; const Paint p = Made(Surface::Cloth, 0xFFFFFF, .9, j % 2 == 0); const Paint q = j % 2 ? Made(Surface::Cloth, 0xFBF6EA, .9) : p; s.Quad({a.x, y0, a.z}, {b.x, y0, b.z}, {b.x, y1, b.z}, {a.x, y1, a.z}, q); const V3 l{0, 0, -.012}; s.Quad(V3{a.x, y1, a.z} + l, V3{b.x, y1, b.z} + l, V3{b.x, y0, b.z} + l, V3{a.x, y0, a.z} + l, q.Times(.9)); }
}

void FloatMark(Shape &s) { s.Blob({0, 0, .06}, {.24, .24, .22}, 20, Made(Surface::Plain, 0xFFFFFF, .4, true)); s.Lathe({0, 0, .0}, {{.235, .02}, {.255, .05}, {.255, .10}, {.235, .13}}, 24, White); s.Bar({0, 0, .26}, {0, 0, .36}, .03, .03, 10, Zinc); }

void CrabPots(Shape &s)
{
	Random r(9940);
	auto pot = [&](V3 at, double yaw) {
		const Placed p(s, s.at.Moved(at).Turned(yaw));
		s.Box({-.38, -.26, 0}, {.38, .26, .04}, Oak, .01);
		for (double x : {-.36, 0.0, .36}) { std::vector<V3> hoop; for (int i = 0; i <= 10; i++) { const double a = Pi * i / 10; hoop.push_back({x, .25 * std::cos(a), .04 + .36 * std::sin(a)}); } s.Tube(hoop, .016, .016, 6, Oak); }
		for (int i = 0; i <= 8; i++) { const double a = Pi * i / 8; s.Bar({-.37, .25 * std::cos(a), .04 + .36 * std::sin(a)}, {.37, .25 * std::cos(a), .04 + .36 * std::sin(a)}, .007, .007, 4, Made(Surface::Cloth, 0x3E8078, .95), false); }
		for (int i = 0; i < 7; i++) for (double k : {-1.0, 1.0}) s.Bar({-.36 + i * .12, k * .25, .05}, {-.36 + i * .12 + .1, k * .10, .37}, .006, .006, 4, Made(Surface::Cloth, 0x3E8078, .95), false);
	};
	pot({0, -.45, 0}, .1); pot({.05, .30, 0}, -.15); pot({0, -.08, .40}, .3);
	for (int i = 0; i < 4; i++) s.Blob({.55 + r.Around(.08), -.5 + i * .24, .09}, {.10, .10, .10}, 12, i % 2 ? Cork : Made(Surface::Plain, 0xF2D25A, .5));
	const V3 rope[] = {{.5, .55, .03}, {.75, .60, .03}, {.80, .35, .04}, {.58, .30, .05}, {.52, .5, .06}, {.72, .56, .07}}; s.Tube(rope, .02, .02, 6, Rope);
}

void GreyHeron(Shape &s)
{
	const Paint grey = Made(Surface::Cloth, 0x8E9AA6, .85), dark = Made(Surface::Cloth, 0x4C5662, .85), pale = Made(Surface::Cloth, 0xE9E8E2, .85), leg = Made(Surface::Plain, 0xA8894E, .7);
	for (double k : {-1.0, 1.0}) { s.Bar({k > 0 ? .05 : -.02, k * .045, -.25}, {0, k * .045, .52}, .010, .013, 8, leg); s.Blob({0, k * .045, .52}, {.045, .035, .09}, 10, pale.Times(.9)); }
	{ const V3 body[] = {{-.36, 0, .56}, {-.20, 0, .64}, {.02, 0, .70}, {.16, 0, .76}}; s.Tube(body, .035, .10, 14, grey); }
	s.Blob({-.03, 0, .69}, {.22, .115, .12}, 18, grey); for (double k : {-1.0, 1.0}) s.Blob({-.13, k * .085, .67}, {.23, .035, .085}, 14, dark);
	{ const V3 neck[] = {{.13, 0, .74}, {.24, 0, .82}, {.17, 0, .96}, {.13, 0, 1.08}, {.20, 0, 1.18}}; s.Tube(neck, .055, .032, 12, pale); }
	s.Blob({.225, 0, 1.19}, {.062, .038, .038}, 14, pale); s.Bar({.27, 0, 1.19}, {.45, 0, 1.165}, .017, .003, 8, Made(Surface::Plain, 0xE0A83E, .5));
	{ const V3 crest[] = {{.24, 0, 1.225}, {.16, 0, 1.225}, {.06, 0, 1.17}}; s.Tube(crest, .016, .004, 8, ship::Black); } for (double k : {-1.0, 1.0}) s.Blob({.25, k * .034, 1.20}, {.008, .006, .008}, 8, ship::Black);
	for (int i = 0; i < 3; i++) s.Bar({.17, (i - 1) * .02, .76}, {.20, (i - 1) * .025, .60}, .008, .003, 5, pale, false);
}

void Driftwood(Shape &s)
{
	Random r(9950);
	const Paint grey = Made(Surface::Wood, 0xB9AC98, .95);
	const V3 trunk[] = {{.1, -1.7, .08}, {0, -.7, .16}, {-.08, .4, .15}, {.06, 1.5, .24}}; s.Tube(trunk, .20, .10, 10, grey);
	const V3 a[] = {{-.05, .3, .22}, {-.25, .65, .55}, {-.2, .95, .85}}; s.Tube(a, .07, .025, 8, grey.Times(.92)); const V3 b[] = {{.02, -.6, .2}, {.35, -.4, .4}, {.6, -.45, .5}}; s.Tube(b, .06, .02, 8, grey);
	for (int i = 0; i < 6; i++) { const double t = i * 1.05; s.Bar({.1, -1.62, .1}, {.1 + .28 * std::cos(t), -1.95 + r.Around(.1), .16 + .26 * std::sin(t)}, .05, .015, 7, grey.Times(.86)); }
	for (int i = 0; i < 9; i++) { const double y = r.Around(1.9), x = r.In(.3, 1.0); if (i % 3 == 0) s.Blob({x, y, .02}, {.07, .09, .035}, 10, Made(Surface::Plain, i ? 0xF2D9C8 : 0xF6EEDC, .5)); else s.Blob({x, y, .03}, {r.In(.08, .17), r.In(.08, .17), .07}, 9, Vary(Rubble, r, .15)); }
}

void Fish(Shape &s)
{
	const Paint side = Made(Surface::Metal, 0xB7C6CC, .3), back = Made(Surface::Metal, 0x54707A, .35);
	s.Blob({0, 0, 0}, {.24, .05, .085}, 16, side); s.Blob({-.01, 0, .025}, {.225, .045, .07}, 14, back);
	const V3 tail[] = {{0, -.21, 0}, {0, -.36, .10}, {0, -.32, 0}, {0, -.36, -.10}}; { const Placed p(s, s.at.Turned(-Pi / 2)); const V3 up[] = {{0, tail[2].y, 0}, tail[0], tail[1]}, low[] = {tail[0], {0, tail[2].y, 0}, tail[3]}; s.Plate(up, -.006, .006, back); s.Plate(low, -.006, .006, back); }
	s.Beam({-.06, 0, .08}, {.05, 0, .09}, {0, 1, 0}, .01, .07, back, .002); for (double k : {-1.0, 1.0}) s.Blob({.17, k * .036, .015}, {.012, .008, .012}, 8, ship::Black);
}

} // namespace

void MakeShore(Shape &s, int i)
{
	switch (i) {
		case piece::ROW_BOAT: RowBoat(s); break;
		case piece::OAR: Oar(s); break;
		case piece::ROWER: Rower(s); break;
		case piece::DINGHY: Dinghy(s); break;
		case piece::SAIL_LEFT: case piece::SAIL_RIGHT: Sail(s, i == piece::SAIL_LEFT ? 1 : -1); break;
		case piece::FISHING_BOAT: FishingBoat(s); break;
		case piece::CANOE: Canoe(s); break;
		case piece::SWAN_BOAT: SwanBoat(s); break;
		case piece::ANGLER: Angler(s); break;
		case piece::JETTY: Jetty(s, 4, .8, false); break;
		case piece::JETTY_HEAD: Jetty(s, 3, 1.7, true); break;
		case piece::BOAT_HUT: BoatHut(s); break;
		case piece::BEACH_HUT: BeachHut(s); break;
		case piece::DECK_CHAIR: DeckChair(s); break;
		case piece::FLOAT_MARK: FloatMark(s); break;
		case piece::CRAB_POTS: CrabPots(s); break;
		case piece::GREY_HERON: GreyHeron(s); break;
		case piece::DRIFTWOOD: Driftwood(s); break;
		default: Fish(s); break;
	}
}

} // namespace rv::art
