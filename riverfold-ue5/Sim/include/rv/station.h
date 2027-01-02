// Riverfold: stations: platforms and stops, the area they serve, ratings, loading, and the ways of travellers.
// A part of the world, see Docs/stations.md. It knows vehicles only as Caller and lines only as Service.
#pragma once
#include "rv/around.h"
#include "rv/economy.h"

namespace rv {

/* ---------------------------------------------------------------- Platforms and stops. Never changed once made, like the network */

enum class StopKind : uint8_t { Rail, Bus, Truck, Dock, Air, COUNT };
enum class StationStyle : uint8_t { Halt, Village, Town, Glass, COUNT }; ///< Only the look.
template <> uint64_t Beyond<StationStyle>(); ///< Add-ons bring more, from COUNT + 1. LikeOf() says which built-in one fits.
struct StyleSpec {
	const char *name;
	int32_t from;                          ///< From which year it can be chosen.
	/* Rules. Only add-ons use them. */
	uint8_t stops = 31;                    ///< One bit for each StopKind that it can be built for.
	uint8_t least_tracks = 1, most_tracks = 12; ///< Of platforms for trains, in one go.
	int32_t least = 0, most = 0;           ///< Metres of a platform for trains. Most 0: as long as any other.
	int32_t price = 100;                   ///< Per cent.
	bool Free() const { return this->stops == 31 && this->least_tracks <= 1 && this->most_tracks >= 12 && !this->least && !this->most && this->price == 100; } ///< Only a look.
};
const StyleSpec &SpecOf(StationStyle style);
constexpr double PLATFORM_TOP = 0.76;      ///< Above the top of the rails.
constexpr double SLAB_ONE = 4, SLAB_TWO = 7; ///< Width with a track on one side, and on both.
double PlatformEdge(double radius);        ///< From the middle of the track. The same formula as in Art.

/** A stretch of track or road where vehicles stop. */
struct Berth {
	uint32_t id = 0, station = 0;
	StopKind kind = StopKind::Rail;
	uint32_t edge = 0;
	double from = 0, to = 0;               ///< Distances along the edge.
	int8_t side = 0;                       ///< Of a road: 1 is left of its direction, -1 right. A vehicle stops on the side where it drives.
	std::vector<Vec2> line;                ///< Some points along it, for distances.
	uint32_t yard = 0;                     ///< The slab of its yard, when this is a bay beside the road: `from` is where vehicles leave the road, or come back to it, and `to` the other one. See bays.h.
	uint8_t bay = 0;                       ///< Its place in that yard, from where vehicles drive in.
	bool rails = false;                    ///< Of a bay: it is for trams. Otherwise for vehicles with wheels on the road.
	static constexpr uint8_t LAY = 255;    ///< `bay` of a bay beside the lane: its yard has only this one.
	bool Lay() const { return this->yard && this->bay == LAY; }
	double Length() const { return this->to - this->from; }
	double Distance(Vec2 p) const;
	bool operator==(const Berth &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.station, s.kind, s.edge, s.from, s.to, s.side); a.Pairs(s.line); a.Since(2, s.yard); a.Since(2, s.bay); a.Since(3, s.rails); }
};

/** What makes a slab an airport: see airfield.h. */
struct Airport {
	uint8_t size = 0;                      ///< 1 to FIELDS. 0: no airport.
	uint8_t stands = 0, hangars = 0, runways = 0;
	int32_t length = 0;                    ///< Metres of runway.
	bool mirror = false;                   ///< The terminal lies to the right of the direction of flying, seen from above. Otherwise to the left.
	bool operator==(const Airport &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.size, s.stands, s.hangars, s.runways, s.length, s.mirror); }
};

/** The platform itself, between two tracks or beside one. */
struct Slab {
	uint32_t id = 0, station = 0;
	uint32_t left = 0, right = 0;          ///< Berths on both sides, or 0.
	double width = SLAB_ONE, z = 0;        ///< z: its top.
	double hall = -1;                      ///< Distance along it where the station building stands, on the side without a track, or beyond the outer one. -1: none.
	double hall_way = 0;                   ///< When tracks lie on both sides: so many metres to the left its middle stands, beyond the track. Below 0: to the right. 0: right behind the platform.
	double stairs = -1;                    ///< Where the stairs of a footbridge begin. -1: none. The same place on each platform that was built together.
	std::vector<Vec2> line;                ///< Its middle, at most 2 m apart.
	uint8_t bays = 0;                      ///< Above 0 it is no platform but a yard with so many bays, and z is its ground.
	uint8_t dock = 0;                      ///< Above 0 it is a dock of that size (harbour.h), with `bays` 1 for its quay. z is its deck.
	double shore = 0;                      ///< Of a dock: how many metres of its width stand on land. The rest stands on piles.
	uint32_t rig = 0;                      ///< The industry at sea that this is the deck of. Its station belongs to nobody and is for everybody.
	double door = -1;                      ///< Of a second entrance: its place along the platform. -1: none.
	double door_way = 0;                   ///< And how many metres to the left it comes out, beyond the tracks. Below 0: to the right.
	uint8_t roof = 0;                      ///< The company on whose headquarters this landing for helicopters is. `bays` is 1.
	uint8_t cover = 0;                     ///< Of a yard with bays: a building stands over them. See HallOver in bays.h.
	bool rails = false;                    ///< Of a yard with bays: it is for trams.
	int32_t year = 0;                      ///< In which it was built, for the look of its building. 0: unknown.
	uint8_t square = 0;                    ///< Size of the square before its building, 1 to 3. 0: none. It grows by itself: World::MonthOfSquare. See SQUARES.
	int32_t square_year = 0;               ///< In which it was laid out or renewed, for its look. Also without room for one: then for the few things at the door.
	int32_t renewed = 0;                   ///< The year in which the station was modernised. 0: never, it looks like its year.
	Vec3 DoorAt() const;                   ///< The way out of the second entrance. Only when door is not -1.
	Airport field;                           ///< Of an airport, with `bays` for its stands. The line of its middle goes in the direction of flying.
	Vec3 At(double s) const;
	Vec2 Direction(double s) const;
	double Length() const;
	/** The building: middle of its floor, and the direction of its front. Only when hall is not -1. */
	Vec3 HallAt() const;
	Vec2 HallFront() const;
	double HallFar() const;                ///< From the middle of the platform to the middle of the building.
	double HallStairs() const;             ///< Where the bridge from a building beyond the tracks comes down on the platform. Only when hall_way is not 0. For the picture it is a second entrance at this place, with hall_way.
	Vec2 HallStairsAt() const;             ///< And its other end, beside the building.
	bool OnSquare(Vec2 p, double room) const; ///< Of the square before its building.
	bool operator==(const Slab &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.station, s.left, s.right, s.width, s.z, s.hall, s.stairs); a.Pairs(s.line); a.Since(2, s.bays); a.Since(2, s.dock); a.Since(2, s.shore); a.Since(2, s.rig); a.Since(2, s.field); a.Since(2, s.door); a.Since(2, s.door_way); a.Since(2, s.roof); a.Since(2, s.cover); a.Since(3, s.rails); a.Since(16, s.year); a.Since(16, s.hall_way); a.Since(16, s.square); a.Since(16, s.square_year); a.Since(16, s.renewed); }
};

struct Layout {
	std::map<uint32_t, Berth> berths;
	std::map<uint32_t, Slab> slabs;
	std::map<uint32_t, uint8_t> owners;    ///< Each station and its company.
	uint32_t next = 1, next_station = 1;
	uint8_t airport_rule = 1;              ///< How towns limit airports: 0 not, 1 by noise, 2 a fixed number near each town.
	uint8_t airports_most = 2;             ///< That number.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.berths, s.slabs, s.owners, s.next, s.next_station); a.Since(2, s.airport_rule); a.Since(2, s.airports_most); }
};
using LayoutPtr = std::shared_ptr<const Layout>;
std::vector<std::vector<Vec3>> GroundOf(const Layout &layout, uint32_t station); ///< The corners of each part of a station, in order of its parts. Of a stop in a street the lane that it takes.
uint32_t PartAt(const Layout &layout, Vec2 p, double room); ///< The platform, or the stop on a road, at a place. 0: none.
/** Undo: the present layout without the change from @p before to @p after. Null when something else was changed later. */
LayoutPtr LayoutWithout(const LayoutPtr &now, const Layout &before, const Layout &after);

constexpr uint32_t PART_STEP = 1 << 21;    ///< Stations have numbers below this. Parts of a station for everybody have its number plus some times this.
constexpr uint32_t JOIN_NEAREST = 0, JOIN_NONE = 0xFFFFFFFF;

/** What the player draws. Whole numbers, as in Draft. */
struct StationDraft {
	StopKind kind = StopKind::Rail;
	int32_t ax = 0, ay = 0, bx = 0, by = 0; ///< Millimetres. A bus stop only needs a.
	bool has_dir = false;                  ///< Leave a towards (dx, dy), for a gentle bend.
	int32_t dx = 0, dy = 0;
	bool along = false;                    ///< A platform beside a track that exists. Otherwise new tracks come with it.
	uint8_t tracks = 2;                    ///< New ones, 1 to 12.
	bool other_side = false;               ///< The further tracks, or the platform, lie to the right.
	bool both_sides = true;                ///< Of a street.
	uint32_t join = JOIN_NEAREST;          ///< Or the number of a station, or JOIN_NONE.
	StationStyle style = StationStyle::Village;
	uint8_t bays = 0;                      ///< Of a bus or truck stop: a yard with 2 to 10 bays, on the side of the road where a is. 1: one bay beside the lane, where others can pass. 0: a stop in the street. Of a dock or an airport: its size.
	Airport field;                           ///< Of an airport. Numbers that are 0 become the usual ones. Its middle is a, and it flies towards (dx, dy). With `along` the airport at a is changed to this.
	bool door = false;                     ///< A second entrance for the platforms near a, on the side of a. Everything else is ignored.
	bool roof = false;                     ///< A landing for helicopters on the headquarters of the company, near a.
	bool cover = false;                    ///< A building over the bays of a bus or truck yard. With `bays` 0: over the yard that is at a.
	bool rails = false;                    ///< The yard with `bays` is for trams. On a track that is only for trams it always is.
	int32_t deepen = 0;                    ///< Of a dock: the water becomes at least so many decimetres deep, for its price. 0: no digging.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.kind, s.ax, s.ay, s.bx, s.by, s.has_dir, s.dx, s.dy, s.along, s.tracks, s.other_side, s.both_sides, s.join, s.style, s.bays); a.Since(2, s.field); a.Since(2, s.door); a.Since(2, s.roof); a.Since(2, s.cover); a.Since(3, s.rails); a.Since(19, s.deepen); }
};

struct StationPlan {
	bool ok = false;
	std::string problem;                   ///< For the player.
	Vec3 where;                            ///< The place of the problem.
	int64_t cost = 0;                      ///< With the rise of prices, when Surroundings are given.
	int trees = 0;                         ///< That have to go: closer than `clear` to one of the lines in `felling`.
	std::vector<std::vector<Vec2>> felling;
	double clear = 0;
	double length = 0, slope = 0;
	double limit = 0;                      ///< The highest slope that is possible there. With `slope` for a text beside the mouse.
	bool along = false;                    ///< It became a platform beside a track that exists, also when the draft was drawn over that track without `along`.
	int wagons = 0;                        ///< That fit beside each platform, of 20 m.
	uint32_t station = 0;                  ///< The one that it joins or makes.
	bool fresh_station = false;
	StationStyle style = StationStyle::Village;
	std::shared_ptr<Network> after;        ///< Null: no track changes.
	std::vector<uint32_t> fresh, touched;  ///< As in Plan: for the land and for the picture.
	std::shared_ptr<Layout> layout;
	std::shared_ptr<const Rails> rails;    ///< Signals and waypoints on the changed tracks. Null: nothing changes, or the surroundings have none.
	std::map<uint32_t, MovedTo> joined;     ///< Pieces of track that became one, because the platform lies beside more than one of them.
	std::vector<Corridor> pads;            ///< Ground under the platforms.
	int32_t depth = 0;                     ///< Decimetres of water at a dock.
	Outline outline;
	std::vector<Channel> dig;              ///< With StationDraft::deepen: the water that becomes deeper. It is in the price.
	std::vector<Vec3> area;                ///< Points of the new part. Everything closer than `reach` is served.
	double reach = 0;
};

/** Who a station serves, and what it brings and takes. Also of one that is only planned. */
struct Catchment {
	std::vector<uint32_t> buildings, industries, heads; ///< Numbers: of buildings, industries and companies with a headquarters.
	int32_t people = 0, jobs = 0, shops = 0;
	uint64_t brings = 0, takes = 0;        ///< Bit(cargo). It brings people and mail when anybody lives or works there.
};
/** @param layout Stations::Plan(), or StationPlan::layout for a preview. @param only The one industry that it is for, as in Station::only. */
Catchment WhoIsServed(const Layout &layout, uint32_t station, const Place &place, const Economy &economy, uint32_t only = 0);
/** What WhoIsServed() must know of the companies and the calendar, so that a preview can ask it on another thread. */
struct Neighbours {
	SitesPtr sites;
	std::vector<std::pair<uint32_t, Vec2>> heads; ///< Companies with a headquarters, and where it stands.
	int walking = 0;                       ///< Setting::Walking.
	int32_t day = 0;
};
Catchment WhoIsServed(const Layout &layout, uint32_t station, const Place &place, const Neighbours &near, uint32_t only = 0);
uint64_t WhatTownTakes(int64_t pull, int64_t neighbours, int64_t shops); ///< What people around a station buy, eat and visit.

constexpr double HALL_WIDTH = 23, HALL_DEPTH = 8, HALL_BEHIND = 6.1; ///< From the back of a platform to the middle of the building.
constexpr double HALL_ACROSS = 9;          ///< And from the middle of the track, when it stands beyond that. Its back reaches 5.7 m.
/** The square before a station building, seen from the middle of the building. */
struct SquareSize { double out, half; int32_t people, town; }; ///< How far it reaches, half its width, and from how many people in a month and in the town on.
constexpr double SQUARE_IN = 4.4;          ///< It begins here.
constexpr SquareSize SQUARES[] = {{0, 0, 0, 0}, {12.6, 10.5, 0, 0}, {20.4, 16, 1000, 2000}, {30.4, 23, 4000, 10000}};
constexpr int32_t SQUARE_YEARS = 25;       ///< Then it is renewed in the style of its time.
constexpr int32_t STATION_YEARS = 32;      ///< After so many years, and up to 7 more, a station is modernised,
constexpr int32_t STATION_BUSY = 200;      ///< if so many people a month use it.
constexpr double HALL_STAIRS = 14.5;       ///< Then a bridge over the tracks leads to stairs so far beside its middle.

double ReachOf(StopKind kind);
double ReachOf(const Berth &berth);       ///< Large docks serve a wider area.
bool Carries(StopKind kind, Cargo cargo);  ///< People don't wait at a truck stop, and coal not at a bus stop.
inline StopKind KerbFor(Cargo load) { return Carries(StopKind::Bus, load) ? StopKind::Bus : StopKind::Truck; } ///< Where a road vehicle with this load halts. Letters come from the houses, like people.
StationPlan PlanStation(const Place &place, const LayoutPtr &layout, uint8_t company, const StationDraft &draft, const Area &area, const Surroundings *around = nullptr, bool show = false); ///< Around: World::Around(), as for MakePlan. Show: for the picture, `layout`, `after` and `station` are there also when the plan is refused, as far as the place is known.
/** The same station somewhere else along the same track, or none. */
struct StationSpot { bool found = false; StationDraft draft; StationPlan plan; double moved = 0; }; ///< Moved: metres along the track, below 0 from b towards a. Of an airport: from the place that was asked for.
/** The nearest place along the track where a platform fits that was refused, or the other side of the track. @param draft With or without `along`, but near a track. @param reach Metres in both directions, at most 1500.
 * Of a new airport the nearest place around, turned as little as possible. That can take half a second, so never ask on the thread of the game. */
StationSpot NearestStation(const Place &place, const LayoutPtr &layout, uint8_t company, const StationDraft &draft, const Area &area, const Surroundings *around = nullptr, double reach = 1000);
/**
 * A station with one click: its middle is at the mouse, and its length is given. Near a track of the company it is a platform beside that track, on the side of the mouse.
 * Otherwise new tracks come with it, in the direction of @p way.
 * @param base Everything else: the number of tracks, the style, the station that it joins. @return A draft for PlanStation and BuildStation.
 */
StationDraft StationAt(const Place &place, const LayoutPtr &layout, uint8_t company, Vec2 mouse, double length, Vec2 way, const StationDraft &base = {}, const Surroundings *around = nullptr);
/** The part at a place is taken away. The station stays as long as one part is left. */
StationPlan PlanRemoval(const LayoutPtr &layout, uint8_t company, Vec2 p, int64_t rate = 1000000); ///< Rate: from Surroundings.
std::vector<Corridor> PadsOf(const Slab &slab);
/** After roads or tracks were divided: the same platforms on the new edges. Null when a division lies inside a platform, so that it must be refused. */
LayoutPtr FollowSplit(const LayoutPtr &layout, const Network &before, const Network &after, const std::map<uint32_t, std::vector<uint32_t>> &split);
LayoutPtr FollowJoin(const LayoutPtr &layout, const std::map<uint32_t, MovedTo> &joined); ///< After pieces became one track.
bool HoldsStop(const Layout &layout, uint32_t edge); ///< The edge cannot be removed.
/** Takes away landings on roofs whose headquarters is gone or has moved. The same pointer when nothing changes. Call it whenever a headquarters is built, moved or gone. */
LayoutPtr WithRoofs(const LayoutPtr &layout, const std::vector<std::pair<uint8_t, Vec2>> &heads);
/** Why two stations of a company cannot become one: they lie too far apart, for example. Empty: they can. */
std::string CannotJoin(const Layout &layout, uint8_t company, uint32_t into, uint32_t from);
/** Where a road ends that is drawn to a dock, an airport or a railway station: before the side where people come in. */
class Reds; ///< See hinder.h.
struct Forecourt { bool found = false; Vec2 p, out; bool level = false; double z = 0; }; ///< Out: away from the building. Level: its ground is made at z, whatever the land does.
/** @param p Where the player points: on the building, or close to a dock. @param side From the middle of the road to its edge. Only for stations of @p company. */
Forecourt ForecourtAt(const Layout &layout, uint8_t company, Vec2 p, double side);
double LongOf(const Slab &slab); ///< From the front of its line: nothing of it lies further away. A large airport is much longer than any platform.
bool OnPlatform(const Layout &layout, Vec2 p, double room); ///< For roads, tracks and houses that may not come through.

/* ---------------------------------------------------------------- Vehicles, as a station sees them */

enum class Loading : uint8_t { Available, FullAll, FullAny, Nothing, COUNT };
enum class Unloading : uint8_t { Accepted, Everything, Transfer, Keep, COUNT };

/** The room for one kind of cargo in a wagon. Belongs to the vehicle. */
struct Hold {
	Cargo kind = Cargo::Coal;
	int32_t room = 0;
	int32_t speed = 5;                     ///< Units in a second. Modern wagons are faster.
	int32_t from = 0, to = 0;              ///< Its place behind the front of the train, in decimetres.
	Load load;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.kind, s.room, s.speed, s.from, s.to, s.load); }
};

/** A visit of a vehicle to a station. A vehicle keeps one of these for its whole life, and saves it. */
struct Caller {
	enum class Phase : uint8_t { Away, Unloading, Loading, Done, Changing, COUNT }; ///< Changing: all is unloaded, and the vehicle changes its wagons for `refit` now. It says so with Stations::Changed.
	/* The vehicle fills this in. */
	uint32_t vehicle = 0;
	uint8_t company = 0;
	Fleet fleet = Fleet::Trains;
	uint32_t line = 0;                     ///< Its Service. 0: without one it takes no travellers with a goal.
	int32_t stop = 0;                      ///< Which stop of the line this is.
	int32_t kmh = 60, age = 0;             ///< Highest speed, and age in years.
	int32_t ware = -1;                     ///< Its model, as in the news: Dispatch::FirstWare() plus its number. Only for the celebration of a first arrival, so it is not saved.
	Loading load = Loading::Available;
	Unloading unload = Unloading::Accepted;
	/* The station does the rest. */
	Phase phase = Phase::Away;
	uint32_t station = 0, berth = 0;
	int64_t since = 0;                     ///< Tick of arrival.
	int32_t window = 0, windows = 1;       ///< Which part of a train stands at a platform that is too short.
	int32_t shift = 0;                     ///< Ticks until it has moved on.
	int32_t idle = 0;                      ///< Windows after each other in which nothing could be loaded.
	uint32_t last_station = 0;
	int32_t last_stop = 0;
	int64_t last_tick = 0;
	int64_t total = 0, earned = 0;         ///< Of this visit: the floating number, and for this vehicle.
	std::string why;                       ///< What stops it from unloading or loading, for its window.
	int32_t seen = 0, looks = 0;           ///< Since the last station, as in Packet.
	int32_t view = 0;                      ///< What the last travellers paid more for what they saw, in thousandths.
	Cargo refit = NOTHING;                 ///< Set by the vehicle before Begin: what it wants to load here. NOTHING again when that is done.
	uint64_t any = 0;                      ///< Set by the vehicle before Begin, for Order::any: the kinds that it may change for, one bit for each.
	bool chose = false;                    ///< It has done so here. While it waits for a full load it may do so again.
	template <class S, class A> static void Fields(S &s, A &a)
	{
		a(s.vehicle, s.company, s.fleet, s.line, s.stop, s.kmh, s.age, s.load, s.unload, s.phase, s.station, s.berth, s.since, s.window, s.windows, s.shift, s.idle);
		a(s.last_station, s.last_stop, s.last_tick, s.total, s.earned, s.why); if (a.version >= 7) MaybeCargo(a, s.refit); a.Since(12, s.seen); a.Since(12, s.looks); a.Since(12, s.view); a.Since(18, s.any); a.Since(18, s.chose);
	}
};

/** A list of stops that repeats for ever, and what the station has learned about it. */
struct Service {
	uint32_t id = 0;
	uint8_t company = 0;
	std::vector<uint32_t> stops;           ///< Stations in order. Out and back is [a, b, c, b].
	std::vector<int32_t> ride;             ///< Ticks to the next stop.
	std::vector<int32_t> every;            ///< Ticks between two vehicles.
	std::vector<int32_t> full;             ///< Thousandths, when leaving.
	std::vector<int64_t> left;             ///< When the last one left. -1: never.
	uint64_t carries = 0;                  ///< One bit for each kind that its vehicles have room for.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.company, s.stops, s.ride, s.every, s.full, s.left, s.carries); }
};

/* ---------------------------------------------------------------- Stations */

struct HouseLife { int32_t people = 0, jobs = 0, shops = 0, visits = 0; }; ///< Visits: more places that people go to, as in jobs.
HouseLife LifeOf(const House &house);      ///< In the test region.
HouseLife LifeOf(const Building &building, int32_t day); ///< Nothing when it is empty or not finished.

/** Something that a town wants to know. The world passes it on after the vehicles. */
struct Heard {
	enum class Type : uint8_t { Visit, Left, Got };
	Type type = Type::Visit;
	uint32_t town = 0, station = 0;
	uint8_t company = 0;
	Cargo kind = Cargo::People;
	int32_t amount = 0;
};

struct Station {
	/** One kind of cargo here. It begins when the first vehicle comes that can carry it, for people and mail when it sets out. */
	struct Rated {
		int32_t rating = 0;                ///< Thousandths.
		int64_t last = 0;                  ///< Tick of the last vehicle that loaded.
		int32_t kmh = 0, age = 0;
		int32_t in = 0, in_month = 0;      ///< What came in this month, and usually.
		int32_t gone = 0, gone_month = 0;  ///< What disappeared.
		int64_t part = 0;                  ///< Parts of a traveller.
		std::vector<int32_t> ratings, piles; ///< For the graph: the end of each month, the newest at the end. At most 24.
		template <class S, class A> static void Fields(S &s, A &a) { a(s.rating, s.last, s.kmh, s.age, s.in, s.in_month, s.gone, s.gone_month, s.part, s.ratings, s.piles); }
	};
	struct Here { int64_t since = 0; uint32_t line = 0, berth = 0; uint64_t wants = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.since, s.line, s.berth, s.wants); } }; ///< Wants: one bit for each kind that it can load.
	uint32_t id = 0;
	uint8_t company = 0;
	uint32_t part_of = 0;                  ///< The part that a company has in a station for everybody (company 0) or of a friend: its own rating, and what waits for its ships. It comes and goes by itself. Orders name the station for everybody.
	std::string name;
	bool named = false;
	int32_t x = 0, y = 0;                  ///< The sign. Distances for payment are measured from here, so it never moves by itself.
	int32_t label_x = 0, label_y = 0;      ///< Where the name is shown.
	StationStyle style = StationStyle::Village;
	uint32_t only = 0;                     ///< Serves only this industry.
	std::map<Cargo, Rated> rated;
	Load waiting;
	std::map<uint32_t, Here> here;         ///< Vehicles that stand here now.
	std::map<uint32_t, int32_t> back;      ///< Visitors who will go home, and to which station.
	uint8_t arrived = 0;                   ///< One bit for each fleet that has come. For the celebration.
	int64_t boost_until = 0;               ///< Advertising.
	int32_t boost = 0;
	bool statue = false;
	/* Found again from time to time. */
	std::vector<uint32_t> industries;      ///< In reach, in order of id.
	std::vector<uint8_t> heads;
	uint32_t town = 0;                     ///< The nearest one.
	int32_t homes = 0;                     ///< People who live in reach. Those with a choice between stations are divided by the ratings.
	int32_t pull = 0;                      ///< How much there is to visit: work, shops, other people.
	uint64_t town_takes = 0;               ///< Kinds that houses here take, one bit for each.
	uint64_t accepts = 0;                  ///< The same, with industries and headquarters.
	uint64_t told = 0;                     ///< What the player knows.
	bool looked = false;
	int64_t earned = 0, earned_before = 0; ///< Of this year and the last one: half of what each ride from here or to here was paid.
	template <class S, class A> static void Fields(S &s, A &a)
	{
		a(s.id, s.company, s.name, s.named, s.x, s.y, s.label_x, s.label_y, s.style, s.only, s.rated, s.waiting, s.here, s.back, s.arrived, s.boost_until, s.boost, s.statue);
		a(s.industries, s.heads, s.town, s.homes, s.pull, s.town_takes, s.accepts, s.told, s.looked);
		a.Since(2, s.part_of); a.Since(14, s.earned); a.Since(14, s.earned_before);
	}
};

struct NameStation { uint32_t station = 0; std::string name; template <class S, class A> static void Fields(S &s, A &a) { a(s.station, s.name); } };
struct MoveLabel { uint32_t station = 0; int32_t x = 0, y = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.station, s.x, s.y); } };
struct ServeOnly { uint32_t station = 0, industry = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.station, s.industry); } };  ///< 0: everything again.
struct SetStyle { uint32_t station = 0; StationStyle style = StationStyle::Village; template <class S, class A> static void Fields(S &s, A &a) { a(s.station, s.style); } };
struct GoalRule { Cargo kind = Cargo::People; bool real = true; template <class S, class A> static void Fields(S &s, A &a) { a(s.kind, s.real); } }; ///< Whether this cargo has a real destination. Only for the host.
/** The vehicles of this company may stop at all stations of the one that gives the command. Each has its own rating there, and people change between both. */
struct ShareStations { uint8_t company = 0; bool on = true; template <class S, class A> static void Fields(S &s, A &a) { a(s.company, s.on); } };
/** Two stations that stand side by side become one, with the name and the place of `into`. Lines, loads and waiting people go along. It can't be undone. */
struct JoinStations { uint32_t into = 0, from = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.into, s.from); } };
using StationCommand = std::variant<NameStation, MoveLabel, ServeOnly, SetStyle, GoalRule, ShareStations, JoinStations>;

class Stations {
public:
	std::map<uint32_t, Station> all;
	std::map<uint32_t, Service> lines;
	uint64_t real = 1ull << int(Cargo::People) | 1ull << int(Cargo::Mail); ///< Kinds with a real destination.
	Random random;
	std::map<uint8_t, std::vector<uint8_t>> guests; ///< Companies that may stop at the stations of this one, in order.
	std::map<uint32_t, uint8_t> rights;    ///< Towns where only one company may take new people and mail.
	std::map<uint32_t, std::array<int32_t, 2>> early; ///< People and mail that waited at new stops already, this year. Key: the town * 256 + the company.
	std::map<uint32_t, std::map<Cargo, int32_t>> pays; ///< Thousandths, for each kind, for towns with too much of something. The world keeps it, see RefreshPay.
	std::vector<Heard> heard;              ///< Whoever steps the vehicles empties this in the same tick, so it is not saved.

	explicit Stations(uint64_t seed) { this->random.state = seed; }
	LayoutPtr Plan() const { return this->layout; } ///< Take a copy of the pointer before using it on another thread.

	/** Puts a plan, or an older layout for undo, into the world. New stations get a name. What waits in a station that disappears is lost. */
	void Date(int32_t year);               ///< After loading an older save: the year of every platform that doesn't know it.
	void SetLayout(LayoutPtr now, Economy &economy, const Place &place, StationStyle style = StationStyle::Village);
	Answer Do(uint8_t company, const StationCommand &command, const Economy &economy);
	void Step(Economy &economy, const Place &place);
	void Merged(uint8_t from, uint8_t to);
	/** The data of two stations, before SetLayout gets the layout in which they are one. Gives the new number of each part of the old one. */
	std::map<uint32_t, uint32_t> Join(uint32_t into, uint32_t from, Economy &economy);

	/* For Outside. */
	void Claims(const Party &party, Cargo kind, std::vector<Claim> &out) const;
	void Arrive(uint32_t station, Packet packet, Economy &economy);
	bool Busy(uint32_t berth) const;       ///< A vehicle stands there, so it cannot be removed.
	int Parts(uint8_t company, uint32_t only = 0) const; ///< Facts::stations. Of one station, if you name it.
	int Served(uint8_t company, int64_t tick) const; ///< Facts::served

	/* For vehicles. */
	void SetLine(uint32_t id, uint8_t company, const std::vector<uint32_t> &stops, int vehicles, int kmh); ///< Whenever the list or the number of vehicles changes.
	void DropLine(uint32_t id);
	void Opens(uint32_t line, uint64_t carries, int32_t kmh, Economy &economy); ///< A vehicle of this line begins to drive. At stops where nobody could leave before, people and mail wait already. Carries: one bit for each kind.
	void Begin(Caller &caller, uint32_t berth, int32_t train_length, std::vector<Hold> &holds, Economy &economy); ///< It stands still. Length in decimetres.
	std::map<Cargo, int64_t> WaitsFor(const Caller &caller) const; ///< How much of each kind in Caller::any waits at its station and would get in.
	static Cargo Most(const std::map<Cargo, int64_t> &waits, Cargo now, const SafeFunction<bool(Cargo)> &takes); ///< The kind of which most waits. Now: when nothing waits, or nothing more than that.
	void Changed(Caller &caller, const std::vector<Hold> &holds, bool any); ///< After Phase::Changing, with the new holds. Any: something was changed, and that took time.
	bool Handle(Caller &caller, std::vector<Hold> &holds, Economy &economy); ///< In each tick. True when it may leave.
	void Leave(Caller &caller, std::vector<Hold> &holds, Economy &economy);  ///< Also when it is sent away early.
	void Vanish(Caller &caller, std::vector<Hold> &holds, Economy &economy); ///< Sold or crashed: everything aboard is lost.
	struct Option { uint32_t berth; int32_t cost; bool taken, turns; }; ///< A platform that the train can reach, and what the way there costs.
	uint32_t ChooseBerth(const std::vector<Option> &options, double train_length) const;
	static double StopAt(double platform, double train, int where) { return train >= platform ? platform : where == 0 ? train : where == 1 ? (platform + train) / 2 : platform; } ///< Place of its front. 0 near, 1 middle, 2 far.

	uint32_t PartFor(uint32_t station, uint8_t company) const; ///< Where this company loads: the station itself, or its part of one for everybody or of a friend. 0: it has none yet.
	bool MayStop(uint32_t station, uint8_t company) const;     ///< It is their own, for everybody, or of a company that shares its stations with them.
	static uint32_t PlaceOf(uint32_t station) { return station % PART_STEP; } ///< The station that a part belongs to. All parts of one place are a short walk apart.
	void Leaves(uint8_t company, uint8_t heir);                ///< It is gone, or belongs to another one.
	int32_t RatingAt(uint32_t place, Cargo kind) const;        ///< Of all parts together.

	/** What goes from one station to another, for the map. A transfer counts from its first station to each place where it gets out. */
	struct Way { uint32_t from = 0, to = 0; Cargo kind = Cargo::People; auto operator<=>(const Way &) const = default; template <class S, class A> static void Fields(S &s, A &a) { a(s.from, s.to, s.kind); } };
	struct Flow { int32_t now = 0, month = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.now, s.month); } }; ///< In this month, and in a usual one, in hundredths.
	std::map<Way, Flow> flows;

	/* To look at. */
	struct Pull { const char *name; int32_t points; };
	std::vector<Pull> ReasonsOf(const Station &station, Cargo kind, int64_t tick) const; ///< What makes the rating, in thousandths.
	Drop DropAt(const Station &station, const Caller &caller, Cargo kind) const;
	int64_t WayFrom(uint32_t station, uint32_t goal, Cargo kind = Cargo::People) const; ///< Ticks that a traveller expects. -1: no way.
	int64_t WayOn(uint32_t station, uint32_t goal, Cargo kind) const; ///< As WayFrom, also with the vehicles of other companies that stop there.
	struct Wish { uint32_t town; int32_t people; }; ///< Travellers in a month who find no way.
	std::vector<Wish> WishesOf(uint32_t town, const Place &place) const; ///< The largest first.
	static int FullOf(const std::vector<Hold> &holds); ///< Per cent.
	static uint64_t Kinds(const std::vector<Hold> &holds); ///< What they have room for, one bit for each.

	uint64_t Digest() const;
	std::vector<uint8_t> Save() const;
	bool Restore(const std::vector<uint8_t> &bytes);
	bool Healthy() const;                    ///< Whether the fields make sense, after loading.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.all, s.lines, s.real, s.rights, s.random.state, s.layout, s.ways, s.next_way, s.next_look); a.Since(2, s.flows); a.Since(3, s.guests); a.Since(13, s.pays); a.Since(14, s.year); a.Since(18, s.early); }

private:
	/** The time from each station to one goal. */
	struct Ways {
		std::vector<uint32_t> from;
		std::vector<int32_t> ticks;
		template <class S, class A> static void Fields(S &s, A &a) { a(s.from, s.ticks); }
	};
	uint32_t OpenPart(uint32_t station, uint8_t company); ///< As PartFor, and makes one.
	void DropParts();
	template <class F> void EachPart(uint32_t place, F f) const { for (auto s = this->all.lower_bound(PART_STEP); s != this->all.end(); ++s) if (s->second.part_of == place) f(s->first, s->second); }
	LayoutPtr layout = std::make_shared<const Layout>();
	std::map<uint32_t, Ways> ways;         ///< For each goal * 64 + kind.
	int32_t year = 0;                      ///< Of the last step: at New Year the stations begin to count again.
	uint32_t next_way = 0, next_look = 0;  ///< Where the work goes on in the next tick.

	std::string NameFor(const Station &station, StopKind kind, const Economy &economy, const Place &place) const;
	void Follow(Station &station);
	void Look(Station &station, Economy &economy, const Place &place);
	void Rate(Station &station, Economy &economy);
	void Travel(Station &station, Economy &economy);
	void Wait(Station &station, Economy &economy);
	void FindWays(uint32_t key);
	int64_t Aboard(const Service &line, int stop, uint32_t goal, Cargo kind) const; ///< Expected time for somebody who is in this vehicle when it leaves. -1: it doesn't help.
	uint32_t ChooseGoal(const Station &from, Cargo kind, bool may_stay);
	bool Boards(const Station &station, const Caller &caller, const Packet &packet) const;
	bool First(const Station &station, const Caller &caller, Cargo kind) const; ///< Nobody who came earlier is still loading this.
	Station &NextFor(Station &station, const Caller &caller, const Packet &packet);
	bool Unload(Station &station, Caller &caller, Hold &hold, Economy &economy, int32_t units);
	bool LoadUp(Station &station, Caller &caller, Hold &hold, Economy &economy, int32_t units);
};

} // namespace rv
