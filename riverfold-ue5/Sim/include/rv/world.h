// Riverfold: the whole state of a game. It changes in two ways only: by commands, in order, and by steps of 1/20 s.
// The same start, commands and steps give the same world on every computer. See Docs/borders.md.
#pragma once
#include "rv/network.h"
#include "rv/woods.h"
#include <deque>
#include <variant>

namespace rv {

/** A locomotive with three wagons. Each vehicle stands on two bogies that follow the track. */
struct Train {
	static constexpr int VEHICLES = 4;
	static constexpr double SPACING = 15.5, BOGIES = 9.0, LENGTH = VEHICLES * SPACING;
	struct Part { uint32_t edge; bool forward; };
	std::deque<Part> path;  ///< The track below the train, and the track ahead that it has chosen.
	double head = 0;        ///< Front of the train, from the start of the path.
	double speed = 0;
	bool pushing = false;   ///< The locomotive is at the back.
	int wait = 0;
	Random random;

	void Step(const Network &net);
	void Place(const Network &net, int vehicle, double behind, Vec3 &front, Vec3 &back) const; ///< @param behind Metres before the present place, to show what lies between two steps.
};

struct Sculpt {
	Brush brush = Brush::Raise;
	int32_t x = 0, y = 0;         ///< Millimetres.
	int32_t radius = 0;           ///< Millimetres.
	int32_t strength = 1000;      ///< 1000 is normal.
	int32_t microseconds = 0;     ///< How long the brush is used.
	int32_t level = 0;            ///< Millimetres, for Brush::Flatten.
	uint32_t stroke = 0;          ///< Commands with the same number are undone together.
};
struct Build { Draft draft; };
struct Remove { int32_t x = 0, y = 0; };      ///< The nearest road, track or house. Millimetres.
struct PlaceTrain { int32_t x = 0, y = 0; };  ///< Puts the train of the player on a track.
struct Undo {};
struct PlantTrees {
	int32_t x = 0, y = 0, radius = 0;           ///< Millimetres.
	TreeKind kind = TreeKind::Mix;
	int32_t thick = 100;                        ///< 1 to 100.
};
struct FellTrees { int32_t x = 0, y = 0, radius = 0; }; ///< Millimetres.

struct Command { uint8_t player = 0; std::variant<Sculpt, Build, Remove, PlaceTrain, Undo, PlantTrees, FellTrees> what; };

struct Result {
	bool ok = false;
	std::string message;       ///< Why not, for the player.
	std::vector<int> tiles;    ///< Land that changed, as numbers for TileRect().
	int64_t cost = 0;          ///< Cents.
	Vec3 end;                  ///< The end of a new road or track, to go on from there.
};

class World {
public:
	static constexpr double STEP = 0.05;
	static constexpr int MONTH = 1522;       ///< Steps in a month: a year lasts about 15 minutes.
	static constexpr int64_t PLANT_PRICE = 2500; ///< Cents for one tree.
	Terrain land;
	std::vector<Train> trains;  ///< The first one belongs to the region, the others to players.
	Vec2 town;
	uint64_t tick = 0;
	int64_t spent = 0;          ///< Cents.

	World(uint32_t seed, const Parallel &parallel);     ///< The test region, with a town and a railway. It never changes, to compare speed.
	explicit World(std::shared_ptr<const MapPlan> map); ///< A new map, without roads.
	Result Do(const Command &command, const Parallel &parallel);
	void Step();
	uint64_t Digest() const;    ///< A fingerprint of everything. Equal worlds have equal fingerprints.

	NetworkPtr Net() const { return this->net; }          ///< Take a copy of the pointer before using it on another thread.
	HousesPtr Houses() const { return this->houses; }
	std::shared_ptr<const MapPlan> Map() const { return this->map; } ///< Null in the test region.
	std::shared_ptr<const Woods> Trees() const;           ///< Null in the test region. Ask on the thread of the game, then read it on any thread.
	const Scars &Bare() const { return this->scars; }     ///< Bare earth. Its month is Trees()->month.

private:
	struct Past {
		std::vector<Woods::Change> woods;
		std::vector<Scars::Change> scars;
		uint32_t stroke = 0;
		std::vector<LandChange> land;
		NetworkPtr net_before, net_after;
		HousesPtr houses_before, houses_after;
		int64_t cost = 0;
	};
	std::shared_ptr<const MapPlan> map;
	uint64_t map_digest = 0;
	std::unique_ptr<Woods> woods;                        ///< Only on a new map.
	mutable std::shared_ptr<const Woods> woods_copy;     ///< For other threads. Empty after a change.
	Scars scars;
	NetworkPtr net;
	HousesPtr houses;
	std::map<uint8_t, std::deque<Past>> past;
	std::map<uint8_t, size_t> train_of;

	Result Run(uint8_t player, const Sculpt &c, const Parallel &parallel);
	Result Run(uint8_t player, const Build &c, const Parallel &parallel);
	Result Run(uint8_t player, const Remove &c, const Parallel &parallel);
	Result Run(uint8_t player, const PlaceTrain &c, const Parallel &parallel);
	Result Run(uint8_t player, const Undo &c, const Parallel &parallel);
	Result Run(uint8_t player, const PlantTrees &c, const Parallel &parallel);
	Result Run(uint8_t player, const FellTrees &c, const Parallel &parallel);
	bool FreeForTree(Vec2 p) const;
	void NextMonth();
	void Remember(uint8_t player, Past &&past);
	bool TrainOn(uint32_t edge) const;
	void MakeRegion(const Parallel &parallel);
};

struct Plant { Vec3 p; float turn, size; uint8_t kind; };       ///< Kinds: 0 round, 1 tall, 2 pine, 3 bush.
std::vector<Plant> PlantsIn(const Terrain &land, const Network &net, int x0, int y0, int size); ///< The test region. Safe on any thread.
/** Trees on a new map. The kind is a TreeKind. Dying trees have no leaves. Safe on any thread. */
struct GrownPlant { Vec3 p; float turn, size; TreeKind kind; bool dying; };
std::vector<GrownPlant> PlantsIn(const Terrain &land, const Woods &woods, int x0, int y0, int size);
/** The nearest of the four first shapes: 0 round, 1 tall, 2 pine, 3 bush. For as long as a kind has no model of its own. */
uint8_t SimpleShape(TreeKind kind);

} // namespace rv
