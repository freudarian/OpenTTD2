/* The building that the tool in the hand would place, half clear on the land before the click: rvui::Ghost. It is made of the real models, beside the frame.
 * The line around it and its arrow are drawn by the picture of the game itself: ARvHud::DrawMark. See Docs/tools.md, "What one sees before the click". */
#include "RvHomes.h"
#include "RvNear.h"
#include "RvWorld.h"
#include "Components/InstancedStaticMeshComponent.h"

/** How much of it is there: M_ArtGlass leaves out the other points. With 0.62 and without stripes a house looked built (first pictures of 49). */
static constexpr float GHOST_LEFT = 0.5f;
static constexpr int32 GHOST_DATA = 1; ///< "Ghost" of M_ArtGlass, and after it "GhostRed", "GhostGreen", "GhostBlue" and "GhostStripe".

TSharedPtr<FRvGhost> RvGhostOf(const rvui::Preview& Seen, const rv::Terrain& Land, const FRvMoment* Moment)
{
	static const bool bOn = RvHas(TEXT("Ghost"));
	if (!bOn || !Moment || !Seen.shown || !Seen.ghost || !Seen.ghost->Any()) return nullptr;
	const TSharedPtr<FRvGhost> Made = MakeGhost(Land, *Seen.ghost, *Moment);
	Made->Tone = Seen.blocked.empty() ? Seen.tone : rvui::Tone::Normal; // What is in the way is red, and so is the line around it. The rest keeps its colours.
	return Made;
}

/** Stripes in the pale colour of its line, about equally wide on the screen from near and from far: they only change by doubling. */
void ARvWorld::PaintGhost(UPrimitiveComponent* Part) const
{
	Part->SetCustomPrimitiveDataFloat(GHOST_DATA, GHOST_LEFT);
	const float All[] = {GhostLook.R, GhostLook.G, GhostLook.B, GhostLook.A};
	for (int32 i = 0; i < 4; i++) Part->SetCustomPrimitiveDataFloat(GHOST_DATA + 1 + i, All[i]);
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
	PaintGhost(C);
	C->SetNumCustomDataFloats(4);
	C->RegisterComponent();
	GhostParts.Add(Piece, C);
	return C;
}

/** Shows the newest one. What only moved as a whole keeps its pieces: most answers while the mouse goes over level land. */
void ARvWorld::UpdateGhost()
{
	if (Ghost)
	{
		const FLinearColor Is = RvToneColour(Ghost->Tone);
		const double Away = FVector::Dist(ViewPoint * 100, Ghost->Origin) / 100;
		const FLinearColor Now(0.5f + Is.R / 2, 0.5f + Is.G / 2, 0.5f + Is.B / 2, float(100 * FMath::Pow(2.0, FMath::Clamp(FMath::RoundToDouble(FMath::Log2(FMath::Max(Away, 1.0) * 0.03)), 0.0, 6.0))));
		if (!(Now == GhostLook)) { GhostLook = Now; for (const auto& [Piece, Part] : GhostParts) PaintGhost(Part); if (GhostBody) PaintGhost(GhostBody); }
	}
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
	if (!GhostBody) { GhostBody = AddPatch(GlassMaterial, false); GhostBody->bAlwaysDraw = true; PaintGhost(GhostBody); }
	GhostBody->Show(New.Bodies, New.Origin);
}

/** Behind the loading picture: really drawn once, pieces and a body, where the camera looks. AskPrograms only asks for the programs. A game that runs from the editor makes the shaders of a material when something
 *  is first drawn with it, and until then shows a flat grey: the first building of a player looked so (first pictures of 49). Nobody has a tool in the hand then, so nothing else shows a building. */
void ARvWorld::TryGhost(const FVector2D& At)
{
	if (TriedGhost.IsValid()) { Ghost = TriedGhost; return; }
	TriedGhost = MakeShared<FRvGhost>();
	TriedGhost->Origin = FVector(At, Surface(At.X, At.Y) + 40) * 100; // Above the houses, so that it is not hidden.
	for (const int32 Piece : {0, 1, 2}) TriedGhost->Parts.Add({Piece, {FTransform(FVector(Piece * 500.0, 0, 0))}, {1.f, 1.f, 1.f, 7.f}});
	FRvMesh M;
	for (const FVector3f& P : {FVector3f(0, 0, 0), FVector3f(0, 1000, 0), FVector3f(1000, 0, 0)}) { M.Positions.Add(P); M.Normals.Add(FVector3f(0, 0, 1)); M.UVs.Add(FVector2f::ZeroVector); M.Colours.Add(FColor::White); M.Box += P; }
	M.Indices.Append({0, 1, 2});
	TriedGhost->Bodies = FRvGpuMesh::Make(M, nullptr);
	Ghost = TriedGhost;
}
