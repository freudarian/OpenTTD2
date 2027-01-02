// Riverfold: looks out of the seat of every driver. Not for the game. See Docs/driver-view.md.
// rvart_cabs NAME out.bin          writes a place with the vehicle and its cab, for preview.py. It prints the camera.
// rvart_cabs sheet KIND out.ppm [YAW [WIPE]]   draws the view from every seat of a kind (road, train, ship, plane) beside each other, in a second. It prints how much of it is free. YAW: degrees to the left. WIPE: 0 to 1, how far the wipers are on their way.
#include "../src/hull.h"
#include "rvart/airport.h"
#include "rvart/fence.h"
#include "rvart/life.h"
#include "rvart/line.h"
#include "rvart/plane.h"
#include "rvart/road.h"
#include "rvart/seat.h"
#include "rvart/roadside.h"
#include "rvart/ship.h"
#include "rvart/station.h"
#include "rvart/town.h"
#include "rvart/train.h"
#include "rvart/yard.h"
#include <array>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <thread>

using namespace rv::art;
using namespace rv::art::colour;

namespace {

const Paint Ink = Made(Surface::Plain, 0x1E1C1C, .6);

/* ---- Places. ---- */

struct Scene { Shape body; std::vector<Placement> all; V3 company = Rgb(0xB8392C); Frame at; V3 eye, look; double lens = 82; int haze = 1500; };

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

/**
 * The own vehicle as it is seen from inside, and its cab. Of its body only what looks at the driver is there, as in the game: so its walls are open, and its bonnet, bow or boiler is there.
 * The game shows every model as in a mirror, so here the vehicle is turned over, and the place around it is not.
 */
double wipe = 0; ///< How far the wipers are on their way.
void Ride(Scene &c, const Seat &seat, CabArt art, const std::vector<Placement> &own)
{
	std::vector<Placement> parts = own;
	art.wipe = wipe;
	PoseRide(seat, art, {}, parts);
	for (size_t n = 0; n < parts.size(); n++) {
		const Placement &p = parts[n];
		if (p.piece < 0) continue;
		const V3 k = p.stretch * p.scale;
		for (Triangle t : MakePiece(p.piece).triangles) {
			for (int i = 0; i < 3; i++) { t.p[i] = p.frame.At({t.p[i].x * k.x, t.p[i].y * k.y, t.p[i].z * k.z}); t.n[i] = Norm(p.frame.Way({t.n[i].x / k.x, t.n[i].y / k.y, t.n[i].z / k.z})); }
			if (Dot(Cross(t.p[1] - t.p[0], t.p[2] - t.p[0]), seat.eye - t.p[0]) <= 0) continue;
			if (t.paint.tinted) { t.paint.rgb = {t.paint.rgb.x * p.tint.x, t.paint.rgb.y * p.tint.y, t.paint.rgb.z * p.tint.z}; t.paint.tinted = false; }
			for (int i = 0; i < 3; i++) { t.p[i].y = -t.p[i].y; t.n[i].y = -t.n[i].y; t.p[i] = c.at.At(t.p[i]); t.n[i] = c.at.Way(t.n[i]); }
			std::swap(t.p[1], t.p[2]); std::swap(t.n[1], t.n[2]);
			c.body.triangles.push_back(t);
		}
	}
	c.eye = {seat.eye.x, -seat.eye.y, seat.eye.z}; c.look = c.eye + V3{10 * std::cos(seat.down), 0, -10 * std::sin(seat.down)};
}
std::vector<Placement> RoadParts(const Scene &c, Road road, Goods goods = Goods::People, double fill = 0) { RoadArt a; a.road = road; a.company = c.company; a.goods = goods; a.fill = fill; std::vector<V3> h; for (double d : HoldsOf(road)) h.push_back({-d, 0, 0}); std::vector<Placement> out; PoseRoad(a, h, .3, out); return out; }
std::vector<Placement> CarParts(const CarArt &a) { const double v = SizeOf(a.car).pivot; std::vector<Placement> out; PoseCar(a, Frame{}.Moved({v, 0, 0}), Frame{}.Moved({-v, 0, 0}), .4, out); return out; }

/* ---- The vehicles. ---- */

/** Dragonfly, a bus of 1955. */
void Bus55(Scene &c)
{
	Street(c, 7, 1955, false);
	c.company = Rgb(0x2E5E93); c.at.o = {1.5, 6, .02}; c.at = c.at.Turned(Pi / 2);
	
	Car(c, 3, 1955, -1.5, 22, -1); Car(c, 8, 1955, -1.5, 44, -1); Car(c, 5, 1955, 1.5, 36, 1);
	Ride(c, SeatOf(Road::Dragonfly), {c.company, .42, .5, .2, 0, 10.2}, RoadParts(c, Road::Dragonfly));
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
	c.at.o = {1.3, 2, 0}; c.at = c.at.Turned(Pi / 2 - .01); 
	Ride(c, SeatOf(Road::Donkey), {c.company, .25, .8, .2, .1, 9.1}, RoadParts(c, Road::Donkey, Goods::Sacks, .8));
}

/** Linden, a tram of 1926. */
void Tram26(Scene &c)
{
	Street(c, 21, 1930, true);
	c.company = Rgb(0x2F6B45); c.at.o = {1.5, 6, 0}; c.at = c.at.Turned(Pi / 2);
	
	RoadArt other; other.road = Road::Linden; other.company = Rgb(0xA8342E); std::vector<V3> h; for (double d : HoldsOf(other.road)) h.push_back({-1.5, 40 + d, 0}); PoseRoad(other, h, 0, c.all);
	Car(c, 2, 1930, 1.5, 48, 1);
	c.body.Bar({1.5, -20, TRAM_WIRE}, {1.5, 250, TRAM_WIRE}, .012, .012, 6, Ink); c.body.Bar({-1.5, -20, TRAM_WIRE}, {-1.5, 250, TRAM_WIRE}, .012, .012, 6, Ink);
	for (double y = 12; y < 90; y += 26) c.body.Bar({-8, y, 6.2}, {8, y, 6.2}, .008, .008, 6, Ink);
	Ride(c, SeatOf(Road::Linden), {c.company, .5, .5, .6, 0, 8.3}, RoadParts(c, Road::Linden));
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
	c.at = Ahead(own(0)); 
	Ride(c, SeatOf(Car::Kestrel), {c.company, .6, .5, .6, 0, 9}, CarParts({Car::Kestrel, c.company}));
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
	c.at = Ahead(on(-22)); 
	Ride(c, SeatOf(Car::Tundra), {c.company, .35, .5, .4, 0, 14.3}, CarParts({Car::Tundra, c.company}));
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
	c.at.o = {128, -78, -DOCK_ABOVE}; c.at = c.at.Turned(Pi - .62);  c.lens = 84;
	{ LifeView v; v.far = 400; v.seconds = 40; Wake w; w.ship = c.at; w.speed = 0; w.length = 60; w.count = 8; w.size = 1.5; w.height = 9; PoseFollowers(w, v, c.all); }
	BoatArt a; a.boat = Boat::Narwhal; a.company = c.company; a.look = Goods::Crates; a.goods = Rgb(0xC08A55); a.fill = .8; std::vector<Placement> parts; PoseBoat(a, {}, parts);
	Ride(c, SeatOf(Boat::Narwhal), {c.company, .3, .8, .3, .2, 11.4}, parts);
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
	c.at.o = {run, -560, 47}; c.at = c.at.Turned(Pi / 2).Rolled(-.035).Tipped(.075);  c.lens = 84;
	PlaneArt a; a.plane = Plane::Curlew; a.company = c.company; a.ground = 0; a.turns = .7; std::vector<Placement> parts; PosePlane(a, {}, parts);
	Ride(c, SeatOf(Plane::Curlew), {c.company, .5, .6, .3, -.1, 10.8}, parts);
}

/** Firefly, a bus of 1996. */
void Bus96(Scene &c)
{
	Street(c, 7, 1996, false);
	c.company = Rgb(0x2F6B45); c.at.o = {1.5, 6, .02}; c.at = c.at.Turned(Pi / 2);
	
	Car(c, 3, 1996, -1.5, 22, -1); Car(c, 8, 1996, -1.5, 44, -1); Car(c, 5, 1996, 1.5, 36, 1);
	Ride(c, SeatOf(Road::Firefly), {c.company, .40, .6, .2, 0, 16.6}, RoadParts(c, Road::Firefly));
}
/** The camera that rides along in version 43: before the front, 3.1 m high, and nothing of the vehicle. */
void Now(Scene &c)
{
	Street(c, 7, 1955, false); c.at.o = {1.5, 6, .02}; c.at = c.at.Turned(Pi / 2); c.eye = {.4, 0, 3.1}; c.look = {60.4, 0, -.4}; c.lens = 75;
	Car(c, 3, 1955, -1.5, 22, -1); Car(c, 8, 1955, -1.5, 44, -1); Car(c, 5, 1955, 1.5, 36, 1);
}

/* ---- All of them beside each other, drawn without a light or a shadow. ---- */

struct View { std::string name; Seat seat; std::vector<Placement> own; int place = 0; }; ///< place: 0 a road, 1 a track, 2 the sea, 3 in the air.

constexpr int WIDE = 400, HIGH = 225;
void Draw(const View &v, double yaw, std::vector<uint8_t> &out, std::string &says)
{
	std::vector<float> depth(WIDE * HIGH, 1e9f); std::vector<V3> colour(WIDE * HIGH); std::vector<uint8_t> what(WIDE * HIGH, 0);
	const double lens = 1 / std::tan(25 * Pi / 180), c = std::cos(v.seat.down), q = std::sin(v.seat.down);
	const V3 x = V3{c * std::cos(yaw), c * std::sin(-yaw), -q}, left = Norm(Cross({0, 0, 1}, x)), up = Cross(x, left);
	/* In the mirror, as in the game: what lies to y is on the right. */
	const double low = v.place == 3 ? -60 : v.place == 1 ? -.3 : 0;
	for (int j = 0; j < HIGH; j++) for (int i = 0; i < WIDE; i++) {
		const double a = (i + .5 - WIDE / 2.0) / (HIGH / 2.0) / lens, b = -(j + .5 - HIGH / 2.0) / (HIGH / 2.0) / lens;
		const V3 d = x + left * a + up * b;
		V3 &to = colour[j * WIDE + i];
		if (d.z > -.002) { to = Mix({.62, .78, .92}, {.25, .47, .78}, std::min(1.0, d.z * 2)); continue; }
		const double t = (low - v.seat.eye.z) / d.z; const V3 g = v.seat.eye + d * t;
		const bool odd = (static_cast<int>(std::floor(g.x / 10)) + static_cast<int>(std::floor(g.y / 10))) & 1;
		to = v.place == 2 ? V3{.10, .30, .36} : V3{.25, .40, .12}; if (odd) to = to * 1.12;
		if (v.place == 0 && g.y < 1.9 && g.y > -5) to = std::abs(g.y + 1.55) < .08 && std::fmod(g.x + 1000, 5) < 2.5 ? V3{.85, .82, .7} : V3{.16, .16, .17};
		if (v.place == 1 && std::abs(g.y) < 1.8) to = std::abs(std::abs(g.y) - .75) < .06 ? V3{.6, .6, .6} : std::fmod(g.x + 1000, .7) < .25 ? V3{.12, .08, .05} : V3{.3, .27, .23};
		to = Mix(to, {.62, .78, .92}, 1 - std::exp(-t / 900));
	}
	std::vector<Placement> parts = v.own; PoseRide(v.seat, {Rgb(0xB8392C), .4, .6, .5, .15, 10.15, wipe}, {}, parts);
	const size_t cab = v.own.size();
	double close = 1e9;
	const auto flat = [&](V3 p) { const V3 d = p - v.seat.eye; return V3{Dot(d, x), Dot(d, left), Dot(d, up)}; };
	for (size_t n = 0; n < parts.size(); n++) {
		const Placement &p = parts[n]; if (p.piece < 0) continue;
		const V3 k = p.stretch * p.scale;
		for (const Triangle &t : MakePiece(p.piece).triangles) {
			V3 w[3], s[4]; for (int i = 0; i < 3; i++) { w[i] = p.frame.At({t.p[i].x * k.x, t.p[i].y * k.y, t.p[i].z * k.z}); s[i] = flat(w[i]); }
			const V3 face = Cross(w[1] - w[0], w[2] - w[0]);
			if (Dot(face, v.seat.eye - w[0]) <= 0) continue;
			for (const V3 &e : w) if (n >= cab) close = std::min(close, Len(e - v.seat.eye));
			V3 rgb = t.paint.rgb; if (t.paint.tinted) rgb = {rgb.x * p.tint.x, rgb.y * p.tint.y, rgb.z * p.tint.z};
			const V3 nn = Norm(face); rgb = rgb * (t.paint.surface == Surface::Lamp ? 1.0 : .55 + .25 * nn.z + .2 * std::max(0.0, Dot(nn, Norm(V3{-.5, .4, .6}))));
			/* Cut off what lies behind the eye. */
			constexpr double NEAR = .1; V3 cut[4]; int m = 0;
			for (int i = 0; i < 3; i++) { const V3 a = s[i], b = s[(i + 1) % 3]; if (a.x >= NEAR) cut[m++] = a; if ((a.x >= NEAR) != (b.x >= NEAR)) cut[m++] = Mix(a, b, (NEAR - a.x) / (b.x - a.x)); }
			for (int f = 2; f < m; f++) {
				const V3 tri[3] = {cut[0], cut[f - 1], cut[f]}; double px[3], py[3];
				for (int i = 0; i < 3; i++) { px[i] = WIDE / 2.0 + tri[i].y / tri[i].x * lens * HIGH / 2; py[i] = HIGH / 2.0 - tri[i].z / tri[i].x * lens * HIGH / 2; }
				const double area = (px[1] - px[0]) * (py[2] - py[0]) - (px[2] - px[0]) * (py[1] - py[0]); if (std::abs(area) < 1e-9) continue;
				const int i0 = std::max(0, static_cast<int>(std::min({px[0], px[1], px[2]}))), i1 = std::min(WIDE - 1, static_cast<int>(std::max({px[0], px[1], px[2]}))), j0 = std::max(0, static_cast<int>(std::min({py[0], py[1], py[2]}))), j1 = std::min(HIGH - 1, static_cast<int>(std::max({py[0], py[1], py[2]})));
				for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) {
					const double ax = i + .5, ay = j + .5, u = ((px[1] - ax) * (py[2] - ay) - (px[2] - ax) * (py[1] - ay)) / area, o = ((px[2] - ax) * (py[0] - ay) - (px[0] - ax) * (py[2] - ay)) / area, r = 1 - u - o;
					if (u < 0 || o < 0 || r < 0) continue;
					const float z = static_cast<float>(1 / (u / tri[0].x + o / tri[1].x + r / tri[2].x)); const int at = j * WIDE + i;
					if (z < depth[at]) { depth[at] = z; colour[at] = rgb; what[at] = n >= cab ? 1 : 2; }
				}
			}
		}
	}
	int free = 0, own = 0, middle = 0, all = 0;
	for (int j = 0; j < HIGH; j++) for (int i = 0; i < WIDE; i++) {
		const int at = j * WIDE + i; free += what[at] == 0; own += what[at] == 2;
		if (std::abs(i - WIDE / 2) < 45 && j > 55 && j < 105) { middle += what[at] == 0; all++; }
		const double rgb[] = {colour[at].x, colour[at].y, colour[at].z}; for (int k = 0; k < 3; k++) out[at * 3 + k] = static_cast<uint8_t>(255 * std::pow(std::clamp(rgb[k], 0.0, 1.0), 1 / 2.2));
	}
	char text[200]; std::snprintf(text, sizeof text, "%-14s outside %2d%%  its own front %2d%%  middle free %3d%%  nearest %.2f m", v.name.c_str(), 100 * free / (WIDE * HIGH), 100 * own / (WIDE * HIGH), 100 * middle / all, close); says = text;
}
int Sheet(const std::string &kind, const char *file, double yaw)
{
	std::vector<View> all;
	if (kind == "road") for (int i = 0; i < static_cast<int>(Road::End); i++) { RoadArt a; a.road = static_cast<Road>(i); a.company = Rgb(0xB8392C); a.fill = .7; if (i >= static_cast<int>(Road::Magpie)) a.goods = Goods::Sacks; std::vector<V3> h; for (double d : HoldsOf(a.road)) h.push_back({-d, 0, 0}); View v; PoseRoad(a, h, .3, v.own); v.seat = SeatOf(a.road); for (const Placement &p : v.own) if (p.piece >= 0) { v.name = PieceAt(p.piece).name; break; } all.push_back(v); }
	if (kind == "train") for (int i = 0; i < static_cast<int>(Car::End); i++) { const auto car = static_cast<enum Car>(i); View v; v.seat = SeatOf(car); if (v.seat.cab == Cab::None && i != static_cast<int>(Car::Coach) && i != static_cast<int>(Car::Coal)) continue; CarArt a; a.car = car; a.company = Rgb(0xB8392C); v.own = CarParts(a); v.place = 1; v.name = PieceAt(v.own[0].piece).name; all.push_back(v); }
	if (kind == "ship") for (int i = 0; i < static_cast<int>(Boat::End); i++) { BoatArt a; a.boat = static_cast<Boat>(i); a.company = Rgb(0xB8392C); a.look = Goods::Crates; a.fill = .8; a.running = a.boat != Boat::FlyingFish; View v; PoseBoat(a, {}, v.own); v.seat = SeatOf(a.boat); v.place = 2; v.name = PieceAt(BodyPiece(a.boat)).name; all.push_back(v); }
	if (kind == "plane") for (int i = 0; i < static_cast<int>(Plane::End); i++) { PlaneArt a; a.plane = static_cast<Plane>(i); a.company = Rgb(0xB8392C); a.ground = 0; a.turns = .5; View v; PosePlane(a, {}, v.own); v.seat = SeatOf(a.plane); v.place = 3; v.name = PieceAt(BodyPiece(a.plane)).name; all.push_back(v); }
	const int across = 4, rows = (static_cast<int>(all.size()) + across - 1) / across, w = across * (WIDE + 4), h = rows * (HIGH + 4);
	std::vector<uint8_t> sheet(static_cast<size_t>(w) * h * 3, 255);
	std::vector<std::string> says(all.size());
	std::vector<std::thread> crew;
	for (size_t t = 0; t < 4; t++) crew.emplace_back([&, t] { for (size_t n = t; n < all.size(); n += 4) { std::vector<uint8_t> one(WIDE * HIGH * 3); Draw(all[n], yaw * Pi / 180, one, says[n]); for (int j = 0; j < HIGH; j++) std::memcpy(&sheet[((n / across * (HIGH + 4) + j) * w + n % across * (WIDE + 4)) * 3], &one[j * WIDE * 3], WIDE * 3); } });
	for (std::thread &t : crew) t.join();
	for (size_t n = 0; n < all.size(); n++) std::printf("%2zu %s\n", n, says[n].c_str());
	FILE *f = std::fopen(file, "wb"); if (!f) return 1;
	std::fprintf(f, "P6\n%d %d\n255\n", w, h); std::fwrite(sheet.data(), 1, sheet.size(), f); std::fclose(f);
	return 0;
}

} // namespace

int main(int argc, char **argv)
{
	if (argc < 3) return 1;
	if (argc > 5) wipe = std::atof(argv[5]);
	if (std::strcmp(argv[1], "sheet") == 0) return argc > 3 ? Sheet(argv[2], argv[3], argc > 4 ? std::atof(argv[4]) : 0) : 1;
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
	const V3 e = c.at.At(c.eye), l = c.at.At(c.look);
	std::printf("%d %f %f %f %f %f %f %f\n", c.haze, e.x, e.y, e.z, l.x, l.y, l.z, 18 / std::tan(c.lens * Pi / 360));
	return 0;
}
