// Riverfold: writes a small scene for each Choice to a file, for tools/choices.py. Each scene is a piece of land with one thing on it.
#include "rvart/airport.h"
#include "rvart/build.h"
#include "rvart/canal.h"
#include "rvart/choice.h"
#include "rvart/feast.h"
#include "rvart/harbour.h"
#include "rvart/head.h"
#include "rvart/industry.h"
#include "rvart/leaf.h"
#include "rvart/line.h"
#include "rvart/place.h"
#include "rvart/plane.h"
#include "rvart/road.h"
#include "rvart/roadside.h"
#include "rvart/ship.h"
#include "rvart/station.h"
#include "rvart/street.h"
#include "rvart/town.h"
#include "rvart/train.h"
#include "rvart/way.h"
#include <algorithm>
#include <cstdio>
#include <set>
#include <string>

using namespace rv::art;

namespace {

using Line = std::function<Frame(double)>;
using Height = std::function<double(double, double)>;

const V3 RED = Rgb(0xC23B2C), GREEN = Rgb(0x2F6B5E), BLUE = Rgb(0x2E5E93), GOLD = Rgb(0xE0A02E);
const Paint GRASS = Made(Surface::Plain, 0x86B044, .95), SOIL = Made(Surface::Plain, 0x9A6B43, .95), WATER = Made(Surface::Plain, 0x3E93A8, .12), DEEP = Made(Surface::Plain, 0x2F7587, .3), BALLAST = Made(Surface::Stone, 0xA2978A, .95),
	SLEEPER = Made(Surface::Wood, 0x6B4C36, .9), STEEL = Made(Surface::Metal, 0xB4B0AA, .35), ASPHALT = Made(Surface::Stone, 0x6A676C, .92), PAVING = Made(Surface::Stone, 0xCFC3AC, .9), KERB = Made(Surface::Stone, 0xE4DBC8, .9),
	SNOW = Made(Surface::Plain, 0xF2F5F8, .8), WHITE = Made(Surface::Plain, 0xFAF6EA, .7), GRAVEL = Made(Surface::Stone, 0xC9AE84, .95), CLAY = Made(Surface::Plain, 0xB5543A, .9);

/** What is drawn. Tracks and roads go along y, and the camera looks from +x and -y. */
struct Scene {
	std::vector<Placement> all;
	Shape body;
	double x0 = -10, x1 = 10, y0 = -10, y1 = 10;
	Height land = [](double, double) { return 0.0; };
	double water = -1e9;           ///< Its height.
	double turn = -50, tilt = 32;  ///< Where the camera is: degrees from x, and above the land.
	double base = 0;               ///< Thickness of the land. 0: as fits.
	std::function<Paint(V3 at, double steep)> cover; ///< Colour of the land, where it is not grass. Steep: metres up for each metre.
	bool snow = false;             ///< It lies on all that looks up.

	void Box(double a, double b, double c, double d) { this->x0 = a; this->x1 = b; this->y0 = c; this->y1 = d; }
	void Take(const std::vector<Placement> &more) { this->all.insert(this->all.end(), more.begin(), more.end()); }
	template <class L> void Keep(const L &look) { this->Take(look.still); if constexpr (requires { look.moving; }) for (const Mover &m : look.moving) { Placement p = m.part; p.frame = MovedAt(m, 3); this->all.push_back(p); } }
	void Join(const Shape &s) { this->body.triangles.insert(this->body.triangles.end(), s.triangles.begin(), s.triangles.end()); }
	void Flat(double a, double b, double c, double d, double z, const Paint &p) { this->body.Quad({a, c, z}, {b, c, z}, {b, d, z}, {a, d, z}, p); }
	void Tree(int piece, double x, double y, double size = 1) { Frame f; f.o = {x, y, this->land(x, y)}; this->all.push_back({piece, f.Turned(x * 3 + y), size, {1, 1, 1}, {1, 1, 1}}); }
};

Line Along(double x, double z) { return [=](double s) { Frame f; f.o = {x, s, z}; f.x = {0, 1, 0}; f.y = {-1, 0, 0}; return f; }; }
/** Away from the camera, for what stands behind a road at x. */
Frame Behind(double x, double y, double z) { Frame f; f.o = {x, y, z}; f.x = {-1, 0, 0}; f.y = {0, -1, 0}; return f; }

void Track(Scene &s, double x, double z, double from, double to, Way way = Way::Rails, bool wires = false, bool bank = true)
{
	const Line line = Along(x, z);
	for (double k = from; k < to - .01; k += 2) {
		const Frame a = line(k), b = line(std::min(to, k + 2));
		const double y[] = {-2.1 - (z - .1) * 1.4, -2.1, 2.1, 2.1 + (z - .1) * 1.4}, h[] = {-z, -.12, -.12, -z};
		for (int i = 0; i < 3; i++) if (bank || i == 1) s.body.Quad(a.At({0, y[i], h[i]}), b.At({0, y[i], h[i]}), b.At({0, y[i + 1], h[i + 1]}), a.At({0, y[i + 1], h[i + 1]}), BALLAST);
	}
	if (way == Way::Rails) {
		for (double q : {-.75, .75}) s.body.Beam(line(from).At({0, q, .07}), line(to).At({0, q, .07}), {1, 0, 0}, .11, .17, STEEL, .015);
		for (double k = from + .35; k < to; k += .7) s.body.Beam(line(k).At({0, -1.35, -.07}), line(k).At({0, 1.35, -.07}), {0, 1, 0}, .30, .14, SLEEPER, .015);
	} else {
		WayArt w; w.way = way; w.along = line; w.from = from; w.to = to;
		if (!bank) w.bed = [](double) { return WayBed::Bridge; };
		PaveWay(w, s.body); s.Take(DressWay(w));
	}
	if (wires) { WireArt w; w.along = line; w.from = from; w.to = to; w.side = 1; s.Take(BuildWires(w)); }
}
void Train(Scene &s, std::initializer_list<CarArt> cars, double x, double z, double head, Way way = Way::Rails, double sense = -1)
{
	auto on = [&](double at) { Frame f; f.o = {x, at, z}; f.x = {0, sense, 0}; f.y = {-sense, 0, 0}; return OnWay(way, f, 0); };
	for (const CarArt &c : cars) { const CarSize size = SizeOf(c.car); const double m = head - sense * size.length / 2; PoseCar(c, on(m + sense * size.pivot), on(m - sense * size.pivot), 1.3, s.all); head -= sense * size.length; }
}
struct RoadLook { double half = 4, side = 2.4, kerb = .14; bool paved = true; double middle = 0; };
void Road_(Scene &s, double x, const RoadLook &r = {}, double z = 0, std::vector<double> dashes = {0}, std::vector<double> lines = {}, double from = -1e9, double to = 1e9)
{
	from = std::max(from, s.y0); to = std::min(to, s.y1);
	s.Flat(x - r.half, x + r.half, from, to, z + .02, ASPHALT);
	for (double k : {-1.0, 1.0}) {
		const double a = x + k * r.half, b = x + k * (r.half + r.side);
		s.Flat(std::min(a, b), std::max(a, b), from, to, z + r.kerb + .02, r.paved ? PAVING : GRAVEL);
		if (r.paved) s.body.Beam({a, from, z + r.kerb / 2 + .02}, {a, to, z + r.kerb / 2 + .02}, {1, 0, 0}, .28, r.kerb + .04, KERB, .02);
	}
	for (double y : lines) s.Flat(x + y - .08, x + y + .08, from, to, z + .032, WHITE);
	for (double y : dashes) for (double k = from; k < to; k += 5) s.Flat(x + y - .1, x + y + .1, k, std::min(to, k + 2.6), z + .032, WHITE);
}
void Drive(Scene &s, Road road, V3 company, V3 front, V3 way, double doors = 0, Goods goods = Goods::People, double fill = 0)
{
	RoadArt v; v.road = road; v.company = company; v.doors = doors; v.goods = goods; v.fill = fill;
	std::vector<V3> holds; for (double h : HoldsOf(road)) holds.push_back(front - way * h);
	PoseRoad(v, holds, 3, s.all);
}
void TramWay(Scene &s, std::vector<V3> l, TramBed bed = TramBed::Setts, bool wire = true) { PaveTramRails(l, bed, s.body); if (wire) HangTramWire(l, s.all); }
std::vector<V3> Straight(V3 a, V3 b) { std::vector<V3> l; const int n = std::max(1, static_cast<int>(Len(b - a) / 2)); for (int i = 0; i <= n; i++) l.push_back(Mix(a, b, i / double(n))); return l; }
void Trams(Scene &s, double x)
{
	for (double k : {-2.0, 2.0}) TramWay(s, Straight({x + k, s.y0, .025}, {x + k, s.y1, .025}));
	TramPostArt t; t.along = Along(x, .02); t.from = s.y0 + 1; t.to = s.y1 - 1; s.Take(BuildTramPosts(t));
}

/** A private car. */
void Auto(Scene &s, uint8_t look, V3 front, V3 way) { V3 holds[3]; for (int i = 0; i < 3; i++) holds[i] = front - way * CAR_HOLDS[i]; PoseCar(look, 1965, holds, 1, s.all); }

/* ---- The scenes. ---- */

void Depot(Scene &s, Way way, bool wires)
{
	s.Box(-9, 9, -22, 27);
	DepotArt d; d.way = way; d.seed = 4; d.company = way == Way::Rails ? GREEN : way == Way::Beam ? RED : BLUE;
	Frame f; f.o = {0, 1, .5}; f.x = {0, -1, 0}; f.y = {1, 0, 0};
	s.Keep(BuildDepot(d, f)); PoseDoors(d, f, 0, 1, s.all);
	Track(s, 0, .5, -22, 24, way);
	if (wires) { WireArt w; w.along = Along(0, .5); w.from = -22; w.to = 1; w.side = 1; s.Take(BuildWires(w)); }
	const V3 c = d.company;
	if (way == Way::Rails) Train(s, {{wires ? Car::Coach : Car::Molehill, wires ? BLUE : RED}}, 0, .65, wires ? -7 : -8, way);
	else Train(s, {{way == Way::Beam ? Car::Heron : Car::Moonbeam, c}}, 0, .65, -13, way);
}

void Signal(Scene &s, SignalArt::Kind kind, SignalArt::Look look)
{
	/* Only its upper part, so that one sees what makes it different. */
	s.Box(1.4, 4.0, -1.3, 1.3); s.tilt = 18; s.turn = -66; s.base = .4;
	SignalArt a; a.kind = kind; a.look = look; a.clear = kind == SignalArt::Kind::Path || kind == SignalArt::Kind::OneWay ? 1 : 0;
	Frame f; f.o = {SIGNAL_BESIDE + .1, 0, look == SignalArt::Look::Lights ? -1.6 : kind == SignalArt::Kind::OneWay ? -1.7 : -2.6}; f.x = {0, -1, 0}; f.y = {1, 0, 0};
	std::vector<Placement> parts; PoseSignal(a, f, parts);
	for (const Placement &p : parts) if (p.piece >= 0) for (Triangle t : MakePiece(p.piece).triangles) {
		for (int k = 0; k < 3; k++) { const V3 q = t.p[k] * p.scale, n = t.n[k]; t.p[k] = p.frame.At({q.x * p.stretch.x, q.y * p.stretch.y, q.z * p.stretch.z}); t.n[k] = p.frame.Way(n); }
		if (std::max({t.p[0].z, t.p[1].z, t.p[2].z}) < 0) continue;
		for (V3 &q : t.p) q.z = std::max(q.z, -.05);
		if (t.paint.tinted) { t.paint.rgb = {t.paint.rgb.x * p.tint.x, t.paint.rgb.y * p.tint.y, t.paint.rgb.z * p.tint.z}; t.paint.tinted = false; }
		s.body.triangles.push_back(t);
	}
}

void Station(Scene &s, StationLook look)
{
	const double edge = EdgeDistance(1e9), top = .3 + .15 + PLATFORM_HEIGHT; // The track at x = 0, the platform behind it.
	const bool halt = look == StationLook::Halt; const double half = halt ? 11 : 17;
	s.Box(halt ? -12.5 : -17.5, 3.6, -half, half); s.turn = -36; s.tilt = 28;
	PlatformSite p; p.length = 2 * half - 2; p.width = 4; p.canopy = look == StationLook::Halt ? 0 : .5; p.seed = 5;
	p.along = [=](double q) { Frame f; f.o = {-edge - 2, q - half + 1, top}; return f; };
	s.Take(BuildPlatform(p)); s.Join(PlatformBody(p));
	StationArt a; a.look = look; a.seed = 3; a.frame = p.along(half - 1).Moved({-2 - 4.12, 0, -top}).Turned(Pi); a.floor = top - .12; a.accent = p.accent;
	s.Keep(BuildStation(a));
	s.body.Box({-edge - 9.2, halt ? -8.0 : -13.0, -.1}, {-edge - 4, halt ? 8.0 : 13.0, top}, PAVING, .03);
	Track(s, 0, .3, s.y0, s.y1);
	s.Tree(piece::BIRCH, halt ? -10 : -15, halt ? -8.5 : -15, .8);
}

void Stop(Scene &s, StopFor what)
{
	const bool tram = what == StopFor::Tram;
	s.Box(-9.5, 5.5, tram ? -12 : -10, tram ? 12 : 10); s.turn = -38;
	Road_(s, 0);
	if (tram) Trams(s, 0);
	StopArt a; a.what = what; a.company = tram ? RED : what == StopFor::Bus ? GREEN : GOLD; a.seed = 5; a.year = 1990; a.room = 3; a.length = tram ? 22 : 14;
	a.along = [](double q) { return Behind(-4, -q, .02); };
	s.Keep(BuildStop(a)); PoseWaiting(a, 8, s.all); Shape paint = PaintStop(a); for (Triangle &t : paint.triangles) for (V3 &p : t.p) p.z += .012; s.Join(paint);
	if (what == StopFor::Bus) Drive(s, Road::Dragonfly, GREEN, {2.2, 6, .03}, {0, 1, 0});
	if (what == StopFor::Truck) Drive(s, Road::Bison, GOLD, {2.2, 7, .03}, {0, 1, 0}, 0, Goods::Crates, .8);
	if (tram) Drive(s, Road::Linden, RED, {2, 9, .03}, {0, 1, 0});
}

void Bay(Scene &s, bool truck)
{
	s.Box(-10.5, 4.2, -17, 15); s.turn = -32;
	LayArt a; a.truck = truck; a.company = truck ? GOLD : GREEN; a.seed = 7; a.year = 1990;
	a.along = [](double q) { return Behind(-4, -q, .02); };
	s.Flat(-4, 4, s.y0, s.y1, .02, ASPHALT); s.Flat(4, 6.4, s.y0, s.y1, .16, PAVING); s.body.Beam({4, s.y0, .09}, {4, s.y1, .09}, {1, 0, 0}, .28, .18, KERB, .02);
	for (double k = s.y0; k < s.y1; k += 5) s.Flat(-.1, .1, k, k + 2.6, .032, WHITE);
	s.Keep(BuildLay(a)); PoseWaiting(StopOf(a), 8, s.all); s.Join(PaveLay(a));
	/* Vehicles drive the way y points, which is -y here. */
	const double at = LAY_LONG / 2 - LAY_STAND;
	Drive(s, truck ? Road::Bison : Road::Dragonfly, a.company, {-4 - LAY_DEEP / 2, at, .03}, {0, -1, 0}, 1, truck ? Goods::Crates : Goods::People, truck ? .8 : 0);
	Auto(s, 11, {-2, -9, .03}, {0, -1, 0}); Auto(s, 7, {2, 6, .03}, {0, 1, 0});
}

void Yard(Scene &s, bool truck, bool tram, bool hall)
{
	BayYardArt a; a.truck = truck; a.tram = tram; a.bays = 4; a.hall = hall; a.company = truck ? GOLD : tram ? RED : GREEN; a.seed = 3;
	const double length = BayYardLong(4, tram), deep = tram ? TRAM_YARD_DEEP : BAY_YARD_DEEP, first = tram ? 30 : 21, nose = tram ? 19 : 9.5;
	a.corner = Behind(-6.4, length / 2, .16);
	s.Box(tram ? -44 : -32, 4.5, a.corner.o.y - first - 27, a.corner.o.y - first + 13); s.turn = -36; s.tilt = 36; (void)deep;
	Road_(s, 0); if (tram) Trams(s, 0);
	s.Keep(BuildBayYard(a)); Shape ground = PaveBayYard(a); s.Join(ground);
	if (hall) { HallArt h; h.bays = 4; h.length = 20; h.depth = tram ? 28.5 : 19; h.company = a.company; h.frame.o = a.corner.At({nose + h.depth / 2, first + 7.5, 0}); h.frame.x = {1, 0, 0}; h.frame.y = {0, 1, 0}; s.Keep(BuildHall(h)); }
	if (tram) for (int i = 0; i < 4; i++) { const double u = first + 5 * i; TramWay(s, Straight(a.corner.At({1, u, .012}), a.corner.At({nose + 30, u, .012})), TramBed::None); }
	const Road buses[] = {Road::Dragonfly, Road::Swallowtail, Road::Firefly}, trams[] = {Road::Linden, Road::SilverBirch, Road::Linden}, trucks[] = {Road::Bison, Road::Mammoth, Road::Bison};
	for (int i = 0; i < 3; i++) Drive(s, truck ? trucks[i] : tram ? trams[i] : buses[i], i == 1 ? BLUE : a.company, a.corner.At({nose, first + 5.0 * (i + (i > 1)), .02}), a.corner.x * -1, 1, truck ? Goods::Crates : Goods::People, truck ? .8 : 0);
}

void Bridge(Scene &s, BridgeArt::Style style)
{
	using Style = BridgeArt::Style;
	const bool large = style == Style::SteelArch || style == Style::Hanging || style == Style::Cables || style == Style::Tube;
	const double half = large ? 44 : 24, up = large ? 12 : 8, bank = large ? 9 : 6;
	const bool road = style == Style::Cables || style == Style::Hanging || style == Style::Concrete;
	s.Box(road ? -9.5 : -6.5, road ? 9.5 : 6.5, -half - bank, half + bank); s.turn = -32; s.tilt = 20; s.base = 2.5;
	s.land = [=](double, double y) { const double t = std::clamp((std::abs(y) - half + 11) / 11, 0.0, 1.0); return -up - 3 + (up + 3) * t * t * (3 - 2 * t); };
	s.water = -up;
	const Line line = Along(0, .3);
	BridgeArt b; b.road = road; b.style = style; b.along = line; b.from = -half; b.to = half; b.ground = s.land;
	s.Take(BuildBridge(b).still);
	if (road) { Road_(s, 0, {}, .3); }
	else { Track(s, 0, .3, s.y0, -half); Track(s, 0, .3, half, s.y1); Track(s, 0, .3, -half, half, Way::Rails, false, false); }
	if (road) { Drive(s, Road::Swallowtail, RED, {2, 8, .33}, {0, 1, 0}); Auto(s, 11, {-2, -16, .33}, {0, -1, 0}); Auto(s, 7, {2, 20, .33}, {0, 1, 0}); }
	else Train(s, {{Car::Kestrel, RED}, {Car::Coach, RED}}, 0, .45, -12);
}

void OpeningBridge(Scene &s)
{
	s.Box(-14, 14, -36, 36); s.turn = -28; s.tilt = 24; s.base = 2.5;
	s.land = [](double, double y) { const double t = std::clamp((std::abs(y) - 23) / 6, 0.0, 1.0); return -8 + 8 * t * t * (3 - 2 * t); };
	s.water = -5;
	LeafArt a; a.road = true; a.half = 13; a.style = BridgeArt::Style::Stone; a.along = Along(0, .3); a.water = -5; a.ground = s.land;
	BridgeArt b; b.road = true; b.style = a.style; b.along = a.along; b.from = -29; b.to = 29; b.ground = s.land; b.half = a.Side(); b.gaps = {{0, 13}};
	s.Take(BuildBridge(b).still); s.Keep(BuildLeaf(a)); PoseLeaf(a, .8, 1, .2, s.all);
	Road_(s, 0, {}, .3, {0}, {}, -1e9, -13); Road_(s, 0, {}, .3, {0}, {}, 13, 1e9);
	BoatArt ship; ship.boat = Boat::Otter; ship.company = RED; ship.look = Goods::Logs;
	Frame f; f.o = {8, 0, -5}; PoseBoat(ship, f, s.all);
}

/** An airport with less room between its parts than in the game, so that one sees what is there. */
void Airfield(Scene &s, int look)
{
	s.turn = -140; s.tilt = 36;
	AirportArt a; a.seed = look + 3; a.company = look == 1 ? GREEN : look == 2 ? BLUE : RED; a.field = static_cast<Field>(look);
	const int size = std::min(look, 2), many = look == 0 ? 2 : look == 1 ? 3 : look == 2 ? 4 : 6, runs = look == 3 ? 2 : 1;
	const StandSize z = SizeOfStand(size); const HangarSize h = SizeOfHangar(size);
	const double wall = STAND_STOP, half = many * z.wide / 2, wide = look == 0 ? 24 : look == 1 ? 28 : look == 2 ? 36 : 40, taxi = look <= 1 ? 12 : 18;
	for (int i = 0; i < many; i++) a.stands.push_back({{0, (i + .5) * z.wide - half, 0}, 0, size});
	const double lane = wall - z.deep - taxi / 2 - 4, run = lane - taxi / 2 - wide / 2 - (look == 0 ? 6 : 16), hy = half + h.wide / 2 + 8, end = hy + h.wide / 2 + 6, begin = -half - (look == 0 ? 14 : 34);
	a.hangars = {{{wall - 6, hy, 0}, Pi, size}};
	if (look == 0) { a.terminals = {{{wall, 0, 0}, Pi, 12}}; a.socks = {{{wall - 4, begin + 8, 0}, 0, 0}}; }
	else {
		a.terminals = {{{wall, 0, 0}, Pi, 2 * half}}; a.towers = {{{wall + 8, begin + 15, 0}, Pi, 0}};
		a.ramps = {{{(wall - 6 + lane) / 2, hy, 0}, 0, h.wide * .8, wall - 6 - lane + 4}, {{lane + taxi / 2 + 3, 0, 0}, 0, 2 * half, 8}};
		a.taxiways = {{{{lane, begin - 30, 0}, {lane, end + 30, 0}}, taxi}, {{{lane, begin + 12, 0}, {run, begin + 12, 0}}, taxi}};
	}
	for (int i = 0; i < runs; i++) a.runways.push_back({{{run - i * (wide + 14), begin - 60, 0}, {run - i * (wide + 14), end + 60, 0}}, wide});
	s.Join(PaveAirport(a)); for (Triangle &t : s.body.triangles) for (V3 &p : t.p) p.z += .05;
	s.Keep(BuildAirport(a)); PoseHangar(a.hangars[0], .9, a.company, s.all);
	const Plane parked[4][3] = {{Plane::Dandelion, Plane::Dandelion, Plane::Dandelion}, {Plane::Curlew, Plane::Goldfinch, Plane::Curlew}, {Plane::Swan, Plane::Goldfinch, Plane::Swan}, {Plane::Swan, Plane::Wren, Plane::Swan}};
	const V3 livery[] = {RED, BLUE, GOLD, GREEN};
	/* Aircraft are larger than they should be, or one would not see them. */
	auto Big = [&](const PlaneArt &p, const Frame &f) { const double k = look == 0 ? 1.5 : 1.35; std::vector<Placement> parts; PosePlane(p, f, parts); for (Placement &q : parts) { q.frame.o = f.o + (q.frame.o - f.o) * k; q.scale *= k; } s.Take(parts); };
	for (int i = 0; i < many; i++) { PlaneArt p; p.plane = parked[look][i % 3]; p.company = livery[(i + look) % 4]; p.turns = i; Frame f; f.o = a.stands[i].at; Big(p, f.Moved({-SizeOf(p.plane).length / 2, 0, .05})); }
	for (int i = 0; i < runs; i++) { PlaneArt p; p.plane = parked[look][1]; p.company = livery[(look + 1 + i) % 4]; Frame f; f.o = {run - i * (wide + 14), i ? half * .6 : -half * .4, .05}; Big(p, f.Turned(Pi / 2)); }
	s.Box(run - (runs - 1) * (wide + 14) - wide / 2 - 5, wall + TERMINAL_DEEP + 4, begin, end);
}

/* ---- Pages of the help. ---- */

/** Plain rails along any line. */
void Bent(Scene &s, const Line &line, double from, double to)
{
	for (double k = from; k < to - .01; k += 1) {
		const Frame a = line(k), b = line(std::min(to, k + 1));
		s.body.Quad(a.At({0, -2.1, -.12}), b.At({0, -2.1, -.12}), b.At({0, 2.1, -.12}), a.At({0, 2.1, -.12}), BALLAST);
		for (double side : {-1.0, 1.0}) { const V3 p = a.At({0, side * 2.1, -.12}), q = b.At({0, side * 2.1, -.12}), u = a.At({0, side * 2.5, -.3}), v = b.At({0, side * 2.5, -.3}); if (side > 0) s.body.Quad(p, q, v, u, BALLAST); else s.body.Quad(u, v, q, p, BALLAST); }
		for (double q : {-.75, .75}) s.body.Beam(a.At({0, q, .07}), b.At({0, q, .07}), a.y, .11, .17, STEEL, .015);
	}
	for (double k = from + .35; k < to; k += .7) { const Frame a = line(k); s.body.Beam(a.At({0, -1.35, -.07}), a.At({0, 1.35, -.07}), a.x, .30, .14, SLEEPER, .015); }
}
/** From one place to another, high above what is between. */
void Arrow(Scene &s, V3 a, V3 b, double high, const Paint &paint)
{
	std::vector<V3> way;
	for (int i = 0; i <= 24; i++) { const double t = i / 24.0 * .9; V3 p = Mix(a, b, t); p.z += high * 4 * t * (1 - t); way.push_back(p); }
	s.body.Tube(way, .55, .55, 12, paint);
	const V3 d = Norm(way[24] - way[23]);
	s.body.Bar(way[24], way[24] + d * 3.4, 1.5, .02, 16, paint);
}
void Help(Choice what, Scene &s)
{
	using C = Choice;
	const Paint CREAM = Made(Surface::Plain, 0xFBF3DF, .6), INK = Made(Surface::Plain, 0x4A3B32, .7), AMBER = Made(Surface::Plain, 0xE0A02E, .5), BRICK = Made(Surface::Plain, 0xC4573A, .5);
	if (what == C::HelpSignals) {
		/* A loop where two trains pass. */
		s.Box(-5.5, 11, -28, 28); s.turn = -38; s.tilt = 32;
		const auto loop = [](double y) { const double t = std::clamp((27 - std::abs(y)) / 13, 0.0, 1.0); return 5.2 * t * t * (3 - 2 * t); };
		const Line side = [=](double y) { Frame f; f.x = Norm(V3{loop(y + .1) - loop(y - .1), .2, 0}); f.y = {-f.x.y, f.x.x, 0}; f.o = {loop(y), y, .285}; return f; }; // A little lower, so that the two do not lie in one plane.
		Bent(s, Along(0, .3), s.y0, s.y1); Bent(s, side, -27, 27);
		Train(s, {{Car::Kestrel, RED}, {Car::Coach, RED}}, 0, .45, -14);
		Train(s, {{Car::Kestrel, BLUE}, {Car::Coach, BLUE}}, 5.2, .45, 14, Way::Rails, 1);
		for (int k = 0; k < 2; k++) { SignalArt a; a.look = SignalArt::Look::Arms; a.clear = k ? 0 : 1; Frame f; f.o = k ? V3{8.4, 17.5, 0} : V3{-3.2, -17.5, 0}; f.x = {0, k ? 1.0 : -1.0, 0}; f.y = {k ? -1.0 : 1.0, 0, 0}; PoseSignal(a, f, s.all); }
		s.Tree(piece::BIRCH, 8.4, -21, .8); s.Tree(piece::OAK, 8.4, 24, .7); s.Tree(piece::HAZEL, -4, 22, .8);
	} else if (what == C::HelpOrders) {
		s.Box(-10, 5.8, -24, 24); s.turn = -34; s.tilt = 26;
		Road_(s, 0);
		for (double at : {-15.0, 15.0}) { StopArt a; a.what = StopFor::Bus; a.company = GREEN; a.seed = at > 0 ? 5 : 9; a.year = 1990; a.room = 2; a.length = 12; a.along = [at](double q) { return Behind(-4, at - q, .02); }; s.Keep(BuildStop(a)); PoseWaiting(a, 4, s.all); Shape paint = PaintStop(a); for (Triangle &t : paint.triangles) for (V3 &p : t.p) p.z += .012; s.Join(paint); }
		Drive(s, Road::Dragonfly, GREEN, {2.2, 5, .03}, {0, 1, 0});
		Arrow(s, {-3, -15, 4.5}, {-3, 15, 4.5}, 8, AMBER); Arrow(s, {3.5, 15, 3}, {3.5, -15, 3}, 6, BRICK);
	} else if (what == C::HelpIndustry) {
		s.all = SampleWorks(0, 3, true); s.Box(-33, 46, -32, 30); s.turn = -38; s.tilt = 32;
		Track(s, 40, .3, s.y0, s.y1);
		Train(s, {{Car::Kestrel, RED}, {Car::Coal, RED, Rgb(0x2A2B2E), 1}, {Car::Coal, RED, Rgb(0x2A2B2E), 1}, {Car::Coal, RED, Rgb(0x2A2B2E), 1}}, 40, .45, -28);
	} else if (what == C::HelpTown) {
		s.Box(-19, 19, -25, 25); s.turn = -40; s.tilt = 36;
		Road_(s, 0);
		Random r(12);
		for (int k = 0; k < 2; k++) { double y = s.y0 + 1.5; for (int i = 0; i < 4; i++) {
			Site site; site.body = static_cast<Body>((i + k * 2) % HOUSES); site.seed = r.Bits();
			const V3 low = PlanOf(site.body).Low(), high = PlanOf(site.body).High(); const double wide = high.y - low.y;
			if (y + wide > s.y1 - 1) break;
			site.front = site.body == Body::Shop ? 0 : 1.6;
			site.frame.o = {(k ? 1 : -1) * (6.5 + site.front + high.x), y + wide / 2, .14}; if (k) site.frame = site.frame.Turned(Pi);
			s.Take(BuildHouse(site)); y += wide + 2.4;
		} }
		Drive(s, Road::Dragonfly, GREEN, {2.2, 4, .03}, {0, 1, 0}); Auto(s, 7, {-2, -12, .03}, {0, -1, 0});
		for (double y : {-17.0, 0.0, 17.0}) s.Tree(piece::BIRCH, 5.6, y, .45);
	} else if (what == C::HelpTime) {
		s.Box(-9, 9, -9, 9); s.turn = -58; s.tilt = 14;
		const V3 d = Norm(V3{std::cos(-58 * Pi / 180), std::sin(-58 * Pi / 180), 0}), side{-d.y, d.x, 0}, c{0, 0, 7.2};
		auto at = [&](double x, double z, double out) { return c + side * x + V3{0, 0, z} + d * out; };
		s.body.Bar(at(0, 0, -1.3), at(0, 0, 1.0), 5.9, 5.9, 48, BRICK); s.body.Bar(at(0, 0, .9), at(0, 0, 1.15), 5.1, 5.1, 48, CREAM);
		for (int i = 0; i < 12; i++) { const double a = i * Pi / 6, in = i % 3 ? 4.3 : 3.8; s.body.Beam(at(std::sin(a) * in, std::cos(a) * in, 1.2), at(std::sin(a) * 4.75, std::cos(a) * 4.75, 1.2), d, .16, i % 3 ? .28 : .5, INK, .02); }
		s.body.Beam(at(0, 0, 1.35), at(-2.3, 1.5, 1.35), d, .16, .6, INK, .05); s.body.Beam(at(0, 0, 1.5), at(1.9, 3.5, 1.5), d, .16, .42, INK, .05); s.body.Bar(at(0, 0, 1.1), at(0, 0, 1.75), .5, .5, 20, AMBER);
		for (double k : {-1.0, 1.0}) { s.body.Bar(at(k * 3.4, -4.6, -.2), at(k * 4.9, -7.2, -.2), .5, .4, 14, INK); const V3 bell = at(k * 3.5, 6.2, -.2); s.body.Blob(bell, {1.9, 1.9, 1.5}, 24, AMBER); }
		s.body.Bar(at(0, 5.6, -.2), at(0, 7.9, -.2), .25, .25, 12, INK); s.body.Blob(at(0, 8.1, -.2), {.7, .7, .7}, 16, INK);
		s.Tree(piece::FLOWERS, 6.5, -5.5, 1.6); s.Tree(piece::HAZEL, -6.5, 5.5, .8); s.Tree(piece::FLOWERS, 5.5, 5.5, 1.5);
	} else if (what == C::HelpTogether) {
		s.Box(-15, 21, -31, 31); s.turn = -36; s.tilt = 32;
		for (int k = 0; k < 2; k++) { HeadArt h; h.size = k ? 1 : 1; h.seed = 2 + k * 3; h.colours[0] = k ? BLUE : RED; h.colours[1] = k ? GOLD : Rgb(0xF2E3C2); h.frame.o = {0, k ? 15.5 : -15.5, .1}; s.Keep(BuildHead(h)); }
		s.Flat(14, 20, s.y0, s.y1, .03, PAVING);
		std::vector<Crew> all; for (int k = 0; k < 2; k++) for (int i = 0; i < 2; i++) { Frame f; f.o = {16.5 + i * 1.4, k ? 1.7 + i : -1.7 - i, .03}; f.y = {k ? 1.0 : -1.0, 0, 0}; f.x = {0, k ? -1.0 : 1.0, 0}; all.push_back({f, i ? Doing::Cheer : Doing::Wave}); }
		PoseCrew(all, false, 5, {}, s.all);
	} else if (what == C::HelpKeys) {
		s.Box(-8, 8, -11, 11); s.turn = -30; s.tilt = 44;
		s.body.Box({-7.6, -10.6, 0}, {7.6, 10.6, .35}, Made(Surface::Wood, 0xB98A5A, .7), .15);
		/* Four keys with arrows, and a mouse. */
		auto key = [&](double x, double y, double turn, const Paint &p) {
			s.body.Box({x - 1.75, y - 1.75, .35}, {x + 1.75, y + 1.75, .9}, INK, .2); s.body.Box({x - 1.6, y - 1.6, .8}, {x + 1.6, y + 1.6, 1.8}, p, .32);
			Frame f; f.o = {x, y, 1.83}; f = f.Turned(turn);
			s.body.Tri(f.At({1.0, 0, 0}), f.At({-.1, .85, 0}), f.At({-.1, -.85, 0}), INK); s.body.Quad(f.At({-.95, -.3, 0}), f.At({-.05, -.3, 0}), f.At({-.05, .3, 0}), f.At({-.95, .3, 0}), INK);
		};
		key(-.6, -5, Pi, CREAM); key(3.3, -5, 0, CREAM); key(3.3, -8.9 + .1, -Pi / 2, CREAM); key(3.3, -1.2, Pi / 2, AMBER);
		s.body.Blob({1.2, 5.6, .5}, {4.0, 2.5, 2.0}, 40, CREAM);
		const std::vector<V3> cable{{-2.6, 5.6, .9}, {-4.2, 5.4, .7}, {-5.6, 6.4, .6}, {-7.0, 6.0, .6}, {-8, 6.3, .55}};
		s.body.Tube(cable, .18, .18, 10, INK);
		s.body.Bar({-1.3, 5.25, 2.05}, {-1.3, 5.95, 2.05}, .62, .62, 20, BRICK);
		s.body.Tube(std::vector<V3>{{-2.5, 5.6, 1.4}, {-1.9, 5.6, 1.85}, {-.6, 5.6, 2.33}, {.5, 5.6, 2.48}}, .07, .07, 8, INK);
		s.body.Tube(std::vector<V3>{{.5, 3.5, 1.65}, {.5, 4.5, 2.3}, {.5, 5.6, 2.49}, {.5, 6.7, 2.3}, {.5, 7.7, 1.65}}, .07, .07, 8, INK);
	}
}

/* ---- Scenarios. ---- */

/** All of it somewhere else, turned around its own middle. */
void Set(Scene &s, const std::vector<Placement> &all, V3 at, double turn = 0, double size = 1)
{
	Frame f; f.o = at; f = f.Turned(turn);
	for (Placement p : all) { const Frame g = p.frame; p.frame.o = f.At(g.o * size); p.frame.x = f.Way(g.x); p.frame.y = f.Way(g.y); p.frame.z = f.Way(g.z); p.scale *= size; s.all.push_back(p); }
}
/** A building of a town, with its front to x before it is turned. */
void House(Scene &s, Town kind, double x, double y, double turn, double width, double depth, int floors, uint64_t seed, Clime clime = Clime::Mild, double z = 0)
{
	TownArt a; a.kind = kind; a.seed = seed; a.width = width; a.depth = depth; a.floors = floors; a.front = 1; a.clime = clime; a.dressed = true; a.year = 1925;
	a.frame.o = {x, y, z + .05}; a.frame = a.frame.Turned(turn);
	s.Keep(BuildTown(a));
}
void Tale(Choice what, Scene &s)
{
	using C = Choice;
	const auto ease = [](double t) { t = std::clamp(t, 0.0, 1.0); return t * t * (3 - 2 * t); };
	if (what == C::TaleRiver) {
		/* A farm, a mill, and the river around both. */
		s.Box(-46, 42, -42, 46); s.turn = -42; s.tilt = 34; s.base = 4;
		s.water = -1; s.land = [=](double x, double y) { const double off = std::abs(x - 27 + 15 * std::cos((y - 2) / 26)) - 9; return -3 + 3 * ease(off / 4 + .5); };
		Set(s, SampleWorks(2, 3, true), {-24, -18, 0}, 0, .9); Set(s, SampleWorks(3, 3, true), {-21, 27, 0}, 0, .9);
		BoatArt b; b.boat = Boat::Otter; b.company = RED; b.look = Goods::Logs; Frame f; f.o = {12.5, 4, -1}; f.x = {0, 1, 0}; f.y = {-1, 0, 0}; PoseBoat(b, f, s.all);
		for (V3 p : {V3{38, -30, 0}, {37, -8, 1}, {38, 8, 0}, {36, 26, 1}, {37, 38, 0}, {-42, 4, 0}, {-36, 6, 1}}) s.Tree(p.z > 0 ? piece::BIRCH : piece::OAK, p.x, p.y, .8);
		s.Tree(piece::WILLOW, 7, -35, .8);
	} else if (what == C::TaleIslands) {
		s.Box(-43, 43, -43, 43); s.turn = -45; s.tilt = 36; s.base = 5; s.water = 0;
		const V3 isles[] = {{-20, -20, 22}, {21, 20, 20}, {-22, 24, 17}};
		s.land = [=](double x, double y) { double h = -4; for (const V3 &i : isles) h = std::max(h, -4 + 6 * ease((i.z - std::hypot(x - i.x, y - i.y)) / 7)); return h; };
		const Paint sand = Made(Surface::Plain, 0xE3CD95, .95); s.cover = [=](V3 p, double) { return p.z < 1.1 ? sand : GRASS; };
		uint64_t seed = 3;
		for (const V3 &i : isles) {
			House(s, i.z > 20 ? Town::Church : Town::Inn, i.x - 5, i.y + 4, -Pi / 4, i.z > 20 ? 10 : 11, i.z > 20 ? 17 : 9, 2, seed++, Clime::Mild, 2);
			House(s, Town::GableHouse, i.x + 6, i.y + 5, -Pi / 4, 8, 7, 2, seed++, Clime::Mild, 2); House(s, Town::Cottage, i.x + 1, i.y - 7, -Pi / 4, 8, 7, 1, seed++, Clime::Mild, 2);
			s.Tree(piece::PINE, i.x - 12, i.y - 3, .7); s.Tree(piece::BIRCH, i.x - 2, i.y + 11, .7);
			/* A landing of planks. */
			const V3 d{.7071, -.7071, 0}; const V3 a = V3{i.x, i.y, .9} + d * (i.z - 6), b = a + d * 11;
			s.body.Beam(a, b, {0, 0, 1}, .3, 3, SLEEPER, .05); for (double t : {.5, .95}) for (double k : {-1.2, 1.2}) { const V3 p = Mix(a, b, t) + V3{.7071, .7071, 0} * k; s.body.Bar({p.x, p.y, -2}, {p.x, p.y, 2}, .3, .3, 10, SLEEPER); }
		}
		const auto boat = [&](Boat kind, V3 company, V3 at, double turn) { BoatArt b; b.boat = kind; b.company = company; std::vector<Placement> parts; Frame f; PoseBoat(b, f, parts); Set(s, parts, at, turn, 1.15); };
		boat(Boat::Duckling, RED, {22, -19, 0}, Pi * .3); boat(Boat::Duckling, BLUE, {-1, 2, 0}, Pi * .75);
	} else if (what == C::TaleWinter) {
		s.Box(-26, 24, -30, 30); s.turn = -40; s.tilt = 34; s.snow = true; s.cover = [](V3, double) { return SNOW; };
		s.Flat(-3.6, 3.6, s.y0, s.y1, .03, Made(Surface::Plain, 0xC9CED6, .9)); for (double x : {-2.4, -1.2, 1.2, 2.4}) s.Flat(x - .25, x + .25, s.y0, s.y1, .05, Made(Surface::Plain, 0x9DA3AD, .8)); // Where wheels drive.
		House(s, Town::Church, -14, 19, 0, 11, 17, 2, 5, Clime::Cold); House(s, Town::Merchant, -10.5, 2, 0, 10, 9, 3, 6, Clime::Cold); House(s, Town::GableHouse, -10, -10, 0, 9, 8, 2, 7, Clime::Cold); House(s, Town::Cottage, -10, -22, 0, 10, 8, 1, 8, Clime::Cold);
		House(s, Town::GableHouse, 11, 22, Pi, 10, 8, 2, 9, Clime::Cold); House(s, Town::Cottage, 11, 9, Pi, 9, 7, 1, 10, Clime::Cold);
		for (double y : {-19.0, 0.0}) Drive(s, Road::Donkey, RED, {1.8, y, .06}, {0, 1, 0}, 0, Goods::Heap, 1);
		for (V3 p : {V3{-22, -25, 1}, {-22, -8, .9}, {-22, 6, 1.1}, {13, -25, .7}, {18, -14, .9}, {20, 1, 1}, {20, 27, 1}}) s.Tree(piece::SPRUCE, p.x, p.y, p.z * .8);
	} else if (what == C::TalePass) {
		/* A wall of mountains with one low place, and a train that climbs to it. */
		s.Box(-48, 48, -50, 46); s.turn = -62; s.tilt = 27; s.base = 5;
		const auto up = [=](double y) { return .5 + 13 * ease((y + 46) / 66); };
		const Line line = [=](double y) { Frame f; f.o = {0, y, up(y)}; f.x = Norm(V3{0, .2, up(y + .1) - up(y - .1)}); f.y = {-1, 0, 0}; f.z = Cross(f.x, f.y); return f; };
		s.land = [=](double x, double y) {
			const double wall = std::exp(-std::pow((y - 22) / 20, 2)), side = ease((std::abs(x) - 4) / 26), rough = 2.2 * std::sin(x * .31 + y * .2) * std::sin(y * .27 - x * .11) + 1.3 * std::sin(x * .7) * std::sin(y * .6);
			const double peaks = (34 + 9 * std::sin(x * .13 + 1)) * (1 - .8 * ease((x - 22) / 24)) + rough * 1.6, near = ease((std::abs(x) - 3) / 7), free = up(y) - .3;
			return free * (1 - near) + near * std::max(0.0, peaks * wall * side + (1 - side) * free * .6 + rough * wall);
		};
		const Paint rock = Made(Surface::Plain, 0x9A958C, .95), bare = Made(Surface::Plain, 0x8C9A5A, .95); s.cover = [=](V3 p, double steep) { return p.z > 27 ? SNOW : steep > .95 || p.z > 20 ? rock : p.z > 12 ? bare : GRASS; };
		Bent(s, line, s.y0, s.y1);
		double head = 6; const auto on = [&](double at) { Frame f = line(at); f.o = f.At({0, 0, .15}); return f; };
		for (const CarArt &c : {CarArt{Car::Badger, RED}, CarArt{Car::Coal, RED, Rgb(0x8C4A32), 1}, CarArt{Car::Coal, RED, Rgb(0x8C4A32), 1}, CarArt{Car::Coal, RED, Rgb(0x8C4A32), 1}}) { const CarSize z = SizeOf(c.car); const double m = head - z.length / 2; PoseCar(c, on(m + z.pivot), on(m - z.pivot), 1.3, s.all); head -= z.length; }
		std::vector<Placement> mine = SampleWorks(4, 3, true); Set(s, mine, {-28, -30, 0}, 0, .62);
		for (V3 p : {V3{14, -44, 1}, {22, -38, .8}, {33, -42, 1}, {16, -26, .9}, {28, -24, 1}, {40, -30, .8}, {38, -15, .9}, {-12, -12, .9}, {-44, -12, 1}, {-30, -9, .8}, {18, -12, .8}}) s.Tree(piece::SPRUCE, p.x, p.y, p.z * .75);
	} else {
		const Paint sand = Made(Surface::Plain, 0xE2C48A, .95), green = Made(Surface::Plain, 0x7FA046, .95);
		s.Box(-32, 28, -32, 32); s.turn = -42; s.tilt = 34; s.base = 3; s.cover = [=](V3, double) { return sand; };
		s.Flat(-3.4, 3.4, s.y0, s.y1, .03, Made(Surface::Plain, 0xC9A76C, .95));
		Set(s, SampleWorks(24, 3, true, 0, Clime::Hot), {-16, 20, 0}, 0, .85);
		const auto garden = [&](double x0, double x1, double y0, double y1) {
			s.Flat(x0, x1, y0, y1, .06, green); for (double x : {x0, x1}) s.body.Beam({x, y0, .3}, {x, y1, .3}, {1, 0, 0}, .35, .6, CLAY, .05); s.body.Beam({x0, y0, .3}, {x1, y0, .3}, {0, 1, 0}, .35, .6, CLAY, .05); s.body.Beam({x0, y1, .3}, {x1, y1, .3}, {0, 1, 0}, .35, .6, CLAY, .05);
			for (double x = x0 + 1; x < x1 - .5; x += 1.9) for (double y = y0 + 1; y < y1 - .5; y += 1.9) { s.body.Blob({x, y, .6}, {.75, .75, .7}, 12, Made(Surface::Plain, 0x4F7A35, .9)); for (int k = 0; k < 4; k++) s.body.Blob({x + .45 * std::cos(k * 1.7 + x), y + .45 * std::sin(k * 1.7 + x), 1.1 + .12 * (k % 2)}, {.42, .42, .36}, 8, k % 3 ? Made(Surface::Plain, 0xD23B4E, .6) : Made(Surface::Plain, 0xF2A0A8, .6)); }
		};
		House(s, Town::GableHouse, -11, -24, 0, 10, 9, 2, 3, Clime::Hot); House(s, Town::Cottage, -11, -2, 0, 10, 9, 1, 4, Clime::Hot); House(s, Town::Merchant, 11, 20, Pi, 11, 9, 2, 5, Clime::Hot); House(s, Town::Cottage, 19, 3, Pi, 10, 9, 1, 6, Clime::Hot);
		garden(-16, -6, -17, -8.5); garden(5.5, 13, -3, 8); garden(5.5, 15, -20, -11);
		Drive(s, Road::Bison, BLUE, {1.8, -2, .05}, {0, 1, 0}, 0, Goods::Tank, 1);
		for (V3 p : {V3{-26, -26, 1}, {-25, -5, .8}, {22, 28, .9}, {20, -24, 1}, {5.5, 12, .8}, {-5.5, 9, .8}}) s.Tree(piece::PALM, p.x, p.y, p.z); for (V3 p : {V3{-28, 8, 0}, {24, -8, 0}, {-22, -15, 0}}) s.Tree(piece::CACTUS, p.x, p.y, .9);
	}
}

void Make(Choice what, Scene &s)
{
	using C = Choice;
	auto is = [&](C from, C to) { return what >= from && what <= to; };
	const int i = static_cast<int>(what);
	if (is(C::TrackPlain, C::TrackMaglev)) {
		s.Box(-5, 5, -11, 11); s.tilt = 28;
		const Way way = what == C::TrackMonorail ? Way::Beam : what == C::TrackMaglev ? Way::Glide : Way::Rails;
		Track(s, 0, .5, s.y0, s.y1, way, what == C::TrackElectric);
	} else if (is(C::DepotTrain, C::DepotMaglev)) Depot(s, what == C::DepotMonorail ? Way::Beam : what == C::DepotMaglev ? Way::Glide : Way::Rails, what == C::DepotElectric);
	else if (is(C::StationHalt, C::StationGlass)) Station(s, static_cast<StationLook>(i - static_cast<int>(C::StationHalt)));
	else if (what == C::PlatformBeside || what == C::StationEntrance) {
		const double edge = EdgeDistance(1e9), top = .3 + .15 + PLATFORM_HEIGHT; const bool door = what == C::StationEntrance;
		s.Box(door ? -13 : -8, door ? 13 : 5, -17, 17); if (door) s.tilt = 28;
		PlatformSite p; p.length = 30; p.width = 4; p.canopy = door ? .3 : .55; p.seed = 6; if (door) { p.width = 7; p.left = p.right = true; }
		const double x = door ? -5.5 : -edge - 2; p.along = [=](double q) { Frame f; f.o = {x, q - 15, top}; return f; };
		if (door) AddDoorStairs(p, 8);
		s.Take(BuildPlatform(p)); s.Join(PlatformBody(p));
		if (door) { s.Keep(BuildDoor(p, 8, -(3.5 + 2 * edge + 2), [](double, double) { return .0; })); Track(s, x - 3.5 - edge, .3, s.y0, s.y1); Track(s, x + 3.5 + edge, .3, s.y0, s.y1); }
		else Track(s, 0, .3, s.y0, s.y1);
	} else if (what == C::WaypointRail || what == C::WaypointRoad) {
		const bool rails = what == C::WaypointRail;
		s.Box(rails ? -2.6 : -5, rails ? 6.6 : 5, rails ? -4.5 : -4, rails ? 4.5 : 4); s.turn = -62; s.tilt = 22;
		Frame f; f.x = {0, -1, 0}; f.y = {1, 0, 0};
		if (rails) { Track(s, 0, .3, s.y0, s.y1); f.o = {0, 0, .45}; } else { Road_(s, -4.6, {4, .9, .02, false}, 0, {0}, {-3.6, 3.6}); f.o = {-.6, 0, .02}; }
		s.Take(BuildWaypoint(f, rails, RED));
	} else if (is(C::ArmsPath, C::LampsCombined)) { const int k = i - static_cast<int>(C::ArmsPath); Signal(s, static_cast<SignalArt::Kind>(k % 6), k < 6 ? SignalArt::Look::Arms : SignalArt::Look::Lights); }
	else if (what == C::RoadLane) {
		s.Box(-7.2, 7.2, -8.5, 8.5); s.tilt = 34;
		s.Flat(-4, 4, s.y0, s.y1, .02, Made(Surface::Stone, 0x9C8158, .95));
		Random r(31);
		for (double y = s.y0; y < s.y1 - .2; y += .62) for (int k = -6; k < 6; k++) { const double x = (k + .5) * .64 + (k < 0 ? -.16 : .16) + r.Around(.05), at = y + .31 + r.Around(.07); s.body.Box({x - .28, at - .27, .02}, {x + .28, at + .27, .05}, Made(Surface::Stone, 0xD8BC8C, .9).Times(r.In(.86, 1.14)), .03); }
		for (double y = s.y0; y < s.y1 - .2; y += .5) for (double k : {-.13, .13}) s.body.Box({k - .11, y + .03, .0}, {k + .11, y + .47, .035}, Made(Surface::Stone, 0xA78A60, .9).Times(r.In(.9, 1.1)), .01);
		Frame f; f.x = {0, 1, 0}; f.y = {-1, 0, 0};
		const auto put = [&](int piece, V3 at, double scale = 1, V3 tint = {1, 1, 1}) { s.Take(std::vector<Placement>{{piece, [&] { Frame g = f; g.o = at; return g; }(), scale, tint}}); };
		put(piece::LANE_ARCH, {0, 4.6, 0}, 1, Rgb(0xE9CFA2)); put(piece::LANE_CLOTH, {0, .6, 0}, 1, Rgb(0xC4623A)); put(piece::LANE_CLOTH, {0, -3.1, 0}, 1, Rgb(0xC4623A));
		s.Tree(piece::PALM, 5.9, 6.4, .8); s.Tree(piece::PALM, -6.0, -.5, .7); s.Tree(piece::CLAY_JARS, 3.75, -6.2, .9);
	} else if (is(C::RoadStreet, C::RoadCyclepath)) {
		const double wide = what == C::RoadHighway ? 14 : what == C::RoadAvenue ? 11.5 : what >= C::RoadFootpath ? 4.5 : 8.5;
		s.Box(-wide, wide, -wide * 1.05, wide * 1.05); s.tilt = 34;
		if (what == C::RoadStreet) { Road_(s, 0); Auto(s, 11, {2, 3, .03}, {0, 1, 0}); Auto(s, 7, {-2, -4, .03}, {0, -1, 0}); for (double y : {-5.0, 5.0}) for (double k : {-1.0, 1.0}) s.Tree(piece::STREET_LAMP, k * 5, y * k); }
		if (what == C::RoadCountry) { Road_(s, 0, {3.6, 1.2, .02, false}, 0, {0}, {-3.35, 3.35}); s.Tree(piece::OAK, -6.7, 4, .7); s.Tree(piece::HAZEL, -6.6, -4, .8); Auto(s, 7, {1.8, 3, .03}, {0, 1, 0}); }
		if (what == C::RoadAvenue) { Road_(s, 0, {7, 3, .14, true}, 0, {-3.5, 3.5}, {-.16, .16}); for (double y : {-8.0, 0.0, 8.0}) for (double k : {-1.0, 1.0}) s.Tree(piece::BIRCH, k * 9, y + 1, .55); Drive(s, Road::Dragonfly, GREEN, {5.2, 5, .03}, {0, 1, 0}); Auto(s, 11, {1.8, 8, .03}, {0, 1, 0}); Auto(s, 7, {-5.2, -1, .03}, {0, -1, 0}); }
		if (what == C::RoadHighway) for (double x : {-6.8, 6.8}) { Road_(s, x, {4.75, 1.2, .02, false}, 0, {x > 0 ? -.5 : .5}, {-4.3, 3.9}); if (x > 0) Drive(s, Road::Bison, GOLD, {x + 1.7, 7.0, .03}, {0, 1, 0}, 0, Goods::Crates, .8); Auto(s, x > 0 ? 7 : 11, {x + (x > 0 ? -2.2 : 2.2), x > 0 ? 10.0 : -5.0, .03}, {0, x > 0 ? 1.0 : -1.0, 0}); }
		if (what == C::RoadTramway) { s.Flat(-4, 4, s.y0, s.y1, .02, GRAVEL); Trams(s, 0); Drive(s, Road::Linden, RED, {2, 8, .03}, {0, 1, 0}); }
		if (what >= C::RoadFootpath) {
			const bool cycle = what == C::RoadCyclepath;
			s.Flat(cycle ? -1.6 : -1.1, cycle ? 1.6 : 1.1, s.y0, s.y1, .03, cycle ? CLAY : GRAVEL);
			if (cycle) for (double k = s.y0; k < s.y1; k += 2.2) s.Flat(-.05, .05, k, k + 1.1, .04, WHITE);
			for (double k : {-1.0, 1.0}) s.body.Beam({k * (cycle ? 1.7 : 1.2), s.y0, .03}, {k * (cycle ? 1.7 : 1.2), s.y1, .03}, {1, 0, 0}, .16, .10, KERB, .02);
			s.Tree(piece::HAZEL, -3.2, 2.2, .7); s.Tree(cycle ? piece::BIKE_STAND : piece::BENCH, cycle ? 3 : -2.2, cycle ? -1 : -1.6); if (!cycle) { s.Tree(piece::FLOWERS, 2.4, -2.6); std::vector<Crew> two{{Behind(0, 1, .03).Turned(Pi / 2), Doing::Look}}; PoseCrew(two, false, 5, {}, s.all); }
		}
	} else if (what == C::DepotRoad || what == C::DepotTram) {
		s.Box(-27, 6.8, -14, 14); s.turn = -36; s.tilt = 34; const bool tram = what == C::DepotTram;
		Road_(s, 0); if (tram) Trams(s, 0);
		RoadDepotArt d; d.tram = tram; d.company = tram ? RED : GREEN; d.seed = 5;
		const Frame gate = Behind(-6.4, 0, .16);
		s.Keep(BuildRoadDepot(d, gate)); PoseRoadDepotDoor(d, gate, 1, s.all);
		if (tram) { const std::vector<V3> l = TramDepotLine({-2, 9, .03}, {0, -1, 0}, gate, 2.4); TramWay(s, l, TramBed::None); }
		Drive(s, tram ? Road::Linden : Road::Dragonfly, d.company, gate.At({tram ? 2.0 : -.2, 0, 0}), gate.x * -1);
	} else if (what == C::BusStop || what == C::TruckStop || what == C::TramStop) Stop(s, what == C::BusStop ? StopFor::Bus : what == C::TruckStop ? StopFor::Truck : StopFor::Tram);
	else if (what == C::BusBay || what == C::TruckBay) Bay(s, what == C::TruckBay);
	else if (what == C::BusYard || what == C::TruckYard || what == C::TramYard) Yard(s, what == C::TruckYard, what == C::TramYard, false);
	else if (what == C::BusHall || what == C::TruckHall || what == C::TramHall) Yard(s, what == C::TruckHall, what == C::TramHall, true);
	else if (what == C::Canal) {
		s.Box(-17, 17, -24, 24); s.land = [](double x, double) { return std::abs(x) < 10 ? -3.0 : .6; }; s.water = 0; s.base = 5;
		CanalArt c; c.along = Along(0, 0); c.from = s.y0; c.to = s.y1; c.ground = s.land; c.seed = 11; s.Take(BuildCanal(c).still);
		BoatArt b; b.boat = Boat::Beaver; b.company = RED; b.look = Goods::Sacks; b.fill = .7; PoseBoat(b, Along(0, 0)(0), s.all);
	} else if (what == C::Lock) {
		s.Box(-15, 15, 6, 66); s.turn = -40; s.tilt = 36; s.base = 3; constexpr double RISE = 4;
		s.land = [](double x, double y) { return std::abs(x) < (std::abs(y) < 55 ? 6.0 : 10) ? (y < 44 ? -3.0 : 1.0) : y < -55 ? std::max(.55, 4.55 + (y + 55) / 3) : 4.55; };
		Shape none; s.all = SampleCanal(0, none);
		s.Flat(-6, 6, -46, 44, 0, WATER); s.Flat(-10, 10, s.y0, -44, 0, WATER); s.Flat(-10, 10, 54, s.y1, RISE, WATER); s.Flat(-6, 6, 45, 55, RISE, WATER);
		BoatArt b; b.boat = Boat::Otter; b.company = RED; b.look = Goods::Logs; PoseBoat(b, Along(0, 0)(24), s.all);
	} else if (what == C::Aqueduct) {
		s.Box(-22, 22, -62, 62); s.turn = -24; s.tilt = 24; s.base = 4;
		s.land = [](double x, double y) { const double t = std::clamp((std::abs(y) - 20) / 26, 0.0, 1.0); return std::abs(x) < 9.9 && std::abs(y) > 50 ? -3 : -18 + 18.6 * t * t * (3 - 2 * t); }; s.water = -16;
		AqueductArt a; a.along = Along(0, 0); a.from = -50; a.to = 50; a.ground = s.land; s.Take(BuildAqueduct(a).still);
		s.Flat(-10, 10, s.y0, s.y1, 0, WATER);
		for (double k : {-1.0, 1.0}) { CanalArt c; c.along = a.along; c.from = k < 0 ? s.y0 : 50; c.to = k < 0 ? -50 : s.y1; c.seed = 3; s.Take(BuildCanal(c).still); }
		BoatArt b; b.boat = Boat::Beaver; b.company = RED; b.look = Goods::Sacks; b.fill = .7; PoseBoat(b, Along(0, 0)(-4), s.all);
	} else if (is(C::Shipyard, C::DockHarbour)) {
		const int look = what == C::Shipyard ? 3 : i - static_cast<int>(C::DockLanding);
		Shape none; if (look != 2) s.all = SampleHarbour(look, none);
		else { DockArt d; d.size = 3; d.length = 120; d.deep = 58; d.shore = 34; d.company = RED; d.seed = 8; d.busy = .6; Frame f; s.Keep(BuildDock(d, f)); PoseDockCranes(d, f, 34, s.all); BoatArt b; b.boat = Boat::Walrus; b.company = BLUE; b.look = Goods::Containers; b.goods = Rgb(0xD9B98A); b.fill = .8; PoseBoat(b, Along(SizeOf(b.boat).beam / 2 + .5, -DOCK_ABOVE)(0), s.all); }
		s.turn = -36; s.tilt = 34;
		const double deep[] = {46, 40, 58, SHIPYARD_BACK}, shore[] = {14, 22, 34, SHIPYARD_BACK}, half[] = {31, 46, 58, 25}, out[] = {12, 18, 27, 62};
		const double edge = look == 3 ? 0 : -(deep[look] - shore[look]);
		s.Box(-deep[look] - 8, out[look], -half[look], half[look]); s.water = -DOCK_ABOVE; s.base = 5;
		s.land = [=](double x, double) { return x > edge ? -6.0 : -.2; };
		std::erase_if(s.all, [&](const Placement &p) { return p.piece == piece::ROCKS; });
	} else if (what == C::Buoy) {
		s.Box(-4, 4, -4, 4); s.land = [](double, double) { return -2.0; }; s.water = 0; s.base = 1; s.tilt = 24;
		Frame f; PoseBuoy(f, 1.2, s.all);
	} else if (is(C::AirportGrass, C::AirportLarge)) {
		Airfield(s, i - static_cast<int>(C::AirportGrass));
	} else if (what == C::Heliport) { s.all = SampleAirport(4, s.body); std::erase_if(s.body.triangles, [](const Triangle &t) { return Len(t.p[1] - t.p[0]) > 1000 || Len(t.p[2] - t.p[0]) > 1000; }); for (Triangle &t : s.body.triangles) for (V3 &p : t.p) p.z += .05; s.Box(-18, 18, -18, 18); s.turn = -140; }
	else if (is(C::AirportCommuter, C::AirportVast)) { s.all = SampleAirport(6 + i - static_cast<int>(C::AirportCommuter), s.body); std::erase_if(s.body.triangles, [](const Triangle &t) { return Len(t.p[1] - t.p[0]) > 1000 || Len(t.p[2] - t.p[0]) > 1000; }); for (Triangle &t : s.body.triangles) for (V3 &p : t.p) p.z += .05; const bool vast = what == C::AirportVast; s.Box(vast ? -150 : -82, vast ? 44 : 30, vast ? -112 : -62, vast ? 112 : 62); s.turn = -140; s.tilt = 36; }
	else if (what == C::HeliportHangar || what == C::Hangar) {
		const bool heli = what == C::HeliportHangar; const int size = heli ? 0 : 1; const HangarSize h = SizeOfHangar(size);
		AirportArt a; a.field = Field::Town; a.company = heli ? GOLD : BLUE; a.seed = 4;
		a.hangars = {{{-12, heli ? 22.0 : 0.0, 0}, 0, size}};
		a.ramps = {{{4, heli ? 22.0 : 0.0, 0}, 0, h.wide * .9, 32}};
		if (heli) a.pads = {{{4, -14, 0}, 0, 0}};
		s.Join(PaveAirport(a)); for (Triangle &t : s.body.triangles) for (V3 &p : t.p) p.z += .05;
		s.Keep(BuildAirport(a)); PoseHangar(a.hangars[0], .9, a.company, s.all);
		s.Box(-12 - h.deep - 4, 22, heli ? -33 : -h.wide / 2 - 5, heli ? 22 + h.wide / 2 + 4 : h.wide / 2 + 5); s.turn = -36; s.tilt = 30;
		PlaneArt p; p.plane = heli ? Plane::Bumblebee : Plane::Curlew; p.company = heli ? GOLD : RED; Frame f; f.o = heli ? V3{4, -14, .05} : V3{4, 0, .05}; PosePlane(p, f, s.all);
	} else if (what == C::RoofLanding) {
		HeadArt h; h.size = 1; h.landing = true; h.seed = 2; s.Keep(BuildHead(h)); s.Box(-15, 15, -15, 15); s.turn = -40; s.tilt = 30;
		Frame pad; bool found = false; Frame at; at.o = {0, 0, HEAD_PAD}; (void)pad; (void)found;
		PlaneArt p; p.plane = Plane::Bumblebee; p.company = RED; PosePlane(p, at, s.all);
	} else if (is(C::BridgeTimber, C::BridgeTube)) Bridge(s, static_cast<BridgeArt::Style>(i - static_cast<int>(C::BridgeTimber) + 1));
	else if (what == C::BridgeOpening) OpeningBridge(s);
	else if (what == C::Tunnel) {
		s.Box(-11, 11, -16, 22); s.turn = -62; s.tilt = 24; s.base = 1.5;
		s.land = [](double x, double y) { if (y < .3) return std::abs(x) < 4.5 ? 0.0 : std::max(0.0, std::min((y + 11) / 11 * 8, (std::abs(x) - 4.5) * 1.6)); return std::abs(x) < 2.7 && y < .3 ? 0 : 8.2 + 2.4 * std::sin(std::min(1.0, y / 16) * Pi / 2) - x * x * .012; };
		TunnelArt t; t.along = Along(0, .3); t.from = 0; t.to = 40; t.last = false; s.Keep(BuildTunnel(t));
		Track(s, 0, .3, s.y0, .5);
		Train(s, {{Car::Kestrel, RED}}, 0, .45, -12);
	}
	else if (is(C::TaleRiver, C::TaleDesert)) Tale(what, s);
	else Help(what, s);
	std::erase_if(s.all, [&](const Placement &p) { return p.piece < 0 || p.frame.o.x < s.x0 - .2 || p.frame.o.x > s.x1 + .2 || p.frame.o.y < s.y0 - .2 || p.frame.o.y > s.y1 + .2; });
}

/* ---- The land, and cutting off what lies outside it. ---- */

void Cut(Shape &body, const Scene &s)
{
	std::vector<Triangle> out;
	struct Corner { V3 p, n; };
	for (const Triangle &t : body.triangles) {
		std::vector<Corner> c{{t.p[0], t.n[0]}, {t.p[1], t.n[1]}, {t.p[2], t.n[2]}};
		for (int side = 0; side < 4 && c.size() >= 3; side++) {
			auto in = [&](const V3 &p) { return side == 0 ? p.x - s.x0 : side == 1 ? s.x1 - p.x : side == 2 ? p.y - s.y0 : s.y1 - p.y; };
			std::vector<Corner> next;
			for (size_t i = 0; i < c.size(); i++) {
				const Corner &a = c[i], &b = c[(i + 1) % c.size()]; const double u = in(a.p), v = in(b.p);
				if (u >= 0) next.push_back(a);
				if ((u >= 0) != (v >= 0)) next.push_back({Mix(a.p, b.p, u / (u - v)), Mix(a.n, b.n, u / (u - v))});
			}
			c = std::move(next);
		}
		for (size_t i = 2; i < c.size(); i++) { Triangle q = t; q.p[0] = c[0].p; q.p[1] = c[i - 1].p; q.p[2] = c[i].p; q.n[0] = c[0].n; q.n[1] = c[i - 1].n; q.n[2] = c[i].n; out.push_back(q); }
	}
	body.triangles = std::move(out);
}
void Land(Scene &s)
{
	constexpr int N = 120;
	const double size = std::max(s.x1 - s.x0, s.y1 - s.y0), thick = s.base > 0 ? s.base : size * .05;
	double low = 1e9;
	auto high = [&](double x, double y) { return std::max(s.land(x, y), s.water); };
	auto at = [&](int i, int j) { return V3{s.x0 + (s.x1 - s.x0) * i / N, s.y0 + (s.y1 - s.y0) * j / N, 0}; };
	for (int i = 0; i <= N; i++) for (int j = 0; j <= N; j++) if (i == 0 || j == 0 || i == N || j == N) { const V3 p = at(i, j); low = std::min(low, high(p.x, p.y)); }
	low -= thick;
	auto up = [&](V3 p) { p.z = high(p.x, p.y); return p; };
	auto wet = [&](V3 p) { return s.land(p.x, p.y) < s.water; };
	Random r(4);
	for (int i = 0; i < N; i++) for (int j = 0; j < N; j++) {
		const V3 a = up(at(i, j)), b = up(at(i + 1, j)), c = up(at(i + 1, j + 1)), d = up(at(i, j + 1)), m = (a + c) * .5;
		const V3 n = Cross(c - a, d - b);
		s.body.Quad(a, b, c, d, wet(m) ? WATER : (s.cover ? s.cover(m, std::hypot(n.x, n.y) / std::abs(n.z)) : GRASS).Times(1 + .06 * std::sin(m.x * 40 / size) * std::sin(m.y * 31 / size)));
	}
	auto side = [&](V3 a, V3 b) { // Counterclockwise seen from above.
		const V3 p = up(a), q = up(b), m = (a + b) * .5; const bool sea = wet(m); const double turf = thick * .22;
		const V3 l{0, 0, turf};
		s.body.Quad({a.x, a.y, low}, {b.x, b.y, low}, q - l, p - l, sea ? DEEP : SOIL); s.body.Quad(p - l, q - l, q, p, sea ? WATER : (s.cover ? s.cover((p + q) * .5, 0) : GRASS).Times(.8));
	};
	for (int i = 0; i < N; i++) { side(at(i, 0), at(i + 1, 0)); side(at(N, i), at(N, i + 1)); side(at(N - i, N), at(N - i - 1, N)); side(at(0, N - i), at(0, N - i - 1)); }
}

void Put(FILE *f, std::initializer_list<double> all) { for (double v : all) { const float x = static_cast<float>(v); std::fwrite(&x, 4, 1, f); } }
void Number(FILE *f, int v) { std::fwrite(&v, 4, 1, f); }

} // namespace

/** A vehicle for the shop on nothing, such as "Train12": the number of its model in the rules, and "Train27Toy" as the toy world dresses it. It carries what it is made for. */
bool Vehicle(const std::string &name, V3 company, Scene &s)
{
	const auto number = [&](const char *kind, int end) { const size_t n = std::string(kind).size(); const int i = name.starts_with(kind) && name.size() > n ? std::atoi(name.c_str() + n) : -1; return i < end ? i : -1; };
	const V3 grain = Rgb(0xD9B45A), wood = Rgb(0x9A6B42), sweet = Rgb(0xD9483B), yarn = Rgb(0xE08AA0);
	s.turn = 62; s.tilt = 17;
	if (const int i = number("Train", int(Car::End)); i >= 0) {
		CarArt c; c.car = Car(i); c.company = company; c.fill = 1; c.toy = name.ends_with("Toy");
		switch (c.car) {
			case Car::Grain: case Car::GrainHopper: case Car::BeamSilo: case Car::GlideSilo: case Car::QuickSilo: c.goods = grain; break;
			case Car::Flat: case Car::LongFlat: case Car::BeamFlat: case Car::GlideFlat: c.goods = wood; break;
			case Car::QuickFlat: c.look = Goods::Containers; c.goods = Rgb(0x3D7A9E); break;
			default: if (i == 57 || i == 62) { c.look = Goods::Rolls; c.goods = yarn; } else if (c.car >= Car::Teapot && c.car < Car::Primrose) c.goods = sweet; // The trays of the toy world.
		}
		const double pivot = SizeOf(c.car).pivot; Frame front, back; front.o = {pivot, 0, 0}; back.o = {-pivot, 0, 0};
		PoseCar(c, front, back, 1.3, s.all);
	} else if (const int i = number("Road", int(Road::End)); i >= 0) {
		RoadArt r; r.road = Road(i); r.company = company; r.fill = .9;
		switch (r.road) {
			case Road::Magpie: case Road::Wagtail: case Road::Swift: case Road::Envelope: case Road::Parcel: case Road::Chiffchaff: case Road::Redstart: case Road::Robin: r.goods = Goods::Bags; break;
			case Road::Donkey: case Road::Ox: case Road::Bison: case Road::Mammoth: case Road::Pony: case Road::Yak: r.goods = Goods::Heap; break;
			case Road::MuskOx: case Road::Ibex: case Road::Reindeer: r.goods = Goods::Containers; break;
			case Road::Blocks: case Road::Crayon: case Road::Drum: case Road::Domino: r.goods = Goods::Heap; r.colour = sweet; break;
			case Road::CottonReel: r.goods = Goods::Rolls; r.colour = yarn; break;
			case Road::Oak: r.goods = Goods::Containers; break;
			default: break;
		}
		std::vector<V3> holds; for (const double b : HoldsOf(r.road)) holds.push_back({-b, 0, 0});
		PoseRoad(r, holds, 3, s.all);
	} else if (const int i = number("Ship", int(Boat::End)); i >= 0) { BoatArt b; b.boat = Boat(i); b.company = company; b.fill = 1; if (b.boat == Boat::FinWhale || b.boat == Boat::Beluga) { b.look = Goods::Containers; b.fill = .9; } PoseBoat(b, {}, s.all); }
	else if (const int i = number("Plane", int(Plane::End)); i >= 0) { PlaneArt p; p.plane = Plane(i); p.company = company; s.turn = 40; s.tilt = 28; PosePlane(p, {}, s.all); }
	std::erase_if(s.all, [](const Placement &p) { return p.piece < 0; }); // What is not there now.
	return !s.all.empty();
}

int main(int argc, char **argv)
{
	/* Without a name: the list of names. */
	if (argc < 3) {
		for (int i = 0; i < CHOICES; i++) std::printf("%s\n", std::string(NameOf(static_cast<Choice>(i))).c_str());
		for (const auto &[kind, end] : {std::pair{"Train", int(Car::End)}, {"Road", int(Road::End)}, {"Ship", int(Boat::End)}, {"Plane", int(Plane::End)}}) for (int i = 0; i < end; i++) std::printf("%s%d\n", kind, i);
		for (int i = int(Car::Bluebell); i < int(Car::Teapot); i++) std::printf("Train%dToy\n", i);
		for (int i = int(Car::Primrose); i <= int(Car::Edelweiss); i++) std::printf("Train%dToy\n", i); // Needs a wire. The later ones run on plain track, and are not sold there.
		return 0;
	}
	const Choice what = ChoiceOf(argv[1]);
	Scene s;
	std::vector<Shape> parts;
	/* How bright both colours of the company are, or the colours themselves as RRGGBB. */
	const auto number = [&](int i) { const std::string v = i < argc ? argv[i] : "1"; return v.size() == 6 && v.find('.') == v.npos ? Rgb(uint32_t(std::strtoul(v.c_str(), nullptr, 16))) : V3{1, 1, 1} * std::atof(v.c_str()); };
	if (what != Choice::End) {
		Make(what, s);
		Cut(s.body, s); Land(s);
		s.all.push_back({piece::COUNT, {}, 1, {1, 1, 1}, {1, 1, 1}});
	} else if (!Vehicle(argv[1], argc > 3 ? BothPaints(number(3), number(4)) : GREEN, s)) return 1;
	else for (size_t i = 0; i < s.all.size(); i++) {
		/* A mesh of its own for each part, with both colours in it. */
		Placement &p = s.all[i]; Shape own = MakePiece(p.piece); const V3 a = FirstOf(p.tint), b = SecondOf(p.tint);
		for (Triangle &t : own.triangles) { if (t.paint.tinted || t.paint.second) { const V3 c = t.paint.second ? b : a; t.paint.rgb = {t.paint.rgb.x * c.x, t.paint.rgb.y * c.y, t.paint.rgb.z * c.z}; } t.paint.tinted = false; }
		p.piece = piece::COUNT + 1 + int(i); parts.push_back(std::move(own));
	}
	std::set<int> used; for (const Placement &p : s.all) used.insert(p.piece);
	FILE *f = std::fopen(argv[2], "wb");
	if (f == nullptr) return 1;
	Number(f, static_cast<int>(used.size()));
	for (int i : used) {
		Shape shape = i > piece::COUNT ? parts[size_t(i - piece::COUNT - 1)] : i == piece::COUNT ? s.body : MakePiece(i);
		if (s.snow && i != piece::COUNT) for (Triangle &t : shape.triangles) if (t.paint.surface != Surface::Glass && t.paint.surface != Surface::Lamp && (t.n[0].z + t.n[1].z + t.n[2].z) / 3 > (t.paint.surface == Surface::Leaf ? .75 : .45)) t.paint = SNOW;
		Number(f, i); Number(f, static_cast<int>(shape.triangles.size()));
		for (const Triangle &t : shape.triangles) { for (int k = 0; k < 3; k++) Put(f, {t.p[k].x, t.p[k].y, t.p[k].z, t.n[k].x, t.n[k].y, t.n[k].z}); Put(f, {t.paint.rgb.x, t.paint.rgb.y, t.paint.rgb.z, t.paint.rough, static_cast<double>(t.paint.surface), t.paint.tinted ? 1.0 : 0.0}); }
	}
	Number(f, static_cast<int>(s.all.size()));
	for (const Placement &p : s.all) { Number(f, p.piece); for (V3 v : {p.frame.o, p.frame.x * (p.scale * p.stretch.x), p.frame.y * (p.scale * p.stretch.y), p.frame.z * (p.scale * p.stretch.z), p.tint}) Put(f, {v.x, v.y, v.z}); }
	Put(f, {s.turn, s.tilt});
	std::fclose(f);
	return 0;
}
