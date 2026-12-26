// Shows the region: land in many levels of detail, roads, the railway, plants and houses.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RvHomes.h"
#include "RvLines.h"
#include "Tasks/Task.h"
#include "RvWorld.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UStaticMesh;

/** What a worker thread needs to go on when the level is already gone. */
struct FRvShared
{
	std::unique_ptr<rv::World> World;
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
struct FRvPlants { int32 Cell; uint32 Version; TArray<TArray<FTransform>> Kinds; }; ///< For each of the PlantMeshes.
struct FRvGrass { FIntPoint Cell; uint32 Version; TArray<FTransform> Tufts; };
struct FRvTuft { FIntPoint Cell{MAX_int32, 0}; uint32 Wanted = 1; bool bBusy = false; TObjectPtr<UInstancedStaticMeshComponent> Part; };

struct FRvCell
{
	uint32 Wanted = 1, Asked = 0, Made = 0;
	bool bBusy = false;
	TArray<TArray<FTransform>> Waiting;
	TArray<UInstancedStaticMeshComponent*> Parts; ///< KeptPlants holds them.
	int32 Next = MAX_int32;
	int32 Month = 0;                 ///< Trees grow, so the picture is made again after some months.
};

/** A square of the map with its roads and tracks. */
struct FRvLineCell
{
	uint32 Wanted = 1, Asked = 0;
	bool bBusy = false;
	TSet<uint32> Edges, Nodes;
	TObjectPtr<URvPatchComponent> Parts[RvParts];
	TObjectPtr<UInstancedStaticMeshComponent> Sleepers, Piers;
};

/** A square of the map with its houses, industries and fields. */
struct FRvHomeCell
{
	uint32 Wanted = 0, Asked = 0;
	bool bBusy = false;
	TArray<rv::House> Houses;
	TArray<rv::SitePtr> Sites;
	FRvHomes Content;
	uint32 Version = 0;              ///< Of the content.
	int32 Level = 0;                 ///< How much of it is shown: 0 nothing, 3 everything.
	int32 Next = rv::art::piece::COUNT;
	struct FPart { UInstancedStaticMeshComponent* Component; uint32 Version; };
	TMap<int32, FPart> Parts;        ///< KeptPlants holds the components.
	URvPatchComponent* Fields = nullptr;
};

/** The world after a step. */
struct FRvStepped { TSharedPtr<const FRvMoment, ESPMode::ThreadSafe> Now; std::vector<int> Tiles; };

UCLASS()
class ARvWorld : public AActor
{
	GENERATED_BODY()
public:
	ARvWorld();
	void Setup(); ///< Makes the region. Call once, before the player looks at it.
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float Delta) override;

	const FRvMoment& Now() const { return *Moment; }     ///< The moment that the picture shows.
	rv::Vec2 Home() const { return HomePlace; }          ///< Where the player begins.
	double Surface(double X, double Y) const;            ///< The land, or the water above it. Metres.
	double Reach() const { return FMath::Min(Land().Reach().x, Land().Reach().y); } ///< Half the side of the map.
	bool Save(const FString& Name);                      ///< Writes the game in the background. False in the test region.
	static bool Load(const UObject* Context, const FString& Name); ///< Starts again with a saved game. False if there is none.
	FString Report;                                      ///< What saving or loading has to say. The player empties it.
	const rv::Terrain& Land() const { return Shared->World->land; }
	rv::Result Do(const decltype(rv::Command::what)& What); ///< The only way for a player to change something.
	void WantPlan(const rv::Draft* Draft);   ///< Call in each frame: what the player is drawing now, or nothing.
	void WantMark(uint32 Edge);              ///< Shows a road or track in red. 0 is nothing.
	const rv::Plan* Plan() const { return Preview && Planned.IsSet() ? &Preview->Plan : nullptr; } ///< The last plan that is ready.
	bool Pick(const FVector& Start, const FVector& Direction, FVector& Hit) const; ///< Metres.
	void TrainPlace(FVector& Place, FVector& Forward, int32 Train = 0) const;       ///< Metres.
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
	void BuildWater();
	void MakeWorld();
	void StartStep();
	void Settle();                           ///< Waits until the rules have nothing to do.
	void Adopt(const FRvStepped& Step);
	void TouchTiles(const std::vector<int>& Tiles);
	void UpdateMovers(float Delta);
	void UpdateLines();
	void UpdateHomes();
	void FollowNetwork();
	void UpdatePreview();
	void UpdateLand();
	void Visit(int32 Index, bool bShow, double Now);
	bool WantsDetail(const FRvNode& Node) const;
	void Split(int32 Index);
	void Ask(int32 Index);
	void Touch(int32 Index, const rv::LandRect& Rect);
	void UpdatePlants();
	void UpdateGrass();
	void MoveTrains(float Delta);
	URvPatchComponent* AddPatch(UMaterialInterface* Material, bool bShadow);
	UInstancedStaticMeshComponent* AddInstances(UStaticMesh* Mesh, const TArray<FTransform>& Where);

	TSharedPtr<FRvShared, ESPMode::ThreadSafe> Shared;
	TSharedPtr<TQueue<FRvMade, EQueueMode::Mpsc>, ESPMode::ThreadSafe> Made;
	TSharedPtr<TQueue<FRvPlants, EQueueMode::Mpsc>, ESPMode::ThreadSafe> Grown;
	TSharedPtr<TQueue<FRvGrass, EQueueMode::Mpsc>, ESPMode::ThreadSafe> Mown;
	TArray<FRvTuft> Tufts;               ///< Squares of grass around the camera. Each has a fixed place in a turning grid.
	TArray<FRvNode> Nodes;
	TArray<int32> Asking;
	TMap<int32, FRvCell> Cells;
	TArray<TArray<UInstancedStaticMeshComponent*>> SparePlants;
	int32 Busy = 0, BusyPlants = 0, Frame = 0;
	bool bComplete = false;
	double SimTime = 0;
	TSharedPtr<const FRvMoment, ESPMode::ThreadSafe> Moment;
	UE::Tasks::TTask<FRvStepped> Stepping;
	TSharedPtr<TQueue<FString, EQueueMode::Mpsc>, ESPMode::ThreadSafe> Written; ///< Answers of the saving.
	rv::Vec2 HomePlace;
	int32 PlantSlot[rv::art::piece::COUNT];

	TSharedPtr<TQueue<FRvLines, EQueueMode::Mpsc>, ESPMode::ThreadSafe> Laid;
	TMap<int32, FRvLineCell> LineCells;
	rv::NetworkPtr ShownNet;
	rv::HousesPtr ShownHouses;
	std::shared_ptr<const rv::Buildings> ShownHomes;
	rv::SitesPtr ShownSites;
	std::map<uint32_t, bool> Awake;
	TMap<uint32, double> Runs;               ///< How long each industry has worked, for its wheels.
	TMap<int32, UInstancedStaticMeshComponent*> MoverParts;
	TMap<int32, TArray<UInstancedStaticMeshComponent*>> SparePieces;
	int32 BusyLines = 0;
	TSharedPtr<TQueue<FRvHomes, EQueueMode::Mpsc>, ESPMode::ThreadSafe> Housed;
	TMap<int32, FRvHomeCell> HomeCells;
	int32 BusyHomes = 0;

	struct FPlanned { TSharedPtr<FRvPreview> Preview; };
	TSharedPtr<TQueue<FPlanned, EQueueMode::Mpsc>, ESPMode::ThreadSafe> Thought;
	TSharedPtr<FRvPreview> Preview, Mark;
	TOptional<rv::Draft> Drawing, Planned;  ///< What the player draws now, and what was worked out last.
	uint32 Changes = 1, PlannedChanges = 0; ///< Counts the changes of the world.
	uint32 Marked = 0;
	bool bPlanning = false;

	UPROPERTY() TObjectPtr<class UVolumetricCloudComponent> Cloud;
	UPROPERTY() TArray<TObjectPtr<URvPatchComponent>> Kept;
	UPROPERTY() TArray<TObjectPtr<URvPatchComponent>> Spare;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> KeptPlants;
	UPROPERTY() TObjectPtr<URvPatchComponent> PreviewPart;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Vehicles; ///< Four for each train.
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> PlantMeshes;
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> PieceMeshes;
	UPROPERTY() TObjectPtr<UStaticMesh> GrassMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> LocoMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> WagonMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> SleeperMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> PierMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> PlaneMesh;
	UPROPERTY() TObjectPtr<UMaterialInterface> LandMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> WaterMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> RiverMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> FieldMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> RoadMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> PavementMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> BallastMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> RailMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> CloudMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> PreviewMaterial;
};
