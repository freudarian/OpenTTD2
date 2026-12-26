// Riverfold: the exact shapes of roads and crossings. They follow from the network, so they are never saved.
#pragma once
#include "rv/network.h"

namespace rv {

struct Vertex { Vec3 p; double u, v; };                       ///< On asphalt u is the distance from the middle and v the distance along. On crossings u is 100.
struct Surface { std::vector<Vertex> vertices; std::vector<uint32_t> indices; }; ///< Triangles turn from x to y, seen from above.

struct RoadSurface { Surface asphalt, pavement, deck; };      ///< The deck is the body of a bridge.
void AddRoad(RoadSurface &out, const Edge &road);
void AddCrossing(RoadSurface &out, const Network &net, uint32_t node);

} // namespace rv
