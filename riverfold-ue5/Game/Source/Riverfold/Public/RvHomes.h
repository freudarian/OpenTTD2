// Puts houses, industries and fields together from the pieces of Art, see Art/README.md.
#pragma once
#include "CoreMinimal.h"
#include "RvPatch.h"
#include "RvSim.h"
#include "rvart/line.h"
#include "rvart/road.h"
#include "rvart/roadside.h"
#include "rvart/canal.h"
#include "rvart/harbour.h"
#include "rvart/airport.h"
#include "rvart/plane.h"
#include "rv/airfield.h"
#include "rvart/ship.h"
#include "rvart/town.h"
#include "rvart/station.h"
#include "rvart/train.h"
#include "rvart/landmark.h"
#include "rvart/life.h"
#include "rvart/nature.h"
#include "rvart/night.h"

/** All pieces of the models, and room behind them for those of add-ons: RvOwn.h. */
constexpr int32 RV_PIECES = rv::art::piece::COUNT + 256;

struct FRvMover { uint32 Site; rv::art::Mover Mover; };
/** People at work in an industry: they come out by day while it is awake. */
struct FRvHands { uint32 Site = 0; /* 0: not of an industry. */ uint32 Station = 0; ///< They work while somebody or something waits there. 0: always.
	 std::vector<rv::art::Pavement> Walks; std::vector<rv::art::Crew> Crew; };
constexpr uint32 RV_HEARTH = 0xFFFFFFFF; ///< FRvSmoke::Site of the chimney of a home, which smokes when it is cold.
struct FRvSmoke { uint32 Site; /* 0: not of an industry. */ rv::art::Mark Mark; };

/** Everything that stands in one square of the map. */
struct FRvHomes
{
	int32 Cell = 0;
	TArray<FTransform> Where[RV_PIECES];
	TArray<float> Tint[RV_PIECES]; ///< Four for each instance: the colour, and which rvui::Thing it belongs to, for seeing through it. 7: none.
	uint8 Things[RV_PIECES] = {};  ///< All of those together, a bit for each.
	TArray<FRvMover> Movers;                   ///< Wheels, belts and animals.
	TArray<FRvHands> Hands;
	TArray<FRvSmoke> Smoke;                    ///< Chimneys, steam and dust.
	std::vector<rv::art::NightLight> Lights;   ///< Every lamp, and light out of shops, in metres. For ARvWorld::UpdateNight.
	TSharedPtr<FRvGpuMesh> Fields;             ///< The colour of the crops, for far away.
	TSharedPtr<FRvGpuMesh> Bodies;             ///< Platforms, which bend with the tracks.
	TSharedPtr<FRvGpuMesh> Far;                ///< All buildings of the square as one simple shape, for level 1. Only with -RvFarTowns or -RvFarWorks.
	FVector Origin = FVector::ZeroVector;
	bool bGreens = false;                      ///< Lawns that were made for the free ground of now: a new road, station or headquarters makes them again.
	bool bCourt = false;                       ///< A square before a station and its path, made for the roads and houses of now, also those up to 80 m away.
	int32 Until = MAX_int32;                   ///< The day on which something looks different: a building goes on, or a crop is ripe.
};

/**
 * What must go and what must come so that a part with the places Old shows New, in any order: numbers in Old and in New. With Tint also the four numbers of each
 * must be the same. The rest stays as it is, and keeps its shadow. Gone is from high to low, as the engine wants it.
 */
void RvDiffer(const TArray<FTransform>& Old, const float* OldTint, const TArray<FTransform>& New, const float* NewTint, TArray<int32>& Gone, TArray<int32>& Came);

struct FRvHomesWanted
{
	TSharedPtr<const FRvMoment, ESPMode::ThreadSafe> Now;
	FBox2D Square;                             ///< Metres.
	TArray<rv::House> Houses;                  ///< Of the test region.
	TArray<rv::SitePtr> Sites;
	TArray<uint32> Slabs, Depots;              ///< Platforms and depots that belong to this square.
	TArray<uint32> Spans;                      ///< Roads and tracks with a bridge or a tunnel.
	TArray<uint32> Yards, Stops;               ///< Depots beside a road, and stops at the kerb.
	TArray<uint32> Trams;                      ///< Roads with rails.
	TArray<uint32> Canals, Shipyards;
	bool bTrees = false;                       ///< Gives each house of the test region a tree behind it, to measure gardens.
	TArray<uint32> Ways;                       ///< Tracks that are not plain: with wires, a beam or a guideway.
	const rvui::Ghost* Ghost = nullptr;        ///< Only this, which is not there yet. The square is its middle.
};
/** Runs on any thread. */
FRvHomes MakeHomes(const rv::Terrain& Land, const FRvHomesWanted& Wanted);
/** What a click with a tool would build, as the real models. All places are from Origin on, in centimetres. */
struct FRvGhost
{
	struct FPart { int32 Piece; TArray<FTransform> Where; TArray<float> Tint; };
	FVector Origin = FVector::ZeroVector;
	TArray<FPart> Parts;
	TSharedPtr<FRvGpuMesh> Bodies;
	bool bUploaded = false;
	rvui::Tone Tone = rvui::Tone::Good;        ///< Of the line around it.
};
/** Runs on any thread. */
TSharedPtr<FRvGhost> RvGhostOf(const rvui::Preview& Seen, const rv::Terrain& Land, const FRvMoment* Moment); ///< Null when there is none, or with -RvNoGhost.
TSharedPtr<FRvGhost> MakeGhost(const rv::Terrain& Land, const rvui::Ghost& Ghost, const FRvMoment& Moment);
FTransform PlaceOf(const rv::art::Placement& P);
/** Puts a shape of Art into a mesh, with places relative to Origin (centimetres) and the same bytes as in the pieces. */
void AddShape(FRvMesh& M, const rv::art::Shape& S, const FVector& Origin);
/** A platform as the models want it. Everything that stands on it must ask for the same one. */
rv::art::PlatformSite RvPlatformOf(const rv::Terrain& Land, const rv::Slab& S, rv::art::V3 Paint, const rv::MapPlan* Map);
/** Whether each industry and station gets its own shapes, colours and small things. Off with -RvNoVaried, to compare. */
bool RvVaried();
/** Shelters, yards, roundabouts, crossings and cars of each world and time: Docs/look.md, "Along the streets of each world". Off with -RvNoStreetWorlds. */
bool RvStreetWorlds();
/** Buildings that belong to their region: Docs/look.md. Off with -RvNoRegions. */
bool RvRegions();
/** The climate for the models, and whether a place in the south is a desert and not a jungle. */
rv::art::Clime RvClimeOf(const rv::MapPlan* Map);
bool RvDepotLooks(); ///< -RvNoDepotLooks: all depots of bricks.
bool RvDryAt(const rv::Terrain& Land, rv::Vec2 P);
/** A building of a town as the models want it, without what depends on its neighbours. */
rv::art::TownArt RvTownArt(const rv::Terrain& Land, const rv::Network& Net, const rv::Building& B, const std::vector<rv::TownSpot>* Towns);
/** Where the pigeons of a square live. People walk around it. @return How wide, 0: no place. */
double RvFlockOn(const rv::Terrain& Land, const rv::Network& Net, const rv::Building& Square, rv::art::V3& Middle);
/** An airport as the models want it, with stands and hangars in the order of the rules. False: it is no airport. */
bool AirportArtOf(const rv::Slab& S, const rv::Layout& Stops, rv::art::AirportArt& Art);
/** x along a direction, z up. */
rv::art::Frame FrameAt(const rv::Vec3& P, rv::Vec2 Way);
/** A lighthouse, a transmitter or an object of an add-on, for the models. */
/** A dock with its place: the middle of the side where ships lie. */
struct FRvDock { rv::art::DockArt Art; rv::art::Frame Frame; };
FRvDock RvDockOf(const rv::Slab& S, const rv::art::V3& Paint);
/** Where people wait at a harbour or an airport: the first ones first. Safe on any thread. */
std::vector<rv::art::Placement> RvPortCrowd(const rv::Terrain& Land, const rv::Slab& S, const FRvMoment& Now);
rv::art::LandmarkArt RvLandmarkOf(const rv::MapPlan& Map, const rv::Landmark& Mark, const rv::Terrain& Land);
/** How much larger or smaller than the model of the game this one is drawn, so that it is as high as its numbers say. */
double RvLandmarkSize(const rv::Landmark& Mark);
/** Makes parts larger or smaller, with this place where it is. */
void RvResize(std::span<rv::art::Placement> Parts, const rv::art::V3& About, double Size);
/** A bay beside the lane, with `along`, its sizes and its seed. */
bool RvLayOf(const rv::Network& Net, const rv::Lanes& Lanes, const rv::Berth& B, int32 Year, rv::art::LayArt& Out);
/** A yard with bays, without the colour of its company. False for a bay beside the lane. */
bool RvBaysOf(const rv::Terrain& Land, const FRvMoment& Now, const rv::Slab& S, rv::art::BayYardArt& Out);
/** Where people wait and get on: at a stop, and at a bay beside the lane. False for a yard with bays. */
bool RvKerbOf(const rv::Network& Net, const rv::Lanes& Lanes, const rv::Berth& B, int32 Year, rv::art::StopArt& Out);
/** A stop at the kerb as the models want it. False: its road is gone. */
bool StopArtOf(const rv::Network& Net, const rv::Lanes& Lanes, const rv::Berth& B, int32 Year, rv::art::StopArt& Out);
/** What the truck stops of a station are made for: the freight that comes in most, see FRvStationInfo::Load. Without any they stay as they are. */
void RvLoadOf(const FRvMoment& Now, uint32 Station, rv::art::Goods& Goods, rv::art::V3& Colour);
/** All signals on plain rails, for art::BridgesOver. */
std::vector<rv::art::SignalPlace> RvSignalPlaces(const rv::Network& Net, const rv::Rails& All);
/** Finds room for the legs of a signal bridge and builds it. False: there is no room, or something crosses over the tracks. */
bool RvFitBridge(const rv::Terrain& Land, const FRvMoment& Now, rv::art::SignalBridge& Is, std::vector<rv::art::Placement>& Parts);
inline rv::art::Frame GateOf(const rv::Yard& Y) { return FrameAt(Y.p, Y.in); }
const rv::art::V3 CompanyColour{0.028, 0.136, 0.112};
/** The first colour that a company has chosen, for everything or for one kind of vehicle. On any thread. Until the rules have said it, company 1 is green. */
rv::art::V3 RvPaint(uint8 Company, rv::Livery Kind = rv::Livery::COUNT);
/** For a vehicle: both colours in one, see art::BothPaints, when the second one is another one. Only for paint on models. */
rv::art::V3 RvPaints(uint8 Company, rv::Livery Kind);
FLinearColor RvPaintColour(uint8 Company); ///< For the screen.
FLinearColor RvToneColour(rvui::Tone Tone, uint8 Company = 0); ///< Of what a tool shows: for the screen.
/** Takes the colours over from the rules: on their thread. */
void RvTakePaints(const rv::Economy& Money);
uint32 RvPaintTurn(); ///< Another number when a company has another colour: what stands still must be made again.
/** Whether this piece is part of the simple shape of its square, far away. Off, see FRvRichness. To try it: -RvFarTowns, and -RvFarWorks for industries, stations, airports, docks and depots. */
bool RvFar(int32 Piece);
/** How near a piece must be: 0 and 1 always, 2 within about a kilometre, 3 close by. */
int32 LevelOf(int32 Piece);

/** How rich the picture is, for slower computers: the player chooses it with "Small things" and "Shadows". Docs/near.md, "Lighter shapes for slower computers". */
struct FRvRichness
{
	bool bCalm = false;        ///< All trees are the simpler ones, SM_..._Calm. Never by distance: see ShadeTrees.
	double TreeShade = 0;      ///< Metres. Trees farther than this throw no shadow. 0: all do.
	double BushShade = 0;      ///< The same for bushes. -1: none does.
	double Plants = 1e6;       ///< Metres up to which there are trees, when rv.PlantDistance is not less.
	double Detail = 1;         ///< Times the distances up to which small things are shown.
	bool bWind = true;         ///< Grass moves near the camera.
	bool bFar = false;         ///< Buildings farther than 1.3 km (times Detail) are one simple shape for each square, instead of hundreds of parts: art::JoinFar. At no level: in a full world these shapes are 6 GB, 3 MB for each square of a town, and they won no time (Docs/quality.md).
	bool bLooseLit = true;     ///< What drives and walks counts in the soft light of Lumen. Only from Ultra on, see RvShowScreen: sending it there anew in each picture holds up the drawing thread in a large town.
	bool operator==(const FRvRichness&) const = default;

	/** Both from 0 Low to 3 Ultra, and 4 for the most. */
	static FRvRichness Of(int32 Things, int32 Shadows)
	{
		static constexpr double Reach[] = {0.5, 0.7, 0.85, 1, 1.5};
		FRvRichness R;
		R.Detail = Reach[FMath::Clamp(Things, 0, 4)];
		if (Things <= 0) { R.bCalm = true; R.Plants = 2400; R.bWind = false; }
		else if (Things == 1) R.Plants = 3000; // The trees of High: simpler ones from 600 m and no shadows from 1,000 m saved nothing on the card, and cost 1.5 ms in a flight, because the squares change (version 38).
		if (Shadows <= 0) { R.TreeShade = 500; R.BushShade = -1; }
		return R;
	}
};
/** Whether there are simple shapes for far away: FRvRichness::bFar, -RvFarTowns or -RvFarWorks. */
bool RvFarOn();
void RvSetFar(bool bOn);
