// Riverfold: models of depots, stops and yards beside roads.
#include "ship_kit.h"
#include "side.h"
#include "rvart/roadside.h"

namespace rv::art {

namespace {

using colour::Glass, colour::Iron, colour::Limestone, colour::Pine, colour::Brass, colour::Light;
const Paint Tint = Made(Surface::Metal, 0xFFFFFF, .45, true), Flat = Made(Surface::Plain, 0xFFFFFF, .55, true), TintBrick = Made(Surface::Brick, 0xFFFFFF, .9, true), White = Made(Surface::Metal, 0xF8F3E6, .45), Cream = Made(Surface::Plaster, 0xF7EFDD, .9), Grey = Made(Surface::Metal, 0x8E979C, .5), Black = Made(Surface::Metal, 0x2B2C31, .5), Yellow = Made(Surface::Plain, 0xF0B32C, .5), Red = Made(Surface::Metal, 0xD0402F, .45), Floor = Made(Surface::Stone, 0xB4AB9C, .9), Joint = Made(Surface::Stone, 0x8F877A, .95), Dark = Made(Surface::Plain, 0x23252A, .9), Rubber = Made(Surface::Plain, 0x232122, .9), Steel = Made(Surface::Metal, 0x9A9590, .35), Teal = Made(Surface::Metal, 0x3E6B5C, .5);

constexpr double HALF = 8.6, DEEP = 13.6, WALL = 6.6, RIDGE = 10.3, DOOR = ROAD_DEPOT_DOOR / 2, DOOR_HIGH = 5.5;

/** Window in a wall that looks along x: `at` is the middle of its lower edge. */
void Pane(Shape &s, V3 at, double wide, double high, int bars, int rows, const Paint &frame = White)
{
	const Placed p(s, s.at.Moved(at));
	s.Box({-.06, -wide / 2 - .10, -.10}, {.07, wide / 2 + .10, high + .10}, frame, .02); s.Box({.05, -wide / 2, 0}, {.085, wide / 2, high}, Glass, .006);
	for (int i = 1; i <= bars; i++) { const double y = -wide / 2 + wide * i / (bars + 1); s.Box({.07, y - .025, .004}, {.105, y + .025, high - .004}, frame, .006); }
	for (int i = 1; i < rows; i++) { const double z = high * i / rows; s.Box({.07, -wide / 2 + .004, z - .025}, {.10, wide / 2 - .004, z + .025}, frame, .006); }
}
void Sill(Shape &s, V3 at, double wide) { s.Box(at + V3{-.05, -wide / 2 - .15, -.24}, at + V3{.16, wide / 2 + .15, -.11}, Limestone, .02); }
/** Flowers in a box below a window. */
void WindowBox(Shape &s, V3 at, double wide, Random &r)
{
	s.Box(at + V3{0, -wide / 2, 0}, at + V3{.30, wide / 2, .24}, Pine.Times(.8), .02);
	const int n = static_cast<int>(wide / .2);
	for (int i = 0; i < n; i++) { const double y = -wide / 2 + (i + .5) * wide / n; const Paint leaf = Vary(colour::Green, r, .2); const uint32_t petals[] = {0xE2553F, 0xF6D36A, 0xF3EFE4, 0xD96A9B}; const int pick = r.Below(4); s.Blob(at + V3{.15, y, .30}, {.12, .12, .11}, 8, leaf); s.Blob(at + V3{.19, y + .03, .39}, {.05, .05, .045}, 8, Made(Surface::Leaf, petals[pick], .7)); }
}
void Tyre(Shape &s, V3 at, double r, double w)
{
	/* Lies flat. */
	s.Lathe(at, {{r * .55, .02 * w}, {r * .9, 0}, {r, .2 * w}, {r, .8 * w}, {r * .9, w}, {r * .55, .98 * w}, {r * .55, .02 * w}}, 22, Rubber);
}

/* ---- Depots. x points out of the door, and x = 0 is the wall with the door. ---- */

void HallInside(Shape &s, Random &r)
{
	(void)r;
	for (int i = 0; i < 4; i++) { const double x = -2.0 - i * 3.3; s.Box({x - .11, -HALF + .39, WALL - .42}, {x + .11, HALF - .39, WALL - .16}, Made(Surface::Metal, 0x4E7D74, .5), .02); if (i < 3) for (double y : {-2.9, 2.9}) { const double q = x - 1.65; s.Bar({q, y, 5.85}, {q, y, 7.6}, .015, .015, 6, Black); s.Lathe({q, y, 5.62}, {{.32, 0}, {.30, .05}, {.07, .22}, {.05, .30}, {0, .30}}, 16, Made(Surface::Metal, 0x3E6B5C, .5)); s.Blob({q, y, 5.63}, {.13, .13, .10}, 12, Light); } }
	for (double k : {1.0, -1.0}) { s.Box({-10.8, k * 7.65 - .42, .86}, {-6.8, k * 7.65 + .42, .95}, Pine, .015); for (double x : {-10.6, -7.0}) s.Box({x - .06, k * 7.65 - .36, .03}, {x + .06, k * 7.65 + .36, .86}, Pine.Times(.7), .01); s.Box({-10.6, k * 8.12 - .05, 1.5}, {-7.0, k * 8.12 + .05, 2.6}, Made(Surface::Wood, 0xD8B47C, .8), .01); for (int i = 0; i < 9; i++) { const double x = -10.35 + i * .38; s.Beam({x, k * 8.05, 2.4}, {x, k * 8.05, 1.75 + .08 * (i % 4)}, {1, 0, 0}, .05 + .03 * (i % 3), .03, i % 3 ? Steel : Red, .005); } }
	s.Box({-8.9, 7.35, .95}, {-8.5, 7.75, 1.2}, Red, .03); s.Box({-9.9, -7.9, .95}, {-9.3, -7.4, 1.25}, Made(Surface::Metal, 0x3E6E93, .5), .02);
	for (int i = 0; i < 4; i++) for (int k = 0; k < 2; k++) Tyre(s, {-12.4, 7.4 - k * 1.05, .03 + i * .27}, .48, .26);
	for (int i = 0; i < 3; i++) s.Lathe({-12.6 + (i % 2) * .15, -5.4 - i * .72, .03}, {{.28, 0}, {.30, .02}, {.30, .30}, {.315, .32}, {.30, .34}, {.30, .58}, {.315, .60}, {.30, .62}, {.30, .86}, {.27, .88}, {0, .86}}, 20, i == 1 ? Red : Made(Surface::Metal, 0x3E6E93, .5));
}

void Hall(Shape &s)
{
	Random r(9960);
	/* Long walls and the back. */
	for (double k : {1.0, -1.0}) {
		const Placed p(s, s.at.Moved({-DEEP / 2 - .2, k * HALF, 0}).Turned(k * Pi / 2));
		constexpr double L = DEEP / 2 - .2;
		s.Box({-.38, -L, 0}, {0, L, WALL}, TintBrick, .01); s.Box({-.2, -L + .012, 0}, {.07, L - .012, .55}, Limestone, .015); s.Box({-.2, -L, WALL - .30}, {.10, L, WALL - .02}, TintBrick.Times(.85), .015);
		for (double y : {-L + .28, -L / 3, L / 3, L - .28}) { s.Box({-.2, y - .28, 0}, {.16, y + .28, WALL - .31}, TintBrick.Times(.93), .015); s.Box({-.2, y - .33, WALL - .55}, {.20, y + .33, WALL - .32}, Limestone, .02); }
		for (double y : {-L * .64, 0.0, L * .64}) { Pane(s, {0, y, 1.7}, 2.5, 3.2, 3, 4); Sill(s, {0, y, 1.7}, 2.5); s.Box({-.1, y - 1.5, 5.02}, {.09, y + 1.5, 5.30}, TintBrick.Times(.8), .015); }
	}
	{
		const Placed p(s, s.at.Moved({-DEEP, 0, 0}).Turned(Pi));
		const V3 o[] = {{0, -HALF, 0}, {0, HALF, 0}, {0, HALF, WALL}, {0, 0, RIDGE - .12}, {0, -HALF, WALL}};
		s.Plate(o, -.40, 0, TintBrick); s.Box({-.2, -HALF - .06, 0}, {.07, HALF + .06, .55}, Limestone, .015);
		for (double y : {-5.6, 0.0, 5.6}) { Pane(s, {0, y, 2.6}, 2.3, 2.4, 3, 3); Sill(s, {0, y, 2.6}, 2.3); }
		Pane(s, {0, 0, 6.5}, 1.6, 1.4, 1, 2); Sill(s, {0, 0, 6.5}, 1.6);
	}
	/* Roof: boards below tiles, and a row of glass along its top. */
	for (double k : {1.0, -1.0}) {
		const double slope = (RIDGE - WALL) / HALF, low = WALL - .5 * slope;
		s.Beam({-DEEP / 2 - .15, k * (HALF + .45), low + .02}, {-DEEP / 2 - .15, k * .02, RIDGE - .10}, {1, 0, 0}, DEEP - .1, .08, Pine, .01);
		if (k > 0) TilePlane(s, {-.2, HALF + .55, low + .06}, {-DEEP - .35, HALF + .55, low + .06}, {-DEEP - .35, 0, RIDGE + .04}, {-.2, 0, RIDGE + .04}, Cover::Slate, r);
		else TilePlane(s, {-DEEP - .35, -HALF - .55, low + .06}, {-.2, -HALF - .55, low + .06}, {-.2, 0, RIDGE + .04}, {-DEEP - .35, 0, RIDGE + .04}, Cover::Slate, r);
		s.Bar({-.3, k * (HALF + .66), low + .06}, {-DEEP - .3, k * (HALF + .66), low + .06}, .09, .09, 12, Grey);
		for (double x : {-.62, -DEEP + .25}) { const V3 pipe[] = {{x, k * (HALF + .66), low}, {x, k * (HALF + .60), low - .3}, {x, k * (HALF + .26), low - .7}, {x, k * (HALF + .26), .1}}; s.Tube(pipe, .055, .055, 10, Grey); }
		/* Glass. */
		for (int i = 0; i < 5; i++) { const double x = -2.4 - i * 2.2; s.Beam({x, k * 3.6, RIDGE - 3.6 * slope + .20}, {x, k * 1.1, RIDGE - 1.1 * slope + .20}, {1, 0, 0}, 1.5, .12, White, .02); s.Beam({x, k * 3.45, RIDGE - 3.45 * slope + .235}, {x, k * 1.25, RIDGE - 1.25 * slope + .235}, {1, 0, 0}, 1.32, .10, Glass, .01); s.Beam({x, k * 3.45, RIDGE - 3.45 * slope + .25}, {x, k * 1.25, RIDGE - 1.25 * slope + .25}, {1, 0, 0}, .05, .11, White, .006); }
	}
	RidgeTiles(s, {-DEEP - .35, 0, RIDGE + .08}, {-.2, 0, RIDGE + .08}, Cover::Slate, r);
	for (double x : {-4.6, -9.4}) { s.Lathe({x, 0, RIDGE}, {{.30, 0}, {.30, .55}, {.46, .62}, {.46, .72}, {.12, .95}, {0, .97}}, 18, Grey); }
	s.Box({-DEEP + 1.0, 5.6, 7.4}, {-DEEP + 1.9, 6.5, 10.7}, TintBrick.Times(.95), .02); s.Box({-DEEP + .9, 5.5, 10.6}, {-DEEP + 2.0, 6.6, 10.85}, Limestone, .03); for (double y : {5.85, 6.25}) s.Lathe({-DEEP + 1.45, y, 10.84}, {{.15, 0}, {.12, .45}, {.09, .45}, {.09, .3}, {0, .3}}, 12, colour::Clay);
	HallInside(s, r);
}

/** Both sides of the front, with the beam over the door. `glazed`: windows in the left part, and a small door in the right one. */
void FrontWalls(Shape &s, Random &r)
{
	for (double k : {1.0, -1.0}) {
		const double y0 = std::min(k * DOOR, k * HALF), y1 = std::max(k * DOOR, k * HALF);
		s.Box({-.40, y0, 0}, {0, y1, WALL}, TintBrick, .01); s.Box({-.2, y0 + (k < 0 ? 0 : .5), 0}, {.08, y1 - (k < 0 ? .5 : 0), .55}, Limestone, .015);
		for (double y : {k * (DOOR + .25), k * (HALF - .26)}) { s.Box({-.42, y - .30, 0}, {.17, y + .30, WALL}, TintBrick.Times(.93), .02); s.Box({-.2, y - .36, 0}, {.24, y + .36, .70}, Limestone, .03); s.Box({-.2, y - .36, 4.6}, {.22, y + .36, 4.85}, Limestone, .02); }
		/* Iron posts keep wheels away from the corners. */
		s.Lathe({.42, k * (DOOR + .12), 0}, {{.17, 0}, {.16, .7}, {.12, .85}, {0, .92}}, 16, Black); s.Lathe({.42, k * (DOOR + .12), .35}, {{.17, 0}, {.175, .01}, {.172, .15}, {.165, .16}}, 16, Yellow);
	}
	s.Box({-.42, -DOOR - .55, DOOR_HIGH}, {.12, DOOR + .55, DOOR_HIGH + .55}, Limestone, .025); s.Box({-.40, -DOOR + .001, DOOR_HIGH + .54}, {-.001, DOOR - .001, WALL + .001}, TintBrick, 0);
	Pane(s, {0, 6.1, 1.15}, 3.0, 2.5, 3, 3); Sill(s, {0, 6.1, 1.15}, 3.0); WindowBox(s, {.05, 6.1, .60}, 2.6, r);
	/* A door for people. */
	s.Box({-.05, -5.75, .10}, {.09, -4.35, 2.75}, White, .02); s.Box({.05, -5.62, .12}, {.12, -4.48, 2.1}, Teal, .012); s.Box({.05, -5.62, 2.18}, {.11, -4.48, 2.65}, Glass, .006); s.Box({.11, -5.42, 1.15}, {.13, -4.68, 1.95}, Glass, .006); s.Bar({.17, -4.62, .95}, {.17, -4.62, 1.2}, .02, .02, 8, Brass); s.Box({.0, -5.95, 0}, {.75, -4.15, .12}, Limestone, .02);
	Pane(s, {0, -7.05, 1.45}, 1.5, 2.2, 1, 3); Sill(s, {0, -7.05, 1.45}, 1.5);
	for (double y : {-5.05, 6.1}) { s.Beam({.02, y, y > 0 ? 4.32 : 3.35}, {.85, y, y > 0 ? 4.05 : 3.08}, {0, 1, 0}, y > 0 ? 3.5 : 1.7, .05, Teal, .01); for (double q : {-1.0, 1.0}) s.Bar({.03, y + q * (y > 0 ? 1.6 : .75), y > 0 ? 3.85 : 2.88}, {.8, y + q * (y > 0 ? 1.6 : .75), y > 0 ? 4.04 : 3.07}, .02, .02, 8, Black); }
}
/** Round clock on a wall that looks along x. */
void Clock(Shape &s, V3 at, double r)
{
	const Placed q(s, s.at.Moved(at));
	{ const Placed c(s, FaceForward(s.at)); s.Lathe({0, 0, 0}, {{r + .14, 0}, {r + .14, .10}, {r, .14}, {r - .02, .08}, {0, .08}}, 32, Teal); s.Lathe({0, 0, .078}, {{r - .04, 0}, {r - .04, .02}, {0, .02}}, 32, White); }
	for (int i = 0; i < 12; i++) { const double a = Pi / 6 * i; s.Beam({.105, r * .72 * std::cos(a), r * .72 * std::sin(a)}, {.105, r * .88 * std::cos(a), r * .88 * std::sin(a)}, {1, 0, 0}, .02, .05, Black, .003); }
	s.Beam({.115, 0, 0}, {.115, -r * .38, r * .32}, {1, 0, 0}, .02, .07, Black, .004); s.Beam({.125, 0, 0}, {.125, r * .12, r * .74}, {1, 0, 0}, .02, .045, Black, .004);
}
void BusFront(Shape &s)
{
	Random r(9961);
	FrontWalls(s, r);
	/* A gable in steps. */
	const double steps[][3] = {{HALF, WALL, 7.6}, {6.6, 7.6, 8.6}, {4.6, 8.6, 9.6}, {2.6, 9.6, 10.9}};
	for (const auto &[y, z0, z1] : steps) { s.Box({-.40, -y, z0}, {0, y, z1}, TintBrick, .01); for (double k : {1.0, -1.0}) { const double in = y > 2.7 ? y - 2.0 : 0; if (in > 0) s.Box({-.50, std::min(k * (y + .10), k * (in + .002)), z1}, {.12, std::max(k * (y + .10), k * (in + .002)), z1 + .16}, Limestone, .02); } }
	s.Box({-.50, -2.72, 10.9}, {.12, 2.72, 11.08}, Limestone, .02); s.Lathe({-.2, 0, 11.07}, {{.24, 0}, {.24, .10}, {.12, .18}, {.20, .42}, {.12, .64}, {0, .68}}, 18, Limestone);
	for (double k : {1.0, -1.0}) { Pane(s, {0, k * 6.35, 6.45 + .1}, 1.5, .75, 1, 1); }
	Clock(s, {.02, 0, 9.75}, .72);
}
void TramFront(Shape &s)
{
	Random r(9962);
	FrontWalls(s, r);
	/* A gable that bends like a bell. */
	constexpr int N = 16;
	auto top = [](double y) { const double u = std::abs(y) / HALF; return u < .30 ? 11.0 - 1.2 * u * u / .09 * .5 : u < .72 ? 10.4 - (u - .30) / .42 * 2.0 - .35 * std::sin((u - .30) / .42 * 2 * Pi) : 8.4 - .95 * std::sin((u - .72) / .28 * Pi / 2); };
	for (int i = -N; i < N; i++) {
		const double a = HALF * i / N, b = HALF * (i + 1) / N, za = top(a), zb = top(b);
		const V3 o[] = {{0, a, WALL}, {0, b, WALL}, {0, b, zb}, {0, a, za}};
		s.Plate(o, -.40, 0, TintBrick);
		s.Beam({-.19, a - (i == -N ? .08 : 0), za + .05}, {-.19, b + (i == N - 1 ? .08 : 0), zb + .05}, {1, 0, 0}, .62, .16, Limestone, .015);
	}
	for (double k : {1.0, -1.0}) s.Lathe({-.2, k * (HALF - .3), 7.5}, {{.26, 0}, {.26, .12}, {.12, .20}, {.24, .45}, {.24, .55}, {.12, .75}, {0, .8}}, 18, Limestone);
	/* A band of green tiles, and round windows. */
	for (int i = 0; i < 27; i++) s.Box({-.02, -7.95 + i * .59, 6.28}, {.045, -7.40 + i * .59, 6.56}, Vary(Made(Surface::Tile, 0x3F8A73, .35), r, .12), .012);
	for (double k : {1.0, -1.0}) { const Placed q(s, FaceForward(s.at.Moved({.0, k * 5.6, 7.35}))); s.Lathe({0, 0, 0}, {{.62, 0}, {.62, .10}, {.46, .10}, {.46, .05}}, 26, Limestone); s.Lathe({0, 0, .02}, {{.47, 0}, {.47, .03}, {0, .03}}, 26, Glass); s.Box({-.46, -.025, .045}, {.46, .025, .08}, White, .005); s.Box({-.025, -.46, .046}, {.025, .46, .081}, White, .005); }
	Clock(s, {.02, 0, 9.85}, .62);
}
/* ---- Halls of other times and worlds. The walls get a coat, and the roof is a piece of its own. ---- */

enum class Coating : uint8_t { Wood, Log, Clay, Steel, Toy };
const Paint Boards = Made(Surface::Wood, 0xFFFFFF, .75, true), Mud = Made(Surface::Plaster, 0xFFFFFF, .95, true), Beams = Made(Surface::Wood, 0x7A5236, .8), Plinth = Made(Surface::Stone, 0xBCAF9B, .92), Concrete = Made(Surface::Stone, 0xC9C2B4, .9);
constexpr double ARCH_RISE = 2.7;
double ArchTop(double y) { const double u = std::min(1.0, std::abs(y) / HALF); return WALL + ARCH_RISE * (1 - u * u); }
double PitchTop(double y) { return WALL + (RIDGE - WALL) * (1 - std::abs(y) / HALF); }
double Out(Coating c) { return c == Coating::Log ? .10 : c == Coating::Toy ? .04 : c == Coating::Clay ? .0 : .035; }
const Paint &Stuff(Coating c) { return c == Coating::Wood || c == Coating::Log ? Boards : c == Coating::Clay ? Mud : Tint; }

/** What covers a wall that looks along x, from z0 up to `top`. */
void Coated(Shape &s, Coating c, double y0, double y1, double z0, const SafeFunction<double(double)> &top, Random &r)
{
	if (c == Coating::Clay) return;
	if (c == Coating::Steel) { Ribs(s, y0, y1, z0, top, Tint); return; }
	if (c == Coating::Wood) {
		const int n = std::max(1, static_cast<int>(std::lround((y1 - y0) / .27)));
		const double w = (y1 - y0) / n;
		for (int i = 0; i < n; i++) {
			const double a = y0 + i * w + .006, b = y0 + (i + 1) * w - .006, za = top(a) - .02, zb = top(b) - .02;
			if (std::min(za, zb) - z0 < .05) continue;
			const V3 o[] = {{0, a, z0}, {0, b, z0}, {0, b, zb}, {0, a, za}};
			s.Plate(o, -.02, .035 + r.Around(.006), Vary(Boards, r, .10));
			if (i > 0) s.Box({.02, a - .03, z0}, {.065, a + .02, za}, Vary(Boards.Times(.9), r, .06), .005);
		}
		return;
	}
	const double high = c == Coating::Log ? .30 : .92;
	double most = 0; for (int i = 0; i <= 40; i++) most = std::max(most, top(y0 + (y1 - y0) * i / 40));
	const int rows = static_cast<int>((most - z0) / high + .5);
	const double tall = (most - z0) / std::max(1, rows);
	for (int row = 0; row < rows; row++) {
		const double z = z0 + row * tall, need = z + tall * (c == Coating::Toy ? .97 : .55);
		/* The part of the row that lies below the edge. */
		double a = y0, b = y1;
		while (a < b && top(a) < need) a += .05;
		while (b > a && top(b) < need) b -= .05;
		if (b - a < .25) continue;
		if (c == Coating::Log) { s.Bar({.0, a, z + tall / 2}, {.0, b, z + tall / 2}, tall * .52, tall * .52, 10, Vary(Boards, r, .12), true); continue; }
		const int n = std::max(1, static_cast<int>(std::lround((b - a) / 1.05)));
		for (int i = 0; i < n; i++) s.Box({-.02, a + (b - a) * i / n + .012, z + .012}, {.055, a + (b - a) * (i + 1) / n - .012, z + tall - .012}, Vary(Tint.Times((row + i) % 2 ? 1.0 : .84), r, .03), .03);
	}
}
/** The window that goes with it. */
void PaneOf(Shape &s, Coating c, V3 at, double wide, double high)
{
	at.x += Out(c);
	if (c == Coating::Wood || c == Coating::Log) {
		Pane(s, at, wide, high, 3, 3);
		for (double k : {-1.0, 1.0}) { s.Box(at + V3{.0, k > 0 ? wide / 2 + .10 : -wide / 2 - .55, -.05}, at + V3{.10, k > 0 ? wide / 2 + .55 : -wide / 2 - .10, high + .05}, Beams.Times(1.3), .012); for (double z : {.25, high - .25}) s.Box(at + V3{.09, k > 0 ? wide / 2 + .13 : -wide / 2 - .52, z - .06}, at + V3{.125, k > 0 ? wide / 2 + .52 : -wide / 2 - .13, z + .06}, Beams.Times(1.6), .008); }
		return;
	}
	if (c == Coating::Clay) {
		/* Narrow ones with a round top and a lattice. */
		for (double k : {-1.0, 1.0}) {
			const V3 q = at + V3{0, k * wide * .27, 0}; const double h = wide * .19;
			s.Box(q + V3{-.05, -h, 0}, q + V3{.02, h, high - h}, Glass, .004); s.Bar(q + V3{-.05, 0, high - h}, q + V3{.02, 0, high - h}, h, h, 24, Glass);
			const Paint wood = Made(Surface::Wood, 0x3E8FA6, .65);
			for (int i = 1; i < 4; i++) { const double y = -h + 2 * h * i / 4; s.Box(q + V3{.015, y - .02, 0}, q + V3{.05, y + .02, high - h * .7}, wood, .004); }
			for (int i = 1; i < 5; i++) { const double z = (high - h) * i / 5; s.Box(q + V3{.014, -h, z - .02}, q + V3{.048, h, z + .02}, wood, .004); }
			s.Box(q + V3{-.05, -h - .12, -.16}, q + V3{.16, h + .12, -.02}, Mud.Times(1.05), .03);
		}
		return;
	}
	if (c == Coating::Toy) {
		const double q = std::min(wide, high) / 2; at.z += high / 2;
		s.Bar(at + V3{-.02, 0, 0}, at + V3{.09, 0, 0}, q + .16, q + .13, 30, Made(Surface::Plain, 0xF7F3E8, .4)); s.Bar(at + V3{.08, 0, 0}, at + V3{.105, 0, 0}, q, q, 28, Glass);
		s.Box(at + V3{.09, -.05, -q}, at + V3{.13, .05, q}, White, .01); s.Box(at + V3{.09, -q, -.05}, at + V3{.13, q, .05}, White, .01);
		return;
	}
	Pane(s, at, wide + .8, high, 4, 2);
}

/** The long walls and the back. */
void HallOf(Shape &s, Coating c)
{
	Random r(9970 + static_cast<int>(c));
	const Paint stuff = Stuff(c), foot = c == Coating::Steel ? Concrete : c == Coating::Clay ? Mud.Times(.82) : Plinth;
	const double out = Out(c);
	auto level = [](double) { return WALL; };
	const SafeFunction<double(double)> end = c == Coating::Clay ? SafeFunction<double(double)>([](double) { return WALL + .7; }) : c == Coating::Steel || c == Coating::Toy ? SafeFunction<double(double)>(ArchTop) : SafeFunction<double(double)>(PitchTop);
	for (double k : {1.0, -1.0}) {
		const Placed p(s, s.at.Moved({-DEEP / 2 - .2, k * HALF, 0}).Turned(k * Pi / 2));
		constexpr double L = DEEP / 2 - .2;
		s.Box({-.38, -L, 0}, {0, L, c == Coating::Clay ? WALL + .7 : WALL}, stuff.Times(c == Coating::Clay ? 1.0 : .7), c == Coating::Clay ? .06 : .01);
		s.Box({-.2, -L, 0}, {out + .08, L, .6}, foot, .03);
		Coated(s, c, -L, L, .6, level, r);
		for (double y : {-L * .64, 0.0, L * .64}) PaneOf(s, c, {0, y, 1.9}, 2.0, 2.4);
		if (c == Coating::Wood || c == Coating::Toy) for (double y : {-L + .12, -L * .32, L * .32, L - .12}) s.Box({-.2, y - .13, .55}, {out + .09, y + .13, WALL}, c == Coating::Wood ? Beams : White, .02);
		if (c == Coating::Log) for (double y : {-L + .15, L - .15}) for (int i = 0; i < 20; i++) s.Bar({-.1, y, .75 + i * .30}, {.42, y, .75 + i * .30}, .15, .15, 10, Vary(Boards, r, .1));
		if (c == Coating::Clay) { for (int i = 0; i < 14; i++) { const double y = -L + .45 + i * (2 * L - .9) / 13; s.Bar({-.1, y, WALL - .25}, {.32 + r.Around(.05), y, WALL - .25}, .08, .07, 10, Vary(Beams, r, .1)); } for (double y : {-L * .32, L * .32}) s.Beam({.22, y, 0}, {.02, y, 5.2}, {0, 1, 0}, .7, .55, Mud.Times(.97), .06); }
		if (c == Coating::Steel) { s.Box({-.05, -L, WALL - .2}, {.24, L, WALL}, White, .02); for (double y : {-L + .4, L - .4}) s.Bar({.16, y, .1}, {.16, y, WALL - .15}, .06, .06, 10, White); }
	}
	{
		const Placed p(s, s.at.Moved({-DEEP, 0, 0}).Turned(Pi));
		for (int i = -12; i < 12; i++) { const double a = HALF * i / 12, b = HALF * (i + 1) / 12; const V3 o[] = {{0, a, 0}, {0, b, 0}, {0, b, end(b)}, {0, a, end(a)}}; s.Plate(o, -.40, 0, stuff.Times(c == Coating::Clay ? 1.0 : .7)); }
		s.Box({-.2, -HALF, 0}, {out + .08, HALF, .6}, foot, .03);
		Coated(s, c, -HALF, HALF, .6, end, r);
		for (double y : {-5.6, 0.0, 5.6}) PaneOf(s, c, {0, y, 2.6}, 1.9, 1.9);
	}
	if (c == Coating::Clay) {
		/* Flat, with a dome that lets light in, jars and a tank. */
		s.Box({-DEEP + .2, -HALF + .2, WALL}, {-.2, HALF - .2, WALL + .22}, Mud.Times(.9), .01);
		s.Lathe({-DEEP * .55, 0, WALL + .2}, {{2.3, 0}, {2.3, .5}, {2.15, .58}, {2.05, 1.1}, {1.7, 1.75}, {1.1, 2.2}, {.5, 2.42}, {0, 2.48}}, 36, Made(Surface::Plaster, 0xF4EBD6, .85));
		s.Lathe({-DEEP * .55, 0, WALL + 2.6}, {{.12, 0}, {.06, .1}, {.11, .22}, {.03, .34}, {0, .6}}, 12, Brass);
		for (int i = 0; i < 10; i++) { const Placed p(s, s.at.Moved({-DEEP * .55, 0, 0}).Turned(i * Pi / 5)); s.Box({2.28, -.14, WALL + .28}, {2.32, .14, WALL + .62}, Glass, .02); }
		for (int i = 0; i < 3; i++) s.Lathe({-3.0 - i * .8, 6.6 + r.Around(.3), WALL + .2}, {{.16, 0}, {.30, .25}, {.32, .45}, {.18, .72}, {.21, .80}, {.14, .8}}, 16, Vary(Made(Surface::Tile, 0xB9683F, .8), r, .1));
	}
	HallInside(s, r);
}

/** The front around the door. */
void FrontOf(Shape &s, Coating c)
{
	Random r(9980 + static_cast<int>(c));
	const Paint stuff = Stuff(c), foot = c == Coating::Steel ? Concrete : c == Coating::Clay ? Mud.Times(.82) : Plinth, core = stuff.Times(c == Coating::Clay ? 1.0 : .7);
	const double out = Out(c);
	SafeFunction<double(double)> top;
	if (c == Coating::Clay) top = [](double y) { const double u = std::abs(y); return u < 4.2 ? WALL + 1.0 + 1.75 * std::pow(std::cos(u / 4.2 * Pi / 2), .6) : WALL + 1.0; };
	else if (c == Coating::Steel || c == Coating::Toy) top = [](double y) { return ArchTop(y) + .18; };
	else top = [](double y) { return PitchTop(y) + .02; };
	auto plate = [&](double a, double b, double z) { const V3 o[] = {{0, a, z}, {0, b, z}, {0, b, top(b)}, {0, a, top(a)}}; s.Plate(o, -.40, 0, core); };
	constexpr int N = 14;
	for (int i = -N; i < N; i++) { const double a = (DOOR + .001) * i / N, b = (DOOR + .001) * (i + 1) / N; plate(a, b, DOOR_HIGH); }
	for (double k : {1.0, -1.0}) for (int i = 0; i < N; i++) { const double a = DOOR + (HALF - DOOR) * i / N, b = DOOR + (HALF - DOOR) * (i + 1) / N; if (k > 0) plate(a, b, 0); else plate(-b, -a, 0); }
	for (double k : {1.0, -1.0}) {
		const double y0 = std::min(k * DOOR, k * HALF), y1 = std::max(k * DOOR, k * HALF);
		s.Box({-.2, k > 0 ? y0 : y0, 0}, {out + .08, y1, .6}, foot, .03);
		Coated(s, c, y0, y1, .6, [&](double y) { return c == Coating::Log ? DOOR_HIGH + .5 : std::min(top(y), DOOR_HIGH + .5); }, r);
		/* Posts beside the door, and iron that keeps wheels away. */
		const Paint post = c == Coating::Wood || c == Coating::Log ? Beams : c == Coating::Clay ? Mud.Times(1.05) : White;
		s.Box({-.42, k > 0 ? DOOR : -DOOR - .42, 0}, {out + .13, k > 0 ? DOOR + .42 : -DOOR, DOOR_HIGH + .1}, post, c == Coating::Clay ? .07 : .02);
		if (c == Coating::Toy) for (int i = 0; i < 6; i++) s.Box({out + .10, k > 0 ? DOOR + .02 : -DOOR - .40, .1 + i * .92}, {out + .16, k > 0 ? DOOR + .40 : -DOOR - .02, .56 + i * .92}, Made(Surface::Plain, 0xF25C54, .4), .02);
		if (c == Coating::Clay) for (int i = 0; i < 18; i++) s.Box({out + .10, k > 0 ? DOOR + .06 : -DOOR - .36, .72 + i * .27}, {out + .155, k > 0 ? DOOR + .36 : -DOOR - .06, .97 + i * .27}, Vary(Made(Surface::Tile, i % 3 == 0 ? 0xF1E3C2 : i % 3 == 1 ? 0x2F7F92 : 0x3FA08C, .4), r, .08), .008);
		s.Lathe({.42, k * (DOOR + .12), 0}, {{.17, 0}, {.16, .7}, {.12, .85}, {0, .92}}, 16, Black); s.Lathe({.42, k * (DOOR + .12), .35}, {{.17, 0}, {.175, .01}, {.172, .15}, {.165, .16}}, 16, Yellow);
	}
	Coated(s, c, -HALF, HALF, DOOR_HIGH + .5, top, r);
	/* The beam above the door. */
	const Paint beam = c == Coating::Wood || c == Coating::Log ? Beams : c == Coating::Clay ? Made(Surface::Wood, 0x7A5236, .85) : c == Coating::Toy ? Made(Surface::Plain, 0xFFD166, .4) : White;
	s.Box({-.42, -DOOR - .65, DOOR_HIGH}, {out + .16, DOOR + .65, DOOR_HIGH + .5}, beam, .03);
	PaneOf(s, c, {0, 6.25, 1.5}, 1.8, 2.1);
	PaneOf(s, c, {0, -7.35, 1.6}, 1.0, 1.9);
	/* A door for people, with a small roof. */
	{ const double x = out; s.Box({-.05, -5.80, .10}, {x + .09, -4.60, 2.55}, White, .02); s.Box({x + .05, -5.70, .12}, {x + .13, -4.70, 2.42}, Teal, .012); s.Box({x + .12, -5.50, 1.35}, {x + .14, -4.90, 2.15}, Glass, .006); s.Beam({.02, -5.2, 2.98}, {.95, -5.2, 2.78}, {0, 1, 0}, 1.6, .06, c == Coating::Clay || c == Coating::Log || c == Coating::Wood ? Beams : Teal, .01); }
	if (c == Coating::Wood || c == Coating::Log) {
		for (double k : {1.0, -1.0}) {
			const V3 a{.52, k * (HALF + .55), PitchTop(HALF + .55) - .06}, b{.52, 0, RIDGE + .12};
			s.Beam(a, b, {1, 0, 0}, .09, .36, Made(Surface::Wood, 0xF2EAD8, .7), .015);
			for (int i = 0; i < 4; i++) { const double y = k * (1.0 + i * 2.1); s.Beam({-.1, y, PitchTop(y) - .22}, {.50, y, PitchTop(y) - .22}, {0, 1, 0}, .14, .18, Beams, .012); }
			s.Beam({out + .08, k * 6.6, WALL + .35}, {out + .08, k * 1.9, WALL + 2.35}, {1, 0, 0}, .08, .16, Beams, .012);
		}
		s.Beam({.52, 0, RIDGE - .7}, {.52, 0, RIDGE + .95}, {1, 0, 0}, .09, .12, Made(Surface::Wood, 0xF2EAD8, .7), .015);
	}
	if (c == Coating::Clay) {
		for (int i = 0; i < 25; i++) { const double y = -8.2 + i * 16.4 / 24; if (std::abs(y) > DOOR + .7) s.Bar({-.1, y, WALL - .25}, {.32 + r.Around(.05), y, WALL - .25}, .08, .07, 10, Vary(Beams, r, .1)); }
		for (double k : {1.0, -1.0}) { s.Lathe({-.2, k * (HALF - .32), WALL + .98}, {{.32, 0}, {.32, .10}, {.17, .20}, {.27, .48}, {.13, .74}, {0, .82}}, 18, Mud.Times(1.04)); }
		for (int i = 0; i < 30; i++) s.Box({-.02, -4.2 + i * .28 + .01, WALL + .02 - .30}, {.05, -4.2 + (i + 1) * .28 - .01, WALL - .02}, Vary(Made(Surface::Tile, i % 2 ? 0x2F7F92 : 0xF1E3C2, .4), r, .08), .008);
	}
	if (c == Coating::Steel || c == Coating::Toy) {
		/* The edge of the round roof. */
		constexpr int M = 20;
		for (int i = -M; i < M; i++) {
			const double a = HALF * i / M, b = HALF * (i + 1) / M;
			const Paint p = c == Coating::Toy ? Made(Surface::Plain, (i & 3) < 2 ? 0xF25C54 : 0xF7F3E8, .4) : White;
			s.Beam({-.10, a, ArchTop(a) + .16}, {-.10, b, ArchTop(b) + .16}, {1, 0, 0}, c == Coating::Toy ? .62 : .50, c == Coating::Toy ? .36 : .24, p, .015);
		}
		if (c == Coating::Toy) for (double k : {1.0, -1.0, 0.0}) s.Blob({-.1, k * (HALF - .05), ArchTop(k * HALF) + (k == 0 ? .75 : .55)}, k == 0 ? V3{.55, .55, .55} : V3{.42, .42, .42}, 22, Made(Surface::Plain, k == 0 ? 0xF25C54 : k > 0 ? 0xFFD166 : 0x4CC9C0, .35));
		else { for (int i = 0; i < 8; i++) { const double y = -6.6 + i * 1.65; if (std::abs(y + .82) < 1.2) continue; const double z = 6.45; s.Box({.0, y + .06, z}, {.09, y + 1.59, z + std::min(.95, ArchTop(std::max(std::abs(y), std::abs(y + 1.65))) - z - .15)}, Glass, .006); } s.Box({.05, -1.6, DOOR_HIGH + .06}, {.5, 1.6, DOOR_HIGH + .44}, Grey, .03); }
	}
}

/** Roofs over them: shingles or thatch on both sides of a ridge, or a round one of steel. */
void HallRoof(Shape &s, int which)
{
	Random r(9990 + which);
	if (which < 2) {
		const double slope = (RIDGE - WALL) / HALF, over = which == 1 ? .48 : .55, x0 = .45, x1 = -DEEP - .55, low = WALL - over * slope + .10;
		for (double k : {1.0, -1.0}) {
			const V3 a{k > 0 ? x0 : x1, k * (HALF + over), low}, b{k > 0 ? x1 : x0, a.y, low}, c{b.x, 0, RIDGE + .10}, d{a.x, 0, RIDGE + .10};
			s.Beam({(x0 + x1) / 2, k * (HALF + over - .08), low - .02}, {(x0 + x1) / 2, k * .02, RIDGE - .0}, {1, 0, 0}, x0 - x1 - .1, .08, Pine, .01);
			if (which == 1) Thatch(s, a, b, d, r); else ClimePlane(s, a, b, c, d, false, Cover::Slate, r);
			for (int i = 0; i < 9; i++) { const double x = -.6 - i * 1.6; s.Beam({x, k * (HALF - .1), WALL - .12}, {x, k * (HALF + over - .1), low - .14}, {0, 1, 0}, .10, .14, Beams, .012); }
		}
		if (which == 0) { ClimeRidge(s, {x1, 0, RIDGE + .10}, {x0, 0, RIDGE + .10}, false, Cover::Slate, r); for (double x : {-4.6, -9.4}) { s.Box({x - .55, -.55, RIDGE - .3}, {x + .55, .55, RIDGE + .75}, Beams.Times(1.2), .02); for (double k : {1.0, -1.0}) { for (int i = 0; i < 3; i++) s.Beam({x, k * .57, RIDGE + .2 + i * .18}, {x, k * .64, RIDGE + .14 + i * .18}, {1, 0, 0}, .9, .03, Pine, .005); s.Beam({x, k * .78, RIDGE + .70}, {x, 0, RIDGE + 1.15}, {1, 0, 0}, 1.4, .08, Boards.Times(.6), .01); } } }
		else {
			s.Bar({x1, 0, RIDGE + .26}, {x0, 0, RIDGE + .26}, .32, .32, 14, Made(Surface::Cloth, 0xB8924F, .95), true);
			for (int i = 0; i < 12; i++) for (double k : {1.0, -1.0}) { const double x = -.2 - i * 1.2; s.Beam({x + k * .06, k * -.26, RIDGE + .80}, {x + k * .06, k * .85, RIDGE - .02}, {1, 0, 0}, .07, .07, Beams, .01); }
			for (int i = 0; i < 420; i++) { const double x = r.In(x1 + .03, x0 - .03), t = r.In(.3, Pi - .3); Leaf(s, {x, .31 * std::cos(t), RIDGE + .26 + .31 * std::sin(t)}, Norm({r.Around(.3), std::cos(t) * 1.2, -.9}), {0, std::cos(t), std::sin(t)}, r.In(.24, .42), .05, Vary(Made(Surface::Leaf, 0xC9A25C, .95), r, .12)); }
		}
		return;
	}
	/* Round sheets with ribs, and strips that let light in. */
	constexpr int N = 24;
	constexpr double OVER = .28, X0 = -.30, X1 = -DEEP - .30;
	const Paint clear = Made(Surface::Glass, 0xC9DAD8, .3);
	const int sheets = 45;
	const double w = (X0 - X1) / sheets;
	auto at = [&](double x, int i, double up) { const double y = (HALF + OVER) * i / N, u = y / HALF; return V3{x, y, WALL + .06 + ARCH_RISE * (1 - u * u) + up}; };
	for (int k = 0; k < sheets; k++) {
		const double x = X1 + k * w, xs[] = {x, x + w * .55, x + w * .65, x + w * .9, x + w}, up[] = {0, 0, .055, .055, 0};
		for (int q = 0; q < 4; q++) for (int i = -N; i < N; i++) {
			const bool light = k % 15 >= 6 && k % 15 < 9 && std::abs(i + .5) > 4 && std::abs(i + .5) < 13;
			const V3 a = at(xs[q], i, up[q]), b = at(xs[q + 1], i, up[q + 1]), c = at(xs[q + 1], i + 1, up[q + 1]), d = at(xs[q], i + 1, up[q]);
			s.Quad(a, b, c, d, light ? clear : Tint);
		}
	}
	for (int i = -N; i < N; i++) { const V3 a = at(X0, i, -.02), b = at(X0, i + 1, -.02), y{X1 - X0, 0, 0}; s.Quad(a, a + y, b + y, b, White.Times(.8)); s.Beam(at(X1 - .02, i, .0), at(X1 - .02, i + 1, .0), {1, 0, 0}, .30, .20, White, .012); }
	for (double x : {-3.6, -7.0, -10.4}) s.Lathe({x, 0, WALL + ARCH_RISE}, {{.34, 0}, {.34, .42}, {.52, .50}, {.55, .72}, {.40, .92}, {.12, 1.0}, {0, 1.0}}, 20, Grey);
}
void DepotLeaf(Shape &s)
{
	/* 3.56 m wide, its outside looks along x. */
	const Paint wood = Tint;
	s.Box({-.06, -1.78, .04}, {.0, 1.78, 5.60}, wood.Times(.9), .008);
	for (double y : {-1.70, -.60, .60, 1.70}) s.Box({-.09, y - .08, .04}, {.04, y + .08, 5.60}, wood, .012);
	for (double z : {.16, 1.75, 3.2, 5.46}) s.Box({-.085, -1.62, z - .10}, {.035, 1.62, z + .10}, wood, .012);
	for (double y : {-1.15, 0.0, 1.15}) { s.Box({-.075, y - .44, 1.86}, {.02, y + .44, 3.09}, Glass, .006); s.Box({-.08, y - .025, 1.85}, {.03, y + .025, 3.10}, wood, .006); s.Box({-.081, y - .44, 2.45}, {.031, y + .44, 2.50}, wood, .006); }
	for (double y : {-1.15, 0.0, 1.15}) { s.Beam({.004, y - .42, .28}, {.004, y + .42, 1.62}, {1, 0, 0}, .03, .09, wood, .006); s.Beam({.002, y - .42, 3.33}, {.002, y + .42, 5.33}, {1, 0, 0}, .03, .09, wood, .006); }
	for (double k : {1.0, -1.0}) s.Bar({.10, k * 1.62, 1.1}, {.10, k * 1.62, 1.6}, .022, .022, 8, Brass);
	s.Box({-.05, -1.75, 5.58}, {-.01, 1.75, 5.72}, Black, .01);
}
void DepotGround(Shape &s, bool rails)
{
	/* Under the hall and before it, up to the pavement at x = 2.2. */
	Random r(9963);
	const double cuts[] = {ROAD_DEPOT_WALL, -.45, -3.8, -7.2, -10.6, -DEEP - .2};
	for (int i = 0; i < 5; i++) for (int k = 0; k < 3; k++) { const double y1 = k == 0 ? -3.5 : k == 1 ? 3.5 : 9; const double a = k == 0 ? -9 : k == 1 ? -3.5 : 3.5; s.Box({cuts[i + 1] + .02, a + .02, -.5}, {cuts[i] - .02, y1 - .02, .02}, Vary(Floor, r, .05), .015); }
	s.Box({-DEEP - .2, -9, -.5}, {ROAD_DEPOT_WALL, 9, .005}, Joint, .005);
	if (rails) for (double k : {1.0, -1.0}) { s.Box({-DEEP + .5, k * .75 - .06, .0}, {ROAD_DEPOT_WALL - 3, k * .75 + .06, .024}, Dark, .002); s.Box({-DEEP + .5, k * .78 - .03, .0}, {ROAD_DEPOT_WALL - 3, k * .78 + .03, .032}, Steel, .003); }
	/* Pit below the vehicles, with yellow edges. */
	s.Box({-11.6, -.45, .0}, {-3.2, .45, .026}, Dark, .002);
	for (double k : {1.0, -1.0}) { s.Box({-11.7, k * .50 - .05, .0}, {-3.1, k * .50 + .05, .034}, Yellow, .004); if (!rails) s.Box({-DEEP + 1.0, k * 1.75 - .06, .0}, {ROAD_DEPOT_WALL - .3, k * 1.75 + .06, .024}, Made(Surface::Plain, 0xEFE9DA, .8), .002); }
	/* Old oil. */
	for (int i = 0; i < 5; i++) { const double x = r.In(-12, -1.5), y = r.In(1.2, 2.6) * (i % 2 ? 1 : -1), q = r.In(.15, .4); s.Lathe({x, y, .018}, {{q, 0}, {q * .95, .004}, {0, .005}}, 14, Made(Surface::Plain, 0x6E675D, .4)); }
}
void FuelPump(Shape &s)
{
	/* Its front looks along x. */
	s.Box({-.45, -.65, 0}, {.45, .65, .14}, Limestone, .03); s.Box({-.22, -.30, .14}, {.22, .30, 1.55}, Tint, .05); s.Box({.21, -.22, .95}, {.235, .22, 1.40}, White, .01); s.Box({.232, -.17, 1.18}, {.245, .17, 1.32}, Black, .004); s.Box({.21, -.22, .35}, {.23, .22, .85}, Tint.Times(.85), .01);
	s.Bar({0, 0, 1.54}, {0, 0, 1.68}, .06, .06, 12, Brass); { const Placed p(s, FaceForward(s.at.Moved({0, 0, 1.96}))); s.Lathe({0, 0, -.09}, {{0, 0}, {.27, .02}, {.30, .09}, {.27, .16}, {0, .18}}, 26, Made(Surface::Lamp, 0xFFF1CF, .4)); }
	const V3 hose[] = {{.05, .29, 1.36}, {.09, .45, 1.34}, {.13, .60, 1.18}, {.15, .68, .85}, {.14, .64, .56}, {.12, .53, .43}, {.10, .43, .52}, {.08, .37, .72}, {.07, .35, .95}}; s.Tube(hose, .025, .025, 10, Black); s.Beam({.06, .35, .92}, {.06, .35, 1.18}, {1, 0, 0}, .05, .08, Brass, .01);
	s.Lathe({-.05, -.48, .14}, {{.13, 0}, {.15, .30}, {.11, .34}, {0, .34}}, 14, Red);
}
void GuardPost(Shape &s) { s.Lathe({0, 0, -.3}, {{.11, 0}, {.11, .32}, {.075, .36}, {.075, 1.02}, {.095, 1.04}, {.095, 1.10}, {.05, 1.18}, {0, 1.19}}, 16, Black); s.Lathe({0, 0, .48}, {{.074, 0}, {.082, .01}, {.082, .13}, {.074, .14}}, 16, White); }
void TyreStack(Shape &s) { for (int i = 0; i < 4; i++) Tyre(s, {.03 * (i % 2), .02 * (i % 3), i * .25}, .46, .25); { const Placed p(s, AlongY(s.at.Moved({.05, .72, .44}))); Tyre(s, {0, 0, -.12}, .44, .24); } }

/* ---- Stops. ---- */

/** A round board, .62 m wide, to read along x and from behind. */
void Disc(Shape &s)
{
	const Placed face(s, FaceForward(s.at));
	s.Lathe({0, 0, -.022}, {{0, 0}, {.31, 0}, {.31, .044}, {0, .044}}, 36, Flat);
	for (double k : {1.0, -1.0}) {
		const Placed side(s, k > 0 ? s.at : s.at.Rolled(Pi));
		s.Lathe({0, 0, .021}, {{.285, 0}, {.285, .006}, {.262, .006}, {.262, 0}}, 36, White);
	}
}
/** The picture on it: in the frame of the board, x forwards, u to its left seen from the front, z up. */
void Picture(Shape &s, StopFor what)
{
	for (int side = 0; side < 2; side++) {
		const Placed p(s, side ? s.at.Turned(Pi) : s.at);
		auto box = [&](double y0, double y1, double z0, double z1, const Paint &c = White, double up = .034) { s.Box({.020, y0, z0}, {up, y1, z1}, c, .003); };
		auto disc = [&](double y, double z, double r) { const Placed q(s, FaceForward(s.at.Moved({.02, y, z}))); s.Lathe({0, 0, 0}, {{r, 0}, {r, .02}, {0, .02}}, 18, White); };
		if (what == StopFor::Bus) { /* Seen from its front. */
			box(-.125, .125, -.10, .16); box(-.10, .10, .0, .10, Flat, .038); box(-.105, -.06, -.15, -.10); box(.06, .105, -.15, -.10); disc(-.085, -.05, .0001 + .02); box(-.165, -.14, .0, .09); box(.14, .165, .0, .09);
		} else if (what == StopFor::Tram) {
			box(-.105, .105, -.11, .12); box(-.08, .08, -.0, .09, Flat, .038); box(-.02, .02, .12, .16); box(-.09, .09, .16, .18); box(-.14, .14, -.17, -.15); box(-.075, -.045, -.15, -.11); box(.045, .075, -.15, -.11);
		} else { /* From its side. */
			box(-.18, .05, -.08, .12); box(.065, .185, -.08, .06); box(.10, .16, -.0, .045, Flat, .038); disc(-.11, -.10, .042); disc(.12, -.10, .042);
		}
	}
}
void StopPole(Shape &s)
{
	/* The board hangs at z = 2.75, and a list of times below it looks along x. */
	s.Lathe({0, 0, -.1}, {{.13, 0}, {.13, .16}, {.06, .22}, {.036, .30}, {.034, 3.18}, {.06, 3.20}, {.05, 3.28}, {0, 3.31}}, 14, Black);
	s.Box({.03, -.20, 1.15}, {.065, .20, 1.80}, Tint, .012); s.Box({.062, -.17, 1.18}, {.072, .17, 1.77}, White, .004);
	for (int i = 0; i < 8; i++) s.Box({.070, -.14, 1.23 + i * .062}, {.076, -.14 + .10 + .06 * (i * 5 % 3), 1.25 + i * .062}, i == 7 ? Red : Black, .001);
	for (double z : {1.3, 1.65}) s.Box({-.04, -.03, z}, {.035, .03, z + .05}, Black, .006);
}
constexpr double SHELTER_LONG = 4.2;
void Shelter(Shape &s)
{
	/* Wood on a wall of stone, open along x, with tiles. 1.5 m deep. */
	Random r(9964);
	constexpr double L = SHELTER_LONG / 2;
	s.Box({-.72, -L, -.25}, {.62, L, .05}, Limestone, .02);
	s.Box({-.72, -L + .02, .05}, {-.56, L - .02, .85}, colour::Rubble, .02); for (double k : {1.0, -1.0}) s.Box({-.56, k * (L - .10) - .08, .05}, {.15, k * (L - .10) + .08, .85}, colour::Rubble, .02);
	for (double k : {1.0, -1.0}) { for (double x : {-.62, .45}) s.Box({x - .06, k * (L - .10) - .06, x < 0 ? .85 : .05}, {x + .06, k * (L - .10) + .06, 2.32}, colour::Oak, .012); s.Box({-.68, k * (L - .10) - .05, 2.22}, {.68, k * (L - .10) + .05, 2.36}, colour::Oak, .012); s.Beam({.45, k * (L - .16), 1.85}, {.45, k * (L - .62), 2.26}, {1, 0, 0}, .08, .08, colour::Oak, .01); s.Box({-.55, k * (L - .10) - .015, .95}, {.10, k * (L - .10) + .015, 2.15}, Glass, .005); s.Box({.10, k * (L - .10) - .04, .85}, {.16, k * (L - .10) + .04, 2.22}, colour::Oak, .008); }
	for (int i = 0; i < 3; i++) { const double y = (i - 1) * 1.27; s.Box({-.66, y - .56, .95}, {-.62, y + .56, 2.1}, Glass, .005); s.Box({-.665, y - .02, .87}, {-.61, y + .02, 2.2}, colour::Oak, .006); }
	for (double y : {-.635, .635}) s.Box({-.68, y - .05, .85}, {-.58, y + .05, 2.3}, colour::Oak, .01);
	for (double x : {-.62, .45}) s.Box({x - .06, -L - .1, 2.33}, {x + .06, L + .1, 2.45}, colour::Oak, .012);
	const double low = 2.42, high = 3.05;
	for (double k : {1.0, -1.0}) { s.Beam({k * .86 - .08, 0, low - .10}, {-.08, 0, high - .12}, {0, 1, 0}, 2 * L + .35, .05, Pine, .008); const V3 o[] = {{0, -.80, low}, {0, .80, low}, {0, 0, high - .1}}; const Placed p(s, s.at.Moved({-.08, k * (L + .05), 0}).Turned(k * Pi / 2)); s.Plate(o, -.05, .02, Tint); }
	TilePlane(s, {.84, -L - .22, low - .02}, {.84, L + .22, low - .02}, {-.08, L + .22, high}, {-.08, -L - .22, high}, Cover::Pantile, r); TilePlane(s, {-1.0, L + .22, low - .02}, {-1.0, -L - .22, low - .02}, {-.08, -L - .22, high}, {-.08, L + .22, high}, Cover::Pantile, r);
	RidgeTiles(s, {-.08, -L - .22, high + .03}, {-.08, L + .22, high + .03}, Cover::Pantile, r);
	s.Box({-.50, -1.55, .42}, {-.10, 1.55, .48}, Pine, .012); for (double y : {-1.4, 0.0, 1.4}) s.Box({-.46, y - .05, .05}, {-.14, y + .05, .42}, colour::Oak, .01);
	Lantern(s, {.2, 0, 2.38}, .42);
}
void ShelterGlass(Shape &s)
{
	constexpr double L = SHELTER_LONG / 2;
	s.Box({-.74, -L, -.25}, {.62, L, .03}, Limestone, .015);
	for (double y : {-L + .1, 0.0, L - .1}) { s.Box({-.66, y - .045, .03}, {-.57, y + .045, 2.42}, Tint, .012); s.Beam({-.62, y, 2.40}, {.62, y, 2.56}, {0, 1, 0}, .08, .09, Tint, .012); }
	for (double y : {-L / 2 + .05, L / 2 - .05}) { s.Box({-.625, y - .92, .22}, {-.605, y + .92, 2.25}, Glass, .004); for (double z : {.8, 1.5}) for (int i = 0; i < 9; i++) s.Box({-.606, y - .84 + i * .2, z}, {-.602, y - .76 + i * .2, z + .08}, White, .001); }
	for (double k : {1.0, -1.0}) { s.Box({-.55, k * (L - .10) - .012, .22}, {.30, k * (L - .10) + .012, 2.2}, k > 0 ? Glass : White, .004); s.Box({.28, k * (L - .10) - .03, .03}, {.34, k * (L - .10) + .03, 2.48}, Tint, .01); }
	/* A poster: hills, a sun and a road. */
	for (double k : {1.0, -1.0}) { const Placed p(s, s.at.Moved({-.125, -L + .10 + k * .012, 0}).Turned(k * Pi / 2)); s.Box({-.002, -.36, .38}, {.006, .36, 2.05}, Made(Surface::Plain, 0x9CD0DA, .5), .002); const V3 hill[] = {{0, -.36, .38}, {0, .36, .38}, {0, .36, .95}, {0, .12, 1.12}, {0, -.16, .98}, {0, -.36, 1.05}}; s.Plate(hill, .005, .009, Made(Surface::Plain, 0x6FA648, .6)); const V3 way[] = {{0, -.22, .38}, {0, .20, .38}, {0, .10, 1.02}, {0, .06, 1.02}}; s.Plate(way, .008, .012, Made(Surface::Plain, 0xF2E3BE, .6)); const Placed sun(s, FaceForward(s.at.Moved({.005, -.12, 1.55}))); s.Lathe({0, 0, 0}, {{.14, 0}, {.14, .005}, {0, .005}}, 20, Made(Surface::Plain, 0xF6B63C, .5)); }
	s.Beam({-.80, 0, 2.47}, {.78, 0, 2.68}, {0, 1, 0}, 2 * L + .3, .07, White, .03); s.Box({.72, -L - .16, 2.56}, {.82, L + .16, 2.76}, Tint, .02); s.Box({.0, -1.0, 2.50}, {.10, 1.0, 2.535}, Light, .006);
	s.Box({-.52, -1.2, .43}, {-.18, 1.5, .47}, Tint, .015); for (double y : {-.95, .15, 1.25}) s.Bar({-.35, y, .03}, {-.35, y, .44}, .03, .03, 10, Grey);
}
void StopBin(Shape &s) { s.Lathe({0, 0, 0}, {{.17, 0}, {.17, .05}, {.04, .07}, {.04, .28}, {.18, .32}, {.22, .86}, {.24, .88}, {.24, .93}, {.19, .93}, {.17, .70}, {0, .68}}, 18, Tint); s.Lathe({0, 0, .55}, {{.203, 0}, {.212, .01}, {.217, .07}, {.207, .08}}, 18, White); s.Blob({.05, .04, .72}, {.10, .08, .07}, 8, White); }

struct Look { bool skirt, hat, bag, cane, child; uint32_t legs, hair, hat_colour, bag_colour; };
void Standing(Shape &s, V3 at, double yaw, double size, const Look &l, const Paint &coat)
{
	const Placed p(s, s.at.Moved(at).Turned(yaw));
	const double k = size; const Paint skin = Made(Surface::Plain, 0xE8B48E, .8), legs = Made(Surface::Cloth, l.legs, .9), hair = Made(Surface::Plain, l.hair, .9);
	for (double q : {1.0, -1.0}) { s.Bar({0, q * .09 * k, .04 * k}, {0, q * .08 * k, .84 * k}, .065 * k, .085 * k, 12, l.skirt ? skin : legs); s.Blob({.045 * k, q * .09 * k, .045 * k}, {.13 * k, .062 * k, .05 * k}, 12, Made(Surface::Plain, 0x3A2A22, .6)); }
	if (l.skirt) s.Lathe({0, 0, .42 * k}, {{.24 * k, 0}, {.25 * k, .02 * k}, {.16 * k, .44 * k}, {.12 * k, .50 * k}}, 18, coat); else s.Lathe({0, 0, .66 * k}, {{.18 * k, 0}, {.19 * k, .02 * k}, {.17 * k, .25 * k}, {.1 * k, .30 * k}}, 16, coat);
	s.Blob({0, 0, 1.12 * k}, {.15 * k, .21 * k, .34 * k}, 18, coat);
	for (double q : {1.0, -1.0}) { const bool holds = q > 0 ? l.bag : l.cane; const V3 arm[] = {{0, q * .19 * k, 1.34 * k}, {.02 * k, q * .25 * k, 1.08 * k}, {holds ? .06 * k : .12 * k, q * .25 * k, .82 * k}}; s.Tube(arm, .055 * k, .042 * k, 10, coat); s.Blob({holds ? .06 * k : .13 * k, q * .25 * k, .78 * k}, {.045 * k, .04 * k, .05 * k}, 10, skin); }
	s.Bar({0, 0, 1.40 * k}, {0, 0, 1.52 * k}, .05 * k, .05 * k, 10, skin, false); s.Blob({.01 * k, 0, 1.62 * k}, {.115 * k, .11 * k, .14 * k}, 16, skin); s.Blob({-.025 * k, 0, 1.67 * k}, {.125 * k, .125 * k, .12 * k}, 16, hair);
	if (l.skirt) s.Blob({-.09 * k, 0, 1.55 * k}, {.08 * k, .12 * k, .13 * k}, 12, hair);
	if (l.hat) { const Paint h = Made(Surface::Cloth, l.hat_colour, .9); s.Lathe({-.01 * k, 0, 1.73 * k}, {{.21 * k, 0}, {.21 * k, .014 * k}, {.13 * k, .03 * k}, {.12 * k, .13 * k}, {.08 * k, .16 * k}, {0, .15 * k}}, 20, h); }
	if (l.bag) { s.Box({-.14 * k, .19 * k, .40 * k}, {.24 * k, .32 * k, .68 * k}, Made(Surface::Cloth, l.bag_colour, .8), .03 * k); const V3 grip[] = {{-.02 * k, .255 * k, .67 * k}, {.0, .255 * k, .75 * k}, {.10 * k, .255 * k, .75 * k}, {.12 * k, .255 * k, .67 * k}}; s.Tube(grip, .012 * k, .012 * k, 8, Black); }
	if (l.cane) s.Bar({.07 * k, -.25 * k, .0}, {.06 * k, -.25 * k, .80 * k}, .014 * k, .014 * k, 8, colour::Oak);
}
const Paint Coat = Made(Surface::Cloth, 0xFFFFFF, .9, true);
void Waiter(Shape &s, int which)
{
	const Look looks[] = {{false, true, true, false, false, 0x3C4450, 0x4A3322, 0x5A4636, 0x8A5A34}, {true, false, true, false, false, 0, 0x8A4A26, 0, 0xC8453A}, {false, false, false, true, false, 0x5A4A3A, 0xD8D2C6, 0, 0}, {true, true, false, false, true, 0, 0x2E2622, 0xE2B24A, 0}};
	Standing(s, {0, 0, 0}, 0, which == 1 ? .94 : which == 2 ? .97 : 1, looks[which], Coat);
	if (which == 3) { const Look child{false, false, false, false, false, 0x3E5F8A, 0x5A3A22, 0, 0}; Standing(s, {.05, -.42, 0}, .4, .62, child, Made(Surface::Cloth, 0xE0A02E, .9)); s.Blob({.12, -.62, .75}, {.10, .10, .10}, 14, Made(Surface::Plain, 0xD0452F, .4)); }
}
void LoadShed(Shape &s)
{
	/* A roof over shelves with parcels, open along x. 4 m wide and 1.5 m deep. */
	Random r(9966);
	constexpr double L = 2.0;
	s.Box({-.74, -L, -.25}, {.62, L, .10}, Limestone, .02);
	for (double k : {1.0, -1.0}) { for (double x : {-.64, .46}) s.Box({x - .06, k * (L - .12) - .06, .10}, {x + .06, k * (L - .12) + .06, x < 0 ? 2.75 : 2.45}, colour::Oak, .012); s.Beam({-.80, k * (L - .12), 2.80}, {.80, k * (L - .12), 2.40}, {0, 1, 0}, .10, .10, colour::Oak, .01); for (int i = 0; i < 6; i++) s.Box({-.56, k * (L - .12) - .02, .18 + i * .20}, {.38, k * (L - .12) + .02, .36 + i * .20}, Vary(Pine, r, .1), .008); }
	for (int i = 0; i < 12; i++) s.Box({-.70, -L + .20 + i * .30, .10}, {-.66, -L + .48 + i * .30, 2.6}, Vary(Pine, r, .1), .008);
	s.Beam({-.86, 0, 2.90}, {.88, 0, 2.47}, {0, 1, 0}, 2 * L + .3, .06, Tint, .015); for (int i = 0; i < 15; i++) s.Beam({-.87, -L - .05 + i * .293, 2.955}, {.89, -L - .05 + i * .293, 2.52}, {0, 1, 0}, .05, .05, Tint.Times(.85), .01);
	for (double z : {.75, 1.45}) s.Box({-.64, -L + .22, z}, {-.12, L - .22, z + .05}, Pine, .01);
	const uint32_t paper[] = {0xC99A63, 0xD9B27C, 0xB98452, 0xE4C79A};
	for (double z : {.10, .80, 1.50}) { double y = -L + .30; while (y < L - .75) { const double w = r.In(.28, .55), h = r.In(.22, .48), d = r.In(.30, .45); if (r.Chance(.82)) { const int c = r.Below(4); const V3 a{-.60, y, z}; s.Box(a, a + V3{d, w, h}, Made(Surface::Plain, paper[c], .85), .01); s.Box(a + V3{-.004, w * .5 - .015, -.0}, a + V3{d + .006, w * .5 + .015, h + .006}, Made(Surface::Cloth, 0x8A3B2C, .8), .002); } y += w + .06; } }
	Lantern(s, {.3, 0, 2.52}, .42);
}
void Scale(Shape &s)
{
	/* A plate on which goods are weighed, with a dial that looks along x. */
	s.Box({-.50, -.50, .0}, {.50, .50, .10}, Black, .02); s.Box({-.46, -.46, .09}, {.46, .46, .13}, Steel, .01); s.Box({-.50, -.10, .10}, {-.38, .10, 1.25}, Tint, .02);
	{ const Placed p(s, FaceForward(s.at.Moved({-.50, 0, 1.45}))); s.Lathe({0, 0, 0}, {{0, 0}, {.27, 0}, {.27, .12}, {.24, .14}, {.23, .10}, {0, .10}}, 28, Tint); s.Lathe({0, 0, .095}, {{.225, 0}, {.225, .012}, {0, .012}}, 28, White); } s.Beam({-.385, 0, 1.45}, {-.385, .10, 1.60}, {1, 0, 0}, .01, .02, Red, .002);
	for (int i = 0; i < 9; i++) { const double a = Pi * (-.2 + i * .175); s.Beam({-.387, .17 * std::cos(a), 1.45 + .17 * std::sin(a)}, {-.387, .205 * std::cos(a), 1.45 + .205 * std::sin(a)}, {1, 0, 0}, .008, .012, Black, .001); }
	s.Blob({.05, .08, .34}, {.26, .22, .24}, 14, Made(Surface::Cloth, 0xD9C08E, .95)); s.Blob({.05, .08, .60}, {.07, .06, .06}, 10, Made(Surface::Cloth, 0xD9C08E, .95));
}
void HandTruck(Shape &s)
{
	/* Stands on its wheels and its plate, with two boxes. Handles at the back. */
	for (double k : {1.0, -1.0}) { s.Bar({.0, k * .20, .06}, {-.22, k * .20, 1.30}, .02, .02, 8, Red); const V3 grip[] = {{-.21, k * .20, 1.27}, {-.25, k * .20, 1.36}, {-.36, k * .20, 1.38}}; s.Tube(grip, .022, .022, 8, Black); const Placed w(s, AlongY(s.at.Moved({-.10, k * .27, .13}))); s.Lathe({0, 0, -.03}, {{0, 0}, {.13, 0}, {.13, .06}, {0, .06}}, 16, Rubber); }
	for (double z : {.35, .75, 1.10}) s.Bar({-.177 * z, -.20, z}, {-.177 * z, .20, z}, .014, .014, 8, Red);
	s.Bar({-.10, -.27, .13}, {-.10, .27, .13}, .015, .015, 8, Black);
	s.Box({.0, -.22, .03}, {.36, .22, .05}, Steel, .004); s.Beam({.17, 0, .06}, {.10, 0, .46}, {0, 1, 0}, .42, .34, Made(Surface::Plain, 0xC99A63, .85), .01); s.Beam({.095, 0, .47}, {.045, 0, .76}, {0, 1, 0}, .36, .30, Made(Surface::Plain, 0xE4C79A, .85), .01);
}

/* ---- Yards with bays. ---- */

constexpr double ISLAND = 17;
void Island(Shape &s)
{
	/* Between two bays, along x, with round ends. The road is at x > 0. */
	constexpr double H = .85, L = ISLAND / 2;
	std::vector<V3> o; for (int i = 0; i <= 12; i++) { const double a = -Pi / 2 + Pi * i / 12; o.push_back({L - H + H * std::cos(a), H * std::sin(a), 0}); } for (int i = 0; i <= 12; i++) { const double a = Pi / 2 + Pi * i / 12; o.push_back({-L + H + H * std::cos(a), H * std::sin(a), 0}); }
	/* Plate works in y and z, so the frame lies on its back. */
	Frame f = s.at; const Frame g = f; f.x = g.z; f.y = g.x; f.z = g.y; const Placed p(s, f);
	std::vector<V3> edge, top; for (const V3 &q : o) { edge.push_back({0, q.x, q.y}); top.push_back({0, q.x - (q.x > L - H ? 1 : q.x < -L + H ? -1 : 0) * .14 * std::abs(q.x - (q.x > 0 ? L - H : -L + H)) / H, q.y * (H - .14) / H}); }
	s.Plate(edge, -.35, .14, Limestone); s.Plate(top, .135, .155, Floor);
	for (int i = 0; i < 14; i++) { const double y = -7.0 + i * 1.077; s.Box({.15, y - .01, -.70}, {.159, y + .01, .70}, Joint, .001); }
	for (double k : {1.0, -1.0}) s.Box({.15, -7.2, k * .60 - .05}, {.163, 7.2, k * .60 + .05}, Yellow, .002);
}
void BayRoof(Shape &s)
{
	/* Over an island: 12 m long and 2.2 m wide, and its middle is a gutter. */
	for (double x : {-4.2, 0.0, 4.2}) { s.Lathe({x, 0, .14}, {{.16, 0}, {.16, .30}, {.09, .36}, {.075, 2.55}, {.12, 2.62}, {.12, 2.70}, {.07, 2.74}, {.07, 3.10}}, 16, Tint); for (double k : {1.0, -1.0}) for (double q : {1.0, -1.0}) { const V3 bow[] = {{x, k * .06, 2.55}, {x + q * .3, k * .42, 2.98}, {x + q * .5, k * .85, 3.20}}; s.Tube(bow, .028, .028, 8, Tint); } }
	for (double k : {1.0, -1.0}) { s.Beam({0, 0, 3.12}, {0, k * 1.05, 3.38}, {1, 0, 0}, 12, .07, White, .015); s.Box({-6.05, k * 1.05 - .05, 3.25}, {6.05, k * 1.05 + .05, 3.52}, Tint, .02); for (int i = 0; i < 30; i++) s.Box({-5.95 + i * .40, k * 1.05 - .045, 3.14}, {-5.60 + i * .40, k * 1.05 + .045, 3.27}, i % 2 ? Tint : White, .02); }
	s.Bar({-6, 0, 3.15}, {6, 0, 3.15}, .09, .09, 12, Grey);
	for (double x : {-2.1, 2.1}) { s.Box({x - .55, -.09, 2.92}, {x + .55, .09, 3.0}, White, .015); s.Box({x - .50, -.07, 2.895}, {x + .50, .07, 2.93}, Light, .006); }
}
void BayBench(Shape &s)
{
	/* Two benches back to back along x, on an island. */
	for (double k : {1.0, -1.0}) { for (int i = 0; i < 4; i++) s.Box({-1.1, k * (.10 + i * .09) - .035, .44}, {1.1, k * (.10 + i * .09) + .035, .475}, Pine, .008); s.Beam({0, k * .05, .55}, {0, k * .02, .92}, {1, 0, 0}, 2.2, .03, Pine, .008); }
	for (double x : {-.95, .95}) { s.Box({x - .03, -.40, .38}, {x + .03, .40, .44}, Black, .008); for (double k : {1.0, -1.0}) s.Box({x - .03, k * .34 - .03, 0}, {x + .03, k * .34 + .03, .38}, Black, .008); s.Box({x - .025, -.025, .44}, {x + .025, .025, .95}, Black, .006); }
}
void YardHouse(Shape &s)
{
	/* 11 m along y and 7 m deep. x = 0 is its front. */
	Random r(9967);
	constexpr double L = 5.5, D = 7, W = 3.9, R = 6.6;
	s.Box({-D, -L, -.3}, {0, L, W}, Cream, .01); s.Box({-D - .07, -L - .07, -.3}, {.07, L + .07, .50}, TintBrick, .015); s.Box({-D - .10, -L - .10, .50}, {.10, L + .10, .60}, Limestone, .02);
	for (double k : {1.0, -1.0}) for (double x : {0.0, -D}) s.Box({x - .24 + (x < 0 ? .13 : 0), k * L - .24 + k * -.10, .60}, {x + .11 + (x < 0 ? .13 : 0), k * L + .24 + k * -.10, W}, TintBrick, .015);
	for (int side = 0; side < 2; side++) { const Placed p(s, side ? s.at.Moved({-D, 0, 0}).Turned(Pi) : s.at); for (double y : {-3.7, 0.0, 3.7}) { if (y == 0 && side == 0) { s.Box({-.05, -1.05, .02}, {.08, 1.05, 2.9}, White, .02); for (double k : {1.0, -1.0}) { s.Box({.05, k * .5 - .44, .10}, {.12, k * .5 + .44, 2.25}, Teal, .012); s.Box({.11, k * .5 - .30, .95}, {.13, k * .5 + .30, 2.10}, Glass, .006); s.Bar({.17, k * .13, .95}, {.17, k * .13, 1.3}, .02, .02, 8, Brass); } s.Box({.06, -.94, 2.34}, {.10, .94, 2.80}, Glass, .006); } else { Pane(s, {0, y, 1.0}, 2.1, 1.95, 3, 2); if (side == 0) WindowBox(s, {.08, y, .62}, 2.0, r); else Sill(s, {0, y, 1.0}, 2.1); } } }
	for (double k : {1.0, -1.0}) { const Placed p(s, s.at.Moved({-D / 2, k * L, 0}).Turned(k * Pi / 2)); const V3 o[] = {{0, -D / 2, W}, {0, D / 2, W}, {0, 0, R - .1}}; s.Plate(o, -.3, 0, Cream); for (double y : {-1.7, 1.7}) { Pane(s, {0, y, 1.0}, 1.5, 1.95, 2, 2); Sill(s, {0, y, 1.0}, 1.5); } const Placed q(s, FaceForward(s.at.Moved({0, 0, 4.95}))); s.Lathe({0, 0, 0}, {{.50, 0}, {.50, .08}, {.38, .08}, {.38, .04}}, 24, White); s.Lathe({0, 0, .01}, {{.39, 0}, {.39, .03}, {0, .03}}, 24, Glass); }
	const double low = W - .12, out = .55; for (double k : {1.0, -1.0}) s.Beam({-D / 2 + k * (D / 2 + out - .05), 0, low - .06}, {-D / 2, 0, R - .06}, {0, 1, 0}, 2 * L + .7, .07, Pine, .01);
	TilePlane(s, {out, -L - .4, low}, {out, L + .4, low}, {-D / 2, L + .4, R}, {-D / 2, -L - .4, R}, Cover::Pantile, r); TilePlane(s, {-D - out, L + .4, low}, {-D - out, -L - .4, low}, {-D / 2, -L - .4, R}, {-D / 2, L + .4, R}, Cover::Pantile, r); RidgeTiles(s, {-D / 2, -L - .4, R + .04}, {-D / 2, L + .4, R + .04}, Cover::Pantile, r);
	/* A little tower with a clock on each side. */
	const V3 m{-D / 2, 0, 0}; s.Box(m + V3{-.95, -.95, R - 1.0}, m + V3{.95, .95, R + 1.7}, Cream, .02); s.Box(m + V3{-1.05, -1.05, R + 1.65}, m + V3{1.05, 1.05, R + 1.8}, White, .02);
	for (int i = 0; i < 4; i++) { const Placed p(s, s.at.Moved(m).Turned(i * Pi / 2)); Clock(s, {.96, 0, R + .85}, .46); const double t = R + 1.8; TilePlane(s, {1.25, -1.25, t}, {1.25, 1.25, t}, {.02, .02, t + 1.35}, {.02, -.02, t + 1.35}, Cover::Slate, r); }
	s.Lathe(m + V3{0, 0, R + 3.1}, {{.10, 0}, {.12, .10}, {.03, .22}, {.03, .8}, {.08, .86}, {0, .95}}, 12, Brass);
	/* Roof over the door. */
	s.Beam({.05, 0, 3.32}, {1.9, 0, 3.02}, {0, 1, 0}, 4.4, .08, Teal, .02); for (double y : {-2.0, 2.0}) { s.Bar({1.7, y, 0}, {1.7, y, 3.02}, .055, .045, 12, Teal); const V3 bow[] = {{1.7, y, 2.4}, {1.45, y, 2.85}, {.95, y, 3.12}}; s.Tube(bow, .025, .025, 8, Teal); }
	s.Box({0, -2.3, -.3}, {2.1, 2.3, .06}, Limestone, .02); for (double y : {-1.55, 1.55}) Lantern(s, {.55, y, 3.18}, .42);
}
void YardStore(Shape &s)
{
	/* 14 m along y and 8 m deep, with a platform for goods at its front, up to x = 1.6. */
	Random r(9968);
	constexpr double L = 7, D = 8, W = 5.0, R = 7.4;
	s.Box({-D, -L, -.3}, {0, L, W}, TintBrick, .01); s.Box({-D - .07, -L - .07, -.3}, {.0, L + .07, .55}, Limestone, .015);
	s.Box({0, -L, -.3}, {1.6, L, .95}, Made(Surface::Stone, 0xCFC4B2, .9), .02); s.Box({1.48, -L - .02, .78}, {1.68, L + .02, .98}, Yellow, .02); for (int i = 0; i < 6; i++) { const double y = -5.75 + i * 2.3; s.Box({1.6, y - .14, .20}, {1.76, y + .14, .74}, Rubber, .03); }
	for (double y : {-4.4, 0.0, 4.4}) { s.Box({-.05, y - 1.55, .95}, {.09, y + 1.55, 4.15}, White, .02); for (int i = 0; i < 12; i++) s.Box({.05, y - 1.42, 1.0 + i * .25}, {.12, y + 1.42, 1.235 + i * .25}, Teal, .015); s.Box({.11, y - .35, 1.12}, {.15, y + .35, 1.18}, Black, .008); Lantern(s, {.40, y + 1.95, 4.0}, .34); s.Bar({.0, y + 1.95, 3.92}, {.42, y + 1.95, 4.02}, .018, .018, 8, Black); }
	for (double y : {-2.2, 2.2}) s.Box({-.05, y - .30, .95}, {.10, y + .30, W}, TintBrick.Times(.93), .02);
	{ const Placed p(s, s.at.Moved({-D, 0, 0}).Turned(Pi)); for (double y : {-4.6, 0.0, 4.6}) { Pane(s, {0, y, 2.4}, 2.2, 1.6, 3, 2); Sill(s, {0, y, 2.4}, 2.2); } }
	for (double k : {1.0, -1.0}) { const Placed p(s, s.at.Moved({-D / 2, k * L, 0}).Turned(k * Pi / 2)); const V3 o[] = {{0, -D / 2, W}, {0, D / 2, W}, {0, 0, R - .1}}; s.Plate(o, -.3, 0, TintBrick); for (double y : {-2.0, 2.0}) { Pane(s, {0, y, 2.2}, 1.6, 1.8, 2, 2); Sill(s, {0, y, 2.2}, 1.6); } Pane(s, {0, 0, 5.3}, 1.1, .9, 1, 1); }
	const double low = W - .06, out = .5; for (double k : {1.0, -1.0}) s.Beam({-D / 2 + k * (D / 2 + out - .05), 0, low - .06}, {-D / 2, 0, R - .06}, {0, 1, 0}, 2 * L + .7, .07, Pine, .01);
	TilePlane(s, {out, -L - .4, low}, {out, L + .4, low}, {-D / 2, L + .4, R}, {-D / 2, -L - .4, R}, Cover::Slate, r); TilePlane(s, {-D - out, L + .4, low}, {-D - out, -L - .4, low}, {-D / 2, -L - .4, R}, {-D / 2, L + .4, R}, Cover::Slate, r); RidgeTiles(s, {-D / 2, -L - .4, R + .04}, {-D / 2, L + .4, R + .04}, Cover::Slate, r);
	/* Roof over the platform, that hangs from rods. */
	s.Beam({.02, 0, 4.62}, {2.1, 0, 4.36}, {0, 1, 0}, 2 * L, .08, Teal, .02); s.Box({2.05, -L, 4.22}, {2.15, L, 4.46}, White, .02); for (double y : {-6.4, -2.2, 2.2, 6.4}) s.Bar({.10, y, 5.0 - .12}, {2.0, y, 4.42}, .018, .018, 8, Black);
	for (int i = 0; i < 3; i++) s.Box({1.15 + i * .3 - 1.15 + .2, -L - .32 * (3 - i), -.3}, {1.4, -L - .32 * (2 - i), .30 * (i + 1) - .02}, Limestone, .02);
}

/* ---- Traffic lights. x looks at who waits. ---- */

/** Traffic lights: 0 as from 1960, 1 of cast iron before that, 2 slim ones since 2005, and 3 of candy. Lenses and heads keep their places. */
struct LightLook { Paint post, box, board; };
const LightLook &LookOf(int kind)
{
	static const LightLook ALL[] = {{Teal, Teal, White}, {Black, Black, Black}, {Made(Surface::Metal, 0x5A6268, .4), Dark, Dark}, {White, ToyPaint(3), White}};
	return ALL[kind];
}
void LightPole(Shape &s, int kind = 0)
{
	const Paint &post = LookOf(kind).post;
	if (kind == 1) {
		/* Bands of white and black, on a foot with a ledge. */
		s.Lathe({0, 0, -.3}, {{.20, 0}, {.20, .42}, {.17, .48}, {.17, .86}, {.12, .94}, {.085, 1.0}, {.08, 3.75}, {.13, 3.80}, {.13, 3.85}, {.06, 3.92}, {.09, 4.02}, {.06, 4.12}, {0, 4.15}}, 18, post);
		for (int i = 0; i < 4; i++) s.Lathe({0, 0, .92 + i * .44}, {{.083, 0}, {.094, .01}, {.094, .21}, {.083, .22}}, 18, White);
		return;
	}
	if (kind == 2) {
		s.Lathe({0, 0, -.3}, {{.12, 0}, {.12, .34}, {.07, .36}, {.055, 3.86}, {.05, 3.88}, {0, 3.88}}, 18, post);
		s.Box({.05, -.06, .92}, {.13, .06, 1.30}, Dark, .02); s.Box({.128, -.035, .98}, {.134, .035, 1.05}, Made(Surface::Lamp, 0xFFC45A, .4), .002); s.Box({.128, -.04, 1.12}, {.133, .04, 1.26}, Yellow, .002);
		return;
	}
	if (kind == 3) {
		s.Lathe({0, 0, -.3}, {{.22, 0}, {.22, .34}, {.18, .42}, {.10, .46}, {0, .47}}, 22, ToyPaint(1)); s.Bar({0, 0, .1}, {0, 0, 3.6}, .075, .075, 18, post);
		std::vector<V3> line; for (int i = 0; i <= 110; i++) { const double a = i * .36; line.push_back({.054 * std::cos(a), .054 * std::sin(a), .22 + i * .0305}); } s.Tube(line, .042, .042, 7, ToyPaint(0)); s.Blob({0, 0, 3.72}, {.17, .17, .17}, 20, ToyPaint(2));
		return;
	}
	s.Lathe({0, 0, -.3}, {{.16, 0}, {.16, .40}, {.12, .46}, {.075, .56}, {.06, 3.05}, {.06, 3.75}, {.09, 3.78}, {.07, 3.88}, {0, 3.93}}, 16, post);
	for (double z : {.75, 1.35}) s.Lathe({0, 0, z}, {{.066, -.03}, {.085, -.03}, {.085, .03}, {.066, .03}}, 16, post);
	/* A button for people who want to cross. */
	s.Box({.055, -.07, .98}, {.13, .07, 1.22}, Yellow, .015); { const Placed p(s, FaceForward(s.at.Moved({.128, 0, 1.06}))); s.Lathe({0, 0, 0}, {{.032, 0}, {.032, .014}, {.02, .022}, {0, .022}}, 14, Red); } s.Box({.128, -.05, 1.12}, {.135, .05, 1.20}, White, .002);
}
void LightArm(Shape &s, int kind = 0)
{
	const Paint &post = LookOf(kind).post;
	/* From the pole over the road, 4.6 m to -y. */
	const V3 bow[] = {{0, 0, 3.3}, {0, -.12, 4.3}, {0, -.55, 5.15}, {0, -1.4, 5.55}, {0, -2.6, 5.68}, {0, -4.7, 5.72}}; s.Tube(bow, .06, .045, 12, post);
	s.Bar({0, 0, 3.4}, {0, 0, 5.9}, .055, .045, 14, post); s.Blob({0, 0, 5.95}, {.075, .075, .075}, 14, kind == 3 ? ToyPaint(2) : post); s.Bar({0, 0, 5.85}, {0, -3.0, 5.72}, .012, .012, 6, Black);
	for (double z : {5.40, 5.68}) s.Box({-.03, -4.66, z}, {.09, -4.54, z + .05}, Black, .008);
}
void LightHead(Shape &s, int kind = 0)
{
	const LightLook &look = LookOf(kind);
	/* Three chambers, .9 m high from z = 0. Lenses go at z = .15, .45 and .75, x = .20. */
	s.Box({-.02, -.20, -.04}, {.16, .20, .94}, look.box, kind == 2 ? .02 : .04);
	if (kind == 1) s.Lathe({.07, 0, .94}, {{.17, 0}, {.17, .03}, {.10, .10}, {.03, .13}, {.03, .20}, {0, .21}}, 18, Black); // A cap, and no board behind it.
	else if (kind == 3) { s.Blob({.05, 0, 1.04}, {.12, .20, .14}, 16, ToyPaint(2)); for (double k : {-1.0, 1.0}) for (int i = 0; i < 4; i++) s.Blob({.06, k * .22, .05 + i * .27}, {.07, .07, .12}, 12, i % 2 ? White : ToyPaint(1)); }
	else { s.Box({.02, -.30, -.12}, {.04, .30, 1.02}, Black, .008); s.Box({.018, -.32, -.14}, {.036, .32, 1.04}, look.board, .008); }
	for (int i = 0; i < 3; i++) {
		const Placed p(s, s.at.Moved({.16, 0, .15 + i * .30}));
		{ const Placed c(s, FaceForward(s.at)); s.Lathe({0, 0, -.01}, {{.135, 0}, {.135, .03}, {.115, .03}, {.115, .012}}, 24, Black); s.Lathe({0, 0, -.005}, {{.116, 0}, {.116, .01}, {0, .01}}, 24, Dark); }
		/* A hood above it. */
		for (int k = 0; k < 10; k++) { const double a = Pi * (-.08 + k * .116), b = Pi * (-.08 + (k + 1) * .116), da = .24 - .10 * std::abs(std::cos(a)), db = .24 - .10 * std::abs(std::cos(b)); for (double r : {.128, .136}) { const V3 q0{0, r * std::cos(a), r * std::sin(a)}, q1{0, r * std::cos(b), r * std::sin(b)}; const double w = r > .13 ? 1 : -1; const V3 n0 = V3{0, std::cos(a), std::sin(a)} * w, n1 = V3{0, std::cos(b), std::sin(b)} * w; Facing(s, q0, q1, q1 + V3{db, 0, 0}, q0 + V3{da, 0, 0}, n0, n1, n1, n0, Black); } }
	}
	for (double z : {.15, .75}) s.Box({-.10, -.025, z - .025}, {-.015, .025, z + .025}, Black, .006);
}
void RoadLens(Shape &s) { const Placed p(s, FaceForward(s.at)); s.Lathe({0, 0, 0}, {{.112, 0}, {.10, .018}, {.06, .034}, {0, .04}}, 24, Made(Surface::Lamp, 0xFFFFFF, .25, true)); }

/* ---- Wires for trams. ---- */

void TramPost(Shape &s)
{
	/* y points to the road. */
	s.Lathe({0, 0, -.4}, {{.19, 0}, {.19, .75}, {.15, .82}, {.15, 1.15}, {.10, 1.28}, {.085, 1.4}, {.06, 6.9}, {.10, 6.95}, {.10, 7.05}, {.05, 7.10}, {.07, 7.25}, {0, 7.38}}, 18, Tint);
	for (double z : {2.4, 4.6}) s.Lathe({0, 0, z}, {{.075, -.03}, {.10, -.02}, {.10, .02}, {.075, .03}}, 18, Tint);
	s.Lathe({0, 0, 6.35}, {{.066, -.05}, {.088, -.05}, {.088, .05}, {.066, .05}}, 18, Black); s.Bar({0, .06, 6.35}, {0, .20, 6.345}, .018, .018, 8, Black);
}
void TramSpan(Shape &s)
{
	/* From post to post, 1 m along y and stretched. Its ends are at 6.35, and its middle at 5.62. */
	constexpr int N = 12; auto z = [](double y) { return 5.62 + .73 * 4 * y * y; };
	for (int i = 0; i < N; i++) { const double a = -.5 + static_cast<double>(i) / N, b = a + 1.0 / N; s.Bar({0, a, z(a)}, {0, b, z(b)}, .012, .012, 6, Black, false); }
}
void TramHold(Shape &s)
{
	/* Holds the wire at z = 0. It is 1 m high, and squeezed to what it needs. */
	s.Bar({0, 0, .03}, {0, 0, 1}, .014, .014, 8, Black); s.Lathe({0, 0, .35}, {{.02, 0}, {.05, .06}, {.05, .16}, {.02, .22}}, 14, Made(Surface::Plain, 0x9A4A32, .3)); s.Box({-.09, -.016, .0}, {.09, .016, .05}, Brass, .005);
}
void TramWire(Shape &s) { s.Bar({0, 0, 0}, {1, 0, 0}, .013, .013, 6, Made(Surface::Metal, 0x7A5A45, .45), false); s.Bar({0, 0, .03}, {1, 0, .03}, .004, .004, 6, Made(Surface::Metal, 0x7A5A45, .45), false); }

} // namespace

void MakeRoadside(Shape &s, int index)
{
	switch (index) {
		case piece::ROAD_DEPOT_HALL: Hall(s); break;
		case piece::ROAD_DEPOT_FRONT: BusFront(s); break;
		case piece::TRAM_DEPOT_FRONT: TramFront(s); break;
		case piece::ROAD_HALL_WOOD: case piece::ROAD_HALL_LOG: case piece::ROAD_HALL_CLAY: case piece::ROAD_HALL_STEEL: case piece::ROAD_HALL_TOY: HallOf(s, static_cast<Coating>(index - piece::ROAD_HALL_WOOD)); break;
		case piece::ROAD_ROOF_SHINGLE: case piece::ROAD_ROOF_THATCH: case piece::ROAD_ROOF_ARCH: HallRoof(s, index - piece::ROAD_ROOF_SHINGLE); break;
		case piece::ROAD_FRONT_WOOD: case piece::ROAD_FRONT_LOG: case piece::ROAD_FRONT_CLAY: case piece::ROAD_FRONT_STEEL: case piece::ROAD_FRONT_TOY: FrontOf(s, static_cast<Coating>(index - piece::ROAD_FRONT_WOOD)); break;
		case piece::ROAD_DEPOT_LEAF: DepotLeaf(s); break;
		case piece::ROAD_DEPOT_GROUND: DepotGround(s, false); break;
		case piece::TRAM_DEPOT_GROUND: DepotGround(s, true); break;
		case piece::FUEL_PUMP: FuelPump(s); break;
		case piece::GUARD_POST: GuardPost(s); break;
		case piece::TYRE_STACK: TyreStack(s); break;
		case piece::DISC_BUS: case piece::DISC_TRUCK: case piece::DISC_TRAM: Disc(s); Picture(s, static_cast<StopFor>(index - piece::DISC_BUS)); break;
		case piece::STOP_POLE: StopPole(s); break;
		case piece::STOP_SHELTER: Shelter(s); break;
		case piece::STOP_SHELTER_GLASS: ShelterGlass(s); break;
		case piece::STOP_BIN: StopBin(s); break;
		case piece::WAITER_A: case piece::WAITER_B: case piece::WAITER_C: case piece::WAITER_D: Waiter(s, index - piece::WAITER_A); break;
		case piece::LOAD_SHED: LoadShed(s); break;
		case piece::LOAD_SCALE: Scale(s); break;
		case piece::HAND_TRUCK: HandTruck(s); break;
		case piece::ROAD_LIGHT_POLE_OLD: case piece::ROAD_LIGHT_POLE_SLIM: case piece::ROAD_LIGHT_POLE_TOY: LightPole(s, (index - piece::ROAD_LIGHT_POLE_OLD) / 3 + 1); break;
		case piece::ROAD_LIGHT_ARM_OLD: case piece::ROAD_LIGHT_ARM_SLIM: case piece::ROAD_LIGHT_ARM_TOY: LightArm(s, (index - piece::ROAD_LIGHT_ARM_OLD) / 3 + 1); break;
		case piece::ROAD_LIGHT_HEAD_OLD: case piece::ROAD_LIGHT_HEAD_SLIM: case piece::ROAD_LIGHT_HEAD_TOY: LightHead(s, (index - piece::ROAD_LIGHT_HEAD_OLD) / 3 + 1); break;
		case piece::ROAD_LIGHT_POLE: LightPole(s); break;
		case piece::ROAD_LIGHT_ARM: LightArm(s); break;
		case piece::ROAD_LIGHT_HEAD: LightHead(s); break;
		case piece::ROAD_LENS: RoadLens(s); break;
		case piece::TRAM_POST: TramPost(s); break;
		case piece::TRAM_SPAN: TramSpan(s); break;
		case piece::TRAM_HOLD: TramHold(s); break;
		case piece::TRAM_LINE: TramWire(s); break;
		case piece::BAY_ISLAND: Island(s); break;
		case piece::BAY_ROOF: BayRoof(s); break;
		case piece::BAY_BENCH: BayBench(s); break;
		case piece::YARD_HOUSE: YardHouse(s); break;
		case piece::YARD_STORE: YardStore(s); break;
		default: break;
	}
}

} // namespace rv::art
