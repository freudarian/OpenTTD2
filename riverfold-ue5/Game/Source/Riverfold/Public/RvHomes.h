// Puts houses, industries and fields together from the pieces of Art, see Art/README.md.
#pragma once
#include "CoreMinimal.h"
#include "RvPatch.h"
#include "RvSim.h"
#include "rvart/industry.h"

struct FRvMover { uint32 Site; rv::art::Mover Mover; };

/** Everything that stands in one square of the map. */
struct FRvHomes
{
	int32 Cell = 0;
	TArray<FTransform> Where[rv::art::piece::COUNT];
	TArray<float> Tint[rv::art::piece::COUNT]; ///< Three for each instance.
	TArray<FRvMover> Movers;                   ///< Wheels, belts and animals.
	TSharedPtr<FRvGpuMesh> Fields;             ///< The colour of the crops, for far away.
	FVector Origin = FVector::ZeroVector;
	int32 Until = MAX_int32;                   ///< The day on which something looks different: a building goes on, or a crop is ripe.
};

struct FRvHomesWanted
{
	TSharedPtr<const FRvMoment, ESPMode::ThreadSafe> Now;
	FBox2D Square;                             ///< Metres.
	TArray<rv::House> Houses;                  ///< Of the test region.
	TArray<rv::SitePtr> Sites;
	bool bTrees = false;                       ///< Gives each house of the test region a tree behind it, to measure gardens.
};
/** Runs on any thread. */
FRvHomes MakeHomes(const rv::Terrain& Land, const FRvHomesWanted& Wanted);
FTransform PlaceOf(const rv::art::Placement& P);
/** How near a piece must be: 0 and 1 always, 2 within about a kilometre, 3 close by. */
int32 LevelOf(int32 Piece);
