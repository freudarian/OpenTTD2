/* The building that the tool in the hand would place, half clear on the land before the click: rvui::Ghost. It is made of the real models, beside the frame.
 * The line around it and its arrow are drawn by the picture of the game itself: ARvHud::DrawMark. See Docs/tools.md, "What one sees before the click". */
#include "RvHomes.h"
#include "RvNear.h"
#include "RvWorld.h"
#include "Components/InstancedStaticMeshComponent.h"

/** How much of it is there: M_ArtGlass leaves out the other points. */
static constexpr float GHOST_LEFT = 0.62f;
static constexpr int32 GHOST_DATA = 1; ///< "Ghost" of M_ArtGlass.

TSharedPtr<FRvGhost> RvGhostOf(const rvui::Preview& Seen, const rv::Terrain& Land, const FRvMoment* Moment)
{
	static const bool bOn = RvHas(TEXT("Ghost"));
	return bOn && Moment && Seen.shown && Seen.ghost && Seen.ghost->Any() ? MakeGhost(Land, *Seen.ghost, *Moment) : nullptr;
}

UInstancedStaticMeshComponent* ARvWorld::GhostPart(int32 Piece)
{
	if (const TObjectPtr<UInstancedStaticMeshComponent>* Old = GhostParts.Find(Piece)) return *Old;
	if (!GhostRoot)
	{
		GhostRoot = NewObject<USceneComponent>(this);
		GhostRoot->SetupAttachment(RootComponent);
		GhostRoot->RegisterComponent();
	}
	auto* C = NewObject<UInstancedStaticMeshComponent>(this);
	C->SetupAttachment(GhostRoot);
	C->SetStaticMesh(PieceMeshes.IsValidIndex(Piece) ? PieceMeshes[Piece].Get() : nullptr);
	for (int32 i = 0; i < FMath::Max(1, C->GetNumMaterials()); i++) C->SetMaterial(i, GlassMaterial);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCanEverAffectNavigation(false);
	/* It is not there yet: no shadow, and no light from it. */
	C->SetCastShadow(false);
	C->bAffectDistanceFieldLighting = false; C->bAffectDynamicIndirectLighting = false;
	C->SetVisibleInRayTracing(false);
	C->SetCustomPrimitiveDataFloat(GHOST_DATA, GHOST_LEFT);
	C->SetNumCustomDataFloats(4);
	C->RegisterComponent();
	GhostParts.Add(Piece, C);
	return C;
}

/** Shows the newest one. What only moved as a whole keeps its pieces: most answers while the mouse goes over level land. */
void ARvWorld::UpdateGhost()
{
	if (GhostShown == Ghost) return;
	const TSharedPtr<FRvGhost> Before = MoveTemp(GhostShown);
	GhostShown = Ghost;
	const FRvGhost None;
	const FRvGhost &Old = Before ? *Before : None, &New = Ghost ? *Ghost : None;
	for (const FRvGhost::FPart& Part : Old.Parts) if (!New.Parts.ContainsByPredicate([&](const FRvGhost::FPart& P) { return P.Piece == Part.Piece; })) GhostPart(Part.Piece)->ClearInstances();
	if (GhostBody && !New.Bodies && GhostBody->Mesh) GhostBody->Show(nullptr, FVector::ZeroVector);
	if (!Ghost) return;
	GhostPart(0);
	GhostRoot->SetWorldLocation(New.Origin);
	for (const FRvGhost::FPart& Part : New.Parts)
	{
		const FRvGhost::FPart* Was = Old.Parts.FindByPredicate([&](const FRvGhost::FPart& P) { return P.Piece == Part.Piece; });
		bool bSame = Was && Was->Where.Num() == Part.Where.Num() && Was->Tint == Part.Tint;
		for (int32 i = 0; i < Part.Where.Num() && bSame; i++) bSame = Part.Where[i].Equals(Was->Where[i], 0.01);
		if (bSame) continue;
		UInstancedStaticMeshComponent* C = GhostPart(Part.Piece);
		RvCheckPlaces(C, Part.Where);
		if (C->GetInstanceCount() == Part.Where.Num()) C->BatchUpdateInstancesTransforms(0, Part.Where, false, false, true);
		else { C->ClearInstances(); C->AddInstances(Part.Where, false, false, false); }
		C->SetCustomData(0, Part.Where.Num() - 1, Part.Tint, true);
	}
	if (!New.Bodies) return;
	if (!Ghost->bUploaded) { New.Bodies->Upload(); Ghost->bUploaded = true; }
	if (!GhostBody) { GhostBody = AddPatch(GlassMaterial, false); GhostBody->bAlwaysDraw = true; GhostBody->SetCustomPrimitiveDataFloat(GHOST_DATA, GHOST_LEFT); }
	GhostBody->Show(New.Bodies, New.Origin);
}
