// Riverfold: how a map is made. Only for the files map_*.cpp.
#pragma once
#include "rv/map.h"

namespace rv {

constexpr double RIVER_BANK = 60; ///< How far a river shapes the land beyond its water.
constexpr uint8_t LAND = 0, SEA = 1, MOUTH = 2; ///< MOUTH: water leaves the map here.

/** A grid during the making of the land. */
struct Level {
	int w = 0, h = 0;
	double cell = 0;
	std::vector<float> z, rise, coast, filled, water; ///< water: how much flows here, in square kilometres of land above.
	std::vector<uint8_t> kind;
	std::vector<int> to, order;                       ///< Where the water goes, and all points from the mouths up.
};

class MapMaker {
public:
	explicit MapMaker(MapPlan &plan) : plan(plan) {}
	Level land;

	void Begin();
	void FitSea();
	void ChooseInflows();
	bool MakeLand(const Parallel &parallel, const MapProgress &progress);
	void PictureLand(const Parallel &parallel);
	void DigLakes();
	void FillLakes();
	void DrawRivers();
	void ShapeValleys();
	void Finish(const Parallel &parallel);
	void PlaceTowns(const Parallel &parallel);
	void PlaceSites();
	void PlaceLandmarks();

private:
	struct Inflow { Vec2 p; double water; };
	MapPlan &plan;
	Random random;
	uint32_t seed = 0, warp = 0;
	double side = 0, peak = 0, sea_reach = 0, ragged = 1;
	uint8_t sides = 0;
	std::vector<Inflow> inflows;
	Vec2 way_out;

	Vec2 At(const Level &l, int at) const { return {this->plan.corner.x + (at % l.w) * l.cell, this->plan.corner.y + (at / l.w) * l.cell}; }
	double Coast(double x, double y) const;
	double Rise(double x, double y, double coast) const;
	bool Leaves(double x, double y) const;
	void Setup(Level &l, int cell, const Parallel &parallel);
	void Flood(Level &l, bool keep_filled);
	void Gather(Level &l) const;
	void Creep(Level &l, const Parallel &parallel);
	void Wear(Level &l, int times, double steepest, int soft, const Parallel &parallel);
	static void Spread(std::vector<float> &d, int w, int h, double cell, double most);
	int LakesAround(Vec2 p) const;
	double LakeNear(Vec2 p) const;
	void AddTown(TownPlace town);
};

} // namespace rv
