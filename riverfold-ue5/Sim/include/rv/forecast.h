// Riverfold: how long a ride takes, before a line is built and after. It only looks, and changes nothing. See Docs/survey.md, "How long will it take?".
#pragma once
#include "rv/world.h"

namespace rv {

/** The highest speed that this place allows, in metres each second: the bend, the bridge, and the kind of track or road. NO_LIMIT: only the vehicle counts. */
double LimitAt(const Edge &edge, double s);
/** The same for a whole track or road, as pieces with one speed. For the colours and numbers on the line itself. Whole km/h, rounded down; 0: no limit. */
struct LimitPiece { double from = 0, to = 0; int32_t kmh = 0; };
std::vector<LimitPiece> LimitsOn(const Edge &edge);

/** What a vehicle can do. */
struct Rider {
	double top = 0;                        ///< Metres each second.
	double length = 0;                     ///< Metres. It keeps to a limit until its end has left it.
	double pull = 0, power = 0;            ///< Newtons and watts, for each kilogram.
	double rolling = 0, air = 0;           ///< Metres each second squared; and for each square of the speed.
	double hills = 9.81;                   ///< What a slope of 1 costs, in the same way.
	double inertia = 1, quickest = 1, braking = 1, creep = 1;
	bool Good() const { return this->top > 0 && this->power > 0; }
};
Rider RiderOf(const World &world, const RealTrain &train);     ///< Full.
Rider RiderOf(const World &world, const RoadVehicle &vehicle); ///< Full.
/** For a preview: the train or road vehicle that this company bought last, or an ordinary one of this year. `name` says which one it is. @param rail Of a track: only trains that can run there. */
Rider UsualRider(const World &world, uint8_t company, Kind kind, Rail rail, std::string &name);

/** A way as a vehicle feels it, one point after each `step` metres. */
struct Course {
	double step = 4;
	std::vector<double> z, limit;
	std::vector<Vec2> at;
	void Add(const Course &next);          ///< Goes on from the end of this one.
};
Course CourseOf(const Plan &plan);         ///< Also of a plan that cannot be built.
/** The shortest way over tracks or roads that exist. Empty when there is none. */
Course CourseOf(const Network &net, Vec2 a, Vec2 b, Kind kind);

struct Journey {
	bool ok = false;
	double metres = 0, seconds = 0;
	double slowest = 0;                    ///< The lowest speed on the way, without getting going and stopping. Metres each second.
	Vec2 where;                            ///< And its place: the bend or hill that holds up everybody.
	bool heavy = false;                    ///< It gets up a hill only at walking speed.
};
/** Without waiting for anybody. It starts and ends standing still. */
Journey JourneyOver(const Course &course, const Rider &rider);

/** A line that runs: what could be, and what is. */
struct LineLook {
	bool ok = false;
	std::string name;
	struct Leg {
		uint32_t from = 0, to = 0;         ///< Stations.
		int32_t expected = 0;              ///< Seconds when nothing is in the way. 0: not known.
		int32_t real = 0;                  ///< What the stations have learned.
		int32_t full = 0;                  ///< Per cent, when leaving.
		double metres = 0;
	};
	std::vector<Leg> legs;
	int32_t vehicles = 0;
	int32_t expected = 0, real = 0;        ///< Seconds for a whole round, with the stops. 0: not known.
	int64_t room = 0;                      ///< Units that can leave each stop in a month.
	int64_t earned = 0, cost = 0;          ///< Of all its vehicles, this year and last year, in cents.
	std::string advice;                    ///< The largest difference, in one sentence. Empty when all is well.
};
/** Of trains (Kind::Track), road vehicles (Kind::Road) or ships (Kind::Canal, without what would be possible). On the thread of the game, when its window opens and once in some seconds. */
LineLook LookAtLine(const World &world, Kind kind, uint32_t list);

/** What the lines of a company earn, and where they run. For the colours on the map and on the land. */
struct Earnings {
	enum class Pay : uint8_t { New, Little, Well, Loses, COUNT }; ///< New: nothing came in yet, and its first year isn't over. Well: at least twice what it costs.
	struct Way { Pay pay = Pay::New; std::vector<Vec2> line; };
	struct Bit {
		uint8_t pays = 0;                  ///< One bit for each Pay of a line that uses it.
		double from = 0;                   ///< Metres on that line before this piece, so that dashes go on from one piece to the next.
		bool forward = true;
	};
	std::map<uint32_t, Bit> edges;         ///< Roads and tracks.
	std::vector<Way> ways;                 ///< Of ships and aircraft.
};
/** This year and last year together. On the thread of the game, once in some seconds. */
Earnings EarningsOf(const World &world, uint8_t company);
/** Pieces of a line with one colour. One that loses money is broken into dashes, also between the colour of a better line on the same track, so that nobody needs to know red from green. */
void EachPiece(const Earnings::Bit &bit, double length, double dash, const SafeFunction<void(double from, double to, Earnings::Pay pay)> &piece);

} // namespace rv
