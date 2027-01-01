// Riverfold: sketches of the view from the driver's place, for the concept in Docs/driver-view.md. Not for the game.
// rvart_cabs NAME out.bin   writes a place, the vehicle as it is seen from inside, and its cab, for preview.py. It prints the camera.
#include "../src/hull.h"
#include "rvart/airport.h"
#include "rvart/fence.h"
#include "rvart/life.h"
#include "rvart/line.h"
#include "rvart/plane.h"
#include "rvart/road.h"
#include "rvart/roadside.h"
#include "rvart/ship.h"
#include "rvart/station.h"
#include "rvart/town.h"
#include "rvart/train.h"
#include "rvart/yard.h"
#include <cstdio>
#include <cstring>
#include <set>
#include <string>

using namespace rv::art;
using namespace rv::art::colour;
using namespace rv::art::vehicle;

namespace {

/* ---- Parts of a cab. In the axes of the vehicle: x forward, y left, z up. ---- */

const Paint Lining = Made(Surface::Metal, 0xEFE3C8, .6), Walnut = Made(Surface::Wood, 0x8A5A38, .5), Bakelite = Made(Surface::Plain, 0x2A2422, .35), Face = Made(Surface::Lamp, 0xF7EFD8, .5), Ink = Made(Surface::Plain, 0x1E1C1C, .6), Needle = Made(Surface::Plain, 0xC8321E, .4), Leather = Made(Surface::Cloth, 0x6E4630, .7), Padding = Made(Surface::Plain, 0x3A3D42, .85);

Frame On(const Shape &s, const Frame &f) { return {s.at.At(f.o), s.at.Way(f.x), s.at.Way(f.y), s.at.Way(f.z)}; }
/** Axes on a surface that leans: z runs up along it, y to the left and x away from the driver. */
Frame Lean(V3 at, double back) { Frame f; f.o = at; f.z = Norm({-back, 0, 1}); f.x = Cross(f.y, f.z); return f; }

struct Hole { double u0, u1, v0, v1, round = .08; };
/** Wall in y and z with openings beside each other, .05 m thick, with round corners and a seal around each. */
void Wall(Shape &s, const Frame &f, double u0, double u1, double v0, double v1, std::vector<Hole> holes, const Paint &paint, const Paint &seal, double thick = .05)
{
	const Placed p(s, On(s, f));
	std::sort(holes.begin(), holes.end(), [](const Hole &a, const Hole &b) { return a.u0 < b.u0; });
	double from = u0;
	for (const Hole &h : holes) {
		s.Box({-thick, from, v0}, {0, h.u0, v1}, paint, .004);
		s.Box({-thick, h.u0, v0}, {0, h.u1, h.v0}, paint, .004); s.Box({-thick, h.u0, h.v1}, {0, h.u1, v1}, paint, .004);
		from = h.u1;
		std::vector<V3> ring;
		for (int c = 0; c < 4; c++) {
			const double cu = c == 0 || c == 3 ? h.u1 : h.u0, cv = c < 2 ? h.v1 : h.v0, mu = cu + (cu == h.u1 ? -h.round : h.round), mv = cv + (cv == h.v1 ? -h.round : h.round);
			V3 before;
			for (int i = 0; i <= 8; i++) {
				const double a = Pi / 2 * (c + i / 8.0); const V3 q{0, mu + h.round * std::cos(a), mv + h.round * std::sin(a)};
				ring.push_back({-thick, q.y, q.z});
				if (i) { const V3 o[] = {{0, cu, cv}, before, q}; s.Plate(o, -thick, 0, paint); }
				before = q;
			}
		}
		ring.push_back(ring[0]); ring.push_back(ring[1]);
		s.Tube(ring, .016, .016, 8, seal);
	}
	s.Box({-thick, from, v0}, {0, u1, v1}, paint, .004);
}
/** Shape in x and z, drawn out along y. */
void Along(Shape &s, std::initializer_list<V3> outline, double y0, double y1, const Paint &paint)
{
	Frame f; f.x = {0, 1, 0}; f.y = {-1, 0, 0};
	std::vector<V3> o; for (V3 p : outline) o.push_back({0, -p.x, p.z});
	const Placed p(s, On(s, f));
	s.Plate(o, y0, y1, paint);
}
/** Axes of something flat that looks at the driver: z comes out of it, y is its top and x its right. `lie`: 0 upright, 1 flat. */
Frame Desk(V3 at, double lie) { Frame f; f.o = at; f.z = Norm({-(1 - lie), 0, lie}); f.x = {0, -1, 0}; f.y = Cross(f.z, f.x); return f; }

void Dial(Shape &s, const Frame &f, double r, double value, const Paint &rim, const Paint &face = Face, const Paint &ink = Ink)
{
	const Placed p(s, On(s, f));
	s.Lathe({0, 0, 0}, {{r * 1.14, -.02}, {r * 1.14, .012}, {r * 1.05, .022}, {r, .016}, {r, .006}}, 40, rim);
	s.Lathe({0, 0, .0}, {{r * 1.01, .006}, {0, .0061}}, 40, face);
	for (int i = 0; i <= 10; i++) { const double a = Pi * (1.25 - 1.5 * i / 10), c = std::cos(a), q = std::sin(a), l = i % 5 ? .84 : .74; s.Beam({c * r * l, q * r * l, .008}, {c * r * .94, q * r * .94, .008}, {-q, c, 0}, r * (i % 5 ? .03 : .055), .002, ink, 0); }
	const double a = Pi * (1.25 - 1.5 * value);
	s.Beam({-std::cos(a) * r * .18, -std::sin(a) * r * .18, .012}, {std::cos(a) * r * .8, std::sin(a) * r * .8, .012}, {-std::sin(a), std::cos(a), 0}, r * .06, .003, Needle, 0);
	s.Lathe({0, 0, .01}, {{r * .11, 0}, {r * .1, .008}, {0, .009}}, 16, rim);
}
void Ring(Shape &s, const Frame &f, double r, double thick, const Paint &paint)
{
	const Placed p(s, On(s, f));
	std::vector<V3> ring; for (int i = 0; i <= 41; i++) ring.push_back({r * std::cos(2 * Pi * i / 40), r * std::sin(2 * Pi * i / 40), 0});
	s.Tube(ring, thick, thick, 12, paint);
}
/** Steering wheel on its column. The angles of the spokes are in turns, 0 is to the right. */
void Wheel(Shape &s, const Frame &f, double r, double thick, std::initializer_list<double> spokes, const Paint &rim, const Paint &spoke, const Paint &hub, double column = .5)
{
	Ring(s, f, r, thick, rim);
	const Placed p(s, On(s, f));
	for (double t : spokes) s.Beam({std::cos(2 * Pi * t) * .03, std::sin(2 * Pi * t) * .03, -.035}, {std::cos(2 * Pi * t) * r, std::sin(2 * Pi * t) * r, 0}, {-std::sin(2 * Pi * t), std::cos(2 * Pi * t), 0}, .032, .012, spoke, .004);
	s.Lathe({0, 0, -.05}, {{.065, 0}, {.07, .02}, {.055, .04}, {.03, .047}, {0, .048}}, 24, hub);
	s.Bar({0, 0, -.05}, {0, 0, -.05 - column}, .03, .035, 14, Bakelite);
}
void Lever(Shape &s, V3 foot, V3 top, const Paint &rod, const Paint &knob, double r = .03)
{
	s.Bar(foot, top, .011, .010, 10, rod); s.Blob(top, {r, r, r}, 16, knob);
	s.Lathe({foot.x, foot.y, foot.z - .005}, {{.045, 0}, {.04, .015}, {.015, .02}, {0, .02}}, 18, Bakelite);
}
/** Lamps and switches in a row, from left to right. */
void Row(Shape &s, const Frame &f, double step, std::initializer_list<uint32_t> lamps, double r = .012)
{
	const Placed p(s, On(s, f)); double x = 0;
	for (uint32_t c : lamps) { s.Lathe({x, 0, 0}, {{r * 1.5, 0}, {r * 1.4, .006}, {r, .007}}, 16, Chrome); s.Blob({x, 0, .006}, {r, r, r * .7}, 12, Made(Surface::Lamp, c, .3)); x += step; }
}
/** Screen with bars instead of words. */
void Screen(Shape &s, const Frame &f, double w, double h, std::initializer_list<std::array<double, 4>> bars, uint32_t back = 0x12303A)
{
	const Placed p(s, On(s, f));
	s.Box({-w / 2 - .015, -h / 2 - .015, -.02}, {w / 2 + .015, h / 2 + .015, .008}, Bakelite, .006); s.Box({-w / 2, -h / 2, .0}, {w / 2, h / 2, .010}, Made(Surface::Lamp, back, .2), .001);
	int i = 0; for (const auto &b : bars) { static const uint32_t C[] = {0x8FE0D0, 0xF3C65A, 0xF4EEE0, 0x6FB7E8}; s.Box({b[0] * w, b[1] * h, .010}, {b[2] * w, b[3] * h, .0115}, Made(Surface::Lamp, C[i++ % 4], .3), 0); }
}
/** A flower in a small vase. */
void Vase(Shape &s, V3 at)
{
	s.Lathe(at, {{.016, 0}, {.026, .02}, {.022, .05}, {.011, .075}, {.015, .085}}, 16, Made(Surface::Plain, 0x4F8FA8, .25));
	for (int i = 0; i < 3; i++) { const V3 top = at + V3{.01 * i - .01, .035 * (i - 1), .15 + .018 * (i % 2)}; s.Bar(at + V3{0, 0, .08}, top, .0025, .002, 6, colour::Green); Bloom(s, top, {-.5, .25 * (i - 1), .7}, .030, Made(Surface::Plain, i == 1 ? 0xF2C53D : 0xE8674E, .6)); }
}
void Mug(Shape &s, V3 at, uint32_t rgb) { const Paint p = Made(Surface::Plain, rgb, .35); s.Lathe(at, {{.036, 0}, {.040, .01}, {.040, .09}, {.035, .09}, {.034, .07}, {0, .07}}, 24, p); s.Lathe(at, {{.034, .072}, {0, .0721}}, 20, Made(Surface::Plain, 0x6B3F22, .2)); const V3 ear[] = {at + V3{0, .038, .075}, at + V3{0, .068, .07}, at + V3{0, .07, .035}, at + V3{0, .038, .02}}; s.Tube(ear, .006, .006, 8, p); }

/* ---- Places. ---- */

struct Scene { Shape body; std::vector<Placement> all; V3 company = Rgb(0xB8392C); Frame at; V3 eye, look; double lens = 82; int haze = 1500; size_t cab = 0; };

void Join(Scene &c, const std::vector<Placement> &more, V3 by, double yaw) { Frame b; b = b.Moved(by).Turned(yaw); for (Placement p : more) { const Frame f = p.frame; p.frame = {b.At(f.o), b.Way(f.x), b.Way(f.y), b.Way(f.z)}; c.all.push_back(p); } }
void Flat(Scene &c, double x0, double x1, double y0, double y1, double z, const Paint &p) { c.body.Quad({x0, y0, z}, {x1, y0, z}, {x1, y1, z}, {x0, y1, z}, p); }
void Tree(Scene &c, V3 at, int kind, Random &r) { const Wild kinds[] = {Wild::Round, Wild::Tall, Wild::Birch, Wild::Spruce, Wild::Bush}; Placement p; p.piece = TreePiece(kinds[kind % 5], false, false, kind); p.frame.o = at; p.frame = p.frame.Turned(r.In(0, 6)); p.scale = r.In(.8, 1.2); c.all.push_back(p); }

/** A street along y, with its right side at x = 1.5. */
void Street(Scene &c, uint64_t seed, int year, bool rails)
{
	c.all = SampleQuarter(true, seed, Clime::Mild, year, true);
	const Paint road = Made(Surface::Plain, rails ? 0x7D766D : 0x66666A, .93), pave = Made(Surface::Stone, 0xC6B79C, .92), kerb = Made(Surface::Stone, 0xDCD2BE, .85), line = Made(Surface::Plain, 0xF0EBDD, .8), grass = Made(Surface::Plain, 0x86AE4E, .95);
	Random r(seed);
	Flat(c, -900, 900, -300, 1500, -.06, grass);
	for (double y = -40; y < 260; y += 2) Flat(c, -3, 3, y, y + 2, .02, road.Times(r.In(.97, 1.03)));
	for (double k : {-1.0, 1.0}) for (double y = -40; y < 100; y += 1.5) { c.body.Box({std::min(k * 3, k * 3.18), y, -.1}, {std::max(k * 3, k * 3.18), y + 1.48, .14}, kerb.Times(r.In(.95, 1.03)), .02); for (double x = 3.2; x < 5.2; x += .68) Flat(c, k > 0 ? x : -x - .66, k > 0 ? x + .66 : -x, y, y + 1.48, .12, pave.Times(r.In(.93, 1.05))); }
	if (!rails) for (double y = -38; y < 250; y += 5) Flat(c, -.06, .06, y, y + 2.4, .027, line);
	else for (double side : {-1.5, 1.5}) for (double k : {-.75, .75}) { Flat(c, side + k - .09, side + k + .09, -40, 260, .024, Ink); c.body.Box({side + k - .035, -40, 0}, {side + k + .035, 260, .035}, Made(Surface::Metal, 0xC6C2BA, .3), .006); }
	TownArt church; church.kind = Town::Church; church.seed = 4; church.width = 26; church.depth = 34; church.frame.o = {-17, 112, 0};
	const TownLook l = BuildTown(church); c.all.insert(c.all.end(), l.still.begin(), l.still.end());
	for (int i = 0; i < 260; i++) { const double y = r.In(84, 420), x = r.Around(40 + y * .7); if (std::abs(x) < 7 || (std::abs(x + 17) < 20 && y < 140)) continue; Tree(c, {x, y, -.05}, r.Below(5), r); }
	for (double side : {-1.0, 1.0}) {
		LifeView v; v.eye = {1.5, 8, 2}; v.far = 200; v.seconds = 300; v.year = year; v.fine = 60; v.warm = true;
		Pavement p; p.along = [side](double s) { Frame f; f.o = {side * 3, s - 10, .12}; return side < 0 ? f.Turned(Pi) : f; }; p.length = 95; p.from = .5; p.to = 1.6; p.people = 15; p.seed = seed + (side > 0);
		PoseWalkers(p, v, c.all);
	}
}
void Car(Scene &c, int look, int year, double x, double nose, double way) { std::vector<V3> h; for (double d : CAR_HOLDS) h.push_back({x, nose - way * d, .02}); PoseCar(static_cast<uint8_t>(look), year, h, 1, c.all); }

/** What is seen of the own vehicle from inside: only what looks at the driver. So its walls are open, and its bonnet, bow or boiler is there. */
template <typename Keep> void Own(Scene &c, const std::vector<Placement> &parts, Keep &&keep)
{
	const V3 eye = c.at.At(c.eye);
	for (const Placement &p : parts) {
		if (p.piece < 0) continue;
		for (const Triangle &t : MakePiece(p.piece).triangles) {
			Triangle q = t;
			const V3 k = p.stretch * p.scale;
			for (int i = 0; i < 3; i++) { q.p[i] = p.frame.At({t.p[i].x * k.x, t.p[i].y * k.y, t.p[i].z * k.z}); q.n[i] = Norm(p.frame.Way({t.n[i].x / k.x, t.n[i].y / k.y, t.n[i].z / k.z})); }
			if (Dot(Cross(q.p[1] - q.p[0], q.p[2] - q.p[0]), eye - q.p[0]) <= 0) continue;
			const V3 d = (q.p[0] + q.p[1] + q.p[2]) * (1 / 3.0) - c.at.o, in{Dot(d, c.at.x), Dot(d, c.at.y), Dot(d, c.at.z)};
			if (!keep(in, p.piece)) continue;
			if (q.paint.tinted) { q.paint.rgb = {q.paint.rgb.x * p.tint.x, q.paint.rgb.y * p.tint.y, q.paint.rgb.z * p.tint.z}; q.paint.tinted = false; }
			c.body.triangles.push_back(q);
		}
	}
	c.cab = c.body.triangles.size();
}
Paint In(const Scene &c, double f = 1, double rough = .4) { Paint p = Made(Surface::Metal, 0xFFFFFF, rough); p.rgb = c.company * f; return p; }
std::vector<Placement> RoadParts(const Scene &c, Road road, Goods goods = Goods::People, double fill = 0) { RoadArt a; a.road = road; a.company = c.company; a.goods = goods; a.fill = fill; std::vector<V3> h; for (double d : HoldsOf(road)) h.push_back(c.at.At({-d, 0, 0})); std::vector<Placement> out; PoseRoad(a, h, .3, out); return out; }

/* ---- The vehicles. ---- */

/** Dragonfly, a bus of 1955. */
void Bus55(Scene &c)
{
	Street(c, 7, 1955, false);
	c.company = Rgb(0x2E5E93); c.at.o = {1.5, 6, .02}; c.at = c.at.Turned(Pi / 2);
	c.eye = {-1.72, .40, 2.08}; c.look = {10, .05, -.35};
	Car(c, 3, 1955, -1.5, 22, -1); Car(c, 8, 1955, -1.5, 44, -1); Car(c, 5, 1955, 1.5, 36, 1);
	Own(c, RoadParts(c, Road::Dragonfly), [](V3, int) { return true; });
	Shape &s = c.body; const Placed placed(s, c.at);
	Wall(s, Lean({-.16, 0, 1.28}, .26), -1.24, 1.24, 0, 1.30, {{-1.10, -.035, .15, 1.08, .14}, {.035, 1.10, .15, 1.08, .14}}, Lining, Rubber);
	s.Box({-1.9, -1.25, 2.50}, {-.35, 1.25, 2.56}, Lining, .01);
	for (double k : {-1.0, 1.0}) s.Box({-3.2, k * 1.24 - .03, .6}, {-.35, k * 1.24 + .03, 1.42}, In(c), .02);
	Along(s, {{-.10, 0, .6}, {-.10, 0, 1.40}, {-.52, 0, 1.42}, {-.66, 0, 1.30}, {-.66, 0, .6}}, -1.22, 1.22, In(c));
	s.Bar({-.60, -1.22, 1.375}, {-.60, 1.22, 1.375}, .012, .012, 10, Chrome);
	/* Hood over the instruments. */
	Along(s, {{-.25, 0, 1.38}, {-.34, 0, 1.64}, {-.56, 0, 1.64}, {-.60, 0, 1.38}}, .12, .72, Lining);
	const Frame d = Desk({-.585, .42, 1.51}, .12);
	Dial(s, d, .092, .42, Chrome); Dial(s, d.Moved({-.205, .03, 0}), .05, .7, Chrome); Dial(s, d.Moved({.205, .03, 0}), .05, .55, Chrome);
	Row(s, d.Moved({-.235, -.07, 0}), .045, {0x58C26A, 0xF0B43C}); Row(s, d.Moved({.19, -.07, 0}), .045, {0xE0503A, 0x5AA9E0});
	Wheel(s, Desk({-.92, .42, 1.42}, .55), .27, .016, {.25, .58, .92}, Made(Surface::Plain, 0xF3EBD6, .3), Chrome, Chrome);
	/* Where the money goes, a clock, and a flower. */
	s.Box({-.60, -.42, 1.40}, {-.36, -.14, 1.56}, Bakelite, .02); for (int i = 0; i < 4; i++) s.Bar({-.56, -.37 + i * .06, 1.56}, {-.56, -.37 + i * .06, 1.66}, .022, .022, 14, Chrome);
	Vase(s, {-.44, -.72, 1.41}); Dial(s, Desk({-.43, 0, 2.43}, 0), .07, .15, Chrome);
	for (double y : {-.55, .58}) { const Placed v(s, On(s, Lean({-.45, y, 2.33}, .1))); s.Box({-.05, -.30, .04}, {-.035, .30, .16}, Made(Surface::Cloth, 0x7FA06A, .8), .01); }
}

/** Land with hills beside a way along y, `middle` its x and `half` what stays level. */
void Land(Scene &c, const SafeFunction<double(double)> &middle, double half, uint64_t seed, uint32_t grass, double trees)
{
	const auto high = [&](double x, double y) { const double q = std::max(0.0, std::abs(x - middle(y)) - half); return -.12 - .5 * std::min(1.0, q / 3) + std::min(1.0, q / 40) * (1.5 * std::sin(x * .03 + 1) * std::sin(y * .021) + .6 * std::sin(y * .06)) + std::pow(q / 260, 2) * 24 * (1 + .6 * std::sin(x * .006 + y * .008)); };
	Random r(seed);
	const Paint p = Made(Surface::Plain, grass, .95), crops[] = {p, p.Times(1.08), Made(Surface::Plain, 0xD9B65A, .95), Made(Surface::Plain, 0xA9BE5C, .95), Made(Surface::Plain, 0x9B7B55, .95), p.Times(.92)};
	const auto field = [&](double x, double y) { const double q = std::abs(x - middle(y)); const int a = static_cast<int>(std::floor((x + .25 * y) / 70)), b = static_cast<int>(std::floor((y - .2 * x) / 95)); return q < half + 9 ? 0 : static_cast<int>((static_cast<unsigned>(a * 73856093 ^ b * 19349663) >> 3) % 6); };
	for (int big = 0; big < 2; big++) { const double d = big ? 16 : 3, x1 = big ? 1000 : 150, y0 = big ? -64 : -30, y1 = big ? 1900 : 250; for (double x = -x1; x < x1; x += d) for (double y = y0; y < y1; y += d) { if (big && std::abs(x + d / 2) < 150 && y + d / 2 < 250) continue; c.body.Quad({x, y, high(x, y)}, {x + d, y, high(x + d, y)}, {x + d, y + d, high(x + d, y + d)}, {x, y + d, high(x, y + d)}, crops[field(x + d / 2, y + d / 2)].Times(r.In(.97, 1.03))); } }
	for (int i = 0; i < 2600 * trees; i++) { const double y = r.In(-20, 1500), x = middle(y) + r.Around(120 + y * .7); const double q = std::abs(x - middle(y)); const bool wood = std::sin(x * .017 + seed) * std::sin(y * .013) > .35; if (q < half + 7 || (!wood && !r.Chance(.10))) continue; Tree(c, {x, y, high(x, y) - .05}, wood ? r.Below(4) : r.Below(5), r); }
	for (int i = 0; i < 5200; i++) { const double y = r.In(-4, 90), x = middle(y) + (r.Chance(.5) ? 1 : -1) * (half + .4 + r.In(0, 1) * r.In(0, 26)); if (field(x, y) > 1) continue; Placement g; const int plants[] = {piece::GRASS, piece::GRASS, piece::MEADOW, piece::GRASS}; g.piece = plants[r.Below(4)]; g.frame.o = {x, y, high(x, y)}; g.frame = g.frame.Turned(r.In(0, 6)); g.scale = r.In(.6, 1.1); c.all.push_back(g); }
}
/** A track through `on`, as in SampleStation. */
void Track(Scene &c, const SafeFunction<Frame(double)> &on, double from, double to)
{
	const Paint ballast = Made(Surface::Stone, 0x8E8376, .95), sleeper = Made(Surface::Wood, 0x5B4636, .9), steel = Made(Surface::Metal, 0xA8A39C, .3);
	for (double s = from; s < to; s += 1.5) { const Frame f = on(s), g = on(s + 1.5); c.body.Quad(f.At({-1.7, 0, -.24}), f.At({1.7, 0, -.24}), g.At({1.7, 0, -.24}), g.At({-1.7, 0, -.24}), ballast); for (double k : {-1.0, 1.0}) { if (k > 0) c.body.Quad(f.At({1.7, 0, -.24}), f.At({2.6, 0, -.7}), g.At({2.6, 0, -.7}), g.At({1.7, 0, -.24}), ballast); else c.body.Quad(f.At({-2.6, 0, -.7}), f.At({-1.7, 0, -.24}), g.At({-1.7, 0, -.24}), g.At({-2.6, 0, -.7}), ballast); c.body.Beam(f.At({k * .75, 0, -.07}), g.At({k * .75, 0, -.07}), {1, 0, 0}, .07, .14, steel, .01); } }
	Random r(3);
	for (double s = from; s < std::min(to, 220.0); s += .62) { const Frame f = on(s); c.body.Beam(f.At({-1.25, 0, -.20}), f.At({1.25, 0, -.20}), {0, 1, 0}, .25, .13, sleeper.Times(r.In(.85, 1.15)), .012); }
	for (double s = from; s < 60; s += .05) { const Frame f = on(s); const V3 p = f.At({r.Around(1.9), 0, -.23}); const double q = r.In(.03, .055); c.body.Blob(p, {q, q, q * .7}, 5, ballast.Times(r.In(.7, 1.25))); }
}
/** x across and y along, in a bend to the left with this radius. */
auto Curve(double radius, double aside, double z = 0) { return [=](double s) { const double a = s / radius; Frame f; f.o = {(radius + aside) * std::cos(a) - radius, (radius + aside) * std::sin(a), z}; return f.Turned(a); }; }
Frame Ahead(const Frame &f) { return f.Turned(Pi / 2); } ///< From x across to x along.
std::vector<Placement> Cars(const std::vector<CarArt> &train, const SafeFunction<Frame(double)> &on, double head, double way)
{
	std::vector<Placement> out;
	for (const CarArt &a : train) { const CarSize z = SizeOf(a.car); const double m = head - way * z.length / 2; const auto at = [&](double s) { const Frame f = Ahead(on(s)); return way > 0 ? f : f.Turned(Pi); }; PoseCar(a, at(m + way * z.pivot), at(m - way * z.pivot), 4, out); head -= way * z.length; }
	return out;
}
void Add(Scene &c, const std::vector<Placement> &more) { c.all.insert(c.all.end(), more.begin(), more.end()); }

/** Donkey, an open truck of 1906, on a country road. Its driver sits on the right. */
void Truck06(Scene &c)
{
	c.company = Rgb(0x2F6B5E);
	const auto middle = [](double y) { return 26 * (1 - std::cos(std::max(0.0, y) / 95)) * (y < 600 ? 1 : .0); };
	Land(c, middle, 3.6, 12, 0x86AE4E, .8);
	const Paint road = Made(Surface::Stone, 0xBCA787, .95), rut = road.Times(.86); Random r(8);
	for (double y = -30; y < 590; y += 2) { const auto at = [&](double x, double v, double z) { return V3{middle(v) + x, v, z}; }; c.body.Quad(at(-3.3, y, -.03), at(3.3, y, -.03), at(3.3, y + 2, -.03), at(-3.3, y + 2, -.03), road.Times(r.In(.97, 1.03))); for (double x : {-2.3, -.75, .75, 2.3}) c.body.Quad(at(x - .22, y, -.02), at(x + .22, y, -.02), at(x + .22, y + 2, -.02), at(x - .22, y + 2, -.02), rut.Times(r.In(.95, 1.05))); }
	for (int side = 0; side < 2; side++) { VergeArt a; a.kind = VergeArt::Kind::Country; a.length = 330; a.strip = 1.1; a.seed = 5; a.side = side; a.year = 1925; a.ground = [](double, double) { return -.3; }; a.along = [=](double q) { Frame f; const double y = side ? 310 - q : -20 + q, k = side ? 1 : -1; f.o = {middle(y) + k * 4.4, y, -.06}; f.x = {k, 0, 0}; f.y = {0, k, 0}; return f; }; Add(c, BuildVerge(a)); }
	Join(c, SampleWorks(4, 5.3, true, 3, Clime::Mild), {62, 175, .3}, Pi);
	Car(c, 4, 1920, middle(62) - 1.6, 62, -1);
	c.at.o = {1.3, 2, 0}; c.at = c.at.Turned(Pi / 2 - .01); c.eye = {-2.45, -.34, 2.13}; c.look = {10, .25, -1.5};
	Own(c, RoadParts(c, Road::Donkey, Goods::Sacks, .8), [](V3 p, int) { return p.x > -1.6 && !(p.x < -1.36 && p.z > 1.5); });
	Shape &s = c.body; const Placed placed(s, c.at);
	/* Brass frame of the windscreen, in two parts, and the cloth roof on its posts. */
	for (double y : {-.84, 0.0, .84}) s.Bar({-1.50, y, 1.40}, {-1.50, y, 2.46}, .019, .019, 12, Brass);
	for (double z : {1.52, 2.10, 2.45}) s.Bar({-1.50, -.84, z}, {-1.50, .84, z}, z == 2.10 ? .012 : .019, .018, 12, Brass);
	s.Box({-3, -.95, 2.50}, {-1.30, .95, 2.53}, Made(Surface::Cloth, 0xE6D8B8, .9), .01); for (double x : {-1.45, -1.9}) s.Bar({x, -.94, 2.48}, {x, .94, 2.48}, .02, .02, 10, Oak);
	for (int i = 0; i < 9; i++) s.Box({-1.315, -.94 + i * .21, 2.40 + .0 * i}, {-1.30, -.94 + i * .21 + .17, 2.52}, Made(Surface::Cloth, 0xE6D8B8, .9), .006);
	/* A board of wood with few instruments, a horn and the levers outside. */
	s.Box({-1.64, -.86, 1.18}, {-1.58, .86, 1.50}, Walnut, .02);
	s.Bar({-1.655, -.86, 1.50}, {-1.655, .86, 1.50}, .016, .016, 10, Brass);
	Dial(s, Desk({-1.66, .02, 1.42}, .2), .085, .25, Brass); Dial(s, Desk({-1.66, .30, 1.41}, .2), .060, .6, Brass); Row(s, Desk({-1.655, .62, 1.38}, .15), .06, {0xE0A83A, 0xD8452E}, .014);
	Wheel(s, Desk({-1.90, -.36, 1.45}, .55), .25, .017, {0, .25, .5, .75}, Oak, Brass, Brass, .6);
	{ const V3 horn[] = {{-1.66, -.80, 1.66}, {-1.60, -.86, 1.74}, {-1.45, -.90, 1.78}, {-1.25, -.90, 1.78}}; s.Tube(horn, .012, .018, 12, Brass); const Placed q(s, FaceForward(s.at.Moved({-1.25, -.90, 1.78}))); s.Lathe({0, 0, 0}, {{.018, 0}, {.03, .07}, {.075, .13}, {.07, .13}, {.02, .06}}, 24, Brass); }
	s.Blob({-1.70, -.79, 1.62}, {.05, .045, .045}, 16, Leather);
	Lever(s, {-1.80, -.98, 1.0}, {-1.86, -1.0, 1.72}, Brass, Walnut);
	Mug(s, {-1.56, .55, 1.50}, 0xE9E2D0);
}

/** Linden, a tram of 1926. */
void Tram26(Scene &c)
{
	Street(c, 21, 1930, true);
	c.company = Rgb(0x2F6B45); c.at.o = {1.5, 6, 0}; c.at = c.at.Turned(Pi / 2);
	c.eye = {-1.85, .12, 2.10}; c.look = {10, 0, -.30};
	RoadArt other; other.road = Road::Linden; other.company = Rgb(0xA8342E); std::vector<V3> h; for (double d : HoldsOf(other.road)) h.push_back({-1.5, 40 + d, 0}); PoseRoad(other, h, 0, c.all);
	Car(c, 2, 1930, 1.5, 48, 1);
	c.body.Bar({1.5, -20, TRAM_WIRE}, {1.5, 250, TRAM_WIRE}, .012, .012, 6, Ink); c.body.Bar({-1.5, -20, TRAM_WIRE}, {-1.5, 250, TRAM_WIRE}, .012, .012, 6, Ink);
	for (double y = 12; y < 90; y += 26) c.body.Bar({-8, y, 6.2}, {8, y, 6.2}, .008, .008, 6, Ink);
	Own(c, RoadParts(c, Road::Linden), [](V3, int) { return true; });
	Shape &s = c.body; const Placed placed(s, c.at);
	/* Three windows of oak, the outer ones turned around the corner. */
	Wall(s, Lean({-.28, 0, 1.20}, .10), -.46, .46, 0, 1.45, {{-.37, .37, .28, 1.17, .10}}, Oak, Brass, .07);
	for (double k : {-1.0, 1.0}) { Frame f = Lean({-.50, k * .80, 1.20}, .10).Turned(k * .56); Wall(s, f, -.43, .43, 0, 1.45, {{-.34, .34, .28, 1.17, .10}}, Oak, Brass, .07); }
	s.Box({-2.0, -1.15, 2.60}, {-.2, 1.15, 2.66}, Made(Surface::Wood, 0xC99A63, .6), .01); for (int i = -4; i <= 4; i++) s.Box({-2.0, i * .24 - .012, 2.585}, {-.25, i * .24 + .012, 2.61}, Oak, .004);
	Along(s, {{-.25, 0, .6}, {-.25, 0, 1.42}, {-.66, 0, 1.44}, {-.66, 0, .6}}, -1.08, 1.08, Walnut); s.Bar({-.66, -1.08, 1.45}, {-.66, 1.08, 1.45}, .016, .016, 10, Brass);
	/* The controller: a drum with a crank. */
	s.Box({-1.08, .22, .6}, {-.70, .58, 1.50}, In(c), .04); s.Lathe({-.89, .40, 1.50}, {{.17, 0}, {.17, .03}, {.15, .05}, {.06, .06}, {.05, .09}, {0, .10}}, 32, Brass);
	for (int i = 0; i < 9; i++) { const double a = .4 + i * .5; s.Blob({-.89 + .135 * std::cos(a), .40 + .135 * std::sin(a), 1.548}, {.011, .011, .006}, 8, Ink); }
	s.Beam({-.89, .40, 1.61}, {-1.08, .28, 1.62}, {0, 0, 1}, .03, .035, Brass, .006); s.Bar({-1.08, .28, 1.62}, {-1.08, .28, 1.75}, .020, .026, 14, Walnut);
	/* The wheel of the brake, a bell, and a gauge for the air. */
	{ Frame w; w.o = {-.95, -.42, 1.56}; Ring(s, w, .21, .016, Brass); for (int i = 0; i < 5; i++) { const double a = 2 * Pi * i / 5; s.Bar({-.95, -.42, 1.53}, {-.95 + .21 * std::cos(a), -.42 + .21 * std::sin(a), 1.56}, .010, .010, 8, Brass); } s.Bar({-.95, -.42, .6}, {-.95, -.42, 1.56}, .025, .025, 14, Iron); s.Bar({-1.13, -.52, 1.57}, {-1.13, -.52, 1.68}, .02, .024, 14, Walnut); }
	Dial(s, Desk({-.62, -.03, 1.56}, .1), .075, .65, Brass); s.Box({-.60, -.12, 1.42}, {-.54, .06, 1.60}, Walnut, .01);
	s.Lathe({-.75, -.86, 1.45}, {{.10, .02}, {.095, .06}, {.07, .09}, {.02, .11}, {.02, .13}, {0, .135}}, 28, Brass);
	{ const V3 cord[] = {{-.9, .78, 2.60}, {-.9, .78, 2.32}, {-.9, .78, 2.24}}; s.Tube(cord, .006, .006, 6, Leather); s.Blob({-.9, .78, 2.22}, {.02, .02, .03}, 12, Oak); }
}

/** Kestrel, a steam locomotive, through the window beside its boiler. */
void Steam(Scene &c)
{
	c.company = Rgb(0x2F6B5E);
	const auto own = Curve(520, 0), other = Curve(520, 4.4);
	Land(c, [](double y) { return std::sqrt(std::max(0.0, 520.0 * 520 - std::min(y, 500.0) * std::min(y, 500.0))) - 520 + 2; }, 7, 5, 0x86AE4E, 1.3);
	Track(c, own, -25, 480); Track(c, other, -25, 480);
	std::vector<CarArt> train{{Car::Badger, Rgb(0xA8342E)}}; for (int i = 0; i < 9; i++) train.push_back({i < 5 ? Car::Coal : Car::Grain, Rgb(0xA8342E), i < 5 ? Rgb(0x2A2B2E) : Rgb(0xE3B04B), .9});
	for (Placement p : Cars(train, other, 52, -1)) c.all.push_back(p);
	for (double q : {70.0, 200.0}) { SignalArt a; a.clear = q < 100 ? 1 : 0; Frame f = own(q).Moved({-SIGNAL_BESIDE - .2, 0, -.5}); PoseSignal(a, f.Turned(-Pi / 2), c.all); }
	TownArt church; church.kind = Town::Church; church.seed = 9; church.width = 24; church.depth = 32; church.frame.o = {-95, 260, 2}; Add(c, BuildTown(church).still);
	for (int i = 0; i < 9; i++) { TownArt h; h.kind = i % 3 == 0 ? Town::Cottage : i % 3 == 1 ? Town::Farmhouse : Town::WingHouse; h.seed = 50 + i; h.width = 12; h.depth = 11; h.floors = 2; h.frame.o = {-62.0 - i % 3 * 24, 205.0 + i / 3 * 24 + (i % 2) * 7, 1.2}; h.frame = h.frame.Turned(i * .9); Add(c, BuildTown(h).still); }
	c.at = Ahead(own(0)); c.eye = {-3.06, .84, 3.20}; c.look = {10, .40, 1.9};
	CarArt a; a.car = Car::Kestrel; a.company = c.company; std::vector<Placement> parts; { const CarSize z = SizeOf(a.car); PoseCar(a, Ahead(own(z.pivot)), Ahead(own(-z.pivot)), .4, parts); }
	Own(c, parts, [](V3 p, int) { return p.x > -1.93; });
	Shape &s = c.body; const Placed placed(s, c.at);
	/* Front wall with a window on each side of the boiler. */
	{ Frame f; f.o = {-1.95, 0, 1.7}; Wall(s, f, -1.36, 1.36, 0, 2.05, {{-1.26, -.34, .98, 1.88, .30}, {.34, 1.26, .98, 1.88, .30}}, In(c, .9), Brass, .06); }
	{
		std::vector<V3> o; for (int i = 0; i <= 18; i++) { const double t = Pi * i / 18; o.push_back({0, 1.45 * std::cos(t), 3.44 + .50 * std::pow(std::sin(t), .75)}); }
		for (size_t i = 0; i + 1 < o.size(); i++) { V3 p = o[i], q = o[i + 1]; s.Quad({-3.3, p.y, p.z}, {-1.6, p.y, p.z}, {-1.6, q.y, q.z}, {-3.3, q.y, q.z}, Made(Surface::Plain, 0xF4EAD2, .5)); s.Quad({-3.3, q.y, q.z + .03}, {-1.6, q.y, q.z + .03}, {-1.6, p.y, p.z + .03}, {-3.3, p.y, p.z + .03}, Ink); }
	}
	for (double k : {-1.0, 1.0}) { s.Box({-2.08, k * 1.36 - .03, 1.7}, {-1.95, k * 1.36 + .03, 3.44}, In(c, .9), .01); s.Box({-4, k * 1.36 - .04, 1.7}, {-1.95, k * 1.36 + .04, 2.64}, In(c, .9), .01); }
	/* The back of the boiler, with its gauges, pipes, the glass for the water, and the lever that lets the steam in. */
	{ const Placed p(s, FaceForward(s.at.Moved({-2.30, 0, 2.48}))); s.Lathe({0, 0, 0}, {{0, 0}, {.60, 0}, {.68, .05}, {.70, .12}, {.70, .36}}, 40, Made(Surface::Metal, 0x33363A, .45)); for (int i = 0; i < 20; i++) { const double t = 2 * Pi * i / 20; s.Blob({.63 * std::cos(t), .63 * std::sin(t), .0}, {.018, .018, .014}, 8, Iron); } }
	Dial(s, Desk({-2.34, .20, 3.00}, .25), .105, .66, Brass); Dial(s, Desk({-2.20, -.14, 3.30}, .12), .085, .5, Brass); Dial(s, Desk({-2.20, .14, 3.34}, .12), .07, .3, Brass);
	for (double y : {-.14, .14}) { const V3 pipe[] = {{-2.15, y, 3.28}, {-2.16, y * .8, 3.16}, {-2.22, y * .5, 3.08}, {-2.3, y * .5, 2.9}}; s.Tube(pipe, .014, .014, 10, Made(Surface::Metal, 0xC97B4A, .28)); }
	for (double y : {-.36, .44}) { s.Bar({-2.40, y, 2.62}, {-2.40, y, 2.96}, .010, .010, 12, Made(Surface::Glass, 0x8FC7C4, .1)); for (double z : {2.60, 2.97}) s.Box({-2.44, y - .03, z - .025}, {-2.28, y + .03, z + .025}, Brass, .008); }
	s.Bar({-2.38, 0, 2.66}, {-2.32, 0, 2.66}, .05, .05, 20, Brass); s.Beam({-2.42, 0, 2.66}, {-2.44, .34, 2.84}, {1, 0, 0}, .02, .04, Made(Surface::Metal, 0xD2372A, .4), .006); s.Bar({-2.44, .34, 2.84}, {-2.52, .36, 2.86}, .02, .022, 14, Brass);
	{ Frame w; w.o = {-2.42, -.18, 2.80}; w.z = {-1, 0, 0}; w.x = {0, -1, 0}; w.y = {0, 0, 1}; Ring(s, w, .07, .010, Made(Surface::Metal, 0xD2372A, .4)); s.Bar({-2.42, -.18, 2.80}, {-2.3, -.18, 2.80}, .012, .012, 10, Brass); for (int i = 0; i < 3; i++) { const double t = i * Pi / 3; s.Bar({-2.42, -.18 - .07 * std::cos(t), 2.80 - .07 * std::sin(t)}, {-2.42, -.18 + .07 * std::cos(t), 2.80 + .07 * std::sin(t)}, .006, .006, 8, Made(Surface::Metal, 0xD2372A, .4)); } }
	{ const V3 cord[] = {{-2.2, .62, 3.78}, {-2.6, .62, 3.70}, {-3.0, .62, 3.74}}; s.Tube(cord, .008, .008, 8, Leather); }
}

/** Tundra, a modern diesel, before a station. */
void Diesel(Scene &c)
{
	c.company = Rgb(0xD9962E);
	c.all = SampleStation(c.body, static_cast<StationLook>(1), true, 4, Clime::Mild, true);
	constexpr double R = 300 - 2.1;
	const auto on = [](double q) { const double a = (q - 55) / 300; Frame f; f.o = {R * std::cos(a) - 300, R * std::sin(a) + 55, .30}; return f.Turned(a); };
	const auto side = [](double q) { const double a = (q - 55) / 300; Frame f; f.o = {302.1 * std::cos(a) - 300, 302.1 * std::sin(a) + 55, .30}; return f.Turned(a); };
	Land(c, [](double y) { const double a = std::clamp((y - 55) / 300, -.6, .9); return 300 * std::cos(a) - 300 + 3 - std::max(0.0, y - 290) * 1.2; }, 24, 8, 0x86AE4E, 1.2);
	Flat(c, -20, 26, -45, 112.5, .05, Made(Surface::Plain, 0x86AE4E, .95));
	Track(c, on, -60, -40); Track(c, on, 150, 320); Track(c, side, -60, -40); Track(c, side, 150, 320);
	for (const Placement &p : Cars({{Car::Breeze, Rgb(0x2E5E93)}, {Car::SwiftCoach, Rgb(0x2E5E93)}, {Car::Breeze, Rgb(0x2E5E93), Rgb(0x2A2B2E), 0, true}}, side, 36, -1)) c.all.push_back(p);
	LifeView v; v.eye = {-4, 20, 2}; v.far = 200; v.fine = 60; v.seconds = 90; v.year = 2005;
	for (int i = 0; i < 24; i++) { Errand e; const double a = (6 + i * 3.7 - 55) / 300, q = 296.2 - EdgeDistance(300) * 1 - (i % 3) * .7; e.line = {{q * std::cos(a) - 300, q * std::sin(a) + 55, .30 + PLATFORM_HEIGHT}, {q * std::cos(a + .02) - 300, q * std::sin(a + .02) + 55, .30 + PLATFORM_HEIGHT}}; e.begun = 88 - i % 2; e.seed = 77 + i; PoseErrand(e, v, c.all); }
	{ SignalArt a; a.look = SignalArt::Look::Lights; a.clear = 1; PoseSignal(a, on(112).Moved({-2.3, 0, -.3}).Turned(-Pi / 2), c.all); }
	c.at = Ahead(on(-22)); c.eye = {7.62, .30, 3.02}; c.look = {20, .55, 1.35};
	CarArt a; a.car = Car::Tundra; a.company = c.company; std::vector<Placement> parts; { const CarSize z = SizeOf(a.car); PoseCar(a, Ahead(on(-22 + z.pivot)), Ahead(on(-22 - z.pivot)), .4, parts); }
	Own(c, parts, [](V3 p, int) { return p.x > 8.6; });
	Shape &s = c.body; const Placed placed(s, c.at);
	const Paint grey = Made(Surface::Plain, 0xD2D2CA, .6), dark = Made(Surface::Plain, 0x34383E, .7);
	Wall(s, Lean({9.26, 0, 2.06}, .48), -1.42, 1.42, 0, 1.55, {{-1.20, -.03, .30, 1.27, .12}, {.03, 1.20, .30, 1.27, .12}}, grey, Rubber, .07);
	s.Box({7.2, -1.42, 3.36}, {8.75, 1.42, 3.42}, grey, .01); for (double y : {-.6, .6}) s.Box({7.4, y - .25, 3.345}, {7.8, y + .25, 3.365}, Made(Surface::Lamp, 0xFFF6DE, .3), .004);
	for (double k : {-1.0, 1.0}) s.Box({6, k * 1.42 - .03, 1.2}, {9.2, k * 1.42 + .03, 2.46}, grey, .01);
	Along(s, {{9.25, 0, 1.3}, {9.15, 0, 2.38}, {8.85, 0, 2.44}, {8.42, 0, 2.30}, {8.40, 0, 1.3}}, -1.38, 1.38, dark);
	s.Box({8.36, -1.38, 2.27}, {8.44, 1.38, 2.32}, In(c), .02);
	Screen(s, Desk({8.72, .34, 2.56}, .22), .34, .21, {{-.42, -.38, -.30, .20}, {-.22, -.38, -.10, .36}, {-.02, -.38, .10, .05}, {.18, .10, .44, .34}});
	Screen(s, Desk({8.72, -.10, 2.56}, .22), .34, .21, {{-.42, .22, .42, .34}, {-.42, .0, .18, .12}, {-.42, -.22, .30, -.10}, {.26, .0, .42, .12}});
	Screen(s, Desk({8.72, .74, 2.55}, .22), .24, .19, {{-.36, -.3, .36, -.2}, {-.36, -.02, .1, .08}, {-.36, .22, .24, .32}}, 0x1C2733);
	Lever(s, {8.58, .80, 2.37}, {8.50, .80, 2.55}, Chrome, Made(Surface::Plain, 0xD2372A, .4), .035); Lever(s, {8.58, -.34, 2.37}, {8.64, -.34, 2.55}, Chrome, Bakelite, .035);
	Row(s, Desk({8.56, .12, 2.365}, .85), .055, {0x58C26A, 0xF0B43C, 0xF4EEE0, 0xF4EEE0, 0xE0503A}, .015);
	{ const V3 neck[] = {{8.80, -.62, 2.42}, {8.74, -.62, 2.60}, {8.62, -.62, 2.68}}; s.Tube(neck, .008, .007, 8, Ink); s.Blob({8.61, -.62, 2.685}, {.022, .018, .018}, 12, Ink); }
	Mug(s, {8.66, -.92, 2.40}, 0xE0A83A);
}

/** Narwhal, a cargo ship, into a harbour. */
void Ship(Scene &c)
{
	c.company = Rgb(0x2E5E93); c.haze = 2200;
	c.all = SampleHarbour(1, c.body); c.body.triangles.erase(c.body.triangles.begin(), c.body.triangles.begin() + 2); // Its water, for ours with waves.
	Random r(4);
	const Paint water = Made(Surface::Glass, 0x35737A, .12);
	const auto wave = [](double x, double y) { return -DOCK_ABOVE + .16 * std::sin(x * .21 + y * .33) + .12 * std::sin(x * .47 - y * .19) + .07 * std::sin(x * .9 + y * .8); };
	for (double x = -60; x < 360; x += 2.5) for (double y = -260; y < 260; y += 2.5) { const auto at = [&](double a, double b) { return V3{a, b, wave(a, b)}; }; const auto n = [&](double a, double b) { return Norm({wave(a - .3, b) - wave(a + .3, b), wave(a, b - .3) - wave(a, b + .3), .6}); }; const V3 p[4] = {at(x, y), at(x + 2.5, y), at(x + 2.5, y + 2.5), at(x, y + 2.5)}, q[4] = {n(x, y), n(x + 2.5, y), n(x + 2.5, y + 2.5), n(x, y + 2.5)}; c.body.Quad(p, q, water); }
	Flat(c, 360, 3000, -2500, 2500, -DOCK_ABOVE, water); Flat(c, -60, 360, 260, 2500, -DOCK_ABOVE, water); Flat(c, -60, 360, -2500, -260, -DOCK_ABOVE, water);
	const Paint land = Made(Surface::Plain, 0x86A552, .95);
	for (double y = -1500; y < 1500; y += 25) for (double x = -1300; x < -200; x += 25) { const auto at = [](double a, double b) { const double q = (-200 - a) / 400; return V3{a, b, 7 + 46 * q * q / (1 + q) * (1 + .5 * std::sin(b * .006 + a * .003))}; }; c.body.Quad(at(x, y), at(x + 25, y), at(x + 25, y + 25), at(x, y + 25), land.Times(r.In(.94, 1.06))); if (r.Chance(.75)) { V3 p = at(x + r.In(0, 25), y + r.In(0, 25)); if (std::sin(p.x * .011) * std::sin(p.y * .009) > -.1) for (int i = 0; i < 5; i++) Tree(c, p + V3{r.Around(12), r.Around(12), -.4}, r.Below(4), r); } }
	for (double side : {-1.0, 1.0}) for (int i = 0; i < 22; i++) { TownArt h; h.kind = std::array{Town::Merchant, Town::GableHouse, Town::Warehouse, Town::Cottage}[i % 4]; h.seed = 30 + i; h.width = h.kind == Town::Warehouse ? 20 : 12; h.depth = 12; h.floors = 2 + i % 2; h.frame.o = {-62.0 - i % 2 * 26, side * (92 + i * 8.0), 1.3 + (i % 2)}; Add(c, BuildTown(h).still); }
	{ TownArt t; t.kind = Town::Church; t.seed = 6; t.width = 26; t.depth = 34; t.frame.o = {-118, 118, 3.5}; Add(c, BuildTown(t).still); }
	{ BoatArt b; b.boat = Boat::Otter; b.company = Rgb(0xD9962E); b.look = Goods::Logs; b.fill = .8; Frame f; f.o = {74, 30, -DOCK_ABOVE}; PoseBoat(b, f.Turned(-1.2), c.all); }
	{ BoatArt b; b.boat = Boat::Puffin; b.company = Rgb(0xA8342E); Frame f; f.o = {42, 112, -DOCK_ABOVE}; PoseBoat(b, f.Turned(2.4), c.all); }
	c.at.o = {128, -78, -DOCK_ABOVE}; c.at = c.at.Turned(Pi - .62); c.eye = {-29.35, 1.72, 14.90}; c.look = {60, 1.2, -1.5}; c.lens = 84;
	{ LifeView v; v.far = 400; v.seconds = 40; Wake w; w.ship = c.at; w.speed = 0; w.length = 60; w.count = 8; w.size = 1.5; w.height = 9; PoseFollowers(w, v, c.all); }
	BoatArt a; a.boat = Boat::Narwhal; a.company = c.company; a.look = Goods::Crates; a.goods = Rgb(0xC08A55); a.fill = .8; std::vector<Placement> parts; PoseBoat(a, c.at, parts);
	Own(c, parts, [](V3 p, int) { return p.x > -25.5 && p.z < 30; });
	Shape &s = c.body; const Placed placed(s, c.at);
	const Paint white = Made(Surface::Metal, 0xF3EEDF, .5);
	Wall(s, Lean({-27.45, 0, 12.9}, -.10), -4.4, 4.4, 0, 2.95, {{-4.0, -2.80, 1.28, 2.42, .12}, {-2.65, -.90, 1.28, 2.42, .12}, {-.75, .75, 1.28, 2.42, .12}, {.90, 2.65, 1.28, 2.42, .12}, {2.80, 4.0, 1.28, 2.42, .12}}, white, Brass, .07);
	s.Box({-33, -4.4, 15.68}, {-27.1, 4.4, 15.75}, Made(Surface::Wood, 0xC99A63, .6), .01); for (int i = -8; i <= 8; i++) s.Box({-33, i * .5 - .05, 15.60}, {-27.25, i * .5 + .05, 15.69}, white, .01);
	Along(s, {{-27.5, 0, 12.9}, {-27.5, 0, 14.02}, {-27.95, 0, 14.0}, {-28.05, 0, 13.9}, {-28.05, 0, 12.9}}, -4.3, 4.3, Walnut); s.Bar({-28.04, -4.3, 13.97}, {-28.04, 4.3, 13.97}, .022, .022, 12, Brass);
	/* The wheel. */
	{ Frame f = Desk({-28.42, 1.72, 14.02}, .0); Ring(s, f, .36, .026, Walnut); Ring(s, f, .28, .010, Brass); const Placed p(s, On(s, f)); for (int i = 0; i < 8; i++) { const double t = Pi / 4 * i; s.Bar({.05 * std::cos(t), .05 * std::sin(t), 0}, {.42 * std::cos(t), .42 * std::sin(t), 0}, .016, .018, 12, Walnut); s.Blob({.48 * std::cos(t), .48 * std::sin(t), 0}, {.024 + .04 * std::abs(std::cos(t)), .024 + .04 * std::abs(std::sin(t)), .024}, 12, Walnut); } s.Lathe({0, 0, -.04}, {{.08, 0}, {.085, .05}, {.05, .09}, {0, .10}}, 28, Brass); }
	s.Box({-28.40, 1.62, 12.9}, {-28.15, 1.82, 14.05}, Walnut, .02);
	/* The telegraph to the engine room, a compass, and a round radar. */
	{ s.Lathe({-28.45, 2.64, 12.9}, {{.16, 0}, {.10, .1}, {.07, .25}, {.07, .85}, {.12, .95}}, 28, Brass); const Placed p(s, On(s, Desk({-28.45, 2.64, 14.06}, .0))); s.Lathe({0, 0, -.08}, {{.19, 0}, {.20, .02}, {.20, .14}, {.18, .16}, {.17, .15}}, 40, Brass); s.Lathe({0, 0, .066}, {{.172, 0}, {0, .001}}, 40, Face); for (int i = 0; i < 7; i++) { const double t = Pi * (.5 + (i - 3) * .26); s.Beam({.06 * std::cos(t), .06 * std::sin(t), .07}, {.165 * std::cos(t), .165 * std::sin(t), .07}, {-std::sin(t), std::cos(t), 0}, .006, .002, Ink, 0); } s.Beam({0, 0, .085}, {.10, .25, .085}, {1, -.4, 0}, .022, .01, Brass, .003); s.Blob({.11, .27, .085}, {.03, .03, .03}, 14, Walnut); }
	{ s.Lathe({-28.5, .80, 12.9}, {{.20, 0}, {.17, .1}, {.15, .85}, {.19, .92}, {.20, 1.0}, {.19, 1.02}}, 32, Walnut); s.Lathe({-28.5, .80, 13.9}, {{.19, 0}, {.19, .05}, {.17, .06}, {.165, .05}}, 32, Brass); s.Lathe({-28.5, .80, 13.94}, {{.165, 0}, {0, .001}}, 32, Face); s.Beam({-28.62, .77, 13.945}, {-28.38, .83, 13.945}, {0, 1, 0}, .03, .004, Needle, 0); for (double k : {-1.0, 1.0}) s.Blob({-28.5, .80 + k * .27, 14.0}, {.07, .07, .07}, 18, k > 0 ? Made(Surface::Metal, 0xB43328, .4) : Made(Surface::Metal, 0x2F8F55, .4)); }
	Dial(s, Desk({-27.80, -.4, 14.18}, .2), .13, .6, Brass); Dial(s, Desk({-27.80, -.0, 14.16}, .2), .10, .35, Brass); Mug(s, {-27.78, .25, 14.02}, 0x2E5E93); Dial(s, Desk({-27.42, 1.0, 15.50}, 0), .11, .2, Brass);
}

/** Curlew, an aircraft with two propellers, just before it lands. */
void Aeroplane(Scene &c)
{
	c.company = Rgb(0xB8392C); c.haze = 3600;
	c.all = SampleAirport(1, c.body); std::erase_if(c.body.triangles, [](const Triangle &t) { return std::abs(t.p[0].x) > 650 && std::abs(t.p[1].x) > 650; });
	const double taxi = 14, lane = STAND_STOP - SizeOfStand(1).deep - taxi / 2 - 6, run = lane - 70;
	Random r(12);
	const uint32_t crop[] = {0x86A552, 0x93B45A, 0xD9B65A, 0x7C9C4A, 0xA88A5E, 0xBFC46A, 0x86A552, 0x6F9445};
	const auto high = [&](double x, double y) { const double q = std::max(0.0, std::hypot((x - run) * .8, y - 200) - 900) / 1000; return -.05 + 90 * q * q / (1 + q * .6) * (1 + .6 * std::sin(x * .0023 + 1) * std::sin(y * .0017 + 2)); };
	const auto river = [](double x, double y) { return std::abs(x + 330 + 90 * std::sin(y * .004) + 30 * std::sin(y * .011)) < 20 + 4 * std::sin(y * .02); };
	const auto field = [&](double x, double y) { const int a = static_cast<int>(std::floor((x + .18 * y) / 92)), b = static_cast<int>(std::floor((y - .12 * x) / 120)); return static_cast<unsigned>(a * 73856093 ^ b * 19349663) >> 4; };
	for (int big = 0; big < 2; big++) { const double d = big ? 60 : 10; for (double x = -4200; x < 4200; x += d) { if (!big && std::abs(x - run) > 720) continue; for (double y = -900; y < 6900; y += d) { const bool close = std::abs(x + d / 2 - run) < 720 && y + d / 2 < 1500; if (close == (big == 1)) continue; const double mx = x + d / 2, my = y + d / 2; const bool port = mx > run - 60 && mx < 175 && my > -330 && my < 330; const bool wood = std::sin(mx * .0062 + 2) * std::sin(my * .0051 + 1) > .45; const Paint p = river(mx, my) && !big ? Made(Surface::Glass, 0x3F7F8C, .1) : port ? Made(Surface::Plain, 0x86A552, .95) : wood ? Made(Surface::Plain, 0x5E7F3E, .95) : Made(Surface::Plain, crop[field(mx, my) % 8], .95); c.body.Quad({x, y, high(x, y)}, {x + d, y, high(x + d, y)}, {x + d, y + d, high(x + d, y + d)}, {x, y + d, high(x, y + d)}, p.Times(r.In(.97, 1.03))); } } }
	for (int i = 0; i < 52000; i++) { const double y = r.In(-850, 2600), x = run + r.Around(1300); const bool port = x > run - 75 && x < 190 && y > -700 && y < 360; if (port || (x > run - 50 && x < run + 50) || river(x, y) || river(x + 12, y) || river(x - 12, y)) continue; const bool wood = std::sin(x * .0062 + 2) * std::sin(y * .0051 + 1) > .45; const bool edge = field(x + 4, y) != field(x - 4, y) || field(x, y + 4) != field(x, y - 4); if (!wood && !(edge && r.Chance(.5)) && !r.Chance(.004)) continue; Tree(c, {x, y, high(x, y) - .2}, r.Below(5), r); }
	for (int k = 0; k < 3; k++) Join(c, SampleQuarter(true, 30 + k, Clime::Mild, 1955, true), {run + std::array{-190.0, -188.0, -84.0}[k], std::array{-60.0, 60.0, 430.0}[k], 0}, 0);
	{ TownArt t; t.kind = Town::Church; t.seed = 4; t.width = 26; t.depth = 34; t.frame.o = {run - 150, 120, 0}; Add(c, BuildTown(t).still); }
	c.at.o = {run, -560, 47}; c.at = c.at.Turned(Pi / 2).Rolled(-.035).Tipped(.075); c.eye = {8.74, .44, 4.08}; c.look = {40, .30, -2.5}; c.lens = 84;
	PlaneArt a; a.plane = Plane::Curlew; a.company = c.company; a.ground = 0; a.turns = .7; std::vector<Placement> parts; PosePlane(a, c.at, parts);
	Own(c, parts, [](V3, int) { return true; });
	Shape &s = c.body; const Placed placed(s, c.at);
	const Paint green = Made(Surface::Metal, 0xB4C4AC, .6), panel = Made(Surface::Plain, 0x2C2F33, .6), glare = Made(Surface::Cloth, 0x24262A, .95);
	Wall(s, Lean({10.15, 0, 3.40}, .42), -.92, .92, 0, 1.25, {{-.84, -.03, .22, 1.02, .10}, {.03, .84, .22, 1.02, .10}}, green, Rubber, .05);
	for (double k : {-1.0, 1.0}) Wall(s, Lean({9.90, k * 1.12, 3.40}, .30).Turned(k * 1.02), -.42, .42, 0, 1.25, {{-.36, .36, .22, 1.00, .10}}, green, Rubber, .05);
	s.Box({8.5, -1.3, 4.56}, {9.70, 1.3, 4.62}, green, .01);
	{ const Frame f = Desk({9.35, 0, 4.48}, -.35); const Placed p(s, On(s, f)); s.Box({-.36, -.10, -.03}, {.36, .12, .01}, panel, .01); for (int i = 0; i < 9; i++) s.Bar({-.29 + i * .072, .03, .01}, {-.29 + i * .072, .03 + (i % 3 ? .02 : -.02), .05}, .007, .009, 8, Chrome); }
	/* Panel below a hood, with the same instruments for both pilots. */
	Along(s, {{9.95, 0, 3.66}, {9.95, 0, 3.76}, {9.56, 0, 3.80}, {9.53, 0, 3.765}, {9.64, 0, 3.66}}, -1.12, 1.12, glare);
	Along(s, {{9.95, 0, 2.6}, {9.90, 0, 3.70}, {9.64, 0, 3.76}, {9.56, 0, 2.6}}, -1.10, 1.10, panel);
	for (double k : {-1.0, 1.0}) for (int i = 0; i < 6; i++) { const Frame d = Desk({9.60 - (i / 3) * .014, k * .46 + (i % 3 - 1) * .185, 3.675 - i / 3 * .17}, .06); if (i == 1) { Dial(s, d, .072, .5, Bakelite, Made(Surface::Lamp, 0x6FB7E8, .4), Face); const Placed p(s, On(s, d)); s.Box({-.066, -.036, .007}, {.066, .0, .0085}, Made(Surface::Lamp, 0x9A6B3E, .4), 0); s.Box({-.05, -.003, .009}, {.05, .003, .011}, Made(Surface::Lamp, 0xF3C65A, .3), 0); } else Dial(s, d, .072, .2 + .13 * i, Bakelite, Made(Surface::Plain, 0x191A1C, .5), Made(Surface::Lamp, 0xF7EFD8, .4)); }
	for (int i = 0; i < 2; i++) Dial(s, Desk({9.60, (i - .5) * .13, 3.66}, .06), .05, .55, Bakelite, Made(Surface::Plain, 0x191A1C, .5), Made(Surface::Lamp, 0xF7EFD8, .4));
	for (double k : {-1.0, 1.0}) { const double y = k * .46; s.Bar({9.5, y, 2.7}, {9.22, y, 3.42}, .025, .022, 14, panel); const V3 horn[] = {{9.20, y - .17, 3.60}, {9.20, y - .18, 3.48}, {9.20, y - .10, 3.42}, {9.20, y + .10, 3.42}, {9.20, y + .18, 3.48}, {9.20, y + .17, 3.60}}; s.Tube(horn, .017, .017, 12, Bakelite); s.Lathe({9.18, y, 3.39}, {{.04, 0}, {.04, .06}, {0, .065}}, 16, Chrome); }
	s.Box({9.0, -.15, 2.6}, {9.55, .15, 3.30}, panel, .03); for (int i = 0; i < 4; i++) Lever(s, {9.32, -.105 + i * .07, 3.30}, {9.24 + (i % 2) * .05, -.105 + i * .07, 3.47}, Chrome, i < 2 ? Made(Surface::Plain, 0xF0ECE0, .4) : Made(Surface::Plain, 0xD2372A, .4), .022);
	s.Blob({9.72, 0, 3.80}, {.045, .045, .05}, 18, Bakelite); { Dial(s, Desk({9.675, 0, 3.81}, .05), .034, .1, Bakelite); }
}

/** Firefly, a bus of 1996. */
void Bus96(Scene &c)
{
	Street(c, 7, 1996, false);
	c.company = Rgb(0x2F6B45); c.at.o = {1.5, 6, .02}; c.at = c.at.Turned(Pi / 2);
	c.eye = {-1.78, .40, 2.02}; c.look = {10, .0, -.30};
	Car(c, 3, 1996, -1.5, 22, -1); Car(c, 8, 1996, -1.5, 44, -1); Car(c, 5, 1996, 1.5, 36, 1);
	Own(c, RoadParts(c, Road::Firefly), [](V3, int) { return true; });
	Shape &s = c.body; const Placed placed(s, c.at);
	const Paint grey = Made(Surface::Plain, 0xC9CDCB, .6), dark = Made(Surface::Plain, 0x3B3F45, .75);
	Wall(s, Lean({-.12, 0, 1.00}, .24), -1.24, 1.24, 0, 1.72, {{-1.14, 1.14, .18, 1.34, .18}}, grey, Rubber);
	s.Box({-2.0, -1.25, 2.56}, {-.35, 1.25, 2.62}, grey, .01);
	for (double k : {-1.0, 1.0}) s.Box({-2.0, k * 1.24 - .03, .6}, {-.3, k * 1.24 + .03, 1.16}, grey, .02);
	Along(s, {{-.14, 0, .6}, {-.16, 0, 1.14}, {-.40, 0, 1.26}, {-.66, 0, 1.24}, {-.74, 0, 1.12}, {-.74, 0, .6}}, -1.22, 1.22, dark);
	Along(s, {{-.30, 0, 1.22}, {-.40, 0, 1.56}, {-.62, 0, 1.54}, {-.68, 0, 1.18}}, -.02, .84, dark);
	const Frame d = Desk({-.672, .41, 1.43}, .20);
	Dial(s, d.Moved({-.125, 0, 0}), .075, .40, Chrome, Made(Surface::Plain, 0x17191C, .4), Face); Dial(s, d.Moved({.125, 0, 0}), .075, .7, Chrome, Made(Surface::Plain, 0x17191C, .4), Face);
	Screen(s, d, .11, .13, {{-.3, .1, .3, .35}, {-.3, -.3, .1, -.15}}); Row(s, d.Moved({-.33, .05, 0}), .05, {0x58C26A, 0xF0B43C}); Row(s, d.Moved({.27, .05, 0}), .05, {0xE0503A, 0x5AA9E0});
	Wheel(s, Desk({-.98, .41, 1.28}, .70), .275, .018, {0, .5, .75}, Bakelite, dark, In(c));
	Screen(s, Desk({-.62, -.28, 1.48}, .15).Turned(-.2), .26, .18, {{-.4, -.35, -.25, .3}, {-.1, .1, .4, .3}, {-.1, -.2, .3, -.05}}); s.Bar({-.56, -.28, 1.22}, {-.58, -.28, 1.42}, .018, .018, 10, Bakelite);
	s.Box({-.62, -.84, 1.20}, {-.40, -.58, 1.46}, Made(Surface::Plain, 0xE0A83A, .5), .03); s.Box({-.635, -.80, 1.32}, {-.615, -.62, 1.42}, Made(Surface::Lamp, 0x8FE0D0, .3), .004);
	s.Box({-.60, -1.14, 2.20}, {-.52, -.80, 2.48}, Bakelite, .03); s.Box({-.61, -1.11, 2.23}, {-.598, -.83, 2.45}, Made(Surface::Glass, 0x9FB4BE, .05), .004);
	Vase(s, {-.45, .98, 1.25});
}
/** The camera that rides along in version 43: before the front, 3.1 m high, and nothing of the vehicle. */
void Now(Scene &c)
{
	Street(c, 7, 1955, false); c.at.o = {1.5, 6, .02}; c.at = c.at.Turned(Pi / 2); c.eye = {.4, 0, 3.1}; c.look = {60.4, 0, -.4}; c.lens = 75;
	Car(c, 3, 1955, -1.5, 22, -1); Car(c, 8, 1955, -1.5, 44, -1); Car(c, 5, 1955, 1.5, 36, 1);
}

} // namespace

int main(int argc, char **argv)
{
	if (argc < 3) return 1;
	const std::string name = argv[1];
	Scene c;
	if (name == "bus55") Bus55(c);
	else if (name == "bus96") Bus96(c);
	else if (name == "now") Now(c);
	else if (name == "truck06") Truck06(c);
	else if (name == "tram26") Tram26(c);
	else if (name == "steam") Steam(c);
	else if (name == "diesel") Diesel(c);
	else if (name == "ship") Ship(c);
	else if (name == "plane") Aeroplane(c);
	else return 1;
	std::erase_if(c.all, [](const Placement &p) { return p.piece < 0; });
	FILE *f = std::fopen(argv[2], "wb");
	if (!f) return 1;
	const auto number = [&](int v) { std::fwrite(&v, 4, 1, f); };
	const auto put = [&](std::initializer_list<double> all) { for (double v : all) { const float x = static_cast<float>(v); std::fwrite(&x, 4, 1, f); } };
	c.all.push_back({piece::COUNT, {}, 1, {1, 1, 1}});
	std::set<int> used; for (const Placement &p : c.all) used.insert(p.piece);
	number(static_cast<int>(used.size()));
	for (int i : used) {
		const Shape s = i == piece::COUNT ? c.body : MakePiece(i);
		number(i); number(static_cast<int>(s.triangles.size()));
		for (const Triangle &t : s.triangles) { for (int k = 0; k < 3; k++) put({t.p[k].x, t.p[k].y, t.p[k].z, t.n[k].x, t.n[k].y, t.n[k].z}); put({t.paint.rgb.x, t.paint.rgb.y, t.paint.rgb.z, t.paint.rough, double(t.paint.surface), t.paint.tinted ? 1.0 : 0.0}); }
	}
	number(static_cast<int>(c.all.size()));
	for (const Placement &p : c.all) { number(p.piece); for (V3 v : {p.frame.o, p.frame.x * (p.scale * p.stretch.x), p.frame.y * (p.scale * p.stretch.y), p.frame.z * (p.scale * p.stretch.z), p.tint}) put({v.x, v.y, v.z}); }
	for (int i = 0; i < 161 * 161; i++) put({-1000});
	number(0);
	std::fclose(f);
	std::fprintf(stderr, "The cab has %zu triangles.\n", c.cab ? c.body.triangles.size() - c.cab : 0);
	const V3 e = c.at.At(c.eye), l = c.at.At(c.look);
	std::printf("%d %f %f %f %f %f %f %f\n", c.haze, e.x, e.y, e.z, l.x, l.y, l.z, 18 / std::tan(c.lens * Pi / 360));
	return 0;
}
