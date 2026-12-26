// Riverfold: trees that grow, die and sow new ones.
//
// Nearly all trees follow from the map and the month alone, so they take no memory and no time.
// Only squares where somebody planted or felled trees are kept, and only there trees sow new ones.
#pragma once
#include "rv/map.h"
#include <map>

namespace rv {

enum class TreeKind : uint8_t { Round, Tall, Pine, Bush, Willow, Spruce, Birch, Palm, Acacia, Cactus, Jungle, Lolly, Cone, COUNT, Mix = 255 };

struct Tree {
	Vec2 p;
	TreeKind kind;
	float size;       ///< 0.12 for a young one to about 1.2.
	float turn;       ///< In radians.
	int32_t age;      ///< Months.
	bool dying;       ///< In its last years: bare branches.
};

class Woods {
public:
	static constexpr int SPOT = 9;              ///< Each tree has its own square of 9 m.
	static constexpr int SIDE = 8;              ///< Spots along one side of a patch.
	static constexpr double PATCH = SPOT * SIDE;
	static constexpr int GROWN = 15 * 12;       ///< Months until a tree sows and counts as wood.
	/** Whether a tree may stand here: no road, track, house or water. */
	using Free = std::function<bool(Vec2)>;

	explicit Woods(std::shared_ptr<const MapPlan> map) : map(std::move(map)) {}

	int32_t month = 0;     ///< Since the start of the game.
	bool spreads = true;   ///< A setting of the player.

	/** All trees in a rectangle, up to but not including high. Safe on any thread as long as nobody changes the woods: work on a copy. */
	std::vector<Tree> In(Vec2 low, Vec2 high) const;
	int Count(Vec2 middle, double radius, bool only_grown = false) const;

	/** Plants trees where there is room. @p thick is 1 to 100. Gives the number of trees. */
	int Plant(Vec2 middle, double radius, TreeKind kind, int thick, const Free &free);
	/** Fells trees in a circle, at most @p most, the nearest first. Gives the number. */
	int Fell(Vec2 middle, double radius, int most = 1 << 30, bool only_grown = false);
	/** Fells all trees for which gone(place) is true, in a rectangle. Gives the number. */
	int Clear(Vec2 low, Vec2 high, const std::function<bool(Vec2)> &gone);

	void NextMonth(const Free &free);
	size_t Patches() const { return this->patches.size(); }
	uint64_t Digest() const;

private:
	struct Own { int32_t born = 0; uint8_t kind = 0, state = 0; }; ///< state 0: no tree, 1: it was there, 2: planted, or a child of a planted one.
	using Patch = std::array<Own, SIDE * SIDE>;
	using PatchPtr = std::shared_ptr<const Patch>;

	std::shared_ptr<const MapPlan> map;
	std::map<int, PatchPtr> patches; ///< Never changed once they are in here, so copies of the woods are cheap.

	Vec2 Place(int i, int j) const;
	int Life(int i, int j) const;
	double Chance(Vec2 p, Ground &ground) const;
	TreeKind Choose(Vec2 p, const Ground &ground, double luck) const;
	Own Natural(int i, int j) const;
	Own At(int i, int j) const;
	std::shared_ptr<Patch> Open(int patch) const;
	void Put(int i, int j, Own now);
};

/** Bare earth where somebody built or dug. Grass comes back in some months. */
class Scars {
public:
	static constexpr int CELL = 8, MONTHS = 10;
	/** Every place in the rectangle for which dug(place) is true becomes bare. */
	void Mark(Vec2 low, Vec2 high, int32_t month, const std::function<bool(Vec2)> &dug);
	double At(double x, double y, double month) const; ///< From 1 (bare) to 0 (grass). The month may lie between two whole ones.
	void NextMonth(int32_t month);                     ///< Forgets what is green again.
	size_t Cells() const { return this->cells.size(); }
	uint64_t Digest() const;

private:
	std::map<int32_t, int32_t> cells; ///< Square of 8 m, and the month in which it was dug.
};

} // namespace rv
