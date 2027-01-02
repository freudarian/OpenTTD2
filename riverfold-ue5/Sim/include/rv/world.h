// Riverfold: the whole state of a game. It changes in two ways only: by commands, in order, and by steps of 1/20 s.
// The same start, commands and steps give the same world on every computer. See Docs/borders.md.
#pragma once
#include "rv/addon.h"
#include "rv/layers.h"
#include "rv/around.h"
#include "rv/canal.h"
#include "rv/leaf.h"
#include "rv/disaster.h"
#include "rv/economy.h"
#include "rv/flood.h"
#include "rv/gauge.h"
#include "rv/rival.h"
#include "rv/script.h"
#include "rv/scenario.h"
#include "rv/planes.h"
#include "rv/ships.h"
#include "rv/network.h"
#include "rv/property.h"
#include "rv/roadwork.h"
#include "rv/station.h"
#include "rv/town.h"
#include "rv/traffic.h"
#include "rv/train.h"
#include <deque>
#include <variant>

namespace rv {

/** A locomotive with three wagons. Each vehicle stands on two bogies that follow the track. */
struct Train {
	template <class S, class A> static void Fields(S &s, A &a) { a(s.path, s.head, s.speed, s.pushing, s.wait, s.random.state); }
	static constexpr int VEHICLES = 4;
	static constexpr double SPACING = 15.5, BOGIES = 9.0, LENGTH = VEHICLES * SPACING;
	struct Part { uint32_t edge = 0; bool forward = true; template <class S, class A> static void Fields(S &s, A &a) { a(s.edge, s.forward); } };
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
	int32_t from_x = 0, from_y = 0, to_x = 0, to_y = 0, to_level = 0; ///< Millimetres, for Brush::Slope: an even slope from `level` at the first place to `to_level` at the second.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.brush, s.x, s.y, s.radius, s.strength, s.microseconds, s.level, s.stroke, s.from_x, s.from_y, s.to_x, s.to_y, s.to_level); }
};
struct Build { Draft draft; std::vector<Draft> more{}; std::vector<TreeRow> rows{}; std::vector<WallRow> walls{}; std::vector<PlotRow> plots{}; template <class S, class A> static void Fields(S &s, A &a) { a(s.draft, s.more); a.Since(2, s.rows); a.Since(2, s.walls); a.Since(3, s.plots); } }; ///< All of them, or nothing. More: for instance both curves of SlipsAt(), or a second track beside the first. At most LINE_MOST, see route.h. For many layers and rows of trees, see LayOut().
struct Remove { int32_t x = 0, y = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.x, s.y); } };      ///< The nearest platform, stop, road, track or house. Millimetres.
struct PlaceTrain { int32_t x = 0, y = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.x, s.y); } };  ///< Puts the train of the player on a track.
/** Another kind for a bridge that exists, while the traffic goes on. */
struct NewBridge { int32_t x = 0, y = 0; BridgeKind kind = BridgeKind::Stone; template <class S, class A> static void Fields(S &s, A &a) { a(s.x, s.y, s.kind); } };
/** Another kind of track: the nearest stretch when a and b are the same place, or else everything in the rectangle between them. */
struct ChangeRail { int32_t ax = 0, ay = 0, bx = 0, by = 0; Rail rail = Rail::Electric; template <class S, class A> static void Fields(S &s, A &a) { a(s.ax, s.ay, s.bx, s.by, s.rail); } }; ///< Millimetres.
struct Undo { template <class S, class A> static void Fields(S &, A &) {} };
struct Redo { template <class S, class A> static void Fields(S &, A &) {} };               ///< Does again what the last Undo took back.
struct PlantTrees {
	int32_t x = 0, y = 0, radius = 0;           ///< Millimetres.
	TreeKind kind = TreeKind::Mix;
	int32_t thick = 100;                        ///< 1 to 100.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.x, s.y, s.radius); a.OrNone(s.kind, TreeKind::Mix); a(s.thick); }
};
/** Another ground, only in Creative: towns in a painted desert need water, and nothing is dug there. */
struct PaintGround {
	int32_t x = 0, y = 0, radius = 0;           ///< Millimetres.
	GroundPaint paint = GroundPaint::Desert;
	uint32_t stroke = 0;                        ///< As in Sculpt.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.x, s.y, s.radius, s.paint, s.stroke); }
};
/** More towns or industries at places that suit them, anywhere on the map. Only in Creative. Undo takes them away again. */
struct FillMap {
	bool towns = true;
	int32_t count = 10;
	uint32_t seed = 0;                          ///< Another one gives other places.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.towns, s.count, s.seed); }
};
struct FellTrees { int32_t x = 0, y = 0, radius = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.x, s.y, s.radius); } }; ///< Millimetres.

struct BuildStation { StationDraft draft; template <class S, class A> static void Fields(S &s, A &a) { a(s.draft); } };  ///< Platforms with or without new tracks, or a stop on a road.

struct BuildRails { RailDraft draft; template <class S, class A> static void Fields(S &s, A &a) { a(s.draft); } };        ///< Signals, a depot or a waypoint, or taking them away. TrainCommand is for what happens in a depot, and for orders.

struct BuildRoads { RoadDraft draft; template <class S, class A> static void Fields(S &s, A &a) { a(s.draft); } };        ///< A depot beside a road, a waypoint, who goes first at a crossing, or taking them away. TrafficCommand is for the vehicles.
struct BuildRing { RingDraft draft; template <class S, class A> static void Fields(S &s, A &a) { a(s.draft); } };         ///< A roundabout in the place of a crossing.
/** On which side everybody drives. Only while there are no vehicles. */
struct DriveSide { bool left = false; template <class S, class A> static void Fields(S &s, A &a) { a(s.left); } };

struct DeepenRiver { RiverDraft draft; template <class S, class A> static void Fields(S &s, A &a) { a(s.draft); } };       ///< A river that ships can use.

struct BuildHarbour { HarbourDraft draft; template <class S, class A> static void Fields(S &s, A &a) { a(s.draft); } };    ///< A shipyard or a buoy, or taking them away. Docks: BuildStation. ShipCommand is for the ships.

/** Forgets everything that could be undone, for every player. The host gives it before somebody joins: the newcomer loads the game, and knows nothing about undo. */
struct Settle { template <class S, class A> static void Fields(S &, A &) {} };

/** One action, as it is also sent to others. The company pays: several players can work for the same one. */
struct Command { uint8_t player = 0; std::variant<Sculpt, Build, Remove, PlaceTrain, Undo, PlantTrees, FellTrees, EconomyCommand, TownCommand, BuildStation, StationCommand, Settle, NewBridge, ChangeRail, Redo, BuildRails, TrainCommand, Clear, BuyLand, PutSign, ChangeRoad, BuildRoads, BuildRing, DriveSide, TrafficCommand, DeepenRiver, BuildHarbour, ShipCommand, StoryCommand, PlaneCommand, ScriptCommand, KeepDrafts, PutMark, PaintGround, FillMap, Deepen> what; uint8_t company = 1; template <class S, class A> static void Fields(S &s, A &a) { a(s.player, s.what, s.company); } };
/** Changes the rules of the game, or concerns everybody. In multiplayer only the host may do it. */
bool ForHost(const Command &command);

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

struct Frozen;                 ///< See save.h.

class World : private Outside {
public:
	static constexpr double STEP = 0.05;
	static constexpr int MONTH = 1522;       ///< Steps in a month: a year lasts about 15 minutes.
	static constexpr int64_t PLANT_PRICE = 2500; ///< Cents for one tree.
	static constexpr int UNDO_STEPS = 1200;  ///< So long something can be undone: a minute of play. Pausing does not count.
	Terrain land;
	std::vector<Train> trains;  ///< The first one belongs to the region, the others to players.
	Vec2 town;
	uint64_t tick = 0;
	int64_t spent = 0;          ///< Cents. Only in the test region: on a map the money is in the economy.
	Gauge *gauge = nullptr;     ///< Measures the parts of Step. Nothing depends on it. It is not copied into a saved game.
	std::vector<int> changed;   ///< Land that changed in Step, as numbers for TileRect(). Whoever draws the land empties this list.

	World(uint32_t seed, const Parallel &parallel);     ///< The test region, with a town and a railway. It never changes, to compare speed.
	World(const NewGame &game, const Parallel &parallel); ///< A new map. Company 1 exists already.
	Result Do(const Command &command, const Parallel &parallel);
	void Step(const Parallel *parallel = nullptr);        ///< With threads a new street takes less time. The result is the same.
	/** Everything that must be saved, on the thread of the game. It takes little time. Any thread can then write it with Pack(). Null in the test region. */
	std::shared_ptr<const Frozen> Freeze() const;
	uint64_t Digest() const;    ///< A fingerprint of everything. Equal worlds have equal fingerprints.
	/** A fingerprint of a small piece: another one for each number, and all money each time. Quick enough to compare worlds during the game. After PIECES in a row everything had its turn. */
	uint64_t Piece(uint32_t number) const;
	static constexpr uint32_t PIECES = 96;

	NetworkPtr Net() const { return this->net; }          ///< Take a copy of the pointer before using it on another thread.
	HousesPtr Houses() const { return this->houses; }
	std::shared_ptr<const MapPlan> Map() const { return this->map; } ///< Null in the test region.
	std::shared_ptr<const Woods> Trees() const;           ///< Null in the test region. Ask on the thread of the game, then read it on any thread.
	/** What a Build with all its lines and rows of trees would do. */
	struct Preview { std::vector<Plan> plans; std::string problem; Vec3 where; int64_t cost = 0; int trees = 0; ///< New ones.
		WallPlan walls;
		std::vector<District> plots;                     ///< The areas of the building plots, to draw them.
	};
	Preview Try(const Build &build, uint8_t company = 1) const; ///< On the thread of the game.
	std::optional<Building> Try(const PutBuilding &put, std::string &why, std::vector<BuildingPtr> *goes = nullptr) const; ///< The building that would stand there, only in Creative. Nothing: why not.
	/** The ships that would lose a goal below a low bridge, by name, when this network (Plan::after) is built. For a warning: Do refuses it only for
	 * ships of others. Not for every picture: on a large map it takes some tens of milliseconds, so ask when the pointer rests. On the thread of the game. */
	std::vector<std::string> ShipsCutOff(const Network &after) const;
	std::shared_ptr<const Surroundings> Around(uint8_t company = 1) const; ///< For MakePlan, as this company would build. Null in the test region. The same rule about threads.
	const Economy *Money() const { return this->economy.get(); } ///< Industries, companies and the calendar. Null in the test region.
	int64_t PriceOf(uint8_t company) const { return this->economy ? this->economy->PriceOf(company, *this) : 0; } ///< What it costs now to buy the company. The buyer also takes over its cash, debts and loan.
	const Towns *Cities() const { return this->towns.get(); } ///< All towns. Null in the test region.
	std::string CannotJoin(uint8_t company, uint32_t into, uint32_t from) const; ///< Why JoinStations would be refused. Empty: it would not.
	const Stations *Stops() const { return this->stations.get(); } ///< Stations and lines. Null in the test region.
	const Railway *Rail() const { return this->railway.get(); } ///< Trains, signals, depots and orders. Null in the test region.
	const Traffic *Roads() const { return this->traffic.get(); } ///< Buses, trucks, trams, private cars and their depots. Null in the test region.
	const Ships *Fleet() const { return this->ships.get(); } ///< Ships, shipyards, buoys and the chart. Null in the test region.
	const Planes *Air() const { return this->planes.get(); } ///< Aircraft. The airports are in the stations. Null in the test region.
	const Flood &Floods() const { return this->flood; }  ///< Water that runs into low land now. See FloodAhead().
	const Disasters &Trouble() const { return this->disasters; } ///< What happens now, see disaster.h.
	const Story &Tale() const { return this->story; }     ///< The scenario: goals, pages, scores, and whether the sandbox was used.
	const Scripts &Written() const { return this->scripts; } ///< Stories and rivals that players wrote, and what they noted.
	const Rivals &Others() const { return this->rivals; } ///< The companies of the computer: what each one likes, and what it does now.
	const Locks &Sluices() const { return this->locks; }  ///< The locks in canals that are at work now.
	/** Ships tell here what they do at a lock. See Locks::Use. */
	const Leaves &Openings() const { return this->leaves; } ///< Bridges that open for ships: where, and how far they are up now.
	bool UseLock(const Lock &lock, uint32_t ship, bool upper, AtLock what) { return this->locks.Use(lock, ship, upper, what); }
	std::shared_ptr<const Lands> Bought() const { return this->lands; } ///< Take a copy of the pointer before using it on another thread.
	const std::map<uint32_t, Sign> &Signs() const { return this->signs; } ///< Don't show the `own` ones of others.
	const std::map<uint32_t, Kept> &Drafts() const { return this->kept; } ///< Show only those of the own company.
	Towns *Service() { return this->towns.get(); }        ///< For tests. In a game the stations tell what vehicles do.
	std::shared_ptr<const Buildings> Homes() const;       ///< All buildings of towns. The same rule about threads.
	Place Here() const override;                          ///< The world as industries see it.
	Facts FactsOf(uint8_t company) const override;        ///< What a company has built and what it earns, for its performance and its worth.
	const Outside &AsOutside() const { return *this; }    ///< For questions to the economy that need the rest of the world, such as Economy::League.
	bool Creative() const { return this->economy && this->economy->settings[Setting::Creative]; }
	const Scars &Bare() const { return this->scars; }     ///< Bare earth. Its month is Trees()->month.

private:
	friend std::unique_ptr<World> Unpack(const std::vector<uint8_t> &, const Parallel &, std::string &, const MapProgress &, std::shared_ptr<const MapPlan>);
	friend std::unique_ptr<World> Thaw(const Frozen &, const Parallel &);
	explicit World(std::shared_ptr<const MapPlan> map);  ///< Empty, to be filled by Unpack() or Thaw().
	bool Joined(uint8_t waits, const Parallel &parallel);
	WorldHere here;                                      ///< The add-ons stay as they are while it exists.
	struct Past {
		std::vector<Woods::Change> woods;
		std::vector<Scars::Change> scars;
		std::vector<Painted::Change> paint;
		std::vector<uint32_t> towns, works;              ///< That FillMap made.
		uint32_t first_street = 0;                       ///< Streets of those towns have this number, or a higher one.
		uint32_t stroke = 0;
		bool tied = false;                               ///< Goes together with the one before it.
		std::vector<Command> commands;                   ///< That made it, for Redo.
		std::vector<LandChange> land;
		NetworkPtr net_before, net_after;
		std::map<uint32_t, MovedTo> joined;              ///< Pieces of a road or track that was cut, and where they lie on it when it is whole again.
		void Cut(const std::map<uint32_t, std::vector<uint32_t>> &split, const Network &after);
		HousesPtr houses_before, houses_after;
		int64_t cost = 0;
		uint64_t tick = 0;
		uint8_t company = 1;
		LayoutPtr layout_before, layout_after;
		RailsPtr rails_before, rails_after;
		StreetsPtr streets_before, streets_after;
		HarboursPtr harbours_before, harbours_after;
		BuildingPtr building;                            ///< That was removed.
		std::vector<std::pair<int, TilePtr>> ground;     ///< The land below it.
		std::vector<std::pair<int32_t, uint8_t>> squares; ///< Of land that was bought or sold, with the owner before that.
		uint8_t square_owner = 0;                        ///< And after it.
		std::vector<uint32_t> walls_made;
		std::vector<WallPtr> walls_gone;
		std::vector<MarkPtr> marks_made, marks_gone;
		std::vector<uint32_t> marks_map;                 ///< Objects of the map that were removed.
		std::vector<uint32_t> plots;                     ///< Districts that were made.
		std::vector<std::pair<uint32_t, int32_t>> opinions; ///< Of towns, and how each changed.
	};
	std::shared_ptr<const MapPlan> map;
	uint64_t map_digest = 0;
	std::unique_ptr<Economy> economy;                    ///< Only on a new map.
	std::unique_ptr<Towns> towns;                        ///< Only on a new map.
	std::unique_ptr<Stations> stations;                  ///< Only on a new map.
	std::unique_ptr<Railway> railway;                    ///< Only on a new map.
	std::unique_ptr<Traffic> traffic;                    ///< Only on a new map.
	std::unique_ptr<Ships> ships;                        ///< Only on a new map.
	std::unique_ptr<Planes> planes;                      ///< Only on a new map.
	LayoutPtr charted_layout;                            ///< And the platforms: an oil rig closes the water below it.
	NetworkPtr charted;                                  ///< The network that is in the chart of the ships.
	mutable std::shared_ptr<const Buildings> homes_copy; ///< As for the woods.
	std::vector<TownSpot> spots;                         ///< The towns, for the economy.
	std::unique_ptr<Woods> woods;                        ///< Only on a new map.
	mutable std::shared_ptr<const Woods> woods_copy;     ///< For other threads. Empty after a change.
	Scars scars;
	std::shared_ptr<const Lands> lands = std::make_shared<const Lands>();
	std::map<uint32_t, Sign> signs;
	std::map<uint32_t, Kept> kept;
	uint32_t next_sign = 1;                              ///< Also for drafts that are kept.
	Locks locks;
	Leaves leaves;                         ///< Bridges that open for ships.
	Flood flood;
	Story story;
	Disasters disasters;
	Rivals rivals;
	Scripts scripts;
	NetworkPtr net;
	HousesPtr houses;
	std::map<uint8_t, std::deque<Past>> past;
	struct Again { uint64_t tick; std::vector<Command> commands; };
	std::map<uint8_t, std::vector<Again>> again;         ///< What was undone, the last one at the back.
	const Command *running = nullptr;
	uint64_t remembered = 0;                             ///< Goes up with every step that can be undone.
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
	Result Run(uint8_t player, const BuildStation &c, const Parallel &parallel);
	Result Run(uint8_t player, const StationCommand &c, const Parallel &parallel);
	Result Run(uint8_t player, const Settle &c, const Parallel &parallel);
	void NextFlood();
	void LetIn(const std::vector<FloodFront> &fronts);
	void WashAway(uint32_t edge);
	Result Run(uint8_t player, const DeepenRiver &c, const Parallel &parallel); ///< See river.cpp.
	Result Run(uint8_t player, const Deepen &c, const Parallel &parallel); ///< See ship_world.cpp.
	Result Run(uint8_t player, const PaintGround &c, const Parallel &parallel);
	Result Run(uint8_t player, const FillMap &c, const Parallel &parallel);
	void Unfill(const Past &p, std::vector<int> &tiles);
	Result Found(const FoundTown &c, bool tell);
	void DropTown(uint32_t id);
	void RedrawGround(const std::vector<Painted::Change> &cells, std::vector<int> &tiles) const; ///< Adds the tiles that look different now.
	Result Run(uint8_t player, const Redo &c, const Parallel &parallel);
	Result Run(uint8_t player, const BuildRails &c, const Parallel &parallel);
	Result Run(uint8_t player, const TrainCommand &c, const Parallel &parallel);
	/* Area, land, signs: see property.cpp. */
	Result Run(uint8_t player, const Clear &c, const Parallel &parallel);
	Result Run(uint8_t player, const BuyLand &c, const Parallel &parallel);
	Result Run(uint8_t player, const PutSign &c, const Parallel &parallel);
	Result Run(uint8_t player, const PutMark &c, const Parallel &parallel);
	Result DropMark(uint8_t player, const Landmark &mark);
	Result Run(uint8_t player, const KeepDrafts &c, const Parallel &parallel);
	Result DropPieces(uint8_t player, std::vector<ClearPlan::Piece> pieces, int &kept, const Parallel &parallel);
	void FollowTrains(const std::map<uint32_t, std::vector<uint32_t>> &split);
	void PassProperty(uint8_t from, uint8_t to);
	Result Lay(uint8_t player, const Draft &draft, const Parallel &parallel, Plan *keep = nullptr, const std::vector<WallRow> *rows = nullptr, WallPlan *walls = nullptr, std::pair<std::vector<uint32_t>, std::vector<uint32_t>> *shape = nullptr, Plan *ready = nullptr); ///< @param shape Leaves the land as it is, and notes the edges and nodes for that. @param ready What MakePlan says of this draft, when that is known.
	Result TakeBack(uint8_t player);
	Result PullDown(uint8_t player, BuildingPtr building);
	int64_t PullAll(uint8_t player, const std::vector<BuildingPtr> &houses, Result &r); ///< @return What it costs.
	Result Run(uint8_t player, const NewBridge &c, const Parallel &parallel);
	Result Run(uint8_t player, const ChangeRail &c, const Parallel &parallel);
	Result Run(uint8_t player, const ChangeRoad &c, const Parallel &parallel); ///< See roadwork.cpp.
	void Change(uint8_t player, const std::vector<std::shared_ptr<Edge>> &now, int64_t cost, Result &r);
	Result Run(uint8_t player, const FoundTown &c);
	Result Run(uint8_t player, const AskTown &c);
	Result Run(uint8_t player, const DrawDistrict &c);
	Result Run(uint8_t player, const Protect &c);
	Result Run(uint8_t player, const FreezeTown &c);
	double DepthAt(Vec2 p) const;
	std::string WrongRows(const std::vector<TreeRow> &rows) const;
	std::string WrongPlots(const std::vector<PlotRow> &rows) const;
	std::vector<std::pair<Vec2, double>> QuaysNear(Vec2 p, double reach) const;
	Result Run(uint8_t player, const PutBuilding &c);
	Result Run(uint8_t player, const ChangePlot &c);
	Result Run(uint8_t player, const BuildGreat &c);
	void MonthOfGreat(TownData &t);
	void StepOfGreat(TownData &t, GreatStep step);
	Result Run(uint8_t player, const RenameTown &c);
	Result Run(uint8_t player, const GrowTown &c);
	Result Run(uint8_t player, const RemoveTown &c);
	Result Run(uint8_t player, const ChangeTownRules &c);
	/* Stations: see station_world.cpp. */
	Result RemovePlatform(uint8_t player, uint32_t part, Vec2 at);
	void Platforms(LayoutPtr now, StationStyle style = StationStyle::Village);
	uint8_t SquareFor(const Slab &slab, uint8_t most) const;
	void SetSlab(const Slab &slab);
	void MonthOfSquare(const Station &station);
	Result Join(const JoinStations &c);
	void SquaresNear(const std::vector<int> &tiles);
	void FollowSettings();
	bool Holds(const Layout &layout, const Network &net) const;
	void TellTowns();
	void RefreshRights(const TownData &town);
	void Advertise(const TownData &town, const FavourSpec &spec);
	friend struct TestVehicles;                          ///< Simple vehicles for the tests, as long as there are no others.
	/* Trains: see train_world.cpp. */
	void SetNet(NetworkPtr now, RailsPtr rails = nullptr, const std::map<uint32_t, std::vector<uint32_t>> &split = {}, StreetsPtr streets = nullptr, const std::map<uint32_t, MovedTo> &joined = {});
	std::string InUse(const Edge &edge, bool gone) const;
	void FreeGround(const std::vector<Corridor> &gone, std::vector<LandChange> &log);
	void Bare(Past &past, const std::vector<Corridor> &pads, bool trees);
	void StepTrains();
	/* Scenarios and the sandbox: see scenario_world.cpp. */
	Result Run(uint8_t player, const StoryCommand &c, const Parallel &parallel);
	Answer Begin(const BeginStory &c, const Parallel &parallel);
	Answer Play(const Sandbox &c);
	void StepStory();
	/* Scripts: see script_world.cpp. */
	Result Run(uint8_t player, const ScriptCommand &c, const Parallel &parallel);
	void TellScripts();
	void StepScripts();
	bool LetHear(Script &script, Rival *rival, Event event, const std::vector<int64_t> &about, std::vector<RivalIdea> &ideas); ///< Lets it do something now.
	bool Asked(Script &script, Word word, const std::vector<Value> &given, Value &out, std::string &why);
	bool AskedByRival(Rival &r, std::vector<RivalIdea> &ideas, Word word, const std::vector<Value> &given, Value &out, std::string &why);
	Party PlaceOf(int64_t number) const;
	static int64_t NumberOf(const Party &place);
	uint8_t OwnerOf(const struct Target &target) const;
	Result PutWalls(uint8_t player, const WallPlan &plan, const std::vector<std::pair<Vec2, double>> &quays, bool again, const Parallel &parallel);
	void AddWall(Lands &now, std::shared_ptr<Wall> wall, Past &p);
	Result DropWalls(uint8_t player, const std::vector<uint32_t> &which, Vec2 low, Vec2 high);
	/* Disasters: see disaster.cpp. */
	bool Empty(Vec2 p, double room) const;
	void Tell(const Disaster &d, const std::string &who, const std::string &text);
	bool Strike(DisasterKind kind);
	bool NextPhase(Disaster &d);
	void StepDisasters();
	void EndDisasters();
	/* Rivals: see rival_world.cpp. */
	template <class T> Result Act(const Rival &r, T &&what);
	int64_t FundsOf(const Rival &r) const;
	int64_t BearsLoan(const Rival &r) const;
	void GiveUp(Rival &r, int32_t days);
	double CatchAt(const Rival &r, Vec2 p) const;
	bool FindIdea(Rival &r, std::vector<RivalIdea> *all = nullptr); ///< False with a part: not ready, go on in the next step. All: puts down everything that it could build, and chooses nothing.
	std::vector<Vec2> StopsIn(const Rival &r, const TownData &t, Vec2 other, double least, double farthest) const;
	bool BesideWorks(const Rival &r, const Industry &i, Vec2 towards, uint32_t turn, Vec2 &out) const;
	bool RoadTowards(Vec2 from, Vec2 goal, double &most, uint32_t turn, Vec2 &out) const;
	bool GateOf(const TownData &t, Vec2 towards, uint32_t turn, Vec2 &out) const;
	double PeopleNear(Vec2 p, bool dry = false) const;
	bool MiddleOfParty(const Party &p, Vec2 &out) const;
	bool FirstEnd(Rival &r, double &z, double &slope);
	double HardWay(Vec2 a, Vec2 b) const;
	struct KnownWay { double metres = 0; uint32_t change = 0; std::vector<int32_t> tiles; };
	mutable std::shared_ptr<const Footprints> footprints;    ///< For LookAround. Not saved.
	mutable std::map<std::array<double, 4>, KnownWay> hard_ways; ///< What HardWay found out, until the land there changes. Not saved: the answer is always the same.
	double RailUnits(const Rival &r, const RivalLine &l) const;
	int64_t RailWorth(const Rival &r, const RivalLine &l) const; ///< The highest price that is wise for it.
	bool PlatformAt(const Rival &r, const Party &party, Vec2 &way, uint32_t turn, bool first, Vec2 &out, double &z, double &slope) const;
	StationDraft PlatformDraft(Vec2 a, Vec2 way) const;
	template <class T> Result Tell(const Rival &r, RivalLine::Kind kind, T &&what);
	const Unit *UnitOf(const Rival &r, RivalLine::Kind kind, uint32_t id) const;
	bool ReadyLand(Vec2 middle, Vec2 way, Vec2 size, int most);
	StationDraft EndDraft(const RivalLine &line, Vec2 at, Vec2 way) const;
	std::array<ChangeRoad, 2> RailsFor(const RivalLine &line) const;
	bool PassingLoop(const Rival &r, RivalLine &line);
	std::vector<uint32_t> TrackOf(const Rival &r, const RivalLine &line) const;
	bool Relay(const Rival &r, const RivalLine &line, rv::Rail kind);
	bool Renews(const Rival &r, RivalLine &line);
	uint32_t RigStop(const Party &party) const;
	std::pair<const RivalLine *, int> OwnStop(const Rival &r, const Party &party, RivalLine::Kind kind) const; ///< A line of its own with room at its dock or airport there, and which end that is.
	bool DockAt(const Rival &r, const Party &party, uint32_t turn, uint32_t &place, Vec2 &at, Vec2 &out, int32_t &depth) const;
	bool FieldAt(const Rival &r, const Party &party, uint32_t turn, int32_t size, Vec2 &at, Vec2 &way) const;
	int ShipFor(Cargo cargo, int32_t depth, Vec2 a, Vec2 b) const;
	bool SuitShip(RivalLine &line) const; ///< The best ship, its income and how many, for docks that have their places. False: none that earns its price.
	Result YardFor(const Rival &r, const RivalLine &line, uint32_t turn, Vec2 &at, bool look = false);
	Draft SpurDraft(const Network &net, Vec2 a, Vec2 way) const;
	std::vector<Vec2> LooseTrack(uint8_t company) const;
	bool Prepare(Rival &r);
	bool GoOnFrom(Rival &r);
	std::vector<RoadSpot> SpotsOnRoad(const Network &roads, const Rival &r, Vec2 p, double least, double most, bool shed, const Industry *works) const;
	Result NearRoad(const Rival &r, Vec2 p, double least, double most, uint32_t turn, bool shed, Vec2 &at);
	uint32_t BuyFor(const Rival &r, RivalLine &l);
	void LookAfter(Rival &r, RivalLine &l);
	void KeepHouse(Rival &r);
	void TakeOver(Rival &r);
	void Invest(Rival &r);
	void Think(Rival &r);
	void StepRivals();
	/* Ships: see ship_world.cpp. */
	ChartPtr ChartFor(const std::vector<int> &tiles, const Network &net) const;
	std::string LocksIn(const ChartPtr &now) const; ///< Whether a ship of somebody else could not reach a goal any more. Empty when all is well.
	void FollowWater(const std::vector<int> &tiles);
	std::string Stranded(const std::vector<LandChange> &log, const Network *net = nullptr) const; ///< Net: as it will be.
	void SetHarbours(HarboursPtr now);
	bool FreeForShipyard(const Shipyard &yard) const;
	Result Run(uint8_t player, const BuildHarbour &c, const Parallel &parallel);
	Result Run(uint8_t player, const ShipCommand &c, const Parallel &parallel);
	Result Run(uint8_t player, const PlaneCommand &c, const Parallel &parallel);
	bool FreeForYard(const Yard &yard) const;
	Result Run(uint8_t player, const BuildRoads &c, const Parallel &parallel);
	Result Run(uint8_t player, const BuildRing &c, const Parallel &parallel);
	Result Run(uint8_t player, const DriveSide &c, const Parallel &parallel);
	Result Run(uint8_t player, const TrafficCommand &c, const Parallel &parallel);
	bool FreeForDepot(const Depot &depot) const;
	/* Towns: see town_world.cpp. */
	void MakeTowns(const NewGame &game, const Parallel &parallel);
	void StepTowns();
	void TownMonth(TownData &town);
	bool TownBuilds(TownData &town, bool at_once = true);
	void NextStreet(TownData &town);
	void BuildStreet(const Plan &plan);
	void Raise(Building building);
	void Stand(const Building &building);
	void Demolish(const Building &building);
	void Touch(Vec2 p);
	void RefreshSpots();
	void RefreshPay(TownData &town);
	std::string Council(Vec2 p, const char *what) const;
	void Displease(Past &past, Vec2 p, int32_t change, double beyond);
	void KeepPads(const std::vector<int> &tiles, std::vector<LandChange> &log);
	const Parallel &Workers() const;
	TownLand LandFor(const Surroundings *around) const;
	std::string CannotPay(int64_t cents) const { return this->economy ? this->economy->CannotPay(this->payer, cents) : ""; }
	void Pay(int64_t cents, Past &past, Result &r, Row row = Row::Building);
	/* What the economy asks. */
	int Fell(Vec2 middle, double radius, int most) override;
	void SiteChanged(const Party &party) override;
	void Claims(const Party &party, Cargo kind, std::vector<Claim> &out) const override;
	void Arrive(uint32_t station, Packet packet) override;
	std::vector<Cargo> Lacks(uint32_t town) const override;
	Want Draws(uint32_t town) const override;
	void Merged(uint8_t from, uint8_t to) override;
	void Closed(uint8_t company) override;
	uint8_t payer = 1;                                   ///< The company of the command that is running.
	const Parallel *workers = nullptr;                   ///< Of the command that is running.
	std::shared_ptr<Surroundings> LookAround(std::shared_ptr<const Woods> trees, uint8_t company) const;
	std::string NotYours(uint8_t owner) const;           ///< Why the company that acts cannot change this. Empty when it can.
	void DropEdge(Network &net, const Edge &edge, std::vector<uint32_t> &touched) const;
	void FreeLand(const std::vector<EdgePtr> &gone, std::vector<LandChange> &log);
	int64_t EarthPrice(const std::vector<LandChange> &log) const;
	std::vector<Corridor> PadsNear(Vec2 low, Vec2 high) const;
	bool FreeForTree(Vec2 p, const Network *net = nullptr, double beside = 0) const; ///< @param net Null: the roads and tracks of now. @param beside Above 0: a tree in a row, this far from the edge of a road.
	int PlantRow(Woods &woods, const Plan &line, const TreeRow &row, const Network *net) const;
	std::vector<District> PlotsFor(const Plan &line, const std::vector<PlotRow> &rows, std::string &problem) const;
	void ForgetPlots(uint32_t town);
	Result PutPlots(uint8_t player, const Plan &line, const std::vector<PlotRow> &rows);
	Result PlantRows(uint8_t player, const Plan &line, const std::vector<TreeRow> &rows);
	static constexpr int WOOD_PARTS = 31;                ///< The woods of a map take so many steps for a month, so that none takes long.
	void NextMonth(int part);
	void Remember(uint8_t player, Past &&past);
	bool TrainOn(uint32_t edge) const;                   ///< Or on its way there.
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
