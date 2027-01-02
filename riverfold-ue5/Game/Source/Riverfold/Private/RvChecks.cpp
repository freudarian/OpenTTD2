/* What a person would try after a new build, done with the real mouse and keys and with fixed cameras. Each check ends with one line that says ok or FAILED, and most with a picture.
 *     Scripts/dev.sh checks            starts the game twice: the second start looks whether the changed key is still there
 *     Scripts/dev.sh checks shore      only one of them: shore glass photo view map group select wash plan favourite windows language loads keys stocks restart, and tunnel and scenes in lands of their own
 *     Scripts/dev.sh look 39           pictures of what is new, with a list of what each should show: scenes with the saved games of Ui/tools/looks.cpp
 *     Scripts/dev.sh together          two programs beside each other: "host" and "guest" play together
 *     Scripts/dev.sh server            the game joins the server without a picture: "server"
 *     Scripts/dev.sh screens           the loading picture, the main menu and its windows in English and Dutch, the step into a saved game, a lesson, the history book and the achievements
 *     Scripts/dev.sh newcomer          a bus line, only with what the line of help says: RvLineTest.cpp with -RvByHelp
 * That is -RvKeys -RvChecks or -RvChecks=shore. The report and the pictures are in Saved/Tests, and the log has the same lines behind "Riverfold check:". See "The checks by themselves" in Docs/next-build.md. */
#include "RvPlayer.h"
#include "RvWorld.h"
#include "RvEvening.h"
#include "RvOwn.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMemory.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "rv/test/scene.h"
#include "rvart/soft.h"
#include "rvui/bars.h"
#include "rvui/quality.h"
#include "rvui/select.h"
#include "rvui/game.h"
#include "rvui/lessons.h"
#include "rvui/medals.h"
#include "rvui/together.h"
#include "rvui/vehicles.h"
#include "rvui/wash.h"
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
		int32 Before = 0, Made = 0;          ///< Numbers of something, such as roads and drawings.
		double High = 0;                     ///< Pixels.
		int32 Stage = 0;                     ///< Of playing together: how many worlds came.
		FVector Mark = FVector::ZeroVector;  ///< A place and its height.
		TArray<FRvFrame> Held;               ///< While a scene stands still.
	};
	/** Never deleted: see RvBeforeEnd. */
	FRun& Run() { static FRun* const Is = new FRun; return *Is; }

	/* Two programs on one computer have one mouse, so they take turns. A turn is a file, with three numbers for the other one. Scripts/dev.sh takes the old ones away. */
	FString TurnFile(int32 Turn) { return FPaths::ProjectSavedDir() / FString::Printf(TEXT("Tests/together-turn-%d.txt"), Turn); }
	void GiveTurn(int32 Turn, const FVector& What) { FFileHelper::SaveStringToFile(FString::Printf(TEXT("%.3f %.3f %.3f end"), What.X, What.Y, What.Z), *TurnFile(Turn)); }
	bool HasTurn(int32 Turn, FVector& What)
	{
		FString Text;
		TArray<FString> Parts;
		if (!FPaths::FileExists(TurnFile(Turn)) || !FFileHelper::LoadFileToString(Text, *TurnFile(Turn))) return false;
		Text.ParseIntoArray(Parts, TEXT(" "));
		if (Parts.Num() < 4) return false; // Half written.
		What = FVector(FCString::Atod(*Parts[0]), FCString::Atod(*Parts[1]), FCString::Atod(*Parts[2]));
		return true;
	}
	/** A model of an add-on is ready to be drawn. */
	bool HasOwnModel()
	{
		for (int32 i = 0; i < 1000; i++) for (const Good Kind : {Good::House, Good::Road, Good::Object}) if (RvOwnPiece(Kind, i)) return true;
		return false;
	}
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
		if (Only.IsEmpty()) R.Parts = {TEXT("shore"), TEXT("glass"), TEXT("photo"), TEXT("view"), TEXT("map"), TEXT("group"), TEXT("select"), TEXT("wash"), TEXT("plan"), TEXT("favourite"), TEXT("windows"), TEXT("language"), TEXT("loads"), TEXT("keys"), TEXT("stocks")};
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
		Do([File] { RvSlowSay(TEXT("a picture of the test")); FScreenshotRequest::RequestScreenshot(File, true, false); });
		Wait(0.6);
	};
	auto Hold = [Do, Wait, Key](const FKey& K, double Seconds) { Do([Key, K] { Key(K, true); }); Wait(Seconds); Do([Key, K] { Key(K, false); }); Wait(0.1); };
	auto Tap = [Hold](const FKey& K) { Hold(K, 0.12); };
	/** Fixed cameras. It is there at once, and the land around it is made. The place is asked for when the step comes: in Z the direction of the camera in degrees. */
	auto LookAt = [this, Do, Wait, Until](std::function<FVector()> Where, double Far, double InPitch) {
		Do([this, Where, Far, InPitch] {
			const FVector P = Where();
			CloseUi(); ChooseTool(RvLook); RideAlong(nullptr); bFollow = false;
			Focus = WantedFocus = FVector(P.X, P.Y, 0); Distance = WantedDistance = Far; Yaw = WantedYaw = P.Z; Pitch = WantedPitch = InPitch;
			FocusHeight = World->Surface(P.X, P.Y);
		});
		Wait(0.5);
		Until(12, [this] { return World->IsComplete(); });
		Wait(1);
	};
	auto Look = [LookAt](double X, double Y, double Far, double InYaw, double InPitch) { LookAt([X, Y, InYaw] { return FVector(X, Y, InYaw); }, Far, InPitch); };
	/* Its page is made, says something, and was drawn. */
	auto Stands = [this](rvui::Window Which) {
		const int32 i = Panes.IndexOfByPredicate([Which](const FPane& P) { return P.Ask.window == Which; });
		if (i < 0 || !Panes[i].Box.bIsValid) return false;
		bool bFresh = false;
		const auto Page = Panes[i].bShelf ? Panes[i].Own : World->UiSheet(bFresh, Panes[i].Slot); // What needs no world is made by the player itself.
		return Page && !Page->gone && !Page->parts.empty();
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

	/* A button in a window, by its number there. */
	auto InPane = [this](rvui::Window Which, int32 Id) -> FFind {
		return [this, Which, Id](FVector2D& At) {
			const int32 Index = Panes.IndexOfByPredicate([Which](const FPane& P) { return P.Ask.window == Which; });
			if (Index < 0) return false;
			for (const FUiSpot& S : UiSpots) if (S.Slot == Panes[Index].Slot && S.bButton && S.Spot.row == rvui::NO_ROW && S.Spot.button == Id) { At = S.Box.GetCenter(); return true; }
			return false;
		};
	};
	/* A row of a window has a cell with this in it. */
	auto Reads = [this](rvui::Window Which, const char* Text) {
		const int32 Index = Panes.IndexOfByPredicate([Which](const FPane& P) { return P.Ask.window == Which; });
		const auto Sheet = Index >= 0 ? World->Now().Ui[Panes[Index].Slot] : nullptr;
		if (Sheet) for (const rvui::Part& Each : Sheet->parts) for (const rvui::Row& Row : Each.rows) for (const rvui::Cell& Cell : Row.cells) if (Cell.text.find(Text) != std::string::npos) return true;
		return false;
	};
	/* Empties the field that is open, writes small letters into it, and Enter. */
	auto Write = [this, Do, Wait, Until, Hold, Tap, Key, Check](const TCHAR* Text) {
		Until(3, [this] { return bUiAsked; });
		Do([this, Check] { if (!bUiAsked || UiAsked.input.need != rvui::Need::Text) Check(false, TEXT("a field to write in")); });
		Until(6, [this, Key] {
			if (UiTyped.IsEmpty()) { Key(EKeys::BackSpace, false); return true; }
			Run().bWheel = !Run().bWheel;
			Key(EKeys::BackSpace, Run().bWheel);
			return false;
		});
		for (const TCHAR* c = Text; *c; c++) Hold(*c == TEXT(' ') ? EKeys::SpaceBar : FKey(FName(*FString::Chr(FChar::ToUpper(*c)))), 0.05);
		Do([this, Check, Want = FString(Text)] { if (UiTyped != Want) Check(false, FString::Printf(TEXT("the field holds \"%s\" and not \"%s\""), *UiTyped, *Want)); });
		Tap(EKeys::Enter);
		Wait(0.4);
	};
	/* The same in a row of the window. */
	auto InRow = [this](rvui::Window Which, uint64 Row, int32 Id) -> FFind {
		return [this, Which, Row, Id](FVector2D& At) {
			const int32 Index = Panes.IndexOfByPredicate([Which](const FPane& P) { return P.Ask.window == Which; });
			if (Index < 0) return false;
			for (const FUiSpot& S : UiSpots) if (S.Slot == Panes[Index].Slot && S.bButton && S.Spot.row == Row && S.Spot.button == Id) { At = S.Box.GetCenter(); return true; }
			return false;
		};
	};
	/* The window itself, or null. */
	auto PaneIs = [this](rvui::Window Which) -> const FPane* { return Panes.FindByPredicate([Which](const FPane& P) { return P.Ask.window == Which; }); };
	/* A long window: turns the wheel over it until this is on the screen. */
	auto Roll = [this, Until, PaneIs, Place, Key](rvui::Window Which, FFind Wanted) {
		Until(12, [this, Which, Wanted, PaneIs, Place, Key] {
			FVector2D At;
			if (Wanted(At)) { Key(EKeys::MouseScrollDown, false); return true; }
			if (Run().Time - Run().Turned < 0.12) return false;
			Run().Turned = Run().Time;
			if (const FPane* P = PaneIs(Which); P && P->Box.bIsValid) Place(P->TableEnd > P->TableTop ? FVector2D(P->Box.GetCenter().X, (P->TableTop + P->TableEnd) / 2) : P->Box.GetCenter());
			Run().bWheel = !Run().bWheel;
			Key(EKeys::MouseScrollDown, Run().bWheel);
			return false;
		});
	};
	/* The title of a window, and the pin on it. */
	auto Head = [Button, PaneIs](rvui::Window Which) -> FFind { return [=](FVector2D& At) { const FPane* P = PaneIs(Which); return P && Button(ERvAct::Ui, -2000000 - P->Slot)(At); }; };
	auto PinOf = [Button, PaneIs](rvui::Window Which) -> FFind { return [=](FVector2D& At) { const FPane* P = PaneIs(Which); return P && Button(ERvAct::Ui, -3000000 - P->Slot)(At); }; };
	/* Two clicks, quickly after each other. */
	auto Twice = [Do, Wait, Until, Hold, Place, Check](FFind Find, const FString& Name) {
		Until(5, [Find] { FVector2D At; return Find(At); });
		Do([Find, Place, Check, Name] { FVector2D At; if (Find(At)) Place(At); else Check(false, TEXT("not there to click on twice: ") + Name); });
		Wait(0.6); // So that a click before this one does not count.
		Hold(EKeys::LeftMouseButton, 0.04);
		Hold(EKeys::LeftMouseButton, 0.04);
		Wait(0.4);
	};
	/* From Aim to To with the button down. It is not let go. */
	auto Pull = [Do, Wait, Place, Key] {
		Do([Place] { Place(Run().Aim); });
		Wait(0.3);
		Do([Key] { Key(EKeys::LeftMouseButton, true); });
		Wait(0.15);
		for (int32 i = 1; i <= 12; i++) { Do([Place, i] { const FRun& Is = Run(); Place(FMath::Lerp(Is.Aim, Is.To, i / 12.0)); }); Wait(0.05); }
		Wait(0.5);
	};
	/* One of the groups at the bottom, and then one of its tools. */
	auto BarOf = [this](rvui::Window Which) -> FFind {
		return [this, Which](FVector2D& At) {
			for (int32 i = Buttons.Num() - 1; i >= 0; i--) if (const FRvButton& B = Buttons[i]; B.Act == ERvAct::Bar && B.Value >= 0 && B.Value < int32(rvui::Bars().size()) && rvui::Bars()[B.Value].bar == Which) { At = B.Box.GetCenter(); return true; }
			return false;
		};
	};
	auto ToolButton = [Ui](rvui::BarItem Item) { return Ui([Item](const rvui::Act& Act) { return Act.commands.empty() && Act.go && Act.go->about == uint32(Item) && rvui::IsTool(Act.go->window) && Act.go->kind == 0; }); };
	/* A place on the land that no window covers. */
	auto Land = [this, InSight](std::function<FVector2D()> Where) -> FFind { return [this, InSight, Where](FVector2D& At) { return InSight(Where(), At) && ButtonAt(At) < 0; }; };
	auto Roads = [this] { int32 N = 0; for (const EdgePtr& E : World->Now().Net->edges) N += E != nullptr; return N; };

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
				FVector2D East(0, 0), West = East, North = East, South = East, MapEast = East, MapWest = East, MapNorth = East, MapSouth = East;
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
			Do([this, RowAt, Check] {
				FRun& Is = Run();
				const bool bFrom = RowAt(rvui::Window::Fleet, rvui::KeyOf(rvui::Kind::Train, StageTrain[0]))(Is.Aim), bTo = RowAt(rvui::Window::Groups, Is.Group)(Is.To);
				Check(bFrom && bTo, TEXT("the train and the group are both in their lists"));
			});
			Pull();
			Do([this, Check] { Check(Dragging(), TEXT("the train hangs on the mouse")); });
			Snap(TEXT("group"));
			Do([Key] { Key(EKeys::LeftMouseButton, false); });
			auto Joined = [this] { bool bIs = false; World->WithWorld([&](const rv::World& W) { if (const Railway* All = W.Rail()) if (const auto It = All->trains.find(StageTrain[0]); It != All->trains.end()) bIs = Run().Group && It->second.group == Run().Group; }); return bIs; };
			Until(3, Joined);
			Do([this, Check, Joined] { Check(Joined() && !Dragging(), TEXT("letting go puts it into the group")); CloseUi(); });
		}
		else if (Part == TEXT("select"))
		{
			/* The two trains of "group", or new ones. Both stand still on the land, so that they can be hit. */
			auto Outside = [this](int32 Which) {
				const FRvTrainView* T = World->Train(StageTrain[Which]);
				if (!T || T->State == TrainState::InDepot) return false;
				for (const FRvCarView& C : T->Cars) if (!C.bShown) return false;
				return T->Cars.Num() > 0;
			};
			auto Middle = [this](int32 Which) { const FRvTrainView* T = World->Train(StageTrain[Which]); return T && T->Cars.Num() ? (T->Cars[T->Cars.Num() / 2].Front + T->Cars[T->Cars.Num() / 2].Back) / 2 : FVector::ZeroVector; };
			auto Seen = [this](const FVector& P, FVector2D& At) { const auto* Hand = Cast<APlayerController>(GetController()); return Hand && Hand->ProjectWorldLocationToScreen((P + FVector(0, 0, 2)) * 100, At); };
			auto Train = [this, Middle, Seen](int32 Which) -> FFind { return [this, Middle, Seen, Which](FVector2D& At) { return Seen(Middle(Which), At) && ButtonAt(At) < 0; }; };
			auto Has = [this, PaneIs](int32 Which) { const FPane* P = PaneIs(rvui::Window::Fleet); return P && rvui::Picked(P->Ask, rvui::KeyOf(rvui::Kind::Train, StageTrain[Which])); };
			auto Both = [this, Middle] { return FVector(FVector2D(Middle(0) + Middle(1)) / 2, -90); };
			Do([this, Check, Outside] {
				FString Why;
				if (!World->Train(StageTrain[0]) || !World->Train(StageTrain[1])) Why = StageLines() ? StageTrains() : FString(TEXT("no place for the lines"));
				if (Why.IsEmpty()) for (int32 i = 1; i >= 0; i--)
				{
					World->Do(TrainCommand{RunTrain{StageTrain[i], true}});
					if (!HurryUntil([&] { return Outside(i); }, 6000)) Why = TEXT("a train does not come out of its depot");
					World->Do(TrainCommand{RunTrain{StageTrain[i], false}});
				}
				if (Why.IsEmpty() && !HurryUntil([&] { return World->Train(StageTrain[0])->Speed == 0 && World->Train(StageTrain[1])->Speed == 0; }, 2000)) Why = TEXT("the trains do not stop");
				Check(Why.IsEmpty(), TEXT("two trains stand on the land ") + Why);
				if (!Why.IsEmpty()) Run().Steps.clear();
			});
			LookAt(Both, 620, -58);
			Do([Train, Place, Check] { FVector2D At; const bool bThere = Train(0)(At); Check(bThere, TEXT("the first train is on the screen")); if (bThere) Place(At); });
			Until(3, [this] { return Pointing.Vehicle == StageTrain[0]; });
			Do([this, Check] { Check(Pointing.Vehicle == StageTrain[0] && !Pointing.Thing.name.empty(), GRvTaste.outline ? TEXT("the mouse over a train gives it an outline") : TEXT("the outline is switched off in the settings of this player")); });
			Wait(1);
			Snap(TEXT("select-outline"));
			Click(Train(0), TEXT("the first train"));
			Until(3, [this] { return Shows(rvui::Window::Vehicle); });
			Do([this, Check, PaneIs] { const FPane* P = PaneIs(rvui::Window::Vehicle); Check(P && P->Ask.about == StageTrain[0], TEXT("a click opens the window of that train")); });
			Snap(TEXT("select-click"));
			LookAt(Both, 620, -58);
			Twice(Train(0), TEXT("the first train"));
			Do([this, Check] { Check(bFollow && Chosen == StageTrain[0], TEXT("two clicks and the camera rides along")); });
			LookAt(Both, 620, -58);
			Do([Key] { Key(EKeys::LeftControl, true); });
			Wait(0.2);
			Click(Train(0), TEXT("the first train, with Ctrl"));
			Until(3, [this] { return Shows(rvui::Window::Fleet); });
			Do([this, Check, Has] { Check(Has(0) && !Has(1), TEXT("a click with Ctrl chooses the train in the list")); for (FPane& P : Panes) P.At = FVector2D(20, 160); });
			Wait(0.4);
			Click(Train(1), TEXT("the second train, with Ctrl"));
			Do([Check, Has] { Check(Has(0) && Has(1), TEXT("and another one beside it")); });
			Click(Train(0), TEXT("the first train again, with Ctrl"));
			Do([Check, Has, Key] { Check(!Has(0) && Has(1), TEXT("a second click with Ctrl takes it out again")); Key(EKeys::LeftControl, false); });
			/* The box around both. */
			LookAt(Both, 760, -62);
			Do([this, Check, Seen] {
				FRun& Is = Run();
				FBox2D Around(ForceInit);
				bool bAll = true;
				for (int32 i = 0; i < 2; i++) if (const FRvTrainView* T = World->Train(StageTrain[i])) for (const FRvCarView& C : T->Cars) for (const FVector& End : {C.Front, C.Back}) { FVector2D At; if (Seen(End, At)) Around += At; else bAll = false; }
				Is.Aim = Around.Min - FVector2D(40, 40); Is.To = Around.Max + FVector2D(40, 40);
				Check(bAll && ButtonAt(Is.Aim) < 0 && ButtonAt(Is.To) < 0, TEXT("there is room for a box around both trains"));
			});
			Pull();
			Do([this, Check] { Check(bBoxing, TEXT("pulling the mouse over the land draws a box")); });
			Snap(TEXT("select-box"));
			Do([Key] { Key(EKeys::LeftMouseButton, false); });
			Until(3, [this] { return Shows(rvui::Window::Fleet); });
			Do([Check, Has] { Check(Has(0) && Has(1), TEXT("letting go opens the list with both trains chosen")); });
			Snap(TEXT("select-chosen"));
			/* What is no vehicle: a house in the town. */
			const Vec2 H = World->Home();
			Look(H.x, H.y, 300, -60, -48);
			Do([this, Check] {
				const auto* Hand = Cast<APlayerController>(GetController());
				const FVector2D Size(GEngine->GameViewport->Viewport->GetSizeXY());
				FRun& Is = Run();
				bool bFound = false;
				for (int32 i = 6; i <= 14 && !bFound; i++) for (int32 j = 5; j <= 13 && !bFound; j++)
				{
					const FVector2D At(Size.X * i / 20, Size.Y * j / 20);
					FVector Start, Sight, Hit;
					if (ButtonAt(At) >= 0 || VehicleOnScreen(At) || !Hand->DeprojectScreenPositionToWorld(At.X, At.Y, Start, Sight) || !World->Pick(Start / 100, Sight, Hit)) continue;
					FRvPointed What;
					World->WithWorld([&](const rv::World& W) { FindPointed(W, FVector2D(Hit.X, Hit.Y), At, What); });
					if (What.Thing.opens && What.Thing.opens->window == rvui::Window::Building) { bFound = true; Is.Aim = At; }
				}
				Check(bFound, TEXT("there is a house in the middle of the town"));
			});
			Click([](FVector2D& At) { At = Run().Aim; return true; }, TEXT("a house"));
			Until(3, [this] { return Shows(rvui::Window::Building); });
			Do([this, Check] { Check(Shows(rvui::Window::Building), TEXT("a click on a house opens its window")); });
			Snap(TEXT("select-house"));
			Do([this] { CloseUi(); });
		}
		else if (Part == TEXT("wash"))
		{
			const Vec2 H = World->Home();
			Look(H.x, H.y, 1100, -60, -50);
			Click(Button(ERvAct::Sheet, RvCamera), TEXT("the camera on the bar"));
			Click(Button(ERvAct::Sheet, RvCameraSee), TEXT("What to see"));
			Until(3, [this] { return Shows(rvui::Window::SeeThrough); });
			Do([this, Check] { Check(Shows(rvui::Window::SeeThrough), TEXT("the button opens the window")); });
			static const TCHAR* const Names[] = {TEXT("none"), TEXT("speed"), TEXT("slopes"), TEXT("owners"), TEXT("jams"), TEXT("served"), TEXT("airports"), TEXT("ships"), TEXT("heights"), TEXT("access"), TEXT("scenic"), TEXT("profit"), TEXT("docks")};
			static_assert(UE_ARRAY_COUNT(Names) == size_t(rvui::Wash::COUNT));
			for (int32 i = 1; i < int32(rvui::Wash::COUNT); i++)
			{
				const FString Name = Names[i];
				const FFind Wanted = InPane(rvui::Window::SeeThrough, 40 + i);
				Roll(rvui::Window::SeeThrough, Wanted);
				Click(Wanted, TEXT("the colours ") + Name);
				Until(10, [this, i] { return World->WashReady(rvui::Wash(i)); });
				Do([this, Check, Name, i] { Check(GRvTaste.wash == rvui::Wash(i) && World->WashReady(rvui::Wash(i)), TEXT("a click lays these colours on the land: ") + Name); });
				Wait(0.7);
				Snap(*(TEXT("wash-") + Name));
			}
			Click(InPane(rvui::Window::SeeThrough, 40), TEXT("no colours"));
			Until(3, [this] { return World->WashReady(rvui::Wash::None); });
			Do([this, Check] { Check(World->WashReady(rvui::Wash::None), TEXT("and one click takes them away")); GRvTaste.wash = rvui::Wash::None; RvKeepLoud(true); CloseUi(); });
		}
		else if (Part == TEXT("plan") || Part == TEXT("favourite"))
		{
			/* A strip of land for a road of 220 metres, behind the lines of "group". */
			auto End = [this](int32 Which) { return Building + FVector2D(Which ? 110 : -110, -270); };
			auto Filter = [this](size_t Which) { return Bench.hand ? Bench.hand->ask.Filter(Which) : -1; };
			Do([this] { MakeFlat(Building + FVector2D(-170, -270), Building + FVector2D(170, -270), World->Land().Height(Building.X, Building.Y - 270)); });
			LookAt([this] { return FVector(Building + FVector2D(0, -270), -90); }, 460, -62);
			Click(BarOf(rvui::Window::RoadBar), TEXT("Roads on the bar"));
			Click(ToolButton(rvui::BarItem::Road), TEXT("Road"));
			Do([this, Check] { Check(Bench.hand && Bench.hand->ask.window == rvui::Window::Draw, TEXT("the button puts the road in the hand")); });
			if (Part == TEXT("plan"))
			{
				const FFind Only = InPane(rvui::Window::Draw, 700);
				Roll(rvui::Window::Draw, Only);
				Click(Only, TEXT("Only plan it"));
				Do([Check, Filter] { Check(Filter(10) > 0, TEXT("the button lets lines be planned only")); }); // DRAW_PLAN in Ui/src/toolkit.h.
				for (int32 i = 0; i < 8; i++) { Do([this] { BringFree(Building + FVector2D(0, -270)); }); Wait(0.5); }
				Do([this, Roads] { Run().Before = Roads(); World->WithWorld([](const rv::World& W) { Run().Made = int32(W.Drafts().size()); }); });
				for (int32 i = 0; i < 2; i++) Click(Land([End, i] { return End(i); }), i ? TEXT("the end of the road") : TEXT("the beginning of the road"));
				auto Drawn = [this] { int32 N = 0; World->WithWorld([&](const rv::World& W) { N = int32(W.Drafts().size()); }); return N; };
				Until(4, [Drawn] { return Drawn() > Run().Made; });
				Tap(EKeys::RightMouseButton);
				Do([Check, Drawn, Roads] { Check(Drawn() == Run().Made + 1 && Roads() == Run().Before, TEXT("two clicks draw a plan, and nothing is built")); });
				Snap(TEXT("plan"));
				/* Something else first. */
				Tap(EKeys::Escape);
				Do([this] { ChooseTool(RvLook); CloseUi(); });
				Wait(3);
				Do([Check, Drawn, Roads] { Check(Drawn() == Run().Made + 1 && Roads() == Run().Before, TEXT("without the tool the plan stays")); });
				Click(BarOf(rvui::Window::RoadBar), TEXT("Roads on the bar"));
				Click(ToolButton(rvui::BarItem::Road), TEXT("Road"));
				const FFind Builds = [this, InRow](FVector2D& At) { uint64 Last = 0; World->WithWorld([&](const rv::World& W) { if (!W.Drafts().empty()) Last = W.Drafts().rbegin()->first; }); return Last && InRow(rvui::Window::Draw, Last, 1)(At); };
				Roll(rvui::Window::Draw, Builds);
				Click(Builds, TEXT("Build"));
				Until(3, [this] { return bUiAsked; });
				Do([this, Check] { Check(bUiAsked && UiAsked.input.need == rvui::Need::Sure, TEXT("the list of plans has a button that builds it, and it asks first")); });
				Click(Button(ERvAct::UiGive, -2), TEXT("Yes"));
				Until(6, [Drawn, Roads] { return Drawn() == Run().Made && Roads() > Run().Before; });
				Do([this, Check, Drawn, Roads] { Check(Drawn() == Run().Made && Roads() > Run().Before, TEXT("now the road is there, and the plan is gone. Said last: ") + Message); });
				Until(12, [this] { return World->IsComplete(); });
				Snap(TEXT("plan-built"));
			}
			else
			{
				const FFind Keep = InPane(rvui::Window::Draw, 991), Bin = InPane(rvui::Window::Draw, 990), Steady = InPane(rvui::Window::Draw, 11);
				const FFind Mine = [InPane](FVector2D& At) { return InPane(rvui::Window::Draw, 900 + int32(GRvTaste.favourites.size()) - 1)(At); };
				Do([] { Run().Before = int32(GRvTaste.favourites.size()); });
				Roll(rvui::Window::Draw, Steady);
				Click(Steady, TEXT("Steady slope"));
				Do([Filter] { Run().Made = Filter(2); });
				Roll(rvui::Window::Draw, Keep);
				Click(Keep, TEXT("Keep these settings"));
				Write(TEXT("my road"));
				Do([Check] { Check(int32(GRvTaste.favourites.size()) == Run().Before + 1 && GRvTaste.favourites.back().name == "my road", TEXT("the button keeps the settings under a name")); });
				Snap(TEXT("favourite"));
				Click(Steady, TEXT("Steady slope again"));
				Do([Check, Filter] { Check(Filter(2) != Run().Made, TEXT("the settings are different now")); });
				Roll(rvui::Window::Draw, Mine);
				Click(Mine, TEXT("the favourite"));
				Do([Check, Filter] { Check(Filter(2) == Run().Made, TEXT("a click on the favourite brings the settings back")); });
				Roll(rvui::Window::Draw, Bin);
				Click(Bin, TEXT("No longer a favourite"));
				Do([Check] { Check(int32(GRvTaste.favourites.size()) == Run().Before, TEXT("and the button beside it throws it away")); });
				Click(Steady, TEXT("Steady slope, as it was"));
			}
			Do([this] { ChooseTool(RvLook); CloseUi(); });
			Tap(EKeys::Escape);
			Do([this] { CloseUi(); });
		}
		else if (Part == TEXT("windows"))
		{
			Do([this] {
				CloseUi(); ChooseTool(RvLook);
				rvui::Ask Fleet, Groups;
				Fleet.window = rvui::Window::Fleet; Fleet.kind = uint8(rvui::Kind::Road);
				Groups.window = rvui::Window::Groups; Groups.kind = uint8(rvui::Kind::Road);
				OpenUi(Fleet);
				OpenUi(Groups, -2);
			});
			Wait(1);
			Do([this] { double X = 40; for (FPane& Each : Panes) { Each.At = FVector2D(X, 160); X += (Each.Box.bIsValid ? Each.Box.GetSize().X : 560) + 20; } });
			Wait(0.7);
			auto High = [PaneIs] { const FPane* P = PaneIs(rvui::Window::Fleet); return P && P->Box.bIsValid ? P->Box.GetSize().Y : 0.0; };
			auto Rolled = [PaneIs] { const FPane* P = PaneIs(rvui::Window::Fleet); return P && P->bRolled; };
			Do([High] { Run().High = High(); });
			Twice(Head(rvui::Window::Fleet), TEXT("the title of the list"));
			Do([Check, High, Rolled] { Check(Rolled() && High() > 0 && High() < Run().High * 0.5, FString::Printf(TEXT("two clicks on its title roll the window up, from %.0f to %.0f pixels"), Run().High, High())); });
			Snap(TEXT("windows-rolled"));
			Twice(Head(rvui::Window::Fleet), TEXT("the title of the list"));
			Do([Check, High, Rolled] { Check(!Rolled() && FMath::Abs(High() - Run().High) < 4, TEXT("and two more bring it back as it was")); });
			Click(PinOf(rvui::Window::Fleet), TEXT("the pin"));
			Do([Check, PaneIs] { const FPane* P = PaneIs(rvui::Window::Fleet); Check(P && P->bPinned, TEXT("the pin holds the window")); });
			Snap(TEXT("windows-pinned"));
			Click(Head(rvui::Window::Groups), TEXT("the title of the other window")); // So that it lies in front.
			Tap(EKeys::Escape);
			Do([this, Check] { Check(!Shows(rvui::Window::Groups) && Shows(rvui::Window::Fleet), TEXT("Escape closes the other window, and the pinned one stays")); });
			Click(PinOf(rvui::Window::Fleet), TEXT("the pin again"));
			Do([Check, PaneIs] { const FPane* P = PaneIs(rvui::Window::Fleet); Check(P && !P->bPinned, TEXT("a second click takes the pin out")); });
			Tap(EKeys::Escape);
			Do([this, Check] { Check(!Shows(rvui::Window::Fleet), TEXT("and then Escape closes it too")); CloseUi(); });
		}
		else if (Part == TEXT("tunnel"))
		{
			/* A tunnel that a town digs by itself. The towns grow first, because a new land has none. Not every land has a fitting hill beside a town: in the one that dev.sh takes (-RvMap=7 -RvSize=8 -RvRelief=2) the first growth digs two. */
			auto Mouths = [this] {
				TArray<FRvPortal> Out;
				const double Far = World->Reach();
				for (const FRvPortal& P : PortalsIn(*World->Now().Net, {-Far, -Far}, {Far, Far})) if (const EdgePtr E = World->Now().Net->edges[P.A.edge]; E && E->owner == 0) Out.Add(P);
				return Out;
			};
			Do([this, Check, Note, Mouths] {
				TArray<uint32> Towns;
				World->WithWorld([&](const rv::World& W) { if (W.Cities()) for (const auto& C : W.Cities()->list) Towns.Add(C.first); });
				if (Mouths().IsEmpty()) World->Do(EconomyCommand{ChangeSetting{Setting::Creative, 1}});
				int32 Grown = 0;
				for (; Grown < 60 && Towns.Num() && Mouths().IsEmpty(); Grown++) World->Do(TownCommand{GrowTown{Towns[Grown % Towns.Num()], 50}});
				World->Do(EconomyCommand{ChangeSetting{Setting::Creative, 0}});
				const TArray<FRvPortal> All = Mouths();
				Check(All.Num() >= 2, FString::Printf(TEXT("a town has dug a tunnel after growing %d times"), Grown));
				FRun& Is = Run();
				Is.Spots.Reset();
				/* Both ends of the first one. In Z the way in. */
				for (const FRvPortal& P : All) if (P.A.edge == All[0].A.edge && Is.Spots.Num() < 2)
				{
					Is.Spots.Add(FVector(P.P.x, P.P.y, FMath::RadiansToDegrees(FMath::Atan2(P.In.y, P.In.x))));
					const Vec2 Before = P.P.XY() - P.In * 9, Behind = P.P.XY() + P.In * 14;
					const double Low = World->Surface(Before.x, Before.y) - P.P.z, High = World->Surface(Behind.x, Behind.y) - P.P.z;
					Check(FMath::Abs(Low) < 1.5 && High > art::TunnelHigh(P.Kind), FString::Printf(TEXT("end %d: the road lies free before it (%.1f m), and the hill lies over it (%.1f m)"), Is.Spots.Num(), Low, High));
				}
				Check(Is.Spots.Num() == 2, TEXT("the tunnel has two ends"));
				if (Is.Spots.Num() == 2) Note(FString::Printf(TEXT("from %.0f, %.0f to %.0f, %.0f"), Is.Spots[0].X, Is.Spots[0].Y, Is.Spots[1].X, Is.Spots[1].Y)); else Is.Steps.clear();
			});
			for (int32 i = 0; i < 2; i++)
			{
				LookAt([i] { return Run().Spots[i]; }, 55, -14);
				Do([this, Check, i] { Check(World->IsComplete(), FString::Printf(TEXT("end %d is drawn from nearby"), i + 1)); });
				Snap(i ? TEXT("tunnel-other") : TEXT("tunnel-one"));
			}
			LookAt([] { const FRun& Is = Run(); return FVector(FVector2D(Is.Spots[0] + Is.Spots[1]) / 2, Is.Spots[0].Z + 60); }, 260, -38);
			Snap(TEXT("tunnel-above"));
		}
		else if (Part == TEXT("language"))
		{
			const Vec2 H = World->Home();
			Look(H.x, H.y, 500, -60, -34);
			Click(Button(ERvAct::Menu, 2), TEXT("Game on the bar"));
			Click(Ui([](const rvui::Act& Act) { return Act.go && Act.go->window == rvui::Window::Languages; }), TEXT("Language"));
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
			Do([this, Check] { Check(RvTongue() == 0 && RvSay(TEXT("Covered bridge")) == TEXT("Covered bridge"), TEXT("and a click brings English back")); CloseUi(); });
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
			Until(3, [this] { return Shows(rvui::Window::Help); });
			Do([this, Check] { Check(Shows(rvui::Window::Help), TEXT("F1 opens the help")); CloseUi(); ShowUi(rvui::Window::Keys); });
			Until(3, [this] { return Shows(rvui::Window::Keys); });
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
		else if (Part == TEXT("stocks"))
		{
			/* Both choices for the industries in the window New game, each in a small game of its own. Real stocks first, because the other one is the standard. */
			if (R.bLoads)
			{
				/* This is the new player, in the game that just began. */
				R.bLoads = false;
				R.Loads++;
				Until(30, [this] { return World->IsComplete(); });
				Do([this, Check, bReal = R.Loads == 1] {
					bool bIs = !bReal;
					World->WithWorld([&](const rv::World& W) { bIs = W.Money()->settings[Setting::RealStocks] != 0; });
					Check(bIs == bReal, bReal ? TEXT("the new game has real stocks") : TEXT("the new game takes everything"));
				});
				if (R.Loads == 2) return;
			}
			else R.Loads = 0;
			const int32 Real = R.Loads == 0 ? 1 : 0;
			const TCHAR* Name = Real ? TEXT("Real stocks") : TEXT("Take everything");
			Do([this] { CloseUi(); ChooseTool(RvLook); });
			Click(Button(ERvAct::Menu, 2), TEXT("Game on the bar"));
			Click(Ui([](const rvui::Act& Act) { return Act.start_at == rvui::Start::New; }), TEXT("New game"));
			Until(5, [this] { return Shows(rvui::Window::NewGame); });
			Do([this, Check] {
				Check(Shows(rvui::Window::NewGame), TEXT("the button opens the window for a new game"));
				if (!Shows(rvui::Window::NewGame)) return;
				rvui::Act Small; // So that it begins soon.
				Small.map = RvShelf().map; Small.map->width = Small.map->depth = 8;
				DoUi(Small, Panes.Last().Slot);
			});
			Wait(0.5);
			Roll(rvui::Window::NewGame, InPane(rvui::Window::NewGame, 24 + Real));
			Click(InPane(rvui::Window::NewGame, 24 + Real), Name);
			Do([Check, Real, Name] { Check(RvShelf().settings[Setting::RealStocks] == Real, FString(TEXT("a click chooses: ")) + Name); });
			Wait(0.3);
			Snap(Real ? TEXT("stocks-real") : TEXT("stocks-all"));
			Roll(rvui::Window::NewGame, InPane(rvui::Window::NewGame, 1));
			Do([] { Run().bLoads = true; });
			Click(InPane(rvui::Window::NewGame, 1), TEXT("Start"));
			Until(120, [] { return false; }); // The level goes, and with it these steps.
			Do([Check] { Run().bLoads = false; Check(false, TEXT("Start begins the game")); });
		}
		else if (Part == TEXT("scenes"))
		{
			/* Saved games of what seldom happens, each some seconds before it does: Sim/tools/scenes.cpp makes them and scenes.txt beside them, and dev.sh starts it. For dev.sh look it is Ui/tools/looks.cpp. No mouse, no keys. */
			TArray<FString> Lines, Games;
			FString Text;
			if (const FString List = FPaths::ProjectSavedDir() / TEXT("Tests/SaveGames/scenes.txt"); FPaths::FileExists(List)) FFileHelper::LoadFileToString(Text, *List);
			Text.ParseIntoArray(Lines, TEXT("\n"));
			TArray<TArray<FString>> Scenes;
			for (const FString& Line : Lines) if (TArray<FString> Words; Line.ParseIntoArray(Words, TEXT(" ")) >= 8) { Games.AddUnique(Words[0]); Scenes.Add(Words); }
			const int32 Here = R.bLoads ? R.Loads : -1; // The first time it is still the usual world.
			R.bLoads = false;
			if (Games.IsEmpty()) Do([Check] { Check(false, TEXT("there are no scenes: Scripts/dev.sh checks scenes makes them")); });
			else if (Here >= 0) Do([this] { World->SetPace(1); });
			/* What the game does before a picture, from the place of the camera: the words behind the name of the picture. Everything is as before when the next one begins. @return Whether it is there: asked right before the picture, because a window or a line can come and go away again. */
			auto First = [&, Usual = GRvTaste](const TArray<FString>& Scene, const FString& Name) -> std::function<bool()> {
				const FString Act = Scene.IsValidIndex(9) ? Scene[9] : FString();
				const auto Number = [&](int32 i) { return Scene.IsValidIndex(i) ? FCString::Atod(*Scene[i]) : 0.0; };
				const double Turn = Number(4), Far = Number(5), Slope = Number(6);
				Do([this, Usual, Act] {
					const bool bLevel = GRvTaste.display != Usual.display;
					GRvTaste.wash = Usual.wash; GRvTaste.from = Usual.from; GRvTaste.display = Usual.display; GRvTaste.first_line = Usual.first_line;
					if (bLevel) RvShowScreen();
					HeldAt.Reset(); PoseInTest.Reset(); bHelpInTest = World->bTame = false;
					World->SetPace(1); World->SetLooseUnlit(!World->Showing.bLooseLit); // After "mast".
					bHidden = Act == TEXT("clean") || Act == TEXT("near") || Act == TEXT("quality") || Act == TEXT("follow") || Act == TEXT("mist") || Act == TEXT("hour") || Act == TEXT("birds"); // Only the land.
				});
				auto Open = [this](rvui::Window Which, uint32 About = 0, uint8 Sort = 0, int32 Tab = 0) {
					rvui::Ask Next = Who(); Next.window = Which; Next.about = About; Next.kind = Sort; Next.tab = Tab;
					if (Which == rvui::Window::Building) Next.filter = {int32(Focus.X * 1000), int32(Focus.Y * 1000)}; // It is looked for near this place.
					OpenUi(Next, -2);
				};
				if (Act == TEXT("window"))
				{
					const rvui::Window Which = rvui::Window(int32(Number(10)));
					Do([Open, Which, About = uint32(Number(11)), Sort = uint8(Number(12)), Tab = int32(Number(13))] { Open(Which, About, Sort, Tab); });
					return [Stands, Which] { return Stands(Which); };
				}
				if (Act == TEXT("windows")) // How many must stand there at last, and then one step for each word: "open", "link" or "page" with the numbers of a window, "pin", "bar" with its number, and "track". Without a mouse, but through the same rules as a click.
				{
					auto Last = std::make_shared<rvui::Window>(rvui::Window::None);
					for (int32 i = 11; Scene.IsValidIndex(i); i++)
					{
						TArray<FString> Step;
						Scene[i].ParseIntoArray(Step, TEXT(":"));
						const auto Value = [&](int32 k) { return Step.IsValidIndex(k) ? FCString::Atoi(*Step[k]) : 0; };
						rvui::Ask Next = Who(); Next.window = rvui::Window(Value(1)); Next.about = uint32(Value(2)); Next.kind = uint8(Value(3)); Next.tab = Value(4);
						Do([this, Last, Next, How = Step[0]] {
							const int32 From = Panes.IndexOfByPredicate([&](const FPane& P) { return P.Ask.window == *Last; });
							if (How == TEXT("pin")) { if (From >= 0) Panes[From].bPinned = true; return; }
							if (How == TEXT("bar")) OpenBar(int32(Next.window)); // Here it is the number of a bar.
							else if (How == TEXT("track")) BenchKey(rvui::Deed::Track);
							else OpenUi(Next, How == TEXT("open") ? -2 : From, How == TEXT("page"));
							*Last = Panes.Num() ? Panes.Last().Ask.window : rvui::Window::None;
						});
						Until(8, [Stands, Last] { return Stands(*Last); });
					}
					return [this, Stands, Last, Count = int32(Number(10))] { return Panes.Num() == Count && Stands(*Last); };
				}
				if (Act == TEXT("songs"))
				{
					Do([Open] { GRvTaste.from = rvui::MusicFrom::Mine; Open(rvui::Window::Music); });
					return [Stands] { return Stands(rvui::Window::Music); };
				}
				if (Act == TEXT("first")) // The strip that teaches, and with a 1 after a click on the track.
				{
					const bool bTrack = Number(10) > 0;
					Do([this, bTrack] { GRvTaste.first_line = true; bHelpInTest = true; if (bTrack) BenchKey(rvui::Deed::Track); });
					return [this, bTrack] { return !Step.text.empty() && Bench.hand.has_value() == bTrack; };
				}
				if (Act == TEXT("wash"))
				{
					const rvui::Wash Which = rvui::Wash(int32(Number(10)));
					Do([Open, Which] { GRvTaste.wash = Which; Open(rvui::Window::SeeThrough); });
					Until(12, [this, Which] { return World->WashReady(Which); });
					return [this, Stands, Which] { return World->WashReady(Which) && Stands(rvui::Window::SeeThrough); };
				}
				if (Act == TEXT("quality"))
				{
					Do([Level = rvui::Display::Level(int32(Number(10)))] { GRvTaste.display = rvui::OfQuality(GRvTaste.display, Level); RvShowScreen(); });
					Wait(3); // The light needs some frames.
				}
				else if (Act == TEXT("mist")) Do([this] { rvui::Photo Photo; Photo.sky = rvui::Photo::Sky::Mist; PoseInTest = Photo; });
				else if (Act == TEXT("hour"))
				{
					Do([this, Hour = Number(10)] { rvui::Photo Photo; Photo.hour = Hour; PoseInTest = Photo; });
					Wait(8); // Smoke has to rise first.
					/* How many people there must be within 60 m, and how many of them in suits. */
					if (const int32 Least = int32(Number(11)), Suits = int32(Number(12)); Least > 0) return [this, Check, Name, Least, Suits, At = FVector2D(Number(2), Number(3))] {
						int32 All = 0, Fine = 0;
						for (int32 k = 0; k < art::piece::BODY_KINDS; k++) for (const int32 Piece : {art::piece::BodyOf(k), art::piece::BODY_CHEST + k}) // From far away, and from close by.
						{
							const int32 Here = World->ShownOf(Piece, At, 60).Num();
							All += Here;
							if (const int32 Body = art::piece::BodyOf(k); Body >= art::piece::BODY_SUIT_A && Body <= art::piece::BODY_SMART) Fine += Here;
						}
						for (int32 k = art::piece::SOFT_GENT; k < art::piece::SOFT_GENT + art::piece::SOFT_KINDS; k++)
						{
							const int32 Here = World->ShownOf(k, At, 60).Num(), Body = art::LookOf(k).body;
							All += Here;
							if (Body >= art::piece::BODY_SUIT_A && Body <= art::piece::BODY_SMART) Fine += Here;
						}
						const bool bOk = All >= Least && Fine >= Suits;
						if (!bOk) Check(false, Name + FString::Printf(TEXT(": %d people, %d of them in suits"), All, Fine));
						return bOk;
					};
				}
				else if (Act == TEXT("birds")) // Name of the piece, hour, how many at least, and within how many metres. It waits for them, goes to their middle, and they must be in the picture.
				{
					int32 Piece = INDEX_NONE;
					for (int32 k = 0; k < art::piece::COUNT; k++) if (Scene.IsValidIndex(10) && Scene[10] == UTF8_TO_TCHAR(art::PieceAt(k).name.c_str())) Piece = k;
					const int32 Least = FMath::Max(1, int32(Number(12)));
					const double Wide = Number(13);
					Do([this, Hour = Number(11)] { rvui::Photo Photo; Photo.hour = Hour; PoseInTest = Photo; World->bTame = true; });
					auto There = [this, Piece, Least, Wide, At = FVector2D(Number(2), Number(3))] { return World->ShownOf(Piece, At, Wide).Num() >= Least; };
					Until(90, There);
					Do([this, Check, There, Name, Piece, Wide, Turn, At = FVector2D(Number(2), Number(3))] {
						const TArray<FVector> Birds = World->ShownOf(Piece, At, Wide);
						Check(There(), Name + FString::Printf(TEXT(": %d birds are drawn there"), Birds.Num()));
						FVector Sum(0, 0, 0);
						for (const FVector& P : Birds) Sum += P / Birds.Num();
						Run().Mark = Birds.Num() ? FVector(Sum.X, Sum.Y, Turn) : FVector(At.X, At.Y, Turn);
					});
					LookAt([] { return Run().Mark; }, Far, Slope);
					return [this, Piece, Least, Wide, At = FVector2D(Number(2), Number(3))] {
						const auto* Hand = Cast<APlayerController>(GetController());
						int32 W = 0, H = 0, Seen = 0;
						if (Hand) Hand->GetViewportSize(W, H);
						FVector2D On;
						for (const FVector& P : World->ShownOf(Piece, At, Wide)) Seen += Hand && Hand->ProjectWorldLocationToScreen(P * 100, On) && On.X > 0 && On.Y > 0 && On.X < W && On.Y < H;
						return Seen >= Least;
					};
				}
				else if (Act == TEXT("near"))
				{
					Do([this, Check, Name, What = Scene.IsValidIndex(10) ? Scene[10] : FString(), Turn] {
						FVector Found(Focus.X, Focus.Y, 0);
						Check(World->NearThing(What, FVector2D(Focus), Found), Name + TEXT(": there is one of ") + What);
						Run().Mark = FVector(Found.X, Found.Y, Turn);
					});
					LookAt([] { return Run().Mark; }, Far, Slope);
				}
				else if (Act == TEXT("follow") || Act == TEXT("drive") || Act == TEXT("mast"))
				{
					const bool bInside = Scene[1] == TEXT("inside"); // In its depot one looks from outside.
					if (!bInside) Until(40, [this, Id = uint32(Number(10))] { FVector P, F; return World->TrainAt(Id, P, F); }); // It may still stand in its depot.
					Do([this, Check, Name, Turn, bInside, bDrives = Act != TEXT("follow"), Id = uint32(Number(10)), Weather = int32(Number(11))] {
						FVector P(0, 0, 0), F(1, 0, 0);
						const bool bThere = World->TrainAt(Id, P, F) || bInside;
						Check(bThere, Name + TEXT(": it is on its way"));
						if (!bThere) return;
						Chosen = Id; bFollow = true;
						Yaw = WantedYaw = FMath::RadiansToDegrees(FMath::Atan2(F.Y, F.X)) + Turn;
						if (Weather > 0) { rvui::Photo Photo; Photo.sky = rvui::Photo::Sky(Weather); PoseInTest = Photo; }
						if (const rvui::Way Ride = rvui::Way::Ride; bDrives) RideAlong(&Ride);
					});
					Until(12, [this] { return World->IsComplete(); });
					/* Behind the weather: how many degrees the head turns to the right, and up. Like the mouse, so it stops where a player's does. */
					if (Act == TEXT("drive") && (Number(12) != 0 || Number(13) != 0))
					{
						Do([this, Right = Number(12), Up = Number(13)] { WantedYaw += Right; WantedPitch += Up; });
						Wait(1);
					}
					/* Stops the world when a mast is so close that the shadow of its arm lies on the bonnet, and takes everything twice from exactly the same place: with what drives in the soft light, and without. First from the seat, then from outside. */
					if (Act == TEXT("mast"))
					{
						Do([this] { rvui::Photo Photo; Photo.sky = rvui::Photo::Sky::Fine; PoseInTest = Photo; });
						Until(60, [this] { const double Far = World->MastAhead(); if (Far < 6.8 || Far > 8.2) return false; World->SetPace(0); return true; });
						Wait(1);
						Do([this, Check, Note, Name] { const double Far = World->MastAhead(); Note(FString::Printf(TEXT("the mast is %.1f m ahead"), Far)); Check(Far > 6 && Far < 9, Name + TEXT(": it stands before a mast")); });
						auto Both = [this, Do, Wait, Snap, Name](const TCHAR* From) {
							for (const bool bLit : {true, false})
							{
								Do([this, bLit] { World->SetLooseUnlit(!bLit); });
								Wait(4); // The light needs some frames.
								Snap(*(Name + From + (bLit ? TEXT("-lit") : TEXT("-unlit"))));
							}
						};
						Both(TEXT("-seat"));
						LookAt([this, Id = uint32(Number(10)), Turn] { FVector P(0, 0, 0), F(1, 0, 0); World->TrainAt(Id, P, F); return FVector(P.X, P.Y, FMath::RadiansToDegrees(FMath::Atan2(F.Y, F.X)) + Turn); }, Far, Slope);
						Both(TEXT("-outside"));
						return [] { return true; };
					}
					/* The bars for building are away too. */
					if (Act == TEXT("drive")) return [this, bInside] { return IsDriving() && World->Driven.Is.IsSet() != bInside && !Buttons.ContainsByPredicate([](const FRvButton& B) { return B.Act == ERvAct::Bar; }); };
				}
				else if (Act == TEXT("line"))
				{
					const FVector2D A(Number(11), Number(12)), B(Number(13), Number(14));
					Do([this, A, bRoad = Number(10) > 0] { BenchKey(bRoad ? rvui::Deed::Road : rvui::Deed::Track); HeldAt = A; }); // As with the key: the bar opens, and its tool is in the hand.
					Wait(0.5);
					Tap(EKeys::LeftMouseButton);
					Wait(0.3);
					Do([this, B] { HeldAt = B; });
					/* The new line lies on the land, and a row that the scene asks for stands beside its end. */
					auto Lies = [this, Row = std::string(Scene.IsValidIndex(15) ? TCHAR_TO_UTF8(*Scene[15]) : "")] {
						return Seen.shown && Seen.end.has_value() && World->HasFresh() && (Row.empty() || std::any_of(Seen.facts.begin(), Seen.facts.end(), [&](const rvui::Row& R) { return R.cells[0].text == Row; }));
					};
					Until(20, Lies);
					return [Lies, Stands] { return Lies() && Stands(rvui::Window::Draw); };
				}
				/* A tool from its bar, as a player uses it: number of the bar, button in it, button in its window or 0, "built" or "refused", and the places of the clicks. What comes of it is what the scene waits for. */
				else if (Act == TEXT("try"))
				{
					const bool bBuilds = Scene.IsValidIndex(13) && Scene[13] == TEXT("built");
					auto PressOne = [this, Check, Name, Until](std::function<rvui::Window()> Where, int32 Id) {
						auto Find = [this, Where, Id] {
							const int32 Pane = Panes.IndexOfByPredicate([&](const FPane& P) { return P.Ask.window == Where(); });
							if (Pane >= 0) for (const FUiSpot& S : UiSpots) if (S.Slot == Panes[Pane].Slot && S.bButton && S.Spot.row == rvui::NO_ROW && S.Spot.button == Id) return ButtonAt(S.Box.GetCenter());
							return -1;
						};
						Until(8, [Find] { return Find() >= 0; });
						Run().Steps.push_back({0, [this, Find, Check, Name, Id] { const int32 i = Find(); Check(i >= 0, Name + FString::Printf(TEXT(": button %d can be pressed"), Id)); if (i >= 0) { const FRvButton Copy = Buttons[i]; Press(Copy); } }, nullptr, nullptr});
					};
					const int32 Bar = FMath::Clamp(int32(Number(10)), 0, int32(rvui::Bars().size()) - 1);
					Do([this, Bar] { OpenBar(Bar); Run().Before = BenchDone; });
					PressOne([Bar] { return rvui::Bars()[Bar].bar; }, int32(Number(11)));
					if (const int32 Option = int32(Number(12))) PressOne([this] { return Bench.hand ? Bench.hand->ask.window : rvui::Window::None; }, Option);
					Wait(0.3);
					for (int32 i = 14; Scene.IsValidIndex(i + 1); i += 2)
					{
						Do([this, At = FVector2D(Number(i), Number(i + 1))] { HeldAt = At; });
						Wait(0.5);
						if (bBuilds && !Scene.IsValidIndex(i + 3)) Until(20, [this] { return Seen.shown && Seen.ok; }); // The last click builds.
						Tap(EKeys::LeftMouseButton);
						Wait(0.3);
					}
					if (bBuilds)
					{
						Until(10, [this] { return BenchDone > Run().Before; });
						Do([this, Check, Name] { Check(BenchDone == Run().Before + 1, Name + TEXT(": its tool built it. ") + Message); });
						return [] { return true; };
					}
					/* No window lies over the place of the mouse, where the reason stands. */
					auto Refused = [this, InSight] {
						FVector2D At;
						return Seen.shown && !Seen.ok && !Seen.problem.empty() && BenchDone == Run().Before && HeldAt && InSight(*HeldAt, At) && !Panes.ContainsByPredicate([&](const FPane& P) { return P.Box.bIsValid && P.Box.IsInside(At); });
					};
					Until(30, Refused);
					return Refused;
				}
				/* Before the click: number of the tool's window, what it is about, five of its choices, the place of the mouse, and "fits" or "refused". Its building stands there half clear, and nothing is built. */
				else if (Act == TEXT("hold"))
				{
					rvui::Ask Tool = Who();
					Tool.window = rvui::Window(int32(Number(10))); Tool.about = uint32(Number(11));
					for (int32 i = 12; i < 17; i++) Tool.filter.push_back(int32(Number(i)));
					Do([this, Tool, At = FVector2D(Number(17), Number(18))] { OpenUi(Tool); HeldAt = At; });
					const bool bFits = Scene.IsValidIndex(19) && Scene[19] == TEXT("fits");
					auto Ready = [this, bFits] { return Seen.shown && Seen.ok == bFits && World->HasGhost() && (!Bench.hand || rvui::WashFor(Bench.hand->ask) == rvui::Wash::None || World->WashReady(rvui::WashFor(Bench.hand->ask))); };
					Until(20, Ready);
					Do([Check, Ready, Name] { Check(Ready(), Name + TEXT(": the building is there before the click")); });
					/* While the mouse goes round, as in -RvHoldMoves, it may come where nothing fits. */
					return [this, Stands, Window = rvui::Window(int32(Number(10)))] { return Seen.shown && World->HasGhost() && Stands(Window); };
				}
				else if (Act == TEXT("whole")) // Both ends are chosen, and nothing is built yet.
				{
					Do([this, A = Vec2(Number(10), Number(11)), B = Vec2(Number(12), Number(13))] {
						BenchKey(rvui::Deed::Track);
						if (!Bench.hand) return;
						rvui::Hand& Tool = *Bench.hand;
						Bench.bar.about = Tool.ask.about = uint32(rvui::BarItem::WholeLine);
						Tool.line.on = Tool.line.ends = true; Tool.line.from = A; Tool.line.to = B;
						SyncBench();
					});
					/* Two ways on the land, and both prices in the window. */
					auto Both = [this] {
						bool bPale = false, bClear = false;
						for (const rvui::Mark& M : Seen.marks) if (M.points.size() > 1) { bPale |= M.tone == rvui::Tone::Dim; bClear |= M.tone == rvui::Tone::Good; }
						return Seen.shown && Seen.ok && bPale && bClear && Panes.ContainsByPredicate([](const FPane& P) { return P.bTool && P.Ask.prices[0] >= 0 && P.Ask.prices[1] >= 0; });
					};
					Until(20, Both);
					return [Both, Stands] { return Both() && Stands(rvui::Window::Draw); };
				}
				return [] { return true; };
			};
			int32 Number = 0;
			for (const TArray<FString>& Scene : Scenes) if (Games.IsValidIndex(Here) && Scene[0] == Games[Here])
			{
				const double X = FCString::Atod(*Scene[2]), Y = FCString::Atod(*Scene[3]), Most = FCString::Atod(*Scene[7]);
				const FString Name = Scene.IsValidIndex(8) ? Scene[8] : FString::Printf(TEXT("%s-%d"), *Scene[0], ++Number);
				auto Happens = [this, X, Y, What = std::string(TCHAR_TO_UTF8(*Scene[1]))] { bool bIs = false; World->WithWorld([&](const rv::World& W) { bIs = Happened(W, What, {X, Y}); }); return bIs; };
				Look(X, Y, FCString::Atod(*Scene[5]), FCString::Atod(*Scene[4]), FCString::Atod(*Scene[6]));
				Do([this, Check, Name] { Check(World->IsComplete(), Name + TEXT(": everything is drawn")); });
				const std::function<bool()> Stands = First(Scene, Name);
				if (Most > 10) Snap(*(Name + TEXT("-before")));
				Until(Most, [Happens] { FRun& Is = Run(); if (Is.Time - Is.Turned < 0.25) return false; Is.Turned = Is.Time; return Happens(); });
				Do([Check, Happens, Name, What = Scene[1]] { Check(Happens(), Name + TEXT(": ") + What); });
				Wait(RvEyeWait(2));
				Do([Check, Stands, Name] { const bool bOk = Stands(); Check(bOk, Name + (bOk ? TEXT(": ready for the picture") : TEXT(": the window, line, strip, colours or birds did not come"))); });
				Snap(*Name);
				Do([Check, Stands, Name] { if (!Stands()) Check(false, Name + TEXT(": the window, line, strip, colours or birds went away before the picture was taken")); });
				/* -RvHold=20: how fast the game is at this place for so many seconds. The camera stands still and the world goes on. With -RvHoldMoves the mouse goes round in the picture all the time, without the real one. */
				static const double Seconds = [] { double S = 0; FParse::Value(FCommandLine::Get(), TEXT("RvHold="), S); return S; }();
				static const bool bCircles = FParse::Param(FCommandLine::Get(), TEXT("RvHoldMoves"));
				if (Seconds > 0)
				{
					Wait(2); // The picture is being written.
					Do([this] { Run().Held.Empty(); LastCycles = FPlatformTime::Cycles64(); });
					Until(Seconds, [this] {
						FRun& Is = Run();
						const uint64 Cycles = FPlatformTime::Cycles64();
						Is.Held.Add(RvFrameNow(Is.Time, float(FPlatformTime::ToMilliseconds64(Cycles - LastCycles)), 0, 0, 0));
						LastCycles = Cycles;
						if (bCircles) HeldAt = FVector2D(Focus.X, Focus.Y) + FVector2D(FMath::Cos(Is.Time * 2), FMath::Sin(Is.Time * 2)) * (Distance * 0.12);
						return false;
					});
					Do([this, Note, Check, Stands, Name] {
						const int32 N = Run().Held.Num();
						Note(Name + FString::Printf(TEXT(", held for %.0f s (%d frames): "), Seconds, N) + RV_SPEEDS);
						Note(Name + TEXT(" = ") + RvSpeeds(Run().Held));
						Check(N > 1 && Stands(), Name + TEXT(": it is still there after the measuring"));
						if (bCircles) HeldAt.Reset();
					});
				}
			}
			First({}, FString()); // The next world begins as usual.
			if (Games.IsValidIndex(Here + 1))
			{
				Do([this, Next = Here + 1, Game = Games[Here + 1]] { FRun& Is = Run(); Is.bLoads = true; Is.Loads = Next; World->Loop().Load(TCHAR_TO_UTF8(*Game)); });
				Until(90, [] { return false; }); // The level goes, and with it these steps.
				Do([Check, Game = Games[Here + 1]] { Run().bLoads = false; Check(false, Game + TEXT(": it opens")); });
			}
		}
		else if (Part == TEXT("screens"))
		{
			/* What a player sees before the game, in English and in Dutch: dev.sh starts it, with -RvMenu=NAME. Then into that game as Continue does, a lesson, and the game look-book that dev.sh makes. No mouse, no keys. */
			static uint32 Usual = RvTongue();
			/* What the player has on this computer, with the medals: a check may earn some, but must never keep them. */
			auto Kept = [] { FString Text; GConfig->GetString(TEXT("Riverfold"), TEXT("Likes"), Text, GGameUserSettingsIni); return Text; };
			static const FString Before = Kept();
			static const TCHAR* const Of[] = {TEXT("-en"), TEXT("-nl")};
			auto Says = [Do, Wait, Check](uint32 Which) {
				Do([Which, Check] { RvSpeak(Which); Check(RvTongue() == Which && (RvSay(TEXT("Covered bridge")) != TEXT("Covered bridge")) == (Which > 0), FString(TEXT("the language is there: ")) + Of[Which]); });
				Wait(0.5);
			};
			auto Begin = [this] { Run().High = Run().Solid = 0; LastCycles = FPlatformTime::Cycles64(); };
			auto Watch = [this] { // For Until: notes the longest frame.
				FRun& Is = Run();
				const uint64 Cycles = FPlatformTime::Cycles64();
				if (const double Ms = FPlatformTime::ToMilliseconds64(Cycles - LastCycles); Ms > Is.High) { Is.High = Ms; Is.Solid = Is.Time; }
				LastCycles = Cycles;
				return false;
			};
			if (!R.bLoads)
			{
				Until(60, [this] { return World->Evening->Now.bMenu; });
				Do([this, Check] { Check(World->Evening->Now.bMenu, TEXT("the game begins in the menu")); });
				for (uint32 k = 0; k < 2; k++)
				{
					Says(k);
					Do([this] { CloseUi(); OpeningInTest = 0.6; });
					Wait(4); // The train has to come so far.
					Snap(*(FString(TEXT("loading")) + Of[k]));
					Do([this, Begin] { OpeningInTest = -1; Begin(); });
					Until(1, Watch);
					Do([Note, k] { Note(FString::Printf(TEXT("from the loading picture to the menu%s: the longest frame took %.0f ms"), Of[k], Run().High)); }); // The number in the corner also counts the frame that wrote the picture before.
					Do([this, Check] { Check(bMenu, TEXT("the menu lies open")); });
					Snap(*(FString(TEXT("menu")) + Of[k]));
					struct FScreen { const TCHAR* Name; int32 Menu; rvui::Window Which; };
					for (const FScreen& Each : {FScreen{TEXT("new-game"), 1, rvui::Window::NewGame}, {TEXT("scenarios"), 18, rvui::Window::Tales}, {TEXT("lessons"), 19, rvui::Window::Lessons}, {TEXT("help"), 17, rvui::Window::Help},
						{TEXT("languages"), 10, rvui::Window::Languages}, {TEXT("saves"), 6, rvui::Window::Saves}, {TEXT("play-together"), 7, rvui::Window::Play}, {TEXT("scores"), 16, rvui::Window::Scores}, {TEXT("achievements-menu"), 23, rvui::Window::Medals}, {TEXT("settings"), 12, rvui::Window::Settings}, {TEXT("credits"), 13, rvui::Window::Credits}})
					{
						const FString Name = FString(Each.Name) + Of[k];
						Do([this, Menu = Each.Menu] { PressSheet({FBox2D(), ERvAct::Menu, Menu}); });
						Until(20, [Stands, Which = Each.Which] { return Stands(Which); });
						Wait(1.5); // Its pictures come a little later.
						Do([this, Check, Stands, Name, Which = Each.Which] { Check(Stands(Which) && !bMenu, Name + TEXT(": its window is there, and the menu is not")); });
						Snap(*Name);
						Do([this] { CloseUi(); });
						Wait(0.2);
					}
					/* The other pages of the credits. */
					for (const TCHAR* Name : {TEXT("credits-music"), TEXT("credits-sounds"), TEXT("before-you-play")})
					{
						Do([this] { if (!Shows(rvui::Window::Credits)) PressSheet({FBox2D(), ERvAct::Menu, 13}); });
						Do([this] { const int32 Is = Panes.IndexOfByPredicate([](const FPane& P) { return P.Ask.window == rvui::Window::Credits; }); if (Is >= 0) { rvui::Ask Next = Panes[Is].Ask; Next.tab++; Next.from = 0; OpenUi(Next, Is, true); } });
						Wait(1);
						Snap(*(FString(Name) + Of[k]));
					}
					Do([this] { CloseUi(); });
				}
				/* From the show behind the menu back to the game of the player: everything that differs is made again. */
				Until(60, [this] { return World->Loop().Shows(); });
				Wait(20);
				Do([this, Check, Begin] {
					FString Name;
					FParse::Value(FCommandLine::Get(), TEXT("RvMenu="), Name);
					Check(World->Loop().Shows(), TEXT("the world goes on behind the menu"));
					Check(World->Loop().From() == TCHAR_TO_UTF8(*Name), TEXT("the game behind the menu is ") + Name);
					Begin();
					RvSlowSay(TEXT("the click on Continue"));
					PressSheet({FBox2D(), ERvAct::Menu, 0});
				});
				Until(6, Watch);
				Do([this, Check, Note] {
					Check(!World->Evening->Now.bMenu && !World->Loop().Shows(), TEXT("Continue goes into the game without loading"));
					Note(FString::Printf(TEXT("from the menu into the game: the longest frame took %.0f ms, %.1f s after the click"), Run().High, Run().Solid));
				});
				Snap(TEXT("continued"));
				/* The window with saved games takes a small picture of the land as well, and so does saving. */
				Wait(1);
				Do([this, Begin] { Begin(); RvSlowSay(TEXT("the click on Saved games")); PressSheet({FBox2D(), ERvAct::Menu, 6}); });
				Until(2, Watch);
				Do([this, Check, Note] {
					Check(Shows(rvui::Window::Saves), TEXT("the window with saved games opens"));
					Note(FString::Printf(TEXT("the small picture for a saved game: the longest frame took %.0f ms, %.1f s after the click"), Run().High, Run().Solid));
					CloseUi();
				});
				/* A quick save, as with its key. In a test it goes to Saved/Tests/SaveGames, and it is taken away again. */
				Wait(1);
				Do([this, Begin] {
					World->Loop().Remove(rvui::GameLoop::QUICK);
					Begin(); RvSlowSay(TEXT("the quick save")); DoDeed(rvui::Deed::Save);
				});
				auto Quick = [this]() -> const rvui::SavedGame* { for (const rvui::SavedGame& Each : World->Loop().Saves()) if (Each.file == rvui::GameLoop::QUICK) return &Each; return nullptr; };
				Until(20, [Watch, Quick] { Watch(); return Quick() != nullptr; });
				Until(1, Watch);
				Do([this, Check, Note, Quick] {
					const rvui::SavedGame* Is = Quick();
					Check(Is && Is->problem.empty(), TEXT("the quick save is in the list"));
					Check(Is && Is->card.picture.size() > 10000, FString::Printf(TEXT("and it has a picture, of %d bytes"), Is ? int32(Is->card.picture.size()) : 0)); // One that is black or of one colour is much smaller.
					Note(FString::Printf(TEXT("the quick save: the longest frame took %.0f ms, %.1f s after the key"), Run().High, Run().Solid));
					rvui::Ask Next = Who(); Next.window = rvui::Window::Saves; Next.picked = {rvui::GameLoop::KeyOf(rvui::GameLoop::QUICK)};
					OpenUi(Next, -2);
				});
				Until(10, [Stands] { return Stands(rvui::Window::Saves); });
				Wait(1);
				Snap(TEXT("quicksave"));
				Do([this] { CloseUi(); World->Loop().Remove(rvui::GameLoop::QUICK); RvSlowSay(TEXT("the test begins the first lesson")); });
				Do([this] { Run().bLoads = true; Run().Loads = 1; World->Loop().New(rvui::WorldFor(rvui::Lesson::Bus)); });
				Until(120, [] { return false; }); // The level goes, and with it these steps.
				Do([Check] { Run().bLoads = false; RvSpeak(Usual); Check(false, TEXT("the first lesson begins")); });
			}
			else if (R.Loads == 1)
			{
				R.bLoads = false;
				Do([this] { bHelpInTest = true; });
				Until(60, [this] { return World->IsComplete() && !Step.text.empty(); });
				for (uint32 k = 0; k < 2; k++)
				{
					Says(k);
					Wait(2);
					Do([this, Check] { Check(World->Loop().Teaching() == rvui::Lesson::Bus && !Step.text.empty(), TEXT("the first lesson says what to do")); });
					Snap(*(FString(TEXT("lesson")) + Of[k]));
				}
				Do([this] { bHelpInTest = false; Run().bLoads = true; Run().Loads = 2; World->Loop().Load("look-book"); });
				Until(90, [] { return false; }); // The level goes again.
				Do([Check] { Run().bLoads = false; RvSpeak(Usual); Check(false, TEXT("the game with an old company opens")); });
			}
			else
			{
				/* The card of a medal, all medals, and a page of the book for each kind of photo. */
				R.bLoads = false;
				Until(60, [this] { return World->IsComplete() && World->Now().Books; });
				Do([this, Check] {
					Check(World->Now().Books != nullptr && World->Loop().From() == "look-book", TEXT("the game with an old company opens"));
					rvui::Photo Photo; Photo.hour = 11; PoseInTest = Photo; // Not by night.
				});
				auto Open = [this, Do](rvui::Window Which, std::function<int32()> Page) {
					Do([this, Which, Page] { CloseUi(); rvui::Ask Next = Who(); Next.window = Which; Next.tab = Page(); OpenUi(Next, -2); });
				};
				/* The first page with a photo of this kind, or 0. */
				auto PageWith = [this](int32 Faded) {
					int32 Page = 0;
					World->WithWorld([&](const rv::World& W) {
						rvui::Ask Next = Who(); Next.window = rvui::Window::History;
						for (int32 Tab = 1; Tab < 200 && !Page; Tab++)
						{
							Next.tab = Tab;
							const rvui::Sheet Made = rvui::Make(W, Next);
							if (!Made.parts.empty() && Made.parts[0].faded == Faded && (Made.parts[0].subject.p.x || Made.parts[0].subject.p.y)) Page = Tab;
						}
					});
					return Page;
				};
				for (uint32 k = 0; k < 2; k++)
				{
					Says(k);
					/* As WatchWorld does it, which leaves tests alone; but nothing is written. */
					Do([this] {
						CloseUi(); Medals.Empty(); MedalUntil = 0; GRvTaste.medals.clear();
						std::vector<rvui::MedalNote> Notes;
						if (const auto Books = World->Now().Books) rvui::Earn(Books->Feats, GRvTaste, &Notes);
						for (const rvui::MedalNote& Each : Notes) Medals.Add(Each);
					});
					Wait(0.5);
					Do([this, Check, k] { Check(!Medals.IsEmpty() && MedalUntil > 0, FString(TEXT("the card of a medal comes down")) + Of[k]); });
					Snap(*(FString(TEXT("medal")) + Of[k]));
					Do([this] { Medals.Empty(); MedalUntil = 0; });
					Open(rvui::Window::Medals, [] { return 0; });
					Until(20, [Stands] { return Stands(rvui::Window::Medals); });
					Wait(1);
					Do([Check, Stands, k] { Check(Stands(rvui::Window::Medals) && !GRvTaste.medals.empty(), FString(TEXT("the achievements open, and some are earned")) + Of[k]); });
					Snap(*(FString(TEXT("achievements")) + Of[k]));
					for (const auto& [Name, Faded] : {TPair<const TCHAR*, int32>{TEXT("book-brown"), 2}, {TEXT("book-grey"), 1}, {TEXT("book-colour"), 0}})
					{
						const FString Full = FString(Name) + Of[k];
						Open(rvui::Window::History, [this, PageWith, Faded = Faded] { return Run().Spot = PageWith(Faded); });
						Until(20, [this, Stands] { return Stands(rvui::Window::History) && EyesReady(1); });
						Wait(4); // The land of the photo is made, and its light needs some frames.
						Do([this, Check, Stands, Full] { Check(Run().Spot > 0 && Stands(rvui::Window::History) && EyesReady(1), Full + FString::Printf(TEXT(": page %d of the book is there, with its photo"), Run().Spot)); });
						Snap(*Full);
					}
				}
				Do([this, Check, Kept] {
					CloseUi(); PoseInTest.Reset(); GRvTaste.medals.clear(); RvSpeak(Usual);
					Check(Kept() == Before, TEXT("the medals and choices that the player has on this computer are as they were"));
				});
			}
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
		else if (Part == TEXT("host") || Part == TEXT("guest") || Part == TEXT("server"))
		{
			/* Each new world brings a new player and new steps. Stage tells how far it was. */
			using ERole = rvui::Together::Role;
			if (!R.bLoads) { R.bLoads = true; R.Stage = 0; }
			auto Is = [this](ERole Role) { return World->Loop().Now() != nullptr && World->Loop().together.Is() == Role && !World->Evening->Now.bMenu && !World->Evening->Now.bCovers; };
			auto Status = [this] { return FString(UTF8_TO_TCHAR(World->Loop().together.Status().c_str())); };
			/* Without this the rest makes no sense. The other program does not have to wait for nothing. */
			auto Need = [Check](bool bOk, const FString& Name) {
				Check(bOk, Name);
				if (bOk) return;
				for (int32 Turn = 1; Turn <= 5; Turn++) if (FVector Old; !HasTurn(Turn, Old)) GiveTurn(Turn, FVector::ZeroVector);
				Run().Steps.clear();
			};
			auto Turn = [Until, Do, Need](int32 Which, double Most) {
				Until(Most, [Which] { FVector What; return HasTurn(Which, What); });
				Do([Which, Need] { FVector What; Need(HasTurn(Which, What), FString::Printf(TEXT("the other program gives turn %d"), Which)); });
			};
			auto OpenPlay = [this, Do, Until, Click, Button, Ui, Check] {
				Do([this] { CloseUi(); ChooseTool(RvLook); });
				Click(Button(ERvAct::Menu, 2), TEXT("Game on the bar"));
				Click(Ui([](const rvui::Act& Act) { return Act.go && Act.go->window == rvui::Window::Play; }), TEXT("Play together"));
				Until(3, [this] { return Shows(rvui::Window::Play); });
				Do([this, Check] { Check(Shows(rvui::Window::Play), TEXT("the button opens the window for playing together")); });
			};
			auto OpenChat = [this, Do, Tap, Until, Check] {
				Do([this] { CloseUi(); ChooseTool(RvLook); });
				Tap(EKeys::Enter);
				Until(3, [this] { return Shows(rvui::Window::Chat); });
				Do([this, Check] { Check(Shows(rvui::Window::Chat), TEXT("Enter opens the chat")); });
			};
			/* The brush, through the host. */
			auto RaiseLand = [&] {
				Do([this] { CloseUi(); ChooseTool(RvLook); bFollow = false; Focus = WantedFocus = FVector(Shaping, 0); Distance = WantedDistance = 420; Pitch = WantedPitch = -62; });
				Click(BarOf(rvui::Window::LandBar), TEXT("Land on the bar"));
				Click(ToolButton(rvui::BarItem::Raise), TEXT("Raise"));
				Do([this, Check] { Check(HasHand(), TEXT("the button puts the brush in the hand")); });
				for (int32 i = 0; i < 8; i++) { Do([this] { BringFree(Shaping); }); Wait(0.6); }
				Until(12, [this] { return World->IsComplete(); });
				Do([this, InSight, Place, Check] {
					FVector2D At;
					const bool bSeen = InSight(Shaping, At);
					Check(bSeen && ButtonAt(At) < 0, TEXT("the place for the brush lies free on the screen"));
					Run().Mark = FVector(Shaping, World->Land().Height(Shaping.X, Shaping.Y));
					if (bSeen) Place(At);
				});
				Wait(0.4);
				Hold(EKeys::LeftMouseButton, 1.5);
				Until(6, [this] { const FVector& M = Run().Mark; return FMath::Abs(World->Land().Height(M.X, M.Y) - M.Z) > 0.3 && World->Loop().together.Hoped().empty(); });
				Wait(1); // The last strokes come back from the host.
				Do([this, Check] {
					FVector& M = Run().Mark;
					const double Now = World->Land().Height(M.X, M.Y);
					Check(Now - M.Z > 0.3, FString::Printf(TEXT("the brush raises the land through the host: from %.2f to %.2f m%s%s"), M.Z, Now, Message.IsEmpty() ? TEXT("") : TEXT(". Said last: "), *Message));
					M.Z = Now;
				});
				Snap(TEXT("brush"));
				Do([this] { CloseUi(); ChooseTool(RvLook); });
			};
			/* The last place that somebody showed in the chat. */
			auto Shown = [this](FVector& What) { for (int32 i = int32(UiActs.size()) - 1; i >= 0; i--) if (const auto& Look = UiActs[i].Act.look; Look && !Look->follow) { What = FVector(Look->p.x, Look->p.y, 0); return true; } return false; };

			if (Part == TEXT("host"))
			{
				Until(120, [Is] { return Is(ERole::Alone); });
				Do([Is, Need] { Need(Is(ERole::Alone), TEXT("the host has a world of its own")); });
				Wait(2);
				OpenPlay();
				Click(InPane(rvui::Window::Play, 31), TEXT("the password of the game"));
				Write(TEXT("sesame"));
				Click(InPane(rvui::Window::Play, 35), TEXT("Open at home"));
				Until(5, [Is] { return Is(ERole::Open); });
				Do([Is, Need] { Need(Is(ERole::Open), TEXT("the button opens the game for others")); });
				Snap(TEXT("play"));
				Do([this] { CloseUi(); GiveTurn(1, FVector::ZeroVector); });

				Turn(2, 420);
				Until(5, [this] { return World->Loop().together.Unread() > 0; });
				Do([this, Check] { Check(World->Loop().together.Unread() > 0, TEXT("the host is told that somebody wrote")); });
				OpenChat();
				Until(3, [Reads] { return Reads(rvui::Window::Chat, "hello host"); });
				Do([Reads, Check] { Check(Reads(rvui::Window::Chat, "hello host"), TEXT("the host reads what the guest wrote")); });
				Click(InPane(rvui::Window::Chat, 11), TEXT("the field of the chat"));
				Write(TEXT("hello guest"));
				Until(3, [Reads] { return Reads(rvui::Window::Chat, "hello guest"); });
				Do([this] { const Vec2 H = World->Home(); WantedFocus = FVector(H.x, H.y, 0); WantedDistance = 600; WantedPitch = -60; });
				Wait(1.5);
				Click(InPane(rvui::Window::Chat, 12), TEXT("Point"));
				Do([this, Check] { Check(OnMap(), TEXT("the button Point waits for a click on the land")); });
				Click([this](FVector2D& At) { return FreeSpot(At); }, TEXT("a place on the land"));
				Until(3, [Shown] { FVector What; return Shown(What); });
				Do([this, Check, Shown] { FVector What = FVector::ZeroVector; Check(Shown(What), TEXT("the place stands in the chat")); CloseUi(); GiveTurn(3, What); });

				Turn(4, 1200);
				Until(5, [this] { FVector What; return HasTurn(4, What) && FMath::Abs(World->Land().Height(What.X, What.Y) - What.Z) < 0.01; });
				Do([this, Check] {
					FVector What = FVector::ZeroVector;
					HasTurn(4, What);
					const double High = World->Land().Height(What.X, What.Y);
					Check(FMath::Abs(High - What.Z) < 0.01, FString::Printf(TEXT("the land that the guest raised has the same height here: %.3f and %.3f m"), High, What.Z));
				});
				OpenPlay();
				Click(InPane(rvui::Window::Play, int32(rvui::Window::Players)), TEXT("the tab Players"));
				Until(3, [Reads] { return Reads(rvui::Window::Players, "With a password"); });
				Do([Reads, Check] { Check(Reads(rvui::Window::Players, "With a password"), TEXT("the host sees the company of the guest, with its password")); });
				Snap(TEXT("players"));
				Click(InPane(rvui::Window::Players, int32(rvui::Window::Play)), TEXT("the tab Play together"));
				Click(InPane(rvui::Window::Play, 35), TEXT("Close for others"));
				Until(5, [Is] { return Is(ERole::Alone); });
				Do([this, Is, Check] { Check(Is(ERole::Alone), TEXT("the button closes the game, and the host plays on alone")); GiveTurn(5, FVector::ZeroVector); });
				Wait(3);
				Do([] { Run().bLoads = false; });
			}
			else if (Part == TEXT("server") && R.Stage == 0)
			{
				Until(90, [Is] { return Is(ERole::Alone); });
				Do([Is, Need] { Need(Is(ERole::Alone), TEXT("the player begins in a world of their own")); });
				OpenPlay();
				Click(InPane(rvui::Window::Play, 40), TEXT("the address"));
				Write(TEXT("localhost"));
				auto Asks = [this, InPane] { FVector2D At; return World->Loop().together.NeedsPassword() && InPane(rvui::Window::Play, 20)(At); };
				Until(45, Asks);
				Do([Asks, Need, Status] { Need(Asks(), TEXT("the server answers, and asks for its password ") + Status()); Run().Stage = 1; });
				Click(InPane(rvui::Window::Play, 20), TEXT("Password"));
				Write(TEXT("sesame"));
				Until(120, [] { return false; }); // The world of the server comes, and with it another player.
				Do([Need, Status] { Need(false, TEXT("the password brings the world of the server: ") + Status()); });
			}
			else if (Part == TEXT("server") && R.Stage == 1)
			{
				Until(90, [Is] { return Is(ERole::Guest); });
				Do([Is, Need, Status] { Need(Is(ERole::Guest), TEXT("the player is in the world of the server ") + Status()); });
				Wait(2);
				Snap(TEXT("server"));
				OpenChat();
				Until(5, [Reads] { return Reads(rvui::Window::Chat, "Welcome"); });
				Do([Reads, Check] { Check(Reads(rvui::Window::Chat, "Welcome"), TEXT("the server greets who comes in, as its owner wrote in joins.txt")); });
				Click(InPane(rvui::Window::Chat, 11), TEXT("the field of the chat"));
				Write(TEXT("hello server"));
				Until(5, [Reads] { return Reads(rvui::Window::Chat, "hello server"); });
				Do([Reads, Check] { Check(Reads(rvui::Window::Chat, "hello server"), TEXT("what the player wrote stands in the chat")); });
				Snap(TEXT("server-chat"));
				OpenPlay();
				Click(InPane(rvui::Window::Play, int32(rvui::Window::Players)), TEXT("the tab Players"));
				Click(InPane(rvui::Window::Players, 20), TEXT("New company"));
				Until(10, [this] { return World->Loop().together.Company() != 0; });
				Do([this, Need] { Need(World->Loop().together.Company() != 0, TEXT("the button starts a company on the server")); });
				RaiseLand();
				Do([this] { World->WithWorld([](const rv::World& W) { Run().Before = int32(W.tick); }); });
				Wait(4);
				Do([this, Check] { int32 Now = 0; World->WithWorld([&](const rv::World& W) { Now = int32(W.tick); }); Check(Now > Run().Before + 40, FString::Printf(TEXT("the time of the server goes on: %d steps in four seconds"), Now - Run().Before)); GiveTurn(6, Run().Mark); });
				/* Scripts/dev.sh types "stop" at the server now. */
				Until(40, [this, InPane] { FVector2D At; return World->Loop().together.Ended() && InPane(rvui::Window::Play, 22)(At); });
				Do([this, InPane, Need, Status] { FVector2D At; Need(World->Loop().together.Ended() && InPane(rvui::Window::Play, 22)(At), TEXT("the server stopped, and the window with the ways on opens by itself ") + Status()); });
				Snap(TEXT("server-stopped"));
				Do([] { Run().Stage = 2; });
				Click(InPane(rvui::Window::Play, 22), TEXT("Go on alone"));
				Until(90, [] { return false; }); // Another world again.
				Do([Need] { Need(false, TEXT("the player goes on alone")); });
			}
			else if (R.Stage == 0)
			{
				Turn(1, 300);
				Until(60, [Is] { return Is(ERole::Alone); });
				Do([Is, Need] { Need(Is(ERole::Alone), TEXT("the guest begins in a world of its own")); });
				OpenPlay();
				Click(InPane(rvui::Window::Play, 40), TEXT("the address"));
				Write(TEXT("localhost"));
				auto Asks = [this, InPane] { FVector2D At; return World->Loop().together.NeedsPassword() && InPane(rvui::Window::Play, 20)(At); };
				Until(45, Asks);
				Do([Asks, Need, Status] { Need(Asks(), TEXT("the window asks for the password of the host ") + Status()); });
				Snap(TEXT("password"));
				Click(InPane(rvui::Window::Play, 20), TEXT("Password"));
				Write(TEXT("wrong"));
				Until(20, [Is] { return Is(ERole::Alone); });
				Do([Is, Need] { Need(Is(ERole::Alone), TEXT("a wrong password does not open the door, and the own world is still there")); });
				Until(3, [Reads] { return Reads(rvui::Window::Play, "not right"); });
				Do([Reads, Check] { Check(Reads(rvui::Window::Play, "not right"), TEXT("the window says that the password is not right")); });
				Snap(TEXT("wrong"));
				Click(InPane(rvui::Window::Play, 40), TEXT("the address again"));
				Write(TEXT("localhost"));
				Until(45, Asks);
				Do([Asks, Need, Status] { Need(Asks(), TEXT("it asks for the password again ") + Status()); Run().Stage = 1; });
				Click(InPane(rvui::Window::Play, 20), TEXT("Password"));
				Write(TEXT("sesame"));
				Until(120, [] { return false; }); // The world of the host comes, and with it another player.
				Do([Need, Status] { Need(false, TEXT("the right password brings the world of the host: ") + Status()); });
			}
			else if (R.Stage == 1)
			{
				const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Pictures"));
				Until(90, [Is] { return Is(ERole::Guest); });
				Do([Is, Need, Status] { Need(Is(ERole::Guest), TEXT("the guest is in the world of the host ") + Status()); });
				Wait(2);
				/* An add-on that only the host has. */
				OpenPlay();
				Until(20, [InPane] { FVector2D At; return InPane(rvui::Window::Play, 60)(At); }); // The host reads its files first.
				Do([Check, InPane] { FVector2D At; Check(InPane(rvui::Window::Play, 60)(At) && !HasOwnModel(), TEXT("the window offers the models of the add-on, and nothing came without asking")); });
				Click(InPane(rvui::Window::Play, 60), TEXT("Get them"));
				Until(3, [this] { return bUiAsked; });
				Do([this, Check] { Check(bUiAsked && UiAsked.input.need == rvui::Need::Sure, TEXT("it asks whether this host can be trusted")); });
				Snap(TEXT("files"));
				Click(Button(ERvAct::UiGive, -2), TEXT("Yes"));
				Until(60, [] { return HasOwnModel(); });
				Do([Check] { Check(HasOwnModel(), TEXT("the files came from the host, and the models are there while the guest plays")); });
				/* A company, with a password. */
				Click(InPane(rvui::Window::Play, int32(rvui::Window::Players)), TEXT("the tab Players"));
				Click(InPane(rvui::Window::Players, 20), TEXT("New company"));
				Until(10, [this] { return World->Loop().together.Company() != 0; });
				Do([this, Need] { Need(World->Loop().together.Company() != 0, TEXT("the button starts a company for the guest")); });
				Click(InPane(rvui::Window::Players, 31), TEXT("With a password"));
				Write(TEXT("rails"));
				Until(5, [Reads] { return Reads(rvui::Window::Players, "With a password"); });
				Do([Reads, Check] { Check(Reads(rvui::Window::Players, "With a password"), TEXT("the company of the guest has a password")); });
				Snap(TEXT("players"));
				/* Talking. */
				OpenChat();
				Click(InPane(rvui::Window::Chat, 11), TEXT("the field of the chat"));
				Write(TEXT("hello host"));
				Until(5, [Reads] { return Reads(rvui::Window::Chat, "hello host"); });
				Do([this, Reads, Check] { Check(Reads(rvui::Window::Chat, "hello host"), TEXT("what the guest wrote stands in the chat")); CloseUi(); GiveTurn(2, FVector::ZeroVector); });

				Turn(3, 180);
				OpenChat();
				Until(5, [Reads, Shown] { FVector What; return Reads(rvui::Window::Chat, "hello guest") && Shown(What); });
				Do([Reads, Check] { Check(Reads(rvui::Window::Chat, "hello guest"), TEXT("the guest reads the answer of the host")); });
				Snap(TEXT("chat"));
				Do([this] { WantedFocus = FVector(WantedFocus.X + 900, WantedFocus.Y, 0); });
				Click(Ui([](const rvui::Act& Act) { return Act.look && !Act.look->follow; }), TEXT("the place that the host showed"));
				Do([this, Check] {
					FVector What = FVector::ZeroVector;
					HasTurn(3, What);
					const double Off = FVector2D::Distance(FVector2D(WantedFocus), FVector2D(What));
					Check(Off < 5, FString::Printf(TEXT("a click on the place brings the camera there, %.1f m beside it"), Off));
				});
				RaiseLand();
				/* The picture of the whole map. The world of a guest goes on afterwards from where the host is. */
				auto Newest = [Folder] {
					TArray<FString> Now;
					IFileManager::Get().FindFiles(Now, *(Folder / TEXT("*.png")), true, false);
					for (const FString& File : Now) if (!Run().Files.Contains(File)) return File;
					return FString();
				};
				Do([Folder] { Run().Files.Reset(); IFileManager::Get().FindFiles(Run().Files, *(Folder / TEXT("*.png")), true, false); });
				Tap(EKeys::F12);
				Until(3, [this] { return Shows(rvui::Window::Photo); });
				Click(Ui([](const rvui::Act& Act) { return Act.shoot && Act.shoot->what == rvui::Shoot::What::Map; }), TEXT("Whole map"));
				Until(700, [this, Newest] { return EyesReady(3) && !Newest().IsEmpty(); });
				Wait(1);
				Do([this, Check, Note, Folder, Newest] {
					const FString File = Newest();
					const int64 Size = File.IsEmpty() ? 0 : IFileManager::Get().FileSize(*(Folder / File));
					Check(EyesReady(3) && Size > 1000000, TEXT("the guest makes a picture of the whole map"));
					if (Size > 0) { Note(FString::Printf(TEXT("%s, %lld kB. The test takes it away again"), *File, Size / 1024)); IFileManager::Get().Delete(*(Folder / File)); }
					CloseUi();
				});
				Until(60, [Is, Status] { return Is(ERole::Guest) && Status().IsEmpty(); });
				Do([Is, Need, Status] { Need(Is(ERole::Guest) && Status().IsEmpty(), TEXT("after that long picture the guest is still in the game ") + Status()); GiveTurn(4, Run().Mark); });

				Turn(5, 180);
				Until(20, [this, InPane] { FVector2D At; return World->Loop().together.Ended() && InPane(rvui::Window::Play, 22)(At); });
				Do([this, InPane, Need, Status] { FVector2D At; Need(World->Loop().together.Ended() && InPane(rvui::Window::Play, 22)(At), TEXT("the host closed, and the window with the ways on opens by itself ") + Status()); });
				Snap(TEXT("closed"));
				Do([] { Run().Stage = 2; });
				Click(InPane(rvui::Window::Play, 22), TEXT("Go on alone"));
				Until(90, [] { return false; }); // Another world again.
				Do([Need] { Need(false, TEXT("the guest goes on alone")); });
			}
			else
			{
				Until(60, [Is] { return Is(ERole::Alone); });
				Do([this, Is, Check] {
					const FVector M = Run().Mark;
					Check(Is(ERole::Alone) && World->Loop().together.Company() != 0, TEXT("the guest goes on alone, with its own company"));
					Check(FMath::Abs(World->Land().Height(M.X, M.Y) - M.Z) < 0.01, TEXT("in the same world, with the land that it raised"));
				});
				Wait(1);
				Snap(TEXT("alone"));
				Do([] { Run().bLoads = false; });
			}
		}
		else if (Part == TEXT("list"))
		{
			/* A real try with Epic, for which Joris has to agree each time: Docs/connection.md, "One try with Epic". No port is opened and nobody is let in. */
			rvui::Board* const Board = World->Loop().together.board.get(); // Not shared: when the program closes halfway, the end of the board takes the game off.
			if (!Board) { Do([Check] { Check(false, TEXT("this game was built without the codes for Epic")); }); return; }
			auto Turn = [Board] { Board->Update([](const std::string&, const uint8_t*, size_t) {}, [](const std::string&) {}); };
			const online::Notice First{"Riverfold test", "test", "4 km, 1925", 3, 8, true, 0, ""};
			auto Own = [Board]() -> const online::Notice* { for (const online::Notice& N : Board->Found()) if (!Board->Own().empty() && N.address == "relay:" + Board->Own()) return &N; return nullptr; };
			/** Asks for the list every five seconds, until it is as it should be. */
			auto Seek = [Do, Until, Turn, Board](std::function<bool()> Good) {
				Do([] { Run().Solid = 0; });
				Until(60, [Turn, Board, Good] { Turn(); if (FPlatformTime::Seconds() > Run().Solid) { Run().Solid = FPlatformTime::Seconds() + 5; Board->Look(); } return Board->Looked() && Good(); });
			};
			Do([Board] { Board->Cover(true); Board->Begin(); });
			Until(60, [Turn, Board] { Turn(); return !Board->Own().empty(); });
			Do([Check, Board] { Check(!Board->Own().empty(), TEXT("signed in, and the address of this home is hidden. ") + FString(UTF8_TO_TCHAR(Board->Problem().c_str()))); });
			Do([Board, First] { if (!Board->Own().empty()) Board->Show(&First); });
			Until(40, [Turn, Board] { Turn(); return Board->Shown(); });
			Do([Check, Board] { Check(Board->Shown(), TEXT("Epic took the game. ") + FString(UTF8_TO_TCHAR(Board->Fault().c_str()))); });
			Seek([Own] { return Own() != nullptr; });
			Do([Check, Note, Board, Own, First] {
				const online::Notice* N = Own();
				Note(FString::Printf(TEXT("%d games on the list"), int32(Board->Found().size())));
				Check(N != nullptr, TEXT("the search finds it, with our word in place of an address. ") + FString(UTF8_TO_TCHAR(Board->Fault().c_str())));
				Check(N && N->name == First.name && N->version == First.version && N->map == First.map && N->players == First.players && N->most == First.most && N->password, TEXT("name, version, map, players and lock are as written"));
			});
			Do([Board, First] { online::Notice More = First; More.players = 4; if (!Board->Own().empty()) Board->Show(&More); });
			Seek([Own] { return Own() && Own()->players == 4; });
			Do([Check, Own] { Check(Own() && Own()->players == 4, TEXT("a change arrives")); });
			/* These steps always come, whatever failed before. */
			Do([Board] { Board->Show(nullptr); });
			Until(5, [Turn] { Turn(); return false; }); // Epic needs a moment.
			Do([Board, Own] { Run().Before = Own() != nullptr; });
			Seek([Own] { return Own() == nullptr; });
			Do([Check, Own] { Check(Run().Before && !Own(), TEXT("taken off: it was on the list, and the search does not find it any more")); });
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
