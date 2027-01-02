#include "RvWorld.h"
#include "RvNear.h"
#include "RvOwn.h"
#include "RvPlayer.h"
#include "RvEvening.h"
#include "rvui/places.h"
#include "rvui/shelf.h"
#include "rvui/style.h"
#include "rvart/far.h"
#include "Async/ParallelFor.h"
#include "Tasks/Task.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/StaticMesh.h"
#include "Misc/App.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/SoftObjectPath.h"
#include "Misc/ScopeExit.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Materials/MaterialInterface.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "DynamicRHI.h"
#include "ShaderPipelineCache.h"
#include "UObject/UObjectGlobals.h"
#include "RenderTimer.h"

#pragma push_macro("PI")
#undef PI
#include "rv/save.h"
#include "rvui/pace.h"
#pragma pop_macro("PI")

#include <algorithm>
#include <iterator>

using namespace rv;

static constexpr int32 ROOT = 32768;     ///< Side of the largest piece of land, or twice that: see RootSide. The region itself is 32,000 m.
static constexpr int32 CELL = 512;       ///< Side of a square with plants. They cover ROOT and no more: beyond the region nothing grows.
static constexpr int32 CELLS = 64;
static_assert(CELLS * CELL == ROOT);
/** -RvNearLand: as before version 39, to compare. The land of a map larger than about 4 km then ends in a straight line. */
static bool RvLandGoesFar() { static const bool bFar = !FParse::Param(FCommandLine::Get(), TEXT("RvNearLand")); return bFar; }
/** The land goes on until there is only sea. */
static int32 RootSide(const MapPlan* Map) { return RvLandGoesFar() && Map && FMath::Max(Map->Half().x, Map->Half().y) + MapPlan::ONLY_SEA > ROOT / 2 ? ROOT * 2 : ROOT; }
static TAutoConsoleVariable<float> CVarDetail(TEXT("rv.Detail"), 2.3f, TEXT("Pieces of land split up closer than this many times their size."));
static TAutoConsoleVariable<float> CVarPlants(TEXT("rv.PlantDistance"), 3600.f, TEXT("Metres."));

static void Many(int Count, const std::function<void(int)>& Work) { ParallelFor(Count, [&](int32 i) { Work(i); }, Count < 4 ? EParallelForFlags::ForceSingleThread : EParallelForFlags::None); }
static FColor Pack(const Cover& C) { return FColor(uint8(C.forest * 255), uint8(C.farm * 255), uint8(C.sand * 255), uint8(C.town * 255)); }
static int32 Wrap(int32 V, int32 N) { return ((V % N) + N) % N; }
static constexpr int32 LINES = 256;      ///< Side of a square with roads and tracks.
static int32 LineCell(Vec2 P) { return FMath::Clamp(FMath::FloorToInt((P.y + REGION_HALF) / LINES), 0, 124) * 125 + FMath::Clamp(FMath::FloorToInt((P.x + REGION_HALF) / LINES), 0, 124); }

/** Every square has its own moment, so that not all of them change in one frame. */
static double RvOwnMoment(int32 Key) { return Hash01(Key, 3, 91); }

ARvWorld::ARvWorld()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	RootComponent = CreateDefaultSubobject<USceneComponent>("Root");
	auto Material = [](const TCHAR* Name) { return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Generated/%s.%s"), Name, Name)); };
	auto Mesh = [](const TCHAR* Name) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Generated/%s.%s"), Name, Name)); };
	if (HasAnyFlags(RF_ClassDefaultObject)) return;
	const double Start = FPlatformTime::Seconds();
	LandMaterial = Material(TEXT("M_Land")); WaterMaterial = Material(TEXT("M_Water")); RiverMaterial = Material(TEXT("M_River")); FieldMaterial = Material(TEXT("M_Field")); ArtMaterial = Material(TEXT("M_Art"));
	PuffMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Generated/SM_Puff.SM_Puff"));
	Answers = MakeShared<TQueue<TSharedPtr<FRvAnswer>, EQueueMode::Mpsc>, ESPMode::ThreadSafe>(); RoadMaterial = Material(TEXT("M_Road"));
	PavementMaterial = Material(TEXT("M_Pavement")); BallastMaterial = Material(TEXT("M_Ballast")); VergeMaterial = Material(TEXT("M_Verge")); ShoulderMaterial = Material(TEXT("M_Shoulder")); RailMaterial = Material(TEXT("M_Rail"));
	PreviewMaterial = Material(TEXT("M_Preview")); WashMaterial = Material(TEXT("M_Wash")); ShoreMaterial = Material(TEXT("M_Shore")); DitchMaterial = Material(TEXT("M_Ditch")); WindMaterial = Material(TEXT("M_GrassWind"));
	SkyValues = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Generated/MPC_Sky.MPC_Sky"));
	GlassMaterial = Material(TEXT("M_ArtGlass")); OwnMaterial = Material(TEXT("M_ArtOwn")); GlassValues = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Generated/MPC_Glass.MPC_Glass"));
	WeatherMap = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Generated/T_Weather.T_Weather"));
	CloudMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst"));
	for (const TCHAR* Name : {TEXT("SM_TreeRound"), TEXT("SM_TreeTall"), TEXT("SM_TreePine"), TEXT("SM_Bush")}) PlantMeshes.Add(Mesh(Name));
	for (int32 i = 0; i < art::piece::COUNT; i++)
	{
		const FString Name = TEXT("SM_") + FString(UTF8_TO_TCHAR(art::PieceAt(i).name.c_str()));
		PieceMeshes.Add(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Generated/Art/%s.%s"), *Name, *Name)));
		if (!PieceMeshes.Last()) UE_LOG(LogTemp, Error, TEXT("There is no model %s. Run Scripts/dev.sh assets."), *Name);
		if (PieceMeshes.Last() && art::LiesFlat(i)) FlatMeshes.Add(PieceMeshes.Last());
		if (PieceMeshes.Last() && art::KeepsBare(i)) BareSkins.Add(PieceMeshes.Last());
	}
	for (const TCHAR* Name : {TEXT("SM_Grass"), TEXT("SM_GrassTall"), TEXT("SM_GrassFlowers"), TEXT("SM_GrassPoppies"), TEXT("SM_GrassVerge")}) GrassMeshes.Add(Mesh(Name));
	LocoMesh = Mesh(TEXT("SM_Loco")); WagonMesh = Mesh(TEXT("SM_Wagon")); SleeperMesh = Mesh(TEXT("SM_Sleeper"));
	PlaneMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	RvSlowSay(FString::Printf(TEXT("start: the models of the world were there after %.0f ms"), (FPlatformTime::Seconds() - Start) * 1000));
}

TArray<FSoftObjectPath> RvModelsToRead()
{
	TArray<FSoftObjectPath> Out;
	auto Add = [&](const FString& Folder, const FString& Name) { Out.Add(FSoftObjectPath(FString::Printf(TEXT("/Game/Generated/%s%s.%s"), *Folder, *Name, *Name))); };
	for (const TCHAR* Name : {TEXT("M_Land"), TEXT("M_Water"), TEXT("M_River"), TEXT("M_Field"), TEXT("M_Art"), TEXT("M_Road"), TEXT("M_Pavement"), TEXT("M_Ballast"), TEXT("M_Verge"), TEXT("M_Shoulder"), TEXT("M_Rail"), TEXT("M_Preview"), TEXT("M_Wash"), TEXT("M_Shore"), TEXT("M_ArtGlass"), TEXT("M_ArtOwn"),
		TEXT("MPC_Sky"), TEXT("MPC_Glass"), TEXT("T_Weather"), TEXT("SM_Puff"), TEXT("SM_TreeRound"), TEXT("SM_TreeTall"), TEXT("SM_TreePine"), TEXT("SM_Bush"), TEXT("SM_Grass"), TEXT("SM_GrassTall"), TEXT("SM_GrassFlowers"), TEXT("SM_GrassPoppies"), TEXT("SM_GrassVerge"),
		TEXT("SM_Loco"), TEXT("SM_Wagon"), TEXT("SM_Sleeper")}) Add(FString(), Name);
	for (int32 i = 0; i < art::piece::COUNT; i++)
	{
		const FString Name = TEXT("SM_") + FString(UTF8_TO_TCHAR(art::PieceAt(i).name.c_str()));
		Add(TEXT("Art/"), Name);
		if (art::SeasonalOf(i) > 0) Add(TEXT("Art/"), Name + TEXT("_Winter"));
	}
	return Out;
}

void ARvWorld::Setup()
{
	const double Start = FPlatformTime::Seconds();
	Shared = MakeShared<FRvShared, ESPMode::ThreadSafe>();
	Made = MakeShared<TQueue<FRvMade, EQueueMode::Mpsc>, ESPMode::ThreadSafe>();
	Grown = MakeShared<TQueue<FRvPlants, EQueueMode::Mpsc>, ESPMode::ThreadSafe>();
	Mown = MakeShared<TQueue<FRvGrass, EQueueMode::Mpsc>, ESPMode::ThreadSafe>();
	Housed = MakeShared<TQueue<FRvHomes, EQueueMode::Mpsc>, ESPMode::ThreadSafe>();
	Laid = MakeShared<TQueue<FRvLines, EQueueMode::Mpsc>, ESPMode::ThreadSafe>();
	Thought = MakeShared<TQueue<FPlanned, EQueueMode::Mpsc>, ESPMode::ThreadSafe>();
	Ponderings = MakeShared<TQueue<TSharedPtr<FPondered>, EQueueMode::Mpsc>, ESPMode::ThreadSafe>();
	MakeWorld();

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
	Shared->Corners = MoveTemp(Index);

	BuildSky();
	BuildWater();
	PreviewPart = AddPatch(PreviewMaterial, false);
	PreviewPart->TranslucencySortPriority = 100;
	WashPart = AddPatch(WashMaterial ? WashMaterial : PreviewMaterial, false);
	WashPart->TranslucencySortPriority = 50;
	WashPart->bAlwaysDraw = true;
	Washings = MakeShared<TQueue<TSharedPtr<FRvPreview>, EQueueMode::Mpsc>, ESPMode::ThreadSafe>();
	MoveTrains(0);
	const auto Whole = Shared->World->Map();
	const int32 Side = RootSide(Whole.get());
	if (Whole && RvLandGoesFar()) LandHalf = Whole->Half();
	FRvNode Root{-Side / 2, -Side / 2, Side};
	Nodes.Add(Root);
	UE_LOG(LogTemp, Display, TEXT("Riverfold: region ready in %.0f ms"), (FPlatformTime::Seconds() - Start) * 1000);
	RvSlowSay(FString::Printf(TEXT("start: the world is there after %.0f ms, of that %.0f ms of waiting for the saved game or the new land"), (FPlatformTime::Seconds() - Start) * 1000, WaitedForWorld * 1000));
}

/** Copies what the picture needs. Runs where the rules run. */
static TSharedPtr<const FRvInfos, ESPMode::ThreadSafe> TakeInfos(const World& W, const FRvInfos* Before)
{
	const int32 Day = W.Money()->clock.day;
	auto Out = MakeShared<FRvInfos, ESPMode::ThreadSafe>();
	auto Text = [](const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); };
	/* The windows of the library Ui look at the world themselves. The vehicles are only here for the tests, which tell what they do. */
	static const bool bTests = FCString::Strifind(FCommandLine::Get(), TEXT("RvTest=")) != nullptr || FParse::Param(FCommandLine::Get(), TEXT("RvShots")) || FParse::Param(FCommandLine::Get(), TEXT("RvKeys"));
	if (bTests)
	{
		const rv::Place Here = W.Here();
		/* The texts only look at the world. */
		const Dispatch::Scene Scene{const_cast<Economy&>(*W.Money()), const_cast<Stations&>(*W.Stops()), Here};
		auto Add = [&](uint32 Id, const auto& Fleet, const auto& V, bool bInDepot, int32 Sort) {
			if (V.company != RvMe()) return;
			FRvTrainInfo& I = Out->Trains.AddDefaulted_GetRef();
			I.Id = Id; I.Depot = V.depot; I.Name = Text(V.name); I.Status = Text(Fleet.StatusOf(V, Scene));
			I.bStopped = V.stopped; I.bInDepot = bInDepot;
			I.bRoad = Sort == 1; I.bShip = Sort == 2; I.bPlane = Sort == 3;
			if (const auto L = Fleet.lists.find(V.list); L != Fleet.lists.end()) I.Orders = L->second.orders;
		};
		for (const auto& [Id, T] : W.Rail()->trains) Add(Id, *W.Rail(), T, T.state == TrainState::InDepot, 0);
		if (const Traffic* Road = W.Roads()) for (const auto& [Id, R] : Road->vehicles) Add(Id, *Road, R, R.state == TrainState::InDepot, 1);
		if (const Ships* Fleet = W.Fleet()) for (const auto& [Id, S] : Fleet->ships) Add(Id, *Fleet, S, !Fleet->Afloat(S), 2);
		if (const Planes* Air = W.Air()) for (const auto& [Id, S] : Air->planes) Add(Id, *Air, S, !Air->Out(S), 3);
	}
	int32 Was = 0;
	for (const auto& [Id, S] : W.Stops()->all)
	{
		FRvStationInfo& I = Out->Stations.AddDefaulted_GetRef();
		I.Waiting = S.waiting.Amount();
		/* The stations come in the order of their numbers, so the search goes on where it was. */
		while (Before && Was < Before->Stations.Num() && Before->Stations[Was].Id < Id) Was++;
		if (Before && Was < Before->Stations.Num() && Before->Stations[Was].Id == Id) I.Load = Before->Stations[Was].Load;
		int32 Leader = -1, Most = 0, Own = 0;
		for (const auto& [Kind, R] : S.rated)
		{
			if (Kind == Cargo::People || Kind == Cargo::Mail) continue;
			const int32 In = R.in_month ? R.in_month : R.in; // A new station has only this month.
			if (int32(Kind) == I.Load.kind) Own = In;
			if (In > Most) { Most = In; Leader = int32(Kind); }
		}
		I.Load = art::NextLoad(I.Load, Leader, Most, Own, Day);
		I.Id = Id; I.Company = S.company; I.Style = uint8(S.style); I.Name = Text(S.name); I.Place = FVector2D(S.label_x, S.label_y) / 1000;
	}
	return Out;
}

/** All vehicles are counted for it, so it is done again only after some days. */
static rvui::Reached TakeFeats(const World& W)
{
	static FCriticalSection Lock;
	static rvui::Reached Last;
	static const World* Of = nullptr;
	static int32 Day = -1, Whose = -1;
	FScopeLock Held(&Lock);
	if (Of != &W || Day != W.Money()->clock.day / 4 || Whose != int32(RvMe())) { Of = &W; Day = W.Money()->clock.day / 4; Whose = int32(RvMe()); Last = rvui::FeatsOf(W, RvMe()); }
	return Last;
}

static TSharedPtr<const FRvBooks, ESPMode::ThreadSafe> TakeBooks(const World& W)
{
	auto Out = MakeShared<FRvBooks, ESPMode::ThreadSafe>();
	auto Text = [](const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); };
	for (const auto& [Id, T] : W.Cities()->list) Out->Towns.Add({Id, Text(T.name), FVector2D(T.x, T.y) / 1000, T.people});
	Out->Towns.Sort([](const FRvTownInfo& A, const FRvTownInfo& B) { return A.People != B.People ? A.People > B.People : A.Id < B.Id; });
	const std::map<uint8_t, Career>& Careers = W.Tale().careers;
	if (const auto Mine = Careers.find(RvMe()); Mine != Careers.end() && !Mine->second.open.empty()) Out->StoryPage = Mine->second.open.front();
	for (const News& N : W.Money()->news) if ((N.kind == NewsKind::Final || N.kind == NewsKind::GameOver) && (N.company == 0 || N.company == RvMe())) Out->End = N.id;
	Out->Closed = rvui::BooksOf(W, RvMe());
	Out->Feats = TakeFeats(W);
	return Out;
}

/** Gives the newspaper what is new. Runs where the rules run. */
void FRvShared::ReadNews()
{
	if (!World->Money() || !World->Cities()) return;
	FScopeLock Lock(&DeskLock);
	if (!Desk)
	{
		const TownData* Largest = nullptr;
		for (const auto& [Id, T] : World->Cities()->list) if (!Largest || T.people > Largest->people) Largest = &T;
		Desk = std::make_unique<NewsDesk>(RvMe(), Largest ? Largest->name : std::string(), Largest ? uint32(Largest->x) : 1);
		if (bChoice) Desk->choice = Choice;
	}
	Desk->company = RvMe(); // A guest is another one than the host.
	Desk->Read(*World->Money());
	if (++AdviceTurn % 8 == 1) Adviser.Look(*World, RvMe(), *Desk); // Every four seconds.
}
/** Which news opens the newspaper, as the player chose in the window with the news. */
void ARvWorld::ChooseNews(const rvui::Ask& Wanted)
{
	if (!Shared) return;
	FScopeLock Lock(&Shared->DeskLock);
	for (size_t g = 0; g < Shared->Choice.size(); g++) { const rvui::NewsWish Wish = rvui::WishOf(Wanted, g); Shared->Choice[g] = {rv::Show(Wish.mine), rv::Show(Wish.others)}; }
	Shared->bChoice = true;
	if (Shared->Desk) Shared->Desk->choice = Shared->Choice;
}
/* While the step beside this frame reads the news, these three have nothing: the next frame asks again. In a large world it may read for a long time, and a frame must not wait for that. */
std::optional<Page> ARvWorld::NextPage()
{
	if (!Shared->DeskLock.TryLock()) return {};
	std::optional<Page> Next;
	if (Shared->Desk) Next = Shared->Desk->NextPage(FPlatformTime::Seconds());
	Shared->DeskLock.Unlock();
	return Next;
}
std::optional<Advice> ARvWorld::NextAdvice()
{
	if (!Shared->DeskLock.TryLock()) return {};
	std::optional<Advice> Next;
	if (Shared->Desk) Next = Shared->Desk->NextAdvice(FPlatformTime::Seconds());
	Shared->DeskLock.Unlock();
	return Next;
}
std::optional<Line> ARvWorld::NextLine()
{
	if (!Shared->DeskLock.TryLock()) return {};
	std::optional<Line> Next;
	if (Shared->Desk) Next = Shared->Desk->NextLine(FPlatformTime::Seconds());
	Shared->DeskLock.Unlock();
	return Next;
}
void ARvWorld::ClosePage() { FScopeLock Lock(&Shared->DeskLock); if (Shared->Desk) Shared->Desk->ClosePage(FPlatformTime::Seconds()); }

int32 GRvLinesMade = 0, GRvLandMade = 0, GRvLandShown = 0, GRvTiles = 0; // Counted for -RvSlow.

static bool RvTellsSlow() { static const bool bSlow = FParse::Param(FCommandLine::Get(), TEXT("RvSlow")); return bSlow; }
/** The log of Shipping is empty, so the lines also go to a file: at most once in two seconds, and on another thread, because a busy disk or virus scanner once held the picture up for
	0.7 s here. Never deleted: see RvBeforeEnd. Who writes holds Writing; nobody waits for a file while holding Lock. */
struct FRvSlowFile { FCriticalSection Lock, Writing; FString Lines; double Written = 0; bool bBegun = false; };
static FRvSlowFile& SlowFile() { static FRvSlowFile* const Is = new FRvSlowFile; return *Is; }
static void WriteSlow(bool bNow)
{
	if (!RvTellsSlow()) return;
	FRvSlowFile& Is = SlowFile();
	const double Now = FPlatformTime::Seconds();
	{
		FScopeLock Hold(&Is.Lock);
		if (!bNow && (Is.Lines.IsEmpty() || Now - Is.Written < 2)) return;
		Is.Written = Now;
	}
	auto Write = [] {
		FRvSlowFile& File = SlowFile();
		FScopeLock One(&File.Writing);
		FString Lines;
		{ FScopeLock Hold(&File.Lock); Lines = MoveTemp(File.Lines); File.Lines.Reset(); }
		if (Lines.IsEmpty()) return;
		const FString Name = FPaths::ProjectSavedDir() / TEXT("slow.txt");
		FFileHelper::SaveStringToFile(Lines, *Name, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), File.bBegun ? FILEWRITE_Append : FILEWRITE_None);
		File.bBegun = true;
	};
	if (bNow) Write(); // At the end. Waits for the other thread, when that is still writing.
	else UE::Tasks::Launch(TEXT("RvSlowFile"), MoveTemp(Write), UE::Tasks::ETaskPriority::BackgroundNormal);
}
void RvSlowSay(const FString& Text)
{
	if (!RvTellsSlow()) return;
	UE_LOG(LogTemp, Display, TEXT("Riverfold %s"), *Text);
	FRvSlowFile& Is = SlowFile();
	FScopeLock Hold(&Is.Lock);
	if (Is.Lines.Len() < 1000000) Is.Lines += FString::Printf(TEXT("%.2f s, frame %llu: %s\n"), FPlatformTime::Seconds() - GStartTime, uint64(GFrameCounter), *Text);
}

/** What the engine throws away between two frames is in no part of ours. Milliseconds since the last frame. */
static double GRvGarbage = 0;
static void WatchSlow()
{
	static const bool bOnce = [] {
		RvBeforeEnd([] { WriteSlow(true); });
		static double Began = 0;
		FCoreUObjectDelegates::GetPreGarbageCollectDelegate().AddLambda([] { Began = FPlatformTime::Seconds(); });
		FCoreUObjectDelegates::GetPostGarbageCollect().AddLambda([] { if (Began > 0) GRvGarbage += (FPlatformTime::Seconds() - Began) * 1000; Began = 0; });
		return true;
	}();
	(void)bOnce;
}

void RvCheckPlaces(const UInstancedStaticMeshComponent* Part, const FTransform* Where, int32 Count, int32 First)
{
#if !UE_BUILD_SHIPPING
	/* In centimetres: the largest world ends 16 km from the middle, and the camera can be 21 km high. */
	constexpr double FARTHEST = 6e6;
	static int32 Told = 0;
	if (Told >= 20 || !Part) return;
	auto Tell = [&](int32 Which, const FString& What) {
		Told++;
		UE_LOG(LogTemp, Error, TEXT("Riverfold: a broken place: %s with %s, instance %d of %d: %s"), *Part->GetName(), Part->GetStaticMesh() ? *Part->GetStaticMesh()->GetName() : TEXT("no model"), Which, Part->GetInstanceCount(), *What);
	};
	if (const FVector At = Part->GetComponentLocation(); !At.IsZero()) Tell(-1, TEXT("the component itself is not in the middle of the world: ") + At.ToString());
	for (int32 i = 0; i < Count && Told < 20; i++)
	{
		const FVector At = Where[i].GetLocation(), Size = Where[i].GetScale3D();
		if (Where[i].ContainsNaN() || At.GetAbsMax() > FARTHEST || Size.GetAbsMax() > 1e5) Tell(First + i, Where[i].ToHumanReadableString());
	}
#endif
}

void FRvSlow::Part(const TCHAR* Which)
{
	const double Now = FPlatformTime::Seconds();
	if (RvTellsSlow() && Now - Mark > 0.001) Parts += FString::Printf(TEXT(" %s %.0f"), Which, (Now - Mark) * 1000);
	Mark = Now;
}
FRvSlow::~FRvSlow()
{
	const double Took = FPlatformTime::Seconds() - Start;
	if (RvTellsSlow() && Took > 0.004) RvSlowSay(FString::Printf(TEXT("slow %s: %.0f ms%s%s"), Name, Took * 1000, Parts.IsEmpty() ? TEXT("") : TEXT(":"), *Parts));
}

/* How long each part takes. Only while the tools for makers are on. */
static FCriticalSection GPaceLock;
static rvui::Pace GPace;
static std::atomic<bool> GMeasures = false;
TArray<double>* GRvTestSpent = nullptr;
void RvSpent(rvui::Cost Cost, double Seconds, bool bOnce)
{
	if (GRvTestSpent && !bOnce) (*GRvTestSpent)[int32(Cost)] += Seconds * 1000;
	if (!GMeasures) return;
	FScopeLock Lock(&GPaceLock);
	if (bOnce) GPace.Once(Cost, Seconds * 1000); else GPace.Spent(Cost, Seconds * 1000);
}
static void MeasureFrame(double Seconds)
{
	if (GRvTaste.makers != GMeasures)
	{
		GMeasures = GRvTaste.makers;
		FScopeLock Lock(&GPaceLock);
		GPace.Clear();
		return; // Half a picture says nothing.
	}
	if (!GMeasures) return;
	FScopeLock Lock(&GPaceLock);
	GPace.Frame(Seconds * 1000, FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
}

/* The open window of the library Ui. A step makes it again some times in a second; a click makes it at once, also while the game is paused. */
static FCriticalSection GUiLock;
static rvui::Ask GUiAsk[RV_PANES];
static std::atomic<uint32> GUiVersion[RV_PANES];
static std::atomic<bool> GUiOpen[RV_PANES];
/** Every window of the library Ui comes from here. */
static TSharedPtr<const rvui::Sheet, ESPMode::ThreadSafe> MakeSheet(URvEvening& Evening, const World& W, const rvui::Ask& Ask)
{
	if (Ask.window == rvui::Window::Speeds && GMeasures)
	{
		rvui::PaceNow Speeds;
		{ FScopeLock Lock(&GPaceLock); Speeds = GPace.Now(); }
		return MakeShared<rvui::Sheet, ESPMode::ThreadSafe>(rvui::Finish(rvui::MakeSpeeds(Speeds, Ask), Ask));
	}
	const FRvSpend Spend(rvui::Cost::Sheets, true);
	auto Made = MakeShared<rvui::Sheet, ESPMode::ThreadSafe>(Evening.Loop().Make(Ask));
	if (Ask.window == rvui::Window::Saves || Ask.window == rvui::Window::Tales) Evening.KeepPictures(*Made);
	RvAddToSheet(W, Ask, *Made);
	return Made;
}
bool ARvWorld::Glance(TFunctionRef<void(const rv::World&)> See, bool bWait)
{
	if (!Shared || !Shared->World) return false;
	if (Stepping.IsValid() && !Stepping.IsCompleted() && !bWait) return false;
	Settle();
	See(*Shared->World);
	return true;
}
std::vector<uint8_t> ARvWorld::StoryPicture(uint32 Page)
{
	if (!Shared || !Shared->World) return {};
	Settle();
	const auto& Pages = Shared->World->Tale().pages;
	const auto Found = Pages.find(Page);
	return Found == Pages.end() ? std::vector<uint8_t>() : Found->second.picture;
}
void ARvWorld::WantSheet(const rvui::Ask* Ask, int32 Slot)
{
	if (Slot < 0 || Slot >= RV_PANES) return;
	{ FScopeLock Lock(&GUiLock); GUiOpen[Slot] = Ask != nullptr; if (Ask) GUiAsk[Slot] = *Ask; GUiVersion[Slot]++; }
	if (!Ask || !Shared || !Shared->World) { UiNow[Slot].Reset(); return; }
	Settle();
	if (!Shared->World->Money()) { UiNow[Slot].Reset(); return; }
	UiNow[Slot] = MakeSheet(*Evening, *Shared->World, *Ask);
	UiNowVersion[Slot] = GUiVersion[Slot]; UiNowTick[Slot] = Shared->World->tick;
}
TSharedPtr<const rvui::Sheet, ESPMode::ThreadSafe> ARvWorld::UiSheet(bool& bFresh, int32 Slot) const
{
	bFresh = false;
	if (Slot < 0 || Slot >= RV_PANES) return nullptr;
	const uint32 Version = GUiVersion[Slot];
	if (Moment && Moment->Ui[Slot] && Moment->UiVersion[Slot] == Version && (!UiNow[Slot] || Moment->Tick > UiNowTick[Slot])) { bFresh = true; return Moment->Ui[Slot]; }
	bFresh = UiNow[Slot] && UiNowVersion[Slot] == Version;
	return UiNow[Slot] ? UiNow[Slot] : Moment ? Moment->Ui[Slot] : nullptr;
}
rvui::Hand ARvWorld::TakeHand(const rvui::Ask& Ask)
{
	rvui::Hand None; None.ask = Ask;
	if (!Shared || !Shared->World) return None;
	Settle();
	return rvui::Take(*Shared->World, Ask);
}
bool ARvWorld::WithWorld(TFunctionRef<void(const rv::World&)> Work)
{
	if (!Shared || !Shared->World) return false;
	Settle();
	Work(*Shared->World);
	return true;
}
rvui::Reply ARvWorld::UseHand(const rvui::Hand& Hand, const rvui::Mouse& Mouse)
{
	rvui::Reply None; None.hand = Hand;
	if (!Shared || !Shared->World) return None;
	Settle();
	return rvui::Use(*Shared->World, Hand, Mouse);
}
std::optional<rvui::Load> ARvWorld::LiftUi(const rvui::Ask& Ask, const rvui::Spot& Spot)
{
	if (!Shared || !Shared->World || !Shared->World->Money()) return {};
	Settle();
	return rvui::Lift(*Shared->World, Ask, Spot);
}
rvui::Landing ARvWorld::OverUi(const rvui::Load& Load, const rvui::Ask& On, const rvui::Spot& Spot)
{
	if (!Shared || !Shared->World || !Shared->World->Money()) return {};
	Settle();
	return rvui::Over(*Shared->World, Load, On, Spot);
}

static std::atomic<float> GViewX{0}, GViewY{0}; ///< Where the camera is, for the thread of the rules.

/** Everything on the roads, and the level crossings. */
static void TakeRoads(const World& W, const FRvMoment* Before, FRvMoment& M)
{
	const Traffic* Road = W.Roads();
	if (!Road) return;
	M.Lanes = Road->Map();
	M.RoadWrecks = Road->wrecks;
	auto Hold = [Road](const Mover& Mv, std::span<const double> Behind, FRvRoadView& V) {
		for (double B : Behind) { Vec3 P; if (!Road->Point(Mv, B, P)) return false; V.Holds.Add(FVector(P.x, P.y, P.z)); }
		return true;
	};
	const std::vector<RoadModel>& Models = RoadModels();
	for (const auto& [Id, R] : Road->vehicles)
	{
		if (R.state == TrainState::InDepot || R.model >= Models.size() || RvDrawn(Good::Road, R.model) >= int32(art::Road::End)) continue;
		FRvRoadView V;
		/* At a depot the part that is inside goes straight on, so that nothing bends through the wall. */
		const Yard* In = nullptr;
		for (const Strip& S : R.way) if (S.type == Strip::Type::In || S.type == Strip::Type::Out)
			if (const auto F = M.Lanes->streets->yards.find(S.yard); F != M.Lanes->streets->yards.end()) { In = &F->second; M.DoorsWanted.Add(S.yard); break; }
		const std::span<const double> Behind = art::HoldsOf(art::Road(RvDrawn(Good::Road, R.model)));
		TArray<bool, TInlineAllocator<8>> Known;
		int32 Good = 0;
		for (double B : Behind) { Vec3 P; const bool bKnown = Road->Point(R, B, P); Known.Add(bKnown); Good += bKnown; V.Holds.Add(bKnown ? FVector(P.x, P.y, P.z) : FVector::ZeroVector); }
		if (!Good || (Good < Known.Num() && !In)) continue;
		for (int32 i = 0; i < Known.Num(); i++) if (!Known[i])
		{
			int32 Best = -1;
			for (int32 k = 0; k < Known.Num(); k++) if (Known[k] && (Best < 0 || FMath::Abs(Behind[k] - Behind[i]) < FMath::Abs(Behind[Best] - Behind[i]))) Best = k;
			V.Holds[i] = V.Holds[Best] + FVector(In->in.x, In->in.y, 0) * FMath::Abs(Behind[Best] - Behind[i]);
			V.Holds[i].Z = In->p.z;
		}
		V.Id = Id; V.Model = R.model; V.Company = R.company; V.Cargo = uint8(R.kind != NOTHING ? R.kind : Models[R.model].load);
		V.bTurned = R.flips & 1; V.bDoors = R.state == TrainState::AtStation; V.bBroken = R.state == TrainState::Broken;
		V.Speed = float(static_cast<const Mover&>(R).speed); V.Travelled = static_cast<const Mover&>(R).travelled;
		if (!R.holds.empty() && R.holds[0].room > 0) V.Fill = float(R.holds[0].load.Amount()) / R.holds[0].room;
		M.Wheels.Add(MoveTemp(V));
	}
	const FVector2D View(GViewX, GViewY);
	for (const auto& [Id, C] : Road->cars)
	{
		Vec3 P;
		if (!Road->Point(C, 0, P) || FVector2D::DistSquared(View, FVector2D(P.x, P.y)) > FMath::Square(1700.0)) continue;
		FRvRoadView V;
		if (!Hold(C, C.Cart() ? std::span<const double>(art::CART_HOLDS) : std::span<const double>(art::CAR_HOLDS), V)) continue;
		V.Id = Id; V.bCar = true; V.bCart = C.Cart(); V.Look = C.look; V.Speed = float(C.speed); V.Travelled = C.travelled;
		M.Wheels.Add(MoveTemp(V));
	}

	if (Before && Before->Lanes == M.Lanes && Before->Gates) M.Gates = Before->Gates;
	else
	{
		auto Gates = MakeShared<TArray<FRvGate>, ESPMode::ThreadSafe>();
		const Network& Net = *M.Lanes->net;
		for (uint32 Id = 1; Id < Net.edges.size(); Id++)
		{
			const Street* S = M.Lanes->Of(Id);
			if (!S || S->gates.empty()) continue;
			const Edge& E = *Net.GetEdge(Id);
			for (size_t g = 0; g < S->gates.size(); g++)
			{
				const Gate& G = S->gates[g];
				std::vector<double> At;
				for (double D : E.crossings) if (D >= G.from - 0.01 && D <= G.to + 0.01) At.push_back(D);
				if (At.empty() || G.rails.empty()) continue;
				const Edge* Track = Net.GetEdge(G.rails[0].edge);
				if (!Track) continue;
				FRvGate Out;
				Out.Edge = Id; Out.Index = uint32(g);
				Out.Way = uint8(RvWayOf(*Track));
				Out.Middle = (At.front() + At.back()) / 2;
				const Vec2 Along = E.path.Direction(Out.Middle), Rail = Track->path.Direction(G.rails[0].s);
				double Angle = FMath::Atan2(Along.x * Rail.y - Along.y * Rail.x, Along.x * Rail.x + Along.y * Rail.y);
				if (Angle < 0) Angle += UE_DOUBLE_PI;
				Out.Angle = FMath::Clamp(Angle, 0.3, UE_DOUBLE_PI - 0.3);
				for (double D : At) Out.Tracks.push_back((D - Out.Middle) * FMath::Sin(Out.Angle));
				const Vec2 P = E.path.At(Out.Middle);
				Out.Place = FVector(P.x, P.y, E.Z(Out.Middle));
				Gates->Add(MoveTemp(Out));
			}
		}
		M.Gates = Gates;
	}
	if (Before && Before->Lanes == M.Lanes && Before->Arms) M.Arms = Before->Arms;
	else
	{
		auto Arms = MakeShared<TArray<FRvLampArm>, ESPMode::ThreadSafe>();
		const Network& Net = *M.Lanes->net;
		for (uint32 i = 1; i < Net.edges.size(); i++)
		{
			const Edge* E = Net.GetEdge(i);
			const Street* S = M.Lanes->Of(i);
			if (!E || !S || E->kind != Kind::Road) continue;
			for (const bool bForward : {false, true})
			{
				const Way Towards{i, bForward};
				if (!S->lanes[bForward]) continue;
				const Crossing* C = M.Lanes->At(M.Lanes->EndOf(Towards));
				if (!C || C->open || C->ring || C->arms < 3) continue;
				const double End = M.Lanes->End(Towards), At = M.Lanes->OnEdge(Towards, End);
				const Vec2 D = M.Lanes->Direction(Towards, End), P = E->path.At(At) + D.Left() * (M.Lanes->Kerb() * SpecOf(E->road).half);
				FRvLampArm& A = Arms->AddDefaulted_GetRef();
				A.Node = C->node; A.Edge = i; A.bForward = bForward; A.bWide = S->lanes[bForward] > 1; A.Kerb = SpecOf(E->road).kerb;
				A.Place = FVector(P.x, P.y, E->Z(At));
				A.Back = FVector(-D.x, -D.y, 0);
			}
		}
		M.Arms = Arms;
	}
	M.Lamps.Init(0, M.Arms->Num());
	for (int32 i = 0; i < M.Arms->Num(); i++)
	{
		const FRvLampArm& A = (*M.Arms)[i];
		if (FVector2D::DistSquared(FVector2D(A.Place), View) < FMath::Square(900.0)) M.Lamps[i] = uint8(Road->LampOf(A.Node, Way{A.Edge, A.bForward}));
	}
	M.Shut.Init(false, M.Gates->Num());
	for (int32 i = 0; i < M.Gates->Num(); i++) M.Shut[i] = Road->GateClosed((*M.Gates)[i].Edge, (*M.Gates)[i].Index);
}

/** @param bNew The player has just changed something, so all texts are made again. */
static TSharedPtr<const FRvMoment, ESPMode::ThreadSafe> Take(URvEvening& Evening, World& W, const FRvMoment* Before, bool bNew = true)
{
	auto M = MakeShared<FRvMoment, ESPMode::ThreadSafe>();
	/* One call can make more than one step, when others play too. */
	auto Every = [&](uint64 Steps) { return !Before || W.tick / Steps != Before->Tick / Steps; };
	M->Net = W.Net();
	M->Houses = W.Houses();
	M->Trains = W.trains;
	M->Tick = W.tick;
	M->Map = W.Map();
	M->Lands = W.Bought();
	const Economy* E = W.Money();
	if (!E) return M;
	M->Homes = W.Homes();
	M->Trees = W.Trees();
	M->Around = W.Around();
	M->Layout = M->Around->layout;
	M->Sites = E->Sites();
	const Railway& Rail = *W.Rail();
	M->Rails = Rail.Plan();
	M->Tracks = Rail.Map();
	M->Longest = Rail.LongestOf(RvMe());
	M->Wrecks = Rail.wrecks;
	TakeRoads(W, Before, *M);
	if (const Planes* Air = W.Air())
	{
		for (const auto& [Id, S] : Air->planes)
		{
			if (!Air->Out(S) || S.model >= PlaneModels().size()) continue;
			FRvPlaneView& V = M->Planes.AddDefaulted_GetRef();
			V.Id = Id; V.Field = S.field; V.Model = S.model; V.Company = S.company; V.Phase = uint8(S.phase); V.Place = S.place;
			V.Speed = float(S.speed); V.Bank = float(Air->BankOf(S)); V.Pitch = float(Air->PitchOf(S)); V.Served = float(Air->Served(S, int64(W.tick)));
			V.Z = S.z; V.P = FVector2D(S.p.x, S.p.y); V.Dir = FVector2D(S.dir.x, S.dir.y);
		}
		for (const AirWreck& K : Air->wrecks) M->AirWrecks.Add({K.model, FVector(K.p.x, K.p.y, K.p.z), FVector2D(K.dir.x, K.dir.y)});
	}
	if (const Ships* Fleet = W.Fleet())
	{
		M->Harbours = Fleet->Harbour();
		M->Chart = Fleet->Water();
		for (const auto& [Id, S] : Fleet->ships)
		{
			if (!Fleet->Afloat(S)) continue;
			FRvShipView& V = M->Ships.AddDefaulted_GetRef();
			V.Id = Id; V.Model = S.model; V.Company = S.company; V.Cargo = uint8(S.kind != NOTHING ? S.kind : S.Model().load);
			V.bMoored = S.phase == Ship::Phase::Moored; V.bBroken = S.state == TrainState::Broken;
			V.Fill = Stations::FullOf(S.holds) / 100.f; V.Speed = float(S.speed); V.Travelled = S.travelled;
			V.P = FVector2D(S.p.x, S.p.y); V.Dir = FVector2D(S.dir.x, S.dir.y);
			const double Ground = W.land.Height(S.p.x, S.p.y), Water = W.land.Water(S.p.x, S.p.y, Ground);
			V.Z = Water == Terrain::NO_WATER ? Ground : Water;
			/* In a canal it lies on the water of the canal, and between the gates of a lock on the water of the chamber. */
			if (const Hit H = M->Net->Nearest(S.p, 14, Kind::Canal); H.edge)
			{
				const Edge& E = *M->Net->GetEdge(H.edge);
				V.Z = E.Z(H.s);
				for (const Lock& L : E.locks) if (FMath::Abs(H.s - L.s) < art::LOCK_GATE_AT) V.Z = W.Sluices().Water(L);
			}
		}
		for (const LeafSite& S : W.Openings().Sites()) M->Leaves.Add({S.id, S.edge, float(W.Openings().Up(S.id)), W.Openings().Shut(S.id), FVector(S.p.x, S.p.y, S.p.z)});
		for (const auto& [Id, C] : W.Sluices().chambers) M->Sluices.Add({Id, float(C.lower_gate) / Locks::GATE_TICKS, float(C.upper_gate) / Locks::GATE_TICKS, C.water});
		/* For a picture without ships: every lock with its lower gate open and the water halfway. */
		static const bool bDemo = FParse::Param(FCommandLine::Get(), TEXT("RvLockDemo"));
		if (bDemo) for (const EdgePtr& E : M->Net->edges) if (E && E->kind == Kind::Canal) for (const Lock& L : E->locks) M->Sluices.Add({L.id, 1, 0, (L.a + L.b) / 2});
	}
	M->Fleet.Reserve(int32(Rail.trains.size()));
	for (const auto& [Id, T] : Rail.trains)
	{
		FRvTrainView& V = M->Fleet.AddDefaulted_GetRef();
		V.Id = Id; V.Depot = T.depot; V.Company = T.company; V.State = T.state; V.bStopped = T.stopped; V.bFlipped = T.flipped; V.Speed = T.speed; V.Travelled = T.travelled;
		const Vec3 Head = Rail.HeadOf(T);
		V.Head = FVector(Head.x, Head.y, Head.z);
		if (T.state == TrainState::InDepot) continue;
		V.Cars.SetNum(int32(T.cars.size()));
		for (int32 c = 0; c < V.Cars.Num(); c++)
		{
			FRvCarView& C = V.Cars[c];
			Vec3 F, B;
			C.Model = T.cars[c].model;
			C.bShown = Rail.Pose(T, c, 0, F, B);
			C.bTurned = Rail.Turned(T, c);
			C.Front = FVector(F.x, F.y, F.z);
			C.Back = FVector(B.x, B.y, B.z);
		}
		for (size_t h = 0; h < T.holds.size() && h < T.hold_car.size(); h++) if (V.Cars.IsValidIndex(T.hold_car[h]))
		{
			V.Cars[T.hold_car[h]].Cargo = uint8(T.holds[h].kind);
			V.Cars[T.hold_car[h]].Fill = T.holds[h].room > 0 ? float(T.holds[h].load.Amount()) / T.holds[h].room : 0;
		}
	}
	for (const auto& [Id, T] : Rail.trains)
	{
		if (T.cars.empty() || T.way.empty()) continue;
		const rv::Rail Needs = LikeOf(TrainModels()[FMath::Min<size_t>(T.cars[0].model, TrainModels().size() - 1)].needs);
		if (Needs != rv::Rail::Monorail && Needs != rv::Rail::Maglev) continue;
		for (const Part& P : T.way) if (!M->Held.Contains(P.edge)) M->Held.Add(P.edge, Id);
	}
	if (bNew || !Before || !Before->Green || Every(4))
	{
		auto Green = std::make_shared<std::map<uint32_t, bool>>();
		for (const auto& [Id, S] : M->Rails->signals) (*Green)[Id] = Rail.LightOf(S).green;
		M->Green = Green;
	}
	else M->Green = Before->Green;
	M->Infos = bNew || !Before || !Before->Infos || Every(10) ? TakeInfos(W, bNew || !Before ? nullptr : Before->Infos.Get()) : Before->Infos;
	const bool bSlow = !Before || !Before->Life || Every(40);
	if (bSlow)
	{
		auto Life = std::make_shared<std::map<uint32_t, int>>();
		for (const auto& [Id, I] : E->industries) (*Life)[Id] = E->LifeOf(I);
		M->Life = Life;
		M->Opened = RvOpened(*E);
		auto Trade = std::make_shared<std::map<uint32_t, double>>();
		static const bool bFull = RvHas(TEXT("FullShops"));
		if (const Towns* T = W.Cities(); bFull && T && T->rules.shops) for (const auto& [Id, D] : T->list) (*Trade)[Id] = art::TradeOf(T->Trade(D) / 1000.0);
		M->Trade = Trade;
		M->Towns = std::make_shared<const std::vector<TownSpot>>(W.Here().towns);
		M->Books = TakeBooks(W);
	}
	else { M->Books = Before->Books; M->Life = Before->Life; M->Opened = Before->Opened; M->Trade = Before->Trade; M->Towns = Before->Towns; }
	for (int32 Slot = 0; Slot < RV_PANES; Slot++) if (GUiOpen[Slot])
	{
		const uint32 Version = GUiVersion[Slot];
		if (!Before || !Before->Ui[Slot] || Before->UiVersion[Slot] != Version || Every(10))
		{
			rvui::Ask Asked;
			{ FScopeLock Lock(&GUiLock); Asked = GUiAsk[Slot]; }
			M->Ui[Slot] = MakeSheet(Evening, W, Asked);
		}
		else M->Ui[Slot] = Before->Ui[Slot];
		M->UiVersion[Slot] = Version;
	}
	/* Twice in a second, and for disasters each step. */
	M->More = bNew || !Before || !Before->More || W.tick % 10 == 0 || !W.Trouble().now.empty() ? TakeMore(W, Before ? Before->More.Get() : nullptr) : Before->More;
	M->Day = E->clock.day; M->BookShift = RvBookShift(*E);
	M->Date = E->Today();
	M->bUnlimited = E->settings[Setting::Unlimited] != 0;
	const auto C = E->companies.find(RvMe()); // Nothing for somebody who only watches.
	if (C != E->companies.end()) { M->Cash = C->second.cash; M->Loan = C->second.loan; M->Company = C->second.name; }
	M->Purse = rvui::PurseOf(W, RvMe());
	for (auto N = E->news.rbegin(); N != E->news.rend(); ++N) if (N->weight > 0 && (N->company == 0 || N->company == RvMe())) { M->News = *N; break; }
	return M;
}

void ARvWorld::MakeWorld()
{
	/* The GameLoop has the world already when this level was opened for it. Only at the start of the program it may still be on its way: it began to load before the level did. */
	Evening = URvEvening::Of(this);
	checkf(Evening, TEXT("GameInstanceClass in DefaultEngine.ini must be /Script/Riverfold.RvEvening"));
	rvui::GameLoop& Game = Evening->Loop();
	const double Start = FPlatformTime::Seconds();
	while (!Game.Now()) { Game.Update(0); FPlatformProcess::Sleep(0.002f); }
	WaitedForWorld = FPlatformTime::Seconds() - Start;
	RvSlowSay(TEXT("start: world made or loaded, ") + URvEvening::Shared());
	Shared->World = Game.Seen();
	RvForgetLines();
	Evening->Leaving = [Shared = Shared] { Shared->LetGo(); };
	Evening->Turning = [Shared = Shared, &Game] { if (!Shared->bStop) Shared->World = Game.Seen(); };
	Evening->TakeTiles(); Evening->TakeDone(); Evening->TakeTurned();
	for (int32 Slot = 0; Slot < RV_PANES; Slot++) GUiOpen[Slot] = false; // The windows of the last world.
	if (static bool bFirst = true; bFirst) { bFirst = false; if (FParse::Param(FCommandLine::Get(), TEXT("RvMenu"))) Game.ToMenu(); }
	Evening->Look();
	UE_LOG(LogTemp, Display, TEXT("Riverfold: world number %u, from the saved game \"%s\", waited %.0f ms for it"), Game.Number(), UTF8_TO_TCHAR(Game.From().c_str()), (FPlatformTime::Seconds() - Start) * 1000);
	World& W = *Shared->World;
	W.changed.clear();
	HomePlace = W.town;
	if (const auto Map = W.Map())
	{
		if (!Map->Towns().empty()) HomePlace = Map->Towns()[0].p;
		if (!Map->Choices().town_wishes.empty()) HomePlace = {double(Map->Choices().town_wishes[0].x), double(Map->Choices().town_wishes[0].y)};
		/* Every tree of the map has a model of its own. */
		for (int32& Slot : PlantSlot) Slot = -1;
		for (int32& Slot : BareSlot) Slot = -1;
		if (BareMeshes.IsEmpty()) for (int32 i = 0; i < art::piece::COUNT; i++) if (art::SeasonalOf(i) > 0)
		{
			const FString Name = TEXT("SM_") + FString(UTF8_TO_TCHAR(art::PieceAt(i).name.c_str())) + TEXT("_Winter");
			if (UStaticMesh* Bare = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Generated/Art/%s.%s"), *Name, *Name))) BareMeshes.Add(i, Bare);
		}
		PlantMeshes.Empty(); LowPlants.Empty();
		for (int32 Kind = 0; Kind < int32(TreeKind::COUNT); Kind++) for (int32 State = 0; State < 4; State++) for (uint32 Pick = 0; Pick < 8; Pick++)
		{
			const int32 Piece = art::TreePiece(art::Wild(Kind), State & 1, State & 2, Pick);
			if (PlantSlot[Piece] >= 0) continue;
			PlantSlot[Piece] = PlantMeshes.Add(PieceMeshes[Piece]);
			const bool bLow = Piece == art::piece::HAZEL || Piece == art::piece::HAZEL_SNOW || Piece == art::piece::GORSE;
			LowPlants.Add(bLow);
			if (const TObjectPtr<UStaticMesh>* Bare = BareMeshes.Find(Piece)) { BareSlot[Piece] = PlantMeshes.Add(*Bare); LowPlants.Add(bLow); }
		}
	}
	SparePlants.SetNum(PlantMeshes.Num());
	Moment = Take(*Evening, W, nullptr);
	Shared->ReadNews();
}

void ARvWorld::EndPlay(const EEndPlayReason::Type Reason)
{
	RvEndMark("a level ends");
	if (Stepping.IsValid()) Stepping.Wait();
	Stepping = {};
	EndOwn();
	/* The world belongs to the GameLoop, which goes on without this level: so wait for all who still look at it. */
	if (Shared) Shared->LetGo();
	if (Evening) Evening->Leaving = Evening->Turning = nullptr;
	Nodes.Empty();
	RvEndMark("nobody looks at its world any more");
	Super::EndPlay(Reason);
}

/* The look of the pictures that were chosen ("Warm miniature"): shadows that keep their colours, red that stays red, and walls that are not burnt out. Fitted to them with the sums of Unreal's own tones: Docs/look.md.
 * The nights stay as they were. -RvOldLook: as in version 33. */
static bool NewLook() { static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("RvOldLook")); return !bOld; }
static void SetTones(FPostProcessSettings& S, float Night)
{
	if (!NewLook()) return;
	S.bOverride_FilmSlope = S.bOverride_FilmToe = S.bOverride_FilmShoulder = S.bOverride_ExpandGamut = true;
	S.FilmSlope = FMath::Lerp(0.74f, 0.88f, Night);
	S.FilmToe = 0.55f;
	S.FilmShoulder = FMath::Lerp(0.18f, 0.26f, Night);
	S.ExpandGamut = Night; // It turns bright red into orange.
}
/* Version 37 held beside the chosen pictures: sunlit roofs and paving were washed out. A little less light and a little more colour by day. -RvNoDeeperDay: as in 37. */
static bool Deeper() { static const bool bOn = NewLook() && RvHas(TEXT("DeeperDay")); return bOn; }
static float DayWarmth() { return NewLook() ? 6400 : 6700; }
static float DayBias() { return Deeper() ? 0.25f : NewLook() ? 0.5f : 0.3f; }
/* The pictures of version 42: with a high sun pavements read 216 of 255 and lost their pattern, and at nine in the morning 150. So the eye closes a bit at noon, in stops, and the sky gives the shade back what it loses. -RvNoon=0: as in 42. */
static float NoonLess() { static const float Stops = [] { float S = 0.33f; FParse::Value(FCommandLine::Get(), TEXT("RvNoon="), S); return Deeper() ? S : 0.f; }(); return Stops; }
static float SkyShare(float Night) { return NewLook() ? FMath::Lerp(1.6f, 1.1f, Night) : 1.1f; }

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
	SunLight = Sun;
	auto* Air = Add(NewObject<USkyAtmosphereComponent>(this));
	Air->AerialPespectiveViewDistanceScale = 0.35f;
	Air->RegisterComponent();
	auto* Sky = Add(NewObject<USkyLightComponent>(this));
	Sky->SetMobility(EComponentMobility::Movable);
	Sky->bRealTimeCapture = true;
	Sky->SetIntensity(SkyShare(0));
	Sky->RegisterComponent();
	SkyLight = Sky;
	auto* Fog = Add(NewObject<UExponentialHeightFogComponent>(this));
	Fog->SetFogDensity(0.0009f);
	Fog->SetFogHeightFalloff(0.06f);
	Fog->SetRelativeLocation(FVector(0, 0, 3000));
	Fog->RegisterComponent();
	Mist = Fog;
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
	S.bOverride_AutoExposureBias = true; S.AutoExposureBias = DayBias();
	S.bOverride_BloomIntensity = true; S.BloomIntensity = 0.25f;
	S.bOverride_VignetteIntensity = true; S.VignetteIntensity = 0.15f;
	S.bOverride_ColorSaturation = true; S.ColorSaturation = FVector4(1.08, 1.08, 1.08, 1);
	S.bOverride_MotionBlurAmount = true; S.MotionBlurAmount = 0;
	S.bOverride_WhiteTemp = true; S.WhiteTemp = DayWarmth();
	SetTones(S, 0);
	Post->RegisterComponent();
	Grade = Post;
}

/** Sun, moon and weather follow the rules. In tests the sun stands still, so that pictures and speeds can be compared; -RvSky lets it go, -RvHour=H holds an hour, also in a test, and -RvFine keeps the weather fine. */
/** For a test: when the next snowfall lies at this place, in seconds from now. False when none comes within an hour of play. */
bool ARvWorld::NextSnowfall(const Vec2& At, double& From, double& Until) const
{
	if (!Moment || !Moment->Map) return false;
	const Season Time = SeasonOf(Moment->Date.day_of_year, Moment->Map->Choices().climate);
	const double High = Moment->Map->Height(At.x, At.y), Start = double(Moment->Tick) * World::STEP;
	From = Until = -1;
	for (double t = 0; t < 3600; t += 2)
	{
		const bool bWhite = FreshSnow(*Moment->Map, At, Start + t, Time).At(High) > 0.5;
		if (bWhite && From < 0 && t > 0) From = t;
		if (!bWhite && From >= 0) { Until = t; return true; }
		if (bWhite && t == 0) t += 400; // In the middle of one: look for the next.
	}
	double Low = 1e9, When = 0;
	for (double t = 0; t < 3600; t += 2) if (const double Is = FreshSnow(*Moment->Map, At, Start + t, Time).from; Is < Low) { Low = Is; When = t; }
	UE_LOG(LogTemp, Display, TEXT("Riverfold snowfall: none at %.0f, %.0f (height %.0f m) within an hour; the lowest edge is %.0f m after %.0f s, winter %.2f, day %d"), At.x, At.y, High, Low, When, Time.winter, Moment->Date.day_of_year);
	return false;
}

double ARvWorld::SunStepFor(const FVector& Way) const
{
	static const double Fixed = [] { float D = -1; FParse::Value(FCommandLine::Get(), TEXT("RvSunStep="), D); return D < 0 ? -1.0 : FMath::DegreesToRadians(FMath::Min(double(D), 5.0)); }();
	if (Fixed >= 0) return Fixed;
	/* The nearest things are about one and a half times as far away as the camera is high. A pixel there is so many metres: 3440 beside each other, over 60 degrees. */
	const double High = ViewPoint.Z - Surface(ViewPoint.X, ViewPoint.Y), Pixel = FMath::Max(High * 1.5, 8.0) * 0.000336;
	/* The shadow of the top of a tree of 10 m goes farthest when the sun is low: by 10 m / sin2 of its height for each radian. */
	const double Sin = FMath::Max(Way.Z, 0.05);
	/* Never smaller than what passes in a twentieth of a second (half a circle takes 17 minutes): when the sun is so low, shadows run, and twenty steps a second look smooth. */
	return FMath::Clamp(0.8 * Pixel * Sin * Sin / 10, FMath::DegreesToRadians(0.009), FMath::DegreesToRadians(0.1));
}

/** How thick the mist is, and its colour. It takes its light from the high blue air, so by day it was a dark blue band along the horizon. Now it is as pale as the sky just above it:
 * the difference between both in pictures of version 40, before the tones of the film. In the light of the moon the difference is the same (pictures of 42 at midnight), but not in the red light of a low sun. -RvDarkMist: as until then. */
static void SetMist(UExponentialHeightFogComponent& Mist, const Weather& Sky, float Dusk)
{
	Mist.SetFogDensity(0.0009f * float(1 + 7 * Sky.mist + 2.5 * FMath::Max(Sky.rain, Sky.snow) + Sky.dust * 3));
	static const bool bDark = FParse::Param(FCommandLine::Get(), TEXT("RvDarkMist"));
	if (!bDark) Mist.SetSkyAtmosphereAmbientContributionColorScale(FMath::Lerp(FLinearColor(4.6f, 3.7f, 2.25f), FLinearColor::White, Dusk));
}

void ARvWorld::UpdateSky(float Delta)
{
	static const bool bFixed = (FParse::Param(FCommandLine::Get(), TEXT("RvShots")) || FCString::Strifind(FCommandLine::Get(), TEXT("RvTest=")) != nullptr) && !FParse::Param(FCommandLine::Get(), TEXT("RvSky")) && !FCString::Strifind(FCommandLine::Get(), TEXT("RvHour="));
	if (SkyValues) UKismetMaterialLibrary::SetScalarParameterValue(this, SkyValues, TEXT("AllLand"), bAllLand ? 1.f : 0.f); // Also in a test, where the sky stands still.
	static const bool bWear = RvHas(TEXT("StreetWear"));
	if (SkyValues) UKismetMaterialLibrary::SetScalarParameterValue(this, SkyValues, TEXT("PlainStreets"), bWear && !bPlainStreets ? 0.f : 1.f);
	static const bool bMeadows = RvHas(TEXT("Meadows"));
	if (SkyValues) UKismetMaterialLibrary::SetScalarParameterValue(this, SkyValues, TEXT("PlainMeadows"), bMeadows && !bPlainMeadows ? 0.f : 1.f);
	if (SkyValues) UKismetMaterialLibrary::SetScalarParameterValue(this, SkyValues, TEXT("Grit"), Showing.bCalm || Showing.Detail < 0.8 ? 0.f : 1.f); // The rough stone and plaster of towns, from close by.
	if (SkyValues) UKismetMaterialLibrary::SetScalarParameterValue(this, SkyValues, TEXT("Reach"), float(Showing.Detail)); // How far hedges stand: RvNear.cpp.
	if (SkyValues && Moment) UKismetMaterialLibrary::SetScalarParameterValue(this, SkyValues, TEXT("World"), Moment->Map ? float(Moment->Map->Choices().climate) : 0.f); // Here, not with the weather: pictures of -RvShots have a fixed sky, and showed the ground of the mild world in every world until 45.
	/* A test that asks for an hour gets its light. The sky does not fall asleep again in this game: after that it holds an hour with about the same sun, in fine weather. */
	if (bFixed && Pose && Pose->hour >= 0) bAwake = true;
	if (bFixed && !bAwake && Mist) SetMist(*Mist, Pose ? rvui::WeatherFor(*Pose, {}) : Weather{}, 0); // Pictures of a test have the mist of the game as well.
	if ((bFixed && !bAwake) || !Moment || !SunLight || !Grade) return;
	static const SkyChoices Usual = [] {
		SkyChoices C;
		float Hour = 0;
		if (FParse::Value(FCommandLine::Get(), TEXT("RvHour="), Hour)) C.hold = Hour;
		C.always_fine = FParse::Param(FCommandLine::Get(), TEXT("RvFine"));
		return C;
	}();
	SkyChoices Choices = Usual;
	if (bFixed) { Choices.hold = 10; Choices.always_fine = true; }
	if (Pose && Pose->hour >= 0) Choices.hold = Pose->hour;
	const double Seconds = (double(Moment->Tick) + FMath::Clamp(SimTime / World::STEP, 0.0, 1.0)) * World::STEP + SkyShift;
	Light = DaylightAt(Seconds, Choices);
	SkyIs = Choices;
	if (Moment->Map)
	{
		/* The weather of the place that the camera looks at, not of where it hangs: or zooming out, which moves the camera far back, changes the snow and the rain. */
		const double Ground = Land().Height(ViewPoint.X, ViewPoint.Y);
		const double Along = ViewWay.Z < -0.05 ? FMath::Clamp((ViewPoint.Z - Ground) / -ViewWay.Z, 0.0, 30000.0) : 0;
		const Vec2 Look{FMath::Clamp(ViewPoint.X + ViewWay.X * Along, -double(REGION_HALF), double(REGION_HALF)), FMath::Clamp(ViewPoint.Y + ViewWay.Y * Along, -double(REGION_HALF), double(REGION_HALF))};
		const Season Time = SeasonOf(Moment->Date.day_of_year, Moment->Map->Choices().climate, Choices);
		Sky = WeatherAt(*Moment->Map, Look, Seconds, Time, Choices);
		/* Snow and wet ground are one number for the whole picture. The middle of nine places, and slowly, so that it does not flicker when the camera moves. */
		double White = Sky.white, Wet = Sky.wet;
		for (int32 k = 0; k < 8; k++)
		{
			const Weather Near = WeatherAt(*Moment->Map, Look + Vec2{FMath::Cos(k * 0.785), FMath::Sin(k * 0.785)} * 400, Seconds, Time, Choices);
			White += Near.white; Wet += Near.wet;
		}
		const double Step = SkyWhite < 0 ? 1 : 1 - FMath::Exp(-Delta / 1.5);
		SkyWhite = FMath::Max(SkyWhite, 0.0) + (White / 9 - FMath::Max(SkyWhite, 0.0)) * Step;
		SkyWet = FMath::Max(SkyWet, 0.0) + (Wet / 9 - FMath::Max(SkyWet, 0.0)) * Step;
		Sky.white = SkyWhite; Sky.wet = SkyWet;

		/* Snow and wet ground of every place, for the surfaces. Worked out beside the frames, every few seconds: it changes slowly. */
		WeatherAge += Delta;
		if (WeatherMap && WeatherTask.IsValid() && WeatherTask.IsCompleted())
		{
			const TSharedPtr<TArray<FColor>> Made = WeatherTask.GetResult();
			WeatherTask = {};
			if (Made && Made->Num() == 128 * 128)
			{
				uint8* Data = static_cast<uint8*>(FMemory::Malloc(128 * 128 * 4));
				FMemory::Memcpy(Data, Made->GetData(), 128 * 128 * 4);
				FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, 128, 128);
				WeatherMap->UpdateTextureRegions(0, 1, Region, 128 * 4, 4, Data, [](uint8* Old, const FUpdateTextureRegion2D* Regions) { FMemory::Free(Old); delete Regions; });
			}
		}
		const bool bFirstWeather = WeatherAge > 1e8; // Right after loading the picture is made at once, so that a winter world does not begin green.
		if (WeatherMap && !WeatherTask.IsValid() && WeatherAge > 1)
		{
			WeatherAge = 0;
			if (static bool bTold = false; !bTold && FParse::Param(FCommandLine::Get(), TEXT("RvSnowCheck")))
			{
				bTold = true;
				const double High = Moment->Map->Height(Look.x, Look.y);
				UE_LOG(LogTemp, Display, TEXT("Riverfold snow: at %.0f, %.0f height %.0f m, day %d, winter %.2f, SnowOn %.2f, SnowFrom %.0f m, range %.0f m, white %.2f"), Look.x, Look.y, High, Moment->Date.day_of_year, Time.winter, SnowOn(*Moment->Map, {Look.x, Look.y, High}, Time, Choices), SnowFrom(*Moment->Map, Look, Time, Choices), Moment->Map->SnowRange(), Sky.white);
			}
			float ForcedWhite = -1, ForcedRain = -1;
			FParse::Value(FCommandLine::Get(), TEXT("RvWhite="), ForcedWhite);
			FParse::Value(FCommandLine::Get(), TEXT("RvRain="), ForcedRain);
			if (FCString::Strifind(FCommandLine::Get(), TEXT("RvSnow=")) != nullptr) ForcedWhite = 1; // Snow that falls everywhere lies everywhere.
			if (Pose && Pose->sky == rvui::Photo::Sky::Snow) ForcedWhite = 1;
			else if (Pose && (Pose->sky == rvui::Photo::Sky::Rain || Pose->sky == rvui::Photo::Sky::Storm)) ForcedRain = 1; // Wet everywhere. It takes the snow away, as in a test.
			WeatherTask = UE::Tasks::Launch(TEXT("RvWeatherMap"), [Map = Moment->Map, Seconds, Time, Chosen = Choices, ForcedWhite, ForcedRain]() -> TSharedPtr<TArray<FColor>> {
				auto Out = MakeShared<TArray<FColor>>();
				Out->SetNumUninitialized(128 * 128);
				/* Snow depends on the height of each point itself, so the picture holds the height where half of the ground is white (blue, 5 m a step from 200 m below the sea) and how soft that edge is (alpha, metres).
				 * Old snow and the fresh snow of a snowfall each have such an edge: the lower one counts. Red is only for a test that makes everything white. Wet ground changes slowly over the land: every fourth place is asked. */
				const double Start = FPlatformTime::Seconds();
				const double Range = FMath::Max(Map->SnowRange(), 1.0);
				TArray<uint8> WetAt;
				WetAt.SetNumUninitialized(32 * 32);
				for (int32 y = 0; y < 32; y++) for (int32 x = 0; x < 32; x++) WetAt[y * 32 + x] = uint8(FMath::Clamp(WeatherAt(*Map, {(x + 0.5) / 32 * 32000 - 16000, (y + 0.5) / 32 * 32000 - 16000}, Seconds, Time, Chosen).wet, 0.0, 1.0) * 255);
				for (int32 y = 0; y < 128; y++) for (int32 x = 0; x < 128; x++)
				{
					const Vec2 At{(x + 0.5) / 128 * 32000 - 16000, (y + 0.5) / 128 * 32000 - 16000};
					const double From = SnowFrom(*Map, At, Time, Chosen);
					const SnowEdge Fresh = FreshSnow(*Map, At, Seconds, Time, Chosen);
					double Middle = From + Range / 2, Soft = Range / 2;
					if (Fresh.from < Middle) { Middle = Fresh.from; Soft = FMath::Max(Fresh.soft, 1.0); }
					const bool bNone = ForcedWhite < 0 && Middle > 1060;
					const uint8 Line = ForcedWhite >= 0 || bNone ? 255 : uint8(FMath::Clamp((Middle + 200) / 5, 0.0, 254.0));
					const uint8 Wet = ForcedRain >= 0 ? uint8(255 * (1 - FMath::Max(ForcedWhite, 0.f))) : WetAt[(y / 4) * 32 + x / 4];
					(*Out)[y * 128 + x] = FColor(uint8(FMath::Clamp(ForcedWhite, 0.f, 1.f) * 255), Wet, Line, uint8(FMath::Clamp(Soft, 1.0, 255.0)));
				}
				if (static bool bTimed = false; !bTimed) { bTimed = true; UE_LOG(LogTemp, Display, TEXT("Riverfold: the weather picture took %.0f ms"), (FPlatformTime::Seconds() - Start) * 1000); }
				return Out;
			});
			if (bFirstWeather) { WeatherTask.Wait(); WeatherAge = 2; }
		}
	}
	if (Pose) Sky = rvui::WeatherFor(*Pose, Sky);
	float Forced = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("RvWhite="), Forced)) Sky.white = Forced;
	if (FParse::Value(FCommandLine::Get(), TEXT("RvRain="), Forced)) { Sky.rain = Forced; Sky.clouds = FMath::Max(Sky.clouds, 0.6 + 0.4 * Forced); Sky.wet = 1; }
	if (FParse::Value(FCommandLine::Get(), TEXT("RvSnow="), Forced)) { Sky.snow = Forced; Sky.clouds = FMath::Max(Sky.clouds, 0.6 + 0.4 * Forced); Sky.white = 1; }
	if (FParse::Value(FCommandLine::Get(), TEXT("RvMist="), Forced)) Sky.mist = Forced;
	if (FParse::Value(FCommandLine::Get(), TEXT("RvClouds="), Forced)) Sky.clouds = Forced; // -RvSnow=1 alone means a sky that is all grey.

	/* One light: the sun by day and the moon by night. The moon never sets here, so that a night is never black. */
	const bool bMoon = Light.sun.z < -0.02;
	const Vec3 To = bMoon ? Light.moon : Light.sun;
	/* A sun that is very low makes everything deep red and the shadows endless. */
	FVector Dir(To.x, To.y, FMath::Max(To.z, bMoon ? 0.3 : 0.11));
	if (bMoon && To.z < 0.3 && FVector2D(Dir).IsNearlyZero()) Dir.X = 1;
	Dir.Normalize();
	/* Each turn of the light makes all shadows of the whole picture new (Epic: virtual shadow maps, moving lights): about 2 ms of the graphics card in version 33. With small steps only some frames pay for that. */
	if (FVector::Dist(Dir, SunShown) >= SunStepFor(Dir)) { SunShown = Dir; SunLight->SetWorldRotation((-Dir).Rotation()); }
	const float Dim = float(1 - Sky.Dark()), Glow = float(Light.glow);
	const float Lux = bMoon ? 900 * float(1 - FMath::SmoothStep(-0.14, -0.02, Light.sun.z)) : 75000 * float(FMath::SmoothStep(-0.02, 0.12, Light.sun.z));
	/* Under a grey sky there is little sun left, and the light comes from everywhere. */
	const float Grey = float(FMath::Pow(Sky.clouds, 1.5));
	SunLight->SetIntensity(FMath::Max(1.f, Lux * Dim * (1 - 0.5f * Grey)));
	/* Light that comes through thick clouds is white. Unreal's air takes some of the blue out of it, so there is a little more in it here: or snow under a grey sky looks brown. */
	const FLinearColor Fine = FMath::Lerp(FLinearColor(1, 0.93f, 0.82f), FLinearColor(1, 0.86f, 0.72f), Glow);
	SunLight->SetLightColor(bMoon ? FLinearColor(0.56f, 0.68f, 1) : NewLook() ? FMath::Lerp(Fine, FLinearColor(0.86f, 0.94f, 1), Grey * (1 - 0.6f * Glow)) : Fine);
	SunLight->CloudShadowStrength = bMoon ? 0.2f : 0.55f;

	/* The eye gets used to the dark, but not all the way: a night must look like one. With a tool in the hand it is as clear as by day. */
	const float Night = FMath::Max(float(1 - Light.day), 1 - float(FMath::SmoothStep(0.0, 0.4, Light.sun.z)));
	const float Noon = NoonLess() * float(FMath::SmoothStep(0.5, 0.75, Light.sun.z)) * (1 - Grey) * (1 - float(Sky.white)); // Snow keeps its light.
	if (SkyLight) SkyLight->SetIntensity(FMath::Lerp(SkyShare(Night) * FMath::Pow(2.f, Noon), 2.f, Grey));
	static float Clear = 0;
	Clear = FMath::FInterpTo(Clear, bBuilding ? 1.f : 0.f, Delta, 3);
	FPostProcessSettings& S = Grade->Settings;
	/* The clouds themselves take most of the light away, so the eye must be able to follow. Less by night: with 5 stops a few clouds made midnight over a dark sea look like day. */
	S.AutoExposureMinBrightness = FMath::Lerp(12.6f - 5 * Grey, 7.4f - 2 * Grey, Night);
	S.AutoExposureMaxBrightness = FMath::Lerp(14.2f, 9.4f, Night);
	S.AutoExposureBias = FMath::Lerp(DayBias(), FMath::Lerp(-1.0f, 0.2f, Clear), Night) - 0.55f * Grey * (1 - Clear) - Noon;
	S.WhiteTemp = FMath::Lerp(DayWarmth(), 7600.f, Night * (1 - Clear));
	if (NewLook())
	{
		/* The eye makes every picture as bright as grey stone. A land full of snow must stay white, most of all under a grey sky. */
		S.AutoExposureBias += float(Sky.white) * ((Deeper() ? 0.85f : 0.6f) + 1.3f * Grey) * (1 - Night); // As bright under a grey sky as under a fine one: about 210 of 255, so that its shapes can still be seen.
		S.WhiteTemp = FMath::Lerp(S.WhiteTemp, 6300.f, float(Sky.white) * (1 - Night));
	}
	if (Deeper()) { const float Full = FMath::Lerp(1.18f, 1.08f, Night); S.ColorSaturation = FVector4(Full, Full, Full, 1); }
	SetTones(S, Night);
	/* More and darker clouds with the weather. */
	if (Cloud)
	{
		static TWeakObjectPtr<UMaterialInstanceDynamic> Changed;
		/* Not only when there is none: those of the world before may not have gone yet. */
		if (UMaterialInterface* Is = Cloud->GetMaterial(); Is && Is != Changed.Get()) { Changed = UMaterialInstanceDynamic::Create(Is, this); Cloud->SetMaterial(Changed.Get()); }
		if (Changed.IsValid())
		{
			Changed->SetScalarParameterValue(TEXT("Cloud_GlobalCoverage"), FMath::Lerp(-0.42f, 0.22f, float(Sky.clouds)));
			Changed->SetScalarParameterValue(TEXT("StormClouds"), float(FMath::Clamp(FMath::Max(Sky.thunder, Sky.rain - 0.3), 0.0, 0.6)));
		}
	}
	if (Mist) SetMist(*Mist, Sky, Night * float(FMath::SmoothStep(-0.14, -0.02, Light.sun.z))); // Until the moon has all its light: see Lux.

	/* Wet streets, snow on the ground, lamps and windows. */
	if (SkyValues)
	{
		const double Dark = Darkness(Light, Sky);
		int32 On = 0;
		for (uint32 i = 0; i < 64; i++) On += LampOn(i * 2654435761u, Dark);
		/* Windows: ask the rules for some buildings near the camera, now and then. */
		if (FMath::Abs(Seconds - LitAsked) > 2)
		{
			LitAsked = Seconds;
			int32 Asked = 0, Lit = 0;
			if (Moment->Homes) for (const BuildingPtr& B : Moment->Homes->Near({ViewPoint.X - 700, ViewPoint.Y - 700}, {ViewPoint.X + 700, ViewPoint.Y + 700}))
			{
				if (!B || Asked >= 400) break;
				for (uint32 Pane = 0; Pane < 4; Pane++) { Asked++; Lit += WindowLit(*B, Pane, Light.hour, Dark); }
			}
			if (Asked == 0)
			{
				/* No town in sight: what a town would do at this hour. */
				const double Evening = Light.hour >= 16 ? FMath::Clamp((24.5 - Light.hour) / 3.0, 0.1, 0.7) : Light.hour < 5 ? 0.06 : 0.4;
				LitWindows = float(Dark * Evening);
			}
			else LitWindows = float(Lit) / Asked;
		}
		UpdateNight(On / 64.0);
		auto Put = [this](const TCHAR* Name, float Value) { UKismetMaterialLibrary::SetScalarParameterValue(this, SkyValues, Name, Value); };
		static const float LampGlow = [] { float V = 900; FParse::Value(FCommandLine::Get(), TEXT("RvLampGlow="), V); return V; }();
		static const float WindowGlow = [] { float V = 260; FParse::Value(FCommandLine::Get(), TEXT("RvWindowGlow="), V); return V; }();
		{
			/* Slowly, because time in the game can run fast. Grass under snow hardly moves. */
			const double Step = FMath::Min(FApp::GetDeltaTime(), 0.1), Force = FMath::Sqrt(Sky.wind.x * Sky.wind.x + Sky.wind.y * Sky.wind.y);
			const FVector2D Way = Force > 0.01 ? FVector2D(Sky.wind.x, Sky.wind.y) / Force : FVector2D::ZeroVector;
			GrassWind += (Way * FMath::Clamp(0.15 + Force / 12, 0.0, 1.0) * (1 - 0.8 * FMath::Clamp(Sky.white, 0.0, 1.0)) - GrassWind) * FMath::Min(1.0, Step / 1.5);
			GrassDrift += GrassWind * (9 * Step);
			Put(TEXT("WindX"), float(GrassWind.X)); Put(TEXT("WindY"), float(GrassWind.Y)); Put(TEXT("DriftX"), float(GrassDrift.X)); Put(TEXT("DriftY"), float(GrassDrift.Y));
		}
		Put(TEXT("Wet"), float(Sky.wet));
		Put(TEXT("White"), float(Sky.white));
		Put(TEXT("Lamps"), On / 64.f);
		Put(TEXT("LampGlow"), LampGlow);
		Put(TEXT("Windows"), LitWindows);
		Put(TEXT("WindowGlow"), WindowGlow);
	}

	/* A flash of lightning nearby makes everything bright for a moment. */
	if (Sky.thunder > 0 && Moment->Map) for (const Strike& Flash : StrikesIn(*Moment->Map, {ViewPoint.X, ViewPoint.Y}, 4000, Seconds - 0.25, Seconds, SeasonOf(Moment->Date.day_of_year, Moment->Map->Choices().climate, Choices), Choices))
		S.AutoExposureBias += 1.6f * float(1 - (Seconds - Flash.second) / 0.25) * (Flash.seed % 3 ? 1.f : 0.5f);

	/* Rain and snow: drops in a box in front of the camera. Each has its own place in the world, and comes in again at the other side when the camera moves on. */
	const bool bSnow = Sky.snow > Sky.rain;
	const float Falls = float(FMath::Max(Sky.rain, Sky.snow));
	const int32 Count = PuffMesh && Falls > 0.03f ? FMath::RoundToInt32((bSnow ? 2600 : 2200) * FMath::Min(1.f, Falls * 1.3f)) : 0;
	if (!RainPart && Count > 0)
	{
		RainPart = AddInstances(PuffMesh, {});
		RainPart->SetNumCustomDataFloats(4);
		RainPart->SetCastShadow(false);
	}
	if (!RainPart) return;
	if (Count != RainPart->GetInstanceCount())
	{
		RainPart->ClearInstances();
		TArray<FTransform> Fresh;
		Fresh.Init(FTransform::Identity, Count);
		RvCheckPlaces(RainPart, Fresh);
		if (Count) RainPart->AddInstances(Fresh, false, true, false);
	}
	if (!Count) return;
	const double Wide = 56, Tall = 36, Speed = bSnow ? 1.6 : 11, Dry = !Driven.Is ? 2.5 : RvFleetOf(Driven.Id) == 2 ? 7.5 : 2.8; // It does not rain in a cab.
	const FVector Middle = ViewPoint + ViewWay * 24;
	const FVector Wind(Sky.wind.x, Sky.wind.y, 0);
	const FQuat Lean = FRotationMatrix::MakeFromZX(FVector(0, 0, 1) * Speed - Wind * 0.6, FVector(1, 0, 0)).ToQuat();
	const float Day = FMath::Lerp(0.35f, 1.f, float(Light.day));
	TArray<FTransform> Where;
	TArray<float> Data;
	Where.Reserve(Count);
	Data.Reserve(Count * 4);
	auto Wrap = [](double V, double Mid, double Size) { return Mid + FMath::Fmod(FMath::Fmod(V - Mid, Size) + Size * 1.5, Size) - Size / 2; };
	for (int32 i = 0; i < Count; i++)
	{
		auto Mixed = [](uint32 X) { X ^= X >> 16; X *= 0x7FEB352Du; X ^= X >> 15; X *= 0x846CA68Bu; X ^= X >> 16; return X; };
		const double U = Mixed(i * 3 + 1) / 4294967296.0, V = Mixed(i * 3 + 2) / 4294967296.0, W = Mixed(i * 3 + 3) / 4294967296.0;
		const double Own = bSnow ? 0.7 + 0.6 * W : 0.85 + 0.3 * W;
		FVector P(U * Wide + Wind.X * 0.6 * Seconds, V * Wide + Wind.Y * 0.6 * Seconds, W * Tall - Speed * Own * Seconds);
		if (bSnow) { P.X += FMath::Sin(Seconds * 1.1 + i) * 0.5; P.Y += FMath::Cos(Seconds * 0.9 + i * 1.7) * 0.5; }
		P = FVector(Wrap(P.X, Middle.X, Wide), Wrap(P.Y, Middle.Y, Wide), Wrap(P.Z, Middle.Z, Tall));
		/* One right before the lens would be a broad stripe over the picture. */
		const float Close = float(FMath::Clamp((FVector::Dist(P, ViewPoint) - Dry) / 4, 0.0, 1.0));
		Where.Add(FTransform(bSnow ? FQuat::Identity : Lean, P * 100, (bSnow ? FVector(0.035) : FVector(0.011, 0.011, 0.5)) * FMath::Max(Close, 0.001f)));
		Data.Append({0.86f * Day, 0.9f * Day, 0.96f * Day, bSnow ? 0.9f : 0.42f});
	}
	RvCheckPlaces(RainPart, Where);
	RainPart->BatchUpdateInstancesTransforms(0, Where, true, false, true);
	RainPart->SetCustomData(0, Count - 1, Data, true);
}

/** When the engine may keep the shadow of a thing from frame to frame. A material that moves its surface makes the engine draw the shadow anew in each frame, unless it is told not to. */
void ARvWorld::KeepShadow(UPrimitiveComponent* C, EShadowCacheInvalidationBehavior How)
{
	if (!C || C->ShadowCacheInvalidationBehavior == How) return;
	C->ShadowCacheInvalidationBehavior = How;
	C->MarkRenderStateDirty();
}

URvPatchComponent* ARvWorld::AddPatch(UMaterialInterface* Material, bool bShadow)
{
	auto* C = NewObject<URvPatchComponent>(this);
	C->SetupAttachment(RootComponent);
	C->SetMaterial(0, Material);
	C->SetCastShadow(bShadow);
	C->bAlwaysDraw = bAllDrawn || (Material != ArtMaterial && Material != WaterMaterial); // The others move towards the camera.
	C->RegisterComponent();
	Kept.Add(C);
	static const bool bNoWait = FParse::Param(FCommandLine::Get(), TEXT("RvNoPatchWait"));
	if (!bNoWait) { C->bWaits = true; C->MakeReady(); } // In this order: older engines only call back for a piece that says so while it asks. Not seen in the pages of 5.9.
	return C;
}

/**
 * The graphics card needs a program (a pipeline state) for each material in each step of the drawing. So ask for those of all our pieces behind the loading picture,
 * also of those that no view there shows: a bridge, a track, the lines of a plan. These pieces stay empty and draw nothing.
 */
void ARvWorld::AskPrograms()
{
	/* The same materials and shadows as in UpdateLines, UpdateHomes, RvNearShow and Setup. A new kind of AddPatch belongs here as well. */
	const struct { UMaterialInterface* Material; bool bShadow; } Kinds[] = {
		{RoadMaterial, false}, {PavementMaterial, false}, {PavementMaterial, true}, {BallastMaterial, false}, {RailMaterial, false}, {VergeMaterial, false}, {ShoulderMaterial, false},
		{PreviewMaterial, false}, {WashMaterial, false}, {ArtMaterial, true}, {FieldMaterial, false}, {ShoreMaterial, false}, {DitchMaterial, false}, {RiverMaterial, false}};
	for (const auto& Each : Kinds) if (Each.Material) AddPatch(Each.Material, Each.bShadow);
	ReadPack(); // A third of a second. Never when the first deer come into view.
}

UInstancedStaticMeshComponent* ARvWorld::AddInstances(UStaticMesh* Mesh, const TArray<FTransform>& Where)
{
	auto* C = NewObject<UInstancedStaticMeshComponent>(this);
	C->SetupAttachment(RootComponent);
	C->SetStaticMesh(Mesh);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCanEverAffectNavigation(false);
	C->SetRemoveSwap(); // The last one takes the place of one that goes: see OnlyChanges.
	/* Savings to measure: small things (radius in metres) without a shadow, or left out of the light that Lumen bounces around. Docs/near.md, "Speed of a low flight". */
	static const FVector2f From = [] { FVector2f V(0, 0); FParse::Value(FCommandLine::Get(), TEXT("RvShadowFrom="), V.X); FParse::Value(FCommandLine::Get(), TEXT("RvLightFrom="), V.Y); return V; }();
	const double Size = Mesh ? Mesh->GetBounds().SphereRadius / 100 : 1e9;
	if (Size < From.X || (!bFlatShades && FlatMeshes.Contains(Mesh))) C->SetCastShadow(false);
	if (Size < From.Y) C->bAffectDistanceFieldLighting = false;
	if (BareSkins.Contains(Mesh)) C->SetCustomPrimitiveDataFloat(0, 1); // "Bare" of M_Art.
	C->RegisterComponent();
	RvCheckPlaces(C, Where);
	C->AddInstances(Where, false, true, false);
	KeptPlants.Add(C);
	return C;
}

/** Water at height 0 for the sea, the river and the lakes. */
void ARvWorld::BuildWater()
{
	constexpr double SIDE = 8000;
	constexpr int32 N = 16;
	for (int32 y = -5; y < 5; y++) for (int32 x = -5; x < 5; x++)
	{
		FRvMesh M;
		for (int32 j = 0; j <= N; j++) for (int32 i = 0; i <= N; i++)
		{
			const FVector3f P(FVector(double(i) / N - 0.5, double(j) / N - 0.5, 0) * SIDE * 100);
			M.Positions.Add(P); M.Normals.Add(FVector3f(0, 0, 1)); M.UVs.Add(FVector2f::ZeroVector); M.Colours.Add(FColor::White); M.Box += P;
		}
		for (int32 j = 0; j < N; j++) for (int32 i = 0; i < N; i++) { const uint32 A = j * (N + 1) + i; M.Indices.Append({A, A + N + 2, A + 1, A, A + N + 1, A + N + 2}); }
		TSharedPtr<FRvGpuMesh> Gpu = FRvGpuMesh::Make(M, nullptr);
		Gpu->Upload();
		AddPatch(WaterMaterial, false)->Show(Gpu, FVector(x + 0.5, y + 0.5, 0) * SIDE * 100);
	}
	/* On to the horizon, or a dark blue band without sea lies below the sky: that is what Unreal's air looks like under the horizon. One plain sheet with a hole in the
	 * middle. It lies a little lower, so that it can go in under the edge of the squares above and no gap shows there. -RvNoWideSea: without it, as until version 39. */
	if (RvHas(TEXT("WideSea")))
	{
		constexpr double Lines[] = {-360000, -120000, -39900, 39900, 120000, 360000};
		constexpr int32 MANY = UE_ARRAY_COUNT(Lines);
		FRvMesh M;
		for (const double Y : Lines) for (const double X : Lines) { const FVector3f P(FVector(X, Y, 0) * 100); M.Positions.Add(P); M.Normals.Add(FVector3f(0, 0, 1)); M.UVs.Add(FVector2f::ZeroVector); M.Colours.Add(FColor::White); M.Box += P; }
		for (int32 j = 0; j < MANY - 1; j++) for (int32 i = 0; i < MANY - 1; i++) if (i != MANY / 2 - 1 || j != MANY / 2 - 1) { const uint32 A = j * MANY + i; M.Indices.Append({A, A + MANY + 1, A + 1, A, A + MANY, A + MANY + 1}); }
		TSharedPtr<FRvGpuMesh> Gpu = FRvGpuMesh::Make(M, nullptr);
		Gpu->Upload();
		AddPatch(WaterMaterial, false)->Show(Gpu, FVector(0, 0, -100));
	}
	/* Rivers and lakes lie higher. */
	const auto Map = Shared->World->Map();
	if (!Map) return;
	constexpr int32 SQUARE = 1024;
	const bool bLakes = RvHas(TEXT("LakeShores"));
	const int32 Side = FMath::CeilToInt(FMath::Max(Map->Half().x, Map->Half().y) * 2 / SQUARE) + 2;
	TArray<TSharedPtr<FRvGpuMesh>> Squares;
	Squares.SetNum(Side * Side);
	auto Corner = [&](int32 k) { return FVector2D((k % Side - Side / 2) * SQUARE, (k / Side - Side / 2) * SQUARE); };
	ParallelFor(Side * Side, [&](int32 k) {
		const FVector2D From = Corner(k);
		const WaterShape W = Map->WaterIn(From.X, From.Y, SQUARE);
		if (W.indices.empty()) return;
		FRvMesh M;
		for (size_t i = 0; i < W.points.size(); i++)
		{
			const FVector3f P(Cm(W.points[i]) - FVector(From.X, From.Y, 0) * 100);
			M.Positions.Add(P); M.Normals.Add(FVector3f(0, 0, 1)); M.UVs.Add(FVector2f(W.flow[i].x, W.flow[i].y)); M.Box += P;
			/* Narrow water moves towards the camera (PullForward), so that coarse land never covers it. A lake is made of whole squares of 32 m that go on below its banks, and there the same step showed their straight edges from a few hundred metres on. Its water stands still, so it has no flow. */
			M.Colours.Add(bLakes && W.flow[i].x == 0 && W.flow[i].y == 0 ? FColor::Black : FColor::White);
		}
		for (size_t i = 0; i < W.indices.size(); i += 3) M.Indices.Append({W.indices[i], W.indices[i + 2], W.indices[i + 1]});
		Squares[k] = FRvGpuMesh::Make(M, nullptr);
	});
	for (int32 k = 0; k < Squares.Num(); k++)
	{
		if (!Squares[k]) continue;
		Squares[k]->Upload();
		AddPatch(RiverMaterial, false)->Show(Squares[k], FVector(Corner(k), 0) * 100);
	}
}

/** What differs between two layouts of the stations: their numbers, and the places of the platforms and yards that came, went or changed. */
struct FRvStationsChanged { TSet<uint32> Stations; TArray<FBox2D> Places; };
static FRvStationsChanged StationsChanged(const Layout* Old, const Layout* New)
{
	static const Layout Nothing;
	const Layout &A = Old ? *Old : Nothing, &B = New ? *New : Nothing;
	FRvStationsChanged Out;
	auto SameLine = [](const std::vector<Vec2>& P, const std::vector<Vec2>& Q) { return std::equal(P.begin(), P.end(), Q.begin(), Q.end(), [](const Vec2& S, const Vec2& T) { return S.x == T.x && S.y == T.y; }); };
	auto SameSlab = [](const Slab& P, const Slab& Q) { return P == Q; };
	/* All that is kept of a berth: see its Fields. */
	auto SameBerth = [&](const Berth& P, const Berth& Q) {
		return P.station == Q.station && P.kind == Q.kind && P.edge == Q.edge && P.from == Q.from && P.to == Q.to && P.side == Q.side && P.yard == Q.yard && P.bay == Q.bay && P.rails == Q.rails && SameLine(P.line, Q.line);
	};
	auto Differ = [](const auto& P, const auto& Q, auto&& Same, auto&& Say) {
		auto I = P.begin(); auto K = Q.begin();
		while (I != P.end() || K != Q.end())
		{
			if (K == Q.end() || (I != P.end() && I->first < K->first)) { Say(I->first, I->second); ++I; }
			else if (I == P.end() || K->first < I->first) { Say(K->first, K->second); ++K; }
			else { if (!Same(I->second, K->second)) { Say(I->first, I->second); Say(K->first, K->second); } ++I; ++K; }
		}
	};
	Differ(A.slabs, B.slabs, SameSlab, [&](uint32, const Slab& S) {
		Out.Stations.Add(S.station);
		FBox2D Box(ForceInit);
		for (const Vec2& P : S.line) Box += FVector2D(P.x, P.y);
		if (!S.line.empty()) Out.Places.Add(Box.ExpandBy(S.width));
	});
	Differ(A.berths, B.berths, SameBerth, [&](uint32, const Berth& S) { Out.Stations.Add(S.station); });
	Differ(A.owners, B.owners, [](uint8 P, uint8 Q) { return P == Q; }, [&](uint32 Station, uint8) { Out.Stations.Add(Station); }); // Their colours.
	return Out;
}

/**
 * One felled tree or one new house: takes away and adds only what differs, so that the others keep their shadows. False when too much differs, or nothing is there
 * yet: then all must be put again. -RvNoOnlyChanges: always all, as until version 37.
 */
bool ARvWorld::OnlyChanges(UInstancedStaticMeshComponent* Part, const TArray<FTransform>& New, const TArray<float>* Tint)
{
	static const bool bOn = RvHas(TEXT("OnlyChanges"));
	const int32 Was = Part->GetInstanceCount();
	if (!bOn || bSendAll || Was == 0 || New.IsEmpty() || (Tint && Part->PerInstanceSMCustomData.Num() != Was * 4)) return false;
	TArray<FTransform> Old;
	Old.SetNum(Was);
	for (int32 i = 0; i < Was; i++) if (!Part->GetInstanceTransform(i, Old[i], true)) return false;
	TArray<int32> Gone, Came;
	RvDiffer(Old, Tint ? Part->PerInstanceSMCustomData.GetData() : nullptr, New, Tint ? Tint->GetData() : nullptr, Gone, Came);
	if ((Gone.Num() + Came.Num()) * 2 > New.Num()) return false;
	if (Gone.Num()) Part->RemoveInstances(Gone, true);
	if (Came.Num())
	{
		TArray<FTransform> More;
		TArray<float> Colours;
		for (const int32 i : Came) { More.Add(New[i]); if (Tint) Colours.Append(Tint->GetData() + i * 4, 4); }
		const int32 First = Part->GetInstanceCount();
		Part->AddInstances(More, false, true, false);
		if (Tint) Part->SetCustomData(First, First + Came.Num() - 1, Colours, true);
	}
	Sent += Gone.Num() + Came.Num(); Spared += New.Num() - Came.Num();
	return true;
}

/** Finds what changed in the roads, tracks, houses and industries since the last time. */
void ARvWorld::FollowNetwork()
{
	const NetworkPtr Now = Moment->Net;
	/* A company has another colour: its stations, depots and signs are made again. */
	if (const uint32 Turn = RvPaintTurn(); Turn != PaintsShown) { PaintsShown = Turn; for (auto& [Key, C] : HomeCells) C.Wanted++; }
	/* A house or road that came may lie on the square before a station, which can belong to the next square of the map. */
	auto NearCourt = [this](Vec2 P, double Reach) {
		for (int32 k = 0; k < 9; k++) if (FRvHomeCell* C = HomeCells.Find(LineCell(P + Vec2(k % 3 - 1, k / 3 - 1) * Reach)); C && C->Content && C->Content->bCourt) C->Wanted++;
	};
	/* The squares where an object came or went. Bought land and walls change these lands too: then nothing differs here. */
	if (Moment->Map != MarksOf || Moment->Lands != MarksWith)
	{
		auto All = [](const MapPlan* Map, const Lands* With) {
			std::vector<const Landmark*> List;
			if (Map) List = MarksIn(*Map, With, {-1e6, -1e6}, {1e6, 1e6});
			std::sort(List.begin(), List.end(), std::less<const Landmark*>());
			return List;
		};
		/* An object that stays keeps its address, and the old ones live as long as we hold their map and lands. */
		const std::vector<const Landmark*> Old = All(MarksOf.get(), MarksWith.get()), New = All(Moment->Map.get(), Moment->Lands.get());
		std::vector<const Landmark*> Other;
		std::set_symmetric_difference(Old.begin(), Old.end(), New.begin(), New.end(), std::back_inserter(Other), std::less<const Landmark*>());
		for (const Landmark* Mark : Other) HomeCells.FindOrAdd(LineCell(Mark->p)).Wanted++;
		if (!Other.empty()) Changes++;
		MarksOf = Moment->Map;
		MarksWith = Moment->Lands;
	}
	if (Now != ShownNet)
	{
		static const Network Nothing;
		const Network& Old = ShownNet ? *ShownNet : Nothing;
		bool bCanals = false;
		const bool bOwnPlain = !rv::Goods().from[size_t(Good::Track)][0].picture.empty(); // An add-on may bring other sleepers for plain track too.
		auto Cell = [&](Vec2 P) -> FRvLineCell& { FRvLineCell& C = LineCells.FindOrAdd(LineCell(P)); C.Wanted++; return C; };
		auto Middle = [](const Edge& E) { return E.line[E.line.size() / 2]; };
		for (uint32 i = 1; i < FMath::Max(Old.nodes.size(), Now->nodes.size()); i++)
		{
			const Node *A = Old.GetNode(i), *B = Now->GetNode(i);
			if (A == B) continue;
			if (A) Cell(A->p.XY()).Nodes.Remove(i);
			if (B) Cell(B->p.XY()).Nodes.Add(i);
		}
		for (uint32 i = 1; i < FMath::Max(Old.edges.size(), Now->edges.size()); i++)
		{
			const Edge *A = Old.GetEdge(i), *B = Now->GetEdge(i);
			if (A == B) continue;
			if (A) Cell(Middle(*A)).Edges.Remove(i);
			if (B) Cell(Middle(*B)).Edges.Add(i);
			/* The crossings at both ends may look different as well. */
			const Edge& E = B ? *B : *A;
			Cell(E.line.front());
			Cell(E.line.back());
			auto Special = [](const Edge* Of) { return Of && std::any_of(Of->bridge.begin(), Of->bridge.end(), [](uint8 Bed) { return Bed != 0; }); };
			if (A && A->kind == Kind::Canal) { FRvHomeCell& C = HomeCells.FindOrAdd(LineCell(Middle(*A))); C.Canals.Remove(i); C.Wanted++; }
			if (B && B->kind == Kind::Canal) { FRvHomeCell& C = HomeCells.FindOrAdd(LineCell(Middle(*B))); C.Canals.Add(i); C.Wanted++; }
			bCanals |= (A && A->kind == Kind::Canal) || (B && B->kind == Kind::Canal);
			auto Rails = [](const Edge* Of) { return Of && Of->kind == Kind::Road && (Of->tram || !SpecOf(Of->road).cars); };
			if (Rails(A)) { FRvHomeCell& C = HomeCells.FindOrAdd(LineCell(Middle(*A))); C.Trams.Remove(i); C.Wanted++; }
			if (Rails(B)) { FRvHomeCell& C = HomeCells.FindOrAdd(LineCell(Middle(*B))); C.Trams.Add(i); C.Wanted++; }
			auto Fine = [bOwnPlain](const Edge* Of) { return Of && Of->kind == Kind::Track && (Of->rail != Rail::Plain || bOwnPlain); };
			if (Fine(A)) { FRvHomeCell& C = HomeCells.FindOrAdd(LineCell(Middle(*A))); C.Ways.Remove(i); C.Wanted++; }
			if (Fine(B)) { FRvHomeCell& C = HomeCells.FindOrAdd(LineCell(Middle(*B))); C.Ways.Add(i); C.Wanted++; }
			/* A new leg makes a switch, which takes away a part of the tracks that were there. */
			if (B && (B->kind == Kind::Road ? !B->crossings.empty() : Fine(B)) && B->line.size() > 1)
			{
				/* It may lie across a beam, which then gets a gap. */
				Vec2 Low = B->line[0], High = B->line[0];
				for (const Vec2& P : B->line) { Low.x = FMath::Min(Low.x, P.x); Low.y = FMath::Min(Low.y, P.y); High.x = FMath::Max(High.x, P.x); High.y = FMath::Max(High.y, P.y); }
				for (uint32 Beside : Now->Near(Low.x - 1, Low.y - 1, High.x + 1, High.y + 1)) if (const Edge* Of = Now->GetEdge(Beside); Of && Of != B && Fine(Of) && Of->rail != Rail::Electric) HomeCells.FindOrAdd(LineCell(Middle(*Of))).Wanted++;
			}
			if (Fine(A) || Fine(B)) for (const uint32 End : {E.a, E.b}) if (const Node* N = Now->GetNode(End)) for (uint32 Beside : N->edges) if (const Edge* Of = Now->GetEdge(Beside); Of && Of != B && Fine(Of)) HomeCells.FindOrAdd(LineCell(Middle(*Of))).Wanted++;
			/* Lawns make room for it: see FBuilder::AddGreens. */
			int32 Last = -1;
			for (const Vec2& P : E.line) if (const int32 At = LineCell(P); At != Last) { Last = At; if (FRvHomeCell* C = HomeCells.Find(At); C && C->Content && C->Content->bGreens) C->Wanted++; }
			if (ShownNet && E.kind == Kind::Road) for (const Vec2& P : E.line) NearCourt(P, 80);
			/* Lamps and trees along the streets of towns: see FBuilder::AddKerbsides. */
			for (const Edge* Of : {A, B}) if (Of && Of->kind == Kind::Road && Of->owner == 0) HomeCells.FindOrAdd(LineCell(Middle(*Of))).Wanted++;
			if (Special(A)) { FRvHomeCell& C = HomeCells.FindOrAdd(LineCell(Middle(*A))); C.Spans.Remove(i); C.Wanted++; }
			if (Special(B)) { FRvHomeCell& C = HomeCells.FindOrAdd(LineCell(Middle(*B))); C.Spans.Add(i); C.Wanted++; }
			LandRect Rect{INT32_MAX, INT32_MAX, INT32_MIN, INT32_MIN};
			for (const Vec2& P : E.line) { Rect.x0 = FMath::Min(Rect.x0, int32(P.x) - 14); Rect.y0 = FMath::Min(Rect.y0, int32(P.y) - 14); Rect.x1 = FMath::Max(Rect.x1, int32(P.x) + 14); Rect.y1 = FMath::Max(Rect.y1, int32(P.y) + 14); }
			/* The pillars of a bridge above it move aside, and two tunnels may get one opening together. */
			for (uint32_t Id : Now->Near(Rect.x0, Rect.y0, Rect.x1, Rect.y1)) if (const Edge* Of = Now->GetEdge(Id); Id != i && Special(Of))
			{
				HomeCells.FindOrAdd(LineCell(Middle(*Of))).Wanted++;
				/* So do those of a junction of roads on a bridge, which are drawn with the road. */
				if (Of->kind == Kind::Road) for (const Vec2& P : {Of->line.front(), Of->line.back()}) if (P.x > Rect.x0 - 20 && P.x < Rect.x1 + 20 && P.y > Rect.y0 - 20 && P.y < Rect.y1 + 20) Cell(P);
			}
			auto Deep = [](const Edge* Of) { return Of && std::find(Of->bridge.begin(), Of->bridge.end(), uint8(Bed::Tunnel)) != Of->bridge.end(); };
			if (Deep(A) || Deep(B)) Touch(0, Rect);
		}
		ShownNet = Now;
		if (bCanals) ShowAqueducts();
		Changes++;
	}
	if (Moment->Houses != ShownHouses)
	{
		ShownHouses = Moment->Houses;
		TMap<int32, TArray<House>> Now;
		for (const House& H : *ShownHouses) Now.FindOrAdd(LineCell(H.p.XY())).Add(H);
		/* To measure: more streets around the town, with 20 houses each. */
		static int32 Streets = -1;
		if (Streets < 0) { Streets = 0; FParse::Value(FCommandLine::Get(), TEXT("RvStreets="), Streets); }
		if (!Moment->Map) for (int32 i = 0; i < Streets; i++) for (int32 k = 0; k < 20; k++)
		{
			const double X = HomePlace.x + 420 + (i % 6) * 62 + (k & 1 ? 11 : -11), Y = HomePlace.y - 420 + (i / 6) * 145 + (k / 2) * 13.5;
			const House H{{X, Y, Shared->World->land.Height(X, Y)}, float(k & 1 ? UE_PI : 0), 1, uint8((i + k) % 4)};
			Now.FindOrAdd(LineCell(H.p.XY())).Add(H);
		}
		for (auto& [Key, C] : HomeCells) if (!Now.Contains(Key)) Now.Add(Key);
		auto Same = [](const House& A, const House& B) { return A.p.x == B.p.x && A.p.y == B.p.y && A.turn == B.turn && A.kind == B.kind; };
		for (auto& [Key, Houses] : Now)
		{
			FRvHomeCell& C = HomeCells.FindOrAdd(Key);
			bool bSame = C.Houses.Num() == Houses.Num();
			for (int32 i = 0; bSame && i < Houses.Num(); i++) bSame = Same(C.Houses[i], Houses[i]);
			if (bSame) continue;
			C.Houses = MoveTemp(Houses);
			C.Wanted++;
		}
		Changes++;
	}
	if (Moment->Homes != ShownHomes)
	{
		static const std::map<int, Buildings::ListPtr> None;
		const auto &Old = ShownHomes ? ShownHomes->Cells() : None, &New = Moment->Homes->Cells();
		auto Mark = [&](int32 Cell) { const LandRect R = Buildings::RectOf(Cell); const Vec2 Mid{(R.x0 + R.x1) / 2.0, (R.y0 + R.y1) / 2.0}; HomeCells.FindOrAdd(LineCell(Mid)).Wanted++; NearCourt(Mid, 80 + (R.x1 - R.x0) / 2.0);
			/* The trees around a town reach 160 m (FBuilder::AddGreens), often into a square where nothing stands. One with lawns or trees is not made again for one house. */
			static const bool bOutskirts = RvHas(TEXT("Outskirts"));
			if (bOutskirts) for (int32 k = 0; k < 9; k++) if (FRvHomeCell& C = HomeCells.FindOrAdd(LineCell(Mid + Vec2(k % 3 - 1, k / 3 - 1) * (160 + (R.x1 - R.x0) / 2.0))); C.Wanted == C.Asked && !C.In().bGreens) C.Wanted++;
		};
		auto A = Old.begin(); auto B = New.begin();
		while (A != Old.end() || B != New.end())
		{
			if (B == New.end() || (A != Old.end() && A->first < B->first)) { Mark(A->first); ++A; }
			else if (A == Old.end() || B->first < A->first) { Mark(B->first); ++B; }
			else { if (A->second != B->second) Mark(A->first); ++A; ++B; }
		}
		ShownHomes = Moment->Homes;
		Changes++;
	}
	if (Moment->Sites != ShownSites)
	{
		TMap<int32, TArray<SitePtr>> Now;
		for (const SitePtr& S : *Moment->Sites) Now.FindOrAdd(LineCell(S->Middle())).Add(S);
		for (auto& [Key, C] : HomeCells) if (C.Sites.Num() && !Now.Contains(Key)) Now.Add(Key);
		for (auto& [Key, Sites] : Now) { FRvHomeCell& C = HomeCells.FindOrAdd(Key); if (C.Sites != Sites) { C.Sites = MoveTemp(Sites); C.Wanted++; } }
		ShownSites = Moment->Sites;
		Changes++;
	}
	if (Moment->Around)
	{
		/* A headquarters that came or went on a lawn. */
		std::vector<std::pair<int32, int32>> Heads;
		for (const SitePtr& S : Moment->Around->heads) Heads.emplace_back(S->x, S->y);
		if (Heads != ShownHeads)
		{
			std::swap(Heads, ShownHeads);
			for (const auto* List : {&ShownHeads, &Heads}) for (const auto& [X, Y] : *List)
				if (FRvHomeCell* C = HomeCells.Find(LineCell({X / 1000.0, Y / 1000.0})); C && C->Content && C->Content->bGreens) C->Wanted++;
		}
	}
	const StreetsPtr Streets = Moment->Lanes ? Moment->Lanes->streets : nullptr;
	if (Moment->Layout != ShownLayout || Streets != ShownStreets)
	{
		TMap<int32, TArray<uint32>> Yards, Stops;
		if (Streets) for (const auto& [Id, Y] : Streets->yards) Yards.FindOrAdd(LineCell(Y.p.XY())).Add(Id);
		if (Moment->Layout) for (const auto& [Id, B] : Moment->Layout->berths) if (!B.yard && !B.line.empty() && (B.kind == StopKind::Bus || B.kind == StopKind::Truck)) Stops.FindOrAdd(LineCell(B.line[B.line.size() / 2])).Add(Id);
		for (auto& [Key, C] : HomeCells) { if (C.Yards.Num()) Yards.FindOrAdd(Key); if (C.Stops.Num()) Stops.FindOrAdd(Key); }
		/* Lawns make room for the path and the corners of a stop, and for those of a depot, also in the next squares: see FBuilder::AddGreens. */
		auto Lawns = [this](const Vec2& P, double Reach) { for (int32 k = 0; k < 9; k++) if (FRvHomeCell* Next = HomeCells.Find(LineCell(P + Vec2(k % 3 - 1, k / 3 - 1) * Reach)); Next && Next->Content && Next->Content->bGreens) Next->Wanted++; };
		for (auto& [Key, List] : Yards)
		{
			FRvHomeCell& C = HomeCells.FindOrAdd(Key);
			if (C.Yards == List) continue;
			for (const auto& [Is, Was, With] : {std::tuple{&List, &C.Yards, Streets.get()}, std::tuple{&C.Yards, &List, ShownStreets.get()}}) for (const uint32 Id : *Is)
				if (!Was->Contains(Id) && With) if (const auto Y = With->yards.find(Id); Y != With->yards.end()) Lawns(Y->second.p.XY(), 20);
			C.Yards = MoveTemp(List);
			C.Wanted++;
		}
		for (auto& [Key, List] : Stops)
		{
			FRvHomeCell& C = HomeCells.FindOrAdd(Key);
			if (C.Stops == List) continue;
			for (const auto& [Is, Was, With] : {std::tuple{&List, &C.Stops, Moment->Layout.get()}, std::tuple{&C.Stops, &List, ShownLayout.get()}}) for (const uint32 Id : *Is)
			{
				if (Was->Contains(Id) || !With) continue;
				const auto B = With->berths.find(Id);
				if (B == With->berths.end() || B->second.line.empty()) continue;
				Lawns(B->second.line[B->second.line.size() / 2], 110);
			}
			C.Stops = MoveTemp(List);
			C.Wanted++;
		}
		ShownStreets = Streets;
	}
	if (Moment->Harbours != ShownHarbours)
	{
		TMap<int32, TArray<uint32>> Yards;
		if (Moment->Harbours) for (const auto& [Id, Y] : Moment->Harbours->yards) Yards.FindOrAdd(LineCell(Y.p)).Add(Id);
		for (auto& [Key, C] : HomeCells) if (C.Shipyards.Num()) Yards.FindOrAdd(Key);
		for (auto& [Key, List] : Yards) { FRvHomeCell& C = HomeCells.FindOrAdd(Key); if (C.Shipyards != List) { C.Shipyards = MoveTemp(List); C.Wanted++; } }
		ShownHarbours = Moment->Harbours;
		Changes++;
	}
	if (Moment->Layout != ShownLayout || Moment->Rails != ShownRails)
	{
		TMap<int32, TArray<uint32>> Slabs, Depots;
		if (Moment->Layout) for (const auto& [Id, S] : Moment->Layout->slabs) Slabs.FindOrAdd(LineCell(S.At(S.Length() / 2).XY())).Add(Id);
		if (Moment->Rails) for (const auto& [Id, D] : Moment->Rails->depots) Depots.FindOrAdd(LineCell(D.p.XY())).Add(Id);
		for (auto& [Key, C] : HomeCells) { if (C.Slabs.Num()) Slabs.FindOrAdd(Key); if (C.Depots.Num()) Depots.FindOrAdd(Key); }
		if (Moment->Layout != ShownLayout)
		{
			const FRvStationsChanged Other = StationsChanged(ShownLayout.get(), Moment->Layout.get());
			auto Beside = [&Other](int32 Key) {
				const FVector2D Low = FVector2D(Key % 125, Key / 125) * LINES - REGION_HALF;
				const FBox2D Around(Low - FVector2D(60, 60), Low + FVector2D(LINES + 60, LINES + 60));
				return Other.Places.ContainsByPredicate([&](const FBox2D& Place) { return Around.Intersect(Place); });
			};
			/* No grass on a square before a station that came or grew. It reaches 43 m from its platform. */
			for (const FBox2D& Place : Other.Places) for (FRvTuft& T : Tufts) if (T.Cell.X != MAX_int32 && Place.ExpandBy(45).Intersect(FBox2D(FVector2D(T.Cell) * 32, FVector2D(T.Cell) * 32 + FVector2D(32, 32)))) T.Wanted++;
			/* Gardens end before a station, also when it lies in the next square. */
			if (Moment->Homes) for (auto& [Key, C] : HomeCells) if (C.Content && !Slabs.Contains(Key) && Beside(Key))
			{
				const Vec2 Low{Key % 125 * double(LINES) - REGION_HALF, Key / 125 * double(LINES) - REGION_HALF};
				if (!Moment->Homes->Near(Low, Low + Vec2(LINES, LINES)).empty()) C.Wanted++;
			}
			for (auto& [Key, List] : Slabs)
			{
				FRvHomeCell& C = HomeCells.FindOrAdd(Key);
				bool bWant = bSendAll || C.Slabs != List;
				/* Its own stations, for a footbridge or stands that belong together, and what was built right beside them. */
				for (int32 i = 0; i < List.Num() && !bWant; i++) if (const auto S = Moment->Layout->slabs.find(List[i]); S != Moment->Layout->slabs.end()) bWant = Other.Stations.Contains(S->second.station);
				bWant = bWant || Beside(Key);
				C.Slabs = MoveTemp(List);
				if (bWant) C.Wanted++;
			}
		}
		for (auto& [Key, List] : Depots) { FRvHomeCell& C = HomeCells.FindOrAdd(Key); if (C.Depots != List) { C.Depots = MoveTemp(List); C.Wanted++; } }
		ShownLayout = Moment->Layout;
		ShownRails = Moment->Rails;
		Changes++;
	}
	/* The style, the colour and the freight of a station come a moment later than its platforms when another company builds it, and both can change. */
	if (Moment->Infos != ShownInfos && Moment->Infos && Moment->Layout)
	{
		TSet<uint32> Other;
		for (const FRvStationInfo& I : Moment->Infos->Stations)
		{
			const int32 Look = ((I.Load.kind + 1) * 256 + I.Company) * 256 + I.Style;
			int32& Was = StationLooks.FindOrAdd(I.Id, -1);
			if (Was != Look) { Was = Look; Other.Add(I.Id); }
		}
		if (Other.Num()) for (auto& [Key, C] : HomeCells)
		{
			bool bOther = false;
			for (const uint32 Id : C.Slabs) if (const auto S = Moment->Layout->slabs.find(Id); S != Moment->Layout->slabs.end()) bOther |= Other.Contains(S->second.station);
			for (const uint32 Id : C.Stops) if (const auto S = Moment->Layout->berths.find(Id); S != Moment->Layout->berths.end()) bOther |= Other.Contains(S->second.station);
			if (bOther) C.Wanted++;
		}
		ShownInfos = Moment->Infos;
	}
	/* The fields of a farm change when it wakes up, and every industry then has more lamps on. */
	if (Moment->Life) for (const SitePtr& S : *Moment->Sites)
	{
		const auto L = Moment->Life->find(S->id);
		const bool bAwake = L != Moment->Life->end() && L->second > 0;
		bool& bWas = Awake[S->id];
		if (bWas != bAwake) { bWas = bAwake; HomeCells.FindOrAdd(LineCell(S->Middle())).Wanted++; }
	}
	/* More or fewer stalls on the squares and at the market halls of a town whose shops became fuller or emptier. */
	if (Moment->Trade && Moment->Homes && Moment->Trade != ShownTrade)
	{
		const auto Of = [](const auto& All, uint32 Town) { if (!All) return -1.0; const auto T = All->find(Town); return T == All->end() ? -1.0 : T->second; };
		if (ShownTrade && *Moment->Trade != *ShownTrade) for (auto& [Key, C] : HomeCells) if (C.Content)
		{
			const Vec2 Low{Key % 125 * double(LINES) - REGION_HALF, Key / 125 * double(LINES) - REGION_HALF};
			for (const BuildingPtr& H : Moment->Homes->Near(Low, Low + Vec2(LINES, LINES)))
				if (const BuildingKind K = LikeOf(H->kind); (K == BuildingKind::Square || K == BuildingKind::MarketHall) && Of(Moment->Trade, H->town) != Of(ShownTrade, H->town)) { C.Wanted++; break; }
		}
		ShownTrade = Moment->Trade;
	}
}

/** Puts houses and industries together on worker threads, and shows them piece by piece, so that no frame has much to do. */
void ARvWorld::UpdateHomes()
{
	FRvSlow Slow(TEXT("homes"));
	FRvHomes Done;
	/* A road through a village makes up to nine squares again, and they can be ready together. */
	const double Since = FPlatformTime::Seconds();
	while ((bHurry || FPlatformTime::Seconds() - Since < 0.0015) && Housed->Dequeue(Done))
	{
		BusyHomes--;
		FRvHomeCell& C = HomeCells[Done.Cell];
		C.bBusy = false;
		const TSharedPtr<FRvHomes> Before = C.Content;
		C.Content = MakeShared<FRvHomes>(MoveTemp(Done));
		FRvHomes& Is = *C.Content;
		/* One new house: only the kinds of pieces that changed are put again. The others keep their shadows. */
		if (Before && !bSendAll) for (auto& [Piece, Part] : C.Parts) if (Part.Version == C.Version)
		{
			const TArray<FTransform>&Old = Before->Where[Piece], &New = Is.Where[Piece];
			bool bSame = Old.Num() == New.Num() && Before->Tint[Piece] == Is.Tint[Piece];
			for (int32 i = 0; i < New.Num() && bSame; i++) bSame = New[i].Equals(Old[i], 0.001);
			if (bSame) { Part.Version = C.Version + 1; Spared += New.Num(); }
		}
		C.Lights = std::make_shared<const std::vector<art::NightLight>>(std::move(Is.Lights));
		C.Version++;
		C.Next = 0;
		if (Is.Fields) Is.Fields->Upload();
		if (Is.Fields && !C.Fields) C.Fields = AddPatch(FieldMaterial, false);
		if (C.Fields) C.Fields->Show(Is.Fields, Is.Origin);
		if (Is.Bodies) Is.Bodies->Upload();
		if (Is.Bodies && !C.Bodies) C.Bodies = AddPatch(ArtMaterial, true);
		if (C.Bodies) C.Bodies->Show(Is.Bodies, Is.Origin);
		if (Is.Far) Is.Far->Upload();
		C.bFar = false;
		if (C.Far) C.Far->Show(nullptr, FVector::ZeroVector);
	}
	Slow.Part(TEXT("new squares"));
	static const TArray<int32> Levels = [] { TArray<int32> L; for (int32 i = 0; i < RV_PIECES; i++) L.Add(FMath::Max(1, LevelOf(i))); return L; }();
	static const TArray<bool> Small = [] { TArray<bool> L; for (int32 i = 0; i < RV_PIECES; i++) L.Add(i < art::piece::COUNT && art::SmallFromAfar(i)); return L; }();
	static const TArray<bool> Leafy = [] { TArray<bool> L; for (int32 i = 0; i < RV_PIECES; i++) L.Add(i < art::piece::COUNT && art::PieceAt(i).leaves); return L; }();
	/* Metres up to which each level is shown. */
	const double Far[] = {1e9, 9000, 1300 * Showing.Detail, 330 * Showing.Detail};
	/* Trees in gardens and streets: all of one square at once, a few squares in each frame. */
	int32 Changed = 0;
	if (!BareMeshes.IsEmpty()) for (auto& [Key, C] : HomeCells)
	{
		const bool bBare = Year.leaves < 0.15 + 0.7 * RvOwnMoment(Key);
		if (bBare == C.bBare) continue;
		C.bBare = bBare;
		bool bAny = false;
		for (const auto& [Piece, Bare] : BareMeshes) if (FRvHomeCell::FPart* Part = C.Parts.Find(Piece)) { Part->Component->SetStaticMesh(HomeMesh(C, Piece)); bAny = true; }
		if (bAny && ++Changed >= 2) break;
	}
	const double Start = FPlatformTime::Seconds(), High = FMath::Max(0.0, ViewPoint.Z - Shared->World->land.Height(FMath::Clamp(ViewPoint.X, -15999.0, 15998.0), FMath::Clamp(ViewPoint.Y, -15999.0, 15998.0)));
	int32 Forgotten = 0;
	for (auto& [Key, C] : HomeCells)
	{
		const FBox2D Square(FVector2D(Key % 125, Key / 125) * LINES - REGION_HALF, FVector2D(Key % 125 + 1, Key / 125 + 1) * LINES - REGION_HALF);
		double Away = FMath::Sqrt(Square.ComputeSquaredDistanceToPoint(FVector2D(ViewPoint)) + High * High);
		for (const FVector& E : MoreEyes) Away = FMath::Min(Away, FMath::Sqrt(Square.ComputeSquaredDistanceToPoint(FVector2D(E))) + 60); // They hang low, and their picture is small.
		int32 Level = 0;
		while (Level < 3 && Away < Far[Level + 1] * (C.Level > Level ? 1.15 : 1)) Level++;
		if (Level > 0 && C.In().Until <= Moment->Day) { C.Content->Until = MAX_int32; C.Wanted++; }
		/* Far behind the last level nothing of it is shown, and the lists of its pieces go: a long flight over the region would keep them all. They are made again when somebody comes back. */
		if (C.Content && Away > 12000 && Level == 0 && C.Level == 0 && !C.bBusy && C.Next >= RV_PIECES && Forgotten < 4) { C.Content.Reset(); C.Lights.reset(); C.Wanted++; Forgotten++; } // Hundreds at once after a jump held up the picture for 30 ms.
		if (Level > 0 && !C.bBusy && C.Asked != C.Wanted && C.Next >= RV_PIECES && BusyHomes < (bHurry ? 32 : 8))
		{
			C.Asked = C.Wanted;
			C.bBusy = true;
			BusyHomes++;
			static const bool bTrees = FCString::Strifind(FCommandLine::Get(), TEXT("RvStreets=")) != nullptr;
			UE::Tasks::Launch(TEXT("RvHomes"), [Shared = Shared, Housed = Housed, Key, W = FRvHomesWanted{Moment, Square, C.Houses, C.Sites, C.Slabs, C.Depots, C.Spans, C.Yards, C.Stops, C.Trams, C.Canals, C.Shipyards, bTrees, C.Ways}] {
				FRvReading May(*Shared);
				if (!May) return;
				FRvHomes H = MakeHomes(Shared->World->land, W);
				H.Cell = Key;
				Housed->Enqueue(MoveTemp(H));
			}, UE::Tasks::ETaskPriority::BackgroundHigh);
		}
		if (Level > 0 && C.Asked != C.Wanted) NotYet(ERvPart::Homes);
		/* Very far away also without chimneys, dormers, sheds and railings: they are smaller than three pixels there, and each kind in each square costs as much as a house. */
		const bool bPlain = Level == 1 && !bAllFar && Away > 3500 * Showing.Detail * (C.bPlain ? 1 : 1.15);
		if (C.Next >= RV_PIECES && (Level != C.Level || bPlain != C.bPlain)) { C.Level = Level; C.bPlain = bPlain; C.Next = 0; }
		/* The simple shape comes before the pieces go, and stays until they are back. */
		if (const bool bWant = C.In().Far && ((C.Level == 1 && RvFarOn()) || (C.bFar && C.Next < RV_PIECES)); bWant != C.bFar)
		{
			C.bFar = bWant;
			if (!C.Far) C.Far = AddPatch(ArtMaterial, true);
			C.Far->Show(bWant ? C.In().Far : nullptr, bWant ? C.In().Origin : FVector::ZeroVector);
		}
		for (; C.Next < RV_PIECES && FPlatformTime::Seconds() - Start < (bHurry ? 0.012 : 0.001); C.Next++)
		{
			const int32 k = C.Next;
			FRvHomeCell::FPart* Part = C.Parts.Find(k);
			const TArray<FTransform>& Where = C.In().Where[k];
			if (Levels[k] > C.Level || Where.IsEmpty() || (C.bPlain && Small[k]) || (C.Level == 1 && C.In().Far && RvFar(k)))
			{
				if (!Part) continue;
				Part->Component->ClearInstances();
				See(Part->Component, 0);
				SparePieces.FindOrAdd(k).Add(Part->Component);
				C.Parts.Remove(k);
				continue;
			}
			if (Part && Leafy[k] && Part->Component->GetStaticMesh() != HomeMesh(C, k)) Part->Component->SetStaticMesh(HomeMesh(C, k)); // Another level can have other trees.
			if (Part && Part->Version == C.Version) continue;
			if (!Part)
			{
				TArray<UInstancedStaticMeshComponent*>& Spares = SparePieces.FindOrAdd(k);
				UInstancedStaticMeshComponent* New = Spares.Num() ? Spares.Pop(EAllowShrinking::No) : nullptr;
				if (!New)
				{
					New = AddInstances(HomeMesh(C, k), {});
					New->SetNumCustomDataFloats(4);
					if (k >= art::piece::COUNT && RvOwnSize(k).High < 0.7) New->SetCullDistances(130000, 160000); // A track of an add-on ends where the sleepers of the game do.
				}
				else if (Leafy[k] && New->GetStaticMesh() != HomeMesh(C, k)) New->SetStaticMesh(HomeMesh(C, k));
				Part = &C.Parts.Add(k, {New, 0});
			}
			Part->Version = C.Version;
			RvCheckPlaces(Part->Component, Where);
			if (OnlyChanges(Part->Component, Where, &C.In().Tint[k])) continue;
			Part->Component->ClearInstances();
			Part->Component->AddInstances(Where, false, true, false);
			Part->Component->SetCustomData(0, Where.Num() - 1, C.In().Tint[k], true);
		}
		if (C.Next < RV_PIECES) NotYet(ERvPart::Homes);
	}
	Slow.Part(TEXT("changes"));
	if (BusyHomes > 0) NotYet(ERvPart::Homes);
}

/** Makes roads and tracks on worker threads, and shows them when they are ready. */
void ARvWorld::UpdateLines()
{
	/* Bays beside a lane change the pavement of their road. */
	if (Moment->Layout != LaysOf)
	{
		LaysOf = Moment->Layout;
		TArray<FRvLay> Now;
		if (LaysOf) for (const auto& [Id, B] : LaysOf->berths) if (B.Lay()) Now.Add({B.edge, (B.from + B.to) / 2, int32(B.side)});
		for (const TArray<FRvLay>* List : {&Lays, &Now}) for (const FRvLay& L : *List)
		{
			if ((List == &Lays ? Now : Lays).Contains(L)) continue;
			for (auto& [Key, C] : LineCells) if (C.Edges.Contains(L.Edge)) C.Wanted++;
		}
		Lays = MoveTemp(Now);
	}
	/* A village that becomes a town, or a town that becomes a city, gets its dust, lawns and squares: see RvDustAt and RvFolkAt. Not the other way round, or a town with about 1000 people would be made again and again. */
	if (Moment->Towns != TownsOf && Moment->Towns)
	{
		TownsOf = Moment->Towns;
		for (const TownSpot& S : *TownsOf)
		{
			const int32 Is = S.people < 1000 ? 0 : S.people < 4000 ? 1 : 2;
			int32* Was = GrownTo.Find(S.id);
			if (!Was) { GrownTo.Add(S.id, Is); continue; }
			if (Is <= *Was) continue;
			*Was = Is;
			auto Near = [&](int32 Key) { const Vec2 Mid{(Key % 125 + 0.5) * LINES - REGION_HALF, (Key / 125 + 0.5) * LINES - REGION_HALF}; return (Mid - S.centre).Length() < S.radius + 120 + LINES * 0.71; };
			for (auto& [Key, C] : LineCells) if (Near(Key)) C.Wanted++;
			for (auto& [Key, C] : HomeCells) if (Near(Key)) C.Wanted++;
		}
	}
	FRvLines Done;
	const double Start = FPlatformTime::Seconds();
	while (FPlatformTime::Seconds() - Start < 0.0015 && Laid->Dequeue(Done))
	{
		BusyLines--;
		GRvLinesMade++;
		FRvLineCell& C = LineCells[Done.Cell];
		C.bBusy = false;
		UMaterialInterface* Materials[] = {RoadMaterial, PavementMaterial, PavementMaterial, BallastMaterial, RailMaterial, VergeMaterial, ShoulderMaterial};
		for (int32 k = 0; k < RvParts; k++)
		{
			if (!C.Parts[k] && !Done.Parts[k]) continue;
			if (!C.Parts[k]) { C.Parts[k] = AddPatch(Materials[k], k == RvDeck); if (k == RvDeck && !bDeckAnew) KeepShadow(C.Parts[k], EShadowCacheInvalidationBehavior::Rigid); } // The low bank of a track throws no shadow: from far away that was a hard dark line.
			if (Done.Parts[k]) Done.Parts[k]->Upload();
			C.Parts[k]->Show(Done.Parts[k], Done.Origin);
		}
		auto Place = [&](TObjectPtr<UInstancedStaticMeshComponent>& Part, UStaticMesh* Mesh, const TArray<FTransform>& Where) {
			if (!Part && Where.IsEmpty()) return;
			if (!Part) Part = AddInstances(Mesh, {});
			RvCheckPlaces(Part, Where);
			if (OnlyChanges(Part, Where, nullptr)) return;
			Part->ClearInstances();
			Part->AddInstances(Where, false, true, false);
		};
		const bool bNew = !C.Sleepers;
		Place(C.Sleepers, SleeperMesh, Done.Sleepers);
		if (bNew && C.Sleepers) C.Sleepers->SetCullDistances(130000, 160000);
	}
	for (auto& [Key, C] : LineCells)
	{
		if (C.bBusy || C.Asked == C.Wanted || BusyLines >= (bHurry ? 48 : 12)) continue;
		C.Asked = C.Wanted;
		C.bBusy = true;
		BusyLines++;
		const FVector Origin(((Key % 125 + 0.5) * LINES - REGION_HALF) * 100, ((Key / 125 + 0.5) * LINES - REGION_HALF) * 100, 0);
		UE::Tasks::Launch(TEXT("RvLines"), [Shared = Shared, Laid = Laid, Net = ShownNet, Key, Version = C.Wanted, Origin, Edges = C.Edges.Array(), Nodes = C.Nodes.Array(), Lays = Lays, Towns = Moment ? Moment->Towns : nullptr] {
			FRvReading May(*Shared);
			if (!May) return;
			FRvLines L = MakeLines(Shared->World->land, *Net, Edges, Nodes, Origin, Lays, Towns.get());
			L.Cell = Key;
			L.Version = Version;
			Laid->Enqueue(MoveTemp(L));
		}, UE::Tasks::ETaskPriority::BackgroundHigh);
	}
	if (BusyLines > 0) NotYet(ERvPart::Lines);
}

void ARvWorld::WantPlan(const Draft* Draft, const std::vector<rv::Draft>* More)
{
	if (Draft) { Drawing = *Draft; if (More) DrawingMore = *More; else DrawingMore.clear(); return; }
	Drawing.Reset();
	DrawingMore.clear();
	Planned.Reset();
	Preview.Reset();
}

void ARvWorld::WantMark(uint32 Edge)
{
	const rv::Edge* E = ShownNet ? ShownNet->GetEdge(Edge) : nullptr;
	if (!E) Edge = 0;
	if (Marked == Edge) return;
	Marked = Edge;
	Mark = E ? MakeMark(*E) : nullptr;
}

static TSharedPtr<FRvPreview> FreshOf(const rvui::Preview& Seen, const Terrain& Land) { return Seen.shown && Seen.after && !Seen.edges.empty() ? MakeFresh(*Seen.after, Seen.edges, Land, Seen.ok, Seen.lacks > 0, Seen.beyond) : nullptr; }
void ARvWorld::WantFresh(const rvui::Preview* Seen) { Fresh = Seen ? FreshOf(*Seen, Shared->World->land) : nullptr; }

void ARvWorld::Ponder(uint32 Turn, std::function<rvui::Preview(const Terrain&)> Work)
{
	if (bPondering) { NextTurn = Turn; NextPonder = MoveTemp(Work); return; }
	bPondering = true;
	UE::Tasks::Launch(TEXT("RvPonder"), [Shared = Shared, Out = Ponderings, Turn, Work = MoveTemp(Work)] {
		TSharedPtr<FPondered> Done = MakeShared<FPondered>();
		Done->Turn = Turn;
		if (const FRvReading May(*Shared); May) { Done->Seen = Work(Shared->World->land); Done->Look = FreshOf(Done->Seen, Shared->World->land); }
		Out->Enqueue(MoveTemp(Done));
	}, UE::Tasks::ETaskPriority::High);
}
void ARvWorld::Pondered(uint32 Turn, rvui::Preview& Seen)
{
	TSharedPtr<FPondered> Done;
	while (Ponderings->Dequeue(Done))
	{
		bPondering = false;
		if (Done->Turn != Turn) continue; // Of a tool that went away.
		Seen = MoveTemp(Done->Seen);
		Fresh = MoveTemp(Done->Look);
	}
	if (bPondering || !NextPonder) return;
	auto Work = MoveTemp(NextPonder);
	NextPonder = nullptr;
	if (NextTurn == Turn) Ponder(Turn, MoveTemp(Work));
}

/** Plans on a worker thread. When the mouse moves faster than that, only the newest place counts. */
void ARvWorld::UpdatePreview()
{
	FPlanned Done;
	while (Thought->Dequeue(Done))
	{
		bPlanning = false;
		if (!Drawing) continue;
		Preview = Done.Preview;
		Planned = Preview->Plan.draft;
		PlannedMore = Preview->More;
	}
	if (Drawing && !bPlanning && (!Planned || !(*Planned == *Drawing) || !(PlannedMore == DrawingMore) || PlannedChanges != Changes || Preview->bShort != (Preview->Plan.ok && Moment->Purse.Lacks(Preview->Plan.cost) > 0)))
	{
		bPlanning = true;
		PlannedChanges = Changes;
		UE::Tasks::Launch(TEXT("RvPlan"), [Shared = Shared, Thought = Thought, Now = Moment, Draft = *Drawing, More = DrawingMore] {
			const FRvReading May(*Shared);
			if (May) Thought->Enqueue(FPlanned{MakePreview(Shared->World->land, *Now->Net, *Now->Houses, Draft, Now->Around.get(), More, Now->Purse, Now->Trees.get())});
		}, UE::Tasks::ETaskPriority::High);
	}
	const TSharedPtr<FRvPreview> Now = Drawing ? Preview : HasFresh() ? Fresh : Wished ? (Answered ? Answered->Look : nullptr) : Mark;
	if (Now && Now->Mesh && !Now->bUploaded) { Now->Mesh->Upload(); Now->bUploaded = true; }
	const TSharedPtr<FRvGpuMesh> Mesh = Now ? Now->Mesh : nullptr;
	if (PreviewPart->Mesh != Mesh) PreviewPart->Show(Mesh, Now ? Now->Origin : FVector::ZeroVector);
}

/** How much this is a town of the desert. The map only knows a town as it began, so around a grown one the valley stayed green between the houses (45). */
static float SandAt(const TMap<uint32, FVector>* Sands, const Vec2& P, const Cover& C)
{
	double Most = 0;
	if (Sands) for (const auto& [Id, S] : *Sands) Most = FMath::Max(Most, 1 - FMath::SmoothStep(0.88, 1.08, (P - Vec2{S.X, S.Y}).Length() / S.Z));
	return float(Most * (1 - FMath::SmoothStep(0.0, 0.12, double(C.jungle - C.desert))));
}

/** Makes one piece of land. Runs on a worker thread. */
static TSharedPtr<FRvGpuMesh> MakeLand(const FRvShared& Shared, const Network* Net, int32 X, int32 Y, int32 Size, int32 Grid, const TMap<uint32, FVector>* Sands)
{
	TMap<uint32, FVector> Close;
	if (Sands) for (const auto& [Id, S] : *Sands) if (S.X + S.Z * 1.1 > X && S.Y + S.Z * 1.1 > Y && S.X - S.Z * 1.1 < X + Size && S.Y - S.Z * 1.1 < Y + Size) Close.Add(Id, S);
	const Terrain& Land = Shared.World->land;
	const int32 Step = Size / Grid, N = Grid + 1, W = N + 2;
	/* Beyond the edge of the map the land goes on, only to look at. */
	auto Outside = [Map = Land.Map(), Reach = Land.Reach()](double Px, double Py) { return Map && (FMath::Abs(Px) > Reach.x + MapPlan::EDGE || FMath::Abs(Py) > Reach.y + MapPlan::EDGE); };
	TArray<float> H;
	H.SetNumUninitialized(W * W);
	for (int32 j = 0; j < W; j++) for (int32 i = 0; i < W; i++)
	{
		const int32 Px = X + (i - 1) * Step, Py = Y + (j - 1) * Step;
		H[j * W + i] = Outside(Px, Py) ? float(Land.Map()->Outland(Px, Py)) : Land.Sample(Px, Py);
	}
	FRvMesh M;
	const int32 Count = N * N + 4 * N;
	M.Positions.SetNumUninitialized(Count); M.Normals.SetNumUninitialized(Count); M.UVs.SetNumZeroed(Count); M.Colours.SetNumUninitialized(Count); M.More.SetNumUninitialized(Count);
	const float Half = Size * 50.f;
	for (int32 j = 0; j < N; j++) for (int32 i = 0; i < N; i++)
	{
		const float* P = &H[(j + 1) * W + i + 1];
		const int32 K = j * N + i;
		M.Positions[K] = FVector3f(i * Step * 100.f - Half, j * Step * 100.f - Half, *P * 100);
		M.Normals[K] = FVector3f(P[-1] - P[1], P[-W] - P[W], 2.f * Step).GetUnsafeNormal();
		const Vec2 At{double(X + i * Step), double(Y + j * Step)};
		const bool bOut = Outside(At.x, At.y);
		Cover C = Land.CoverAt(At.x, At.y, *P); // Beyond the edge the map makes ground of its own.
		if (bOut) C.town = 0; // No houses stand there, and no rivers run.
		else if (!Close.IsEmpty()) C.town = FMath::Max(C.town, SandAt(&Close, At, C));
		M.Colours[K] = Pack(C);
		M.UVs[K] = FVector2f(C.jungle, bOut ? 0.f : float(1 - FMath::SmoothStep(8.0, 70.0, Land.RiverDistance(At.x, At.y))));
		M.More[K] = FVector4f(C.rock, C.marsh, C.snow, C.desert);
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
			M.UVs[To] = M.UVs[From];
			M.More[To] = M.More[From];
		}
	};
	Skirt(0, 0, 1); Skirt(1, Grid * N, 1); Skirt(2, 0, N); Skirt(3, Grid, N);
	M.Box.Min.Z -= Deep;
	/* A tunnel needs a hole. The land in front of its wall lies low and the land behind it high, and the steep part between them goes away. */
	if (Net && Step <= 4) for (const FRvPortal& P : PortalsIn(*Net, {X - 16.0, Y - 16.0}, {X + Size + 16.0, Y + Size + 16.0}))
	{
		using EKind = art::TunnelArt::Kind;
		const double Half = art::TunnelHalf(P.Kind) + 0.35 + (P.Kind == EKind::Double ? (P.Between - 5) / 2 : 0), Wall = P.Kind == EKind::Road ? 10.1 : P.Kind == EKind::Double ? 8.2 : 5.6, High = art::TunnelHigh(P.Kind) + 1.1;
		TArray<uint8> Side;
		bool bAny = false;
		const Vec2 Left = P.In.Left();
		auto Across = [&](int32 K) { return (Vec2(X + (K % N) * Step, Y + (K / N) * Step) - P.P.XY()).Dot(Left); };
		Side.SetNumZeroed(N * N);
		for (int32 K = 0; K < N * N; K++)
		{
			const double In = (Vec2(X + (K % N) * Step, Y + (K / N) * Step) - P.P.XY()).Dot(P.In), Off = FMath::Abs(Across(K));
			if (Off > Wall || In < -1.5 * Step || In > 6 + Step) continue;
			float& Z = M.Positions[K].Z;
			bAny = true;
			if (In < 1.3) { Side[K] = 1; Z = FMath::Min(Z, float(P.P.z * 100 - 35)); }
			else { Side[K] = 2; Z = FMath::Max(Z, float((P.P.z + High) * 100)); }
			M.Box += M.Positions[K];
		}
		if (!bAny) continue;
		if (M.Indices.IsEmpty()) M.Indices = Shared.Corners;
		for (int32 i = M.Indices.Num() - 3; i >= 0; i -= 3)
		{
			const uint32* T = &M.Indices[i];
			if (T[0] >= uint32(N * N) || T[1] >= uint32(N * N) || T[2] >= uint32(N * N)) continue;
			const int32 Sides = Side[T[0]] | Side[T[1]] | Side[T[2]];
			if (Sides == 3 && FMath::Min3(FMath::Abs(Across(T[0])), FMath::Abs(Across(T[1])), FMath::Abs(Across(T[2]))) < Half) M.Indices.RemoveAt(i, 3, EAllowShrinking::No);
		}
	}
	/* A lock brings its own walls and floor, so the land has a hole there. Its paving hides the edge. */
	if (Net && Step <= 8) for (uint32_t Id : Net->Near(X - 70.0, Y - 70.0, X + Size + 70.0, Y + Size + 70.0))
	{
		const Edge& E = *Net->GetEdge(Id);
		if (E.kind == Kind::Canal) for (const Lock& L : E.locks)
		{
			const Vec2 Middle = E.path.At(L.s), Way = E.path.Direction(L.s), Left = Way.Left();
			TBitArray<> In(false, N * N);
			bool bAny = false;
			for (int32 K = 0; K < N * N; K++)
			{
				const Vec2 D = Vec2(X + (K % N) * Step, Y + (K / N) * Step) - Middle;
				const double Along = FMath::Abs(D.Dot(Way)), Off = FMath::Abs(D.Dot(Left));
				/* The hole that the model asks for: 6.7 m to each side, and at the ends wider, to 10 m. Points just inside it move onto its edge: then the hole has the same shape however coarse the land is. */
				const double Wide = Along < 52 ? 6.7 : 6.7 + (Along - 52) * 1.1;
				if (Along < 55 && Off < Wide)
				{
					In[K] = true; bAny = true;
					const double Sideways = Wide - Off, Lengthways = 55 - Along;
					if (FMath::Min(Sideways, Lengthways) < 1.5 * Step)
					{
						const double SignOff = D.Dot(Left) < 0 ? -1 : 1, SignAlong = D.Dot(Way) < 0 ? -1 : 1;
						const Vec2 To = Sideways <= Lengthways ? Middle + Way * D.Dot(Way) + Left * (SignOff * Wide) : Middle + Way * (SignAlong * 55) + Left * D.Dot(Left);
						const FVector3f Old = M.Positions[K];
						M.Positions[K] = FVector3f(Old.X + float((To.x - (X + (K % N) * Step)) * 100), Old.Y + float((To.y - (Y + (K / N) * Step)) * 100), float(Land.Height(To.x, To.y) * 100 - 6) + (Old.Z - float(Land.Height(X + (K % N) * Step, Y + (K / N) * Step) * 100)));
					}
				}
				else if (Along < 52 && Off < 9.3) M.Positions[K].Z -= 6; // Just below the paving, so that its edge is straight.
			}
			if (!bAny) continue;
			if (M.Indices.IsEmpty()) M.Indices = Shared.Corners;
			for (int32 i = M.Indices.Num() - 3; i >= 0; i -= 3)
			{
				const uint32* T = &M.Indices[i];
				if (T[0] >= uint32(N * N) || T[1] >= uint32(N * N) || T[2] >= uint32(N * N)) continue;
				if (In[T[0]] && In[T[1]] && In[T[2]]) M.Indices.RemoveAt(i, 3, EAllowShrinking::No);
			}
		}
	}
	return FRvGpuMesh::Make(M, M.Indices.Num() ? nullptr : Shared.Grid);
}

bool ARvWorld::WantsDetail(const FRvNode& Node) const
{
	if (Node.Size <= GridSize) return false;
	/* The whole map always has a point each 32 m, so rivers stay whole from above and a jump never shows bare land. Beyond it there are no rivers: a point each 128 m is enough, and more when the camera is near. */
	const bool bBeyond = Node.X >= LandHalf.x || Node.Y >= LandHalf.y || Node.X + Node.Size <= -LandHalf.x || Node.Y + Node.Size <= -LandHalf.y;
	if (Node.Size > (bBeyond ? 8192 : 2048)) return true;
	/* Look a little ahead, so detail is ready when the camera gets there. */
	double Best = 1e18;
	for (double T : {0.0, 0.6})
	{
		const FVector V = ViewPoint + ViewSpeed * T;
		const double DX = FMath::Max3(Node.X - V.X, 0.0, V.X - (Node.X + Node.Size)), DY = FMath::Max3(Node.Y - V.Y, 0.0, V.Y - (Node.Y + Node.Size));
		const double DZ = V.Z - Shared->World->land.Height(FMath::Clamp(V.X, -15999.0, 15998.0), FMath::Clamp(V.Y, -15999.0, 15998.0));
		Best = FMath::Min(Best, DX * DX + DY * DY + DZ * DZ);
	}
	for (const FVector& E : MoreEyes)
	{
		const double DX = FMath::Max3(Node.X - E.X, 0.0, E.X - (Node.X + Node.Size)), DY = FMath::Max3(Node.Y - E.Y, 0.0, E.Y - (Node.Y + Node.Size));
		Best = FMath::Min(Best, 4 * (DX * DX + DY * DY)); // Their pictures are small, so they need half as much.
	}
	return Best < FMath::Square(CVarDetail.GetValueOnGameThread() * Node.Size);
}

void ARvWorld::Split(int32 Index)
{
	const double Seconds = FPlatformTime::Seconds();
	const FRvNode Parent = Nodes[Index];
	const int32 Half = Parent.Size / 2;
	for (int32 k = 0; k < 4; k++)
	{
		FRvNode Child{Parent.X + (k & 1) * Half, Parent.Y + (k >> 1) * Half, Half};
		Child.Seen = Frame; Child.SeenAt = Seconds;
		Nodes[Index].Child[k] = Nodes.Add(Child);
	}
}

void ARvWorld::Ask(int32 Index)
{
	FRvNode& Node = Nodes[Index];
	Node.Seen = Frame; Node.SeenAt = FPlatformTime::Seconds();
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
	bool bDeeper = bShow && bChildren && (bDetail || !Nodes[Index].Mesh);
	/* After a jump hundreds of pieces want to change at once. What does not fit in the time of this frame stays as it was, and is changed in the next ones. Large pieces come back
	   one step at a time, so that no single change takes hundreds of small ones away. What was not on the screen before is always drawn, or there would be a hole. */
	if (bShow && Nodes[Index].Mesh)
	{
		if (bDeeper && !Nodes[Index].bDeep && FPlatformTime::Seconds() > LandUntil) { bDeeper = false; NotYet(ERvPart::Land); }
		else if (!bDeeper && bChildren && Nodes[Index].bDeep && LandUntil < 1e300)
		{
			bool bSteps = false;
			for (int32 Child : Nodes[Index].Child) bSteps |= Nodes[Child].bDeep;
			if (bSteps || FPlatformTime::Seconds() > LandUntil) { bDeeper = true; NotYet(ERvPart::Land); }
		}
	}
	Nodes[Index].bDeep = bDeeper;
	if (bDetail && !bChildren) NotYet(ERvPart::Land);
	const int32 Children[4] = {Nodes[Index].Child[0], Nodes[Index].Child[1], Nodes[Index].Child[2], Nodes[Index].Child[3]};
	if (Children[0] >= 0) for (int32 Child : Children)
	{
		if (bDeeper) Visit(Child, true, Now);
		else if (Nodes[Child].Component || Nodes[Child].bDeep || (bDetail && Nodes[Child].Child[0] >= 0)) Visit(Child, false, Now); // What was shown goes, and what will be shown is asked for. The rest rests, or a long game would look at the whole map in each frame.
	}

	FRvNode& Node = Nodes[Index];
	const bool bDraw = bShow && !bDeeper && Node.Mesh;
	if (bDraw)
	{
		if (!Node.Component)
		{
			/* Always a new one. A used one kept the engine's memory of being hidden, and was then left out for one frame: a square of water flashed where land should be. */
			{
				Node.Component = NewObject<URvPatchComponent>(this);
				Node.Component->SetupAttachment(RootComponent);
				Node.Component->SetMaterial(0, LandMaterial);
				Node.Component->RegisterComponent();
				Kept.Add(Node.Component);
				GRvLandShown++;
			}
		}
		if (Node.Component->Mesh != Node.Mesh) Node.Component->Show(Node.Mesh, FVector(Node.X + Node.Size / 2, Node.Y + Node.Size / 2, 0) * 100);
	}
	else if (Node.Component)
	{
		Kept.RemoveSingleSwap(Node.Component);
		Node.Component->DestroyComponent();
		Node.Component = nullptr;
		GRvLandShown++;
	}
}

/** Towns of the desert stand on sand as far as their houses go: see M_Land. A town that grew by a tenth gets its land made again, not one house at a time. */
void ARvWorld::PaintTowns()
{
	/* For measuring: -RvSandAgain=5 makes the land of the nearest desert town again every 5 seconds. In play a town takes many years to grow by a tenth. */
	static const double Again = [] { double S = 0; FParse::Value(FCommandLine::Get(), TEXT("RvSandAgain="), S); return S; }();
	if (static double Last = 0; Again > 0 && Sands && !Sands->IsEmpty() && FPlatformTime::Seconds() - Last > Again)
	{
		Last = FPlatformTime::Seconds();
		TMap<uint32, FVector> Rest = *Sands;
		uint32 Nearest = 0;
		double Best = 1e18;
		for (const auto& [Id, At] : Rest) if (const double D = FVector::DistSquared2D(At, ViewPoint); D < Best) { Best = D; Nearest = Id; }
		RvSlowSay(FString::Printf(TEXT("-RvSandAgain: the land of a town of %.0f m, %.0f m away"), Rest[Nearest].Z, FMath::Sqrt(Best)));
		Rest.Remove(Nearest);
		Sands = MakeShared<const TMap<uint32, FVector>, ESPMode::ThreadSafe>(MoveTemp(Rest));
		SandsOf.reset();
	}
	if (!Moment || !Moment->Towns || Moment->Towns == SandsOf) return;
	SandsOf = Moment->Towns;
	if (RvClimeOf(Moment->Map.get()) != art::Clime::Hot) return;
	TMap<uint32, FVector> Now = Sands ? *Sands : TMap<uint32, FVector>();
	TArray<LandRect> Grown;
	for (const TownSpot& S : *SandsOf)
	{
		const FVector* Was = Now.Find(S.id);
		if (S.radius < 1 || (Was && S.radius < Was->Z * 1.1)) continue;
		Now.Add(S.id, FVector(S.centre.x, S.centre.y, S.radius));
		const int32 R = FMath::CeilToInt32(S.radius * 1.1), Cx = FMath::RoundToInt32(S.centre.x), Cy = FMath::RoundToInt32(S.centre.y);
		Grown.Add({Cx - R, Cy - R, Cx + R, Cy + R});
	}
	if (Grown.IsEmpty()) return;
	Sands = MakeShared<const TMap<uint32, FVector>, ESPMode::ThreadSafe>(MoveTemp(Now));
	for (const LandRect& Rect : Grown)
	{
		Touch(0, Rect);
		for (FRvTuft& T : Tufts) if (T.Cell.X != MAX_int32 && T.Cell.X * 32 <= Rect.x1 && T.Cell.Y * 32 <= Rect.y1 && T.Cell.X * 32 + 32 >= Rect.x0 && T.Cell.Y * 32 + 32 >= Rect.y0) T.Wanted++;
	}
}

void ARvWorld::UpdateLand()
{
	const double Now = FPlatformTime::Seconds();
	FRvSlow Slow(TEXT("land"));
	PaintTowns();
	FRvMade Done;
	int32 Uploads = 0;
	/* -RvNoLandLimit: as before version 34, everything at once. */
	static const bool bLimit = !FParse::Param(FCommandLine::Get(), TEXT("RvNoLandLimit"));
	const double Most = LandMs / 1000;
	while (Uploads < 24 && (!bLimit || !Uploads || FPlatformTime::Seconds() - Now < Most * 0.4) && Made->Dequeue(Done))
	{
		Busy--;
		FRvNode& Node = Nodes[Done.Node];
		if (Done.Version < Node.Made) continue;
		Node.Made = Done.Version;
		Node.Mesh = Done.Mesh;
		Node.Mesh->Upload();
		Uploads++; GRvLandMade++;
	}
	bComplete = true; Lacks = 0;
	Asking.Reset();
	Slow.Part(TEXT("new pieces"));
	LandUntil = bLimit ? FMath::Max(Now + Most, FPlatformTime::Seconds() + Most * 0.5) : 1e301;
	Visit(0, true, Now);
	/* Forget pieces that nobody needed for a while: a few looks in each frame, round and round. Each piece is 160 kB on the graphics card, and one that is wanted again is made anew. By time: 1,200 frames were 15 seconds of a fast flight at Ultra, 1.5 GB. */
	static const bool bLong = FParse::Param(FCommandLine::Get(), TEXT("RvKeepLand"));
	for (int32 i = 0; i < 256; i++)
	{
		FRvNode& Node = Nodes[ForgetNext = (ForgetNext + 1) % Nodes.Num()];
		if (Node.Mesh && !Node.Component && !Node.bDeep && Node.Size < 2048 && (bLong ? Frame - Node.Seen > 1200 : Now - Node.SeenAt > 3) && Node.Made == Node.Asked) { Node.Mesh = nullptr; Node.Asked = Node.Made = 0; }
	}
	Slow.Part(TEXT("changes"));
	/* Edited land first, then the largest pieces, then the nearest. */
	auto Order = [&](const FRvNode& N) { return double(N.Made > 0 ? -1e9 : 0) - N.Size * 1000.0 + (FVector2D(N.X + N.Size / 2, N.Y + N.Size / 2) - FVector2D(ViewPoint)).Size(); };
	const int32 Room = 48 - Busy;
	if (Asking.Num() > Room) Algo::Sort(Asking, [&](int32 A, int32 B) { return Order(Nodes[A]) < Order(Nodes[B]); });
	int32 Started = 0;
	for (int32 Index : Asking)
	{
		FRvNode& Node = Nodes[Index];
		if (Started >= Room) { NotYet(ERvPart::Land); break; }
		if (Node.Asked == Node.Wanted) continue;
		Node.Asked = Node.Wanted;
		Started++; Busy++;
		UE::Tasks::Launch(TEXT("RvLand"), [Shared = Shared, Made = Made, Net = ShownNet, Sands = Sands, Index, Version = Node.Wanted, X = Node.X, Y = Node.Y, Size = Node.Size] {
			const FRvReading May(*Shared);
			if (May) Made->Enqueue(FRvMade{Index, Version, MakeLand(*Shared, Net.get(), X, Y, Size, GridSize, Sands.Get())});
		}, UE::Tasks::ETaskPriority::BackgroundHigh);
	}
	if (Busy > 0) NotYet(ERvPart::Land);
}

void ARvWorld::Touch(int32 Index, const LandRect& Rect)
{
	FRvNode& Node = Nodes[Index];
	const int32 Edge = Node.Size / GridSize;
	if (Node.X - Edge > Rect.x1 || Node.Y - Edge > Rect.y1 || Node.X + Node.Size + Edge < Rect.x0 || Node.Y + Node.Size + Edge < Rect.y0) return;
	Node.Wanted++;
	if (!Node.Component && !Node.bDeep && Frame - Node.Seen > 1) Node.Mesh = nullptr; // Nobody sees it, so it is not made again now. Without this the old land would be there for a moment when somebody comes back.
	if (Node.Child[0] >= 0) for (int32 Child : Node.Child) Touch(Child, Rect);
}

void ARvWorld::TouchTiles(const std::vector<int>& Tiles)
{
	if (!Tiles.empty()) Changes++;
	for (int Tile : Tiles)
	{
		const LandRect Rect = TileRect(Tile);
		Touch(0, Rect);
		/* Trees keep some distance from roads, so look a little further. */
		for (int32 y = (Rect.y0 - 40 + ROOT / 2) / CELL; y <= (Rect.y1 + 40 + ROOT / 2) / CELL; y++)
			for (int32 x = (Rect.x0 - 40 + ROOT / 2) / CELL; x <= (Rect.x1 + 40 + ROOT / 2) / CELL; x++) if (FRvCell* C = Cells.Find(y * CELLS + x)) C->Wanted++;
		/* The worn strip beside a line lies on the land. */
		for (int32 Cell : TSet<int32>{LineCell({double(Rect.x0), double(Rect.y0)}), LineCell({double(Rect.x1), double(Rect.y0)}), LineCell({double(Rect.x0), double(Rect.y1)}), LineCell({double(Rect.x1), double(Rect.y1)})})
			if (FRvLineCell* C = LineCells.Find(Cell)) C->Wanted++;
		for (FRvTuft& T : Tufts) if (T.Cell.X != MAX_int32 && T.Cell.X * 32 <= Rect.x1 && T.Cell.Y * 32 <= Rect.y1 && T.Cell.X * 32 + 32 >= Rect.x0 && T.Cell.Y * 32 + 32 >= Rect.y0) T.Wanted++;
		/* The pillars of bridges stand on the ground. */
		for (uint32_t Id : ShownNet->Near(Rect.x0, Rect.y0, Rect.x1, Rect.y1))
		{
			const Edge& E = *ShownNet->GetEdge(Id);
			if (std::find(E.bridge.begin(), E.bridge.end(), 1) != E.bridge.end()) HomeCells.FindOrAdd(LineCell(E.line[E.line.size() / 2])).Wanted++;
		}
		/* Fields lie on the land, and houses stand on it. */
		for (int32 y = -1; y <= 1; y++) for (int32 x = -1; x <= 1; x++)
			if (FRvHomeCell* C = HomeCells.Find(LineCell({Rect.x0 + 32.0 + x * LINES, Rect.y0 + 32.0 + y * LINES}))) if ((x == 0 && y == 0 && C->Houses.IsEmpty()) || C->In().Fields) C->Wanted++;
	}
}

/** Shows a newer moment. */
/** The water of canals, wider rivers and floods in the tiles that changed. */
static void TakeWaters(const World& W, FRvStepped& Out)
{
	for (int Tile : Out.Tiles) Out.Waters.Emplace(Tile, WaterMesh(W.land, Tile));
}

void ARvWorld::ShowWaters(const TArray<TPair<int32, WaterShape>>& Waters)
{
	for (const auto& [Tile, W] : Waters)
	{
		/* Always a new one: a patch that changes its mesh can flash for a frame. */
		if (URvPatchComponent** Old = ExtraWater.Find(Tile)) { Kept.RemoveSingleSwap(*Old); (*Old)->DestroyComponent(); ExtraWater.Remove(Tile); }
		if (W.indices.empty()) continue;
		const LandRect Rect = TileRect(Tile);
		const FVector From(Rect.x0, Rect.y0, 0);
		static const bool bTell = FParse::Param(FCommandLine::Get(), TEXT("RvWaterLog"));
		if (bTell)
		{
			FBox Box(ForceInit);
			for (const Vec3& P : W.points) Box += FVector(P.x, P.y, P.z);
			const FVector C = Box.GetCenter();
			UE_LOG(LogTemp, Display, TEXT("Riverfold water: tile %d at %d %d, %d points, x %.0f..%.0f y %.0f..%.0f z %.2f..%.2f, ground in its middle %.2f, map water there %.2f"), Tile, Rect.x0, Rect.y0, int32(W.points.size()), Box.Min.X, Box.Max.X, Box.Min.Y, Box.Max.Y, Box.Min.Z, Box.Max.Z,
				Shared->World->land.Height(C.X, C.Y), Shared->World->land.Water(C.X, C.Y));
		}
		FRvMesh M;
		for (size_t i = 0; i < W.points.size(); i++)
		{
			const FVector3f P(Cm(W.points[i]) - From * 100);
			M.Positions.Add(P); M.Normals.Add(FVector3f(0, 0, 1)); M.UVs.Add(i < W.flow.size() ? FVector2f(W.flow[i].x, W.flow[i].y) : FVector2f::ZeroVector); M.Colours.Add(FColor::White); M.Box += P;
		}
		for (size_t i = 0; i + 2 < W.indices.size(); i += 3) M.Indices.Append({W.indices[i], W.indices[i + 2], W.indices[i + 1]});
		TSharedPtr<FRvGpuMesh> Gpu = FRvGpuMesh::Make(M, nullptr);
		Gpu->Upload();
		URvPatchComponent* C = AddPatch(RiverMaterial, false);
		C->Show(Gpu, From * 100);
		ExtraWater.Add(Tile, C);
	}
}

/** A strip of water on each aqueduct. Made again when the network changes: there are only a few. */
void ARvWorld::ShowAqueducts()
{
	for (URvPatchComponent* C : BridgeWater) { Kept.RemoveSingleSwap(C); C->DestroyComponent(); }
	BridgeWater.Reset();
	if (!ShownNet) return;
	for (const EdgePtr& E : ShownNet->edges)
	{
		if (!E || E->kind != Kind::Canal) continue;
		const int32 Count = int32(E->bridge.size());
		for (int32 i = 0; i < Count; i++)
		{
			if (E->bridge[i] != uint8(Bed::Bridge)) continue;
			int32 End = i;
			while (End + 1 < Count && E->bridge[End + 1] == uint8(Bed::Bridge)) End++;
			const double From = FMath::Max(0.0, (i - 1.0) * E->Spacing()), To = FMath::Min(E->Length(), (End + 1.0) * E->Spacing());
			const Vec2 First = E->path.At(From);
			const FVector Origin(First.x, First.y, 0);
			FRvMesh M;
			const int32 Parts = FMath::Max(1, FMath::CeilToInt32((To - From) / 4));
			for (int32 k = 0; k <= Parts; k++)
			{
				const double S = From + (To - From) * k / Parts;
				const Vec2 P = E->path.At(S), D = E->path.Direction(S);
				for (const double Side : {-1.0, 1.0})
				{
					const FVector3f Q((FVector(P.x - D.y * Side * (CANAL_HALF - 0.2), P.y + D.x * Side * (CANAL_HALF - 0.2), E->Z(S)) - Origin) * 100);
					M.Positions.Add(Q); M.Normals.Add(FVector3f(0, 0, 1)); M.UVs.Add(FVector2f::ZeroVector); M.Colours.Add(FColor::White); M.Box += Q;
				}
				if (k == 0) continue;
				const uint32 A = uint32(2 * k - 2);
				M.Indices.Append({A, A + 1, A + 2, A + 1, A + 3, A + 2});
			}
			TSharedPtr<FRvGpuMesh> Gpu = FRvGpuMesh::Make(M, nullptr);
			Gpu->Upload();
			URvPatchComponent* C = AddPatch(RiverMaterial, false);
			C->Show(Gpu, Origin * 100);
			BridgeWater.Add(C);
			i = End;
		}
	}
}

/** The water in a lock that is at work: one flat sheet for each, which rises and falls. */
void ARvWorld::ShowSluices()
{
	for (auto It = LockWater.CreateIterator(); It; ++It)
	{
		if (Moment->Sluices.ContainsByPredicate([&](const FRvSluice& S) { return S.Id == It.Key(); })) continue;
		Kept.RemoveSingleSwap(It.Value());
		It.Value()->DestroyComponent();
		It.RemoveCurrent();
	}
	for (const FRvSluice& S : Moment->Sluices)
	{
		URvPatchComponent* C = LockWater.FindRef(S.Id);
		if (!C)
		{
			if (!Moment->Net) continue;
			const Edge* On = nullptr;
			const Lock* Found = nullptr;
			for (const EdgePtr& E : Moment->Net->edges) if (E && E->kind == Kind::Canal) for (const Lock& L : E->locks) if (L.id == S.Id) { On = E.get(); Found = &L; }
			if (!Found) continue;
			art::LockArt Art;
			const Vec2 Middle = On->path.At(Found->s);
			Art.middle = FrameAt({Middle.x, Middle.y, 0}, On->path.Direction(Found->s));
			Art.before = Found->a; Art.after = Found->b;
			const auto Parts = art::LockWater(Art, 0);
			FRvMesh M;
			for (int32 i = 0; i < 2; i++)
			{
				const int32 First = M.Positions.Num();
				for (const art::V3& Q : Parts[i].corner)
				{
					const FVector3f P(float((Q.x - Middle.x) * 100), float((Q.y - Middle.y) * 100), 0);
					M.Positions.Add(P); M.Normals.Add(FVector3f(0, 0, 1)); M.UVs.Add(FVector2f::ZeroVector); M.Colours.Add(FColor::White); M.Box += P;
				}
				M.Indices.Append({uint32(First), uint32(First + 2), uint32(First + 1), uint32(First), uint32(First + 3), uint32(First + 2)});
			}
			TSharedPtr<FRvGpuMesh> Gpu = FRvGpuMesh::Make(M, nullptr);
			Gpu->Upload();
			C = AddPatch(RiverMaterial, false);
			C->Show(Gpu, FVector(Middle.x, Middle.y, S.Water + 0.03) * 100);
			LockWater.Add(S.Id, C);
		}
		FVector At = C->GetComponentLocation();
		At.Z = (S.Water + 0.03) * 100;
		C->SetWorldLocation(At);
	}
}

void ARvWorld::Adopt(const FRvStepped& Step)
{
	ShowWaters(Step.Waters);
	if (Step.bTurned) { Earlier.Reset(); Boarding = nullptr; CarDoors.Reset(); for (auto& Tick : UiNowTick) Tick = 0; } // Nothing moves from where it was in the other copy.
	else if (Step.Now->Tick != Moment->Tick) Earlier = Moment;
	Moment = Step.Now;
	if (Step.Heard) Hear(*Step.Heard);
	ShowSluices();
	FollowNetwork();
	GRvTiles += int32(Step.Tiles.size());
	TouchTiles(Step.Tiles);
}

/** What the game does in one turn: the next step, and what others did. Runs where the rules run. Without anything new, Now is empty. */
FRvStepped ARvWorld::TakeStep(FRvShared& Shared, URvEvening& Evening, const FRvMoment& Before)
{
	FRvStepped Out;
	World& W = *Shared.World;
	const double T1 = FPlatformTime::Seconds();
	Out.Tiles = Evening.TakeTiles();
	Out.Tiles.insert(Out.Tiles.end(), W.changed.begin(), W.changed.end());
	W.changed.clear();
	const bool bDone = Evening.TakeDone();
	Out.bTurned = Evening.TakeTurned();
	if (W.tick == Before.Tick && !bDone && Out.Tiles.empty()) return Out;
	TakeWaters(W, Out);
	Out.Now = Take(Evening, W, Out.bTurned ? nullptr : &Before, bDone); // In the other copy it may be a year later or earlier.
	const double T2 = FPlatformTime::Seconds();
	if (W.tick / 10 != Before.Tick / 10 && !Evening.Loop().Shows() && !Out.bTurned) Shared.ReadNews(); // What happens behind the menu is no news.
	Listener Ear;
	bool bEars;
	{ FScopeLock Hold(&Shared.EarLock); Ear = Shared.Ear; bEars = Shared.bEars; }
	if (bEars && W.tick != Before.Tick)
	{
		Out.Heard = MakeShared<FRvHeard>();
		Out.Heard->Noted = Shared.Ears.Listen(W, Ear);
		if (W.tick / 4 != Before.Tick / 4) { Out.Heard->Voices = VoicesNear(W, Ear); Out.Heard->Back = BackdropAt(W, Ear); Out.Heard->bVoices = true; }
	}
	const double T3 = FPlatformTime::Seconds();
	if (T3 - T1 > 0.03) RvSlowSay(FString::Printf(TEXT("slow copy: tick %lld, take %.0f ms, news %.0f ms"), int64(W.tick), (T2 - T1) * 1000, (T3 - T2) * 1000));
	return Out;
}

/** The rules work out the next step on another thread, while the picture shows the last one. */
void ARvWorld::StartStep()
{
	if (IsGone() || !Evening->Runs()) return;
	GViewX = float(ViewPoint.X); GViewY = float(ViewPoint.Y);
	/* The GameLoop counts real seconds: at double speed a step takes half as many. */
	/* A guest follows the host, so there only the real time counts, also when a turn brings no step. */
	const double Real = Evening->Now.bGuest ? FMath::Min(Owed, 1.0) : World::STEP / FMath::Max(0.05, Pace());
	Owed = 0;
	Stepping = UE::Tasks::Launch(TEXT("RvStep"), [Shared = Shared, Game = Evening.Get(), Before = Moment, Real] {
		const double T0 = FPlatformTime::Seconds();
		Game->Loop().Update(Real); // Never brings another world: see URvEvening::Runs.
		const double Took = FPlatformTime::Seconds() - T0;
		RvSpent(rvui::Cost::Rules, Took, true);
		const FRvSpend Spend(rvui::Cost::Copy, true);
		if (Took > 0.03) RvSlowSay(FString::Printf(TEXT("slow step: tick %lld, %.0f ms"), int64(Shared->World->tick), Took * 1000));
		return TakeStep(*Shared, *Game, *Before);
	}, UE::Tasks::ETaskPriority::High);
}

const World* ARvWorld::Peek(float Delta, double& Part) const
{
	Part = 0;
	if (!Shared || !Shared->World || !Moment || !Moment->Map) return nullptr;
	/* A step begins early. When it is ready it waits until the picture gets there: until then the world is one step further than Moment. */
	const bool bAhead = Stepping.IsValid();
	if (bAhead && !Stepping.IsCompleted()) return nullptr;
	const double At = (SimTime + FMath::Min(Delta, 0.25f) * ((!bHold || Evening->Now.bOthers) && (bAhead || Evening->Runs()) ? Pace() : 0)) / World::STEP; // As MoveTrains will count in this frame.
	Part = FMath::Min(0.0, At - (bAhead ? 2 : 1));
	return Shared->World;
}

bool ARvWorld::Settle()
{
	if (!Stepping.IsValid()) return false;
	const double Waited = FPlatformTime::Seconds();
	Stepping.Wait();
	if (const double Took = FPlatformTime::Seconds() - Waited; Took > 0.03) { if (RvTellsSlow()) RvSlowSay(FString::Printf(TEXT("waited %.0f ms for a step"), Took * 1000)); else UE_LOG(LogTemp, Display, TEXT("Riverfold waited %.0f ms for a step"), Took * 1000); }
	const uint64 Old = Moment->Tick;
	if (Stepping.GetResult().Now) { const FRvSlow Slow(TEXT("look at a new step")); Adopt(Stepping.GetResult()); }
	Stepping = {};
	Evening->Look();
	/* No new step: a guest waits for the host. The picture stays at the end of the last one. */
	if (Moment->Tick == Old) { SimTime = FMath::Min(SimTime, World::STEP); return false; }
	SimTime -= World::STEP;
	return true;
}

/** In a frame in which no time goes on: in the menu, during a pause, and while a world is made, loaded or fetched. All on the thread of the game, because the world can go here. */
bool ARvWorld::Breathe(float Delta)
{
	Settle();
	{ const FRvSlow Slow(TEXT("turn without a step")); Evening->Loop().Update(Delta); }
	Owed = 0;
	if (!IsGone())
	{
		const uint64 Old = Moment->Tick;
		const FRvStepped Step = TakeStep(*Shared, *Evening, *Moment);
		if (Step.Now) Adopt(Step);
		SimTime = Moment->Tick != Old ? 0 : FMath::Min(SimTime, World::STEP);
	}
	/* Windows about the evening change without the time of the game: a file was written, or somebody came in. */
	if ((SinceSheets += Delta) > 0.3f && !IsGone())
	{
		SinceSheets = 0;
		for (int32 Slot = 0; Slot < RV_PANES; Slot++) if (GUiOpen[Slot] && (GUiAsk[Slot].window == rvui::Window::Saves || GUiAsk[Slot].window == rvui::Window::Tales || GUiAsk[Slot].window == rvui::Window::Lessons || (GUiAsk[Slot].window >= rvui::Window::Play && GUiAsk[Slot].window <= rvui::Window::HouseRules)))
			UiNow[Slot] = MakeSheet(*Evening, *Shared->World, GUiAsk[Slot]);
	}
	Evening->Look();
	if (!IsGone()) return true;
	/* Everything here belongs to a world that has gone. The next one gets a new level. */
	if (!bNext && Evening->Loop().Now()) { bNext = true; UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this))); }
	return false;
}

void ARvWorld::SetPace(double Times)
{
	rvui::Together& Game = Loop().together;
	Game.Pause(Times <= 0);
	if (Times > 0) Game.Speed(FMath::RoundToInt(Times * 100));
	Evening->Look();
}

void ARvWorld::Hurry(int32 Steps)
{
	for (int32 i = 0; i < Steps; i++) { if (!Stepping.IsValid()) StartStep(); Settle(); }
	SimTime = 0;
	Later.Reset(); // Nobody wants to hear all of that at once.
}

FRvDone ARvWorld::Do(const decltype(Command::what)& What)
{
	const double Start = FPlatformTime::Seconds();
	FRvSlow Slow(TEXT("click"));
	Settle(); Slow.Part(TEXT("waits"));
	rvui::GameLoop& Game = Evening->Loop();
	const Command Asked{Game.together.Player(), What, Game.together.Company()};
	RvNoteDeed(Asked);
	const rvui::Together::Answer Answer = Game.Do(Asked); Slow.Part(TEXT("rules"));
	FRvDone R;
	static_cast<Result&>(R) = Answer.result;
	if (!R.ok && !Answer.sent) RvNoteRefused(R.message);
	/* A guest only asks. What came of it is in URvEvening::Answers later, with this number. Until then the player goes on as if it went well. */
	if (Answer.sent) { R.ok = R.bSent = true; R.Number = Answer.number; BrushMs += (FPlatformTime::Seconds() - Start) * 1000; return R; }
	if (R.ok) if (const Sound Made = SoundOf(Asked); Made != Sound::COUNT && Later.Num() < 8) { Noted Once; Once.sound = Made; Once.everywhere = true; Once.loud = 0.8; Later.Add({Once, SoundClock}); }
	auto Now = Take(*Evening, *Shared->World, Moment.Get());
	if (std::holds_alternative<EconomyCommand>(What) || std::holds_alternative<TownCommand>(What))
	{
		/* The window shows the answer at once. */
		auto Copy = MakeShared<FRvMoment, ESPMode::ThreadSafe>(*Now);
		if (Shared->World->Money()) Copy->Books = TakeBooks(*Shared->World);
		Now = Copy;
	}
	Slow.Part(TEXT("copies"));
	Evening->TakeDone();
	FRvStepped Stepped{Now, Evening->TakeTiles()};
	TakeWaters(*Shared->World, Stepped); Slow.Part(TEXT("water"));
	Adopt(Stepped); Slow.Part(TEXT("shows"));
	BrushMs += (FPlatformTime::Seconds() - Start) * 1000;
	if (!(GRvTaste.style == rvui::Style())) R.message = rvui::Written(GRvTaste, R.message); // As the windows write it.
	return R;
}

double ARvWorld::Surface(double X, double Y) const
{
	const Terrain& Land = Shared->World->land;
	X = FMath::Clamp(X, -15999.0, 15998.0); Y = FMath::Clamp(Y, -15999.0, 15998.0);
	const double High = Land.Height(X, Y);
	if (!Land.Map()) return FMath::Max(0.0, High);
	const double Water = Land.Water(X, Y, High);
	return Water == Terrain::NO_WATER ? High : FMath::Max(High, Water);
}

/** Open grass near the place where the player begins, to measure grass from close by. */
Vec2 ARvWorld::Meadow() const
{
	const Terrain& Land = Shared->World->land;
	for (int32 i = 60; i < 6000; i++)
	{
		/* Outward in a spiral. */
		const double Far = 9 * FMath::Sqrt(double(i)) * 6, a = i * 2.39996;
		const Vec2 At{HomePlace.x + Far * FMath::Cos(a), HomePlace.y + Far * FMath::Sin(a)};
		if (FMath::Max(FMath::Abs(At.x), FMath::Abs(At.y)) > REGION_HALF - 200) continue;
		bool bGood = true;
		for (int32 k = 0; k < 25 && bGood; k++)
		{
			const int32 X = FMath::RoundToInt(At.x) + (k % 5 - 2) * 14, Y = FMath::RoundToInt(At.y) + (k / 5 - 2) * 14;
			const double Z = Land.Height(X, Y);
			const auto C = Land.CoverAt(X, Y, Z);
			bGood = C.sand < 0.1f && C.farm < 0.1f && C.rock < 0.1f && C.snow < 0.2f && C.desert < 0.1f && C.forest < 0.15f && C.town < 0.3f && Land.Kept(X, Y) < 100 && Land.Water(X, Y, Z) == Terrain::NO_WATER && FMath::Abs(Z - Land.Height(At.x, At.y)) < 4;
		}
		if (bGood) return At;
	}
	return HomePlace;
}

UStaticMesh* ARvWorld::Simpler(UStaticMesh* Full)
{
	if (!Full) return nullptr;
	TObjectPtr<UStaticMesh>& Mesh = SimpleMeshes.FindOrAdd(Full);
	if (!Mesh)
	{
		/* A tree without leaves has only one simpler model. */
		const FString Name = Full->GetName() + (Full->GetName().EndsWith(TEXT("_Winter")) ? TEXT("_Light") : TEXT("_Calm"));
		Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Generated/Art/%s.%s"), *Name, *Name));
		if (!Mesh) Mesh = Full; // A kind without leaves, or older assets.
	}
	return Mesh;
}

/** Each kind ends at a distance of its own, measured from the camera to the tree: so woods get thinner instead of ending in a straight line, and there are fewer trees to draw. */
void ARvWorld::EndTrees(UInstancedStaticMeshComponent* Part, int32 Kind) const
{
	static const bool bSquares = FParse::Param(FCommandLine::Get(), TEXT("RvTreeSquares"));
	const int32 End = int32(FMath::Min(double(CVarPlants.GetValueOnGameThread()), Showing.Plants) * 100 * (0.78 + 0.22 * FMath::Frac(Kind * 0.618)));
	if (!bSquares && Part->InstanceEndCullDistance != End) Part->SetCullDistances(End, End);
}

void ARvWorld::TakeRichness()
{
	if (TakenRichness == ChosenRichness) return;
	const bool bFar = TakenRichness.bFar != ChosenRichness.bFar;
	TakenRichness = Showing = ChosenRichness;
	RvSetFar(Showing.bFar);
	for (auto& [Key, C] : HomeCells) { C.Next = 0; if (bFar) C.Wanted++; } // UpdateHomes looks at each piece again.
	for (auto& [Key, C] : Cells) C.bStale = true;
}

/**
 * At Low far trees have no shadow, see FRvRichness. Every change makes the engine set up all trees of one kind in one square again, with their
 * shadows, and a fast flight at Medium asked for fifty whole squares in a second (version 38). So only one kind in each frame, the nearest square first, and a
 * square changes only when it has wanted that for a while: what the camera flies past stays as it is. After another choice of the player it goes quicker.
 * Between the two distances nothing changes, so that a camera that goes to and fro changes nothing either.
 */
void ARvWorld::ShadeTrees()
{
	const double Height = FMath::Max(0.0, ViewPoint.Z);
	const bool bAny = Showing.TreeShade != 0 || Showing.BushShade != 0;
	FRvCell* Nearest = nullptr;
	double Least = 1e18;
	for (auto& [Key, C] : Cells)
	{
		if (!bAny && !C.bShadeless && !C.bLowless && !C.bStale && C.Shade >= C.Parts.Num()) continue;
		const FVector2D Middle((Key % CELLS + 0.5) * CELL - ROOT / 2, (Key / CELLS + 0.5) * CELL - ROOT / 2);
		const double D = FMath::Sqrt((Middle - FVector2D(ViewPoint)).SizeSquared() + Height * Height);
		auto Beyond = [D](double From, bool bNow) { return From < 0 || (From > 0 && D > (bNow ? From : From + CELL * 0.4)); };
		const bool bNone = Beyond(Showing.TreeShade, C.bShadeless), bLow = Beyond(Showing.BushShade, C.bLowless);
		if (bNone == C.bShadeless && bLow == C.bLowless && !C.bStale) C.Differs = 0;
		else if (C.Differs == 0 && !C.bStale && !C.Parts.IsEmpty()) C.Differs = Seconds;
		else if (C.bStale || C.Parts.IsEmpty() || Seconds - C.Differs > 0.7) // Without trees yet it costs nothing.
		{
			C.bShadeless = bNone; C.bLowless = bLow; C.bChosen = C.bStale; C.bStale = false;
			C.Differs = 0; C.Shade = 0;
		}
		if (C.Shade < C.Parts.Num() && D < Least) { Least = D; Nearest = &C; }
	}
	if (!Nearest) return;
	for (int32 Room = bHurry || Nearest->bChosen ? 8 : 1; Room > 0 && Nearest->Shade < Nearest->Parts.Num();)
	{
		const int32 k = Nearest->Shade++;
		UInstancedStaticMeshComponent* Part = Nearest->Parts[k];
		if (!Part) continue;
		EndTrees(Part, k);
		UStaticMesh* Mesh = PlantMesh(k);
		const bool bMesh = Part->GetStaticMesh() != Mesh, bShade = bool(Part->CastShadow) != Shades(*Nearest, k);
		if (bMesh) Part->SetStaticMesh(Mesh);
		if (bShade) Part->SetCastShadow(Shades(*Nearest, k));
		if ((bMesh || bShade) && Part->GetInstanceCount() > 0) Room--;
	}
}

bool ARvWorld::Shades(const FRvCell& C, int32 Kind) const { return !C.bShadeless && !(C.bLowless && LowPlants.IsValidIndex(Kind) && LowPlants[Kind]); }

/**
 * Blossom, autumn colours and bare trees, as rv::SeasonOf says. The colours are numbers for the materials, and trees change to the model without leaves one
 * after another. -RvNoSeasons: always summer, as before. -RvDay=300 holds a day of the year, also in tests, which else have summer so that they can be compared.
 */
void ARvWorld::UpdateYear()
{
	static const int32 Held = [] { int32 D = -1; FParse::Value(FCommandLine::Get(), TEXT("RvDay="), D); return D; }();
	static const bool bSummer = FParse::Param(FCommandLine::Get(), TEXT("RvNoSeasons")) || (Held < 0 && !FParse::Param(FCommandLine::Get(), TEXT("RvSky")) && (FParse::Param(FCommandLine::Get(), TEXT("RvShots")) || FCString::Strifind(FCommandLine::Get(), TEXT("RvTest=")) != nullptr));
	Season Now;
	if (!bSummer && Moment && Moment->Map && Moment->Map->Choices().climate != Climate::Toy) Now = SeasonOf(Held >= 0 ? Held : Moment->Date.day_of_year, Moment->Map->Choices().climate);
	Year = Now;
	/* The last one is for grass and fields: fresh in spring and dull from autumn to spring. -RvNoGrassYear leaves them as in summer. */
	static const bool bGrass = !FParse::Param(FCommandLine::Get(), TEXT("RvNoGrassYear"));
	const double Wanted[4] = {Now.autumn, Now.bloom, 1 - Now.leaves, bGrass ? Now.bloom * 0.9 - FMath::Max(Now.autumn * 0.55, 1 - Now.leaves) : 0};
	/* The pale sea at the horizon. -RvNoFarSea: dark blue there, as until version 35. */
	static const bool bNoSea = FParse::Param(FCommandLine::Get(), TEXT("RvNoFarSea"));
	if (bNoSea && SkyValues && ShownYear[0] < -1) UKismetMaterialLibrary::SetScalarParameterValue(this, SkyValues, TEXT("FarSea"), 0.f); // Once in each world.
	const TCHAR* Names[4] = {TEXT("Autumn"), TEXT("Bloom"), TEXT("Bare"), TEXT("Grass")};
	for (int32 k = 0; k < 4; k++) if (FMath::Abs(ShownYear[k] - Wanted[k]) > 0.004 && SkyValues)
	{
		ShownYear[k] = Wanted[k];
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyValues, Names[k], float(Wanted[k]));
	}
}

UStaticMesh* ARvWorld::TownMesh(int32 Piece, bool bBare, bool bSimple)
{
	const TObjectPtr<UStaticMesh>* Bare = bBare ? BareMeshes.Find(Piece) : nullptr;
	UStaticMesh* Mesh = Bare ? Bare->Get() : PieceMeshes[Piece].Get();
	return bSimple && Piece < art::piece::COUNT && art::PieceAt(Piece).leaves ? Simpler(Mesh) : Mesh;
}

UStaticMesh* ARvWorld::HomeMesh(const FRvHomeCell& C, int32 Piece)
{
	return TownMesh(Piece, C.bBare, Showing.bCalm);
}

void ARvWorld::UpdatePlants()
{
	UpdateYear();
	TakeRichness();
	ShadeTrees();
	FRvPlants Done;
	while (Grown->Dequeue(Done))
	{
		BusyPlants--;
		FRvCell* C = Cells.Find(Done.Cell);
		if (!C) continue;
		C->bBusy = false;
		C->Made = Done.Version;
		C->Waiting = MoveTemp(Done.Kinds);
		C->Parts.SetNumZeroed(PlantMeshes.Num());
		C->Next = 0;
	}
	const double Far = FMath::Min(double(CVarPlants.GetValueOnGameThread()), Showing.Plants), High = FMath::Max(0.0, ViewPoint.Z);
	auto Distance = [&](int32 Key) {
		const FVector2D Middle((Key % CELLS + 0.5) * CELL - ROOT / 2, (Key / CELLS + 0.5) * CELL - ROOT / 2);
		double D = FMath::Sqrt((Middle - FVector2D(ViewPoint)).SizeSquared() + High * High);
		for (const FVector& E : MoreEyes) D = FMath::Min(D, FVector2D::Distance(Middle, FVector2D(E)) * 2.5); // Trees around the other cameras, less far.
		return D;
	};
	/* Let go of far squares, a few in each frame. */
	int32 Dropped = 0;
	for (auto It = Cells.CreateIterator(); It && Dropped < 3; ++It)
	{
		if (It->Value.bBusy || Distance(It->Key) < Far * 1.25) continue;
		for (int32 k = 0; k < It->Value.Parts.Num(); k++) if (auto& Part = It->Value.Parts[k]) { Part->ClearInstances(); See(Part, 0); SparePlants[k].Add(Part); Part = nullptr; }
		It.RemoveCurrent();
		Dropped++;
	}
	/* Put plants on the map, one kind of one square at a time. */
	const double Start = FPlatformTime::Seconds();
	for (auto& [Key, C] : Cells)
	{
		while (C.Next < PlantMeshes.Num() && !C.Parts[C.Next] && C.Waiting[C.Next].IsEmpty()) C.Next++;
		if (C.Next >= PlantMeshes.Num()) continue;
		if (FPlatformTime::Seconds() - Start > (bHurry ? 0.012 : 0.0012)) { NotYet(ERvPart::Plants); break; }
		const int32 k = C.Next++;
		auto& Part = C.Parts[k];
		if (!Part)
		{
			if (SparePlants[k].Num()) Part = SparePlants[k].Pop(EAllowShrinking::No);
			else
			{
				Part = AddInstances(PlantMesh(k), {});
				if (bTreesFixed) KeepShadow(Part, EShadowCacheInvalidationBehavior::Static);
			}
		}
		/* It may come from another square. */
		EndTrees(Part, k);
		if (bool(Part->CastShadow) != Shades(C, k)) Part->SetCastShadow(Shades(C, k));
		if (UStaticMesh* Mesh = PlantMesh(k); Part->GetStaticMesh() != Mesh) Part->SetStaticMesh(Mesh);
		RvCheckPlaces(Part, C.Waiting[k]);
		if (OnlyChanges(Part, C.Waiting[k], nullptr)) {}
		else if (!bSendAll && Part->GetInstanceCount() == C.Waiting[k].Num() && Part->GetInstanceCount() > 0)
		{
			/* A square that is asked again, for the leaves of other trees or after some months: most trees are as they were. */
			const TArray<FTransform>& New = C.Waiting[k];
			RvStretches(New.Num(), [&](int32 i) { FTransform Old; return !Part->GetInstanceTransform(i, Old, true) || !Old.Equals(New[i], 0.01); }, [&](int32 From, int32 Num) {
				Part->BatchUpdateInstancesTransforms(From, TArray<FTransform>(&New[From], Num), true, false, true);
				Sent += Num; Spared -= Num;
			});
			Spared += New.Num();
		}
		else if (Part->GetInstanceCount() == C.Waiting[k].Num() && Part->GetInstanceCount() > 0) Part->BatchUpdateInstancesTransforms(0, C.Waiting[k], true, true, true);
		else { Part->ClearInstances(); Part->AddInstances(C.Waiting[k], false, true, false); }
		C.Waiting[k].Empty();
		NotYet(ERvPart::Plants);
	}
	/* Ask for squares, the nearest first. */
	const int32 Most = bHurry ? 24 : 6;
	for (int32 Eye = -1; Eye < MoreEyes.Num(); Eye++)
	{
	const FVector At = Eye < 0 ? ViewPoint : MoreEyes[Eye];
	const int32 CX = FMath::FloorToInt((At.X + ROOT / 2) / CELL), CY = FMath::FloorToInt((At.Y + ROOT / 2) / CELL), Reach = FMath::CeilToInt((Eye < 0 ? Far : Far / 2.5) / CELL);
	for (int32 Ring = 0; Ring <= Reach && BusyPlants < Most; Ring++)
	{
		/* Only the edge of each ring: whole rows above and below, and the first and last square of those between. */
		for (int32 y = CY - Ring; y <= CY + Ring && BusyPlants < Most; y++) for (int32 x = CX - Ring; x <= CX + Ring && BusyPlants < Most; x += Ring == 0 || FMath::Abs(y - CY) == Ring ? 1 : 2 * Ring)
		{
			if (x < 0 || y < 0 || x >= CELLS || y >= CELLS) continue;
			const int32 Key = y * CELLS + x;
			if (Distance(Key) > Far) continue;
			FRvCell& C = Cells.FindOrAdd(Key);
			const uint8 Leaves = BareMeshes.IsEmpty() ? 4 : uint8(FMath::RoundToInt(FMath::Clamp(Year.leaves + (RvOwnMoment(Key) - 0.5) * 0.24, 0.0, 1.0) * 4));
			if (C.Asked && C.Leaves != Leaves && C.Asked == C.Wanted) C.Wanted++;
			if (Moment->Trees && C.Asked && Moment->Trees->month - C.Month >= 6 + Key % 6) C.Wanted++;
			if (C.bBusy || C.Asked == C.Wanted || C.Next < PlantMeshes.Num()) continue;
			C.Asked = C.Wanted;
			C.Leaves = Leaves;
			C.Month = Moment->Trees ? Moment->Trees->month : 0;
			C.bBusy = true;
			BusyPlants++;
			UE::Tasks::Launch(TEXT("RvPlants"), [Shared = Shared, Grown = Grown, Key, Version = C.Wanted, X = x * CELL - ROOT / 2, Y = y * CELL - ROOT / 2, Now = Moment, Slots = TArray<int32>(PlantSlot, UE_ARRAY_COUNT(PlantSlot)), Bare = TArray<int32>(BareSlot, UE_ARRAY_COUNT(BareSlot)), Leaves, Kinds = PlantMeshes.Num()] {
				FRvReading May(*Shared);
				if (!May) return;
				FRvPlants P{Key, Version};
				P.Kinds.SetNum(Kinds);
				if (Now->Trees)
				{
					const Terrain& Land = Shared->World->land;
					const Season Time = SeasonOf(Now->Date.day_of_year, Now->Map->Choices().climate); // The same question as the ground asks, so that trees and land agree.
					for (const GrownPlant& Q : PlantsIn(Land, *Now->Trees, X, Y, CELL))
					{
						if (FMath::Max(FMath::Abs(Q.p.x), FMath::Abs(Q.p.y)) > REGION_HALF - 2) continue;
						const uint32 Pick = uint32(FMath::FloorToInt(Q.p.x * 7) * 31 + FMath::FloorToInt(Q.p.y * 7));
						const bool bSnow = SnowOn(*Now->Map, Q.p, Time) > 0.5;
						const int32 Piece = art::TreePiece(art::Wild(Q.kind), bSnow, Q.dying, Pick % 8);
						/* Each tree loses its leaves at a moment of its own, and always the same one. */
						const bool bBare = Bare[Piece] >= 0 && Leaves * 0.25 < 0.02 + 0.96 * Hash01(int32(Pick), 7, 40);
						P.Kinds[bBare ? Bare[Piece] : Slots[Piece]].Add(FTransform(FRotator(0, FMath::RadiansToDegrees(Q.turn), 0), Cm(Q.p), FVector(Q.size)));
					}
				}
				else
				for (const Plant& Q : PlantsIn(Shared->World->land, *Now->Net, X, Y, CELL))
				{
					if (FMath::Max(FMath::Abs(Q.p.x), FMath::Abs(Q.p.y)) > REGION_HALF - 2) continue;
					P.Kinds[Q.kind].Add(FTransform(FRotator(0, FMath::RadiansToDegrees(Q.turn), 0), Cm(Q.p), FVector(Q.size)));
				}
				Grown->Enqueue(MoveTemp(P));
			}, UE::Tasks::ETaskPriority::BackgroundNormal);
		}
	}
	}
	if (BusyPlants > 0) NotYet(ERvPart::Plants);
}

/** Changes one part, and only when something changes: that makes the engine set it up again. */
void ARvWorld::See(UInstancedStaticMeshComponent* Part, uint8 How)
{
	const uint8* Was = Seen.Find(Part);
	if ((Was ? *Was : 0) == How) return;
	if (How) Seen.Add(Part, How); else Seen.Remove(Part);
	for (int32 i = 0; i < FMath::Max(1, Part->GetNumMaterials()); i++) Part->SetMaterial(i, How == 1 ? GlassMaterial.Get() : nullptr); // Null: the one of the model. Models of add-ons can have several.
	Part->SetVisibility(How != 2);
}

void ARvWorld::UseGlass(const rvui::Glass& Now)
{
	static const bool bOn = RvHas(TEXT("Glass"));
	if (!bOn) return;
	Glass = Now;
	if (!GlassValues) return;
	auto Put = [this](const TCHAR* Name, double X, double Y, double Z, double W) { UKismetMaterialLibrary::SetVectorParameterValue(this, GlassValues, Name, FLinearColor(float(X), float(Y), float(Z), float(W))); };
	Put(TEXT("ShownA"), Now.shown[0], Now.shown[1], Now.shown[2], Now.shown[3]);
	Put(TEXT("ShownB"), Now.shown[4], Now.shown[5], Now.inside, 0);
	Put(TEXT("Mouse"), Now.mouse.x * 100, Now.mouse.y * 100, Now.mouse.z * 100, Now.radius * 100);
}

/** Seeing through things. Usually every piece has a solid material, which is quicker to draw. Only the parts where something fades now get the masked one, and what
 *  is hidden altogether is not drawn. The nearest first, and not all in one frame. How much of a thing is left stands in MPC_Glass, so between those moments nothing
 *  has to change here. */
void ARvWorld::UpdateGlass()
{
	bool bAny = Glass.radius > 0;
	for (const double V : Glass.shown) bAny |= V < 0.999;
	if (!bAny && Seen.IsEmpty()) return;
	const FVector2D Eye(ViewPoint), Mouse(Glass.mouse.x, Glass.mouse.y);
	auto How = [&](uint8 Things, const FBox2D& Square, double Away) -> uint8 {
		bool bAll = Things != 0 && !(Things >> 6), bGone = false, bLess = false;
		for (int32 i = 0; i < int32(rvui::Thing::COUNT); i++) if (Things >> i & 1) { bAll &= Glass.shown[i] <= 0.001; bGone |= Glass.shown[i] <= 0.001; bLess |= Glass.shown[i] < 0.999; }
		if (bAll) return 2;
		if (!GlassMaterial || !GlassValues) return 0;
		if (bGone) return 1; // Something else uses the same piece, and that stays.
		if (bLess && Away < 2500) return 1;
		return Glass.radius > 0 && (Things & 7) && Square.ComputeSquaredDistanceToPoint(Mouse) < FMath::Square(Glass.radius) ? 1 : 0;
	};
	const double Start = FPlatformTime::Seconds();
	auto Late = [&] { return FPlatformTime::Seconds() - Start > 0.001; };
	for (const bool bNear : {true, false})
	{
		for (auto& [Key, C] : HomeCells)
		{
			const FBox2D Square(FVector2D(Key % 125, Key / 125) * LINES - REGION_HALF, FVector2D(Key % 125 + 1, Key / 125 + 1) * LINES - REGION_HALF);
			const double Away = FMath::Sqrt(Square.ComputeSquaredDistanceToPoint(Eye));
			if ((Away < 800) != bNear) continue;
			for (auto& [Piece, Part] : C.Parts) See(Part.Component, How(C.In().Things[Piece], Square, Away));
			if (C.Far) C.Far->SetHiddenInGame(Glass.shown[size_t(rvui::Thing::Houses)] <= 0.001);
			if (Late()) return;
		}
		for (auto& [Key, C] : Cells)
		{
			const FVector2D Low(Key % CELLS * CELL - ROOT / 2, Key / CELLS * CELL - ROOT / 2);
			const FBox2D Square(Low, Low + FVector2D(CELL, CELL));
			const double Away = FMath::Sqrt(Square.ComputeSquaredDistanceToPoint(Eye));
			if ((Away < 800) != bNear) continue;
			for (UInstancedStaticMeshComponent* Part : C.Parts) if (Part) See(Part, How(1, Square, Away));
			if (Late()) return;
		}
	}
}

/* The same noise as in the materials, so that long grass stands where the ground is painted dark. */
static float GrassHash(double X, double Y)
{
	uint32 H = uint32(int32(FMath::FloorToDouble(X))) * 0x9E3779B1u + uint32(int32(FMath::FloorToDouble(Y))) * 0x85EBCA77u;
	H ^= H >> 15; H *= 0x2C1B3C6Du; H ^= H >> 13; H *= 0x297A2D39u; H ^= H >> 15;
	return float(H >> 8) / 16777216.f;
}
static float GrassNoise(double X, double Y)
{
	const double Ix = FMath::FloorToDouble(X), Iy = FMath::FloorToDouble(Y);
	float Fx = float(X - Ix), Fy = float(Y - Iy);
	Fx = Fx * Fx * (3 - 2 * Fx); Fy = Fy * Fy * (3 - 2 * Fy);
	return FMath::Lerp(FMath::Lerp(GrassHash(Ix, Iy), GrassHash(Ix + 1, Iy), Fx), FMath::Lerp(GrassHash(Ix, Iy + 1), GrassHash(Ix + 1, Iy + 1), Fx), Fy);
}
static float GrassFbm(double X, double Y) { return GrassNoise(X, Y) * 0.5f + GrassNoise(X * 2.03 + 17.1, Y * 2.03 + 17.1) * 0.3f + GrassNoise(X * 4.1 + 5.7, Y * 4.1 + 5.7) * 0.2f; }

/** Grass near the camera moves in the wind: those squares get M_GrassWind, which stands still again before 46 m. All others keep M_Grass and cost nothing extra. One square in each frame changes, so there is no long frame. */
void ARvWorld::BlowGrass()
{
	if (!WindMaterial) return;
	const double Up = FMath::Max(0.0, ViewPoint.Z - Shared->World->land.Height(FMath::Clamp(ViewPoint.X, -15900.0, 15900.0), FMath::Clamp(ViewPoint.Y, -15900.0, 15900.0)));
	for (FRvTuft& T : Tufts)
	{
		if (T.Cell.X == MAX_int32) continue;
		const double Dx = FMath::Max(0.0, FMath::Abs(T.Cell.X * 32.0 + 16 - ViewPoint.X) - 16), Dy = FMath::Max(0.0, FMath::Abs(T.Cell.Y * 32.0 + 16 - ViewPoint.Y) - 16);
		/* On from 52 m and off after 64 m, so that a square at the edge does not change to and fro. The land may be 6 m higher there. */
		const double Far = FVector(Dx, Dy, FMath::Max(0.0, Up - 6)).Size();
		const bool bBlows = !bStill && Showing.bWind && Far < (T.bBlows ? 64 : 52);
		if (bBlows == T.bBlows) continue;
		T.bBlows = bBlows;
		bool bAny = false;
		for (int32 k = 0; k < RvGrasses; k++) if (T.Parts[k])
		{
			T.Parts[k]->SetMaterial(0, bBlows ? WindMaterial.Get() : GrassMeshes[k]->GetMaterial(0));
			bAny = true;
		}
		if (bAny) return;
	}
}

/** Patches of grass around a low camera: short and long grass, flowers, and weeds beside roads and tracks. */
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
		for (int32 k = 0; k < RvGrasses; k++)
		{
			auto& Part = T.Parts[k];
			if (!Part && Done.Tufts[k].IsEmpty()) continue;
			if (!Part) { Part = AddInstances(GrassMeshes[k], {}); Part->SetCastShadow(false); Part->bAffectDistanceFieldLighting = false; Part->SetVisibleInRayTracing(false); if (T.bBlows) Part->SetMaterial(0, WindMaterial); }
			Part->ClearInstances();
			RvCheckPlaces(Part, Done.Tufts[k]);
			Part->AddInstances(Done.Tufts[k], false, true, false);
		}
	}
	BlowGrass();
	const FVector2D Eye(FMath::Clamp(ViewPoint.X, -15900.0, 15900.0), FMath::Clamp(ViewPoint.Y, -15900.0, 15900.0));
	if (ViewPoint.Z - Shared->World->land.Height(Eye.X, Eye.Y) > 130) return;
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
		UE::Tasks::Launch(TEXT("RvGrass"), [Shared = Shared, Mown = Mown, Cell, Now = Moment, Sands = Sands] {
			FRvReading May(*Shared);
			if (!May) return;
			FRvGrass G{Cell, 1};
			const Terrain& Land = Shared->World->land;
			const double X0 = Cell.X * SQUARE, Y0 = Cell.Y * SQUARE;
			/* What stands here, to find the land that only a road or a track has made flat. */
			struct FPart { Vec2 A, B; double Side, Flat; bool bTrack; };
			TArray<FPart> Lines;
			if (Now->Net) for (uint32_t Id : Now->Net->Near(X0 - 12, Y0 - 12, X0 + SQUARE + 12, Y0 + SQUARE + 12))
			{
				const Edge& E = *Now->Net->GetEdge(Id);
				const Rules& R = RulesOf(E);
				if (E.kind == Kind::Canal) continue;
				for (size_t k = 0; k + 1 < E.line.size(); k++) if (E.bridge[k] == uint8(Bed::Ground) || E.bridge[k + 1] == uint8(Bed::Ground))
				{
					const Vec2 A = E.line[k], B = E.line[k + 1];
					if (FMath::Max(A.x, B.x) < X0 - 12 || FMath::Min(A.x, B.x) > X0 + SQUARE + 12 || FMath::Max(A.y, B.y) < Y0 - 12 || FMath::Min(A.y, B.y) > Y0 + SQUARE + 12) continue;
					Lines.Add({A, B, R.side, R.flat, E.kind == Kind::Track});
				}
			}
			TArray<Vec2> Floors;   // Platforms, depots and old houses: nothing grows around them.
			if (Now->Layout) for (const auto& [Id, S] : Now->Layout->slabs) for (const Vec2& P : S.line) if (P.x > X0 - 30 && P.x < X0 + SQUARE + 30 && P.y > Y0 - 30 && P.y < Y0 + SQUARE + 30) Floors.Add(P);
			TArray<const Slab*> Squares; // Those before stations. Their ground is not levelled, so the grass must be told.
			if (Now->Layout) for (const auto& [Id, S] : Now->Layout->slabs) if (S.hall >= 0 && S.square > 0 && (S.HallAt().XY() - Vec2{X0 + SQUARE / 2.0, Y0 + SQUARE / 2.0}).Length() < SQUARE + 40) Squares.Add(&S);
			if (Now->Rails) for (const auto& [Id, D] : Now->Rails->depots) Floors.Add({D.p.x + D.in.x * 12, D.p.y + D.in.y * 12});
			if (Now->Houses) for (const House& H : *Now->Houses) if (FMath::Abs(H.p.x - X0 - 16) < 40 && FMath::Abs(H.p.y - Y0 - 16) < 40) Floors.Add(H.p.XY());
			const bool bHot = RvClimeOf(Now->Map.get()) == art::Clime::Hot; // Towns of the desert stand on sand: see M_Land.
			std::vector<Building> Walls;
			if (Now->Homes) Now->Homes->Any({X0 - LONGEST, Y0 - LONGEST}, {X0 + SQUARE + LONGEST, Y0 + SQUARE + LONGEST}, [&](const Building& H) { if (H.Distance({X0 + SQUARE / 2.0, Y0 + SQUARE / 2.0}) < SQUARE * 0.71 + 2.5) Walls.push_back(H); return false; });
			for (int32 j = 0; j < SQUARE / 2; j++) for (int32 i = 0; i < SQUARE / 2; i++)
			{
				const int32 X = Cell.X * SQUARE + i * 2 + 1, Y = Cell.Y * SQUARE + j * 2 + 1;
				if (FMath::Max(FMath::Abs(X), FMath::Abs(Y)) > REGION_HALF - 4) continue;
				const float Random = GrassHash(X * 0.5 + 300, Y * 0.5 - 70), Other = GrassHash(X * 0.5 - 900, Y * 0.5 + 41);
				/* Not in rows. */
				const double Px = X + (Random - 0.5) * 1.1, Py = Y + (Other - 0.5) * 1.1;
				bool bWeeds = false;
				double Beside = 1e9;
				for (const FPart& L : Lines)
				{
					const Vec2 Way = L.B - L.A, To = Vec2{Px, Py} - L.A;
					const double T = FMath::Clamp(To.Dot(Way) / FMath::Max(Way.Dot(Way), 1e-6), 0.0, 1.0), Far = (To - Way * T).Length();
					const double Room = L.Side + (L.bTrack ? 1.35 : 0.75);
					if (Far < Room) { Beside = -1; break; }
					Beside = FMath::Min(Beside, Far - Room);
				}
				if (Beside < 0) continue;
				if (Squares.ContainsByPredicate([&](const Slab* S) { return S->OnSquare({Px, Py}, 0.4); })) continue;
				if (Land.Kept(X, Y) > 235)
				{
					/* Flat land beside a line gets grass again, but not around buildings and platforms. */
					if (Beside > 2.6) continue;
					bool bFree = true;
					for (const Vec2& F : Floors) if ((F - Vec2{Px, Py}).Length() < 16) { bFree = false; break; }
					for (const Building& H : Walls) if (bFree && H.Distance({Px, Py}) < 2.5) bFree = false;
					if (!bFree) continue;
				}
				bWeeds = Beside < 1.5;
				const float Z = float(Land.Height(Px, Py));
				const Cover C = Land.CoverAt(X, Y, Z);
				const FVector N = FVector(Land.Sample(X - 1, Y) - Land.Sample(X + 1, Y), Land.Sample(X, Y - 1) - Land.Sample(X, Y + 1), 2).GetSafeNormal();
				if (C.sand > 0.25f || C.farm > 0.55f || C.rock > 0.5f || C.snow > 0.4f || C.desert > 0.35f || (bHot && C.jungle <= C.desert && FMath::Max(C.town, SandAt(Sands.Get(), {Px, Py}, C)) > 0.12f && Land.RiverDistance(Px, Py) > 22) || N.Z < 0.86 || Land.Water(X, Y, Z) != Terrain::NO_WATER) continue;
				const float Lush = FMath::SmoothStep(0.50f, 0.66f, GrassFbm(Px / 6 + 11, Py / 6 + 11)), Dry = FMath::SmoothStep(0.60f, 0.74f, GrassFbm(Px / 10 + 40, Py / 10 + 40)) * (1 - Lush);
				const bool bBloom = GrassNoise(Px / 17 + 70, Py / 17 - 20) > 0.60f;
				int32 Kind = RvShort;
				double Size = 1 - 0.55 * C.forest - 0.35 * C.town, Wide = 0.95 + 0.35 * Other;
				if (bWeeds) { Kind = RvWeeds; Size *= 0.8 + 0.6 * Random; Wide = 0.9 + 0.5 * Random; }
				else if (Lush > 0.5f) { Kind = bBloom && Random < 0.22f ? RvPoppies : RvTall; Size *= 0.8 + 0.5 * Random; }
				else if (Dry > 0.5f) { if (Random < 0.3f) continue; Size *= 0.55 + 0.3 * Random; }
				else { Kind = Random < (bBloom ? 0.42f : 0.05f) ? RvFlowers : RvShort; Size *= 0.75 + 0.55 * Other; }
				G.Tufts[Kind].Add(FTransform(FRotationMatrix::MakeFromZX(N, FVector(FMath::Cos(Random * 6.283), FMath::Sin(Random * 6.283), 0)).ToQuat(), FVector(Px, Py, Z) * 100, FVector(Wide, Wide, Size)));
				/* Beside a line a second, thinner row closer to it. */
				if (bWeeds && Other < 0.6f) G.Tufts[RvWeeds].Add(FTransform(FRotator(0, Other * 360, 0), FVector(Px + (Other - 0.3) * 1.6, Py + (Random - 0.5) * 1.6, Land.Height(Px + (Other - 0.3) * 1.6, Py + (Random - 0.5) * 1.6)) * 100, FVector(0.8, 0.8, 0.7)));
			}
			Mown->Enqueue(MoveTemp(G));
		}, UE::Tasks::ETaskPriority::BackgroundNormal);
	}
}

void ARvWorld::TrainPlace(FVector& Place, FVector& Forward, int32 Train) const
{
	if (Vehicles.IsEmpty()) { Place = FVector(HomePlace.x, HomePlace.y, Surface(HomePlace.x, HomePlace.y)); Forward = FVector(1, 0, 0); return; }
	const UStaticMeshComponent* C = Vehicles[FMath::Min(Train * rv::Train::VEHICLES, Vehicles.Num() - 1)];
	Place = C->GetComponentLocation() / 100;
	Forward = C->GetForwardVector();
}

void ARvWorld::MoveTrains(float Delta)
{
	/* The world moves in fixed steps of 1/20 s. What you see lies between the last two steps. The next one starts early, so that it is ready in time. */
	SinceStill += Delta;
	Owed += Delta;
	const bool bHeld = bHold && !Evening->Now.bOthers; // The world does not stand still for the photo of one player.
	if (!bHeld && !Stepping.IsValid() && !Evening->Runs() && !Breathe(Delta)) return;
	const bool bRuns = !bHeld && (Stepping.IsValid() || Evening->Runs());
	if (bRuns) SimTime += FMath::Min(Delta, 0.25f) * Pace();
	bool bLooked = !bChart || !WhenStill;
	auto Look = [&] { if (bLooked || Stepping.IsValid()) return; static const Parallel Threads = Many; bLooked = true; WhenStill(*Shared->World, SinceStill, Threads); SinceStill = 0; };
	while (bRuns && SimTime >= World::STEP)
	{
		if (!Stepping.IsValid()) StartStep();
		if (!Stepping.IsValid()) break; // A pause has just begun.
		if (!Stepping.IsCompleted() && SimTime < 3 * World::STEP) break;
		const bool bNew = Settle();
		Look(); // Also here: when the time goes fast, the next step begins at once.
		if (!bNew) break;
	}
	Look();
	if (!bHeld && !Stepping.IsValid() && SimTime > World::STEP * 0.3) StartStep();
	const std::vector<rv::Train>& Trains = Moment->Trains;
	const double Behind = FMath::Max(0.0, World::STEP - SimTime);
	for (int32 v = int32(Trains.size()) * rv::Train::VEHICLES; v < Vehicles.Num(); v++) Vehicles[v]->SetVisibility(false);
	for (int32 v = 0; v < int32(Trains.size()) * rv::Train::VEHICLES; v++)
	{
		if (v >= Vehicles.Num())
		{
			auto* C = NewObject<UStaticMeshComponent>(this);
			C->SetupAttachment(RootComponent);
			C->SetStaticMesh(v % rv::Train::VEHICLES == 0 ? LocoMesh : WagonMesh);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->RegisterComponent();
			Vehicles.Add(C);
		}
		const rv::Train& T = Trains[v / rv::Train::VEHICLES];
		Vec3 F, B;
		T.Place(*Moment->Net, v % rv::Train::VEHICLES, T.speed * Behind, F, B);
		const FVector Front = Cm(F), Back = Cm(B);
		Vehicles[v]->SetWorldLocationAndRotation((Front + Back) / 2 + FVector(0, 0, RAIL_TOP * 100), (Front - Back).Rotation());
	}
}

void ARvWorld::Tick(float Delta)
{
	Super::Tick(Delta);
	if (!Shared) return;
	double Real = 0; // Seconds since the last frame.
	const double Clock = FPlatformTime::Seconds();
	{
		static double Before = 0;
		Real = Clock - Before;
		MeasureFrame(Real); // By the clock: Delta is not longer than the engine allows.
		Before = Clock;
	}
	Evening->Tick(Delta);
	if (IsGone()) { Breathe(Delta); return; }
	Frame++;
	/* With -RvSlow the log names the part of a frame that took long. */
	static const bool bSlow = FParse::Param(FCommandLine::Get(), TEXT("RvSlow"));
	double Mark = FPlatformTime::Seconds();
	FString Parts;
	using rvui::Cost;
	auto Lap = [&](const TCHAR* Name, Cost What) { const double Now = FPlatformTime::Seconds(); RvSpent(What, Now - Mark); if (bSlow && Now - Mark > 0.004) Parts += FString::Printf(TEXT(" %s %.0f"), Name, (Now - Mark) * 1000); Mark = Now; };
	/* Everything here is of the frame before this one: what was made in it, and how long our own part (Tick) took. The camera stands where it was drawn from. */
	static double WorldMs = 0;
	static int32 Was[4] = {0, 0, 0, 0};
	const int32 Is[4] = {GRvLinesMade, GRvLandMade, GRvLandShown, GRvTiles};
	if (bSlow && Real > (bHurry ? 0.06 : 0.035) && Frame > 1)
		RvSlowSay(FString::Printf(TEXT("%slong frame %d: %.0f ms, game %.0f, of that the world %.0f, render %.0f, gpu %.0f, thrown away %.0f. In it: %d lines, %d pieces of land made, %d shown or taken away, %d tiles. Pipelines under way %d, at %.0f, %.0f, %.0f m"), bHurry ? TEXT("behind the loading picture: ") : TEXT(""), Frame - 1, Real * 1000, FPlatformTime::ToMilliseconds(GGameThreadTime), WorldMs, FPlatformTime::ToMilliseconds(GRenderThreadTime),
			FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()), GRvGarbage, Is[0] - Was[0], Is[1] - Was[1], Is[2] - Was[2], Is[3] - Was[3], int32(FShaderPipelineCache::NumPrecompilesRemaining()), ViewPoint.X, ViewPoint.Y, ViewPoint.Z));
	FMemory::Memcpy(Was, Is, sizeof(Was));
	ON_SCOPE_EXIT { WorldMs = (FPlatformTime::Seconds() - Clock) * 1000; };
	if (bSlow) { WatchSlow(); GRvGarbage = 0; WriteSlow(false); Lap(TEXT("these lines"), Cost::Trains); }
	MoveTrains(Delta); Lap(TEXT("trains"), Cost::Trains);
	if (IsGone()) return;
	PlaySounds(Delta); PlayNature(Delta); PlayMusic(Delta); Lap(TEXT("sounds"), Cost::Sounds);
	UpdateSky(Delta);
	/* Clouds must not hide the map. */
	if (Cloud) Cloud->SetVisibility(ViewPoint.Z < 2600);
	Lap(TEXT("sky"), Cost::Sky);
	const double Start = FPlatformTime::Seconds();
	UpdateOwn(); Lap(TEXT("add-ons"), Cost::AddOns);
	UpdateLand(); Lap(TEXT("land"), Cost::Land);
	UpdateLines(); Lap(TEXT("lines"), Cost::Lines);
	UpdateHomes(); Lap(TEXT("homes"), Cost::Homes);
	UpdateNear(Delta); Lap(TEXT("near"), Cost::Near);
	UpdateMovers(Delta); Lap(TEXT("movers"), Cost::Movers);
	UpdateTraffic(Delta); Lap(TEXT("traffic"), Cost::Traffic);
	UpdateSmoke(Delta); Lap(TEXT("smoke"), Cost::Smoke);
	ShowLoose(); Lap(TEXT("loose"), Cost::Models);
	UpdatePreview(); UpdateWash(Delta); Lap(TEXT("preview"), Cost::Preview);
	UpdatePlants(); Lap(TEXT("plants"), Cost::Plants);
	UpdateGlass(); Lap(TEXT("glass"), Cost::Glass);
	UpdateGrass(); Lap(TEXT("grass"), Cost::Grass);
	if (Parts.Len()) RvSlowSay(FString::Printf(TEXT("slow parts in frame %d:%s"), Frame, *Parts));
	StreamMs = (FPlatformTime::Seconds() - Start) * 1000;
}

bool ARvWorld::Pick(const FVector& Start, const FVector& Direction, FVector& Hit) const
{
	auto Above = [&](double T) { const FVector P = Start + Direction * T; return P.Z - Surface(P.X, P.Y); };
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
		return FMath::Max(FMath::Abs(Hit.X), FMath::Abs(Hit.Y)) < Reach();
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

void ARvWorld::Redraw(const FVector2D& Place, double Around)
{
	for (double y = Place.Y - Around; y <= Place.Y + Around; y += LINES) for (double x = Place.X - Around; x <= Place.X + Around; x += LINES) HomeCells.FindOrAdd(LineCell({x, y})).Wanted++;
}
