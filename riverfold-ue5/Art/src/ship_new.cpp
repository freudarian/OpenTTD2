// Riverfold: models of the later ships, from the Porpoise to the Marlin. Axes as in ship.h.
#include "ship_kit.h"
#include "ship_plan.h"

namespace rv::art {

namespace {

using namespace ship;
using namespace shipyard;
const Paint Glow = Made(Surface::Lamp, 0xFFF3D0, .3), Solar = Made(Surface::Glass, 0x27405E, .15), DeckBlue = Made(Surface::Metal, 0x7FA9B8, .7);

/** A fish that swims to the bow: body, tail and fins. `sword`: how far its nose goes on, as a part of its size. */
void Fish(Shape &s, const Painting &side, double x, double z, double size, double bend, const Paint &paint, double sword = 0, bool sail = false)
{
	std::vector<V3> body;
	for (int i = 0; i <= 14; i++) { const double t = i / 14.0, u = .5 - t; body.push_back({x + u * size, z + bend * size * (1 - 4 * u * u), size * .115 * std::pow(std::sin(Pi * std::clamp(t * .88 + .04, 0.0, 1.0)), .8) + .005}); }
	side.Line(s, body, paint);
	for (double e : {1.0, -1.0}) { const V3 tail[] = {{x - .46 * size, z, size * .035}, {x - .62 * size, z + e * .10 * size, size * .03}, {x - .68 * size, z + e * .19 * size, .005}}; side.Line(s, tail, paint); }
	if (sword > 0) { const V3 nose[] = {{x + .47 * size, z + .01 * size, size * .03}, {x + (.5 + sword) * size, z + .03 * size, .01}}; side.Line(s, nose, paint); }
	if (sail) for (int i = 0; i < 7; i++) { const double u = .30 - i * .085; const V3 ray[] = {{x + u * size, z + .07 * size, size * .035}, {x + (u - .05) * size, z + (.27 - i * .020) * size, size * .018}}; side.Line(s, ray, paint); }
	else { const V3 fin[] = {{x + .04 * size, z + (.08 + bend) * size, size * .07}, {x - .08 * size, z + (.19 + bend) * size, .01}}; side.Line(s, fin, paint); }
}
/** As OnHull, but so close that large figures also stay on the curved bow. */
Painting Close(const Keel &k, double step) { Painting p = OnHull(k, step); p.lift = .03 + step * .07; return p; }
void Rings(Shape &s, double half, double z, std::initializer_list<double> xs, double r = .36) { for (double x : xs) for (double e : {1.0, -1.0}) LifeRing(s, {x, e * half, z}, e * Pi / 2, r); }

void Porpoise(Shape &s)
{
	/* Motor coaster of 1950: two masts at both ends of its hold, and its house at the stern. */
	const ShipPlan &p = PlanOf(Boat::Porpoise);
	const Keel k{.length = 71.6, .beam = 10.6, .draught = 2.9, .edge = 3.4, .bow = 1.4, .stern = .6, .rake = 3.0, .over = 2.6, .fore = 17, .aft = 11, .closed = 1, .wall = .9, .full = .3};
	k.Skin(s, {.deck = Rust, .boot = .45, .line_high = .2, .top_high = .55});
	k.Raise(s, 25.6, 36, 1.3, Livery, Teak, White); k.Raise(s, -36, -17.4, 1.3, White, Teak, White); DeckRails(s, k, 25.9, 34.4, 1.3, .95, White); DeckRails(s, k, -34.4, -17.7, 1.3, .95, White);
	for (const Hold &h : p.holds) Hatch(s, h.x0, h.x1, h.half, h.z, 1.1, Rust.Times(1.12));
	Derrick(s, 5.5, 2.5, 12.6, 7.4, 3.0, true); Mast(s, {26.6, 0, 4.9}, 9.6, .20, Buff); Derrick(s, -15.3, 2.5, 11.4, 7.4, 3.0, false);
	SternHouse(s, -32.0, -18.6, 4.1, 4.75, 2, 2.55, .9, Teak, true); Funnels(s, p); RadarFoot(s, p.radars[0], 12.4);
	for (double e : {1.0, -1.0}) { LifeBoat(s, {-28.0, e * 3.7, 8.6}, 5.4, false, e); Vent(s, {-26.5, e * 1.6, 10.1}, .28, 1.3, 0); Bitts(s, {29.0, e * 2.8, 5.1}, 0, .95); Bitts(s, {-33.5, e * 2.0, 5.0}, 0, .95); DeckStairs(s, {-15.6, e * 4.0, 2.5}, {-17.5, e * 4.0, 4.7}, .8, White); }
	Rings(s, 4.42, 6.0, {-22.0}); Winch(s, {30.6, 0, 5.25}, 0, 1.1); Anchor(s, k, 31.0, 3.5, 1.1);
	for (double x = -31; x < -18; x += 1.9) k.Porthole(s, x, 2.3, .18);
	const Painting side = Close(k, 0.4); for (int i = 0; i < 3; i++) Fish(s, side, 20.5 - i * 5.2, 1.85 + (i % 2) * .25, 3.9 - i * .4, .09, Trim);
	Stay(s, {5.5, 0, 15.0}, {26.6, 0, 13.0}); Stay(s, {26.6, 0, 13.8}, {34.0, 0, 6.0}); Stay(s, {5.5, 0, 15.0}, {-15.3, 0, 13.8});
	ShipFlag(s, {-34.6, 0, 5.2}, 3.0, 2.6);
}

void Pilchard(Shape &s)
{
	/* Coastal tanker of 1956, low in the water, with a school of small fish along its side. */
	const ShipPlan &p = PlanOf(Boat::Pilchard);
	const Keel k{.length = 67.6, .beam = 10.6, .draught = 2.9, .edge = 2.5, .bow = 1.5, .stern = .7, .rake = 2.2, .over = 2.4, .fore = 15, .aft = 11, .closed = 1, .wall = .25, .full = .5};
	k.Skin(s, {.body = White, .top = Livery, .deck = Sea, .boot = .4, .line_high = .7, .top_high = .55});
	k.Raise(s, 24.0, 34, 1.6, Livery, Sea, White); k.Raise(s, -34, -14.6, 1.9, Livery, Sea, White); DeckRails(s, k, 24.3, 32.4, 1.6, .95, White); DeckRails(s, k, -32.4, -14.9, 1.9, .95, White); DeckRails(s, k, -14.3, 23.8, 0, .9, White);
	s.Box({-13.6, -3.7, 2.2}, {23.0, 3.7, 2.95}, Sea.Times(1.12), .08); TankLids(s, -13, 22.5, 2.5, 2.95, .72, 6); DeckPipes(s, -13, 22, 2.95, 4.7, .15, 3); Catwalk(s, -14.8, 24.0, 0, 4.6, 2.9);
	Mast(s, {24.6, 0, 4.6}, 7.4, .15, White); const V3 c{6, 3.4, 2.9}; s.Lathe(c, {{.45, 0}, {.32, .2}, {.30, 3.4}, {.45, 3.5}, {.45, 3.9}, {0, 4.0}}, 16, Buff); s.Beam(c + V3{.1, 0, 3.7}, c + V3{-7.0, 0, 4.9}, {0, 1, 0}, .32, .32, Buff, .04); Stay(s, c + V3{-6.9, 0, 4.8}, c + V3{-6.9, 0, 3.0});
	SternHouse(s, -30.6, -16.0, 4.1, 4.5, 2, 2.5, .8, Sea, false); Funnels(s, p); RadarFoot(s, p.radars[0], 12.1);
	for (double e : {1.0, -1.0}) { LifeBoat(s, {-27.0, e * 3.7, 8.2}, 5.4, true, e); Bitts(s, {27.2, e * 2.8, 4.75}, 0, .95); Bitts(s, {-32.0, e * 2.0, 4.9}, 0, .95); }
	Rings(s, 4.42, 5.7, {-20.0}); Winch(s, {29.0, 0, 4.9}, 0, 1.0); Anchor(s, k, 28.6, 3.0, 1.0);
	const Painting side = Close(k, 0.4); Random r(9717); for (int i = 0; i < 16; i++) Fish(s, side, 21.5 - i * 2.05 + r.Around(.3), 1.56 + r.Around(.26), 1.55 + r.Around(.2), 0, Livery);
	for (double x = -29; x < -16; x += 2.0) k.Porthole(s, x, 3.0, .19);
	ShipFlag(s, {-32.6, 0, 5.0}, 3.0, 2.6);
}

/** The large hull that the Swordfish and the Bowhead share. */
Keel OceanHull(double edge, double wall) { return {.length = 184.4, .beam = 25.4, .draught = 8.4, .edge = edge, .bow = 1.4, .stern = .3, .rake = 4, .over = 4.5, .fore = 28, .aft = 24, .closed = .35, .wall = wall, .full = .95}; }

void Swordfish(Shape &s)
{
	/* Very large tanker of 1976: a wide flat deck, and a tall white house with a broad funnel. */
	const ShipPlan &p = PlanOf(Boat::Swordfish); const Keel k = OceanHull(6.2, .3);
	k.Skin(s, {.deck = Rust.Times(1.15), .boot = 1.4, .line_high = .5, .top_high = .5}); DeckRails(s, k, -90, 90, 0, 1.1, White);
	/* Long pipes, lids, and where hoses come on board. */
	DeckPipes(s, -58, 72, 5.9, 11.6, .34, 5); TankLids(s, -56, 74, 8.4, 5.9, 1.1, 10); for (double e : {1.0, -1.0}) for (double x = -52; x < 74; x += 10.5) s.Box({x - .25, e * 7.5 - 3.6, 5.9}, {x + .25, e * 7.5 + 3.6, 6.25}, Rust, .03);
	for (double e : {1.0, -1.0}) { const V3 c{12, e * 6.4, 5.9}; s.Lathe(c, {{1.1, 0}, {.8, .4}, {.7, 7}, {1.0, 7.2}, {1.0, 7.8}, {0, 8.0}}, 20, Buff); s.Beam(c + V3{.3, 0, 7.4}, c + V3{13.0, 0, 9.6}, {0, 1, 0}, .7, .7, Buff, .06); s.Bar(c + V3{.9, 0, 4}, c + V3{6, 0, 8.3}, .17, .14, 10, Grey); Stay(s, c + V3{12.9, 0, 9.4}, c + V3{12.9, 0, 6.0}); }
	/* A circle where a helicopter can land. */
	s.Lathe({44, -6.2, 5.9}, {{4.3, 0}, {4.3, .05}, {0, .05}}, 40, Sea); s.Lathe({44, -6.2, 5.95}, {{3.7, 0}, {3.7, .02}, {3.3, .02}, {3.3, 0}}, 40, Buff); for (double y : {-1.0, 1.0}) s.Box({42.6, -6.2 + y - .2, 5.95}, {45.4, -6.2 + y + .2, 5.98}, White, .005); s.Box({43.8, -7.2, 5.95}, {44.2, -5.2, 5.975}, White, .005);
	SternHouse(s, -78, -63.5, 10.6, 5.9, 7, 2.75, 1.5, DeckBlue, false); DeckHouse(s, {.x0 = -88, .x1 = -76.5, .half = 8.2, .z = 5.9, .high = 14.2, .round = 1.2, .window = 0, .doors = true, .roof = DeckBlue});
	Funnels(s, p); RadarFoot(s, p.radars[0], 29.6); Mast(s, {-69, 0, 29.4}, 3.0, .3, White, false); s.Bar({-69, 0, 32.2}, {-69, 0, 34.4}, .10, .05, 10, White); s.Box({-69.3, -2.6, 31.2}, {-68.7, 2.6, 31.4}, White, .04);
	for (double e : {1.0, -1.0}) { LifeBoat(s, {-82, e * 9.6, 11.4}, 8.6, true, e); Bitts(s, {-86, e * 9.6, 5.9}, 0, 1.7); Bitts(s, {80, e * 7, 6.4}, 0, 1.7); Winch(s, {84, e * 2.6, 6.7}, 0, 1.8); } Rings(s, 11.0, 7.4, {-67}, .45);
	const Painting side = Close(k, 1.1); Fish(s, side, 58, 3.3, 13.5, .0, Trim, .75); { Painting over = side; over.lift = side.lift + .03; over.Spot(s, {63.2, 3.5, 0}, .25, .25, Black, 0, 16); }
	DepthMarks(s, side, -80, 2.1, 5.0); DepthMarks(s, side, 2, 2.1, 5.0); PilotDoor(s, side, -44, 3.4); Anchor(s, k, 82, 5.0, 2.2); Mast(s, {87, 0, 7.2}, 10, .26, White); ShipFlag(s, {-91, 0, 6.4}, 5.5, 5.2);
}

void Manatee(Shape &s)
{
	/* River boat of 1982, very long and low. Its wheelhouse goes down for bridges, and a car rides along. */
	const ShipPlan &p = PlanOf(Boat::Manatee);
	const Keel k{.length = 59.6, .beam = 5.7, .draught = 1.1, .edge = 1.3, .bow = .9, .stern = .35, .rake = 1.2, .over = .9, .fore = 4.5, .aft = 3.5, .closed = 1, .wall = .2, .full = 1};
	k.Skin(s, {.top = Trim, .deck = Grey, .boot = .2, .line_high = .1, .top_high = .22});
	for (const Hold &h : p.holds) Hatch(s, h.x0, h.x1, h.half, h.z, .8, Livery);
	DeckHouse(s, {.x0 = -27.0, .x1 = -18.2, .half = 2.35, .z = 1.1, .high = 2.0, .round = .3, .window = 1.5, .wide = 1.1, .tall = .75, .sill = .8, .front = false, .doors = false, .roof = Livery, .frame = Black});
	/* The wheelhouse stands on a column, which is how it goes down. */
	s.Box({-21.4, -.9, 3.1}, {-19.6, .9, 3.35}, Grey, .03); Bridge(s, -22.0, -19.2, 1.7, 3.12, 1.55, .0, Trim); RadarFoot(s, p.radars[0], 4.75); Funnels(s, p);
	{ /* The car, and the arm that lifts it to the quay. */ const V3 at{-24.9, -.5, 3.24}; const Placed q(s, s.at.Moved(at)); Hull c; c.levels = {{.22, 1.9, -1.9, .74, .2}, {.62, 1.9, -1.95, .78, .25}, {.72, 1.8, -1.9, .76, .25}}; c.Skin(s, [](double) { return Made(Surface::Metal, 0xE0B04A, .3); }); Hull t; t.levels = {{.70, .9, -1.6, .70, .2}, {1.14, .35, -1.15, .60, .2}, {1.2, .2, -1.0, .5, .15}}; t.Skin(s, [](double z) { return z > 1.13 ? Made(Surface::Metal, 0xE0B04A, .3) : colour::Glass; }); for (double x : {1.2, -1.2}) for (double e : {.68, -.68}) { const Placed w(s, AlongY(s.at.Moved({x, e, .28}))); s.Lathe({0, 0, -.1}, {{0, 0}, {.28, 0}, {.28, .2}, {0, .2}}, 16, Black); } }
	s.Bar({-27.2, 1.4, 1.2}, {-27.2, 1.4, 4.9}, .12, .10, 12, Buff); s.Beam({-27.2, 1.4, 4.8}, {-23.6, .6, 5.5}, {0, 1, 0}, .2, .2, Buff, .03); Stay(s, {-23.7, .6, 5.45}, {-23.7, .6, 4.9});
	Mast(s, {25.6, 0, 1.5}, 2.8, .06, White); Winch(s, {26.8, 0, 1.8}, 0, .7); Anchor(s, k, 27.4, 1.35, .6); for (double e : {1.0, -1.0}) { Bitts(s, {25.9, e * 1.7, 1.55}, 0, .6); Bitts(s, {-28.3, e * 1.2, 1.3}, 0, .6); LifeRing(s, {-20, e * 2.42, 2.4}, e * Pi / 2, .22); }
	DeckRails(s, k, 24.8, 28.6, 0, .8, White); DeckRails(s, k, -28.8, -27.2, 0, .8, White); Tyres(s, k, -15, 23, 5.4, .75);
	const Painting side = Close(k, 0.25); for (double x : {17.0, 2.0, -12.0}) { std::vector<V3> v; for (int i = 0; i <= 12; i++) { const double t = i / 12.0; v.push_back({x + 1.7 - t * 3.0, .72 + .05 * std::sin(t * 5), .20 * std::pow(std::sin(Pi * std::min(1.0, .08 + t * .86)), .6)}); } side.Line(s, v, Trim); side.Spot(s, {x - 1.55, .72, 0}, .30, .20, Trim, 0, 14); }
	Random r(9720); Pots(s, {-19.2, 1.9, 3.26}, 2, .5, r); ShipFlag(s, {-29.2, 0, 1.6}, 2.0, 1.6);
}

void FinWhale(Shape &s)
{
	/* For containers, of 1990: cells on its deck, and two cranes along one side. */
	const ShipPlan &p = PlanOf(Boat::FinWhale);
	const Keel k{.length = 117.6, .beam = 17.4, .draught = 5.7, .edge = 6.6, .bow = 2.6, .stern = .3, .rake = 7.5, .over = 3.5, .fore = 30, .aft = 15, .closed = .3, .wall = 1.0, .full = .35};
	k.Skin(s, {.deck = Sea.Times(1.05), .boot = .7, .line_high = .35, .top_high = .6});
	k.Raise(s, 45.0, 59, 2.0, Livery, Sea, White); DeckRails(s, k, 45.4, 56.0, 2.0, 1.0, White); DeckRails(s, k, -57.5, -37, 0, .3, White);
	for (const Hold &h : p.holds) { Hatch(s, h.x0, h.x1, h.half, h.z, .9, Sea.Times(.92)); for (double x : {h.x0 - .55, h.x1 + .55}) for (double y : {-7.6, -2.55, 2.55, 7.6}) s.Bar({x, y, h.z}, {x, y, h.z + 5.6}, .12, .12, 8, Buff); }
	for (const V3 &c : p.cranes) { s.Lathe({c.x, c.y, 5.6}, {{1.25, 0}, {1.25, .3}, {.95, .5}, {.90, c.z - 5.95}, {1.05, c.z - 5.8}, {1.05, c.z - 5.6}, {0, c.z - 5.6}}, 24, Buff); }
	SternHouse(s, -50.5, -38.0, 7.8, 5.6, 5, 2.75, 1.0, Sea, false); DeckHouse(s, {.x0 = -56.0, .x1 = -49.0, .half = 5.2, .z = 5.6, .high = 12.7, .round = .8, .window = 0, .doors = true, .roof = Sea});
	Funnels(s, p); RadarFoot(s, p.radars[0], 22.6); Mast(s, {-43, 0, 22.5}, 4.4, .22, White);
	for (double e : {1.0, -1.0}) { LifeBoat(s, {-52.6, e * 6.6, 10.4}, 7.2, true, e); Bitts(s, {48.5, e * 4.6, 8.9}, 0, 1.3); Bitts(s, {-55.5, e * 6.0, 5.7}, 0, 1.3); } Rings(s, 8.15, 7.2, {-41}, .4);
	Winch(s, {50.5, 0, 9.0}, 0, 1.5); Anchor(s, k, 50.5, 6.4, 1.7); Mast(s, {53.6, 0, 9.4}, 8, .18, White);
	/* Long pale folds below its chin, as a fin whale has on one side, and a low fin far behind. */
	const Painting side = Close(k, 0.8); for (int i = 0; i < 5; i++) { const double z = 1.5 + i * .50; const V3 fold[] = {{50.5 - i * .1, z + .2, .02}, {44, z + .04, .11}, {36, z, .12}, {26 - i * 1.6, z + .02, .02}}; side.Line(s, fold, Trim); }
	{ const V3 fin[] = {{-20.0, 4.0, .9}, {-22.0, 4.6, .55}, {-23.6, 5.1, .10}}; side.Line(s, fin, Trim); const V3 back[] = {{20, 4.0, .02}, {0, 3.95, .16}, {-20, 3.6, .22}, {-34, 3.4, .03}}; side.Line(s, back, Trim); }
	DepthMarks(s, side, -52, 1.2, 5.0); PilotDoor(s, side, -30, 4.0); for (double x = -50; x < -38; x += 2.2) k.Porthole(s, x, 5.0, .22);
	ShipFlag(s, {-57.6, 0, 6.8}, 4.4, 4.2);
}

void Petrel(Shape &s)
{
	/* Fast ferry of 1992 on two thin hulls, with a third bow between them that only large waves reach. */
	Random r(9722); const ShipPlan &p = PlanOf(Boat::Petrel);
	const Keel k{.length = 47.6, .beam = 3.0, .draught = 1.9, .edge = 2.3, .bow = .9, .stern = .0, .rake = 5.5, .over = .6, .fore = 21, .aft = 4, .closed = .2, .wall = .05, .full = .0};
	for (double e : {1.0, -1.0}) { const Placed q(s, s.at.Moved({0, e * 3.85, 0})); k.Skin(s, {.body = White, .top = Livery, .deck = White, .boot = .25, .line_high = .3, .top_high = .75}); for (double y : {-.6, .6}) { const Placed w(s, FaceForward(s.at.Moved({-23.7, y, -.1}))); s.Lathe({0, 0, -.5}, {{.42, 0}, {.48, .05}, {.42, .5}, {.3, .5}, {.3, .1}, {0, .1}}, 18, Grey); } }
	Hull b; b.step = .5; b.levels = {{1.9, 12.5, -22.5, 3.2, .8}, {2.5, 16.5, -23.0, 5.1, 1.4}, {3.5, 17.5, -23.0, 5.3, 2.4}, {4.3, 16.2, -22.8, 5.28, 2.6}, {5.9, 11.8, -22.2, 5.05, 2.6}}; b.Top(.35, .5, 5, .8); b.Skin(s, [](double z) { return z < 2.6 ? White : z < 3.1 ? Livery : White; });
	/* The pointed bow in the middle. */
	{ Hull n; n.levels = {{1.5, 17.0, 8, .15, .10}, {2.3, 21.0, 8, .9, .7}, {3.3, 22.2, 8, 1.9, 1.5}}; n.Top(.5, 1.0, 5, 2.2); n.Skin(s, [](double z) { return z < 2.6 ? White : Livery; }); }
	for (double e : {1.0, -1.0}) { b.Side(s, e, -19.5, 10.4, 4.15, 5.35, .3, .02, colour::Glass); for (int i = 1; i < 10; i++) b.Side(s, e, -19.5 + i * 2.99 - .05, -19.5 + i * 2.99 + .05, 4.15, 5.35, 0, .035, White); b.Side(s, e, -22.3, 15.0, 3.5, 3.78, .05, .02, Trim); }
	b.End(s, false, -4.4, 4.4, 4.3, 5.5, .4, .02, colour::Glass); for (int i = -2; i < 3; i++) b.End(s, false, i * 1.7 - .05, i * 1.7 + .05, 4.3, 5.5, 0, .035, White);
	Hull u; u.step = .5; u.levels = {{6.15, 7.6, -12.0, 3.7, 1.8}, {6.9, 7.2, -12.0, 3.7, 1.8}, {7.7, 5.6, -11.6, 3.5, 1.7}}; u.Top(.25, .4, 4, .8); u.Skin(s, [](double) { return White; }); for (double e : {1.0, -1.0}) u.Side(s, e, -10.2, 4.2, 6.75, 7.5, .2, .02, colour::Glass); u.End(s, false, -2.6, 2.6, 6.7, 7.55, .25, .02, colour::Glass);
	Bridge(s, -.5, 5.0, 2.5, 7.95, 1.9, 1.0, Trim); RadarFoot(s, p.radars[0], 10.0); Mast(s, {.2, 0, 10.0}, 3.9, .12, White);
	HouseRails(s, -21.6, -12.6, 4.5, 6.25, false, true, 1.0); SunDeck(s, -20.6, -13.4, 3.2, 6.25, r); Rings(s, 5.28, 3.3, {-15.0, 6.0}, .3); for (double e : {1.0, -1.0}) LifeBoat(s, {-8.0, e * 4.1, 7.0}, 4.4, true, e);
	/* Long narrow wings of a petrel along the side. */
	Painting side = PaintingOn(b, .5); side.lift = .03; for (double e : {1.0, -1.0}) { const V3 wing[] = {{-3.0, 3.05, .18}, {-3.0 + e * 3.0, 3.20 + (e > 0 ? .0 : .1), .13}, {-3.0 + e * 6.4, 2.92, .01}}; side.Line(s, wing, White); }
	ShipFlag(s, {-22.9, 0, 6.3}, 2.6, 2.2);
}

void Kittiwake(Shape &s)
{
	/* Electric ferry of 2015 for cars and people, the same at both ends. */
	Random r(9723); const ShipPlan &p = PlanOf(Boat::Kittiwake);
	Hull h; h.step = .5; h.levels = {{-2.8, 21, -21, 3.2, 2.9}, {-.9, 25.5, -25.5, 4.7, 4.0}, {.3, 27.6, -27.6, 5.2, 3.8}, {.55, 27.8, -27.8, 5.22, 3.8}, {2.1, 29.0, -29.0, 5.3, 3.4}, {2.6, 29.3, -29.3, 5.3, 3.3}, {3.0, 29.4, -29.4, 5.3, 3.3}}; h.Skin(s, [](double z) { return z < .3 ? Below : z < .55 ? White : z < 2.1 ? Livery : z < 2.6 ? White : Livery; });
	for (bool back : {false, true}) {
		const Placed q(s, back ? s.at.Turned(Pi) : s.at);
		/* The ramp stands up, and two lines say where cars wait. */
		s.Beam({28.3, 0, 3.0}, {29.5, 0, 6.2}, {0, 1, 0}, 5.6, .18, Grey, .03); for (int i = -2; i < 3; i++) s.Beam({28.45, i * 1.1, 3.1}, {29.6, i * 1.1, 6.1}, {0, 1, 0}, .12, .24, Grey.Times(.85), .02); for (double e : {1.0, -1.0}) { s.Bar({27.6, e * 3.0, 3.0}, {27.6, e * 3.0, 6.0}, .14, .12, 10, Buff); s.Bar({27.6, e * 3.0, 5.9}, {29.3, e * 2.7, 5.9}, .05, .05, 6, Grey); }
		for (double y : {-1.4, 1.4}) s.Box({14, y - .06, 3.0}, {27, y + .06, 3.02}, White, .003);
		/* Each side of the open deck has a high wall, and above it runs the floor for people. */
		for (double e : {1.0, -1.0}) { s.Box({.01, e * 5.0 - .25, 3.0}, {20.0, e * 5.0 + .25, 7.4}, White, .05); for (int i = 0; i < 5; i++) { s.Box({2.0 + i * 3.6, e * 5.0 - .265, 4.5}, {4.4 + i * 3.6, e * 5.0 + .265, 6.3}, colour::Glass, .12); } s.Beam({20.0, e * 5.0, 5.4}, {24.5, e * 5.0, 3.2}, {0, 1, 0}, .5, .5, White, .05); Bitts(s, {24.6, e * 4.2, 3.0}, 0, .9); }
		DeckHouse(s, {.x0 = .01, .x1 = 16.5, .half = 4.6, .z = 7.4, .high = 2.5, .round = 1.3, .window = 1.9, .wide = 1.55, .tall = 1.2, .sill = .85, .doors = false, .roof = Trim, .lip = .5});
		for (int i = 0; i < 4; i++) for (double e : {1.0, -1.0}) s.Box({4.4 + i * 2.9, e * 2.2 - 1.9, 10.16}, {7.1 + i * 2.9, e * 2.2 + 1.9, 10.24}, Solar, .02);
		Bridge(s, -.02, 3.2, 2.9, 10.1, 2.4, 1.5, Trim);
		const Paint cars[] = {Made(Surface::Metal, 0x3D7A9E, .3), Made(Surface::Metal, 0xD9774A, .3), Made(Surface::Metal, 0xEFE6D2, .3)}; for (int i = 0; i < 3; i++) { const double y = i == 1 ? 2.8 : i == 0 ? -2.8 : 0, x = 22.0 + (i == 2 ? 1.5 : 0); const Placed w(s, s.at.Moved({x, y, 3.0})); if (back && i == 1) continue; Hull c; c.levels = {{.2, 2.1, -2.1, .8, .25}, {.75, 2.1, -2.1, .86, .3}}; c.Top(.1, .15, 3); c.Skin(s, [&](double) { return cars[i]; }); Hull t; t.levels = {{.82, 1.0, -1.8, .76, .25}, {1.35, .3, -1.3, .64, .2}, {1.42, .2, -1.2, .56, .2}}; t.Skin(s, [&](double z) { return z > 1.34 ? cars[i] : colour::Glass; }); }
	}
	s.Box({-20, -5.25, 7.15}, {20, 5.25, 7.42}, White, .04); HouseRails(s, -19.8, 19.8, 5.05, 7.42, true, true, 1.0);
	RadarFoot(s, p.radars[0], 12.6); Mast(s, {0, 0, 12.5}, 3.1, .10, White); Rings(s, 5.30, 6.9, {-12, 12}, .3);
	s.Box({-.6, -2.6, 12.50}, {.6, 2.6, 12.62}, White, .03);
	/* The arm for charging, with its plug. */
	s.Box({-17.2, 3.6, 7.42}, {-15.6, 4.8, 8.9}, Grey, .06); s.Beam({-16.4, 4.2, 8.8}, {-18.6, 4.4, 10.8}, {0, 1, 0}, .35, .35, Buff, .05); s.Beam({-18.6, 4.4, 10.8}, {-17.2, 4.7, 11.6}, {0, 1, 0}, .28, .28, Buff, .05); s.Blob({-17.2, 4.7, 11.6}, {.3, .3, .22}, 14, Made(Surface::Lamp, 0x7BE0A0, .3));
	Painting side = PaintingOn(h, .5); side.lift = .03; for (double x : {-14.0, 2.0, 15.0}) for (double e : {1.0, -1.0}) { const V3 wing[] = {{x, 1.15, .14}, {x + e * .9, 1.52, .13}, {x + e * 2.0, 1.42, .09}, {x + e * 2.9, 1.06, .01}}; side.Line(s, wing, Trim); }
}

void Beluga(Shape &s)
{
	/* Sails without anybody on board since 2022: no bridge, only a mast that looks around. */
	const ShipPlan &p = PlanOf(Boat::Beluga);
	const Keel k{.length = 79.6, .beam = 10.6, .draught = 2.9, .edge = 3.5, .bow = 2.1, .stern = .2, .rake = .4, .over = 2.2, .fore = 20, .aft = 9, .closed = .25, .wall = .9, .full = .55};
	k.Skin(s, {.line = Livery, .body = White, .top = Livery, .deck = DeckBlue, .boot = .35, .line_high = .9, .top_high = .3}); k.Raise(s, 25.5, 40, 1.6, White, Trim, White); k.Raise(s, -40, -22.5, .9, White, Trim, White);
	for (const Hold &h : p.holds) Hatch(s, h.x0, h.x1, h.half, h.z, .8, DeckBlue.Times(.9));
	{ Hull m; m.levels = {{5.9, 33.4, 30.0, 1.5, .7}, {8.4, 33.0, 30.8, .8, .4}, {11.3, 32.7, 31.4, .5, .25}}; m.Skin(s, [](double) { return Livery; }); for (double z : {7.4, 9.4}) { s.Beam({32.4, -2.0 + (z - 7.4) * .3, z}, {32.4, 2.0 - (z - 7.4) * .3, z}, {1, 0, 0}, .30, .22, White, .05); for (double e : {1.0, -1.0}) s.Blob({32.6, e * (1.95 - (z - 7.4) * .3), z}, {.34, .26, .26}, 14, Black); } }
	Mast(s, {32.0, 0, 11.3}, 2.3, .09, White); RadarFoot(s, p.radars[0] + V3{0, 0, 0}, 11.2); RadarFoot(s, p.radars[1], 5.2);
	/* Batteries under long covers, and winches that work alone. */
	for (double y : {-2.3, 2.3}) { s.Box({-35.5, y - 1.7, 4.0}, {-25.5, y + 1.7, 5.4}, White, .15); for (int i = 0; i < 7; i++) s.Box({-34.8 + i * 1.35, y - 1.72, 4.5}, {-34.0 + i * 1.35, y + 1.72, 5.0}, Grey, .03); s.Box({-34.6, y - 1.3, 5.40}, {-26.4, y + 1.3, 5.45}, Solar, .01); }
	s.Box({-38.4, -.1, 4.1}, {-36.4, .1, 6.6}, Livery, .04); for (double e : {1.0, -1.0}) { Winch(s, {35.2, e * 1.4, 6.4}, 0, .8); Bitts(s, {28.4, e * 3.4, 5.9}, 0, .9); Bitts(s, {-38.0, e * 3.0, 4.4}, 0, .9); }
	/* The face of a beluga, which smiles. */
	const Painting side = Close(k, 0.3); Painting over = side; over.lift = side.lift + .03;
	{ const V3 smile[] = {{38.0, 2.55, .03}, {36.2, 2.15, .10}, {34.0, 2.18, .11}, {32.2, 2.75, .03}}; side.Line(s, smile, Livery); side.Spot(s, {32.6, 3.55, 0}, .42, .42, Black, 0, 20); over.Spot(s, {32.75, 3.70, 0}, .13, .13, White, 0, 12); }
	for (int i = 0; i < 4; i++) { const double x = 20 - i * 12.0; std::vector<V3> wave; for (int j = 0; j <= 20; j++) wave.push_back({x - j * .55, 2.35 + .22 * std::sin(j * .55), .09 * std::sin(Pi * (.03 + j / 21.3)) + .01}); side.Line(s, wave, Livery); }
	Anchor(s, k, 36.6, 4.4, 1.0); DepthMarks(s, side, -33, 1.5, 3.2); ShipFlag(s, {-38.8, 0, 4.6}, 2.8, 2.4);
}

void FlyingFish(Shape &s)
{
	/* Ferry of 2028 that stands on two foils while it sails. In the harbour it lies on its hull. 20 m. */
	const ShipPlan &p = PlanOf(Boat::FlyingFish);
	Hull h; h.step = .25; h.levels = {{-.30, 8.0, -9.0, .5, .3}, {.05, 9.0, -9.5, 1.35, 1.0}, {.5, 9.6, -9.7, 1.75, 1.45}, {1.1, 9.8, -9.7, 1.9, 1.6}}; h.Skin(s, [](double z) { return z < .1 ? Below : z < .45 ? White : Livery; });
	s.Box({-9.3, -1.55, 1.06}, {-6.9, 1.55, 1.13}, Teak, .02); { Hull d; d.levels = {{1.08, 9.72, -9.6, 1.84, 1.55}, {1.12, 9.7, -9.6, 1.82, 1.55}}; d.Skin(s, [](double) { return White; }); }
	Hull c; c.step = .25; c.levels = {{1.10, 6.9, -6.6, 1.62, .9}, {1.65, 6.4, -6.6, 1.62, .9}, {2.6, 3.9, -6.5, 1.45, .8}}; c.Top(.35, .7, 7, 1.0); c.Skin(s, [](double z) { return z > 2.62 ? Trim : z > 1.5 ? colour::Glass : White; }); c.Band(s, 1.44, 1.52, .02, Livery); for (double e : {1.0, -1.0}) for (int i = 0; i < 6; i++) c.Side(s, e, -5.3 + i * 1.75, -5.22 + i * 1.75, 1.55, 2.58, 0, .02, White);
	s.Box({-5.6, -.9, 2.96}, {-1.2, .9, 3.0}, Solar, .01); RadarFoot(s, p.radars[0], 2.9); s.Bar({.2, 0, 2.9}, {.2, 0, 4.7}, .05, .03, 8, White);
	/* Foils and their legs. */
	for (const auto &[x, half] : {std::pair{4.2, 2.6}, {-7.4, 2.2}}) { for (double e : {1.0, -1.0}) s.Box({x - .16, e * .95 - .05, -1.06}, {x + .16, e * .95 + .05, .2}, Grey, .03); s.Box({x - .28, -half, -1.12}, {x + .28, half, -1.03}, Grey, .035); } s.Blob({-7.4, 0, -1.02}, {.55, .15, .15}, 14, Black);
	/* Its wings. */
	Painting side = PaintingOn(h, .2); side.lift = .02; for (int i = 0; i < 5; i++) { const V3 ray[] = {{5.4, .66, .05}, {3.2 - i * .1, .60 + i * .075, .05}, {.9 - i * .55, .55 + i * .11, .008}}; side.Line(s, ray, Trim); } side.Spot(s, {7.2, .80, 0}, .15, .13, White, 0, 14); { Painting over = side; over.lift = .035; over.Spot(s, {7.25, .80, 0}, .07, .07, Black, 0, 12); }
	for (double e : {1.0, -1.0}) { std::vector<V3> rail; for (int i = 0; i <= 2; i++) rail.push_back({-9.2 + i * 1.1, e * 1.5, 1.13}); Railing(s, rail, .9, White, 2); } ShipFlag(s, {-9.4, 0, 1.1}, 1.5, 1.2);
}

void Bowhead(Shape &s)
{
	/* For bulk, of 2032, with three stiff sails that take a part of the work. */
	const ShipPlan &p = PlanOf(Boat::Bowhead); const Keel k = OceanHull(7.4, 1.0);
	k.Skin(s, {.top = Trim, .deck = DeckBlue, .boot = .9, .line_high = .45, .top_high = 1.0}); k.Raise(s, 81.5, 93, 1.8, Trim, DeckBlue, White); DeckRails(s, k, 81.8, 90.6, 1.8, 1.1, White);
	for (const Hold &h : p.holds) { Hatch(s, h.x0, h.x1, h.half, h.z, 1.1, DeckBlue.Times(.88)); for (double e : {1.0, -1.0}) Vent(s, {h.x1 + 2.2, e * 9, h.z}, .36, 1.4, 0); }
	for (const ShipPlan::Wind &w : p.sails) s.Lathe({w.at.x, w.at.y, 6.3}, {{2.6, 0}, {2.6, .5}, {1.7, w.at.z - 6.3 - .25}, {1.7, w.at.z - 6.3}, {0, w.at.z - 6.3}}, 30, White);
	SternHouse(s, -79, -62.5, 10.4, 6.5, 5, 2.75, 1.6, DeckBlue, false); DeckHouse(s, {.x0 = -87, .x1 = -77.5, .half = 7.0, .z = 6.5, .high = 8.6, .round = 1.2, .window = 0, .doors = true, .roof = DeckBlue}); Funnels(s, p); RadarFoot(s, p.radars[0], 23.8); Mast(s, {-68, 0, 23.4}, 5.8, .3, White);
	for (double y : {-5.4, 5.4}) s.Box({-85.6, y - 1.4, 15.25}, {-79.4, y + 1.4, 15.32}, Solar, .01);
	for (double e : {1.0, -1.0}) { LifeBoat(s, {-82.5, e * 8.5, 11.0}, 8.4, true, e); Bitts(s, {-88, e * 8, 6.6}, 0, 1.7); Bitts(s, {84, e * 5.6, 10.1}, 0, 1.7); Winch(s, {86.6, e * 2.2, 10.2}, 0, 1.7); } Rings(s, 10.8, 8.0, {-66}, .45);
	/* A bowhead has a white chin and a mouth like a bow. */
	const Painting side = Close(k, 1.1); { const V3 mouth[] = {{87.0, 3.2, .05}, {82, 5.0, .30}, {75, 5.7, .36}, {67, 5.0, .30}, {61.5, 3.0, .05}}; side.Line(s, mouth, Trim); for (int i = 0; i < 9; i++) { const double x = 83 - i * 2.1, t = (x - 74.5) / 10; const V3 plate[] = {{x, 4.9 - t * t * 1.2, .10}, {x - .2, 2.2, .05}}; side.Line(s, plate, Trim); } side.Spot(s, {59.5, 3.1, 0}, .8, .55, Trim, 0, 20); Painting over = side; over.lift = side.lift + .03; over.Spot(s, {59.7, 3.1, 0}, .36, .36, Black, 0, 16); }
	DepthMarks(s, side, -80, 1.6, 5.8); DepthMarks(s, side, 0, 1.6, 4.0); PilotDoor(s, side, -44, 4.6); Anchor(s, k, 88, 6.6, 2.0); ShipFlag(s, {-91, 0, 7.6}, 5.5, 5.2);
}

void Marlin(Shape &s)
{
	/* Tanker of 2034: two cylinders that the wind pushes while they turn, and round tanks with its own fuel behind the bridge. */
	const ShipPlan &p = PlanOf(Boat::Marlin);
	const Keel k{.length = 125.6, .beam = 17.4, .draught = 5.7, .edge = 5.0, .bow = 2.0, .stern = .4, .rake = 1.0, .over = 3.5, .fore = 30, .aft = 17, .closed = .35, .wall = .3, .full = .4};
	k.Skin(s, {.top = Trim, .deck = Sea, .boot = .6, .line_high = .3, .top_high = .6}); k.Raise(s, 48, 63, 2.0, Livery, Sea, White); DeckRails(s, k, 48.4, 60, 2.0, 1.0, White); DeckRails(s, k, -61, 47.6, 0, 1.0, White);
	TankLids(s, -22, 46, 5.8, 4.7, .95, 7); DeckPipes(s, 5.4, 32.6, 4.7, 7.8, .22, 4); DeckPipes(s, -22, -1.4, 4.7, 7.6, .22, 4); for (double e : {3.3, -3.3}) s.Bar({-1.4, e, 5.25}, {5.4, e, 5.25}, .22, .22, 12, White);
	for (const ShipPlan::Wind &w : p.sails) s.Lathe({w.at.x, w.at.y, 4.6}, {{2.5, 0}, {2.5, .4}, {1.9, w.at.z - 4.6 - .2}, {1.9, w.at.z - 4.6}, {0, w.at.z - 4.6}}, 30, White);
	SternHouse(s, -38.5, -26.0, 7.5, 4.7, 5, 2.7, 1.4, Sea, false); Funnels(s, p); RadarFoot(s, p.radars[0], 21.6); Mast(s, {-30.4, 0, 21.4}, 3.9, .22, White);
	for (double e : {1.0, -1.0}) { /* Each tank lies on two saddles. */ const Placed q(s, FaceForward(s.at.Moved({-55.0, e * 4.0, 8.4}))); s.Lathe({0, 0, 0}, {{0, 0}, {1.2, .15}, {2.3, .8}, {3.0, 1.9}, {3.1, 2.6}, {3.1, 11.2}, {3.0, 11.9}, {2.3, 13.0}, {1.2, 13.65}, {0, 13.8}}, 36, White); for (double z : {3.4, 10.0}) s.Lathe({0, 0, z}, {{3.11, 0}, {3.16, .02}, {3.16, .48}, {3.11, .5}}, 36, Livery); }
	for (double e : {1.0, -1.0}) { for (double x : {-51.4, -44.8}) s.Box({x - .3, e * 4.0 - 2.6, 4.7}, {x + .3, e * 4.0 + 2.6, 6.6}, Grey, .05); LifeBoat(s, {-35.0, e * 7.7, 12.6}, 7.2, true, e); Bitts(s, {51.5, e * 4.6, 8.0}, 0, 1.4); Bitts(s, {-58.5, e * 4.6, 5.0}, 0, 1.4); } s.Box({-52, -.5, 11.5}, {-41, .5, 11.62}, Teak, .01); for (double e : {.45, -.45}) { std::vector<V3> v; for (int i = 0; i <= 6; i++) v.push_back({-52 + i * 1.83, e, 11.62}); Railing(s, v, 1.0, White, 2); } for (double x : {-51.0, -46.5, -42.0}) s.Bar({x, 0, 4.7}, {x, 0, 11.5}, .09, .09, 8, White);
	Rings(s, 7.85, 6.2, {-29}, .4); Winch(s, {54, 0, 8.2}, 0, 1.6); Anchor(s, k, 55, 5.2, 1.6); Mast(s, {57.5, 0, 8.6}, 7, .18, White);
	const Painting side = Close(k, 0.7); Fish(s, side, 36, 2.1, 9.5, .0, Trim, .5, true); { Painting over = side; over.lift = side.lift + .03; over.Spot(s, {39.7, 2.25, 0}, .15, .15, Black, 0, 14); } DepthMarks(s, side, -54, 1.0, 3.8); PilotDoor(s, side, -12, 2.4);
	ShipFlag(s, {-61, 0, 5.6}, 4.4, 4.0);
}

void StiffSail(Shape &s)
{
	/* 25 m high. Its front looks to +x. It bends a little, and its flap behind more. */
	const double chord = 9;
	auto wing = [&](double x0, double x1, double thick, double shift, const Paint &paint) {
		constexpr int N = 22; std::vector<V3> ring; for (int i = 0; i < N; i++) { const double a = 2 * Pi * i / N, c = .5 + .5 * std::cos(a), y = std::sin(a) * thick * std::sqrt(std::max(.04, c)) + shift * (1 - 4 * (c - .5) * (c - .5)); ring.push_back({x1 + (x0 - x1) * c, y, 0}); }
		auto lerp = [&](double z, double k) { std::vector<V3> v = ring; for (V3 &p : v) { p.x = p.x * k; p.z = z; } return v; };
		const double zs[] = {.6, 8.5, 8.7, 16.6, 16.8, 24.6}; const double ks[] = {1, 1, 1, .98, .98, .92};
		for (int j = 0; j < 5; j++) { const std::vector<V3> a = lerp(zs[j], ks[j]), b = lerp(zs[j + 1], ks[j + 1]); for (int i = 0; i < N; i++) { const int q = (i + 1) % N, r = (i + N - 1) % N, t = (i + 2) % N; const V3 up{0, 0, 1}, n0 = Norm(Cross(a[q] - a[r], up)), n1 = Norm(Cross(a[t] - a[i], up)); Facing(s, a[i], a[q], b[q], b[i], n0, n1, n1, n0, j % 2 ? Grey : j == 2 ? Livery : paint); } }
		for (double z : {.6, 24.6}) { const std::vector<V3> v = lerp(z, z > 1 ? .92 : 1); const V3 n{0, 0, z > 1 ? 1.0 : -1.0}, m{(v[0].x + v[N / 2].x) / 2, shift, z}; for (int i = 0; i < N; i++) Facing(s, m, v[i], v[(i + 1) % N], v[(i + 1) % N], n, n, n, n, Trim); }
	};
	wing(chord * .55, -chord * .12, .75, .35, White); wing(-chord * .16, -chord * .50, .38, .30, Trim);
	s.Lathe({0, 0, 0}, {{1.5, 0}, {1.5, .3}, {.9, .6}, {0, .6}}, 24, Grey); for (double z : {8.6, 16.7}) s.Box({-3.2, .1, z - .12}, {.8, .5, z + .12}, Grey, .04); s.Blob({1.8, .35, 24.75}, {.2, .2, .2}, 10, Made(Surface::Lamp, 0xE8402E, .3));
}

void RotorSail(Shape &s)
{
	/* A cylinder of 17 m. The line that winds around it shows that it turns. */
	constexpr double R = 1.55, H = 16.2; constexpr int N = 40, M = 48;
	s.Lathe({0, 0, 0}, {{1.7, 0}, {1.7, .25}, {R, .3}, {R, H}}, N, White); s.Lathe({0, 0, H - .05}, {{R, 0}, {2.3, .05}, {2.35, .15}, {2.3, .28}, {1.2, .42}, {0, .46}}, N, Trim); s.Lathe({0, 0, .28}, {{R + .01, 0}, {R + .05, .03}, {R + .05, .7}, {R + .01, .73}}, N, Trim);
	for (int start = 0; start < 2; start++) for (int i = 0; i < M; i++) { const double a = Pi * start + i * 2 * Pi * 1.25 / M, b = Pi * start + (i + 1) * 2 * Pi * 1.25 / M, z0 = 1.3 + i * 12.6 / M, z1 = 1.3 + (i + 1) * 12.6 / M, r = R + .03; auto q = [&](double t, double z) { return V3{r * std::cos(t), r * std::sin(t), z}; }; auto n = [](double t) { return V3{std::cos(t), std::sin(t), 0}; }; Facing(s, q(a, z0), q(b, z1), q(b, z1 + 1.1), q(a, z0 + 1.1), n(a), n(b), n(b), n(a), Livery); }
	s.Blob({0, 0, H + .42}, {.18, .18, .18}, 10, Made(Surface::Lamp, 0xE8402E, .3));
}

} // namespace

void MakeShipNew(Shape &s, int i)
{
	switch (i) {
		case piece::PORPOISE: Porpoise(s); break;
		case piece::PILCHARD: Pilchard(s); break;
		case piece::SWORDFISH: Swordfish(s); break;
		case piece::MANATEE: Manatee(s); break;
		case piece::FIN_WHALE: FinWhale(s); break;
		case piece::PETREL: Petrel(s); break;
		case piece::KITTIWAKE: Kittiwake(s); break;
		case piece::BELUGA: Beluga(s); break;
		case piece::FLYING_FISH: FlyingFish(s); break;
		case piece::BOWHEAD: Bowhead(s); break;
		case piece::MARLIN: Marlin(s); break;
		case piece::STIFF_SAIL: StiffSail(s); break;
		default: RotorSail(s); break;
	}
}

} // namespace rv::art
