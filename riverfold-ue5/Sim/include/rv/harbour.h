// Riverfold: docks, shipyards and buoys: where they fit, and what they cost. See Docs/ships.md.
#pragma once
#include "rv/station.h"
#include "rv/water.h"

namespace rv {

/** A dock: a yard on land, and a deck on piles that goes so far into the water that it is deep enough. */
struct DockSpec {
	const char *name;
	double length;                         ///< Metres of quay for ships.
	double yard;                           ///< Metres of ground behind the shore.
	int32_t depth;                         ///< Decimetres of water that it looks for.
	int64_t price;
	double reach;                          ///< Metres from which people and cargo come.
	int32_t from;                          ///< Year.
	bool cranes;
};
constexpr int DOCKS = 3;
const DockSpec &DockOf(int size);          ///< 1 to DOCKS.
struct Quay {
	bool ok = false;
	bool known = false;                    ///< The place is known, also when the water is too shallow and ok is false.
	std::string problem;
	Vec2 back, front;                      ///< The middle of the side on land, and of the side where ships lie.
	Vec2 out;                              ///< The direction from one to the other.
	double shore = 0;                      ///< Metres from the back where the land ends.
	double level = 0;                      ///< Of the water.
	int32_t depth = 0;                     ///< Decimetres of water where ships lie.
};
/** Looks for the best place at the shore close to a point. @param want The direction towards the water, or zero. */
Quay FindQuay(const Place &place, Vec2 p, Vec2 want, double length, double yard, int32_t depth);

/** Where a ship lies at a dock, so many metres along the quay to the middle of it. And from where it moves sideways to that place. */
struct Mooring { Vec2 at, before, along; };
Mooring MooringAt(const Berth &dock, double middle, double beam, double body = 40);
double DockLength(const Berth &dock);
int32_t DepthAt(const Chart &chart, const Berth &dock, double beam); ///< The least water where such a ship lies, in decimetres.
int32_t NeedOf(const ShipSize &size);      ///< Decimetres of water that it needs.
std::vector<Vec2> WaterOf(const Slab &dock); ///< The corners of the water that must be deep for a ship at its quay.
std::vector<Vec2> WaterOf(const struct Shipyard &yard);
/** How one ship suits a dock. */
struct DockShip { uint16_t model = 0; int32_t needs = 0, has = 0; bool fits = false; }; ///< Decimetres of water. Fits can be false with enough water: the dock is too short, or a bridge too low.
bool DockFits(const Sea &sea, const Berth &dock, double body = 40); ///< Deep and high enough for this size of ship.

/** Gives each oil rig its deck and a landing for ships, and takes away those of rigs that are gone. The same pointer when nothing changes. Call it whenever an industry opens or closes. */
LayoutPtr WithRigs(const LayoutPtr &layout, const std::vector<SitePtr> &sites);

struct Shipyard {
	uint32_t id = 0;
	uint8_t company = 0;
	std::string name;
	Vec2 p, out;                           ///< The middle of its hall at the shore, and the direction towards the water.
	double z = 0;                          ///< Its floor.
	double slip = 62;                      ///< Metres to its gate: the slipway goes so far that the water is deep enough.
	Vec2 Gate() const { return this->p + this->out * this->slip; } ///< Where ships appear and go in.
	static constexpr double HALF = 22, BACK = 26; ///< Metres: half its width, and its ground on land.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.company, s.name, s.p.x, s.p.y, s.out.x, s.out.y, s.z, s.slip); }
};
/** A point on the water for orders. It belongs to nobody. */
struct Buoy {
	uint32_t id = 0;
	std::string name;
	Vec2 p;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.name, s.p.x, s.p.y); }
};
/** Never changed once made, like the network. */
struct Harbours {
	std::map<uint32_t, Shipyard> yards;
	std::map<uint32_t, Buoy> buoys;
	uint32_t next = 1;                     ///< One row of numbers for both.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.yards, s.buoys, s.next); }
};
using HarboursPtr = std::shared_ptr<const Harbours>;

enum class HarbourTool : uint8_t { Shipyard, Buoy, Remove, COUNT }; ///< Docks are built with BuildStation.
struct HarbourDraft {
	HarbourTool tool = HarbourTool::Shipyard;
	int32_t x = 0, y = 0;                  ///< Millimetres.
	int32_t deepen = 0;                    ///< Of a shipyard, as in StationDraft.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.tool, s.x, s.y); a.Since(19, s.deepen); }
	bool operator==(const HarbourDraft &) const = default;
};
struct HarbourPlan {
	bool ok = false;
	std::string problem;
	Vec3 where;
	int64_t cost = 0;
	uint32_t fresh = 0;
	int32_t depth = 0;                     ///< Decimetres of water at the gate of a shipyard.
	std::shared_ptr<Harbours> harbours;
	std::vector<Corridor> pads;
	Outline outline;
	std::vector<Channel> dig;              ///< With HarbourDraft::deepen: the water that becomes deeper. It is in the price.
};
/** Digs the water deeper at all docks of a station, or at a shipyard, that stand already. */
struct Deepen { uint32_t station = 0, yard = 0; int32_t depth = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.station, s.yard, s.depth); } }; ///< One of both numbers. Decimetres of water.
struct DeepenPlan {
	bool ok = false;
	std::string problem;
	Vec3 where;
	int64_t cost = 0;
	std::vector<std::vector<Vec2>> dug;    ///< The corners of each part of the water that becomes deeper.
	std::vector<Channel> channels;
};
/** The same for one place, as WaterOf() gives it. Without the rise of prices. @param deck Metres of water below the deck behind it. */
DeepenPlan DigBefore(const Place &place, const Surroundings *around, const std::vector<Vec2> &water, double deck, double level, int32_t depth, Reds *reds = nullptr);
DeepenPlan PlanDeepen(const Place &place, const Harbours &harbours, uint8_t company, const Deepen &what, const Surroundings *around = nullptr);
/** The preview and the building use the same plan. Safe on any thread. Place needs its chart. */
HarbourPlan PlanHarbours(const Place &place, const HarboursPtr &harbours, uint8_t company, const HarbourDraft &draft, const Surroundings *around = nullptr, bool show = false); ///< Show: as in PlanStation.
/** Takes back what changed between two states, and keeps what others did since then. Null when that is not possible. */
HarboursPtr HarboursWithout(const HarboursPtr &now, const Harbours &before, const Harbours &after);
std::vector<Corridor> PadsOf(const Shipyard &yard);
bool OnHarbour(const Harbours &harbours, Vec2 p, double room); ///< For everything that may not come through.
/** What stands in the way of a new part of a harbour. Empty: nothing. */
std::string Blocked(const Place &place, const Surroundings *around, Vec2 back, Vec2 out, double length, double deep, Vec2 &where, Reds *reds = nullptr); ///< Reds: with show, all that is in the way goes there.
void Shallows(const Place &place, const std::vector<Vec2> &water, Reds &reds); ///< Where the water before a quay is too shallow, or where there is none.

} // namespace rv
