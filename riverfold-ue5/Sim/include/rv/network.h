// Riverfold: curved roads with real crossings, and a railway with one train.
#pragma once
#include "rv/terrain.h"

namespace rv {

struct Vertex { Vec3 p; double u, v; };                       ///< On asphalt u is the distance from the middle and v the distance along. On crossings u is 100.
struct Surface { std::vector<Vertex> vertices; std::vector<uint32_t> indices; }; ///< Triangles turn from x to y, seen from above.

struct RoadNode { Vec2 p; double z = 0; };
struct Road {
	int a, b;
	Vec2 tangent_a, tangent_b;    ///< Both point away from their node, into the road.
	std::vector<Vec2> line;       ///< From a to b, with points of equal distance.
	std::vector<double> z;
	double length = 0, cut_a = 0, cut_b = 0; ///< The crossings take the first and last part.
};

class RoadNetwork {
public:
	static constexpr double HALF = 4.0, PAVEMENT = 2.4, KERB = 0.14;
	std::vector<RoadNode> nodes;
	std::vector<Road> roads;
	Surface asphalt, pavement;

	int AddNode(Vec2 p) { this->nodes.push_back({p}); return int(this->nodes.size()) - 1; }
	void AddRoad(int a, int b, Vec2 direction_a, Vec2 direction_b) { this->roads.push_back({a, b, direction_a, direction_b, {}, {}}); }
	void Build(const Terrain &land); ///< Works out lines, heights, crossings and surfaces.
	std::vector<Corridor> Corridors() const;
	double Distance(Vec2 p) const;   ///< To the middle of the nearest road.
};

/** A closed railway. */
class Railway {
public:
	std::vector<Vec3> line;  ///< Points STEP apart, and the first again at the end.
	static constexpr double STEP = 1.0;
	double length = 0;
	double steepest = 0, tightest = 1e9;

	void Build(const std::vector<Vec2> &through, const Terrain &land);
	Vec3 At(double s) const;
	Vec2 Direction(double s) const;
	Corridor GetCorridor() const { return {this->line, 3.2, 0.55, true}; }
};

/** A locomotive with three wagons. Each vehicle stands on two bogies that follow the track. */
struct Train {
	static constexpr int VEHICLES = 4;
	static constexpr double SPACING = 15.5, BOGIES = 9.0;
	double s = 0, speed = 0;
	void Step(const Railway &track, double seconds);
	void Place(const Railway &track, int vehicle, Vec3 &front, Vec3 &back) const;
};

/** The region of the first speed test. */
struct Region {
	Terrain land;
	RoadNetwork roads;
	Railway railway;
	Train train;
	Vec2 town;
	Region(uint32_t seed, const Parallel &parallel);
};

struct Plant { Vec3 p; float turn, size; uint8_t kind; };       ///< Kinds: 0 round, 1 tall, 2 pine, 3 bush.
struct House { Vec3 p; float turn, size; uint8_t kind; };
std::vector<Plant> PlantsIn(const Region &region, int x0, int y0, int size); ///< Safe on any thread.
std::vector<House> HousesAlong(const Region &region);

} // namespace rv
