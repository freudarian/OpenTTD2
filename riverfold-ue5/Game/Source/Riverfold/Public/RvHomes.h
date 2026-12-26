// Puts houses together from the pieces of Art, see Art/README.md.
#pragma once
#include "CoreMinimal.h"
#include "RvSim.h"
#include "rvart/street.h"

/** Instances for one square of the map. */
struct FRvHomes
{
	int32 Cell = 0;
	TArray<FTransform> Where[rv::art::piece::COUNT];
	TArray<float> Tint[rv::art::piece::COUNT]; ///< Three for each instance.
};

/** Runs on any thread. With `bTrees` each house also gets a tree behind it, to measure gardens. */
FRvHomes MakeHomes(const rv::Terrain& Land, const rv::Network& Net, const TArray<rv::House>& Houses, bool bTrees);
