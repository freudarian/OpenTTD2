// Riverfold: what all tools share. Not for the game.
#pragma once
#include "rv/property.h"
#include "rvui/measure.h"
#include "rvui/keys.h"
#include "rvui/tools.h"
#include "rv/math.h"
#include <cmath>
#include <set>

namespace rvui {

/** A picture of one moment, for the work on another thread. Only copies and pointers to things that never change. */
struct Ground {
	rv::NetworkPtr net;
	rv::HousesPtr houses;
	std::shared_ptr<const rv::MapPlan> map;
	std::shared_ptr<const rv::Surroundings> around;
	std::shared_ptr<const rv::Harbours> harbours;
	rv::LanesPtr lanes;
	rv::TracksPtr tracks;
	rv::ChartPtr chart;
	std::map<rv::ShipSize, rv::SeaPtr> seas; ///< For a dock: where ships of each size can go, as far as known.
	rv::FairwaysPtr canals;
	int climate = 0;
	std::vector<rv::TownSpot> towns;
	std::map<uint32_t, rv::Sign> signs;    ///< Only near the mouse, and those that this company may see.
	std::map<uint32_t, rv::AirPoint> air;  ///< Own points for aircraft.
	int32_t flight = 0;                    ///< For an airport: metres that the best aircraft on sale flies. 0: no limit.
	Preview ready;                         ///< For a tool that knows its answer at once, without the land.
	std::map<uint8_t, Vec2> heads;         ///< Where headquarters stand.
	std::map<uint32_t, uint32_t> only;     ///< Stations of this company that are for one industry.
	int walking = 0;                       ///< The setting.
	bool flooding = true;                  ///< The setting: water runs into low land.
	int32_t day = 0;
	std::set<uint32_t> busy;               ///< Tracks with a train on them, or on its way there.
	std::string council;                   ///< Why the town here does not allow it.
	uint8_t company = 0;
	int32_t year = 0, costs = 100;
	int64_t index = 1000000;
	bool creative = false;
	Purse purse;
	Riding ride;                           ///< While a track or a road is drawn.
	std::map<uint32_t, std::string> names; ///< Of the stations of this company, for the tools that place a part of one.
	rv::HeadPlan head;                     ///< Of the tool PlaceHead, with the size that the headquarters have now.
	int head_size = 0;
	rv::SitePlan site;                     ///< Of the tool PlaceIndustry.
	std::string no_site;                   ///< Why companies cannot build that one in this game.
	rv::TownRules town_rules;              ///< Of the tool PlaceTown, with the districts.
	std::vector<rv::District> districts;
	uint32_t next_town = 1;                ///< Its first street depends on it.
	std::optional<rv::Building> house;     ///< Of the tool Houses.
	std::string no_house;                  ///< Why there is none.
	rv::Kept drawing;                      ///< That goes on with each click, when lines are only planned. id 0: none yet.
	double longest = 0;                    ///< Metres, of the own trains.

	rv::Place At(const rv::Terrain &land) const;
	int64_t Cost(int64_t base) const;      ///< As Economy::Cost.
	std::string NotYours(uint8_t owner) const;
};

/** One tool. */
struct Kit {
	Window window;
	const char *name, *icon, *tip;
	enum class Grip : uint8_t { Click, Pull, Brush, None } grip; ///< Pull: a click, or from one place to another. None: only a window.
	const char *council;                   ///< What the town is asked, or null.
	Sheet (*panel)(const rv::World &, const Ask &);
	Preview (*work)(const Ground &, const rv::Terrain &, const Hand &);
	int size = -1;                         ///< The number in Ask::filter that the wheel changes, with these limits.
	int least = 0, most = 0, usual = 0;
	int turn = -1, turns = 0;              ///< The number in Ask::filter that turns it, and how many ways there are: 24 of 15 degrees, or 2 sides. 0 in the filter: by itself.
};
const std::vector<const std::vector<Kit> *> &Kits();
const Kit *KitOf(Window window);
const std::vector<Kit> &WayKits(), &LandKits(), &StopKits(), &BesideKits(), &OrderKits(), &PlaceKits(), &DrawKits(), &FoundKits();
rv::FoundIndustry SiteOf(const Ask &ask, Vec2 at);  ///< In found.cpp: what a click with the tool PlaceIndustry asks.
rv::PlaceHead HeadOf(const Ask &ask, Vec2 at);      ///< The same for PlaceHead. By itself its door looks to the nearest road: Ask::other.
Part Turning(const Ask &ask, bool sides, bool possible = true, const char *why = ""); ///< In place.cpp: the buttons that turn what is in the hand.
Part Choices(std::string title, std::vector<Button> buttons);
rv::PutBuilding PutOf(const Hand &hand);     ///< In land.cpp: what a click with the tool Houses asks.
inline constexpr size_t SIGNAL_JUNCTION = 6; ///< In Ask::filter of the tool for signals: one click puts them around a whole junction.
inline constexpr size_t DRAW_PLAN = 10;    ///< In Ask::filter of the tool Draw. 0: build at once. Otherwise lines go into the first own drawing with at least this number, or into a new one.
const rv::Kept *DrawingOf(const rv::World &world, const Ask &ask); ///< Null: none.
Reply UseLine(const rv::World &world, const Hand &hand, const Mouse &mouse); ///< Use(), for the tool Draw.
void WarnOfWater(const Ground &g, const rv::Terrain &land, Vec2 at, double radius, std::optional<double> down_to, Preview &p); ///< What a brush that digs lets in, with the land that would drown. @param down_to: no deeper than this height.
Preview DemolishWork(const Ground &g, const rv::Terrain &land, const Hand &hand); ///< What the tool Demolish does.
Preview TakeAway(const Ground &g, const rv::Terrain &land, const Hand &hand); ///< The same, but only for what this tool builds: when the switch "Remove mode" of its bar is on (Ask::kind is 1).
/** The way of the nearest road or track, or nothing: what is placed lies along it by itself. */
std::optional<Vec2> WayNear(const rv::Network &net, Vec2 p, double reach = 120);
constexpr double SEARCH_AFTER = 0.4;      ///< Seconds that the mouse rests before a tool looks for a better place, because that takes some tenths of a second.
constexpr double STEP = rv::PI / 12;       ///< What is placed turns by 15 degrees.
inline Vec2 WayOf(int turn) { return {rv::Cos(turn * STEP), rv::Sin(turn * STEP)}; }
const rv::PlaneModel *Farthest(const rv::World &w, bool rises); ///< On sale now, without or with a rotor. Null: none, or no limit in this game.
int TurnOf(Vec2 way);                      ///< The nearest of the 24.
Button Pictured(int32_t id, const Ask &ask, size_t filter, int value, bool now, const char *picture, const char *icon, std::string text, std::string tip); ///< One choice of a small window.
void KeyOn(Button &button, const Ask &ask, Deed deed); ///< Writes its key on it. Bench::Key() finds the button by that.
/** For choices beside each other: the key goes on to the next possible one, and after the last to the first. With @p back also one to the one before; then both stop at the ends. */
void KeyNext(std::vector<Button> &choices, const Ask &ask, Deed next, std::optional<Deed> back = {});
void ClickOrder(const rv::World &world, const Hand &hand, Preview &p); ///< For the tool AddOrders.

inline int32_t Mm(double metres) { return int32_t(std::lround(metres * 1000)); }
inline double Metres(int32_t mm) { return mm / 1000.0; }
int32_t DeepFor(int32_t year, int32_t climate, double quay = 1e9); ///< In place.cpp: decimetres of water that all ships on sale need that are not longer than this quay. At most what can be dug.
std::string Long(double metres);           ///< "340 m", "2.4 km"
std::string Tenths(double value);          ///< "2.1"
std::string Many(int64_t count, const char *one, const char *many); ///< "3 houses"

/* Options. In Ask::filter stands the value plus one, so that 0 is the usual one. */
inline int Or(const Ask &ask, size_t i, int usual) { const int v = ask.Filter(i); return v > 0 ? v - 1 : usual; }
inline bool Yes(const Ask &ask, size_t i, bool usual) { return Or(ask, i, usual) != 0; }
Button Menu(int32_t id, const Ask &ask, size_t filter, int usual, std::string tip, std::vector<Option> options); ///< The values of the options are the real ones. Its icon and words are those of what is chosen.
Button Toggle(int32_t id, const Ask &ask, size_t filter, bool usual, const char *icon, std::string text, std::string tip);
Button Slider(int32_t id, const Ask &ask, size_t filter, int usual, const char *icon, std::string text, std::string tip, int least, int most, int step, const char *unit, Measure measure = Measure::Metres);
Button Tab(int32_t id, const Ask &ask, int tab, const char *icon, std::string text, std::string tip);
Sheet Panel(const Ask &ask, std::vector<Button> tabs, std::vector<Button> options, std::vector<std::string> help);
Preview Fail(std::string what, std::string problem, std::optional<rv::Vec3> where = {});
/** Fills in ok and the reason, and what it costs. */
void Finish(const Ground &g, Preview &p, int64_t cost, bool ask_council = true);

/* Things to draw. */
/** The line around what will stand there, and the arrow at its front. Green: possible. Amber: possible, but look out (@p warns), or only the money is short. Red: not possible. After Finish(). */
void Frame(const rv::Terrain &land, const rv::Outline &outline, Preview &p, bool warns = false);
/** The same for a ring of corners that is already there. */
Mark Edging(const rv::Terrain &land, const std::vector<Vec3> &corners, Tone tone);
Mark LineOf(const rv::Edge &edge, Tone tone, double from = 0, double to = 1e18);
Mark Rect(Vec2 a, Vec2 b, Tone tone);
Mark Round(Vec2 p, double radius, Tone tone);
Mark Spot(rv::Vec3 p, const char *icon, Tone tone, std::string text = {});
Mark OfPad(const rv::Corridor &pad, Tone tone);

} // namespace rvui
