// Riverfold: one side of a house, for the makers of walls.
#pragma once
#include "kit.h"

namespace rv::art {

constexpr double THICK = .3; ///< Of walls. Thinner ones would let light through.

struct Hole { double s0, s1, z0, z1; };
struct Span { double from, to; };

/** One side of a volume, seen from outside. s runs from left to right and z up, from the ground floor. */
class Side {
public:
	Side(const Plan &plan, int volume, int side) : v(plan.volumes[volume]), side(side)
	{
		const V3 mid{(v.x0 + v.x1) / 2, (v.y0 + v.y1) / 2, 0};
		const V3 at[] = {{v.x1, mid.y, 0}, {mid.x, v.y1, 0}, {v.x0, mid.y, 0}, {mid.x, v.y0, 0}};
		this->frame.o = at[side];
		this->frame = this->frame.Turned(side * Pi / 2);
		this->half = (side % 2 == 0 ? v.y1 - v.y0 : v.x1 - v.x0) / 2;
		const bool gable = (side % 2 == 0 && v.roof == Volume::Roof::AlongX) || (side % 2 == 1 && v.roof == Volume::Roof::AlongY);
		this->pitch = gable ? v.pitch : 0;
		for (const Slot &slot : plan.slots) {
			const V3 size = OpeningSize(slot.kind);
			/* A passage for coaches also goes through the walls behind it. */
			if ((slot.volume != volume && slot.kind != Slot::Kind::CoachGate) || slot.side != side || size.z == 0) continue;
			const double s = Dot(slot.at - this->frame.o, this->frame.y);
			this->holes.push_back({s - size.y / 2, s + size.y / 2, slot.at.z, slot.at.z + size.z});
		}
		std::sort(this->holes.begin(), this->holes.end(), [](const Hole &a, const Hole &b) { return a.s0 < b.s0; });
	}

	const Volume &v;
	const int side;
	Frame frame;
	double half, pitch;
	std::vector<Hole> holes;

	double Top() const { return this->v.z1 + this->half * this->pitch; }
	double TopAt(double s) const { return this->v.z1 + std::max(0.0, this->half - std::abs(s)) * this->pitch; }

	/** Parts of the wall without openings, everywhere between two heights. */
	std::vector<Span> Free(double z0, double z1, double margin = 0) const
	{
		const double reach = this->pitch > 0 && z1 > this->v.z1 ? this->half - (z1 - this->v.z1) / this->pitch : z1 > this->v.z1 + 1e-6 ? -1 : this->half;
		std::vector<Span> out;
		double from = -reach;
		for (const Hole &h : this->holes) {
			if (h.z1 + margin <= z0 || h.z0 - margin >= z1) continue;
			if (h.s0 - margin > from) out.push_back({from, std::min(reach, h.s0 - margin)});
			from = std::max(from, h.s1 + margin);
		}
		if (reach > from) out.push_back({from, reach});
		return out;
	}
};


/* ---- Walls and roofs of the north and of the toy world. A roof plane is as in TilePlane. ---- */

void LogWall(Shape &s, const Side &w, Random &r);
void BlockWall(Shape &s, const Side &w, Random &r);
void CakeWall(Shape &s, const Side &w, Random &r);
/** Wooden shingles or slate for the north; round scales or icing for the toy world. */
void ClimePlane(Shape &s, V3 a, V3 b, V3 c, V3 d, bool toy, Cover cover, Random &r);
void ClimeRidge(Shape &s, V3 a, V3 b, bool toy, Cover cover, Random &r);
/** Dry grass in thick layers. */
void Thatch(Shape &s, V3 a, V3 b, V3 d, Random &r);

} // namespace rv::art
