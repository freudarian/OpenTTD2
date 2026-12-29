// Riverfold: the windows for vehicles of every kind. See Docs/windows.md.
#pragma once
#include "rvui/sheet.h"

namespace rvui {

/** Ask::kind. Numbers of vehicles are unique only within one kind. */
enum class Kind : uint8_t { All, Train, Road, Ship, Plane, COUNT };
inline uint64_t KeyOf(Kind kind, uint32_t id) { return uint64_t(kind) << 32 | id; } ///< Of a row with a vehicle.
inline uint32_t IdOf(uint64_t key) { return uint32_t(key); }
inline Kind KindOf(uint64_t key) { return Kind(key >> 32); }

/** The list of vehicles. Ask::kind: which ones. Ask::filter: 0 a FleetState, 1 one more than a rv::Cargo, 2 a group, 3 a station where they stop. */
enum class FleetState : uint8_t { Any, Trouble, Losing, Inside, Stopped, Old, Waiting, COUNT };
Sheet MakeFleet(const rv::World &world, const Ask &ask);
Sheet MakeVehicle(const rv::World &world, const Ask &ask); ///< One vehicle: Ask::kind and Ask::about.

const std::vector<Maker> &VehicleWindows();

} // namespace rvui
