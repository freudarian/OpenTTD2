// Riverfold: colours and helpers that the makers of pieces share. Not for the game itself.
#pragma once
#include "rvart/street.h"
#include "rvart/safe.h"
#include <algorithm>

namespace rv::art {

namespace colour {
	inline const Paint Cream = Made(Surface::Plaster, 0xFBF6EA, .9, true), Mortar = Made(Surface::Plaster, 0xD9CBB4, .95), Limestone = Made(Surface::Stone, 0xE9DCC3, .88), Rubble = Made(Surface::Stone, 0xBCAF9B, .92);
	inline const Paint RedBrick = Made(Surface::Brick, 0xC4694A, .9), PaleBrick = Made(Surface::Brick, 0xE3B27A, .9), Oak = Made(Surface::Wood, 0x7A5236, .8), Pine = Made(Surface::Wood, 0xC08D58, .8), DarkOak = Made(Surface::Wood, 0x4E3627, .8);
	inline const Paint Clay = Made(Surface::Tile, 0xCF6240, .78), Slate = Made(Surface::Tile, 0x5E7186, .62), White = Made(Surface::Plain, 0xF6F1E4, .55), Joinery = Made(Surface::Plain, 0xFFFFFF, .5, true);
	inline const Paint Iron = Made(Surface::Metal, 0x30353B, .5), Zinc = Made(Surface::Metal, 0x8C979F, .42), Brass = Made(Surface::Metal, 0xE0AC45, .3), Glass = Made(Surface::Glass, 0x2C4452, .08), Light = Made(Surface::Lamp, 0xFFE2A6, .4);
	inline const Paint Green = Made(Surface::Leaf, 0x5E8F35, .75), DeepGreen = Made(Surface::Leaf, 0x3F6F33, .78), Soil = Made(Surface::Plain, 0x5A4030, .95), Bark = Made(Surface::Wood, 0x80654C, .95);
}

/** The same colour, but the instance may change it: walls of bridges and tunnels take the stone of their world. */
inline Paint Dyed(Paint p) { p.tinted = true; return p; }
/** White that takes the second colour of the company. */
inline Paint Second(Paint p) { p.second = true; return p; }

inline Paint Vary(Paint p, Random &r, double size)
{
	const double all = 1 + r.Around(size), warm = r.Around(size * .35);
	p.rgb = {p.rgb.x * all * (1 + warm), p.rgb.y * all, p.rgb.z * all * (1 - warm)};
	return p;
}

/** Something that changes how a shape is placed, until the end of the block. */
class Placed {
public:
	Placed(Shape &shape, const Frame &frame) : shape(shape), before(shape.at) { shape.at = frame; }
	~Placed() { this->shape.at = this->before; }
	Placed(const Placed &) = delete;
	Placed &operator=(const Placed &) = delete;
private:
	Shape &shape;
	Frame before;
};

void Leaf(Shape &s, V3 at, V3 way, V3 up, double length, double width, const Paint &paint); ///< Folded along its middle.
void Bloom(Shape &s, V3 at, V3 way, double size, const Paint &petals);

void MakeWalls(Shape &s, Body body, Finish finish);
void MakeRoof(Shape &s, Body body, Cover cover);
void MakeFoot(Shape &s, Body body);
/** Tiles over a flat part of a roof. a and b are the ends of its lower edge, from left to right seen from outside, and c and d those above b and a. */
void TilePlane(Shape &s, V3 a, V3 b, V3 c, V3 d, Cover cover, Random &r);
void RidgeTiles(Shape &s, V3 a, V3 b, Cover cover, Random &r);

void MakeFitting(Shape &s, int index); ///< Windows, doors and all else on a house.
void MakeVillage(Shape &s, int index); ///< Openings and other things of the village: church, farm, inn and school.
void MakeGarden(Shape &s, int index);
void MakeTree(Shape &s, int index);
void MakeNature(Shape &s, int index); ///< Wild plants and rocks.

void MakeStation(Shape &s, int index);
void MakeStationLook(Shape &s, int index); ///< Buildings of stations.
void Lantern(Shape &s, V3 at, double size); ///< Hangs from `at`.

void MakeFarTree(Shape &s, int index); ///< Trees of the other climates, with snow, and bare ones.
/** Trunk with a wide foot and roots. */
void Trunk(Shape &s, std::span<const V3> path, double r0, double r1, int roots, const Paint &bark, Random &r);

void MakeWorksWall(Shape &s, int index);  ///< Walls and roofs of industries.
/** Steel sheets with ribs that stand upright, before x = 0. `top` gives the upper edge at y. */
void Ribs(Shape &s, double y0, double y1, double z0, const SafeFunction<double(double)> &top, const Paint &paint);
void MakeWorksPart(Shape &s, int index);  ///< Chimneys, towers and belts.
void MakeWorksYard(Shape &s, int index);  ///< Things in yards, animals and crops.

void MakeWorksMore(Shape &s, int index);  ///< Tanks, pumps, cranes, wood and stone.

void MakeWorksHeavy(Shape &s, int index); ///< Factories, steelworks, refineries and harbours.

void MakeWorksTrade(Shape &s, int index); ///< Port, building yard, bank and paper.

void MakeWorksWarm(Shape &s, int index);  ///< Water, gold and gems, fruit and rubber.

void MakeWorksToy(Shape &s, int index);   ///< The toy world.
void MakeToyVehicle(Shape &s, int index);
void MakeToyDress(Shape &s, int index);   ///< What other trains wear in the toy world.
Shape MakeCab(int index); ///< The cabs around a driver, and what moves in them.
Paint ToyPaint(int i, double rough = .35); ///< One of eight colours of toys.
/** Round button with a rim and four holes, flat around z. */
void ToyButton(Shape &s, const Frame &at, double radius, const Paint &p, int sides);

void MakeCityWall(Shape &s, int index);  ///< Walls and roofs of larger town buildings.
void MakeCityModern(Shape &s, int index); ///< Modern flats, glass towers and the supermarket.
void MakeCart(Shape &s, int index);      ///< Horses and carts.
void MakeCoach(Shape &s, int index);     ///< Coach houses and garages beside houses: port_worlds.cpp.
void MakeBoard(Shape &s, int index);     ///< Who sits on board, see board.h.
void MakeRoadCar(Shape &s, int index);   ///< Private cars.
void MakeRoadTram(Shape &s, int index);
void MakeRoadNew(Shape &s, int index);   ///< Those from the Stag beetle on.
void MakeRoadTruck(Shape &s, int index); ///< Vans, trucks, their bodies and loads.
void MakeRoadPart(Shape &s, int index);  ///< Buses, wheels and doors.
void MakeCityPark(Shape &s, int index);  ///< Stadium, squares and parks.
void MakeCityPart(Shape &s, int index);  ///< Their towers, columns, signs and the market hall.

void MakeCanal(Shape &s, int index); ///< Canals, locks and aqueducts.
void MakeHarbour(Shape &s, int index);
void MakeToyStation(Shape &s, int index); ///< Stations of the toy world.
void MakeStreetWorld(Shape &s, int index); ///< Shelters, lamps and gates of other worlds and times.
void MakePortWorld(Shape &s, int index); ///< Harbours and airports of the other worlds.
void MakeShip(Shape &s, int index);
void MakeShipNew(Shape &s, int index);   ///< Those from the Porpoise on.
void MakePlane(Shape &s, int index); ///< Aircraft.
void MakeAirport(Shape &s, int index);
void MakeRoadside(Shape &s, int index); ///< Depots and stops for buses, trucks and trams.
void MakeRig(Shape &s, int index);   ///< Oil rigs.
void MakeLandmark(Shape &s, int index); ///< Lighthouses and transmitters.
void MakeHead(Shape &s, int index);  ///< Headquarters.
void MakeTrouble(Shape &s, int index); ///< Rare events.
void MakeBuild(Shape &s, int index); ///< Building sites, road works, feasts and waypoints.
void MakeAdobe(Shape &s, int index); ///< Houses of the south.
void MakeLocal(Shape &s, int index); ///< Parts of buildings that belong to their region.
void WorldPlinth(Shape &s, int world); ///< Below a statue: 2.10 m high, in the order of PortLook().
void MakeShore(Shape &s, int index); ///< Small boats, jetties and beaches.
void MakeFence(Shape &s, int index); ///< Fences beside tracks: fence_models.cpp.
void MakeGreat(Shape &s, int index); ///< The great works of towns: great_models.cpp.
void MakeLarge(Shape &s, int index); ///< The three largest of them: great_large.cpp.
void MakeBank(Shape &s, int index); ///< Nature along the water: bank_models.cpp.
void ShopWindow(Shape &s, int goods);  ///< 0 loaves, 1 flowers, 2 hats, 3 books and 4 toys.
void MakeYard(Shape &s, int index);  ///< Gardens, pavements and awnings.
void MakeNight(Shape &s, int index); ///< Light on the ground and in the air.
void MakePlace(Shape &s, int index); ///< Signs, tolls, entrances and halls.
void MakeLeaf(Shape &s, int index);  ///< Bridges that open.
void MakeWay(Shape &s, int index);   ///< Beams and guideways.
void MakeBeamTrain(Shape &s, int index);  ///< Monorail trains.
void MakeGlideTrain(Shape &s, int index); ///< Maglev trains.
void MakeTrain(Shape &s, int index);
void MakePower(Shape &s, int index); ///< Diesel and electric ones.
void MakeTrainNew(Shape &s, int index); ///< Those from the Primrose on.
void MakeWagon(Shape &s, int index); ///< More wagons and coaches.
void MakeSteam(Shape &s, int index); ///< More steam locomotives.
void MakeSpan(Shape &s, int index); ///< Larger bridges, tunnels and overhead wires.
void MakeLine(Shape &s, int index); ///< Signals, crossings and bridges.

struct LoftCut { double x, z, wide, up, down; }; ///< Middle, half width, and how far it goes up and down.
/** Body made of rounded slices along x. */
void Loft(Shape &s, const std::vector<LoftCut> &cut, int sides, const SafeFunction<Paint(V3)> &paint);
void MakeLife(Shape &s, int index); ///< People and animals that move.

struct Lobe { V3 c, r; }; ///< Round part of a crown.
struct Leafage {
	Paint shade, leaf, sun;
	double low, high;            ///< Heights between which the colour goes from leaf to sun.
	double length = .20, width = .13; ///< Of a leaf.
	double spacing = .42;        ///< Between twigs.
	int count = 27;              ///< Leaves on a twig.
};
/** Bent branch. */
void Branch(Shape &s, V3 a, V3 b, double r0, double r1, double bend, int sides, const Paint &p, Random &r);
/** Leaves all around a set of lobes. `forks` has the place in each lobe where its twigs begin. */
void Foliage(Shape &s, const std::vector<Lobe> &lobes, const std::vector<V3> &forks, const Leafage &style, const Paint &bark, Random &r);

} // namespace rv::art
