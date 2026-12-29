// Riverfold: what all tools share. Not for the game.
#pragma once
#include "rvui/tools.h"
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
	std::vector<rv::TownSpot> towns;
	std::map<uint32_t, rv::Sign> signs;    ///< Only near the mouse, and those that this company may see.
	std::map<uint32_t, rv::AirPoint> air;  ///< Own points for aircraft.
	Preview ready;                         ///< For a tool that knows its answer at once, without the land.
	std::set<uint32_t> busy;               ///< Tracks with a train on them, or on its way there.
	std::string council;                   ///< Why the town here does not allow it.
	uint8_t company = 0;
	int32_t year = 0, costs = 100;
	int64_t index = 1000000, cash = 0;
	bool unlimited = false, creative = false;
	double longest = 0;                    ///< Metres, of the own trains.

	rv::Place At(const rv::Terrain &land) const;
	int64_t Cost(int64_t base) const;      ///< As Economy::Cost.
	std::string CannotPay(int64_t cents) const;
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
};
const std::vector<const std::vector<Kit> *> &Kits();
const Kit *KitOf(Window window);
const std::vector<Kit> &WayKits(), &LandKits(), &StopKits(), &BesideKits(), &OrderKits();
void ClickOrder(const rv::World &world, const Hand &hand, Preview &p); ///< For the tool AddOrders.

inline int32_t Mm(double metres) { return int32_t(std::lround(metres * 1000)); }
inline double Metres(int32_t mm) { return mm / 1000.0; }
std::string Long(double metres);           ///< "340 m", "2.4 km"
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
Mark LineOf(const rv::Edge &edge, Tone tone, double from = 0, double to = 1e18);
Mark Rect(Vec2 a, Vec2 b, Tone tone);
Mark Round(Vec2 p, double radius, Tone tone);
Mark Spot(rv::Vec3 p, const char *icon, Tone tone, std::string text = {});
Mark OfPad(const rv::Corridor &pad, Tone tone);

} // namespace rvui
