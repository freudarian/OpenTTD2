// Turns roads, tracks and the preview into pieces for the graphics card. Everything here runs on worker threads.
#pragma once
#include "CoreMinimal.h"
#include "RvPatch.h"
#include "RvSim.h"

inline FVector Cm(const rv::Vec3& P) { return FVector(P.x, P.y, P.z) * 100; }

enum ERvPart { RvRoad, RvPavement, RvDeck, RvBed, RvRail, RvParts };

/** Everything of the roads and tracks in one square of the map. */
struct FRvLines
{
	int32 Cell = 0;
	uint32 Version = 0;
	FVector Origin = FVector::ZeroVector;
	TSharedPtr<FRvGpuMesh> Parts[RvParts];
	TArray<FTransform> Sleepers, Piers;
};
FRvLines MakeLines(const rv::Terrain& Land, const rv::Network& Net, const TArray<uint32>& Edges, const TArray<uint32>& Nodes, const FVector& Origin);

/** What the player is drawing, with everything worked out. */
struct FRvPreview
{
	rv::Plan Plan;
	FVector Origin = FVector::ZeroVector;
	TSharedPtr<FRvGpuMesh> Mesh;
	bool bUploaded = false;
};
TSharedPtr<FRvPreview> MakePreview(const rv::Terrain& Land, const rv::Network& Net, const std::vector<rv::House>& Houses, const rv::Draft& Draft, const rv::Surroundings* Around);
/** Ribbons for a station or a depot that is not there yet. */
TSharedPtr<FRvPreview> MakeSite(const std::vector<std::vector<rv::Vec3>>& Lines, double Half, bool bOk);
/** A ribbon over an existing road or track. */
TSharedPtr<FRvPreview> MakeMark(const rv::Edge& Edge);
