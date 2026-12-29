// Riverfold: what is built in. Only the catalog (addon.cpp) reads these. Everybody else asks for the catalog.
#pragma once
#include "rv/addon.h"

namespace rv {

const std::vector<TrainModel> &OwnTrains();
const std::vector<RoadModel> &OwnRoads();
const std::vector<ShipModel> &OwnShips();
const std::vector<PlaneModel> &OwnPlanes();
const CargoSpec &OwnCargo(Cargo kind);     ///< Also NOTHING.
bool OwnTownTakes(Cargo kind);
const WorksSpec &OwnWorks(Works kind);
const BuildingSpec &OwnHouse(BuildingKind kind);
const BridgeSpec &OwnBridge(BridgeKind kind);
const RailSpec &OwnRail(Rail rail);

} // namespace rv
