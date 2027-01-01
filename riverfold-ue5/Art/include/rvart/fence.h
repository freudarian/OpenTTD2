// Riverfold: fences beside a track through fields, and loose rocks on the land. Only how they look: the rules say where.
#pragma once
#include "rvart/safe.h"
#include "street.h"
#include "yard.h"
#include <utility>
#include <vector>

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

/** One side of a track outside towns and stations: a fence with gaps, tall grass, shrubs behind the fence, and a line of telegraph poles. */
struct TrackSideArt {
	SafeFunction<Frame(double s)> along; ///< The middle of the track, x to this side and y along it. The height does not matter.
	double length = 0;
	uint64_t seed = 0;
	Clime clime = Clime::Mild;
	bool dry = true;                     ///< Only for Hot, as in WorksArt.
	bool near = true;                    ///< With grass, which nobody sees from afar.
	SafeFunction<bool(double s)> poles;  ///< The line of poles is at this side there. Empty: no poles.
	SafeFunction<double(double x, double y)> ground;
	SafeFunction<bool(double x, double y, double room)> taken; ///< As in VergeArt.
	SafeFunction<bool(double x, double y)> fenced; ///< The fence of a field is there already.
};
std::vector<Placement> BuildTrackSide(const TrackSideArt &art);
/** What grows and stands between the fields that M_Land paints, in one square of the land: hedges, low walls and wild strips. Squares beside each other fit together. */
struct FieldEdgeArt {
	double x = 0, y = 0, size = 128;     ///< Its corner, a multiple of 8 m, as its size.
	Clime clime = Clime::Mild;
	bool dry = true;                     ///< Only for Hot, as in WorksArt.
	SafeFunction<double(double x, double y)> ground;
	SafeFunction<bool(double x, double y)> free; ///< The land is painted as fields there, and nothing is built.
};
std::vector<Placement> BuildFieldEdges(const FieldEdgeArt &art);
uint64_t PaintedField(double x, double y);   ///< Another number for each field of M_Land.
/** Ditches along one side of a track or a road. The land stays as it is: two low banks with a dark, often wet bottom between them make it look dug. */
struct DitchArt {
	SafeFunction<Frame(double s)> along; ///< The middle of the ditch, x away from the line and y along it. The height does not matter.
	double length = 0, half = 1;         ///< Metres, and half of its width with the banks.
	double lift = 0;                     ///< Metres that a strip lies above the land there, as beside the ballast.
	uint64_t seed = 0;
	Clime clime = Clime::Mild;
	bool dry = true;                     ///< Only for Hot: no ditches in the desert.
	SafeFunction<double(double x, double y)> ground;
	SafeFunction<bool(double x, double y, double room)> taken;
};
struct DitchPoint { V3 at, up; float across = 0, along = 0, wet = 0, there = 1; }; ///< Across: -1 to 1, 1 is away from the line. There: 0 at both ends.
struct Ditch {
	std::vector<DitchPoint> points;
	std::vector<uint32_t> triangles;     ///< Seen from above they go around to the left.
	std::vector<Placement> plants;
	std::vector<std::pair<double, double>> parts; ///< From where to where, in metres along the line.
	bool Has(double s) const { for (const auto &[a, b] : this->parts) if (s > a && s < b) return true; return false; }
};
Ditch BuildDitch(const DitchArt &art);
V3 DitchAt(const DitchPoint &p, double white = 0); ///< The colour that M_Ditch gives, without its fine noise, to draw pictures without the engine.
std::vector<Placement> SampleVerges(Shape &body, Clime clime, int year); ///< A country road, an avenue and a highway beside each other.

/** The bank beside a track or a road, where the land was cut or filled: patches of bushes, wild flowers, brambles and stones, a low wall at the foot of a steep cutting, and beside tracks small steps for workers. */
struct SlopeArt {
	SafeFunction<Frame(double s)> along; ///< Where the line with its strip ends, x away from it and y along it, at the height of the line.
	double length = 0;
	uint64_t seed = 0;
	bool track = false;                  ///< Workers have steps there.
	Clime clime = Clime::Mild;
	bool dry = true;                     ///< Only for Hot, as in WorksArt.
	SafeFunction<double(double x, double y)> ground;
	SafeFunction<bool(double x, double y, double room)> taken;
};
std::vector<Placement> BuildSlope(const SlopeArt &art);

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
