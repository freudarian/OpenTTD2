// A piece of land or road, made while playing. The heavy work is done on worker threads.
#pragma once
#include "CoreMinimal.h"
#include "Components/MeshComponent.h"
#include "LocalVertexFactory.h"
#include "RawIndexBuffer.h"
#include "Rendering/ColorVertexBuffer.h"
#include "Rendering/PositionVertexBuffer.h"
#include "Rendering/StaticMeshVertexBuffer.h"
#include "RvPatch.generated.h"

/** The points of a piece. Positions are centimetres from the place of the component. */
struct FRvMesh
{
	TArray<FVector3f> Positions, Normals;
	TArray<FVector2f> UVs;
	TArray<FVector4f> More;   ///< Two more pairs of texture coordinates, or nothing.
	TArray<FColor> Colours;
	TArray<uint32> Indices;   ///< Empty when the triangles are shared.
	FBox3f Box = FBox3f(ForceInit);
};

/** Triangles on the graphics card. */
struct FRvTriangles
{
	FRawStaticIndexBuffer Buffer;
	int32 Count = 0;
	static TSharedPtr<FRvTriangles> Make(const TArray<uint32>& Indices);
};

/** A piece on the graphics card. Kept alive by everything that still draws it. */
struct FRvGpuMesh
{
	FPositionVertexBuffer Positions;
	FStaticMeshVertexBuffer Tangents;
	FColorVertexBuffer Colours;
	FLocalVertexFactory Factory;
	TSharedPtr<FRvTriangles> Triangles;
	FBox3f Box = FBox3f(ForceInit);
	FRvGpuMesh() : Factory(GMaxRHIFeatureLevel, "RvPatch") {}
	static TSharedPtr<FRvGpuMesh> Make(const FRvMesh& Mesh, TSharedPtr<FRvTriangles> Shared); ///< Works on any thread.
	void Upload(); ///< Call once, on the game thread.
};

UCLASS()
class URvPatchComponent : public UMeshComponent
{
	GENERATED_BODY()
public:
	URvPatchComponent();
	void Show(TSharedPtr<FRvGpuMesh> InMesh, const FVector& Place); ///< Shows a piece, or nothing.
	/** Asks the engine to make the programs for the graphics card now. Epic promises that only for components that come from a file. */
	void MakeReady() { PrecachePSOs(); }
	/** The engine's own models are not drawn before the graphics card has their programs. This is how it asks whether we want that too. */
	virtual bool UsePSOPrecacheRenderProxyDelay() const override { return bWaits; }
	bool IsShowing() const { return Mesh.IsValid(); }

	virtual FPrimitiveSceneProxy* CreateSceneProxy() override;
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;
	virtual int32 GetNumMaterials() const override { return 1; }
	virtual void CollectPSOPrecacheData(const FPSOPrecacheParams& Params, FMaterialInterfacePSOPrecacheParamsList& Out) override;

	TSharedPtr<FRvGpuMesh> Mesh;
	/** For materials that move a surface towards the camera: such a piece would seem to be hidden behind itself. */
	bool bAlwaysDraw = false;
	/** Drawn as soon as the card has its programs, and not before: then the whole picture would stand still until they are made. Set it just before MakeReady. */
	bool bWaits = false;
};
