// What costs what: the low flight again and again, each time without one part of the picture or with another setting. One run with -RvTest=NAME -RvCosts gives the whole table.
#include "RvPlayer.h"
#include "RvWorld.h"
#include "RvPatch.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "DynamicRHI.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

using namespace rv;

/** Call it in each frame: new squares come while the camera flies. */
void ARvWorld::Leave(ELeave What)
{
	static TSet<UPrimitiveComponent*> Gone, Shadeless;
	/* Not with SetVisibility: seeing through things uses that. */
	auto Show = [](UPrimitiveComponent* C, bool bHide) {
		if (!C || Gone.Contains(C) == bHide) return;
		if (bHide) Gone.Add(C); else Gone.Remove(C);
		C->SetHiddenInGame(bHide);
	};
	auto Shade = [](UPrimitiveComponent* C, bool bNone) {
		if (!C || Shadeless.Contains(C) == bNone) return;
		if (bNone) Shadeless.Add(C); else Shadeless.Remove(C);
		C->SetCastShadow(!bNone);
	};
	for (auto& [Key, C] : Cells) for (UInstancedStaticMeshComponent* Part : C.Parts) { Show(Part, What == ELeave::Trees); if (What == ELeave::TreeShadows || Shadeless.Contains(Part)) Shade(Part, What == ELeave::TreeShadows); }
	for (FRvTuft& T : Tufts) for (auto& Part : T.Parts) Show(Part, What == ELeave::Grass);
	for (auto& [Key, C] : HomeCells)
	{
		const bool bHide = What == ELeave::Houses || (What == ELeave::FarHouses && C.Level <= 1);
		for (auto& [Piece, Part] : C.Parts) { Show(Part.Component, bHide); Shade(Part.Component, What == ELeave::HouseShadows); }
		Show(C.Bodies, bHide);
		Show(C.Far, bHide);
	}
	LeaveNear(What == ELeave::Near);
	/* The land in one colour without any work: what is left out is what the colours of M_Land cost. */
	static bool bPlain = false;
	if (What == ELeave::LandColours || bPlain)
	{
		bPlain = What == ELeave::LandColours;
		UMaterialInterface* Colours = bPlain ? UMaterial::GetDefaultMaterial(MD_Surface) : LandMaterial.Get();
		for (FRvNode& N : Nodes) if (N.Component && N.Component->GetMaterial(0) != Colours) N.Component->SetMaterial(0, Colours);
	}
	for (auto& [Key, C] : LineCells)
	{
		for (auto& Part : C.Parts) Show(Part, What == ELeave::Lines);
		Show(C.Sleepers, What == ELeave::Lines);
	}
	static ELeave Was = ELeave::Nothing;
	if (Was == What) return;
	Was = What;
	if (Cloud) Cloud->SetVisibility(What != ELeave::Clouds);
	if (!SunLight) return;
	SunLight->SetVisibility(What != ELeave::Sun);
	SunLight->bCastCloudShadows = What != ELeave::CloudShadows;
	SunLight->MarkRenderStateDirty();
}

void ARvWorld::TurnSun(double Degrees)
{
	if (!SunLight) return;
	static const FRotator First = SunLight->GetComponentRotation();
	SunLight->SetWorldRotation(FRotator(First.Pitch, First.Yaw + Degrees, First.Roll));
}

namespace
{
	using ELeave = ARvWorld::ELeave;
	struct FTry
	{
		const TCHAR* Name;
		ELeave What = ELeave::Nothing;
		const TCHAR* Settings = nullptr; ///< Variables of Unreal and what they get: "r.One=1;r.Two=2".
		double Turn = 0, Step = 0;       ///< The sun, in degrees for each second, and how far in one go.
		bool bNoLumen = false;
		double Shade = 0;                ///< Trees farther than this throw no shadow. Metres.
		const TCHAR* Word = nullptr;     ///< Cheaper, and maybe nobody sees it: -RvTry=WORD plays with it, and -RvCosts=cheap measures only these.
	};
	const FTry Tries[] = {
		{TEXT("no trees"), ELeave::Trees}, {TEXT("trees without shadow"), ELeave::TreeShadows}, {TEXT("no grass"), ELeave::Grass}, {TEXT("no things near the camera"), ELeave::Near},
		{TEXT("no houses, industries, stations"), ELeave::Houses}, {TEXT("the same, only the far squares"), ELeave::FarHouses}, {TEXT("the same, without shadow"), ELeave::HouseShadows}, {TEXT("no roads and tracks"), ELeave::Lines},
		{TEXT("no clouds"), ELeave::Clouds}, {TEXT("clouds without shadow"), ELeave::CloudShadows}, {TEXT("no sun at all"), ELeave::Sun}, {TEXT("the land in one colour"), ELeave::LandColours}, {TEXT("no Lumen"), ELeave::Nothing, nullptr, 0, 0, true},
		/* As in play, where half a circle takes 17 minutes. In all other tests the sun stands still. */
		{TEXT("the sun moves"), ELeave::Nothing, nullptr, 0.18, 0}, {TEXT("the sun moves, 0.1 degree at a time"), ELeave::Nothing, nullptr, 0.18, 0.1}, {TEXT("the sun moves, 0.25 degree at a time"), ELeave::Nothing, nullptr, 0.18, 0.25},
		{TEXT("sharpness 50"), ELeave::Nothing, TEXT("r.ScreenPercentage=50")},
		/* One step below the highest of Unreal. */
		{TEXT("light one step lower"), ELeave::Nothing, TEXT("sg.GlobalIlluminationQuality=2")}, {TEXT("reflections one step lower"), ELeave::Nothing, TEXT("sg.ReflectionQuality=2")},
		{TEXT("smooth edges one step lower"), ELeave::Nothing, TEXT("sg.AntiAliasingQuality=2")}, {TEXT("clouds and air one step lower"), ELeave::Nothing, TEXT("sg.EffectsQuality=2")},
		{TEXT("finish of the picture one step lower"), ELeave::Nothing, TEXT("sg.PostProcessQuality=2")}, {TEXT("shadows half as sharp"), ELeave::Nothing, TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectional=1")},
		/* Cheaper, and maybe nobody sees it. These come after the steps above: Unreal's steps no longer reach a variable that was set by hand. */
		{TEXT("smooth edges kept at the size of the screen"), ELeave::Nothing, TEXT("r.TSR.History.ScreenPercentage=100"), 0, 0, false, 0, TEXT("history")},
		{TEXT("shadows with half the rays"), ELeave::Nothing, TEXT("r.Shadow.Virtual.SMRT.RayCountDirectional=4;r.Shadow.Virtual.SMRT.SamplesPerRayDirectional=4"), 0, 0, false, 0, TEXT("rays")},
		{TEXT("no coarse shadows for what is not solid"), ELeave::Nothing, TEXT("r.Shadow.Virtual.MarkCoarsePagesDirectional=0"), 0, 0, false, 0, TEXT("coarse")},
		{TEXT("shapes to one and a half pixels"), ELeave::Nothing, TEXT("r.Nanite.MaxPixelsPerEdge=1.5"), 0, 0, false, 0, TEXT("shapes")},
		{TEXT("no reflections on leaves"), ELeave::Nothing, TEXT("r.Lumen.Reflections.MaxRoughnessToTraceForFoliage=0"), 0, 0, false, 0, TEXT("leaves")},
		{TEXT("reflections for one in four pixels"), ELeave::Nothing, TEXT("r.Lumen.Reflections.DownsampleFactor=2"), 0, 0, false, 0, TEXT("mirrors")},
		{TEXT("light measured in fewer places"), ELeave::Nothing, TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor=24"), 0, 0, false, 0, TEXT("places")},
		{TEXT("light at the same time as the rest"), ELeave::Nothing, TEXT("r.LumenScene.Lighting.AsyncCompute=1;r.Lumen.DiffuseIndirect.AsyncCompute=1;r.Lumen.Reflections.AsyncCompute=1"), 0, 0, false, 0, TEXT("beside")},
		{TEXT("trees beyond 1200 m without shadow"), ELeave::Nothing, nullptr, 0, 0, false, 1200, TEXT("shade")},
		{TEXT("five of these together: history, rays, coarse, shapes, leaves"), ELeave::Nothing, TEXT("r.TSR.History.ScreenPercentage=100;r.Shadow.Virtual.SMRT.RayCountDirectional=4;r.Shadow.Virtual.SMRT.SamplesPerRayDirectional=4;r.Shadow.Virtual.MarkCoarsePagesDirectional=0;r.Nanite.MaxPixelsPerEdge=1.5;r.Lumen.Reflections.MaxRoughnessToTraceForFoliage=0"), 0, 0, false, 0, TEXT("five")},
	};
	constexpr int32 TRIES = UE_ARRAY_COUNT(Tries), BLOCK = 4; // The usual picture comes back after every fourth, so that a graphics card that gets warm is seen.
	constexpr double WAIT = 2, STAND = 2, FLY = 8, LOOK = 1.6; // Seconds. The last is for a picture, and not measured.
	struct FSum
	{
		double Ms = 0, Gpu = 0;
		TArray<float> All;
		void Add(float M, float G) { Ms += M; Gpu += G; All.Add(M); }
		double Frame() const { return Ms / FMath::Max(1, All.Num()); }
		double Card() const { return Gpu / FMath::Max(1, All.Num()); }
	};
	struct FRow { int32 Try = -1; FSum Town, Flight; };
	struct FSetting { FString Name, Old; float Value = 0; };
	TArray<FSetting> Of(const TCHAR* Settings)
	{
		TArray<FSetting> Out;
		TArray<FString> Parts;
		if (Settings) FString(Settings).ParseIntoArray(Parts, TEXT(";"));
		for (const FString& P : Parts)
		{
			FString Name, Value;
			if (P.Split(TEXT("="), &Name, &Value)) Out.Add({Name, FString(), FCString::Atof(*Value)});
		}
		return Out;
	}
	IConsoleVariable* Variable(const FString& Name) { return IConsoleManager::Get().FindConsoleVariable(*Name); }
	/** What the settings of all rows were before anything changed: a row that sets the usual value measures nothing. */
	FString Before()
	{
		FString Text;
		for (const FTry& T : Tries) for (const FSetting& S : Of(T.Settings))
		{
			IConsoleVariable* V = Variable(S.Name);
			if (!V) Text += FString::Printf(TEXT("Unreal has no %s, so the row \"%s\" is not whole.\n"), *S.Name, T.Name);
			else if (FMath::IsNearlyEqual(V->GetFloat(), S.Value)) Text += FString::Printf(TEXT("%s is %s already, so it does nothing in the row \"%s\".\n"), *S.Name, *V->GetString(), T.Name);
			else if (!Text.Contains(S.Name + TEXT(" was "))) Text += FString::Printf(TEXT("%s was %s.\n"), *S.Name, *V->GetString());
		}
		return Text;
	}

	/** Beside the usual pictures before and after it. */
	template <class F> double Saves(const TArray<FRow>& Rows, int32 Row, F&& Of)
	{
		int32 A = Row, B = Row;
		while (A > 1 && Rows[A].Try >= 0) A--;
		while (B + 1 < Rows.Num() && Rows[B].Try >= 0) B++;
		return (Of(Rows[A]) + Of(Rows[B])) / 2 - Of(Rows[Row]);
	}

	FString Table(TArray<FRow>& Rows, const FString& Test, const FString& First)
	{
		double Least = 1e9, Most = 0;
		for (int32 i = 1; i < Rows.Num(); i++) if (Rows[i].Try < 0) { Least = FMath::Min(Least, Rows[i].Flight.Card()); Most = FMath::Max(Most, Rows[i].Flight.Card()); }
		FString Text = FString::Printf(TEXT("What costs what, test %s. Milliseconds of the graphics card. A saving below %.2f means nothing: so much differ the usual pictures.\n"), *Test, Most - Least);
		Text += First;
		Text += TEXT("what | flight | saves | town | saves | whole frame of the flight | saves | 99% below\n");
		for (int32 i = 1; i < Rows.Num(); i++)
		{
			FRow& R = Rows[i];
			TArray<float> Sorted = R.Flight.All;
			Sorted.Sort();
			const double Fly = R.Flight.Card(), Town = R.Town.Card(), Whole = R.Flight.Frame(), Late = Sorted.IsEmpty() ? 0.0 : double(Sorted[Sorted.Num() * 99 / 100]);
			if (R.Try < 0) Text += FString::Printf(TEXT("as usual | %.2f | | %.2f | | %.2f | | %.1f\n"), Fly, Town, Whole, Late);
			else Text += FString::Printf(TEXT("%s | %.2f | %.2f | %.2f | %.2f | %.2f | %.2f | %.1f\n"), Tries[R.Try].Name, Fly, Saves(Rows, i, [](const FRow& Q) { return Q.Flight.Card(); }),
				Town, Saves(Rows, i, [](const FRow& Q) { return Q.Town.Card(); }), Whole, Saves(Rows, i, [](const FRow& Q) { return Q.Flight.Frame(); }), Late);
		}
		return Text;
	}
}

bool ARvPlayer::TryCosts(float Delta)
{
	static const bool bCheap = [] { FString Which; return FParse::Value(FCommandLine::Get(), TEXT("RvCosts="), Which) && Which == TEXT("cheap"); }();
	static const bool bAsked = bCheap || FParse::Param(FCommandLine::Get(), TEXT("RvCosts"));
	if (!bAsked) return false;
	static const FString First = Before();
	/* The first lap only warms up. */
	static const TArray<int32> Order = [] {
		TArray<int32> O;
		O.Add(-1);
		int32 n = 0;
		for (int32 i = 0; i < TRIES; i++)
		{
			if (bCheap && !Tries[i].Word) continue;
			if (n++ % BLOCK == 0) O.Add(-1);
			O.Add(i);
		}
		O.Add(-1);
		return O;
	}();
	static const FTry Usual{TEXT("as usual")};
	static TArray<FRow> Rows;
	static double In = 0, Turned = 0;
	static TArray<FSetting> Old;
	static bool bLooked = false;
	if (Rows.IsEmpty()) Rows.AddDefaulted();

	const uint64 Cycles = FPlatformTime::Cycles64();
	const float Ms = float(FPlatformTime::ToMilliseconds64(Cycles - LastCycles)), Card = float(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
	LastCycles = Cycles;
	auto Now = []() -> const FTry& { const int32 T = Order[Rows.Num() - 1]; return T >= 0 ? Tries[T] : Usual; };
	auto Switch = [&](bool bOn) {
		const FTry& T = Now();
		if (bOn)
		{
			Old = Of(T.Settings);
			for (FSetting& S : Old) if (IConsoleVariable* V = Variable(S.Name)) { S.Old = V->GetString(); V->Set(S.Value, ECVF_SetByCode); }
		}
		else
		{
			for (const FSetting& S : Old) if (IConsoleVariable* V = Variable(S.Name)) V->Set(*S.Old, ECVF_SetByCode);
			Old.Reset();
		}
		World->TreeShade = bOn ? T.Shade : 0;
		if (T.bNoLumen) ARvWorld::SetLumen(!bOn);
		if (!bOn && T.Turn > 0) World->TurnSun(0);
		Turned = 0;
	};
	/* First still over the town, then the low flight of the test. What comes in the first seconds of each doesn't count. */
	if (In >= WAIT && In < WAIT + STAND) Rows.Last().Town.Add(Ms, Card);
	else if (In >= WAIT + STAND + WAIT && In < WAIT + STAND + WAIT + FLY) Rows.Last().Flight.Add(Ms, Card);
	In += FMath::Min(Delta, 0.25f);
	/* At the end of the flight the camera stands still, always in the same place: a picture of each row, to lay side by side. */
	if (!bLooked && In >= WAIT + STAND + WAIT + FLY + LOOK / 2)
	{
		bLooked = true;
		const FString Name = FString::Printf(TEXT("%s-%02d-%s.png"), *TestName, Rows.Num() - 1, *FString(Now().Name).Replace(TEXT(" "), TEXT("-")).Replace(TEXT(","), TEXT("")).Replace(TEXT(":"), TEXT("")).Replace(TEXT("."), TEXT("")));
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Tests") / Name, false, false);
	}
	if (In >= WAIT + STAND + WAIT + FLY + LOOK)
	{
		In = 0;
		bLooked = false;
		Switch(false);
		if (Rows.Num() == Order.Num())
		{
			FFileHelper::SaveStringToFile(Table(Rows, TestName, First), *(FPaths::ProjectSavedDir() / TEXT("Tests") / TestName + TEXT(".txt")));
			World->Leave(ELeave::Nothing);
			RvQuit(TEXT("the test is done"));
			return true;
		}
		Rows.AddDefaulted();
		Rows.Last().Try = Order[Rows.Num() - 1];
		Switch(true);
	}
	const FTry& Is = Now();
	World->Leave(Is.What);
	if (Is.Turn > 0) { Turned += Is.Turn * Delta; World->TurnSun(Is.Step > 0 ? FMath::FloorToDouble(Turned / Is.Step) * Is.Step : Turned); }
	const Vec2 T = World->Home();
	const double U = FMath::Clamp((In - WAIT - STAND - WAIT) / FLY, 0.0, 1.0);
	Focus = WantedFocus = In < WAIT + STAND ? FVector(T.x, T.y, 0) : FVector(T.x + 5200 * U - 2600, T.y + 2600 * U - 3000, 0);
	Distance = WantedDistance = 160; Yaw = WantedYaw = 20; Pitch = WantedPitch = -12;
	FocusHeight = World->Surface(Focus.X, Focus.Y);
	PlaceCamera(Delta);
	return true;
}

/** To play or fly with something cheaper: -RvTry=history+rays. The words are in the table above. */
void ARvPlayer::TryCheaper()
{
	static bool bDone = false;
	if (bDone || !World) return;
	bDone = true;
	FString Asked;
	if (!FParse::Value(FCommandLine::Get(), TEXT("RvTry="), Asked)) return;
	TArray<FString> Words;
	Asked.ParseIntoArray(Words, TEXT("+"));
	for (const FString& Word : Words)
	{
		const FTry* T = nullptr;
		for (const FTry& Q : Tries) if (Q.Word && Word == Q.Word) T = &Q;
		if (!T) { UE_LOG(LogTemp, Warning, TEXT("-RvTry knows no %s."), *Word); continue; }
		for (const FSetting& S : Of(T->Settings)) if (IConsoleVariable* V = Variable(S.Name))
		{
			UE_LOG(LogTemp, Display, TEXT("%s: %s was %s, now %g."), *Word, *S.Name, *V->GetString(), S.Value);
			V->Set(S.Value, ECVF_SetByCode);
		}
		if (T->Shade > 0) World->TreeShade = T->Shade;
	}
}
