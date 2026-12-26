// Riverfold: the whole state of a game. It changes in two ways only: by commands, in order, and by steps of 1/20 s.
// The same start, commands and steps give the same world on every computer. See Docs/borders.md.
#pragma once
#include "rv/around.h"
#include "rv/economy.h"
#include "rv/network.h"
#include "rv/town.h"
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

/** One action. The company pays: several players can work for the same one. */
struct Command { uint8_t player = 0; std::variant<Sculpt, Build, Remove, PlaceTrain, Undo, PlantTrees, FellTrees, EconomyCommand, TownCommand> what; uint8_t company = 1; };

/** How a game on a new map begins. */
struct NewGame {
	std::shared_ptr<const MapPlan> map;
	Settings settings;                          ///< The climate follows from the map.
	TownRules towns;
	std::vector<std::pair<Works, Vec2>> first;  ///< Industries at chosen places.
};
/** The River Bend: the first game, with a farm, a mill and a port. */
NewGame TheFirstGame(const Parallel &parallel);

struct Result {
	bool ok = false;
	std::string message;       ///< Why not, for the player.
	std::vector<int> tiles;    ///< Land that changed, as numbers for TileRect().
	int64_t cost = 0;          ///< Cents. Less than 0 when money came back.
	uint32_t id = 0;           ///< A new company or industry.
	Vec3 end;                  ///< The end of a new road or track, to go on from there.
};

class World : private Outside {
public:
	static constexpr double STEP = 0.05;
	static constexpr int MONTH = 1522;       ///< Steps in a month: a year lasts about 15 minutes.
	static constexpr int64_t PLANT_PRICE = 2500; ///< Cents for one tree.
	Terrain land;
	std::vector<Train> trains;  ///< The first one belongs to the region, the others to players.
	Vec2 town;
	uint64_t tick = 0;
	int64_t spent = 0;          ///< Cents. Only in the test region: on a map the money is in the economy.
	std::vector<int> changed;   ///< Land that changed in Step, as numbers for TileRect(). Whoever draws the land empties this list.

	World(uint32_t seed, const Parallel &parallel);     ///< The test region, with a town and a railway. It never changes, to compare speed.
	World(const NewGame &game, const Parallel &parallel); ///< A new map. Company 1 exists already.
	Result Do(const Command &command, const Parallel &parallel);
	void Step(const Parallel *parallel = nullptr);        ///< With threads a new street takes less time. The result is the same.
	uint64_t Digest() const;    ///< A fingerprint of everything. Equal worlds have equal fingerprints.

	NetworkPtr Net() const { return this->net; }          ///< Take a copy of the pointer before using it on another thread.
	HousesPtr Houses() const { return this->houses; }
	std::shared_ptr<const MapPlan> Map() const { return this->map; } ///< Null in the test region.
	std::shared_ptr<const Woods> Trees() const;           ///< Null in the test region. Ask on the thread of the game, then read it on any thread.
	std::shared_ptr<const Surroundings> Around() const;   ///< For MakePlan. Null in the test region. The same rule about threads.
	const Economy *Money() const { return this->economy.get(); } ///< Industries, companies and the calendar. Null in the test region.
	const Towns *Cities() const { return this->towns.get(); } ///< All towns. Null in the test region.
	Towns *Service() { return this->towns.get(); }        ///< For stations and vehicles: Visit, Left, Got and Forget.
	std::shared_ptr<const Buildings> Homes() const;       ///< All buildings of towns. The same rule about threads.
	Place Here() const override;                          ///< The world as industries see it.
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
		uint8_t company = 1;
		BuildingPtr building;                            ///< That was removed.
		uint32_t town = 0;
		int32_t opinion = 0;                             ///< Of this town, and how it changed.
	};
	std::shared_ptr<const MapPlan> map;
	uint64_t map_digest = 0;
	std::unique_ptr<Economy> economy;                    ///< Only on a new map.
	std::unique_ptr<Towns> towns;                        ///< Only on a new map.
	mutable std::shared_ptr<const Buildings> homes_copy; ///< As for the woods.
	std::vector<TownSpot> spots;                         ///< The towns, for the economy.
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
	Result Run(uint8_t player, const EconomyCommand &c, const Parallel &parallel);
	Result Run(uint8_t player, const TownCommand &c, const Parallel &parallel);
	Result Run(uint8_t player, const FoundTown &c);
	Result Run(uint8_t player, const AskTown &c);
	Result Run(uint8_t player, const DrawDistrict &c);
	Result Run(uint8_t player, const Protect &c);
	Result Run(uint8_t player, const FreezeTown &c);
	Result Run(uint8_t player, const PutBuilding &c);
	Result Run(uint8_t player, const RenameTown &c);
	Result Run(uint8_t player, const GrowTown &c);
	Result Run(uint8_t player, const RemoveTown &c);
	Result Run(uint8_t player, const ChangeTownRules &c);
	/* Towns: see town_world.cpp. */
	void MakeTowns(const NewGame &game, const Parallel &parallel);
	void StepTowns();
	void TownMonth(TownData &town);
	bool TownBuilds(TownData &town);
	void BuildStreet(const Plan &plan);
	void Raise(Building building);
	void Demolish(const Building &building);
	void Touch(Vec2 p);
	void RefreshSpots();
	std::string Council(Vec2 p, const char *what) const;
	void Displease(Past &past, Vec2 p, int32_t change, double beyond);
	void KeepPads(const std::vector<int> &tiles, std::vector<LandChange> &log);
	const Parallel &Workers() const;
	bool Creative() const { return this->economy && this->economy->settings[Setting::Creative]; }
	TownLand LandFor(const Surroundings *around) const;
	std::string CannotPay(int64_t cents) const { return this->economy ? this->economy->CannotPay(this->payer, cents) : ""; }
	void Pay(int64_t cents, Past &past, Result &r, Row row = Row::Building);
	/* What the economy asks. */
	int Fell(Vec2 middle, double radius, int most) override;
	void SiteChanged(const Party &party) override;
	uint8_t payer = 1;                                   ///< The company of the command that is running.
	const Parallel *workers = nullptr;                   ///< Of the command that is running.
	std::shared_ptr<Surroundings> LookAround(std::shared_ptr<const Woods> trees) const;
	std::vector<Corridor> PadsNear(Vec2 low, Vec2 high) const;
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
