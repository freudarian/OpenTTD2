// Riverfold: wagons and coaches after the first ones. x points forward, y to the left, and z = 0 is the top of the rails.
#include "hull.h"
#include "rail_kit.h"

namespace rv::art {

using namespace railyard;

namespace {

using namespace colour;
using rail::Livery, rail::Black, rail::Lining, rail::Signal, rail::Steel, rail::Pale, rail::Roofing;
using vehicle::Ivory, vehicle::Chrome, vehicle::Silver, vehicle::Night, vehicle::Red;

const Paint Grey = Made(Surface::Metal, 0x6E767B, .5), Boards = Made(Surface::Wood, 0xFFFFFF, .55, true), Wood = Made(Surface::Wood, 0xC48F5A, .75), Inner = Made(Surface::Wood, 0x9A7048, .85), Straw = Made(Surface::Plain, 0xE0BC62, .9);

Level Both(double z, double end, double half, double round) { return {z, end, -end, half, round}; }

/** Boxes on the side of a wagon, `in` and `out` from a distance `y` to its middle. */
struct Flank {
	Shape &s;
	double k, y;
	void operator()(double x0, double x1, double z0, double z1, double in, double out, const Paint &p, double bevel = .012) const { this->s.Box({x0, std::min(this->k * (this->y - in), this->k * (this->y + out)), z0}, {x1, std::max(this->k * (this->y - in), this->k * (this->y + out)), z1}, p, bevel); }
};
/** Flat convex shape in x and z, from y0 to y1. The places go around so that they run from x to z. */
void Panel(Shape &s, std::vector<V3> places, double y0, double y1, const Paint &p)
{
	Frame f = s.at;
	f.x = s.at.y; f.y = s.at.z; f.z = s.at.x;
	const Placed placed(s, f);
	std::vector<V3> o;
	for (auto i = places.rbegin(); i != places.rend(); ++i) o.push_back({0, i->z, i->x});
	s.Plate(o, y0, y1, p);
}
} // namespace
namespace railyard {
void Ladder(Shape &s, double x, double y0, double y1, double z0, double z1)
{
	for (double y : {y0, y1}) s.Bar({x, y, z0}, {x, y, z1}, .014, .014, 6, Black);
	for (double z = z0 + .12; z < z1; z += .30) s.Bar({x, y0, z}, {x, y1, z}, .013, .013, 6, Black);
}
}
namespace {
} // namespace
namespace railyard {
/** Steps and hooks at the corners, for people who couple the wagons. */
void Corner(Shape &s, double beam)
{
	for (double y : {-1.10, 1.10}) s.Box({beam - .06, y - .06, 1.24}, {beam + .02, y + .06, 1.40}, Black, .01);
	for (double y : {-1.30, 1.30}) { for (double x : {-.30, .02}) s.Box({beam - .10 + x - .012, y - .02, .62}, {beam - .10 + x + .012, y + .02, 1.05}, Black, .004); s.Box({beam - .42, y - .10, .60}, {beam - .06, y + .10, .63}, Grey, .006); }
}
}
namespace {
void Wheel(Shape &s, double x, double k, double z) { const Placed wheel(s, AlongY(s.at.Moved({x, k * 1.34, z}))); s.Lathe({0, 0, 0}, {{.17, -.018}, {.20, -.018}, {.20, .018}, {.17, .018}, {.17, -.018}}, 20, Signal); for (int i = 0; i < 4; i++) { const double t = i * Pi / 4; s.Bar({-.18 * std::cos(t), -.18 * std::sin(t), 0}, {.18 * std::cos(t), .18 * std::sin(t), 0}, .013, .013, 6, Signal, false); } }
} // namespace
namespace railyard {
void Tanks(Shape &s) { const Placed along(s, AlongX(s.at.Moved({-.6, .55, .74}))); s.Lathe({0, 0, 0}, {{0, 0}, {.16, .02}, {.20, .08}, {.20, 1.12}, {.16, 1.18}, {0, 1.20}}, 18, Black.Times(1.3)); }
}
namespace {

/** End wall that follows a round roof. */
void Gable(Shape &s, double x, double half, double floor, double eaves, double rise, const Paint &p)
{
	std::vector<V3> o{{0, -half, floor}, {0, half, floor}, {0, half, eaves}};
	for (int i = 1; i < 14; i++) { const double t = Pi * i / 14; o.push_back({0, half * std::cos(t), eaves + rise * std::pow(std::sin(t), .75)}); }
	o.push_back({0, -half, eaves});
	const Placed at(s, s.at.Moved({x, 0, 0}));
	s.Plate(o, -.05, 0, p);
}
void RoofOver(Shape &s, double half, double eaves, double rise, double x, int ribs)
{
	Sheet(s, Arc(half + .07, eaves + .02, rise + .04, 22), -x, x, .045, Roofing, Roofing.Times(.7));
	for (int i = 0; i < ribs; i++) { std::vector<V3> rib = Arc(half + .065, eaves + .035, rise + .055, 16); for (V3 &p : rib) p.x = -x + .06 + i * (2 * x - .12) / (ribs - 1); s.Tube(rib, .018, .018, 6, Roofing.Times(.8)); }
}

void Van(Shape &s)
{
	constexpr double END = 5.5, BEAM = 5.08, HX = 4.92, HY = 1.36, FLOOR = 1.30, EAVES = 3.22;
	Under(s, BEAM, 3.2); Ends(s, END, BEAM, false); Tanks(s);
	Random r(7210);
	s.Box({-HX, -HY + .02, FLOOR - .08}, {HX, HY - .02, FLOOR + .02}, Black, .012);
	s.Box({-HX + .06, -HY + .10, FLOOR}, {HX - .06, HY - .10, EAVES + .05}, Night, .01);
	for (double k : {-1.0, 1.0}) {
		const Flank box{s, k, HY};
		for (int i = 0; i < 48; i++) { const double x0 = -HX + i * 2 * HX / 48, x1 = x0 + 2 * HX / 48; if (x1 > -.95 && x0 < .95) continue; box(x0 + .003, x1 - .003, FLOOR, EAVES, .06, 0, Vary(Boards, r, .07), .010); }
		box(-HX - .02, HX + .02, FLOOR - .10, FLOOR + .06, .05, .035, Livery.Times(.7), .012);
		box(-HX - .02, HX + .02, EAVES - .10, EAVES + .04, .05, .035, Livery.Times(.7), .012);
		for (double x : {-HX + .05, -2.95, -1.02, 1.02, 2.95, HX - .05}) box(x - .05, x + .05, FLOOR, EAVES, .02, .055, Livery.Times(.7), .012);
		for (double e : {-1.0, 1.0}) for (int i = 0; i < 2; i++) { const double a = e * (1.08 + i * 1.93), b = e * (2.89 + i * 1.93); s.Beam({a, k * (HY + .02), i == 0 ? FLOOR + .10 : EAVES - .14}, {b, k * (HY + .02), i == 0 ? EAVES - .14 : FLOOR + .10}, {0, 1, 0}, .05, .09, Livery.Times(.7), .01); }
		/* The door slides on a bar. */
		for (int i = 0; i < 9; i++) box(-.93 + i * .2067 + .003, -.93 + (i + 1) * .2067 - .003, FLOOR + .02, EAVES - .12, .03, .040, Vary(Wood, r, .08), .008);
		for (double z : {FLOOR + .22, 2.22, EAVES - .34}) box(-.93, .93, z - .05, z + .05, 0, .075, Oak, .010);
		s.Beam({-.80, k * (HY + .055), FLOOR + .30}, {.80, k * (HY + .055), 2.14}, {0, 1, 0}, .035, .09, Oak, .008);
		s.Beam({-.80, k * (HY + .055), 3.0 - .16}, {.80, k * (HY + .055), 2.30}, {0, 1, 0}, .035, .09, Oak, .008);
		s.Bar({-1.0, k * (HY + .075), EAVES - .07}, {2.9, k * (HY + .075), EAVES - .07}, .020, .020, 8, Iron);
		for (double x : {-.6, .6}) { box(x - .04, x + .04, EAVES - .24, EAVES - .04, .0, .09, Iron, .008); }
		box(.70, .86, 2.02, 2.14, 0, .095, Iron, .008);
		/* Openings for air below the roof, a plate, and a chalk mark of the last crew. */
		for (double x : {-3.9, 3.9}) { box(x - .34, x + .34, 2.78, 3.04, .01, .020, Black, .008); for (int i = 0; i < 4; i++) box(x - .31, x + .31, 2.805 + i * .055, 2.835 + i * .055, .0, .040, Livery.Times(.8), .004); }
		box(-2.75, -1.95, 1.48, 1.78, 0, .022, Pale, .006);
		for (int i = 0; i < 3; i++) { const double x = 1.9 + i * .22; s.Bar({x, k * (HY + .012), 1.62}, {x + (i % 2 ? .14 : .05), k * (HY + .012), 1.90}, .008, .008, 5, Pale); }
		for (double z : {.55, .90}) box(-.55, .55, z, z + .035, .20, .05, Oak, .008);
		for (double x : {-.5, .5}) box(x - .015, x + .015, .55, FLOOR - .08, .10, -.07, Black, .004);
	}
	for (double k : {1.0, -1.0}) {
		const Placed placed(s, k > 0 ? s.at : s.at.Turned(Pi));
		Gable(s, HX, HY - .005, FLOOR, EAVES, .44, Vary(Boards, r, .03));
		for (int i = 0; i < 11; i++) s.Box({HX - .01, -1.30 + i * .2364 + .004, FLOOR}, {HX + .015, -1.30 + (i + 1) * .2364 - .004, EAVES + .02}, Vary(Boards, r, .07), .006);
		for (double y : {-1.30, -.45, .45, 1.30}) s.Box({HX - .01, y - .05, 1.22}, {HX + .06, y + .05, EAVES + (std::abs(y) < 1 ? .30 : .0)}, Livery.Times(.7), .012);
		s.Box({HX - .01, -1.32, 2.30}, {HX + .052, 1.32, 2.40}, Livery.Times(.7), .010);
		Ladder(s, HX + .075, .62, 1.10, 1.3, 3.3);
		Corner(s, BEAM);
	}
	RoofOver(s, HY, EAVES, .44, HX + .12, 6);
	for (double x : {-2.4, 2.4}) s.Lathe({x, 0, EAVES + .47}, {{.10, 0}, {.10, .08}, {.17, .09}, {.15, .14}, {0, .17}}, 14, Roofing.Times(.75));
}

/** Deck of boards with iron along its edge. */
void Deck(Shape &s, double hx, double hy, double top, uint64_t seed)
{
	Random r(seed);
	const int n = static_cast<int>(hx * 2 / .26);
	for (int i = 0; i < n; i++) s.Box({-hx + i * 2 * hx / n + .004, -hy + .05, top - .08}, {-hx + (i + 1) * 2 * hx / n - .004, hy - .05, top}, Vary(Inner, r, .12), .008);
	for (double k : {-1.0, 1.0}) s.Box({-hx, k * (hy - .02) - .04, top - .22}, {hx, k * (hy - .02) + .04, top + .02}, Livery.Times(.85), .014);
}

void Flat(Shape &s)
{
	constexpr double END = 6.0, BEAM = 5.58, HX = 5.55, HY = 1.36, TOP = 1.34;
	Under(s, BEAM, 3.8); Ends(s, END, BEAM, false); Tanks(s);
	Deck(s, HX, HY, TOP, 7220);
	for (double k : {-1.0, 1.0}) {
		/* Stakes in iron shoes, with a chain between two of them. */
		for (int i = 0; i < 6; i++) { const double x = -5.0 + i * 2.0; s.Box({x - .07, k * 1.40 - .05, TOP - .26}, {x + .07, k * 1.40 + .05, TOP - .02}, Iron, .012); s.Box({x - .045, k * 1.40 - .04, TOP - .30}, {x + .045, k * 1.40 + .04, 2.72}, Oak, .012); s.Box({x - .052, k * 1.40 - .047, 2.60}, {x + .052, k * 1.40 + .047, 2.66}, Iron, .006); }
		std::vector<V3> chain; for (int i = 0; i <= 10; i++) { const double u = i / 10.0; chain.push_back({1.05 + 1.9 * u, k * 1.455, TOP - .10 - .16 * 4 * u * (1 - u)}); } s.Tube(chain, .012, .012, 5, Iron);
		for (int i = 0; i < 3; i++) { const double a[] = {-3.8, -.6, 3.8}; s.Bar({a[i], k * .85, .62}, {a[i] * .25, k * .85, .62}, .02, .02, 6, Black); }
		s.Box({-1.85, std::min(k * 1.37, k * 1.40), TOP - .19}, {-1.15, std::max(k * 1.37, k * 1.40), TOP - .04}, Pale, .005);
	}
	Wheel(s, 2.6, 1, .98);
	for (double k : {1.0, -1.0}) {
		const Placed placed(s, k > 0 ? s.at : s.at.Turned(Pi));
		Random r(7221);
		for (int i = 0; i < 3; i++) s.Box({HX - .06, -1.28, TOP + .01 + i * .155}, {HX, 1.28, TOP + .155 + i * .155}, Vary(Boards, r, .06), .010);
		for (double y : {-1.1, 0.0, 1.1}) s.Box({HX - .01, y - .045, TOP - .20}, {HX + .035, y + .045, TOP + .50}, Iron, .010);
		Corner(s, BEAM);
	}
}

void Tank(Shape &s)
{
	constexpr double END = 5.2, BEAM = 4.78, Z = 2.34, R = 1.06, HX = 4.32;
	Under(s, BEAM, 2.9); Ends(s, END, BEAM, false); Tanks(s);
	for (double k : {-1.0, 1.0}) { s.Box({-BEAM + .1, k * 1.16 - .20, 1.18}, {BEAM - .1, k * 1.16 + .20, 1.24}, Oak, .01); s.Box({-BEAM + .1, k * 1.36 - .025, 1.06}, {BEAM - .1, k * 1.36 + .025, 1.25}, Livery.Times(.8), .012); }
	for (double x : {-3.1, 0.0, 3.1}) { s.Box({x - .16, -.95, 1.16}, {x + .16, .95, 1.55}, Oak, .03); for (double k : {-1.0, 1.0}) s.Beam({x, k * .60, 1.45}, {x, k * 1.02, 1.84}, {1, 0, 0}, .30, .14, Oak, .02); }
	{ const Placed along(s, AlongX(s.at.Moved({0, 0, Z})));
		s.Lathe({0, 0, 0}, {{0, -HX - .16}, {R * .55, -HX - .13}, {R * .85, -HX - .06}, {R * .97, -HX + .02}, {R, -HX + .10}, {R, HX - .10}, {R * .97, HX - .02}, {R * .85, HX + .06}, {R * .55, HX + .13}, {0, HX + .16}}, 48, Livery);
		for (double x : {-HX + .24, -1.55, 1.55, HX - .24}) s.Lathe({0, 0, x}, {{R - .002, -.05}, {R + .016, -.05}, {R + .016, .05}, {R - .002, .05}}, 48, Livery.Times(.8));
		for (double x : {-3.1, 0.0, 3.1}) s.Lathe({0, 0, x}, {{R - .001, -.028}, {R + .022, -.028}, {R + .022, .028}, {R - .001, .028}}, 48, Brass); }
	for (double x : {-1.55, 1.55}) for (int i = 0; i < 18; i++) { const double t = -.5 + i * (Pi + 1.0) / 17; const V3 d{0, std::cos(t), std::sin(t)}; s.Bar(V3{x, 0, Z} + d * R, V3{x, 0, Z} + d * (R + .032), .018, .012, 6, Livery); }
	/* Two light rings, one with a drop on both sides, rivets along the seams, and hoses on the path. */
	{ const Placed along(s, AlongX(s.at.Moved({0, 0, Z}))); for (double x : {-2.33, 2.33}) { s.Lathe({0, 0, x}, {{R - .002, -.62}, {R + .008, -.62}, {R + .008, .62}, {R - .002, .62}}, 48, Lining); for (double e : {-.66, .66}) s.Lathe({0, 0, x + e}, {{R - .002, -.035}, {R + .012, -.035}, {R + .012, .035}, {R - .002, .035}}, 48, Brass); } }
	{
		Painting side; side.step = .16; side.lift = .012;
		side.on = [=](double x, double z, double k, V3 *out) { const double u = std::clamp((z - Z) / R, -.99, .99); *out = {0, k * std::sqrt(1 - u * u), u}; return V3{x, 0, Z} + *out * R; };
		for (double x : {-2.33}) { // On the other one is the plate.
			std::vector<V3> drop; for (int i = 0; i < 24; i++) { const double t = 2 * Pi * i / 24, thin = std::pow(std::sin(t / 2), 1.4); drop.push_back({x + .30 * std::sin(t) * thin, Z + .02 + .40 * std::cos(t), 0}); }
			side.Patch(s, {x, Z - .10, 0}, drop, Livery);
			Painting over = side; over.lift = .018; const V3 shine[] = {{x - .13, Z - .04, .006}, {x - .15, Z - .14, .026}, {x - .10, Z - .24, .026}, {x - .02, Z - .29, .006}}; over.Line(s, shine, Lining);
		}
	}
	for (double x : {-HX + .24, -1.55, 1.55, HX - .24}) for (int i = 0; i < 30; i++) { const double t = 2 * Pi * i / 30; for (double e : {-.032, .032}) s.Blob(V3{x + e, 0, Z} + V3{0, std::cos(t), std::sin(t)} * (R + .016), {.012, .012, .012}, 5, Livery.Times(.9)); }
	for (double k : {-1.0, 1.0}) {
		for (int ring = 0; ring < 3; ring++) { std::vector<V3> hose; for (int i = 0; i <= 18; i++) { const double t = 2 * Pi * i / 18; hose.push_back({k * 3.86 + .20 * std::cos(t), k * 1.17 + .15 * std::sin(t), 1.27 + ring * .045}); } s.Tube(hose, .022, .022, 7, Black.Times(1.4)); }
		s.Box({k * -3.95 - .22, k * 1.17 - .12, 1.24}, {k * -3.95 + .22, k * 1.17 + .12, 1.42}, Livery.Times(.75), .015); s.Box({k * -3.95 - .04, k * 1.297 - .008, 1.32}, {k * -3.95 + .04, k * 1.297 + .008, 1.38}, Brass, .004);
	}
	/* Dome with a lid, a path around it, and ladders. */
	s.Lathe({0, 0, Z + R - .08}, {{.46, 0}, {.42, .06}, {.42, .34}, {.36, .42}, {.20, .46}, {0, .47}}, 30, Livery);
	s.Lathe({0, 0, Z + R + .36}, {{.26, 0}, {.26, .05}, {.07, .08}, {.05, .13}, {0, .14}}, 22, Brass);
	for (double k : {-1.0, 1.0}) {
		s.Box({-1.05, k * .70 - .17, Z + .92}, {1.05, k * .70 + .17, Z + .955}, Oak, .008);
		for (double x : {-1.0, 1.0}) s.Bar({x, k * .85, Z + .94}, {x, k * .85, Z + 1.45}, .014, .014, 6, Black);
		s.Bar({-1.0, k * .85, Z + 1.45}, {1.0, k * .85, Z + 1.45}, .014, .014, 6, Black);
		for (double x : {-.20, .20}) { const V3 side[] = {{x, k * 1.30, 1.22}, {x, k * 1.22, Z + .30}, {x, k * .87, Z + .95}}; s.Tube(side, .016, .016, 6, Black); }
		for (int i = 0; i < 6; i++) { const double z = 1.42 + i * .28, y = z < Z + .30 ? 1.30 - .08 * (z - 1.22) / (Z - .92) : 1.22 - .35 * (z - Z - .30) / .65; s.Bar({-.20, k * y, z}, {.20, k * y, z}, .013, .013, 6, Black); }
		/* Plates for the name and what is inside. */
		Sheet(s, k > 0 ? std::vector<V3>{{0, (R + .015) * std::cos(-.12), Z + (R + .015) * std::sin(-.12)}, {0, R + .015, Z}, {0, (R + .015) * std::cos(.14), Z + (R + .015) * std::sin(.14)}} : std::vector<V3>{{0, -(R + .015) * std::cos(.14), Z + (R + .015) * std::sin(.14)}, {0, -R - .015, Z}, {0, -(R + .015) * std::cos(-.12), Z + (R + .015) * std::sin(-.12)}}, 1.85, 2.95, .012, Pale, Pale);
		s.Bar({.9, k * .48, .72}, {.9, k * 1.28, .72}, .055, .055, 12, Steel); s.Bar({.9, k * 1.26, .72}, {.9, k * 1.36, .72}, .085, .085, 14, Brass);
	}
	s.Bar({.9, 0, 1.40}, {.9, 0, .72}, .07, .07, 12, Steel);
	s.Bar({.9, -.5, .72}, {.9, .5, .72}, .055, .055, 12, Steel);
	Wheel(s, -1.5, 1, .98);
	for (double k : {1.0, -1.0}) { const Placed placed(s, k > 0 ? s.at : s.at.Turned(Pi)); Corner(s, BEAM); for (double y : {-.85, .85}) s.Beam({BEAM - .1, y, 1.22}, {HX - .15, y * .8, 1.80}, {0, 1, 0}, .09, .09, Oak, .012); }
}

} // namespace
namespace railyard {
/** Open boards, posts and a floor with straw, for animals. */
void Pen(Shape &s, double hx, double hy, double floor, double eaves, int posts, double door, const Paint &rail_paint, const Paint &post, std::initializer_list<double> decks, uint64_t seed)
{
	Random r(seed);
	for (double z : decks) {
		s.Box({-hx + .02, -hy + .05, z - .08}, {hx - .02, hy - .05, z}, Inner, .01);
		for (int i = 0; i < 260; i++) { const double x = r.Around(hx - .2), y = r.Around(hy - .2), a = r.In(0, Pi); s.Beam({x - .10 * std::cos(a), y - .10 * std::sin(a), z + .012}, {x + .10 * std::cos(a), y + .10 * std::sin(a), z + r.In(.015, .05)}, {-std::sin(a), std::cos(a), 0}, .02, .010, Vary(Straw, r, .15), .002); }
	}
	for (double k : {-1.0, 1.0}) {
		const Flank box{s, k, hy};
		for (double z : decks) {
			const double top = (decks.size() > 1 ? (eaves - floor) / static_cast<double>(decks.size()) : eaves - floor) - .12;
			box(-hx, hx, z - .14, z + .30, .05, 0, Vary(rail_paint, r, .05), .010);
			for (double q = .38; q < top - .08; q += .19) for (double e : {-1.0, 1.0}) box(e > 0 ? door : -hx, e > 0 ? hx : -door, z + q, z + q + .10, .045, 0, Vary(rail_paint, r, .07), .008);
			/* Doors of two halves, with a cross. */
			for (double e : {-1.0, 1.0}) { const double a = e > 0 ? .015 : -door + .02, b = a + door - .035; for (double q : {.33, top * .52, top - .10}) box(a, b, z + q, z + q + .10, .01, .035, post, .008); for (double x : {a, b - .07}) box(x, x + .07, z + .30, z + top + .012, .01, .040, post, .008); s.Beam({a + .04, k * (hy + .015), z + .38}, {b - .04, k * (hy + .015), z + top - .06}, {0, 1, 0}, .03, .06, post, .006); }
			box(-.09, .09, z + top * .5, z + top * .5 + .06, .0, .06, Iron, .006);
		}
		for (int i = 0; i <= posts; i++) { const double x = -hx + .05 + i * (2 * hx - .1) / posts; if (std::abs(x) < door) continue; box(x - .05, x + .05, floor - .14, eaves, .03, .055, post, .012); }
		for (double x : {-door - .04, door + .04}) box(x - .045, x + .045, floor - .14, eaves, .03, .055, post, .012);
		box(-hx - .02, hx + .02, eaves - .12, eaves + .04, .05, .04, post, .012);
	}
	for (double k : {1.0, -1.0}) {
		const Placed placed(s, k > 0 ? s.at : s.at.Turned(Pi));
		for (double z = floor; z < eaves - .05; z += .20) s.Box({hx - .05, -hy + .02, z}, {hx, hy - .02, z + .19}, Vary(rail_paint, r, .06), .010);
		Gable(s, hx - .002, hy - .01, eaves - .02, eaves, .42, rail_paint);
		for (double y : {-hy + .07, -.45, .45, hy - .07}) s.Box({hx - .01, y - .05, floor - .10}, {hx + .055, y + .05, eaves}, post, .012);
	}
}
}
namespace {

void Cattle(Shape &s)
{
	constexpr double END = 5.5, BEAM = 5.08, HX = 4.95, HY = 1.38, FLOOR = 1.30, EAVES = 3.12;
	Under(s, BEAM, 3.2); Ends(s, END, BEAM, false); Tanks(s);
	Pen(s, HX, HY, FLOOR, EAVES, 8, .78, Boards, Oak, {FLOOR}, 7240);
	RoofOver(s, HY, EAVES, .42, HX + .12, 5);
	for (double k : {-1.0, 1.0}) { const Flank box{s, k, HY}; box(-2.9, -2.1, 1.18, 1.40, .0, .065, Pale, .006); for (double z : {.55, .90}) box(-.62, .62, z, z + .035, .22, .04, Oak, .008); for (double x : {-.55, .55}) box(x - .015, x + .015, .55, FLOOR - .1, .12, -.09, Black, .004); }
	for (double k : {1.0, -1.0}) { const Placed placed(s, k > 0 ? s.at : s.at.Turned(Pi)); Ladder(s, HX + .075, .62, 1.10, 1.2, 3.2); Corner(s, BEAM); }
	/* A bale of straw on the roof for the way, held by a rope. */
	Random r(7241);
	for (int i = 0; i < 2; i++) { const double x = 2.2 + i * .85; s.Box({x - .38, -.42, EAVES + .47}, {x + .38, .42, EAVES + .85}, Straw, .05); for (double e : {-.18, .18}) s.Box({x + e - .012, -.43, EAVES + .465}, {x + e + .012, .43, EAVES + .86}, Oak, .004); for (int j = 0; j < 50; j++) { const V3 p{x + r.Around(.36), r.Around(.40), EAVES + .85}; s.Bar(p, p + V3{r.Around(.07), r.Around(.07), r.In(.01, .05)}, .006, .003, 4, Vary(Straw, r, .15), false); } }
}

void Hopper(Shape &s)
{
	constexpr double END = 7.0, BEAM = 6.57, HX = 6.40, HY = 1.38, LOW = 2.02, TOP = 3.30;
	Ends(s, END, BEAM, false);
	const Paint inside = Made(Surface::Metal, 0x6A5A50, .85), dark = Livery.Times(.8);
	for (double k : {-1.0, 1.0}) { s.Box({-BEAM + .1, k * 1.16 - .07, .98}, {BEAM - .1, k * 1.16 + .07, 1.24}, Black, .02); s.Box({-BEAM + .1, k * .34 - .05, 1.0}, {BEAM - .1, k * .34 + .05, 1.22}, Black, .012); }
	for (double x : {-4.6, 4.6}) s.Box({x - .30, -1.12, .96}, {x + .30, 1.12, 1.20}, Black, .02);
	s.Box({-HX + .04, -HY + .05, LOW - .08}, {HX - .04, HY - .05, LOW}, inside, .01);
	for (double k : {-1.0, 1.0}) {
		const Flank box{s, k, HY};
		box(-HX, HX, LOW - .08, TOP, .06, 0, Livery);
		box(-HX + .05, HX - .05, LOW, TOP - .05, .085, -.062, inside, .004);
		box(-HX - .03, HX + .03, TOP - .03, TOP + .07, .09, .06, dark, .02);
		box(-HX, HX, LOW - .14, LOW - .04, .02, .06, dark, .015);
		for (int i = 0; i <= 10; i++) { const double x = -HX + .06 + i * (2 * HX - .12) / 10; box(x - .05, x + .05, LOW - .10, TOP - .02, .01, .085, dark, .016); Rivets(s, {x + .10, k * HY, LOW + .06}, {x + .10, k * HY, TOP - .1}, {0, k, 0}, 9, Livery); }
		/* Lower half: it becomes shorter to the ground, between the wheels. */
		Panel(s, {{-3.35, 0, 1.20}, {3.35, 0, 1.20}, {5.75, 0, LOW - .06}, {-5.75, 0, LOW - .06}}, std::min(k * 1.20, k * 1.25), std::max(k * 1.20, k * 1.25), Livery.Times(.92));
		for (double x : {-3.0, -1.0, 1.0, 3.0}) s.Box({x - .05, k * 1.27 - .04, 1.16}, {x + .05, k * 1.27 + .04, LOW - .05}, dark, .014);
		box(-1.9, .5, 2.34, 2.92, 0, .012, Pale, .004); box(-1.84, .44, 2.40, 2.86, 0, .018, Livery, .004); // The game writes here.
		for (int i = 0; i < 3; i++) { const double x = -1.5 + i * .55; s.Blob({x, k * (HY + .02), 2.62 - (i == 1 ? .0 : .05)}, {.20, .012, .15 + (i == 1 ? .05 : 0)}, 7, Night.Times(2)); }
		box(3.55, 4.25, 1.46, 1.70, .10, -.10, Pale, .005);
		/* A cream band with a gold line below it, and stripes at the ends. */
		for (int i = 0; i < 10; i++) { const double a = -HX + .06 + i * (2 * HX - .12) / 10 + .06, b = a + (2 * HX - .12) / 10 - .12; box(a, b, 3.02, 3.20, 0, .012, Pale, .004); box(a, b, 2.96, 2.985, 0, .012, Straw, .003); }
		for (double e : {-1.0, 1.0}) for (int i = 0; i < 4; i++) { const double x = e * (5.24 + i * .24), y = k * (HY + .013); const V3 q[4] = {{x - .12, y, 2.10}, {x + .12, y, 2.10}, {x + .12 + .16 * e, y, 2.86}, {x - .12 + .16 * e, y, 2.86}}; const Paint p = i % 2 == 0 ? Straw : Night.Times(2); if (k > 0) s.Quad(q[1], q[0], q[3], q[2], p); else s.Quad(q[0], q[1], q[2], q[3], p); }
		/* Mouths, with arms that open them all at once. */
		for (double x : {-2.2, 0.0, 2.2}) { s.Quad(k > 0 ? V3{x + .95, k * 1.18, 1.20} : V3{x - .95, k * 1.18, 1.20}, k > 0 ? V3{x - .95, k * 1.18, 1.20} : V3{x + .95, k * 1.18, 1.20}, k > 0 ? V3{x - .70, k * .60, .46} : V3{x + .70, k * .60, .46}, k > 0 ? V3{x + .70, k * .60, .46} : V3{x - .70, k * .60, .46}, Livery.Times(.7)); s.Box({x - .74, k * .60 - .05, .36}, {x + .74, k * .60 + .05, .50}, Black.Times(1.4), .014); s.Bar({x, k * .66, .44}, {x, k * 1.12, .84}, .028, .028, 8, Steel); }
		s.Bar({-2.8, k * 1.12, .84}, {2.8, k * 1.12, .84}, .032, .032, 8, Signal);
	}
	for (double x : {-2.2, 0.0, 2.2}) for (double e : {-1.0, 1.0}) { const V3 a{x + e * .95, -1.18, 1.20}, b{x + e * .95, 1.18, 1.20}, c{x + e * .70, .60, .46}, d{x + e * .70, -.60, .46}; if (e > 0) s.Quad(a, d, c, b, Livery.Times(.65)); else s.Quad(a, b, c, d, Livery.Times(.65)); }
	Wheel(s, 3.6, 1, 1.02);
	for (double k : {1.0, -1.0}) {
		const Placed placed(s, k > 0 ? s.at : s.at.Turned(Pi));
		s.Box({HX - .06, -HY + .03, LOW - .08}, {HX, HY - .03, TOP}, Livery, .012);
		s.Box({HX - .085, -HY + .09, LOW}, {HX - .062, HY - .09, TOP - .05}, inside, .004);
		s.Box({HX - .09, -HY - .05, TOP - .031}, {HX + .06, HY + .05, TOP + .068}, dark, .02);
		s.Beam({3.42, 0, 1.22}, {5.80, 0, LOW - .10}, {0, 1, 0}, 2.36, .05, Livery.Times(.9), .008); // Slope, seen from the end.
		for (double y : {-1.28, 1.28}) { s.Box({HX - .02, y - .05, 1.20}, {HX + .07, y + .05, TOP - .02}, dark, .014); s.Beam({HX - .05, y * .96, 1.26}, {5.0, y * .96, LOW - .10}, {0, 1, 0}, .06, .08, dark, .012); }
		s.Box({5.0, -1.10, 1.22}, {BEAM - .06, 1.10, 1.26}, Grey, .008); // Place to stand.
		for (double y : {-.45, .45}) s.Box({HX - .01, y - .045, LOW}, {HX + .065, y + .045, TOP - .02}, dark, .014);
		Ladder(s, HX + .075, .62, 1.10, 1.3, TOP + .05); Corner(s, BEAM);
	}
}

/** Two ears of grain on a side. */
void Ears(Shape &s, V3 at, double k, double size, const Paint &p) { for (double e : {-1.0, 1.0}) { const V3 foot = at + V3{e * .03 * size, 0, 0}, tip = at + V3{e * .34 * size, 0, 1.0 * size}; s.Bar(foot, tip, .016 * size + .004, .010 * size, 5, p); for (int i = 0; i < 6; i++) for (double q : {-1.0, 1.0}) { const V3 c = Mix(foot, tip, .42 + i * .10); s.Blob(c + V3{q * .075 * size, k * .004, .045 * size}, {.050 * size, .009, .085 * size}, 8, p); } } }

void GrainHopper(Shape &s)
{
	constexpr double END = 7.5, BEAM = 7.07, HX = 6.85;
	Ends(s, END, BEAM, false);
	for (double k : {-1.0, 1.0}) s.Box({-BEAM + .1, k * 1.0 - .08, .98}, {BEAM - .1, k * 1.0 + .08, 1.24}, Black, .02);
	for (double x : {-5.0, 5.0}) s.Box({x - .30, -1.12, .96}, {x + .30, 1.12, 1.20}, Black, .02);
	Hull b;
	b.levels = {{1.66, HX - .60, -HX + .60, 1.22, .10}, {1.90, HX - .28, -HX + .28, 1.38, .12}, {2.20, HX - .06, -HX + .06, 1.43, .13}, {2.70, HX, -HX, 1.44, .13}, {3.00, HX, -HX, 1.42, .13}};
	b.Top(.72, 1.05, 11, .06);
	/* A cream roof, and a field of ripe grain along the side. */
	b.Skin(s, [](double z) { return z > 2.99 ? Pale : Livery; });
	b.Band(s, 2.98, 3.03, .020, Straw); b.Band(s, 1.93, 1.99, .020, Livery.Times(.8));
	for (double k : {-1.0, 1.0}) {
		for (int i = 0; i <= 8; i++) { const double x = -HX + .45 + i * (2 * HX - .9) / 8; b.Side(s, k, x - .04, x + .04, 2.02, 2.96, .0, .035, Livery.Times(.85)); }
		b.Side(s, k, -2.4, .7, 2.22, 2.80, .05, .042, Pale); b.Side(s, k, -2.34, .64, 2.27, 2.75, .04, .047, Livery.Times(.9));
		Ears(s, {-1.0, k * 1.480, 2.32}, k, .40, Straw);
		for (int i = 0; i < 26; i++) { const double x = -6.35 + i * .50; if (x > -2.7 && x < 1.0) continue; Ears(s, {x, k * 1.462, 2.04}, k, .36 + .10 * std::sin(i * 1.7) + .05 * std::sin(i * 3.1), i % 3 == 0 ? Straw.Times(.82) : Straw); }
		s.Box({-6.7, k * 1.16 - .15, 1.24}, {6.7, k * 1.16 + .15, 1.28}, Grey, .008);
	}
	for (double x : {-3.0, 0.0, 3.0}) {
		Hull m;
		m.levels = {{.52, x + .38, x - .38, .42, .06}, {.62, x + .42, x - .42, .46, .06}, {1.70, x + 1.30, x - 1.30, 1.20, .08}};
		m.Skin(s, [](double) { return Livery.Times(.85); });
		s.Box({x - .44, -.48, .40}, {x + .44, .48, .56}, Black.Times(1.4), .02);
		for (double k : {-1.0, 1.0}) { const Placed w(s, AlongY(s.at.Moved({x, k * .56, .48}))); s.Lathe({0, 0, 0}, {{.09, -.015}, {.12, -.015}, {.12, .015}, {.09, .015}, {.09, -.015}}, 16, Signal); }
	}
	/* Lids along the roof, and a path with a fence of one bar. */
	const double TOP = 3.72;
	s.Box({-6.3, -.20, TOP - .05}, {6.3, .20, TOP + .06}, Livery.Times(.8), .02);
	for (int i = 0; i < 6; i++) { const double x = -5.25 + i * 2.1; s.Box({x - .80, -.27, TOP + .055}, {x + .80, .27, TOP + .13}, Silver, .03); for (double e : {-.55, .55}) s.Box({x + e - .03, -.31, TOP + .04}, {x + e + .03, .31, TOP + .155}, Grey, .008); }
	for (double k : {-1.0, 1.0}) s.Box({-6.4, k * .52 - .15, TOP + .02}, {6.4, k * .52 + .15, TOP + .055}, Grey, .008);
	for (double k : {1.0, -1.0}) {
		const Placed placed(s, k > 0 ? s.at : s.at.Turned(Pi));
		s.Box({6.0, -1.15, 1.22}, {BEAM - .05, 1.15, 1.27}, Grey, .008);
		for (double y : {-1.1, 1.1}) s.Beam({BEAM - .10, y, 1.26}, {HX - .02, y, 2.4}, {0, 1, 0}, .07, .09, Livery.Times(.8), .012);
		Ladder(s, HX + .07, .55, 1.0, 1.3, 3.62); Corner(s, BEAM);
	}
}

void SlidingVan(Shape &s)
{
	constexpr double END = 8.0, BEAM = 7.57, HX = 7.45, LOW = 1.16;
	Under(s, BEAM, 5.3); Ends(s, END, BEAM, false); Tanks(s);
	s.Box({-HX + .05, -1.36, LOW - .02}, {HX - .05, 1.36, LOW + .06}, Black, .012);
	Hull b;
	b.levels = {Both(LOW, HX, 1.38, .07), Both(1.30, HX, 1.40, .07), Both(3.24, HX, 1.40, .07)};
	b.Top(.42, .78, 8, .02);
	b.Skin(s, [](double z) { return z > 3.27 ? Silver : z < 1.28 ? Grey : Livery; });
	for (double k : {-1.0, 1.0}) {
		/* Four walls that slide, two on a bar further out than the others. */
		for (int i = 0; i < 4; i++) {
			const double x0 = -7.16 + i * 3.58, x1 = x0 + 3.58, out = i % 2 == 0 ? .026 : .058;
			b.Side(s, k, x0 + .02, x1 - .02, 1.32, 3.20, .03, out, Silver);
			for (int j = 0; j < 11; j++) { const double x = x0 + .18 + j * .322; b.Side(s, k, x - .035, x + .035, 1.40, 3.12, .02, out + .018, Silver.Times(1.08)); }
			b.Side(s, k, x0 + .06, x1 - .06, 2.02, 2.50, .02, out + .024, Livery);
			b.Side(s, k, x0 + .06, x1 - .06, 2.56, 2.60, .01, out + .024, Livery);
			const double x = i % 2 == 0 ? x1 - .22 : x0 + .22;
			b.Side(s, k, x - .05, x + .05, 1.42, 1.92, .03, out + .030, Black); b.Side(s, k, x - .025, x + .025, 1.50, 1.84, .02, out + .038, Signal);
		}
		b.Side(s, k, -HX + .08, HX - .08, 1.26, 1.32, .0, .070, Grey); b.Side(s, k, -HX + .08, HX - .08, 3.17, 3.23, .0, .070, Grey);
		b.Side(s, k, -.95, .95, 2.06, 2.46, .03, .066, Ivory); b.Side(s, k, -.90, .90, 2.10, 2.42, .03, .074, Livery);
		/* An arrow that shows how the walls move. */
		for (double e : {-1.0, 1.0}) { const V3 p{e * 4.4, k * 1.475, 2.26}; s.Bar(p - V3{e * .38, 0, 0}, p + V3{e * .30, 0, 0}, .018, .018, 6, Ivory); for (double q : {-1.0, 1.0}) s.Bar(p + V3{e * .34, 0, 0}, p + V3{e * .16, 0, q * .13}, .018, .018, 6, Ivory); }
	}
	for (double k : {1.0, -1.0}) {
		const Placed placed(s, k > 0 ? s.at : s.at.Turned(Pi));
		for (double y : {-1.05, -.35, .35, 1.05}) s.Box({HX - .02, y - .05, 1.22}, {HX + .06, y + .05, 3.3}, Livery.Times(.8), .014);
		Ladder(s, HX + .075, .50, .92, 1.2, 3.4); Corner(s, BEAM);
	}
	for (int i = 0; i < 9; i++) { std::vector<V3> rib = Arc(1.30, 3.36, .335, 14); for (V3 &p : rib) p.x = -6.8 + i * 1.7; s.Tube(rib, .018, .018, 6, Silver.Times(.85)); }
}

void LongFlat(Shape &s)
{
	constexpr double END = 9.0, BEAM = 8.57, HX = 8.54, HY = 1.38, TOP = 1.30;
	Under(s, BEAM, 6.0); Ends(s, END, BEAM, false); Tanks(s);
	Deck(s, HX, HY, TOP, 7290);
	for (double k : {-1.0, 1.0}) {
		/* A beam that is highest in the middle, with holes to make it light. */
		Panel(s, {{-3.2, 0, .58}, {3.2, 0, .58}, {4.6, 0, 1.12}, {-4.6, 0, 1.12}}, std::min(k * 1.24, k * 1.30), std::max(k * 1.24, k * 1.30), Livery.Times(.8));
		s.Box({-3.25, k * 1.27 - .10, .54}, {3.25, k * 1.27 + .10, .60}, Livery.Times(.7), .012);
		for (int i = 0; i < 5; i++) { const Placed hole(s, AlongY(s.at.Moved({-2.6 + i * 1.3, k * 1.305, .86}))); s.Lathe({0, 0, 0}, {{0, k > 0 ? -.01 : -.004}, {.15, k > 0 ? -.01 : -.004}, {.15, k > 0 ? .004 : .01}, {0, k > 0 ? .004 : .01}}, 20, Night); }
		for (int i = 0; i < 8; i++) { const double x = -7.7 + i * 2.2; s.Box({x - .09, k * 1.41 - .05, TOP - .24}, {x + .09, k * 1.41 + .05, TOP - .02}, Black.Times(1.3), .012); s.Box({x - .045, k * 1.41 - .035, TOP - .28}, {x + .045, k * 1.41 + .035, 2.84}, Grey, .014); s.Box({x - .046, k * 1.41 - .036, 2.62}, {x + .046, k * 1.41 + .036, 2.80}, Signal, .012); }
		for (int i = 0; i < 6; i++) { const double x = -5.5 + i * 2.2; s.Box({x - .14, k * 1.33 - .03, TOP - .02}, {x + .14, k * 1.33 + .03, TOP + .05}, Grey, .01); }
		s.Box({-.6, std::min(k * 1.39, k * 1.42), TOP - .19}, {.6, std::max(k * 1.39, k * 1.42), TOP - .03}, Pale, .005);
	}
	for (double k : {1.0, -1.0}) {
		const Placed placed(s, k > 0 ? s.at : s.at.Turned(Pi));
		s.Box({HX - .06, -1.30, TOP - .02}, {HX, 1.30, TOP + .52}, Livery, .014);
		for (double y : {-1.2, -.6, 0.0, .6, 1.2}) s.Box({HX - .01, y - .045, TOP - .20}, {HX + .03, y + .045, TOP + .50}, Livery.Times(.8), .010);
		Corner(s, BEAM);
	}
}

void LongTank(Shape &s)
{
	constexpr double END = 7.5, BEAM = 7.07, Z = 2.42, R = 1.27, HX = 6.72;
	Ends(s, END, BEAM, false);
	for (double x : {-5.0, 5.0}) { s.Box({x - .95, -1.12, .98}, {x + .95, 1.12, 1.20}, Black, .03); for (double e : {-.6, .6}) { s.Box({x + e - .06, -1.05, 1.18}, {x + e + .06, 1.05, 1.50}, Black, .02); for (double k : {-1.0, 1.0}) s.Beam({x + e, k * .75, 1.36}, {x + e, k * 1.20, 1.90}, {1, 0, 0}, .12, .12, Black, .015); } }
	for (double k : {-1.0, 1.0}) for (double e : {-1.0, 1.0}) s.Box({e > 0 ? 5.8 : -BEAM + .06, k * .55 - .08, .98}, {e > 0 ? BEAM - .06 : -5.8, k * .55 + .08, 1.20}, Black, .02);
	{ const Placed along(s, AlongX(s.at.Moved({0, 0, Z})));
		const Paint shine = Made(Surface::Metal, 0xD9DDDF, .22);
		s.Lathe({0, 0, 0}, {{0, -HX - .200}, {R * .259, -HX - .186}, {R * .5, -HX - .146}, {R * .707, -HX - .083}, {R * .866, -HX + .000}, {R * .966, -HX + .096}, {R, -HX + .200}, {R, HX - .200}, {R * .966, HX - .096}, {R * .866, HX - .000}, {R * .707, HX + .083}, {R * .5, HX + .146}, {R * .259, HX + .186}, {0, HX + .200}}, 60, shine);
		for (int i = 0; i < 7; i++) s.Lathe({0, 0, -5.7 + i * 1.9}, {{R - .001, -.03}, {R + .012, -.03}, {R + .012, .03}, {R - .001, .03}}, 60, shine.Times(.9)); }
	/* A wide band in the colour of the company, along both sides. */
	for (double k : {-1.0, 1.0}) {
		auto bow = [&](double r, double a, double b) { std::vector<V3> o; for (int i = 0; i <= 8; i++) { const double t = a + (b - a) * i / 8; o.push_back({0, k * r * std::cos(k > 0 ? t : a + b - t), Z + r * std::sin(k > 0 ? t : a + b - t)}); } return o; };
		Sheet(s, bow(R + .018, -.16, .16), -6.1, 6.1, .010, Livery, Livery);
		Sheet(s, bow(R + .018, .20, .235), -6.1, 6.1, .010, Livery, Livery);
		Sheet(s, bow(R + .026, -.11, .11), -1.5, 1.5, .010, Pale, Pale);
		s.Blob({-1.0, k * (R + .03), Z - .02}, {.075, .012, .085}, 12, Made(Surface::Plain, 0x3C8CCB, .3)); s.Bar({-1.0, k * (R + .03), Z + .03}, {-1.0, k * (R + .03), Z + .13}, .050, .004, 8, Made(Surface::Plain, 0x3C8CCB, .3)); // A drop.
		s.Box({-2.2, k * .42 - .17, Z + R + .08}, {2.2, k * .42 + .17, Z + R + .115}, Grey, .008);
		for (int i = 0; i < 4; i++) { const double x = -2.1 + i * 1.4; s.Bar({x, k * .55, Z + R - .18}, {x, k * .55, Z + R + .62}, .016, .016, 6, Signal); }
		for (double z : {.36, .62}) s.Bar({-2.1, k * .55, Z + R + z}, {2.1, k * .55, Z + R + z}, .015, .015, 6, Signal);
		for (double x : {-2.65, -2.25}) { const V3 side[] = {{x, k * 1.36, .75}, {x, k * 1.36, Z + .25}, {x, k * 1.05, Z + .95}, {x, k * .55, Z + R + .10}}; s.Tube(side, .017, .017, 6, Black); }
		for (int i = 0; i < 9; i++) { const double z = .86 + i * .30, y = z < Z + .25 ? 1.36 : z < Z + .95 ? 1.36 - .31 * (z - Z - .25) / .70 : 1.05 - .5 * (z - Z - .95) / (R - .85); s.Bar({-2.65, k * y, z}, {-2.25, k * y, z}, .014, .014, 6, Black); }
		s.Bar({.3, k * .28, .62}, {.3, k * 1.22, .62}, .065, .065, 12, Steel); s.Bar({.3, k * 1.20, .62}, {.3, k * 1.34, .62}, .10, .10, 16, Signal);
	}
	for (double x : {-1.2, .6}) { s.Lathe({x, 0, Z + R - .05}, {{.34, 0}, {.32, .16}, {.35, .17}, {.35, .22}, {.10, .27}, {0, .28}}, 26, Steel); for (int i = 0; i < 8; i++) { const double t = Pi * i / 4; s.Bar({x + .30 * std::cos(t), .30 * std::sin(t), Z + R + .16}, {x + .30 * std::cos(t), .30 * std::sin(t), Z + R + .22}, .022, .018, 6, Grey); } }
	s.Bar({.3, 0, 1.25}, {.3, 0, .62}, .09, .09, 14, Steel); s.Bar({.3, -.3, .62}, {.3, .3, .62}, .065, .065, 12, Steel);
	s.Box({1.5, -.55, .55}, {3.0, .55, 1.0}, Grey, .04); s.Box({1.6, -.10, .98}, {2.9, .10, 1.22}, Black, .01);
	for (double k : {1.0, -1.0}) { const Placed placed(s, k > 0 ? s.at : s.at.Turned(Pi)); Corner(s, BEAM); s.Box({BEAM - .16, -1.28, 1.0}, {BEAM - .02, 1.28, 1.20}, Black, .02); }
}

void StrawCar(Shape &s)
{
	constexpr double END = 8.0, BEAM = 7.57, HX = 7.45, HY = 1.39, FLOOR = 1.20, EAVES = 3.72;
	Under(s, BEAM, 5.3); Ends(s, END, BEAM, false); Tanks(s);
	Pen(s, HX, HY, FLOOR, EAVES, 10, .80, Silver, Livery, {FLOOR, 2.46}, 7300);
	Sheet(s, Arc(HY + .06, EAVES + .02, .36, 20), -HX - .10, HX + .10, .045, Silver, Silver.Times(.7));
	for (int i = 0; i < 6; i++) s.Lathe({-6 + i * 2.4, 0, EAVES + .36}, {{.12, 0}, {.12, .06}, {.20, .07}, {.17, .12}, {0, .14}}, 14, Grey);
	for (double k : {-1.0, 1.0}) {
		const Flank box{s, k, HY};
		box(-4.6, -2.6, 1.14, 1.44, .0, .062, Pale, .006);
		for (int i = 0; i < 3; i++) { const V3 p{-4.2 + i * .62, k * (HY + .066), 1.29}; s.Blob(p, {.15, .010, .085}, 10, Livery.Times(.7)); s.Blob(p + V3{.17, 0, .05}, {.06, .010, .05}, 8, Livery.Times(.7)); for (double e : {-.09, .08}) s.Bar(p + V3{e, 0, -.05}, p + V3{e, 0, -.13}, .014, .012, 5, Livery.Times(.7)); }
		/* Water for the way. */
		{ const Placed along(s, AlongX(s.at.Moved({1.6, k * .85, .74}))); s.Lathe({0, 0, 0}, {{0, 0}, {.20, .02}, {.24, .08}, {.24, 1.42}, {.20, 1.48}, {0, 1.50}}, 18, Made(Surface::Metal, 0x5B8FB0, .45)); }
		for (double z : {.55, .85}) box(-.64, .64, z, z + .035, .22, .03, Grey, .008);
	}
	for (double k : {1.0, -1.0}) { const Placed placed(s, k > 0 ? s.at : s.at.Turned(Pi)); Ladder(s, HX + .075, .62, 1.10, 1.2, 3.7); Corner(s, BEAM); }
}

void Container(Shape &s)
{
	/* 5.4 m long, with its floor at z = 0 and waves in its walls. */
	constexpr double HX = 2.68, HY = 1.22, TOP = 2.44;
	const Paint tin = Made(Surface::Metal, 0xFFFFFF, .5, true);
	s.Box({-HX + .06, -HY + .05, .06}, {HX - .06, HY - .05, TOP - .05}, tin.Times(.9), .01);
	for (double x : {-HX + .06, HX - .06}) for (double y : {-HY + .06, HY - .06}) { s.Box({x - .06, y - .06, .10}, {x + .06, y + .06, TOP - .10}, tin.Times(.8), .012); for (double z : {.0, TOP - .13}) s.Box({x - .075, y - .065, z}, {x + .075, y + .065, z + .13}, Grey, .012); }
	for (double k : {-1.0, 1.0}) {
		for (double z : {.02, TOP - .11}) s.Box({-HX + .13, k * (HY - .05) - .05, z}, {HX - .13, k * (HY - .05) + .05, z + .10}, tin.Times(.8), .012);
		for (int i = 0; i < 17; i++) { const double x = -HX + .26 + i * .3025; s.Box({x - .085, std::min(k * (HY - .06), k * (HY - .012)), .13}, {x + .085, std::max(k * (HY - .06), k * (HY - .012)), TOP - .12}, tin, .022); }
		s.Box({-.95, std::min(k * (HY - .02), k * (HY + .002)), 1.35}, {.95, std::max(k * (HY - .02), k * (HY + .002)), 1.90}, Ivory, .004);
		s.Box({-.80, std::min(k * (HY - .01), k * (HY + .010)), 1.55}, {.80, std::max(k * (HY - .01), k * (HY + .010)), 1.70}, tin.Times(.7), .003);
	}
	for (int i = 0; i < 15; i++) { const double x = -HX + .32 + i * .3365; s.Box({x - .09, -HY + .12, TOP - .06}, {x + .09, HY - .12, TOP - .02}, tin, .015); }
	/* Doors on one end, with four bars that lock them. */
	for (double z : {.02, TOP - .11}) for (double x : {-HX + .06, HX - .06}) s.Box({x - .055, -HY + .13, z}, {x + .055, HY - .13, z + .10}, tin.Times(.8), .012);
	for (double e : {-1.0, 1.0}) { s.Box({HX - .06, e * .56 - .52, .14}, {HX - .02, e * .56 + .52, TOP - .13}, tin, .012); for (double y : {.22, .80}) { s.Bar({HX, e * y, .12}, {HX, e * y, TOP - .12}, .016, .016, 7, Chrome); for (double z : {.4, 1.2, 2.0}) s.Box({HX - .03, e * y - .04, z - .02}, {HX + .015, e * y + .04, z + .02}, Grey, .006); s.Box({HX - .01, e * y - .02, 1.04}, {HX + .015, e * y + .20, 1.08}, Chrome, .006); } }
	for (int i = 0; i < 7; i++) { const double y = -HY + .29 + i * .3067; s.Box({-HX + .02, y - .09, .13}, {-HX + .07, y + .09, TOP - .12}, tin, .02); }
}

} // namespace
namespace railyard {
/** Folds and a door to the next coach. `x` is where the body ends. */
void Passage(Shape &s, double x, const Paint &door)
{
	for (double y : {-.52, .52}) s.Box({x - .06, y - .07, 1.14}, {x + .26, y + .07, 3.12}, Night.Times(1.6), .02);
	s.Box({x - .06, -.59, 3.0}, {x + .26, .59, 3.16}, Night.Times(1.6), .02);
	s.Box({x - .06, -.45, 1.14}, {x + .04, .45, 3.02}, door, .012);
	s.Box({x + .02, -.26, 2.10}, {x + .05, .26, 2.86}, Glass, .01);
}
}
namespace {

void Panorama(Shape &s)
{
	/* Large windows that go up into the roof. */
	constexpr double END = 9.9, BEAM = 9.47, HX = 9.42, LOW = 1.02;
	Under(s, BEAM, 6.6); Ends(s, END, BEAM, false);
	s.Box({-HX + .06, -1.36, 1.0}, {HX - .06, 1.36, 1.14}, Black, .012);
	Hull b;
	b.levels = {Both(LOW, HX, 1.40, .16), Both(1.16, HX, 1.44, .16), Both(1.955, HX, 1.44, .16), Both(2.80, HX, 1.44, .16), Both(3.08, HX, 1.40, .16)};
	b.Top(.70, 1.10, 14, .16);
	b.Skin(s, [](double z) { return z > 3.52 ? Silver : z > 1.96 ? Ivory : Livery; });
	b.Band(s, 1.93, 1.98, .014, Brass); b.Band(s, 1.20, 1.24, .012, Ivory); b.Band(s, 1.28, 1.30, .012, Ivory); b.Band(s, 3.50, 3.55, .018, Livery);
	for (double k : {-1.0, 1.0}) {
		for (int i = 0; i < 8; i++) {
			const double x = -6.16 + i * 1.76;
			b.Window(s, k, x - .74, x + .74, 2.08, 2.98, .10, Chrome);
			b.Side(s, k, x - .74, x + .74, 3.13, 3.42, .06, .012, Chrome); b.Side(s, k, x - .71, x + .71, 3.16, 3.39, .05, .018, Glass); // To see the mountains.
			for (double e : {-1.0, 1.0}) b.Side(s, k, std::min(x + e * .72, x + e * .58), std::max(x + e * .72, x + e * .58), 2.12, 2.94, .02, .023, Made(Surface::Cloth, 0xE0A23C, .9));
			b.Side(s, k, x - .16, x + .16, 2.10, 2.30, .06, .024, Made(Surface::Lamp, 0xF9D58A, .5)); // Lamp on a table.
		}
		for (double x : {-8.2, 8.2}) {
			b.Side(s, k, x - 0.520, x + 0.520, 1.14, 3.03, .06, .010, Night);
			b.Side(s, k, x - .44, x + .44, 1.18, 2.97, .05, .020, Livery); b.Side(s, k, x - .28, x + .28, 2.10, 2.84, .10, .028, Chrome); b.Side(s, k, x - .25, x + .25, 2.13, 2.81, .08, .034, Glass);
			for (double e : {-.58, .58}) { const V3 grip[] = {{x + e, k * 1.43, 1.55}, {x + e, k * 1.485, 1.60}, {x + e, k * 1.485, 2.60}, {x + e, k * 1.43, 2.65}}; s.Tube(grip, .013, .013, 7, Chrome); }
			b.Side(s, k, x + .26, x + .38, 1.95, 1.99, .01, .040, Chrome);
			for (double z : {.50, .80}) s.Box({x - .44, k * 1.30 - .13, z}, {x + .44, k * 1.30 + .13, z + .035}, Grey, .01);
			for (double e : {-.40, .40}) s.Box({x + e - .015, k * 1.24 - .02, .50}, {x + e + .015, k * 1.24 + .02, 1.04}, Black, .005);
		}
		b.Side(s, k, -1.6, 1.6, 1.52, 1.74, .04, .012, Brass); b.Side(s, k, -1.56, 1.56, 1.545, 1.715, .03, .018, Signal);
		/* Mountains in brass, beside the name. */
		for (double e : {-1.0, 1.0}) for (int i = 0; i < 3; i++) { const double x = e * (2.3 + i * .34), h = i == 1 ? .30 : .20; const V3 a{x - .22, k * 1.452, 1.50}, t{x, k * 1.452, 1.50 + h}, c{x + .22, k * 1.452, 1.50}; s.Bar(a, t, .014, .014, 5, Brass); s.Bar(t, c, .014, .014, 5, Brass); }
	}
	for (double k : {1.0, -1.0}) { const Placed placed(s, k > 0 ? s.at : s.at.Turned(Pi)); Passage(s, HX, Livery.Times(.9)); for (double y : {-1.02, 1.02}) { RoundLamp(s, {HX + .06, y, 1.60}, .09, .12, Chrome, Red); s.Box({HX - .01, y - .20, 2.14}, {HX + .015, y + .20, 2.86}, Chrome, .01); s.Box({HX + .005, y - .17, 2.17}, {HX + .022, y + .17, 2.83}, Glass, .006); } }
	for (int i = 0; i < 6; i++) s.Lathe({-7.0 + i * 2.8, 0, 3.76}, {{.13, 0}, {.13, .05}, {.21, .06}, {.18, .11}, {0, .13}}, 16, Silver.Times(.85));
	for (double k : {-1.0, 1.0}) { s.Box({-2.6, k * .90 - .32, .50}, {-.4, k * .90 + .32, 1.0}, Black.Times(1.3), .05); s.Box({.4, k * .90 - .32, .48}, {2.6, k * .90 + .32, 1.0}, Grey.Times(.8), .05); }
}

void SwiftCoach(Shape &s)
{
	constexpr double END = 9.9, BEAM = 9.47, HX = 9.46, LOW = .86;
	Under(s, BEAM, 6.6); Ends(s, END, BEAM, false);
	s.Box({-HX + .06, -1.36, 1.0}, {HX - .06, 1.36, 1.14}, Black, .012);
	Hull b;
	b.levels = {Both(LOW, HX, 1.30, .10), Both(1.10, HX, 1.42, .10), Both(1.50, HX, 1.45, .10), Both(2.40, HX, 1.45, .10), Both(3.22, HX, 1.38, .10)};
	b.Top(.52, .80, 9, .08);
	b.Skin(s, [](double z) { return z > 3.25 ? Silver : z < 1.08 ? Grey : Ivory; });
	for (double k : {-1.0, 1.0}) {
		for (double x : {-6.6, 6.6}) b.Side(s, k, x - 1.75, x + 1.75, LOW, 1.10, .10, .006, Night);
		b.Side(s, k, -7.55, 7.55, 2.02, 2.94, .16, .010, Black);
		for (int i = 0; i < 9; i++) { const double x = -6.64 + i * 1.66; b.Side(s, k, x - .77, x + .77, 2.08, 2.88, .10, .018, Glass); }
		b.Side(s, k, -9.2, 9.2, 1.22, 1.50, .02, .008, Livery); b.Side(s, k, -7.55, 7.55, 1.58, 1.65, .01, .008, Livery); b.Side(s, k, -7.55, 7.55, 3.02, 3.08, .01, .008, Livery);
		/* Swifts that fly along the side, small ones behind a large one. */
		for (int i = 0; i < 4; i++) { const double q = .60 - i * .09; const V3 p{k * (5.4 - i * 1.15), k * 1.456, 1.82 + (i % 2 ? .05 : -.02)}; for (double e : {-1.0, 1.0}) { const V3 wing[] = {p + V3{k * q * .1, 0, 0}, p + V3{-k * q * .15, 0, e * q * .16}, p + V3{-k * q * .85, 0, e * q * .24}}; s.Tube(wing, .030, .008, 6, Livery.Times(.8)); s.Bar(p, p + V3{-k * q * .75, 0, e * q * .10}, .018, .004, 5, Livery.Times(.8)); } s.Bar(p, p + V3{k * q * .22, 0, 0}, .024, .008, 6, Livery.Times(.8)); }
		for (double x : {-8.35, 8.35}) {
			b.Side(s, k, x - 0.640, x + 0.640, 1.10, 3.05, .06, .010, Night);
			b.Side(s, k, x - .58, x + .58, 1.12, 3.0, .08, .024, Livery); b.Side(s, k, x - .30, x + .30, 1.95, 2.84, .12, .032, Glass);
			b.Side(s, k, x + .40, x + .50, 1.84, 1.94, .048, .034, Light);
			s.Box({x - .56, k * 1.22 - .14, .72}, {x + .56, k * 1.22 + .14, .76}, Grey, .01);
			b.Side(s, k, x - (x > 0 ? 1.0 : -.68), x - (x > 0 ? .68 : -1.0), 2.30, 2.44, .02, .018, Black); b.Side(s, k, x - (x > 0 ? .97 : -.71), x - (x > 0 ? .71 : -.97), 2.34, 2.40, .01, .026, vehicle::Amber);
		}
	}
	for (double k : {1.0, -1.0}) { const Placed placed(s, k > 0 ? s.at : s.at.Turned(Pi)); Passage(s, HX - .02, Livery); for (double y : {-1.05, 1.05}) RoundLamp(s, {HX + .05, y, 1.36}, .08, .10, Chrome, Red); }
	for (double x : {-5.6, 5.6}) { s.Box({x - 1.6, -.70, 3.66}, {x + 1.6, .70, 3.88}, Silver.Times(.88), .07); for (double e : {-.8, .8}) { s.Lathe({x + e, 0, 3.80}, {{.42, 0}, {.42, .10}, {.36, .11}, {.36, .06}, {0, .06}}, 28, Grey); for (int i = 0; i < 4; i++) { const double t = Pi * i / 4; s.Bar({x + e - .36 * std::cos(t), -.36 * std::sin(t), 3.905}, {x + e + .36 * std::cos(t), .36 * std::sin(t), 3.905}, .010, .010, 5, Silver, false); } } }
	for (double y : {-.9, .9}) s.Box({-3.6, y - .02, 3.58}, {3.6, y + .02, 3.66}, Silver.Times(.8), .008);
	for (double k : {-1.0, 1.0}) for (double x : {-3.1, -1.05, 1.05, 3.1}) { s.Box({x - .90, k * .86 - .36, .44}, {x + .90, k * .86 + .36, .92}, Grey.Times(.8), .04); for (int i = 0; i < 7; i++) s.Box({x - .7 + i * .2, k * 1.225 - .01, .52}, {x - .6 + i * .2, k * 1.225 + .01, .82}, Black, .003); }
}

} // namespace

void MakeWagon(Shape &s, int i)
{
	switch (i) {
		case piece::VAN_WAGON: Van(s); break;
		case piece::FLAT_WAGON: Flat(s); break;
		case piece::TANK_WAGON: Tank(s); break;
		case piece::CATTLE_WAGON: Cattle(s); break;
		case piece::STEEL_HOPPER: Hopper(s); break;
		case piece::GRAIN_HOPPER: GrainHopper(s); break;
		case piece::SLIDING_VAN: SlidingVan(s); break;
		case piece::LONG_FLAT: LongFlat(s); break;
		case piece::LONG_TANK: LongTank(s); break;
		case piece::STRAW_CAR: StrawCar(s); break;
		case piece::CONTAINER: Container(s); break;
		case piece::PANORAMA: Panorama(s); break;
		default: SwiftCoach(s); break;
	}
}

} // namespace rv::art
