/* The keys, the camera under the keys and the mouse, and dragging in windows. All that a key does stands in the table of rvui::Keyboard, and the
   player can change it in the window Keys: see Docs/keys.md and Docs/likes.md. Only the left button, the wheel, Escape and Ctrl are asked for elsewhere. */
#include "RvPaper.h"
#include "RvWorld.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "UnrealClient.h"
#include "rvart/icon.h"
#include "rvui/frames.h"
#include "rvui/game.h"
#include "rvui/keys.h"
#include "rvui/likes.h"
#include "rvui/makers.h"
#include "rvui/mouse.h"
#include <algorithm>
#include <cstring>

using rvui::Deed;

namespace
{
	const FLinearColor &KeyInk = GRvInks.Ink, &KeyGold = GRvInks.Gold, &KeyGood = GRvInks.Good, &KeyBad = GRvInks.Bad; // On paper: see RvPaper.h.
	FString Words(const std::string& Text) { return FString(UTF8_TO_TCHAR(Text.c_str())); }

	/** Keys by name, and the same ones for the engine. Made again only when the names change. */
	struct FNamed
	{
		std::vector<std::string> Names;
		TArray<FKey> Keys;
		std::vector<std::string> Down(const APlayerController* PC, const std::vector<std::string>& Wanted)
		{
			if (Names != Wanted)
			{
				Names = Wanted;
				Keys.Reset();
				for (const std::string& Name : Names) Keys.Add(FKey(FName(UTF8_TO_TCHAR(Name.c_str()))));
			}
			std::vector<std::string> Out;
			for (int32 i = 0; i < Keys.Num(); i++) if (PC->IsInputKeyDown(Keys[i]) || PC->WasInputKeyJustPressed(Keys[i])) Out.push_back(Names[i]); // Also one that came up again within this frame.
			return Out;
		}
	};
	struct FLook { FVector Focus = FVector::ZeroVector; double Distance = 700, Yaw = 0, Pitch = -35; };
}

struct FRvKeys
{
	rvui::Keyboard Board;
	rvui::Keyboard::Now Now;
	FNamed Watched, All;
	rvui::EdgeScroll Edge;
	TOptional<FLook> Places[4];              ///< That the player remembered.
	TOptional<FLook> Before;                 ///< Before it looked straight down.

	/* The right or the middle button. */
	rvui::Pull Pull = rvui::Pull::Turn;
	bool bRight = false, bGrab = false;
	FVector Grab = FVector::ZeroVector;      ///< The point of the land that hangs on the mouse.

	/* What was picked up in a window. */
	TOptional<rvui::Load> Load;
	TOptional<ARvPlayer::FUiAct> Click;      ///< What the press does when the mouse does not move.
	FVector2D From = FVector2D::ZeroVector;
	bool bMoves = false;
	int32 Slot = -1, On = -1;                ///< The windows: where it came from, and the one below the mouse.
	rvui::Spot Spot;
	rvui::Landing Landing;
	double Wait = 0, Turn = 0;
};

/* ---------------------------------------------------------------- The settings file */

/** Tests must not depend on what the player likes, and must not change it. */
static bool Testing()
{
	static const bool bIs = [] { FString Name; const TCHAR* Line = FCommandLine::Get(); return FParse::Param(Line, TEXT("RvKeys")) || FParse::Param(Line, TEXT("RvShots")) || FParse::Value(Line, TEXT("RvTest="), Name); }();
	return bIs;
}
/** Any text on one line of the settings file, without signs that mean something there. */
FString RvPacked(const std::string& Text)
{
	std::string Out;
	for (const char Letter : Text)
	{
		const uint8 C = uint8(Letter);
		if ((C >= 'a' && C <= 'z') || (C >= 'A' && C <= 'Z') || (C >= '0' && C <= '9') || C == '-' || C == '.') { Out += Letter; continue; }
		Out += '_'; Out += "0123456789abcdef"[C >> 4]; Out += "0123456789abcdef"[C & 15];
	}
	return Words(Out);
}
std::string RvUnpacked(const FString& Text)
{
	const std::string In = TCHAR_TO_UTF8(*Text);
	auto Digit = [](char C) { return C >= '0' && C <= '9' ? C - '0' : C >= 'a' && C <= 'f' ? C - 'a' + 10 : -1; };
	std::string Out;
	for (size_t i = 0; i < In.size(); i++)
	{
		if (In[i] != '_') { Out += In[i]; continue; }
		if (i + 2 >= In.size() || Digit(In[i + 1]) < 0 || Digit(In[i + 2]) < 0) break; // Damaged: the rest stays as usual.
		Out += char(Digit(In[i + 1]) << 4 | Digit(In[i + 2]));
		i += 2;
	}
	return Out;
}
rvui::Frames GRvFrames;
/** The keys, and what the player likes about orders, the mouse, texts and windows. RvKeepLoud calls it, so it goes with the volumes. */
void RvKeepLikes(bool bWrite)
{
	RvKeepShelf(bWrite, Testing());
	if (!bWrite) RvReadKept();
	if (Testing())
	{
		/* Only -RvChecks keeps the keys, under a name of its own: its second start looks whether they are still there. */
		if (!ARvPlayer::TestsChecks()) return;
		if (bWrite) GConfig->SetString(TEXT("RiverfoldChecks"), TEXT("Keys"), *RvPacked(rvui::TextOfKeys(GRvTaste)), GGameUserSettingsIni);
		else if (FString Text; GConfig->GetString(TEXT("RiverfoldChecks"), TEXT("Keys"), Text, GGameUserSettingsIni)) rvui::ReadKeys(GRvTaste, RvUnpacked(Text));
		return;
	}
	if (bWrite)
	{
		GConfig->SetString(TEXT("Riverfold"), TEXT("Keys"), *RvPacked(rvui::TextOfKeys(GRvTaste)), GGameUserSettingsIni);
		GConfig->SetString(TEXT("Riverfold"), TEXT("Likes"), *RvPacked(rvui::TextOfLikes(GRvTaste)), GGameUserSettingsIni);
		GConfig->SetBool(TEXT("Riverfold"), TEXT("Speed"), GRvTaste.display.meter, GGameUserSettingsIni);
		GConfig->SetString(TEXT("Riverfold"), TEXT("Frames"), *RvPacked(GRvFrames.Text()), GGameUserSettingsIni);
		/* What can be seen through, near the mouse, which names, and dark windows: one digit for each. */
		std::string See;
		for (const auto S : GRvTaste.see) See += char('0' + int(S));
		See += GRvTaste.near_mouse ? '1' : '0';
		for (const bool b : GRvTaste.tags) See += b ? '1' : '0';
		See += GRvTaste.dark ? '1' : '0';
		GConfig->SetString(TEXT("Riverfold"), TEXT("See"), *Words(See), GGameUserSettingsIni);
		return;
	}
	if (FString Text; GConfig->GetString(TEXT("Riverfold"), TEXT("Keys"), Text, GGameUserSettingsIni)) rvui::ReadKeys(GRvTaste, RvUnpacked(Text));
	/* Until 48 the speed stood in the corner for everybody, and the likes only tell what is not as usual. So who has settings without this word played before, and keeps it. */
	if (FString Text; GConfig->GetString(TEXT("Riverfold"), TEXT("Loud0"), Text, GGameUserSettingsIni) && !GConfig->GetString(TEXT("Riverfold"), TEXT("Speed"), Text, GGameUserSettingsIni)) GRvTaste.display.meter = true;
	if (FString Text; GConfig->GetString(TEXT("Riverfold"), TEXT("Likes"), Text, GGameUserSettingsIni)) rvui::ReadLikes(GRvTaste, RvUnpacked(Text));
	else if (!GConfig->GetString(TEXT("Riverfold"), TEXT("Loud0"), Text, GGameUserSettingsIni)) { GRvTaste.display.choose = true; RvFirstTongue(); } // The first start on this computer. Who played before keeps the picture and the language as they were.
	RvRestyle();
	if (FString Text; GConfig->GetString(TEXT("Riverfold"), TEXT("Frames"), Text, GGameUserSettingsIni)) GRvFrames.Read(RvUnpacked(Text));
	RvReadScreen();
	if (FString Text; GConfig->GetString(TEXT("Riverfold"), TEXT("See"), Text, GGameUserSettingsIni))
	{
		const std::string See = TCHAR_TO_UTF8(*Text);
		size_t i = 0;
		if (See.size() != GRvTaste.see.size() + GRvTaste.tags.size() + 2) return; // Of another version, or damaged.
		for (auto& S : GRvTaste.see) S = std::remove_reference_t<decltype(S)>(FMath::Clamp(int32(See[i++] - '0'), 0, 2)); // Solid, glass or hidden.
		GRvTaste.near_mouse = See[i++] == '1';
		for (bool& b : GRvTaste.tags) b = See[i++] == '1';
		GRvTaste.dark = See[i] == '1';
	}
}

/** "K", or what the player chose. Empty: this has no key. */
FString RvKeyText(Deed D)
{
	/* Asked many times in each frame, and it hardly ever changes. */
	static std::map<std::string, std::array<std::string, 2>> Known;
	static TMap<int32, FString> Texts;
	if (Known != GRvTaste.keys) { Known = GRvTaste.keys; Texts.Reset(); }
	if (const FString* Is = Texts.Find(int32(D))) return *Is;
	return Texts.Add(int32(D), Words(rvui::KeyText(GRvTaste, D)));
}
/** "Map (M)" */
FString RvWithKey(const FString& Text, Deed D)
{
	/* First the words, then the key: nobody translates "Map (M)". Spaces at the end stay where they are. */
	const FString Key = RvKeyText(D), Bare = Text.TrimEnd();
	return Key.IsEmpty() ? Text : RvOwn(Bare) + Text.Mid(Bare.Len()) + TEXT(" (") + Key + TEXT(")");
}

/* ---------------------------------------------------------------- Keys */

FRvKeys& ARvPlayer::Hands()
{
	if (!Keys) Keys = MakeShared<FRvKeys>();
	return *Keys;
}
bool ARvPlayer::Held(Deed D) const { return Keys && Keys->Now.Held(D); }
bool ARvPlayer::Dragging() const { return Keys && Keys->Load && Keys->bMoves; }

bool ARvPlayer::AnyKey(const APlayerController* PC)
{
	for (const FKey& K : {EKeys::LeftMouseButton, EKeys::RightMouseButton, EKeys::MiddleMouseButton, EKeys::MouseScrollUp, EKeys::MouseScrollDown, EKeys::Escape}) if (PC->IsInputKeyDown(K) || PC->WasInputKeyJustPressed(K)) return true;
	return !Hands().All.Down(PC, rvui::AllKeys()).empty();
}

/** What is in the hand decides what some of the keys do. */
static uint32 ScopesOf(int32 Tool)
{
	return Tool == RvDrawRoad ? rvui::WITH_ROAD : Tool == RvDrawTrack ? rvui::WITH_TRACK : Tool >= RvRaise && Tool <= RvFlatten ? rvui::WITH_BRUSH : rvui::WITH_NOTHING;
}
/* The tools for stations, depots and signals still have letters of their own. They go with those tools when the ones of the library Ui take their
 * place (group 3 of Docs/connect.md). Until then such a letter works for nothing else while the tool is in the hand. */
static bool HasLetters(int32 Tool) { return Tool == RvStation || Tool == RvDepot || Tool == RvSignal; }
static bool HasCommand(const APlayerController* PC) { return PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::RightControl) || PC->IsInputKeyDown(EKeys::LeftAlt) || PC->IsInputKeyDown(EKeys::RightAlt); }
bool ARvPlayer::ToolKey(const APlayerController* PC, const FKey& Key) const { return !(bUi && bUiAsked) && !HasCommand(PC) && PC->WasInputKeyJustPressed(Key); }

/** All keys, once in each frame. */
void ARvPlayer::TakeKeys(APlayerController* PC, bool bTyping)
{
	FRvKeys& K = Hands();
	const bool bHere = GEngine->GameViewport && GEngine->GameViewport->Viewport && GEngine->GameViewport->Viewport->HasFocus();
	if (bUiAsked && UiAsked.input.need == rvui::Need::Key)
	{
		/* A window asks for a key: the next one is the answer. Escape closes the question, as always. */
		K.Now = {};
		if (const std::string Code = K.Board.Catch(bHere || Testing() ? K.All.Down(PC, rvui::AllKeys()) : std::vector<std::string>()); !Code.empty()) { UiTyped = Words(Code); GiveUi(-2); }
		return;
	}
	std::vector<std::string> Down;
	if (bHere || Testing()) Down = K.Watched.Down(PC, K.Board.Watch(GRvTaste));
	if (HasLetters(Tool) && !HasCommand(PC)) std::erase_if(Down, [](const std::string& Name) { return Name.size() == 1 && std::strchr("BCFRVXY", Name[0]); });
	K.Now = K.Board.Step(GRvTaste, Down, Bench.hand ? Bench.Scopes() : ScopesOf(Tool), bTyping);
	const std::vector<Deed> New = K.Now.hit;
	for (const Deed D : New) if (!BenchKey(D)) DoDeed(D);
}

/** While a build bar is open, its tools have the first right to a key. */
bool ARvPlayer::BenchKey(Deed D)
{
	if (!Bench.hand && Bench.bar.window == rvui::Window::None && RvOldTools()) return false; // Without the old tools their keys open the bar that has them.
	const rvui::DeedSpec& Spec = rvui::SpecOf(D);
	if (Spec.held) return Bench.hand && Spec.scope != rvui::Scope::Always; // HoldBench does those.
	bool bTaken = false;
	World->WithWorld([&](const rv::World& W) { bTaken = Bench.Key(W, Who(), D); });
	if (bTaken) { SeenKey = 0; SyncBench(); }
	return bTaken;
}
void ARvPlayer::HoldBench(float Delta)
{
	Deed Now = Deed::COUNT;
	if (Bench.hand) for (const Deed D : {Deed::Higher, Deed::Deeper, Deed::Larger, Deed::Smaller}) if (Held(D)) Now = D;
	if (Now == Deed::COUNT) { BenchWait = 1; return; }
	if ((BenchWait += Delta) < 0.12) return;
	BenchWait = 0;
	bool bTaken = false;
	World->WithWorld([&](const rv::World& W) { bTaken = Bench.Key(W, Who(), Now); });
	if (bTaken) { SeenKey = 0; SyncBench(); }
}

/** What a key does once. */
bool ARvPlayer::HasPlace(int32 i) const { return Keys && Keys->Places[i].IsSet(); }

void ARvPlayer::DoDeed(Deed D)
{
	FRvKeys& K = Hands();
	const bool bLand = World->Now().Map != nullptr;
	const int32 Year = World->Now().Date.year;

	static const TPair<Deed, int32> Tools[] = {{Deed::Raise, RvRaise}, {Deed::Lower, RvLower}, {Deed::Smooth, RvSmooth}, {Deed::Flatten, RvFlatten}, {Deed::Road, RvDrawRoad}, {Deed::Track, RvDrawTrack}, {Deed::Station, RvStation}, {Deed::Depot, RvDepot}, {Deed::Signal, RvSignal}, {Deed::Train, RvTrain}, {Deed::Remove, RvRemove}};
	for (const auto& [Which, What] : Tools) if (D == Which && (RvOldTools() || What == RvTrain)) { ChooseTool(Tool == What ? int32(RvLook) : What); return; }

	auto LookNow = [this] { FLook L; L.Focus = WantedFocus; L.Distance = WantedDistance; L.Yaw = WantedYaw; L.Pitch = WantedPitch; return L; };
	auto LookLike = [this](const FLook& L) { WantedFocus = L.Focus; WantedDistance = L.Distance; WantedYaw = Yaw + FMath::Fmod(FMath::Fmod(L.Yaw - Yaw, 360.0) + 540, 360.0) - 180; WantedPitch = L.Pitch; bFollow = false; }; // The short way round.
	switch (D)
	{
		case Deed::Follow: bFollow = !bFollow; return;
		case Deed::Drive:
			if (const rvui::Way Ride = rvui::Way::Ride; IsDriving()) RideAlong(nullptr);
			else if (Chosen) RideAlong(&Ride);
			else Tell(TEXT("Click on a vehicle first"), false);
			return;
		case Deed::Home: WantedFocus = FVector(World->Home().x, World->Home().y, 0); WantedDistance = 700; bFollow = false; return;
		case Deed::NorthUp:
			if (IsDriving()) RideAlong(nullptr);
			if (K.Before && WantedPitch < -88) { FLook Back = *K.Before; Back.Focus = WantedFocus; Back.Distance = WantedDistance; const bool bWas = bFollow; LookLike(Back); bFollow = bWas; K.Before.Reset(); return; }
			K.Before = LookNow();
			WantedYaw = Yaw + FMath::Fmod(FMath::Fmod(90 - Yaw, 360.0) + 540, 360.0) - 180; // Along +y: as the map shows it.
			WantedPitch = -89;
			return;
		case Deed::KeepPlace1: case Deed::KeepPlace2: case Deed::KeepPlace3: case Deed::KeepPlace4:
		{
			const int32 i = int32(D) - int32(Deed::KeepPlace1);
			K.Places[i] = LookNow();
			Tell(FString::Printf(TEXT("Place %d is remembered"), i + 1), true);
			return;
		}
		case Deed::GoPlace1: case Deed::GoPlace2: case Deed::GoPlace3: case Deed::GoPlace4:
		{
			const int32 i = int32(D) - int32(Deed::GoPlace1);
			if (K.Places[i]) LookLike(*K.Places[i]); else Tell(FString::Printf(TEXT("No place %d yet"), i + 1), false);
			return;
		}

		case Deed::Console: ShowConsole(); return;
		case Deed::Inspect: if (bLand && GRvTaste.makers) { rvui::Ask From = Who(); OpenUi(bHasPoint ? rvui::InspectAt(From, {Point.X, Point.Y}) : rvui::InspectOf(From, rvui::Sort::Nothing, 0), -2); } return;
		case Deed::Names: bNames = !bNames; return;
		case Deed::Light: GRvTaste.display.light = !World->IsLumenOn(); if (GRvTaste.display.glow == rvui::Display::Level::Low) GRvTaste.display.glow = rvui::Display::Level::Medium; RvShowScreen(); World->SetLumen(GRvTaste.display.light); RvKeepLoud(true); for (int32 i = 0; i < Panes.Num(); i++) SendUi(i); return;
		case Deed::HideAll: bHidden = !bHidden; return;
		case Deed::Credits: bCredits = !bCredits; return;
		case Deed::Map: if (bLand) ShowMap(!bChart); return;
		case Deed::Player: bMusic = !bMusic; return; // The small player in the corner. Window::Music is the large one.
		case Deed::CloseAll:
			CloseUi(false);
			OpenSheet(RvNoSheet);
			ShowMap(false);
			bCredits = false;
			if (Paper) { Paper.reset(); World->ClosePage(); }
			return;
		case Deed::Here: if (bLand && bHasPoint) { rvui::Ask From; From.company = RvMe(); From.player = RvSeat(); OpenUi(rvui::HereAt(From, {Point.X, Point.Y}), -2); } return; // -2: the tool stays in the hand.

		case Deed::Undo: Undo(); return;
		case Deed::Straight: bStraight = !bStraight; return;
		case Deed::Steady: bSteady = !bSteady; return;
		case Deed::Opens: bOpens = !bOpens; return;
		case Deed::OneWay: bRoadOneWay = !bRoadOneWay; return;
		case Deed::Rails: bRoadRails = !bRoadRails; return;
		case Deed::Bridge:
			/* The next kind of bridge that exists in this year. */
			do Bridge = rv::BridgeKind((int32(Bridge) + 1) % int32(rv::Beyond<rv::BridgeKind>())); while (Bridge != rv::BridgeKind::Auto && rv::SpecOf(Bridge).from > Year);
			return;
		case Deed::Beside:
		{
			/* The next design. Walls and steps wait until the game can draw them. */
			auto Fits = [](const rv::Design& Is) { for (const std::vector<rv::Layer>* Side : {&Is.left, &Is.right}) for (const rv::Layer& L : *Side) if (L.what == rv::Layer::What::Wall || L.what == rv::Layer::What::Steps) return false; return true; };
			do Beside = (Beside + 1) % (int32(rv::OwnDesigns().size()) + 1); while (Beside && !Fits(rv::OwnDesigns()[Beside - 1]));
			return;
		}
		case Deed::NextKind:
			/* The next kind of track or road that exists in this year. After the last road comes a canal. */
			EndChain();
			if (Tool == RvDrawTrack) do RailSort = rv::Rail((int32(RailSort) + 1) % int32(rv::Beyond<rv::Rail>())); while (RailSort != rv::Rail::Plain && (!rv::SpecOf(RailSort).from || rv::SpecOf(RailSort).from > Year));
			else if (bCanal) { bCanal = false; RoadSort = rv::RoadKind::Street; }
			else
			{
				do RoadSort = rv::RoadKind((int32(RoadSort) + 1) % int32(rv::RoadKind::COUNT)); while (RoadSort != rv::RoadKind::Street && rv::SpecOf(RoadSort).from > Year);
				if (RoadSort == rv::RoadKind::Street) bCanal = true;
			}
			return;

		case Deed::Pause: World->SetPace(World->Pace() > 0 ? 0 : 1); return;
		case Deed::Faster: World->SetPace(World->Pace() >= 2 ? 4 : World->Pace() >= 1 ? 2 : 1); return;
		case Deed::Slower: World->SetPace(World->Pace() > 2 ? 2 : 1); return;
		case Deed::Save: PoseThen([](rvui::GameLoop& Game) { Game.QuickSave(); }); return;
		case Deed::Load: World->Loop().QuickLoad(); return;

		case Deed::Chat: if (!World->Evening->Now.bOthers) return; break; // Alone there is nobody to talk with.
		case Deed::Help:
			bHelp = false; // Whoever knows this window does not need the short list any more.
			if (const int32 Is = Panes.IndexOfByPredicate([](const FPane& P) { return P.Ask.window == rvui::Window::Help; }); Is >= 0 && Is == Panes.Num() - 1) ClosePane(Is);
			else if (!bLand || World->Evening->Now.bMenu) ShowShelf(rvui::Window::Help);
			else OpenUi(rvui::HelpHere(Who(), Bench.hand ? &*Bench.hand : bHand ? &Hand : nullptr, FrontUi()), -2); // -2: the tool stays in the hand.
			return;
		case Deed::KeyList: bHelp = false; break;
		default: break;
	}
	/* All others are windows, or the same as a button in one. */
	rvui::Ask From;
	From.company = RvMe(); From.player = RvSeat();
	From.eye = {Focus.X, Focus.Y};
	From.taste = std::make_shared<const rvui::Taste>(GRvTaste);
	if (const std::optional<rvui::Ask> Next = rvui::WindowOf(D, From))
	{
		if (!bLand) return;
		const int32 Is = Panes.IndexOfByPredicate([&](const FPane& P) { return !P.bTool && P.Ask.window == Next->window && P.Ask.kind == Next->kind; });
		if (Is >= 0) ClosePane(Is); else OpenUi(*Next);
	}
	else if (const std::optional<rvui::Act> Act = rvui::ActOf(D, From)) DoUi(*Act);
}

/* ---------------------------------------------------------------- The camera */

/** The keys that are held, and the edge of the screen. */
void ARvPlayer::MoveByKeys(APlayerController* PC, float Delta)
{
	FRvKeys& K = Hands();
	const rvui::Speeds Speeds = rvui::SpeedsOf(GRvTaste.steering);
	const double Closer = double(Held(Deed::Nearer)) - double(Held(Deed::Farther));
	if (Closer != 0) WantedDistance = FMath::Clamp(WantedDistance * FMath::Exp(-1.6 * Closer * FMath::Abs(Speeds.wheel) * Delta), 6.0, 32000.0);
	if (IsDriving()) // All of them turn the head.
	{
		WantedYaw += 75 * Speeds.turn * Delta * (double(Held(Deed::Right) || Held(Deed::TurnRight)) - double(Held(Deed::Left) || Held(Deed::TurnLeft)));
		WantedPitch += 45 * Speeds.tilt * Delta * (double(Held(Deed::Forward)) - double(Held(Deed::Back)));
		return;
	}
	const FRotator Flat(0, Yaw, 0);
	const FVector Ahead = Flat.Vector(), Right = FRotationMatrix(Flat).GetScaledAxis(EAxis::Y);
	FVector Go = FVector::ZeroVector;
	if (Held(Deed::Forward)) Go += Ahead;
	if (Held(Deed::Back)) Go -= Ahead;
	if (Held(Deed::Right)) Go += Right;
	if (Held(Deed::Left)) Go -= Right;
	Go = Go.GetSafeNormal();
	double X = 0, Y = 0;
	if (FViewport* Seen = GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr; Seen && !Testing())
	{
		const bool bMouse = PC->GetMousePosition(X, Y) && Seen->HasFocus();
		const FIntPoint Size = Seen->GetSizeXY();
		const bool bBusy = bMenu || !bMouse || bDragging || UiDrag >= 0 || PC->IsInputKeyDown(EKeys::LeftMouseButton);
		const rvui::Vec2 Push = K.Edge.Step(Delta, GRvTaste.steering, X, Y, Size.X, Size.Y, Seen->IsFullscreen(), bBusy);
		if (Go.IsZero()) Go = Ahead * Push.y + Right * Push.x;
	}
	if (!Go.IsZero()) { WantedFocus += Go * (FMath::Max(12.0, WantedDistance * 0.9) * (Held(Deed::Quicker) ? 2.8 : 1.0) * Speeds.move * Delta); bFollow = false; }
	if (Held(Deed::TurnLeft)) WantedYaw += 75 * Speeds.turn * Delta;
	if (Held(Deed::TurnRight)) WantedYaw -= 75 * Speeds.turn * Delta;
}

/** The right and the middle button: one turns the camera, the other pulls the land along. @return A short click with the right button. */
bool ARvPlayer::HoldMouse(APlayerController* PC, bool bMouse, const FVector2D& Now)
{
	FRvKeys& K = Hands();
	auto Watches = [&](const char* Name) { return std::find(K.Watched.Names.begin(), K.Watched.Names.end(), Name) != K.Watched.Names.end(); };
	const bool bLook = IsDriving() && PC->IsInputKeyDown(EKeys::LeftMouseButton) && (bDragging || !bOverBar) && UiDrag < 0 && !Dragging(); // In a cab every button turns the head.
	const bool bRight = PC->IsInputKeyDown(EKeys::RightMouseButton) || bLook, bMiddle = PC->IsInputKeyDown(EKeys::MiddleMouseButton) && !Watches("MiddleMouseButton"); // The player may have given the middle button another task.
	if (!bRight && !bMiddle)
	{
		const bool bShort = bDragging && K.bRight && Dragged < 6;
		bDragging = K.bGrab = false;
		return bShort;
	}
	if (!bDragging)
	{
		bDragging = true;
		Dragged = 0;
		K.bRight = bRight;
		K.Pull = IsDriving() ? rvui::Pull::Turn : rvui::PullOf(GRvTaste.steering, bRight ? rvui::MouseButton::Right : rvui::MouseButton::Middle);
		K.bGrab = K.Pull == rvui::Pull::Move && bHasPoint;
		K.Grab = Point;
		return false;
	}
	if (!bMouse) return false;
	const FVector2D Step = Now - Mouse;
	Dragged += Step.Size();
	if (K.Pull == rvui::Pull::Turn)
	{
		const rvui::Speeds Speeds = rvui::SpeedsOf(GRvTaste.steering);
		WantedYaw += Step.X * 0.22 * Speeds.turn;
		WantedPitch = FMath::Clamp(WantedPitch - Step.Y * 0.16 * Speeds.tilt, -89.0, 4.0);
		return false;
	}
	/* The point of the land that was below the mouse stays there. */
	FVector Eye, Sight;
	if (!K.bGrab || Dragged < 6 || !PC->DeprojectScreenPositionToWorld(Now.X, Now.Y, Eye, Sight)) return false;
	Eye /= 100;
	if (Sight.Z > -0.03 || Eye.Z <= K.Grab.Z) return false; // Near the horizon a small step would be many kilometres.
	const FVector There = Eye + Sight * ((K.Grab.Z - Eye.Z) / Sight.Z);
	FVector Move(K.Grab.X - There.X, K.Grab.Y - There.Y, 0);
	const double Long = Move.Size(), Most = FMath::Max(50.0, WantedDistance * 1.5);
	if (Long > Most) Move = Move * (Most / Long);
	WantedFocus = Focus = FVector(Focus.X + Move.X, Focus.Y + Move.Y, 0);
	bFollow = false;
	return false;
}

/** The wheel over the land. The place below the mouse stays where it is. */
void ARvPlayer::ZoomBy(int32 Wheel)
{
	const double Old = WantedDistance;
	WantedDistance = FMath::Clamp(WantedDistance * FMath::Pow(0.8, Wheel * rvui::SpeedsOf(GRvTaste.steering).wheel), 6.0, 32000.0);
	if (bHasPoint && !bFollow) WantedFocus += (FVector(Point.X, Point.Y, 0) - WantedFocus) * (1 - WantedDistance / Old) * (WantedDistance < Old ? 1.0 : 0.6);
}

/* ---------------------------------------------------------------- Dragging in windows */

/** What lies on top below the mouse. -1: nothing of a window. */
static int32 SpotAt(const ARvPlayer& P, const FVector2D& At, rvui::Spot& Out)
{
	for (int32 i = P.UiSpots.Num() - 1; i >= 0; i--)
	{
		const ARvPlayer::FUiSpot& S = P.UiSpots[i];
		if (!S.Box.IsInside(At)) continue;
		Out = S.Spot;
		const FVector2D Middle = S.Box.GetCenter();
		Out.after = Out.cell ? At.X > Middle.X : At.Y > Middle.Y;
		return i;
	}
	return -1;
}

/** The left button goes down on a window. True: something can be dragged from here, so the click waits until the button comes up. */
bool ARvPlayer::LiftAt(const FVector2D& At, const FRvButton& Pressed)
{
	/* Only rows and cells. A button that asks something, or the head of a window, works at once. */
	if (Pressed.Act != ERvAct::Ui || bUiAsked || HasHand() || (Pressed.Value < 0 && Pressed.Value > -1000000) || Pressed.Value <= -2000000 || Pressed.Value >= int32(UiActs.size())) return false;
	rvui::Spot Spot;
	const int32 i = SpotAt(*this, At, Spot);
	if (i < 0 || UiSpots[i].bButton || Spot.row == rvui::NO_ROW) return false;
	const int32 Index = PaneOf(UiSpots[i].Slot);
	if (Index < 0 || Panes[Index].bTool) return false;
	const std::optional<rvui::Load> Load = World->LiftUi(Panes[Index].Ask, Spot);
	if (!Load) return false;
	FRvKeys& K = Hands();
	K.Load = *Load;
	K.Click.Reset();
	if (Pressed.Value >= 0) K.Click = UiActs[Pressed.Value];
	K.From = At;
	K.bMoves = false;
	K.Slot = Panes[Index].Slot; K.On = -1;
	K.Landing = rvui::Landing();
	K.Wait = 1; K.Turn = 0;
	FrontPane(Index);
	return true;
}

/** In each frame, while something hangs on the mouse. @param bCovered The map lies over the windows here. */
void ARvPlayer::HoldLoad(APlayerController* PC, const FVector2D& At, bool bCovered, float Delta)
{
	FRvKeys& K = Hands();
	if (!K.Load) return;
	const bool bDown = PC->IsInputKeyDown(EKeys::LeftMouseButton);
	if (!K.bMoves && FVector2D::Distance(At, K.From) > 5) K.bMoves = true;
	if (!K.bMoves)
	{
		if (bDown) return;
		/* It was a click after all. */
		const TOptional<FUiAct> Click = K.Click;
		DropLoad();
		if (Click) DoClick(*Click, {});
		return;
	}
	rvui::Spot Spot;
	Spot.row = rvui::NO_ROW;
	const int32 i = bCovered ? -1 : SpotAt(*this, At, Spot);
	int32 Index = i >= 0 ? PaneOf(UiSpots[i].Slot) : -1;
	if (Index >= 0 && Panes[Index].bTool) { Index = -1; Spot = rvui::Spot(); Spot.row = rvui::NO_ROW; }
	const int32 On = Index >= 0 ? Panes[Index].Slot : -1;
	K.Wait += Delta;
	if (On != K.On || Spot.row != K.Spot.row || Spot.cell != K.Spot.cell || Spot.button != K.Spot.button || Spot.after != K.Spot.after || K.Wait > 0.25 || !bDown)
	{
		K.On = On; K.Spot = Spot; K.Wait = 0;
		K.Landing = World->OverUi(*K.Load, Index >= 0 ? Panes[Index].Ask : rvui::Ask(), Spot);
	}
	/* Near the upper or the lower edge of a list it goes on slowly. */
	K.Turn += Delta;
	if (Index >= 0 && bDown && K.Turn > 0.18)
	{
		double High = 1e9, Low = -1e9;
		for (const FUiSpot& S : UiSpots) if (S.Slot == On && !S.bButton && !S.Spot.cell && S.Spot.row != rvui::NO_ROW) { High = FMath::Min(High, S.Box.Min.Y); Low = FMath::Max(Low, S.Box.Max.Y); }
		const int32 Way = Low - High < 60 ? 0 : At.Y < High + 14 && At.Y > High - 40 ? -1 : At.Y > Low - 14 && At.Y < Low + 40 ? 1 : 0;
		if (Way && (Way > 0 || Panes[Index].Ask.from > 0)) { Panes[Index].Ask.from = FMath::Max(0, Panes[Index].Ask.from + Way); SendUi(Index); K.Turn = 0; K.Wait = 1; }
	}
	if (bDown) return;
	const rvui::Landing Landing = K.Landing;
	const int32 Source = K.Slot;
	DropLoad();
	if (!Landing.ok) { if (!Landing.tip.empty()) Tell(Words(Landing.tip), false); return; }
	if (Landing.ask)
	{
		UiAsked = *Landing.ask; UiAskedOn = rvui::Clicked();
		UiAskedSlot = On; bUiAsked = true;
		UiTyped = Words(UiAsked.input.text); UiNumber = UiAsked.input.number; UiFigures.clear();
		UiArea.clear();
		return;
	}
	DoUi(Landing.act, On);
	if (Source != On) SendUi(PaneOf(Source));
}

/** Nothing has happened yet, so it is only forgotten. False: nothing hung on the mouse. */
bool ARvPlayer::DropLoad()
{
	if (!Keys || !Keys->Load) return false;
	Keys->Load.Reset(); Keys->Click.Reset();
	Keys->bMoves = false;
	Keys->Landing = rvui::Landing();
	return true;
}

/** Beside the mouse what is dragged, and in the windows where it would land. */
void ARvHud::DrawLoad(ARvPlayer& P, float S)
{
	if (!P.Dragging()) return;
	const FRvKeys& K = P.Hands();
	const rvui::Landing& L = K.Landing;
	const FLinearColor Colour = L.ok ? KeyGood : KeyBad;
	if (K.On >= 0 && L.where == rvui::Landing::Where::All)
	{
		if (const int32 Index = P.PaneOf(K.On); Index >= 0)
		{
			const FBox2D& B = P.Panes[Index].Box;
			for (const FBox2D& Side : {FBox2D(B.Min, FVector2D(B.Max.X, B.Min.Y + 3 * S)), FBox2D(FVector2D(B.Min.X, B.Max.Y - 3 * S), B.Max), FBox2D(B.Min, FVector2D(B.Min.X + 3 * S, B.Max.Y)), FBox2D(FVector2D(B.Max.X - 3 * S, B.Min.Y), B.Max)}) DrawRect(Colour, Side.Min.X, Side.Min.Y, Side.GetSize().X, Side.GetSize().Y);
		}
	}
	else if (K.On >= 0) for (const ARvPlayer::FUiSpot& Is : P.UiSpots)
	{
		if (Is.Slot != K.On) continue;
		const FVector2D A = Is.Box.Min, Size = Is.Box.GetSize();
		const bool bRow = !Is.bButton && !Is.Spot.cell && Is.Spot.row == L.row && L.row != rvui::NO_ROW;
		switch (L.where)
		{
			case rvui::Landing::Where::Row: if (bRow) DrawRect(Colour.CopyWithNewOpacity(0.3f), A.X, A.Y, Size.X, Size.Y); break;
			case rvui::Landing::Where::Before: if (bRow) DrawRect(Colour, A.X, A.Y - 1 * S, Size.X, 3 * S); break;
			case rvui::Landing::Where::After: if (bRow) DrawRect(Colour, A.X, A.Y + Size.Y - 1 * S, Size.X, 3 * S); break;
			case rvui::Landing::Where::Cell: if (!Is.bButton && Is.Spot.row == L.row && Is.Spot.cell && Is.Spot.cell == L.cell) DrawRect(Colour.CopyWithNewOpacity(0.7f), A.X, A.Y, Size.X, Size.Y); break;
			case rvui::Landing::Where::Button: if (Is.bButton && Is.Spot.button && Is.Spot.button == L.button) DrawRect(Colour.CopyWithNewOpacity(0.35f), A.X, A.Y, Size.X, Size.Y); break;
			default: break;
		}
	}
	float Mx = 0, My = 0;
	if (!GetOwningPlayerController()->GetMousePosition(Mx, My)) return;
	UFont* Font = GEngine->GetMediumFont();
	const FString What = Words(K.Load->text), Tip = Words(L.tip);
	float Ww = 0, Tw = 0, H = 0;
	GetTextSize(What, Ww, H, Font, 1.05f * S);
	GetTextSize(Tip, Tw, H, Font, S);
	const float W = FMath::Max(Ww + 34 * S, Tw) + 18 * S, High = (Tip.IsEmpty() ? 34 : 56) * S;
	const float X = FMath::Clamp(Mx + 16 * S, 0.f, Canvas->ClipX - W), Y = FMath::Clamp(My + 18 * S, 0.f, Canvas->ClipY - High);
	PaperBox(X, Y, W, High);
	for (int32 i = 0; i < rv::art::ICONS; i++) if (K.Load->icon && *K.Load->icon && !FCStringAnsi::Strcmp(rv::art::NameOf(rv::art::Icon(i)), K.Load->icon)) { Icon(i, X + 7 * S, Y + 5 * S, 24 * S); break; }
	WriteText(What, KeyInk, X + 36 * S, Y + 8 * S, Font, 1.05f * S);
	if (!Tip.IsEmpty()) WriteText(Tip, Colour, X + 9 * S, Y + 33 * S, Font, S);
}

/** The short list of keys in the corner: what helps now. */
void ARvHud::DrawHelp(const ARvPlayer& P, float S)
{
	const rvui::Part List = rvui::KeyHelp(GRvTaste, ScopesOf(P.Tool));
	if (List.rows.empty()) return;
	UFont* Font = GEngine->GetMediumFont();
	float Left = 0, Right = 0, H = 0;
	for (const rvui::Row& R : List.rows) if (R.cells.size() > 1)
	{
		float W = 0;
		GetTextSize(Words(R.cells[0].text), W, H, Font, S); Left = FMath::Max(Left, W);
		GetTextSize(Words(R.cells[1].text), W, H, Font, S); Right = FMath::Max(Right, W);
	}
	PaperBox(14 * S, 52 * S, FMath::Max(270 * S, Left + Right + 34 * S), (10 + int32(List.rows.size()) * 20) * S);
	float Y = 57 * S;
	for (const rvui::Row& R : List.rows)
	{
		if (R.cells.size() < 2) continue;
		WriteText(Words(R.cells[0].text), KeyGold, 22 * S, Y, Font, S);
		WriteText(Words(R.cells[1].text), KeyInk, 36 * S + Left, Y, Font, S);
		Y += 20 * S;
	}
}
