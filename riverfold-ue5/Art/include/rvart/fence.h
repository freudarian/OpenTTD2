// Riverfold: fences beside a track through fields, and loose rocks on the land. Only how they look: the rules say where.
#pragma once
#include "rvart/safe.h"
#include "street.h"
#include "yard.h"

namespace rv::art {

/** A fence that follows the ground: posts at the points of `line`, which are about 4 m apart, and wires or rails between them. Always the same for the same seed. */
std::vector<Placement> BuildTrackFence(const std::vector<V3> &line, uint64_t seed, Clime clime);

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
