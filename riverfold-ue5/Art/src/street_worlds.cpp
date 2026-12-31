// Riverfold: shelters at stops of the other worlds and of our own time, and gates of level crossings. They stand in the places of those in roadside_models.cpp and line_models.cpp.
#include "ship_kit.h"
#include "side.h"

namespace rv::art {

namespace {

using colour::Glass, colour::Light, colour::Limestone, colour::Pine, colour::Rubble;
constexpr double L = 2.1; ///< Half of 4.2 m, as STOP_SHELTER.
const Paint Tint = Made(Surface::Metal, 0xFFFFFF, .45, true), White = Made(Surface::Metal, 0xF8F3E6, .45), Dark = Made(Surface::Wood, 0x6B4A33, .85), Mud = Made(Surface::Plaster, 0xF1D9AC, .92), Cloth = Made(Surface::Cloth, 0xFBF5E6, .95), Dyed = Made(Surface::Cloth, 0xFFFFFF, .95, true), Ink = Made(Surface::Plain, 0x2B2D33, .5);

void Seat(Shape &s, const Paint &board, const Paint &leg)
{
	for (double x : {-.44, -.30, -.16}) s.Box({x - .06, -1.55, .43}, {x + .06, 1.55, .48}, board, .012);
	for (double y : {-1.4, 0.0, 1.4}) s.Box({-.46, y - .05, .05}, {-.14, y + .05, .43}, leg, .01);
}

void ShelterLog(Shape &s)
{
	/* The north: round logs, a steep roof of shingles that lets the snow slide off, and a red bench. */
	Random r(9990);
	const Paint log = Made(Surface::Wood, 0xA8703F, .85), trim = Made(Surface::Plain, 0xF6F1E4, .55), red = Made(Surface::Plain, 0xB23A2E, .5);
	s.Box({-.80, -L - .05, -.25}, {.64, L + .05, .05}, Rubble, .03);
	for (int i = 0; i < 10; i++) {
		const double z = .17 + i * .225;
		const bool open = i >= 4 && i <= 7; // For the windows.
		if (!open) s.Bar({-.62, -L - .12, z}, {-.62, L + .12, z}, .118, .118, 12, Vary(log, r, .10));
		else for (double k : {-1.0, 0.0, 1.0}) s.Bar({-.62, k * (L - .22) - (k == 0 ? .16 : .34), z}, {-.62, k * (L - .22) + (k == 0 ? .16 : .34), z}, .118, .118, 12, Vary(log, r, .10));
		for (double k : {-1.0, 1.0}) s.Bar({-.86, k * (L - .06), z + .11}, {i < 5 ? .30 : -.05, k * (L - .06), z + .11}, .112, .112, 12, Vary(log, r, .10));
	}
	for (double k : {-1.0, 1.0}) {
		const double y = k * .94; s.Box({-.64, y - .62, .97}, {-.61, y + .62, 1.84}, Glass, .004);
		for (double q : {-.62, 0.0, .62}) s.Box({-.68, y + q - .03, .96}, {-.55, y + q + .03, 1.86}, trim, .008); for (double z : {.98, 1.42, 1.84}) s.Box({-.67, y - .64, z - .03}, {-.56, y + .64, z + .03}, trim, .008);
		s.Bar({.46, k * (L - .06), .05}, {.46, k * (L - .06), 2.40}, .10, .09, 12, Vary(log, r, .08));
		s.Beam({.46, k * (L - .06), 1.85}, {.46, k * (L - .62), 2.36}, {1, 0, 0}, .10, .10, Dark, .015);
	}
	for (double x : {-.62, .46}) s.Bar({x, -L - .25, 2.44}, {x, L + .25, 2.44}, .10, .10, 12, Vary(log, r, .08));
	const double low = 2.40, high = 3.55, mid = -.08;
	for (double k : {-1.0, 1.0}) {
		const V3 o[] = {{0, -.70, low + .05}, {0, .70, low + .05}, {0, 0, high - .15}}; const Placed p(s, s.at.Moved({mid, k * (L - .02), 0}).Turned(k * Pi / 2)); s.Plate(o, -.06, .0, log.Times(.9));
		for (int i = 0; i < 4; i++) s.Box({.0, -.44 + i * .24, low + .1}, {.03, -.38 + i * .24, low + .1 + (.62 - std::abs(-.41 + i * .24)) * 1.3}, log.Times(.72), .006);
		for (double q : {-1.0, 1.0}) s.Beam({.33, q * 1.02, low - .16}, {.33, -q * .10, high + .16}, {1, 0, 0}, .05, .15, trim, .012);
		s.Blob({.36, 0, high + .02}, {.03, .10, .10}, 12, red);
	}
	s.Beam({mid + .88, 0, low - .08}, {mid, 0, high - .07}, {0, 1, 0}, 2 * L + .5, .05, Pine, .008); s.Beam({mid - .88, 0, low - .08}, {mid, 0, high - .07}, {0, 1, 0}, 2 * L + .5, .05, Pine, .008);
	ClimePlane(s, {mid + .95, -L - .30, low - .10}, {mid + .95, L + .30, low - .10}, {mid, L + .30, high}, {mid, -L - .30, high}, false, Cover::Slate, r); ClimePlane(s, {mid - .95, L + .30, low - .10}, {mid - .95, -L - .30, low - .10}, {mid, -L - .30, high}, {mid, L + .30, high}, false, Cover::Slate, r);
	ClimeRidge(s, {mid, -L - .30, high + .02}, {mid, L + .30, high + .02}, false, Cover::Slate, r);
	Seat(s, red, Dark); Lantern(s, {.2, 0, 2.42}, .42);
	/* Wood for the stove of whoever lives next door, below the bench. */
	for (int i = 0; i < 9; i++) s.Bar({-.44, -1.15 + i * .125, .11}, {-.12, -1.15 + i * .125, .11}, .055, .055, 8, Vary(Pine, r, .15));
}

void ShelterClay(Shape &s)
{
	/* The south: thick walls of clay, three arches, and cloth that gives shade. */
	Random r(9991);
	const Paint blue = Made(Surface::Tile, 0x2F8FA3, .35), sand = Made(Surface::Tile, 0xF2E3BF, .4), clay = Made(Surface::Tile, 0xB9683F, .8);
	s.Box({-.84, -L - .06, -.25}, {.62, L + .06, .05}, Limestone, .03);
	s.Box({-.80, -L, .05}, {-.55, L, 2.62}, Mud, .06);
	for (double k : {-1.0, 1.0}) { s.Box({-.60, k * (L - .13) - .13, .05}, {.20, k * (L - .13) + .13, 1.0}, Mud, .06); s.Box({-.60, k * (L - .13) - .13, .9}, {-.25, k * (L - .13) + .13, 2.62}, Mud, .06); }
	/* A band of tiles along the back. */
	for (int row = 0; row < 3; row++) for (int i = 0; i < 24; i++) s.Box({-.555, -L + .30 + i * .15, 1.02 + row * .15}, {-.525, -L + .435 + i * .15, 1.155 + row * .15}, Vary((i + row) % 3 == 0 ? clay : (i + row) % 3 == 1 ? blue : sand, r, .06), .006);
	/* Posts and round arches at the front. */
	const double bay = (2 * L - .26) / 3;
	for (int i = 0; i <= 3; i++) { const double y = -L + .13 + i * bay; s.Box({.18, y - .13, .05}, {.44, y + .13, 1.72}, Mud, .05); s.Box({.15, y - .16, .05}, {.47, y + .16, .28}, Mud.Times(.82), .03); s.Box({.15, y - .16, 1.62}, {.47, y + .16, 1.74}, Limestone, .02); }
	for (int i = 0; i < 3; i++) {
		const double y = -L + .13 + (i + .5) * bay, q = bay / 2 - .13; constexpr int N = 12;
		for (int k = 0; k < N; k++) {
			const double a = Pi * k / N, b = Pi * (k + 1) / N; const V3 p0{0, y + q * std::cos(a), 1.72 + q * .95 * std::sin(a)}, p1{0, y + q * std::cos(b), 1.72 + q * .95 * std::sin(b)};
			const V3 o[] = {p1, p0, {0, p0.y, 2.62}, {0, p1.y, 2.62}}; const Placed p(s, s.at.Moved({.31, 0, 0})); s.Plate(o, -.12, .12, Mud);
		}
	}
	for (int i = 0; i <= 3; i++) { const double y = -L + .13 + i * bay; s.Box({.19, y - .131, 1.71}, {.43, y + .131, 2.62}, Mud, .0); }
	s.Box({-.86, -L - .05, 2.56}, {.50, L + .05, 2.70}, Mud.Times(.94), .03);
	for (double x : {-.80, .40}) s.Box({x - .07, -L - .06, 2.66}, {x + .09, L + .06, 2.92}, Mud, .06); for (double k : {-1.0, 1.0}) s.Box({-.80, k * (L - .02) - .08, 2.66}, {.42, k * (L - .02) + .08, 2.915}, Mud, .06);
	for (int i = 0; i < 9; i++) s.Bar({.30, -L + .30 + i * .45, 2.50}, {.66 + r.Around(.03), -L + .30 + i * .45, 2.50}, .05, .045, 9, Vary(Dark, r, .1));
	s.Lathe({-.15, 0, 2.70}, {{.52, 0}, {.52, .16}, {.50, .26}, {.42, .42}, {.28, .55}, {.12, .62}, {0, .64}}, 28, blue); s.Lathe({-.15, 0, 3.32}, {{.05, 0}, {.03, .05}, {.05, .11}, {.01, .25}, {0, .26}}, 10, colour::Brass);
	/* Cloth with the colour of the company. */
	for (int i = 0; i < 12; i++) { const double y = -L + .06 + i * (2 * L - .12) / 12; s.Beam({.44, y + .17, 2.40}, {.80, y + .17, 2.14}, {0, 1, 0}, .336, .02, i % 2 ? Cloth : Dyed, .004); }
	Seat(s, Pine, Mud.Times(.9)); Lantern(s, {-.1, 0, 2.52}, .36);
	s.Lathe({.34, L + .30, .0}, {{.14, 0}, {.25, .20}, {.27, .38}, {.16, .60}, {.19, .68}, {.13, .68}}, 16, clay);
}

void ShelterHut(Shape &s)
{
	/* The rainforest: on posts of bamboo below a thick roof of palm leaves, with woven mats against the rain. */
	Random r(9992);
	const Paint cane = Made(Surface::Wood, 0xD2B26A, .6), mat = Made(Surface::Cloth, 0xC79A5B, .95), teal = Made(Surface::Wood, 0x3FA08F, .7);
	for (int i = 0; i < 9; i++) s.Box({-.80 + i * .16, -L, -.02}, {-.65 + i * .16, L, .06}, Vary(Pine, r, .12), .01);
	for (double x : {-.70, .50}) for (double y : {-L + .15, 0.0, L - .15}) {
		if (x > 0 && y == 0) continue;
		s.Bar({x, y, -.25}, {x, y, 2.42}, .065, .055, 12, cane); for (int i = 0; i < 5; i++) s.Bar({x, y, .30 + i * .46}, {x, y, .33 + i * .46}, .073, .073, 12, cane.Times(.75));
	}
	/* Mats, woven over and under. */
	for (int side = 0; side < 3; side++) {
		const double half = side == 0 ? L - .24 : .30; const Placed p(s, side == 0 ? s.at.Moved({-.70, 0, 0}) : s.at.Moved({-.34, (side == 1 ? 1 : -1) * (L - .15), 0}).Turned(Pi / 2));
		const int n = static_cast<int>(half * 2 / .14);
		for (int i = 0; i < n; i++) for (int k = 0; k < 7; k++) { const double y = -half + (i + .5) * 2 * half / n, z = .55 + k * .14, out = (i + k) % 2 ? .014 : 0; s.Box({-.012 + out, y - .066, z - .066}, {.008 + out, y + .066, z + .066}, Vary((i + k) % 2 ? mat : mat.Times(.82), r, .06), .004); }
		for (double z : {.46, 1.48}) s.Bar({0, -half - .10, z}, {0, half + .10, z}, .035, .035, 9, cane);
	}
	for (double x : {-.70, .50}) s.Bar({x, -L - .1, 2.40}, {x, L + .1, 2.40}, .06, .06, 10, cane); for (double y : {-L + .15, 0.0, L - .15}) s.Bar({-.85, y, 2.46}, {.65, y, 2.46}, .05, .05, 10, cane);
	/* The roof has four sides. */
	const double lx = .86, ly = L + .42, low = 2.28, high = 3.50, m = -.10, ridge = L - .55;
	auto leaves = [&](V3 a, V3 b, V3 d) { Thatch(s, a, b, d, r); };
	leaves({m + lx, -ly, low}, {m + lx, ly, low}, {m, -ly, high}); leaves({m - lx, ly, low}, {m - lx, -ly, low}, {m, ly, high});
	for (double k : {-1.0, 1.0}) { const V3 o[] = {{0, -lx + .10, low + .06}, {0, lx - .10, low + .06}, {0, 0, high - .08}}; const Placed p(s, s.at.Moved({m, k * (ly - .30), 0}).Turned(k * Pi / 2)); s.Plate(o, -.05, 0, teal); for (int i = 0; i < 7; i++) { const double y = -.60 + i * .20; s.Box({0, y - .012, low + .10}, {.012, y + .012, low + .06 + (.88 - std::abs(y)) * 1.28}, teal.Times(.75), .002); } }
	for (int i = 0; i < 6; i++) { const double y = -ridge + i * ridge / 2.5; for (double q : {-1.0, 1.0}) s.Bar({m - q * .22, y, high - .16}, {m + q * .16, y + .04 * q, high + .26}, .022, .018, 7, Dark); }
	Seat(s, teal, Dark); Lantern(s, {.15, 0, 2.40}, .40);
}

void ShelterToy(Shape &s)
{
	/* The toy world: a wall of blocks, sticks of candy and a striped roof with a lolly at each end. */
	const Paint red = ToyPaint(0), cream = Made(Surface::Plain, 0xFFFBF0, .4);
	s.Box({-.78, -L - .04, -.25}, {.62, L + .04, .05}, Made(Surface::Plain, 0x5A8FE0, .45), .03);
	const int row[] = {0, 3, 1, 5, 2, 6, 4};
	for (int k = 0; k < 5; k++) for (int i = 0; i < 7; i++) {
		if ((k == 2 || k == 3) && (i == 1 || i == 2 || i == 4 || i == 5)) continue; // Two windows.
		const double y = -L + .30 + i * .60, z = .05 + k * .45; s.Box({-.74, y - .292, z}, {-.42, y + .292, z + .44}, ToyPaint(row[(i + k * 3) % 7]), .035);
		if ((i + k) % 2 == 0) ToyButton(s, FaceForward(s.at.Moved({-.425, y, z + .22})), .12, cream, 16);
	}
	for (double y : {-L + 1.2, L - 1.2}) { s.Box({-.60, y - .59, .95}, {-.56, y + .59, 1.85}, Glass, .004); s.Box({-.62, y - .02, .95}, {-.54, y + .02, 1.85}, cream, .006); }
	for (double k : {-1.0, 1.0}) {
		const V3 foot{.44, k * (L - .14), .05}; s.Bar(foot, foot + V3{0, 0, 2.42}, .075, .075, 16, cream);
		/* The red line winds up. */
		std::vector<V3> line; for (int i = 0; i <= 60; i++) { const double a = i * .42 * k; line.push_back(foot + V3{.052 * std::cos(a), .052 * std::sin(a), .04 + i * .0385}); } s.Tube(line, .042, .042, 7, red);
		const Placed p(s, s.at.Moved({-.10, k * (L + .16), 3.05}).Turned(k * Pi / 2));
		s.Bar({-.05, 0, 0}, {.07, 0, 0}, .34, .34, 28, ToyPaint(k > 0 ? 1 : 3)); std::vector<V3> curl; for (int i = 0; i <= 44; i++) { const double a = i * .33, q = .03 + i * .0062; curl.push_back({.075, q * std::cos(a), q * std::sin(a)}); } s.Tube(curl, .028, .028, 7, cream);
	}
	/* Strips over a round roof. */
	constexpr int STRIPS = 11, N = 10;
	for (int i = 0; i < STRIPS; i++) for (int k = 0; k < N; k++) {
		const double a = Pi * (k + .0) / N, b = Pi * (k + 1.0) / N, y = -L - .12 + (i + .5) * (2 * L + .24) / STRIPS; auto at = [&](double t) { return V3{-.10 + .92 * std::cos(t), y, 2.44 + .62 * std::sin(t)}; };
		s.Beam(at(a), at(b), {0, 1, 0}, (2 * L + .24) / STRIPS - .004, .06, i % 2 ? cream : Made(Surface::Plain, 0xFFFFFF, .4, true), .01);
	}
	for (double k : {-1.0, 1.0}) { std::vector<V3> o; for (int i = 0; i <= 14; i++) { const double t = Pi * i / 14; o.push_back({0, .86 * std::cos(t), 2.46 + .56 * std::sin(t)}); } const Placed p(s, s.at.Moved({-.10, k * (L - .02), 0}).Turned(k * Pi / 2)); s.Plate(o, -.05, 0, ToyPaint(5)); }
	for (double x : {-.62, .44}) s.Box({x - .06, -L, 2.36}, {x + .06, L, 2.48}, cream, .02);
	Seat(s, ToyPaint(3), red); Lantern(s, {.15, 0, 2.95}, .40);
}

void ShelterSlim(Shape &s)
{
	/* Our own time: a thin roof that bends, slats of wood below it, clear glass, and a screen that says when the bus comes. */
	Random r(9993);
	const Paint steel = Made(Surface::Metal, 0x4A5157, .4), wood = Made(Surface::Wood, 0xC89358, .6), screen = Made(Surface::Glass, 0x16202A, .08), glow = Made(Surface::Lamp, 0xFFC45A, .3);
	s.Box({-.76, -L, -.25}, {.62, L, .04}, Made(Surface::Stone, 0xD6D2C8, .85), .015); for (int i = 0; i < 10; i++) s.Box({.46, -L + .10 + i * .42, .04}, {.58, -L + .32 + i * .42, .05}, Made(Surface::Stone, 0xF0CE62, .85), .003);
	for (double y : {-L + .35, L - .35}) { const V3 post[] = {{-.60, y, .04}, {-.62, y, 1.6}, {-.58, y, 2.25}, {-.36, y, 2.52}, {.05, y, 2.62}}; s.Tube(post, .055, .045, 12, steel); }
	auto high = [](double x) { return 2.60 + .10 * (x + .85) - .055 * (x + .85) * (x + .85); };
	constexpr int N = 8;
	for (int i = 0; i < N; i++) { const double a = -.85 + i * 1.75 / N, b = a + 1.75 / N; s.Beam({a, 0, high(a) + .10}, {b, 0, high(b) + .10}, {0, 1, 0}, 2 * L + .30, .06, White, .0); s.Beam({a, 0, high(a) + .135}, {b, 0, high(b) + .135}, {0, 1, 0}, 2 * L - .50, .012, Made(Surface::Glass, 0x23324A, .1), .0); }
	for (int i = 0; i < 17; i++) { const double x = -.74 + i * .095; s.Box({x, -L + .02, high(x) + .02}, {x + .055, L - .02, high(x) + .065}, Vary(wood, r, .08), .006); }
	s.Box({.86, -L - .16, high(.9) + .03}, {.93, L + .16, high(.9) + .17}, Tint, .015); s.Box({.20, -1.4, high(.2) - .005}, {.25, 1.4, high(.2) + .02}, Light, .004);
	for (double y : {-1.15, 0.0, 1.15}) s.Box({-.595, y - .56, .16}, {-.580, y + .56, 2.10}, Glass, .003); for (double y : {-1.15, 0.0, 1.15}) for (int i = 0; i < 6; i++) s.Box({-.582, y - .45 + i * .17, 1.30 + .05 * (i % 2)}, {-.576, y - .36 + i * .17, 1.36 + .05 * (i % 2)}, White, .001);
	s.Box({-.55, -L + .05, .16}, {.18, -L + .065, 2.05}, Glass, .003);
	/* A poster with a light behind it, at the end where the bus does not come from. */
	s.Box({-.52, L - .20, .20}, {.32, L - .06, 2.05}, steel, .02); for (double k : {-1.0, 1.0}) { const Placed p(s, s.at.Moved({-.10, L - .13 + k * .07, 0}).Turned(k * Pi / 2)); s.Box({0, -.36, .30}, {.006, .36, 1.95}, Made(Surface::Plain, 0xBFE2E0, .5), .001); const V3 hill[] = {{0, -.36, .30}, {0, .36, .30}, {0, .36, .72}, {0, .05, 1.02}, {0, -.36, .80}}; s.Plate(hill, .006, .009, Made(Surface::Plain, 0x6FA55A, .6)); s.Bar({.006, .14, 1.45}, {.010, .14, 1.45}, .15, .15, 24, Made(Surface::Plain, 0xF6B73C, .5)); }
	s.Box({.12, -.62, 2.28}, {.20, .62, 2.56}, Ink, .02); s.Box({.20, -.57, 2.32}, {.206, .57, 2.52}, screen, .002); for (int row = 0; row < 2; row++) { for (int i = 0; i < 8; i++) if (i != 2 && i != 6) s.Box({.206, -.52 + i * .125, 2.345 + row * .09}, {.210, -.43 + i * .125, 2.40 + row * .09}, glow, .001); }
	for (int i = 0; i < 4; i++) s.Box({-.50 + i * .10, -1.45, .43}, {-.42 + i * .10, 1.10, .47}, wood, .01); for (double y : {-1.2, -.2, .85}) { s.Box({-.50, y - .03, .37}, {-.12, y + .03, .43}, steel, .008); s.Bar({-.32, y, .04}, {-.32, y, .38}, .035, .035, 10, steel); }
	s.Bar({-.35, .45, .47}, {-.35, .45, .66}, .012, .012, 7, steel); s.Bar({-.20, .45, .47}, {-.20, .45, .66}, .012, .012, 7, steel); s.Bar({-.36, .45, .66}, {-.19, .45, .66}, .014, .014, 7, steel);
}

/** Gate of white wood that turns around its post, 6.7 m along y: from before there were arms that go up. */
void GateWing(Shape &s)
{
	constexpr double REACH = 6.55; const Paint white = Made(Surface::Wood, 0xF4EFE2, .6), iron = Made(Surface::Metal, 0x2B2C30, .5), red = Made(Surface::Plain, 0xC8382C, .45);
	s.Bar({0, 0, -.5}, {0, 0, 1.62}, .13, .11, 14, white); s.Lathe({0, 0, 1.61}, {{.15, 0}, {.15, .05}, {.06, .09}, {.09, .18}, {0, .27}}, 14, white);
	for (double z : {.28, 1.28}) { s.Beam({0, .10, z}, {0, REACH, z}, {1, 0, 0}, .08, .11, white, .012); s.Box({-.15, -.15, z - .06}, {.15, .15, z + .06}, iron, .02); }
	for (int i = 0; i <= 5; i++) { const double y = .20 + i * (REACH - .24) / 5; s.Box({-.035, y - .04, .30}, {.035, y + .04, 1.36}, white, .01); }
	for (int i = 1; i < 26; i++) if (i % 5) { const double y = .20 + i * (REACH - .24) / 25; s.Box({-.018, y - .022, .33}, {.018, y + .022, 1.24}, white, .005); }
	s.Beam({.055, .22, .32}, {.055, REACH - .06, 1.24}, {1, 0, 0}, .03, .08, white, .006); s.Beam({0, .10, 1.55}, {0, REACH * .62, 1.31}, {1, 0, 0}, .03, .03, iron, .005);
	/* Round red board in the middle, and a lamp on top of it. */
	for (double k : {-1.0, 1.0}) { s.Bar({k * .06, 3.35, .80}, {k * .085, 3.35, .80}, .36, .36, 28, red); s.Bar({k * .084, 3.35, .80}, {k * .088, 3.35, .80}, .30, .30, 28, red.Times(1.12)); }
	s.Box({-.09, 3.26, 1.34}, {.09, 3.44, 1.58}, iron, .02); for (double k : {-1.0, 1.0}) s.Bar({k * .09, 3.35, 1.46}, {k * .105, 3.35, 1.46}, .062, .062, 16, vehicle::Red); s.Lathe({0, 3.35, 1.57}, {{.10, 0}, {.05, .06}, {.05, .09}, {0, .10}}, 12, iron);
	s.Bar({-.05, REACH - .20, .13}, {.05, REACH - .20, .13}, .13, .13, 16, iron); s.Box({-.02, REACH - .23, .12}, {.02, REACH - .17, .30}, iron, .004);
}

/** Stick of candy in the place of an arm of a crossing: as GATE_ARM. */
void GateCane(Shape &s)
{
	constexpr double REACH = 6.55; const Paint cream = Made(Surface::Plain, 0xFFFBF0, .35);
	s.Bar({0, .10, 0}, {0, REACH, 0}, .085, .055, 16, cream); std::vector<V3> line; for (int i = 0; i <= 150; i++) { const double u = i / 150.0, a = i * .36, q = .078 - .030 * u; line.push_back({q * .8 * std::cos(a), .14 + u * (REACH - .2), q * .8 * std::sin(a)}); } s.Tube(line, .052, .036, 7, ToyPaint(0));
	const Placed p(s, s.at.Moved({0, REACH + .02, 0})); s.Bar({-.05, 0, 0}, {.05, 0, 0}, .24, .24, 26, ToyPaint(3)); for (double k : {-1.0, 1.0}) s.Bar({k * .05, 0, 0}, {k * .062, 0, 0}, .13, .13, 22, cream);
	s.Bar({-.26, -REACH - .85, 0}, {.26, -REACH - .85, 0}, .20, .20, 20, ToyPaint(1)); for (double x : {-.24, .24}) s.Beam({x, -REACH - .9, 0}, {x, -REACH + .35, 0}, {1, 0, 0}, .04, .12, ToyPaint(1), .012);
}

/** Lamp of the toy world: a stick of candy that bends over the street, with a sweet that shines. */
void LampToy(Shape &s)
{
	const Paint cream = Made(Surface::Plain, 0xFFFBF0, .35);
	s.Lathe({0, 0, -.3}, {{.24, 0}, {.24, .34}, {.20, .40}, {.12, .46}, {0, .47}}, 24, ToyPaint(3)); s.Lathe({0, 0, .13}, {{.14, 0}, {.16, .04}, {.14, .08}}, 20, ToyPaint(1));
	auto on = [](double u) { const double up = 2.95; if (u < up) return V3{0, 0, .1 + u}; const double a = std::min(Pi, (u - up) / .31); return V3{-.31 + .31 * std::cos(a), 0, .1 + up + .31 * std::sin(a)}; };
	constexpr double ALL = 2.95 + .31 * Pi; std::vector<V3> cane, line;
	for (int i = 0; i <= 40; i++) cane.push_back(on(ALL * i / 40)); s.Tube(cane, .075, .070, 16, cream);
	for (int i = 0; i <= 150; i++) { const double u = .06 + (ALL - .12) * i / 150, a = i * .36; const V3 p = on(u), way = Norm(on(u + .01) - on(u - .01)), side{0, 1, 0}, out = Cross(side, way); line.push_back(p + side * (.054 * std::cos(a)) + out * (.054 * std::sin(a))); } s.Tube(line, .044, .042, 7, ToyPaint(0));
	s.Lathe({-.62, 0, 2.72}, {{0, 0}, {.10, .02}, {.19, .10}, {.22, .21}, {.19, .32}, {.10, .39}, {.05, .40}}, 26, Light); s.Lathe({-.62, 0, 3.02}, {{.225, -.02}, {.20, .05}, {.08, .11}, {.05, .16}, {0, .16}}, 24, ToyPaint(2));
	s.Lathe({-.62, 0, 2.70}, {{0, -.05}, {.05, -.03}, {.05, .02}, {.0, .03}}, 14, ToyPaint(1));
	/* A bow around it. */
	for (double k : {-1.0, 1.0}) { s.Blob({.02, k * .15, 2.30}, {.045, .14, .085}, 14, ToyPaint(3)); s.Beam({.05, k * .04, 2.26}, {.07, k * .13, 1.98}, {0, 1, 0}, .09, .02, ToyPaint(3), .004); } s.Blob({.05, 0, 2.30}, {.055, .055, .055}, 12, ToyPaint(1));
}

/* ---- Truck stops. All are open to the road, along x, and as large as LOAD_SHED. ---- */

const Paint Cargo = Made(Surface::Stone, 0xFFFFFF, .95, true), Plank = Made(Surface::Wood, 0xB98A5A, .85), Gravel = Made(Surface::Stone, 0xA9A295, .95), Iron = Made(Surface::Metal, 0x3B3E42, .5), Steel = Made(Surface::Metal, 0x9AA3A6, .4);
void Slab(Shape &s) { s.Box({-.76, -2.02, -.25}, {.62, 2.02, .08}, Gravel, .02); }

void Bunker(Shape &s)
{
	/* Boxes of heavy boards with a heap in each, and a funnel on legs that fills a truck. */
	Random r(9971);
	Slab(s);
	for (double y : {-1.96, -.62, .66}) for (int i = 0; i < 4; i++) s.Box({-.72, y - .05, .08 + i * .27}, {.42 - i * .10, y + .05, .335 + i * .27}, Vary(Plank, r, .10), .012);
	for (int i = 0; i < 5; i++) s.Box({-.76, -2.0, .08 + i * .27}, {-.68, .70, .335 + i * .27}, Vary(Plank, r, .10), .012);
	for (double y : {-1.96, -.62, .66}) s.Box({-.80, y - .07, .06}, {-.66, y + .07, 1.52}, Dark, .012);
	const double high[] = {.95, .62};
	for (int n = 0; n < 2; n++) {
		const double mid = -1.29 + n * 1.31; constexpr int N = 9;
		double more[N + 1][N + 1]; for (auto &row : more) for (double &m : row) m = r.Around(.035);
		auto at = [&](int i, int k) { const double u = static_cast<double>(i) / N, v = -1 + 2.0 * k / N; return V3{-.68 + u * 1.16, mid + v * .60, .09 + high[n] * std::pow(std::max(0.0, 1 - u * u), .8) * (1 - .22 * v * v) + (i == N ? 0 : more[i][k])}; };
		for (int i = 0; i < N; i++) for (int k = 0; k < N; k++) { const Paint p = Cargo.Times(r.In(.82, 1.12)); s.Tri(at(i, k), at(i + 1, k), at(i + 1, k + 1), p); s.Tri(at(i, k), at(i + 1, k + 1), at(i, k + 1), p); }
		for (int i = 0; i < 40; i++) { const double u = r.In(.05, .98), v = r.Around(.9), size = r.In(.03, .075), a = r.In(0, 6); const Placed p(s, s.at.Moved({-.68 + u * 1.16, mid + v * .58, .10 + high[n] * std::pow(1 - u * u, .8) * (1 - .22 * v * v)}).Turned(a).Tipped(a * 2)); s.Box({-size, -size * .8, -size * .7}, {size, size * .8, size * .7}, Cargo.Times(r.In(.8, 1.2)), size * .35); }
	}
	/* The funnel. */
	const V3 c{-.10, 1.36, 0};
	for (double x : {-.48, .48}) for (double k : {-.55, .55}) s.Beam(c + V3{x * 1.05, k * 1.05, .08}, c + V3{x, k, 2.0}, {1, 0, 0}, .09, .09, Iron, .01);
	for (double k : {-.57, .57}) { s.Beam(c + V3{-.5, k, .35}, c + V3{.48, k, 1.35}, {0, 1, 0}, .03, .05, Iron, .005); s.Beam(c + V3{.5, k, .35}, c + V3{-.48, k, 1.35}, {0, 1, 0}, .03, .05, Iron, .005); }
	const V3 low[] = {{-.16, -.16, 1.45}, {.16, -.16, 1.45}, {.16, .16, 1.45}, {-.16, .16, 1.45}}, top[] = {{-.60, -.62, 2.15}, {.60, -.62, 2.15}, {.60, .62, 2.15}, {-.60, .62, 2.15}};
	const Paint pan = Made(Surface::Metal, 0xE0A63A, .5);
	for (int i = 0; i < 4; i++) { const int k = (i + 1) % 4; s.Quad(c + low[i], c + low[k], c + top[k], c + top[i], pan); s.Quad(c + top[i], c + top[k], c + top[k] + V3{0, 0, .38}, c + top[i] + V3{0, 0, .38}, pan); s.Quad(c + top[k] * .94 + V3{0, 0, .50}, c + top[i] * .94 + V3{0, 0, .50}, c + top[i] * .94 + V3{0, 0, .10}, c + top[k] * .94 + V3{0, 0, .10}, pan.Times(.7)); s.Beam(c + top[i] + V3{0, 0, .38}, c + top[k] + V3{0, 0, .38}, {0, 0, 1}, .05, .09, Iron, .006); }
	s.Blob(c + V3{0, 0, 2.34}, {.54, .56, .32}, 16, Cargo);
	s.Beam(c + V3{.0, 0, 1.46}, c + V3{.62, 0, 1.08}, {0, 1, 0}, .30, .10, Iron, .01); s.Bar(c + V3{.20, .22, 1.50}, c + V3{.30, .62, 1.62}, .018, .018, 7, Iron); s.Blob(c + V3{.30, .64, 1.62}, {.045, .045, .045}, 10, ToyPaint(0));
	/* A shovel that waits. */
	s.Bar({.36, -.62, .12}, {.02, -.52, 1.28}, .018, .018, 7, Plank); s.Beam({.42, -.64, .08}, {.33, -.61, .38}, {0, 1, 0}, .24, .02, Steel, .004);
}

void Rack(Shape &s)
{
	/* Logs between posts at the foot, beams and planks above, below a roof on four posts, and a hoist with a hook. */
	Random r(9972);
	Slab(s);
	const Paint bark = Made(Surface::Wood, 0x7A5638, .95), cut = Made(Surface::Wood, 0xE2BE88, .8);
	for (double x : {-.66, .44}) for (double y : {-1.75, 1.75}) { s.Box({x - .07, y - .07, .08}, {x + .07, y + .07, x < 0 ? 2.78 : 2.52}, Dark, .014); s.Beam({x, y, 2.0}, {x, y * .74, 2.44}, {1, 0, 0}, .07, .08, Dark, .01); }
	for (double y : {-1.75, 1.75}) { s.Beam({-.80, y, 2.82}, {.66, y, 2.48}, {0, 1, 0}, .10, .12, Dark, .012); for (double z : {.12, 1.18, 1.92}) s.Box({-.66, y - .05, z}, {.44, y + .05, z + .10}, Dark, .01); }
	for (double z : {.12, 1.18, 1.92}) s.Box({-.66, -.05, z}, {.44, .05, z + .10}, Dark, .01); s.Box({-.72, -.06, .08}, {-.60, .06, 2.75}, Dark, .012);
	for (int row = 0; row < 3; row++) for (int i = 0; i < 4 - row; i++) { const double x = -.50 + i * .26 + row * .13, z = .35 + row * .225, a = r.Around(.10); s.Bar({x, -1.95 + a, z}, {x, 1.95 + a, z}, .128, .118, 12, Vary(bark, r, .14)); for (double k : {-1.0, 1.0}) s.Bar({x, k * 1.95 + a, z}, {x, k * 1.965 + a, z}, .100, .098, 12, Vary(cut, r, .08)); }
	for (int row = 0; row < 4; row++) for (int i = 0; i < 4; i++) { const double a = r.Around(.08); s.Box({-.56 + i * .245, -1.90 + a, 1.29 + row * .075}, {-.33 + i * .245, 1.88 + a, 1.355 + row * .075}, Vary(cut, r, .10), .006); }
	for (int i = 0; i < 3; i++) s.Box({-.54 + i * .30, -1.86, 2.03}, {-.36 + i * .30, 1.86, 2.20}, Vary(Plank, r, .10), .01);
	for (int i = 0; i < 14; i++) s.Beam({-.86, -1.98 + i * .305, 2.93}, {.76, -1.98 + i * .305, 2.55}, {0, 1, 0}, .295, .05, Vary(Tint, r, .04), .008);
	s.Bar({.60, 1.2, 2.46}, {.60, 1.2, 1.72}, .012, .012, 6, Iron); s.Box({.52, 1.12, 2.36}, {.68, 1.28, 2.54}, ToyPaint(1), .02); const V3 hook[] = {{.60, 1.2, 1.74}, {.60, 1.25, 1.64}, {.60, 1.19, 1.57}, {.60, 1.12, 1.62}}; s.Tube(hook, .022, .014, 7, Iron);
	Lantern(s, {.3, -.9, 2.50}, .42);
}

void TankStop(Shape &s)
{
	/* A tank on two saddles, with a pump, a hose on a wheel and a glass that shows how full it is. */
	Slab(s); s.Box({-.74, -2.0, .08}, {.60, 2.0, .16}, Limestone, .02);
	for (double y : {-1.05, .75}) { const V3 o[] = {{0, -.46, .16}, {0, .46, .16}, {0, .40, .75}, {0, -.40, .75}}; const Placed p(s, s.at.Moved({-.12, y, 0}).Turned(Pi / 2)); s.Plate(o, -.12, .12, Limestone); }
	{ const Placed p(s, Frame{s.at.At({-.12, -.15, 1.28}), s.at.Way({0, 0, 1}), s.at.Way({1, 0, 0}), s.at.Way({0, 1, 0})}); s.Lathe({0, 0, 0}, {{0, -1.62}, {.30, -1.58}, {.52, -1.45}, {.60, -1.28}, {.60, 1.28}, {.52, 1.45}, {.30, 1.58}, {0, 1.62}}, 36, White); for (double z : {-1.20, -.42, .42, 1.20}) s.Lathe({0, 0, z}, {{.60, -.05}, {.622, -.05}, {.622, .05}, {.60, .05}}, 36, z * z > 1 ? Tint : Steel); }
	s.Lathe({-.12, -.15, 1.85}, {{.24, 0}, {.24, .10}, {.28, .12}, {.28, .18}, {.10, .24}, {0, .25}}, 20, Tint);
	/* A drop on its side. */
	{ const Placed p(s, s.at.Moved({.485, -.15, 1.28})); std::vector<V3> o; for (int i = 0; i <= 12; i++) { const double a = -Pi * 1.17 + Pi * 1.34 * i / 12; o.push_back({0, .15 * std::cos(a), -.06 + .15 * std::sin(a)}); } o.push_back({0, 0, .24}); s.Plate(o, -.02, .02, Tint); }
	/* The way up. */
	for (double k : {-.18, .18}) s.Bar({.62, -.95 + k, .16}, {.40, -.95 + k, 1.95}, .02, .02, 7, Steel); for (int i = 0; i < 6; i++) { const double u = .12 + i * .15; s.Bar({.62 - .22 * u, -1.13, .16 + 1.79 * u}, {.62 - .22 * u, -.77, .16 + 1.79 * u}, .016, .016, 6, Steel); }
	/* Pump and hose. */
	s.Box({.05, 1.22, .16}, {.45, 1.72, 1.35}, Tint, .04); s.Box({.44, 1.30, .85}, {.465, 1.64, 1.22}, White, .008); s.Bar({.46, 1.47, 1.04}, {.475, 1.47, 1.04}, .12, .12, 20, Ink); s.Beam({.478, 1.47, 1.04}, {.478, 1.54, 1.12}, {1, 0, 0}, .006, .016, ToyPaint(0), .001);
	for (int n = 0; n < 4; n++) { std::vector<V3> ring; for (int i = 0; i <= 24; i++) { const double a = 2 * Pi * i / 24; ring.push_back({.10 + n * .075, 1.92 + (.27 - .012 * (n % 2)) * std::cos(a) * .55, .72 + .27 * std::sin(a)}); } s.Tube(ring, .034, .034, 8, Ink); }
	const V3 hose[] = {{.36, 1.90, .46}, {.46, 1.72, .22}, {.54, 1.40, .20}, {.55, 1.05, .20}}; s.Tube(hose, .034, .034, 8, Ink); s.Bar({.55, 1.06, .20}, {.55, .86, .20}, .045, .03, 10, colour::Brass);
	const V3 pipe[] = {{-.12, 1.40, .85}, {-.12, 1.40, .50}, {.0, 1.42, .40}, {.10, 1.44, .40}}; s.Tube(pipe, .05, .05, 10, Steel);
	const V3 mast[] = {{-.62, 1.78, .16}, {-.62, 1.78, 2.30}, {-.50, 1.78, 2.48}, {-.20, 1.78, 2.52}}; s.Tube(mast, .035, .03, 8, Iron); Lantern(s, {-.14, 1.78, 2.50}, .42);
	/* A bucket of sand. */
	s.Lathe({.42, -1.72, .16}, {{0, 0}, {.12, 0}, {.16, .28}, {.14, .28}, {.13, .24}, {0, .24}}, 16, ToyPaint(0));
}

void Corral(Shape &s)
{
	/* A pen of white rails with straw, a trough and a ramp up to the truck. */
	Random r(9973);
	Slab(s); const Paint rail = Made(Surface::Wood, 0xF4EEE0, .7), straw = Made(Surface::Cloth, 0xE0BE68, .95);
	for (double x : {-.70, .54}) for (int i = 0; i < 4; i++) { const double y = -1.95 + i * 1.02; s.Box({x - .05, y - .05, .05}, {x + .05, y + .05, 1.22}, rail, .012); s.Lathe({x, y, 1.22}, {{.07, 0}, {.05, .05}, {0, .08}}, 10, Tint); }
	for (double z : {.36, .68, 1.0}) { for (double x : {-.70, .54}) s.Box({x - .025, -1.95, z}, {x + .025, 1.11, z + .13}, Vary(rail, r, .04), .01); for (double y : {-1.95, 1.11}) s.Box({-.70, y - .025, z}, {.54, y + .025, z + .13}, Vary(rail, r, .04), .01); }
	for (int i = 0; i < 260; i++) { const double x = r.In(-.62, .46), y = r.In(-1.86, 1.02), a = r.In(0, 6), l = r.In(.07, .16); const V3 d{std::cos(a) * l, std::sin(a) * l, r.Around(.02)}; s.Beam(V3{x, y, .10} - d, V3{x, y, .10} + d, {0, 0, 1}, .012, .02, Vary(straw, r, .15), .0); }
	s.Box({-.60, -1.80, .10}, {-.22, -.70, .42}, Made(Surface::Wood, 0x9A6B42, .9), .02); s.Box({-.55, -1.75, .36}, {-.27, -.75, .425}, Made(Surface::Glass, 0x7FB0C4, .1), .004);
	{ const Placed p(s, s.at.Moved({-.30, .55, .08}).Turned(.2)); s.Box({-.28, -.36, 0}, {.28, .36, .46}, Vary(straw, r, .05), .06); for (double y : {-.18, .18}) s.Box({-.285, y - .012, -.004}, {.285, y + .012, .465}, colour::Oak, .002); }
	/* The ramp, with laths against slipping. */
	{ const V3 a{-.10, 1.18, .12}, b{-.10, 1.98, .78}; s.Beam(a, b, {1, 0, 0}, 1.05, .06, Plank, .01); for (int i = 0; i < 6; i++) { const V3 q = a + (b - a) * ((i + .5) / 6) + V3{0, 0, .05}; s.Box(q + V3{-.50, -.025, -.01}, q + V3{.50, .025, .03}, Dark, .006); } for (double x : {-.62, .42}) { s.Box({x - .04, 1.92, .08}, {x + .04, 2.0, 1.55}, rail, .01); for (double z : {.42, .72}) s.Beam({x, 1.12, .12 + z}, {x, 1.98, .78 + z}, {1, 0, 0}, .04, .10, rail, .008); } }
	/* A roof over one end, and a sign with a cow bell. */
	for (double x : {-.70, .50}) for (double y : {-1.95, -.42}) s.Box({x - .045, y - .045, 1.1}, {x + .045, y + .045, x < 0 ? 2.42 : 2.16}, rail, .01);
	for (int i = 0; i < 6; i++) s.Beam({-.88, -2.06 + i * .345 + .17, 2.55}, {.76, -2.06 + i * .345 + .17, 2.17}, {0, 1, 0}, .335, .05, Vary(Tint, r, .04), .008);
	Lantern(s, {.1, -1.1, 2.24}, .40);
	s.Bar({.56, -.42, 1.98}, {.56, -.42, 2.12}, .012, .012, 6, Iron); s.Lathe({.62, -.42, 1.78}, {{.10, 0}, {.085, .05}, {.06, .16}, {.02, .20}, {0, .20}}, 16, colour::Brass);
}

void Vault(Shape &s)
{
	/* A small house of stone with an iron door, bars and a guard's window. */
	Random r(9974);
	Slab(s); const Paint gold = Made(Surface::Metal, 0xE2B24A, .3);
	for (int row = 0; row < 6; row++) for (int side = 0; side < 4; side++) {
		const bool front = side == 0 || side == 2; const double half = front ? 1.72 : .62, reach = front ? .62 : 1.72; const int n = front ? 6 : 2; const Placed p(s, s.at.Moved({-.12, 0, 0}).Turned(side * Pi / 2));
		for (int i = -1; i < n; i++) { const double w = 2 * half / n, a = std::max(-half, -half + (i + (row % 2 ? .5 : 0)) * w), b = std::min(half, -half + (i + 1 + (row % 2 ? .5 : 0)) * w), z = .16 + row * .36; if (b - a < .05) continue; if (side == 0 && row < 5 && std::min(b, .02) > std::max(a, -.98) - .01 && a < .02) { if (a < -.98) s.Box({reach - .30, a + .005, z}, {reach, -.985, z + .352}, Vary(Limestone, r, .05), .02); if (b > .02) s.Box({reach - .30, .025, z}, {reach, b - .005, z + .352}, Vary(Limestone, r, .05), .02); continue; } if (side == 0 && (row == 2 || row == 3) && b > .55 && a < 1.35) { if (a < .55) s.Box({reach - .30, a + .005, z}, {reach, .55, z + .352}, Vary(Limestone, r, .05), .02); if (b > 1.35) s.Box({reach - .30, 1.35, z}, {reach, b - .005, z + .352}, Vary(Limestone, r, .05), .02); continue; } s.Box({reach - .30, a + .005, z}, {reach, b - .005, z + .352}, Vary(Limestone, r, .05), .02); }
	}
	s.Box({-.80, -1.80, .08}, {.56, 1.80, .20}, Rubble, .02); s.Box({-.84, -1.84, 2.32}, {.60, 1.84, 2.48}, Limestone, .03); s.Box({-.76, -1.74, 2.48}, {.50, 1.74, 2.56}, Tint, .02); for (double y : {-1.70, 1.70}) for (double x : {-.70, .46}) s.Blob({x, y, 2.66}, {.11, .11, .11}, 14, gold);
	/* The door: rivets, a wheel and three hinges. */
	s.Box({.24, -.98, .20}, {.40, .02, 1.96}, Iron, .02); s.Box({.38, -.88, .30}, {.44, -.08, 1.86}, Steel, .02); for (int i = 0; i < 7; i++) for (double y : {-.93, -.03}) s.Blob({.41, y, .32 + i * .25}, {.03, .035, .035}, 8, gold);
	{ std::vector<V3> ring; for (int i = 0; i <= 24; i++) { const double a = 2 * Pi * i / 24; ring.push_back({.53, -.48 + .19 * std::cos(a), 1.12 + .19 * std::sin(a)}); } s.Tube(ring, .025, .025, 8, gold); for (int i = 0; i < 3; i++) { const double a = i * Pi / 3; s.Bar({.53, -.48 - .24 * std::cos(a), 1.12 - .24 * std::sin(a)}, {.53, -.48 + .24 * std::cos(a), 1.12 + .24 * std::sin(a)}, .018, .018, 7, gold); } s.Bar({.42, -.48, 1.12}, {.57, -.48, 1.12}, .05, .04, 12, gold); }
	/* The window, with a shelf. */
	s.Box({.24, .55, .88}, {.28, 1.35, 1.60}, Glass, .004); for (int i = 1; i < 6; i++) s.Bar({.42, .55 + i * .133, .88}, {.42, .55 + i * .133, 1.60}, .018, .018, 8, gold); s.Box({.30, .48, .80}, {.66, 1.42, .88}, colour::Oak, .02);
	s.Box({.50, -.42, 2.02}, {.56, 1.40, 2.28}, Tint, .015); for (int i = 0; i < 3; i++) { const double y = .10 + i * .39; s.Bar({.55, y, 2.15}, {.575, y, 2.15}, .085, .085, 18, gold); }
	const V3 arm[] = {{.50, -1.30, 1.75}, {.66, -1.30, 1.92}, {.74, -1.30, 1.82}}; s.Tube(arm, .02, .02, 7, Iron); Lantern(s, {.74, -1.30, 1.84}, .40);
}

} // namespace

void MakeStreetWorld(Shape &s, int i)
{
	switch (i) {
		case piece::LOAD_BUNKER: Bunker(s); break;
		case piece::LOAD_RACK: Rack(s); break;
		case piece::LOAD_TANK: TankStop(s); break;
		case piece::LOAD_CORRAL: Corral(s); break;
		case piece::LOAD_VAULT: Vault(s); break;
		case piece::LAMP_TOY: LampToy(s); break;
		case piece::SHELTER_LOG: ShelterLog(s); break;
		case piece::SHELTER_CLAY: ShelterClay(s); break;
		case piece::SHELTER_HUT: ShelterHut(s); break;
		case piece::SHELTER_TOY: ShelterToy(s); break;
		case piece::SHELTER_SLIM: ShelterSlim(s); break;
		case piece::GATE_WING: GateWing(s); break;
		default: GateCane(s); break;
	}
}

} // namespace rv::art
