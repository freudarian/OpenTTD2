#include "RvWorld.h"
#include "Async/ParallelFor.h"
#include "Tasks/Task.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

using namespace rv;

static constexpr int32 ROOT = 32768;     ///< Side of the largest piece. The region itself is 32,000 m.
static constexpr int32 CELL = 512;       ///< Side of a square with plants.
static constexpr int32 CELLS = 64;
static TAutoConsoleVariable<float> CVarDetail(TEXT("rv.Detail"), 2.3f, TEXT("Pieces of land split up closer than this many times their size."));
static TAutoConsoleVariable<float> CVarPlants(TEXT("rv.PlantDistance"), 3600.f, TEXT("Metres."));

static void Many(int Count, const std::function<void(int)>& Work) { ParallelFor(Count, [&](int32 i) { Work(i); }, Count < 4 ? EParallelForFlags::ForceSingleThread : EParallelForFlags::None); }
static FColor Pack(const Cover& C) { return FColor(uint8(C.forest * 255), uint8(C.farm * 255), uint8(C.sand * 255), uint8(C.town * 255)); }
static int32 Wrap(int32 V, int32 N) { return ((V % N) + N) % N; }
static FVector Cm(const Vec3& P) { return FVector(P.x, P.y, P.z) * 100; }

ARvWorld::ARvWorld()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	RootComponent = CreateDefaultSubobject<USceneComponent>("Root");
	auto Material = [](const TCHAR* Name) { return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Generated/%s.%s"), Name, Name)); };
	auto Mesh = [](const TCHAR* Name) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Generated/%s.%s"), Name, Name)); };
	if (HasAnyFlags(RF_ClassDefaultObject)) return;
	LandMaterial = Material(TEXT("M_Land")); WaterMaterial = Material(TEXT("M_Water")); RoadMaterial = Material(TEXT("M_Road"));
	PavementMaterial = Material(TEXT("M_Pavement")); BallastMaterial = Material(TEXT("M_Ballast")); RailMaterial = Material(TEXT("M_Rail"));
	CloudMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst"));
	for (const TCHAR* Name : {TEXT("SM_TreeRound"), TEXT("SM_TreeTall"), TEXT("SM_TreePine"), TEXT("SM_Bush")}) PlantMeshes.Add(Mesh(Name));
	for (const TCHAR* Name : {TEXT("SM_House0"), TEXT("SM_House1"), TEXT("SM_House2"), TEXT("SM_House3")}) HouseMeshes.Add(Mesh(Name));
	GrassMesh = Mesh(TEXT("SM_Grass"));
	LocoMesh = Mesh(TEXT("SM_Loco")); WagonMesh = Mesh(TEXT("SM_Wagon")); SleeperMesh = Mesh(TEXT("SM_Sleeper")); PierMesh = Mesh(TEXT("SM_Pier"));
	PlaneMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
}

void ARvWorld::Setup()
{
	const double Start = FPlatformTime::Seconds();
	Shared = MakeShared<FRvShared, ESPMode::ThreadSafe>();
	Made = MakeShared<TQueue<FRvMade, EQueueMode::Mpsc>, ESPMode::ThreadSafe>();
	Grown = MakeShared<TQueue<FRvPlants, EQueueMode::Mpsc>, ESPMode::ThreadSafe>();
	Mown = MakeShared<TQueue<FRvGrass, EQueueMode::Mpsc>, ESPMode::ThreadSafe>();
	Shared->Region = MakeUnique<rv::Region>(20261226, Many);

	/* All pieces of land have the same triangles: a grid, and a skirt that hangs down around it and hides the seams. */
	TArray<uint32> Index;
	const int32 N = GridSize + 1;
	for (int32 y = 0; y < GridSize; y++) for (int32 x = 0; x < GridSize; x++)
	{
		const uint32 A = y * N + x;
		if ((x + y) & 1) Index.Append({A, A + N, A + 1, A + 1, A + N, A + N + 1});
		else Index.Append({A, A + N, A + N + 1, A, A + N + 1, A + 1});
	}
	auto Skirt = [&](int32 Side, uint32 First, uint32 Step, bool bFlip) {
		const uint32 Low = N * N + Side * N;
		for (uint32 i = 0; i < uint32(GridSize); i++)
		{
			const uint32 A = First + i * Step, B = A + Step, C = Low + i, D = C + 1;
			if (bFlip) Index.Append({A, B, C, B, D, C}); else Index.Append({A, C, B, B, C, D});
		}
	};
	Skirt(0, 0, 1, true); Skirt(1, GridSize * N, 1, false); Skirt(2, 0, N, false); Skirt(3, GridSize, N, true);
	Shared->Grid = FRvTriangles::Make(Index);

	BuildSky();
	BuildStatics();
	FRvNode Root{-ROOT / 2, -ROOT / 2, ROOT};
	Nodes.Add(Root);
	UE_LOG(LogTemp, Display, TEXT("Riverfold: region ready in %.0f ms"), (FPlatformTime::Seconds() - Start) * 1000);
}

void ARvWorld::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Shared) Shared->bStop = true;
	Nodes.Empty();
	Super::EndPlay(Reason);
}

void ARvWorld::BuildSky()
{
	auto Add = [this](auto* C) { C->SetupAttachment(RootComponent); return C; };
	auto* Sun = Add(NewObject<UDirectionalLightComponent>(this));
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetWorldRotation(FRotator(-41, 38, 0));
	Sun->SetIntensity(75000);
	Sun->SetLightColor(FLinearColor(1, 0.93f, 0.82f));
	Sun->SetAtmosphereSunLight(true);
	Sun->LightSourceAngle = 0.6f;
	Sun->bCastCloudShadows = true;
	Sun->CloudShadowStrength = 0.55f;
	Sun->CloudShadowExtent = 40;
	Sun->RegisterComponent();
	auto* Air = Add(NewObject<USkyAtmosphereComponent>(this));
	Air->AerialPespectiveViewDistanceScale = 0.35f;
	Air->RegisterComponent();
	auto* Sky = Add(NewObject<USkyLightComponent>(this));
	Sky->SetMobility(EComponentMobility::Movable);
	Sky->bRealTimeCapture = true;
	Sky->SetIntensity(1.1f);
	Sky->RegisterComponent();
	auto* Fog = Add(NewObject<UExponentialHeightFogComponent>(this));
	Fog->SetFogDensity(0.0009f);
	Fog->SetFogHeightFalloff(0.06f);
	Fog->SetRelativeLocation(FVector(0, 0, 3000));
	Fog->RegisterComponent();
	if (CloudMaterial)
	{
		Cloud = Add(NewObject<UVolumetricCloudComponent>(this));
		Cloud->SetMaterial(CloudMaterial);
		Cloud->SetLayerBottomAltitude(4.5f);
		Cloud->SetLayerHeight(6);
		Cloud->RegisterComponent();
	}
	auto* Post = Add(NewObject<UPostProcessComponent>(this));
	Post->bUnbound = true;
	FPostProcessSettings& S = Post->Settings;
	S.bOverride_AutoExposureMinBrightness = S.bOverride_AutoExposureMaxBrightness = true;
	S.AutoExposureMinBrightness = 12.6f; S.AutoExposureMaxBrightness = 14.2f;
	S.bOverride_AutoExposureBias = true; S.AutoExposureBias = 0.3f;
	S.bOverride_BloomIntensity = true; S.BloomIntensity = 0.25f;
	S.bOverride_VignetteIntensity = true; S.VignetteIntensity = 0.15f;
	S.bOverride_ColorSaturation = true; S.ColorSaturation = FVector4(1.08, 1.08, 1.08, 1);
	S.bOverride_MotionBlurAmount = true; S.MotionBlurAmount = 0;
	S.bOverride_WhiteTemp = true; S.WhiteTemp = 6700;
	Post->RegisterComponent();
}

URvPatchComponent* ARvWorld::AddPatch(UMaterialInterface* Material, const FRvMesh& Mesh, const FVector& Place, bool bShadow)
{
	auto* C = NewObject<URvPatchComponent>(this);
	C->SetupAttachment(RootComponent);
	C->SetMaterial(0, Material);
	C->SetCastShadow(bShadow);
	C->RegisterComponent();
	TSharedPtr<FRvGpuMesh> Gpu = FRvGpuMesh::Make(Mesh, nullptr);
	Gpu->Upload();
	C->Show(Gpu, Place);
	Kept.Add(C);
	return C;
}

UInstancedStaticMeshComponent* ARvWorld::AddInstances(UStaticMesh* Mesh, const TArray<FTransform>& Where)
{
	auto* C = NewObject<UInstancedStaticMeshComponent>(this);
	C->SetupAttachment(RootComponent);
	C->SetStaticMesh(Mesh);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCanEverAffectNavigation(false);
	C->RegisterComponent();
	C->AddInstances(Where, false, true, false);
	KeptPlants.Add(C);
	return C;
}

/** Points that are only used by one flat triangle strip. */
struct FStrip
{
	FRvMesh M;
	FVector Origin;
	uint32 Add(const FVector& P, const FVector3f& Normal, double U, double V)
	{
		const FVector3f Q(P - Origin);
		M.Positions.Add(Q); M.Normals.Add(Normal); M.UVs.Add(FVector2f(U, V)); M.Colours.Add(FColor::White); M.Box += Q;
		return M.Positions.Num() - 1;
	}
	/** Seen from the side of the normal, for points that turn from x to y. */
	void Quad(uint32 A, uint32 B, uint32 C, uint32 D) { M.Indices.Append({A, C, B, A, D, C}); }
};

static FRvMesh FromSurface(const Surface& S, const FVector& Origin)
{
	FRvMesh M;
	for (const Vertex& V : S.vertices)
	{
		const FVector3f Q(Cm(V.p) - Origin);
		M.Positions.Add(Q); M.Normals.Add(FVector3f::ZeroVector); M.UVs.Add(FVector2f(V.u, V.v)); M.Colours.Add(FColor::White); M.Box += Q;
	}
	for (size_t i = 0; i < S.indices.size(); i += 3)
	{
		const uint32 A = S.indices[i], B = S.indices[i + 1], C = S.indices[i + 2];
		M.Indices.Append({A, C, B});
		const FVector3f N = FVector3f::CrossProduct(M.Positions[B] - M.Positions[A], M.Positions[C] - M.Positions[A]);
		M.Normals[A] += N; M.Normals[B] += N; M.Normals[C] += N;
	}
	for (FVector3f& N : M.Normals) N = N.GetSafeNormal(1e-8f, FVector3f(0, 0, 1));
	return M;
}

void ARvWorld::BuildStatics()
{
	const rv::Region& R = *Shared->Region;
	const FVector Town(R.town.x * 100, R.town.y * 100, 0);
	AddPatch(RoadMaterial, FromSurface(R.roads.asphalt, Town), Town, false);
	AddPatch(PavementMaterial, FromSurface(R.roads.pavement, Town), Town, false);

	/* Water at height 0 for the sea, the river and the lakes. */
	for (int32 y = -5; y < 5; y++) for (int32 x = -5; x < 5; x++)
	{
		FStrip Sheet;
		constexpr double SIDE = 8000;
		constexpr int32 N = 16;
		Sheet.Origin = FVector(x + 0.5, y + 0.5, 0) * SIDE * 100;
		for (int32 j = 0; j <= N; j++) for (int32 i = 0; i <= N; i++) Sheet.Add(FVector(x + double(i) / N, y + double(j) / N, 0) * SIDE * 100, FVector3f(0, 0, 1), 0, 0);
		for (int32 j = 0; j < N; j++) for (int32 i = 0; i < N; i++) { const uint32 A = j * (N + 1) + i; Sheet.Quad(A, A + 1, A + N + 2, A + N + 1); }
		AddPatch(WaterMaterial, Sheet.M, Sheet.Origin, false);
	}

	/* The railway, in parts of about 200 m. */
	const Railway& Line = R.railway;
	const int32 Parts = FMath::CeilToInt(Line.length / 200);
	TArray<FTransform> Sleepers, Piers;
	for (int32 p = 0; p < Parts; p++)
	{
		FStrip Bed, Rails;
		const double From = Line.length * p / Parts, To = Line.length * (p + 1) / Parts;
		Bed.Origin = Rails.Origin = Cm(Line.At(From));
		const int32 Steps = FMath::CeilToInt((To - From) / 2);
		for (int32 i = 0; i <= Steps; i++)
		{
			const double S = FMath::Lerp(From, To, double(i) / Steps);
			const FVector P = Cm(Line.At(S));
			const Vec2 D = Line.Direction(S);
			const FVector Left(-D.y, D.x, 0);
			const FVector3f Up(0, 0, 1), L(Left);
			/* The bed: slope, top, slope. On a bridge the sides are walls. */
			const bool bHigh = P.Z / 100 - R.land.Height(P.X / 100, P.Y / 100) > 2;
			const double Foot = bHigh ? 215 : 330, Deep = bHigh ? 150 : 75;
			const FVector3f SideR = bHigh ? -L : (Up - L).GetUnsafeNormal(), SideL = bHigh ? L : (Up + L).GetUnsafeNormal();
			const uint32 B = Bed.Add(P - Left * Foot - FVector(0, 0, Deep), SideR, -3.3, S);
			Bed.Add(P - Left * 210 - FVector(0, 0, 12), SideR, -2.1, S);
			Bed.Add(P - Left * 210 - FVector(0, 0, 12), Up, -2.1, S);
			Bed.Add(P + Left * 210 - FVector(0, 0, 12), Up, 2.1, S);
			Bed.Add(P + Left * 210 - FVector(0, 0, 12), SideL, 2.1, S);
			Bed.Add(P + Left * Foot - FVector(0, 0, Deep), SideL, 3.3, S);
			Bed.Add(P + Left * Foot - FVector(0, 0, Deep), -Up, 3.3, S);
			Bed.Add(P - Left * Foot - FVector(0, 0, Deep), -Up, -3.3, S);
			if (i > 0) for (uint32 k : {0u, 2u, 4u, 6u}) Bed.Quad(B + k - 8, B + k, B + k + 1, B + k - 7);
			for (int32 Side = -1; Side <= 1; Side += 2)
			{
				const FVector C = P + Left * (Side * 75.0);
				const uint32 Q = Rails.Add(C - Left * 4 - FVector(0, 0, 2), -L, 0, S);
				Rails.Add(C - Left * 4 + FVector(0, 0, 15), -L, 0, S);
				Rails.Add(C - Left * 4 + FVector(0, 0, 15), Up, 1, S);
				Rails.Add(C + Left * 4 + FVector(0, 0, 15), Up, 1, S);
				Rails.Add(C + Left * 4 + FVector(0, 0, 15), L, 0, S);
				Rails.Add(C + Left * 4 - FVector(0, 0, 2), L, 0, S);
				if (i > 0) for (uint32 k : {0u, 2u, 4u}) Rails.Quad(Q + k - 12, Q + k, Q + k + 1, Q + k - 11);
			}
		}
		AddPatch(BallastMaterial, Bed.M, Bed.Origin, true);
		AddPatch(RailMaterial, Rails.M, Rails.Origin, false);
	}
	for (double S = 0; S < Line.length; S += 0.65)
	{
		const Vec2 D = Line.Direction(S);
		Sleepers.Add(FTransform(FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(D.y, D.x)), 0), Cm(Line.At(S))));
	}
	for (double S = 0; S < Line.length; S += 24)
	{
		const Vec3 P = Line.At(S);
		const double Ground = R.land.Height(P.x, P.y), High = P.z - 1.5 - Ground;
		if (High < 1.5) continue;
		const Vec2 D = Line.Direction(S);
		Piers.Add(FTransform(FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(D.y, D.x)), 0), FVector(P.x, P.y, Ground - 3) * 100, FVector(1, 1, High + 3)));
	}
	AddInstances(SleeperMesh, Sleepers);
	AddInstances(PierMesh, Piers);

	TArray<FTransform> Houses[4];
	for (const House& H : HousesAlong(R)) Houses[H.kind].Add(FTransform(FRotator(0, FMath::RadiansToDegrees(H.turn), 0), Cm(H.p)));
	for (int32 k = 0; k < 4; k++) if (Houses[k].Num()) AddInstances(HouseMeshes[k], Houses[k]);

	for (int32 v = 0; v < Train::VEHICLES; v++)
	{
		auto* C = NewObject<UStaticMeshComponent>(this);
		C->SetupAttachment(RootComponent);
		C->SetStaticMesh(v == 0 ? LocoMesh : WagonMesh);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->RegisterComponent();
		Vehicles.Add(C);
	}
}

/** Makes one piece of land. Runs on a worker thread. */
static TSharedPtr<FRvGpuMesh> MakeLand(const FRvShared& Shared, int32 X, int32 Y, int32 Size, int32 Grid)
{
	const Terrain& Land = Shared.Region->land;
	const int32 Step = Size / Grid, N = Grid + 1, W = N + 2;
	TArray<float> H;
	H.SetNumUninitialized(W * W);
	for (int32 j = 0; j < W; j++) for (int32 i = 0; i < W; i++) H[j * W + i] = Land.Sample(X + (i - 1) * Step, Y + (j - 1) * Step);
	FRvMesh M;
	const int32 Count = N * N + 4 * N;
	M.Positions.SetNumUninitialized(Count); M.Normals.SetNumUninitialized(Count); M.UVs.SetNumZeroed(Count); M.Colours.SetNumUninitialized(Count);
	const float Half = Size * 50.f;
	for (int32 j = 0; j < N; j++) for (int32 i = 0; i < N; i++)
	{
		const float* P = &H[(j + 1) * W + i + 1];
		const int32 K = j * N + i;
		M.Positions[K] = FVector3f(i * Step * 100.f - Half, j * Step * 100.f - Half, *P * 100);
		M.Normals[K] = FVector3f(P[-1] - P[1], P[-W] - P[W], 2.f * Step).GetUnsafeNormal();
		M.Colours[K] = Pack(Land.CoverAt(X + i * Step, Y + j * Step, *P));
		M.Box += M.Positions[K];
	}
	const float Deep = Step * 90.f + 60;
	auto Skirt = [&](int32 Side, int32 First, int32 Next) {
		for (int32 i = 0; i < N; i++)
		{
			const int32 From = First + i * Next, To = N * N + Side * N + i;
			M.Positions[To] = M.Positions[From] - FVector3f(0, 0, Deep);
			M.Normals[To] = M.Normals[From];
			M.Colours[To] = M.Colours[From];
		}
	};
	Skirt(0, 0, 1); Skirt(1, Grid * N, 1); Skirt(2, 0, N); Skirt(3, Grid, N);
	M.Box.Min.Z -= Deep;
	return FRvGpuMesh::Make(M, Shared.Grid);
}

bool ARvWorld::WantsDetail(const FRvNode& Node) const
{
	if (Node.Size <= GridSize) return false;
	/* The whole region always has a point each 32 m, so rivers stay whole from above and a jump never shows bare land. */
	if (Node.Size > 2048) return true;
	/* Look a little ahead, so detail is ready when the camera gets there. */
	double Best = 1e18;
	for (double T : {0.0, 0.6})
	{
		const FVector V = ViewPoint + ViewSpeed * T;
		const double DX = FMath::Max3(Node.X - V.X, 0.0, V.X - (Node.X + Node.Size)), DY = FMath::Max3(Node.Y - V.Y, 0.0, V.Y - (Node.Y + Node.Size));
		const double DZ = V.Z - Shared->Region->land.Height(FMath::Clamp(V.X, -15999.0, 15998.0), FMath::Clamp(V.Y, -15999.0, 15998.0));
		Best = FMath::Min(Best, DX * DX + DY * DY + DZ * DZ);
	}
	return Best < FMath::Square(CVarDetail.GetValueOnGameThread() * Node.Size);
}

void ARvWorld::Split(int32 Index)
{
	const FRvNode Parent = Nodes[Index];
	const int32 Half = Parent.Size / 2;
	for (int32 k = 0; k < 4; k++)
	{
		FRvNode Child{Parent.X + (k & 1) * Half, Parent.Y + (k >> 1) * Half, Half};
		Child.Seen = Frame;
		Nodes[Index].Child[k] = Nodes.Add(Child);
	}
}

void ARvWorld::Ask(int32 Index)
{
	FRvNode& Node = Nodes[Index];
	Node.Seen = Frame;
	if (Node.Asked != Node.Wanted) Asking.Add(Index);
}

void ARvWorld::Visit(int32 Index, bool bShow, double Now)
{
	Ask(Index);
	bool bDetail = WantsDetail(Nodes[Index]);
	if (bDetail && Nodes[Index].Child[0] < 0) Split(Index);
	bool bChildren = Nodes[Index].Child[0] >= 0;
	if (bChildren)
	{
		for (int32 Child : Nodes[Index].Child)
		{
			if (bDetail) Ask(Child);
			bChildren &= Nodes[Child].Mesh.IsValid();
		}
	}
	/* A piece stays until everything that takes its place is ready, so there is never a hole. */
	const bool bDeeper = bShow && bChildren && (bDetail || !Nodes[Index].Mesh);
	if (bDetail && !bChildren) bComplete = false;
	const int32 Children[4] = {Nodes[Index].Child[0], Nodes[Index].Child[1], Nodes[Index].Child[2], Nodes[Index].Child[3]};
	if (Children[0] >= 0) for (int32 Child : Children)
	{
		if (bDeeper) Visit(Child, true, Now);
		else if (Nodes[Child].Component || Nodes[Child].Child[0] >= 0) Visit(Child, false, Now);
	}

	FRvNode& Node = Nodes[Index];
	const bool bDraw = bShow && !bDeeper && Node.Mesh;
	if (bDraw)
	{
		if (!Node.Component)
		{
			if (Spare.Num()) Node.Component = Spare.Pop(EAllowShrinking::No);
			else
			{
				Node.Component = NewObject<URvPatchComponent>(this);
				Node.Component->SetupAttachment(RootComponent);
				Node.Component->SetMaterial(0, LandMaterial);
				Node.Component->RegisterComponent();
				Kept.Add(Node.Component);
			}
		}
		if (Node.Component->Mesh != Node.Mesh) Node.Component->Show(Node.Mesh, FVector(Node.X + Node.Size / 2, Node.Y + Node.Size / 2, 0) * 100);
	}
	else if (Node.Component)
	{
		Node.Component->Show(nullptr, FVector::ZeroVector);
		Spare.Add(Node.Component);
		Node.Component = nullptr;
	}
	/* Forget pieces that nobody needed for a while. */
	if (!bShow && Frame - Node.Seen > 600 && Node.Size < 2048 && Node.Mesh && Node.Made == Node.Asked) { Node.Mesh = nullptr; Node.Asked = Node.Made = 0; }
}

void ARvWorld::UpdateLand()
{
	const double Now = FPlatformTime::Seconds();
	FRvMade Done;
	int32 Uploads = 0;
	while (Uploads < 24 && Made->Dequeue(Done))
	{
		Busy--;
		FRvNode& Node = Nodes[Done.Node];
		if (Done.Version < Node.Made) continue;
		Node.Made = Done.Version;
		Node.Mesh = Done.Mesh;
		Node.Mesh->Upload();
		Uploads++;
	}
	bComplete = true;
	Asking.Reset();
	Visit(0, true, Now);
	/* Edited land first, then the largest pieces, then the nearest. */
	auto Order = [&](const FRvNode& N) { return double(N.Made > 0 ? -1e9 : 0) - N.Size * 1000.0 + (FVector2D(N.X + N.Size / 2, N.Y + N.Size / 2) - FVector2D(ViewPoint)).Size(); };
	const int32 Room = 48 - Busy;
	if (Asking.Num() > Room) Algo::Sort(Asking, [&](int32 A, int32 B) { return Order(Nodes[A]) < Order(Nodes[B]); });
	int32 Started = 0;
	for (int32 Index : Asking)
	{
		FRvNode& Node = Nodes[Index];
		if (Started >= Room) { bComplete = false; break; }
		if (Node.Asked == Node.Wanted) continue;
		Node.Asked = Node.Wanted;
		Started++; Busy++;
		UE::Tasks::Launch(TEXT("RvLand"), [Shared = Shared, Made = Made, Index, Version = Node.Wanted, X = Node.X, Y = Node.Y, Size = Node.Size] {
			if (!Shared->bStop) Made->Enqueue(FRvMade{Index, Version, MakeLand(*Shared, X, Y, Size, GridSize)});
		}, UE::Tasks::ETaskPriority::BackgroundHigh);
	}
	if (Busy > 0) bComplete = false;
}

void ARvWorld::Touch(int32 Index, const LandRect& Rect)
{
	FRvNode& Node = Nodes[Index];
	const int32 Edge = Node.Size / GridSize;
	if (Node.X - Edge > Rect.x1 || Node.Y - Edge > Rect.y1 || Node.X + Node.Size + Edge < Rect.x0 || Node.Y + Node.Size + Edge < Rect.y0) return;
	Node.Wanted++;
	if (Node.Child[0] >= 0) for (int32 Child : Node.Child) Touch(Child, Rect);
}

void ARvWorld::Use(Brush Brush, const FVector2D& At, double Radius, double Strength, double Seconds, double Level)
{
	const double Start = FPlatformTime::Seconds();
	const LandRect Rect = Shared->Region->land.Apply(Brush, At.X, At.Y, Radius, Strength, Seconds, Level, Many);
	if (Rect.x0 <= Rect.x1)
	{
		Touch(0, Rect);
		for (int32 y = (Rect.y0 + ROOT / 2) / CELL; y <= (Rect.y1 + ROOT / 2) / CELL; y++)
			for (int32 x = (Rect.x0 + ROOT / 2) / CELL; x <= (Rect.x1 + ROOT / 2) / CELL; x++) if (FRvCell* C = Cells.Find(y * CELLS + x)) C->Wanted++;
		for (FRvTuft& T : Tufts) if (T.Cell.X != MAX_int32 && T.Cell.X * 32 <= Rect.x1 && T.Cell.Y * 32 <= Rect.y1 && T.Cell.X * 32 + 32 >= Rect.x0 && T.Cell.Y * 32 + 32 >= Rect.y0) T.Wanted++;
	}
	BrushMs += (FPlatformTime::Seconds() - Start) * 1000;
}

void ARvWorld::UpdatePlants()
{
	FRvPlants Done;
	while (Grown->Dequeue(Done))
	{
		BusyPlants--;
		FRvCell* C = Cells.Find(Done.Cell);
		if (!C) continue;
		C->bBusy = false;
		C->Made = Done.Version;
		for (int32 k = 0; k < 4; k++) C->Waiting[k] = MoveTemp(Done.Kinds[k]);
		C->Next = 0;
	}
	const double Far = CVarPlants.GetValueOnGameThread(), High = FMath::Max(0.0, ViewPoint.Z);
	auto Distance = [&](int32 Key) {
		const FVector2D Middle((Key % CELLS + 0.5) * CELL - ROOT / 2, (Key / CELLS + 0.5) * CELL - ROOT / 2);
		return FMath::Sqrt((Middle - FVector2D(ViewPoint)).SizeSquared() + High * High);
	};
	/* Let go of far squares, a few in each frame. */
	int32 Dropped = 0;
	for (auto It = Cells.CreateIterator(); It && Dropped < 3; ++It)
	{
		if (It->Value.bBusy || Distance(It->Key) < Far * 1.25) continue;
		for (int32 k = 0; k < 4; k++) if (auto& Part = It->Value.Parts[k]) { Part->ClearInstances(); SparePlants[k].Add(Part); Part = nullptr; }
		It.RemoveCurrent();
		Dropped++;
	}
	/* Put plants on the map, one kind of one square at a time. */
	const double Start = FPlatformTime::Seconds();
	for (auto& [Key, C] : Cells)
	{
		if (C.Next >= 4) continue;
		if (FPlatformTime::Seconds() - Start > 0.0012) { bComplete = false; break; }
		const int32 k = C.Next++;
		auto& Part = C.Parts[k];
		if (!Part && C.Waiting[k].IsEmpty()) continue;
		if (!Part)
		{
			if (SparePlants[k].Num()) Part = SparePlants[k].Pop(EAllowShrinking::No);
			else Part = AddInstances(PlantMeshes[k], {});
		}
		if (Part->GetInstanceCount() == C.Waiting[k].Num() && Part->GetInstanceCount() > 0) Part->BatchUpdateInstancesTransforms(0, C.Waiting[k], true, true, true);
		else { Part->ClearInstances(); Part->AddInstances(C.Waiting[k], false, true, false); }
		C.Waiting[k].Empty();
		bComplete = false;
	}
	/* Ask for squares, the nearest first. */
	const int32 CX = FMath::FloorToInt((ViewPoint.X + ROOT / 2) / CELL), CY = FMath::FloorToInt((ViewPoint.Y + ROOT / 2) / CELL), Reach = FMath::CeilToInt(Far / CELL);
	for (int32 Ring = 0; Ring <= Reach && BusyPlants < 6; Ring++)
	{
		for (int32 y = CY - Ring; y <= CY + Ring && BusyPlants < 6; y++) for (int32 x = CX - Ring; x <= CX + Ring && BusyPlants < 6; x++)
		{
			if (FMath::Max(FMath::Abs(x - CX), FMath::Abs(y - CY)) != Ring || x < 0 || y < 0 || x >= CELLS || y >= CELLS) continue;
			const int32 Key = y * CELLS + x;
			if (Distance(Key) > Far) continue;
			FRvCell& C = Cells.FindOrAdd(Key);
			if (C.bBusy || C.Asked == C.Wanted || C.Next < 4) continue;
			C.Asked = C.Wanted;
			C.bBusy = true;
			BusyPlants++;
			UE::Tasks::Launch(TEXT("RvPlants"), [Shared = Shared, Grown = Grown, Key, Version = C.Wanted, X = x * CELL - ROOT / 2, Y = y * CELL - ROOT / 2] {
				if (Shared->bStop) return;
				FRvPlants P{Key, Version};
				for (const Plant& Q : PlantsIn(*Shared->Region, X, Y, CELL))
				{
					if (FMath::Max(FMath::Abs(Q.p.x), FMath::Abs(Q.p.y)) > REGION_HALF - 2) continue;
					P.Kinds[Q.kind].Add(FTransform(FRotator(0, FMath::RadiansToDegrees(Q.turn), 0), Cm(Q.p), FVector(Q.size)));
				}
				Grown->Enqueue(MoveTemp(P));
			}, UE::Tasks::ETaskPriority::BackgroundNormal);
		}
	}
	if (BusyPlants > 0) bComplete = false;
}

void ARvWorld::UpdateGrass()
{
	constexpr int32 SIDE = 9, SQUARE = 32;
	if (Tufts.IsEmpty()) Tufts.SetNum(SIDE * SIDE);
	FRvGrass Done;
	for (int32 i = 0; i < 2 && Mown->Dequeue(Done); i++)
	{
		FRvTuft& T = Tufts[Wrap(Done.Cell.Y, SIDE) * SIDE + Wrap(Done.Cell.X, SIDE)];
		T.bBusy = false;
		if (T.Cell != Done.Cell || T.Wanted != Done.Version) { T.Cell.X = MAX_int32; continue; }
		if (!T.Part) { T.Part = AddInstances(GrassMesh, {}); T.Part->SetCastShadow(false); T.Part->bAffectDistanceFieldLighting = false; T.Part->SetVisibleInRayTracing(false); }
		T.Part->ClearInstances();
		T.Part->AddInstances(Done.Tufts, false, true, false);
	}
	const FVector2D Eye(FMath::Clamp(ViewPoint.X, -15900.0, 15900.0), FMath::Clamp(ViewPoint.Y, -15900.0, 15900.0));
	if (ViewPoint.Z - Shared->Region->land.Height(Eye.X, Eye.Y) > 130) return;
	const FIntPoint Middle(FMath::FloorToInt(Eye.X / SQUARE), FMath::FloorToInt(Eye.Y / SQUARE));
	int32 Started = 0;
	for (int32 y = Middle.Y - SIDE / 2; y <= Middle.Y + SIDE / 2; y++) for (int32 x = Middle.X - SIDE / 2; x <= Middle.X + SIDE / 2; x++)
	{
		FRvTuft& T = Tufts[Wrap(y, SIDE) * SIDE + Wrap(x, SIDE)];
		const FIntPoint Cell(x, y);
		if (T.bBusy || Started >= 6) continue;
		if (T.Cell == Cell && T.Wanted == 1) continue;
		T.Cell = Cell; T.Wanted = 1; T.bBusy = true;
		Started++;
		UE::Tasks::Launch(TEXT("RvGrass"), [Shared = Shared, Mown = Mown, Cell] {
			if (Shared->bStop) return;
			FRvGrass G{Cell, 1};
			const Terrain& Land = Shared->Region->land;
			for (int32 j = 0; j < SQUARE / 2; j++) for (int32 i = 0; i < SQUARE / 2; i++)
			{
				const int32 X = Cell.X * SQUARE + i * 2 + 1, Y = Cell.Y * SQUARE + j * 2 + 1;
				if (FMath::Max(FMath::Abs(X), FMath::Abs(Y)) > REGION_HALF - 4 || Land.Kept(X, Y) > 235) continue;
				const float Z = Land.Sample(X, Y);
				const Cover C = Land.CoverAt(X, Y, Z);
				const FVector N = FVector(Land.Sample(X - 1, Y) - Land.Sample(X + 1, Y), Land.Sample(X, Y - 1) - Land.Sample(X, Y + 1), 2).GetSafeNormal();
				if (C.sand > 0.25f || C.farm > 0.55f || N.Z < 0.86) continue;
				const double Size = 1 - 0.55 * C.forest - 0.35 * C.town;
				G.Tufts.Add(FTransform(FRotationMatrix::MakeFromZX(N, FVector(FMath::Cos(X * 2.3 + Y), FMath::Sin(X * 2.3 + Y), 0)).ToQuat(), FVector(X, Y, Z) * 100, FVector(1.05, 1.05, Size)));
			}
			Mown->Enqueue(MoveTemp(G));
		}, UE::Tasks::ETaskPriority::BackgroundNormal);
	}
}

void ARvWorld::TrainPlace(FVector& Place, FVector& Forward) const
{
	const FVector P = Vehicles[0]->GetComponentLocation() / 100;
	Place = P;
	Forward = Vehicles[0]->GetForwardVector();
}

void ARvWorld::MoveTrain(float Delta)
{
	/* The train moves in fixed steps of 1/20 s. What you see lies between the last two steps. */
	constexpr double STEP = 0.05;
	Train& T = Shared->Region->train;
	const Railway& Line = Shared->Region->railway;
	SimTime += FMath::Min(Delta, 0.25f);
	while (SimTime >= STEP) { TrainBefore = T.s; T.Step(Line, STEP); SimTime -= STEP; }
	double Moved = T.s - TrainBefore;
	if (Moved < 0) Moved += Line.length;
	Train Shown = T;
	Shown.s = TrainBefore + Moved * SimTime / STEP;
	for (int32 v = 0; v < Vehicles.Num(); v++)
	{
		Vec3 F, B;
		Shown.Place(Line, v, F, B);
		const FVector Front = Cm(F), Back = Cm(B);
		Vehicles[v]->SetWorldLocationAndRotation((Front + Back) / 2 + FVector(0, 0, 15), (Front - Back).Rotation());
	}
}

void ARvWorld::Tick(float Delta)
{
	Super::Tick(Delta);
	Frame++;
	MoveTrain(Delta);
	/* Clouds must not hide the map. */
	if (Cloud) Cloud->SetVisibility(ViewPoint.Z < 2600);
	const double Start = FPlatformTime::Seconds();
	UpdateLand();
	UpdatePlants();
	UpdateGrass();
	StreamMs = (FPlatformTime::Seconds() - Start) * 1000;
}

bool ARvWorld::Pick(const FVector& Start, const FVector& Direction, FVector& Hit) const
{
	const Terrain& Land = Shared->Region->land;
	auto Above = [&](double T) { const FVector P = Start + Direction * T; return P.Z - FMath::Max(0.0, Land.Height(FMath::Clamp(P.X, -15999.0, 15998.0), FMath::Clamp(P.Y, -15999.0, 15998.0))); };
	double T = 0, Before = 0, Room = Above(0);
	if (Room < 0) return false;
	for (int32 i = 0; i < 400 && T < 60000; i++)
	{
		Before = T;
		T += FMath::Max(0.5, Room * 0.45);
		Room = Above(T);
		if (Room > 0) continue;
		for (int32 k = 0; k < 18; k++) { const double M = (Before + T) / 2; (Above(M) > 0 ? Before : T) = M; }
		Hit = Start + Direction * T;
		return FMath::Max(FMath::Abs(Hit.X), FMath::Abs(Hit.Y)) < REGION_HALF;
	}
	return false;
}

/** Asks the engine, because it can refuse a change of its settings. */
bool ARvWorld::IsLumenOn()
{
	auto* V = IConsoleManager::Get().FindConsoleVariable(TEXT("r.DynamicGlobalIlluminationMethod"));
	return V && V->GetInt() == 1;
}

void ARvWorld::SetLumen(bool bOn)
{
	auto Set = [](const TCHAR* Name, int32 Value) { if (auto* V = IConsoleManager::Get().FindConsoleVariable(Name)) V->Set(Value, ECVF_SetByCode); };
	Set(TEXT("r.DynamicGlobalIlluminationMethod"), bOn ? 1 : 0);
	Set(TEXT("r.ReflectionMethod"), bOn ? 1 : 2);
}
