// Behind the loading picture: draws each kind of thing once, before the player can build it. See Docs/next-build.md, "The first road".
#include "RvWorld.h"
#include "RvNear.h"
#include "RvPatch.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

using namespace rv;

/** Half the side of the small squares, and how far they are from the camera and from each other. Metres. */
static constexpr double WARM_HALF = 0.12, WARM_FAR = 3.5, WARM_STEP = 0.32;
static constexpr int32 WARM_ROW = 9;

/** A square that can be seen from both sides, and looks at the camera. */
static TSharedPtr<FRvGpuMesh> WarmSquare()
{
	FRvMesh M;
	for (int32 Side = 0; Side < 2; Side++) for (int32 k = 0; k < 4; k++)
	{
		const FVector3f P(0, (k & 1 ? 1 : -1) * float(WARM_HALF) * 100, (k & 2 ? 1 : -1) * float(WARM_HALF) * 100);
		M.Positions.Add(P); M.Normals.Add(FVector3f(Side ? 1 : -1, 0, 0)); M.UVs.Add(FVector2f(float(k & 1), float(k >> 1))); M.Colours.Add(FColor::White); M.Box += P;
	}
	M.Indices.Append({0, 1, 2, 1, 3, 2, 4, 6, 5, 5, 6, 7});
	M.Box += FVector3f(-1, 0, 0); M.Box += FVector3f(1, 0, 0);
	TSharedPtr<FRvGpuMesh> Gpu = FRvGpuMesh::Make(M, nullptr);
	Gpu->Upload();
	return Gpu;
}

/**
 * The graphics card needs a program (a pipeline state) for each material in each step of the drawing. The engine makes them early for components
 * that come from a file, but ours are made while playing. The first piece of track, the first line in the air and so on then waited for theirs: 170 ms.
 * @param Eye Of the camera, in centimetres. Call in each frame while loading; the things go along with the camera, so they have a speed as well.
 */
void ARvWorld::Warm(bool bOn, const FVector& Eye, const FRotator& Turn)
{
	if (!bOn)
	{
		for (const TObjectPtr<UMeshComponent>& C : Warmers)
		{
			if (auto* Patch = Cast<URvPatchComponent>(C.Get())) Kept.RemoveSingleSwap(Patch);
			if (auto* Part = Cast<UInstancedStaticMeshComponent>(C.Get())) KeptPlants.RemoveSingleSwap(Part);
			if (C) C->DestroyComponent();
		}
		Warmers.Empty(); WarmOwn.Empty(); WarmLast.Empty();
		return;
	}
	/* Off since version 33. Measured in version 31 with an empty memory of the card: the engine makes all these programs in time by itself, and only this drawing missed some. What had waited in version 30 was most likely flat drawing, which ARvHud::DrawAll still does early. -RvWarm: to compare. */
	static const bool bWanted = FParse::Param(FCommandLine::Get(), TEXT("RvWarm"));
	if (!bWanted) return;
	if (Warmers.IsEmpty())
	{
		const TSharedPtr<FRvGpuMesh> Square = WarmSquare();
		/* The same materials and shadows as in UpdateLines, UpdateHomes, RvNearShow and Setup. A new kind of AddPatch belongs here as well. */
		const struct { UMaterialInterface* Material; bool bShadow; } Patches[] = {
			{RoadMaterial, false}, {PavementMaterial, false}, {PavementMaterial, true}, {BallastMaterial, false}, {RailMaterial, false}, {VergeMaterial, false}, {ShoulderMaterial, false},
			{PreviewMaterial, false}, {WashMaterial, false}, {ArtMaterial, true}, {FieldMaterial, false}, {ShoreMaterial, false}, {DitchMaterial, false}, {RiverMaterial, false}};
		for (const auto& Each : Patches)
		{
			if (!Each.Material) continue;
			URvPatchComponent* C = AddPatch(Each.Material, Each.bShadow);
			C->MakeReady();
			C->Show(Square, Eye);
			Warmers.Add(C); WarmOwn.Add(FTransform::Identity);
		}
		/* Two models for each material: one alone could be of the few without Nanite. */
		TMap<UMaterialInterface*, int32> Count;
		auto Model = [&](UStaticMesh* Mesh, UMaterialInterface* Other) {
			if (!Mesh) return;
			const FBoxSphereBounds Is = Mesh->GetBounds();
			const double Scale = WARM_HALF * 100 / FMath::Max(1.0, double(Is.SphereRadius));
			UInstancedStaticMeshComponent* C = AddInstances(Mesh, {});
			C->SetNumCustomDataFloats(4);
			C->SetHasPerInstancePrevTransforms(true);
			if (Other) C->SetMaterial(0, Other);
			Warmers.Add(C); WarmOwn.Add(FTransform(FQuat::Identity, -Is.Origin * Scale, FVector(Scale)));
		};
		auto Look = [&](UStaticMesh* Mesh) {
			UMaterialInterface* Is = Mesh ? Mesh->GetMaterial(0) : nullptr;
			if (!Is || Count.FindOrAdd(Is) >= 2) return;
			Count[Is]++;
			Model(Mesh, nullptr);
		};
		for (const TObjectPtr<UStaticMesh>& Mesh : PieceMeshes) Look(Mesh.Get());
		for (const TObjectPtr<UStaticMesh>& Mesh : PlantMeshes) Look(Mesh.Get());
		for (const TObjectPtr<UStaticMesh>& Mesh : GrassMeshes) Look(Mesh.Get());
		for (UStaticMesh* Mesh : {SleeperMesh.Get(), PierMesh.Get(), PuffMesh.Get()}) Look(Mesh);
		if (WindMaterial && GrassMeshes.Num()) Model(GrassMeshes[0].Get(), WindMaterial.Get());
		/* What fades before the camera, and models of add-ons. */
		for (UMaterialInterface* Other : {GlassMaterial.Get(), OwnMaterial.Get()}) if (Other && PieceMeshes.Num()) Model(PieceMeshes[0].Get(), Other);
		UE_LOG(LogTemp, Display, TEXT("Riverfold: %d kinds of things are drawn once while loading"), Warmers.Num());
	}
	const FVector Way = Turn.Vector(), Right = Turn.RotateVector(FVector(0, 1, 0)), Up = Turn.RotateVector(FVector(0, 0, 1));
	const int32 Rows = FMath::DivideAndRoundUp(Warmers.Num(), WARM_ROW);
	/* A patch moves itself. A model stays in the middle of the world, as all others do, and only its instance moves: the camera jumps many kilometres between two views,
	 * and a component with instances that jumps so far is the likely reason of the fault "OriginX <= OriginMax" (DoubleFloat.cpp) in version 31. */
	const bool bFirst = WarmLast.Num() != Warmers.Num();
	if (bFirst) WarmLast.SetNum(Warmers.Num());
	for (int32 i = 0; i < Warmers.Num(); i++)
	{
		if (!Warmers[i]) continue;
		const FVector At = Eye + (Way * WARM_FAR + Right * ((i % WARM_ROW - (WARM_ROW - 1) / 2.0) * WARM_STEP) + Up * ((i / WARM_ROW - (Rows - 1) / 2.0) * WARM_STEP)) * 100;
		auto* Part = Cast<UInstancedStaticMeshComponent>(Warmers[i].Get());
		if (!Part) { Warmers[i]->SetWorldLocationAndRotation(At, Turn); continue; }
		const FTransform Is(Turn.Quaternion(), At + Turn.RotateVector(WarmOwn[i].GetLocation()), WarmOwn[i].GetScale3D());
		RvCheckPlaces(Part, &Is, 1);
		/* After a jump there is no speed: else it would be drawn across the whole picture. */
		if (bFirst) Part->AddInstances({Is}, false, true, false);
		else Part->BatchUpdateInstancesTransforms(0, TArray<FTransform>{Is}, TArray<FTransform>{FVector::Dist(Is.GetLocation(), WarmLast[i].GetLocation()) < 1e4 ? WarmLast[i] : Is}, true, false, false);
		WarmLast[i] = Is;
	}
}
