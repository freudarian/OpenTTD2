// Riverfold: hulls of ships, and what stands on their decks. Not for the game itself.
#pragma once
#include "hull.h"

namespace rv::art {

namespace ship {
	inline const Paint Livery = Made(Surface::Metal, 0xFFFFFF, .42, true), White = Made(Surface::Metal, 0xF8F3E6, .42), Trim = Second(White), Below = Made(Surface::Metal, 0xB0432F, .6), Black = Made(Surface::Metal, 0x2B2C31, .5), Teak = Made(Surface::Wood, 0xC99A63, .75), Rust = Made(Surface::Metal, 0xA85F48, .75), Sea = Made(Surface::Metal, 0x5E8F78, .7), Buff = Made(Surface::Metal, 0xE9B65A, .45), Orange = Made(Surface::Plain, 0xF07A2C, .5), Dark = Made(Surface::Plain, 0x1B1A1C, .95), Grey = Made(Surface::Metal, 0x8E979C, .5), Rope = Made(Surface::Cloth, 0xCDB183, .9);
}

/** The body of a ship. z = 0 is the water, x points to the bow and y to the left. All in metres. */
class Keel {
public:
	double length, beam, draught;
	double edge;                       ///< Top of its side in the middle, above the water.
	double bow = 1, stern = .5;        ///< How much higher the edge is at both ends.
	double rake = 1.5, over = 1.2;     ///< How far the ends lean out from the keel to the edge.
	double fore = 12, aft = 9;         ///< Length of the parts that get narrow.
	double closed = 1;                 ///< 1: the stern ends round. Less: it is cut off, and this part of the width is gone there.
	double wall = .7;                  ///< The deck lies this far below the edge.
	double full = 0;                   ///< 0 sharp to 1 blunt.

	double Edge(double x) const;
	double Deck(double x) const { return this->Edge(x) - this->wall; }
	double Half(double x, double z) const;
	V3 On(double x, double z, double k, double lift = 0) const; ///< On its side, `k` 1 on the left.
	V3 Out(double x, double z, double k) const;
	struct Look { Paint below = ship::Below, line = ship::White, body = ship::Livery, top = ship::White, deck = ship::Teak; double boot = .3, line_high = .22, top_high = .35; };
	void Skin(Shape &s, const Look &look) const;
	/** A higher part, from x0 to x1, with its own deck. It may reach an end. */
	void Raise(Shape &s, double x0, double x1, double high, const Paint &body, const Paint &deck, const Paint &wall) const;
	void Porthole(Shape &s, double x, double z, double r = .20) const; ///< On both sides.
	void Strake(Shape &s, double x0, double x1, double under, double thick, const Paint &paint) const; ///< Ledge along the side, `under` the edge.
	/** Points along the edge of the deck, from x0 to x1, for a rail. */
	std::vector<V3> Border(double x0, double x1, double k, double inset, double up) const;
private:
	double Front(double z) const;
	double Back(double z) const;
	double Part(double z) const;
};

void Railing(Shape &s, std::span<const V3> path, double high, const Paint &paint, int bars = 3, bool ends = true); ///< `ends`: posts at both ends.
/** Rails on both sides of the deck, closed at the front or at the back. `up` is above the edge. */
void DeckRails(Shape &s, const Keel &k, double x0, double x1, double up, double high, const Paint &paint);

struct House {
	double x0, x1, half, z, high = 2.6, round = .5;
	double window = 1.6, wide = .9, tall = .9, sill = 1.0; ///< Distance between windows, and their size. 0: none.
	bool holes = false;       ///< Round windows.
	bool front = true;        ///< Windows at the front, too.
	bool doors = true;        ///< At its back, on both sides.
	Paint body = ship::White, roof = ship::Teak, frame = ship::White;
	double lip = .25;         ///< How far its roof sticks out.
};
/** A house on a deck. Its roof is `high` + .12 above its foot, and can carry the next one. */
void DeckHouse(Shape &s, const House &h);
/** The place from which the ship is steered: large windows all around that lean out. */
void Bridge(Shape &s, double x0, double x1, double half, double z, double high, double wing, const Paint &body);

void Funnel(Shape &s, V3 at, double r, double high, double lean, double flat, bool modern = false); ///< `flat`: its width as a part of its length.
void Mast(Shape &s, V3 at, double high, double r, const Paint &paint, bool lamp = true);
void Stay(Shape &s, V3 a, V3 b); ///< Rope.
void Pennants(Shape &s, V3 a, V3 b, int many); ///< Small flags on a rope.
void ShipFlag(Shape &s, V3 at, double high, double size); ///< Company flag at the stern.
void LifeBoat(Shape &s, V3 at, double length, bool covered, double k); ///< With the arms that carry it.
void LifeRing(Shape &s, V3 at, double yaw, double r = .33); ///< Looks along x after turning.
void Vent(Shape &s, V3 at, double r, double high, double yaw);
void Hatch(Shape &s, double x0, double x1, double half, double z, double high, const Paint &paint); ///< Open, dark inside. Its floor is at z + .06.
void Winch(Shape &s, V3 at, double yaw, double size);
void Bitts(Shape &s, V3 at, double yaw, double size); ///< Two posts for ropes.
void Anchor(Shape &s, const Keel &keel, double x, double z, double size);
void DeckStairs(Shape &s, V3 low, V3 high, double wide, const Paint &paint);
void SeatedRow(Shape &s, V3 at, double half, double way, Random &r); ///< Bench along y, with its seats for who comes on board.
void Tyres(Shape &s, const Keel &keel, double x0, double x1, double step, double z);
/** Four long bars with thin ones between them. `side` is the way of its width. */
void Lattice(Shape &s, V3 a, V3 b, V3 side, double w0, double w1, double bar, const Paint &paint);
void Pots(Shape &s, V3 at, int many, double step, Random &r); ///< Flowers in a row along x.

/* Parts of ship_models.cpp that ship_new.cpp uses too. */
struct ShipPlan;
namespace shipyard {
	void Funnels(Shape &s, const ShipPlan &p);
	void RadarFoot(Shape &s, V3 top, double low);
	void Bows(Shape &s, const Keel &k, double x, double size, double up);
	void SunDeck(Shape &s, double x0, double x1, double half, double z, Random &r);
	void HouseRails(Shape &s, double x0, double x1, double half, double z, bool front, bool back, double high);
	Painting OnHull(const Keel &k, double step);
	void DepthMarks(Shape &s, const Painting &side, double x, double z0, double z1);
	void PilotDoor(Shape &s, const Painting &side, double x, double z);
	void Derrick(Shape &s, double x, double z, double high, double reach, double half, bool both);
	void SternHouse(Shape &s, double x0, double x1, double half, double z, int floors, double high, double wing, const Paint &roof, bool holes);
	void DeckPipes(Shape &s, double x0, double x1, double z, double half, double q, int many);
	void TankLids(Shape &s, double x0, double x1, double y, double z, double r, int many);
	void Catwalk(Shape &s, double x0, double x1, double y, double z, double foot);
}

} // namespace rv::art
