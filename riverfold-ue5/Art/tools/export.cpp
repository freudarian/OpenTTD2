// Riverfold: writes the pieces and the sample street to a file, to look at them without the engine.
#include <array>
#include "rvart/night.h"
#include "rvart/yard.h"
#include "rvart/far.h"
#include "rvart/town.h"
#include "rvart/place.h"
#include "rvart/wall.h"
#include "rvart/trouble.h"
#include "rvart/head.h"
#include "rvart/canal.h"
#include "rvart/harbour.h"
#include "rvart/airport.h"
#include "rvart/ship.h"
#include "rvart/town.h"
#include "rvart/road.h"
#include "rvart/roadside.h"
#include "rvart/line.h"
#include "rvart/station.h"
#include "rvart/train.h"
#include "rvart/way.h"
#include "rvart/leaf.h"
#include "rvart/landmark.h"
#include "rvart/life.h"
#include "rvart/shore.h"
#include "rvart/fence.h"
#include "rvart/nook.h"
#include "rvart/adobe.h"
#include "rvart/feast.h"
#include "rvart/great.h"
#include "rvart/wait.h"
#include <cstdio>
#include <cstdlib>
#include <set>

using namespace rv::art;

static void Put(FILE *f, std::initializer_list<double> all) { for (double v : all) { const float x = static_cast<float>(v); std::fwrite(&x, 4, 1, f); } }
static void Number(FILE *f, int v) { std::fwrite(&v, 4, 1, f); }

/** The vehicles of the toy world beside each other. */
static std::vector<Placement> SampleToys(Shape &body)
{
	std::vector<Placement> out;
	const V3 red = Rgb(0xD0402E), blue = Rgb(0x2F6FA8), teal = Rgb(0x2C9C8C), gold = Rgb(0xE8A82E);
	const auto flat = [&](double x0, double x1, double y0, double y1, double z, const Paint &p) { body.Quad({x0, y0, z}, {x1, y0, z}, {x1, y1, z}, {x0, y1, z}, p); };
	flat(-300, 300, -300, 11, -.45, Made(Surface::Plain, 0x9CC36A, .95)); flat(-300, 300, 11, 26, -.4, Made(Surface::Glass, 0x3F9AA8, .06)); flat(-300, 300, 26, 400, -.45, Made(Surface::Plain, 0x9CC36A, .95));
	flat(-300, 300, -15.9, -12.1, -.2, Made(Surface::Stone, 0xD9B48C, .95)); flat(-300, 300, -7.6, 7.6, 0, Made(Surface::Stone, 0x8D867C, .95)); flat(-300, 300, -.1, .1, .01, Made(Surface::Plain, 0xF4EEE0, .8));
	for (double y : {-14.75, -13.25}) body.Beam({-300, y, -.07}, {300, y, -.07}, {0, 1, 0}, .07, .14, Made(Surface::Metal, 0x9A9590, .35), .01);
	for (double x = -80; x < 80; x += .7) body.Box({x, -15.25, -.24}, {x + .25, -12.75, -.12}, Made(Surface::Wood, 0xC48A58, .9), .01);
	double head = 21;
	for (Car c : {Car::Teapot, Car::BiscuitCoach, Car::ButtonTub}) {
		CarArt a; a.car = c; a.company = c == Car::Teapot ? red : c == Car::BiscuitCoach ? teal : blue; a.goods = Rgb(0xF29AC0); a.fill = .9;
		const CarSize size = SizeOf(c); Frame front, back; front.o = {head - size.length / 2 + size.pivot, -14, 0}; back.o = {head - size.length / 2 - size.pivot, -14, 0};
		PoseCar(a, front, back, .4, out); head -= size.length;
	}
	auto drive = [&](Road r, V3 company, double nose, double y) { RoadArt a; a.road = r; a.company = company; a.goods = Goods::Crates; a.colour = Rgb(0xF5B93A); a.fill = .8; std::vector<V3> holds; for (double h : HoldsOf(r)) holds.push_back({nose - h, y, 0}); PoseRoad(a, holds, .3, out); };
	drive(Road::Boot, red, 19, -4.2); drive(Road::Blocks, blue, 4, -4.2); drive(Road::Centipede, Rgb(0x7CC45A), 8, 4.2);
	Frame f; f.o = {-7, 17.5, -.4}; BoatArt b; b.boat = Boat::PaperBoat; b.company = blue; PoseBoat(b, f, out);
	f.o = {15, 11, 5.5}; PlaneArt p; p.plane = Plane::PaperDart; p.company = gold; p.ground = 0; PosePlane(p, f.Turned(-.5).Rolled(.18), out);
	std::erase_if(out, [](const Placement &q) { return q.piece < 0; });
	return out;
}

/** One vehicle by itself: 0 and up a train, 100 a road vehicle, 200 a ship and 300 an aircraft, in the order of their lists. Its length is printed. */
static std::vector<Placement> SampleOne(int which, Shape &body)
{
	if (which == 999) return SampleToys(body);
	std::vector<Placement> out;
	const V3 colours[] = {Rgb(0x2F6B5E), Rgb(0xA8342E), Rgb(0x2E5E93), Rgb(0xD9962E)};
	const V3 company = colours[which % 4];
	const Paint land = Made(Surface::Plain, 0x86A552, .95), water = Made(Surface::Glass, 0x35737A, .06), stone = Made(Surface::Stone, 0xB5AD9E, .95), steel = Made(Surface::Metal, 0x8A8F94, .4);
	double length = 10;
	const auto flat = [&](double x, double y, double z, const Paint &p) { body.Quad({-x, -y, z}, {x, -y, z}, {x, y, z}, {-x, y, z}, p); };
	Frame f;
	if (which < 100) {
		CarArt a; a.car = static_cast<Car>(which); a.company = company; a.fill = .9;
		if (a.car == Car::Grain || a.car == Car::GrainHopper || a.car == Car::BeamSilo || a.car == Car::GlideSilo) a.goods = Rgb(0xE3B04B);
		if (a.car == Car::LongFlat || a.car == Car::GlideFlat) a.look = Goods::Containers;
		if (a.car == Car::Flat || a.car == Car::BeamFlat || a.car == Car::LongFlat || a.car == Car::GlideFlat) a.goods = Rgb(0xC08A55);
		const CarSize size = SizeOf(a.car); length = size.length;
		Frame front, back; front.o = {size.pivot, 0, 0}; back.o = {-size.pivot, 0, 0};
		PoseCar(a, front, back, .4, out);
		flat(400, 400, -.45, land);
		if (a.car < Car::Heron) { flat(60, 1.9, -.2, stone); for (double y : {-.75, .75}) body.Quad({-60, y - .035, 0}, {60, y - .035, 0}, {60, y + .035, 0}, {-60, y + .035, 0}, steel); }
	} else if (which < 200) {
		RoadArt a; a.road = static_cast<Road>(which - 100); a.company = company; a.fill = .9;
		switch (a.road) {
			case Road::Donkey: a.goods = Goods::Sacks; a.colour = Rgb(0x8FB26A); break;
			case Road::Ox: a.goods = Goods::Animals; break;
			case Road::Bison: a.goods = Goods::Heap; break;
			case Road::Mammoth: a.goods = Goods::Tank; break;
			case Road::Oak: a.goods = Goods::Crates; a.colour = Rgb(0xE0A030); break;
			case Road::Drum: a.goods = Goods::Sacks; a.colour = Rgb(0xF29AC0); break;
			case Road::Domino: a.goods = Goods::Crates; a.colour = Rgb(0x4FB3A6); break;
			default: break;
		}
		std::vector<V3> holds; for (double h : HoldsOf(a.road)) { holds.push_back({-h, 0, 0}); length = h * 1.25; }
		for (V3 &h : holds) h.x += length / 2;
		PoseRoad(a, holds, .3, out);
		flat(400, 400, 0, stone);
	} else if (which < 300) {
		BoatArt a; a.boat = static_cast<Boat>(which - 200); a.company = company; a.fill = .9; a.time = .4;
		if (a.boat == Boat::BlueWhale) a.look = Goods::Containers;
		if (a.boat == Boat::Narwhal) a.look = Goods::Crates;
		if (a.boat == Boat::Walrus) a.look = Goods::Logs;
		a.goods = Rgb(a.look == Goods::Heap ? 0x2A2B2E : 0xC08A55);
		length = SizeOf(a.boat).length; PoseBoat(a, f, out); flat(900, 900, 0, water);
	} else {
		PlaneArt a; a.plane = static_cast<Plane>(which - 300); a.company = company;
		length = std::max(SizeOf(a.plane).length, SizeOf(a.plane).span); PosePlane(a, f, out); flat(900, 900, 0, stone);
	}
	std::erase_if(out, [](const Placement &p) { return p.piece < 0; });
	std::printf("LENGTH %.2f\n", length);
	return out;
}

int main(int argc, char **argv)
{
	const char *path = argc > 1 ? argv[1] : "street.bin";
	const int houses = argc > 2 ? std::atoi(argv[2]) : 5;
	const uint64_t seed = argc > 3 ? std::strtoull(argv[3], nullptr, 10) : 7;
	/* 0 houses gives a bit of wild land, -1 a station, -2 all trees, -3 to -6 an industry, -7 two trains, -8 bridges, -9 a depot, signals and a crossing, -10 a village, and -13 to -16 one that is asleep. -30 and lower are all kinds of industries, and -100 and lower the same asleep. -200 and lower are larger town buildings, -300 and lower road vehicles, -400 and lower locomotives and wagons, and -500 and lower canals, which bring their own land, -600 and lower ships, -700 and lower docks and a shipyard, -800 and lower aircraft, -900 and lower airports, -1000 and lower depots, stops and yards beside roads, -1100 and lower beams and guideways, -1200 and lower bridges that open, -1300 and lower lighthouses and a transmitter, -1600 and lower walls and steps, -2000 a street and -2001 two trains with their lights, -1900 and lower signs, roundabouts, entrances and halls, -1500 to -1503 a station in each look, and -1400 to -1405 people and animals, .1 s later for each 10 below. */
	Shape body;
	std::vector<NightLight> lights; // With NIGHT in the environment they come after everything else, for preview.py. -2000 and -2001 bring their own.
	std::vector<Placement> street = houses <= -32000 && houses > -32300 ? SampleGreat(-32000 - houses, body) : houses <= -31000 && houses > -32000 ? SampleOne(-31000 - houses, body) : houses == -30700 || houses == -30701 ? SampleSouth(houses == -30701) : houses <= -30600 && houses > -30610 ? SampleDepots(-30601 - houses, body) : houses == -30400 ? SampleGreens(std::getenv("CLIME") ? static_cast<Clime>(std::atoi(std::getenv("CLIME"))) : Clime::Mild) : houses == -30500 ? SampleVerges(body, std::getenv("CLIME") ? static_cast<Clime>(std::atoi(std::getenv("CLIME"))) : Clime::Mild, std::getenv("WHEN") ? std::atoi(std::getenv("WHEN")) : 1965) : houses == -30300 ? SampleFences(body) : houses == -30350 ? SampleNooks(body) : houses == -30200 ? SampleWaiting(body) : houses <= -30100 ? SampleFeast(-houses - 30100, 3.1, body) : houses <= -30000 ? SampleBuild(-houses - 30000, 3.1, body) : houses <= -20000 ? SampleStation(body, static_cast<StationLook>((-houses - 20000) % 10), true, (-houses - 20000) / 10 % 10, std::array{Clime::Mild, Clime::Mild, Clime::Cold, Clime::Hot, Clime::Hot, Clime::Toy}[(-houses - 20000) / 100 % 6], (-houses - 20000) / 100 % 10 != 4) : houses <= -10000 ? SampleWorks((-houses - 10000) % 100, 5.3, (-houses - 10000) / 1000 % 10 > 0, (-houses - 10000) / 100 % 10, std::array{Clime::Mild, Clime::Mild, Clime::Cold, Clime::Hot, Clime::Hot, Clime::Toy}[(-houses - 10000) / 1000 % 6], (-houses - 10000) / 1000 % 10 != 4, std::getenv("GREW") ? std::atoi(std::getenv("GREW")) : 0, std::getenv("BUILT") ? std::atof(std::getenv("BUILT")) : 1, &body) : houses <= -2200 ? SampleShore((-houses - 2200) % 10, seed * .37 + (-houses - 2200) / 10 * .1, body) : houses <= -2100 ? SampleQuarter(houses != -2101, seed, houses == -2102 || houses == -2106 ? Clime::Hot : houses == -2103 ? Clime::Cold : houses == -2105 ? Clime::Toy : Clime::Mild, houses == -2104 ? 1990 : std::getenv("WHEN") ? std::atoi(std::getenv("WHEN")) : 1900, houses != -2106) : houses > 0 ? SampleStreet(houses, seed) : houses == 0 ? SampleWoods(seed) : houses == -10 ? SampleVillage(seed) : houses == -11 ? SampleKinds(body, false) : houses == -12 ? SampleKinds(body, true) : houses == -20 ? SampleTunnels(body) : houses <= -2000 ? SampleNight(-houses - 2000, lights, body) : houses <= -1900 ? SamplePlace(-houses - 1900, body) : houses <= -1800 ? SampleTrouble(-houses - 1800, body) : houses <= -1700 ? SampleHead(-houses - 1700) : houses <= -1600 ? SampleWall(-houses - 1600, body) : houses <= -1500 ? SampleStation(body, static_cast<StationLook>(-houses - 1500)) : houses <= -1400 ? SampleLife((-houses - 1400) % 10, seed * .37 + (-houses - 1400) / 10 * .1, body) : houses <= -1300 ? SampleLandmark(-houses - 1300, body) : houses <= -1200 ? SampleLeaf(-houses - 1200, body) : houses <= -1100 ? SampleWay(-houses - 1100, body) : houses <= -1000 ? SampleRoadside(-houses - 1000, body) : houses <= -900 ? SampleAirport(-houses - 900, body) : houses <= -800 ? SamplePlanes(-houses - 800, body) : houses <= -700 ? SampleHarbour(-houses - 700, body) : houses <= -600 ? SampleBoats(-houses - 600, body) : houses <= -500 ? SampleCanal(-houses - 500, body) : houses <= -400 ? SampleCars(-houses - 400, body) : houses <= -300 ? SampleRoad(-houses - 300, body) : houses <= -200 ? SampleTown(-houses - 200) : houses <= -100 ? SampleWorks(-houses - 100, -1) : houses <= -30 ? SampleWorks(-houses - 30, 5.3) : houses <= -13 && houses > -20 ? SampleWorks(-houses - 13, -1) : houses == -7 ? SampleTrains(body) : houses == -8 ? SampleBridges(body) : houses == -9 ? SampleYard(body, 1) : houses <= -3 ? SampleWorks(-houses - 3, 5.3) : houses == -2 ? SampleTrees() : SampleStation(body);
	if (const char *clime = std::getenv("CLIME"); clime != nullptr && houses < 0) DressStone(street, static_cast<Clime>(std::atoi(clime)), std::getenv("WET") == nullptr); // Bridges and tunnels of another world.
	if (std::getenv("FAR") != nullptr) { // The same as one simple shape.
		FarTown far = JoinFar(street, {});
		body.triangles.insert(body.triangles.end(), far.shape.triangles.begin(), far.shape.triangles.end());
		street = std::move(far.rest);
		street.push_back({piece::COUNT, {}, 1, {1, 1, 1}});
	} else
	if (houses == -1 || (houses <= -7 && houses >= -9) || houses == -11 || houses == -12 || houses == -20 || (houses <= -300 && houses != -2000 && (houses > -2100 || (houses <= -2200 && houses > -10000) || houses <= -20000))) street.push_back({piece::COUNT, {}, 1, {1, 1, 1}});
	if (lights.empty()) { LampsOf(street, {}, lights); SpillOf(street, lights); }
	std::set<int> used;
	for (const Placement &p : street) used.insert(p.piece);
	FILE *f = std::fopen(path, "wb");
	if (f == nullptr) return 1;
	Number(f, static_cast<int>(used.size()));
	for (int i : used) {
		Shape s = i == piece::COUNT ? body : std::getenv("CALM") != nullptr && PieceAt(i).leaves ? CalmTree(i) : std::getenv("LIGHT") != nullptr && PieceAt(i).leaves ? LightTree(i) : MakePiece(i); // LIGHT: the trees for far away. CALM: those for slower computers.
		/* YEAR=autumn,bloom (0 to 1 each), or YEAR=bare: the trees at another time of the year. */
		if (const char *year = std::getenv("YEAR"); year != nullptr && i != piece::COUNT && SeasonalOf(i) > 0) {
			double autumn = 0, bloom = 0;
			if (std::sscanf(year, "%lf,%lf", &autumn, &bloom) < 1) s = std::getenv("CALM") ? LightWinterTree(i) : WinterTree(i);
			else for (Triangle &t : s.triangles) if (t.paint.surface == Surface::Leaf) t.paint.rgb = SeasonLeaf(SeasonalOf(i), t.paint.rgb, autumn, bloom);
		}
		/* What is left from far away in the game, when loose leaves have vanished. */
		if (std::getenv("BARE") != nullptr && i != piece::COUNT && !PieceAt(i).leaves) std::erase_if(s.triangles, [](const Triangle &t) { return t.paint.surface == Surface::Leaf; });
		Number(f, i);
		Number(f, static_cast<int>(s.triangles.size()));
		for (const Triangle &t : s.triangles) {
			for (int k = 0; k < 3; k++) Put(f, {t.p[k].x, t.p[k].y, t.p[k].z, t.n[k].x, t.n[k].y, t.n[k].z});
			Put(f, {t.paint.rgb.x, t.paint.rgb.y, t.paint.rgb.z, t.paint.rough, (i == piece::HEAD_BEAM || i == piece::LIGHT_BEAM) ? static_cast<double>(Surface::End) : static_cast<double>(t.paint.surface), t.paint.tinted ? 1.0 : 0.0});
		}
	}
	Number(f, static_cast<int>(street.size()));
	for (const Placement &p : street) {
		Number(f, p.piece);
		for (V3 v : {p.frame.o, p.frame.x * (p.scale * p.stretch.x), p.frame.y * (p.scale * p.stretch.y), p.frame.z * (p.scale * p.stretch.z), p.tint}) Put(f, {v.x, v.y, v.z});
	}
	for (int i = 0; i <= 160; i++) for (int k = 0; k <= 160; k++) Put(f, {houses == -30200 ? 0 : houses <= -30000 ? -1000 : houses <= -10000 ? 0 : houses <= -2200 && houses > -20000 ? -1000 : houses <= -2100 ? 0 : houses == -2000 ? SampleGround(-60 + i * .75, -30 + k * .75) : houses <= -1800 ? -1000 : houses <= -1700 ? 0 : houses <= -1600 ? -1000 : houses <= -1500 ? 0 : houses <= -1200 ? -1000 : houses <= -1100 ? 0 : houses <= -500 ? -1000 : houses == -8 || houses == -11 || houses == -12 ? SampleValley(-60 + i * .75, -30 + k * .75) : houses == -20 ? SampleHill(-60 + i * .75, -30 + k * .75) : houses == -1 || (houses < -2 && houses != -10) ? 0 : SampleGround(-60 + i * .75, -30 + k * .75)});
	Number(f, (houses <= -2100 && houses > -2200) || houses >= 0 || houses == -2 || houses == -10 || houses == -2000); // Whether there is a street.
	std::vector<Placement> pools;
	for (const NightLight &l : lights) if (IsLit(l, {1, .5})) pools.push_back(PoolOf(l, 1));
	Number(f, static_cast<int>(pools.size()));
	for (const Placement &p : pools) { Number(f, p.piece == piece::LIGHT_AHEAD); for (V3 v : {p.frame.o, p.frame.x, p.frame.y, p.frame.z, p.tint}) Put(f, {v.x, v.y, v.z}); Put(f, {p.scale}); }
	std::fclose(f);
	return 0;
}
