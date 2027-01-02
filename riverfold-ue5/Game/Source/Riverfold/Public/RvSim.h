// The rules, for use in Unreal. Unreal has macros with names such as PI, which must not reach them.
#pragma once
#include "CoreMinimal.h"
#pragma push_macro("PI")
#pragma push_macro("IN")
#pragma push_macro("OUT")
#undef PI
#undef IN
#undef OUT
#include "rv/world.h"
#include "rv/surface.h"
#include "rv/paper.h"
#include "rv/flood.h"
#include "rv/layers.h"
#include "rv/survey.h"
#include "rv/sound.h"
#include "rvart/roadside.h"
#include "rvui/sheet.h"
#include "rvui/tools.h"
#include "rvui/camera.h"
#include "rvui/medals.h"
#include "rvui/notes.h"
#pragma pop_macro("OUT")
#pragma pop_macro("IN")
#pragma pop_macro("PI")

/** A vehicle of a train. Metres, at the top of the rails. */
struct FRvCarView { uint16 Model = 0; bool bShown = false, bTurned = false; uint8 Cargo = 0; float Fill = 0; FVector Front = FVector::ZeroVector, Back = FVector::ZeroVector; };
struct FRvTrainView
{
	uint32 Id = 0, Depot = 0;
	uint8 Company = 0;
	rv::TrainState State = rv::TrainState::InDepot;
	bool bStopped = true, bFlipped = false;
	double Speed = 0, Travelled = 0;
	FVector Head = FVector::ZeroVector;
	TArray<FRvCarView> Cars;
};
/** A bus, truck or tram, or somebody's car. Metres, on the surface of the road. */
struct FRvRoadView
{
	uint32 Id = 0;
	uint16 Model = 0;
	uint8 Company = 0, Cargo = 0, Look = 0;
	bool bCart = false;                        ///< With bCar: a horse and a cart.
	bool bCar = false, bTurned = false, bDoors = false, bBroken = false;
	float Fill = 0, Speed = 0;
	double Travelled = 0;
	TArray<FVector, TInlineAllocator<6>> Holds; ///< The places that its model asks for.
};
enum { RV_PANES = 6 }; ///< So many windows of the library Ui can be open at once.
/** Whose list a vehicle is in, by its number: 0 a train, 1 on a road, 2 a ship, 3 an aircraft. The rules give each its own range. */
inline int32 RvFleetOf(uint32 Id) { return Id < (1u << 28) ? 0 : Id < (1u << 29) ? 1 : Id < (3u << 28) ? 2 : 3; }
/** A lock that is at work: its gates from 0 closed to 1 open, and the water in its chamber. */
/** A part of a bridge that opens for ships. */
struct FRvLeafView { uint32 Id = 0, Edge = 0; float Up = 0; bool bShut = false; FVector Place = FVector::ZeroVector; };

struct FRvSluice { uint32 Id = 0; float Lower = 0, Upper = 0; double Water = 0; };

/** An aircraft that is out of its hangar. */
struct FRvPlaneView
{
	uint32 Id = 0, Field = 0;
	uint16 Model = 0;
	uint8 Company = 0, Phase = 0;
	int32 Place = -1;                     ///< Its stand or hangar at that airport, as the rules count them.
	float Speed = 0, Bank = 0, Pitch = 0;
	float Served = 0;                     ///< Stairs and trucks at its stand: 0 away, 1 all there.
	double Z = 0;                         ///< Its wheels.
	FVector2D P = FVector2D::ZeroVector, Dir = FVector2D(1, 0);
};
struct FRvAirWreck { uint16 Model = 0; FVector P = FVector::ZeroVector; FVector2D Dir = FVector2D(1, 0); };

/** A ship on the water. */
struct FRvShipView
{
	uint32 Id = 0;
	uint16 Model = 0;
	uint8 Company = 0, Cargo = 0;
	bool bMoored = false, bBroken = false;
	float Fill = 0, Speed = 0;
	double Travelled = 0, Z = 0;          ///< Z: the water where it lies.
	FVector2D P = FVector2D::ZeroVector, Dir = FVector2D(1, 0);
};
/** A level crossing. */
struct FRvGate
{
	uint32 Edge = 0, Index = 0;   ///< The road, and the number of the gate on it.
	double Middle = 0, Angle = 0; ///< Along the road, and from the road to the track.
	std::vector<double> Tracks;   ///< Metres across the tracks, from the middle.
	uint8 Way = 0;                ///< An art::Way: rails, a beam that comes up out of the road, or a guideway.
	FVector Place = FVector::ZeroVector;
};
/** One arm of a crossing that can get traffic lights. */
struct FRvLampArm
{
	uint32 Node = 0, Edge = 0;
	bool bForward = true, bWide = false;
	double Kerb = 0;
	FVector Place = FVector::ZeroVector, Back = FVector::ZeroVector; ///< Where the first one waits at the edge of the asphalt, and the direction to who waits.
};
/** A vehicle of the player, only for the tests: see TakeInfos. */
struct FRvTrainInfo
{
	uint32 Id = 0, Depot = 0;
	FString Name, Status;
	bool bStopped = true, bInDepot = true;
	bool bRoad = false, bShip = false, bPlane = false;
	std::vector<rv::Order> Orders;
};
struct FRvStationInfo { uint32 Id = 0; uint8 Company = 0, Style = 1; ///< Style: rv::StationStyle.
	 rv::art::StopLoad Load;                ///< The freight that its truck stops are made for, a rv::Cargo. It begins anew with each game that is opened.
	 int32 Waiting = 0; FString Name; FVector2D Place = FVector2D::ZeroVector; };
struct FRvInfos { TArray<FRvTrainInfo> Trains; TArray<FRvStationInfo> Stations; };

struct FRvTownInfo { uint32 Id = 0; FString Name; FVector2D Place = FVector2D::ZeroVector; int32 People = 0; };

/** The towns for their names on the map, and what opens a window by itself. Made every two seconds. */
struct FRvBooks
{
	TArray<FRvTownInfo> Towns;                             ///< The largest first.
	uint32 StoryPage = 0;                                  ///< A page of the story that waits for this player. 0: none.
	rvui::Closed Closed;                                   ///< The year that ended last, for the own company.
	rvui::Reached Feats;                                   ///< How far the own company is with the achievements. Taken once in some days.
	uint32 End = 0;                                        ///< The news that the game is over or that the last year has ended. 0: not yet.
};

struct FRvMore;                       ///< See RvNear.h.

/** Days between the money clock and the dates in the books. */
inline int32 RvBookShift(const rv::Economy& E) { const rv::Date D = E.MoneyDate(); return rv::DayOf(D.year, D.month, D.day) - E.clock.day; }
/** The year in which an industry was built. Those that the world began with are 10 to 70 years older than it. shortcut: when the player lets the calendar run slower than the books, a new one counts as of the year in the books. Replace it when rv::Industry keeps its year. */
inline std::shared_ptr<const std::map<uint32_t, int>> RvOpened(const rv::Economy& E)
{
	auto All = std::make_shared<std::map<uint32_t, int>>();
	const int32 First = rv::DayOf(E.settings[rv::Setting::FirstYear], 1, 1), Shift = RvBookShift(E);
	for (const auto& [Id, I] : E.industries) (*All)[Id] = rv::DateOf(I.opens + Shift).year - (I.opens > First ? 0 : 10 + int32(Id * 2654435761u >> 16) % 61);
	return All;
}

/** What the picture and the windows need from one moment of the world. It never changes, so any thread can read it while the rules go on. */
struct FRvMoment
{
	rv::NetworkPtr Net;
	rv::HousesPtr Houses;                                    ///< Only in the test region. The others below only on a map.
	std::shared_ptr<const rv::MapPlan> Map;
	std::shared_ptr<const rv::Lands> Lands;                  ///< Bought land, and which objects stand in the landscape now: MarksIn().
	std::shared_ptr<const rv::Buildings> Homes;
	std::shared_ptr<const rv::Woods> Trees;
	std::shared_ptr<const rv::Surroundings> Around;
	std::shared_ptr<const std::vector<rv::TownSpot>> Towns;
	std::shared_ptr<const std::map<uint32_t, int>> Life;     ///< How busy each industry is.
	std::shared_ptr<const std::map<uint32_t, int>> Opened;   ///< In which year each industry was built: RvOpened().
	std::shared_ptr<const std::map<uint32_t, double>> Trade; ///< How full the shops of each town are, 0 to 1 in steps of art::TradeOf. Empty: no such rule.
	rv::SitesPtr Sites;
	rv::LayoutPtr Layout;
	rv::RailsPtr Rails;                                      ///< Signals, depots and waypoints.
	rv::TracksPtr Tracks;
	double Longest = 0;                                      ///< Metres, of the player's own trains.
	uint64 Tick = 0;
	TSharedPtr<const rvui::Sheet, ESPMode::ThreadSafe> Ui[RV_PANES]; ///< The open windows of the library Ui, made between two steps.
	uint32 UiVersion[RV_PANES] = {};
	TArray<FRvTrainView> Fleet;
	std::shared_ptr<const std::map<uint32_t, bool>> Green;   ///< The signals that show green.
	std::vector<rv::Wreck> Wrecks;
	TMap<uint32, uint32> Held;                               ///< Beams and guideways that a train has claimed, with that train. For switches.
	rv::LanesPtr Lanes;                                      ///< Null in the test region.
	TArray<FRvRoadView> Wheels;                              ///< Vehicles of companies in order of their numbers, then the cars near the camera in order of theirs.
	TSharedPtr<const TArray<FRvGate>, ESPMode::ThreadSafe> Gates;
	TSharedPtr<const TArray<FRvLampArm>, ESPMode::ThreadSafe> Arms;
	TArray<uint8> Lamps;                  ///< For each arm: 0 no lights or far away, 1 red, 2 green.
	TSharedPtr<const FRvMore, ESPMode::ThreadSafe> More; ///< Headquarters, walls, statues, signs, disasters and what waits at the stations.
	rv::HarboursPtr Harbours;             ///< Shipyards and buoys. Null in the test region.
	rv::ChartPtr Chart;                   ///< Where ships can go.
	TArray<FRvShipView> Ships;
	TArray<FRvPlaneView> Planes;
	TArray<FRvAirWreck> AirWrecks;
	TArray<FRvLeafView> Leaves;           ///< All parts of bridges that open.
	TArray<FRvSluice> Sluices;            ///< Only the locks with ships, or with water that is not low yet.
	TSet<uint32> DoorsWanted;             ///< Depots beside a road where a vehicle drives in or out.
	TBitArray<> Shut;                                        ///< For each of the gates.
	std::vector<rv::RoadWreck> RoadWrecks;
	TSharedPtr<const FRvInfos, ESPMode::ThreadSafe> Infos;
	TSharedPtr<const FRvBooks, ESPMode::ThreadSafe> Books;
	std::vector<rv::Train> Trains;
	int32 Day = 0;                                           ///< Of the money clock.
	int32 BookShift = 0;                                     ///< Add it to a day of the money clock for DateOf().
	rv::Date Date;
	int64 Cash = 0, Loan = 0;                                ///< Cents.
	rvui::Purse Purse;                                       ///< What the player can build with.
	bool bUnlimited = false;                                 ///< The company may go below zero.
	std::string Company;
	bool bFirm = false;                                      ///< False: the player only watches, or the company is gone.
	rv::News News;                                           ///< The newest line for the player. Its id is 0 when there is none.
};
