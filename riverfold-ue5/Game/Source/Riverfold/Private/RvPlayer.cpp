#include "RvPlayer.h"
#include "rvui/quality.h"
#include "RvPaper.h"
#include "RvWorld.h"
#include "rvui/field.h"
#include "rvui/opening.h"
#include "rvui/start.h"
#include "rvui/ten_lines.h"
#include "rvui/vehicles.h"
#include "rvui/pace.h"
#include "rvart/icon.h"
#include "rvart/bar.h"
#include "Async/Async.h"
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
#include "Engine/Texture2D.h"
#include "Engine/GameViewportClient.h"
#include "RenderTimer.h"
#include "UnrealClient.h"
#include "InputKeyEventArgs.h"
#include "PipelineStateCache.h"
#include "HAL/PlatformProcess.h"
#include "ShaderPipelineCache.h"

using namespace rv;

static int32 Mm(double Metres) { return int32(FMath::RoundToInt(Metres * 1000)); }
static Sculpt MakeSculpt(Brush Brush, const FVector2D& At, double Radius, double Seconds, double Level, uint32 Stroke)
{
	return {Brush, Mm(At.X), Mm(At.Y), Mm(Radius), 1000, int32(FMath::Min(Seconds, 0.1) * 1e6), Mm(Level), Stroke};
}
static int32 CountEdges(const ARvWorld* World) { int32 N = 0; for (const EdgePtr& E : World->Now().Net->edges) N += E != nullptr; return N; }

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
	const Vec2 Town = World->Home();
	KeepNews(nullptr, true);
	Focus = WantedFocus = FVector(Town.x, Town.y, 0);
	const TCHAR* Line = FCommandLine::Get();
	bTest = FParse::Value(Line, TEXT("RvTest="), TestName);
	bShots = FParse::Param(Line, TEXT("RvShots"));
	bKeys = FParse::Param(Line, TEXT("RvKeys"));
	bTest |= bShots;
	Building = Shaping = FVector2D(Town.x, Town.y);
	if (bTest || bKeys) FindPlaces(); // In a large world this takes long, and only tests build there.
	bMusic = FParse::Param(Line, TEXT("RvMusicOpen")); // For pictures of the small music player.
	RvShelf().map.seed = uint32(FMath::RandRange(1, 99999));
	FParse::Value(Line, TEXT("RvShot="), Shot);
	bOneShot = Shot > 0;
	int32 Lumen = 1;
	FParse::Value(Line, TEXT("RvLumen="), Lumen);
	RvAskScreen(bTest || bKeys);
	RvShowScreen();
	TryCheaper();
	if (!Lumen) World->SetLumen(false);
	bHelp = !bTest;
	bShowPanels = bKeys;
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

/** Looks for free and quite level land near the first town, for the tests. */
void ARvPlayer::FindPlaces()
{
	const Terrain& Land = World->Land();
	const Vec2 T = World->Home();
	if (!Land.Map())
	{
		Building = FVector2D(-5000, Land.RiverY(-5000) + 500);
		Shaping = FVector2D(-2600, Land.RiverY(-2600) + 700);
		return;
	}
	const FRvMoment& Now = World->Now();
	int32 Found = 0, Pass = 0;
	Building = Shaping = FVector2D(T.x, T.y);
	/* First far from everything. A small world has industries everywhere: then only the land that the lines need (StageLines), and at last hills, because the tests make it flat. */
	for (; Pass < 3 && Found < 2; Pass++) for (double R = 700; R < 9000 && Found < 2; R += 150) for (int32 k = 0; k < 24 && Found < 2; k++)
	{
		const Vec2 P{T.x + R * FMath::Cos(k * UE_DOUBLE_TWO_PI / 24), T.y + R * FMath::Sin(k * UE_DOUBLE_TWO_PI / 24)};
		if (!Now.Map->Inside(P.x, P.y, 900) || (Found == 1 && FVector2D::Distance(Building, FVector2D(P.x, P.y)) < 1200)) continue;
		const FBox2D Room = Pass ? FBox2D(FVector2D(-200, -440), FVector2D(860, 440)) : FBox2D(FVector2D(-400, -500), FVector2D(900, 400));
		const double Edge = Pass ? 0 : 50;
		double Low = 1e9, High = -1e9;
		bool bFree = Now.Net->Near(P.x + Room.Min.X - Edge, P.y + Room.Min.Y - Edge, P.x + Room.Max.X + Edge, P.y + Room.Max.Y + Edge).empty();
		for (const SitePtr& S : *Now.Sites)
		{
			const Vec2 Q = S->Middle() - P;
			bFree &= Pass ? Room.ComputeSquaredDistanceToPoint(FVector2D(Q.x, Q.y)) > 200.0 * 200 : Q.Length() > 900;
		}
		for (double Y = Room.Min.Y; Y <= Room.Max.Y && bFree; Y += 60) for (double X = Room.Min.X; X <= Room.Max.X; X += 60)
		{
			const double H = Land.Height(P.x + X, P.y + Y);
			Low = FMath::Min(Low, H); High = FMath::Max(High, H);
			bFree &= H > 3 && Land.Water(P.x + X, P.y + Y, H) == Terrain::NO_WATER;
		}
		if (!bFree || High - Low > (Pass == 2 ? 90 : Found ? 60 : 35)) continue;
		(Found++ ? Shaping : Building) = FVector2D(P.x, P.y);
	}
	UE_LOG(LogTemp, Display, TEXT("Riverfold: %d places for the tests after %d rounds, %.0f, %.0f and %.0f, %.0f"), Found, Pass, Building.X, Building.Y, Shaping.X, Shaping.Y);
}

void ARvPlayer::PlaceCamera(float Delta)
{
	const double Limit = World->Reach() - 10;
	auto Ground = [&](double X, double Y) { return World->Surface(X, Y); };
	WantedFocus.X = FMath::Clamp(WantedFocus.X, -Limit, Limit);
	WantedFocus.Y = FMath::Clamp(WantedFocus.Y, -Limit, Limit);
	const double D = Delta > 0 ? Delta : 10;
	Focus = FVector(Follow(Focus.X, WantedFocus.X, 12, D), Follow(Focus.Y, WantedFocus.Y, 12, D), 0);
	Distance = FMath::Exp(Follow(FMath::Loge(Distance), FMath::Loge(WantedDistance), 10, D));
	Yaw = Follow(Yaw, WantedYaw, 14, D);
	Pitch = Follow(Pitch, WantedPitch, 14, D);
	FocusHeight = Follow(FocusHeight, Ground(Focus.X, Focus.Y) + Aloft, 6, D);
	FRotator Turn(Pitch, Yaw, 0);
	FVector P = FVector(Focus.X, Focus.Y, FocusHeight + 1.5) - Turn.Vector() * Distance;
	P.Z = FMath::Max(P.Z, Ground(P.X, P.Y) + 2.0);
	DriveCamera(P, Turn);
	/* The ground trembles near an accident: a few centimetres, and only what one sees. */
	const double Shake = World->Shaking * 0.06, Clock = FPlatformTime::Seconds();
	SetActorLocationAndRotation((P + FVector(FMath::Sin(Clock * 71), FMath::Sin(Clock * 83 + 1), FMath::Sin(Clock * 97 + 2)) * Shake) * 100, Turn);
	World->ViewSpeed = Delta > 0 ? (P - Last) / Delta : FVector::ZeroVector;
	if (World->ViewSpeed.Size() > 6000) World->ViewSpeed = FVector::ZeroVector;
	World->ViewPoint = P;
	World->WashWish = FVector2D(Focus); World->WashFar = Distance;
	World->bBuilding = Tool != RvLook;
	World->ViewWay = Camera ? Camera->GetForwardVector() : FVector(1, 0, 0);
	Last = P;
}

void ARvPlayer::Play(float Delta)
{
	auto* PC = Cast<APlayerController>(GetController());
	if (!PC) return;
	if (!RvAgreed())
	{
		/* First the short text: no key does anything, and only its own buttons are there. */
		MoveEyes(PC, Delta);
		if (FVector2D At; PC->GetMousePosition(At.X, At.Y) && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton))
			if (const FRvButton* Under = Buttons.FindByPredicate([&](const FRvButton& B) { return B.Box.IsInside(At); })) { const FRvButton Copy = *Under; Press(Copy); }
		PlaceCamera(Delta);
		return;
	}
	const bool bAway = MoveEyes(PC, Delta);       // The camera travels by itself, or takes a large picture: then keys and buttons do nothing else.
	const bool bTyping = !bAway && TypeUi(PC); // A field takes all the keys, the mouse goes on.
	auto Down = [&](const FKey& K) { return (!bTyping || K.IsMouseButton()) && PC->IsInputKeyDown(K); };
	auto Hit = [&](const FKey& K) { return (!bTyping || K.IsMouseButton()) && PC->WasInputKeyJustPressed(K); };
	if (!bAway) { TakeKeys(PC, bTyping); MoveByKeys(PC, Delta); HoldBench(Delta); }
	TakeEvening();
	SeeMakers();
	if (!GRvSong.IsEmpty()) { SongShown = RvAsIs(GRvSong); SongUntil = FPlatformTime::Seconds() + 8; GRvSong.Empty(); }
	if (const double Clock = FPlatformTime::Seconds(); Clock > World->Evening->NextNote)
	{
		/* Once in a minute, so that a report also shows a game that grew or became slow. */
		World->Evening->NextNote = Clock + 60;
		const rv::Date& Day = World->Now().Date;
		RvNote(FString::Printf(TEXT("%d-%02d-%02d, pace %.1f, %.1f ms a picture, %.1f GB in use%s"), int32(Day.year), int32(Day.month), int32(Day.day), World->Pace(), Delta * 1000, double(FPlatformMemory::GetStats().UsedPhysical) / (1024.0 * 1024 * 1024), GRvTaste.makers ? TEXT(", tools for makers on") : TEXT("")));
	}
	if (!bMenu) WatchWorld();
	if (bPageNew) OpenPage();
	else if (World->Evening->bStopped && !World->Evening->Now.bCovers) { World->Evening->bStopped = false; ShowShelf(rvui::Window::Reports); } // The last time did not end well.
	if (bAway) { PlaceCamera(Delta); return; }
	/* Escape closes what is open. With nothing open and no tool in hand, it brings the main menu. */
	if (Hit(EKeys::Escape) && bMenu && !Panes.Num()) World->Loop().Escape(); // A window over the menu closes first.
	else if (Hit(EKeys::Escape) && bHidden) bHidden = false;
	else if (Hit(EKeys::Escape) && IsDriving()) RideAlong(nullptr);
	else if (Hit(EKeys::Escape) && DropLoad()) {}
	else if (Hit(EKeys::Escape) && (bUiAsked || HasHand() || Bench.bar.window != rvui::Window::None) && EscapeUi()) {}
	else if (Hit(EKeys::Escape)) { if (Panes.Num() && Panes.Last().bShelf) EscapeUi(); else if (Sheet && !bChain) OpenSheet(RvNoSheet); else if (bChain) EndChain(); else if (Tool != RvLook) ChooseTool(RvLook); else if (Panes.Num()) EscapeUi(); else if (bChart) ShowMap(false); else if (!bTest) PoseThen([](rvui::GameLoop& Game) { Game.ToMenu(); }); }

	FVector Start, Sight;
	double X = 0, Y = 0;
	const bool bMouse = !HeldAt && PC->GetMousePosition(X, Y);
	const FVector2D Now(X, Y), Screen(FVector2D(GEngine->GameViewport->Viewport->GetSizeXY()));
	bOverBar = false;
	const bool bStart = World->Evening->Now.bMenu; // Its land is only a picture.
	if (!bHidden && !bStart && UiOver < 0) for (int32 i = 1; i < RvTools; i++) // Not through a window that lies over them.
	{
		if (!bMouse || IsDriving() || !BarButton(i, Screen).IsInside(Now)) continue;
		bOverBar = true;
		if (!Hit(EKeys::LeftMouseButton)) continue;
		if (i == RvUndo) Undo(); else ChooseTool(Tool == i ? RvLook : i);
	}
	const bool bInWindow = bMouse && Window.bIsValid && Window.IsInside(Now);
	bOverBar |= bInWindow;
	/* The map window lies above the names and the other windows. */
	const int32 Turned = int32(Hit(EKeys::MouseScrollUp)) - int32(Hit(EKeys::MouseScrollDown));
	const bool bOnMap = (bMouse && OverConsole(Now, Turned)) || MapMouse(bMouse, Now, Hit(EKeys::LeftMouseButton), Down(EKeys::LeftMouseButton), Turned);
	bOverBar |= bOnMap || bStart;
	/* A bar in a window that is pulled along with the mouse. What costs something waits until it is let go. */
	DoLater();
	if (UiSlid && (bUiSlidLast || UiSlid->Act.commands.empty())) { const FUiAct Copy = *UiSlid; UiSlid.Reset(); rvui::Given Given; Given.number = UiSlideNumber; DoClick(Copy, Given); }
	/* What was drawn last lies on top. */
	if (bMouse && !bOnMap) for (int32 i = Buttons.Num() - 1; i >= 0; i--)
	{
		if (!Buttons[i].Box.IsInside(Now)) continue;
		bOverBar = true;
		if (Hit(EKeys::LeftMouseButton)) { const FRvButton Copy = Buttons[i]; if (!LiftAt(Now, Copy)) Press(Copy); }
		break;
	}
	bHasPoint = !bOverBar && bMouse && PC->DeprojectScreenPositionToWorld(X, Y, Start, Sight) && World->Pick(Start / 100, Sight, Point);
	if (HeldAt)
	{
		bHasPoint = true;
		Point = FVector(*HeldAt, World->Surface(HeldAt->X, HeldAt->Y));
		PC->ProjectWorldLocationToScreen(Point * 100, Mouse);
	}
	HoldLoad(PC, Now, bOnMap || !bMouse, Delta);
	if (bUiAsked && !OnMap() && !bOverBar && bMouse && Hit(EKeys::LeftMouseButton) && !rvui::Field::Types(UiAsked.input)) GiveUi(-1); // A click on the land: never mind the choice that was open.
	/* A short click on the right button ends the line, and then puts the tool away. */
	if (HoldMouse(PC, bMouse, Now) && !bKeys)
	{
		if (DropLoad()) {}
		else if (bUiAsked && OnMap()) GiveUi(-1);
		else if (HasHand()) EscapeUi();
		else if (bChain) EndChain();
		else ChooseTool(RvLook);
	}
	if (bMouse) Mouse = Now;

	const int32 Wheel = bOnMap ? 0 : Turned;
	if (const int32 Under = PaneOf(UiOver); Wheel != 0 && bInWindow && Under >= 0) 
	{
		/* Over the long list the wheel moves the list; elsewhere the whole window, when it is higher than the screen. */
		FPane& Pane = Panes[Under];
		if (Pane.TableEnd > Pane.TableTop && ((Now.Y >= Pane.TableTop && Now.Y <= Pane.TableEnd) || Pane.Most <= 0)) { Pane.Ask.from = FMath::Max(0, Pane.Ask.from - Wheel * 3); SendUi(Under); }
		else Pane.Scroll = FMath::Clamp(Pane.Scroll - Wheel * 60, 0.f, Pane.Most);
	}
	else if (Wheel != 0 && bInWindow) {}
	else if (Wheel != 0 && Bench.hand && (Down(EKeys::LeftControl) || Down(EKeys::RightControl))) { rvui::Wheel(*Bench.hand, Wheel); SeenKey = 0; SyncBench(); } // Turns what is in the hand, or puts it on the other side.
	else if (Wheel != 0)
	{
		if ((Tool == RvDrawRoad || Tool == RvDrawTrack) && Down(EKeys::LeftControl)) Up = FMath::Clamp(Up + Wheel, -15.0, 60.0);
		else if (Tool >= RvRaise && Tool <= RvFlatten && Down(EKeys::LeftControl)) Radius = FMath::Clamp(Radius * (Wheel > 0 ? 1.15 : 1 / 1.15), 8.0, 200.0);
		else ZoomBy(Wheel);
	}
	if (Held(rvui::Deed::Larger)) Radius = FMath::Min(200.0, Radius * (1 + Delta));
	if (Held(rvui::Deed::Smaller)) Radius = FMath::Max(8.0, Radius / (1 + Delta));

	if (HasHand())
	{
		UseHand(Delta, bHasPoint, Point, Hit(EKeys::LeftMouseButton), Down(EKeys::LeftMouseButton), Down(EKeys::LeftControl) || Down(EKeys::RightControl));
	}
	UseTool(Delta, Start / 100, Sight);
	UpdateTips(Delta);
	SeePointed(Delta, bMouse);
	FVector P, F;
	Aloft = 0;
	if (bFollow && World->TrainAt(Chosen, P, F)) { WantedFocus = Focus = FVector(P.X, P.Y, 0); if (RvFleetOf(Chosen) == 3) Aloft = FMath::Max(0.0, P.Z - World->Surface(P.X, P.Y)); }
	else if (bFollow && !World->Now().Trains.empty())
	{
		World->TrainPlace(P, F, World->Now().Trains.size() - 1);
		WantedFocus = Focus = FVector(P.X, P.Y, 0);
	}
	PlaceCamera(Delta);
}

void ARvPlayer::Tell(const FString& Text, bool bGood, bool bConsole)
{
	if (bTest) UE_LOG(LogTemp, Display, TEXT("Riverfold says: %s"), *Text);
	Message = Text;
	bGoodNews = bGood;
	MessageTime = 5;
	MessageFace.reset();
	if (bConsole) ConsoleHears(bGood ? rvui::Voice::Good : rvui::Voice::Warning, Text);
	/* When a rival is in the way, the player sees who. */
	if (bGood || !World || !World->Now().Map || !(Text.Contains(TEXT("compan")) || Text.Contains(TEXT("belongs")))) return;
	const std::optional<rv::Vec2> At = bHasPoint ? std::optional<rv::Vec2>(rv::Vec2{Point.X, Point.Y}) : std::nullopt;
	World->WithWorld([&](const rv::World& W) {
		const uint8 Who = rvui::RefusedBy(W, RvMe(), TCHAR_TO_UTF8(*Text), At);
		if (!Who) return;
		MessageFace = rvui::FaceOf(W, Who);
		if (const auto C = W.Money()->companies.find(Who); C != W.Money()->companies.end()) MessageFrom = FString(UTF8_TO_TCHAR(C->second.name.c_str()));
	});
}

/** What the evening has to say: that a game was saved, or why not. And windows that open by themselves. */
void ARvPlayer::TakeEvening()
{
	URvEvening& Evening = *World->Evening;
	for (const FRvSaid& S : Evening.Said) Tell(RvOwn(S.Text), S.bGood, !S.bChat); // The console hears the chat by itself.
	Evening.Said.Reset();
	std::vector<rvui::Ask> Windows;
	Windows.swap(Evening.Windows);
	for (const rvui::Ask& Ask : Windows) OpenUi(Ask, -2);
	/* Another game, or none any more: what still waited for the host of the old one is not meant for this one. */
	if (WasVisit != Evening.Visit) { WasVisit = Evening.Visit; UiWaits.clear(); UiLater.clear(); HandLater.Reset(); }
	std::vector<URvEvening::FAnswer> Answers;
	Answers.swap(Evening.Answers);
	for (const URvEvening::FAnswer& A : Answers) if (!World->IsGone()) HearHost(A.Number, A.Result);
	/* Another company, such as a new one of a guest: every window must know it. */
	if (WasMe != RvMe()) { WasMe = RvMe(); for (int32 i = 0; i < Panes.Num(); i++) SendUi(i); if (bChart) ShowMap(true); }
}

/** Takes a small picture for the list of saved games first. That needs one frame without windows. */
void ARvPlayer::PoseThen(TFunction<void(rvui::GameLoop&)> Then)
{
	World->Evening->Pose([World = TWeakObjectPtr<ARvWorld>(World.Get()), Then = MoveTemp(Then)] { if (World.IsValid() && !World->IsGone()) Then(World->Loop()); });
}

void ARvPlayer::EndChain() { bRow = bChain = bHasWay = bPulling = bPinned = bHasTurn = bBackwards = false; More.clear(); }

void ARvPlayer::ChooseTool(int32 NewTool)
{
	/* The button with the trains opens the list of all vehicles. Only the test region has a tool that puts trains on a track. */
	if (NewTool == RvTrain && World->Now().Map) { ShowUi(rvui::Window::Fleet, 0, 0, true); return; }
	EndChain();
	Up = 0;
	if (NewTool != RvLook && bHand) DropHand(); // A tool of the game takes the place of one of the windows.
	if (NewTool != RvLook && (Bench.hand || Bench.bar.window != rvui::Window::None)) { while (Bench.Cancel()) {} SyncBench(); }
	Tool = NewTool;
	World->WantPlan(nullptr);
	World->WantSite(nullptr);
	World->WantMark(0);
}

void ARvPlayer::Undo()
{
	EndChain();
	const FRvDone R = World->Do(rv::Undo{});
	if (!R.bSent) Tell(R.ok ? TEXT("Undone") : UTF8_TO_TCHAR(R.message.c_str()), R.ok);
}

Draft ARvPlayer::MakeDraft(const FVector2D& To) const
{
	rv::Draft D;
	D.kind = DrawKind();
	D.ax = Mm(From.X); D.ay = Mm(From.Y); D.bx = Mm(To.X); D.by = Mm(To.Y);
	D.a_up = Mm(FromUp); D.b_up = Mm(Up);
	D.has_dir = bHasWay;
	if (bHasWay) { D.dx = Mm(Way.X); D.dy = Mm(Way.Y); }
	D.straight = bStraight;
	D.steady = bSteady;
	D.bridge = Bridge;
	D.opens = bOpens && D.kind != Kind::Canal;
	if (D.kind == Kind::Track) D.rail = RailSort;
	if (D.kind == Kind::Road) { D.road = RoadSort; D.one_way = bRoadOneWay ? 1 : 0; D.tram = bRoadRails; }
	return D;
}

/** The place below the mouse. A bridge near the line of sight comes before the ground behind it. */
FVector2D ARvPlayer::Aim(const FVector& Start, const FVector& Direction) const
{
	const NetworkPtr Net = World->Now().Net;
	FVector2D Found(Point);
	double Best = 5;
	if (Direction.Z > -0.05) return Found;
	for (uint32_t Id : Net->Near(Point.X - 90, Point.Y - 90, Point.X + 90, Point.Y + 90))
	{
		const Edge& E = *Net->GetEdge(Id);
		for (size_t i = 0; i < E.line.size(); i++)
		{
			if (!E.bridge[i]) continue;
			const FVector P = Start + Direction * ((E.z[i] - Start.Z) / Direction.Z);
			const double Off = FVector2D::Distance(FVector2D(P), FVector2D(E.line[i].x, E.line[i].y));
			if (Off < Best) { Best = Off; Found = FVector2D(P); }
		}
	}
	return Found;
}

/** The draft for a piece that ends at a place. With a pulled handle it arrives in that direction. */
void ARvPlayer::Shape(const FVector2D& End)
{
	Draft = MakeDraft(End);
	More.clear();
	bBackwards = false;
	if (!bHasTurn) return;
	Vec2 Arrive{Turn.X - End.X, Turn.Y - End.Y};
	if (Arrive.Length() < 1) return;
	Arrive = Arrive.Unit();
	const Network& Net = *World->Now().Net;
	const Kind K = Draft.kind;
	const Snap Sa = FindSnap(Net, K, {From.X, From.Y}), Sb = FindSnap(Net, K, {End.X, End.Y});
	if (Sb.type) return; // It joins something there, and that decides.
	const Vec2 A = Sa.type ? Sa.p.XY() : Vec2{From.X, From.Y}, B{End.X, End.Y};
	/* The directions in which the rules let it leave. */
	std::vector<Vec2> Ways;
	if (Sa.type == Snap::AtNode)
	{
		const Node& N = *Net.GetNode(Sa.id);
		if (K == Kind::Track || N.edges.size() == 1) for (uint32_t Id : N.edges) Ways.push_back(Net.GetEdge(Id)->Away(N.id) * -1);
	}
	else if (Sa.type == Snap::OnEdge && K == Kind::Track)
	{
		const Vec2 D = Net.GetEdge(Sa.id)->path.Direction(Sa.s);
		Ways.push_back(D); Ways.push_back(D * -1);
	}
	if (Draft.straight && K == Kind::Road) Ways.clear();
	if (Ways.empty() && Draft.has_dir) { const Vec2 Pull = Vec2{Way.X, Way.Y} - A; if (Pull.Length() > 1) Ways.push_back(Pull.Unit()); }
	Draft.has_end = true;
	Draft.ex = Mm(Turn.X); Draft.ey = Mm(Turn.Y);
	Draft.exact = true;
	if (Ways.empty()) return;
	auto Best = [&](Vec2 To) { size_t At = 0; for (size_t i = 1; i < Ways.size(); i++) if (Ways[i].Dot(To) > Ways[At].Dot(To)) At = i; return At; };
	const size_t Chosen = Best(B - A);
	const Path Both = Path::Join(A, Ways[Chosen], B, Arrive);
	/* One piece where the rules take it. They refuse a piece that turns very far, and then two pieces with a point between them still fit. */
	if (Both.arcs.size() != 2 || !(Both.length > 1) || Both.Turn() <= 4.3) return;
	const Vec2 Middle = Both.arcs[1].start;
	if (Best(Middle - A) != Chosen) return;
	Draft.has_end = false;
	rv::Draft Second = Draft;
	Draft.bx = Mm(Middle.x); Draft.by = Mm(Middle.y);
	Draft.b_up = int32_t(Draft.a_up + (Draft.b_up - Draft.a_up) * (Both.arcs[0].length / Both.length));
	Second.ax = Draft.bx; Second.ay = Draft.by; Second.a_up = Draft.b_up;
	Second.has_dir = false; Second.straight = false; Second.exact = true;
	More.push_back(Second);
}

/** Builds what is drawn, exactly as the preview shows it, and goes on from its end. */
bool ARvPlayer::BuildDraft()
{
	Build All{Draft, More};
	if (Beside && Draft.kind != Kind::Canal)
	{
		/* What the chosen design puts beside the line: paths, tracks, rows of trees and building plots. */
		const rv::Plan* Line = World->Plan();
		if (!Line || !Line->ok) { Tell(TEXT("Wait a moment for the preview"), false); return false; }
		const LayerPlan Extra = LayOut(*World->Now().Net, *Line, OwnDesigns()[Beside - 1]);
		if (!Extra.problem.empty()) { Tell(UTF8_TO_TCHAR(Extra.problem.c_str()), false); return false; }
		All.more.insert(All.more.end(), Extra.more.begin(), Extra.more.end());
		All.rows = Extra.rows; All.walls = Extra.walls; All.plots = Extra.plots;
	}
	if (const rv::Plan* Shown = World->Plan(); OnlyPrice(Shown && Shown->line.size() > 1 ? rvui::TipOf(*Shown, &GRvTaste, nullptr, &World->Now().Purse) : rvui::Preview())) return false;
	const FRvDone R = World->Do(All);
	if (!R.ok) { Tell(UTF8_TO_TCHAR(R.message.c_str()), false); return false; }
	/* The host has not built it yet: go on from the end that the preview shows. */
	const FVector2D Shown = More.empty() ? FVector2D(Draft.bx / 1000.0, Draft.by / 1000.0) : FVector2D(More.back().bx / 1000.0, More.back().by / 1000.0);
	From = bBackwards ? FVector2D(Draft.ax / 1000.0, Draft.ay / 1000.0) : R.bSent ? Shown : FVector2D(R.end.x, R.end.y);
	More.clear();
	bBackwards = false;
	FromUp = Up;
	bHasWay = false;
	MessageTime = 0;
	return true;
}

void ARvPlayer::UseTool(float Delta, const FVector& Start, const FVector& Direction)
{
	auto* PC = Cast<APlayerController>(GetController());
	const bool bDown = PC->IsInputKeyDown(EKeys::LeftMouseButton), bPressed = PC->WasInputKeyJustPressed(EKeys::LeftMouseButton);
	MessageTime -= Delta;
	const double Rest = bDown ? 0 : BrushOwed; // What the brush had not done yet when the button went up. Else a short click does nothing.
	if (!bDown) { bPulling = false; StrokeCost = 0; BrushOwed = 0; }

	if (Tool >= RvRaise && Tool <= RvFlatten)
	{
		if (!bHasPoint || (!bDown && Rest <= 0) || (bPressed && OnlyPrice(Tip)) || Held(rvui::Deed::Price)) return;
		if (bPressed) { Level = World->Land().Height(Point.X, Point.Y); Stroke++; BrushOwed = 0; }
		if (!Stroke) return;
		/* A guest sends the work of the brush ten times in a second, and here it is done thirty times: not in each frame. */
		if (bDown) BrushOwed += Delta;
		if (bDown && (World->Evening->Now.bGuest ? BrushOwed < 0.1 : !World->MayBrush(BrushOwed))) return;
		const double Worked = bDown ? BrushOwed : Rest;
		BrushOwed = 0;
		const Result R = World->Do(MakeSculpt(Brush(Tool - RvRaise), FVector2D(Point), Radius, Worked, Level, Stroke));
		if (R.ok) StrokeCost += R.cost;
		if (!R.ok && !R.message.empty()) Tell(UTF8_TO_TCHAR(R.message.c_str()), false);
		return;
	}
	if (Tool == RvDrawRoad || Tool == RvDrawTrack)
	{
		if (Held(rvui::Deed::Higher)) Up = FMath::Min(60.0, Up + 8 * Delta);
		if (Held(rvui::Deed::Deeper)) Up = FMath::Max(-15.0, Up - 8 * Delta);
		if (!bHasPoint) { if (!bChain) World->WantPlan(nullptr); return; }
		const FVector2D To = Aim(Start, Direction);
		if (!bChain)
		{
			World->WantPlan(nullptr);
			if (!bPressed) return;
			bChain = bPulling = true;
			bHasWay = false;
			From = To;
			FromUp = Up;
			return;
		}
		/* Pulling away from the first point, with the button down, gives the direction to start in. */
		if (bPulling)
		{
			if (FVector2D::Distance(From, To) > FMath::Max(6.0, Distance * 0.02)) { bHasWay = true; Way = To; }
			return;
		}
		/* A click builds a piece. Keeping the button down and pulling away aims the end first, like a handle. */
		if (bPinned)
		{
			if (FVector2D::Distance(Pin, To) > FMath::Max(6.0, Distance * 0.02)) { bHasTurn = true; Turn = To; }
			Shape(Pin);
			World->WantPlan(&Draft, &More);
			if (!bDown) { bPinned = false; BuildDraft(); bHasTurn = false; }
			return;
		}
		bHasTurn = false;
		Shape(To);
		World->WantPlan(&Draft, &More);
		if (bPressed) { bPinned = true; Pin = To; }
		return;
	}
	if (Tool == RvStation || Tool == RvDepot || Tool == RvSignal)
	{
		if (bHasPoint) UseRails(Aim(Start, Direction)); else World->WantSite(nullptr);
		return;
	}
	if (Tool == RvLook && World->Now().Map)
	{
		if (OnMap()) { bPointerDown = bBoxing = false; if (bHasPoint && bPressed) AnswerOnMap(Aim(Start, Direction)); return; } // A window waits for a click on the map.
		if (HasHand()) { bPointerDown = bBoxing = false; return; }                             // A tool of the windows has the mouse.
		UsePointer(bPressed, bDown, PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::RightControl), bHasPoint ? Aim(Start, Direction) : FVector2D(Point));
		return;
	}
	if (Tool == RvTrain || Tool == RvRemove)
	{
		if (!bHasPoint) { World->WantMark(0); Target = {}; return; }
		const FVector2D At = Aim(Start, Direction);
		if (Tool == RvTrain)
		{
			if (!bPressed) return;
			const Result R = World->Do(PlaceTrain{Mm(At.X), Mm(At.Y)});
			Tell(R.ok ? RvWithKey(TEXT("The train is on the track. Follow it"), rvui::Deed::Follow) : UTF8_TO_TCHAR(R.message.c_str()), R.ok);
			return;
		}
		/* What is glass now can't be meant. */
		if (const auto Meant = FindTarget(*World->Now().Net, *World->Now().Houses, {At.X, At.Y}, World->Now().Around.get()); (Meant.house >= 0 || Meant.building) && !CanSee(rvui::Thing::Houses, At))
		{
			if (bPressed) Tell(TEXT("Houses are see-through now, so none is taken away"), false);
			World->WantMark(0); Target = {};
			return;
		}
		TipAt = At;
		if (bPressed && !OnlyPrice(Tip))
		{
			const Result R = World->Do(Remove{Mm(At.X), Mm(At.Y)});
			if (!R.ok) Tell(UTF8_TO_TCHAR(R.message.c_str()), false);
		}
		Target = FindTarget(*World->Now().Net, *World->Now().Houses, {At.X, At.Y}, World->Now().Around.get());
		World->WantMark(Target.edge);
		if (Target.depot || Target.platform) World->WantMark(0);
	}
}

/** What the test of the controls remembers while a saved game is loaded. */
static FString LoadReport;
static int32 LoadEdges = 0, LoadTrains = 0, LoadDay = 0;

/** Tests the controls: presses keys and mouse buttons as a player would, and checks what the game does. */
void ARvPlayer::PressKeys(float Delta)
{
	if (PressPair(Delta)) return;
	if (TestsLines()) { PressLines(Delta); return; }
	if (TestsChecks()) { PressChecks(Delta); return; }
	auto* PC = Cast<APlayerController>(GetController());
	auto Key = [&](const FKey& K, bool bDown) { PC->InputKey(FInputKeyEventArgs::CreateSimulated(K, bDown ? IE_Pressed : IE_Released, bDown ? 1 : 0)); };
	auto Check = [&](bool bOk, const TCHAR* Name) { KeyReport += FString::Printf(TEXT("%s  %s\n"), bOk ? TEXT("ok   ") : TEXT("FAILED"), Name); };
	struct FStep { double Seconds; TFunction<void()> Begin, End; };
	const Terrain& Land = World->Land();
	const FIntPoint Size = GEngine->GameViewport->Viewport->GetSizeXY();
	auto Tap = [&](const FKey& K) { return FStep{0.12, [=] { Key(K, true); }, [=] { Key(K, false); }}; };
	auto Hold = [&](const FKey& K, double Seconds, const TCHAR* Name, TFunction<bool()> Good) { return FStep{Seconds, [=, this] { OldFocus = WantedFocus; OldYaw = WantedYaw; OldDistance = WantedDistance; Key(K, true); }, [=] { Key(K, false); Check(Good(), Name); }}; };
	auto Brushing = [&](const FKey& K, const TCHAR* Name, double Sign) {
		return TArray<FStep>{Tap(K), {0.2, [] {}, [=, this, &Land] { Spot = Point; OldHeight = Land.Height(Spot.X, Spot.Y); Check(bHasPoint && Tool > 0, TEXT("the tool is chosen and the mouse finds the land")); }},
			{1.5, [=] { Key(EKeys::LeftMouseButton, true); }, [=, this, &Land] { Key(EKeys::LeftMouseButton, false); const double Change = Land.Height(Spot.X, Spot.Y) - OldHeight; KeyReport += FString::Printf(TEXT("       height changed %.2f m\n"), Change); Check(Sign == 0 ? FMath::Abs(Change) < 3 : Change * Sign > 1 && Change * Sign < 40, Name); }}};
	};
	TArray<FStep> Steps;
	if (!LoadReport.IsEmpty())
	{
		/* The second part, after loading. */
		KeyReport = LoadReport;
		Check(CountEdges(World) == LoadEdges, TEXT("a loaded game has the same roads and tracks"));
		Check(int32(World->Now().Trains.size()) + World->Now().Fleet.Num() * 100 == LoadTrains, TEXT("a loaded game has the same trains"));
		Check(FMath::Abs(World->Now().Day - LoadDay) < 5, TEXT("a loaded game goes on at the same day"));
		FFileHelper::SaveStringToFile(KeyReport, *(FPaths::ProjectSavedDir() / TEXT("Tests") / TestName + TEXT(".txt")));
		bKeys = false;
		RvQuit(TEXT("the test is done"));
		return;
	}
	Steps.Add({0.5, [=] { PC->SetMouseLocation(Size.X / 2, Size.Y * 2 / 3); }, [] {}});
	Steps.Add(Hold(EKeys::W, 0.6, TEXT("W moves the camera"), [this] { return FVector::Dist2D(WantedFocus, OldFocus) > 100; }));
	Steps.Add(Hold(EKeys::Q, 0.6, TEXT("Q turns the camera"), [this] { return WantedYaw > OldYaw + 20; }));
	Steps.Add(Hold(EKeys::MouseScrollUp, 0.1, TEXT("the wheel zooms in"), [this] { return WantedDistance < OldDistance * 0.9; }));
	Steps.Add(Hold(EKeys::MouseScrollDown, 0.1, TEXT("the wheel zooms out"), [this] { return WantedDistance > OldDistance * 1.1; }));
	Steps.Add({0.5, [this] { WantedFocus = FVector(Shaping.X, Shaping.Y + 200, 0); WantedDistance = 500; }, [] {}});
	Steps.Add({0.7, [] {}, [] {}});
	Steps.Append(Brushing(EKeys::One, TEXT("raising land"), 1));
	Steps.Append(Brushing(EKeys::Two, TEXT("lowering land"), -1));
	Steps.Append(Brushing(EKeys::Three, TEXT("smoothing land"), 0));
	Steps.Append(Brushing(EKeys::Four, TEXT("flattening land"), 0));
	Steps.Add({0.12, [=] { Key(EKeys::Four, true); }, [=, this] { Key(EKeys::Four, false); Check(Tool == 0, TEXT("the same number puts the tool away")); }});
	/* Drawing: a road of two parts, undo, a track, a train on it, and removing. */
	auto Move = [&](double X, double Y) { return FStep{0.25, [=] { PC->SetMouseLocation(Size.X * X, Size.Y * Y); }, [] {}}; };
	auto Click = [&](double X, double Y) { Steps.Add(Move(X, Y)); Steps.Add(Tap(EKeys::LeftMouseButton)); Steps.Add({0.2, [] {}, [] {}}); };
	/* On hills a line is not straight on the screen, so look where its middle is. */
	auto ClickOn = [&](Kind What) {
		Steps.Add({0.25, [=, this] {
			const Edge* Newest = nullptr;
			for (const EdgePtr& E : World->Now().Net->edges) if (E && E->kind == What && (!Newest || E->id > Newest->id)) Newest = E.get();
			FVector2D At;
			if (!Newest) return;
			const size_t i = Newest->line.size() / 2;
			if (PC->ProjectWorldLocationToScreen(FVector(Newest->line[i].x, Newest->line[i].y, Newest->z[i]) * 100, At)) PC->SetMouseLocation(At.X, At.Y);
		}, [] {}});
		Steps.Add(Tap(EKeys::LeftMouseButton));
		Steps.Add({0.2, [] {}, [] {}});
	};
	auto Middle = [this](Kind What) {
		const Edge* Newest = nullptr;
		for (const EdgePtr& E : World->Now().Net->edges) if (E && E->kind == What && (!Newest || E->id > Newest->id)) Newest = E.get();
		return Newest ? FVector2D(Newest->line[Newest->line.size() / 2].x, Newest->line[Newest->line.size() / 2].y) : FVector2D::ZeroVector;
	};
	auto Count = [&](int32 More, const TCHAR* Name) { Steps.Add({0.1, [] {}, [=, this] { const int32 N = CountEdges(World); KeyReport += FString::Printf(TEXT("       %d parts, %s\n"), N, *Message); Check(N == OldCount + More, Name); OldCount = N; }}); };
	Steps.Add({0.5, [this] { WantedFocus = FVector(Building, 0); WantedDistance = 500; WantedYaw = -90; OldCount = CountEdges(World); }, [] {}});
	Steps.Add({0.7, [] {}, [] {}});
	Steps.Add(Tap(EKeys::Five));
	Click(0.4, 0.6);
	Steps.Add(Move(0.5, 0.6));
	Steps.Add({0.4, [] {}, [=, this] { const Plan* P = World->Plan(); Check(P && P->ok && P->length > 20, TEXT("the preview of a road is shown")); }});
	Click(0.5, 0.6);
	Count(1, TEXT("two clicks build a road"));
	Click(0.57, 0.48);
	Count(1, TEXT("the next click goes on in a bend"));
	/* Hold the button on the end and pull: the piece arrives in that direction. */
	Steps.Add(Move(0.66, 0.5));
	Steps.Add({0.15, [=] { Key(EKeys::LeftMouseButton, true); }, [] {}});
	Steps.Add(Move(0.66, 0.4));
	Steps.Add({0.5, [] {}, [=, this] { const Plan* P = World->Plan(); const size_t N = P ? P->line.size() : 0; const FVector2D Aimed = (Turn - Pin).GetSafeNormal(); const bool bUp = N > 2 && (P->line[N - 1].x - P->line[N - 2].x) * Aimed.X + (P->line[N - 1].y - P->line[N - 2].y) * Aimed.Y > 0.95 * (P->line[N - 1].XY() - P->line[N - 2].XY()).Length(); Check(bPinned && bHasTurn && (More.size() == 1 || Draft.has_end) && P && P->ok && bUp, TEXT("pulling with the button down aims the end of the road")); if (P) KeyReport += FString::Printf(TEXT("       %.0f m, tightest bend %.0f m %s\n"), P->length, P->radius, UTF8_TO_TCHAR(P->problem.c_str())); }});
	Steps.Add({0.15, [=] { Key(EKeys::LeftMouseButton, false); }, [] {}});
	Steps.Add({0.2, [] {}, [] {}});
	/* One part, and more when it crosses the road that is there. */
	Steps.Add({0.1, [] {}, [=, this] { const int32 N = CountEdges(World); KeyReport += FString::Printf(TEXT("       %d parts, %s\n"), N, *Message); Check(N >= OldCount + 1, TEXT("letting go builds the aimed piece")); OldCount = N; }});
	Steps.Add(Tap(EKeys::Escape));
	Steps.Add({0.1, [] {}, [=, this] { Check(!bChain && Tool == RvDrawRoad, TEXT("Escape ends the line and keeps the tool")); }});
	/* From the road that is there, over a deep valley: with a chosen kind of bridge. */
	Steps.Add(Tap(EKeys::G));
	Steps.Add(Tap(EKeys::B));
	Steps.Add({0.1, [] {}, [=, this] { Check(bSteady && Bridge == BridgeKind::Timber, TEXT("G chooses an even slope, and B a kind of bridge")); Up = 9; }});
	Click(0.42, 0.42);
	Steps.Add(Move(0.47, 0.42));
	Steps.Add({0.5, [] {}, [=, this] { const Plan* P = World->Plan(); Check(P && P->bridge == BridgeKind::Timber && P->bridge_length > 10, TEXT("the preview shows that bridge")); if (P) KeyReport += FString::Printf(TEXT("       bridge of %.0f m, %.0f m high %s\n"), P->bridge_length, P->bridge_height, UTF8_TO_TCHAR(P->problem.c_str())); }});
	Click(0.47, 0.42);
	Count(1, TEXT("clicks build the bridge"));
	Steps.Add(Tap(EKeys::Escape));
	Steps.Add({0.1, [] {}, [=, this] { bSteady = false; Bridge = BridgeKind::Auto; Up = 0; Undo(); }});
	Steps.Add({0.4, [] {}, [=, this] { OldCount = CountEdges(World); }});
	Steps.Add({0.1, [=] { Key(EKeys::LeftControl, true); }, [] {}});
	Steps.Add(Tap(EKeys::Z));
	Steps.Add({0.1, [=] { Key(EKeys::LeftControl, false); }, [] {}});
	/* With the parts it made where it crossed a road. */
	Steps.Add({0.1, [] {}, [=, this] { const int32 N = CountEdges(World); KeyReport += FString::Printf(TEXT("       %d parts, %s\n"), N, *Message); Check(N <= OldCount - 1, TEXT("Ctrl+Z takes the last piece back")); OldCount = N; }});
	Steps.Add(Tap(EKeys::Six));
	Click(0.3, 0.75);
	Click(0.66, 0.75);
	Count(1, TEXT("two clicks build a track"));
	Steps.Add({0.05, [this] { OldTrains = World->Now().Trains.size(); }, [] {}});
	if (World->Now().Map) Steps.Add({0.2, [=, this] { const FVector2D At = Middle(Kind::Track); const Result R = World->Do(PlaceTrain{Mm(At.X), Mm(At.Y)}); KeyReport += FString::Printf(TEXT("       a train at %.0f %.0f: %s %s\n"), At.X, At.Y, R.ok ? TEXT("done") : TEXT("refused"), UTF8_TO_TCHAR(R.message.c_str())); }, [] {}}); else Steps.Add(Tap(EKeys::Zero));
	if (!World->Now().Map) ClickOn(Kind::Track);
	Steps.Add({0.1, [] {}, [=, this] { if (!World->Now().Map) Check(World->Now().Trains.size() == size_t(OldTrains + 1), TEXT("a click puts a train on the track")); }});
	Steps.Add(Tap(EKeys::Delete));
	if (!World->Now().Map) { ClickOn(Kind::Track); Count(0, TEXT("a track below a train stays")); }
	ClickOn(Kind::Road);
	Count(-1, TEXT("a click removes a road"));
	Steps.Add({0.2, [=] { const FVector2D B = BarButton(RvDrawTrack, FVector2D(Size)).GetCenter(); PC->SetMouseLocation(B.X, B.Y); }, [] {}});
	Steps.Add(Tap(EKeys::LeftMouseButton));
	Steps.Add({0.1, [] {}, [=, this] { Check(Tool == RvDrawTrack, TEXT("a click on the bar chooses a tool")); ChooseTool(RvLook); }});
	Steps.Add({0.6, [=, this] { OldYaw = ARvWorld::IsLumenOn(); Key(EKeys::L, true); }, [=, this] { Key(EKeys::L, false); Check(ARvWorld::IsLumenOn() != (OldYaw != 0), TEXT("L switches Lumen")); }});
	Steps.Add(Tap(EKeys::T));
	Steps.Add({1, [] {}, [=, this] { FVector P, F; World->TrainPlace(P, F, World->Now().Trains.size() - 1); if (!World->Now().Map) Check(bFollow && FVector::Dist2D(P, WantedFocus) < 5, TEXT("T follows the train")); }});
	Steps.Add(Tap(EKeys::H));
	Steps.Add({0.5, [] {}, [=, this] { Check(!bFollow && FVector::Dist2D(WantedFocus, FVector(World->Home().x, World->Home().y, 0)) < 5, TEXT("H goes back to the town")); }});
	if (World->Now().Map)
	{
		/* A whole railway, only with clicks. */
		auto ClickLand = [&](double X, double Y) {
			Steps.Add({0.3, [=, this] { FVector2D At; const double Gx = Building.X + X, Gy = Building.Y + Y; if (PC->ProjectWorldLocationToScreen(FVector(Gx, Gy, World->Land().Height(Gx, Gy)) * 100, At)) PC->SetMouseLocation(At.X, At.Y); }, [] {}});
			Steps.Add(Tap(EKeys::LeftMouseButton));
			Steps.Add({0.25, [] {}, [] {}});
		};
		auto ClickButton = [&](ERvAct Act, int32 Value) {
			Steps.Add({0.2, [=, this] { for (const FRvButton& B : Buttons) if (B.Act == Act && (Value < 0 || B.Value == Value)) { const FVector2D C = B.Box.GetCenter(); PC->SetMouseLocation(C.X, C.Y); return; } Check(false, TEXT("a button is missing")); }, [] {}});
			Steps.Add(Tap(EKeys::LeftMouseButton));
			Steps.Add({0.2, [] {}, [] {}});
		};
		/* A button, a row or a cell in a window of the library Ui, by what it does. */
		auto ClickUi = [&](TFunction<bool(const rvui::Act&)> Good, const TCHAR* Name) {
			Steps.Add({0.2, [=, this] {
				for (int32 i = Buttons.Num() - 1; i >= 0; i--) if (Buttons[i].Act == ERvAct::Ui && Buttons[i].Value >= 0 && Buttons[i].Value < int32(UiActs.size()) && Good(UiActs[Buttons[i].Value].Act)) { const FVector2D C = Buttons[i].Box.GetCenter(); PC->SetMouseLocation(C.X, C.Y); return; }
				Check(false, *(FString(TEXT("a button is missing: ")) + Name));
			}, [] {}});
			Steps.Add(Tap(EKeys::LeftMouseButton));
			Steps.Add({0.3, [] {}, [] {}});
		};
		auto Follows = [](const rvui::Act& Act) { return Act.look && Act.look->follow; };
		auto Runs = [](const rvui::Act& Act) {
			for (const rv::Command& C : Act.commands)
			{
				if (const TrainCommand* T = std::get_if<TrainCommand>(&C.what); T && std::holds_alternative<RunTrain>(*T)) return true;
				if (const PlaneCommand* A = std::get_if<PlaneCommand>(&C.what); A && std::holds_alternative<RunTrain>(*A)) return true;
				if (const TrafficCommand* R = std::get_if<TrafficCommand>(&C.what); R && std::holds_alternative<RunTrain>(*R)) return true;
			}
			return false;
		};
		auto Goes = [](rvui::Window Which) { return [Which](const rvui::Act& Act) { return Act.go && Act.go->window == Which && Act.go->about; }; };
		auto Slabs = [this] { return World->Now().Layout ? int32(World->Now().Layout->slabs.size()) : 0; };
		Steps.Add({0.8, [this] { WantedFocus = FVector(Building.X + 160, Building.Y - 250, 0); WantedDistance = 760; WantedYaw = -90; WantedPitch = -55; }, [] {}});
		Steps.Add({1.2, [this] { MakeFlat(Building + FVector2D(-160, -250), Building + FVector2D(620, -250), World->Land().Height(Building.X + 200, Building.Y - 250)); }, [] {}});
		Steps.Add({2, [] {}, [] {}});
		Steps.Add(Tap(EKeys::Seven));
		Steps.Add({0.1, [this] { StationLong = 130; StationTurn = 0; Tracks = 2; }, [] {}});
		ClickLand(65, -250);
		Steps.Add({0.1, [] {}, [=, this] { KeyReport += TEXT("       ") + Message + TEXT("\n"); Check(Slabs() > 0, TEXT("one click builds a station")); OldCount = Slabs(); }});
		ClickLand(465, -250);
		Steps.Add({0.1, [] {}, [=, this] { KeyReport += TEXT("       ") + Message + TEXT("\n"); Check(Slabs() > OldCount, TEXT("and a second one")); }});
		Steps.Add({0.1, [this] { Tracks = 1; }, [] {}});
		Steps.Add(Tap(EKeys::Six));
		Steps.Add({0.1, [this] { OldCount = CountEdges(World); }, [] {}});
		ClickLand(130, -250);
		ClickLand(400, -250);
		Steps.Add(Tap(EKeys::Escape));
		ClickLand(0, -250);
		ClickLand(-90, -250);
		Steps.Add(Tap(EKeys::Escape));
		Steps.Add({0.1, [] {}, [=, this] { KeyReport += TEXT("       ") + Message + TEXT("\n"); Check(CountEdges(World) >= OldCount + 2, TEXT("tracks join the platforms")); }});
		Steps.Add(Tap(EKeys::Nine));
		ClickLand(260, -255);
		Steps.Add({0.1, [] {}, [=, this] { KeyReport += TEXT("       ") + Message + TEXT("\n"); Check(World->Now().Rails->signals.size() == 1, TEXT("a click builds a signal")); }});
		Steps.Add(Tap(EKeys::Eight));
		ClickLand(-90, -250);
		Steps.Add({0.1, [] {}, [=, this] { KeyReport += TEXT("       ") + Message + TEXT("\n"); Check(World->Now().Rails->depots.size() == 1, TEXT("a click builds a depot")); ChooseTool(RvLook); }});
		ClickLand(-90, -250);
		Steps.Add({0.2, [] {}, [=, this] { Check(Shows(rvui::Window::Shed) && FrontUi()->about, TEXT("a click on the depot opens its window")); }});
		ClickUi(Goes(rvui::Window::Shop), TEXT("Buy"));
		Steps.Add({0.2, [=, this] {
			Check(Shows(rvui::Window::Shop), TEXT("its window opens the shop"));
			/* The shop itself is tested in the library Ui. */
			if (World->Now().Rails->depots.empty()) return;
			const Result R = World->Do(TrainCommand{BuyTrain{World->Now().Rails->depots.begin()->first, StageCars(2), 0}});
			CloseUi();
			if (R.ok) ShowUi(rvui::Window::Orders, R.id, uint8(rvui::Kind::Train));
			Chosen = R.id;
			WantedFocus = FVector(Building.X + 160, Building.Y - 250, 0);
		}, [] {}});
		ClickUi([](const rvui::Act& Act) { return Act.go && Act.go->window == rvui::Window::AddOrders; }, TEXT("Add stops"));
		Steps.Add({0.1, [] {}, [=, this] { Check(World->Now().Fleet.Num() == 1 && HasHand(), TEXT("a train is bought, and the tool for its stops is in the hand")); }});
		ClickLand(65, -250);
		ClickLand(465, -250);
		Steps.Add({0.6, [] {}, [=, this] { const FRvTrainInfo* T = Info(Chosen); Check(T && T->Orders.size() == 2, TEXT("clicks on stations give orders")); CloseUi(); ShowUi(rvui::Window::Vehicle, Chosen, uint8(rvui::Kind::Train)); }});
		Steps.Add({0.2, [] {}, [] {}});
		ClickUi(Runs, TEXT("Start"));
		Steps.Add({9, [] {}, [=, this] { const FRvTrainView* T = World->Train(Chosen); const FRvTrainInfo* I = Info(Chosen); KeyReport += TEXT("       ") + (I ? I->Name + TEXT(": ") + I->Status : FString()) + TEXT("\n"); Check(T && T->State != TrainState::InDepot && T->Travelled > 5, TEXT("the train leaves the depot")); }});
		ClickUi(Follows, TEXT("Follow"));
		Steps.Add({0.8, [] {}, [=, this] { FVector P, F; Check(bFollow && World->TrainAt(Chosen, P, F) && FVector::Dist2D(P, WantedFocus) < 5, TEXT("the camera follows the train")); }});
		Steps.Add({0.1, [] {}, [=, this] { CloseUi(); bFollow = false; }});
		/* Over a track that is there, the station tool lays a platform along it with one click. */
		Steps.Add({0.6, [=, this] { ChooseTool(RvStation); StopSort = 0; StationLong = 100; OldCount = Slabs(); WantedFocus = FVector(Building.X + 160, Building.Y - 250, 0); WantedDistance = 760; }, [] {}});
		ClickLand(330, -251);
		Steps.Add({0.3, [] {}, [=, this] { KeyReport += TEXT("       ") + Message + TEXT("\n"); Check(bAlong && Slabs() > OldCount, TEXT("one click on a track builds a platform beside it")); ChooseTool(RvLook); }});
		/* A track that climbs, drawn in three pieces: a platform of 200 m lies beside all of them and makes its part level. */
		Steps.Add({2.5, [this] {
			const double Base = World->Land().Height(Building.X - 220, Building.Y + 1100);
			for (int32 i = 0; i < 9; i++) MakeFlat(Building + FVector2D(-225 + i * 50, 1100), Building + FVector2D(-175 + i * 50, 1100), Base + i * 0.9);
			WantedFocus = FVector(Building.X, Building.Y + 1100, 0); WantedDistance = 760; WantedYaw = -90; WantedPitch = -55;
		}, [] {}});
		Steps.Add({1.5, [] {}, [] {}});
		Steps.Add(Tap(EKeys::Six));
		ClickLand(-200, 1100);
		ClickLand(-70, 1100);
		ClickLand(70, 1100);
		ClickLand(200, 1100);
		Steps.Add(Tap(EKeys::Escape));
		Steps.Add({0.6, [=, this] { ChooseTool(RvStation); StopSort = 0; StationLong = 200; OldCount = Slabs(); }, [] {}});
		ClickLand(0, 1099);
		Steps.Add({0.4, [] {}, [=, this] {
			KeyReport += TEXT("       ") + Message + TEXT("\n");
			double Low = 1e9, High = -1e9;
			if (World->Now().Net) for (double X = -90; X <= 90; X += 10) if (const rv::Hit H = World->Now().Net->Nearest({Building.X + X, Building.Y + 1100}, 6, Kind::Track); H.edge) { const double Z = World->Now().Net->GetEdge(H.edge)->Z(H.s); Low = FMath::Min(Low, Z); High = FMath::Max(High, Z); }
			KeyReport += FString::Printf(TEXT("       the track beside the platform differs %.2f m in height\n"), High - Low);
			Check(Slabs() > OldCount && High - Low < 0.1, TEXT("one click builds a level platform on a climbing track of three pieces"));
			ChooseTool(RvLook);
		}});
		/* Two fields for helicopters, and a helicopter between them, only with clicks. They exist from 1950: run the test with -RvYear=1950. */
		if (World->Now().Date.year >= 1950)
		{
			auto Fields = [this] { int32 Count = 0; if (World->Now().Layout) for (const auto& [Id, S] : World->Now().Layout->slabs) Count += S.field.size != 0; return Count; };
			Steps.Add({0.8, [this] { bFollow = false; WantedFocus = FVector(Building.X, Building.Y + 650, 0); WantedDistance = 800; WantedYaw = -90; WantedPitch = -60; }, [] {}});
			Steps.Add({1.5, [this] { MakeFlat(Building + FVector2D(-120, 500), Building + FVector2D(120, 500), World->Land().Height(Building.X, Building.Y + 500)); MakeFlat(Building + FVector2D(-120, 800), Building + FVector2D(120, 800), World->Land().Height(Building.X, Building.Y + 800)); }, [] {}});
			Steps.Add({0.3, [=, this] { ChooseTool(RvStation); StopSort = 13; OldCount = Fields(); }, [] {}});
			ClickLand(0, 500);
			Steps.Add({0.3, [] {}, [=, this] { KeyReport += TEXT("       ") + Message + TEXT("\n"); Check(Fields() == OldCount + 1, TEXT("a click builds a field for helicopters with a hangar")); StopSort = 12; }});
			ClickLand(0, 800);
			Steps.Add({0.3, [] {}, [=, this] { KeyReport += TEXT("       ") + Message + TEXT("\n"); Check(Fields() == OldCount + 2, TEXT("a click builds a second field for helicopters")); ChooseTool(RvLook); }});
			Steps.Add({0.6, [=, this] {
				/* The hangar is where the way into its place ends. */
				if (World->Now().Layout) for (const auto& [Id, S] : World->Now().Layout->slabs) if (S.field.hangars) if (const FieldPtr Plan = PlanOf(S); Plan && !Plan->slots.empty() && !Plan->links[Plan->slots[0]].line.empty())
				{
					const Vec2 Q = Plan->links[Plan->slots[0]].line.back();
					FVector2D At;
					if (PC->ProjectWorldLocationToScreen(FVector(Q.x, Q.y, S.z + 8) * 100, At)) PC->SetMouseLocation(At.X, At.Y);
				}
			}, [] {}});
			Steps.Add(Tap(EKeys::LeftMouseButton));
			Steps.Add({0.4, [] {}, [=, this] { Check(Shows(rvui::Window::Shed) && FrontUi()->kind == uint8(rvui::Kind::Plane), TEXT("a click on a hangar opens its window")); }});
			Steps.Add({0.3, [=, this] {
				const uint32 Hangar = FrontUi() ? FrontUi()->about : 0;
				/* The first helicopter that is sold now. */
				uint16_t What = 0;
				for (size_t i = 0; i < PlaneModels().size(); i++) if (PlaneModels()[i].Rises() && OnSale(PlaneModels()[i], World->Now().Date.year, int(RvClimeOf(World->Now().Map.get())))) { What = uint16_t(i); break; }
				const Result R = World->Do(PlaneCommand{BuyPlane{Hangar, What, NOTHING}});
				KeyReport += TEXT("       ") + FString(UTF8_TO_TCHAR(R.message.c_str())) + TEXT("\n");
				Check(R.ok && RvFleetOf(R.id) == 3, TEXT("the hangar sells a helicopter"));
				Chosen = R.id;
				CloseUi();
				ShowUi(rvui::Window::Orders, R.id, uint8(rvui::Kind::Plane));
			}, [] {}});
			ClickUi([](const rvui::Act& Act) { return Act.go && Act.go->window == rvui::Window::AddOrders; }, TEXT("Add stops"));
			ClickLand(0, 800);
			ClickLand(0, 500);
			Steps.Add({0.6, [] {}, [=, this] { const FRvTrainInfo* T = Info(Chosen); KeyReport += TEXT("       ") + Message + TEXT("\n"); Check(T && T->bPlane && T->Orders.size() == 2, TEXT("clicks on two airports give it orders")); CloseUi(); ShowUi(rvui::Window::Vehicle, Chosen, uint8(rvui::Kind::Plane)); }});
			Steps.Add({0.2, [] {}, [] {}});
			ClickUi(Runs, TEXT("Start"));
			Steps.Add({1, [] {}, [=, this] {
				bool bFlew = false;
				for (int32 Round = 0; Round < 150 && !bFlew; Round++)
				{
					World->Hurry(10);
					for (const FRvPlaneView& V : World->Now().Planes) bFlew |= V.Id == Chosen && V.Phase >= uint8(Plane::Phase::Flying) && V.Z > World->Surface(V.P.X, V.P.Y) + 10;
				}
				const FRvTrainInfo* I = Info(Chosen);
				KeyReport += TEXT("       ") + (I ? I->Name + TEXT(": ") + I->Status : FString()) + TEXT("\n");
				Check(bFlew, TEXT("the helicopter comes out of the hangar and flies"));
			}});
			ClickUi(Follows, TEXT("Follow"));
			Steps.Add({1.2, [] {}, [=, this] { FVector P, F; Check(bFollow && World->TrainAt(Chosen, P, F) && FVector::Dist2D(P, WantedFocus) < 5 && (P.Z < World->Surface(P.X, P.Y) + 5 || Aloft > 3), TEXT("the camera follows the helicopter into the air")); }});
			Steps.Add({0.1, [] {}, [=, this] { CloseUi(); bFollow = false; }});
		}
		/* The windows of the company and the world. */
		ClickButton(ERvAct::Show, int32(rvui::Window::Company));
		Steps.Add({0.1, [] {}, [=, this] { Check(Shows(rvui::Window::Company) && Window.bIsValid, TEXT("a button opens the window of the company")); OldCount = int32(World->Now().Loan / 100000); }});
		ClickUi([](const rvui::Act& Act) { for (const rv::Command& C : Act.commands) if (const EconomyCommand* E = std::get_if<EconomyCommand>(&C.what)) if (std::holds_alternative<Borrow>(*E) || std::holds_alternative<Repay>(*E)) return true; return false; }, TEXT("the loan"));
		Steps.Add({0.3, [] {}, [=, this] { KeyReport += TEXT("       ") + Message + TEXT("\n"); Check(int32(World->Now().Loan / 100000) != OldCount, TEXT("a button changes the loan")); }});
		ClickButton(ERvAct::Show, int32(rvui::Window::Company));
		Steps.Add({0.1, [] {}, [=, this] { Check(!bUi, TEXT("the same button closes it")); }});
		/* The list of vehicles, which the library Ui describes. */
		Steps.Add(Tap(EKeys::F10));
		Steps.Add({0.3, [] {}, [=, this] { bool bFresh = false; const auto Made = World->UiSheet(bFresh); Check(bUi && Made && !Made->parts.empty() && !Made->title.empty(), TEXT("F10 opens the list of vehicles")); OldCount = FrontUi() ? FrontUi()->sort : -1; }});
		Steps.Add({0.2, [=, this] { for (int32 i = Buttons.Num() - 1; i >= 0; i--) if (Buttons[i].Act == ERvAct::Ui && Buttons[i].Value >= 0 && Buttons[i].Value < int32(UiActs.size()) && UiActs[Buttons[i].Value].Act.go && FrontUi() && UiActs[Buttons[i].Value].Act.go->sort != FrontUi()->sort) { const FVector2D C = Buttons[i].Box.GetCenter(); PC->SetMouseLocation(C.X, C.Y); return; } Check(false, TEXT("the list has a column to sort by")); }, [] {}});
		Steps.Add(Tap(EKeys::LeftMouseButton));
		Steps.Add({0.3, [] {}, [=, this] { Check(bUi && FrontUi() && FrontUi()->sort != OldCount, TEXT("a click on the title of a column sorts the list")); }});
		Steps.Add(Tap(EKeys::F10));
		Steps.Add({0.2, [] {}, [=, this] { Check(!bUi, TEXT("F10 closes the list again")); }});
		/* Two windows at once, and the order window of the library with its tool "Add stops". */
		Steps.Add({1.5, [this] {
			WantedFocus = FVector(Building.X + 265, Building.Y - 250, 0); WantedDistance = 900; WantedYaw = -90; WantedPitch = -55;
			rvui::Ask Fleet; Fleet.window = rvui::Window::Fleet; OpenUi(Fleet);
			rvui::Ask Orders; Orders.window = rvui::Window::Orders; Orders.kind = uint8(rvui::Kind::Train); Orders.about = World->Now().Fleet.Num() ? World->Now().Fleet[0].Id : 0;
			OpenUi(Orders, -2);
		}, [=, this] { bool bFresh = false; const auto Made = Panes.Num() == 2 ? World->UiSheet(bFresh, Panes[1].Slot) : nullptr; Check(Made && !Made->gone && !Made->parts.empty(), TEXT("two windows are open at once, and one is the order window")); const FRvTrainInfo* T = World->Now().Fleet.Num() ? Info(World->Now().Fleet[0].Id) : nullptr; OldCount = T ? int32(T->Orders.size()) : -1; }});
		Steps.Add({0.3, [=, this] { for (int32 i = Buttons.Num() - 1; i >= 0; i--) if (Buttons[i].Act == ERvAct::Ui && Buttons[i].Value >= 0 && Buttons[i].Value < int32(UiActs.size()) && UiActs[Buttons[i].Value].Act.go && UiActs[Buttons[i].Value].Act.go->window == rvui::Window::AddOrders) { const FVector2D C = Buttons[i].Box.GetCenter(); PC->SetMouseLocation(C.X, C.Y); return; } Check(false, TEXT("the order window has a button to add stops")); }, [] {}});
		Steps.Add(Tap(EKeys::LeftMouseButton));
		Steps.Add({0.4, [] {}, [=, this] { Check(HasHand() && Panes.Num() == 3, TEXT("Add stops puts a tool in the hand, with its own window")); }});
		/* The windows are larger on a larger screen, so nobody knows here where they end: move the camera until the station lies beside all of them. */
		Steps.Add({0.2, [this] { double X = 10; for (FPane& Each : Panes) if (!Each.bTool) { Each.At = FVector2D(X, 400); X += (Each.Box.bIsValid ? Each.Box.GetSize().X : 560) + 10; } }, [] {}});
		for (int32 i = 0; i < 4; i++) Steps.Add({0.6, [this] { BringFree(Building + FVector2D(65, -250)); }, [] {}});
		Steps.Add({0.1, [] {}, [=, this] { FVector2D At; Check(PC->ProjectWorldLocationToScreen(FVector(Building.X + 65, Building.Y - 250, World->Surface(Building.X + 65, Building.Y - 250)) * 100, At) && ButtonAt(At) < 0, TEXT("the station lies beside the windows")); }});
		ClickLand(65, -250);
		Steps.Add({0.5, [this] { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Tests") / TestName + TEXT("-orders.png"), true, false); }, [=, this] { KeyReport += TEXT("       ") + Message + TEXT("\n"); const FRvTrainInfo* T = World->Now().Fleet.Num() ? Info(World->Now().Fleet[0].Id) : nullptr; Check(T && int32(T->Orders.size()) == OldCount + 1, TEXT("a click on a station with that tool adds a stop to the orders")); }});
		Steps.Add(Tap(EKeys::Escape));
		Steps.Add({0.3, [] {}, [=, this] { Check(!HasHand(), TEXT("Escape puts the tool away")); CloseUi(); }});
		/* The build bars: a road, two bus stops and a depot, with buttons only. */
		auto ClickBar = [&](rvui::Window Wanted, int32 Tab, const TCHAR* Name) {
			Steps.Add({0.4, [=, this] { for (int32 i = 0; i < Buttons.Num(); i++) if (Buttons[i].Act == ERvAct::Ui && Buttons[i].Value >= 0 && Buttons[i].Value < int32(UiActs.size())) if (const auto& Go = UiActs[Buttons[i].Value].Act.go; Go && Go->window == Wanted && (Tab < 0 || int32(Go->tab) == Tab)) { const FVector2D C = Buttons[i].Box.GetCenter(); PC->SetMouseLocation(C.X, C.Y); return; } Check(false, Name); }, [] {}});
			Steps.Add(Tap(EKeys::LeftMouseButton));
			Steps.Add({0.3, [] {}, [] {}});
		};
		auto Shot = [&](const TCHAR* Name) { Steps.Add({0.6, [=, this] { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Tests") / TestName + Name, true, false); }, [] {}}); };
		auto Point = [&](double X, double Y) { Steps.Add({0.5, [=, this] { FVector2D At; const double Gx = Building.X + X, Gy = Building.Y + Y; if (PC->ProjectWorldLocationToScreen(FVector(Gx, Gy, World->Land().Height(Gx, Gy)) * 100, At)) PC->SetMouseLocation(At.X, At.Y); }, [] {}}); };
		Steps.Add({1.5, [this] { WantedFocus = FVector(Building.X + 480, Building.Y - 420, 0); WantedDistance = 700; WantedYaw = -90; WantedPitch = -55; MakeFlat(Building + FVector2D(20, -420), Building + FVector2D(510, -420), World->Land().Height(Building.X + 265, Building.Y - 420)); }, [] {}});
		ClickButton(ERvAct::Bar, 1);
		Steps.Add({0.4, [] {}, [=, this] { Check(Bench.bar.window == rvui::Window::RoadBar && Panes.ContainsByPredicate([](const FPane& Each) { return Each.bBar; }), TEXT("a button at the bottom opens the bar for roads")); OldCount = CountEdges(World); }});
		ClickBar(rvui::Window::Draw, -1, TEXT("the bar for roads has a button for a road"));
		Steps.Add({0.2, [] {}, [=, this] { Check(Bench.hand.has_value(), TEXT("the button for a road puts the tool in the hand")); }});
		ClickLand(65, -420);
		Point(465, -420);
		Shot(TEXT("-bar-road.png"));
		ClickLand(465, -420);
		Steps.Add(Tap(EKeys::Escape));
		Steps.Add({0.5, [] {}, [=, this] { KeyReport += TEXT("       ") + Message + TEXT("\n"); Check(CountEdges(World) > OldCount && Bench.hand.has_value(), TEXT("two clicks build a road, and Escape ends the line but keeps the tool")); OldCount = BenchDone; }});
		ClickBar(rvui::Window::PlaceStop, 0, TEXT("the bar for roads has a button for a bus stop"));
		Point(140, -420);
		Shot(TEXT("-bar-stop.png"));
		ClickLand(140, -420);
		ClickLand(400, -420);
		Steps.Add({0.5, [] {}, [=, this] { KeyReport += TEXT("       ") + Message + TEXT("\n"); Check(BenchDone == OldCount + 2, TEXT("two clicks on the road build two bus stops")); OldCount = BenchDone; }});
		ClickBar(rvui::Window::PlaceDepot, 1, TEXT("the bar for roads has a button for a depot"));
		Point(265, -395);
		Shot(TEXT("-bar-depot.png"));
		/* Ctrl + the wheel turns what is in the hand, and does not move the camera. */
		{
			TSharedRef<rvui::Ask> Before = MakeShared<rvui::Ask>();
			Steps.Add({0.2, [=, this] { if (Bench.hand) *Before = Bench.hand->ask; OldDistance = WantedDistance; Key(EKeys::LeftControl, true); }, [] {}});
			Steps.Add(Tap(EKeys::MouseScrollUp));
			Steps.Add({0.5, [] {}, [=, this] { Check(Bench.hand && Bench.hand->ask.filter != Before->filter && WantedDistance == OldDistance, TEXT("Ctrl + scroll turns the depot in the hand, and the camera stays")); }});
			Shot(TEXT("-bar-turned.png"));
			Steps.Add(Tap(EKeys::MouseScrollDown));
			Steps.Add({0.3, [] {}, [=, this] { Key(EKeys::LeftControl, false); }}); // The side is the player's choice now, and no longer follows the mouse.
		}
		ClickLand(265, -395);
		Steps.Add({0.5, [] {}, [=, this] { KeyReport += TEXT("       ") + Message + TEXT("\n"); Check(BenchDone == OldCount + 1, TEXT("a click beside the road builds a depot for buses")); }});
		Steps.Add(Tap(EKeys::Escape));
		Steps.Add({0.3, [] {}, [=, this] { Check(!Bench.hand && Bench.bar.window == rvui::Window::RoadBar, TEXT("Escape puts the tool away and keeps the bar")); }});
		Steps.Add(Tap(EKeys::Escape));
		Steps.Add({0.3, [] {}, [=, this] { Check(Bench.bar.window == rvui::Window::None && !Panes.Num(), TEXT("Escape again closes the bar")); CloseUi(); }});
		/* The rest of the bus line: a click on the depot, a bus, its stops, and off it goes. */
		ClickLand(265, -395);
		Steps.Add({0.4, [] {}, [=, this] { Check(Shows(rvui::Window::Shed) && FrontUi()->kind == uint8(rvui::Kind::Road), TEXT("a click on the depot without a tool opens it")); }});
		Shot(TEXT("-bar-buy.png"));
		Steps.Add({0.3, [=, this] {
			const uint32 Yard = FrontUi() ? FrontUi()->about : 0;
			uint16_t What = 0;
			for (size_t i = 0; i < RoadModels().size(); i++) if (!RoadModels()[i].tram && RoadModels()[i].load == Cargo::People && OnSale(RoadModels()[i], World->Now().Date.year, int(RvClimeOf(World->Now().Map.get())))) { What = uint16_t(i); break; }
			const Result R = World->Do(TrafficCommand{BuyRoad{Yard, What, NOTHING}});
			KeyReport += TEXT("       ") + FString(UTF8_TO_TCHAR(R.message.c_str())) + TEXT("\n");
			Check(R.ok && RvFleetOf(R.id) == 1, TEXT("the depot sells a bus"));
			Chosen = R.id;
			CloseUi();
			ShowUi(rvui::Window::Orders, R.id, uint8(rvui::Kind::Road));
		}, [] {}});
		ClickUi([](const rvui::Act& Act) { return Act.go && Act.go->window == rvui::Window::AddOrders; }, TEXT("Add stops"));
		ClickLand(140, -420);
		ClickLand(400, -420);
		Steps.Add({0.6, [] {}, [=, this] { const FRvTrainInfo* T = Info(Chosen); Check(T && T->bRoad && T->Orders.size() == 2, TEXT("clicks on the two bus stops give the bus its orders")); CloseUi(); ShowUi(rvui::Window::Vehicle, Chosen, uint8(rvui::Kind::Road)); }});
		Steps.Add({0.2, [] {}, [] {}});
		ClickUi(Runs, TEXT("Start"));
		Steps.Add({14, [] {}, [=, this] { const FRvTrainInfo* T = Info(Chosen); KeyReport += TEXT("       ") + (T ? T->Name + TEXT(": ") + T->Status : FString()) + TEXT("\n"); Check(T && !T->bInDepot && !T->bStopped, TEXT("the bus leaves the depot for its first stop")); }});
		Shot(TEXT("-bar-bus.png"));
		Steps.Add({0.1, [] {}, [=, this] { CloseUi(); }});
		/* The small music player in the corner. */
		ClickButton(ERvAct::Music, 7);
		Steps.Add({0.2, [] {}, [=, this] { Check(bMusic, TEXT("the button in the corner opens the music player")); OldCount = GRvTaste.music_loud; }});
		ClickButton(ERvAct::Music, 4);
		Steps.Add({0.2, [] {}, [=, this] { Check(GRvTaste.mute, TEXT("the player can mute the music")); }});
		ClickButton(ERvAct::Music, 4);
		ClickButton(ERvAct::Music, 2);
		Steps.Add({0.2, [] {}, [=, this] { Check(!GRvTaste.mute && RvJukebox().Paused(), TEXT("the player can pause the music")); }});
		ClickButton(ERvAct::Music, 2);
		ClickButton(ERvAct::Music, 7);
		Steps.Add({0.2, [] {}, [=, this] { Check(!bMusic && !RvJukebox().Paused(), TEXT("the music player closes and the music goes on")); }});
		/* The map window: its button, another view, the wheel, a click on a vehicle, and the key. */
		ClickButton(ERvAct::Sheet, 1001);
		Steps.Add({2, [] {}, [=, this] { Check(MapReady(), TEXT("the button on the bar opens the map")); OldCount = MapTab(); }});
		auto ToMap = [&](int32 What, const TCHAR* Name) { Steps.Add({0.2, [=, this] { FVector2D At; if (MapFind(What, At)) PC->SetMouseLocation(At.X, At.Y); else Check(false, Name); }, [] {}}); };
		ToMap(0, TEXT("the map has a button for another view"));
		Steps.Add(Tap(EKeys::LeftMouseButton));
		Steps.Add({0.3, [] {}, [=, this] { Check(MapTab() != OldCount, TEXT("a click chooses another view of the map")); }});
		ToMap(2, TEXT("the map shows land"));
		Steps.Add({0.1, [=, this] { OldDistance = WantedDistance; OldFocus = WantedFocus; Key(EKeys::MouseScrollUp, true); }, [=, this] { Key(EKeys::MouseScrollUp, false); Check(WantedDistance == OldDistance, TEXT("the wheel over the map does not move the camera")); }});
		Steps.Add(Tap(EKeys::LeftMouseButton));
		Steps.Add({0.4, [] {}, [=, this] { Check(FVector::Dist2D(WantedFocus, OldFocus) > 1, TEXT("a click on the map moves the camera there")); }});
		ToMap(3, TEXT("the map has a button for the whole region"));
		Steps.Add(Tap(EKeys::LeftMouseButton));
		Steps.Add({0.3, [] {}, [] {}});
		ToMap(1, TEXT("the map shows a vehicle"));
		Steps.Add(Tap(EKeys::LeftMouseButton));
		Steps.Add({0.4, [] {}, [=, this] { Check(bUi && FrontUi() && FrontUi()->window != rvui::Window::Fleet && bChart, TEXT("a click on a vehicle in the map opens its window")); CloseUi(); }});
		Steps.Add(Tap(EKeys::M));
		Steps.Add({0.2, [] {}, [=, this] { Check(!bChart, TEXT("M closes the map")); }});
		/* The camera: its button and window, a small view, a journey that a key ends, and a picture. */
		ClickButton(ERvAct::Sheet, RvCamera);
		Steps.Add({0.3, [] {}, [=, this] { Check(EyesReady(0), TEXT("the button on the bar opens the window of the camera")); }});
		ClickButton(ERvAct::Sheet, RvCameraView);
		Steps.Add({2, [] {}, [=, this] { Check(EyesReady(1), TEXT("a small view shows the land")); FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Tests") / TestName + TEXT("-view.png"), true, false); }});
		Steps.Add({0.3, [] {}, [this] { CloseUi(); }});
		Steps.Add({1, [this] { OldFocus = WantedFocus; Travel(true); }, [=, this] { Check(EyesReady(2), TEXT("the camera travels by itself")); }});
		Steps.Add(Tap(EKeys::SpaceBar));
		Steps.Add({0.3, [] {}, [=, this] { Check(!EyesReady(2) && FVector::Dist2D(OldFocus, WantedFocus) < 1, TEXT("a key ends that, and the camera of the player is where it was")); }});
		Steps.Add(Tap(EKeys::F12));
		Steps.Add({0.4, [] {}, [=, this] { Check(FrontUi() && FrontUi()->window == rvui::Window::Photo, TEXT("F12 opens the window for pictures")); }});
		Steps.Add({6, [this] { rvui::Shoot What; What.times = 2; TakePicture(What); }, [=, this] { Check(EyesReady(3), TEXT("a picture twice as large as the screen is written")); CloseUi(); }});
		/* Another key for the map, and the window with all keys. */
		Steps.Add({0.1, [] { rvui::Assign(GRvTaste, rvui::Deed::Map, 0, rvui::ChordFrom("Ctrl+K")); }, [] {}});
		Steps.Add(Tap(EKeys::M));
		Steps.Add({0.2, [] {}, [=, this] { Check(!bChart && RvKeyText(rvui::Deed::Map) == TEXT("Ctrl + K"), TEXT("with another key for the map, M does nothing")); }});
		Steps.Add({0.1, [=] { Key(EKeys::LeftControl, true); }, [] {}});
		Steps.Add(Tap(EKeys::K));
		Steps.Add({0.2, [=] { Key(EKeys::LeftControl, false); }, [=, this] { Check(bChart, TEXT("the new key opens the map")); ShowMap(false); GRvTaste.keys.clear(); }});
		Steps.Add(Tap(EKeys::F1));
		Steps.Add({0.3, [] {}, [=, this] { Check(FrontUi() && FrontUi()->window == rvui::Window::Help, TEXT("F1 opens the help")); }});
		Steps.Add(Tap(EKeys::BackSpace));
		Steps.Add({0.2, [] {}, [=, this] { Check(!bUi, TEXT("Backspace closes all windows")); }});
		/* The middle button pulls the land along, and Tab looks straight down. */
		Steps.Add({0.2, [=, this] { int32 Wide = 0, High = 0; PC->GetViewportSize(Wide, High); PC->SetMouseLocation(Wide / 2, High * 6 / 10); OldFocus = WantedFocus; OldYaw = WantedYaw; }, [] {}});
		Steps.Add({0.2, [=] { Key(EKeys::MiddleMouseButton, true); }, [] {}});
		Steps.Add({0.3, [=] { int32 Wide = 0, High = 0; PC->GetViewportSize(Wide, High); PC->SetMouseLocation(Wide / 2 + 120, High * 6 / 10); }, [=, this] { Key(EKeys::MiddleMouseButton, false); Check(FVector::Dist2D(WantedFocus, OldFocus) > 5 && WantedYaw == OldYaw, TEXT("the middle button pulls the land along")); OldHeight = WantedPitch; }});
		Steps.Add(Tap(EKeys::Tab));
		Steps.Add({0.2, [] {}, [=, this] { Check(WantedPitch < -88, TEXT("Tab looks straight down")); }});
		Steps.Add(Tap(EKeys::Tab));
		Steps.Add({0.2, [] {}, [=, this] { Check(FMath::Abs(WantedPitch - OldHeight) < 0.1, TEXT("Tab looks as before again")); }});
		Steps.Add(Tap(EKeys::F3));
		Steps.Add({0.2, [] {}, [=, this] { Check(Shows(rvui::Window::Towns), TEXT("F3 opens the list of towns")); }});
		ClickUi(Goes(rvui::Window::Town), TEXT("a town"));
		Steps.Add({0.1, [] {}, [=, this] { Check(Shows(rvui::Window::Town), TEXT("a click on a town opens its window")); OldFocus = WantedFocus; }});
		ClickUi([](const rvui::Act& Act) { return Act.look.has_value(); }, TEXT("show the town"));
		Steps.Add({0.1, [] {}, [=, this] {
			const auto B = World->Now().Books;
			const FPane* Pane = Panes.FindByPredicate([](const FPane& P) { return P.Ask.window == rvui::Window::Town; });
			const FRvTownInfo* T = B && Pane ? B->Towns.FindByPredicate([&](const FRvTownInfo& I) { return I.Id == Pane->Ask.about; }) : nullptr;
			Check(T && FVector2D::Distance(FVector2D(WantedFocus), T->Place) < 1, TEXT("a button moves the camera to the town"));
			CloseUi();
		}});
		ClickButton(ERvAct::Show, int32(rvui::Window::Industries));
		Steps.Add({0.1, [] {}, [=, this] { Check(Shows(rvui::Window::Industries), TEXT("a button opens the list of industries")); }});
		Steps.Add({0.3, [=, this] { OldCount = FrontUi() ? FrontUi()->from : 0; PC->SetMouseLocation(Window.GetCenter().X, Window.GetCenter().Y); }, [] {}});
		Steps.Add(Tap(EKeys::MouseScrollDown));
		Steps.Add({0.2, [] {}, [=, this] { const auto& Sites = World->Now().Sites; Check((FrontUi() && FrontUi()->from > OldCount) || !Sites || Sites->size() <= 40, TEXT("the wheel moves a long list")); }});
		ClickUi(Goes(rvui::Window::Industry), TEXT("an industry"));
		Steps.Add({0.1, [] {}, [=, this] { Check(Shows(rvui::Window::Industry), TEXT("a click on an industry opens its window")); CloseUi(); }});
		ClickButton(ERvAct::Show, int32(rvui::Window::Stations));
		ClickUi(Goes(rvui::Window::Station), TEXT("a station"));
		Steps.Add({0.2, [] {}, [=, this] { Check(Shows(rvui::Window::Station) && Window.bIsValid, TEXT("the list of stations opens a station")); CloseUi(); }});
		ClickButton(ERvAct::Show, int32(rvui::Window::News));
		Steps.Add({0.1, [] {}, [=, this] { Check(Shows(rvui::Window::News), TEXT("a button opens the news")); }});
		Steps.Add(Tap(EKeys::Escape));
		Steps.Add({0.2, [] {}, [=, this] { Check(!bUi && !Window.bIsValid, TEXT("Esc closes the window")); }});
		/* The history book and the achievements. A test earns no medals. */
		ClickButton(ERvAct::Show, int32(rvui::Window::History));
		Steps.Add({0.3, [] {}, [=, this] { Check(Shows(rvui::Window::History) && FrontUi() && FrontUi()->tab == 0, TEXT("a button opens the history book")); }});
		ClickUi([](const rvui::Act& Act) { return Act.go && Act.go->window == rvui::Window::History && Act.go->tab == 1; }, TEXT("the next page of the book"));
		Steps.Add({0.3, [] {}, [=, this] { Check(FrontUi() && FrontUi()->window == rvui::Window::History && FrontUi()->tab == 1, TEXT("an arrow turns the page")); }});
		ClickUi([](const rvui::Act& Act) { return Act.go && Act.go->window == rvui::Window::Medals; }, TEXT("the achievements, below the book"));
		Steps.Add({0.3, [] {}, [=, this] { Check(Shows(rvui::Window::Medals), TEXT("a button of the book opens the achievements")); CloseUi(); }});
		ClickButton(ERvAct::Show, int32(rvui::Window::Medals));
		Steps.Add({0.3, [] {}, [=, this] { Check(Shows(rvui::Window::Medals), TEXT("and so does the medal at the top")); CloseUi(); }});
		/* What is here: a button, and then a click on the land. */
		Steps.Add({1.2, [this] { WantedFocus = FVector(Building.X, Building.Y + 300, 0); WantedDistance = 500; WantedYaw = -90; WantedPitch = -55; }, [] {}}); // The place of the click must be in view, and free of windows.
		ClickButton(ERvAct::Show, int32(rvui::Window::Here));
		Steps.Add({0.1, [] {}, [=, this] { Check(OnMap(), TEXT("a button asks for a place")); }});
		ClickLand(0, 300);
		Steps.Add({0.2, [] {}, [=, this] { KeyReport += FString::Printf(TEXT("       %d windows, on the map %d, %s\n"), Panes.Num(), int32(OnMap()), *Message); Check(Shows(rvui::Window::Here), TEXT("a click tells what is there")); CloseUi(); }});
		/* Names on the map. */
		Steps.Add({1.5, [this] { const Vec2 H = World->Home(); Focus = WantedFocus = FVector(H.x, H.y, 0); Distance = WantedDistance = 1800; WantedPitch = -50; }, [] {}});
		ClickButton(ERvAct::Town, -1);
		Steps.Add({0.1, [] {}, [=, this] { Check(Shows(rvui::Window::Town), TEXT("a click on the name of a town opens its window")); CloseUi(); }});
		/* The language and the add-ons, through the example in the folder AddOns. */
		Steps.Add({0.2, [this] { PressSheet({FBox2D(), ERvAct::Menu, 10}); }, [=, this] { Check(Shows(rvui::Window::Languages), TEXT("a button opens the languages")); }});
		Steps.Add({0.2, [this] { rvui::Ask Next = Panes.Last().Ask; Next.about = 1; OpenUi(Next, Panes.Num() - 1); }, [=, this] { Check(RvTongue() == 1 && RvSay(TEXT("Covered bridge")).Contains(TEXT("brug")) && RvSay(RvSay(TEXT("Covered bridge"))) == RvSay(TEXT("Covered bridge")), TEXT("a click chooses Dutch")); }});
		Steps.Add({0.2, [this] { rvui::Ask Next = Panes.Last().Ask; Next.about = 0; OpenUi(Next, Panes.Num() - 1); }, [=, this] { Check(RvTongue() == 0 && RvSay(TEXT("Covered bridge")) == TEXT("Covered bridge"), TEXT("and English again")); CloseUi(); }});
		Steps.Add({0.2, [this] { PressSheet({FBox2D(), ERvAct::Menu, 11}); }, [=, this] { Check(Shows(rvui::Window::AddOns) && RvAddOnCount() == 0, TEXT("a button opens the add-ons")); }});
		Steps.Add({0.2, [this] { rvui::Ask Next = Panes.Last().Ask; Next.picked = {0}; OpenUi(Next, Panes.Num() - 1); }, [=, this] { Check(RvAddOnCount() == 1, TEXT("one add-on is chosen for the next game")); }});
		Steps.Add({0.2, [this] { rvui::Ask Next = Panes.Last().Ask; Next.picked.clear(); OpenUi(Next, Panes.Num() - 1); }, [=, this] { Check(RvAddOnCount() == 0, TEXT("and taken away again")); CloseUi(); }});
		Steps.Add({0.2, [this] { PressSheet({FBox2D(), ERvAct::Menu, 16}); }, [=, this] { Check(Shows(rvui::Window::Scores), TEXT("a button opens the high scores")); CloseUi(); }});
		Steps.Add({0.2, [this] { PressSheet({FBox2D(), ERvAct::Menu, 20}); }, [=, this] { Check(Shows(rvui::Window::Finds), TEXT("a button opens what is on the web")); CloseUi(); }});
		/* A new game: the small map comes by itself, and another land has another one. */
		Steps.Add({6, [this] { PressSheet({FBox2D(), ERvAct::Menu, 1}); }, [=, this] { Check(Shows(rvui::Window::NewGame) && RvShelf().sketch && RvShelf().sketch->key == rvui::KeyOf(RvShelf().map), TEXT("the window for a new game shows its land")); }});
		Steps.Add({6, [this] { rvui::Act Act; Act.map = RvShelf().map; Act.map->seed++; DoUi(Act, Panes.Last().Slot); }, [=, this] { Check(RvShelf().sketch && RvShelf().sketch->key == rvui::KeyOf(RvShelf().map), TEXT("and another world has another land")); Check(RvShelf().lands != nullptr, TEXT("with a picture of each ready-made land")); CloseUi(); }});
		Steps.Add(Tap(EKeys::N));
		Steps.Add({0.3, [] {}, [=, this] { Check(!bNames, TEXT("N hides the names")); bNames = true; OpenSheet(RvNoSheet); }});
		Steps.Add({0.5, [this] { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Tests") / TestName + TEXT(".png"), true, false); }, [] {}});
		Steps.Add(Tap(EKeys::F5));
		Steps.Add({2, [] {}, [=, this] { Check(Message == TEXT("The game is saved."), TEXT("F5 saves the game")); KeyReport += TEXT("       ") + Message + TEXT("\n"); LoadReport = KeyReport; LoadEdges = CountEdges(World); LoadTrains = World->Now().Trains.size() + World->Now().Fleet.Num() * 100; LoadDay = World->Now().Day; }});
		Steps.Add({5, [=] { Key(EKeys::F9, true); }, [=, this] { Key(EKeys::F9, false); Check(false, TEXT("F9 loads the game")); }});
	}

	if (KeyTime == 0 && Steps[KeyStep].Begin) Steps[KeyStep].Begin();
	KeyTime += Delta;
	if (KeyTime <= Steps[KeyStep].Seconds) return;
	if (Steps[KeyStep].End) Steps[KeyStep].End();
	KeyTime = 0;
	if (++KeyStep < Steps.Num()) return;
	FFileHelper::SaveStringToFile(KeyReport, *(FPaths::ProjectSavedDir() / TEXT("Tests") / TestName + TEXT(".txt")));
	bKeys = false;
	RvQuit(TEXT("the test is done"));
}

/** Parts of the test, with the seconds that each takes. */
static const TCHAR* PartNames[] = {TEXT("region from above"), TEXT("down to the town"), TEXT("street level"), TEXT("beside the train"), TEXT("fast flight over 32 km"), TEXT("low flight"), TEXT("jump to the far corner"), TEXT("raising and lowering land"), TEXT("drawing roads and tracks"), TEXT("back over the region")};
static constexpr double PartSeconds[] = {6, 6, 6, 8, 12, 8, 5, 12, 12, 5};
static constexpr int32 PARTS = 10;

static void ListCard(UWorld* World)
{
	if (GEngine) for (const TCHAR* Which : {TEXT("rhi.DumpResourceMemory 60"), TEXT("rhi.DumpResourceMemory 60 Transient=yes")}) GEngine->Exec(World, Which); // Transient: only for a part of one picture, and they share their place.
}


struct FShot { double X, Y, Distance, Yaw, Pitch; const TCHAR* Name; };

/** Whether no building stands around the camera or between it and what it looks at. The last metres may be a building: it can be what we look at. */
static bool FreeSight(const FRvMoment& Now, const FShot& S)
{
	const double A = FMath::DegreesToRadians(S.Yaw), Far = S.Distance * FMath::Cos(FMath::DegreesToRadians(S.Pitch));
	for (double D = FMath::Min(12.0, Far / 3); D < Far + 8; D += 4) if (Now.Homes && Now.Homes->At({S.X - FMath::Cos(A) * D, S.Y - FMath::Sin(A) * D}, 3)) return false;
	return true;
}
/** Towns grow differently with every change of the rules, so a fixed view may end in a house: this one turns until it is free. */
static FShot TurnFree(const FRvMoment& Now, const FShot& S)
{
	for (int32 i = 0; i < 24; i++)
	{
		FShot Q = S;
		Q.Yaw += (i % 2 ? 15 : -15) * ((i + 1) / 2);
		if (FreeSight(Now, Q)) return Q;
	}
	return S;
}
/** The same view, but along the middle of a street close to its place, with houses on both sides. */
static FShot InStreet(const FRvMoment& Now, const FShot& S)
{
	FShot Best = S;
	double Least = 1e9;
	const Vec2 T{S.X, S.Y};
	if (Now.Net) for (const uint32 Id : Now.Net->Near(T.x - 400, T.y - 400, T.x + 400, T.y + 400))
	{
		const Edge* E = Now.Net->GetEdge(Id);
		if (!E || E->kind != Kind::Road) continue;
		for (double At = 10; At < E->Length() - 10; At += 15) for (const double Way : {0.0, 180.0})
		{
			const Vec2 P = E->path.At(At), D = E->path.Direction(At);
			FShot Q = S;
			Q.X = P.x; Q.Y = P.y; Q.Yaw = FMath::RadiansToDegrees(FMath::Atan2(D.y, D.x)) + Way;
			int32 Houses = 0;
			for (const double Along : {-20.0, 0.0, 20.0, 40.0}) for (const double Side : {-16.0, 16.0}) Houses += Now.Homes && Now.Homes->At(P + D * (Way > 0 ? -Along : Along) + D.Left() * Side, 5) ? 1 : 0;
			const double Bad = (P - T).Length() - Houses * 60;
			if (Bad < Least && FreeSight(Now, Q)) { Least = Bad; Best = Q; }
		}
	}
	return Least < 1e9 ? Best : TurnFree(Now, S);
}

/**
 * On a computer where this version never ran, or after a new driver, the card makes hundreds of programs (pipeline states). Things whose programs are not ready
 * are not drawn, so a view that goes by too early shows nothing, and what the engine did not foresee is then made while somebody plays: one long frame.
 * The number is that of the engine for a loading picture: the recorded list (Docs/next-build.md, "The long frame of a first start") and what it makes early by itself.
 * It need not come to zero (Epic says so), so waiting ends when it stands still for six seconds, and after five minutes in all.
 * With 24 threads and a new driver it took 38 seconds (version 37), so an older computer with four or six cores may well need two minutes.
 */
bool ARvPlayer::WaitForPrograms(float Delta)
{
	constexpr double STILL = 6, LONGEST = 300;
	const int32 Left = int32(FShaderPipelineCache::NumPrecompilesRemaining());
	ProgramsStill = Left != ProgramsLeft ? 0 : ProgramsStill + Delta;
	ProgramsLeft = Left;
	ProgramsMost = FMath::Max(ProgramsMost, Left);
	if (!Left || ProgramsStill > STILL || ProgramsWait > LONGEST) return false;
	ProgramsWait += Delta;
	return true;
}

void ARvPlayer::ChooseQuality(float Delta)
{
	static rvui::Chooser Looks;
	const double Card = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
	if (!Looks.Frame(GRvTaste.display, Delta, Card, World->IsComplete())) return;
	RvShowScreen();
	for (int32 i = 0; i < Panes.Num(); i++) SendUi(i); // Or the next click in the settings would bring back what was there before.
	const auto Quality = rvui::QualityOf(GRvTaste.display);
	UE_LOG(LogTemp, Display, TEXT("Riverfold quality: %d, the one before took %.1f ms of the graphics card, at most %.1f"), Quality ? int32(*Quality) : -1, Looks.Took(), rvui::Chooser::Most(GRvTaste.display));
	if (!GRvTaste.display.choose && !bTest && !bKeys) RvKeepLoud(true);
}

/**
 * The graphics card builds its programs when something is drawn for the first time, which can take a third of a second.
 * So look at every kind of view behind the loading picture, before the player gets the controls.
 */
void ARvPlayer::Load(float Delta)
{
	const Vec2 T = World->Home();
	FVector P, F;
	World->TrainPlace(P, F);
	const double TrainYaw = FMath::RadiansToDegrees(FMath::Atan2(F.Y, F.X)), River = World->Land().Map() ? T.y + 250 : World->Land().RiverY(T.x);
	const FShot Views[] = {{0, 0, 21000, -90, -50}, {0, 0, 9000, -60, -40}, {T.x, T.y, 4200, -70, -28}, {T.x, T.y, 2000, -65, -32}, {T.x, T.y, 1100, -60, -36}, {T.x, T.y, 620, -55, -36},
		{T.x, T.y, 300, -60, -40}, {T.x, T.y, 95, 35, -48}, {T.x, T.y, 28, -70, -9}, {T.x, T.y, 28, 110, -9}, {P.X, P.Y, 32, TrainYaw + 140, -13}, {P.X, P.Y, 12, TrainYaw + 90, -3},
		{T.x, River, 160, 12, -14}, {T.x, River, 14, 100, -5}, {8200, -6400, 900, 45, -20}, {-15500, 15500, 500, -40, -25}, {T.x, T.y, 700, -60, -35}};
	/* The first world of the program shows all of it, because the graphics card must see everything once. After that only what the player will see: from far, from nearer, and where the game begins. */
	static bool bSeenAll = false;
	static const bool bAllViews = FParse::Param(FCommandLine::Get(), TEXT("RvAllViews"));
	if (LoadBegan == 0) { bShortLoad = bSeenAll && !bAllViews; LoadBegan = FPlatformTime::Seconds(); World->AskPrograms(); }
	static const int32 Few[] = {2, 4, UE_ARRAY_COUNT(Views) - 1};
	const int32 Count = bShortLoad ? int32(UE_ARRAY_COUNT(Few)) : int32(UE_ARRAY_COUNT(Views));
	const int32 Step = FMath::Min(LoadStep, Count - 1);
	/* While the quality is chosen: the low view over the river and its trees, the dearest of all. */
	const FShot& V = Views[LoadStep >= Count ? 12 : bShortLoad ? Few[Step] : Step];
	Focus = WantedFocus = FVector(V.X, V.Y, 0);
	Distance = WantedDistance = V.Distance;
	Yaw = WantedYaw = V.Yaw;
	Pitch = WantedPitch = V.Pitch;
	PlaceCamera(0);
	if (!bShortLoad && LoadStep == 4 && LoadWait == 0) { Draft = {}; Draft.ax = Mm(T.x); Draft.ay = Mm(T.y - 300); Draft.bx = Mm(T.x + 200); Draft.by = Mm(T.y - 330); }
	World->WantPlan(!bShortLoad && LoadStep >= 4 && LoadStep <= 7 ? &Draft : nullptr);
	LoadWait += Delta;
	Settled = World->IsComplete() ? Settled + 1 : 0;
	for (int32 i = 0; i < 4; i++) if (World->WaitsFor() >> i & 1) LoadLacks[i] += Delta;
	LoadLong += Delta;
	const bool bLast = LoadStep >= Count - 1;
	/* -RvNoWait: as before version 34, only at the last view and at most 20 seconds. To compare. */
	static const bool bOldWait = FParse::Param(FCommandLine::Get(), TEXT("RvNoWait"));
	const bool bWaits = !bOldWait && WaitForPrograms(Delta);
	if (LoadStep >= Count && !bWaits) ChooseQuality(Delta);
	if (bWaits)
	{
		LoadWait = 0; Settled = 0; // The view stays: with its programs ready it must be drawn as well.
		if (World->IsComplete()) FPlatformProcess::Sleep(0.025f); // Hundreds of pictures of the same bar only take the processor away from those who make the programs.
	}
	else if (!bShortLoad && LoadStep == 8 && Settled == 1) TryLens();
	const bool bBuilt = !bOldWait || !bLast || PipelineStateCache::NumActivePrecacheRequests() == 0;
	if ((Settled > (bLast ? 20 : 6) && bBuilt) || LoadWait > (bLast ? 20 : 4))
	{
		RvSlowSay(FString::Printf(TEXT("loading, view %d of %d: %.1f s, waited for land %.1f, roads and tracks %.1f, houses %.1f, trees %.1f"), LoadStep + 1, Count, LoadLong, LoadLacks[0], LoadLacks[1], LoadLacks[2], LoadLacks[3]));
		LoadStep++; LoadWait = 0; Settled = 0; LoadLong = 0;
		for (double& Each : LoadLacks) Each = 0;
	}
	Loaded = FMath::Max(Loaded, float(rvui::LoadedPart(double(LoadStep) / Count, ProgramsLeft, ProgramsMost)));
	if (LoadStep < Count || GRvTaste.display.choose) return;
	bLoading = false;
	bSeenAll = true;
	Recent.Empty();
	UE_LOG(LogTemp, Display, TEXT("Riverfold: loading is done"));
	RvSlowSay(FString::Printf(TEXT("loading is done in %.1f s: waited %.1f s for programs of the graphics card, at most %d at once, %d left"), FPlatformTime::Seconds() - LoadBegan, ProgramsWait, ProgramsMost, int32(FShaderPipelineCache::NumPrecompilesRemaining())));
	ProgramsLeft = ProgramsMost = 0; ProgramsStill = ProgramsWait = 0;
}

void ARvPlayer::RunTest(float Delta)
{
	if (TryWorlds(Delta)) return;
	const Terrain& Land = World->Land();
	Vec2 T = World->Home();
	/* With -RvStreets=N the test looks at the added houses. */
	static const bool bStreets = FCString::Strifind(FCommandLine::Get(), TEXT("RvStreets=")) != nullptr;
	if (bStreets && !bShots) T = {T.x + 544, T.y - 90};
	auto Set = [&](double X, double Y, double D, double InYaw, double InPitch) {
		Focus = WantedFocus = FVector(X, Y, 0); Distance = WantedDistance = D; Yaw = WantedYaw = InYaw; Pitch = WantedPitch = InPitch;
		FocusHeight = World->Surface(X, Y);
	};
	static const bool bTrains = FParse::Param(FCommandLine::Get(), TEXT("RvTrains"));
	static const bool bFilm = FParse::Param(FCommandLine::Get(), TEXT("RvFilm"));
	if (bFilm && !bShots) { Film(Delta); return; }
	if (bShots && FParse::Param(FCommandLine::Get(), TEXT("RvSpans"))) { ShootSpans(Delta); return; }
	if (bShots && FParse::Param(FCommandLine::Get(), TEXT("RvSheets"))) { ShootSheets(Delta); return; }
	if (bShots && FParse::Param(FCommandLine::Get(), TEXT("RvMapWindow"))) { ShootMap(Delta); return; }
	if (bShots && FParse::Param(FCommandLine::Get(), TEXT("RvDeer"))) { ShootDeer(Delta); return; }
	if (bShots && FParse::Param(FCommandLine::Get(), TEXT("RvGround"))) { ShootGround(Delta); return; }
	if (bShots && FParse::Param(FCommandLine::Get(), TEXT("RvRoads"))) { ShootRoads(Delta); return; }
	if (bShots && FParse::Param(FCommandLine::Get(), TEXT("RvBends")))
	{
		/* Which places can the next piece of a road reach? A map of letters for each kind of road. */
		const FRvMoment& M = World->Now();
		const Terrain& Land = World->Land();
		TArray<FString> Names;
		for (int32 Place = 0; Place < 3; Place++) for (RoadKind Sort : {RoadKind::Street, RoadKind::Country, RoadKind::Avenue, RoadKind::Highway})
		{
			const Vec2 H = World->Home();
			const FVector2D A(H.x + 300 + 700 * Place, H.y + 500 + 300 * Place);
			rv::Draft First;
			First.kind = Kind::Road; First.road = Sort;
			First.ax = Mm(A.X); First.ay = Mm(A.Y); First.bx = Mm(A.X + 90); First.by = Mm(A.Y);
			const rv::Plan One = MakePlan(Land, *M.Net, *M.Houses, First, M.Around.get());
			UE_LOG(LogTemp, Display, TEXT("Riverfold bends: place %d, %s, first piece %s %s"), Place, UTF8_TO_TCHAR(SpecOf(Sort).name), One.ok ? TEXT("ok") : TEXT("refused:"), UTF8_TO_TCHAR(One.problem.c_str()));
			if (!One.ok) continue;
			const Vec3 E = One.line.back();
			for (int32 y = 200; y >= -200; y -= 20)
			{
				FString Row;
				for (int32 x = -120; x <= 300; x += 10)
				{
					rv::Draft D = First;
					D.ax = Mm(E.x); D.ay = Mm(E.y); D.bx = Mm(E.x + x); D.by = Mm(E.y + y);
					const rv::Plan P = MakePlan(Land, *One.after, *M.Houses, D, M.Around.get());
					if (x == 0 && y == 0) { Row += TEXT('@'); continue; }
					if (P.ok) { Row += TEXT('.'); continue; }
					FString Why = UTF8_TO_TCHAR(P.problem.c_str());
					Why = Why.Left(22);
					int32 At = Names.Find(Why);
					if (At < 0) At = Names.Add(Why);
					Row += TCHAR(TEXT('A') + At);
				}
				UE_LOG(LogTemp, Display, TEXT("Riverfold bends: %s"), *Row);
			}
		}
		for (int32 i = 0; i < Names.Num(); i++) UE_LOG(LogTemp, Display, TEXT("Riverfold bends: %c = %s"), TCHAR(TEXT('A') + i), *Names[i]);
		RvQuit(TEXT("the test is done"));
		return;
	}
	if (bShots && FParse::Param(FCommandLine::Get(), TEXT("RvCanals"))) { ShootCanals(Delta); return; }
	if (bShots && FParse::Param(FCommandLine::Get(), TEXT("RvShips"))) { ShootShips(Delta); return; }
	if (bShots && FParse::Param(FCommandLine::Get(), TEXT("RvAir"))) { ShootAir(Delta); return; }
	if (bShots && FParse::Param(FCommandLine::Get(), TEXT("RvWays"))) { ShootWays(Delta); return; }
	if (bShots && bTrains) { ShootTrains(Delta); return; }
	if (bShots)
	{
		FVector P, F;
		World->TrainPlace(P, F);
		const double TrainYaw = FMath::RadiansToDegrees(FMath::Atan2(F.Y, F.X));
		const TArray<FShot> OfRegion = {{0, 0, 21000, -90, -50, TEXT("1-region")}, {T.x, T.y, 4200, -70, -28, TEXT("2-valley")}, {T.x, T.y, 620, -55, -36, TEXT("3-town")},
			{T.x - 120, T.y + 178, 95, 35, -48, TEXT("4-crossing")}, {T.x + 210, T.y + 30, 130, -20, -70, TEXT("5-crossing-from-above")}, {T.x, T.y, 24, 18, -7, TEXT("6-street")},
			{P.X, P.Y, 34, TrainYaw + 140, -13, TEXT("7-train")}, {8200, -6400, 1500, 30, -16, TEXT("8-hills")}, {-2600, Land.RiverY(-2600) + 260, 160, 12, -24, TEXT("9-shaped-land")}, {T.x, Land.RiverY(T.x) + 40, 240, 10, -9, TEXT("10-river")},
			{-4900, Land.RiverY(-5000) + 480, 430, -60, -42, TEXT("11-drawn")}, {-4840, Land.RiverY(-5000) + 500, 130, -35, -20, TEXT("12-bridge")}, {-4900, Land.RiverY(-5000) + 600, 520, -60, -42, TEXT("13-preview")}, {-4900, Land.RiverY(-5000) + 600, 520, -60, -42, TEXT("14-wrong")}, {-5064, Land.RiverY(-5000) + 500, 40, -50, -24, TEXT("15-level-crossing")},
			{T.x + 60, T.y - 6, 26, -160, -14, TEXT("16-houses")}, {T.x + 90, T.y + 12, 60, 60, -30, TEXT("17-gardens")}, {T.x + 575, T.y - 100, 420, -60, -34, TEXT("18-streets")}, {T.x + 418, T.y - 330, 45, 0, -14, TEXT("19-garden-trees")}};
		TArray<FShot> OfMap;
		if (World->Now().Map)
		{
			const FRvMoment& Now = World->Now();
			auto Nearest = [&](std::initializer_list<Works> Kinds) { Vec2 Best = T; double Far = 1e9; for (const SitePtr& S : *Now.Sites) for (Works K : Kinds) if (S->kind == K && (S->Middle() - T).Length() < Far) { Far = (S->Middle() - T).Length(); Best = S->Middle(); } return Best; };
			auto Water = [&] { Vec2 Best = T; double Far = 1e9; for (const River& R : Now.Map->Rivers()) for (const RiverPoint& P : R.points) if (!P.lake && (P.p.XY() - T).Length() < Far) { Far = (P.p.XY() - T).Length(); Best = P.p.XY(); } return Best; };
			auto Coast = [&] { for (double R = 500; R < 30000; R += 100) for (int32 k = 0; k < 24; k++) { const Vec2 P{T.x + R * FMath::Cos(k * 0.2618), T.y + R * FMath::Sin(k * 0.2618)}; if (Now.Map->Inside(P.x, P.y, 300) && Now.Map->Height(P.x, P.y) < -1 && Now.Map->Water(P.x, P.y) < 0.5) return P; } return T; };
			auto Second = [&] { const auto& L = Now.Map->Towns(); return L.empty() ? T : L[0].p; };
			const Vec2 Mine = Nearest({Works::CoalMine}), Power = Nearest({Works::PowerStation}), Farm = Nearest({Works::Farm}), Mill = Nearest({Works::Mill}), R = Water(), Sea = Coast(), City = Second();
			/* Where the land begins between that water and the town, and the direction of the shore. */
			Vec2 Beach = Sea;
			const Vec2 Inland = T - Sea;
			for (double Way = 0; Way < Inland.Length() && Now.Map->Height(Beach.x, Beach.y) < 0.6; Way += 4) Beach = Sea + Inland * (Way / FMath::Max(1.0, Inland.Length()));
			const double Along = FMath::RadiansToDegrees(FMath::Atan2(Inland.y, Inland.x)) + 90;
			OfMap = {{0, 0, 24000, -90, -55, TEXT("1-map")}, {T.x, T.y, 4200, -70, -28, TEXT("2-valley")}, {T.x, T.y, 700, -55, -36, TEXT("3-town")}, {T.x, T.y, 60, 20, -14, TEXT("4-street")}, {Farm.x, Farm.y, 330, 60, -28, TEXT("5-farm")},
				{Farm.x, Farm.y, 70, 30, -16, TEXT("6-barns")}, {Mill.x, Mill.y, 130, -40, -20, TEXT("7-mill")}, {Mine.x, Mine.y, 190, 40, -20, TEXT("8-mine")}, {Power.x, Power.y, 260, -30, -16, TEXT("9-power")}, {R.x, R.y, 180, 30, -14, TEXT("10-river")},
				{Sea.x, Sea.y, 900, 160, -16, TEXT("11-coast")}, {City.x, City.y, 1100, -60, -32, TEXT("12-city")}, {City.x, City.y, 90, 100, -16, TEXT("13-city-street")}, {T.x + 2600, T.y - 1500, 260, 10, -12, TEXT("14-wild")}, {City.x, City.y, 9000, -100, -30, TEXT("15-far")}, {Beach.x, Beach.y, 60, Along + 25, -14, TEXT("16-beach")}, {Beach.x, Beach.y, 22, Along - 20, -10, TEXT("17-beach-low")}};
			static FShot FreeShot{};
			if (TestWait == 0)
			{
				/* Looked for once for each picture, because a town may still grow while it waits. */
				const FShot& Is = OfMap[Shot];
				FreeShot = Shot == 3 || Shot == 12 ? InStreet(Now, Is) : (Shot >= 4 && Shot <= 9) || Shot >= 15 ? TurnFree(Now, Is) : Is;
			}
			OfMap[Shot] = FreeShot;
		}
		const TArray<FShot>& Shots = OfMap.Num() ? OfMap : OfRegion;
		const FShot& S = Shots[Shot];
		if (TestWait == 0 && Shot == 8 && OfMap.IsEmpty())
		{
			for (int32 i = 0; i < 240; i++) World->Do(MakeSculpt(Brush::Raise, FVector2D(S.X, S.Y), 60, 1 / 60.0, 0, 1));
			for (int32 i = 0; i < 160; i++) World->Do(MakeSculpt(Brush::Lower, FVector2D(S.X + 60 + i * 0.5, S.Y - 85), 35, 1 / 60.0, 0, 1));
			for (int32 i = 0; i < 200; i++) World->Do(MakeSculpt(Brush::Flatten, FVector2D(S.X, S.Y), 32, 1 / 60.0, Land.Height(S.X, S.Y) - 6, 1));
		}
		if (TestWait == 0 && Shot >= 10 && Shot < 15 && OfMap.IsEmpty())
		{
			const FVector2D O(-5000, Land.RiverY(-5000) + 500);
			if (TestBuilt++ == 0)
			{
				struct FLine { ERvTool Tool; double Ax, Ay, Aup, Bx, By, Bup; };
				for (const FLine& L : {FLine{RvDrawRoad, 0, 0, 0, 200, 0, 0}, {RvDrawRoad, 200, 0, 0, 320, 90, 0}, {RvDrawRoad, 90, -110, 0, 120, 140, 0}, {RvDrawTrack, -60, 160, 0, -60, -250, 0}, {RvDrawTrack, -60, -250, 0, 110, -480, 0},
					{RvDrawTrack, -60, -20, 0, -130, -330, 0}, {RvDrawRoad, 0, 0, 0, -170, 0, 0}, {RvDrawRoad, 165, -330, 0, 165, -170, 10}, {RvDrawRoad, 165, -170, 10, 170, 130, 10}, {RvDrawRoad, 170, 130, 10, 180, 290, 0}})
				{
					ChooseTool(L.Tool);
					From = O + FVector2D(L.Ax, L.Ay); FromUp = L.Aup; Up = L.Bup;
					Draft = MakeDraft(O + FVector2D(L.Bx, L.By));
					if (!BuildDraft()) UE_LOG(LogTemp, Error, TEXT("Not built: %s"), *Message);
				}
				World->Do(PlaceTrain{Mm(O.X - 60), Mm(O.Y - 100)});
			}
			ChooseTool(Shot == 12 || Shot == 13 ? RvDrawTrack : RvLook);
			bShowPanels = Tool != RvLook;
			if (Tool) { bChain = true; From = O + FVector2D(-60, 160); Draft = MakeDraft(O + (Shot == 12 ? FVector2D(270, 260) : FVector2D(60, 210))); World->WantPlan(&Draft); }
		}
		Set(S.X, S.Y, S.Distance, S.Yaw, S.Pitch);
		PlaceCamera(0);
		TestWait += Delta;
		Settled = World->IsComplete() ? Settled + 1 : 0;
		if (TestWait > RvEyeWait(2.5) && (Settled > 90 || TestWait > 20) && TestWait < 1000)
		{
			FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / (TestName + S.Name + TEXT(".png")), false, false);
			TestWait = 1000;
		}
		if (TestWait > 1000.6)
		{
			TestWait = 0; Settled = 0;
			if (++Shot >= Shots.Num() || bOneShot) RvQuit(TEXT("the test is done"));
		}
		return;
	}

	/* -RvDraws (dev.sh draws): no flight, only ten roads and tracks beside the houses of the town and through its woods. For each a second to get there, a second in which the line grows with the mouse, and a second after the click. */
	static const bool bDraws = FParse::Param(FCommandLine::Get(), TEXT("RvDraws"));
	if (TestTime < 0)
	{
		/* Start when everything at the first place is there. */
		if (bDraws) Set(T.x, T.y, 900, -70, -38); else Set(0, 0, 21000, -90, -50);
		PlaceCamera(0);
		TestWait += Delta;
		if (TestWait > 4 && (World->IsComplete() || TestWait > 25))
		{
			TestTime = 0;
			if (bTrains) UE_LOG(LogTemp, Display, TEXT("Riverfold trains: crash for the speed test %s"), StageCrash() ? TEXT("ok") : TEXT("FAILED"));
		}
		LastCycles = FPlatformTime::Cycles64();
		return;
	}
	if (TryCosts(Delta)) return;
	static std::vector<rvui::TenLine> Lines;
	static int32 Drawn = 0;
	if (bDraws && Frames.IsEmpty() && World->Now().Around) Lines = rvui::TenLines(Land, *World->Now().Net, *World->Now().Around, T);
	auto Long = [&](int32 Part) { return !bDraws ? PartSeconds[Part] : Part == 8 ? 3.0 * Lines.size() : 0; };
	const uint64 Cycles = FPlatformTime::Cycles64();
	const float Ms = FPlatformTime::ToMilliseconds64(Cycles - LastCycles);
	LastCycles = Cycles;

	double At = TestTime;
	int32 Part = 0;
	while (Part < PARTS && At >= Long(Part)) At -= Long(Part++);
	Frames.Add(RvFrameNow(TestTime, Ms, FMath::Min(Part, PARTS - 1), float(World->BrushMs), float(World->StreamMs)));
	World->BrushMs = 0;
	static TArray<double> Spent;
	if (GRvTestSpent) for (int32 i = 0; i < Spent.Num(); i++) Frames.Last().Of[i] = float(Spent[i]);
	Spent.Init(0, int32(rvui::Cost::COUNT));
	GRvTestSpent = &Spent;
	if (Part >= PARTS) { FinishTest(); return; }
	/* -RvCardList: what lies in the memory of the card before the two long flights and at their end, in the log. It holds up the picture, so such a run tells nothing about speed. */
	static const bool bCard = FParse::Param(FCommandLine::Get(), TEXT("RvCardList"));
	static int32 Listed = -1;
	if (bCard && Listed != Part) { Listed = Part; if (Part == 4 || Part == 6) ListCard(GetWorld()); }
	const double U = At / Long(Part), Soft = U * U * (3 - 2 * U);
	switch (Part)
	{
		case 0: Set(0, 0, 21000, -90 + 40 * U, -50); break;
		case 1: Set(T.x * Soft, T.y * Soft, 21000 * FMath::Pow(300 / 21000.0, Soft), -50 - 20 * U, -50 + 18 * Soft); break;
		case 2: Set(T.x + 30 * FMath::Cos(U * 6), T.y + 30 * FMath::Sin(U * 6), 28 + 20 * U, -70 + 200 * U, -9); break;
		case 3: if (bTrains) { const FVector2D C = OnStage(365, 0); Set(C.X, C.Y, 45 + 60 * U, 60 + 200 * U, -18); break; } { FVector P, F; World->TrainPlace(P, F); Set(P.X, P.Y, 32, FMath::RadiansToDegrees(FMath::Atan2(F.Y, F.X)) + 140 - 40 * U, -13); break; }
		case 4: Set(-15000 + 30000 * U, -15000 + 30000 * U, 900, 45, -20); break;
		case 5: if (World->Now().Map) Set(T.x + 5200 * U - 2600, T.y + 2600 * U - 3000, 160, 20, -12); else Set(13000 - 5200 * U, -4000 + 2600 * U, 160, 152, -12); break;
		case 6: Set(-15500, 15500, 500, -40 + 30 * U, -25); break;
		case 7:
		{
			const double X = Shaping.X + 260 * FMath::Sin(U * 9), Y = Shaping.Y + 160 * FMath::Cos(U * 7);
			Set(Shaping.X, Shaping.Y, 520, 20 + 15 * U, -33);
			if (!World->MayBrush(BrushOwed += Delta)) break;
			World->Do(MakeSculpt(U < 0.4 ? Brush::Raise : U < 0.65 ? Brush::Lower : U < 0.85 ? Brush::Flatten : Brush::Smooth, FVector2D(X, Y), U < 0.5 ? 60 : 110, BrushOwed, 24, 1 + int32(U * 6)));
			BrushOwed = 0;
			break;
		}
		case 8:
		{
			if (bDraws)
			{
				const rvui::TenLine& Is = Lines[int32(At / 3)];
				const FVector2D A(Is.draft.ax / 1000.0, Is.draft.ay / 1000.0), B(Is.draft.bx / 1000.0, Is.draft.by / 1000.0);
				const double Since = FMath::Fmod(At, 3.0);
				bFollow = false; WantedFocus = FVector((A + B) / 2, 0); WantedDistance = 260; WantedPitch = -38; WantedYaw = -70;
				if (Drawn > int32(At / 3)) break;
				if (Since < 1) { if (Tool) ChooseTool(RvLook); break; }
				if (!Tool) { ChooseTool(Is.draft.kind == Kind::Road ? RvDrawRoad : RvDrawTrack); From = A; bChain = true; }
				Draft = MakeDraft(A + (B - A) * FMath::Min(1.0, 0.3 + (Since - 1) * 0.8));
				World->WantPlan(&Draft);
				if (Since < 2) break;
				const bool bBuilt = BuildDraft();
				TestBuilt += bBuilt; Drawn++;
				RvSlowSay(FString::Printf(TEXT("line %d of the test, a %s with %d trees in its way and %d houses beside it: %s"), Drawn, Is.draft.kind == Kind::Road ? TEXT("road") : TEXT("track"), Is.trees, Is.houses, bBuilt ? TEXT("built") : *Message));
				ChooseTool(RvLook);
				break;
			}
			/* A line grows and winds, first as a road and then as a track. The preview follows the mouse, and each second a part is built. */
			const int32 Turn = int32(At), Row = Turn / 6;
			const double Part1 = At - Turn, X0 = Building.X, Y0 = Building.Y + Row * 130, Long = Row ? 170 : 90;
			Set(X0 + 250, Y0, 700, 70 + 20 * U, -36);
			if (Tool != RvDrawRoad + Row) { ChooseTool(RvDrawRoad + Row); From = FVector2D(X0, Y0); bChain = true; }
			const double Step = Turn % 6 + FMath::Min(1.0, Part1 * 1.3);
			Draft = MakeDraft(FVector2D(X0 + Step * Long, Y0 + 28 * FMath::Sin(Step * 1.1)));
			World->WantPlan(&Draft);
			if (Turn != LastTurn && LastTurn >= 0) TestBuilt += BuildDraft();
			LastTurn = Turn;
			break;
		}
		case 9: if (Tool) ChooseTool(RvLook); Set(Shaping.X * (1 - Soft), Shaping.Y * (1 - Soft), 520 * FMath::Pow(40.0, Soft), 35 - 60 * U, -33 - 17 * U); break;
	}
	PlaceCamera(Delta);
	TestTime += FMath::Min(Delta, 0.25f);
}

FRvFrame RvFrameNow(double Time, float Ms, int32 Part, float Brush, float Stream)
{
	return {float(Time), Ms, FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()), Brush, Stream, Part};
}

FString RvSpeeds(const TArray<FRvFrame>& Frames, int32 Part)
{
	TArray<float> Ms;
	double Sum = 0, Gpu = 0, Game = 0, Render = 0;
	int32 Slow = 0, Freeze = 0;
	for (const FRvFrame& F : Frames)
	{
		if (Part >= 0 && F.Part != Part) continue;
		Ms.Add(F.Ms); Sum += F.Ms; Gpu += F.Gpu; Game += F.Game; Render += F.Render;
		Slow += F.Ms > 25; Freeze += F.Ms > 50;
	}
	if (Ms.IsEmpty()) return {};
	Ms.Sort();
	const int32 N = Ms.Num();
	return FString::Printf(TEXT("%.0f | %.1f | %.1f | %.1f | %.1f | %d | %d | %.1f | %.1f | %.1f"), N * 1000 / Sum, Sum / N, Ms[N * 95 / 100], Ms[N * 99 / 100], Ms.Last(), Slow, Freeze, Gpu / N, Game / N, Render / N);
}

void ARvPlayer::FinishTest()
{
	if (Frames.IsEmpty()) return;
	const FIntPoint Size = GEngine->GameViewport->Viewport->GetSizeXY();
	auto Value = [](const TCHAR* Name) { auto* V = IConsoleManager::Get().FindConsoleVariable(Name); return V ? V->GetString() : FString(); };
	FString Csv = TEXT("time,part,frame_ms,game_ms,render_ms,gpu_ms,brush_ms,stream_ms\n");
	for (const FRvFrame& F : Frames) Csv += FString::Printf(TEXT("%.3f,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f\n"), F.Time, F.Part, F.Ms, F.Game, F.Render, F.Gpu, F.Brush, F.Stream);
	const FPlatformMemoryStats Memory = FPlatformMemory::GetStats();
	FString Text = FString::Printf(TEXT("test %s, %d x %d, inner size %s%%, quality %d, Lumen %s, memory %.1f GB\n"), *TestName, Size.X, Size.Y, *Value(TEXT("r.ScreenPercentage")), int32(rvui::QualityOf(GRvTaste.display).value_or(rvui::Display::Level::Most)), ARvWorld::IsLumenOn() ? TEXT("on") : TEXT("off"), Memory.PeakUsedPhysical / 1e9);
	Text += FString::Printf(TEXT("%d roads and tracks were built during the test\n"), TestBuilt);
	Text += FString(TEXT("part | ")) + RV_SPEEDS + TEXT("\n");
	for (int32 p = -1; p < PARTS; p++)
	{
		if (const FString Row = RvSpeeds(Frames, p); Row.Len()) Text += FString(p < 0 ? TEXT("all") : PartNames[p]) + TEXT(" | ") + Row + TEXT("\n");
	}
	/* Which part of the game takes the time: in the average frame, and in the worst one. */
	Text += TEXT("what the game does | average ms / longest ms\n");
	for (int32 p = -1; p < PARTS; p++)
	{
		FString Row;
		for (int32 c = int32(rvui::Cost::Trains); c <= int32(rvui::Cost::Windows); c++)
		{
			double Sum = 0, Most = 0;
			int32 N = 0;
			for (const FRvFrame& F : Frames) if (p < 0 || F.Part == p) { Sum += F.Of[c]; Most = FMath::Max(Most, double(F.Of[c])); N++; }
			if (N && (Sum / N > 0.05 || Most > 2)) Row += FString::Printf(TEXT(" | %s %.1f / %.0f"), UTF8_TO_TCHAR(rvui::NameOf(rvui::Cost(c))), Sum / N, Most);
		}
		if (Row.Len()) Text += (p < 0 ? TEXT("all") : PartNames[p]) + Row + TEXT("\n");
	}
	GRvTestSpent = nullptr;
	/* What lies in the memory of the graphics card, the largest first: in the log. */
	ListCard(GetWorld());
	const FString Base = FPaths::ProjectSavedDir() / TEXT("Tests") / TestName;
	FFileHelper::SaveStringToFile(Csv, *(Base + TEXT(".csv")));
	FFileHelper::SaveStringToFile(Text, *(Base + TEXT(".txt")));
	Frames.Empty();
	RvQuit(TEXT("the test is done"));
}

void ARvPlayer::Tick(float Delta)
{
	Super::Tick(Delta);
	const FRvSlow Slow(TEXT("player"));
	const FRvSpend Spend(rvui::Cost::Player);
	RvKeepWhenQuiet();
	RvFillCard();
	RvBeat(World && !World->IsGone() && !bLoading && !World->Evening->Now.bCovers);
	if (!World || World->IsGone()) return; // Another world comes, and with it another player.
	const FRvEveningNow& Evening = World->Evening->Now;
	World->bHold = bLoading && !Evening.bMenu; // Nobody loses days behind the loading picture. In the menu it is only a copy that goes on.
	bMenu = Evening.bMenu && !Sheet && !Panes.Num(); // Every window takes the place of the menu, and brings it back when it closes.
	WatchSketch();
	WatchFinds();
	Recent.Add(Delta * 1000);
	if (Recent.Num() > 240) Recent.RemoveAt(0, Recent.Num() - 240);
	if (Evening.bCovers)
	{
		/* The loading screen. The world behind it is still there, and Escape goes back to it. */
		if (const auto* PC = Cast<APlayerController>(GetController()); PC && PC->WasInputKeyJustPressed(EKeys::Escape)) World->Loop().Cancel();
		WatchWorlds();
		TakeEvening();
		return;
	}
	World->LandMs = bLoading ? 30 : 3;
	static const bool bNoHurry = FParse::Param(FCommandLine::Get(), TEXT("RvNoHurry"));
	World->bHurry = bLoading && !bNoHurry;
	if (!bLoading) ChooseQuality(Delta);
	if (bLoading) Load(Delta);
	else if (bKeys) { PressKeys(Delta); if (!World->IsGone()) Play(Delta); } // A test may have left the world.
	else if (bTest) RunTest(Delta);
	else Play(Delta);
}

/* Over the land. And the inks for texts on paper: see RvPaper.h. */
static const FLinearColor Warm(1, 0.68f, 0.25f), Blue(0.35f, 0.75f, 1), Red(1, 0.25f, 0.16f);
static const FLinearColor &Pale = GRvInks.Ink, &Soft = GRvInks.Soft, &Gold = GRvInks.Gold;

bool RvOldTools()
{
	constexpr bool bOldTools = false; // <- false: only the build bars, the list of vehicles and Undo.
	/* The older test of the controls presses the keys of these tools, so it keeps them. */
	static const bool bNow = [] {
		const TCHAR* Line = FCommandLine::Get();
		if (FParse::Param(Line, TEXT("RvOnlyBars"))) return false;
		return bOldTools || (FParse::Param(Line, TEXT("RvKeys")) && !ARvPlayer::TestsLines());
	}();
	return bNow;
}

FBox2D ARvPlayer::BarButton(int32 Tool, const FVector2D& Screen)
{
	if (!RvOldTools())
	{
		/* Behind the six build bars: vehicles and Undo. All others have no place, so nobody can click on them. */
		const int32 Place = Tool == RvTrain ? 0 : Tool == RvUndo ? 1 : -1;
		if (Place < 0) return FBox2D(ForceInit);
		const double Unit = FMath::Min(Screen.Y / 1080, Screen.X / 1420), Step = 66 * Unit, All = 8 * Step - 4 * Unit + 22 * Unit;
		const double X = (Screen.X - All) / 2 + (6 + Place) * Step + 22 * Unit, Y = Screen.Y - 88 * Unit;
		return FBox2D(FVector2D(X, Y), FVector2D(X + 62 * Unit, Y + 64 * Unit));
	}
	const double S = FMath::Min(Screen.Y / 1080, Screen.X / 1420), W = 62 * S, H = 64 * S, Gap = 4 * S, Group = 14 * S;
	/* Five groups, each with its own small landscape: land, ways, buildings, rails, and taking away. */
	const double All = 12 * W + 11 * Gap + 4 * Group, Left = (Screen.X - All) / 2 + (Tool - 1) * (W + Gap) + ((FMath::Clamp(Tool, 1, 12) - 1) / 2 - (Tool > 2 ? 1 : 0)) * Group, Top = Screen.Y - H - 24 * S;
	return FBox2D(FVector2D(Left, Top), FVector2D(Left + W, Top + H));
}

void ARvHud::Ring(const ARvPlayer& P, const FVector& Middle, double Radius, FLinearColor Colour, float Thick, bool bOnLand)
{
	FVector Before = FVector::ZeroVector;
	for (int32 i = 0; i <= 72; i++)
	{
		const double A = i * UE_TWO_PI / 72, X = Middle.X + FMath::Cos(A) * Radius, Y = Middle.Y + FMath::Sin(A) * Radius;
		const double Z = bOnLand ? P.World->Surface(X, Y) : Middle.Z;
		const FVector Q = Project(FVector(X, Y, Z + 0.4) * 100);
		if (i > 0 && Q.Z > 0 && Before.Z > 0) AHUD::DrawLine(Before.X, Before.Y, Q.X, Q.Y, Colour, Thick);
		Before = Q;
	}
}

void ARvHud::DrawLine(const ARvPlayer& P, float S)
{
	UFont* Font = GEngine->GetMediumFont();
	const Kind Kind = P.DrawKind();
	const double Dot = FMath::Max(2.5, P.World->ViewPoint.Z * 0.008);
	if (!P.bChain)
	{
		/* Show where a line would join. */
		if (!P.bHasPoint) return;
		const Snap Join = FindSnap(*P.World->Now().Net, Kind, {P.Point.X, P.Point.Y});
		if (Join.type) Ring(P, FVector(Join.p.x, Join.p.y, Join.p.z), Dot * 1.6, Blue, 3 * S, false);
		else Ring(P, P.Point, Dot, Warm, 2 * S, true);
	}
	const Plan* Plan = P.World->Plan();
	if (P.bChain && P.bHasWay && (P.bPulling || !Plan))
	{
		const FVector A = Project(FVector(P.From.X, P.From.Y, P.World->Land().Height(P.From.X, P.From.Y) + 1) * 100), B = Project(FVector(P.Way.X, P.Way.Y, P.World->Land().Height(P.Way.X, P.Way.Y) + 1) * 100);
		if (A.Z > 0 && B.Z > 0) AHUD::DrawLine(A.X, A.Y, B.X, B.Y, Blue, 3 * S);
	}
	if (P.bChain && P.bPinned && P.bHasTurn)
	{
		const FVector A = Project(FVector(P.Pin.X, P.Pin.Y, P.World->Land().Height(P.Pin.X, P.Pin.Y) + 1) * 100), B = Project(FVector(P.Turn.X, P.Turn.Y, P.World->Land().Height(P.Turn.X, P.Turn.Y) + 1) * 100);
		if (A.Z > 0 && B.Z > 0) AHUD::DrawLine(A.X, A.Y, B.X, B.Y, Blue, 3 * S);
	}

	const float W = 330 * S, X = Canvas->ClipX - W - 14 * S;
	float Y = 14 * S;
	auto Row = [&](const TCHAR* Name, const FString& Value, FLinearColor Ink) {
		WriteText(Name, Soft, X + 12 * S, Y, Font, S);
		WriteText(RvOwn(Value), Ink, X + 165 * S, Y, Font, S);
		Y += 21 * S;
	};
	const bool bRoad = Kind == Kind::Road;
	PaperBox(X, Y, W, ((Plan && Plan->line.size() > 1 ? 280 + (Kind == Kind::Canal ? 0 : 21) : 161) + (bRoad ? 63 : Kind == Kind::Track ? 21 : 0)) * S);
	Y += 9 * S;
	WriteText(bRoad ? TEXT("Road") : Kind == Kind::Canal ? TEXT("Canal   (K: back to roads)") : TEXT("Track"), Gold, X + 12 * S, Y, Font, 1.25f * S);
	Y += 28 * S;
	Row(TEXT("Height of the end"), FString::Printf(TEXT("%+.0f m   (%s, %s)"), P.Up, *RvKeyText(rvui::Deed::Higher), *RvKeyText(rvui::Deed::Deeper)), Pale);
	if (bRoad) Row(TEXT("Shape"), RvWithKey(P.bStraight ? TEXT("straight  ") : TEXT("smooth  "), rvui::Deed::Straight), Pale); else Row(TEXT("Next"), P.bChain ? TEXT("choose the end") : TEXT("choose the start"), Pale);
	if (bRoad)
	{
		const RoadSpec& Sort = SpecOf(P.RoadSort);
		Row(TEXT("Kind"), RvWithKey(FString::Printf(TEXT("%s, %d km/h  "), UTF8_TO_TCHAR(Sort.name), Sort.kmh), rvui::Deed::NextKind), Pale);
		Row(TEXT("Direction"), P.RoadSort == RoadKind::Highway ? FString(TEXT("one way, always")) : RvWithKey(P.bRoadOneWay ? TEXT("one way  ") : TEXT("both ways  "), rvui::Deed::OneWay), Pale);
		Row(TEXT("Tram rails"), !Sort.cars ? FString(TEXT("yes, always")) : RvWithKey(P.bRoadRails ? TEXT("yes  ") : TEXT("no  "), rvui::Deed::Rails), Pale);
	}
	if (Kind == Kind::Track) Row(TEXT("Kind"), RvWithKey(FString(UTF8_TO_TCHAR(SpecOf(P.RailSort).name)) + TEXT("  "), rvui::Deed::NextKind), P.RailSort == Rail::Plain ? Pale : Gold);
	Row(TEXT("Aim the end"), P.bPinned ? TEXT("pull, then let go") : TEXT("hold the button and pull"), P.bPinned ? Gold : Pale);
	Row(TEXT("Slope"), RvWithKey(P.bSteady ? TEXT("even, through hills  ") : TEXT("follows the land  "), rvui::Deed::Steady), Pale);
	Row(TEXT("Bridges"), RvWithKey((P.Bridge == BridgeKind::Auto ? FString(TEXT("best kind")) : FString(UTF8_TO_TCHAR(SpecOf(P.Bridge).name))) + TEXT("  "), rvui::Deed::Bridge), Pale);
	if (Kind != Kind::Canal) Row(TEXT("Beside it"), RvWithKey((P.Beside ? FString(UTF8_TO_TCHAR(OwnDesigns()[P.Beside - 1].name.c_str())) : FString(TEXT("nothing"))) + TEXT("  "), rvui::Deed::Beside), P.Beside ? Gold : Pale);
	if (Kind != Kind::Canal) Row(TEXT("Over water"), RvWithKey(P.bOpens ? TEXT("low, opens for ships  ") : TEXT("high enough for ships  "), rvui::Deed::Opens), P.bOpens ? Gold : Pale);
	if (!Plan || Plan->line.size() < 2) return;
	/* Length, slope, bend and price stand beside the mouse: see RvTips.cpp. */
	if (Kind == Kind::Track) Row(TEXT("Trains can go"), Plan->speed >= NO_LIMIT - 0.01 ? FString(TEXT("as fast as they can")) : FString::Printf(TEXT("%.0f km/h"), Plan->speed * 3.6), Pale);
	else if (bRoad) Row(TEXT("New crossings"), FString::FromInt(int32(Plan->joints.size())), Pale);

	/* The heights from the side. */
	Y += 6 * S;
	const float Gw = W - 24 * S, Gh = 92 * S, Gx = X + 12 * S;
	const int32 Last = int32(Plan->line.size()) - 1;
	double Low = 1e9, High = -1e9;
	for (int32 i = 0; i <= Last; i++) { Low = FMath::Min3(Low, Plan->line[i].z, Plan->ground[i]); High = FMath::Max3(High, Plan->line[i].z, Plan->ground[i]); }
	const double Middle = (Low + High) / 2, Half = FMath::Max((High - Low) / 2 * 1.15, 6.0);
	auto At = [&](double Z) { return float(Y + Gh * (0.5 - (Z - Middle) / Half / 2)); };
	DrawRect(FLinearColor(0, 0, 0, 0.35f), Gx, Y, Gw, Gh);
	constexpr int32 STEPS = 76;
	for (int32 k = 0; k < STEPS; k++)
	{
		const int32 i = Last * k / STEPS, j = Last * (k + 1) / STEPS;
		const float A = Gx + Gw * k / STEPS, B = Gx + Gw * (k + 1) / STEPS, G = At(FMath::Max(Plan->ground[i], Middle - Half));
		DrawRect(Plan->ground[i] < 0 ? FLinearColor(0.12f, 0.35f, 0.42f, 0.8f) : FLinearColor(0.28f, 0.33f, 0.16f, 0.8f), A, G, B - A + 0.5f, Y + Gh - G);
		const uint8 State = FMath::Max(Plan->state[i], Plan->state[j]);
		AHUD::DrawLine(A, At(Plan->line[i].z), B, At(Plan->line[j].z), State == 2 ? Red : State == 1 ? Blue : Warm, 3 * S);
	}
	WriteText(RvOwn(FString::Printf(TEXT("%.0f m high"), High)), Soft, Gx + 5 * S, Y + 3 * S, Font, 0.8f * S);

	for (const Vec3& J : Plan->joints) Ring(P, FVector(J.x, J.y, J.z), Dot * 1.6, Blue, 3 * S, false);
	if (Plan->ok) return;
	Ring(P, FVector(Plan->where.x, Plan->where.y, Plan->where.z), Dot * 2, Red, 3 * S, false);
}

/* The pixels of all icons are made once, on another thread, while the game loads. */
struct FRvIconSheet { std::vector<uint8_t> Pixels; int Wide = 0, High = 0; };
static TFuture<TSharedPtr<FRvIconSheet>> GIconMaking[4];
static TSharedPtr<FRvIconSheet> GIconSheet[4];
static const int32 IconSizes[4] = {64, 32, 64, 32};

void ARvHud::Icon(int32 Which, float X, float Y, float Size, float Alpha, bool bPaper)
{
	const int32 k = (Size > 44 ? 0 : 1) + (bPaper || !GRvInks.bDark ? 2 : 0);
	if (!GIconSheet[k])
	{
		static const bool bOnce = [] { RvBeforeEnd([] { for (auto& Making : GIconMaking) { if (Making.IsValid()) Making.Wait(); Making = {}; } }); return true; }();
		(void)bOnce;
		if (!GIconMaking[k].IsValid()) GIconMaking[k] = Async(EAsyncExecution::ThreadPool, [k]() -> TSharedPtr<FRvIconSheet> {
			auto Sheet = MakeShared<FRvIconSheet>();
			if (k < 2) { Sheet->Pixels = art::DrawIcons(IconSizes[k], 16, Sheet->Wide, Sheet->High); return Sheet; }
			/* For light paper and the small landscapes: the same icons with a dark rim. */
			const int32 Side = IconSizes[k];
			Sheet->Wide = Side * 16; Sheet->High = Side * ((art::ICONS + 15) / 16);
			Sheet->Pixels.assign(size_t(Sheet->Wide) * Sheet->High * 4, 0);
			for (int32 i = 0; i < art::ICONS; i++)
			{
				art::IconArt One; One.icon = art::Icon(i); One.size = Side; One.edge = art::PaletteOf(art::Mood::Day).edge;
				const std::vector<uint8_t> Made = art::DrawIcon(One);
				for (int32 j = 0; j < Side; j++) std::copy_n(Made.begin() + size_t(j) * Side * 4, size_t(Side) * 4, Sheet->Pixels.begin() + (size_t(i / 16 * Side + j) * Sheet->Wide + size_t(i % 16) * Side) * 4);
			}
			return Sheet;
		});
		if (!GIconMaking[k].IsReady()) return;
		GIconSheet[k] = GIconMaking[k].Get();
		GIconMaking[k] = {}; // It holds an event of the engine, and this list lives longer than the engine.
	}
	const FRvIconSheet& Sheet = *GIconSheet[k];
	if (!IconTexture[k] && Sheet.Wide > 0)
	{
		IconTexture[k] = UTexture2D::CreateTransient(Sheet.Wide, Sheet.High, PF_R8G8B8A8);
		if (!IconTexture[k]) return;
		IconTexture[k]->SRGB = true;
		IconTexture[k]->Filter = TF_Bilinear;
		IconTexture[k]->AddressX = IconTexture[k]->AddressY = TA_Clamp;
		FTexture2DMipMap& Mip = IconTexture[k]->GetPlatformData()->Mips[0];
		FMemory::Memcpy(Mip.BulkData.Lock(LOCK_READ_WRITE), Sheet.Pixels.data(), Sheet.Pixels.size());
		Mip.BulkData.Unlock();
		IconTexture[k]->UpdateResource();
	}
	if (!IconTexture[k]) return;
	const float Cell = IconSizes[k], U = (Which % 16) * Cell / Sheet.Wide, V = (Which / 16) * Cell / Sheet.High;
	DrawTexture(IconTexture[k], FMath::RoundToFloat(X), FMath::RoundToFloat(Y), Size, Size, U, V, Cell / Sheet.Wide, Cell / Sheet.High, FLinearColor(1, 1, 1, Alpha), BLEND_Translucent);
}

/** A square button with only a picture. Its words come when the mouse rests on it. */
void ARvHud::IconButton(ARvPlayer& P, int32 Which, const FString& Tip, float& X, float Y, float S, ERvAct Act, int32 Value, bool bOn, bool bCan, float Wide)
{
	const float Side = Wide * S;
	const FBox2D Box(FVector2D(X, Y), FVector2D(X + Side, Y + Side));
	float Mx = 0, My = 0;
	const bool bOver = GetOwningPlayerController()->GetMousePosition(Mx, My) && Box.IsInside(FVector2D(Mx, My));
	FLinearColor Unused;
	ClayButton(Box, bOn, bCan, bOver && bCan, Unused);
	Icon(Which, X + 3 * S, Y + 3 * S, Side - 6 * S, bCan ? 1 : 0.35f);
	if (bOver) TipFor(Tip);
	if (bCan) P.Buttons.Add({Box, Act, Value});
	X += Side + 4 * S;
}

static UTexture2D* PictureOf(const std::vector<uint8_t>& Pixels, int32 Wide, int32 High)
{
	if (Wide <= 0 || High <= 0 || Pixels.size() < size_t(Wide) * High * 4) return nullptr;
	UTexture2D* Made = UTexture2D::CreateTransient(Wide, High, PF_R8G8B8A8);
	Made->SRGB = true;
	Made->Filter = TF_Bilinear;
	Made->AddressX = Made->AddressY = TA_Clamp;
	FTexture2DMipMap& Mip = Made->GetPlatformData()->Mips[0];
	FMemory::Memcpy(Mip.BulkData.Lock(LOCK_READ_WRITE), Pixels.data(), size_t(Wide) * High * 4);
	Mip.BulkData.Unlock();
	Made->UpdateResource();
	return Made;
}

/** The picture of a button of the bars, made when it is first needed and kept. Without a picture: it comes in a moment. */
const ARvHud::FBarLook& ARvHud::BarLook(int32 Scene, int32 Press, bool bSmall, float Unit)
{
	/* Each size of the window has its own pictures. Somebody who drags the edge of the window makes many: then they all go. */
	if (BarLooks.Num() > 400) { BarLooks.Reset(); BarPictures.Reset(); BarMaking.clear(); }
	auto KeyOf = [&](int32 Pressed) { return uint64(Scene) | uint64(Pressed) << 16 | uint64(bSmall) << 24 | uint64(GRvTaste.dark) << 25 | uint64(FMath::RoundToInt(Unit * 250)) << 32; };
	const uint64 Key = KeyOf(Press);
	if (const FBarLook* Known = BarLooks.Find(Key)) return *Known;
	/* One button takes 2 to 18 ms, so they are painted on other threads. Until it is ready the button looks as if it is not touched. */
	const auto Is = BarMaking.find(Key);
	if (Is == BarMaking.end())
	{
		/* While the edge of the window is pulled each frame has another size. Pictures that are ready and that nobody took are of a size that is gone. */
		if (BarMaking.size() >= 120) for (auto Old = BarMaking.begin(); Old != BarMaking.end();) if (Old->second.IsReady()) Old = BarMaking.erase(Old); else ++Old;
		if (BarMaking.size() >= 120) { static const FBarLook Later; return Later; }
		BarMaking.emplace(Key, Async(EAsyncExecution::ThreadPool, [Scene, Press, bSmall, Unit, Mood = GRvTaste.dark ? art::Mood::Evening : art::Mood::Day]() -> TSharedPtr<FBarMade> {
			auto Out = MakeShared<FBarMade>();
			FBarLook& Look = Out->Look;
			if (Scene >= 1000)
			{
				/* The ledge: Scene - 1000 units long. */
				art::LedgePicture Made = art::DrawBarLedge(Scene - 1000, Unit, Mood);
				Look.X = Look.Y = Made.out; Look.Wide = Made.width; Look.High = Made.height;
				Out->Wide = Made.width; Out->High = Made.height; Out->Pixels = std::move(Made.pixels);
				return Out;
			}
			art::BarArt Art;
			Art.scene = art::Scene(FMath::Clamp(Scene, 0, int32(art::Scene::End) - 1)); Art.press = art::Press(FMath::Clamp(Press, 0, int32(art::Press::End) - 1));
			Art.scale = Unit; Art.size = bSmall ? 0.62 : 1; Art.mood = Mood;
			art::BarPicture Made = art::DrawBarButton(Art);
			Look.X = Made.x; Look.Y = Made.y; Look.Wide = Made.width; Look.High = Made.height;
			Look.IconX = Made.icon_x; Look.IconY = Made.icon_y; Look.IconSide = Made.icon; Look.KeyX = Made.key_x; Look.KeyY = Made.key_y;
			Out->Wide = Made.width; Out->High = Made.height; Out->Pixels = std::move(Made.pixels);
			return Out;
		}));
	}
	if (Is == BarMaking.end() || !Is->second.IsReady())
	{
		static const FBarLook None;
		const FBarLook* Rest = Scene < 1000 ? BarLooks.Find(KeyOf(int32(art::Press::Normal))) : nullptr;
		return Rest ? *Rest : None;
	}
	const TSharedPtr<FBarMade> Done = Is->second.Get();
	BarMaking.erase(Is);
	FBarLook Look = Done->Look;
	Look.Picture = PictureOf(Done->Pixels, Done->Wide, Done->High);
	if (Look.Picture) BarPictures.Add(Look.Picture);
	return BarLooks.Add(Key, Look);
}

FBox2D ARvHud::SceneButton(ARvPlayer* P, int32 Scene, int32 Which, const FString& Tip, float X, float Y, float Unit, bool bSmall, bool bOn, bool bCan, ERvAct Act, int32 Value, const FString& Key)
{
	const float Size = bSmall ? 0.62f : 1.f;
	X = FMath::RoundToFloat(X); Y = FMath::RoundToFloat(Y);
	const FBox2D Box(FVector2D(X, Y), FVector2D(X + 62 * Size * Unit, Y + 64 * Size * Unit));
	float Mx = 0, My = 0;
	APlayerController* PC = GetOwningPlayerController();
	const bool bOver = PC->GetMousePosition(Mx, My) && Box.IsInside(FVector2D(Mx, My));
	const art::Press State = !bCan ? art::Press::Off : bOn ? art::Press::On : bOver && PC->IsInputKeyDown(EKeys::LeftMouseButton) ? art::Press::Down : bOver ? art::Press::Over : art::Press::Normal;
	const FBarLook& Look = BarLook(Scene, int32(State), bSmall, Unit);
	if (Look.Picture)
	{
		const float Px = X - FMath::RoundToFloat(Look.X), Py = Y - FMath::RoundToFloat(Look.Y);
		DrawTexture(Look.Picture, Px, Py, Look.Wide, Look.High, 0, 0, 1, 1, FLinearColor::White, BLEND_Translucent);
		Icon(Which, Px + Look.IconX, Py + Look.IconY, Look.IconSide, bCan ? 1 : 0.42f, !GRvTaste.dark);
		if (!Key.IsEmpty()) WriteText(Key, GRvInks.Ink, Px + Look.KeyX, Py + Look.KeyY - 2 * Unit, GEngine->GetMediumFont(), Unit * 0.8f);
	}
	if (bOver) TipFor(Tip);
	if (bCan && P) P->Buttons.Add({Box, Act, Value});
	return Box;
}

void ARvHud::Ledge(float X, float Y, float Long, float Unit, float Size)
{
	const FBarLook& Look = BarLook(1000 + FMath::RoundToInt(Long / Unit) + 22, 0, false, Unit);
	if (Look.Picture) DrawTexture(Look.Picture, FMath::RoundToFloat(X - 11 * Unit) - Look.X, FMath::RoundToFloat(Y + 47 * Size * Unit) - Look.Y, Look.Wide, Look.High, 0, 0, 1, 1, FLinearColor::White, BLEND_Translucent);
}

/** A small button of the bar at the top. */
void ARvHud::TopButton(ARvPlayer& P, int32 Scene, int32 Which, const FString& Tip, float& X, float Y, float S, ERvAct Act, int32 Value, bool bOn, bool bCan)
{
	SceneButton(&P, Scene, Which, Tip, X, Y, S, true, bOn, bCan, Act, Value);
	X += FMath::RoundToFloat(41 * S);
}

int32 RvIconNumber(const char* Name);

void ARvHud::DrawBar(const ARvPlayer& P, float S)
{
	static const rvui::Deed Deeds[] = {rvui::Deed::Raise, rvui::Deed::Lower, rvui::Deed::Smooth, rvui::Deed::Flatten, rvui::Deed::Road, rvui::Deed::Track, rvui::Deed::Station, rvui::Deed::Depot, rvui::Deed::Signal, rvui::Deed::Train, rvui::Deed::Remove, rvui::Deed::Undo};
	const TCHAR* Names[] = {TEXT("Raise"), TEXT("Lower"), TEXT("Smooth"), TEXT("Flatten"), TEXT("Road"), TEXT("Track"), TEXT("Station"), TEXT("Depot"), TEXT("Signals"), TEXT("Trains"), TEXT("Remove"), TEXT("Undo")};
	static const art::Icon Pictures[] = {art::Icon::Raise, art::Icon::Lower, art::Icon::Smooth, art::Icon::Flatten, art::Icon::Street, art::Icon::Track, art::Icon::Station, art::Icon::Depot, art::Icon::Signal, art::Icon::Train, art::Icon::Remove, art::Icon::Undo};
	static const art::Scene Scenes[] = {art::Scene::Land, art::Scene::Land, art::Scene::Land, art::Scene::Land, art::Scene::Ways, art::Scene::Ways, art::Scene::Town, art::Scene::Town, art::Scene::Rails, art::Scene::Rails, art::Scene::Earth, art::Scene::Earth};
	UFont* Font = GEngine->GetMediumFont();
	const FVector2D Screen(Canvas->ClipX, Canvas->ClipY);
	const float Unit = FMath::Min(Screen.Y / 1080, Screen.X / 1420);
	const bool bStart = P.World->Evening->Now.bMenu; // No bars there, only what the game has to say.
	const FBox2D First = ARvPlayer::BarButton(RvOldTools() ? int32(RvRaise) : int32(RvTrain), Screen), Last = ARvPlayer::BarButton(RvTools - 1, Screen);
	/* In a cab these buttons would cover the steering wheel. They are back after "Get out", and the keys of the tools also get out. */
	const bool bDrives = P.IsDriving();
	if (!bStart && !bDrives)
	{
		Ledge(First.Min.X, First.Min.Y, Last.Max.X - First.Min.X, Unit, 1);
		/* One bar for each kind of transport, as a small window that stays open while the player builds. */
		static const art::Scene BarScenes[] = {art::Scene::Rails, art::Scene::Ways, art::Scene::Streets, art::Scene::Water, art::Scene::Air, art::Scene::Land};
		const std::vector<rvui::BarLook>& All = rvui::Bars();
		const int32 Count = FMath::Min(int32(All.size()), 6);
		const float Step = 66 * Unit, Long = Count * Step - 4 * Unit;
		const bool bAbove = First.Min.X - Long - 22 * Unit < 6 * Unit;
		float Bx = bAbove ? First.Min.X : First.Min.X - Long - 22 * Unit;
		const float By = bAbove ? First.Min.Y - 78 * Unit : First.Min.Y;
		BarsLeft = FMath::Min(Bx, First.Min.X) - 11 * Unit;
		Ledge(Bx, By, Long, Unit, 1);
		for (int32 i = 0; i < Count; i++, Bx += Step)
			SceneButton(const_cast<ARvPlayer*>(&P), int32(BarScenes[i]), FMath::Max(0, RvIconNumber(All[i].icon)), RvSay(UTF8_TO_TCHAR(All[i].name)) + TEXT(": ") + RvSay(UTF8_TO_TCHAR(All[i].tip)), Bx, By, Unit, false, P.Bench.bar.window == All[i].bar, true, ERvAct::Bar, i);
	}
	for (int32 i = 1; i < RvTools && !bStart && !bDrives; i++)
	{
		const FBox2D B = ARvPlayer::BarButton(i, Screen);
		if (!B.bIsValid) continue;
		const FString Key = RvKeyText(Deeds[i - 1]);
		SceneButton(nullptr, int32(Scenes[i - 1]), int32(Pictures[i - 1]), RvWithKey(Names[i - 1], Deeds[i - 1]), B.Min.X, B.Min.Y, Unit, false, P.Tool == i || (i == RvTrain && P.Shows(rvui::Window::Fleet)), true, ERvAct::Close, 0, Key.Len() < 3 ? Key : FString());
	}
	const TCHAR* Hints[] = {TEXT(""), TEXT("Hold the left mouse button. Ctrl + wheel: size"), TEXT("Hold the left mouse button. Ctrl + wheel: size"), TEXT("Hold the left mouse button. Ctrl + wheel: size"), TEXT("Hold the left mouse button. Ctrl + wheel: size"),
		TEXT("Click where the road starts, then click on. Right click: ready"), TEXT("Click where the track starts, then click on. Right click: ready"), TEXT("Point at your track, or at open land, and click"), TEXT("Click on the end of a track"), TEXT("Click beside a track, or pull along it for a row"), P.World->Now().Map ? TEXT("Click on a train or a depot, or choose one in the list") : TEXT("Click on a track to put your train there"), TEXT("Click on a road, a track, a platform, a depot or a house")};
	FString Text = P.MessageTime > 0 ? P.Message : bStart ? FString() : FString(Hints[P.Tool]);
	if (Text.IsEmpty()) return;
	float W = 0, H = 0;
	GetTextSize(Text, W, H, Font, S * 1.1f);
	const float X = (Canvas->ClipX - W) / 2, Y = Canvas->ClipY - (bStart ? 8 : bDrives ? 40 : 112) * S - (bStart ? H : 0);
	if (P.MessageTime > 0 && P.MessageFace)
	{
		/* The manager who does not want it, with the name of the company below the words. */
		const float Wide = 56 * S, High = Wide * 1.25f, From = Y + H + 8 * S - High;
		float Nw = 0, Nh = 0;
		GetTextSize(RvAsIs(P.MessageFrom), Nw, Nh, Font, S * 0.95f);
		const float All = FMath::Max(W, Nw), Left = (Canvas->ClipX - All) / 2 + Wide / 2;
		PaperBox(Left - Wide - 22 * S, From - 8 * S, All + Wide + 38 * S, High + 16 * S, 0, true);
		DrawFace(*P.MessageFace, Left - Wide - 12 * S, From, Wide);
		WriteText(Text, Pale, Left, From + 10 * S, Font, S * 1.1f);
		WriteText(RvAsIs(P.MessageFrom), Soft, Left, From + 36 * S, Font, S * 0.95f);
		return;
	}
	PaperBox(X - 14 * S, Y - 6 * S, W + 28 * S, H + 12 * S, 0, P.MessageTime > 0 && !P.bGoodNews);
	WriteText(Text, Pale, X, Y, Font, S * 1.1f);
	/* It was refused: the page about this tool is one click away. */
	if (float Bx = X + W + 20 * S; P.MessageTime > 0 && !P.bGoodNews && (P.Bench.hand || P.bHand)) Button(const_cast<ARvPlayer&>(P), TEXT("?"), Bx, Y - 2 * S, S, ERvAct::Show, int32(rvui::Window::Help), false, true);
}

/** The money and the date, at the top. */
void ARvHud::DrawCompany(const ARvPlayer& P, float S)
{
	const FRvMoment& Now = P.World->Now();
	UFont* Font = GEngine->GetMediumFont();
	const FString Money = RvOwn(FString(Now.Cash <= -100 ? TEXT("- $ ") : TEXT("$ ")) + UTF8_TO_TCHAR(MoneyText(FMath::Abs(Now.Cash)).c_str())), Date = RvOwn(UTF8_TO_TCHAR(TextOf(Now.Date).c_str()));
	FString Loan = Now.Loan ? RvOwn(TEXT("loan $ ") + FString(UTF8_TO_TCHAR(MoneyText(Now.Loan).c_str()))) : FString();
	if (Now.bUnlimited) Loan += TEXT("   ") + RvSay(TEXT("no limit"));
	float W[3], H = 0;
	GetTextSize(Money, W[0], H, Font, 1.35f * S);
	GetTextSize(Loan, W[1], H, Font, S);
	GetTextSize(Date, W[2], H, Font, 1.1f * S);
	const float Gap = 22 * S, All = W[0] + W[1] + W[2] + 4 * Gap;
	float X = (Canvas->ClipX - All) / 2;
	const float Y = 14 * S;
	PaperBox(X, Y, All, 38 * S);
	MoneyHalf = All / 2; // The small buttons stand at both sides of it.
	WriteText(Money, Now.Cash < 0 ? GRvInks.Bad : Gold, X + Gap, Y + 8 * S, Font, 1.35f * S);
	X += W[0] + 2 * Gap;
	WriteText(Loan, Soft, X, Y + 12 * S, Font, S);
	X += W[1] + Gap;
	WriteText(Date, Pale, X, Y + 10 * S, Font, 1.1f * S);
}

void ARvHud::DrawHUD()
{
	Super::DrawHUD();
	auto* P = Cast<ARvPlayer>(GetOwningPawn());
	if (!P || !P->World || !Canvas) return;
	const float S = Canvas->ClipY / 1080;
	FRvSlow Slow(TEXT("drawing of the windows"));
	const FRvSpend Spend(rvui::Cost::Windows);
	BeginPaper(S); Slow.Part(TEXT("begins"));
	DrawAll(*P, S); Slow.Part(TEXT("windows"));
	DrawOpening(*P, S); Slow.Part(TEXT("loading picture"));
	EndPaper(); Slow.Part(TEXT("ends"));
}

/** The loading picture, over everything: while a world is made or read, and while it gets ready behind it. Then it fades into the world. See Docs/opening.md. */
void ARvHud::DrawOpening(const ARvPlayer& P, float S)
{
	/* Another world brings another HUD in the middle of the way, so these stay. */
	static double Seen = 1, Done = 0, Began = FPlatformTime::Seconds(), Was = Began;
	static uint32 Tip = FPlatformTime::Cycles();
	const FRvEveningNow& Evening = P.World->Evening->Now;
	const bool bMakes = P.World->IsGone() || Evening.bCovers, bHere = bMakes || P.bLoading || P.OpeningInTest >= 0;
	const double Now = FPlatformTime::Seconds(), Past = FMath::Min(Now - Was, 0.1);
	Was = Now;
	if (bHere && Seen <= 0.5) { Done = 0; Began = Now; Tip++; }
	Seen = FMath::Clamp(Seen + Past * (bHere ? 4.0 : -0.9), 0.0, 1.0);
	if (!bHere && (P.bTest || P.bKeys || P.World->Evening->IsPosing())) Seen = Covered = 0; // Never over a picture of a check, or of a saved game.
	if (Seen <= 0 && Covered <= 0) return;
	Covered = float(Seen); // The last time it is 0 here, with only the logo: from the next picture on the menu draws that.
	const bool bLeads = !bHere && P.bMenu && LogoAt.bIsValid;
	/* One ride for both halves. The train glides, and never goes back. */
	const double Aim = P.OpeningInTest >= 0 ? P.OpeningInTest : bMakes ? FMath::Clamp(Evening.Done, 0.0, 1.0) / 2 : P.bLoading ? 0.5 + P.Loaded / 2 : 1.0;
	Done += FMath::Max(0.0, Aim - Done) * (1 - FMath::Exp(-3 * Past));
	const bool bDark = GRvInks.bDark;
	const float Alpha = float(Seen);
	FLinearColor Sky = FLinearColor::FromSRGBColor(bDark ? FColor(42, 58, 88) : FColor(185, 219, 216)), Ridden = FLinearColor::FromSRGBColor(FColor(240, 179, 71)); // The sky: until the picture is read.
	Sky.A = Ridden.A = Alpha;
	bool bComes = false;
	for (const rvui::OpeningPiece& Each : rvui::OpeningScene(Canvas->ClipX / S, Done, Now - Began, bDark))
	{
		const float X = float(Each.x) * S, Y = float(Each.y) * S, W = float(Each.w) * S, H = float(Each.h) * S;
		if (!*Each.picture) { DrawRect(Ridden, X, Y, W, H); continue; }
		UTexture2D* Picture = Choice(Each.picture, bComes, int32(W));
		if (Picture && bLeads && !FCStringAnsi::Strcmp(Each.picture, "riverfold-logo"))
		{
			/* It glides to its place in the menu. */
			const double Way = FMath::SmoothStep(0.0, 1.0, 1 - Seen);
			const FVector2D A = FMath::Lerp(FVector2D(X, Y), LogoAt.Min, Way), B = FMath::Lerp(FVector2D(X + W, Y + H), LogoAt.Max, Way);
			DrawTexture(Picture, A.X, A.Y, B.X - A.X, B.Y - A.Y, 0, 0, 1, 1, FLinearColor::White, BLEND_Translucent);
			continue;
		}
		if (Picture) DrawTexture(Picture, X, Y, W, H, 0, 0, 1, 1, FLinearColor(1, 1, 1, Alpha * float(Each.alpha)), BLEND_Translucent);
		else if (Each.w > 2000) DrawRect(Sky, 0, 0, Canvas->ClipX, Canvas->ClipY);
	}
	/* What takes long gets its reason. */
	const char* Doing = "Loading the game";
	if (!bMakes && P.Loaded >= 1 && GRvTaste.display.choose) Doing = "Looking which quality your computer can show. You can change it in the settings.";
	else if (!bMakes && P.ProgramsWait > 2 && P.ProgramsLeft) Doing = "Your graphics card gets ready. This takes longer the first time, and after an update.";
	const std::vector<rvui::OpeningTip>& Tips = rvui::OpeningTips();
	const rvui::Page Card = rvui::OpeningCard(Tips[(Tip + uint32((Now - Began) / 10)) % Tips.size()], bMakes && !Evening.Text.IsEmpty() ? std::string(TCHAR_TO_UTF8(*Evening.Text)) : std::string(Doing), Evening.bCovers && !P.World->IsGone() ? "(Escape: stop)" : "", Done, PaperLook(), Look->Atlas);
	DrawSmall(Card, float(Canvas->ClipX - Card.wide * Look->Unit) / 2, float(Canvas->ClipY - 42 * S - Card.high * Look->Unit), FLinearColor(1, 1, 1, Alpha));
}

void ARvHud::DrawAll(ARvPlayer& Player, float S)
{
	ARvPlayer* const P = &Player;
	const FRvEveningNow& Evening = P->World->Evening->Now;
	const bool bGone = P->World->IsGone() || Evening.bCovers;
	if (bGone || P->bLoading)
	{
		/* Below the loading picture, so nobody sees it: thick lines and whole pictures. The engine makes nothing early for flat drawing. */
		if (P->bLoading)
		{
			AHUD::DrawLine(10, 10, 60, 40, Gold, 3 * S);
			AHUD::DrawLine(10, 10, 60, 40, Gold, 0);
			if (UTexture2D* Any = IconTexture[0]) for (const EBlendMode Mode : {BLEND_Translucent, BLEND_Opaque}) DrawTexture(Any, 10, 10, 40, 40, 0, 0, 1, 1, FLinearColor::White, Mode);
		}
		return;
	}
	if (P->World->Evening->IsPosing()) return; // This frame is a picture for the list of saved games.
	P->Buttons.Reset();
	P->Window = FBox2D(ForceInit);
	if (P->bTest && !P->bShowPanels) return;
	const bool bAlone = DrawEyes(*P, S);
	if (P->bHidden != bWasHidden) { bWasHidden = P->bHidden; HiddenSince = FPlatformTime::Seconds(); }
	if (P->bHidden && !bAlone && !P->bTest && FPlatformTime::Seconds() - HiddenSince < 5) // Not over the pictures of a check.
	{
		const FString Way = TEXT("Escape: the windows come back");
		float Tw = 0, Th = 0;
		GetTextSize(Way, Tw, Th, GEngine->GetMediumFont(), S);
		PaperBox((Canvas->ClipX - Tw) / 2 - 14 * S, 14 * S, Tw + 28 * S, Th + 14 * S);
		WriteText(Way, Pale, (Canvas->ClipX - Tw) / 2, 21 * S, GEngine->GetMediumFont(), S);
	}
	if (P->bHidden || bAlone) { P->UiActs.clear(); P->UiNeeds.clear(); P->UiNeedsOn.clear(); P->UiSpots.Reset(); P->UiOver = -1; return; } // Only the land.
	/* Behind the main menu there is only the land: the bars of a game come with the game. */
	const bool bStart = Evening.bMenu, bAsks = !RvAgreed();
	if (bStart || bAsks) DrawStart(*P, S);
	if (bAsks) return; // Nothing else before the player accepted that text.
	if (!bStart)
	{
		DrawNames(*P, S);
		DrawFloats(*P, S);
		if (!P->HasHand() && (P->Tool == RvDrawRoad || P->Tool == RvDrawTrack)) for (const rvui::Mark& M : P->Tip.marks) DrawMark(*P, M, S);
		DrawPointed(*P, S);
		if (P->Tool >= RvRaise && P->Tool <= RvFlatten && P->bHasPoint) Ring(*P, P->Point, P->Radius, Warm, 2 * S, true);
		if (P->Tool == RvDrawRoad || P->Tool == RvDrawTrack) DrawLine(*P, S);
		if (P->Tool == RvStation || P->Tool == RvDepot || P->Tool == RvSignal) DrawRails(*P, S);
		if (P->Tool == RvRemove && P->World->Now().Rails)
			if (const auto D = P->World->Now().Rails->depots.find(P->Target.depot); D != P->World->Now().Rails->depots.end()) Ring(*P, FVector(D->second.p.x + D->second.in.x * 12, D->second.p.y + D->second.in.y * 12, D->second.p.z), 14, Red, 3 * S, true);
		if (P->Tool == RvRemove && P->World->Now().Layout)
			if (const auto L = P->World->Now().Layout->slabs.find(P->Target.platform); L != P->World->Now().Layout->slabs.end()) for (double s = 0; s <= L->second.Length(); s += 12) { const Vec3 At = L->second.At(s); Ring(*P, FVector(At.x, At.y, At.z), 4, Red, 2 * S, false); }
		if (P->Tool == RvRemove && P->Target.house >= 0 && P->Target.house < int32(P->World->Now().Houses->size()))
		{
			const House& H = (*P->World->Now().Houses)[P->Target.house];
			Ring(*P, FVector(H.p.x, H.p.y, H.p.z), 9, Red, 3 * S, true);
		}
		if (P->Tool == RvRemove && P->Target.building && P->World->Now().Homes)
			if (const BuildingPtr H = P->World->Now().Homes->Find(P->Target.building, {P->Point.X, P->Point.Y})) Ring(*P, FVector(H->p.x, H->p.y, H->p.z), FMath::Max(H->width, H->depth) * 0.6, Red, 3 * S, true);
		DrawFirst(*P, S);
		DrawMedal(*P, S);
		if (P->World->Now().Map) DrawCompany(*P, S);
	}
	DrawBar(*P, S);
	if (!bStart || Evening.bSaving) DrawTicker(*P, S); else P->TickerBox = FBox2D(ForceInit);
	if (P->Sheet) DrawSheet(*P, S);
	if (!bStart) DrawMenu(*P, S);
	DrawUi(*P, S);
	if (!bStart) DrawFirstLight(*P, S);
	DrawMusic(*P, S);
	DrawCameras(*P, S);
	DrawChart(*P, S);
	DrawPaper(*P, S);
	DrawLoad(*P, S);
	DrawConsole(*P, S);
	/* A small sign while something is loaded beside the game. "Saving" stands in the line at the lower edge. */
	if (const FString Busy = !Evening.Text.IsEmpty() ? Evening.Text : !Evening.Waits.IsEmpty() ? Evening.Waits : Evening.Unread ? FString::Printf(TEXT("%d new in the chat"), Evening.Unread) : FString(); !Busy.IsEmpty())
	{
		float Tw = 0, Th = 0;
		GetTextSize(Busy, Tw, Th, GEngine->GetMediumFont(), S);
		PaperBox(Canvas->ClipX - Tw - 40 * S, 60 * S, Tw + 26 * S, Th + 12 * S);
		if (Evening.Text.IsEmpty() && Evening.Waits.IsEmpty()) P->Buttons.Add({FBox2D(FVector2D(Canvas->ClipX - Tw - 40 * S, 60 * S), FVector2D(Canvas->ClipX - 14 * S, 72 * S + Th)), ERvAct::Show, int32(rvui::Window::Chat)});
		WriteText(Busy, Pale, Canvas->ClipX - Tw - 27 * S, 66 * S, GEngine->GetMediumFont(), S);
	}
	if (!P->bTest && !P->HasHand()) DrawTip(*P, P->Tip, S);
	/* The words for the picture under the mouse, after a short wait. */
	if (TipNow != TipWas) { TipWas = TipNow; TipSince = FPlatformTime::Seconds(); }
	static const bool bTipsAtOnce = FParse::Param(FCommandLine::Get(), TEXT("RvTips"));
	if (!TipNow.IsEmpty() && (bTipsAtOnce || FPlatformTime::Seconds() - TipSince > GRvTaste.tip_wait / 1000.0))
	{
		if (Look) DrawWordsAtMouse(rvui::TipPage(TCHAR_TO_UTF8(*RvBare(TipNow)), PaperLook(), Look->Atlas), 14 * S, 24 * S);
	}
	TipNow.Reset();

	UFont* Font = GEngine->GetMediumFont();
	double Sum = 0, Worst = 0;
	for (float Ms : P->Recent) { Sum += Ms; Worst = FMath::Max(Worst, double(Ms)); }
	if ((GRvTaste.display.meter && !bStart) || P->bTest) // In the main menu only for the checks.
	{
		PaperBox(14 * S, 14 * S, 270 * S, 30 * S);
		WriteText(FString::Printf(TEXT("%.0f fps   longest %.0f ms   Lumen %s"), P->Recent.Num() * 1000 / FMath::Max(1.0, Sum), Worst, P->World->IsLumenOn() ? TEXT("on") : TEXT("off")), Pale, 22 * S, 20 * S, Font, S);
	}
	if (P->bCredits)
	{
		/* Their licences ask that they are named in the game. */
		static const TCHAR* const Names[] = {
#include "RvCredits.inl"
		};
		const int32 Tunes = int32(Songs().size());
		float Longest = 0, Tall = 0; // As wide as the longest line, so that every name is there as a whole.
		for (const TCHAR* Name : Names) { float W = 0; GetTextSize(Name, W, Tall, Font, S); Longest = FMath::Max(Longest, W); }
		const float Wide = FMath::Max(1010 * S, Longest + 28 * S), High = (74 + UE_ARRAY_COUNT(Names) * 20 + 42 + Tunes * 20 + 108) * S, X = FMath::Max(0.f, (Canvas->ClipX - Wide) / 2), Y = (Canvas->ClipY - High) / 2;
		PaperBox(X, Y, Wide, High);
		P->Buttons.Add({FBox2D(FVector2D(X, Y), FVector2D(X + Wide, Y + High)), ERvAct::Ui, -1000000 - RV_PANES}); // A click here is not for what lies below.
		float Shut = X + Wide - 32 * S;
		Button(*P, TEXT("x"), Shut, Y + 8 * S, S, ERvAct::Menu, 13, false, true);
		WriteText(TEXT("Sounds in Riverfold"), Pale, X + 14 * S, Y + 10 * S, Font, S * 1.2f);
		{
			float Tw = 0;
			GetTextSize(TEXT("Before you play"), Tw, Tall, Font, S);
			float Bx = X + Wide - 56 * S - Tw;
			Button(*P, TEXT("Before you play"), Bx, Y + 8 * S, S, ERvAct::Menu, 22, P->bTerms, true);
		}
		WriteText(TEXT("These recordings by others were cut, made even in loudness, turned into loops and mixed for the game."), Pale, X + 14 * S, Y + 38 * S, Font, S);
		for (int32 i = 0; i < UE_ARRAY_COUNT(Names); i++) WriteText(Names[i], Pale, X + 14 * S, Y + (62 + i * 20) * S, Font, S);
		const float My = Y + (74 + UE_ARRAY_COUNT(Names) * 20) * S;
		WriteText(TEXT("Music in Riverfold"), Pale, X + 14 * S, My, Font, S * 1.2f);
		for (int32 i = 0; i < Tunes; i++)
		{
			const Song& T = Songs()[i];
			WriteText(FString::Printf(TEXT("\"%s\" by %s, %s, %s"), UTF8_TO_TCHAR(T.title), UTF8_TO_TCHAR(T.maker), UTF8_TO_TCHAR(T.license), UTF8_TO_TCHAR(T.link)), Pale, X + 14 * S, My + (30 + i * 20) * S, Font, S);
		}
		WriteText(TEXT("Letters: Nunito by The Nunito Project Authors and Bevan by The Bevan Project Authors, SIL Open Font License 1.1, https://github.com/googlefonts"), Pale, X + 14 * S, My + (36 + Tunes * 20) * S, Font, S);
		WriteText(TEXT("Encryption between players: Monocypher by Loup Vaillant, Michael Savage and Fabio Scotoni, in the public domain (CC0 1.0), https://monocypher.org"), Pale, X + 14 * S, My + (56 + Tunes * 20) * S, Font, S);
		WriteText(TEXT("Names of towns: a selection from GeoNames, https://www.geonames.org, CC BY 4.0, https://creativecommons.org/licenses/by/4.0"), Pale, X + 14 * S, My + (76 + Tunes * 20) * S, Font, S);
		/* Word for word as Epic asks in its terms for Unreal ("Proprietary Notices and Attribution"), in every language. The year: that of the version. */
		static const TCHAR* const Engine[] = {
			TEXT("Riverfold uses Unreal\u00AE Engine. Unreal\u00AE is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere."),
			TEXT("Unreal\u00AE Engine, Copyright 1998 \u2013 2027, Epic Games, Inc. All rights reserved."),
		};
		for (int32 i = 0; i < 2; i++) WriteText(Engine[i], Pale, X + 14 * S, My + (96 + (i + Tunes) * 20) * S, Font, S);
		if (P->bTerms && Look)
		{
			P->Buttons.Add({FBox2D(FVector2D::ZeroVector, FVector2D(Canvas->ClipX, Canvas->ClipY)), ERvAct::Ui, -1000000 - RV_PANES}); // First this.
			auto Make = [&](const rvui::PageLook& As) { return rvui::TermsPage(false, As, Look->Atlas); };
			const rvui::Page Is = Make(PaperLook());
			DrawChoices(*P, Make, PaperLook(), FMath::RoundToDouble((Canvas->ClipX - Is.wide * Look->Unit) / 2), FMath::RoundToDouble((Canvas->ClipY - Is.high * Look->Unit) / 2));
		}
		return;
	}
	if (!P->bHelp || P->Window.bIsValid) return;
	DrawHelp(*P, S);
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
