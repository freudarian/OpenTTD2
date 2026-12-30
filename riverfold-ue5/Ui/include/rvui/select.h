// Riverfold: what lies under the mouse when no tool is in the hand, and choosing vehicles with a box. It only looks at the world. See Docs/windows.md, "Choosing in the world".
//
//     ten times in a second:  Pointed now = PointAt(world, ask, place);        // Draw now.marks softly. now.opens is the window that a click opens.
//     for a vehicle, which the game finds itself on the screen:  Pointed now = PointAtVehicle(world, ask, kind, id);
//     a box was pulled:       Ask list = ListOf(ask, InBox(world, ask, inside), already);  open it, when it holds something.
#pragma once
#include "rvui/tools.h"
#include "rvui/vehicles.h"

namespace rvui {

struct Pointed {
	std::string name;                      ///< "Marlcote North". Empty: nothing that a click would open.
	std::string more;                      ///< One short sentence, such as where a train is going.
	uint8_t company = 0;                   ///< Whose it is. 0: of nobody, or of the player who asks.
	std::vector<Mark> marks;               ///< Its outline on the land. None for a vehicle: the game knows better where that is in this picture.
	std::optional<Ask> opens;
	Vec2 p;                                ///< For a camera that goes there.
	explicit operator bool() const { return !this->name.empty(); }
};
Pointed PointAt(const rv::World &w, const Ask &ask, Vec2 p, double reach = 0); ///< Reach: metres beside a thing that still count, more when the camera is far away.
Pointed PointAtVehicle(const rv::World &w, const Ask &ask, Kind kind, uint32_t id);
/** The words beside the mouse. */
Preview Words(const Pointed &pointed, const Ask &ask, const rv::World &w);

/** Own vehicles outside depots that are in the box. @param inside Whether a place in metres is seen in it. */
std::vector<uint64_t> InBox(const rv::World &w, const Ask &ask, const rv::SafeFunction<bool(rv::Vec3)> &inside);
/** The list of vehicles with these chosen. @param open One that is open already: they are added to its own. @param turn One that is chosen already is no longer chosen, for a click with a held key. */
Ask ListOf(const Ask &ask, const std::vector<uint64_t> &keys, const Ask *open = nullptr, bool turn = false);

} // namespace rvui
