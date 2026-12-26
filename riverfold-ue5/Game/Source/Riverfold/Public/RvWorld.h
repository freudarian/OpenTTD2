// Shows the region: land in many levels of detail, roads, the railway, plants and houses.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RvPatch.h"
#include "rv/network.h"
#include "RvWorld.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UStaticMesh;

/** What a worker thread needs to go on when the level is already gone. */
struct FRvShared
{
	TUniquePtr<rv::Region> Region;
	TSharedPtr<FRvTriangles> Grid;
	std::atomic<bool> bStop{false};
};

struct FRvNode
{
	int32 X, Y, Size;                ///< The corner with the lowest numbers, and the side. Metres.
	int32 Child[4] = {-1, -1, -1, -1};
	uint32 Wanted = 1, Asked = 0, Made = 0; ///< Numbers of the state of the land.
	int32 Seen = 0;
	double AskedAt = 0;
	TSharedPtr<FRvGpuMesh> Mesh;
	TObjectPtr<URvPatchComponent> Component;
};

struct FRvMade { int32 Node; uint32 Version; TSharedPtr<FRvGpuMesh> Mesh; };
struct FRvPlants { int32 Cell; uint32 Version; TArray<FTransform> Kinds[4]; };
struct FRvGrass { FIntPoint Cell; uint32 Version; TArray<FTransform> Tufts; };
struct FRvTuft { FIntPoint Cell{MAX_int32, 0}; uint32 Wanted = 1; bool bBusy = false; TObjectPtr<UInstancedStaticMeshComponent> Part; };

struct FRvCell
{
	uint32 Wanted = 1, Asked = 0, Made = 0;
	bool bBusy = false;
	TArray<FTransform> Waiting[4];
	TObjectPtr<UInstancedStaticMeshComponent> Parts[4];
	int32 Next = 4;
};

UCLASS()
class ARvWorld : public AActor
{
	GENERATED_BODY()
public:
	ARvWorld();
	void Setup(); ///< Makes the region. Call once, before the player looks at it.
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float Delta) override;

	rv::Region& Region() { return *Shared->Region; }
	void Use(rv::Brush Brush, const FVector2D& At, double Radius, double Strength, double Seconds, double Level);
	bool Pick(const FVector& Start, const FVector& Direction, FVector& Hit) const; ///< Metres.
	void TrainPlace(FVector& Place, FVector& Forward) const;                       ///< Metres.
	void SetLumen(bool bOn);
	static bool IsLumenOn();
	int32 Waiting() const { return Busy; }   ///< Pieces that are still being made.
	bool IsComplete() const { return bComplete; }

	FVector ViewPoint = FVector::ZeroVector; ///< Metres. The player sets this before each frame.
	FVector ViewSpeed = FVector::ZeroVector;
	double BrushMs = 0, StreamMs = 0;

protected:
	static constexpr int32 GridSize = 64;
	void BuildSky();
	void BuildStatics();
	void UpdateLand();
	void Visit(int32 Index, bool bShow, double Now);
	bool WantsDetail(const FRvNode& Node) const;
	void Split(int32 Index);
	void Ask(int32 Index);
	void Touch(int32 Index, const rv::LandRect& Rect);
	void UpdatePlants();
	void UpdateGrass();
	void MoveTrain(float Delta);
	URvPatchComponent* AddPatch(UMaterialInterface* Material, const FRvMesh& Mesh, const FVector& Place, bool bShadow);
	UInstancedStaticMeshComponent* AddInstances(UStaticMesh* Mesh, const TArray<FTransform>& Where);

	TSharedPtr<FRvShared, ESPMode::ThreadSafe> Shared;
	TSharedPtr<TQueue<FRvMade, EQueueMode::Mpsc>, ESPMode::ThreadSafe> Made;
	TSharedPtr<TQueue<FRvPlants, EQueueMode::Mpsc>, ESPMode::ThreadSafe> Grown;
	TSharedPtr<TQueue<FRvGrass, EQueueMode::Mpsc>, ESPMode::ThreadSafe> Mown;
	TArray<FRvTuft> Tufts;               ///< Squares of grass around the camera. Each has a fixed place in a turning grid.
	TArray<FRvNode> Nodes;
	TArray<int32> Asking;
	TMap<int32, FRvCell> Cells;
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> SparePlants[4];
	int32 Busy = 0, BusyPlants = 0, Frame = 0;
	bool bComplete = false;
	double SimTime = 0, TrainBefore = 0;

	UPROPERTY() TObjectPtr<class UVolumetricCloudComponent> Cloud;
	UPROPERTY() TArray<TObjectPtr<URvPatchComponent>> Kept;
	UPROPERTY() TArray<TObjectPtr<URvPatchComponent>> Spare;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> KeptPlants;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Vehicles;
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> PlantMeshes;
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> HouseMeshes;
	UPROPERTY() TObjectPtr<UStaticMesh> GrassMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> LocoMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> WagonMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> SleeperMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> PierMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> PlaneMesh;
	UPROPERTY() TObjectPtr<UMaterialInterface> LandMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> WaterMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> RoadMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> PavementMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> BallastMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> RailMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> CloudMaterial;
};
