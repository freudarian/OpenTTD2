// Things near the camera that come and go more often than houses: building sites, dug-up streets, headquarters, statues, waypoints,
// banks of the water, goods on platforms, feasts, walls, tolls, roundabouts, signs and bought land.
// Each one is made by itself on a worker thread, so a change never makes a whole square of a town again.
#pragma once
#include "CoreMinimal.h"
#include "RvHomes.h"
#include "rvart/feast.h"
#include "rvart/fence.h"
#include "rvart/great.h"
#include "rvart/place.h"
#include "rvart/shore.h"

/** Kinds of things. Each can be switched off, to measure it: -RvNoSites, -RvNoWorks and so on, see RvNearName. */
enum class ERvNear : uint8 { Site, Works, Head, Statue, Point, Bank, Goods, Feast, Wall, Toll, Ring, RoadSign, WordSign, Land, Shut, Fence, Rock, Verge, Ditch, Foot, Slope, View, Great, Path, Stair, Corner, Hedge, TrackSide, COUNT };
const TCHAR* RvNearName(ERvNear What);
/** False when the command line has -RvNo and this name. */
bool RvHas(const TCHAR* Name);
bool RvHas(ERvNear What);

/** What the picture needs from the rules, beside FRvMoment. It never changes once made. */
struct FRvHeadView { uint8 Company = 0, Size = 0, Second = 0; bool bLanding = false; int32 Year = 1900; FVector P = FVector::ZeroVector; double Turn = 0; };
/** The headquarters of a company, also before they are built. */
rv::art::TownLook RvHeadLook(const rv::Terrain& Land, const rv::MapPlan* Map, const FRvHeadView& Head);
struct FRvFeastView { uint32 Id = 0, Station = 0; uint8 Company = 0; uint64 Tick = 0; };
/** A great work of a town that is being built: how much of its goods is there, and how far its step is. */
struct FRvGreatView { uint32 Building = 0; rv::Cargo Kind[2] = {rv::NOTHING, rv::NOTHING}; double Share[2] = {}, Part = 0; };
/** Who and what waits at a station, and where. */
struct FRvCrowd
{
	int32 People = 0, Goods = 0;
	TArray<uint64> Places;                             ///< Where people wait: platforms, yards with bays for buses, docks and airports by the number of the slab, and stops beside a road as At() says.
	static uint64 Stop(uint32 Berth) { return 1ull << 40 | Berth; }
	/** How many of them are drawn at one of its places. */
	int32 At(uint64 Place) const;
	/** The most that can ever be drawn there. */
	int32 Most(uint64 Place) const;
};

struct FRvMore
{
	TArray<FRvHeadView> Heads;
	std::shared_ptr<const rv::Lands> Lands;            ///< Bought land, and walls.
	TMap<uint32, TArray<uint8>> Statues;               ///< For each town: companies.
	TArray<FRvFeastView> Feasts;                       ///< First arrivals of the last minute.
	uint32 News = 0;                                   ///< The newest line of the news that was looked at.
	TArray<rv::Sign> Signs;                            ///< Those that company 1 may see.
	TMap<uint32, TArray<TPair<uint8, int32>>> Goods;   ///< For each station: what waits there, and how much.
	TMap<uint32, FRvCrowd> Crowds;                     ///< For the same stations.
	std::vector<rv::Disaster> Troubles;
	TArray<FRvGreatView> Greats;
	TMap<uint8, FString> Names;                        ///< Of all companies, for boards.
};
/** On the thread of the rules, between two steps. */
TSharedPtr<const FRvMore, ESPMode::ThreadSafe> TakeMore(const rv::World& W, const FRvMore* Before);

/** Worn paths from a bus stop to houses in other streets: the same ones each time, for as long as nothing around it changes. */
std::vector<std::vector<rv::art::V3>> RvPaths(const rv::Terrain& Land, const FRvMoment& Now, const rv::Berth& Stop);
/** The middles of the corners that are dressed beside a stop with these paths, and beside a depot at a road: two at most, x to the street. */
std::vector<rv::art::Frame> RvCorners(const rv::Terrain& Land, const FRvMoment& Now, const rv::Berth& Stop, const std::vector<std::vector<rv::art::V3>>& Paths);
std::vector<rv::art::Frame> RvCorners(const rv::Terrain& Land, const FRvMoment& Now, const rv::Yard& Depot);

/** Words on a board. */
struct FRvWords { FString Text; FVector At = FVector::ZeroVector; FVector Out = FVector(1, 0, 0); double Wide = 1.9, High = 0.4; }; ///< Metres. Out: where they can be read from.

struct FRvThing
{
	uint64 Key = 0;
	uint32 State = 0;                                  ///< Of what it shows. Another number: make it again.
	ERvNear What = ERvNear::Site;
	uint8 Level = 3;                                   ///< Up to which LevelOf pieces are shown.
	FVector Middle = FVector::ZeroVector;              ///< Metres.
	TMap<int32, TArray<FTransform>> Where;
	TMap<int32, TArray<float>> Tint;
	std::vector<rv::art::NightLight> Lights;
	TArray<FRvWords> Words;
	TSharedPtr<FRvGpuMesh> Body;                       ///< Centimetres from Middle.
	TSharedPtr<FRvGpuMesh> Shore;                      ///< Wet ground, shallow water and small waves along a bank, for M_Shore. The same way.
	TSharedPtr<FRvGpuMesh> Ditch;                      ///< Ditches beside a track or a road, for M_Ditch. The same way.
	TArray<rv::art::Mover> Moving;
	std::vector<rv::art::Crew> Crew;
	std::vector<rv::art::Placement> People;            ///< Who may wait on a platform or a quay: the first so many are there, see FRvCrowd...
	uint32 Station = 0; uint64 Place = 0;              ///< ...of this crowd...
	rv::art::Folk Folk = rv::art::Folk::City;          ///< ...and what kind of people they are.
	std::vector<rv::art::Frame> Seats;                 ///< People who sit there by day.
	rv::art::RoadWorksLook Machines;                   ///< Only its machines are filled in.
	std::vector<rv::art::Course> Boats;
	rv::art::FeastArt Feast;
	uint64 FeastTick = 0;
	TArray<rv::art::TollArt> Tolls;
	uint64 Seed = 0;
	void Add(const rv::art::Placement& P);
	template <class T> void Add(const T& All) { for (const rv::art::Placement& P : All) Add(P); }
};
using FRvThingPtr = TSharedPtr<FRvThing, ESPMode::ThreadSafe>;

/** What the worker keeps from one look to the next: where the water is. Only one look at a time may use it. */
struct FRvNearMemory
{
	struct FWater { rv::TilePtr Tiles[9]; int32 Wet = 0; uint32 State = 0; double Z = 0; }; ///< Good for as long as these tiles are the same.
	std::shared_ptr<const rv::MapPlan> Map;
	TMap<uint64, FWater> Water;
	std::shared_ptr<const rv::Buildings> Homes;        ///< Where Great was looked for.
	std::vector<rv::BuildingPtr> Great;                ///< The great works of all towns.
};
/** What one turn of the worker needs, and what it gives. */
struct FRvNearAsk
{
	TSharedPtr<const FRvMoment, ESPMode::ThreadSafe> Now;
	FVector Eye = FVector::ZeroVector;                 ///< Metres.
	bool bPeople = true;                               ///< Anglers: by day and in good weather.
	bool bNoSlopes = false;                            ///< Only to measure what they cost: see ELeave::Slopes.
	double Reach = 1;                                  ///< Makes all distances longer, for tests.
	TMap<uint64, TPair<uint32, uint8>> Have;           ///< The state and level of what is there.
	TSharedPtr<FRvNearMemory, ESPMode::ThreadSafe> Memory; ///< May be left out.
	double Most = 0;                                   ///< Seconds after which nothing new is begun. 0: make everything at once.
};
struct FRvNearFound
{
	TArray<FRvThingPtr> Fresh;                         ///< Take the place of older ones with the same key.
	TArray<uint64> Gone;
	bool bMore = false;                                ///< The time was over: look again at once. What was there stays until then.
};
/** A great work as it is when finished. */
rv::art::GreatArt RvGreatArt(const rv::Terrain& Land, const rv::Building& B, const rv::MapPlan* Map, int32 Year);
/** Runs on any thread. */
TSharedPtr<FRvNearFound> FindNear(const rv::Terrain& Land, const FRvNearAsk& Ask);

/** Who lives and works around this place: near offices in a city people in suits, and in villages and outside towns country people. -RvNoFolk: a mix of all everywhere, as until version 41. Any thread. */
rv::art::Folk RvFolkAt(const FRvMoment& Now, rv::Vec2 P);
/** How dusty and rough walls and streets are here: 0 in villages and outside towns, 1 in towns, 2 in cities. -RvNoCityDust: 0 everywhere, as in version 42. Any thread. */
int32 RvDustAt(const std::vector<rv::TownSpot>* Towns, rv::Vec2 P);

/** What moves of one thing, in this frame. */
struct FRvNearPose
{
	rv::art::LifeView View;                            ///< Its `seconds` are those of the game.
	double Seconds = 0;                                ///< Those of the picture.
	bool bNight = false, bStorm = false;
	int32 Whole = 0;                                   ///< So many of those who wait on a platform have arms and legs. Negative: nobody there moves.
	double Wind = 0;                                   ///< Radians.
	uint64 Tick = 0;
};
void PoseNear(const FRvThing& Thing, const FRvMoment& Now, const FRvNearPose& Pose, std::vector<rv::art::Placement>& Out);
/** Disasters: their pieces, and marks for smoke and flames. Shake: 0 to 1, for a camera close to it. */
void PoseTroubles(const FRvMoment& Now, const rv::Terrain& Land, const FVector& Eye, double Part, std::vector<rv::art::Placement>& Out, std::vector<rv::art::Mark>& Marks, double& Shake);
