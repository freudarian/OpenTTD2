// Riverfold: the windows for vehicles of every kind. See Docs/windows.md.
#pragma once
#include "rvui/sheet.h"

namespace rvui {

/** Ask::kind. Numbers of vehicles are unique only within one kind. */
enum class Kind : uint8_t { All, Train, Road, Ship, Plane, COUNT };
inline uint64_t KeyOf(Kind kind, uint32_t id) { return uint64_t(kind) << 32 | id; } ///< Of a row with a vehicle.
inline uint32_t IdOf(uint64_t key) { return uint32_t(key); }
inline Kind KindOf(uint64_t key) { return Kind(key >> 32); }

/** The list of vehicles. Ask::kind: which ones. Ask::filter: 0 a FleetState; 1 one more than a rv::Cargo, -1 nothing, -2 any freight; 2 a group, -1 in none; 3 a station where they stop; 4 a depot and 5 a waypoint in their orders; 6 a list of orders that they share; 7 one row for each list of orders. 2, 4, 5 and 6 only with one kind. Ask::other: another company, to look at only. */
enum class FleetState : uint8_t { Any, Trouble, Losing, Inside, Stopped, Old, Waiting, Jammed, COUNT };
Sheet MakeFleet(const rv::World &world, const Ask &ask);
Sheet MakeVehicle(const rv::World &world, const Ask &ask); ///< One vehicle: Ask::kind and Ask::about.
/** A depot, shipyard or hangar: Ask::kind and Ask::about. About 0: a list of all of them. Ask::picked: wagons, by RailCar::id. Click on wagons, and then on the place where they must go. */
Sheet MakeShed(const rv::World &world, const Ask &ask);
Sheet MakeShop(const rv::World &world, const Ask &ask);    ///< To buy in the depot Ask::about. Ask::other: the train that new wagons go into, or 0.
Sheet MakeGroups(const rv::World &world, const Ask &ask);  ///< Ask::kind.
Sheet MakeReplace(const rv::World &world, const Ask &ask); ///< Renewal, replacement and service. Ask::kind, and the group in Ask::filter 0.
Sheet MakeTimes(const rv::World &world, const Ask &ask);   ///< Timetable and distances: Ask::kind and Ask::about, a vehicle.
Sheet MakeOrders(const rv::World &world, const Ask &ask);  ///< Where it goes: Ask::kind and Ask::about, a vehicle. Ask::other: one more than the place of the chosen order, or 0.
Sheet MakeModels(const rv::World &world, const Ask &ask);  ///< Offers of makers, names of models, and hiding them. Ask::kind.

const std::vector<Maker> &VehicleWindows();

} // namespace rvui
