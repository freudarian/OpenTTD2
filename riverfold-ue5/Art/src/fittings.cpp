// Riverfold: windows, doors, chimneys and the small things on a house.
#include "kit.h"

namespace rv::art {

namespace {

using namespace colour;

const Paint TintedWood = Made(Surface::Wood, 0xFFFFFF, .6, true), Pot = Made(Surface::Tile, 0xC9704A, .8);

/** Bar around an opening, or around part of it. */
void Rim(Shape &s, double y0, double y1, double z0, double z1, double wide, double x0, double x1, const Paint &p, double bevel = .01)
{
	s.Box({x0, y0, z0}, {x1, y0 + wide, z1}, p, bevel);
	s.Box({x0, y1 - wide, z0}, {x1, y1, z1}, p, bevel);
	s.Box({x0 + .001, y0 + wide, z0}, {x1 - .003, y1 - wide, z0 + wide}, p, bevel);
	s.Box({x0 + .001, y0 + wide, z1 - wide}, {x1 - .003, y1 - wide, z1}, p, bevel);
}

/** Glass that fills an opening, with curtains that seem to hang behind it. */
void Pane(Shape &s, double y0, double y1, double z0, double z1, double x, uint32_t curtain)
{
	s.Quad({x, y0, z0}, {x, y1, z0}, {x, y1, z1}, {x, y0, z1}, Glass);
	if (curtain == 0) return;
	const Paint cloth = Made(Surface::Glass, curtain, .18);
	const double w = y1 - y0, h = z1 - z0, f = x + .004;
	for (double k : {-1.0, 1.0}) {
		const double e = k < 0 ? y0 : y1;
		for (int i = 0; i < 4; i++) { // Folds, lighter and darker, tied up halfway.
			const double a = e - k * w * .075 * i, b = e - k * w * .075 * (i + 1), c = e - k * w * .035 * i, d = e - k * w * .035 * (i + 1), m = z0 + h * .3;
			const Paint p = cloth.Times(i % 2 == 0 ? .95 : .7);
			const V3 q[] = {{f, a, z1}, {f, c, m}, {f, d, m}, {f, b, z1}}, u[] = {{f, c, m}, {f, a, z0}, {f, b, z0}, {f, d, m}};
			if (k < 0) { s.Quad(q[0], q[1], q[2], q[3], p); s.Quad(u[0], u[1], u[2], u[3], p); }
			else { s.Quad(q[3], q[2], q[1], q[0], p); s.Quad(u[3], u[2], u[1], u[0], p); }
		}
	}
	s.Quad({f + .002, y0, z1 - h * .12}, {f + .002, y1, z1 - h * .12}, {f + .002, y1, z1}, {f + .002, y0, z1}, cloth.Times(.85));
}

void Window(Shape &s, int kind)
{
	const V3 size = OpeningSize(Slot::Kind::Window);
	const double w = size.y / 2, h = size.z;
	constexpr uint32_t CURTAINS[] = {0xF3E8CF, 0xE8D9C8, 0xD98E73, 0xEDE6D2};
	Pane(s, -w, w, 0, h, -.17, CURTAINS[kind]);
	Rim(s, -w, w, 0, h, .07, -.24, -.09, Joinery);
	switch (kind) {
		case 0: { // Two leaves with a bar, and one part above. One leaf stands ajar.
			s.Box({-.2, -.045, .07}, {-.075, .045, h - .07}, Joinery);
			s.Box({-.2, -w + .07, h * .68}, {-.08, w - .07, h * .68 + .07}, Joinery);
			for (double k : {-1.0, 1.0}) s.Box({-.19, k * .245 - .185, h * .34}, {-.12, k * .245 + .185, h * .34 + .03}, Joinery, .006);
			Rim(s, -w - .10, w + .10, -.02, h + .10, .10, -.03, .045, Limestone, .015);
			break;
		}
		case 1: // Sliding window with twelve small panes, below a stone beam.
			s.Box({-.2, -w + .07, h * .5 - .035}, {-.07, w - .07, h * .5 + .035}, Joinery);
			for (double y : {-.145, .145}) s.Box({-.19, y - .013, .07}, {-.12, y + .013, h - .07}, Joinery, .005);
			for (double z : {h * .27, h * .75}) s.Box({-.185, -w + .07, z - .013}, {-.123, w - .07, z + .013}, Joinery, .005);
			for (int i = -3; i <= 3; i++) {
				const double a = i * .19 - .09, b = a + .18, lean = i * .018;
				const V3 q[] = {{0, a, h}, {0, b, h}, {0, b + lean + .012 * (i > 0), h + (i == 0 ? .31 : .25)}, {0, a + lean, h + (i == 0 ? .31 : .25)}};
				s.Plate(q, -.04, i == 0 ? .075 : .05, i == 0 ? Limestone : i % 2 == 0 ? RedBrick : RedBrick.Times(.85));
			}
			break;
		case 2: { // Small panes in lead, in an oak frame.
			s.Box({-.2, -.035, .07}, {-.08, .035, h - .07}, Joinery);
			for (double k : {-1.0, 1.0}) for (int i = -4; i < 8; i++) for (double way : {-1.0, 1.0}) {
				/* Slanting strips, cut off at the frame. */
				const double y0 = .045, y1 = w - .07, z = i * .19 + .05, slope = .19 / .165;
				double za = way > 0 ? z : z + (y1 - y0) * slope, zb = way > 0 ? z + (y1 - y0) * slope : z;
				double ya = y0, yb = y1;
				const double low = .07, top = h - .07;
				if (std::max(za, zb) <= low || std::min(za, zb) >= top) continue;
				auto cut = [&](double &y, double &q, double oy, double oq) { const double to = std::clamp(q, low, top); if (to != q) { y = y + (oy - y) * (to - q) / (oq - q); q = to; } };
				const double y2 = ya, z2 = za;
				cut(ya, za, yb, zb);
				cut(yb, zb, y2, z2);
				if (std::hypot(yb - ya, zb - za) > .03) s.Bar({-.158 + way * .002, k * ya, za}, {-.158 + way * .002, k * yb, zb}, .008, .008, 4, Zinc, false);
			}
			Rim(s, -w - .07, w + .07, -.07, h + .07, .07, -.05, .06, colour::Oak, .015);
			break;
		}
		default: // Two high leaves below a ledge.
			s.Box({-.2, -.05, .07}, {-.07, .05, h - .07}, Joinery);
			for (double k : {-1.0, 1.0}) {
				for (double z : {.42, .72}) s.Box({-.19, k * .245 - .19, h * z}, {-.12, k * .245 + .19, h * z + .028}, Joinery, .006);
				s.Box({-.19, k * .245 - .19, .07}, {-.10, k * .245 + .19, .26}, Joinery, .02);
			}
			Rim(s, -w - .13, w + .13, -.02, h + .13, .13, -.03, .035, White, .015);
			s.Box({-.02, -w - .17, h + .13}, {.07, w + .17, h + .24}, White, .015);
			s.Box({-.02, -w - .23, h + .24}, {.17, w + .23, h + .30}, White, .02);
			for (double k : {-1.0, 1.0}) s.Box({0, k * (w + .07) - .045, h + .02}, {.12, k * (w + .07) + .045, h + .242}, White, .02);
			break;
	}
	s.Box({-.24, -w - .14, -.09}, {.13, w + .14, .012}, kind == 2 ? colour::Oak : Limestone, .02);
	if (kind != 3) return;
	for (double y : {-w * .75, w * .75}) s.Box({0, y - .05, -.2}, {.09, y + .05, -.085}, Limestone, .02);
}

void Attic(Shape &s)
{
	const V3 size = OpeningSize(Slot::Kind::Attic);
	const double w = size.y / 2, h = size.z;
	Pane(s, -w, w, 0, h, -.17, 0xF3E8CF);
	Rim(s, -w, w, 0, h, .06, -.24, -.09, Joinery);
	s.Box({-.2, -.025, .06}, {-.08, .025, h - .06}, Joinery);
	s.Box({-.195, -w + .06, h * .5 - .02}, {-.085, w - .06, h * .5 + .02}, Joinery);
	Rim(s, -w - .09, w + .09, -.09, h + .09, .09, -.03, .05, White, .015);
	s.Box({-.02, -w - .14, h + .09}, {.12, w + .14, h + .15}, White, .015);
	s.Box({-.02, -w - .14, -.15}, {.12, w + .14, -.09}, White, .015);
}

} // namespace

void ShopWindow(Shape &s, int goods)
{
	const V3 size = OpeningSize(Slot::Kind::ShopWindow);
	const double w = size.y / 2, h = size.z;
	Random r(77);
	/* A small room with goods, behind bars of wood. The glass itself is left out: what can be seen through it must be real. */
	const Paint wall = Made(Surface::Plaster, 0xF0D9A8, .9);
	s.Quad({-.95, -w, 0}, {-.95, w, 0}, {-.95, w, h}, {-.95, -w, h}, wall);
	s.Quad({-.3, -w, 0}, {-.95, -w, 0}, {-.95, -w, h}, {-.3, -w, h}, wall);
	s.Quad({-.95, w, 0}, {-.3, w, 0}, {-.3, w, h}, {-.95, w, h}, wall);
	s.Quad({-.95, -w, h}, {-.95, w, h}, {-.3, w, h}, {-.3, -w, h}, wall);
	s.Box({-.95, -w, -.05}, {-.28, w, .06}, Pine);
	s.Box({-.94, -w + .05, 1.02}, {-.62, w - .05, 1.06}, Pine);
	s.Box({-.94, -w + .05, 1.52}, {-.68, w - .05, 1.56}, Pine);
	for (double y : {-.6, .6}) s.Blob({-.6, y, h - .16}, {.07, .07, .09}, 12, Light);
	if (goods == 0) {
		for (int i = 0; i < 8; i++) { // Loaves.
			const double y = -w + .2 + i * .29, x = -.55 + r.Around(.05), turn = r.Around(.4);
			const Placed placed(s, s.at.Moved({x, y, .13}).Turned(turn));
			s.Blob({}, {.17, .10, .085}, 12, Vary(Made(Surface::Plain, 0xD08A42, .8), r, .15));
		}
		constexpr uint32_t JARS[] = {0xD8553C, 0xE9B23C, 0x5E8B4A, 0x4C7FA0, 0xF0E4C8};
		for (double z : {1.06, 1.56}) for (int i = 0; i < 9; i++) {
			const double y = -w + .2 + i * .265 + r.Around(.03);
			const Paint p = Made(Surface::Tile, JARS[r.Below(5)], .35);
			if (r.Chance(.3)) { s.Box({-.85, y - .08, z}, {-.7, y + .08, z + .22}, p, .012); continue; }
			s.Lathe({-.77, y, z}, {{0, 0}, {.07, 0}, {.085, .06}, {.08, .16}, {.05, .19}, {.055, .23}, {0, .235}}, 10, p);
		}
	} else for (int row = 0; row < 3; row++) {
		const double z = row == 0 ? .06 : row == 1 ? 1.06 : 1.56, x = row == 0 ? -.55 : -.78, step = goods == 3 ? .055 : goods == 2 ? .42 : .34;
		for (double y = -w + .2; y < w - .15; y += step) {
			const V3 at{x + r.Around(.02), y + r.Around(.02), z};
			constexpr uint32_t BRIGHT[] = {0xD8453A, 0xE9B23C, 0x3E8E6A, 0x3F78B5, 0xD774A0, 0x8A5AA8, 0xF0E4C8};
			const Paint p = Vary(Made(Surface::Cloth, BRIGHT[r.Below(7)], .7), r, .1);
			if (goods == 1) { // Flowers in buckets.
				s.Lathe(at, {{0, 0}, {.075, 0}, {.10, .16}, {.085, .16}, {0, .13}}, 12, Zinc);
				for (int i = 0; i < 9; i++) { const V3 top = at + V3{r.Around(.10), r.Around(.12), r.In(.26, .36)}; s.Bar(at + V3{0, 0, .14}, top, .005, .004, 4, Green, false); Bloom(s, top, Norm({.6, r.Around(.5), 1}), .05, p); Leaf(s, Mix(at, top, .7), Norm({r.Around(1), r.Around(1), .8}), {0, 0, 1}, .10, .04, Green); }
			} else if (goods == 2) { // Hats on stands.
				s.Bar(at, at + V3{0, 0, .17}, .012, .012, 6, Brass); s.Lathe(at, {{0, 0}, {.06, 0}, {.05, .015}, {0, .02}}, 12, Brass);
				s.Lathe(at + V3{0, 0, .17}, {{0, 0}, {.16, .0}, {.165, .015}, {.095, .025}, {.09, .045}, {.092, .05}, {.085, .13}, {.05, .15}, {0, .15}}, 18, p);
				s.Lathe(at + V3{0, 0, .197}, {{.094, 0}, {.097, 0}, {.097, .03}, {.094, .03}}, 18, Made(Surface::Cloth, 0x3A2F28, .7));
			} else if (goods == 3) { // Books.
				if (r.Chance(.06)) continue;
				const double high = r.In(.20, .30), wide = r.In(.17, .22);
				s.Box({x - .10, y - .023, z}, {x - .10 + wide, y + .023, z + high}, p, .005);
				s.Box({x - .10 + wide, y - .017, z + high * .7}, {x - .097 + wide, y + .017, z + high * .8}, Brass, 0);
			} else if (r.Chance(.5)) { // Toys: a bear, a ball or a tower of blocks.
				const Paint fur = Vary(Made(Surface::Cloth, 0xB07A45, .95), r, .15);
				s.Blob(at + V3{0, 0, .10}, {.075, .08, .10}, 12, fur); s.Blob(at + V3{0, 0, .245}, {.065, .07, .065}, 12, fur);
				for (double k : {-1.0, 1.0}) { s.Blob(at + V3{0, k * .055, .30}, {.02, .026, .026}, 8, fur); s.Blob(at + V3{.06, k * .055, .03}, {.055, .03, .03}, 8, fur); s.Blob(at + V3{.05, k * .075, .14}, {.04, .025, .025}, 8, fur); s.Blob(at + V3{.06, k * .025, .26}, {.008, .008, .008}, 6, Iron); }
				s.Blob(at + V3{.06, 0, .235}, {.02, .024, .018}, 8, fur.Times(1.4));
			} else if (r.Chance(.5)) s.Blob(at + V3{0, 0, .10}, {.10, .10, .10}, 14, p);
			else for (int i = 0; i < 3; i++) { const double q = .065 - i * .012; s.Box(at + V3{-q, -q, i * .105}, at + V3{q, q, i * .105 + .10}, Made(Surface::Wood, BRIGHT[(i + static_cast<int>(y * 7 + 30)) % 7], .5), .01); }
		}
	}
	Rim(s, -w, w, 0, h, .09, -.22, -.06, TintedWood, .015);
	for (double y : {-w / 3, w / 3}) s.Box({-.2, y - .03, .09}, {-.08, y + .03, h - .09}, TintedWood);
	s.Box({-.195, -w + .09, h * .78}, {-.085, w - .09, h * .78 + .05}, TintedWood);
	Rim(s, -w - .12, w + .12, -.16, h + .12, .12, -.02, .07, TintedWood, .02);
	/* Panels below, and a board above for the name. */
	s.Box({-.02, -w - .12, -.54}, {.115, w + .12, -.16}, TintedWood.Times(.85), .012);
	for (int i = -1; i <= 1; i++) s.Box({.09, i * .85 - .36, -.46}, {.14, i * .85 + .36, -.22}, TintedWood, .025);
	s.Box({-.02, -w - .18, -.16}, {.19, w + .18, -.08}, TintedWood, .02);
	s.Box({-.02, -w - .12, h + .12}, {.09, w + .12, h + .42}, TintedWood.Times(.8), .015);
	s.Box({-.02, -w - .2, h + .42}, {.2, w + .2, h + .50}, TintedWood, .025);
	Rim(s, -w, w, h + .17, h + .37, .018, .08, .10, Brass, .004);
}

namespace {

void Blind(Shape &s)
{
	const V3 size = OpeningSize(Slot::Kind::Window);
	s.Box({-.3, -size.y / 2, 0}, {-.10, size.y / 2, size.z}, Mortar.Times(.9));
	s.Box({-.2, -size.y / 2 - .1, -.09}, {.09, size.y / 2 + .1, .012}, Limestone, .02);
}

void Door(Shape &s, int kind)
{
	const V3 size = OpeningSize(Slot::Kind::Door);
	const double w = size.y / 2, h = size.z, leaf = kind == 3 ? h - .08 : 1.86;
	Rim(s, -w, w, -.02, h, .08, -.28, -.08, White, .012);
	const double e = w - .08;
	s.Box({-.28, -e, 0}, {-.16, e, leaf}, TintedWood, .006);
	if (kind != 3) { // Window above the door.
		s.Box({-.27, -e, leaf}, {-.09, e, leaf + .07}, White);
		Pane(s, -e, e, leaf + .07, h - .08, -.19, 0);
		for (int i = -1; i <= 1; i++) s.Box({-.2, i * .24 - .012, leaf + .07}, {-.14, i * .24 + .012, h - .08}, White, .005);
	}
	switch (kind) {
		case 0: // Six panels.
			for (double y : {-.225, .225}) for (int i = 0; i < 3; i++) {
				const double z0 = .16 + i * .58, z1 = z0 + (i == 2 ? .36 : .46);
				s.Box({-.17, y - .155, z0}, {-.135, y + .155, z1}, TintedWood.Times(.86), .02);
				s.Box({-.15, y - .10, z0 + .055}, {-.118, y + .10, z1 - .055}, TintedWood, .02);
			}
			break;
		case 1: // Planks with long iron hinges and a small round window.
			for (int i = 0; i < 5; i++) s.Box({-.18, -e + i * e * .4 + .006, .02}, {-.128, -e + (i + 1) * e * .4 - .006, leaf - .02}, TintedWood.Times(i % 2 == 0 ? 1 : .88), .012);
			for (double z : {.38, 1.45}) {
				s.Box({-.14, -e, z - .025}, {-.112, e * .55, z + .025}, Iron, .006);
				s.Blob({-.12, e * .55, z}, {.012, .05, .05}, 10, Iron);
				for (int i = 0; i < 4; i++) s.Blob({-.11, -e + .1 + i * .19, z}, {.012, .013, .013}, 6, Iron);
			}
			break;
		case 2: // Glass above, a panel below.
			s.Box({-.17, -.36, .14}, {-.13, .36, .78}, TintedWood.Times(.86), .02);
			s.Box({-.15, -.27, .23}, {-.112, .27, .69}, TintedWood, .025);
			Pane(s, -.36, .36, .9, leaf - .1, -.155, 0xF3E8CF);
			Rim(s, -.4, .4, .86, leaf - .06, .045, -.17, -.125, TintedWood, .008);
			s.Box({-.17, -.013, .9}, {-.13, .013, leaf - .1}, TintedWood, .005);
			for (double z : {1.18, 1.46}) s.Box({-.168, -.36, z}, {-.132, .36, z + .025}, TintedWood, .005);
			break;
		default: // Half door: the upper part has a cross.
			s.Box({-.17, -e, 1.02}, {-.10, e, 1.09}, TintedWood, .015);
			for (double z0 : {.10, 1.15}) {
				const double z1 = z0 + (z0 < 1 ? .86 : .92);
				Rim(s, -e + .03, e - .03, z0, z1, .09, -.17, -.125, TintedWood.Times(.9), .01);
				for (double k : {-1.0, 1.0}) s.Beam({-.146 + k * .003, -e * k * .78, z0 + .08}, {-.146 + k * .003, e * k * .78, z1 - .08}, {1, 0, 0}, .03, .075, TintedWood.Times(.9), .008);
			}
			break;
	}
	/* Handle, letter box, threshold and a stone edge. */
	s.Blob({-.085, e - .09, 1.0}, {.03, .032, .032}, 12, Brass);
	s.Bar({-.17, e - .09, 1.0}, {-.09, e - .09, 1.0}, .012, .012, 8, Brass);
	if (kind != 1) s.Box({-.14, -.11, kind == 2 ? .81 : 1.0}, {-.095, .11, kind == 2 ? .85 : 1.045}, Brass, .008);
	s.Box({-.3, -w - .02, -.10}, {.10, w + .02, 0}, Limestone, .02);
	const Paint edge = kind == 1 ? colour::Oak : Limestone;
	for (double k : {-1.0, 1.0}) {
		s.Box({-.04, k * (w + .08) - .08, 0}, {.05, k * (w + .08) + .08, h}, edge, .015);
		if (kind != 1) s.Box({-.04, k * (w + .08) - .105, 0}, {.08, k * (w + .08) + .105, .22}, edge, .02);
	}
	s.Box({-.04, -w - .2, h}, {.065, w + .2, h + .17}, edge, .02);
}

void Shutters(Shape &s)
{
	const V3 size = OpeningSize(Slot::Kind::Window);
	const double h = size.z;
	for (double k : {-1.0, 1.0}) {
		/* Not quite flat against the wall. */
		const Placed placed(s, s.at.Moved({.07, k * (size.y / 2 + .13), 0}).Turned(k < 0 ? .10 : -.07));
		const double y0 = k < 0 ? -.45 : 0, y1 = y0 + .45;
		Rim(s, y0, y1, 0, h, .06, 0, .05, TintedWood, .01);
		s.Box({.002, y0 + .06, h * .5 - .03}, {.046, y1 - .06, h * .5 + .03}, TintedWood, .008);
		for (double z = .09; z < h - .10; z += .055) if (std::abs(z - h * .5 + .01) > .05) s.Beam({.024, y0 + .055, z}, {.024, y1 - .055, z}, {.7, 0, .7}, .055, .012, TintedWood.Times(.92), .003);
		for (double z : {.2, h - .22}) s.Box({.04, k < 0 ? y1 - .22 : y0 - .06, z}, {.062, k < 0 ? y1 + .06 : y0 + .22, z + .03}, Iron, .005);
		s.Box({.05, (y0 + y1) / 2 - .015, -.05}, {.075, (y0 + y1) / 2 + .015, .06}, Iron, .005);
	}
}

void FlowerBox(Shape &s)
{
	Random r(31);
	s.Box({.06, -.52, -.30}, {.30, .52, -.10}, TintedWood, .018);
	s.Box({.05, -.55, -.13}, {.315, .55, -.085}, TintedWood.Times(.85), .012);
	for (double y : {-.38, .38}) s.Beam({.0, y, -.42}, {.22, y, -.29}, {0, 1, 0}, .035, .03, Iron, .006);
	s.Quad({.07, -.5, -.084}, {.29, -.5, -.084}, {.29, .5, -.084}, {.07, .5, -.084}, Soil);
	constexpr uint32_t PETALS[] = {0xE2443F, 0xF26B8A, 0xFFF3E0, 0xF7B52C};
	for (int i = 0; i < 190; i++) {
		const double y = r.Around(.5), x = r.In(.08, .33), hang = r.Chance(.4) ? r.In(0, .28) : 0, z = hang > 0 ? -.1 - hang : r.In(-.08, .10);
		Leaf(s, {hang > 0 ? .30 + r.In(0, .07) : x, y, z}, Norm({r.In(.1, 1), r.Around(1), r.In(-.5, .9)}), {.5, 0, 1}, r.In(.07, .11), .06, Vary(Green, r, .25));
	}
	for (int i = 0; i < 46; i++) {
		const double y = r.Around(.5), x = r.In(.12, .37), z = x > .32 ? r.In(-.3, .05) : r.In(.05, .17);
		const Paint p = Vary(Made(Surface::Leaf, PETALS[std::min(3, static_cast<int>((y + .5) * 2.2) + r.Below(2))], .6), r, .08);
		Bloom(s, {x, y, z}, Norm({r.In(.3, 1), r.Around(.5), r.In(.2, 1)}), r.In(.035, .055), p);
	}
}

void Dormer(Shape &s)
{
	Random r(41);
	constexpr double W = .82, H = 1.42, BACK = -2.4;
	/* Its walls leave the opening free. */
	const double w = .5, z0 = .0;
	s.Box({BACK, -W, -.5}, {-.30, W, H}, Cream);
	s.Box({-.31, -W, -.5}, {0, -w, H}, Cream);
	s.Box({-.31, w, -.5}, {0, W, H}, Cream);
	s.Box({-.31, -w - .001, -.5}, {-.001, w + .001, z0}, Cream);
	const double h = 1.3;
	s.Box({-.31, -w - .001, h}, {-.001, w + .001, H}, Cream);
	Pane(s, -w, w, z0, h, -.17, 0xF3E8CF);
	Rim(s, -w, w, z0, h, .07, -.24, -.09, Joinery);
	s.Box({-.2, -.04, .07}, {-.075, .04, h - .07}, Joinery);
	for (double k : {-1.0, 1.0}) for (double z : {.44, .85}) s.Box({-.19, k * .235 - .195, z}, {-.12, k * .235 + .195, z + .028}, Joinery, .006);
	s.Box({-.24, -W - .06, -.08}, {.12, W + .06, .012}, White, .02);
	for (double k : {-1.0, 1.0}) s.Box({-.03, k * (W - .06) - .09, .012}, {.05, k * (W - .06) + .09, H}, White, .015);
	/* A gable of its own. */
	const V3 gable[] = {{0, -W, H}, {0, W, H}, {0, 0, H + W * .95}};
	s.Plate(gable, -.2, 0, Cream);
	s.Bar({-.02, 0, H + .30}, {.04, 0, H + .30}, .13, .13, 16, White);
	s.Bar({.03, 0, H + .30}, {.055, 0, H + .30}, .085, .085, 16, Glass);
	s.Box({-.03, -W - .02, H - .08}, {.09, W + .02, H + .02}, White, .015);
	const double over = W + .22, low = H - .22 * .95, top = H + W * .95;
	TilePlane(s, {.24, over, low}, {BACK, over, low}, {BACK, 0, top}, {.24, 0, top}, Cover::Slate, r);
	TilePlane(s, {BACK, -over, low}, {.24, -over, low}, {.24, 0, top}, {BACK, 0, top}, Cover::Slate, r);
	RidgeTiles(s, {BACK, 0, top + .08}, {.26, 0, top + .08}, Cover::Slate, r);
	for (double k : {-1.0, 1.0}) s.Beam({.26, k * over, low + .02}, {.26, 0, top + .02}, {1, 0, 0}, .05, .17, White, .012);
	s.Blob({.27, 0, top + .16}, {.05, .05, .09}, 10, White);
}

void Oriel(Shape &s)
{
	Random r(43);
	constexpr double W = .86, D = .62, SIDE = .30, LOW = -.38, H = 1.52;
	const double front = W - SIDE;
	/* Outline from above: slanting sides and a flat front. */
	const V3 c[] = {{0, -W, 0}, {D, -front, 0}, {D, front, 0}, {0, W, 0}};
	auto shell = [&](double z0, double z1, double grow, const Paint &p) {
		V3 o[4];
		for (int i = 0; i < 4; i++) o[i] = {c[i].x + (c[i].x > 0 ? grow : 0), c[i].y + (c[i].y > 0 ? grow : -grow), 0};
		for (int i = 0; i < 3; i++) s.Quad({o[i].x, o[i].y, z0}, {o[i + 1].x, o[i + 1].y, z0}, {o[i + 1].x, o[i + 1].y, z1}, {o[i].x, o[i].y, z1}, p);
		s.Quad({o[0].x, o[0].y, z1}, {o[1].x, o[1].y, z1}, {o[2].x, o[2].y, z1}, {o[3].x, o[3].y, z1}, p);
		s.Quad({o[3].x, o[3].y, z0}, {o[2].x, o[2].y, z0}, {o[1].x, o[1].y, z0}, {o[0].x, o[0].y, z0}, p);
	};
	shell(LOW, 0, 0, TintedWood);
	shell(0, H - .06, -.05, Glass);
	shell(-.04, .04, .06, White);
	shell(LOW - .07, LOW, .04, White);
	shell(H - .10, H + .08, .03, TintedWood);
	shell(H + .08, H + .15, .10, White);
	for (int i = 0; i < 3; i++) {
		const V3 d = Norm(c[i + 1] - c[i]), n = Cross(d, {0, 0, 1});
		const double length = Len(c[i + 1] - c[i]);
		const Placed placed(s, s.at.Moved(c[i]).Turned(std::atan2(n.y, n.x)));
		Rim(s, .0, length, .04, H - .1, .065, -.09, .012, Joinery, .01);
		const int bars = i == 1 ? 2 : 1;
		for (int k = 1; k <= bars; k++) s.Box({-.06, length * k / (bars + 1) - .018, .1}, {.005, length * k / (bars + 1) + .018, H - .16}, Joinery, .006);
		s.Box({-.055, .065, H * .62}, {.0, length - .065, H * .62 + .04}, Joinery, .006);
		for (int k = 0; k < bars; k++) s.Box({-.01, .07 + (length - .12) * k / bars, LOW + .06}, {.03, .05 + (length - .12) * (k + 1) / bars, -.09}, TintedWood.Times(.85), .02);
	}
	/* Corbel below, and a roof of slates. */
	s.Lathe({.0, 0, LOW - .62}, {{.02, 0}, {.10, .06}, {.09, .14}, {.24, .32}, {.42, .44}, {.55, .50}, {.55, .56}}, 20, White);
	const V3 a{D + .16, -front - .1, H + .15}, b{D + .16, front + .1, H + .15}, l{-.02, -W - .16, H + .15}, m{-.02, W + .16, H + .15}, p{-.02, -front + .12, H + .72}, q{-.02, front - .12, H + .72};
	TilePlane(s, a, b, q, p, Cover::Slate, r);
	TilePlane(s, l, a, p, p, Cover::Slate, r);
	TilePlane(s, b, m, q, q, Cover::Slate, r);
	s.Bar(a + V3{0, 0, .1}, p + V3{.02, 0, .1}, .035, .035, 8, Zinc);
	s.Bar(b + V3{0, 0, .1}, q + V3{.02, 0, .1}, .035, .035, 8, Zinc);
}

void Hood(Shape &s)
{
	Random r(47);
	constexpr double W = .98, D = .85, Z = 2.55;
	const double top = Z + .55;
	TilePlane(s, {D, W, Z}, {0, W, Z}, {0, 0, top}, {D, 0, top}, Cover::Pantile, r);
	TilePlane(s, {0, -W, Z}, {D, -W, Z}, {D, 0, top}, {0, 0, top}, Cover::Pantile, r);
	RidgeTiles(s, {0, 0, top + .08}, {D + .02, 0, top + .08}, Cover::Pantile, r);
	for (double k : {-1.0, 1.0}) {
		s.Beam({D - .05, k * W, Z - .03}, {D - .05, 0, top - .03}, {1, 0, 0}, .07, .11, White, .015);
		s.Box({0, k * .8 - .05, Z - .02}, {D - .1, k * .8 + .05, Z + .07}, White, .015);
		s.Box({0, k * .8 - .05, Z - .75}, {.08, k * .8 + .05, Z - .02}, White, .015);
		const V3 bend[] = {{.05, k * .8, Z - .68}, {.16, k * .8, Z - .50}, {.36, k * .8, Z - .26}, {.62, k * .8, Z - .06}, {.66, k * .8, Z - .01}};
		s.Tube(bend, .035, .035, 8, White);
	}
	s.Box({D - .12, -.8, Z + .0}, {D - .05, .8, Z + .08}, White, .015);
}

void Porch(Shape &s)
{
	Random r(53);
	constexpr double W = 1.15, D = 1.45, Z = 2.6;
	s.Box({.02, -W, -1.6}, {D, W, -.02}, Rubble, .03);
	for (int i = 0; i < 5; i++) for (int k = 0; k < 4; k++) s.Box({.04 + i * .28, -W + .03 + k * .56, -.05}, {.04 + i * .28 + .27, -W + .03 + k * .56 + .55, .0 + r.Around(.004)}, Vary(Pot, r, .12), .012);
	for (double k : {-1.0, 1.0}) {
		const double y = k * (W - .12);
		s.Box({D - .24, y - .10, 0}, {D - .04, y + .10, .5}, Limestone, .025);
		s.Box({D - .20, y - .06, .5}, {D - .08, y + .06, Z - .12}, White, .025);
		s.Box({D - .23, y - .09, Z - .14}, {D - .05, y + .09, Z - .02}, White, .02);
		for (double z = .16; z <= .92; z += .72) s.Box({0, y - .035, z}, {D - .2, y + .035, z + .06}, White, .012);
		for (int i = 0; i < 9; i++) s.Box({.08 + i * .13, y - .015, .22}, {.11 + i * .13, y + .015, .88}, White, .005);
		for (double g : {-1.0, 1.0}) if (g * k < 0) s.Beam({D - .14, y, Z - .55}, {D - .14, y + g * .4, Z - .1}, {1, 0, 0}, .06, .07, White, .012);
		s.Box({0, k * W - .06, Z - .04}, {D, k * W + .06, Z + .06}, White, .015);
	}
	s.Box({D - .16, -W, Z - .035}, {D - .02, W, Z + .055}, White, .015);
	const double low = Z + .02, top = Z + .95, over = W + .22;
	const V3 gable[] = {{0, -W, Z + .05}, {0, W, Z + .05}, {0, 0, top - .02}};
	s.Plate(gable, D - .14, D - .04, Cream);
	const V3 rose{D - .03, 0, Z + .38};
	s.Bar(rose, rose + V3{.03, 0, 0}, .15, .15, 18, White);
	TilePlane(s, {D + .2, over, low}, {0, over, low}, {0, 0, top}, {D + .2, 0, top}, Cover::Pantile, r);
	TilePlane(s, {0, -over, low}, {D + .2, -over, low}, {D + .2, 0, top}, {0, 0, top}, Cover::Pantile, r);
	RidgeTiles(s, {0, 0, top + .1}, {D + .2, 0, top + .1}, Cover::Pantile, r);
	for (double k : {-1.0, 1.0}) s.Beam({D + .21, k * over, low + .02}, {D + .21, 0, top + .02}, {1, 0, 0}, .05, .18, White, .012);
	s.Blob({D + .23, 0, top + .2}, {.055, .055, .10}, 10, White);
}

void WallLamp(Shape &s)
{
	s.Box({-.01, -.05, -.16}, {.025, .05, .16}, Iron, .01);
	const V3 arm[] = {{.02, 0, -.08}, {.12, 0, -.04}, {.2, 0, .08}, {.25, 0, .16}, {.31, 0, .17}, {.33, 0, .11}};
	s.Tube(arm, .013, .011, 8, Iron);
	Lantern(s, {.33, 0, .12}, .85);
}

void Awning(Shape &s)
{
	constexpr double W = 1.42, D = 1.15, HIGH = .36, DROP = .5;
	constexpr int STRIPES = 12;
	const Paint red = Made(Surface::Cloth, 0xFFFFFF, .85, true), white = Made(Surface::Cloth, 0xFFF6E3, .85);
	/* The lower edge of the cloth hangs in waves, and it sags between its ends. */
	auto on = [&](double y, double t) { return V3{.04 + D * t, y, HIGH - DROP * t - .05 * std::sin(Pi * t)}; };
	for (int i = 0; i < STRIPES; i++) {
		const double a = -W + 2 * W * i / STRIPES, b = -W + 2 * W * (i + 1) / STRIPES;
		const Paint &p = i % 2 == 0 ? red : white;
		const V3 down{-.02, 0, -.025};
		for (int k = 0; k < 6; k++) {
			const double t = k / 6.0, u = (k + 1) / 6.0;
			s.Quad(on(a, t), on(a, u), on(b, u), on(b, t), p);
			s.Quad(on(a, t) + down, on(b, t) + down, on(b, u) + down, on(a, u) + down, p.Times(.6));
			if (i == 0) s.Quad(on(a, t) + down, on(a, u) + down, on(a, u), on(a, t), p);
			if (i == STRIPES - 1) s.Quad(on(b, t), on(b, u), on(b, u) + down, on(b, t) + down, p);
		}
		const V3 e = on(a, 1), f = on(b, 1);
		std::vector<V3> flap{{0, e.y, e.z}};
		for (int k = 0; k <= 6; k++) { const double t = Pi * k / 6; flap.push_back({0, (e.y + f.y) / 2 - (f.y - e.y) / 2 * std::cos(t), e.z - .12 - .07 * std::sin(t)}); }
		flap.push_back({0, f.y, f.z});
		s.Plate(flap, e.x - .02, e.x, p);
	}
	for (double k : {-1.0, 1.0}) s.Bar({.0, k * (W - .1), -.55}, {D - .02, k * (W - .1), HIGH - DROP - .06}, .014, .014, 8, Iron);
	s.Bar({.05, -W, HIGH + .02}, {.05, W, HIGH + .02}, .055, .055, 12, Iron);
}

void Sign(Shape &s, int kind)
{
	/* A bracket with a curl. */
	s.Box({-.01, -.03, -.35}, {.02, .03, .22}, Iron, .008);
	s.Bar({0, 0, .12}, {1.0, 0, .12}, .016, .016, 8, Iron);
	std::vector<V3> curl;
	for (int i = 0; i <= 20; i++) { const double t = i / 20.0, a = -Pi / 2 + t * 4.6, q = .22 * (1 - t * .72); curl.push_back({.30 + q * std::cos(a), 0, -.10 + q * std::sin(a)}); }
	s.Tube(curl, .013, .009, 6, Iron);
	s.Bar({.0, 0, -.3}, {.3, 0, -.32}, .013, .013, 6, Iron);
	s.Blob({1.02, 0, .12}, {.035, .035, .035}, 10, Brass);
	for (double x : {.42, .84}) s.Bar({x, 0, .11}, {x, 0, -.02}, .006, .006, 5, Iron);
	const Placed placed(s, s.at.Moved({.63, 0, -.36}).Turned(Pi / 2)); // The board can be seen from both ways of the street.
	const Paint gold = Made(Surface::Metal, 0xF0C050, .35);
	std::vector<V3> oval;
	for (int i = 0; i < 28; i++) { const double t = 2 * Pi * i / 28; oval.push_back({0, .33 * std::cos(t), .33 * std::sin(t)}); }
	std::vector<V3> inner = oval;
	for (V3 &p : inner) p = p * .88;
	s.Plate(oval, -.022, .022, gold);
	s.Plate(inner, -.030, .030, TintedWood);
	for (double k : {-1.0, 1.0}) {
		const Placed side(s, s.at.Moved({k * .03, 0, 0}).Turned(k < 0 ? Pi : 0));
		switch (kind) {
			case 0: // Pretzel for a baker.
				{
					std::vector<V3> knot;
					for (int i = 0; i <= 36; i++) { const double t = -.55 + 1.10 * i / 36 + .5, a = 2 * Pi * t; knot.push_back({.012 + .008 * std::cos(3 * a), .17 * std::sin(a) * (1 + .25 * std::cos(a)), .14 * std::cos(2 * a * .5) - .02}); }
					s.Tube(knot, .028, .028, 8, gold);
					for (double e : {-1.0, 1.0}) { const V3 arm[] = {{.02, e * .02, -.14}, {.03, -e * .05, -.02}, {.02, -e * .12, .07}}; s.Tube(arm, .024, .02, 8, gold); }
				}
				break;
			case 1: // Cup.
				s.Lathe({.02, -.02, -.1}, {{.05, 0}, {.10, .06}, {.12, .19}}, 14, White);
				{ const V3 ear[] = {{.02, .09, .06}, {.02, .17, .06}, {.02, .17, -.03}, {.02, .07, -.05}}; s.Tube(ear, .015, .015, 6, White); }
				s.Box({0, -.18, -.14}, {.03, .14, -.105}, White, .01);
				break;
			case 2: // Flower.
				for (int i = 0; i < 6; i++) { const double t = i * Pi / 3; s.Blob({.01, .10 * std::cos(t), .10 * std::sin(t)}, {.02, .06, .06}, 10, White); }
				s.Blob({.02, 0, 0}, {.03, .055, .055}, 10, gold);
				break;
			default: // Book.
				for (double e : {-1.0, 1.0}) s.Beam({.012, e * .012, 0}, {.045, e * .18, .015}, {0, 0, 1}, .23, .025, White, .006);
				s.Box({0, -.2, -.14}, {.012, .2, -.125}, gold, .004);
				break;
		}
	}
}

void Chimney(Shape &s, int kind)
{
	Random r(60 + kind);
	const double w = kind == 1 ? .62 : .40, d = .34, top = 1.95;
	s.Box({-d + .02, -w + .02, -1.2}, {d - .02, w - .02, top - .25}, Mortar);
	const Paint brick = kind == 2 ? PaleBrick : RedBrick;
	int row = 0;
	for (double z = -1.0; z < top - .26; z += .13, row++) {
		const double grow = z > top - .55 ? .045 : 0;
		for (double k : {-1.0, 1.0}) {
			/* Long and short sides take turns at the corners. */
			const double lx = d + grow, ly = w + grow;
			for (int side = 0; side < 2; side++) {
				const bool runs = (row + side) % 2 == 0;
				const double end = (side == 0 ? ly : lx) - (runs ? 0 : .10);
				const int count = std::max(1, static_cast<int>(std::lround(2 * end / .30)));
				for (int i = 0; i < count; i++) {
					const double a = -end + 2 * end * i / count + .006, b = -end + 2 * end * (i + 1) / count - .006, o = r.Around(.004);
					const Paint p = Vary(r.Chance(.12) ? brick.Times(.65) : brick, r, .14);
					if (side == 0) s.Box({std::min(k * (lx - .10), k * (lx + o)), a, z}, {std::max(k * (lx - .10), k * (lx + o)), b, z + .118}, p, .01);
					else s.Box({a, std::min(k * (ly - .10), k * (ly + o)), z}, {b, std::max(k * (ly - .10), k * (ly + o)), z + .118}, p, .01);
				}
			}
		}
	}
	s.Box({-d - .10, -w - .10, top - .24}, {d + .10, w + .10, top - .14}, Limestone, .025);
	s.Box({-d + .03, -w + .03, top - .15}, {d - .03, w - .03, top - .05}, Mortar, .03);
	const int pots = kind == 1 ? 3 : kind == 2 ? 1 : 2;
	for (int i = 0; i < pots; i++) {
		const double y = (i - (pots - 1) / 2.0) * .38, high = r.In(.36, .5);
		s.Lathe({0, y, top - .08}, {{.14, 0}, {.115, high * .3}, {.105, high * .8}, {.14, high * .84}, {.14, high * .95}, {.10, high}, {.08, high}, {.08, high - .15}, {0, high - .15}}, 14, Vary(Pot, r, .1));
		if (i % 2 != 0) { // A cap against the rain.
			for (int k = 0; k < 3; k++) s.Bar({.09 * std::cos(k * 2.1), y + .09 * std::sin(k * 2.1), top + high - .1}, {.09 * std::cos(k * 2.1), y + .09 * std::sin(k * 2.1), top + high + .06}, .01, .01, 5, Zinc);
			s.Lathe({0, y, top + high + .05}, {{0, 0}, {.17, .01}, {0, .12}}, 14, Zinc);
		}
	}
	if (kind == 2) { // Rungs for the sweep.
		for (int i = 0; i < 4; i++) s.Bar({d - .01, 0, .3 + i * .28}, {d + .12, 0, .3 + i * .28}, .012, .012, 6, Iron);
	}
}

void Vane(Shape &s)
{
	s.Bar({0, 0, -.3}, {0, 0, 1.05}, .022, .012, 8, Iron);
	s.Blob({0, 0, .28}, {.06, .06, .06}, 12, Brass);
	for (int i = 0; i < 2; i++) { const V3 d = i == 0 ? V3{.24, 0, 0} : V3{0, .24, 0}; s.Bar(-d + V3{0, 0, .45}, d + V3{0, 0, .45}, .01, .01, 6, Iron); for (double k : {-1.0, 1.0}) s.Blob(d * k + V3{0, 0, .45}, {.022, .022, .022}, 8, Brass); }
	const Placed placed(s, s.at.Turned(.6));
	/* A cock, from convex parts. */
	const V3 body[] = {{0, -.20, .80}, {0, -.06, .70}, {0, .10, .72}, {0, .20, .86}, {0, .08, .90}, {0, -.12, .90}}, neck[] = {{0, .06, .84}, {0, .19, .80}, {0, .22, 1.03}, {0, .15, 1.07}}, beak[] = {{0, .21, .98}, {0, .30, .99}, {0, .21, 1.03}}, comb[] = {{0, .13, 1.06}, {0, .23, 1.04}, {0, .20, 1.13}, {0, .14, 1.13}};
	s.Plate(body, -.012, .012, Brass);
	s.Plate(neck, -.011, .011, Brass);
	s.Plate(beak, -.010, .010, Iron);
	s.Plate(comb, -.009, .009, Made(Surface::Metal, 0xC8402F, .5));
	for (int i = 0; i < 4; i++) {
		const double a = 1.9 + i * .32, b = a + .26;
		const V3 plume[] = {{0, -.12, .80}, {0, -.12 + .36 * std::cos(a), .80 + .36 * std::sin(a)}, {0, -.12 + .34 * std::cos(b), .80 + .34 * std::sin(b)}};
		s.Plate(plume, -.008 - i * .0004, .008 + i * .0004, Brass);
	}
}

void Step(Shape &s)
{
	s.Box({0, -.74, -1.2}, {.36, .74, 0}, Limestone, .03);
	s.Box({.0, -.70, -.6}, {.39, .70, -.05}, Rubble, .03);
}

void Ivy(Shape &s)
{
	Random r(67);
	std::vector<std::pair<V3, double>> places;
	for (int stem = 0; stem < 7; stem++) {
		V3 p{.05, r.Around(.10), -.3};
		double lean = r.Around(.25);
		std::vector<V3> path{p};
		const double high = r.In(2.0, 4.4);
		while (p.z < high) {
			lean = lean * .8 + r.Around(.35);
			p = p + V3{0, lean * .16, .16};
			p.y = std::clamp(p.y, -.36, .62);
			path.push_back(p);
			places.push_back({p, 1 - .6 * p.z / 4.4});
		}
		s.Tube(path, .022, .006, 5, Bark);
	}
	for (const auto &[at, full] : places) for (int i = 0; i < 12 * full + 3; i++) {
		const double y = r.Around(.17 + .15 * full), z = r.Around(.16), x = r.In(.05, .07 + .13 * full);
		const double turn = r.Around(1.0);
		Leaf(s, at + V3{x, y, z}, Norm({.45, std::sin(turn) * .7, -std::cos(turn) * .8}), {1, 0, .3}, r.In(.10, .15), r.In(.09, .13), Vary(r.Chance(.25) ? Green : DeepGreen, r, .22));
	}
}

} // namespace

void Lantern(Shape &s, V3 at, double k)
{
	s.Lathe(at - V3{0, 0, .52 * k}, {{0, 0}, {.05 * k, .01 * k}, {.09 * k, .05 * k}}, 6, Iron);
	s.Lathe(at - V3{0, 0, .47 * k}, {{.085 * k, 0}, {.13 * k, .28 * k}}, 6, Light);
	for (int i = 0; i < 6; i++) {
		const double t = i * Pi / 3;
		s.Bar(at + V3{.09 * k * std::cos(t), .09 * k * std::sin(t), -.47 * k}, at + V3{.135 * k * std::cos(t), .135 * k * std::sin(t), -.19 * k}, .010 * k, .010 * k, 5, Iron);
	}
	s.Lathe(at - V3{0, 0, .20 * k}, {{0, 0}, {.17 * k, 0}, {.17 * k, .02 * k}, {.07 * k, .12 * k}, {.07 * k, .15 * k}, {.03 * k, .18 * k}, {0, .20 * k}}, 6, Iron);
}

void MakeFitting(Shape &s, int index)
{
	if (index < piece::WINDOW + WINDOWS) Window(s, index - piece::WINDOW);
	else if (index == piece::ATTIC) Attic(s);
	else if (index == piece::SHOP_WINDOW) ShopWindow(s, 0);
	else if (index == piece::BLIND) Blind(s);
	else if (index < piece::DOOR + DOORS) Door(s, index - piece::DOOR);
	else if (index == piece::SHUTTERS) Shutters(s);
	else if (index == piece::FLOWER_BOX) FlowerBox(s);
	else if (index == piece::DORMER) Dormer(s);
	else if (index == piece::ORIEL) Oriel(s);
	else if (index == piece::HOOD) Hood(s);
	else if (index == piece::PORCH) Porch(s);
	else if (index == piece::WALL_LAMP) WallLamp(s);
	else if (index == piece::AWNING) Awning(s);
	else if (index < piece::SIGN + SIGNS) Sign(s, index - piece::SIGN);
	else if (index < piece::CHIMNEY + CHIMNEYS) Chimney(s, index - piece::CHIMNEY);
	else if (index == piece::VANE) Vane(s);
	else if (index == piece::STEP) Step(s);
	else if (index == piece::IVY) Ivy(s);
	else if (index == piece::STREET_LAMP) {
		s.Lathe({0, 0, -.4}, {{.2, 0}, {.2, .55}, {.15, .6}, {.15, .95}, {.09, 1.05}, {.065, 1.2}, {.05, 3.5}, {.08, 3.54}, {.08, 3.6}, {.04, 3.66}, {.035, 3.85}, {0, 3.86}}, 16, Iron);
		for (double k : {-1.0, 1.0}) {
			const V3 arm[] = {{0, 0, 3.0}, {0, k * .16, 3.12}, {0, k * .3, 3.34}, {0, k * .42, 3.48}, {0, k * .55, 3.45}, {0, k * .56, 3.36}};
			s.Tube(arm, .022, .016, 8, Iron);
			Lantern(s, {0, k * .56, 3.37}, 1.15);
		}
	}
}

} // namespace rv::art
