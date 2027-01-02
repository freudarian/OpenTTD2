// Riverfold: people and animals near the camera. Only a picture: nothing in the game may depend on it.
// Everything follows from the time and a seed. So nothing is remembered between two frames, and each place can come and go with the camera.
#pragma once
#include "rvart/safe.h"
#include "industry.h"
#include "wait.h"
#include "harbour.h"

namespace rv::art {

/** Who lives and works at a place. City: a mix of all. Office: the offices of a large town, with many people in suits. Country: a village, with people who work on the land. */
enum class Folk : uint8_t { City, Office, Country };
enum class LifeLand : uint8_t { Mild, North, South, Toy }; ///< In the order of rv::Climate.

/** What all of these have in common. */
struct LifeView {
	V3 eye;               ///< The camera.
	double far = 140;     ///< Whoever is further away from it is left out.
	double seconds = 0;   ///< Time that only goes forward, and stands still in a pause.
	double rain = 0;      ///< rv::Weather, 0 to 1. Umbrellas go up from .25 on.
	int year = 1950;
	/** How many people are outside at a time, 0 to 1. It is asked for the moment when somebody leaves home, so nobody vanishes in the street. Without it always 1. */
	SafeFunction<double(double seconds)> busy;
	/* The same number of people everywhere, only their clothes differ. Set `folk` again for each place. */
	Folk folk = Folk::City;
	LifeLand land = LifeLand::Mild;
	bool cold = false, warm = false;                 ///< In winter there are coats, and no straw hats. In summer short sleeves.
	bool wardrobe = true;                            ///< Clothes follow the decade and the season.
	double fine = 0;                                 ///< Metres from the camera within which people have elbows, feet and a head that turns: about 13 pieces for each, instead of 7. 0: nobody.
	bool soft = true;                                ///< People of one soft piece, for the bodies that have one: see soft.h.
	double passed = 0;                               ///< Seconds since the picture before, in the same time as `seconds`.
	SafeFunction<double(double seconds)> hour;       ///< 0 to 24. It is asked for the moment when somebody leaves, so nobody changes clothes in the street. Without it always noon.
};

/* ---- People who walk. ---- */

struct Pavement {
	SafeFunction<Frame(double s)> along; ///< As StopArt::along: the edge of the asphalt, at the height of the pavement. x away from the road. y may point to either end: where they look follows from the places. For a path its middle.
	double length = 0;
	double from = .9, to = 2.0;           ///< Where people walk: metres from that edge.
	struct Door { double s, x; };         ///< x: .3 m behind the door. People come out and go in there.
	std::vector<Door> doors;              ///< With less than two, everybody walks up and down.
	int people = 0;                       ///< About 3 for each 100 m in a village and 12 in a busy street.
	bool work = false;                    ///< People at their work: in work clothes, without prams and dogs, and some with a wheelbarrow.
	uint64_t seed = 0;
};
/** People at work who go up and down a way of an industry. */
Pavement WalkOn(const WorksWay &way, uint64_t seed);
void PoseWalkers(const Pavement &pavement, const LifeView &view, std::vector<Placement> &out);
/** So many people in rows who walk over a field, and every fifth stands: only to measure them. All have a body that is soft already. */
void PoseCrowd(V3 middle, int people, const SafeFunction<double(double x, double y)> &ground, const LifeView &view, std::vector<Placement> &out);
/** On a cycle path. `from` and `to` as in Pavement, for example -1 and 1. */
void PoseCyclists(const Pavement &path, const LifeView &view, std::vector<Placement> &out);

struct Gathering {
	V3 middle;
	double radius = 8;
	SafeFunction<double(double x, double y)> ground; ///< Height on the map. Without it all is level.
	SafeFunction<bool(double x, double y)> free;     ///< False where a fountain or a tree stands.
	int people = 8;
	uint64_t seed = 0;
};
/** On a square, in a park, before a church: some talk, some stroll, and children play. */
void PoseGathering(const Gathering &square, const LifeView &view, std::vector<Placement> &out);
/** Somebody on a bench. The seat is at the origin of `seat`, .45 m above the ground, and x is where they look. Some read a newspaper, but nobody who `drives`. */
void PoseSitter(const Frame &seat, uint64_t seed, const LifeView &view, std::vector<Placement> &out, bool drives = false, bool far = false); ///< `far`: beyond the view one still piece.

/* ---- People who do something once: they get on or off, or carry goods. ---- */

struct Errand {
	std::vector<V3> line;        ///< The way of their feet, two places or more.
	double begun = 0;            ///< LifeView::seconds at which they set off. Until then they aren't there.
	double speed = 1.35;         ///< Metres in a second.
	uint64_t seed = 0;
	int carry = -1;              ///< A piece such as piece::CRATE_LOAD: somebody at work, who goes to and fro and carries it from the first place to the last. -1: a traveller, who goes once.
	V3 colour{1, 1, 1};          ///< Of what is carried.
};
/** False when they have arrived. Then nobody is shown. */
bool PoseErrand(const Errand &errand, const LifeView &view, std::vector<Placement> &out);
V3 ErrandAt(const Errand &errand, double seconds); ///< Where the feet of a traveller are then.

/** From a door of a train to the nearest way out of the platform: the building, stairs, or the end when there is nothing else. `s`: the door, along the platform. `right`: the train stands on that side. `hall`: Slab::hall. */
std::vector<V3> WayOffTrain(const PlatformSite &site, const WaitArt &room, double hall, double s, bool right, uint64_t seed);
/** From among the people who wait to that door. */
std::vector<V3> WayToTrain(const PlatformSite &site, double s, bool right, uint64_t seed);
/** From that door to the goods on the platform. The other way round for loading. */
std::vector<V3> WayOfGoods(const PlatformSite &site, const WaitArt &room, double s, bool right, uint64_t seed);
/** From the door of a ferry over its gangway to the land. `quay` and `ship` as for PoseGangway, `frame` as for BuildDock. */
std::vector<V3> WayOffShip(const DockArt &dock, const Frame &frame, V3 quay, V3 ship, uint64_t seed);
std::vector<V3> WayToShip(const DockArt &dock, const Frame &frame, V3 quay, V3 ship, uint64_t seed);
/** Between the door of a bus or tram in a yard with bays and the island beside it. x of `door` points to the island, and `ahead` is the way that the vehicle looks. Its front is `front` metres before that door. */
std::vector<V3> WayOffBay(const Frame &door, V3 ahead, double front, uint64_t seed);
std::vector<V3> WayToBay(const Frame &door, V3 ahead, uint64_t seed);

/** Moves those of BuildWaiting and PoseWaiting who wait: near by they look around and shift their weight, and `whole` of them are people with arms and legs. Far away they stand still and cost nothing. */
void PoseWaiters(std::span<const Placement> waiters, const LifeView &view, int whole, std::vector<Placement> &out);

/** What somebody carries of these goods, or -1 when nobody can: coal, logs, containers and what flows. */
int CarriedOf(Goods goods);

/* ---- Animals. ---- */

enum class Animal : uint8_t { Deer, Fox, Rabbits, Camels, Cat, Dog, Pigeons, Butterflies, Ducks, Swans, Gulls, Swallows, Crows, Geese, Parrots, End };
struct Herd {
	Animal kind = Animal::Deer;
	V3 middle;           ///< On the ground, or on the water for ducks and swans.
	double radius = 20;  ///< How far they go. They stay inside it, except for pigeons that fly up.
	int count = 4;
	uint64_t seed = 0;
	LifeLand land = LifeLand::Mild;
	SafeFunction<double(double x, double y)> ground; ///< As above.
	SafeFunction<bool(double x, double y)> free;     ///< False where they can't stand. For gulls: false where they may not come down to the water.
	SafeFunction<double(double x, double y)> cover;  ///< For deer: how many trees stand there, 0 to 1. They run to them.
	double size = 1;     ///< Larger than life, to be seen from the usual height.
	double show = 1;     ///< From 0 to 1: birds come and go softly in the evening.
	double high = 0;     ///< For pigeons: how high above `middle` they fly, above all roofs. 0: 15 m.
	bool young = true;   ///< In spring and summer.
};

/** Something that animals run away from: a train, a car or somebody on foot. */
struct Threat { V3 at; double reach = 40; };
/** What a herd of deer or a flock of pigeons remembers. All others need nothing, and these two also do without: then nothing disturbs them. */
struct Nerves {
	bool on = false;
	double now = 0, clock = 0;            ///< `clock` stands still while they run or fly.
	double begun = -1e9, lasts = 0;       ///< The last run or flight.
	double held = -1e9;                   ///< What the clock said when it began.
	V3 from, to;                          ///< Deer: the middles of the herd before and after it.
	double watch = 0; V3 look;            ///< Deer: from 0 to 1, how much they look at something, and where it is.
	int turn = 0;                         ///< Pigeons: flights so far. After an odd one they sit on `seats`.
	std::vector<V3> seats;
	bool tame = false;                    ///< Pigeons: once they are on the ground they stay there. For pictures.
};
/** Once in a frame for each herd, before PoseAnimals. `seats`: tops of chimneys around a flock. `calm`: at night they stay where they sleep. */
void Stir(const Herd &herd, Nerves &nerves, std::span<const Threat> threats, std::span<const V3> seats, double seconds, bool calm);
enum class Beast : uint8_t { Deer, Horse, Donkey, Ox, Cow, Pig, Sheep, Goat, Hen };
/** What one deer, one animal before a cart (road.h) or one on a farm (PoseStock) does now, for who shows it in another way than with our own pieces. */
struct Deer {
	Beast beast = Beast::Deer;
	int coat = 0;                         ///< Any number: which of the coats of its kind, for all but deer.
	Frame at;                             ///< On the ground below its body.
	double size = 1;                      ///< 1: its back is .97 m high.
	double walked = 0;                    ///< For legs that don't slide: metres of a deer of size 1, whatever `size` is while it grows at the edge of what is shown.
	double walks = 0, runs = 0, graze = 0, watch = 0, lies = 0; ///< Each from 0 to 1.
	double turn = 0;                      ///< Of its head to the left, in radians.
	double seconds = 0;                   ///< Its own clock, so that they don't all move alike.
	bool stag = false, young = false;
	V3 tint{1, 1, 1};
};
/** With `deer` those are listed there, and give no pieces. */
void PoseAnimals(const Herd &herd, const LifeView &view, std::vector<Placement> &out, const Nerves *nerves = nullptr, std::vector<Deer> *deer = nullptr);
/** Moves the middle of a herd of deer to the edge of a wood in the square from `low`, `size` metres wide. False when there is none. */
bool ToEdge(Herd &herd, V3 low, double size);

/** Gulls around a ship: behind it while it sails, and in a circle above it when it lies still. */
struct Wake { Frame ship; double speed = 0, length = 30, height = 6; int count = 5; uint64_t seed = 0; double size = 1, show = 1; };
void PoseFollowers(const Wake &wake, const LifeView &view, std::vector<Placement> &out);

/** What there is in a square of the map of LIFE_CELL metres. */
struct LifeSpot { double trees = 0, water = 0, houses = 0, dry = 0; LifeLand land = LifeLand::Mild; bool night = false; int month = 6; }; ///< Shares from 0 to 1. Month: from 1.
constexpr double LIFE_CELL = 128;
/** Which animals live in a square of the map: often none, at most two herds. The places are in the square, and `middle.z` is still to be filled in. Only herds of ducks and swans ask for water at their middle, and all others on foot for land. */
std::vector<Herd> AnimalsIn(int x, int y, const LifeSpot &spot);

/** 0 kinds of people, 1 a street, 2 a square, 3 land animals, 4 birds and water, 5 cyclists, 6 a train at a platform, 7 a street with offices, 8 an ordinary street of a town and 9 of a village. */
std::vector<Placement> SampleLife(int which, double seconds, Shape &body);

} // namespace rv::art
