// Riverfold: trees that grow, die and sow new ones.
//
// Nearly all trees follow from the map and the month alone, so they take no memory and no time.
// Only squares where somebody planted or felled trees are kept, and only there trees sow new ones.
#pragma once
#include "rv/map.h"
#include "rv/paged.h"
#include "rv/safe.h"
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
	static constexpr int PATCHES = 2 * REGION_HALF / int(PATCH) + 1, MANY = PATCHES * PATCHES; ///< Along one side of the region, and in all.
	static constexpr int GROWN = 15 * 12;       ///< Months until a tree sows and counts as wood.
	/** Whether a tree may stand here: no road, track, house or water. */
	using Free = SafeFunction<bool(Vec2)>;

	explicit Woods(std::shared_ptr<const MapPlan> map);

	int32_t month = 0;     ///< Since the start of the game.
	bool spreads = true;   ///< A setting of the player.

	/** All trees in a rectangle, up to but not including high. Safe on any thread as long as nobody changes the woods: work on a copy. */
	std::vector<Tree> In(Vec2 low, Vec2 high) const;
	int Count(Vec2 middle, double radius, bool only_grown = false) const;
	int About(Vec2 middle, double radius) const; ///< About how many grown trees, five times quicker: it looks at one spot in five.

	/** Plants trees where there is room. @p thick is 1 to 100. Gives the number of trees. */
	int Plant(Vec2 middle, double radius, TreeKind kind, int thick, const Free &free);
	/** One tree at each of these places, all of one kind. A tree that grew in the way makes room. Trees in a row don't sow, and an old one is replaced. */
	int PlantRow(const std::vector<Vec2> &places, TreeKind kind, const Free &free);
	/** Fells trees in a circle, at most @p most, the nearest first. Gives the number. */
	int Fell(Vec2 middle, double radius, int most = 1 << 30, bool only_grown = false);
	/** Fells all trees for which gone(place) is true, in a rectangle. Gives the number. */
	int Clear(Vec2 low, Vec2 high, const SafeFunction<bool(Vec2)> &gone);

	/** The same for a road or track: trees closer than @p reach to one of these points. The points lie at most 3 m apart. */
	int CountAlong(const std::vector<Vec2> &line, double reach) const;
	int ClearAlong(const std::vector<Vec2> &line, double reach);

	void NextMonth(const Free &free, int part = 0, int parts = 1); ///< The month begins with part 0. The other parts can come in later steps.
	size_t Patches() const { return this->Kept().size(); }
	uint64_t Digest() const;
	template <class S, class A> static void Fields(S &s, A &a)
	{
		/* In a save stands only what is kept, each with its number. */
		a(s.month, s.spreads);
		if constexpr (std::is_const_v<S>) { const std::map<int, PatchPtr> kept = s.Kept(); a(kept); return; }
		else {
			std::map<int, PatchPtr> kept;
			a(kept);
			s.patches.clear();
			s.patches.resize(MANY);
			for (auto &[id, patch] : kept) if (id >= 0 && id < MANY) s.patches.Change(size_t(id)) = std::move(patch); // A number outside the map, in a damaged file, is nobody's patch.
		}
	}

private:
	static constexpr uint8_t ROW = 3;
	struct Own {
		/** Without a tree nothing else counts. */
		template <class S, class A> static void Fields(S &s, A &a)
		{
			uint8_t both = uint8_t(s.kind * 4 + s.state);
			a(both);
			if constexpr (!std::is_const_v<S>) { s.kind = both / 4; s.state = both % 4; }
			if (s.state) a(s.born);
			if (s.state == ROW) a(s.x, s.y);
		}
		int32_t born = 0;
		uint8_t kind = 0, state = 0; ///< state 0: no tree, 1: it was there, 2: planted, or a child of a planted one, 3: in a row.
		uint8_t x = 0, y = 0;        ///< Only in a row: where it stands in its spot, in steps of 5 cm.
		bool operator==(const Own &) const = default;
	};
	using Patch = std::array<Own, SIDE * SIDE>;
	using PatchPtr = std::shared_ptr<const Patch>;

public:
	/** What one command did to a patch. Without a patch the trees follow from the map. */
	struct Change { int patch; PatchPtr before, after; };
	/** From now on every change is also written here, to undo it later. Null to stop. */
	void Log(std::vector<Change> *where) { this->log = where; }
	/** Takes changes back. Spots that changed again after them stay as they are now. */
	void Undo(const std::vector<Change> &changes);

private:
	std::vector<Change> *log = nullptr;

	std::shared_ptr<const MapPlan> map;
	Paged<PatchPtr> patches;         ///< One place for each patch of the region. Null: its trees follow from the map. A patch never changes once it is in here, so copies of the woods are cheap.
	std::map<int, PatchPtr> Kept() const;

	Vec2 Place(int i, int j) const;
	Vec2 Where(int i, int j) const; ///< Where its tree stands, or would grow.
	int Life(int i, int j) const;
	double Chance(Vec2 p, Ground &ground) const;
	TreeKind Choose(Vec2 p, const Ground &ground, double luck) const;
	Own Natural(int i, int j) const;
	Own At(int i, int j) const;
	std::shared_ptr<Patch> Open(int patch) const;
	void Put(int i, int j, Own now);
	void Set(int patch, PatchPtr now);
	std::vector<std::pair<int, int>> Along(const std::vector<Vec2> &line, double reach) const;
};

/** Bare earth where somebody built or dug. Grass comes back in some months. */
class Scars {
public:
	static constexpr int CELL = 8, MONTHS = 10;
	/** Every place in the rectangle for which dug(place) is true becomes bare. */
	void Mark(Vec2 low, Vec2 high, int32_t month, const SafeFunction<bool(Vec2)> &dug);
	/** Along a road or track, up to @p reach from these points. */
	void MarkAlong(const std::vector<Vec2> &line, double reach, int32_t month);
	double At(double x, double y, double month) const; ///< From 1 (bare) to 0 (grass). The month may lie between two whole ones.
	struct Change { int32_t cell, before, after; };    ///< Months. Before is NEVER when the cell was green.
	static constexpr int32_t NEVER = -1000000;
	void Log(std::vector<Change> *where) { this->log = where; } ///< As for Woods.
	void Undo(const std::vector<Change> &changes);
	void NextMonth(int32_t month);                     ///< Forgets what is green again.
	size_t Cells() const { return this->cells.size(); }
	uint64_t Digest() const;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.cells); }

private:
	std::vector<Change> *log = nullptr;
	void Set(int32_t cell, int32_t month);
	std::map<int32_t, int32_t> cells; ///< Square of 8 m, and the month in which it was dug.
};

} // namespace rv
