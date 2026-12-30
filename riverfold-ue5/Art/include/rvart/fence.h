// Riverfold: fences beside a track through fields, and loose rocks on the land. Only how they look: the rules say where.
#pragma once
#include "rvart/safe.h"
#include "street.h"
#include "yard.h"

namespace rv::art {

/** A fence that follows the ground: posts at the points of `line`, which are about 4 m apart, and wires or rails between them. Always the same for the same seed. */
std::vector<Placement> BuildTrackFence(const std::vector<V3> &line, uint64_t seed, Clime clime);

/** One side of a road outside towns: hedges, walls, rows of trees and wild grass along a country road, trees and lamps along an avenue, and rails along a highway. */
struct VergeArt {
	enum class Kind : uint8_t { Country, Avenue, Highway } kind = Kind::Country;
	SafeFunction<Frame(double s)> along; ///< Where the road with its strip ends, x away from it and y along it, at the height of the road.
	double length = 0, strip = 1.2;      ///< Metres, and how wide the strip beside the asphalt is.
	uint64_t seed = 0;                   ///< Of the road: both sides get the same rows of trees.
	int side = 0;                        ///< 0 or 1.
	int year = 1900;
	Clime clime = Clime::Mild;
	bool dry = true;                     ///< Only for Hot, as in WorksArt.
	bool lit = false;                    ///< Lamps along a highway: near a town.
	SafeFunction<double(double x, double y)> ground; ///< Height of the land. Empty: that of the road.
	SafeFunction<bool(double x, double y, double room)> taken; ///< Another road, a track, water, a building, a tree or a field's gate is less than `room` away. Empty: all is free.
};
std::vector<Placement> BuildVerge(const VergeArt &art);
std::vector<Placement> SampleVerges(Shape &body, Clime clime, int year); ///< A country road, an avenue and a highway beside each other.

struct RockArt {
	enum class Kind : uint8_t { Boulder, Group, Ledge } kind = Kind::Boulder; ///< In the order of rv::Stone::Kind.
	V3 at;
	double size = 1, turn = 0;   ///< Metres across, and radians.
	uint64_t seed = 0;
	Clime clime = Clime::Mild;
	bool dry = true;             ///< Only for Hot, as in WorksArt.
	SafeFunction<double(double x, double y)> ground; ///< Height of the land. Empty: flat.
};
/** A rock that lies in the ground and leans with it, with small stones and a few plants around it. */
void PutRock(const RockArt &rock, std::vector<Placement> &out);

std::vector<Placement> SampleFences(Shape &body); ///< The four climates beside each other.

} // namespace rv::art
