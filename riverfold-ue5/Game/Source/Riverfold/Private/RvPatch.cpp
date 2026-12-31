#include "RvPatch.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialRenderProxy.h"
#include "PrimitiveSceneProxy.h"
#include "PSOPrecache.h"
#include "PipelineStateCache.h"
#include "RenderingThread.h"
#include "SceneInterface.h"
#include "SceneManagement.h"
#include "PrimitiveDrawingUtils.h"
#include <atomic>

extern std::atomic<bool> GRvEngineGoes; // See RvEnd.cpp.
void RvSlowSay(const FString& Text); // See RvWorld.cpp.

/** Buffers must be given back on the render thread, after the last frame that uses them. */
template<class T> static void ReleaseLater(T* Object, TFunction<void(T*)> Release)
{
	if (GRvEngineGoes) return; // The last pieces go when the objects of the level are deleted, and then there may be no graphics card any more. Windows takes back the memory.
	ENQUEUE_RENDER_COMMAND(RvRelease)([Object, Release](FRHICommandListImmediate&) { Release(Object); delete Object; });
}

TSharedPtr<FRvTriangles> FRvTriangles::Make(const TArray<uint32>& Indices)
{
	TSharedPtr<FRvTriangles> T(new FRvTriangles, [](FRvTriangles* Old) { ReleaseLater<FRvTriangles>(Old, [](FRvTriangles* O) { O->Buffer.ReleaseResource(); }); });
	T->Buffer.SetIndices(Indices, EIndexBufferStride::AutoDetect);
	T->Count = Indices.Num() / 3;
	return T;
}

TSharedPtr<FRvGpuMesh> FRvGpuMesh::Make(const FRvMesh& M, TSharedPtr<FRvTriangles> Shared)
{
	TSharedPtr<FRvGpuMesh> G(new FRvGpuMesh, [](FRvGpuMesh* Old) {
		ReleaseLater<FRvGpuMesh>(Old, [](FRvGpuMesh* O) {
			O->Factory.ReleaseResource();
			O->Positions.ReleaseResource();
			O->Tangents.ReleaseResource();
			O->Colours.ReleaseResource();
		});
	});
	const int32 Count = M.Positions.Num();
	G->Positions.Init(M.Positions, false);
	const bool bMore = M.More.Num() > 0;
	G->Tangents.SetUseFullPrecisionUVs(!bMore);
	G->Tangents.Init(Count, bMore ? 3 : 1, false);
	for (int32 i = 0; i < Count; i++)
	{
		const FVector3f N = M.Normals[i];
		const FVector3f X = (FVector3f(1, 0, 0) - N * N.X).GetSafeNormal(1e-6f, FVector3f(0, 1, 0));
		G->Tangents.SetVertexTangents(i, X, FVector3f::CrossProduct(N, X), N);
		G->Tangents.SetVertexUV(i, 0, M.UVs[i]);
		if (bMore) { G->Tangents.SetVertexUV(i, 1, FVector2f(M.More[i].X, M.More[i].Y)); G->Tangents.SetVertexUV(i, 2, FVector2f(M.More[i].Z, M.More[i].W)); }
	}
	G->Colours.InitFromColorArray(M.Colours.GetData(), Count, sizeof(FColor), false);
	G->Box = M.Box;
	G->Triangles = Shared ? Shared : FRvTriangles::Make(M.Indices);
	return G;
}

void FRvGpuMesh::Upload()
{
	ENQUEUE_RENDER_COMMAND(RvUpload)([this](FRHICommandListImmediate& RHICmdList) {
		Positions.InitResource(RHICmdList);
		Tangents.InitResource(RHICmdList);
		Colours.InitResource(RHICmdList);
		if (!Triangles->Buffer.IsInitialized()) Triangles->Buffer.InitResource(RHICmdList);
		FLocalVertexFactory::FDataType Data;
		Positions.BindPositionVertexBuffer(&Factory, Data);
		Tangents.BindTangentVertexBuffer(&Factory, Data);
		Tangents.BindPackedTexCoordVertexBuffer(&Factory, Data);
		Tangents.BindLightMapVertexBuffer(&Factory, Data, 0);
		Colours.BindColorVertexBuffer(&Factory, Data);
		Factory.SetData(RHICmdList, Data);
		Factory.InitResource(RHICmdList);
	});
}

class FRvPatchProxy final : public FPrimitiveSceneProxy
{
public:
	FRvPatchProxy(URvPatchComponent* C) : FPrimitiveSceneProxy(C), Mesh(C->Mesh), Material(C->GetMaterial(0)), Relevance(C->GetMaterialRelevance(GetScene().GetShaderPlatform())), bAlwaysDraw(C->bAlwaysDraw)
	{
		if (!Material) Material = UMaterial::GetDefaultMaterial(MD_Surface);
		EnableGPUSceneSupportFlags();
	}
	virtual SIZE_T GetTypeHash() const override { static size_t Unique; return reinterpret_cast<size_t>(&Unique); }
	virtual bool CanBeOccluded() const override { return !bAlwaysDraw; }
	virtual uint32 GetMemoryFootprint() const override { return sizeof(*this) + GetAllocatedSize(); }

	void Fill(FMeshBatch& B) const
	{
		B.VertexFactory = &Mesh->Factory;
		B.MaterialRenderProxy = Material->GetRenderProxy();
		B.ReverseCulling = IsLocalToWorldDeterminantNegative();
		B.Type = PT_TriangleList;
		B.DepthPriorityGroup = SDPG_World;
		B.LODIndex = 0;
		B.SegmentIndex = 0;
		FMeshBatchElement& E = B.Elements[0];
		E.IndexBuffer = &Mesh->Triangles->Buffer;
		E.FirstIndex = 0;
		E.NumPrimitives = Mesh->Triangles->Count;
		E.MinVertexIndex = 0;
		E.MaxVertexIndex = Mesh->Positions.GetNumVertices() - 1;
	}
	virtual void DrawStaticElements(FStaticPrimitiveDrawInterface* PDI) override
	{
		FMeshBatch B;
		Fill(B);
		PDI->DrawMesh(B, FLT_MAX);
	}
	virtual void GetDynamicMeshElements(const TArray<const FSceneView*>& Views, const FSceneViewFamily& Family, uint32 Visible, FMeshElementCollector& Collector) const override
	{
		for (int32 i = 0; i < Views.Num(); i++)
		{
			if (!(Visible & (1u << i))) continue;
			FMeshBatch& B = Collector.AllocateMesh();
			Fill(B);
			B.bWireframe = Family.EngineShowFlags.Wireframe;
			Collector.AddMesh(i, B);
		}
	}
	virtual FPrimitiveViewRelevance GetViewRelevance(const FSceneView* View) const override
	{
		FPrimitiveViewRelevance R;
		R.bDrawRelevance = IsShown(View);
		R.bShadowRelevance = IsShadowCast(View);
		const bool bWire = View->Family->EngineShowFlags.Wireframe;
		R.bStaticRelevance = !bWire;
		R.bDynamicRelevance = bWire;
		R.bRenderInMainPass = ShouldRenderInMainPass();
		R.bRenderCustomDepth = ShouldRenderCustomDepth();
		Relevance.SetPrimitiveViewRelevance(R);
		R.bVelocityRelevance = DrawsVelocity() && R.bOpaque && R.bRenderInMainPass;
		return R;
	}
private:
	TSharedPtr<FRvGpuMesh> Mesh;
	UMaterialInterface* Material;
	FMaterialRelevance Relevance;
	bool bAlwaysDraw;
};

URvPatchComponent::URvPatchComponent()
{
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	PrimaryComponentTick.bCanEverTick = false;
	Mobility = EComponentMobility::Movable;
}

void URvPatchComponent::Show(TSharedPtr<FRvGpuMesh> InMesh, const FVector& Place)
{
	Mesh = InMesh;
	if (Mesh && !GetComponentLocation().Equals(Place, 0.01)) SetWorldLocation(Place);
	UpdateBounds();
	MarkRenderStateDirty();
}

FPrimitiveSceneProxy* URvPatchComponent::CreateSceneProxy()
{
	if (!Mesh) return nullptr;
	if (bWaits && CheckPSOPrecachingAndBoostPriority(EPSOPrecachePriority::Highest)) // The engine calls this again when they are ready.
	{
		RvSlowSay(TEXT("a piece waits for its programs: ") + GetNameSafe(GetMaterial(0)));
		return nullptr;
	}
	return new FRvPatchProxy(this);
}

FBoxSphereBounds URvPatchComponent::CalcBounds(const FTransform& T) const
{
	return Mesh ? FBoxSphereBounds(FBox(Mesh->Box)).TransformBy(T) : FBoxSphereBounds(T.GetLocation(), FVector::ZeroVector, 0);
}

void URvPatchComponent::CollectPSOPrecacheData(const FPSOPrecacheParams& Params, FMaterialInterfacePSOPrecacheParamsList& Out)
{
	FMaterialInterfacePSOPrecacheParams P;
	P.MaterialInterface = GetMaterial(0) ? GetMaterial(0) : UMaterial::GetDefaultMaterial(MD_Surface);
	P.PSOPrecacheParams = Params;
	P.VertexFactoryDataList.Add(FPSOPrecacheVertexFactoryData(&FLocalVertexFactory::StaticType));
	AddMaterialInterfacePSOPrecacheParamsToList(P, Out);
}
