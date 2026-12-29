// Turns roads, tracks and the preview into pieces for the graphics card. Everything here runs on worker threads.
#pragma once
#include "CoreMinimal.h"
#include "RvPatch.h"
#include "rvart/line.h"
#include "RvSim.h"
#include "rvart/way.h"
#include "rv/addon.h"

inline rv::Vec3 Mix(const rv::Vec3& A, const rv::Vec3& B, double F) { return {A.x + (B.x - A.x) * F, A.y + (B.y - A.y) * F, A.z + (B.z - A.z) * F}; }
inline FVector Cm(const rv::Vec3& P) { return FVector(P.x, P.y, P.z) * 100; }

enum ERvPart { RvRoad, RvPavement, RvDeck, RvBed, RvRail, RvVerge, RvShoulder, RvParts };

/** Everything of the roads and tracks in one square of the map. */
struct FRvLines
{
	int32 Cell = 0;
	uint32 Version = 0;
	FVector Origin = FVector::ZeroVector;
	TSharedPtr<FRvGpuMesh> Parts[RvParts];
	TArray<FTransform> Sleepers;
};
FRvLines MakeLines(const rv::Terrain& Land, const rv::Network& Net, const TArray<uint32>& Edges, const TArray<uint32>& Nodes, const FVector& Origin);

/** An opening of a tunnel, for one line or for two tracks together. */
struct FRvPortal
{
	rv::art::TunnelArt::Kind Kind = rv::art::TunnelArt::Kind::Track;
	rv::Vec3 P;                    ///< The middle, at the height of the road or track.
	rv::Vec2 In;                   ///< The way into the ground.
	double Between = 5;            ///< Metres from track to track.
	rv::Mouth A, B;                ///< B only for two tracks.
};
TArray<FRvPortal> PortalsIn(const rv::Network& Net, rv::Vec2 Low, rv::Vec2 High);
bool IsFreeBelow(const rv::Network& Net, const rv::Edge& Edge, double S);
/** What trains ride on there: rails, the beam of a monorail or the guideway of a maglev. */
rv::art::Way RvWayOf(const rv::Edge& Edge);
/** How far a beam or guideway leans at a place, to the left of the direction of the edge above 0. The track and its trains both use this. */
double RvLeanAt(const rv::Network& Net, const rv::Edge& Edge, double S);

/** What the player is drawing, with everything worked out. */
struct FRvPreview
{
	rv::Plan Plan;                 ///< Of the first draft. With more drafts: of all of them together.
	std::vector<rv::Draft> More;   ///< The drafts after the first one.
	FVector Origin = FVector::ZeroVector;
	TSharedPtr<FRvGpuMesh> Mesh;
	bool bUploaded = false;
};
TSharedPtr<FRvPreview> MakePreview(const rv::Terrain& Land, const rv::Network& Net, const std::vector<rv::House>& Houses, const rv::Draft& Draft, const rv::Surroundings* Around, const std::vector<rv::Draft>& More = std::vector<rv::Draft>());
/** Ribbons for a station or a depot that is not there yet. */
TSharedPtr<FRvPreview> MakeSite(const std::vector<std::vector<rv::Vec3>>& Lines, double Half, bool bOk);
/** A ribbon over an existing road or track. */
TSharedPtr<FRvPreview> MakeMark(const rv::Edge& Edge);
