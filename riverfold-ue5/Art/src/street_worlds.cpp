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
	constexpr double LONG = 6.55; const Paint white = Made(Surface::Wood, 0xF4EFE2, .6), iron = Made(Surface::Metal, 0x2B2C30, .5), red = Made(Surface::Plain, 0xC8382C, .45);
	s.Bar({0, 0, -.5}, {0, 0, 1.62}, .13, .11, 14, white); s.Lathe({0, 0, 1.61}, {{.15, 0}, {.15, .05}, {.06, .09}, {.09, .18}, {0, .27}}, 14, white);
	for (double z : {.28, 1.28}) { s.Beam({0, .10, z}, {0, LONG, z}, {1, 0, 0}, .08, .11, white, .012); s.Box({-.15, -.15, z - .06}, {.15, .15, z + .06}, iron, .02); }
	for (int i = 0; i <= 5; i++) { const double y = .20 + i * (LONG - .24) / 5; s.Box({-.035, y - .04, .30}, {.035, y + .04, 1.36}, white, .01); }
	for (int i = 1; i < 26; i++) if (i % 5) { const double y = .20 + i * (LONG - .24) / 25; s.Box({-.018, y - .022, .33}, {.018, y + .022, 1.24}, white, .005); }
	s.Beam({.055, .22, .32}, {.055, LONG - .06, 1.24}, {1, 0, 0}, .03, .08, white, .006); s.Beam({0, .10, 1.55}, {0, LONG * .62, 1.31}, {1, 0, 0}, .03, .03, iron, .005);
	/* Round red board in the middle, and a lamp on top of it. */
	for (double k : {-1.0, 1.0}) { s.Bar({k * .06, 3.35, .80}, {k * .085, 3.35, .80}, .36, .36, 28, red); s.Bar({k * .084, 3.35, .80}, {k * .088, 3.35, .80}, .30, .30, 28, red.Times(1.12)); }
	s.Box({-.09, 3.26, 1.34}, {.09, 3.44, 1.58}, iron, .02); for (double k : {-1.0, 1.0}) s.Bar({k * .09, 3.35, 1.46}, {k * .105, 3.35, 1.46}, .062, .062, 16, vehicle::Red); s.Lathe({0, 3.35, 1.57}, {{.10, 0}, {.05, .06}, {.05, .09}, {0, .10}}, 12, iron);
	s.Bar({-.05, LONG - .20, .13}, {.05, LONG - .20, .13}, .13, .13, 16, iron); s.Box({-.02, LONG - .23, .12}, {.02, LONG - .17, .30}, iron, .004);
}

/** Stick of candy in the place of an arm of a crossing: as GATE_ARM. */
void GateCane(Shape &s)
{
	constexpr double LONG = 6.55; const Paint cream = Made(Surface::Plain, 0xFFFBF0, .35);
	s.Bar({0, .10, 0}, {0, LONG, 0}, .085, .055, 16, cream); std::vector<V3> line; for (int i = 0; i <= 150; i++) { const double u = i / 150.0, a = i * .36, q = .078 - .030 * u; line.push_back({q * .8 * std::cos(a), .14 + u * (LONG - .2), q * .8 * std::sin(a)}); } s.Tube(line, .052, .036, 7, ToyPaint(0));
	const Placed p(s, s.at.Moved({0, LONG + .02, 0})); s.Bar({-.05, 0, 0}, {.05, 0, 0}, .24, .24, 26, ToyPaint(3)); for (double k : {-1.0, 1.0}) s.Bar({k * .05, 0, 0}, {k * .062, 0, 0}, .13, .13, 22, cream);
	s.Bar({-.26, -LONG - .85, 0}, {.26, -LONG - .85, 0}, .20, .20, 20, ToyPaint(1)); for (double x : {-.24, .24}) s.Beam({x, -LONG - .9, 0}, {x, -LONG + .35, 0}, {1, 0, 0}, .04, .12, ToyPaint(1), .012);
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

} // namespace

void MakeStreetWorld(Shape &s, int i)
{
	switch (i) {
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
