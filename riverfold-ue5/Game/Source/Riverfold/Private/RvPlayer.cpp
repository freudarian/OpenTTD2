#include "RvPlayer.h"
#include "RvWorld.h"
#include "Camera/CameraComponent.h"
#include "DynamicRHI.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMemory.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderTimer.h"
#include "UnrealClient.h"
#include "InputKeyEventArgs.h"
#include "PipelineStateCache.h"

using namespace rv;

static double Follow(double Now, double Want, double Speed, double Delta) { return FMath::Lerp(Now, Want, 1 - FMath::Exp(-Speed * Delta)); }

ARvPlayer::ARvPlayer()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	Camera = CreateDefaultSubobject<UCameraComponent>("Camera");
	RootComponent = Camera;
	Camera->SetFieldOfView(60);
	Camera->bConstrainAspectRatio = false;
}

void ARvPlayer::BeginPlay()
{
	Super::BeginPlay();
	for (TActorIterator<ARvWorld> It(GetWorld()); It; ++It) World = *It;
	const Vec2 Town = World->Region().town;
	Focus = WantedFocus = FVector(Town.x, Town.y, 0);
	const TCHAR* Line = FCommandLine::Get();
	bTest = FParse::Value(Line, TEXT("RvTest="), TestName);
	bShots = FParse::Param(Line, TEXT("RvShots"));
	bKeys = FParse::Param(Line, TEXT("RvKeys"));
	bTest |= bShots;
	FParse::Value(Line, TEXT("RvShot="), Shot);
	bOneShot = Shot > 0;
	int32 Lumen = 1;
	FParse::Value(Line, TEXT("RvLumen="), Lumen);
	World->SetLumen(Lumen != 0);
	bHelp = !bTest;
	bLoading = !bShots;
	if (auto* PC = Cast<APlayerController>(GetController()))
	{
		PC->bShowMouseCursor = true;
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
	}
	PlaceCamera(0);
}

void ARvPlayer::PlaceCamera(float Delta)
{
	Terrain& Land = World->Region().land;
	const double Limit = REGION_HALF - 10;
	auto Ground = [&](double X, double Y) { return FMath::Max(0.0, Land.Height(FMath::Clamp(X, -Limit, Limit), FMath::Clamp(Y, -Limit, Limit))); };
	WantedFocus.X = FMath::Clamp(WantedFocus.X, -Limit, Limit);
	WantedFocus.Y = FMath::Clamp(WantedFocus.Y, -Limit, Limit);
	const double D = Delta > 0 ? Delta : 10;
	Focus = FVector(Follow(Focus.X, WantedFocus.X, 12, D), Follow(Focus.Y, WantedFocus.Y, 12, D), 0);
	Distance = FMath::Exp(Follow(FMath::Loge(Distance), FMath::Loge(WantedDistance), 10, D));
	Yaw = Follow(Yaw, WantedYaw, 14, D);
	Pitch = Follow(Pitch, WantedPitch, 14, D);
	FocusHeight = Follow(FocusHeight, Ground(Focus.X, Focus.Y), 6, D);
	const FRotator Turn(Pitch, Yaw, 0);
	FVector P = FVector(Focus.X, Focus.Y, FocusHeight + 1.5) - Turn.Vector() * Distance;
	P.Z = FMath::Max(P.Z, Ground(P.X, P.Y) + 2.0);
	SetActorLocationAndRotation(P * 100, Turn);
	World->ViewSpeed = Delta > 0 ? (P - Last) / Delta : FVector::ZeroVector;
	if (World->ViewSpeed.Size() > 6000) World->ViewSpeed = FVector::ZeroVector;
	World->ViewPoint = P;
	Last = P;
}

void ARvPlayer::Play(float Delta)
{
	auto* PC = Cast<APlayerController>(GetController());
	if (!PC) return;
	auto Down = [&](const FKey& K) { return PC->IsInputKeyDown(K); };
	auto Hit = [&](const FKey& K) { return PC->WasInputKeyJustPressed(K); };
	const bool bFast = Down(EKeys::LeftShift);

	const FRotator Flat(0, Yaw, 0);
	const FVector Ahead = Flat.Vector(), Right = FRotationMatrix(Flat).GetScaledAxis(EAxis::Y);
	FVector Go = FVector::ZeroVector;
	if (Down(EKeys::W) || Down(EKeys::Up)) Go += Ahead;
	if (Down(EKeys::S) || Down(EKeys::Down)) Go -= Ahead;
	if (Down(EKeys::D) || Down(EKeys::Right)) Go += Right;
	if (Down(EKeys::A) || Down(EKeys::Left)) Go -= Right;
	if (!Go.IsZero()) { WantedFocus += Go.GetSafeNormal() * FMath::Max(12.0, WantedDistance * 0.9) * (bFast ? 2.8 : 1) * Delta; bFollow = false; }
	if (Down(EKeys::Q)) WantedYaw += 75 * Delta;
	if (Down(EKeys::E)) WantedYaw -= 75 * Delta;
	if (Hit(EKeys::T)) bFollow = !bFollow;
	if (Hit(EKeys::H)) { WantedFocus = FVector(World->Region().town.x, World->Region().town.y, 0); WantedDistance = 700; bFollow = false; }
	if (Hit(EKeys::L)) World->SetLumen(!World->IsLumenOn());
	if (Hit(EKeys::F1)) bHelp = !bHelp;
	const FKey Tools[] = {EKeys::Escape, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four};
	for (int32 i = 0; i < 5; i++) if (Hit(Tools[i])) Tool = Tool == i ? 0 : i;

	FVector Start, Way;
	double X = 0, Y = 0;
	bHasPoint = PC->GetMousePosition(X, Y) && PC->DeprojectScreenPositionToWorld(X, Y, Start, Way) && World->Pick(Start / 100, Way, Point);
	const FVector2D Now(X, Y);
	if (Down(EKeys::RightMouseButton) || Down(EKeys::MiddleMouseButton))
	{
		if (bDragging) { WantedYaw += (Now.X - Mouse.X) * 0.22; WantedPitch = FMath::Clamp(WantedPitch - (Now.Y - Mouse.Y) * 0.16, -89.0, 4.0); }
		bDragging = true;
	}
	else bDragging = false;
	Mouse = Now;

	const int32 Wheel = int32(Hit(EKeys::MouseScrollUp)) - int32(Hit(EKeys::MouseScrollDown));
	if (Wheel != 0)
	{
		if (Tool && Down(EKeys::LeftControl)) Radius = FMath::Clamp(Radius * (Wheel > 0 ? 1.15 : 1 / 1.15), 8.0, 200.0);
		else
		{
			const double Old = WantedDistance;
			WantedDistance = FMath::Clamp(WantedDistance * (Wheel > 0 ? 0.8 : 1.25), 6.0, 32000.0);
			/* Keep the place below the mouse where it is. */
			if (bHasPoint && !bFollow) WantedFocus += (FVector(Point.X, Point.Y, 0) - WantedFocus) * (1 - WantedDistance / Old) * (Wheel > 0 ? 1.0 : 0.6);
		}
	}
	if (Down(EKeys::RightBracket)) Radius = FMath::Min(200.0, Radius * (1 + Delta));
	if (Down(EKeys::LeftBracket)) Radius = FMath::Max(8.0, Radius / (1 + Delta));

	if (Tool && bHasPoint && Down(EKeys::LeftMouseButton))
	{
		if (Hit(EKeys::LeftMouseButton)) Level = World->Region().land.Height(Point.X, Point.Y);
		World->Use(Brush(Tool - 1), FVector2D(Point), Radius, Strength, Delta, Level);
	}
	if (bFollow)
	{
		FVector P, F;
		World->TrainPlace(P, F);
		WantedFocus = Focus = FVector(P.X, P.Y, 0);
	}
	PlaceCamera(Delta);
}

/** Tests the controls: presses keys and mouse buttons as a player would, and checks what the game does. */
void ARvPlayer::PressKeys(float Delta)
{
	auto* PC = Cast<APlayerController>(GetController());
	auto Key = [&](const FKey& K, bool bDown) { PC->InputKey(FInputKeyEventArgs::CreateSimulated(K, bDown ? IE_Pressed : IE_Released, bDown ? 1 : 0)); };
	auto Check = [&](bool bOk, const TCHAR* Name) { KeyReport += FString::Printf(TEXT("%s  %s\n"), bOk ? TEXT("ok   ") : TEXT("FAILED"), Name); };
	struct FStep { double Seconds; TFunction<void()> Begin, End; };
	Terrain& Land = World->Region().land;
	const FIntPoint Size = GEngine->GameViewport->Viewport->GetSizeXY();
	auto Tap = [&](const FKey& K) { return FStep{0.12, [=] { Key(K, true); }, [=] { Key(K, false); }}; };
	auto Hold = [&](const FKey& K, double Seconds, const TCHAR* Name, TFunction<bool()> Good) { return FStep{Seconds, [=, this] { OldFocus = WantedFocus; OldYaw = WantedYaw; OldDistance = WantedDistance; Key(K, true); }, [=] { Key(K, false); Check(Good(), Name); }}; };
	auto Brushing = [&](const FKey& K, const TCHAR* Name, double Sign) {
		return TArray<FStep>{Tap(K), {0.2, [] {}, [=, this, &Land] { Spot = Point; OldHeight = Land.Height(Spot.X, Spot.Y); Check(bHasPoint && Tool > 0, TEXT("the tool is chosen and the mouse finds the land")); }},
			{1.5, [=] { Key(EKeys::LeftMouseButton, true); }, [=, this, &Land] { Key(EKeys::LeftMouseButton, false); const double Change = Land.Height(Spot.X, Spot.Y) - OldHeight; KeyReport += FString::Printf(TEXT("       height changed %.2f m\n"), Change); Check(Sign == 0 ? FMath::Abs(Change) < 3 : Change * Sign > 1 && Change * Sign < 40, Name); }}};
	};
	TArray<FStep> Steps;
	Steps.Add({0.5, [=] { PC->SetMouseLocation(Size.X / 2, Size.Y * 2 / 3); }, [] {}});
	Steps.Add(Hold(EKeys::W, 0.6, TEXT("W moves the camera"), [this] { return FVector::Dist2D(WantedFocus, OldFocus) > 100; }));
	Steps.Add(Hold(EKeys::Q, 0.6, TEXT("Q turns the camera"), [this] { return WantedYaw > OldYaw + 20; }));
	Steps.Add(Hold(EKeys::MouseScrollUp, 0.1, TEXT("the wheel zooms in"), [this] { return WantedDistance < OldDistance * 0.9; }));
	Steps.Add(Hold(EKeys::MouseScrollDown, 0.1, TEXT("the wheel zooms out"), [this] { return WantedDistance > OldDistance * 1.1; }));
	Steps.Add({0.5, [this] { WantedFocus = FVector(-2600, World->Region().land.RiverY(-2600) + 900, 0); WantedDistance = 500; }, [] {}});
	Steps.Add({0.7, [] {}, [] {}});
	Steps.Append(Brushing(EKeys::One, TEXT("raising land"), 1));
	Steps.Append(Brushing(EKeys::Two, TEXT("lowering land"), -1));
	Steps.Append(Brushing(EKeys::Three, TEXT("smoothing land"), 0));
	Steps.Append(Brushing(EKeys::Four, TEXT("flattening land"), 0));
	Steps.Add({0.12, [=] { Key(EKeys::Four, true); }, [=, this] { Key(EKeys::Four, false); Check(Tool == 0, TEXT("the same number puts the tool away")); }});
	Steps.Add({0.6, [=, this] { OldYaw = ARvWorld::IsLumenOn(); Key(EKeys::L, true); }, [=, this] { Key(EKeys::L, false); Check(ARvWorld::IsLumenOn() != (OldYaw != 0), TEXT("L switches Lumen")); }});
	Steps.Add(Tap(EKeys::T));
	Steps.Add({1, [] {}, [=, this] { FVector P, F; World->TrainPlace(P, F); Check(bFollow && FVector::Dist2D(P, WantedFocus) < 5, TEXT("T follows the train")); }});
	Steps.Add(Tap(EKeys::H));
	Steps.Add({0.5, [] {}, [=, this] { Check(!bFollow && FVector::Dist2D(WantedFocus, FVector(World->Region().town.x, World->Region().town.y, 0)) < 5, TEXT("H goes back to the town")); }});

	if (KeyTime == 0) Steps[KeyStep].Begin();
	KeyTime += Delta;
	if (KeyTime <= Steps[KeyStep].Seconds) return;
	Steps[KeyStep].End();
	KeyTime = 0;
	if (++KeyStep < Steps.Num()) return;
	FFileHelper::SaveStringToFile(KeyReport, *(FPaths::ProjectSavedDir() / TEXT("Tests") / TestName + TEXT(".txt")));
	bKeys = false;
	FGenericPlatformMisc::RequestExit(false);
}

/** Parts of the test, with the seconds that each takes. */
static const TCHAR* PartNames[] = {TEXT("region from above"), TEXT("down to the town"), TEXT("street level"), TEXT("beside the train"), TEXT("fast flight over 32 km"), TEXT("low flight"), TEXT("jump to the far corner"), TEXT("raising and lowering land"), TEXT("back over the region")};
static constexpr double PartSeconds[] = {6, 6, 6, 8, 12, 8, 5, 12, 5};
static constexpr int32 PARTS = 9;

struct FShot { double X, Y, Distance, Yaw, Pitch; const TCHAR* Name; };

/**
 * The graphics card builds its programs when something is drawn for the first time, which can take a third of a second.
 * So look at every kind of view behind the loading picture, before the player gets the controls.
 */
void ARvPlayer::Load(float Delta)
{
	const Vec2 T = World->Region().town;
	FVector P, F;
	World->TrainPlace(P, F);
	const double TrainYaw = FMath::RadiansToDegrees(FMath::Atan2(F.Y, F.X)), River = World->Region().land.RiverY(T.x);
	const FShot Views[] = {{0, 0, 21000, -90, -50}, {0, 0, 9000, -60, -40}, {T.x, T.y, 4200, -70, -28}, {T.x, T.y, 2000, -65, -32}, {T.x, T.y, 1100, -60, -36}, {T.x, T.y, 620, -55, -36},
		{T.x, T.y, 300, -60, -40}, {T.x, T.y, 95, 35, -48}, {T.x, T.y, 28, -70, -9}, {T.x, T.y, 28, 110, -9}, {P.X, P.Y, 32, TrainYaw + 140, -13}, {P.X, P.Y, 12, TrainYaw + 90, -3},
		{T.x, River, 160, 12, -14}, {T.x, River, 14, 100, -5}, {8200, -6400, 900, 45, -20}, {-15500, 15500, 500, -40, -25}, {T.x, T.y, 700, -60, -35}};
	const int32 Count = UE_ARRAY_COUNT(Views);
	const FShot& V = Views[FMath::Min(LoadStep, Count - 1)];
	Focus = WantedFocus = FVector(V.X, V.Y, 0);
	Distance = WantedDistance = V.Distance;
	Yaw = WantedYaw = V.Yaw;
	Pitch = WantedPitch = V.Pitch;
	PlaceCamera(0);
	LoadWait += Delta;
	Settled = World->IsComplete() ? Settled + 1 : 0;
	const bool bLast = LoadStep >= Count - 1;
	const bool bBuilt = !bLast || PipelineStateCache::NumActivePrecacheRequests() == 0;
	if ((Settled > (bLast ? 20 : 6) && bBuilt) || LoadWait > (bLast ? 20 : 4)) { LoadStep++; LoadWait = 0; Settled = 0; }
	Loaded = float(LoadStep) / Count;
	if (LoadStep < Count) return;
	bLoading = false;
	Recent.Empty();
	UE_LOG(LogTemp, Display, TEXT("Riverfold: loading is done"));
}

void ARvPlayer::RunTest(float Delta)
{
	Terrain& Land = World->Region().land;
	const Vec2 T = World->Region().town;
	auto Set = [&](double X, double Y, double D, double InYaw, double InPitch) {
		Focus = WantedFocus = FVector(X, Y, 0); Distance = WantedDistance = D; Yaw = WantedYaw = InYaw; Pitch = WantedPitch = InPitch;
		FocusHeight = FMath::Max(0.0, Land.Height(FMath::Clamp(X, -15990.0, 15990.0), FMath::Clamp(Y, -15990.0, 15990.0)));
	};
	if (bShots)
	{
		FVector P, F;
		World->TrainPlace(P, F);
		const double TrainYaw = FMath::RadiansToDegrees(FMath::Atan2(F.Y, F.X));
		const FShot Shots[] = {{0, 0, 21000, -90, -50, TEXT("1-region")}, {T.x, T.y, 4200, -70, -28, TEXT("2-valley")}, {T.x, T.y, 620, -55, -36, TEXT("3-town")},
			{T.x - 120, T.y + 178, 95, 35, -48, TEXT("4-crossing")}, {T.x + 210, T.y + 30, 130, -20, -70, TEXT("5-crossing-from-above")}, {T.x, T.y, 24, 18, -7, TEXT("6-street")},
			{P.X, P.Y, 34, TrainYaw + 140, -13, TEXT("7-train")}, {8200, -6400, 1500, 30, -16, TEXT("8-hills")}, {-2600, Land.RiverY(-2600) + 260, 160, 12, -24, TEXT("9-shaped-land")}, {T.x, Land.RiverY(T.x) + 40, 240, 10, -9, TEXT("10-river")}};
		const FShot& S = Shots[Shot];
		if (TestWait == 0 && Shot == 8)
		{
			for (int32 i = 0; i < 240; i++) World->Use(Brush::Raise, FVector2D(S.X, S.Y), 60, 1, 1 / 60.0, 0);
			for (int32 i = 0; i < 160; i++) World->Use(Brush::Lower, FVector2D(S.X + 60 + i * 0.5, S.Y - 85), 35, 1, 1 / 60.0, 0);
			for (int32 i = 0; i < 200; i++) World->Use(Brush::Flatten, FVector2D(S.X, S.Y), 32, 1, 1 / 60.0, Land.Height(S.X, S.Y) - 6);
		}
		Set(S.X, S.Y, S.Distance, S.Yaw, S.Pitch);
		PlaceCamera(0);
		TestWait += Delta;
		Settled = World->IsComplete() ? Settled + 1 : 0;
		if (TestWait > 2.5 && (Settled > 90 || TestWait > 20) && TestWait < 1000)
		{
			FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / (TestName + S.Name + TEXT(".png")), false, false);
			TestWait = 1000;
		}
		if (TestWait > 1000.6)
		{
			TestWait = 0; Settled = 0;
			if (++Shot >= UE_ARRAY_COUNT(Shots) || bOneShot) FGenericPlatformMisc::RequestExit(false);
		}
		return;
	}

	if (TestTime < 0)
	{
		/* Start when everything at the first place is there. */
		Set(0, 0, 21000, -90, -50);
		PlaceCamera(0);
		TestWait += Delta;
		if (TestWait > 4 && (World->IsComplete() || TestWait > 25)) TestTime = 0;
		LastCycles = FPlatformTime::Cycles64();
		return;
	}
	const uint64 Cycles = FPlatformTime::Cycles64();
	const float Ms = FPlatformTime::ToMilliseconds64(Cycles - LastCycles);
	LastCycles = Cycles;

	double At = TestTime;
	int32 Part = 0;
	while (Part < PARTS && At >= PartSeconds[Part]) At -= PartSeconds[Part++];
	Frames.Add({float(TestTime), Ms, FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()), float(World->BrushMs), float(World->StreamMs), FMath::Min(Part, PARTS - 1)});
	World->BrushMs = 0;
	if (Part >= PARTS) { FinishTest(); return; }
	const double U = At / PartSeconds[Part], Soft = U * U * (3 - 2 * U);
	switch (Part)
	{
		case 0: Set(0, 0, 21000, -90 + 40 * U, -50); break;
		case 1: Set(T.x * Soft, T.y * Soft, 21000 * FMath::Pow(300 / 21000.0, Soft), -50 - 20 * U, -50 + 18 * Soft); break;
		case 2: Set(T.x + 30 * FMath::Cos(U * 6), T.y + 30 * FMath::Sin(U * 6), 28 + 20 * U, -70 + 200 * U, -9); break;
		case 3: { FVector P, F; World->TrainPlace(P, F); Set(P.X, P.Y, 32, FMath::RadiansToDegrees(FMath::Atan2(F.Y, F.X)) + 140 - 40 * U, -13); break; }
		case 4: Set(-15000 + 30000 * U, -15000 + 30000 * U, 900, 45, -20); break;
		case 5: Set(13000 - 5200 * U, -4000 + 2600 * U, 160, 152, -12); break;
		case 6: Set(-15500, 15500, 500, -40 + 30 * U, -25); break;
		case 7:
		{
			const double X = -2600 + 260 * FMath::Sin(U * 9), Y = Land.RiverY(-2600) + 700 + 160 * FMath::Cos(U * 7);
			Set(-2600, Land.RiverY(-2600) + 700, 520, 20 + 15 * U, -33);
			World->Use(U < 0.4 ? Brush::Raise : U < 0.65 ? Brush::Lower : U < 0.85 ? Brush::Flatten : Brush::Smooth, FVector2D(X, Y), U < 0.5 ? 60 : 110, 1, Delta, 24);
			break;
		}
		case 8: Set(-2600 * (1 - Soft), 0, 520 * FMath::Pow(40.0, Soft), 35 - 60 * U, -33 - 17 * U); break;
	}
	PlaceCamera(Delta);
	TestTime += FMath::Min(Delta, 0.25f);
}

void ARvPlayer::FinishTest()
{
	if (Frames.IsEmpty()) return;
	const FIntPoint Size = GEngine->GameViewport->Viewport->GetSizeXY();
	auto Value = [](const TCHAR* Name) { auto* V = IConsoleManager::Get().FindConsoleVariable(Name); return V ? V->GetString() : FString(); };
	FString Csv = TEXT("time,part,frame_ms,game_ms,render_ms,gpu_ms,brush_ms,stream_ms\n");
	for (const FRvFrame& F : Frames) Csv += FString::Printf(TEXT("%.3f,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f\n"), F.Time, F.Part, F.Ms, F.Game, F.Render, F.Gpu, F.Brush, F.Stream);
	const FPlatformMemoryStats Memory = FPlatformMemory::GetStats();
	FString Text = FString::Printf(TEXT("test %s, %d x %d, inner size %s%%, Lumen %s, memory %.1f GB\n"), *TestName, Size.X, Size.Y, *Value(TEXT("r.ScreenPercentage")), ARvWorld::IsLumenOn() ? TEXT("on") : TEXT("off"), Memory.PeakUsedPhysical / 1e9);
	Text += TEXT("part | fps | average ms | 95% | 99% | longest | over 25 ms | over 50 ms | GPU ms | game ms | render ms\n");
	for (int32 p = -1; p < PARTS; p++)
	{
		TArray<float> Ms;
		double Sum = 0, Gpu = 0, Game = 0, Render = 0;
		int32 Slow = 0, Freeze = 0;
		for (const FRvFrame& F : Frames)
		{
			if (p >= 0 && F.Part != p) continue;
			Ms.Add(F.Ms); Sum += F.Ms; Gpu += F.Gpu; Game += F.Game; Render += F.Render;
			Slow += F.Ms > 25; Freeze += F.Ms > 50;
		}
		if (Ms.IsEmpty()) continue;
		Ms.Sort();
		const int32 N = Ms.Num();
		Text += FString::Printf(TEXT("%s | %.0f | %.1f | %.1f | %.1f | %.1f | %d | %d | %.1f | %.1f | %.1f\n"), p < 0 ? TEXT("all") : PartNames[p], N * 1000 / Sum, Sum / N, Ms[N * 95 / 100], Ms[N * 99 / 100], Ms.Last(), Slow, Freeze, Gpu / N, Game / N, Render / N);
	}
	const FString Base = FPaths::ProjectSavedDir() / TEXT("Tests") / TestName;
	FFileHelper::SaveStringToFile(Csv, *(Base + TEXT(".csv")));
	FFileHelper::SaveStringToFile(Text, *(Base + TEXT(".txt")));
	Frames.Empty();
	FGenericPlatformMisc::RequestExit(false);
}

void ARvPlayer::Tick(float Delta)
{
	Super::Tick(Delta);
	if (!World) return;
	Recent.Add(Delta * 1000);
	if (Recent.Num() > 240) Recent.RemoveAt(0, Recent.Num() - 240);
	if (bLoading) Load(Delta);
	else if (bKeys) { PressKeys(Delta); Play(Delta); }
	else if (bTest) RunTest(Delta);
	else Play(Delta);
}

void ARvHud::DrawHUD()
{
	Super::DrawHUD();
	auto* P = Cast<ARvPlayer>(GetOwningPawn());
	if (!P || !P->World || !Canvas) return;
	const float S = Canvas->ClipY / 1080;
	if (P->bLoading)
	{
		const float W = 420 * S, X = (Canvas->ClipX - W) / 2, Y = Canvas->ClipY * 0.52f;
		DrawRect(FLinearColor(0.012f, 0.03f, 0.028f), 0, 0, Canvas->ClipX, Canvas->ClipY);
		DrawText(TEXT("Riverfold"), FLinearColor(0.93f, 0.9f, 0.82f), X, Y - 74 * S, GEngine->GetLargeFont(), 2.4f * S);
		DrawRect(FLinearColor(0.93f, 0.9f, 0.82f, 0.15f), X, Y, W, 6 * S);
		DrawRect(FLinearColor(1, 0.68f, 0.25f), X, Y, W * P->Loaded, 6 * S);
		return;
	}
	if (P->bTest) return;
	const FLinearColor Panel(0.02f, 0.03f, 0.03f, 0.62f), Pale(0.93f, 0.9f, 0.82f), Warm(1, 0.68f, 0.25f);

	/* The ring of the brush lies on the land. */
	if (P->Tool && P->bHasPoint)
	{
		FVector Before = FVector::ZeroVector;
		for (int32 i = 0; i <= 72; i++)
		{
			const double A = i * UE_TWO_PI / 72, X = P->Point.X + FMath::Cos(A) * P->Radius, Y = P->Point.Y + FMath::Sin(A) * P->Radius;
			const double Z = FMath::Max(0.0, P->World->Region().land.Height(FMath::Clamp(X, -15999.0, 15998.0), FMath::Clamp(Y, -15999.0, 15998.0)));
			const FVector Q = Project(FVector(X, Y, Z + 0.4) * 100);
			if (i > 0 && Q.Z > 0 && Before.Z > 0) DrawLine(Before.X, Before.Y, Q.X, Q.Y, Warm, 2 * S);
			Before = Q;
		}
	}
	/* Four tools. */
	const TCHAR* Names[] = {TEXT("Raise"), TEXT("Lower"), TEXT("Smooth"), TEXT("Flatten")};
	const float W = 92 * S, H = 58 * S, Gap = 8 * S, Left = Canvas->ClipX / 2 - (4 * W + 3 * Gap) / 2, Top = Canvas->ClipY - H - 18 * S;
	UFont* Font = GEngine->GetMediumFont();
	for (int32 i = 0; i < 4; i++)
	{
		const float X = Left + i * (W + Gap);
		const bool bOn = P->Tool == i + 1;
		DrawRect(bOn ? Warm.CopyWithNewOpacity(0.85f) : Panel, X, Top, W, H);
		const FLinearColor Ink = bOn ? FLinearColor::Black : Pale;
		DrawText(FString::FromInt(i + 1), Ink, X + 7 * S, Top + 4 * S, Font, S * 0.9f);
		DrawText(Names[i], Ink, X + 14 * S, Top + 28 * S, Font, S * 1.1f);
	}
	double Sum = 0, Worst = 0;
	for (float Ms : P->Recent) { Sum += Ms; Worst = FMath::Max(Worst, double(Ms)); }
	DrawRect(Panel, 14 * S, 14 * S, 255 * S, 30 * S);
	DrawText(FString::Printf(TEXT("%.0f fps   longest %.0f ms   Lumen %s"), P->Recent.Num() * 1000 / FMath::Max(1.0, Sum), Worst, P->World->IsLumenOn() ? TEXT("on") : TEXT("off")), Pale, 22 * S, 20 * S, Font, S);
	if (!P->bHelp) return;
	const TCHAR* Help[] = {TEXT("W A S D   move (Shift: faster)"), TEXT("Wheel   zoom to the mouse"), TEXT("Right mouse, Q, E   turn"), TEXT("1 2 3 4   tools, left mouse to use"), TEXT("Ctrl + wheel   size of the brush"), TEXT("T   follow the train"), TEXT("H   back to the town"), TEXT("L   Lumen on or off"), TEXT("F1   hide this"), TEXT("Alt + F4   stop")};
	DrawRect(Panel, 14 * S, 52 * S, 255 * S, 10 * S + UE_ARRAY_COUNT(Help) * 20 * S);
	for (int32 i = 0; i < UE_ARRAY_COUNT(Help); i++) DrawText(Help[i], Pale, 22 * S, (57 + i * 20) * S, Font, S);
}

ARvGameMode::ARvGameMode()
{
	DefaultPawnClass = ARvPlayer::StaticClass();
	HUDClass = ARvHud::StaticClass();
}

void ARvGameMode::StartPlay()
{
	GetWorld()->SpawnActor<ARvWorld>()->Setup();
	Super::StartPlay();
}
