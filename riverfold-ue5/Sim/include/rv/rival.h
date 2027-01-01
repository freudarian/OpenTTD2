// Riverfold: companies that the computer runs. They give the same commands as a player, and pay the same prices.
// Every computer in a game works them out by itself, with the same result. See Docs/rivals.md.
#pragma once
#include "rv/archive.h"
#include "rv/cargo.h"
#include "rv/network.h"
#include <algorithm>

namespace rv {

/** What somebody likes to build. */
enum class Nature : uint8_t {
	Conductor,  ///< Bus lines in towns.
	Coachman,   ///< Buses from town to town, with roads of its own.
	Haulier,    ///< Trucks between industries.
	Railwayman, ///< Trains.
	Skipper,    ///< Ships.
	Pilot,      ///< Aircraft.
	COUNT
};
const char *NameOf(Nature nature); ///< "loves trains"

/** One connection of a rival. */
struct RivalLine {
	enum class Kind : uint8_t { Town, Coach, Truck, Train, Ship, Air, Tram, COUNT } kind = Kind::Town;
	uint32_t id = 0;
	Cargo cargo = Cargo::People;
	Party from, to;
	uint32_t stops[2]{};               ///< Stations.
	uint32_t yard = 0;                 ///< The depot.
	Vec2 at[2], shed;                  ///< Where to click to take them away.
	std::vector<uint32_t> vehicles;
	std::vector<Vec2> track;           ///< Places along the track that was laid for it.
	uint32_t wanted = 1;               ///< So many vehicles seem right at the start.
	int64_t income = 0;                ///< Cents that it hopes to earn in a year.
	int32_t begun = 0;                 ///< Day.
	int32_t bought = 0;                ///< Day of the last vehicle.
	bool closing = false;              ///< It loses money: the vehicles go, and then everything else.
	uint8_t loop = 0;                  ///< Of a railway: 0 or 1 more places to pass each other can be built, 2 there is no room for more.
	uint32_t looked = 0;               ///< Places where it has tried that.
	uint32_t loops = 0;                ///< Places where trains pass each other, with a track for each direction. One more train than these can never lock the line.
	int32_t size = 0;                  ///< Of ships: decimetres of water in the docks. Of aircraft: the size of the airports.
	Rail rail = Rail::Plain;           ///< Of a railway: the track that it has, or that it gets as soon as its trains are home.
	template <class S, class A> static void Fields(S &s, A &a)
	{
		a(s.kind, s.id, s.cargo, s.from, s.to, s.stops[0], s.stops[1], s.yard, s.at[0].x, s.at[0].y, s.at[1].x, s.at[1].y, s.shed.x, s.shed.y, s.vehicles);
		a.Pairs(s.track);
		a(s.wanted, s.income, s.begun, s.bought, s.closing);
		a.Since(2, s.size); a.Since(2, s.loop); a.Since(2, s.looked); a.Since(3, s.loops); a.Since(18, s.rail);
	}
};

/** A place along a road. */
struct RoadSpot {
	double far = 0;
	uint32_t edge = 0;
	int part = 0;                      ///< Of 30 metres each.
	bool operator<(const RoadSpot &o) const { return this->far != o.far ? this->far < o.far : this->edge != o.edge ? this->edge < o.edge : this->part < o.part; }
};
/** Something that a rival could build. */
struct RivalIdea { RivalLine line; double cost = 0, profit = 0, metres = 0; }; ///< In cents.

/** What was built. Where a new track crosses an older one, that one is divided and its halves get new numbers too: they were there before, and must stay when the plan is given up. */
bool IsNew(const Network &before, const Edge &e);

struct Rival {
	/** What it does now. One small thing each time, so that no step takes long, and it looks like somebody building. */
	enum class Stage : uint8_t { Rests, Looks, Checks, Saves, First, Lays, Second, Shed, Buys, Tears, COUNT } stage = Stage::Rests;
	uint8_t company = 0;
	Nature nature = Nature::Conductor;
	uint8_t skill = 1;                 ///< 0 to 2.
	Random random;
	int64_t next = 0;                  ///< Tick of the next action.
	RivalLine plan;                    ///< The line that it builds, or that it clears away.
	std::vector<Draft> drafts;         ///< Its road or track.
	uint32_t part = 0;                 ///< The next one of them.
	uint32_t tries = 0;
	bool joined = false;               ///< The last part ended at `end`.
	Vec2 end;
	Vec2 ways[2];                      ///< Direction of the platforms.
	int64_t price = 0;                 ///< Of the whole plan, in cents.
	std::vector<RivalLine> lines;
	uint32_t next_line = 1;
	std::map<uint64_t, int32_t> avoid; ///< Plans that did not work, until this day.
	int32_t looked = 0;                ///< Day on which it looked after its lines.
	uint32_t turn = 0;                 ///< The line that it looks at next.
	template <class S, class A> static void Fields(S &s, A &a)
	{
		a(s.stage, s.company, s.nature, s.skill, s.random.state, s.next, s.plan, s.drafts, s.part, s.tries, s.joined, s.end.x, s.end.y, s.ways[0].x, s.ways[0].y, s.ways[1].x, s.ways[1].y, s.price);
		a(s.lines, s.next_line, s.avoid, s.looked, s.turn);
	}
	bool Healthy() const { return this->company && this->plan.rail < Rail::COUNT && std::all_of(this->lines.begin(), this->lines.end(), [](const RivalLine &l) { return l.rail < Rail::COUNT; }) && (this->stage != Stage::Checks || this->part <= std::max<size_t>(this->drafts.size(), 8)); } // A shipping company also counts the places for a shipyard, up to 8.
};

struct Rivals {
	std::map<uint8_t, Rival> all;      ///< By company.
	Random random;
	int32_t months = 0;                ///< Since the start, or since the last one came.
	bool Healthy() const { for (auto &[id, r] : this->all) if (r.company != id || !r.Healthy()) return false; return true; }
	template <class S, class A> static void Fields(S &s, A &a) { a(s.all, s.random.state, s.months); }
};

} // namespace rv
