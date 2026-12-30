// Riverfold: tools for people who make add-ons and stories, or who look for a fault. Behind one switch, Taste::makers. See Docs/makers.md.
//
// The inspector is a window (Window::Inspect) with everything that the game knows about one thing. The console is in console.h.
//     Ask ask = InspectAt(ask, place);        // What lies there: the window finds it, and says in Sheet::is what it is about from then on.
//     Ask ask = InspectOf(ask, Sort::Train, id);
// Both only read. Nothing here changes the world.
#pragma once
#include "rvui/sheet.h"

namespace rvui {

/** What the inspector looks at: Ask::kind. Ask::about is its number, and Ask::filter its place in millimetres where a number alone is not enough. */
enum class Sort : uint8_t {
	Nothing,                               ///< Without a place: it asks for a click. With one: whatever is there.
	Land, Train, Wagon, Road, Ship, Plane, ///< Wagon: `other` is RailCar::id.
	Station, Berth, Slab,                  ///< Berth: where vehicles stop. Slab: a platform, a yard with bays, a dock or an airport.
	Line,                                  ///< A piece of road, track or canal.
	Signal, Depot, Waypoint, Yard, RoadPoint, Shipyard, Buoy, AirPoint,
	Industry, House, Town, Object, Wall, Company,
	COUNT
};

constexpr int32_t INSPECT = 9900;          ///< The number of the button that windows about one thing get.

Ask InspectAt(const Ask &from, Vec2 p);
Ask InspectOf(const Ask &from, Sort sort, uint32_t id, uint32_t other = 0, Vec2 p = {});
/** What lies at a place. @param passing Also vehicles. */
Ask Under(const rv::World &w, const Ask &from, Vec2 p, bool passing = true);
/** The thing that one of the usual windows is about. Nothing: it is about no single thing. */
std::optional<Ask> InspectorOf(const rv::World &w, const Ask &window);
Sheet MakeInspect(const rv::World &w, const Ask &ask);
std::string PlainText(const Sheet &sheet); ///< Names and values, one on each line, to copy.
bool Makers(const Ask &ask);               ///< The player has switched these tools on.
const std::vector<Maker> &MakerWindows();

} // namespace rvui
