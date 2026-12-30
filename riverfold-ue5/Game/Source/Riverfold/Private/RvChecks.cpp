/* What a person would try after a new build, done with the real mouse and keys and with fixed cameras. Each check ends with one line that says ok or FAILED, and most with a picture.
 *     Scripts/dev.sh checks            starts the game twice: the second start looks whether the changed key is still there
 *     Scripts/dev.sh checks shore      only one of them: shore glass photo view map group language loads keys restart
 * That is -RvKeys -RvChecks or -RvChecks=shore. The report and the pictures are in Saved/Tests, and the log has the same lines behind "Riverfold check:". See "The checks by themselves" in Docs/next-build.md. */
#include "RvPlayer.h"
#include "RvWorld.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMemory.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "rvui/vehicles.h"
#include <functional>
#include <vector>

using namespace rv;

namespace
{
	/** It begins, waits until it is ready but not longer than Most, and ends. Without Ready it waits the whole time. */
	struct FStep { double Most = 0; std::function<void()> Begin; std::function<bool()> Ready; std::function<void()> End; };

	/** Loading a game makes a new level with a new player, so what the checks know is kept beside them. */
	struct FRun
	{
		TArray<FString> Parts;               ///< What is still to do.
		FString Part, Report;
		int32 Good = 0, Bad = 0;
		bool bStarted = false;
		std::vector<FStep> Steps;
		size_t Step = 0;
		double Time = 0;
		bool bBegun = false;
		/* Loading. */
		bool bLoads = false;
		int32 Loads = 0, Edges = 0, Vehicles = 0;
		double Used[4] = {};                 ///< Megabytes: before, and after each time.
		/* What a check remembers. */
		TArray<FVector> Spots;               ///< Banks: a place, and in Z the direction to the water in degrees.
		int32 Spot = -1;
		double Solid = 0, Hidden = 0, Turned = 0;
		bool bWheel = false;
		FVector2D Aim = FVector2D::ZeroVector, To = FVector2D::ZeroVector, Goal = FVector2D::ZeroVector;
		TArray<FString> Files;
		uint32 Group = 0;
	};
	/** Never deleted: see RvBeforeEnd. */
	FRun& Run() { static FRun* const Is = new FRun; return *Is; }
}

bool ARvPlayer::TestsChecks()
{
	static const bool bAsked = [] { FString Name; const TCHAR* Line = FCommandLine::Get(); return FParse::Param(Line, TEXT("RvKeys")) && (FParse::Param(Line, TEXT("RvChecks")) || FParse::Value(Line, TEXT("RvChecks="), Name)); }();
	return bAsked;
}

void ARvPlayer::PressChecks(float Delta)
{
	auto* PC = Cast<APlayerController>(GetController());
	if (!PC || !GEngine || !GEngine->GameViewport || !GEngine->GameViewport->Viewport) return;
	FRun& R = Run();
	const FString Base = FPaths::ProjectSavedDir() / TEXT("Tests") / (TestName.IsEmpty() ? FString(TEXT("checks")) : TestName);
	/* The steps live longer than this function, so everything below is copied into them: no references to what lies here. */
	auto Note = [](const FString& Text) { Run().Report += TEXT("       ") + Text + TEXT("\n"); UE_LOG(LogTemp, Display, TEXT("Riverfold check:        %s"), *Text); };
	auto Check = [Base](bool bOk, const FString& Name) {
		FRun& Is = Run();
		(bOk ? Is.Good : Is.Bad)++;
		const FString Line = FString(bOk ? TEXT("ok     ") : TEXT("FAILED ")) + Is.Part + TEXT(": ") + Name;
		Is.Report += Line + TEXT("\n");
		UE_LOG(LogTemp, Display, TEXT("Riverfold check: %s"), *Line);
		FFileHelper::SaveStringToFile(Is.Report, *(Base + TEXT(".txt"))); // Each time: also when the game breaks halfway.
	};

	/* The first time. */
	if (!R.bStarted)
	{
		R.bStarted = true;
		FString Only;
		FParse::Value(FCommandLine::Get(), TEXT("RvChecks="), Only);
		if (Only.IsEmpty()) R.Parts = {TEXT("shore"), TEXT("glass"), TEXT("photo"), TEXT("view"), TEXT("map"), TEXT("group"), TEXT("language"), TEXT("loads"), TEXT("keys")};
		else R.Parts = {Only};
		if (Only != TEXT("restart")) GRvTaste.keys.clear(); // A run that broke may have left one behind.
	}

	auto Key = [this](const FKey& K, bool bDown) { if (auto* Hand = Cast<APlayerController>(GetController())) Hand->InputKey(FInputKeyEventArgs::CreateSimulated(K, bDown ? IE_Pressed : IE_Released, bDown ? 1 : 0)); };
	auto Place = [this](const FVector2D& At) { if (auto* Hand = Cast<APlayerController>(GetController())) Hand->SetMouseLocation(int32(At.X), int32(At.Y)); };
	auto InSight = [this](const FVector2D& P, FVector2D& At) { const auto* Hand = Cast<APlayerController>(GetController()); return Hand && Hand->ProjectWorldLocationToScreen(FVector(P.X, P.Y, World->Surface(P.X, P.Y)) * 100, At); };

	auto Do = [](std::function<void()> What) { Run().Steps.push_back({0, std::move(What), nullptr, nullptr}); };
	auto Wait = [](double Seconds) { Run().Steps.push_back({Seconds, nullptr, nullptr, nullptr}); };
	auto Until = [](double Most, std::function<bool()> Ready) { Run().Steps.push_back({Most, nullptr, std::move(Ready), nullptr}); };
	auto Snap = [Base, Wait, Do](const TCHAR* Name) {
		const FString File = Base + TEXT("-") + Name + TEXT(".png");
		Do([File] { FScreenshotRequest::RequestScreenshot(File, true, false); });
		Wait(0.6);
	};
	auto Hold = [Do, Wait, Key](const FKey& K, double Seconds) { Do([Key, K] { Key(K, true); }); Wait(Seconds); Do([Key, K] { Key(K, false); }); Wait(0.1); };
	auto Tap = [Hold](const FKey& K) { Hold(K, 0.12); };
	/** Fixed cameras. It is there at once, and the land around it is made. */
	auto Look = [this, Do, Wait, Until](double X, double Y, double Far, double InYaw, double InPitch) {
		Do([this, X, Y, Far, InYaw, InPitch] {
			CloseUi(); ChooseTool(RvLook); bFollow = false;
			Focus = WantedFocus = FVector(X, Y, 0); Distance = WantedDistance = Far; Yaw = WantedYaw = InYaw; Pitch = WantedPitch = InPitch;
			FocusHeight = World->Surface(X, Y);
		});
		Wait(0.5);
		Until(12, [this] { return World->IsComplete(); });
		Wait(1);
	};
	/** Finds something to click on, waits for it, goes there with the mouse and clicks. */
	using FFind = std::function<bool(FVector2D&)>;
	auto Click = [Do, Wait, Until, Tap, Place, Check](FFind Find, const FString& Name) {
		Until(5, [Find] { FVector2D At; return Find(At); });
		Do([Find, Place, Check, Name] { FVector2D At; if (Find(At)) Place(At); else Check(false, TEXT("not there to click on: ") + Name); });
		Wait(0.3);
		Do([Find, Place] { FVector2D At; if (Find(At)) Place(At); }); // Windows can still move when they open.
		Wait(0.15);
		Tap(EKeys::LeftMouseButton);
		Wait(0.3);
	};
	auto Button = [this](ERvAct Act, int32 Value) -> FFind {
		return [this, Act, Value](FVector2D& At) { for (int32 i = Buttons.Num() - 1; i >= 0; i--) if (Buttons[i].Act == Act && Buttons[i].Value == Value) { At = Buttons[i].Box.GetCenter(); return true; } return false; };
	};
	/* A button, a row or a cell in a window of the library Ui, by what it does. */
	auto Ui = [this](std::function<bool(const rvui::Act&)> Good) -> FFind {
		return [this, Good](FVector2D& At) {
			for (int32 i = Buttons.Num() - 1; i >= 0; i--) if (Buttons[i].Act == ERvAct::Ui && Buttons[i].Value >= 0 && Buttons[i].Value < int32(UiActs.size()) && Good(UiActs[Buttons[i].Value].Act)) { At = Buttons[i].Box.GetCenter(); return true; }
			return false;
		};
	};
	/* The first button for a key of this in the window with all keys. */
	auto KeyButton = [this](const char* Deed) -> FFind {
		const std::string Asks = std::string("Press a key for \"") + Deed + "\"";
		return [this, Asks](FVector2D& At) {
			for (int32 i = Buttons.Num() - 1; i >= 0; i--)
			{
				const int32 Need = -Buttons[i].Value - 1;
				if (Buttons[i].Act != ERvAct::Ui || Buttons[i].Value >= 0 || Need >= int32(UiNeeds.size())) continue;
				const rvui::Button& B = UiNeeds[Need].first;
				if (B.id != 1 || B.input.need != rvui::Need::Key || !B.input.question.starts_with(Asks)) continue;
				At = Buttons[i].Box.GetCenter();
				return ButtonAt(At) == i;
			}
			return false;
		};
	};
	/* The middle of the left half of a row, so not one of its buttons. */
	auto RowAt = [this](rvui::Window Which, uint64 Row) -> FFind {
		return [this, Which, Row](FVector2D& At) {
			const int32 Index = Panes.IndexOfByPredicate([Which](const FPane& P) { return P.Ask.window == Which; });
			if (Index < 0) return false;
			for (const FUiSpot& S : UiSpots) if (S.Slot == Panes[Index].Slot && !S.bButton && !S.Spot.cell && S.Spot.row == Row) { At = S.Box.Min + S.Box.GetSize() * FVector2D(0.25, 0.5); return true; }
			return false;
		};
	};

	auto Build = [&](const FString& Part) {
		if (Part == TEXT("shore"))
		{
			/* The strip along the water, from twenty metres high. Not every bank has one, so it tries some. */
			Do([this] {
				FRun& Is = Run();
				const Vec2 H = World->Home();
				const Terrain& Land = World->Land();
				Is.Spots.Reset(); Is.Spot = -1;
				for (double Far = 200; Far < 9000 && Is.Spots.Num() < 6; Far += 60) for (int32 k = 0; k < 40 && Is.Spots.Num() < 6; k++)
				{
					const Vec2 P{H.x + Far * FMath::Cos(k * UE_DOUBLE_TWO_PI / 40), H.y + Far * FMath::Sin(k * UE_DOUBLE_TWO_PI / 40)};
					if (FMath::Abs(P.x) > World->Reach() - 300 || FMath::Abs(P.y) > World->Reach() - 300 || Land.Water(P.x, P.y) != Terrain::NO_WATER) continue;
					bool bNew = true;
					for (const FVector& Old : Is.Spots) bNew &= FVector2D::Distance(FVector2D(Old.X, Old.Y), FVector2D(P.x, P.y)) > 400;
					for (int32 d = 0; d < 8 && bNew; d++)
					{
						const Vec2 Out{FMath::Cos(d * UE_DOUBLE_TWO_PI / 8), FMath::Sin(d * UE_DOUBLE_TWO_PI / 8)}, Wet = P + Out * 12, Deep = P + Out * 60;
						if (Land.Water(Wet.x, Wet.y) == Terrain::NO_WATER || Land.Water(Deep.x, Deep.y) == Terrain::NO_WATER) continue;
						Is.Spots.Add(FVector(P.x + Out.x * 8, P.y + Out.y * 8, d * 45.0));
						bNew = false;
					}
				}
				CloseUi(); ChooseTool(RvLook); bFollow = false;
			});
			for (int32 i = 0; i < 6; i++)
			{
				Do([this, i] {
					FRun& Is = Run();
					if (Is.Spot >= 0 || i >= Is.Spots.Num()) return;
					const FVector& P = Is.Spots[i];
					Focus = WantedFocus = FVector(P.X, P.Y, 0); Distance = WantedDistance = 28; Yaw = WantedYaw = P.Z + 35; Pitch = WantedPitch = -45;
					FocusHeight = World->Surface(P.X, P.Y);
				});
				Until(8, [this, i] {
					FRun& Is = Run();
					if (Is.Spot >= 0 || i >= Is.Spots.Num()) return true;
					if (World->ShoresNear(FVector2D(Is.Spots[i].X, Is.Spots[i].Y), 200) > 0 && World->IsComplete()) Is.Spot = i;
					return Is.Spot >= 0;
				});
			}
			Do([Check, Note] { const FRun& Is = Run(); Check(Is.Spot >= 0, TEXT("a bank near the camera has its strip of wet ground and small waves")); if (Is.Spot >= 0) Note(FString::Printf(TEXT("at %.0f, %.0f, the camera is 20 m high; %d banks found"), Is.Spots[Is.Spot].X, Is.Spots[Is.Spot].Y, Is.Spots.Num())); });
			Wait(1);
			Snap(TEXT("shore"));
			auto Mean = [this] { double Sum = 0; for (const float Ms : Recent) Sum += Ms; return Recent.Num() ? Sum / Recent.Num() : 0; };
			Do([this] { Recent.Empty(); });
			Wait(2.5);
			Do([this, Mean] { Run().Solid = Mean(); World->HideShores(true); });
			Wait(0.5);
			Do([this] { Recent.Empty(); });
			Wait(2.5);
			Do([this, Mean] { Run().Hidden = Mean(); });
			Snap(TEXT("shore-without"));
			Do([this, Check] {
				World->HideShores(false);
				const FRun& Is = Run();
				Check(Is.Solid - Is.Hidden < 1.5, FString::Printf(TEXT("the strip costs %.2f ms in a frame (%.2f with it, %.2f without)"), Is.Solid - Is.Hidden, Is.Solid, Is.Hidden));
			});
		}
		else if (Part == TEXT("glass"))
		{
			const Vec2 H = World->Home();
			Look(H.x, H.y, 260, -60, -38);
			auto Least = [this] { double L = 1; for (const double Is : World->GlassNow().shown) L = FMath::Min(L, Is); return L; };
			auto Most = [this] { double L = 0; for (const double Is : World->GlassNow().shown) L = FMath::Max(L, Is); return L; };
			Do([Check, Least] { Check(Least() > 0.99, TEXT("before the key nothing is glass")); });
			Snap(TEXT("glass-before"));
			Do([Key] { Key(EKeys::C, true); });
			Wait(2);
			Do([this, Check, Note, Most] { Check(Most() < 0.35, TEXT("holding C makes everything glass")); Check(World->GlassParts() > 0, TEXT("the houses and trees here are drawn with the glass material")); Note(FString::Printf(TEXT("%.2f is left of each, %d parts are glass"), Most(), World->GlassParts())); });
			Snap(TEXT("glass-held"));
			Do([Key] { Key(EKeys::C, false); });
			Wait(2.5);
			Do([this, Check, Least] { Check(Least() > 0.99 && World->GlassParts() == 0, TEXT("letting go brings all of it back")); });
			Snap(TEXT("glass-after"));
		}
		else if (Part == TEXT("photo"))
		{
			const Vec2 H = World->Home();
			const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Pictures"));
			auto Newest = [Folder] {
				TArray<FString> Now;
				IFileManager::Get().FindFiles(Now, *(Folder / TEXT("*.png")), true, false);
				for (const FString& File : Now) if (!Run().Files.Contains(File)) return File;
				return FString();
			};
			Look(H.x, H.y, 420, -60, -34);
			Do([Folder] { Run().Files.Reset(); IFileManager::Get().FindFiles(Run().Files, *(Folder / TEXT("*.png")), true, false); });
			Tap(EKeys::F12);
			Until(3, [this] { return Shows(rvui::Window::Photo); });
			Do([this, Check] { Check(Shows(rvui::Window::Photo), TEXT("F12 opens the window for pictures")); });
			Click(Ui([](const rvui::Act& Act) { return Act.shoot && Act.shoot->what == rvui::Shoot::What::Clean; }), TEXT("Take it"));
			Until(25, [this, Newest] { return EyesReady(3) && !Newest().IsEmpty(); });
			Wait(0.5);
			Do([this, Check, Note, Folder, Newest, Base] {
				const FString File = Newest();
				TArray<uint8> Bytes;
				if (!File.IsEmpty()) FFileHelper::LoadFileToArray(Bytes, *(Folder / File));
				Check(Bytes.Num() > 100000, TEXT("the button writes a picture on the disk"));
				if (Bytes.Num()) Note(FString::Printf(TEXT("%s, %d kB"), *File, Bytes.Num() / 1024));
				/* This one belongs with the tests, and not with the pictures of the player. */
				if (Bytes.Num() && FFileHelper::SaveArrayToFile(Bytes, *(Base + TEXT("-photo.png")))) IFileManager::Get().Delete(*(Folder / File));
				CloseUi();
			});
		}
		else if (Part == TEXT("view"))
		{
			const Vec2 H = World->Home();
			Look(H.x, H.y, 500, -60, -34);
			Click(Button(ERvAct::Sheet, RvCamera), TEXT("the camera on the bar"));
			Do([this, Check] { Check(EyesReady(0), TEXT("the button on the bar opens the window of the camera")); });
			Click(Button(ERvAct::Sheet, RvCameraView), TEXT("a small view of this place"));
			Until(8, [this] { return EyesReady(1); });
			Wait(2);
			Do([this, Check] { Check(Panes.Num() > 0 && EyesReady(1), TEXT("a small view shows a picture of its own")); });
			Snap(TEXT("view"));
			Do([this] { CloseUi(); });
			Wait(0.5);
			Do([this, Check] { Check(!EyesReady(1), TEXT("closed again, it no longer costs a second picture")); });
		}
		else if (Part == TEXT("map"))
		{
			/* North is up on both, so +x lies at the left on the land and on the map. */
			const Vec2 H = World->Home();
			Look(H.x, H.y, 900, 90, -60);
			Tap(EKeys::M);
			Until(10, [this] { return MapReady(); });
			Do([this, Check] { Check(MapReady(), TEXT("M opens the map")); });
			Click([this](FVector2D& At) { return MapFind(3, At); }, TEXT("the whole region"));
			Wait(1);
			for (int32 i = 0; i < 3; i++)
			{
				const double Way[3][2] = {{0.45, 0.3}, {-0.4, 0.35}, {-0.3, -0.45}};
				const FVector2D Goal(World->Reach() * Way[i][0], World->Reach() * Way[i][1]);
				Click([this, Goal](FVector2D& At) { return MapPlace(Goal, At); }, TEXT("a place on the map"));
				Wait(1);
				Do([this, Check, Goal] { FString Thing; const double Off = MapMiss(Goal, Thing); Check(Off < World->Reach() * 0.04, FString::Printf(TEXT("a click at %.0f, %.0f brings the camera there, %.0f m beside %s"), Goal.X, Goal.Y, Off, Thing.IsEmpty() ? TEXT("it") : *Thing)); });
			}
			Do([this] { CloseUi(); Yaw = WantedYaw = 90; Pitch = WantedPitch = -60; Distance = WantedDistance = 900; });
			Wait(1.5);
			Do([this, Check, InSight] {
				const FVector2D C(WantedFocus);
				FVector2D East, West, North, South, MapEast, MapWest, MapNorth, MapSouth;
				const bool bLand = InSight(C + FVector2D(-120, 0), East) && InSight(C + FVector2D(120, 0), West) && InSight(C + FVector2D(0, 120), North) && InSight(C + FVector2D(0, -120), South);
				const bool bMap = MapPlace(C + FVector2D(-1500, 0), MapEast) && MapPlace(C + FVector2D(1500, 0), MapWest) && MapPlace(C + FVector2D(0, 1500), MapNorth) && MapPlace(C + FVector2D(0, -1500), MapSouth);
				Check(bLand && bMap, TEXT("the same places can be seen on the land and on the map"));
				Check(East.X > West.X && MapEast.X > MapWest.X, TEXT("what lies to the right on the land lies to the right on the map"));
				Check(North.Y < South.Y && MapNorth.Y < MapSouth.Y, TEXT("what lies ahead on the land lies higher on the map"));
			});
			Snap(TEXT("map"));
			Tap(EKeys::M);
			Do([this, Check] { Check(!bChart, TEXT("M closes the map")); });
		}
		else if (Part == TEXT("group"))
		{
			Do([this, Check] {
				const FString Why = StageLines() ? StageTrains() : FString(TEXT("no place for the lines"));
				Check(Why.IsEmpty(), TEXT("two trains stand ready ") + Why);
				const Result Made = World->Do(TrainCommand{MakeGroup{"The dragged ones"}});
				Run().Group = Made.ok ? Made.id : 0;
				Check(Made.ok, TEXT("there is a group"));
				CloseUi(); ChooseTool(RvLook);
				rvui::Ask Fleet, Groups;
				Fleet.window = rvui::Window::Fleet; Fleet.kind = uint8(rvui::Kind::Train);
				Groups.window = rvui::Window::Groups; Groups.kind = uint8(rvui::Kind::Train);
				OpenUi(Fleet);
				OpenUi(Groups, -2);
			});
			Wait(1);
			/* Beside each other, however wide they are on this screen. */
			Do([this] { double X = 40; for (FPane& Each : Panes) { Each.At = FVector2D(X, 160); X += (Each.Box.bIsValid ? Each.Box.GetSize().X : 560) + 20; } });
			Wait(0.7);
			Do([this, RowAt, Place, Check] {
				FRun& Is = Run();
				const bool bFrom = RowAt(rvui::Window::Fleet, rvui::KeyOf(rvui::Kind::Train, StageTrain[0]))(Is.Aim), bTo = RowAt(rvui::Window::Groups, Is.Group)(Is.To);
				Check(bFrom && bTo, TEXT("the train and the group are both in their lists"));
				Place(Is.Aim);
			});
			Wait(0.3);
			Do([Key] { Key(EKeys::LeftMouseButton, true); });
			Wait(0.15);
			for (int32 i = 1; i <= 12; i++) { Do([Place, i] { const FRun& Is = Run(); Place(FMath::Lerp(Is.Aim, Is.To, i / 12.0)); }); Wait(0.05); }
			Wait(0.5);
			Do([this, Check] { Check(Dragging(), TEXT("the train hangs on the mouse")); });
			Snap(TEXT("group"));
			Do([Key] { Key(EKeys::LeftMouseButton, false); });
			auto Joined = [this] { bool bIs = false; World->WithWorld([&](const rv::World& W) { if (const Railway* All = W.Rail()) if (const auto It = All->trains.find(StageTrain[0]); It != All->trains.end()) bIs = Run().Group && It->second.group == Run().Group; }); return bIs; };
			Until(3, Joined);
			Do([this, Check, Joined] { Check(Joined() && !Dragging(), TEXT("letting go puts it into the group")); CloseUi(); });
		}
		else if (Part == TEXT("language"))
		{
			const Vec2 H = World->Home();
			Look(H.x, H.y, 500, -60, -34);
			Click(Button(ERvAct::Sheet, RvGame), TEXT("Game on the bar"));
			Click(Button(ERvAct::Menu, 10), TEXT("Language"));
			Until(3, [this] { return Shows(rvui::Window::Languages); });
			Do([this, Check] { Check(Shows(rvui::Window::Languages), TEXT("the button opens the languages")); });
			auto Tongue = [](uint32 Which) { return [Which](const rvui::Act& Act) { return Act.go && Act.go->window == rvui::Window::Languages && Act.go->about == Which; }; };
			Click(Ui(Tongue(1)), TEXT("the first translation"));
			Until(3, [] { return RvTongue() == 1; });
			Do([Check] { Check(RvTongue() == 1 && RvSay(TEXT("Covered bridge")) != TEXT("Covered bridge"), TEXT("a click chooses the first translation: ") + RvBare(TEXT("Covered bridge"))); });
			Wait(0.7);
			Snap(TEXT("language"));
			Click(Ui(Tongue(0)), TEXT("English"));
			Until(3, [] { return RvTongue() == 0; });
			Do([this, Check] { Check(RvTongue() == 0 && RvSay(TEXT("Covered bridge")) == TEXT("Covered bridge"), TEXT("and a click brings English back")); OpenSheet(RvNoSheet); CloseUi(); });
		}
		else if (Part == TEXT("loads"))
		{
			auto Count = [this] { int32 N = 0; for (const EdgePtr& E : World->Now().Net->edges) N += E != nullptr; return N; };
			auto Vehicles = [this] { return int32(World->Now().Trains.size()) + World->Now().Fleet.Num(); };
			auto Megabytes = [] { return double(FPlatformMemory::GetStats().UsedPhysical) / (1024 * 1024); };
			auto Again = [Do, Until, Key, Check, Wait] {
				Do([Key] { Run().bLoads = true; Key(EKeys::F9, true); });
				Wait(0.15);
				Do([Key] { Key(EKeys::F9, false); });
				Until(90, [] { return false; }); // The level goes, and with it these steps.
				Do([Check] { Run().bLoads = false; Check(false, TEXT("F9 loads the game")); });
			};
			auto Rest = [this, Do, Wait, Until] {
				Do([] { GEngine->ForceGarbageCollection(true); });
				Until(15, [this] { return World->IsComplete(); });
				Wait(5);
			};
			if (R.bLoads)
			{
				/* This is the new player, in the world that was loaded. */
				R.bLoads = false;
				R.Loads++;
				Rest();
				Do([Check, Note, Count, Vehicles, Megabytes] {
					FRun& Is = Run();
					Is.Used[Is.Loads] = Megabytes();
					Check(Count() == Is.Edges && Vehicles() == Is.Vehicles, FString::Printf(TEXT("loading, time %d: the same roads, tracks and vehicles"), Is.Loads));
					Note(FString::Printf(TEXT("%.0f MB in use"), Is.Used[Is.Loads]));
				});
				if (R.Loads < 3) Again();
				else Do([Check] {
					const FRun& Is = Run();
					const double More = Is.Used[3] - Is.Used[1];
					Check(More < FMath::Max(150.0, Is.Used[1] * 0.04), FString::Printf(TEXT("loading three times keeps no old world: %.0f, %.0f, %.0f and %.0f MB, %.0f more after two more times"), Is.Used[0], Is.Used[1], Is.Used[2], Is.Used[3], More));
				});
				return;
			}
			const Vec2 H = World->Home();
			Look(H.x, H.y, 700, -60, -35);
			R.Loads = 0;
			Rest();
			Do([Count, Vehicles, Megabytes] { FRun& Is = Run(); Is.Used[0] = Megabytes(); Is.Edges = Count(); Is.Vehicles = Vehicles(); });
			Tap(EKeys::F5);
			Until(10, [this] { return Message == TEXT("The game is saved."); });
			Do([this, Check] { Check(Message == TEXT("The game is saved."), TEXT("F5 saves the game")); });
			Again();
		}
		else if (Part == TEXT("keys"))
		{
			Do([this] { CloseUi(); ChooseTool(RvLook); ShowMap(false); });
			Tap(EKeys::F1);
			Until(3, [this] { return Shows(rvui::Window::Keys); });
			Do([this, Check] { Check(Shows(rvui::Window::Keys), TEXT("F1 opens the window with all keys")); });
			/* The list is long: turn the wheel over it until the line for the map is there. */
			const FFind Wanted = KeyButton("Map");
			Until(20, [this, Wanted, Place, Key] {
				FVector2D At;
				if (Wanted(At)) { Key(EKeys::MouseScrollDown, false); return true; }
				if (Run().Time - Run().Turned < 0.12 && Run().Time >= Run().Turned) return false;
				Run().Turned = Run().Time;
				if (Panes.Num() && Panes.Last().Box.bIsValid) { const FPane& P = Panes.Last(); Place(P.TableEnd > P.TableTop ? FVector2D(P.Box.GetCenter().X, (P.TableTop + P.TableEnd) / 2) : P.Box.GetCenter()); }
				Run().bWheel = !Run().bWheel;
				Key(EKeys::MouseScrollDown, Run().bWheel);
				return false;
			});
			Click(Wanted, TEXT("the key of the map"));
			Do([this, Check] { Check(bUiAsked && UiAsked.input.need == rvui::Need::Key, TEXT("the button asks for a key")); });
			Snap(TEXT("keys"));
			Do([Key] { Key(EKeys::LeftControl, true); });
			Wait(0.15);
			Tap(EKeys::K);
			Do([Key] { Key(EKeys::LeftControl, false); });
			Wait(0.5);
			Do([this, Check] { Check(RvKeyText(rvui::Deed::Map) == TEXT("Ctrl + K"), TEXT("the map has the key Ctrl + K now")); CloseUi(); });
			Wait(0.2);
			Tap(EKeys::M);
			Wait(0.3);
			Do([this, Check] { Check(!bChart, TEXT("its old key does nothing any more")); });
		}
		else if (Part == TEXT("restart"))
		{
			Do([Check] { Check(RvKeyText(rvui::Deed::Map) == TEXT("Ctrl + K"), TEXT("after a new start the map still has the key that was chosen")); });
			Do([Key] { Key(EKeys::LeftControl, true); });
			Wait(0.15);
			Tap(EKeys::K);
			Do([Key] { Key(EKeys::LeftControl, false); });
			Until(8, [this] { return MapReady(); });
			Do([this, Check] { Check(bChart, TEXT("and it opens the map")); });
			Snap(TEXT("restart"));
			Do([this, Check] { ShowMap(false); GRvTaste.keys.clear(); RvKeepLoud(true); Check(RvKeyText(rvui::Deed::Map) == TEXT("M"), TEXT("the usual key is back")); }); // For the next time.
		}
		else Do([Check] { Check(false, TEXT("there is no check with this name")); });
	};

	/* A new player, with KeyStep still 0: after a loading the same part goes on. The steps of the old player are of no use. */
	if (KeyStep == 0)
	{
		KeyStep = 1;
		R.Steps.clear(); R.Step = 0; R.Time = 0; R.bBegun = false;
		if (R.bLoads) Build(R.Part);
	}
	if (R.Step >= R.Steps.size())
	{
		R.Steps.clear(); R.Step = 0; R.Time = 0; R.bBegun = false;
		if (R.Parts.IsEmpty())
		{
			R.Report += FString::Printf(TEXT("%d of %d checks are ok\n"), R.Good, R.Good + R.Bad);
			UE_LOG(LogTemp, Display, TEXT("Riverfold check: %d of %d checks are ok"), R.Good, R.Good + R.Bad);
			FFileHelper::SaveStringToFile(R.Report, *(Base + TEXT(".txt")));
			bKeys = false;
			RvQuit(TEXT("the checks are done"));
			return;
		}
		R.Part = R.Parts[0];
		R.Parts.RemoveAt(0);
		R.Report += TEXT("== ") + R.Part + TEXT("\n");
		Build(R.Part);
	}
	/* At most one step in a frame, so that the game has seen the mouse and the keys before the next one. */
	if (R.Step >= R.Steps.size()) return;
	const FStep Now = R.Steps[R.Step]; // A copy: a step may load a game, and then the list is made anew.
	if (!R.bBegun) { R.bBegun = true; R.Time = 0; R.Turned = 0; if (Now.Begin) Now.Begin(); }
	else R.Time += Delta;
	if (Now.Ready ? !Now.Ready() && R.Time < Now.Most : R.Time < Now.Most) return;
	if (Now.End) Now.End();
	R.Step++;
	R.bBegun = false;
}
