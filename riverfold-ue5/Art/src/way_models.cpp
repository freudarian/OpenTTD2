// Riverfold: pieces of beams and guideways. x lies along the track, y to the left, and z = 0 is where the top of rails would be.
#include "hull.h"
#include "rail_kit.h"
#include "rvart/way.h"

namespace rv::art {

namespace {

using namespace colour;
const Paint Concrete = Made(Surface::Stone, 0xE4DACA, .85), Block = Made(Surface::Stone, 0xBFB4A3, .92), Worn = Made(Surface::Stone, 0xC2B7A6, .75), Steel = Made(Surface::Metal, 0xA3A7A8, .35), Dark = Made(Surface::Metal, 0x3A4048, .5), Power = Made(Surface::Metal, 0xD8974E, .35), Red = Made(Surface::Plain, 0xC5412F, .5), Yellow = Made(Surface::Plain, 0xE9B53A, .6), Paintwork = Made(Surface::Metal, 0xDCE3E2, .42), Copper = Made(Surface::Metal, 0xD08350, .3), Glow = Made(Surface::Lamp, 0x9FE3E6, .35), RedLamp = Made(Surface::Lamp, 0xE8402E, .3);

/** Block of concrete that holds the beam, with bolts and a bit of green beside it. */
void Foot(Shape &s)
{
	Random r(9000);
	for (double k : {-1.0, 1.0}) {
		s.Box({-.34, std::min(k * .20, k * .78), -.50}, {.34, std::max(k * .20, k * .78), -.17}, Block, .03);
		s.Box({-.20, std::min(k * .26, k * .60), -.18}, {.20, std::max(k * .26, k * .60), -.145}, Steel, .008);
		s.Beam({0, k * .285, .02}, {0, k * .56, -.15}, {1, 0, 0}, .05, .05, Steel, .008);
		for (double x : {-.13, .13}) s.Lathe({x, k * .50, -.15}, {{.035, 0}, {.035, .03}, {.018, .031}, {.018, .06}, {0, .062}}, 6, Dark);
		if (k > 0) for (int i = 0; i < 7; i++) { const double a = r.In(0, 2 * Pi), l = r.In(.12, .22); const V3 at{.40 + r.Around(.05), k * (.55 + r.Around(.15)), -.29}; Leaf(s, at, Norm(V3{std::cos(a) * .4, std::sin(a) * .4, 1}), {std::cos(a), std::sin(a), 0}, l, .035, Green); }
	}
	/* Cable in a duct on one side. */
	s.Bar({.34, -.62, -.24}, {.50, -.95, -.28}, .025, .025, 7, Dark);
}
void Saddle(Shape &s)
{
	/* On a bridge and in a tunnel: a cradle of steel on the deck. */
	s.Box({-.25, -.92, -.36}, {.25, .92, -.24}, Dark, .015);
	for (double k : {-1.0, 1.0}) {
		for (double x : {-.18, .18}) {
			const V3 rib[] = {{0, k * .285, -.25}, {0, k * .82, -.25}, {0, k * .40, .06}, {0, k * .285, .06}};
			const Placed placed(s, s.at.Moved({x, 0, 0}));
			std::vector<V3> o(rib, rib + 4);
			if (k < 0) std::reverse(o.begin(), o.end());
			s.Plate(o, -.018, .018, Steel);
		}
		s.Box({-.22, k * .84 - .05, -.245}, {.22, k * .84 + .05, -.21}, Yellow, .006);
		s.Lathe({0, k * .66, -.24}, {{.05, 0}, {.05, .04}, {.02, .041}, {.02, .08}, {0, .082}}, 6, Copper);
	}
}
void Joint(Shape &s)
{
	/* Fingers of steel, and a number on the side. */
	for (int i = 0; i < 6; i++) { const double y = -.25 + i * .10; s.Box({(i % 2 ? -.02 : -.16), y - .038, .385}, {(i % 2 ? .16 : .02), y + .038, .408}, Steel, .004); }
	for (double k : {-1.0, 1.0}) {
		s.Box({-.05, std::min(k * .35, k * .372), -.30}, {.05, std::max(k * .35, k * .372), .185}, Steel, .006);
		s.Box({.30, std::min(k * .355, k * .372), .275}, {.62, std::max(k * .355, k * .372), .355}, Red, .004);
		for (double x : {.37, .46, .55}) s.Box({x - .02, std::min(k * .365, k * .377), .29}, {x + .02, std::max(k * .365, k * .377), .34}, White, .002);
	}
}
void Stripes(Shape &s, double x, double half, double z0, double z1, int count)
{
	for (int i = 0; i < count; i++) { const double y0 = -half + i * 2 * half / count, y1 = y0 + 2 * half / count; s.Box({x - .05, y0 + .001, z0}, {x + .06, y1 - .001, z1}, i % 2 ? White : Red, .012); }
}
void BeamEnd(Shape &s)
{
	/* A buffer that rides up the end of the beam. */
	s.Box({-.30, -.52, -.45}, {.75, .52, .30}, Block, .04);
	s.Box({-.95, -.30, .39}, {-.06, .30, .46}, Dark, .02);
	for (double k : {-1.0, 1.0}) { s.Beam({-.80, k * .26, .50}, {.05, k * .26, 1.15}, {0, 1, 0}, .09, .12, Dark, .012); s.Beam({.62, k * .30, .28}, {.02, k * .30, 1.05}, {0, 1, 0}, .10, .13, Dark, .012); }
	Stripes(s, .02, 1.05, .82, 1.22, 7);
	for (double k : {-1.0, 1.0}) { const Placed placed(s, FaceForward(s.at.Moved({-.05, k * .62, 1.02}).Turned(Pi))); s.Lathe({0, 0, 0}, {{.15, 0}, {.15, .05}, {.09, .06}, {.09, .20}, {.17, .21}, {.17, .27}, {0, .28}}, 18, Steel); }
	s.Bar({.06, 0, 1.20}, {.06, 0, 1.62}, .03, .03, 8, Dark);
	{ const Placed back(s, s.at.Moved({.06, 0, 1.70}).Turned(Pi)); RoundLamp(s, {.05, 0, 0}, .11, .12, Dark, RedLamp); }
	Random r(9010);
	for (int i = 0; i < 16; i++) { const double a = r.In(0, 2 * Pi), x = .75 + r.In(0, .25), y = r.Around(.6), l = r.In(.18, .36); Leaf(s, {x, y, -.3}, Norm(V3{std::cos(a) * .5, std::sin(a) * .5, 1}), {std::cos(a), std::sin(a), 0}, l, .045, i % 3 ? Green : DeepGreen); }
}
void SwitchBeam(Shape &s)
{
	/* 2 m of a hollow beam of steel. Links like this follow each other through a switch. */
	s.Box({-1.0, -.30, -.06}, {1.0, .30, .385}, Paintwork, .015);
	s.Box({-1.0, -.36, .15}, {1.0, .36, .37}, Paintwork, .02);
	s.Box({-1.0, -.30, .36}, {1.0, .30, .40}, Worn, .010);
	for (double k : {-1.0, 1.0}) {
		s.Box({-1.0, std::min(k * .35, k * .39), .205}, {1.0, std::max(k * .35, k * .39), .245}, Power, .005);
		for (double x : {-.66, 0.0, .66}) s.Box({x - .02, std::min(k * .29, k * .345), -.05}, {x + .02, std::max(k * .29, k * .345), .16}, Paintwork.Times(.85), .006);
		s.Box({-.45, std::min(k * .295, k * .305), .0}, {-.21, std::max(k * .295, k * .305), .10}, Yellow, .002);
	}
	for (double x : {-.97, .97}) s.Box({x - .03, -.37, -.05}, {x + .03, .37, .38}, Dark, .006);
	/* Rollers across the track. */
	s.Box({-.30, -.42, -.14}, {.30, .42, -.05}, Dark, .012);
	for (double y : {-.46, .46}) for (double x : {-.16, .16}) { const Placed placed(s, FaceForward(s.at.Moved({x, y, -.10}))); s.Lathe({0, 0, -.05}, {{0, 0}, {.075, 0}, {.075, .10}, {0, .10}}, 16, Steel); }
}
void LiftBeam(Shape &s)
{
	/* 1 m, stretched along x. It comes up out of the ground. */
	s.Box({-.5, -.30, -.42}, {.5, .30, .20}, Paintwork.Times(.8), .004);
	s.Box({-.5, -.36, .15}, {.5, .36, .385}, Paintwork, .010);
	s.Box({-.5, -.30, .37}, {.5, .30, .40}, Worn, .006);
	for (double k : {-1.0, 1.0}) { s.Box({-.5, std::min(k * .355, k * .375), .205}, {.5, std::max(k * .355, k * .375), .245}, Power, .004); for (int i = 0; i < 4; i++) s.Box({-.42 + i * .25, std::min(k * .355, k * .366), .29}, {-.30 + i * .25, std::max(k * .355, k * .366), .345}, i % 2 ? Red : White, .002); }
}
void SlotRim(Shape &s)
{
	/* Rim of the slot. z = 0 is its top. */
	for (double k : {-1.0, 1.0}) {
		s.Box({-.5, std::min(k * .385, k * .47), -.06}, {.5, std::max(k * .385, k * .47), .004}, Steel, .004);
		s.Box({-.5, std::min(k * .48, k * .60), -.06}, {.5, std::max(k * .48, k * .60), 0}, Yellow, .003);
	}
}
void Coils(Shape &s)
{
	/* 3 m of coils that lie in the guideway. */
	for (double k : {-1.0, 1.0}) for (int i = 0; i < 5; i++) {
		const double x = -1.2 + i * .6, y = k * .79;
		s.Box({x - .27, y - .25, -.02}, {x + .27, y + .25, .004}, Dark.Times(1.25), .003);
		/* A copper turn, seen through the lid. */
		for (double e : {-1.0, 1.0}) { s.Box({x - .21, y + e * .185 - .014, 0}, {x + .21, y + e * .185 + .014, .0065}, Copper, .001); s.Box({x + e * .196 - .014, y - .17, 0}, {x + e * .196 + .014, y + .17, .0065}, Copper, .001); }
		s.Box({x - .06, y - .035, 0}, {x + .06, y + .035, .0065}, Glow, .001);
	}
	s.Box({-.012, -1.18, -.02}, {.012, 1.18, .003}, Block.Times(.7), .001); // Joint between two slabs.
	for (double x : {-1.0, 1.0}) for (double y : {-.32, .32}) s.Lathe({x, y, -.01}, {{.045, 0}, {.045, .014}, {.025, .015}, {0, .015}}, 6, Steel);
}
void GlideSaddle(Shape &s)
{
	s.Box({-.35, -1.20, -.40}, {.35, 1.20, -.30}, Dark, .015);
	for (double k : {-1.0, 1.0}) { s.Box({-.24, k * 1.03 - .10, -.31}, {.24, k * 1.03 + .10, -.17}, Steel, .02); s.Box({-.28, k * 1.13 - .05, -.32}, {.28, k * 1.13 + .05, -.265}, Yellow, .006); }
}
void GlideEnd(Shape &s)
{
	/* The guideway curls up, and holds a cushion. */
	s.Box({-.10, -1.40, -.50}, {1.30, 1.40, .06}, Block, .05);
	constexpr int N = 8;
	auto at = [](double a, double r) { return V3{.15 + r * std::sin(a), 0, .75 - r * std::cos(a) + .02}; };
	for (int i = 0; i < N; i++) { const double a = Pi * .42 * i / N, b = Pi * .42 * (i + 1) / N; const V3 p = at((a + b) / 2, .73), d = at(b, .73) - at(a, .73); s.Beam(p - d * .52, p + d * .52, {0, 1, 0}, 2.50, .10, i % 2 ? White : Red, .012); }
	for (double y : {-.75, .75}) { s.Beam({1.15, y, .02}, {.86, y, .75}, {0, 1, 0}, .14, .14, Dark, .015); }
	for (double y : {-.62, .62}) { const Placed placed(s, FaceForward(s.at.Moved({.80, y, .82}).Turned(Pi))); s.Lathe({0, 0, -.1}, {{.26, 0}, {.29, .10}, {.29, .30}, {.22, .42}, {0, .47}}, 22, Dark); }
	s.Bar({1.0, 0, .05}, {1.0, 0, 1.30}, .035, .03, 8, Dark);
	{ const Placed back(s, s.at.Moved({1.0, 0, 1.38}).Turned(Pi)); RoundLamp(s, {.05, 0, 0}, .12, .12, Dark, RedLamp); }
	for (double k : {-1.0, 1.0}) { s.Lathe({.95, k * 1.12, .05}, {{.17, 0}, {.20, .24}, {.21, .25}, {.17, .27}, {0, .24}}, 16, Clay); Random r(9020 + (k > 0)); for (int i = 0; i < 18; i++) { const double a = r.In(0, 2 * Pi), l = r.In(.14, .26); Leaf(s, {.95 + .08 * std::cos(a), k * 1.12 + .08 * std::sin(a), .28}, Norm(V3{std::cos(a) * .7, std::sin(a) * .7, 1}), {std::cos(a), std::sin(a), 0}, l, .06, i % 3 ? Green : DeepGreen); if (i % 4 == 0) Bloom(s, V3{.95 + .16 * std::cos(a), k * 1.12 + .16 * std::sin(a), .28 + l * .9}, Norm(V3{std::cos(a), std::sin(a), 1}), .055, i % 8 ? White : Yellow); } }
}
void Stud(Shape &s)
{
	/* A lamp that shows where the way goes. */
	const Paint lens = Made(Surface::Lamp, 0xFFFFFF, .3, true);
	s.Lathe({0, 0, -.02}, {{.13, 0}, {.13, .030}, {.10, .036}, {0, .036}}, 20, Steel);
	s.Lathe({0, 0, .014}, {{.085, 0}, {.075, .012}, {.04, .018}, {0, .020}}, 18, lens);
}
void Edge(Shape &s)
{
	/* 1 m along the track, where a road crosses a guideway: a ramp of steel on each side, and grooves against slipping. */
	for (double k : {-1.0, 1.0}) {
		s.Beam({-.5, k * 1.40, -.035}, {.5, k * 1.40, -.035}, {0, 1, 0}, .20, .06, Steel, .012);
		s.Box({-.5, std::min(k * 1.50, k * 1.64), -.06}, {.5, std::max(k * 1.50, k * 1.64), -.012}, Yellow, .004);
	}
	for (int i = 0; i < 3; i++) s.Box({-.35 + i * .35 - .02, -.42, -.01}, {-.35 + i * .35 + .02, .42, .006}, Steel, .002);
}
void WayFloor(Shape &s)
{
	/* 3 m of the floor of a depot, with a groove for the track. z = 0 is where rails would be. */
	const Paint floor = Made(Surface::Stone, 0xD6CFC2, .5), tile = Made(Surface::Stone, 0xBDB5A7, .55);
	for (double k : {-1.0, 1.0}) {
		s.Box({-1.5, std::min(k * 1.62, k * 3.12), -.42}, {1.5, std::max(k * 1.62, k * 3.12), -.06}, floor, .006);
		s.Box({-1.5, std::min(k * 1.64, k * 1.74), -.07}, {1.5, std::max(k * 1.64, k * 1.74), -.054}, Yellow, .003);
		for (int i = 0; i < 3; i++) s.Box({-1.5 + i + .02, std::min(k * 1.82, k * 3.06), -.07}, {-.5 + i - .02, std::max(k * 1.82, k * 3.06), -.052}, tile, .004);
		s.Box({-1.5, std::min(k * 1.56, k * 1.62), -.42}, {1.5, std::max(k * 1.56, k * 1.62), -.08}, Dark, .004);
	}
	/* Tools on a trolley. */
	s.Box({-.5, 2.30, .10}, {.4, 2.75, .16}, Red, .02); s.Box({-.5, 2.30, .55}, {.4, 2.75, .62}, Red, .02);
	for (double x : {-.46, .36}) for (double y : {2.34, 2.71}) { s.Bar({x, y, -.02}, {x, y, .60}, .015, .015, 6, Dark); s.Blob({x, y, .0}, {.05, .03, .05}, 8, Dark); }
	s.Box({-.3, 2.38, .62}, {-.02, 2.66, .78}, Yellow, .015); s.Lathe({.2, 2.5, .62}, {{.08, 0}, {.08, .16}, {.03, .20}, {.03, .24}, {0, .24}}, 12, Steel);
}
void PowerHut(Shape &s)
{
	/* Feeds the track: a small house with coils behind a fence. x is its front. */
	const Paint wall = Made(Surface::Plaster, 0xF4EBD9, .85), roof = Made(Surface::Metal, 0x7E8E93, .45), door = Made(Surface::Metal, 0x3F7A72, .5);
	s.Box({-1.6, -2.4, -.5}, {1.6, 2.4, .10}, Block, .03);
	s.Box({-1.35, -2.2, .10}, {1.0, .3, 2.55}, wall, .03);
	s.Box({-1.55, -2.42, 2.54}, {1.25, .52, 2.68}, roof, .03); s.Box({-1.45, -2.32, 2.68}, {1.15, .42, 2.76}, roof.Times(1.15), .03);
	s.Box({.985, -1.75, .16}, {1.04, -.85, 2.20}, door, .015); s.Box({1.03, -1.62, 1.45}, {1.05, -.98, 1.95}, door.Times(.7), .006);
	for (int i = 0; i < 6; i++) s.Box({1.045, -1.58, 1.50 + i * .07}, {1.06, -1.02, 1.53 + i * .07}, door.Times(1.2), .004);
	{ const V3 tri[] = {{0, -.17, -.12}, {0, .17, -.12}, {0, 0, .18}}; const Placed placed(s, s.at.Moved({1.04, -1.30, 1.15})); s.Plate(tri, 0, .02, Yellow); s.Beam({.025, .03, .10}, {.025, -.03, .0}, {1, 0, 0}, .01, .03, Dark, .001); s.Beam({.025, -.03, .0}, {.025, .03, -.02}, {1, 0, 0}, .01, .03, Dark, .001); s.Beam({.025, .03, -.02}, {.025, -.01, -.10}, {1, 0, 0}, .01, .03, Dark, .001); }
	s.Box({.985, -.55, 1.25}, {1.02, .05, 1.95}, White, .01); s.Box({1.01, -.49, 1.31}, {1.03, .0, 1.89}, Light, .004);
	Lantern(s, {1.18, -1.30, 2.50}, .7);
	/* Transformer. */
	s.Box({-.80, .85, .10}, {.60, 1.95, .24}, Dark, .02); s.Box({-.70, .95, .24}, {.50, 1.85, 1.35}, door.Times(.9), .05);
	for (double k : {-1.0, 1.0}) for (int i = 0; i < 8; i++) s.Box({-.62 + i * .145, 1.40 + k * .45 - .02 + (k > 0 ? 0 : -.09), .34}, {-.58 + i * .145, 1.40 + k * .45 + .02 + (k > 0 ? .09 : 0), 1.24}, door.Times(.8), .006);
	for (double x : {-.48, -.10, .28}) { s.Lathe({x, 1.40, 1.35}, {{.06, 0}, {.11, .05}, {.06, .09}, {.11, .14}, {.06, .18}, {.11, .23}, {.05, .27}, {.05, .36}, {.08, .37}, {0, .44}}, 14, Copper); const V3 wire[] = {{x, 1.40, 1.76}, {x, 1.05, 1.98}, {x * .6, .45, 2.12}, {x * .5, .28, 2.10}}; s.Tube(wire, .016, .016, 6, Dark); }
	for (int i = 0; i <= 8; i++) { const double y = .62 + i * .21; s.Bar({1.35, y, .08}, {1.35, y, 1.25}, .016, .016, 6, Dark); }
	for (int i = 0; i <= 12; i++) s.Bar({-1.35 + i * .225, 2.28, .08}, {-1.35 + i * .225, 2.28, 1.25}, .016, .016, 6, Dark);
	for (double z : {.25, 1.12}) { s.Bar({1.35, .55, z}, {1.35, 2.30, z}, .02, .02, 6, Dark); s.Bar({-1.38, 2.28, z}, {1.36, 2.28, z}, .02, .02, 6, Dark); }
	Random r(9030);
	for (int i = 0; i < 40; i++) { const double y = r.In(-2.2, -1.9) + (i % 2 ? 1.95 : 0), a = r.In(0, 2 * Pi), l = r.In(.18, .34); Leaf(s, {1.30 + r.Around(.12), y + r.Around(.15), .08}, Norm(V3{std::cos(a) * .6, std::sin(a) * .6, 1}), {std::cos(a), std::sin(a), 0}, l, .07, i % 3 ? Green : DeepGreen); if (i % 5 == 0) Bloom(s, {1.32, y, .10 + l}, Norm(V3{1, .2, .8}), .06, i % 2 ? Yellow : White); }
}

} // namespace

void MakeWay(Shape &s, int i)
{
	switch (i) {
		case piece::BEAM_FOOT: Foot(s); break;
		case piece::BEAM_SADDLE: Saddle(s); break;
		case piece::BEAM_JOINT: Joint(s); break;
		case piece::BEAM_END: BeamEnd(s); break;
		case piece::SWITCH_BEAM: SwitchBeam(s); break;
		case piece::LIFT_BEAM: LiftBeam(s); break;
		case piece::BEAM_SLOT: SlotRim(s); break;
		case piece::GLIDE_COILS: Coils(s); break;
		case piece::GLIDE_SADDLE: GlideSaddle(s); break;
		case piece::GLIDE_END: GlideEnd(s); break;
		case piece::GLIDE_STUD: Stud(s); break;
		case piece::GLIDE_EDGE: Edge(s); break;
		case piece::WAY_FLOOR: WayFloor(s); break;
		default: PowerHut(s); break;
	}
}

} // namespace rv::art
