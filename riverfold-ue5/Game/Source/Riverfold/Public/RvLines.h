// Turns roads, tracks and the preview into pieces for the graphics card. Everything here runs on worker threads.
#pragma once
#include "CoreMinimal.h"
#include "RvPatch.h"
#include "rvart/line.h"
#include "RvSim.h"
#include "rvart/way.h"
#include "rvart/leaf.h"
#include "rvart/roadside.h"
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
/** A bay beside the lane: it brings its own kerb and pavement, so the road leaves them out there. */
struct FRvLay { uint32 Edge = 0; double Middle = 0; int32 Side = 1; bool operator==(const FRvLay&) const = default; };
FRvLines MakeLines(const rv::Terrain& Land, const rv::Network& Net, const TArray<uint32>& Edges, const TArray<uint32>& Nodes, const FVector& Origin, const TArray<FRvLay>& Lays = {}, const std::vector<rv::TownSpot>* Towns = nullptr);

void RvForgetLines(); ///< When another world begins.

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
/** The part of a bridge that opens, for the models. Ground and water are for the caller. */
rv::art::LeafArt RvLeafOf(const rv::Edge& Edge, const rv::Leaf& Leaf, const rv::Lanes* Lanes);
/** Whether a place of an edge lies in a part that opens, or within some metres of it. */
bool RvInLeaf(const rv::Edge& Edge, double S, double Room = 0);
/** A switch or a crossing of beams or guideways, at a node. */
struct FRvJoint
{
	uint32 Node = 0;
	rv::art::Way Way = rv::art::Way::Beam;
	bool bCross = false;
	TArray<uint32> Legs;   ///< A switch: its two or three legs. A crossing: the two edges of the first track.
	TArray<uint32> Other;  ///< A switch: the edges on the other side. A crossing: the second track.
	double Reach = 0;      ///< So far from the node there is no plain track.
	double At[2] = {0, 0}; ///< A crossing without a node: where it lies along its first and its second track.
	FVector Place = FVector::ZeroVector;
	uint32 First() const { uint32 Least = MAX_uint32; for (uint32 Id : Legs) Least = FMath::Min(Least, Id); if (bCross) for (uint32 Id : Other) Least = FMath::Min(Least, Id); return Least; }
};
/** The track at a distance from a node, along an edge and on over the next ones. x points away from the node. */
rv::art::Frame RvFrom(const rv::Network& Net, uint32 Node, uint32 Edge, double S);
void RvJointsAt(const rv::Network& Net, const rv::Node& Node, TArray<FRvJoint>& Out);
rv::art::SwitchArt RvSwitchOf(const rv::Network& Net, const FRvJoint& Joint);
rv::art::CrossArt RvCrossOf(const rv::Network& Net, const FRvJoint& Joint);
/** How much plain track to leave out at an end of an edge, for a switch or a crossing. */
double RvClearAt(const rv::Network& Net, const rv::Edge& Edge, bool bAtB);
/** A road or another track that lies across a beam or a guideway at the same height, without a node. */
struct FRvOver { double S = 0, Angle = 0; uint32 Other = 0; double OtherS = 0; bool bRoad = false; };
void RvOversOn(const rv::Network& Net, const rv::Edge& Edge, TArray<FRvOver>& Out);
FRvJoint RvCrossAt(const rv::Network& Net, const rv::Edge& Edge, const FRvOver& Over);

/** What the player is drawing, with everything worked out. */
namespace rvui { struct Washed; }
struct FRvPreview
{
	rv::Plan Plan;                 ///< Of the first draft. With more drafts: of all of them together.
	std::vector<rv::Draft> More;   ///< The drafts after the first one.
	FVector Origin = FVector::ZeroVector;
	TSharedPtr<FRvGpuMesh> Mesh;
	bool bUploaded = false;
	rvui::Preview View;            ///< What travellers would see: only its facts and marks are filled in.
	bool bShort = false;           ///< Only the money is missing. Then the part that it does not reach has a colour of its own.
};
TSharedPtr<FRvPreview> MakePreview(const rv::Terrain& Land, const rv::Network& Net, const std::vector<rv::House>& Houses, const rv::Draft& Draft, const rv::Surroundings* Around, const std::vector<rv::Draft>& More = std::vector<rv::Draft>(), const rvui::Purse& Purse = {.endless = true}, const rv::Woods* Trees = nullptr);
/** Ribbons for a station or a depot that is not there yet. */
TSharedPtr<FRvPreview> MakeSite(const std::vector<std::vector<rv::Vec3>>& Lines, double Half, bool bOk, bool bShort = false);
/** The new roads, tracks and canals of a tool of the bars, each piece as wide as it will be: rvui::Preview::after and edges. */
/** Colours on the land: ribbons over roads and tracks, and squares on the ground. See rvui/wash.h. */
TSharedPtr<FRvPreview> MakeWash(const rvui::Washed& Washed, const rv::Terrain& Land, bool bClear = false); ///< Clear: for who is colour-blind.
TSharedPtr<FRvPreview> MakeFresh(const rv::Network& After, const std::vector<uint32_t>& Edges, const rv::Terrain& Land, bool bOk, bool bShort = false, const std::vector<rv::Vec3>& Beyond = std::vector<rv::Vec3>());
/** What is in the way of a building, red: areas on the land, and a box around a house. Like the new roads it shows through everything. */
TSharedPtr<FRvPreview> MakeBlocked(const std::vector<rv::Hindrance>& All, const rv::Terrain& Land);
/** A ribbon over an existing road or track. */
TSharedPtr<FRvPreview> MakeMark(const rv::Edge& Edge);
