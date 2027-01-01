// Riverfold: horses, donkeys, oxen and the carts they pull, for the streets of towns until 1940. See PoseCart in road.h.
#include "kit.h"

namespace rv::art {

using namespace colour;

namespace {

const Paint Coat = Made(Surface::Cloth, 0xFFFFFF, .8, true), Mane = Made(Surface::Cloth, 0x2C231F, .9), Leather = Made(Surface::Cloth, 0x35261D, .55), Hoof = Made(Surface::Plain, 0x2A2522, .6), Eye = Made(Surface::Glass, 0x120D0B, .1);
const Paint Body = Made(Surface::Wood, 0xFFFFFF, .5, true), Boards = Made(Surface::Wood, 0xA98660, .85), Canvas = Made(Surface::Cloth, 0xEFE6D2, .9), Rope = Made(Surface::Cloth, 0xC9AE7C, .95), Linen = Made(Surface::Cloth, 0xF1EADB, .9);

/** A strap around something, in the plane across x. */
void Strap(Shape &s, V3 middle, double wide, double high, double thick, const Paint &p, double lean = 0)
{
	std::vector<V3> ring;
	for (int i = 0; i <= 24; i++) { const double a = 2 * Pi * i / 24; ring.push_back(middle + V3{lean * std::sin(a), wide * std::cos(a), high * std::sin(a)}); }
	s.Tube(ring, thick, thick, 6, p);
}

/** On the ground below its middle, looking along x, 1.5 m high at the withers, without neck and legs. */
void Horse(Shape &s)
{
	Loft(s, {{-.87, 1.22, .05, .08, .10}, {-.82, 1.20, .16, .19, .22}, {-.66, 1.18, .255, .29, .31}, {-.40, 1.16, .285, .28, .34}, {0, 1.12, .285, .275, .36}, {.30, 1.12, .275, .32, .36}, {.52, 1.15, .235, .34, .34}, {.70, 1.19, .165, .27, .27}, {.80, 1.23, .08, .13, .14}}, 40, [](V3 p) { return Coat.Times(p.z < .86 ? .82 : 1); });
	for (int i = 0; i < 9; i++) { // Its tail.
		const double k = (i - 4) * .016, l = .58 + .03 * ((i * 5) % 7);
		const V3 hair[] = {{-.82, k * .4, 1.33}, {-.93, k, 1.26}, {-.98, k * 1.3, 1.05}, {-.97, k * 1.5, 1.28 - l}};
		s.Tube(hair, .026, .016, 6, Mane.Times(.9 + .05 * (i % 4)));
	}
	/* Harness: a pad behind the withers, a strap under the belly and one around the back, and the collar. */
	Strap(s, {.22, 0, 1.13}, .292, .335, .018, Leather);
	s.Blob({.22, 0, 1.44}, {.10, .20, .055}, 14, Leather);
	for (const double k : {-1.0, 1.0}) {
		s.Tube(std::vector<V3>{{.22, k * .295, 1.06}, {-.30, k * .30, 1.03}, {-.70, k * .265, 1.02}, {-.86, k * .15, 1.04}, {-.90, 0, 1.05}}, .017, .017, 6, Leather);
		{ std::vector<V3> over; for (int i = 0; i <= 8; i++) { const double a = -.45 + i * (Pi / 2 + .45) / 8; over.push_back({-.50, k * .283 * std::cos(a), 1.17 + .296 * std::sin(a)}); } s.Tube(over, .013, .013, 6, Leather); }
		s.Blob({.22, k * .09, 1.50}, {.022, .022, .03}, 8, Brass);
	}
	Strap(s, {.64, 0, 1.20}, .215, .33, .052, Leather.Times(1.25), -.10);
	Strap(s, {.655, 0, 1.20}, .222, .35, .016, Brass, -.10);
}

/** Neck and head, from the base of the neck, which is its origin. The horse is at -x. */
void HorseHead(Shape &s, bool donkey)
{
	const Paint pale = donkey ? Made(Surface::Cloth, 0xE9E0D2, .85) : Coat;
	{
		const Placed up(s, s.at.Tipped(-.93));
		Loft(s, {{-.28, -.02, .11, .16, .18}, {-.14, -.01, .185, .27, .30}, {.10, 0, .165, .235, .26}, {.34, 0, .125, .185, .20}, {.56, 0, .100, .150, .155}, {.70, 0, .080, .11, .12}, {.76, 0, .03, .05, .05}}, 26, [](V3) { return Coat; });
		/* The mane falls to one side. */
		for (int i = 0; i < 34; i++) { const double x = -.05 + i * .0235, k = (i * 7 % 5 - 2) * .008, l = donkey ? .05 : .15 + .02 * (i * 3 % 4), top = .262 - (x + .1) * .17; if (donkey) s.Bar({x, k, top - .04}, {x - .015, k, top + .03}, .016, .007, 5, Mane.Times(.85 + .07 * (i % 4))); else s.Tube(std::vector<V3>{{x, k - .01, top - .012}, {x - .01, k + .055, top - .025}, {x - .03, k + .125, top - .03 - l}}, .018, .008, 5, Mane.Times(.85 + .07 * (i % 4))); }
	}
	const Placed head(s, s.at.Moved({.43, 0, .585}).Tipped(.86));
	Loft(s, {{-.15, .02, .05, .06, .06}, {-.10, .02, .090, .10, .11}, {.02, .01, .102, .105, .145}, {.15, 0, .093, .095, .135}, {.30, -.01, .066, .075, .085}, {.44, -.015, .060, .060, .068}, {.53, -.02, .058, .054, .060}, {.575, -.02, .035, .035, .035}}, 26, [&](V3 p) { return p.x > .40 ? (donkey ? pale : Coat.Times(.55)) : !donkey && p.z > .05 && std::abs(p.y) < .022 && p.x > .02 ? Linen : Coat; });
	for (const double k : {-1.0, 1.0}) {
		const double ear = donkey ? .24 : .125;
		const Placed on(s, s.at.Moved({-.09, k * .060, .10}).Tipped(-.55).Rolled(-k * (donkey ? .38 : .20)));
		s.Blob({0, 0, ear * .5}, {.026, .036, ear * .58}, 12, Coat); s.Blob({.014, 0, ear * .5}, {.016, .022, ear * .46}, 10, Made(Surface::Plain, 0xB99A8C, .85));
	}
	for (const double k : {-1.0, 1.0}) {
		s.Blob({.075, k * .092, .045}, {.024, .014, .022}, 10, Eye);
		s.Blob({.545, k * .038, .005}, {.016, .010, .012}, 7, Hoof);
		s.Box({.005, k * .108 - .006, -.005}, {.085, k * .108 + .006, .095}, Leather, .005); // Blinkers, a little behind the eye.
		s.Tube(std::vector<V3>{{-.08, k * .095, .09}, {.16, k * .100, -.02}, {.40, k * .068, -.045}}, .009, .009, 5, Leather);
		s.Blob({.40, k * .070, -.045}, {.022, .008, .022}, 9, Brass);
		/* Reins to the pad on its back. */
		const Placed level(s, s.at);
		s.Tube(std::vector<V3>{{.40, k * .070, -.045}, {.22, k * .17, -.40}, {-.10, k * .19, -.72}}, .007, .007, 5, Leather);
	}
	Strap(s, {.30, 0, -.012}, .072, .085, .009, Leather); Strap(s, {-.02, 0, .0}, .106, .125, .009, Leather);
	if (!donkey) for (int i = 0; i < 5; i++) s.Tube(std::vector<V3>{{-.09, (i - 2) * .016, .12}, {.0, (i - 2) * .018, .135}, {.09, (i - 2) * .014, .105}}, .014, .006, 5, Mane);
}

/** An ox with a hump, as a horse: 1.4 m high, without head and legs. */
void Ox(Shape &s)
{
	Loft(s, {{-1.02, 1.10, .06, .10, .12}, {-.96, 1.09, .20, .22, .24}, {-.74, 1.07, .30, .29, .32}, {-.35, 1.04, .34, .28, .37}, {.10, 1.04, .35, .29, .40}, {.45, 1.07, .31, .33, .38}, {.70, 1.10, .24, .32, .34}, {.90, 1.12, .15, .22, .26}, {.98, 1.13, .07, .10, .12}}, 40, [](V3 p) { return Coat.Times(p.z < .78 ? 1.1 : 1); });
	s.Blob({.52, 0, 1.44}, {.22, .12, .13}, 16, Coat.Times(.92));
	s.Tube(std::vector<V3>{{-.98, 0, 1.24}, {-1.07, 0, 1.12}, {-1.08, 0, .85}, {-1.06, 0, .58}}, .032, .016, 8, Coat); s.Blob({-1.06, 0, .50}, {.04, .04, .11}, 9, Mane);
	/* The yoke lies before the hump. */
	s.Beam({.80, -.46, 1.45}, {.80, .46, 1.45}, {1, 0, 0}, .11, .12, Oak, .03);
	for (const double k : {-1.0, 1.0}) s.Tube(std::vector<V3>{{.80, k * .24, 1.44}, {.82, k * .25, 1.10}, {.84, 0, .82}}, .018, .018, 7, Rope);
}
void OxHead(Shape &s)
{
	Loft(s, {{-.22, -.06, .13, .20, .26}, {-.02, -.01, .145, .18, .24}, {.18, .06, .125, .14, .17}, {.32, .10, .125, .115, .13}, {.46, .05, .115, .10, .115}, {.60, -.05, .085, .08, .09}, {.72, -.12, .088, .07, .08}, {.79, -.14, .05, .04, .045}}, 26, [](V3 p) { return p.x > .68 ? Coat.Times(.45) : Coat; });
	for (const double k : {-1.0, 1.0}) {
		const V3 horn[] = {{.28, k * .09, .19}, {.25, k * .22, .24}, {.20, k * .31, .36}, {.20, k * .31, .52}};
		s.Tube(horn, .036, .010, 10, Made(Surface::Plain, 0x6B5F52, .5));
		s.Blob({.25, k * .20, .11}, {.04, .11, .045}, 10, Coat.Times(.9)); s.Blob({.42, k * .112, .09}, {.024, .016, .024}, 8, Eye); s.Blob({.78, k * .038, -.12}, {.014, .014, .012}, 6, Hoof);
	}
	s.Tube(std::vector<V3>{{.10, 0, -.20}, {-.05, 0, -.34}, {-.20, 0, -.36}}, .05, .07, 8, Coat.Times(.95)); // Loose skin below its throat.
	Strap(s, {.66, 0, -.09}, .095, .092, .010, Rope);
}

/* Bones hang down from their joint, as those of a deer: PoseCart bends them. */
void Bone(Shape &s, std::initializer_list<Shape::Ring> rings, double deep)
{
	/* Deeper than wide. */
	std::vector<LoftCut> cut;
	for (const auto &[r, z] : rings) cut.push_back({z, 0, r, r * deep, r * deep});
	const Placed p(s, Frame{s.at.o, s.at.z, s.at.y, s.at.x * -1.0});
	Loft(s, cut, 18, [](V3) { return Coat; });
}
void Shin(Shape &s)
{
	Bone(s, {{.016, -.46}, {.042, -.44}, {.050, -.40}, {.042, -.35}, {.038, -.22}, {.044, -.07}, {.060, 0}, {.040, .045}, {.014, .06}}, 1.15);
	for (int i = 0; i < 14; i++) { const double a = 2 * Pi * i / 14; s.Bar({.036 * std::cos(a), .034 * std::sin(a), -.38}, {-.015 + .062 * std::cos(a), .054 * std::sin(a), -.475}, .012, .005, 5, Coat.Times(.9)); } // Long hair above the hoof.
	s.Lathe({.012, 0, -.52}, {{0, 0}, {.070, 0}, {.060, .035}, {.045, .075}, {0, .075}}, 14, Hoof);
}

/* What the animals of a pack wear, who have no harness of their own (PACK_BEASTS in road.h). On the ground below the middle of the animal. */
struct Worn { double belly, deep, wide, hip, rear, bar, neck, high, tall, round, lean; }; ///< Middle, half height and half width of the strap; the strap behind: half width, x and height; the collar: x, height, half height, half width, how far its top lies back.
void Harness(Shape &s, const Worn &w)
{
	Strap(s, {.18, 0, w.belly}, w.wide, w.deep, .018, Leather);
	s.Blob({.18, 0, w.belly + w.deep - .01}, {.10, w.wide * .62, .045}, 14, Leather);
	for (const double k : {-1.0, 1.0}) {
		s.Tube(std::vector<V3>{{w.neck, k * w.round, w.neck * .1 + w.bar}, {.18, k * (w.wide + .008), w.bar + .02}, {-.30, k * (w.hip + .005), w.bar}, {-.56, k * w.hip, w.bar}, {w.rear + .05, k * w.hip * .62, w.bar}, {w.rear, 0, w.bar + .01}}, .017, .017, 6, Leather);
		s.Blob({.18, k * .09, w.belly + w.deep + .03}, {.022, .022, .03}, 8, Brass);
	}
	/* The collar is wide below and narrow above. */
	for (const double out : {0.0, .012}) {
		std::vector<V3> ring;
		for (int i = 0; i <= 28; i++) { const double a = 2 * Pi * i / 28, up = std::sin(a); ring.push_back({w.neck - w.lean * up + out, (w.round + out) * std::cos(a) * (1 - .28 * up), w.high + (w.tall + out) * up}); }
		s.Tube(ring, out > 0 ? .016 : .046, out > 0 ? .016 : .046, 7, out > 0 ? Brass : Leather.Times(1.25));
	}
}
void Yoke(Shape &s)
{
	s.Beam({.66, -.44, 1.345}, {.66, .44, 1.345}, {1, 0, 0}, .11, .12, Oak, .03);
	for (const double k : {-1.0, 1.0}) s.Tube(std::vector<V3>{{.66, k * .25, 1.34}, {.68, k * .31, 1.05}, {.72, k * .22, .76}, {.73, 0, .69}}, .018, .018, 7, Rope);
}

/** A horse of wood on a board with wheels, which are pieces of their own. */
void ToyHorse(Shape &s)
{
	const Paint board = ToyPaint(2), red = ToyPaint(0), white = Made(Surface::Plain, 0xFBF6EA, .35);
	s.Box({-.95, -.30, .26}, {.95, .30, .36}, board, .05);
	for (const double x : {-.52, .50}) for (const double k : {-1.0, 1.0}) s.Tube(std::vector<V3>{{x, k * .17, .36}, {x, k * .17, .72}, {x * .88, k * .13, 1.0}}, .075, .11, 14, Coat);
	Loft(s, {{-.76, 1.12, .05, .08, .08}, {-.70, 1.12, .17, .21, .21}, {-.40, 1.12, .25, .26, .26}, {0, 1.11, .25, .24, .25}, {.40, 1.14, .24, .27, .25}, {.62, 1.18, .16, .20, .18}, {.68, 1.19, .06, .08, .08}}, 32, [](V3) { return Coat; });
	Loft(s, {{-.20, 1.12, .255, .245, .255}, {.20, 1.12, .258, .25, .258}}, 32, [=](V3) { return red; }); // Its saddle cloth.
	s.Blob({0, 0, 1.38}, {.20, .15, .06}, 14, ToyPaint(4));
	{ const Placed up(s, s.at.Moved({.50, 0, 1.26}).Tipped(-1.0)); Loft(s, {{-.12, 0, .12, .16, .16}, {.15, 0, .13, .17, .17}, {.45, 0, .10, .13, .13}, {.58, 0, .05, .07, .07}}, 24, [](V3) { return Coat; }); for (int i = 0; i < 7; i++) s.Blob({.02 + i * .08, 0, .17 - i * .006}, {.05, .045, .05}, 10, red); }
	{ const Placed head(s, s.at.Moved({.80, 0, 1.72}).Tipped(.5)); Loft(s, {{-.14, 0, .06, .07, .07}, {-.06, 0, .115, .12, .13}, {.12, 0, .10, .105, .11}, {.34, -.01, .08, .08, .08}, {.40, -.01, .04, .04, .04}}, 24, [=](V3 p) { return p.x > .27 ? white : Coat; }); for (const double k : {-1.0, 1.0}) { s.Blob({.05, k * .105, .035}, {.03, .012, .03}, 12, Hoof); s.Blob({-.07, k * .07, .15}, {.03, .03, .07}, 10, red); } }
	for (int i = 0; i < 5; i++) s.Tube(std::vector<V3>{{-.72, 0, 1.24}, {-.90, (i - 2) * .03, 1.16}, {-.98, (i - 2) * .05, .78}}, .035, .02, 7, red);
}

/** From the joint, which is its origin, forward to the animal: two shafts and a bar across them. */
void Shafts(Shape &s)
{
	for (const double k : {-1.0, 1.0}) {
		s.Tube(std::vector<V3>{{-.10, k * .46, .76}, {.40, k * .45, .88}, {1.0, k * .41, .99}, {1.75, k * .37, 1.05}}, .042, .030, 8, Body);
		s.Bar({1.70, k * .371, 1.045}, {1.80, k * .366, 1.055}, .036, .034, 8, Brass);
	}
	s.Beam({.10, -.50, .80}, {.10, .50, .80}, {1, 0, 0}, .08, .09, Body, .015);
	s.Beam({-.45, 0, .74}, {.12, 0, .78}, {0, 1, 0}, .30, .08, Oak, .015);
}

/** What carries the floor: two beams, and springs over the axles at x. */
void Under(Shape &s, double from, double to, double floor, std::initializer_list<std::pair<double, double>> axles)
{
	for (const double k : {-1.0, 1.0}) s.Beam({from, k * .42, floor - .07}, {to, k * .42, floor - .07}, {0, 1, 0}, .09, .12, Oak, .01);
	for (const auto &[x, r] : axles) {
		s.Beam({x, -.80, r}, {x, .80, r}, {1, 0, 0}, .08, .09, Iron, .012);
		for (const double k : {-1.0, 1.0}) { const double up = floor - .13; for (int i = 0; i < 2; i++) s.Tube(std::vector<V3>{{x - .36, k * .56, (up + r) / 2}, {x - .14, k * .56, i ? up - .01 : r + .06}, {x + .14, k * .56, i ? up - .01 : r + .06}, {x + .36, k * .56, (up + r) / 2}}, .020, .020, 6, Iron); }
	}
}
/** A bench for the driver: the seat is at SEAT. */
void Bench(Shape &s, double floor)
{
	const V3 q = {-.55, 0, 1.45};
	s.Box({q.x - .22, -.62, q.z - .06}, {q.x + .20, .62, q.z}, Body, .015);
	s.Box({q.x - .25, -.62, q.z}, {q.x - .20, .62, q.z + .30}, Body, .02);
	for (const double k : {-1.0, 1.0}) s.Box({q.x - .20, k * .56 - .03, floor}, {q.x + .14, k * .56 + .03, q.z - .06}, Body.Times(.9), .01);
	/* For his feet. */
	s.Box({-.30, -.60, .96}, {.12, .60, 1.0}, Boards, .01); s.Beam({.11, 0, .98}, {.20, 0, 1.22}, {0, 1, 0}, 1.2, .035, Body, .01);
}

/** An open wagon. What it carries are pieces of their own, on its floor at .98 m. */
void Dray(Shape &s)
{
	Random r(1907);
	Under(s, -3.5, -.05, .93, {{-.35, .42}, {-2.7, .55}});
	for (int i = 0; i < 8; i++) s.Box({-3.55, -.84 + i * .21, .93}, {-.12, -.84 + (i + 1) * .21 - .008, .98}, Vary(Boards, r, .12), .008);
	for (const double k : {-1.0, 1.0}) {
		for (int i = 0; i < 2; i++) s.Box({-3.52, k * .84 - .02, 1.01 + i * .17}, {-.80, k * .84 + .02, 1.16 + i * .17}, Vary(Body, r, .05), .012);
		for (const double x : {-3.45, -2.6, -1.7, -.87}) s.Box({x - .03, k * .875 - .02, .88}, {x + .03, k * .875 + .02, 1.38}, Oak, .01);
	}
	for (int i = 0; i < 2; i++) { s.Box({-3.56, -.84, 1.01 + i * .17}, {-3.52, .84, 1.16 + i * .17}, Body, .012); s.Box({-.84, -.84, 1.01 + i * .17}, {-.80, .84, 1.16 + i * .17}, Body, .012); }
	Bench(s, .98);
}

/** The closed van of a baker or a grocer. */
void Van(Shape &s)
{
	const Paint cream = Made(Surface::Wood, 0xF3EAD3, .5), gold = Made(Surface::Metal, 0xD9A441, .4);
	Under(s, -3.5, -.05, .90, {{-.35, .42}, {-2.7, .55}});
	s.Box({-3.50, -.80, .88}, {-.86, .80, 1.50}, Body, .03); s.Box({-3.48, -.79, 1.50}, {-.88, .79, 2.42}, cream, .03);
	s.Box({-3.52, -.82, 1.47}, {-.84, .82, 1.53}, Body.Times(.75), .015);
	for (const double x : {-3.46, -.92}) for (const double k : {-1.0, 1.0}) s.Box({x - .04, k * .79 - .03, 1.5}, {x + .04, k * .79 + .03, 2.42}, Body, .012);
	/* The roof bends to both sides and reaches over the bench. */
	for (int i = 0; i < 8; i++) { const auto at = [](int n) { const double a = (n / 8.0 - .5) * 1.5; return std::pair{.98 * std::sin(a) / std::sin(.75), 2.40 + .30 * (std::cos(a) - std::cos(.75)) / (1 - std::cos(.75))}; }; const auto [y0, z0] = at(i); const auto [y1, z1] = at(i + 1);
		s.Quad({.05, y0, z0}, {.05, y1, z1}, {-3.62, y1, z1}, {-3.62, y0, z0}, cream.Times(1.03)); s.Quad({-3.62, y0, z0 - .04}, {-3.62, y1, z1 - .04}, {.05, y1, z1 - .04}, {.05, y0, z0 - .04}, cream.Times(.7));
		s.Quad({.05, y0, z0 - .04}, {.05, y1, z1 - .04}, {.05, y1, z1}, {.05, y0, z0}, Body); s.Quad({-3.62, y1, z1 - .04}, {-3.62, y0, z0 - .04}, {-3.62, y0, z0}, {-3.62, y1, z1}, Body); }
	for (const double k : {-1.0, 1.0}) {
		s.Box({.05 - 3.67, k * .965 - .02, 2.36}, {.05, k * .965 + .02, 2.41}, Body, .008);
		s.Bar({-.02, k * .70, 1.0}, {-.02, k * .74, 2.42}, .022, .022, 8, Brass);
		/* Lamps beside the bench. */
		s.Box({-.80, k * .90 - .05, 1.62}, {-.68, k * .90 + .05, 1.80}, Made(Surface::Lamp, 0xFFD9A0, .3), .01); s.Box({-.82, k * .90 - .065, 1.80}, {-.66, k * .90 + .065, 1.84}, Brass, .01); s.Box({-.82, k * .90 - .065, 1.58}, {-.66, k * .90 + .065, 1.62}, Brass, .01);
		s.Box({-3.535, k * .38 - .355, .96}, {-3.50, k * .38 + .355, 2.34}, Body.Times(.92), .015); s.Bar({-3.56, k * .06, 1.55}, {-3.56, k * .06, 1.75}, .014, .014, 6, Brass); // Doors at the back.
		/* A loaf of bread in a ring, painted on the side. */
		const Placed on(s, Frame{s.at.At({-2.18, k * .795, 1.98}), s.at.Way({0, k, 0}), s.at.Way({-k, 0, 0}), s.at.z});
		std::vector<V3> ring; for (int i = 0; i <= 28; i++) { const double a = 2 * Pi * i / 28; ring.push_back({.0, .46 * std::cos(a), .31 * std::sin(a)}); } s.Tube(ring, .014, .014, 6, gold);
		s.Blob({0, 0, -.02}, {.022, .27, .12}, 16, Made(Surface::Plain, 0xC98A45, .7)); for (const double y : {-.13, 0.0, .13}) s.Beam({.021, y - .03, -.07}, {.021, y + .03, .07}, {0, 1, 0}, .03, .012, Made(Surface::Plain, 0xF0CF94, .7), .004);
	}
	Bench(s, .90);
}

/** A carriage for people, with a hood over the seat at the back. Seats: RIDE. */
void Carriage(Shape &s)
{
	const Paint hood = Made(Surface::Cloth, 0x2B2A2C, .6), seat = Made(Surface::Cloth, 0x7A3230, .75);
	Under(s, -3.2, -.05, .72, {{-.35, .42}, {-2.7, .55}});
	/* A body like a boat. */
	Loft(s, {{-3.30, 1.22, .50, .10, .16}, {-3.20, 1.15, .66, .18, .30}, {-2.70, 1.06, .74, .24, .33}, {-2.10, 1.00, .75, .12, .30}, {-1.55, 1.00, .74, .12, .30}, {-1.05, 1.06, .72, .24, .32}, {-.78, 1.12, .64, .20, .26}, {-.70, 1.15, .48, .10, .14}}, 36, [](V3 p) { return p.z > 1.10 ? Body : Body.Times(.8); });
	for (const auto &[x, way] : {std::pair{-2.72, 1.0}, std::pair{-1.22, -1.0}}) { s.Box({x - .26, -.58, 1.20}, {x + .26, .58, 1.36}, seat, .05); s.Box({x - way * .26 - .06, -.58, 1.30}, {x - way * .26 + .06, .58, way > 0 ? 1.82 : 1.62}, seat, .05); }
	for (const double k : {-1.0, 1.0}) {
		const V3 guard[] = {{-3.25, k * .87, .98}, {-2.95, k * .87, 1.16}, {-2.55, k * .87, 1.18}, {-2.20, k * .87, .98}, {-2.0, k * .87, .66}, {-1.5, k * .87, .60}}; s.Tube(guard, .03, .03, 6, hood);
		s.Box({-1.95, k * .87 - .12, .58}, {-1.50, k * .87 + .12, .61}, Iron, .01);
		s.Bar({-1.50, k * .755, 1.02}, {-1.66, k * .755, 1.02}, .012, .012, 6, Brass);
		s.Box({-.70, k * .74 - .05, 1.40}, {-.58, k * .74 + .05, 1.58}, Made(Surface::Lamp, 0xFFD9A0, .3), .01); s.Box({-.72, k * .74 - .065, 1.58}, {-.56, k * .74 + .065, 1.62}, Brass, .01); s.Box({-.72, k * .74 - .065, 1.36}, {-.56, k * .74 + .065, 1.40}, Brass, .01);
	}
	/* The hood: bows that go up from one place at each side. */
	const auto bow = [](int n, int i, double in = 0) { const double a = .15 + n * .42, t = Pi * i / 12, out = (.72 - in) * std::cos(t), up = std::pow(std::sin(t), .55); return V3{-2.62 - (1.02 - in) * std::cos(a) * up - .06, out, 1.42 + (1.02 - in) * std::sin(a) * up}; };
	for (int n = 0; n < 4; n++) for (int i = 0; i < 12; i++) { const V3 a = bow(n, i), b = bow(n, i + 1), c = bow(n + 1, i + 1), d = bow(n + 1, i); s.Quad(a, d, c, b, hood); s.Quad(bow(n, i, .012), bow(n, i + 1, .012), bow(n + 1, i + 1, .012), bow(n + 1, i, .012), seat.Times(.6)); }
	for (int n = 0; n < 5; n++) { std::vector<V3> l; for (int i = 0; i <= 12; i++) l.push_back(bow(n, i)); s.Tube(l, .015, .015, 6, hood.Times(1.5)); }
	Bench(s, .80);
}

/** Two wheels, a floor and a cloth on four posts against the sun. */
void ShadeCart(Shape &s)
{
	Random r(1911);
	Under(s, -3.4, .0, .93, {{-1.95, .70}});
	for (int i = 0; i < 8; i++) s.Box({-3.45, -.84 + i * .21, .93}, {-.08, -.84 + (i + 1) * .21 - .010, .98}, Vary(Boards.Times(1.15), r, .14), .008);
	for (const double k : {-1.0, 1.0}) { s.Box({-3.42, k * .84 - .025, 1.20}, {-.80, k * .84 + .025, 1.27}, Body, .012); for (const double x : {-3.38, -2.52, -1.68, -.84}) s.Box({x - .025, k * .84 - .025, .95}, {x + .025, k * .84 + .025, 1.22}, Body, .01); for (const double x : {-3.38, -.84}) s.Bar({x, k * .84, 1.0}, {x, k * .84, 2.45}, .028, .024, 8, Oak); }
	const Paint stripe[] = {Canvas, Made(Surface::Cloth, 0xC2573A, .9)};
	constexpr int N = 12, M = 8;
	const auto at = [](int i, int j) { const double u = i / double(N), v = j / double(M) * 2 - 1; return V3{-3.52 + u * 2.82, v * .96, 2.42 + .16 * (1 - v * v) - .09 * std::sin(Pi * u)}; };
	for (int i = 0; i < N; i++) for (int j = 0; j < M; j++) { const Paint &p = stripe[i % 2]; const V3 a = at(i, j), b = at(i + 1, j), c = at(i + 1, j + 1), d = at(i, j + 1), low{0, 0, -.012}; s.Quad(a, b, c, d, p); s.Quad(d + low, c + low, b + low, a + low, p.Times(.7)); }
	for (int i = 0; i < N; i++) for (const int j : {0, M}) { const V3 a = at(i, j), b = at(i + 1, j), m = (a + b) * .5 - V3{0, 0, .17}; s.Tri(a, m, b, stripe[i % 2]); const V3 in{0, j ? -.008 : .008, 0}; s.Tri(a + in, b + in, m + in, stripe[i % 2]); }
	Bench(s, .98);
}

/** Two wheels, sides of cane and a roof of palm leaves over hoops. */
void HoopCart(Shape &s)
{
	Random r(1913);
	const Paint cane = Made(Surface::Wood, 0xB9975A, .85), leaf = Made(Surface::Leaf, 0xB79B5C, .9);
	Under(s, -3.4, .0, .93, {{-1.95, .70}});
	for (int i = 0; i < 12; i++) s.Bar({-3.45, -.77 + i * .14, .955}, {-.08, -.77 + i * .14, .955}, .035, .032, 7, Vary(cane, r, .14));
	for (const double k : {-1.0, 1.0}) { for (int i = 0; i < 20; i++) s.Bar({-3.36 + i * .132, k * .82, .96}, {-3.36 + i * .132, k * .84, 1.42}, .018, .016, 5, Vary(cane, r, .15)); for (const double z : {1.12, 1.40}) s.Bar({-3.40, k * .835, z}, {-.82, k * .835, z}, .024, .024, 6, cane.Times(.8)); }
	const auto hoop = [](double x, double t) { const double a = Pi * t; return V3{x, .86 * std::cos(a), 1.40 + 1.0 * std::pow(std::sin(a), .8)}; };
	for (int i = 0; i < 12; i++) { const double t = i / 12.0, u = (i + 1) / 12.0; s.Quad(hoop(-.95, t), hoop(-.95, u), hoop(-3.45, u), hoop(-3.45, t), leaf.Times(.75)); s.Quad(hoop(-3.45, t) - V3{0, 0, .02}, hoop(-3.45, u) - V3{0, 0, .02}, hoop(-.95, u) - V3{0, 0, .02}, hoop(-.95, t) - V3{0, 0, .02}, leaf.Times(.4)); }
	for (const double x : {-3.45, -2.6, -1.8, -.95}) { std::vector<V3> l; for (int i = 0; i <= 14; i++) l.push_back(hoop(x, i / 14.0)); s.Tube(l, .024, .024, 6, cane.Times(.75)); }
	for (int i = 0; i < 620; i++) { const double t = r.In(.02, .98), x = r.In(-3.5, -.98); const V3 p = hoop(x, t), out = Norm(V3{0, p.y, (p.z - 1.3) * 1.0}), down = Norm(V3{r.Around(.35), out.z * (p.y > 0 ? 1 : -1), -std::abs(out.y) - .05}); Leaf(s, p + out * r.In(.01, .05), down, out, r.In(.26, .46), r.In(.035, .06), Vary(leaf, r, .22)); }
	Bench(s, .98);
}

/** A box of toys with balls. */
void ToyCart(Shape &s)
{
	s.Box({-3.4, -.80, .78}, {-.06, .80, .92}, ToyPaint(3), .05);
	for (int i = 0; i < 9; i++) for (const double k : {-1.0, 1.0}) s.Box({-3.36 + i * .285, k * .78 - .05, .92}, {-3.36 + i * .285 + .25, k * .78 + .05, 1.42 + .10 * (i % 2)}, ToyPaint(i), .045);
	for (const double x : {-3.36, -.86}) for (int i = 0; i < 5; i++) s.Box({x - .05, -.72 + i * .29, .92}, {x + .05, -.72 + i * .29 + .26, 1.42 + .10 * (i % 2)}, ToyPaint(i + 3), .045);
	Random r(1917);
	for (int i = 0; i < 22; i++) { const double q = r.In(.20, .27); s.Blob({-3.05 + (i % 6) * .40 + r.Around(.05), -.48 + (i / 6) * .31 + r.Around(.04), 1.22 + r.In(.02, .26)}, {q, q, q}, 16, ToyPaint(i * 5 + i / 6)); }
	for (const double x : {-.42, -2.6}) s.Bar({x, -.76, .46}, {x, .76, .46}, .05, .05, 10, ToyPaint(1));
	for (const double x : {-.42, -2.6}) for (const double k : {-1.0, 1.0}) s.Bar({x, k * .5, .46}, {x, k * .5, .80}, .05, .05, 8, ToyPaint(1));
	Bench(s, .92);
}

} // namespace

void MakeCart(Shape &s, int index)
{
	switch (index) {
		case piece::HORSE: Horse(s); break;
		case piece::HORSE_HEAD: HorseHead(s, false); break;
		case piece::DONKEY_HEAD: HorseHead(s, true); break;
		case piece::OX_BODY: Ox(s); break;
		case piece::OX_HEAD: OxHead(s); break;
		case piece::HORSE_ARM: Bone(s, {{.018, -.585}, {.050, -.56}, {.058, -.52}, {.052, -.44}, {.070, -.30}, {.092, -.14}, {.105, 0}, {.085, .10}, {.03, .17}}, 1.3); break;
		case piece::HORSE_THIGH: Bone(s, {{.018, -.585}, {.048, -.56}, {.056, -.52}, {.054, -.44}, {.085, -.30}, {.118, -.14}, {.135, 0}, {.11, .12}, {.04, .20}}, 1.5); break;
		case piece::HORSE_SHIN: Shin(s); break;
		case piece::HARNESS: Harness(s, {1.09, .335, .295, .305, -.78, 1.03, .62, 1.19, .40, .285, .19}); break;
		case piece::HARNESS_SMALL: Harness(s, {.885, .335, .262, .225, -.76, .84, .42, .98, .27, .24, .05}); break;
		case piece::YOKE: Yoke(s); break;
		case piece::TOY_HORSE: ToyHorse(s); break;
		case piece::CART_SHAFTS: Shafts(s); break;
		case piece::CART_REINS: for (const double k : {-1.0, 1.0}) s.Tube(std::vector<V3>{{0, k * .09, 0}, {.3, k * .10, -.045}, {.6, k * .11, -.05}, {1, k * .11, 0}}, .008, .008, 5, Leather); break; // 1 m.
		case piece::CART_DRAY: Dray(s); break;
		case piece::CART_VAN: Van(s); break;
		case piece::CART_CARRIAGE: Carriage(s); break;
		case piece::CART_SHADE: ShadeCart(s); break;
		case piece::CART_HOOP: HoopCart(s); break;
		case piece::CART_TOY: ToyCart(s); break;
		default: break;
	}
}

} // namespace rv::art
