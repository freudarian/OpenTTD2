// Riverfold: pieces for stations.
#include "side.h"
#include "rvart/station.h"

namespace rv::art {

namespace {

using namespace colour;

const Paint Painted = Made(Surface::Metal, 0xFFFFFF, .5, true); ///< Ironwork in the colour of the station.
const Paint Sign = Made(Surface::Plain, 0xFFFFFF, .5, true);
constexpr double BAY = 5;

void Edge(Shape &s)
{
	Random r(501);
	/* The outer edge lies at x = 0. A worn stone, a white line and a row of studs. */
	s.Box({-.62, -.496, -.05}, {.03, .496, .03}, Vary(Rubble, r, .03), .012);
	s.Box({-.34, -.5, .02}, {-.22, .5, .0345}, White, .002);
	s.Box({-.60, -.5, .02}, {-.40, .5, .0345}, Made(Surface::Plain, 0xE8B93A, .8), .002);
	for (int i = 0; i < 8; i++) for (int k = 0; k < 2; k++) s.Lathe({-.55 + k * .10, -.4375 + i * .125, .033}, {{.026, 0}, {.020, .010}, {0, .011}}, 8, Made(Surface::Plain, 0xF2CB58, .7));
}

/** Cast iron column with a capital and curved arms. */
void Column(Shape &s, double x, double y, double high, double arm, bool both)
{
	s.Lathe({x, y, 0}, {{.17, 0}, {.17, .10}, {.12, .16}, {.12, .55}, {.085, .64}, {.062, .75}, {.055, high - .5}, {.085, high - .47}, {.085, high - .42}, {.055, high - .38}, {.06, high - .14}, {.12, high - .02}, {.12, high + .03}}, 16, Painted);
	for (double k : {-1.0, 1.0}) {
		if (!both && k * x > 0 && x != 0) continue;
		/* Quarter of a circle, with a ring in the corner. */
		std::vector<V3> bend;
		for (int i = 0; i <= 9; i++) { const double t = Pi / 2 * i / 9; bend.push_back({x + k * arm * (1 - std::cos(t)), y, high - .06 - arm * (1 - std::sin(t)) * .85}); }
		s.Tube(bend, .028, .024, 8, Painted);
		std::vector<V3> ring;
		for (int i = 0; i <= 18; i++) { const double t = 2 * Pi * i / 18; ring.push_back({x + k * arm * (.27 + .15 * std::cos(t)), y, high - .06 - arm * (.21 - .13 * std::sin(t))}); }
		s.Tube(ring, .014, .014, 6, Painted);
	}
}

struct RoofShape { double half, post, eaves, ridge; };
constexpr RoofShape WIDE{2.75, 1.35, 3.25, 4.15}, SLIM{1.65, 0, 3.2, 3.75};

/** One bay of the roof, from y = -.1 to BAY + .1. */
void Canopy(Shape &s, const RoofShape &q, bool slim, CanopyLook look = CanopyLook::Slate)
{
	Random r(slim ? 507 : 503);
	const double y0 = -.10, y1 = BAY + .10, pitch = (q.ridge - q.eaves) / q.half;
	const Paint timber = Made(Surface::Wood, 0xF3E9D2, .7);
	if (!slim) for (double x : {-q.post, q.post}) s.Box({x - .06, 0, q.eaves + (q.half - q.post) * pitch - .19}, {x + .06, BAY, q.eaves + (q.half - q.post) * pitch - .05}, Painted, .015);
	/* Trusses, and boards below the roof. */
	for (int i = 0; i < 4; i++) {
		const double y = BAY * i / 4;
		for (double k : {-1.0, 1.0}) s.Beam({k * q.half, y, q.eaves - .07}, {k * .02, y, q.ridge - .07}, {0, 1, 0}, .08, .12, i == 0 ? Painted : timber, .012);
	}
	s.Box({-q.half * .55, -.035, q.eaves + q.half * .45 * pitch - .12}, {q.half * .55, .035, q.eaves + q.half * .45 * pitch - .03}, Painted, .012);
	for (double k : {-1.0, 1.0}) {
		const V3 a{k * q.half, k > 0 ? y0 : y1, q.eaves}, b{a.x, k > 0 ? y1 : y0, q.eaves}, c{0, b.y, q.ridge}, d{0, a.y, q.ridge};
		if (look == CanopyLook::Slate || look == CanopyLook::Tile) TilePlane(s, a, b, c, d, look == CanopyLook::Slate ? Cover::Slate : Cover::Pantile, r);
		else if (look == CanopyLook::Shingle) ClimePlane(s, a, b, c, d, false, Cover::Slate, r);
		else if (look == CanopyLook::Thatch) Thatch(s, a, b, d, r);
		else {
			/* Panes between bars, or strips of cloth that hang through a little. */
			const bool cloth = look == CanopyLook::Cloth;
			const int count = cloth ? 9 : 7;
			const V3 along = b - a, up = d - a, out = Norm(Cross(along, up));
			auto on = [&](double u, double v, double z) { return a + along * u + up * v + out * z; };
			for (int i = 0; i < count; i++) {
				const double u0 = static_cast<double>(i) / count, u1 = static_cast<double>(i + 1) / count;
				const Paint p = cloth ? (i % 2 == 0 ? Made(Surface::Cloth, 0xFBF5E6, .95) : Made(Surface::Cloth, 0xFFFFFF, .95, true)) : Vary(Made(Surface::Glass, 0x86AEB4, .08), r, .10);
				constexpr int PARTS = 6;
				for (int k = 0; k < (cloth ? PARTS : 1); k++) {
					const double v0 = cloth ? static_cast<double>(k) / PARTS : 0, v1 = cloth ? static_cast<double>(k + 1) / PARTS : 1;
					auto sag = [&](double v) { return cloth ? .09 - .08 * std::sin(Pi * v) : .05; };
					s.Quad(on(u0, v0, sag(v0)), on(u1, v0, sag(v0)), on(u1, v1, sag(v1)), on(u0, v1, sag(v1)), p);
					s.Quad(on(u1, v0, sag(v0) - .015), on(u0, v0, sag(v0) - .015), on(u0, v1, sag(v1) - .015), on(u1, v1, sag(v1) - .015), p.Times(.85));
				}
			}
			if (!cloth) {
				for (int i = 0; i <= count; i++) { const double u = std::clamp(static_cast<double>(i) / count, .006, .994); s.Beam(on(u, 0, .05), on(u, 1, .05), out, .06, .045, Painted, .008); }
				for (double v : {.02, .5}) s.Beam(on(0, v, .05), on(1, v, .05), out, .05, .045, Painted, .008);
			}
		}
		/* Boards with a cut pattern along the edge. */
		const double x = k * (q.half + .015);
		s.Box({x - .02, y0 + .1, q.eaves - .10}, {x + .02, y1 - .1, q.eaves + .07}, Sign, .008);
		for (int i = 0; i < 20; i++) {
			const double m = (i + .5) * BAY / 20, w = BAY / 40 - .008;
			std::vector<V3> o{{0, m + w, q.eaves - .09}, {0, m - w, q.eaves - .09}};
			for (int j = 0; j <= 6; j++) { const double t = Pi * j / 6; o.push_back({0, m - w * std::cos(t), q.eaves - .24 - .09 * std::sin(t)}); }
			const Placed placed(s, s.at.Moved({x, 0, 0}));
			s.Plate(o, -.012, .012, i % 2 == 0 ? White : Sign);
		}
	}
	if (look == CanopyLook::Slate || look == CanopyLook::Tile) RidgeTiles(s, {0, y0, q.ridge + .08}, {0, y1, q.ridge + .08}, look == CanopyLook::Slate ? Cover::Slate : Cover::Pantile, r);
	else if (look == CanopyLook::Shingle) ClimeRidge(s, {0, y0, q.ridge}, {0, y1, q.ridge}, false, Cover::Slate, r);
	else if (look == CanopyLook::Thatch) s.Bar({0, y0, q.ridge + .16}, {0, y1, q.ridge + .16}, .22, .22, 12, Made(Surface::Cloth, 0xB8924F, .95), true);
	else s.Bar({0, y0, q.ridge + .07}, {0, y1, q.ridge + .07}, .07, .07, 10, Painted);
	s.Bar({0, BAY / 2, q.ridge - .15}, {0, BAY / 2, q.eaves - .15}, .010, .010, 6, Iron);
	Lantern(s, {0, BAY / 2, q.eaves - .13}, 1.1);
}

/** Gable that closes a roof, looking along y. */
void CanopyEnd(Shape &s, const RoofShape &q)
{
	const double pitch = (q.ridge - q.eaves) / q.half;
	for (double k : {-1.0, 1.0}) {
		s.Beam({k * (q.half + .05), .13, q.eaves + .02}, {0, .13, q.ridge + .04}, {0, 1, 0}, .06, .24, Sign, .012);
		s.Beam({k * (q.half + .05), .165, q.eaves + .12}, {0, .165, q.ridge + .14}, {0, 1, 0}, .06, .07, White, .012);
	}
	/* Slats in the triangle, and a rose. */
	for (int i = 1; i < 12; i++) for (double k : {-1.0, 1.0}) {
		const double x = k * q.half * i / 13, top = q.ridge - std::abs(x) * pitch - .08;
		if (top - q.eaves > .14) s.Box({x - .025, .09, q.eaves + .10}, {x + .025, .12, top}, i % 2 == 0 ? White : Sign, .006);
	}
	s.Box({-q.half + .1, .085, q.eaves + .02}, {q.half - .1, .145, q.eaves + .13}, Sign, .012);
	s.Bar({0, .10, q.ridge - .36}, {0, .20, q.ridge - .36}, .20, .20, 20, White);
	s.Bar({0, .19, q.ridge - .36}, {0, .215, q.ridge - .36}, .12, .12, 16, Sign);
	s.Lathe({0, .13, q.ridge + .12}, {{.05, 0}, {.05, .16}, {.09, .24}, {.05, .33}, {.015, .56}, {0, .57}}, 10, White);
}

void PlatformLamp(Shape &s)
{
	s.Lathe({0, 0, 0}, {{.17, 0}, {.17, .08}, {.11, .16}, {.11, .5}, {.065, .62}, {.045, .8}, {.04, 3.2}, {.07, 3.24}, {.07, 3.3}, {.03, 3.36}, {.03, 3.75}, {.055, 3.8}, {0, 3.88}}, 14, Painted);
	for (double k : {-1.0, 1.0}) { // Swan's necks, to both tracks.
		std::vector<V3> neck;
		for (int i = 0; i <= 12; i++) { const double t = i / 12.0 * 1.12 * Pi; neck.push_back({k * (.30 - .30 * std::cos(t)), 0, 3.45 + .30 * std::sin(t)}); }
		s.Tube(neck, .020, .016, 8, Painted);
		Lantern(s, {neck.back().x, 0, neck.back().z + .01}, .95);
	}
}

/** Face of a clock that looks along x. */
void Face(Shape &s, V3 c, double r)
{
	const Placed placed(s, s.at.Moved(c));
	s.Bar({-.05, 0, 0}, {.03, 0, 0}, r * 1.12, r * 1.12, 36, Painted);
	s.Bar({.0, 0, 0}, {.05, 0, 0}, r, r, 36, Made(Surface::Lamp, 0xFFFAEC, .5));
	for (int i = 0; i < 12; i++) {
		const double a = i * Pi / 6, in = i % 3 == 0 ? .70 : .80, w = i % 3 == 0 ? .055 : .032;
		const V3 d{0, std::sin(a), std::cos(a)};
		s.Beam(d * (r * in) + V3{.05, 0, 0}, d * (r * .92) + V3{.05, 0, 0}, {0, std::cos(a), -std::sin(a)}, r * w * 2, .012, Iron, .002);
	}
	s.Bar({.04, 0, 0}, {.11, 0, 0}, r * .055, r * .04, 10, Iron);
}

void Clock(Shape &s)
{
	s.Lathe({0, 0, 0}, {{.19, 0}, {.19, .10}, {.12, .18}, {.12, .6}, {.07, .72}, {.05, .9}, {.05, 2.42}, {.10, 2.48}, {.10, 2.56}, {.05, 2.6}}, 16, Painted);
	s.Bar({-.065, 0, 3.0}, {.065, 0, 3.0}, .44, .44, 32, Painted);
	for (double k : {-1.0, 1.0}) { const Placed placed(s, s.at.Turned(k > 0 ? 0 : Pi)); Face(s, {.06, 0, 3.0}, .36); }
	s.Lathe({0, 0, 3.42}, {{.09, 0}, {.09, .05}, {.04, .10}, {.07, .19}, {.02, .30}, {0, .31}}, 12, Brass);
	for (double k : {-1.0, 1.0}) { const V3 curl[] = {{0, k * .05, 2.55}, {0, k * .22, 2.52}, {0, k * .34, 2.62}, {0, k * .30, 2.72}}; s.Tube(curl, .018, .012, 6, Painted); }
}

void Hand(Shape &s, double length, double width)
{
	/* Points up. It turns around the x axis. */
	const V3 o[] = {{0, -width * .6, -length * .18}, {0, width * .6, -length * .18}, {0, width, length * .55}, {0, 0, length}, {0, -width, length * .55}};
	s.Plate(o, 0, .008, Iron);
	s.Bar({0, 0, 0}, {.012, 0, 0}, width * 1.8, width * 1.6, 12, Iron);
}

void NameBoard(Shape &s, bool wall)
{
	/* The game writes the name on it. */
	const double z0 = wall ? 0 : 1.55, half = wall ? 1.55 : 1.15, high = .5;
	const Placed placed(s, s.at.Moved({wall ? .05 : 0, 0, 0}));
	if (!wall) for (double k : {-1.0, 1.0}) {
		s.Lathe({0, k * (half + .06), 0}, {{.09, 0}, {.09, .06}, {.045, .12}, {.04, 2.2}, {.07, 2.24}, {.04, 2.30}, {.055, 2.37}, {0, 2.43}}, 12, Painted);
	}
	s.Box({-.045, -half, z0}, {.045, half, z0 + high}, Sign, .012);
	for (double k : {-1.0, 1.0}) {
		if (wall && k < 0) continue;
		const Placed side(s, s.at.Turned(k > 0 ? 0 : Pi));
		s.Box({.04, -half + .06, z0 + .06}, {.054, half - .06, z0 + high - .06}, White, .004);
		s.Box({.05, -half + .09, z0 + .085}, {.058, half - .09, z0 + .10}, Sign, .001);
		s.Box({.05, -half + .09, z0 + high - .10}, {.058, half - .09, z0 + high - .085}, Sign, .001);
	}
}

void Timetable(Shape &s)
{
	Random r(521);
	for (double y : {-.72, .72}) s.Box({-.05, y - .05, 0}, {.05, y + .05, 2.15}, Sign, .015);
	s.Box({-.045, -.67, .72}, {.045, .67, 2.0}, Sign.Times(.85), .015);
	for (double k : {-1.0, 1.0}) {
		const Placed side(s, s.at.Turned(k > 0 ? 0 : Pi));
		constexpr uint32_t PAPER[] = {0xFBF4DF, 0xE9C46A, 0x7FB0C4, 0xE58A6A};
		for (int i = 0; i < 3; i++) {
			const double y = -.41 + i * .41;
			s.Box({.04, y - .17, .85}, {.052, y + .17, 1.9}, White, .003);
			if (i == 1) { // A poster: hills, a sun and a train.
				s.Box({.05, y - .15, .88}, {.055, y + .15, 1.87}, Made(Surface::Plain, PAPER[2], .6), .001);
				s.Bar({.05, y + .05, 1.62}, {.057, y + .05, 1.62}, .07, .07, 16, Made(Surface::Plain, PAPER[1], .6));
				const V3 hill[] = {{0, y - .15, .88}, {0, y + .15, .88}, {0, y + .15, 1.35}, {0, y + .02, 1.24}, {0, y - .15, 1.12}};
				s.Plate(hill, .05, .058, Made(Surface::Plain, 0x5E8F4A, .7));
				s.Box({.05, y - .11, 1.0}, {.061, y + .10, 1.08}, Made(Surface::Plain, 0xB23A34, .6), .002);
			} else for (int row = 0; row < 15; row++) s.Box({.05, y - .14, .92 + row * .062}, {.0545, y - .14 + r.In(.12, .27), .935 + row * .062}, Iron, .001);
		}
	}
	const V3 roof[] = {{0, -.85, 2.12}, {0, .85, 2.12}, {0, 0, 2.42}};
	s.Plate(roof, -.09, .09, Sign);
	for (double k : {-1.0, 1.0}) s.Beam({0, k * .92, 2.12}, {0, 0, 2.45}, {1, 0, 0}, .30, .05, Zinc, .01);
}

void PlatformBench(Shape &s)
{
	/* Seats on both sides. */
	const Paint wood = Made(Surface::Wood, 0xFFFFFF, .6, true);
	for (double y : {-.85, 0.0, .85}) {
		for (double k : {-1.0, 1.0}) {
			const V3 leg[] = {{k * .06, y, .40}, {k * .30, y, .42}, {k * .52, y, .42}, {k * .54, y, .30}, {k * .46, y, .15}, {k * .52, y, 0}};
			s.Tube(leg, .022, .020, 8, Iron);
			if (y != 0) { const V3 arm[] = {{k * .10, y, .66}, {k * .34, y, .68}, {k * .52, y, .64}, {k * .54, y, .52}, {k * .52, y, .43}}; s.Tube(arm, .018, .018, 8, Iron); }
		}
		s.Bar({0, y, 0}, {0, y, .95}, .024, .020, 8, Iron);
	}
	for (double k : {-1.0, 1.0}) {
		for (int i = 0; i < 4; i++) { const double x = k * (.16 + i * .105); s.Box({x - .044, -1.0, .44}, {x + .044, 1.0, .468}, wood, .008); }
		for (int i = 0; i < 3; i++) s.Beam({k * (.10 - i * .022), -1.0, .58 + i * .13}, {k * (.10 - i * .022), 1.0, .58 + i * .13}, {-k * .17, 0, 1}, .095, .022, wood, .008);
	}
}

void Tub(Shape &s)
{
	Random r(523);
	s.Lathe({0, 0, 0}, {{0, 0}, {.40, 0}, {.40, .06}, {.34, .11}, {.44, .46}, {.49, .48}, {.49, .55}, {.42, .55}, {.42, .50}, {0, .52}}, 22, Limestone);
	for (int i = 0; i < 150; i++) { const double a = i * 2.4, q = .42 * std::sqrt((i + .5) / 150), u = r.Around(.4), v = r.Around(.4), z = r.In(.52, .64); Leaf(s, {q * std::cos(a), q * std::sin(a), z}, Norm({std::cos(a) * .7 + u, std::sin(a) * .7 + v, r.In(-.1, 1)}), {0, 0, 1}, r.In(.12, .20), .07, Vary(Green, r, .22)); }
	constexpr uint32_t PETALS[] = {0xE2443F, 0xFFF3E0, 0xF7B52C};
	for (int i = 0; i < 60; i++) { const double a = i * 2.4, t = (i + .5) / 60, q = .47 * std::sqrt(t), u = r.Around(.3), v = r.Around(.3); Bloom(s, {q * std::cos(a), q * std::sin(a), .84 - .20 * t + r.Around(.03)}, Norm({std::cos(a) * t + u, std::sin(a) * t + v, 1}), r.In(.045, .06), Vary(Made(Surface::Leaf, PETALS[std::min(2, static_cast<int>(t * 3))], .6), r, .1)); }
}

void Luggage(Shape &s)
{
	Random r(529);
	const Paint wood = Made(Surface::Wood, 0xFFFFFF, .7, true);
	for (int i = 0; i < 6; i++) s.Box({-.42 + i * .142, -.85, .40}, {-.29 + i * .142, .85, .44}, Vary(wood, r, .08), .008);
	for (double y : {-.8, .8}) s.Box({-.43, y - .04, .33}, {.43, y + .04, .40}, wood.Times(.8), .01);
	for (double y : {-.5, .5}) {
		s.Bar({-.47, y, .20}, {.47, y, .20}, .018, .018, 8, Iron);
		for (double k : {-1.0, 1.0}) {
			std::vector<V3> rim;
			for (int i = 0; i <= 20; i++) { const double t = 2 * Pi * i / 20; rim.push_back({k * .46, y + .18 * std::cos(t), .20 + .18 * std::sin(t)}); }
			s.Tube(rim, .020, .020, 6, Iron);
			for (int i = 0; i < 8; i++) { const double t = i * Pi / 4; s.Bar({k * .46, y, .20}, {k * .46, y + .17 * std::cos(t), .20 + .17 * std::sin(t)}, .010, .010, 5, Iron, false); }
		}
		s.Box({-.30, y - .03, .20}, {.30, y + .03, .34}, wood.Times(.8), .01);
	}
	const V3 handle[] = {{-.30, -.85, .42}, {-.30, -1.0, .75}, {-.27, -1.05, 1.0}, {.27, -1.05, 1.0}, {.30, -1.0, .75}, {.30, -.85, .42}};
	s.Tube(handle, .018, .018, 8, Iron);
	auto trunk = [&](V3 at, V3 size, double turn, uint32_t skin) {
		const Placed placed(s, s.at.Moved(at).Turned(turn));
		const V3 h = size * .5;
		const Paint p = Made(Surface::Cloth, skin, .65);
		s.Box({-h.x, -h.y, 0}, {h.x, h.y, size.z}, p, .035);
		for (double y : {-h.y * .55, h.y * .55}) s.Box({-h.x - .008, y - .022, -.002}, {h.x + .008, y + .022, size.z + .008}, DarkOak, .008);
		s.Box({-h.x - .005, -h.y - .005, size.z * .62}, {h.x + .005, h.y + .005, size.z * .62 + .02}, Brass, .004);
		const V3 grip[] = {{h.x, -.09, size.z * .5}, {h.x + .04, -.08, size.z * .5}, {h.x + .04, .08, size.z * .5}, {h.x, .09, size.z * .5}};
		s.Tube(grip, .012, .012, 6, DarkOak);
	};
	trunk({0, .34, .44}, {.55, .78, .40}, .05, 0x9A4B32);
	trunk({.03, -.44, .44}, {.48, .64, .30}, -.08, 0x3F6E7A);
	trunk({-.02, -.42, .74}, {.36, .52, .20}, .16, 0xD9A24A);
	trunk({.02, .38, .84}, {.38, .56, .24}, -.12, 0x5C7A46);
	s.Lathe({0, .36, 1.08}, {{0, 0}, {.17, 0}, {.18, .03}, {.18, .17}, {.14, .19}, {0, .195}}, 18, Made(Surface::Cloth, 0xE7C7A0, .7)); // Box for a hat.
}

void Bin(Shape &s)
{
	s.Lathe({0, 0, 0}, {{0, 0}, {.19, 0}, {.19, .04}, {.17, .06}}, 18, Iron);
	for (int i = 0; i < 18; i++) { const double a = i * Pi / 9; s.Beam({.19 * std::cos(a), .19 * std::sin(a), .05}, {.235 * std::cos(a), .235 * std::sin(a), .74}, {-std::sin(a), std::cos(a), 0}, .055, .014, Painted, .004); }
	for (double z : {.16, .60}) { const double q = .20 + .045 * z / .7; s.Lathe({0, 0, z}, {{q, 0}, {q + .012, 0}, {q + .014, .035}, {q, .035}}, 18, Iron); }
	s.Lathe({0, 0, .05}, {{.17, 0}, {.21, .66}}, 18, Iron.Times(.6));
	s.Lathe({0, 0, .72}, {{.25, 0}, {.27, .03}, {.25, .06}, {.17, .10}, {.15, .10}, {.15, .02}, {0, .02}}, 18, Painted);
}

/** Railing between two places at the same height above a walk, made of posts and crosses. */
void Railing(Shape &s, V3 a, V3 b, int parts)
{
	const V3 up{0, 0, 1.12}, d = Norm({(b - a).x, (b - a).y, 0}), side = Cross({0, 0, 1}, d);
	for (double z : {.10, 1.10}) s.Beam(a + V3{0, 0, z}, b + V3{0, 0, z}, side, .07, .07, Painted, .012);
	for (int i = 0; i <= parts; i++) { const V3 p = Mix(a, b, static_cast<double>(i) / parts); s.Beam(p, p + up, side, .06, .06, Painted, .012); }
	for (int i = 0; i < parts; i++) {
		const V3 p = Mix(a, b, static_cast<double>(i) / parts), q = Mix(a, b, static_cast<double>(i + 1) / parts), m = (p + q) * .5 + V3{0, 0, .60};
		for (double k : {-1.0, 1.0}) s.Beam(p + V3{0, 0, k > 0 ? .13 : 1.07} + side * (k * .012), q + V3{0, 0, k > 0 ? 1.07 : .13} + side * (k * .012), side, .022, .035, White, .004);
		s.Bar(m - side * .03, m + side * .03, .06, .06, 12, Painted);
	}
}

void Stairs(Shape &s)
{
	/* From y = 0 up along y, to a landing from which the bridge goes both ways. */
	constexpr double WIDE = .9, RUN = STAIRS_LENGTH - 1.8;
	constexpr int STEPS = 34;
	Random r(541);
	for (int i = 0; i < STEPS; i++) {
		const double y = RUN * i / STEPS, z = BRIDGE_HEIGHT * (i + 1) / STEPS;
		s.Box({-WIDE + .05, y, z - .05}, {WIDE - .05, y + RUN / STEPS + .03, z}, Vary(Oak, r, .10), .010);
		s.Box({-WIDE + .06, y + .012, z - BRIDGE_HEIGHT / STEPS}, {WIDE - .06, y + .03, z - .05}, Painted.Times(.8), .003);
	}
	const V3 foot{0, 0, 0}, top{0, RUN, BRIDGE_HEIGHT};
	for (double k : {-1.0, 1.0}) {
		const V3 e{k * WIDE, 0, 0};
		s.Beam(foot + e - V3{0, 0, .02}, top + e - V3{0, 0, .10}, {1, 0, 0}, .08, .34, Painted, .02);
		Railing(s, foot + e + V3{0, .05, .14}, top + e + V3{0, 0, .06}, 9);
		s.Lathe(e + V3{0, -.02, 0}, {{.13, 0}, {.13, .08}, {.09, .13}, {.075, 1.25}, {.11, 1.30}, {.06, 1.38}, {.09, 1.48}, {0, 1.56}}, 14, Painted);
		for (double y : {RUN * .55, RUN + .12, STAIRS_LENGTH - .12}) {
			const double high = y < RUN ? BRIDGE_HEIGHT * .55 - .2 : BRIDGE_HEIGHT - .12;
			s.Lathe({k * (WIDE - .05), y, 0}, {{.16, 0}, {.16, .10}, {.10, .18}, {.10, .55}, {.075, .65}, {.065, high - .25}, {.11, high - .08}, {.11, high}}, 14, Painted);
		}
		for (double y : {RUN + .12, STAIRS_LENGTH - .12}) s.Beam({k * (WIDE - .05), y, BRIDGE_HEIGHT - 1.0}, {k * .15, y, BRIDGE_HEIGHT - .15}, {0, 1, 0}, .05, .07, Painted, .01);
	}
	s.Box({-WIDE, RUN, BRIDGE_HEIGHT - .16}, {WIDE, STAIRS_LENGTH, BRIDGE_HEIGHT - .05}, Painted, .02);
	for (int i = 0; i < 9; i++) s.Box({-WIDE + .02, RUN + .01 + i * .198, BRIDGE_HEIGHT - .06}, {WIDE - .02, RUN + .195 + i * .198, BRIDGE_HEIGHT - .004}, Vary(Oak, r, .10), .008);
	Railing(s, {-WIDE, STAIRS_LENGTH - .04, BRIDGE_HEIGHT}, {WIDE, STAIRS_LENGTH - .04, BRIDGE_HEIGHT}, 2);
	for (double k : {-1.0, 1.0}) { s.Bar({k * WIDE, STAIRS_LENGTH - .04, BRIDGE_HEIGHT + 1.1}, {k * WIDE, STAIRS_LENGTH - .04, BRIDGE_HEIGHT + 2.5}, .035, .028, 8, Painted); Lantern(s, {k * WIDE, STAIRS_LENGTH - .04, BRIDGE_HEIGHT + 3.02}, 1.0); }
}

void Footbridge(Shape &s)
{
	/* 2 m of bridge along y. Its walk lies at z = 0. */
	Random r(547);
	for (int i = 0; i < 10; i++) s.Box({-.86, -1.0 + i * .2 + .006, -.055}, {.86, -1.0 + (i + 1) * .2 - .006, -.002}, Vary(Oak, r, .10), .008);
	s.Box({-.88, -.05, -.17}, {.88, .05, -.056}, Painted, .015);
	for (double k : {-1.0, 1.0}) {
		s.Box({k * .90 - .05, -1.01, -.22}, {k * .90 + .05, 1.01, .02}, Painted, .02);
		Railing(s, {k * .90, -1.0, .02}, {k * .90, 1.0, .02}, 2);
	}
}

/* ---- Footbridges of the other worlds, in the order of PortLook(). Their walks, sizes and lamps are those of Stairs() and Footbridge(). ---- */

const Paint Timber = Made(Surface::Wood, 0x6B4A32, .85), Bamboo = Made(Surface::Wood, 0xC9A45C, .6), Mud = Made(Surface::Plaster, 0xEBD2A6, .92), TileBlue = Made(Surface::Tile, 0x2F86A8, .35), Straw = Made(Surface::Cloth, 0xB8924F, .95);

/** A rail from a to b, 1.1 m high. `parts` of about 1.1 m each. */
void WorldRail(Shape &s, V3 a, V3 b, int parts, int world)
{
	const V3 up{0, 0, 1}, d = Norm({(b - a).x, (b - a).y, 0}), side = Cross(up, d);
	const auto line = [&](double z, double wide, double high, const Paint &p) { s.Beam(a + up * z, b + up * z, side, wide, high, p, .01); };
	switch (world) {
		case 0:
			/* Boards along it, a beam on top in the colour of the company. */
			for (int i = 0; i < 3; i++) line(.16 + i * .27, .045, .23, i % 2 ? Oak : Oak.Times(.85));
			line(1.06, .11, .09, Painted);
			for (int i = 0; i <= parts; i++) { const V3 p = Mix(a, b, double(i) / parts); s.Beam(p - up * .05, p + up * 1.03, side, .11, .11, Timber, .01); }
			break;
		case 1:
			/* A wall of clay with tiles in it. */
			line(.48, .13, 1.0, Mud); line(1.04, .19, .09, Made(Surface::Stone, 0xD9B98A, .85)); line(.06, .145, .10, Painted);
			for (int i = 0; i < parts * 2; i++) { const V3 p = Mix(a, b, (i + .5) / (parts * 2)) + up * .60, q = (b - a) * (.10 / Len(b - a)); for (double k : {-1.0, 1.0}) { const V3 m = p + side * (k * .068); V3 c[] = {m - q * 1.3, m - up * .15, m + q * 1.3, m + up * .15}; if (k > 0) s.Quad(c[0], c[3], c[2], c[1], TileBlue); else s.Quad(c[0], c[1], c[2], c[3], TileBlue); } }
			break;
		case 2:
			/* Poles of bamboo, tied with ropes. */
			for (double z : {.12, 1.05}) s.Bar(a + up * z, b + up * z, .05, .045, 8, z > 1 ? Bamboo : Timber);
			for (int i = 0; i < parts; i++) { const V3 p = Mix(a, b, double(i) / parts), q = Mix(a, b, double(i + 1) / parts), m = Mix(p, q, .5); for (double k : {-1.0, 1.0}) { s.Bar(p + up * (k > 0 ? .12 : 1.05), m + up * (k > 0 ? 1.05 : .12), .026, .026, 6, Bamboo.Times(.9), false); s.Bar(m + up * (k > 0 ? .12 : 1.05), q + up * (k > 0 ? 1.05 : .12), .026, .026, 6, Bamboo.Times(.9), false); } }
			for (int i = 0; i <= parts; i++) { const V3 p = Mix(a, b, double(i) / parts); s.Bar(p - up * .05, p + up * 1.14, .055, .05, 8, Timber); s.Bar(p + up * 1.01, p + up * 1.09, .065, .065, 8, Painted); }
			break;
		default:
			/* Coloured sticks with balls on them. */
			s.Bar(a + up * 1.05, b + up * 1.05, .055, .055, 10, White); s.Bar(a + up * .14, b + up * .14, .05, .05, 10, Painted);
			for (int i = 0; i <= parts * 2; i++) { const V3 p = Mix(a, b, double(i) / (parts * 2)); s.Bar(p + up * .1, p + up * 1.05, .035, .035, 8, ToyPaint(i)); if (i % 2 == 0) s.Blob(p + up * 1.15, {.10, .10, .10}, 10, ToyPaint(i / 2 + 3)); }
			break;
	}
}

/** 1.8 m or more of roof along y over a walk at z = 0: shingles or straw. */
void WalkRoof(Shape &s, double half, bool straw, bool posts, Random &r)
{
	constexpr double WIDE = 1.30, EAVES = 2.30, RIDGE = 3.05;
	const int rows = straw ? 3 : 5, many = straw ? 2 : std::max(4, static_cast<int>(half * 4));
	for (double k : {-1.0, 1.0}) {
		for (int i = 0; i < rows; i++) for (int j = 0; j < many; j++) {
			const double t0 = double(i) / rows - .03, t1 = (i + 1.25) / rows, y = -half + 2 * half * (j + .5) / many, lift = straw ? .09 : .03;
			const V3 low{k * WIDE * (1 - t0), y, EAVES + (RIDGE - EAVES) * t0 + lift}, high{k * WIDE * (1 - std::min(t1, 1.0)), y, EAVES + (RIDGE - EAVES) * std::min(t1, 1.0) + .01};
			s.Beam(low, high, {0, 1, 0}, 2 * half / many, straw ? .16 : .035, straw ? Vary(Straw, r, .10) : Vary(Made(Surface::Wood, 0x6B5644, .9), r, .14), straw ? .03 : 0);
		}
		s.Box({k * 1.02 - .05, -half, 2.28}, {k * 1.02 + .05, half, 2.40}, Timber, 0);
	}
	if (straw) s.Bar({0, -half, RIDGE + .08}, {0, half, RIDGE + .08}, .15, .15, 10, Straw.Times(.85)); else s.Beam({0, -half, RIDGE + .05}, {0, half, RIDGE + .05}, {1, 0, 0}, .22, .07, Painted, .01);
	if (!posts) return;
	/* Posts and a beam from side to side. */
	for (double k : {-1.0, 1.0}) { if (straw) s.Bar({k * .97, 0, -.1}, {k * .97, 0, 2.4}, .065, .055, 8, Timber); else s.Box({k * .97 - .07, -.07, -.1}, {k * .97 + .07, .07, 2.4}, Timber, .01); s.Beam({k * .95, 0, 1.75}, {k * .45, 0, 2.28}, {0, 1, 0}, .07, .08, Timber, 0); }
	s.Box({-1.02, -.05, 2.26}, {1.02, .05, 2.38}, Timber, 0);
}

void WorldStairs(Shape &s, int world)
{
	constexpr double WIDE = .9, RUN = STAIRS_LENGTH - 1.8;
	constexpr int STEPS = 34;
	Random r(551 + world);
	const Paint step[] = {Oak, Made(Surface::Stone, 0xD9B98A, .85), Timber, White};
	for (int i = 0; i < STEPS; i++) {
		const double y = RUN * i / STEPS, z = BRIDGE_HEIGHT * (i + 1) / STEPS;
		const Paint p = world == 3 ? ToyPaint(i / 2) : Vary(step[world], r, .09);
		s.Box({-WIDE + .05, y, z - .05}, {WIDE - .05, y + RUN / STEPS + .03, z}, p, .010);
		s.Box({-WIDE + .06, y + .012, z - BRIDGE_HEIGHT / STEPS}, {WIDE - .06, y + .03, z - .05}, p.Times(.75), 0);
	}
	const V3 foot{0, 0, 0}, top{0, RUN, BRIDGE_HEIGHT};
	const Paint beam = world == 1 ? Mud : world == 3 ? White : Timber;
	for (double k : {-1.0, 1.0}) {
		const V3 e{k * WIDE, 0, 0};
		s.Beam(foot + e - V3{0, 0, .02}, top + e - V3{0, 0, .10}, {1, 0, 0}, world == 1 ? .14 : .10, .34, beam, .02);
		WorldRail(s, foot + e + V3{0, .05, .14}, top + e + V3{0, 0, .06}, 9, world);
		/* Posts below it. */
		for (double y : {RUN * .55, RUN + .12, STAIRS_LENGTH - .12}) {
			const double high = y < RUN ? BRIDGE_HEIGHT * .55 - .2 : BRIDGE_HEIGHT - .12, x = k * (WIDE - .05);
			if (world == 0) { s.Box({x - .10, y - .10, 0}, {x + .10, y + .10, high}, Timber, .02); s.Box({x - .16, y - .16, 0}, {x + .16, y + .16, .35}, Rubble, .03); }
			else if (world == 1) { s.Box({x - .15, y - .15, 0}, {x + .15, y + .15, high}, Mud, .04); s.Box({x - .18, y - .18, 0}, {x + .18, y + .18, .5}, Painted, .03); s.Box({x - .19, y - .19, high - .22}, {x + .19, y + .19, high - .04}, Mud.Times(.92), .02); }
			else if (world == 2) { s.Bar({x, y, 0}, {x, y, high}, .11, .09, 10, Timber); s.Bar({x, y, 0}, {x, y, .25}, .17, .14, 10, Rubble); for (double z : {.4, .9}) s.Bar({x, y, high * z}, {x, y, high * z + .09}, .115, .115, 10, Bamboo); }
			else for (int i = 0; i < 8; i++) s.Bar({x, y, high * i / 8}, {x, y, high * (i + 1) / 8}, .10, .10, 12, i % 2 ? White : ToyPaint(int(y) + (k > 0)), i == 7);
		}
		for (double y : {RUN + .12, STAIRS_LENGTH - .12}) s.Beam({k * (WIDE - .05), y, BRIDGE_HEIGHT - 1.0}, {k * .15, y, BRIDGE_HEIGHT - .15}, {0, 1, 0}, .07, .09, beam, .01);
		if (world == 1) { const V3 c{k * WIDE, RUN, BRIDGE_HEIGHT}; s.Box(c - V3{.12, .12, .16}, c + V3{.12, .12, 1.18}, Mud, .03); }
		/* Where the stairs begin. */
		if (world == 3) { s.Bar(e, e + V3{0, 0, 1.3}, .10, .10, 12, Painted); s.Blob(e + V3{0, 0, 1.45}, {.20, .20, .20}, 14, ToyPaint(k > 0 ? 0 : 2)); }
		else if (world == 1) { s.Box(e - V3{.15, .17, 0}, e + V3{.15, .13, 1.34}, Mud, .04); s.Lathe(e + V3{0, -.02, 1.34}, {{.13, 0}, {.12, .07}, {.05, .15}, {0, .17}}, 12, TileBlue); }
		else { s.Box(e - V3{.09, .11, 0}, e + V3{.09, .07, 1.36}, Timber, .02); s.Lathe(e + V3{0, -.02, 1.36}, {{.12, 0}, {.12, .05}, {0, .14}}, 8, Painted); }
	}
	s.Box({-WIDE, RUN, BRIDGE_HEIGHT - .16}, {WIDE, STAIRS_LENGTH, BRIDGE_HEIGHT - .05}, beam, .02);
	for (int i = 0; i < 9; i++) s.Box({-WIDE + .02, RUN + .01 + i * .198, BRIDGE_HEIGHT - .06}, {WIDE - .02, RUN + .195 + i * .198, BRIDGE_HEIGHT - .004}, world == 3 ? ToyPaint(i) : Vary(step[world], r, .09), .008);
	WorldRail(s, {-WIDE, STAIRS_LENGTH - .04, BRIDGE_HEIGHT}, {WIDE, STAIRS_LENGTH - .04, BRIDGE_HEIGHT}, 2, world);
	if (world == 0 || world == 2) {
		/* A roof along the bridge, with posts at its ends that leave the way free. */
		Frame f = s.at.Moved({0, RUN + .9, BRIDGE_HEIGHT}); f = f.Turned(Pi / 2);
		const Placed p(s, f);
		for (double y : {-.9, .9}) for (double k : {-1.0, 1.0}) s.Box({k * .97 - .06, y - .06, -.1}, {k * .97 + .06, y + .06, 2.35}, Timber, .01);
		WalkRoof(s, 1.05, world == 2, false, r);
		Lantern(s, {0, 0, 2.28}, .8);
	} else for (double k : {-1.0, 1.0}) { s.Bar({k * WIDE, STAIRS_LENGTH - .04, BRIDGE_HEIGHT + 1.1}, {k * WIDE, STAIRS_LENGTH - .04, BRIDGE_HEIGHT + 2.5}, .04, .03, 8, Painted); Lantern(s, {k * WIDE, STAIRS_LENGTH - .04, BRIDGE_HEIGHT + 3.02}, 1.0); }
}

void WorldFootbridge(Shape &s, int world)
{
	Random r(561 + world);
	const Paint walk = world == 0 ? Oak : world == 1 ? Made(Surface::Stone, 0xD9B98A, .85) : Timber, beam = world == 1 ? Mud : world == 3 ? White : Timber;
	for (int i = 0; i < 10; i++) s.Box({-.86, -1.0 + i * .2 + .006, -.055}, {.86, -1.0 + (i + 1) * .2 - .006, -.002}, world == 3 ? ToyPaint(i) : Vary(walk, r, .09), .008);
	s.Box({-.88, -.05, -.17}, {.88, .05, -.056}, beam, .015);
	for (double k : {-1.0, 1.0}) {
		s.Box({k * .90 - .06, -1.01, -.22}, {k * .90 + .06, 1.01, .02}, beam, .02);
		WorldRail(s, {k * .90, -1.0, .02}, {k * .90, 1.0, .02}, 2, world);
	}
	if (world == 0 || world == 2) WalkRoof(s, 1.0, world == 2, true, r);
}

} // namespace

void MakeStation(Shape &s, int index)
{
	if (index >= piece::FOOTBRIDGE_COLD) { WorldFootbridge(s, index - piece::FOOTBRIDGE_COLD); return; }
	if (index >= piece::STAIRS_COLD) { WorldStairs(s, index - piece::STAIRS_COLD); return; }
	if (index >= piece::CANOPY_TILE) {
		const int k = index - piece::CANOPY_TILE;
		const bool slim = k >= CANOPY_LOOKS - 1;
		Canopy(s, slim ? SLIM : WIDE, slim, static_cast<CanopyLook>(k % (CANOPY_LOOKS - 1) + 1));
		return;
	}
	switch (index) {
		case piece::EDGE: Edge(s); break;
		case piece::CANOPY: Canopy(s, WIDE, false); break;
		case piece::CANOPY_END: CanopyEnd(s, WIDE); break;
		case piece::CANOPY_SLIM: Canopy(s, SLIM, true); break;
		case piece::CANOPY_SLIM_END: CanopyEnd(s, SLIM); break;
		case piece::CANOPY_POSTS: for (double x : {-WIDE.post, WIDE.post}) Column(s, x, 0, WIDE.eaves + (WIDE.half - WIDE.post) * (WIDE.ridge - WIDE.eaves) / WIDE.half - .20, .95, true); break;
		case piece::CANOPY_SLIM_POSTS: Column(s, 0, 0, SLIM.ridge - .22, 1.05, true); break;
		case piece::PLATFORM_LAMP: PlatformLamp(s); break;
		case piece::CLOCK: Clock(s); break;
		case piece::HAND_HOUR: Hand(s, .25, .022); break;
		case piece::HAND_MINUTE: Hand(s, .37, .016); break;
		case piece::WALL_CLOCK: s.Bar({0, 0, 0}, {.06, 0, 0}, .52, .52, 36, White); Face(s, {.08, 0, 0}, .42); break;
		case piece::NAME_BOARD: NameBoard(s, false); break;
		case piece::NAME_SIGN: NameBoard(s, true); break;
		case piece::TIMETABLE: Timetable(s); break;
		case piece::PLATFORM_BENCH: PlatformBench(s); break;
		case piece::TUB: Tub(s); break;
		case piece::LUGGAGE: Luggage(s); break;
		case piece::BIN: Bin(s); break;
		case piece::STAIRS: Stairs(s); break;
		default: Footbridge(s); break;
	}
}

} // namespace rv::art
