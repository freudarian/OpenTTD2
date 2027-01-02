// The camera, the tools and the speed test.
#pragma once
#include "CoreMinimal.h"
#include "Async/Future.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "InputCoreTypes.h"
#include "RvSim.h"
#include "rvui/tools.h"
#include "rvui/drag.h"
#include "rvui/later.h"
#include "rvui/measure.h"
#include "rvui/select.h"
#include "rvui/console.h"
#include "rvui/keys.h"
#include "rvui/bars.h"
#include "rvui/first.h"
#include "rvui/help.h"
#include "rvui/sheet.h"
#include "rvui/vehicles.h"
#include "rvui/page.h"
#include "rvui/ticker.h"
#include "rvui/frames.h"
#include "rvui/follow.h"
#include "rvui/pace.h"
#include <deque>
#include <filesystem>
#include <map>
#include "RvPlayer.generated.h"

class ARvWorld;
namespace rvui { class GameLoop; }
class UCameraComponent;
struct FRvMap;
struct FRvKeys;
struct FRvEyes;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

/** The numbers of the tools on the bar. The brushes come first, in the order of rv::Brush. */
enum ERvTool { RvLook, RvRaise, RvLower, RvSmooth, RvFlatten, RvDrawRoad, RvDrawTrack, RvStation, RvDepot, RvSignal, RvTrain, RvRemove, RvUndo, RvTools };

/** Whether the tools of before the build bars still have their buttons and keys. The one line to change is in RvPlayer.cpp; -RvOnlyBars tries it. */
bool RvOldTools();

/** What the buttons of the windows do. */
enum class ERvAct : uint8 { Close, Sheet, Town, Station, ClosePage, PagePlace, Pace, Menu, Ui, UiGive, Music, StationSet, Show, Bar, NoHelp, News };
enum ERvCamera { RvCamera = 1004, RvCameraPhoto, RvCameraSee, RvCameraView, RvCameraTravel, RvCameraFolder, RvCameraOwn, RvCameraHome, RvCameraAbove, RvCameraLand, RvCameraGo, RvCameraKeep = RvCameraGo + 4, RvCameraWays = RvCameraKeep + 4, RvCameraHorn = RvCameraWays + 9, RvCameraAhead, RvCameraInfo, RvCameraEnd }; ///< Buttons of the camera, for ERvAct::Sheet as well. From RvCameraWays: one for each rvui::Way. The last three: in the place of the driver.
extern rvui::Taste GRvTaste; extern rvui::Frames GRvFrames; /* Where the player left the windows: kept with the settings. */ rv::Jukebox& RvJukebox(); extern FString GRvSong; namespace rvui { class OwnMusic; } std::shared_ptr<rvui::OwnMusic> RvOwnMusic(); ///< Music: volume from 0 to 10, the switch, a wish for the next song, and the song that has just begun.
extern int32 GRvLoud[6]; ///< Volume from 0 to 10: all sounds, then vehicles, places, weather, events and building.
void RvKeepLoud(bool bWrite);
bool RvAgreed(bool bNow = false);        ///< To the text of rvui::TermsPage. Until then nothing of the game works.
void RvKeepSoon();                       ///< The settings that GConfig holds go to the disk a moment after the last change.
void RvFillCard();                       ///< In every frame, with -RvFillCard=N only: N MB of the graphics card are taken, to test smaller cards.
void RvKeepWhenQuiet();                  ///< In every frame: writes them when that moment has come.
void RvBestIsDue();                              ///< The game has just ended: its result goes into the list of the best ones.
void RvFillBest();                               ///< That list, for its window on the shelf.
void RvReadScreen(); void RvAskScreen(bool bTests); void RvShowScreen(); ///< What the player chose for the screen: RvScreen.cpp.
void RvKeepLikes(bool bWrite);                  ///< Keys, mouse, texts, orders and windows: a part of RvKeepLoud.
FString RvKeyText(rvui::Deed Deed);             ///< "K", or the key that the player chose. Empty: none.
FString RvWithKey(const FString& Text, rvui::Deed Deed); ///< "Map (M)"
/* Languages and add-ons: RvShelf.cpp and Docs/shelf.md. All text that is drawn goes through ARvHud::WriteText, and that says it in the language of the player. */
std::string RvSpoken(const std::string& Text); ///< For the pages of the library: Look.say.
bool RvIsEnglish();                            ///< Then nothing is translated.
FString RvBare(const FString& Text);           ///< Said, and without the sign that says so: just before it is drawn.
FString RvSay(const FString& Text);             ///< Now already: for a text that is cut, or becomes a part of another one. It is never translated twice.
FString RvAsIs(const FString& Text);            ///< Never translated: names of towns, and what the player typed.
FString RvStyled(const FString& Text);          ///< With the money, units and dates that the player likes. Not for texts of the library Ui, which have that already.
FString RvOwn(const FString& Text);             ///< Both, for sentences of the rules that the game shows by itself.
FString RvPacked(const std::string& Text); std::string RvUnpacked(const FString& Text); ///< Any text on one line of the settings file.
namespace rvui { struct Shelf; }
rvui::Shelf& RvShelf(); void RvReadShelf(); FString RvAddOnFolder(); std::filesystem::path RvFilesFolder();
/* What happened before the game stopped: RvReports.cpp. */
bool RvBeginBox(const std::string& Version, bool bTest); void RvEndBox(); void RvFillReports(); void RvNote(const FString& What); void RvNoteDeed(const rv::Command& What); void RvNoteRefused(const std::string& Why); FString RvDoReports(const rvui::Act& Act); void RvKeepShelf(bool bWrite, bool bTesting);
TSharedPtr<const rvui::Sheet, ESPMode::ThreadSafe> RvShelfSheet(const rvui::Ask& Ask); rvui::Sheet RvFindsSheet(const rvui::Ask& Ask);
FString RvKeepList(const rvui::Keep& Keep);     ///< A list of add-ons for other games. Gives why not.
FString RvKeepThing(const rvui::Keep& Keep); void RvReadKept(); ///< Designs and faces for other games, in Taste::kept.
std::shared_ptr<const rv::Language> RvLanguage(); /* Null: English. */ uint32 RvTongue(); void RvSpeak(uint32 About); void RvFirstTongue(); void RvRestyle();  ///< The language, as a place in the window: 0 is English.
int32 RvAddOnCount();                           ///< That the next new game gets.
struct FRvButton { FBox2D Box; ERvAct Act; int32 Value; };

struct FRvPng { uint64 Key = 0; uint32 Sum = 0; double At = -1; }; ///< Which PNG a texture was made from.
struct FRvFrame { float Time, Ms, Game, Render, Gpu, Brush, Stream; int32 Part; float Of[int32(rvui::Cost::COUNT)] = {}; }; ///< Of: what each part of the game took.
FRvFrame RvFrameNow(double Time, float Ms, int32 Part, float Brush, float Stream); ///< With what the engine says about the frame before.
#define RV_SPEEDS TEXT("fps | average ms | 95% | 99% | longest | over 25 ms | over 50 ms | GPU ms | game ms | render ms")
FString RvSpeeds(const TArray<FRvFrame>& Frames, int32 Part = -1); ///< These numbers for one part, or for all. Empty without frames.

/** Seconds that a picture of a test waits at least. The eye gets used to a dark sky by one stop in a second, so with an hour or weather of its own it takes longer. */
inline double RvEyeWait(double Least)
{
	static const bool bSky = FCString::Strifind(FCommandLine::Get(), TEXT("RvHour=")) != nullptr || FParse::Param(FCommandLine::Get(), TEXT("RvSky"));
	return bSky ? FMath::Max(Least, 8.0) : Least;
}

UCLASS()
class ARvPlayer : public APawn
{
	GENERATED_BODY()
public:
	ARvPlayer();
	virtual void BeginPlay() override;
	virtual void Tick(float Delta) override;
	virtual void CalcCamera(float Delta, FMinimalViewInfo& Out) override;

	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<ARvWorld> World;
	int32 Tool = RvLook;
	double Radius = 45, Strength = 1;
	bool bHelp = true, bFollow = false, bHasPoint = false, bTest = false, bLoading = false;
	float Loaded = 0;                  ///< From 0 to 1.
	void ChooseQuality(float Delta);   ///< Looks which quality this computer can show, while Display::choose is on.
	FVector Point = FVector::ZeroVector;
	TArray<float> Recent;              ///< The last frame times.

	/* Drawing roads and tracks. */
	bool bChain = false;               ///< The first point is chosen.
	FVector2D From = FVector2D::ZeroVector, Way = FVector2D::ZeroVector; ///< Metres. Way is a place in the direction to leave.
	double FromUp = 0, Up = 0;         ///< Metres above the ground.
	rv::BridgeKind Bridge = rv::BridgeKind::Auto;
	bool bHasWay = false, bPulling = false, bStraight = false, bSteady = false, bOverBar = false;
	/* The end is chosen and the button is still down: pulling away from it gives the direction in which the line arrives. */
	bool bPinned = false, bHasTurn = false, bBackwards = false;
	FVector2D Pin = FVector2D::ZeroVector, Turn = FVector2D::ZeroVector;
	std::vector<rv::Draft> More;       ///< Built together with Draft.
	void Shape(const FVector2D& End);
	rv::Draft Draft;
	rv::Target Target;                 ///< What the remove tool would take.
	/* What the tools of the game tell beside the mouse, claimed track, and money that floats up. See RvTips.cpp. */
	struct FFloat { rvui::Amount Amount; double Age = 0; };
	rvui::Preview Tip;
	rvui::Riding Ride;                       ///< Who would drive over the line that is being drawn.
	double RideWait = 0;
	int32 RideOf = -1;                       ///< Asked for this tool.
	std::vector<rvui::Mark> Claims;
	TArray<FFloat> Floats;
	rvui::Till Till;
	uint64 TillTick = 0;
	std::vector<rvui::Full> Filled;    ///< How full the own vehicles at a stop are.
	double TipWait = 0, ClaimWait = 0, TillWait = 0, FillWait = 0;
	FVector2D TipAt = FVector2D::ZeroVector; ///< Where the remove tool points: on a bridge, or on the land.
	void UpdateTips(float Delta);
	/* One sentence for a new player, above the build bars: rvui/first.h. */
	rvui::FirstLine First;
	rvui::NextStep Step;
	rvui::Ticker Ticker;                     ///< Small news that runs by. Each world has a player of its own, so it begins empty.
	FBox2D TickerBox = FBox2D(ForceInit);    ///< Where it was drawn last,
	double TickerUnit = 1;                   ///< and the pixels for one unit of it.
	void PressTicker();                      ///< To the place of the news under the mouse, or to the list of all news.
	double StepWait = 0, StepShown = 0;
	rvui::Act::Show HelpAt;            ///< A page of the help points at this button, while HelpAtFor lasts.
	double HelpAtFor = 0;
	void UpdateFirst(float Delta);
	void StopHelp();
	void MoreHelp();
	int32 ButtonAt(const FVector2D& At) const; ///< The button that a click there would press.
	bool FreeSpot(FVector2D& Out) const;       ///< For the tests: a place on the screen without a window or a button.
	bool BringFree(const FVector2D& P);        ///< For the tests: moves the camera until this place of the land lies there.
	int32 ButtonFor(const std::function<bool(const rvui::Act&)>& Press, int32& Option) const; ///< The button in the open windows that does this, or -1. Option: the choice in the list that it opens, or -1.
	/* Stations, depots and signals. */
	int32 Tracks = 2, SignalType = 0, Every = 250;
	int32 StationLong = 200;           ///< Metres of a station that one click builds.
	double StationTurn = 0, StationShown = 0; ///< Degrees in which a new station lies, and the metres that the preview shows.
	rv::RoadKind RoadSort = rv::RoadKind::Street; ///< What the road tool draws.
	rv::Rail RailSort = rv::Rail::Plain; ///< And the track tool: plain, with wires, a monorail or a maglev.
	bool bRoadOneWay = false, bRoadRails = false;
	bool bYardRails = false; ///< A yard with bays is for trams.
	int32 Beside = 0; ///< What lies beside a new road or track: 0 nothing, or one more than a design of rv::OwnDesigns().
	bool bOpens = false; ///< Bridges that are drawn open for ships, so they may be low.
	bool bCanal = false;               ///< The road tool draws a canal.
	rv::Kind DrawKind() const { return Tool == RvDrawTrack ? rv::Kind::Track : bCanal ? rv::Kind::Canal : rv::Kind::Road; }
	int32 DepotKind = 0;               ///< 0 for trains, 1 for buses and trucks, 2 for trams.
	double AirTurn = 0;                ///< Degrees: the direction in which aircraft fly at a new airport.
	bool bAirMirror = false;           ///< Its terminal lies on the other side.
	int32 StopSort = 0, Bays = 4;      ///< 0 a railway station, 1 a bus stop, 2 a truck stop, 3 a yard for buses, 4 a yard for trucks.
	bool bAlong = false, bOther = false, bOneWay = false, bBoth = false, bRow = false;
	uint32 Chosen = 0;                 ///< The vehicle that was looked at last: the camera follows this one.
	TArray<FRvButton> Buttons;
	/* The windows that the library Ui describes. See RvSheets.cpp. */
	struct FPane { rvui::Ask Ask; int32 Slot = 0; FVector2D At = FVector2D::ZeroVector; float High = 300, Row = 0; FBox2D Box = FBox2D(ForceInit); bool bTool = false, bBar = false, bShelf = false, bRolled = false, bPinned = false; float Scroll = 0, Most = 0, TableTop = 0, TableEnd = 0; rvui::Size Size; rvui::Window SizeOf = rvui::Window::None; rvui::Screen Screen; TSharedPtr<const rvui::Sheet, ESPMode::ThreadSafe> Own; rvui::Trail Trail; }; ///< Size: what the player made of it, in units. Wide 0: as it is by itself. ///< bShelf: from the shelf and not from a world, and then what it shows is in Own. Scroll and most: units, when it is higher than the screen. Table: where the long list is, on the screen.
	struct FUiAct { rvui::Act Act; int32 Slot = -1; bool bInPlace = false; rvui::Clicked On; };
	TArray<FPane> Panes;                     ///< The open windows. The last one lies on top.
	bool bUi = false, bUiAsked = false;      ///< A window is open. A button waits for an answer.
	rvui::Button UiAsked;                    ///< The button that waits for a text, a number, a choice, or a click on the map.
	int32 UiAskedSlot = -1;                  ///< The window that it stands in.
	FString UiTyped;
	int64 UiNumber = 0;
	std::vector<std::filesystem::path> UiFiles; ///< For Need::File: the options.
	double FilesWait = 0;              ///< Seconds until the folder is looked at again. 0: it was not opened.
	void LookForFiles();
	std::string UiFigures;             ///< Of a number that is being typed: see rvui::Field.
	std::vector<rvui::Vec2> UiArea;          ///< Corners clicked so far, for a question about an area.
	std::vector<FUiAct> UiActs;              ///< What each thing that was drawn does: the value of its button is the place here.
	std::vector<std::pair<rvui::Button, int32>> UiNeeds; ///< Buttons that ask something first, with their window: value -1 is the first one.
	std::vector<rvui::Clicked> UiNeedsOn;    ///< Where each of them stands.
	rvui::Clicked UiAskedOn;                 ///< And the one that waits for an answer.
	struct FUiSpot { FBox2D Box; int32 Slot = -1; rvui::Spot Spot; bool bButton = false; };
	TArray<FUiSpot> UiSpots;                 ///< Rows, cells and buttons of the windows as they were drawn, for dragging. The last one lies on top.
	int32 UiDrag = -1, UiOver = -1;          ///< The window that is pulled by its head, and the one under the mouse.
	FVector2D UiGrip = FVector2D::ZeroVector;
	FVector2D UiWas = FVector2D::ZeroVector; ///< Where it was before it was pulled.
	int32 UiSizes = -1;                      ///< The window of which the corner is being pulled.
	void KeepFrame(int32 Index, const rvui::Screen& Screen, double Unit); ///< The player let it go: it opens there the next time.
	void FramesBack();                       ///< All windows where they usually are.
	bool bUiHeld = false;                    ///< The left button was down in the last frame.
	int32 UiSlides = -1, UiSlideHit = -1;    ///< The window with the bar that is being pulled, and which place of its page. A scroll bar too.
	int32 UiSlideId = 0;                     ///< Which bar that was.
	uint64 UiSlideRow = 0;
	int64 UiSlideNumber = 0;
	TOptional<FUiAct> UiSlid;                ///< The bar has a new value. The next step of the player does it.
	bool bUiSlidLast = false;                ///< Let go: now also what costs money.
	rvui::Bench Bench;                       ///< The build bars: one for each kind of transport, and the tool that one of them gave. See Docs/bars.md.
	rvui::Preview Seen;                      ///< What a click with the tool in the hand would do: marks on the land and words beside the mouse.
	uint64 SeenKey = 0;
	uint32 SeenTurn = 0;                     ///< Counts when a tool goes away: answers from before it are not for the next one.
	int32 BenchDone = 0;                     ///< How often a tool of a bar built something.
	void OpenBar(int32 Which);               ///< A place in rvui::Bars(). The bar that is open closes.
	void SyncBench();                        ///< The windows of the bar and of its tool follow the bench.
	rvui::Ask Who() const;
	bool HasHand() const { return bHand || Bench.hand.has_value(); }
	rvui::Window InHand() const { return Bench.hand ? Bench.hand->ask.window : bHand ? Hand.ask.window : rvui::Window::None; }
	bool BenchKey(rvui::Deed D);             ///< True: the open bar or its tool used the key.
	void HoldBench(float Delta);             ///< Keys that go on while they are down: the end of a line higher and lower.
	double BenchWait = 0;
	rvui::Hand Hand;                         ///< A tool of the library Ui, such as "Add stops" of the orders.
	bool bHand = false, bHandDown = false, bHandWas = false;
	double HandWait = 0;
	bool OnMap() const { const rvui::Need N = UiAsked.input.need; return bUiAsked && (N == rvui::Need::Place || N == rvui::Need::Vehicle || N == rvui::Need::Station || N == rvui::Need::Area); }
	int32 PaneOf(int32 Slot) const { return Panes.IndexOfByPredicate([Slot](const FPane& P) { return P.Slot == Slot; }); }
	const rvui::Ask* FrontUi() const { return Panes.Num() ? &Panes.Last().Ask : nullptr; }
	void OpenUi(const rvui::Ask& Ask, int32 From = -1, bool bInPlace = false, bool bShelf = false); ///< From: the window that was clicked in. -1: none, and the tool is put away. -2: none, and the tool stays. -3: it comes by itself, so it takes no place of another one.
	bool BackUi(int32 Index);                ///< To what that window showed before. False: there is nothing.
	void CloseUi(bool bPinned = true);       ///< False: those that are pinned stay.
	double HeadClick = 0;                    ///< When the title of a window was clicked last, and which one.
	int32 HeadSlot = -1;
	void ClosePane(int32 Index);
	void SendUi(int32 Index);
	int32 FrontPane(int32 Index);
	void DropHand();
	void UseHand(float Delta, bool bOver, const FVector& At, bool bHit, bool bDown, bool bOther);
	bool EscapeUi();
	void AnswerOnMap(const FVector2D& At);
	uint32 StationNear(const FVector2D& At) const;
	uint32 VehicleNear(const FVector2D& At, int32 Sort) const;
	/* Choosing in the world: RvSelect.cpp. */
	friend class ARvHud;
	struct FRvPointed { uint32 Vehicle = 0; rvui::Pointed Thing; };
	FRvPointed Pointing;
	rvui::Preview PointWords;
	double PointWait = 0, PointRest = 0, LastClick = 0;
	FVector2D PointWas = FVector2D::ZeroVector, BoxFrom = FVector2D::ZeroVector, BoxAt = FVector2D::ZeroVector;
	bool bPointerDown = false, bBoxing = false, bBoxLand = false;
	uint32 LastVehicle = 0;
	std::string LastName;
	uint32 VehicleOnScreen(const FVector2D& At) const;
	void FindPointed(const rv::World& W, const FVector2D& At, const FVector2D& On, FRvPointed& Out) const;
	void SeePointed(float Delta, bool bMouse);
	void UsePointer(bool bPressed, bool bDown, bool bAdds, const FVector2D& At);
	void OpenChosen(const std::vector<uint64_t>& Keys, bool bAdds);
	void TakeBox(bool bAdds);
	void SelectAt(const FVector2D& At, const FVector2D& On, bool bAdds);
	bool RailPrice();
	bool OnlyPrice(const rvui::Preview& Seen); ///< The key "Only show the price" is down: a click tells it, and builds nothing.
	rvui::Hand HandBefore;                   ///< As it was before the button went down, for that key.
	bool Honk(uint32 Id, bool bOnlyAsks = false); ///< Its whistle or horn. False: it has none.
	void Greet(uint32 Id);                   ///< The whistle or horn of the one that is chosen already.
	bool DoUi(const rvui::Act& Act, int32 Slot = -1, bool bInPlace = false); ///< True: all its commands were done.
	/** A click of a window that is being carried out. As a guest it waits for the host after each command, because the next one may need what the last one made. */
	struct FUiWork { rvui::Act Act; int32 Slot = -1; bool bInPlace = false, bOk = true, bMore = false, bShelf = false, bBench = false, bFirst = false; double Since = 0; std::vector<rvui::Mark> Marks; /* On the land as long as the host has not answered. */ std::vector<rv::Command> List; size_t Next = 0; FString Told; uint32 Made = 0; };
	std::map<uint32, FUiWork> UiWaits;       ///< By the number of the command that is under way.
	/* Clicks of a guest that wait until the command before them has come back: rvui/later.h. */
	struct FUiLater { int32 Slot = -1; rvui::Clicked On; rvui::Given Given; };
	std::deque<FUiLater> UiLater;
	TArray<FVector> HandLater;               ///< Places where the tool Add stops was clicked in that time.
	uint32 WasVisit = 0;                     ///< URvEvening::Visit, when these were last looked at.
	static constexpr int32 MOST_LATER = 16;  ///< More clicks than this don't wait: the player hears it.
	void TellWait();
	bool UiMustWait() const;                 ///< A command is under way whose result the next click has to see.
	void DoLater();
	void DoClick(const FUiAct& Click, const rvui::Given& Given); ///< At once, or when the command before it has come back.
	bool GoOnUi(FUiWork Work);
	void HearUi(FUiWork& Work, const rv::Result& R);
	void KeepUi(const rvui::Act& Act);
	void EndUi(const FUiWork& Work);
	void HearHost(uint32 Number, const rv::Result& R);
	bool bBenchActs = false;                 ///< What DoUi carries out now comes from the tool of a bar.
	uint8 WasMe = 1;                         ///< The company in the last frame.
	double BrushOwed = 0;                    ///< Seconds that the brush has worked and the land does not know yet: see MayBrush.
	void PressUi(int32 Value);
	void GiveUi(int32 Value);
	bool TypeUi(APlayerController* PC);
	/* The console for makers: RvMakers.cpp. */
	TSharedPtr<struct FRvMakers> Makers;     ///< Only while the switch "Tools for makers" is on.
	bool ConsoleOpen() const;
	void ShowConsole();                      ///< Opens or closes it.
	void ConsoleHears(rvui::Voice Voice, const FString& Text);
	void SeeMakers();
	bool TypeConsole(APlayerController* PC, const TArray<TCHAR>& Letters);
	void EnterConsole(const std::string& Line);
	bool OverConsole(const FVector2D& At, int32 Turned);
	bool bMusic = false; ///< The small music player is open.
	FString SongShown; double SongUntil = 0; ///< The song that has just begun, for a small line in the corner.
	bool bMenu = false; ///< The main menu lies over the world, and no window lies over the menu. Made new in each frame.
	void TakeEvening();
	void PoseThen(TFunction<void(rvui::GameLoop&)> Then);
	void OpenSheet(int32 New);
	/** Opens a window of the library Ui from a bar or from a click in the picture. Toggle: when it is open already, it closes. */
	void ShowUi(rvui::Window Which, uint32 About = 0, uint8 Kind = 0, bool bToggle = false);
	void ShowShelf(rvui::Window Which, bool bToggle = true); ///< Languages, or a new game with its add-ons and rules.
	void SendShelf();                  ///< All windows of the shelf again: they show the same choices.
	void WatchSketch();                ///< Draws the small map of the window for a new game, beside the game.
	void WatchFinds(); void LookForFinds(); ///< Downloads: RvFinds.cpp.
	void StartNew();                   ///< The next game, with what was chosen in the windows of the shelf.
	void ShelfChoice(rvui::Ask& Ask, bool bSameWindow);
	rv::Result ShelfDo(const rv::Command& Command);
	bool Shows(rvui::Window Which) const { return Panes.ContainsByPredicate([Which](const FPane& P) { return !P.bTool && P.Ask.window == Which; }); }
	void AskHere();                    ///< The next click on the land tells what is there.
	void KeepNews(rvui::Ask* Ask, bool bOpens);
	void WatchWorld();                 ///< Opens the windows that come by themselves: a page of the story, and the result at the end.
	uint64 SeenTick = 0;               ///< A lower number: another game was loaded.
	TArray<rvui::MedalNote> Medals;    ///< Earned, and still to show: one after the other.
	double MedalUntil = 0;             ///< So long the first of them is seen.
	int32 SeenYear = -1;               ///< The last year of which the books were shown.
	int64 SeenStory = -1, SeenEnd = -1; ///< The page and the news that opened them last. -1: nothing was looked at yet.
	/* The map window, key M. See RvMap.cpp. */
	bool bChart = false;
	TSharedPtr<FRvMap> Chart;
	FRvMap& MapOf();
	void ShowMap(bool bOn, const rvui::Ask* As = nullptr);
	bool MapMouse(bool bMouse, const FVector2D& At, bool bPressed, bool bDown, int32 Wheel);
	void MapStill(const rv::World& W, double Seconds, const rv::Parallel& Threads);
	bool MapReady() const;
	int32 MapTab() const;
	bool MapFind(int32 What, FVector2D& At) const;
	double MapMiss(const FVector2D& Land, FString& Thing) const; ///< For the tests: metres between the camera and what was clicked.
	bool MapPlace(const FVector2D& Land, FVector2D& At) const; ///< Where this place lies on the map that is open. False: not in view.
	/* Keys, the mouse and dragging. See RvKeys.cpp. */
	TSharedPtr<FRvKeys> Keys;
	FRvKeys& Hands();
	bool bHelpInTest = false;          ///< A check wants to see the strip of help: else no test has it.
	double OpeningInTest = -1;         ///< A check wants to see the loading picture: how far it is, 0 to 1.
	TOptional<FVector2D> HeldAt;       ///< A check points at this place on the land, without the mouse.
	TOptional<rvui::Photo> PoseInTest; ///< The weather that a check wants for its picture.
	bool bHidden = false;              ///< Only the land: no windows and no bars.
	bool Held(rvui::Deed Deed) const;  ///< A key for this is down.
	void DoDeed(rvui::Deed Deed);
	void TakeKeys(APlayerController* PC, bool bTyping);
	bool ToolKey(const APlayerController* PC, const FKey& Key) const; ///< One of the letters of the tools for stations, depots and signals was pressed.
	void MoveByKeys(APlayerController* PC, float Delta);
	bool HoldMouse(APlayerController* PC, bool bMouse, const FVector2D& Now);
	void ZoomBy(int32 Wheel);
	bool LiftAt(const FVector2D& At, const FRvButton& Pressed);
	void HoldLoad(APlayerController* PC, const FVector2D& At, bool bCovered, float Delta);
	bool DropLoad();
	bool Dragging() const;             ///< Something from a window hangs on the mouse.
	bool AnyKey(const APlayerController* PC); ///< Any key, any button of the mouse, or the wheel.
	/* Cameras that move by themselves, small views, seeing through things, and pictures. See RvEyes.cpp. */
	TSharedPtr<FRvEyes> Eyes;
	UPROPERTY() TArray<TObjectPtr<USceneCaptureComponent2D>> Lenses; ///< One for each place of a window, and the last one for the picture of the whole map.
	UPROPERTY() TArray<TObjectPtr<UTextureRenderTarget2D>> Films;
	FRvEyes& Cameras();
	void PoseStep(float Delta);
	bool MoveEyes(APlayerController* PC, float Delta); ///< First in each frame. True: the player has no hands now.
	void DriveCamera(FVector& Place, FRotator& Turn);  ///< Something else than the player may move the camera.
	void Travel(bool bOn);             ///< The camera goes around by itself.
	void RideAlong(const rvui::Way* Way); ///< With the vehicle that it follows. Null: the player turns the camera.
	bool IsTravelling() const;
	bool IsDriving() const;            ///< The camera is in the place of the driver. See Docs/driver-view.md.
	bool EyesReady(int32 What) const;  ///< For the test of the controls. 0: the window of the camera is open. 1: a small view shows a picture. 2: the camera travels. 3: a picture was written.
	bool CanSee(rvui::Thing What, const FVector2D& Place) const; ///< False: it is glass now, so a click does not mean it.
	void CameraButton(int32 Which);
	bool HasPlace(int32 i) const;        ///< The player remembered place i, from 0 to 3.
	void TakePicture(const rvui::Shoot& What);
	void Develop();
	void TakeStep(float Delta);
	void MapStep(APlayerController* PC, float Delta);
	void ShowViews(const rv::World* W, double Part, float Delta);
	void TryLens(); ///< One small view behind the loading picture: its programs differ from those of the large one, and the first window of a vehicle waited for them.
	USceneCaptureComponent2D* LensFor(int32 Number, int32 Wide, int32 High);
	bool bNames = true;                ///< Of towns and stations, in the world.
	std::optional<rv::Page> Paper;     ///< The page that lies open.
	double PaperUntil = 0;
	struct FPress { rvui::PressPicture Is; FVector Eye = FVector::ZeroVector, At = FVector::ZeroVector; double Waited = 0; int32 Frames = 0, Taken = 0; }; ///< The picture on it. Metres.
	FPress Shown;
	bool bPageNew = false, bPaperBehind = false;              ///< Behind: no place beside the windows is free.
	FVector2D PaperAt = FVector2D::ZeroVector;
	void OpenPage();                   ///< Looks up what belongs on the new page.
	void MovePress(float Delta);       ///< Takes its picture of the land, once.
	FBox2D Window = FBox2D(ForceInit);
	const FRvTrainInfo* Info(uint32 Id) const;
	FString Message;                   ///< Shown for a few seconds.
	double MessageTime = 0;
	std::optional<rvui::Face> MessageFace; ///< Of the manager who refuses it.
	FString MessageFrom;               ///< And the company.
	bool bGoodNews = false, bShowPanels = false;
	static bool TestsLines();          ///< -RvLines: whole lines with the real mouse, RvLineTest.cpp.
	static bool TestsChecks();         ///< -RvKeys -RvChecks: RvChecks.cpp.
	static FBox2D BarButton(int32 Tool, const FVector2D& Screen); ///< Where a tool lies on the screen.

private:
	void Load(float Delta);
	void Play(float Delta);
	void PressKeys(float Delta);
	/* Whole lines with the real mouse, -RvLines: RvLineTest.cpp. */
	void PressLines(float Delta);
	bool PressPair(float Delta);       ///< Two programs play together, -RvPair: RvPairTest.cpp.
	void PressChecks(float Delta);     ///< What a person would try after a new build, -RvChecks: RvChecks.cpp.
	TSharedPtr<struct FRvLineTest> LineTest;
	void RunTest(float Delta);
	void FinishTest();
	void TryCheaper();                ///< -RvTry=WORD+WORD: plays with something cheaper, RvCosts.cpp.
	bool TryWorlds(float Delta);       ///< One world after the other, -RvWorlds=10: RvWorldsTest.cpp. False: not asked for.
	void WatchWorlds();                ///< The same, behind the loading picture.
	bool TryCosts(float Delta);        ///< The low flight again and again, each time without something, -RvCosts: RvCosts.cpp. False: not asked for.
	void PlaceCamera(float Delta);
	void FindPlaces();
	void UseTool(float Delta, const FVector& Start, const FVector& Direction);
	void ChooseTool(int32 NewTool);
	void UseRails(const FVector2D& At);
	void Press(const FRvButton& Button);
	void PressSheet(const FRvButton& Button);
	void GoTo(const FVector2D& Place, double Far);
	void EndChain();
	bool BuildDraft();
	void Tell(const FString& Text, bool bGood, bool bConsole = true);
	void Undo();
	/* The railway of the tests. */
	void MakeFlat(const FVector2D& A, const FVector2D& B, double Height);
	bool StageLines();
	std::vector<uint16_t> StageCars(int32 Coaches) const; ///< An engine and coaches that are for sale in this year. Empty when there are none.
	FString StageTrains();
	FVector2D OnStage(double X, double Y) const;
	bool HurryUntil(TFunctionRef<bool()> Good, int32 Most);
	void ShootTrains(float Delta);
	bool StageCrash();
	void ShootSpans(float Delta);
	void ShootSheets(float Delta);
	void ShootMap(float Delta);
	void ShootGround(float Delta);
	void ShootDeer(float Delta); ///< RvAnimals.cpp.
	void ShootAt(float Delta);   ///< RvAt.cpp: -RvShots -RvAt=, pictures from any place.
	void ShootRoads(float Delta);
	void ShootCanals(float Delta);
	void ShootShips(float Delta);
	void ShootAir(float Delta);
	void ShootWays(float Delta);
	void Film(float Delta);
	FVector2D Stage = FVector2D::ZeroVector;
	double StageTurn = 0;
	TArray<uint32> StageIds;           ///< Stations.
	uint32 StageTrain[2] = {0, 0};
	rv::Draft MakeDraft(const FVector2D& To) const;
	FVector2D Aim(const FVector& Start, const FVector& Direction) const;

	/* Metres and degrees. The camera follows the wanted values softly. */
	FVector Focus = FVector::ZeroVector, WantedFocus = FVector::ZeroVector;
	double Distance = 700, WantedDistance = 700, Yaw = -60, WantedYaw = -60, Pitch = -35, WantedPitch = -35;
	double Level = 0, FocusHeight = 0;
	double Aloft = 0;                  ///< How high above the land the camera looks: at an aircraft that it follows.
	FVector2D Mouse = FVector2D::ZeroVector;
	bool bDragging = false;
	double Dragged = 0;
	uint32 Stroke = 0;
	int64 StrokeCost = 0;                              ///< Cents that a brush has used since the button went down. A guest does not hear it.
	FVector Last = FVector::ZeroVector;

	double TestTime = -1, TestWait = 0;
	bool bShots = false, bOneShot = false;
	int32 Shot = 0, Settled = 0, LoadStep = 0;
	double LoadWait = 0;
	bool bShortLoad = false;                 ///< Not the first world of this program: fewer views, see Load.
	double LoadBegan = 0, LoadLong = 0, LoadLacks[4] = {}; ///< For slow.txt: seconds, and what each view waited for (ARvWorld::ERvPart).
	int32 ProgramsLeft = 0, ProgramsMost = 0; ///< Behind the loading picture: what the graphics card still has to make ready, now and at most.
	double ProgramsStill = 0, ProgramsWait = 0; ///< Seconds: since that number changed, and all the waiting for it.
	bool WaitForPrograms(float Delta);
	uint64 LastCycles = 0;
	FString TestName;

	bool bKeys = false;
	int32 KeyStep = 0;
	double KeyTime = 0, OldYaw = 0, OldDistance = 0, OldHeight = 0;
	FVector OldFocus = FVector::ZeroVector, Spot = FVector::ZeroVector;
	FString KeyReport;
	FVector2D Building = FVector2D::ZeroVector, Shaping = FVector2D::ZeroVector; ///< Free land for the tests.
	int32 OldTrains = 0;
	int32 OldCount = 0, LastTurn = -1, TestBuilt = 0;
	TArray<FRvFrame> Frames;
};

UCLASS()
class ARvHud : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;
private:
	void DrawMark(const ARvPlayer& P, const rvui::Mark& M, float S, bool bLies = false);
	void DrawFloats(const ARvPlayer& P, float S);
	void DrawMedal(ARvPlayer& P, float S);                ///< An achievement that was just earned.
	void DrawFirst(ARvPlayer& P, float S);                ///< The strip with the sentence,
	void DrawFirstLight(const ARvPlayer& P, float S);     ///< and a soft light around the button or the place that it is about.
	void DrawTip(const ARvPlayer& P, const rvui::Preview& Seen, float S);
	FBox2D ArrowBox = FBox2D(ForceInit), HandyBox = FBox2D(ForceInit); ///< Where the arrow at the front of a building and the buttons that turn it were drawn last: nothing else lies there.
	void DrawHandy(ARvPlayer& P, float S);
	void DrawLine(const ARvPlayer& P, float S);   ///< The panel, the side view and the marks for a road or track.
	void DrawBar(const ARvPlayer& P, float S);
	void DrawCompany(const ARvPlayer& P, float S);
	void DrawRails(ARvPlayer& P, float S);
	void DrawNames(ARvPlayer& P, float S);
	void DrawChart(ARvPlayer& P, float S);        ///< The map window.
	UPROPERTY() TObjectPtr<class UTexture2D> MapTexture[2]; ///< The land, and what the view shows over it.
	uint32 MapShown[2] = {0, 0};                  ///< The numbers of the pictures in them.
	void DrawMenu(ARvPlayer& P, float S);
	void DrawStart(ARvPlayer& P, float S);        ///< The main menu.
	void DrawChoices(ARvPlayer& P, TFunctionRef<rvui::Page(const rvui::PageLook&)> Make, rvui::PageLook Like, double X, double Y, float Alpha = 1, bool bFree = true); ///< Free: nothing lies over it.
	float Covered = 1;                            ///< How much the loading picture hides: it goes over into that menu,
	FBox2D LogoAt = FBox2D(ForceInit);            ///< and its logo to this place there.
	bool bWasHidden = false; double HiddenSince = 0; ///< Tells for some seconds how the windows come back.
	void DrawLoad(ARvPlayer& P, float S);         ///< What is dragged from a window.
	void DrawHelp(const ARvPlayer& P, float S);   ///< The short list of keys.
	void DrawUi(ARvPlayer& P, float S);
	/* Faces and pictures in those windows. See RvFaces.cpp. */
	UPROPERTY() TMap<FString, TObjectPtr<class UTexture2D>> FacePictures;
	class UTexture2D* FacePicture(const rvui::Face& Face, bool bSmall, int32 Print = 2); ///< Print: a rv::PaperEra. Before colours came it is grey.
	UPROPERTY() TMap<FString, TObjectPtr<class UTexture2D>> RidePictures;
	class UTexture2D* RidePicture(const ARvWorld& World, const rvui::Ride& Ride, int32 Wide); ///< A vehicle in the colours of its company, for so many points on the screen.
	void DrawFace(const rvui::Face& Face, float X, float Y, float Wide);
	UPROPERTY() TObjectPtr<class UTexture2D> StoryTexture;
	UPROPERTY() TObjectPtr<class UTexture2D> SaveTexture;
	UPROPERTY() TObjectPtr<class UTexture2D> FindTexture;
	UPROPERTY() TArray<TObjectPtr<class UTexture2D>> ImageTextures; ///< Of a window with pictures of its own. Only the window for a new game has them: the map, and the ready-made lands.
	uint64 ImageShown[3] = {}, ImageSeen[3] = {}; ///< Image::key, and the frame that needed it last.
	void DrawImage(const rvui::Image& Image, const FBox2D& Box, const FBox2D& Uv);
	FRvPng StoryPng, SavePng, FindPng;
	static class UTexture2D* PngOf(FRvPng& Is, TObjectPtr<class UTexture2D>& Texture, uint64 Key, TFunctionRef<std::vector<uint8_t>()> Get);
	class UTexture2D* FindPicture(uint64 Key);   ///< In "Find more": RvFinds.cpp.
	class UTexture2D* StoryPicture(ARvWorld& World, uint32 Page);
	class UTexture2D* SavePicture(ARvWorld& World, uint64 Key);
	/* The look of windows, bars and texts. See RvPaper.cpp. */
	TSharedPtr<struct FRvLook> Look;                     ///< The atlas, and each window as it was drawn last.
	UPROPERTY() TObjectPtr<UTexture2D> AtlasTexture;
	UPROPERTY() TMap<uint64, TObjectPtr<UTexture2D>> GraphTextures;
	void BeginPaper(float S);
	void EndPaper();
	void DrawAll(ARvPlayer& P, float S);
	void DrawOpening(const ARvPlayer& P, float S);       ///< The train of the loading picture, over everything else.
	rvui::PageLook PaperLook() const;                    ///< For small pages: colours of companies, and translations.
	void DrawMesh(ARvPlayer& P, struct FRvDrawn& Drawn, const FVector2D& At); ///< Draws a page with its corner there.
	void DrawPlain(const rvui::Page& Page, const FVector2D& At, const FLinearColor& Tint, int32 From, int32 To); ///< Without the texture of the paper look.
	void DrawSmall(const rvui::Page& Page, float X, float Y, const FLinearColor& Tint = FLinearColor::White); ///< A page of one frame, without pictures of its own.
	/** A panel. Pixels. Skin: a number of rv::art::Skin. */
	void PaperBox(float X, float Y, float W, float H, int32 Skin = 0, bool bBad = false);
	void ClayButton(const FBox2D& Box, bool bOn, bool bCan, bool bOver, FLinearColor& Ink);
	bool MouseAt(float& X, float& Y); ///< The mouse on the screen, or the place on the land where a check points: ARvPlayer::HeldAt.
	void DrawWordsAtMouse(const rvui::Page& Page, float Dx, float Dy); ///< Beside the mouse, and always on the screen.
	float RowHigh(const ARvPlayer& P, float S, double Left, double Right) const;
	bool DrawPane(ARvPlayer& P, float S, int32 Index); ///< False: the list of windows changed, draw the rest in the next frame.
	void DrawSeen(const ARvPlayer& P, float S);          ///< The preview of a tool of the library Ui.
	UTexture2D* Choice(const char* Name, bool& bComes, int32 Wide = 0); ///< A picture of something to choose, from Content/Choices. Wide: so many pixels on the screen, for one that is far too large for it. Null: there is none, or bComes: it is still being read.
	UPROPERTY() TMap<FName, TObjectPtr<UTexture2D>> Choices;
	void DrawMusic(ARvPlayer& P, float S);
	bool DrawEyes(ARvPlayer& P, float S);         ///< Darkness, the edges of a photo, and the name of what the camera shows. True: nothing else belongs on the screen.
	void DrawCameras(ARvPlayer& P, float S);      ///< The small window of the camera.
	void DrawView(ARvPlayer& P, int32 Slot, const rvui::Part& Part, const FBox2D& Box, const FBox2D& Uv, bool bCovered); ///< The land through a camera of its own, inside a window. Uv: which part of the picture is seen when the window is scrolled.
	void DrawPaper(ARvPlayer& P, float S, bool bBehind);
	void DrawConsole(ARvPlayer& P, float S);
	void DrawPointed(const ARvPlayer& P, float S);
	/* Every text of the game itself: in the language of the player, in the letters of the windows, and measured in both. Not named DrawText, because Windows has a macro of that name. */
	void WriteText(const FString& Text, const FLinearColor& Colour, float X, float Y, UFont* Font = nullptr, float Scale = 1);
	void GetTextSize(const FString& Text, float& Wide, float& High, UFont* Font = nullptr, float Scale = 1) const;
	TArray<FString> Wrap(const FString& Text, float Wide, UFont* Font, float Scale);
	void DrawTicker(ARvPlayer& P, float S);       ///< The line at the lower edge where small news runs by: RvTicker.cpp.
	void DrawBetween(const rvui::Page& Page, double X, double Y, double From, double To, float Alpha); ///< As DrawSmall, but nothing left of From or right of To. X may lie between two pixels: what moves slowly would jerk otherwise.
	void Button(ARvPlayer& P, const FString& Label, float& X, float Y, float S, ERvAct Act, int32 Value, bool bOn, bool bCan);
	double TickerSince = 0;            ///< When it was drawn last, in seconds of the computer.
	float BarsLeft = 0;                ///< Where the bars at the lower edge begin.
	float MoneyHalf = 0;               ///< Half the width of the panel with the money and the date.
	/* Icons: all of them in one texture, in a large and a small size. See Art/ICONS.md. */
	UPROPERTY() TObjectPtr<class UTexture2D> IconTexture[4];
	void Icon(int32 Which, float X, float Y, float Size, float Alpha = 1, bool bPaper = false); ///< Paper: with a dark rim, for a light ground. On paper by itself.
	/* The buttons of the bars: each group of tools stands in its own small landscape. See Art/PANELS.md. */
	struct FBarLook { class UTexture2D* Picture = nullptr; float X = 0, Y = 0, Wide = 0, High = 0, IconX = 0, IconY = 0, IconSide = 0, KeyX = 0, KeyY = 0; };
	TMap<uint64, FBarLook> BarLooks;
	struct FBarMade { std::vector<uint8_t> Pixels; int32 Wide = 0, High = 0; FBarLook Look; };
	std::map<uint64, TFuture<TSharedPtr<FBarMade>>> BarMaking; ///< Being painted on other threads.
	UPROPERTY() TArray<TObjectPtr<class UTexture2D>> BarPictures;
	const FBarLook& BarLook(int32 Scene, int32 Press, bool bSmall, float Unit);
	/** @param P Null: the click is counted elsewhere. @param Unit Pixels for one unit of the bar. @return Its box. */
	FBox2D SceneButton(ARvPlayer* P, int32 Scene, int32 Which, const FString& Tip, float X, float Y, float Unit, bool bSmall, bool bOn, bool bCan, ERvAct Act, int32 Value, const FString& Key = FString());
	void Ledge(float X, float Y, float Long, float Unit, float Size); ///< On which the buttons stand, from the left of the first to the right of the last.
	void TopButton(ARvPlayer& P, int32 Scene, int32 Which, const FString& Tip, float& X, float Y, float S, ERvAct Act, int32 Value, bool bOn, bool bCan);
	void IconButton(ARvPlayer& P, int32 Which, const FString& Tip, float& X, float Y, float S, ERvAct Act, int32 Value, bool bOn, bool bCan, float Side = 34);
	void TipFor(const FString& Tip) { TipNow = Tip; }
	FString TipNow, TipWas; ///< The words for what the mouse rests on, this frame and the last one.
	double TipSince = 0;
	void Ring(const ARvPlayer& P, const FVector& Middle, double Radius, FLinearColor Colour, float Thick, bool bOnLand);
};

UCLASS()
class ARvGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ARvGameMode();
	virtual void StartPlay() override;
};
