// Riverfold: openings and other things for the special buildings of a village.
#include "kit.h"

namespace rv::art {

namespace {

using namespace colour;

const Paint Tinted = Made(Surface::Wood, 0xFFFFFF, .6, true), Lead = Made(Surface::Metal, 0x4A4F55, .5), Void = Made(Surface::Plaster, 0x2E2822, .95), Rope = Made(Surface::Cloth, 0xC9AE7C, .9);

/** Arch in an opening: its line from the left springing over the top to the right one. */
struct Bend {
	double half, top;
	bool pointed;
	double Radius() const { return this->pointed ? this->half * 1.75 : this->half; }
	double Rise() const { const double q = this->Radius(), c = q - this->half; return std::sqrt(q * q - c * c); }
	double Spring() const { return this->top - this->Rise(); }
	std::vector<V3> Line(int parts, double grow = 0) const
	{
		const double q = this->Radius(), c = q - this->half, end = std::acos(c / (q + grow));
		std::vector<V3> out;
		for (int i = 0; i <= parts; i++) { const double t = end * i / parts; out.push_back({0, c - (q + grow) * std::cos(t), this->Spring() + (q + grow) * std::sin(t)}); }
		out.back().y = 0;
		for (int i = parts - 1; i >= 0; i--) out.push_back({0, -out[i].y, out[i].z});
		return out;
	}
	/** Half the width of the opening at a height. */
	double At(double z) const
	{
		if (z <= this->Spring()) return this->half;
		const double u = z - this->Spring(), q = this->Radius();
		return u >= q ? 0 : std::max(0.0, std::sqrt(q * q - u * u) - (q - this->half));
	}
	double Height(double y) const { const double q = this->Radius(), e = q - this->half + std::abs(y); return this->Spring() + std::sqrt(std::max(0.0, q * q - e * e)); }
};

/** Dressed stones that turn a square hole into an arch. */
void ArchStones(Shape &s, const Bend &b, double sill, Random &r, double wide = .17, double deep = -.24)
{
	constexpr int PARTS = 9;
	const auto line = b.Line(PARTS);
	for (size_t i = 0; i + 1 < line.size(); i++) {
		const V3 p = line[i], q = line[i + 1];
		s.Quad({.012, p.y, p.z}, {.012, q.y, q.z}, {.012, q.y, b.top + .002}, {.012, p.y, b.top + .002}, Limestone.Times(.94));
		s.Quad({deep, q.y, q.z}, {.012, q.y, q.z}, {.012, p.y, p.z}, {deep, p.y, p.z}, Limestone.Times(.8));
	}
	/* Stones around it, each a bit different. */
	const auto outer = b.Line(PARTS, wide);
	const double c = b.Radius() - b.half;
	for (int k = 0; k < 2; k++) {
		const double end = std::acos(c / b.Radius());
		const int count = std::max(3, static_cast<int>(std::lround(end * b.Radius() / .24)));
		for (int i = 0; i < count; i++) {
			const double t0 = end * (i + .04) / count, t1 = end * (i + .96) / count, g = i % 2 == 0 ? wide : wide * .82;
			auto on = [&](double t, double radius) { const double y = c - radius * std::cos(t); return V3{0, k == 0 ? y : -y, b.Spring() + radius * std::sin(t)}; };
			std::vector<V3> o{on(t0, b.Radius() + .004), on(t0, b.Radius() + g), on(t1, b.Radius() + g), on(t1, b.Radius() + .004)};
			if (k == 0) std::reverse(o.begin(), o.end());
			/* The two halves meet at the top without crossing. */
			for (V3 &p : o) p.y = k == 0 ? std::min(p.y, -.004) : std::max(p.y, .004);
			s.Plate(o, -.03, .045 + r.In(0, .012), Vary(Limestone, r, .07));
		}
		int n = 0;
		for (double z = sill; z < b.Spring() - .05; z += .31, n++) {
			const double y = (k == 0 ? -1 : 1) * b.half, g = (n % 2 == 0 ? wide * 1.35 : wide * .9), z1 = std::min(z + .30, b.Spring() - .004);
			s.Box({-.05, std::min(y, y + (k == 0 ? -g : g)), z + .004}, {.045 + r.In(0, .012), std::max(y, y + (k == 0 ? -g : g)), z1}, Vary(Limestone, r, .07), .014);
		}
	}
	const double peak = b.top;
	if (!b.pointed) s.Box({-.02, -.10, peak - .02}, {.09, .10, peak + wide + .07}, Limestone, .02);
}

/** Pieces of coloured glass in lead, below an arch. Each one keeps its own surface, so that they can light up at night. */
void Coloured(Shape &s, const Bend &b, double y0, double y1, double z0, double x, double size, Random &r)
{
	constexpr uint32_t PANES[] = {0x2F5F9A, 0xB8392F, 0xE2A73A, 0x3B8A5E, 0x6A4A8C, 0x86B7CF, 0xE8D8A8, 0x3F79B5};
	const int across = std::max(2, static_cast<int>(std::lround((y1 - y0) / size)));
	const double w = (y1 - y0) / across;
	for (int k = 0; k < across; k++) {
		const double a = y0 + k * w, c = a + w, m = (a + c) / 2;
		for (int i = 0;; i++) {
			const double z = z0 + i * size * 1.3, u = z + size * 1.3, ta = b.Height(a), tc = b.Height(c), tm = b.Height(m);
			if (z >= std::max({ta, tc, tm}) - .01) break;
			const bool edge = k == 0 || k == across - 1;
			const uint32_t rgb = edge ? PANES[(i % 2) * 7] : PANES[r.Below(7)];
			const Paint p = Vary(Made(Surface::Glass, rgb, .15), r, .2);
			auto cut = [&](double v, double t) { return std::min(v, std::max(t, z)); };
			/* Diamonds of two triangles above and two below. */
			const V3 low[] = {{x, a, z}, {x, c, z}}, high[] = {{x, c, cut(u, tc)}, {x, a, cut(u, ta)}}, top{x, m, cut(u, tm)};
			if (Len(Cross(low[1] - low[0], top - low[0])) > 1e-6) s.Tri(low[0], low[1], top, p);
			const Paint q = Vary(Made(Surface::Glass, PANES[(i + k) % 2 == 0 ? 6 : r.Below(7)], .15), r, .2);
			if (Len(Cross(high[0] - low[1], top - low[1])) > 1e-6) s.Tri(low[1], high[0], top, q);
			if (Len(Cross(low[0] - high[1], top - high[1])) > 1e-6) s.Tri(high[1], low[0], top, q);
			s.Bar({x + .004, a, z}, {x + .004, c, z}, .008, .008, 4, Lead, false);
			if (tm > u) for (double e : {a, c}) if (b.Height(e) > z + .05) s.Bar({x + .004, e, z}, {x + .004, m, u}, .007, .007, 4, Lead, false);
		}
	}
}

void ArchWindow(Shape &s, bool tall)
{
	const V3 size = OpeningSize(tall ? Slot::Kind::TallWindow : Slot::Kind::ArchWindow);
	Random r(tall ? 8110 : 8100);
	const double w = size.y / 2, h = size.z;
	const Bend b{w, h, true};
	Coloured(s, b, -w, w, 0, -.20, tall ? .175 : .183, r);
	ArchStones(s, b, 0, r);
	/* Stone bars: one in the middle that forks into two small arches, with a ring above. */
	const double fork = b.Spring() - .10, x0 = -.21, x1 = -.09;
	s.Box({x0, -.045, 0}, {x1, .045, fork + .02}, Limestone, .015);
	const Bend small{w / 2, fork + w * .72, true};
	const auto arch = small.Line(5);
	for (double k : {-1.0, 1.0}) {
		std::vector<V3> p;
		for (const V3 &q : arch) p.push_back({-.15, q.y + k * w / 2, q.z});
		s.Tube(p, .036, .036, 6, Limestone);
	}
	std::vector<V3> ring;
	const double rz = b.top - b.Rise() * (tall ? .36 : .36), rr = w * .26;
	for (int i = 0; i <= 16; i++) { const double t = 2 * Pi * i / 16; ring.push_back({-.15, rr * std::cos(t), rz + rr * std::sin(t)}); }
	s.Tube(ring, .032, .032, 6, Limestone);
	if (tall) for (double z : {1.15, 2.3}) s.Box({-.20, -w, z - .025}, {-.12, w, z + .025}, Limestone, .01);
	/* Sill that sheds the rain. */
	s.Box({-.24, -w - .18, -.17}, {.12, w + .18, -.002}, Limestone, .03);
}

void Rose(Shape &s)
{
	Random r(8120);
	constexpr double HALF = 1.0, R = .84;
	const V3 c{0, 0, HALF};
	auto on = [&](double t, double q, double x) { return V3{x, q * std::cos(t), HALF + q * std::sin(t)}; };
	constexpr int N = 32;
	for (int i = 0; i < N; i++) { // Stone from the square hole to the round one.
		const double t = 2 * Pi * i / N, u = 2 * Pi * (i + 1) / N;
		auto square = [&](double a) { const double m = std::max(std::abs(std::cos(a)), std::abs(std::sin(a))); return V3{.012, HALF * std::cos(a) / m, HALF + HALF * std::sin(a) / m}; };
		s.Quad(on(t, R, .012), square(t), square(u), on(u, R, .012), Limestone.Times(.94));
		s.Quad(on(t, R, -.24), on(t, R, .012), on(u, R, .012), on(u, R, -.24), Limestone.Times(.8));
	}
	for (int i = 0; i < 20; i++) {
		const double t = 2 * Pi * (i + .03) / 20, u = 2 * Pi * (i + .97) / 20;
		const V3 o[] = {on(t, R + .005, 0), on(t, R + .19, 0), on(u, R + .19, 0), on(u, R + .005, 0)};
		s.Plate(o, -.02, .05 + r.In(0, .015), Vary(Limestone, r, .08));
	}
	/* Glass: a heart, and eight petals of two shades. */
	constexpr uint32_t PANES[] = {0x2F5F9A, 0xB8392F, 0xE2A73A, 0x3B8A5E};
	for (int i = 0; i < 16; i++) {
		const double t = 2 * Pi * i / 16, u = 2 * Pi * (i + 1) / 16;
		s.Tri({-.18, 0, c.z}, on(t, .2, -.18), on(u, .2, -.18), Made(Surface::Glass, 0xE2A73A, .15));
		const Paint a = Vary(Made(Surface::Glass, PANES[(i / 2) % 2], .15), r, .15), b = Vary(Made(Surface::Glass, i % 2 == 0 ? 0x86B7CF : PANES[2 + i / 2 % 2], .15), r, .15);
		s.Quad(on(t, .2, -.18), on(t, .55, -.18), on(u, .55, -.18), on(u, .2, -.18), a);
		s.Quad(on(t, .55, -.18), on(t, R, -.18), on(u, R, -.18), on(u, .55, -.18), b);
	}
	auto ring = [&](V3 m, double q, double thick) { std::vector<V3> p; for (int i = 0; i <= 20; i++) { const double t = 2 * Pi * i / 20; p.push_back(m + V3{0, q * std::cos(t), q * std::sin(t)}); } s.Tube(p, thick, thick, 6, Limestone); };
	ring({-.14, 0, c.z}, .20, .035);
	for (int i = 0; i < 8; i++) {
		const double t = 2 * Pi * i / 8;
		s.Bar(on(t, .2, -.14), on(t, R, -.14), .03, .03, 6, Limestone, false);
		ring(on(t + Pi / 8, .60, -.14), .17, .024);
	}
}

/** Flat boards below an arch, of one leaf of a door. */
void Planks(Shape &s, const Bend &b, double y0, double y1, double x0, double x1, double low, int count, const Paint &paint, Random &r)
{
	for (int i = 0; i < count; i++) {
		const double a = y0 + (y1 - y0) * i / count + .004, c = y0 + (y1 - y0) * (i + 1) / count - .004;
		const V3 o[] = {{0, a, low}, {0, c, low}, {0, c, b.Height(c) - .005}, {0, a, b.Height(a) - .005}};
		s.Plate(o, x0, x1 + r.Around(.003), Vary(paint, r, .08));
	}
}

/** Iron hinge that splits into two curls. k = 1 when it starts on the right. */
void Strap(Shape &s, double x, double y, double z, double k, double length)
{
	s.Box({x, std::min(y, y - k * length * .7), z - .03}, {x + .022, std::max(y, y - k * length * .7), z + .03}, Iron, .006);
	for (double up : {-1.0, 1.0}) {
		std::vector<V3> curl;
		for (int i = 0; i <= 12; i++) { const double t = i / 12.0, a = -Pi / 2 + t * 4.2, q = .085 * (1 - .55 * t); curl.push_back({x + .012, y - k * (length * .68 + .10 * t + q * std::cos(a) * .9), z + up * (.085 + q * std::sin(a))}); }
		s.Tube(curl, .013, .008, 5, Iron);
	}
	const V3 tip[] = {{0, y - k * length, z}, {0, y - k * (length * .7), z - k * .045}, {0, y - k * (length * .7), z + k * .045}};
	s.Plate(tip, x, x + .02, Iron);
	for (int i = 0; i < 4; i++) s.Blob({x + .022, y - k * (.08 + i * length * .17), z}, {.012, .014, .014}, 6, Iron);
}

void GreatDoor(Shape &s)
{
	Random r(8130);
	const V3 size = OpeningSize(Slot::Kind::GreatDoor);
	const double w = size.y / 2, h = size.z;
	const Bend b{w, h, true};
	ArchStones(s, b, 0, r, .24, -.30);
	/* Smaller arches step back, with thin columns below them. */
	for (int i = 0; i < 2; i++) {
		const double in = .07 + i * .10, x = -.05 - i * .09;
		const Bend c{w - in, h - in * 1.25, true};
		std::vector<V3> p;
		for (const V3 &q : c.Line(9)) p.push_back({x, q.y, q.z});
		s.Tube(p, .052, .052, 8, Limestone.Times(1.03));
		for (double k : {-1.0, 1.0}) s.Lathe({x, k * (w - in), .0}, {{.075, 0}, {.075, .10}, {.05, .17}, {.045, c.Spring() - .22}, {.05, c.Spring() - .20}, {.085, c.Spring() - .05}, {.085, c.Spring() + .01}, {0, c.Spring() + .012}}, 12, Limestone.Times(1.03));
	}
	const Bend leaf{w - .19, h - .24, true};
	Planks(s, leaf, -leaf.half, -.006, -.27, -.21, .02, 5, Tinted, r);
	Planks(s, leaf, .006, leaf.half, -.27, -.21, .02, 5, Tinted, r);
	for (double k : {-1.0, 1.0}) {
		for (double z : {.42, 1.25, 1.95}) Strap(s, -.208, k * (leaf.half - .02), z, k, .60);
		s.Bar({-.20, k * .13, 1.08}, {-.16, k * .13, 1.08}, .035, .03, 10, Iron);
		std::vector<V3> ring;
		for (int i = 0; i <= 14; i++) { const double t = 2 * Pi * i / 14; ring.push_back({-.155, k * .13 + .07 * std::sin(t), 1.0 + .07 * std::cos(t)}); }
		s.Tube(ring, .012, .012, 6, Iron);
	}
	s.Box({-.32, -w - .02, -.12}, {.16, w + .02, 0}, Limestone, .025);
}

void BarnDoor(Shape &s)
{
	Random r(8140);
	const V3 size = OpeningSize(Slot::Kind::BarnDoor);
	const double w = size.y / 2, h = size.z;
	/* Oak posts, and a heavy beam above on two braces. */
	for (double k : {-1.0, 1.0}) {
		s.Box({-.28, std::min(k * w, k * (w - .10)), 0}, {.06, std::max(k * w, k * (w - .10)), h - .002}, Oak, .02);
		s.Box({-.04, std::min(k * w, k * (w + .16)), -.05}, {.09, std::max(k * w, k * (w + .16)), h}, Vary(Oak, r, .08), .025);
	}
	s.Box({-.05, -w - .30, h}, {.14, w + .30, h + .30}, DarkOak, .035);
	for (int leaf = 0; leaf < 2; leaf++) {
		const double k = leaf == 0 ? -1 : 1, y0 = leaf == 0 ? -w + .11 : .008, y1 = leaf == 0 ? -.008 : w - .11, m = (y0 + y1) / 2;
		constexpr int BOARDS = 6;
		for (int i = 0; i < BOARDS; i++) s.Box({-.17, y0 + (y1 - y0) * i / BOARDS + .004, .05}, {-.115 + r.Around(.004), y0 + (y1 - y0) * (i + 1) / BOARDS - .004, h - .04}, Vary(Tinted, r, .09), .009);
		for (double z : {.24, h / 2, h - .22}) s.Box({-.12, y0 + .01, z - .095}, {-.06, y1 - .01, z + .095}, Made(Surface::Plain, 0xFBF5E6, .6), .012);
		for (double y : {y0 + .08, y1 - .08}) s.Box({-.119, y - .075, .335}, {-.063, y + .075, h - .315}, Made(Surface::Plain, 0xFBF5E6, .6), .012);
		for (int part = 0; part < 2; part++) {
			const double low = part == 0 ? .34 : h / 2 + .10, high = part == 0 ? h / 2 - .10 : h - .32;
			s.Beam({-.092, m - k * (y1 - m - .16), low}, {-.092, m + k * (y1 - m - .16), high}, {1, 0, 0}, .048, .13, Made(Surface::Plain, 0xFBF5E6, .6), .01);
		}
		for (double z : {.24, h - .22}) s.Box({-.062, leaf == 0 ? y0 - .02 : y1 - .85, z - .035}, {-.04, leaf == 0 ? y0 + .85 : y1 + .02, z + .035}, Iron, .006);
	}
	s.Beam({-.03, -.42, 1.28}, {-.03, .42, 1.28}, {1, 0, 0}, .07, .10, Oak, .015);
	for (double y : {-.28, .28}) s.Box({-.062, y - .04, 1.18}, {.02, y + .04, 1.225}, Iron, .006);
	s.Box({-.30, -w, -.10}, {.08, w, .035}, Rubble, .02);
	/* A horseshoe for luck. */
	std::vector<V3> shoe;
	for (int i = 0; i <= 12; i++) { const double t = Pi * (.80 + 1.4 * i / 12); shoe.push_back({.155, .085 * std::cos(t + 0.0), h + .16 + .10 * std::sin(t)}); }
	s.Tube(shoe, .016, .016, 6, Zinc);
}

void CoachGate(Shape &s)
{
	Random r(8150);
	const V3 size = OpeningSize(Slot::Kind::CoachGate);
	const double w = size.y / 2, h = size.z;
	const Bend b{w - .01, h - .01, false};
	constexpr double DEEP = -2.1;
	ArchStones(s, b, 0, r, .30, -.30);
	/* The passage behind it, with light plaster and a gate at its end. */
	const Paint wall = Made(Surface::Plaster, 0xE2CFA8, .9);
	const auto line = b.Line(9);
	for (size_t i = 0; i + 1 < line.size(); i++) s.Quad({DEEP, line[i + 1].y, line[i + 1].z}, {-.30, line[i + 1].y, line[i + 1].z}, {-.30, line[i].y, line[i].z}, {DEEP, line[i].y, line[i].z}, wall);
	s.Quad({DEEP, -b.half, 0}, {DEEP, -b.half, b.Spring()}, {-.02, -b.half, b.Spring()}, {-.02, -b.half, 0}, wall);
	s.Quad({-.02, b.half, 0}, {-.02, b.half, b.Spring()}, {DEEP, b.half, b.Spring()}, {DEEP, b.half, 0}, wall);
	for (int i = 0; i < 12; i++) for (int k = 0; k < 14; k++) { // Cobbles.
		const double x = -.02 - (i + .5) * .175, y = -w + .02 + (k + (i % 2 == 0 ? .25 : .75)) * (2 * w - .04) / 14;
		s.Blob({x, y, -.035 + r.Around(.008)}, {.085, .10, .05}, 8, Vary(Rubble.Times(.9), r, .16));
	}
	s.Box({DEEP, -w, -.12}, {.02, w, -.03}, Soil, .001);
	const Bend leaf{w - .02, h - .02, false};
	Planks(s, leaf, -leaf.half, -.008, DEEP + .02, DEEP + .08, .05, 7, Tinted, r);
	Planks(s, leaf, .008, leaf.half, DEEP + .02, DEEP + .08, .05, 7, Tinted, r);
	for (double k : {-1.0, 1.0}) {
		for (double z : {.5, 1.7}) Strap(s, DEEP + .085, k * (leaf.half - .02), z, k, 1.1);
		s.Lathe({.16, k * (w + .16), -.3}, {{.17, 0}, {.17, .55}, {.13, .8}, {.05, .92}, {0, .93}}, 12, Rubble); // Stones that keep wheels off the wall.
	}
	/* A lamp in the arch. */
	s.Bar({-.55, 0, h - .52}, {-.55, 0, h - .001}, .012, .012, 6, Iron);
	Lantern(s, {-.55, 0, h - .50}, 1.2);
}

void Louvre(Shape &s)
{
	Random r(8160);
	const V3 size = OpeningSize(Slot::Kind::Louvre);
	const double w = size.y / 2, h = size.z;
	const Bend b{w, h, true};
	ArchStones(s, b, 0, r, .13);
	s.Quad({-.26, -w, 0}, {-.26, w, 0}, {-.26, w, h}, {-.26, -w, h}, Void);
	for (double z = .10; z < h - .2; z += .175) {
		const double y = b.At(z + .06) - .01;
		if (y > .06) s.Beam({-.13, -y, z}, {-.13, y, z}, {.8, 0, -.6}, .22, .03, Vary(Oak, r, .12), .006);
	}
	s.Box({-.06, -.035, 0}, {.0, .035, h - .06}, Limestone, .01);
	s.Box({-.24, -w - .12, -.12}, {.10, w + .12, -.002}, Limestone, .02);
}

void HayDoor(Shape &s)
{
	Random r(8170);
	const V3 size = OpeningSize(Slot::Kind::HayDoor);
	const double w = size.y / 2, h = size.z;
	/* It stands open, and hay hangs out. */
	s.Quad({-.55, -w, 0}, {-.55, w, 0}, {-.55, w, h}, {-.55, -w, h}, Void);
	s.Quad({-.55, -w, 0}, {-.55, -w, h}, {0, -w, h}, {0, -w, 0}, Void.Times(1.5));
	s.Quad({0, w, 0}, {0, w, h}, {-.55, w, h}, {-.55, w, 0}, Void.Times(1.5));
	const Paint hay = Made(Surface::Leaf, 0xD9B355, .9);
	s.Blob({-.32, -.05, .10}, {.30, w - .03, .48}, 16, Made(Surface::Cloth, 0xC49A42, .95));
	for (int i = 0; i < 520; i++) {
		const double t = r.In(0, Pi), y = r.Around(w - .08), z = .10 + .46 * std::sin(t) * std::sqrt(std::max(0.0, 1 - y * y / (w * w))), x = -.32 + .31 * std::cos(t);
		const V3 way = Norm({r.In(-.2, 1), r.Around(1), r.Around(.7)});
		Leaf(s, {std::min(x, .02), y, std::max(.02, z)}, way, {.3, 0, 1}, r.In(.10, .20), .014, Vary(hay, r, .22));
	}
	for (int i = 0; i < 70; i++) { const double y = r.Around(w - .15), z = r.In(-.02, .06); Leaf(s, {.03, y, z}, Norm({.35, r.Around(.4), -1}), {1, 0, .2}, r.In(.12, .28), .014, Vary(hay, r, .22)); }
	for (double k : {-1.0, 1.0}) {
		s.Box({-.05, std::min(k * w, k * (w + .13)), -.04}, {.07, std::max(k * w, k * (w + .13)), h}, Vary(Oak, r, .08), .018);
		const Placed placed(s, s.at.Moved({.075, k * (w + .14), 0}).Turned(k * -.22));
		for (int i = 0; i < 3; i++) s.Box({0, k > 0 ? i * .19 + .004 : -(i + 1) * .19 + .004, .02}, {.035, k > 0 ? (i + 1) * .19 - .004 : -i * .19 - .004, h - .03}, Vary(Tinted, r, .09), .007);
		for (double z : {.25, h - .27}) s.Box({.03, k > 0 ? .02 : -.55, z - .05}, {.06, k > 0 ? .55 : -.02, z + .05}, Tinted.Times(.85), .008);
	}
	s.Box({-.05, -w - .22, h}, {.10, w + .22, h + .17}, DarkOak, .02);
	s.Box({-.30, -w - .16, -.13}, {.12, w + .16, -.002}, Oak, .02);
	/* Beam with a wheel and a rope, to pull up the hay. */
	s.Beam({-.1, 0, h + .42}, {1.15, 0, h + .42}, {0, 1, 0}, .13, .16, DarkOak, .02);
	s.Beam({.02, 0, h + .16}, {.55, 0, h + .36}, {0, 1, 0}, .07, .08, DarkOak, .012);
	s.Bar({1.0, 0, h + .20}, {1.0, 0, h + .35}, .012, .012, 6, Iron);
	s.Bar({1.0, -.035, h + .13}, {1.0, .035, h + .13}, .10, .10, 16, Iron);
	const V3 rope[] = {{1.10, 0, h + .13}, {1.105, 0, h - .3}, {1.10, 0, h - 1.0}, {1.10, 0, h - 1.55}};
	s.Tube(rope, .014, .014, 6, Rope);
	const V3 hook[] = {{1.10, 0, h - 1.54}, {1.10, 0, h - 1.68}, {1.15, 0, h - 1.75}, {1.20, 0, h - 1.68}};
	s.Tube(hook, .014, .009, 6, Iron);
}

void WideWindow(Shape &s)
{
	Random r(8180);
	const V3 size = OpeningSize(Slot::Kind::WideWindow);
	const double w = size.y / 2, h = size.z, x = -.17;
	s.Quad({x, -w, 0}, {x, w, 0}, {x, w, h}, {x, -w, h}, Glass);
	const Paint cloth = Made(Surface::Glass, 0xF1E4C6, .18);
	for (double k : {-1.0, 1.0}) for (int i = 0; i < 3; i++) { // Curtains in folds.
		const double a = k * (w - .07 * i), b = k * (w - .07 * (i + 1));
		s.Quad({x + .004, std::min(a, b), .0}, {x + .004, std::max(a, b), .0}, {x + .004, std::max(a, b), h}, {x + .004, std::min(a, b), h}, cloth.Times(i % 2 == 0 ? .95 : .7));
	}
	for (double k : {-1.0, 1.0}) s.Box({-.24, k * (w - .035) - .035, 0}, {-.09, k * (w - .035) + .035, h}, Joinery);
	for (double z : {.035, h - .035}) s.Box({-.238, -w + .07, z - .035}, {-.093, w - .07, z + .035}, Joinery);
	for (double y : {-w / 3, w / 3}) s.Box({-.2, y - .032, .07}, {-.08, y + .032, h - .07}, Joinery);
	s.Box({-.198, -w + .07, h * .64}, {-.083, w - .07, h * .64 + .065}, Joinery);
	for (int i = 0; i < 3; i++) for (double z : {h * .33, h * .83}) { const double y = (i - 1) * 2 * w / 3; s.Box({-.19, y - w / 3 + .035, z - .012}, {-.12, y + w / 3 - .035, z + .012}, Joinery, .005); }
	/* A flat arch of bricks around a stone. */
	constexpr int BRICKS = 13;
	for (int i = 0; i < BRICKS; i++) {
		const double t = i - (BRICKS - 1) / 2.0, a = t * .128 - .058, b = a + .116, lean = t * .012;
		const bool key = i == BRICKS / 2;
		const V3 o[] = {{0, a, h}, {0, b, h}, {0, b + lean + .006 * (t > 0), h + (key ? .34 : .27)}, {0, a + lean, h + (key ? .34 : .27)}};
		s.Plate(o, -.04, key ? .075 : .05, key ? Limestone : Vary(RedBrick, r, .12));
	}
	s.Box({-.24, -w - .15, -.11}, {.14, w + .15, .012}, Limestone, .022);
	for (double y : {-w * .8, w * .8}) s.Box({0, y - .055, -.24}, {.10, y + .055, -.105}, Limestone, .02);
}

/* ---- Things of a church. ---- */

void Buttress(Shape &s)
{
	/* 5.6 m high, against a wall. */
	Random r(8200);
	const double top[] = {2.7, 5.1}, deep[] = {1.05, .62};
	double low = -3;
	for (int part = 0; part < 2; part++) {
		int row = 0;
		for (double z = low; z < top[part] - .05; row++) {
			const double tall = z < -.4 ? .65 : .34, z1 = std::min(z + tall, top[part]);
			const double cut = row % 2 == 0 ? .0 : .09;
			s.Box({-.05, -.36, z + .006}, {deep[part] - .28 + cut, .36, z1 - .006}, Vary(Limestone.Times(.95), r, .07), .022);
			s.Box({deep[part] - .29 + cut, -.36 + r.In(0, .012), z + .006}, {deep[part], .36 - r.In(0, .012), z1 - .006}, Vary(Limestone, r, .07), .022);
			z = z1;
		}
		/* Slanting stones that shed the rain. */
		const double x0 = part == 0 ? deep[1] - .04 : -.05, x1 = deep[part] + .07, z = top[part], rise = (x1 - x0) * 1.05;
		const Placed placed(s, s.at.Turned(-Pi / 2)); // x along the wall now, y outwards.
		const V3 o[] = {{0, x0, z}, {0, x1, z}, {0, x1, z + .09}, {0, x0, z + .09 + rise}};
		s.Plate(o, -.41, .41, Limestone);
		low = top[part] + .05;
	}
}

void Cross_(Shape &s)
{
	/* Stands on the end of a roof. */
	s.Lathe({0, 0, -.05}, {{.12, 0}, {.12, .10}, {.06, .18}, {.05, .24}, {0, .245}}, 12, Limestone);
	s.Box({-.05, -.065, .15}, {.05, .065, 1.12}, Limestone, .02);
	s.Box({-.048, -.33, .68}, {.048, .33, .81}, Limestone, .02);
	std::vector<V3> ring;
	for (int i = 0; i <= 20; i++) { const double t = 2 * Pi * i / 20; ring.push_back({0, .20 * std::cos(t), .745 + .20 * std::sin(t)}); }
	s.Tube(ring, .03, .03, 8, Limestone);
}

void StepsWide(Shape &s)
{
	/* Three broad steps. The top is at z = 0, and they reach 1.6 m out. */
	Random r(8210);
	for (int i = 0; i < 3; i++) {
		const double half = 1.45 + i * .32, out = .85 + i * .36, z = -i * .16;
		s.Box({0, -half, -1.6 - i * .02}, {out - .03, half, z - .10}, Rubble, .02);
		const int count = 4 + i;
		for (int k = 0; k < count; k++) s.Box({0, -half + 2 * half * k / count + .005, z - .11}, {out + r.In(0, .015), -half + 2 * half * (k + 1) / count - .005, z + (i == 0 ? 0 : -.002)}, Vary(Limestone, r, .07), .025);
	}
}

void Ramp(Shape &s)
{
	/* From a barn door down to the yard: 2.4 m long, and .35 m down. */
	Random r(8220);
	for (int i = 0; i < 10; i++) for (int k = 0; k < 12; k++) {
		const double x = .04 + i * .24, z = -.01 - x * .145;
		const double y = -1.75 + (k + (i % 2 == 0 ? .0 : .5)) * .28, y1 = std::min(1.75, y + .27);
		if (y1 - y < .08) continue;
		s.Box({x, y, z - .5}, {x + .23, y1, z + r.Around(.010)}, Vary(Rubble, r, .13), .03);
	}
	for (double k : {-1.0, 1.0}) s.Beam({.04, k * 1.83, -.06}, {2.45, k * 1.83, -.40}, {0, 1, 0}, .16, .5, Limestone, .03);
}

/* ---- Inn and yard. ---- */

void InnSign(Shape &s)
{
	/* A post on the wall with a golden sun. */
	s.Box({-.01, -.05, -.62}, {.04, .05, .32}, Iron, .01);
	s.Beam({0, 0, .16}, {1.55, 0, .16}, {0, 1, 0}, .05, .07, Iron, .01);
	const V3 arch[] = {{.03, 0, -.55}, {.25, 0, -.42}, {.50, 0, -.12}, {.62, 0, .13}};
	s.Tube(arch, .02, .014, 8, Iron);
	for (int n = 0; n < 2; n++) { std::vector<V3> curl; for (int i = 0; i <= 18; i++) { const double t = i / 18.0, a = t * 5.0, q = .16 * (1 - .75 * t); curl.push_back({.30 + n * .75 + q * std::cos(a), 0, .36 + q * std::sin(a) - .02}); } s.Tube(curl, .013, .008, 6, Iron); }
	s.Blob({1.57, 0, .16}, {.05, .05, .05}, 10, Brass);
	for (double x : {.68, 1.32}) s.Bar({x, 0, .13}, {x, 0, -.06}, .009, .009, 5, Iron);
	const Placed placed(s, s.at.Moved({1.0, 0, -.52}).Turned(Pi / 2));
	const Paint gold = Made(Surface::Metal, 0xF0B93C, .35);
	const V3 shield[] = {{0, -.44, .44}, {0, -.44, -.18}, {0, -.26, -.44}, {0, 0, -.56}, {0, .26, -.44}, {0, .44, -.18}, {0, .44, .44}};
	s.Plate(shield, -.022, .022, gold);
	std::vector<V3> inner;
	for (const V3 &p : shield) inner.push_back({0, p.y * .90, p.z * .90 - .003});
	s.Plate(inner, -.032, .032, Tinted);
	for (double k : {0.0, 1.0}) {
		const Placed side(s, s.at.Moved({k > 0 ? -.03 : .03, 0, 0}).Turned(k * Pi));
		s.Blob({.0, 0, .02}, {.04, .15, .15}, 18, gold);
		for (int i = 0; i < 12; i++) { const double t = i * Pi / 6, q = i % 2 == 0 ? .33 : .27; const V3 d{0, std::cos(t), std::sin(t)}, n{0, -std::sin(t), std::cos(t)}; const V3 o[] = {V3{0, 0, .02} + d * .17 - n * .035, V3{0, 0, .02} + d * q, V3{0, 0, .02} + d * .17 + n * .035}; s.Plate(o, .0, .015, gold); }
		for (double y : {-.05, .05}) s.Blob({.038, y, .055}, {.008, .016, .02}, 8, Iron);
		const V3 smile[] = {{.038, -.065, -.02}, {.041, -.03, -.045}, {.042, 0, -.052}, {.041, .03, -.045}, {.038, .065, -.02}};
		s.Tube(smile, .008, .008, 5, Iron);
	}
}

void Table(Shape &s)
{
	/* Round table with a cloth, a sunshade, four stools and something to drink. */
	Random r(8230);
	s.Bar({0, 0, 0}, {0, 0, .73}, .045, .045, 10, Iron);
	for (int i = 0; i < 3; i++) { const double t = i * 2 * Pi / 3; const V3 leg[] = {{.02 * std::cos(t), .02 * std::sin(t), .22}, {.2 * std::cos(t), .2 * std::sin(t), .12}, {.34 * std::cos(t), .34 * std::sin(t), .015}}; s.Tube(leg, .022, .022, 6, Iron); }
	s.Bar({0, 0, .72}, {0, 0, .76}, .55, .55, 28, Pine);
	const Paint white = Made(Surface::Cloth, 0xFFF7E6, .9), red = Made(Surface::Cloth, 0xFFFFFF, .9, true);
	constexpr int N = 8; // Cloth in squares, turned over the round top.
	for (int i = 0; i < N; i++) for (int k = 0; k < N; k++) {
		const double a = -.44 + i * .11, b = -.44 + k * .11;
		auto z = [](double x, double y) { return .7635 - std::max(0.0, std::hypot(x, y) - .52) * 1.8; };
		s.Quad({a, b, z(a, b)}, {a + .11, b, z(a + .11, b)}, {a + .11, b + .11, z(a + .11, b + .11)}, {a, b + .11, z(a, b + .11)}, (i + k) % 2 == 0 ? white : red);
	}
	for (int i = 0; i < 3; i++) { // Mugs.
		const double t = i * 2.1 + .5, x = .3 * std::cos(t), y = .3 * std::sin(t);
		s.Lathe({x, y, .765}, {{.04, 0}, {.045, .02}, {.042, .12}, {.034, .12}, {0, .115}}, 12, Made(Surface::Glass, 0xD9962E, .2));
		s.Blob({x, y, .885}, {.040, .040, .018}, 10, White);
		const V3 ear[] = {{x + .042, y, .865}, {x + .08, y, .855}, {x + .08, y, .81}, {x + .042, y, .80}};
		s.Tube(ear, .008, .008, 6, Made(Surface::Glass, 0xD9962E, .2));
	}
	s.Lathe({-.12, .1, .765}, {{.07, 0}, {.08, .03}, {.10, .05}, {0, .045}}, 14, White);
	for (int i = 0; i < 5; i++) s.Blob({-.12 + r.Around(.04), .1 + r.Around(.04), .83}, {.035, .028, .025}, 8, Vary(Made(Surface::Plain, 0xD08A42, .8), r, .12));
	for (int i = 0; i < 4; i++) { // Stools.
		const double t = i * Pi / 2 + .4 + r.Around(.12);
		const Placed placed(s, s.at.Moved({.92 * std::cos(t), .92 * std::sin(t), 0}));
		s.Bar({0, 0, .42}, {0, 0, .465}, .185, .19, 20, Vary(Pine, r, .08));
		for (int k = 0; k < 3; k++) { const double u = k * 2 * Pi / 3 + t; s.Bar({.19 * std::cos(u), .19 * std::sin(u), 0}, {.10 * std::cos(u), .10 * std::sin(u), .43}, .018, .022, 7, Oak); }
	}
	/* Sunshade. */
	s.Bar({0, 0, .76}, {0, 0, 2.42}, .024, .022, 10, Pine);
	constexpr int PARTS = 16;
	for (int i = 0; i < PARTS; i++) {
		const double t = 2 * Pi * i / PARTS, u = 2 * Pi * (i + 1) / PARTS;
		const Paint &p = i / 2 % 2 == 0 ? red : white;
		auto on = [&](double a, int n, double q, double z) { const double g = n % 2 == 0 ? q : q * .965; return V3{g * std::cos(a), g * std::sin(a), z}; };
		const V3 top{0, 0, 2.44}, m0 = on(t, i, .75, 2.27), m1 = on(u, i + 1, .75, 2.27), e0 = on(t, i, 1.45, 1.98), e1 = on(u, i + 1, 1.45, 1.98), down{0, 0, -.02};
		s.Tri(top, m0, m1, p);
		s.Quad(m0, e0, e1, m1, p);
		s.Tri(top + down, m1 + down, m0 + down, p.Times(.65));
		s.Quad(m1 + down, e1 + down, e0 + down, m0 + down, p.Times(.65));
		const V3 f{0, 0, -.13};
		s.Quad(e0 + f, e1 + f, e1, e0, p);
		s.Quad(e1 * .995 + f + V3{0, 0, .01}, e0 * .995 + f + V3{0, 0, .01}, e0 * .995, e1 * .995, p.Times(.7));
		if (i % 2 == 0) s.Bar({0, 0, 1.93}, m0 + down, .008, .008, 5, Pine, false);
	}
	s.Blob({0, 0, 2.47}, {.035, .035, .05}, 10, Pine);
}

void Notice(Shape &s)
{
	Random r(8240);
	for (double y : {-.55, .55}) { s.Box({-.05, y - .05, -.5}, {.05, y + .05, 1.95}, Oak, .015); s.Blob({0, y, 1.98}, {.055, .055, .06}, 10, Oak); }
	s.Box({-.03, -.50, .85}, {.03, .50, 1.75}, Pine, .008);
	for (double z : {.85, 1.75}) s.Box({-.045, -.50, z - .035}, {.045, .50, z + .035}, Oak, .01);
	for (double k : {-1.0, 1.0}) s.Beam({k * .14, -.75, 1.90}, {k * .14, .75, 1.90}, {.8, 0, -k * .6}, .34, .035, Vary(Oak, r, .06), .008);
	constexpr uint32_t SHEETS[] = {0xFFF9E8, 0xF7E6A8, 0xBFD9E4, 0xF3C2B0};
	for (double k : {0.0, 1.0}) {
		const Placed placed(s, s.at.Turned(k * Pi));
		for (int i = 0; i < 6; i++) {
			const double y = -.33 + i % 3 * .32 + r.Around(.02), z = 1.10 + i / 3 * .38 + r.Around(.02), a = .11, b = .14;
			const Placed sheet(s, s.at.Moved({.033, y, z}).Rolled(r.Around(.09)));
			s.Box({0, -a, -b}, {.005, a, b}, Made(Surface::Plain, SHEETS[r.Below(4)], .9), .001);
			for (int n = 0; n < 4; n++) s.Box({.004, -a * .75, b * .5 - n * .055 - .008}, {.0065, a * r.In(.2, .75), b * .5 - n * .055 + .008}, Made(Surface::Plain, 0x5B5148, .9), .0005);
			s.Blob({.008, 0, b * .82}, {.008, .012, .012}, 8, Made(Surface::Metal, 0xC8402F, .4));
		}
	}
}

/* ---- School yard. ---- */

void Swing(Shape &s)
{
	Random r(8250);
	const Paint frame = Tinted;
	for (double y : {-1.7, 1.7}) for (double k : {-1.0, 1.0}) s.Bar({k * .75, y, -.2}, {0, y * .97, 2.45}, .05, .045, 12, frame);
	s.Bar({0, -1.85, 2.43}, {0, 1.85, 2.43}, .055, .055, 14, frame);
	for (double y : {-1.7, 1.7}) s.Bar({-.34, y * .987, 1.25}, {.34, y * .987, 1.25}, .03, .03, 10, frame);
	for (int i = 0; i < 2; i++) {
		const double y = i == 0 ? -.75 : .75, lean = i == 0 ? .10 : -.05;
		for (double k : {-1.0, 1.0}) s.Bar({0, y + k * .24, 2.39}, {lean, y + k * .24, .55}, .011, .011, 6, Rope);
		s.Box({lean - .12, y - .28, .51}, {lean + .12, y + .28, .55}, Made(Surface::Wood, 0xD8452F, .6), .012);
		s.Blob({0, y, -.045}, {.55, .42, .06}, 16, Made(Surface::Plain, 0xB99565, .95)); // Bare ground below the feet.
	}
}

void Hopscotch(Shape &s)
{
	/* Paving with a game in chalk, 1.5 m by 4.8 m. The numbers are left out, and a stone lies on it. */
	Random r(8260);
	for (int i = 0; i < 8; i++) for (int k = 0; k < 3; k++) s.Box({-2.4 + i * .6 + .006, -.75 + k * .5 + .006, -.3}, {-2.4 + (i + 1) * .6 - .006, -.75 + (k + 1) * .5 - .006, .03 + r.Around(.003)}, Vary(Limestone.Times(.85), r, .07), .012);
	const Paint chalk[] = {Made(Surface::Plain, 0xFFFFFF, .95), Made(Surface::Plain, 0xF7B6C6, .95), Made(Surface::Plain, 0xF7E08A, .95), Made(Surface::Plain, 0x9FD3EE, .95)};
	auto line = [&](double x0, double y0, double x1, double y1, const Paint &p) { s.Beam({x0, y0, .036}, {x1, y1, .036}, {0, 0, 1}, .008, .035, p, .001); };
	int n = 0;
	auto cell = [&](double x, double y) { const Paint &p = chalk[n++ % 4]; const double q = .235; line(x - q, y - q, x + q, y - q, p); line(x + q, y - q, x + q, y + q, p); line(x + q, y + q, x - q, y + q, p); line(x - q, y + q, x - q, y - q, p); };
	for (double x : {-2.05, -1.55}) cell(x, 0);
	for (double y : {-.255, .255}) cell(-1.05, y);
	cell(-.55, 0);
	for (double y : {-.255, .255}) cell(-.05, y);
	cell(.45, 0);
	for (double y : {-.255, .255}) cell(.95, y);
	for (int i = 0; i < 12; i++) { const double t = Pi * i / 12 - Pi / 2, u = Pi * (i + 1) / 12 - Pi / 2; line(1.25 + .5 * std::cos(t), .5 * std::sin(t), 1.25 + .5 * std::cos(u), .5 * std::sin(u), chalk[1]); }
	s.Blob({-1.52, .05, .055}, {.05, .04, .022}, 10, Rubble);
}

} // namespace

void MakeVillage(Shape &s, int i)
{
	switch (i) {
		case piece::ARCH_WINDOW: ArchWindow(s, false); break;
		case piece::TALL_WINDOW: ArchWindow(s, true); break;
		case piece::ROSE: Rose(s); break;
		case piece::GREAT_DOOR: GreatDoor(s); break;
		case piece::BARN_DOOR: BarnDoor(s); break;
		case piece::COACH_GATE: CoachGate(s); break;
		case piece::LOUVRE: Louvre(s); break;
		case piece::HAY_DOOR: HayDoor(s); break;
		case piece::WIDE_WINDOW: WideWindow(s); break;
		case piece::BUTTRESS: Buttress(s); break;
		case piece::CROSS: Cross_(s); break;
		case piece::STEPS_WIDE: StepsWide(s); break;
		case piece::RAMP: Ramp(s); break;
		case piece::INN_SIGN: InnSign(s); break;
		case piece::TABLE: Table(s); break;
		case piece::NOTICE: Notice(s); break;
		case piece::SWING: Swing(s); break;
		default: Hopscotch(s); break;
	}
}

} // namespace rv::art
