/* Whole lines, built with the real mouse: a bus, a truck, a train, a tram, a ship and an aircraft. The library Ui says what a player would do next (rvui/trial.h), and this does it:
 * it moves the camera and the mouse, presses the buttons, and reads what the windows show. Start it with
 *     -RvKeys -RvLines -RvTest=lines -RvMap=5 -RvSize=8 -RvYear=1960 -RvRivals=0        or with -RvLines=train for one of them.
 * With -RvByHelp it is a new player who only does what the line of help says: its button, and its place when it shows one. Scripts/dev.sh newcomer.
 * The report and the pictures are in Saved/Tests. The same clicks are tried without Unreal by Ui/tests/trial.cpp. See Docs/bars.md. */
#include "RvPlayer.h"
#include "RvWorld.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "rvui/trial.h"
#include <memory>

bool RvPairGuest();
bool RvPairLinesDone(const FString& Report, int32 Passed, int32 Failed);

namespace
{
	using FTrial = rvui::Trial;
	enum class EPart : uint8 { Ask, Look, Aim, Down, Up, Option, Rest, Show, Next };
	const TCHAR* const ANSWER = TEXT("an option in the list");
}

struct FRvLineTest
{
	TArray<FTrial::Line> Lines;
	std::unique_ptr<FTrial> Trial;
	FTrial::Move Step;
	EPart Part = EPart::Next;
	double Time = 0, Wait = 0;           ///< Seconds in this part, and how long it takes.
	int32 Tries = 0, Failed = 0, Passed = 0, Steps = 0;
	int32 Option = -1;                   ///< The choice in the list that a button opens.
	bool bWheel = false;
	bool bByHelp = false;                ///< Only what the line of help says.
	int32 Clicks = 0;
	double Total = 0;                    ///< Seconds.
	FString Told;                        ///< The sentence that was read last.
	FString Report;
	void Go(EPart To, double Seconds) { Part = To; Time = 0; Wait = Seconds; }
};

bool ARvPlayer::TestsLines()
{
	static const bool bAsked = [] { FString Name; const TCHAR* Line = FCommandLine::Get(); return FParse::Param(Line, TEXT("RvLines")) || FParse::Value(Line, TEXT("RvLines="), Name); }();
	return bAsked;
}

/** The button that a click there would press: the one that was drawn last. */
int32 ARvPlayer::ButtonAt(const FVector2D& At) const
{
	for (int32 i = Buttons.Num() - 1; i >= 0; i--) if (Buttons[i].Box.IsInside(At)) return i;
	return -1;
}

/** A place on the screen without a window or a button, as near as possible to the middle. */
bool ARvPlayer::FreeSpot(FVector2D& Out) const
{
	if (!GEngine || !GEngine->GameViewport || !GEngine->GameViewport->Viewport) return false;
	const FVector2D Size(GEngine->GameViewport->Viewport->GetSizeXY());
	double Best = 1e18;
	for (int32 i = 2; i <= 18; i++) for (int32 j = 3; j <= 15; j++)
	{
		const FVector2D At(Size.X * i / 20, Size.Y * j / 20);
		const FBox2D Room(At - FVector2D(24, 24), At + FVector2D(24, 24));
		bool bFree = !(Window.bIsValid && Window.Intersect(Room));
		for (const FPane& P : Panes) bFree &= !(P.Box.bIsValid && P.Box.Intersect(Room));
		for (const FRvButton& B : Buttons) bFree &= !(B.Box.bIsValid && B.Box.Intersect(Room));
		const double Far = FVector2D::DistSquared(At, Size * 0.5);
		if (bFree && Far < Best) { Best = Far; Out = At; }
	}
	return Best < 1e18;
}

/** Moves the camera so that this place of the land lies beside all windows. Call it a few times, with half a second between them, because the camera follows softly. True: it lies there. */
bool ARvPlayer::BringFree(const FVector2D& P)
{
	const auto* PC = Cast<APlayerController>(GetController());
	FVector2D At, Wish;
	FVector Start, Sight, Hit;
	if (!PC || !FreeSpot(Wish) || !PC->ProjectWorldLocationToScreen(FVector(P.X, P.Y, World->Surface(P.X, P.Y)) * 100, At)) return false;
	if (FVector2D::Distance(At, Wish) <= 12) return true;
	if (PC->DeprojectScreenPositionToWorld(Wish.X, Wish.Y, Start, Sight) && World->Pick(Start / 100, Sight, Hit)) WantedFocus += FVector(P.X - Hit.X, P.Y - Hit.Y, 0);
	return false;
}

void ARvPlayer::PressLines(float Delta)
{
	auto* PC = Cast<APlayerController>(GetController());
	if (!PC || !GEngine || !GEngine->GameViewport) return;
	auto Key = [&](const FKey& K, bool bDown) { PC->InputKey(FInputKeyEventArgs::CreateSimulated(K, bDown ? IE_Pressed : IE_Released, bDown ? 1 : 0)); };
	const FVector2D Size(GEngine->GameViewport->Viewport->GetSizeXY());
	const FString Base = FPaths::ProjectSavedDir() / TEXT("Tests") / (TestName.IsEmpty() ? FString(TEXT("lines")) : TestName);
	auto Shot = [&](const FString& Name) { FScreenshotRequest::RequestScreenshot(Base + TEXT("-") + Name + TEXT(".png"), true, false); };
	if (!LineTest.IsValid())
	{
		LineTest = MakeShared<FRvLineTest>();
		FString Only;
		FParse::Value(FCommandLine::Get(), TEXT("RvLines="), Only);
		for (int32 i = 0; i < int32(FTrial::Line::COUNT); i++) if (Only.IsEmpty() || Only == UTF8_TO_TCHAR(FTrial::NameOf(FTrial::Line(i)))) LineTest->Lines.Add(FTrial::Line(i));
		if ((LineTest->bByHelp = FParse::Param(FCommandLine::Get(), TEXT("RvByHelp")))) GRvTaste.first_line = true;
		if (!RvPairGuest()) World->Hurry(rv::World::MONTH); // The first month, so that the industries are at work.
	}
	FRvLineTest& T = *LineTest;
	T.Time += Delta; T.Total += Delta;
	const FTrial::Move& M = T.Step;
	auto Note = [&](const FString& Text) { T.Report += TEXT("       ") + Text + TEXT("\n"); };
	/* A button that does this. bList: a choice in the list that it opens, and then Option says which. */
	auto Find = [&](int32& Option) {
		Option = -1;
		if (M.what != FTrial::What::Bar) return ButtonFor(M.press, Option);
		for (int32 i = Buttons.Num() - 1; i >= 0; i--) if (const FRvButton& B = Buttons[i]; B.Act == ERvAct::Bar && B.Value >= 0 && B.Value < int32(rvui::Bars().size()) && rvui::Bars()[B.Value].bar == M.open.window) return i;
		return -1;
	};
	auto Place = [&](const FVector2D& At) { PC->SetMouseLocation(int32(At.X), int32(At.Y)); };
	auto Free = [&](FVector2D& Out) { return FreeSpot(Out); };
	auto OnScreen = [&](const rv::Vec2& P, FVector2D& At) { return PC->ProjectWorldLocationToScreen(FVector(P.x, P.y, World->Surface(P.x, P.y)) * 100, At); };
	auto OnLand = [&](const FVector2D& At, FVector& Hit) { FVector Start, Sight; return PC->DeprojectScreenPositionToWorld(At.X, At.Y, Start, Sight) && World->Pick(Start / 100, Sight, Hit); };
	const bool bOnLand = M.what == FTrial::What::Land || M.what == FTrial::What::Open;
	const bool bOnButton = M.what == FTrial::What::Press || M.what == FTrial::What::Bar;

	switch (T.Part)
	{
	case EPart::Next:
		if (T.Time < T.Wait) return;
		if (T.Lines.IsEmpty())
		{
			T.Report += FString::Printf(TEXT("%d of %d lines work\n"), T.Passed, T.Passed + T.Failed);
			if (RvPairLinesDone(T.Report, T.Passed, T.Failed)) { CloseUi(); LineTest.Reset(); return; }
			FFileHelper::SaveStringToFile(T.Report, *(Base + TEXT(".txt")));
			bKeys = false;
			RvQuit(TEXT("the test is done"));
			return;
		}
		T.Trial = std::make_unique<FTrial>(T.Lines[0]);
		T.Report += FString(TEXT("== ")) + UTF8_TO_TCHAR(FTrial::NameOf(T.Lines[0])) + TEXT("\n");
		T.Lines.RemoveAt(0);
		T.Steps = 0;
		CloseUi();
		ChooseTool(RvLook);
		T.Go(EPart::Ask, 0.3);
		return;

	case EPart::Ask:
	{
		if (T.Time < T.Wait) return;
		World->WithWorld([&](const rv::World& W) {
			const std::optional<rvui::Hand> Held = Bench.hand ? Bench.hand : bHand ? std::optional<rvui::Hand>(Hand) : std::nullopt;
			FTrial::View View{W, Who(), Held ? &*Held : nullptr, {}};
			for (const FPane& P : Panes) if (!P.bTool) View.open.push_back(P.Ask);
			T.Step = T.Trial->Next(View);
		});
		T.Tries = 0; T.Option = -1; T.Steps++;
		/* A step that names no button would end the program: std::function throws when it is empty. */
		if (M.what == FTrial::What::Press && !M.press) { Note(FString::Printf(TEXT("FAILED: this step says to press a button, but not which: \"%s\" (step %d)"), UTF8_TO_TCHAR(M.name.c_str()), T.Steps)); T.Step.what = FTrial::What::Failed; }
		if (T.bByHelp && M.what != FTrial::What::Wait && M.what != FTrial::What::Done && M.what != FTrial::What::Failed)
		{
			/* Step is of the player: what the strip on the screen says at this moment. */
			const rvui::NextStep& Help = Step;
			const FString Says = UTF8_TO_TCHAR(Help.text.c_str());
			const FString Does = UTF8_TO_TCHAR(M.name.c_str());
			bool bSays = !Says.IsEmpty();
			if (Says != T.Told) { T.Told = Says; T.Report += FString::Printf(TEXT("%4.0f s  \"%s\"\n"), T.Total, *Says); }
			if (M.what == FTrial::What::Bar) bSays &= Help.bar == M.open.window;
			else if (M.what == FTrial::What::Press && Help.step != rvui::NextStep::At::Buy) { bSays &= bool(Help.press); if (Help.press) T.Step.press = Help.press; } // In the shop the player chooses.
			else if (Help.at && (M.what == FTrial::What::Land || M.what == FTrial::What::Open)) T.Step.at = *Help.at;
			if (!bSays) { T.Failed++; T.Report += TEXT("FAILED the line of help does not ask for this: ") + Does + TEXT("\n"); }
			T.Clicks++;
			UE_LOG(LogTemp, Display, TEXT("Riverfold newcomer: click %d, %s"), T.Clicks, *Does);
		}
		if (M.what == FTrial::What::Wait)
		{
			if (M.days && !RvPairGuest()) World->Hurry(FMath::Max(1, M.days * rv::World::MONTH / 30));
			T.Go(EPart::Ask, 0.15);
		}
		else if (M.what == FTrial::What::Done || M.what == FTrial::What::Failed || T.Steps > 20000)
		{
			const bool bGood = M.what == FTrial::What::Done;
			(bGood ? T.Passed : T.Failed)++;
			T.Report += UTF8_TO_TCHAR(T.Trial->report.c_str());
			if (T.bByHelp) Note(FString::Printf(TEXT("%d steps, each with one or two clicks"), T.Clicks));
			if (!bGood && !Message.IsEmpty()) Note(TEXT("said last: ") + Message);
			FFileHelper::SaveStringToFile(T.Report, *(Base + TEXT(".txt"))); // Also when it stops halfway.
			/* The vehicle on its way, for the picture. */
			if (const uint32 Id = T.Trial->Vehicle(); Id && bGood) { CloseUi(); ShowUi(rvui::Window::Vehicle, Id, uint8(RvFleetOf(Id) + 1)); Chosen = Id; bFollow = true; WantedDistance = 220; WantedPitch = -35; }
			T.Go(EPart::Show, 2.5);
		}
		else if (M.what == FTrial::What::Show) { ShowUi(M.open.window, M.open.about, M.open.kind); T.Go(EPart::Rest, 0.3); }
		else if (M.what == FTrial::What::Escape) { Key(EKeys::Escape, true); T.Go(EPart::Up, 0.1); }
		else if (M.what == FTrial::What::Turn) { Key(EKeys::LeftControl, true); T.Go(EPart::Aim, 0.1); }
		else if (M.what == FTrial::What::Land || M.what == FTrial::What::Open) // Not bOnLand: that was worked out before this step was asked for.
		{
			bFollow = false;
			const bool bFar = FVector2D::Distance(FVector2D(WantedFocus), FVector2D(M.at.x, M.at.y)) > 2000;
			WantedFocus = FVector(M.at.x, M.at.y, 0); WantedDistance = FMath::Clamp(M.far, 120.0, 900.0); WantedPitch = -62;
			if (bFar) { Focus = WantedFocus; Distance = WantedDistance; }
			T.Go(EPart::Look, bFar ? 2.0 : 1.0);
		}
		else T.Go(EPart::Aim, 0.1);
		return;
	}

	case EPart::Look:
	{
		/* The place must not lie below a window: then the camera moves until it lies beside it. */
		if (T.Time < T.Wait) return;
		FVector2D At, Wish;
		FVector Hit;
		if (T.Tries < 6 && Free(Wish) && OnScreen(M.at, At) && FVector2D::Distance(At, Wish) > 12 && OnLand(Wish, Hit))
		{
			T.Tries++;
			WantedFocus += FVector(M.at.x - Hit.X, M.at.y - Hit.Y, 0);
			T.Go(EPart::Look, 0.7);
			return;
		}
		if (!OnScreen(M.at, At)) Note(FString::Printf(TEXT("not on the screen: %s"), UTF8_TO_TCHAR(M.name.c_str())));
		else if (ButtonAt(At) >= 0) Note(FString::Printf(TEXT("a window lies over it: %s"), UTF8_TO_TCHAR(M.name.c_str())));
		Place(At);
		T.Go(EPart::Down, 0.35);
		return;
	}

	case EPart::Aim:
	{
		if (T.Time < T.Wait) return;
		if (M.what == FTrial::What::Turn)
		{
			/* One notch of the wheel after the other. */
			const FKey Way = M.steps > 0 ? EKeys::MouseScrollUp : EKeys::MouseScrollDown;
			Key(Way, !T.bWheel);
			T.bWheel = !T.bWheel;
			if (!T.bWheel && ++T.Tries >= FMath::Abs(M.steps)) { Key(EKeys::LeftControl, false); T.Go(EPart::Rest, 0.3); } else T.Go(EPart::Aim, 0.05);
			return;
		}
		int32 Option = -1;
		const int32 i = Find(Option);
		if (i < 0)
		{
			/* Not drawn yet, or further down in a window: wait, and then turn the wheel over each window. */
			if (++T.Tries > 60) { Note(FString::Printf(TEXT("no such button: %s"), UTF8_TO_TCHAR(M.name.c_str()))); T.Go(EPart::Rest, 0.1); return; }
			if (T.Tries > 12 && Panes.Num())
			{
				const FPane& P = Panes[Panes.Num() - 1 - ((T.Tries - 12) / 12) % Panes.Num()];
				if (P.Box.bIsValid) { Place(P.TableEnd > P.TableTop ? FVector2D(P.Box.GetCenter().X, (P.TableTop + P.TableEnd) / 2) : P.Box.GetCenter()); Key(EKeys::MouseScrollDown, T.Tries % 2 == 0); }
			}
			T.Go(EPart::Aim, 0.12);
			return;
		}
		Key(EKeys::MouseScrollDown, false);
		const FVector2D At = Buttons[i].Box.GetCenter();
		if (ButtonAt(At) != i && T.Tries < 60)
		{
			/* Another window lies over it. A click on any free corner of its own window brings that to the front. */
			T.Tries += 10;
			const int32 Slot = Buttons[i].Value >= 0 ? UiActs[Buttons[i].Value].Slot : UiNeeds[-Buttons[i].Value - 1].second;
			const int32 Index = Buttons[i].Act == ERvAct::Ui ? PaneOf(Slot) : -1;
			bool bFound = false;
			if (Index >= 0) for (int32 a = 1; a < 20 && !bFound; a++) for (int32 b = 1; b < 20 && !bFound; b++)
			{
				const FVector2D Q = Panes[Index].Box.Min + Panes[Index].Box.GetSize() * FVector2D(a / 20.0, b / 20.0);
				const int32 On = ButtonAt(Q);
				if (On >= 0 && Buttons[On].Act == ERvAct::Ui && Buttons[On].Value == -1000000 - Slot) { Place(Q); bFound = true; }
			}
			if (bFound) { T.Option = -2; T.Go(EPart::Down, 0.2); return; } // -2: only to the front.
			Note(FString::Printf(TEXT("covered by another window: %s"), UTF8_TO_TCHAR(M.name.c_str())));
			if (Index >= 0) FrontPane(Index);
			T.Go(EPart::Aim, 0.2);
			return;
		}
		T.Option = Option;
		Place(At);
		T.Go(EPart::Down, 0.25);
		return;
	}

	case EPart::Down:
	{
		if (T.Time < T.Wait) return;
		/* A window can grow or move while the mouse comes: look again. */
		if (bOnButton && T.Option != -2)
		{
			int32 Option = -1;
			const int32 i = Find(Option);
			double X = 0, Y = 0;
			if (T.Tries < 60 && PC->GetMousePosition(X, Y) && (i < 0 || !Buttons[i].Box.IsInside(FVector2D(X, Y)))) { T.Tries++; T.Go(EPart::Aim, 0); return; }
			T.Option = Option;
		}
		Key(EKeys::LeftMouseButton, true);
		T.Go(EPart::Up, 0.12);
		return;
	}

	case EPart::Up:
		if (T.Time < T.Wait) return;
		if (M.what == FTrial::What::Escape) { Key(EKeys::Escape, false); T.Go(EPart::Rest, 0.25); return; }
		Key(EKeys::LeftMouseButton, false);
		if (bOnButton && T.Option == -2) { T.Go(EPart::Aim, 0.2); return; }
		if (bOnButton && T.Option >= 0) { T.Tries = 0; T.Go(EPart::Option, 0.3); return; }
		T.Go(EPart::Rest, bOnLand ? 0.4 : 0.3);
		return;

	case EPart::Option:
	{
		if (T.Time < T.Wait) return;
		/* The list is open now: the choice itself. */
		int32 i = Buttons.Num() - 1;
		while (i >= 0 && !(Buttons[i].Act == ERvAct::UiGive && Buttons[i].Value == T.Option)) i--;
		if (i < 0) { if (++T.Tries > 15) { Note(FString::Printf(TEXT("not there: %s"), ANSWER)); T.Go(EPart::Rest, 0.1); } else T.Go(EPart::Option, 0.1); return; }
		Place(Buttons[i].Box.GetCenter());
		T.Step.what = FTrial::What::Open; // The rest is as for a click on the land.
		T.Option = -1;
		T.Go(EPart::Down, 0.25);
		return;
	}

	case EPart::Rest:
		if (T.Time >= T.Wait) T.Go(EPart::Ask, T.bByHelp ? 0.6 : 0); // The strip looks four times in a second.
		return;

	case EPart::Show:
		if (T.Time < T.Wait) return;
		Shot(UTF8_TO_TCHAR(FTrial::NameOf(T.Trial->Which())));
		T.Go(EPart::Next, 0.8);
		return;
	}
}
