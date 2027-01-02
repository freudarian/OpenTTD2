// Shows the region: land in many levels of detail, roads, the railway, plants and houses.
#pragma once
#include "CoreMinimal.h"
#include "Async/Future.h"
#include "HAL/PlatformProcess.h"
#include "GameFramework/Actor.h"
#include "SceneTypes.h"
#include "RvHomes.h"
#include "RvLines.h"
#include "RvEvening.h"
#include "rv/addon.h"
#include <array>
#include "rvart/life.h"
#include "rvart/seat.h"
#include "rvui/drag.h"
#include "Tasks/Task.h"
#include "RvWorld.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UStaticMesh;

/** What a window of the library gets from the game itself: see RvFaces.cpp. */
void RvAddToSheet(const rv::World& World, const rvui::Ask& Ask, rvui::Sheet& Sheet);

/* Add-ons, in RvShelf.cpp. */
std::vector<rv::UsedAddOn> RvChosenAddOns();     ///< For rvui::NewWorld: those that the player chose for the next game.
int32 RvDrawn(rv::Good What, int32 Number);      ///< The built-in model that is drawn for this one. Always use it to go from a number of the rules to one of the models.

/** What a worker thread needs to go on when the level is already gone. */
struct FRvShared
{
	rv::World* World = nullptr;    ///< GameLoop::Seen() of URvEvening, and it belongs to that. Null after LetGo(). Behind the menu it can become another one while threads read: both are whole, and the old one stays for a while.
	TSharedPtr<FRvTriangles> Grid;
	TArray<uint32> Corners;        ///< The same triangles, to take some away for a tunnel.
	std::atomic<bool> bStop{false};
	FCriticalSection DeskLock;
	std::unique_ptr<rv::NewsDesk> Desk; ///< The newspaper. Use it only with the lock.
	std::array<rv::NewsChoice, size_t(rv::NewsGroup::COUNT)> Choice; ///< What the player chose about news. With the same lock.
	bool bChoice = false;          ///< Something was chosen.
	FCriticalSection EarLock;
	rv::Listener Ear;              ///< Where the camera listens. With the lock.
	bool bEars = false;            ///< Somebody listens.
	rv::Ears Ears;                 ///< Only on the thread that steps.
	rvui::Adviser Adviser;         ///< Finds vehicles that need attention. Only on the thread that reads the news.
	int32 AdviceTurn = 0;
	void ReadNews();
	std::atomic<int32> Readers{0};
	/** The world will go: no thread begins to look at it any more, and those that do are waited for. */
	void LetGo() { bStop = true; while (Readers.load() > 0) FPlatformProcess::Sleep(0.0005f); World = nullptr; }
};
/** A thread beside the frame looks at the world: FRvReading May(*Shared); if (!May) return; */
struct FRvReading
{
	FRvShared& Of;
	bool bMay;
	explicit FRvReading(FRvShared& Shared) : Of(Shared) { Of.Readers++; bMay = !Of.bStop; }
	~FRvReading() { Of.Readers--; }
	FRvReading(const FRvReading&) = delete;
	FRvReading& operator=(const FRvReading&) = delete;
	explicit operator bool() const { return bMay; }
};

struct FRvNode
{
	int32 X, Y, Size;                ///< The corner with the lowest numbers, and the side. Metres.
	int32 Child[4] = {-1, -1, -1, -1};
	uint32 Wanted = 1, Asked = 0, Made = 0; ///< Numbers of the state of the land.
	int32 Seen = 0;
	double SeenAt = 0;               ///< The time of Seen, in seconds.
	bool bDeep = false;              ///< Its four parts were drawn in the last frame, and not the piece itself.
	TSharedPtr<FRvGpuMesh> Mesh;
	TObjectPtr<URvPatchComponent> Component;
};

struct FRvMade { int32 Node; uint32 Version; TSharedPtr<FRvGpuMesh> Mesh; };
struct FRvPlants { int32 Cell; uint32 Version; TArray<TArray<FTransform>> Kinds; }; ///< For each of the PlantMeshes.
/** The kinds of patches of grass, in the order of GrassMeshes. */
enum ERvGrass { RvShort, RvTall, RvFlowers, RvPoppies, RvWeeds, RvGrasses };
struct FRvGrass { FIntPoint Cell; uint32 Version; TArray<FTransform> Tufts[RvGrasses]; };
struct FRvTuft { FIntPoint Cell{MAX_int32, 0}; uint32 Wanted = 1; bool bBusy = false, bBlows = false; TObjectPtr<UInstancedStaticMeshComponent> Parts[RvGrasses]; };

struct FRvCell
{
	uint32 Wanted = 1, Asked = 0, Made = 0;
	bool bBusy = false;
	TArray<TArray<FTransform>> Waiting;
	TArray<UInstancedStaticMeshComponent*> Parts; ///< KeptPlants holds them.
	int32 Next = MAX_int32;
	bool bShadeless = false;         ///< Far away: its trees throw no shadow, see ShadeTrees.
	bool bStale = false;             ///< The player chose other trees: ShadeTrees looks at all of them.
	bool bChosen = false;            ///< The change under way comes from that choice.
	double Differs = 0;              ///< Since when it wants other shadows or leaves than it has. 0: it does not.
	int32 Shade = MAX_int32;         ///< The next kind that gets them.
	uint8 Leaves = 4;                ///< How many of its trees had leaves when it was asked for, in quarters.
	bool bLowless = false;           ///< Half far away: its bushes throw no shadow.
	int32 Month = 0;                 ///< Trees grow, so the picture is made again after some months.
};

/** A square of the map with its roads and tracks. */
struct FRvLineCell
{
	uint32 Wanted = 1, Asked = 0;
	bool bBusy = false;
	TSet<uint32> Edges, Nodes;
	TObjectPtr<URvPatchComponent> Parts[RvParts];
	TObjectPtr<UInstancedStaticMeshComponent> Sleepers;
};

/** A square of the map with its houses, industries and fields. */
struct FRvHomeCell
{
	uint32 Wanted = 0, Asked = 0;
	bool bBusy = false;
	TArray<rv::House> Houses;
	TArray<rv::SitePtr> Sites;
	TArray<uint32> Slabs, Depots, Spans, Yards, Stops, Trams, Canals, Shipyards, Ways;
	TSharedPtr<FRvHomes> Content;    ///< 40 kilobytes also without any piece, so it does not lie in the list itself: that list moves when it grows. Null: nothing yet, or far away.
	const FRvHomes& In() const { static const FRvHomes Nothing; return Content ? *Content : Nothing; }
	std::shared_ptr<const std::vector<rv::art::NightLight>> Lights; ///< Of the content. A worker reads them too.
	uint32 Version = 0;              ///< Of the content.
	int32 Level = 0;                 ///< How much of it is shown: 0 nothing, 3 everything.
	bool bPlain = false;             ///< So far away that also small things on houses are left out: art::SmallFromAfar.
	int32 Next = RV_PIECES;
	struct FPart { UInstancedStaticMeshComponent* Component; uint32 Version; };
	TMap<int32, FPart> Parts;        ///< KeptPlants holds the components.
	URvPatchComponent* Fields = nullptr;
	URvPatchComponent* Bodies = nullptr;
	URvPatchComponent* Far = nullptr; ///< See FRvHomes::Far.
	bool bFar = false;               ///< It can be seen now.
	bool bBare = false;              ///< Winter: the trees of its gardens and streets have no leaves.
};

/** Pieces that move. They are collected again in each frame, and the instances only change where needed. */
struct FRvLoose
{
	TArray<FTransform> Where[RV_PIECES];
	TArray<FTransform> Last[RV_PIECES];
	bool bMoved[RV_PIECES] = {};
	TArray<bool> Moving[RV_PIECES];       ///< Which of them moved in the frame before.
	TArray<float> Tint[RV_PIECES], Shown[RV_PIECES];
	UInstancedStaticMeshComponent* Parts[RV_PIECES] = {};
	void Add(const rv::art::Placement& P);
};
/** Finds what changed in a row of things, and calls Do(from, number) for each stretch of it. Short gaps go along; when there are too many stretches it is one long one. */
template <class FChanged, class FDo> void RvStretches(int32 Num, FChanged&& Changed, FDo&& Do)
{
	struct FStretch { int32 From, To; };
	TArray<FStretch> All;
	for (int32 i = 0; i < Num; i++)
	{
		if (!Changed(i)) continue;
		if (All.Num() && i - All.Last().To < 4) All.Last().To = i + 1; else All.Add({i, i + 1});
	}
	if (All.Num() > 24) { const FStretch One{All[0].From, All.Last().To}; Do(One.From, One.To - One.From); return; }
	for (const FStretch& S : All) Do(S.From, S.To - S.From);
}
/** A cloud of smoke. Metres and seconds. */
/** A soft ball as it is drawn: smoke, steam, sparks and trails. */
struct FRvSoft { FTransform Where; FLinearColor Colour; double Far = 0; };
struct FRvPuff { FVector Place, Speed; float Age = 0, Life = 1, Size = 1, Grow = 1; FLinearColor Colour; };

/** What the player wants to build at a station or on the tracks, and what the rules say about it. */
struct FRvWish
{
	bool bStation = false, bRoad = false, bHarbour = false;
	rv::HarbourDraft Harbour;             ///< A shipyard or a buoy.
	rv::StationDraft Station;
	bool bAt = false;                     ///< A railway station with one click: the rules choose its place around Mouse, Long metres, along a track that is there or in the direction Way.
	FVector2D Mouse = FVector2D::ZeroVector, Way = FVector2D(1, 0);
	double Long = 0;
	rv::RoadDraft Road;                   ///< A depot beside a road.
	rv::RailDraft Rail;
	bool Same(const FRvWish& O) const;
};
struct FRvAnswer
{
	FRvWish Wish;
	rv::StationDraft Draft;               ///< What a click builds: the station as the rules placed it.
	bool bAlong = false, bMoved = false;  ///< Beside a track that was there. Moved: it does not fit at the mouse, this is the nearest place where it does.
	double Long = 0, Moved = 0;           ///< Metres.
	FString First;                        ///< Why it does not fit at the mouse.
	bool bOk = false, bTight = false, bShort = false; ///< Short: only the money is missing.
	FString Problem, About;
	int64 Cost = 0;
	FVector Where = FVector::ZeroVector;
	TSharedPtr<FRvPreview> Look;
	TArray<FVector> Marks;                ///< New signals.
};

/** The world after a step. */
/** @param Waters Water that the map does not have, for each tile of land that changed: canals, wider rivers and floods. */
/** What there is to hear after a step. */
struct FRvHeard { std::vector<rv::Voice> Voices; rv::Backdrop Back; bool bVoices = false; std::vector<rv::Noted> Noted; };
struct FRvStepped { TSharedPtr<const FRvMoment, ESPMode::ThreadSafe> Now; std::vector<int> Tiles; TArray<TPair<int32, rv::WaterShape>> Waters; TSharedPtr<FRvHeard> Heard; bool bTurned = false; };
/** One source of sound that plays. */
struct FRvSpeaker
{
	uint64 Key = 0;
	rv::Sound Sound = rv::Sound::Click;
	class UAudioComponent* Player = nullptr;
	float Loud = 0, Wanted = 0, Rate = 1, WantedRate = 1;
	bool bOnce = false, bSeen = false, bTunnel = false;
	float Cut = 0;                    ///< Hertz that it lets through now.
	double Seconds = 0;               ///< How long a sound of an add-on lasts that happens once. 0: the engine knows it.
};
struct FRvLater { rv::Noted What; double At = 0; };

/** What became of a command. In somebody else's game it was only sent: then ok is true, there is no number of a new thing yet, and the end of a line is not known. */
struct FRvDone : rv::Result { bool bSent = false; uint32 Number = 0; };

/** A place that is broken or far outside of every world: the log names the model and which one of its places it is. Not in Shipping. Call it before places go to the engine. */
void RvCheckPlaces(const UInstancedStaticMeshComponent* Part, const FTransform* Where, int32 Count, int32 First = 0);
inline void RvCheckPlaces(const UInstancedStaticMeshComponent* Part, const TArray<FTransform>& Where) { RvCheckPlaces(Part, Where.GetData(), Where.Num()); }
/** With -RvSlow: a line for the log and for Saved/slow.txt, which Shipping writes as well. Any thread. */
void RvSlowSay(const FString& Text);
TArray<struct FSoftObjectPath> RvModelsToRead(); ///< All that the world reads when it begins, so that somebody can ask for it earlier.
/** At the start of each frame, on the thread of the game: a long one is looked into, see RvPause.cpp. False: nobody minds a pause now. */
void RvBeat(bool bWatch);

namespace rvui { enum class Cost : uint8_t; }
/** For the window "How long everything takes" of the tools for makers. Costs nothing while they are off. From any thread. */
void RvSpent(rvui::Cost Cost, double Seconds, bool bOnce = false);
extern TArray<double>* GRvTestSpent; ///< During a test flight: the milliseconds of each part of the game in this frame. All of it on the thread of the game.
struct FRvSpend
{
	explicit FRvSpend(rvui::Cost InCost, bool bInOnce = false) : Cost(InCost), bOnce(bInOnce), Start(FPlatformTime::Seconds()) {}
	~FRvSpend() { RvSpent(Cost, FPlatformTime::Seconds() - Start, bOnce); }
private:
	rvui::Cost Cost;
	bool bOnce;
	double Start;
};

/** With -RvSlow the log names what held up the thread of the game for more than 4 ms, and how long each part of it took. */
struct FRvSlow
{
	explicit FRvSlow(const TCHAR* InName) : Name(InName), Start(FPlatformTime::Seconds()), Mark(Start) {}
	~FRvSlow();
	void Part(const TCHAR* Which); ///< This part ends here.
private:
	const TCHAR* Name;
	double Start, Mark;
	FString Parts;
};

UCLASS()
class ARvWorld : public AActor
{
	GENERATED_BODY()
public:
	ARvWorld();
	void Setup(); ///< Makes the region. Call once, before the player looks at it.
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float Delta) override;

	const FRvMoment& Now() const { return *Moment; }     ///< The moment that the picture shows.
	void AskPrograms(); ///< Once, behind the loading picture: what the graphics card needs for all our pieces.
	rv::Vec2 Home() const { return HomePlace; }          ///< Where the player begins.
	rv::Vec2 Meadow() const;
	double Surface(double X, double Y) const;            ///< The land, or the water above it. Metres.
	double Reach() const { return FMath::Min(Land().Reach().x, Land().Reach().y); } ///< Half the side of the map.
	/** Everything about the evening: saving, loading, the menu, quitting. Waits for the step that is under way, so not in each frame: see Evening->Now. */
	rvui::GameLoop& Loop() { Settle(); return Evening->Loop(); }
	UPROPERTY() TObjectPtr<URvEvening> Evening;
	bool IsGone() const { return !Shared || Shared->bStop; } ///< The world has gone, and another one comes. Then nothing here may be asked.
	const rv::Terrain& Land() const { return Shared->World->land; }
	std::optional<rv::Page> NextPage();
	std::optional<rv::Line> NextLine();
	std::optional<rv::Advice> NextAdvice();
	void ClosePage();
	/** A short look at the world while it stands still. False: it is busy with a step, so ask again in the next frame. @param bWait Wait for the end of the step. */
	bool Glance(TFunctionRef<void(const rv::World&)> See, bool bWait = false);
	std::vector<uint8_t> StoryPicture(uint32 Page); ///< The PNG of a page of the story. Empty: none.
	void ChooseNews(const rvui::Ask& Wanted); ///< Wanted: the window with the news, whose filter has the choice.
	void SoundOnce(const rv::Noted& Once) { if (Later.Num() < 32) Later.Add({Once, 0}); } ///< A sound that the player asked for.
	FRvDone Do(const decltype(rv::Command::what)& What); ///< The only way for a player to change something.
	void WantPlan(const rv::Draft* Draft, const std::vector<rv::Draft>* More = nullptr);   ///< Call in each frame: what the player is drawing now, or nothing.
	void WantMark(uint32 Edge);              ///< Shows a road or track in red. 0 is nothing.
	const rvui::Preview* PlanView() const { return Plan() ? &Preview->View : nullptr; }
	const rv::Plan* Plan() const { return Preview && Planned.IsSet() ? &Preview->Plan : nullptr; } ///< The last plan that is ready.
	void WantFresh(const rvui::Preview* Seen); ///< The new road or track of a tool of the bars, on the land. Null: nothing. Call it when the answer of the tool is another one.
	void TryGhost(const FVector2D& At);      ///< Only while the game loads: call it in each frame that should show one. WantFresh(nullptr) takes it away.
	bool HasGhost() const { return GhostShown && GhostShown == Ghost; } ///< The building of the tool stands on the land, half clear.
	bool HasFresh() const { return Fresh && Fresh->Mesh; }
	/** Works out on another thread what a click would do. While one is under way only the newest question waits. The answer, with the new road or track on the land, comes with Pondered. */
	void Ponder(uint32 Turn, std::function<rvui::Preview(const rv::Terrain&)> Work);
	void Pondered(uint32 Turn, rvui::Preview& Seen); ///< Call it in each frame. Seen changes when there is a new answer of this turn.
	/** Work with a brush costs up to 7 ms in a full world, and longer while the rules work out a step: so not in each frame. The brush is told how long it worked. @param Owed Seconds since the last time. */
	bool MayBrush(double Owed) const { return Owed >= (IsStill() ? 0.033 : 0.1); }
	bool IsStill() const { return !Stepping.IsValid() || Stepping.IsCompleted(); } ///< Who looks at the world now does not have to wait for the rules.
	void WantSite(const FRvWish* Wish);      ///< The same for stations, depots and signals.
	const FRvAnswer* Answer() const { return Wished.IsSet() && Answered.IsValid() ? Answered.Get() : nullptr; }
	const FRvTrainView* Train(uint32 Id) const { return Moment->Fleet.FindByPredicate([Id](const FRvTrainView& T) { return T.Id == Id; }); }
	bool TrainAt(uint32 Id, FVector& Place, FVector& Forward) const; ///< Where the picture shows it now. Metres.
	void Hurry(int32 Steps);                 ///< For tests: the rules go on without a picture.
	bool Pick(const FVector& Start, const FVector& Direction, FVector& Hit) const; ///< Metres.
	void TrainPlace(FVector& Place, FVector& Forward, int32 Train = 0) const;       ///< Metres.
	static void SetLumen(bool bOn);
	/* For measuring what each part of the picture costs: RvCosts.cpp. Never used in play. */
	enum class ELeave : uint8 { Nothing, Trees, TreeShadows, Grass, Houses, FarHouses, HouseShadows, Near, Lines, Clouds, CloudShadows, Sun, LandColours, LandShadows, LooseShadows, WindowDress, Slopes, StreetWear, Meadows, People, SoftPeople };
	void Leave(ELeave What);
	void LeaveNear(bool bHide);
	bool bNoSlopes = false, bPlainStreets = false, bPlainMeadows = false, bNoPeople = false, bStiffPeople = false;
	static inline FRvRichness ChosenRichness; ///< What the player chose: RvShowScreen. Static, because worlds are made anew while the choice stays.
	FRvRichness Showing;                ///< What this world shows now. RvCosts.cpp changes single numbers to measure them.
	FRvRichness TakenRichness;       ///< The choice that Showing comes from.
	void TakeRichness();             ///< Follows ChosenRichness, also in play. The squares change a few in each frame.
	bool Shades(const FRvCell& C, int32 Kind) const;
	/** Small things on houses are there up to 9 km, as in version 34, and slabs, paths and furrows throw a shadow. To compare: -RvFarSmall, -RvFlatShades, and -RvTry=before in RvCosts.cpp. */
	/** Work that nobody sees, as in version 35, to measure what leaving it out saves: -RvAllLand works out every kind of land in every pixel, -RvSendAll sends things again that did not change. */
	bool bAllLand = FParse::Param(FCommandLine::Get(), TEXT("RvAllLand")), bSendAll = FParse::Param(FCommandLine::Get(), TEXT("RvSendAll"));
	/** Also as in version 35. -RvAllDrawn: platforms and the sea are drawn when a hill or a town hides them. -RvDeckAnew: shadows of bridges and high pavements are made again in each frame. */
	bool bAllDrawn = FParse::Param(FCommandLine::Get(), TEXT("RvAllDrawn")), bDeckAnew = FParse::Param(FCommandLine::Get(), TEXT("RvDeckAnew"));
	bool bTreesFixed = false;        ///< A trial, only with -RvTry=fixed: tells the engine that trees never move.
	bool bLooseUnlit = false; ///< See SetLooseUnlit.
	void SetAllDrawn(bool bOn);
	void SetDeckAnew(bool bOn);
	void SetTreesFixed(bool bOn);
	void SetLooseUnlit(bool bOn); ///< What drives and walks gives no soft light and no soft shade: below Ultra, FRvRichness::bLooseLit.
	static void KeepShadow(UPrimitiveComponent* C, EShadowCacheInvalidationBehavior How);
	int64 Sent = 0, Spared = 0;      ///< Things sent again to the graphics card, and those that were left alone.
	bool bStill = FParse::Param(FCommandLine::Get(), TEXT("RvNoWind")); ///< Grass does not move.
	bool bAllFar = FParse::Param(FCommandLine::Get(), TEXT("RvFarSmall")), bFlatShades = FParse::Param(FCommandLine::Get(), TEXT("RvFlatShades"));
	/** Signals beside each other hang on one bridge over their tracks. Only the picture; -RvNoSignalBridges: each on its own post, as before. */
	struct FSignalBridge { rv::art::SignalBridge Is; std::vector<rv::art::Placement> Parts; bool bChecked = false, bFits = false; };
	std::vector<FSignalBridge> SignalBridges;
	TMap<uint32, int32> BridgeOf;            ///< For each signal on a bridge: which one.
	rv::RailsPtr BridgesFor;              ///< The signals that were looked at,
	rv::NetworkPtr BridgesOn;                ///< and the tracks.
	void FindSignalBridges();
	bool IsFlat(const UInstancedStaticMeshComponent* Part) const; ///< Lies on the ground, see art::LiesFlat.
	void ShadeFlat(bool bShade);
	TArray<bool> LowPlants;          ///< For each of the PlantMeshes: a bush.
	void ShadeTrees();
	/** So far, in radians, may the light turn at once: what it moves stays smaller than a pixel. -RvSunStep=DEGREES: always this much, 0: in every frame. */
	double SunStepFor(const FVector& Way) const;
	FVector ToSun() const;                   ///< As the light stands in the picture.
	void TurnSun(double Degrees);            ///< So far away from where it stood.
	static bool IsLumenOn();
	int32 Waiting() const { return Busy; }   ///< Pieces that are still being made.
	bool IsComplete() const { return bComplete; }
	/** What the picture still waits for: a bit for each ERvPart. */
	enum class ERvPart : uint8 { Land, Lines, Homes, Plants, COUNT };
	uint32 WaitsFor() const { return Lacks; }
	bool bHurry = false;                     ///< Behind the loading picture more may be done in a frame. -RvNoHurry: never.
	double LandMs = 3;                                  ///< The land may take this long in a frame to change its pieces. More behind the loading picture.

	const rv::World* Peek(float Delta, double& Part) const; ///< For cameras: the world as it is, at almost any moment. Null while a step runs. Part: how far the picture of this frame is ahead of it, in steps; less than 0 is behind. Use it at once and don't keep it.
	TArray<FVector> MoreEyes;                ///< Metres. Extra cameras: land, houses, trees and vehicles are shown around these too.
	double EyesTo(const FVector& P) const { double D = FVector::Dist(P, ViewPoint); for (const FVector& E : MoreEyes) D = FMath::Min(D, FVector::Dist(P, E)); return D; } ///< Metres from the nearest camera.
	TOptional<rvui::Photo> Pose;             ///< The hour and the weather for a picture. Only this screen, and nothing in the rules.
	/* For the checks, see RvChecks.cpp. */
	const rvui::Glass& GlassNow() const { return Glass; }
	bool WashReady(rvui::Wash Which) const;                 ///< These colours lie on the land now. None: no colours at all.
	int32 GlassParts() const { return Seen.Num(); } ///< Parts that are not drawn as usual now.
	bool NearThing(const FString& Name, const FVector2D& Place, FVector& Found) const; ///< For pictures: the thing near the camera with this name (RvNearName) that has the most in it, within 700 m.
	int32 ShoresNear(const FVector2D& Place, double Around) const; ///< Strips along the water that are shown there.
	void HideShores(bool bHide);
	void UseGlass(const rvui::Glass& Now);   ///< Call in each frame: what is see-through or hidden.
	void Redraw(const FVector2D& Place, double Around = 150); ///< Makes the things there again, after a change that only the picture shows.
	void AddLife(); ///< People near the camera.
	void AddAnimals(); ///< After AddLife, because some run away from people: RvAnimals.cpp.
	bool ReadPack(); ///< False when the deer of the pack are not there. Then ours are shown.
	void ShowPack(const std::vector<rv::art::Deer>& Deer);
	bool PackPulls(); ///< Whether the horses, donkeys and oxen of the pack are there too. Then they go before the carts near the camera.
	bool PackFarm();  ///< The same for its cows, pigs, sheep, goats and hens.
	bool FindDeer(const FVector2D& Near, FVector2D& Found) const;
	bool bFrighten = false;                  ///< For pictures of deer that run from the camera.
	bool bTame = false;                      ///< For pictures of pigeons: they come down and stay.
	TArray<FVector> ShownOf(int32 Piece, const FVector2D& Near, double Far) const; ///< For checks: where the graphics card was told to draw this moving piece, in metres.
	TArray<FVector> DeerSeen;                ///< Those of the pack in this frame, in metres.
	bool bWantWalkers = false;               ///< For -RvAt=person: fill the list below.
	TArray<FVector4> WalkersSeen;            ///< Every piece of the people who walk near the camera in this frame: its place in metres, and in W the direction it looks, in degrees.
	void UpdateBoarding(double Now); ///< People who get on and off, and who carry goods: RvBoarding.cpp.
	void PoseBoard(double Fill, uint64 Id, const FVector& At, std::vector<rv::art::Placement>& Parts); ///< Who is on board of a vehicle at `At`: after its pieces, before SitIn.
	rv::art::LifeView PeopleView(double Far); ///< For all people near the camera in this frame.
	uint64 PeopleFrame = 0;
	struct FStopCrowd { std::array<double, 15> Of{}; std::vector<rv::art::Placement> All; }; ///< The places of all who can ever wait there, and the kerb that they are right for.
	TMap<uint32, FStopCrowd> StopCrowds; ///< Of the bus stops that were near the camera.
	double PeopleSeconds = 0, PeoplePassed = 0; ///< When that frame was, and how long after the one before.
	rv::art::Folk FolkAt(double X, double Y); ///< RvFolkAt for the square of 64 m around it, which is remembered.
	int32 WaitersWhole() const; ///< See FRvNearPose::Whole: for each platform or stop.
	double Pace() const { return Evening->Now.Pace; } ///< How fast the time of the game goes: 0 stands still, 1 as usual, 2 and 4 faster.
	void SetPace(double Times);
	void WantChart(bool bOn) { bChart = bOn; } ///< The map window is open or not.
	TFunction<void(const rv::World& W, double Seconds, const rv::Parallel& Threads)> WhenStill; ///< The map window looks at the world here: at most once in a frame, on the thread of the game, while the rules stand still. Seconds: real ones since the last time.
	FVector ViewPoint = FVector::ZeroVector; ///< Metres. The player sets this before each frame.
	FVector2D WashWish = FVector2D::ZeroVector; ///< Metres: what the camera looks at, for the colours on the land.
	rvui::Wash WashHand = rvui::Wash::None;  ///< What helps with the tool in the hand. -RvNoDepths: never.
	double WashFar = 700;                    ///< And from how far.
	bool bAwake = false;                     ///< The sky of a test follows the rules, because a picture asked for an hour.
	double SkyWhite = -1, SkyWet = -1;       ///< Snow and wet ground as the picture shows them now.
	FVector ViewWay = FVector(1, 0, 0);      ///< Where the camera looks.
	UPROPERTY() TObjectPtr<class UTexture2D> WeatherMap; ///< Snow and wet ground for each place, 128 x 128 over the whole map.
	UE::Tasks::TTask<TSharedPtr<TArray<FColor>>> WeatherTask;
	double WeatherAge = 1e9;
	UPROPERTY() TObjectPtr<class UMaterialParameterCollection> SkyValues; ///< Wet, white and lit, for all materials.
	double ShownYear[4] = {-2, -2, -2, -2}; ///< What the materials know of the season. Each world of the engine starts with the numbers of the file, so this lives as long as one world.
	UPROPERTY() TArray<TObjectPtr<class USpotLightComponent>> BeamLights; ///< The two beams of the nearest lighthouse.
	std::shared_ptr<const rv::MapPlan> MarksOf; ///< The map whose lighthouses, transmitters and other objects are shown,
	std::shared_ptr<const rv::Lands> MarksWith; ///< and what players placed and removed since.
	/** The vehicle in which the player sits at the place of the driver, as it is drawn in this frame. See Docs/driver-view.md. */
	struct FRvDriven
	{
		uint32 Id = 0;                     ///< The camera asks for this one. 0: for none.
		double Most = 30;                  ///< Metres in a second at which its dial ends.
		TOptional<rv::art::Frame> Is;      ///< Where its seat is now. None: it is not drawn, as in a depot.
		rv::art::Seat Seat;
		double Speed = 0, Pulls = 0, Wheel = 0; ///< What moves in the cab, softly.
		rv::art::V3 Ahead;
		rv::art::Wipers Wipers;
	} Driven;
	double MastAhead() const; ///< Metres from the eyes of the driver, along the track, to the next mast of the overhead line. -1: none.
	void SitIn(const rv::art::Seat& Seat, const rv::art::Frame& Is, const rv::art::V3& Company, double Speed, double Fill, float Delta, std::vector<rv::art::Placement>& Parts); ///< Changes the pieces of the vehicle into what its driver sees.
	void LightCab();
	UPROPERTY() TObjectPtr<class UPointLightComponent> CabLight;
	UPROPERTY() TArray<TObjectPtr<class UPointLightComponent>> LampLights; ///< For the lamps nearest to the camera.
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> PoolPart; ///< Light on the ground below all other lamps.
	TSharedPtr<struct FRvNightShown> Night;
	rv::art::NightNow NightIs{0, 0};         ///< How many lamps and windows are lit, from 0 to 1.
	float LitWindows = 0;                    ///< The part of the windows with light.
	double LitAsked = -1e9;
	bool bBuilding = false;                  ///< A tool is in the hand: then the night is as clear as the day.
	rv::Daylight Light;                      ///< Sun and moon now.
	rv::Weather Sky;                         ///< The weather at the camera now.
	FVector ViewSpeed = FVector::ZeroVector;
	double BrushMs = 0, StreamMs = 0;

protected:
	static constexpr int32 GridSize = 64;
	void BuildSky();
	void BuildWater();
	void ShowWaters(const TArray<TPair<int32, rv::WaterShape>>& Waters);
	void ShowSluices();
	void ShowAqueducts();
	void MakeWorld();
	void StartStep();
	bool Settle();                           ///< Waits until the rules have nothing to do. True: there was a new step.
	bool Breathe(float Delta);               ///< While no time goes on, or another world comes. False: this world has gone.
	static FRvStepped TakeStep(FRvShared& Shared, URvEvening& Evening, const FRvMoment& Before);
	float SinceSheets = 0;
	bool bNext = false;                      ///< The level was opened again for the next world.
	void Adopt(const FRvStepped& Step);
	void TouchTiles(const std::vector<int>& Tiles);
	void UpdateMovers(float Delta);
	void UpdateTraffic(float Delta);
	void UpdateNear(float Delta);            ///< Building sites, headquarters, banks and so on: see RvNear.h.
	void NearLamps(std::vector<rv::art::NightLight>& All) const; ///< Their lamps. Metres.
	void UpdateNight(double Lamps);          ///< Light of lamps on the ground, see RvNight.cpp. Lamps: the part that is lit.
	bool HasNight(const FVector& Place, double Far) const; ///< Whether a vehicle there shows its lamps now.
	void ShowNight(const rv::art::NightPose& Pose);
	void UpdateSmoke(float Delta);
	/* See RvTrails.cpp. */
	struct FRvTrails& Trails();
	void TrailPlane(uint32 Id, int32 Model, const rv::art::Frame& F, double High);
	void SmokeShip(uint32 Id, int32 Model, const rv::art::Frame& F, double Speed, bool bMoored, bool bBroken, float Delta);
	void SmokeTrouble(uint32 Id, bool bBroken, const rv::art::V3& At, const rv::art::V3& Back, double Size, float Delta); ///< Dark smoke of a train or ship that has broken down. Call it for the healthy ones too: it goes away softly.
	void SmokeRoad(uint32 Id, const rv::art::RoadArt& Art, std::span<const rv::art::V3> Holds, double Speed, bool bPulls, bool bBroken, float Delta);
	void AddTrails(TArray<FRvSoft>& Out);
	void ShowLoose();
	void Puff(const FVector& Place, const FVector& Speed, float Size, float Grow, float Life, const FLinearColor& Colour);
	void UpdateLines();
	void UpdateHomes();
	void FollowNetwork();
	void UpdatePreview();
	void UpdateWash(float Delta);
	void UpdateLand();
	double LandUntil = 0;            ///< After this moment the land changes no more pieces in this frame.
	void Visit(int32 Index, bool bShow, double Now);
	bool WantsDetail(const FRvNode& Node) const;
	void Split(int32 Index);
	void Ask(int32 Index);
	void Touch(int32 Index, const rv::LandRect& Rect);
	void PaintTowns();
	void UpdatePlants();
	void UpdateGlass();
	void See(UInstancedStaticMeshComponent* Part, uint8 How); ///< 0 as it is, 1 with the material that can be looked through, 2 not at all.
	rvui::Glass Glass;
	TMap<UInstancedStaticMeshComponent*, uint8> Seen; ///< Only those that are not as usual.
	void UpdateGrass();
	void BlowGrass();
	void MoveTrains(float Delta);
	URvPatchComponent* AddPatch(UMaterialInterface* Material, bool bShadow);
	UInstancedStaticMeshComponent* AddInstances(UStaticMesh* Mesh, const TArray<FTransform>& Where);
	bool OnlyChanges(UInstancedStaticMeshComponent* Part, const TArray<FTransform>& New, const TArray<float>* Tint);

	TSharedPtr<FRvShared, ESPMode::ThreadSafe> Shared;
	TSharedPtr<TQueue<FRvMade, EQueueMode::Mpsc>, ESPMode::ThreadSafe> Made;
	TSharedPtr<TQueue<FRvPlants, EQueueMode::Mpsc>, ESPMode::ThreadSafe> Grown;
	TSharedPtr<TQueue<FRvGrass, EQueueMode::Mpsc>, ESPMode::ThreadSafe> Mown;
	FVector2D GrassWind = FVector2D::ZeroVector, GrassDrift = FVector2D::ZeroVector; ///< How far grass leans, from 0 to 1, and how far the gusts have run, in metres.
	TArray<FRvTuft> Tufts;               ///< Squares of grass around the camera. Each has a fixed place in a turning grid.
	TArray<FRvNode> Nodes;
	int32 ForgetNext = 0;                    ///< The piece that UpdateLand looks at next, to see whether anybody still needs it.
	rv::Vec2 LandHalf{1e9, 1e9};     ///< The map ends there. Beyond it the land is coarser.
	TArray<int32> Asking;
	TMap<int32, FRvCell> Cells;
	TArray<TArray<UInstancedStaticMeshComponent*>> SparePlants;
	int32 Busy = 0, BusyPlants = 0, Frame = 0;
	bool bComplete = false;
	uint32 Lacks = 0;
	void NotYet(ERvPart What) { bComplete = false; Lacks |= 1u << uint32(What); }
	double WaitedForWorld = 0;
	double SimTime = 0;
	double Owed = 0;                         ///< Real seconds that the GameLoop has not got yet.
	bool bChart = false;
	double SinceStill = 0;
	TSharedPtr<const FRvMoment, ESPMode::ThreadSafe> Moment;
	UE::Tasks::TTask<FRvStepped> Stepping;
	rv::Vec2 HomePlace;
	int32 PlantSlot[rv::art::piece::COUNT];
	int32 BareSlot[rv::art::piece::COUNT]; ///< The same tree without leaves, or -1.
	rv::Season Year;                 ///< What the trees show now, see UpdateYear.
	void UpdateYear();
	UStaticMesh* HomeMesh(const FRvHomeCell& C, int32 Piece);
	UStaticMesh* TownMesh(int32 Piece, bool bBare, bool bSimple);

	TSharedPtr<TQueue<FRvLines, EQueueMode::Mpsc>, ESPMode::ThreadSafe> Laid;
	TMap<int32, FRvLineCell> LineCells;
	rv::NetworkPtr ShownNet;
	uint32 PaintsShown = 0;               ///< RvPaintTurn() of what stands now.
	rv::LayoutPtr LaysOf;                    ///< The stations for which Lays was made.
	TArray<FRvLay> Lays;                     ///< Bays beside a lane.
	std::shared_ptr<const std::vector<rv::TownSpot>> TownsOf; ///< The towns for which GrownTo was made.
	std::shared_ptr<const std::vector<rv::TownSpot>> SandsOf; ///< The towns for which Sands was made.
	TSharedPtr<const TMap<uint32, FVector>, ESPMode::ThreadSafe> Sands; ///< In the south: middle and radius of each town, as large as the land shows it. Else null.
	TMap<uint32, int32> GrownTo;             ///< The most that each town was: 0 a village, 1 a town, 2 a city.
	rv::HousesPtr ShownHouses;
	std::shared_ptr<const rv::Buildings> ShownHomes;
	rv::SitesPtr ShownSites;
	std::vector<std::pair<int32, int32>> ShownHeads;  ///< Headquarters, for the lawns that make room.
	std::map<uint32_t, bool> Awake;
	std::shared_ptr<const std::map<uint32_t, double>> ShownTrade;
	TMap<uint32, double> Runs;               ///< How long each industry has worked, for its wheels.
	rv::LayoutPtr ShownLayout;
	TSharedPtr<const FRvInfos, ESPMode::ThreadSafe> ShownInfos;
	TMap<uint32, int32> StationLooks;    ///< Company, style and freight of each station, as they are shown.
	rv::RailsPtr ShownRails;
	rv::StreetsPtr ShownStreets;
	rv::HarboursPtr ShownHarbours;
	TSharedPtr<const FRvMoment, ESPMode::ThreadSafe> Earlier; ///< The step before this one.
	TMap<uint32, float> DoorsOpen;           ///< Of buses and trams at a stop.
	TMap<uint64, float> Barriers;            ///< How far the arms of each level crossing are down.
	TArray<FRvSpeaker> Speakers;             ///< What plays now.
	TArray<FRvLater> Later;                  ///< Sounds that happen once, some after a delay.
	rv::Backdrop Background;
	double SoundClock = 0;
	UPROPERTY() TArray<TObjectPtr<class UAudioComponent>> Players; ///< All that were made, also those that are silent.
	int32 WavesRead = 0;                     ///< How far all sounds have been asked for: eight places for each.
	UPROPERTY() TMap<FString, TObjectPtr<class USoundWave>> Waves;
	UPROPERTY() TObjectPtr<class UAudioComponent> MusicPlayer;
	TSharedPtr<struct FStreamableHandle> SongRead; ///< The file of the song that begins. Reading it at once held up the picture for 73 ms.
	float NatureCut[7] = {};
	UPROPERTY() TArray<TObjectPtr<class UAudioComponent>> NaturePlayers; ///< Three that go on, small waves, reeds and road works, and four for calls.
	int32 NatureKind = 0, NatureWhich = 0;   ///< How many of those recordings are read.
	std::vector<rv::art::Caller> Callers;    ///< Animals near the camera, as AddAnimals shows them.
	FVector LapAt = FVector::ZeroVector, ReedsAt = FVector::ZeroVector; ///< The nearest edge of the water and reeds, in metres.
	double LapFar = 1e9, ReedsFar = 1e9;
	FVector DugAt = FVector::ZeroVector;     ///< The nearest digger or roller of road works,
	double DugFar = 1e9;                     ///< how far it is, in metres,
	uint32 DugId = 0;                        ///< and its road.
	void PlaySounds(float Delta);
	/** Sounds of the world while the player sits in a cab: lets less of a player through. -RvNoHush: as loud as outside. @param Cut What it let through before, in hertz. @return How loud it is then, from 0 to 1. */
	float Hush(class UAudioComponent* Player, float& Cut, bool bOwn, bool bTunnel);
	float Shut = 0;                          ///< 1: inside a cab. It glides.
	rv::art::Cab HushedBy = rv::art::Cab::None;
	void PlayNature(float Delta);            ///< Animals, small waves and reeds close to the camera. RvNature.cpp.
	void PlayMusic(float Real);
public:
	void WantSheet(const rvui::Ask* Ask, int32 Slot = 0);    ///< Which window of the library Ui is open in this place. Null: none. Makes it at once.
	TSharedPtr<const rvui::Sheet, ESPMode::ThreadSafe> UiSheet(bool& bFresh, int32 Slot = 0) const; ///< Fresh: made for the question as it is now.
	TSharedPtr<const rvui::Sheet, ESPMode::ThreadSafe> UiNow[RV_PANES]; uint32 UiNowVersion[RV_PANES] = {}; uint64 UiNowTick[RV_PANES] = {};
	rvui::Hand TakeHand(const rvui::Ask& Ask);                          ///< A tool of the library Ui in the hand: see Docs/tools.md.
	rvui::Reply UseHand(const rvui::Hand& Hand, const rvui::Mouse& Mouse);
	std::optional<rvui::Load> LiftUi(const rvui::Ask& Ask, const rvui::Spot& Spot); ///< Dragging in windows: see Docs/keys.md.
	rvui::Landing OverUi(const rvui::Load& Load, const rvui::Ask& On, const rvui::Spot& Spot);
	TSharedPtr<const TArray64<uint8>, ESPMode::ThreadSafe> OwnRide(rv::Good What, int32 Number) const; ///< The picture of a vehicle with a model of its own, as a PNG: see rvui::DrawRide. Null: it has none.
	double Shaking = 0;  ///< The ground trembles below the camera, 0 to 1. For the player's camera: a few centimetres at most.
	bool bHold = false;  ///< The picture of the whole map is being made: the world stands still. The player sets it in each frame.
	bool WithWorld(TFunctionRef<void(const rv::World&)> Work);           ///< Between two steps, on the thread of the game. False: there is no world yet.
	rv::SkyChoices SkyIs;     ///< With which Light was made.
	double SkyShift = 0; ///< Seconds that the weather is ahead, for a test that looks at a snowfall.
	bool NextSnowfall(const rv::Vec2& At, double& From, double& Until) const;
private:
	void Hear(const FRvHeard& Heard);
	class USoundWave* WaveOf(rv::Sound Sound, const rv::Timbre& Timbre);

	/* Models and sounds of add-ons, in RvOwn.cpp. */
	void UpdateOwn();
	void EndOwn();
	TSharedPtr<const struct FRvOwnTone, ESPMode::ThreadSafe> OwnTone(rv::Sound Sound, const rv::Timbre& Timbre) const;
	class USoundWave* OwnWave(const TSharedPtr<const struct FRvOwnTone, ESPMode::ThreadSafe>& Tone, bool bGoesOn, double Start);
	TMap<FString, TSharedPtr<const struct FRvOwnTone, ESPMode::ThreadSafe>> OwnTones; ///< By the name of the file that they replace.
	TMap<int32, TSharedPtr<const TArray64<uint8>, ESPMode::ThreadSafe>> OwnRides; ///< By 65536 times its kind, and its number.
	TSharedPtr<struct FRvOwnRead, ESPMode::ThreadSafe> OwnRead; ///< What a worker reads, or what waits to be shown.
	TFuture<void> OwnReading;
	int32 OwnShown = 0;                      ///< Models of it that are shown.
	uint32 OwnFiles = 0;                     ///< URvEvening::Files when it was read.
	bool bOwnBegun = false, bOwnStands = false, bOwnLaid = false; ///< Stands: some of them belong to something that does not move. Laid: to a track.
	FRvSpeaker* Begin(rv::Sound Sound, const rv::Timbre& Timbre, uint64 Key, bool bOnce, bool bEverywhere, const rv::Vec3& Place);
	struct FRvTurn { int32 From = 0, To = 0; float T = 1; };
	TMap<uint32, float> LeafShut;            ///< How far the barriers of each bridge that opens are down.
	TMap<uint64, FRvTurn> Turned;            ///< Where the beam of each switch lies, and which beam of a crossing is up.
	TArray<struct FRvJoint> Joints;          ///< All switches and crossings of beams and guideways.
	rv::NetworkPtr JointsOf;                 ///< The network that they belong to. Held, or a new one could get the same address.
	TMap<uint32, float> Clear, Open;         ///< How far the arm of each signal and the doors of each depot have moved.
	TArray<FRvPuff> Puffs;
	int32 HearthsNear = 0;                   ///< Chimneys of homes within 600 m, in the last frame.
	TSharedPtr<struct FRvTrails> TrailsShown;
	TSharedPtr<struct FRvMoving> Moving;      ///< Doors, landing gear, cranes, lamps: RvTraffic.cpp.
	TSharedPtr<struct FRvBoarding> Boarding;
	struct FCarDoor { float Open = 0; double Until = 0; bool bLeft = true; };
	TMap<uint64, FCarDoor> CarDoors;          ///< Train << 8 | wagon. Set by UpdateBoarding, and shown with the train.
	struct FGangway { uint32 Ship = 0, Slab = 0; rv::art::V3 Quay, Deck; };
	TArray<FGangway> Gangways;                ///< Those of this frame, for the people who walk over them.
	TMap<FIntPoint, rv::art::Folk> FolkSeen;  ///< For FolkAt,
	std::shared_ptr<const rv::Buildings> FolkOf; ///< as long as these houses stand.
	TSharedPtr<struct FRvLife> LifeShown;     ///< People near the camera: RvTraffic.cpp.
	TSharedPtr<struct FRvAnimals> AnimalsShown; ///< RvAnimals.cpp.
	TSharedPtr<struct FRvPack> Pack;
	std::vector<rv::art::Deer> Pullers;       ///< Animals of the pack before the carts and on the farms of this frame.
	UPROPERTY() TArray<TObjectPtr<class USkeletalMesh>> PackSkins; ///< In the order of FRvPack::EKind.
	UPROPERTY() TArray<TObjectPtr<class UPoseableMeshComponent>> PackParts; ///< One for each animal that was ever near at the same time.
	std::vector<rv::art::Wake> Wakes;         ///< Ships of this frame that gulls go with.
	UInstancedStaticMeshComponent* PuffPart = nullptr;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> RainPart; ///< Drops and flakes around the camera.
	double Seconds = 0;
	TOptional<FRvWish> Wished;
	TSharedPtr<FRvAnswer> Answered;
	TSharedPtr<TQueue<TSharedPtr<FRvAnswer>, EQueueMode::Mpsc>, ESPMode::ThreadSafe> Answers;
	uint32 AnsweredChanges = 0;
	bool bAnswering = false;
	TMap<int32, TArray<UInstancedStaticMeshComponent*>> SparePieces;
	int32 BusyLines = 0;
	TSharedPtr<TQueue<FRvHomes, EQueueMode::Mpsc>, ESPMode::ThreadSafe> Housed;
	TMap<int32, FRvHomeCell> HomeCells;
	int32 BusyHomes = 0;

	struct FPlanned { TSharedPtr<FRvPreview> Preview; };
	struct FPondered { uint32 Turn = 0; rvui::Preview Seen; TSharedPtr<FRvPreview> Look; TSharedPtr<FRvGhost> Ghost; };
	TSharedPtr<TQueue<TSharedPtr<FPondered>, EQueueMode::Mpsc>, ESPMode::ThreadSafe> Ponderings;
	/* Colours on the land: RvWash.cpp. */
	TSharedPtr<TQueue<TSharedPtr<FRvPreview>, EQueueMode::Mpsc>, ESPMode::ThreadSafe> Washings;
	TSharedPtr<FRvPreview> WashShown;
	rvui::Wash WashIs = rvui::Wash::None;
	FVector2D WashAt = FVector2D::ZeroVector;
	double WashHalf = 0, WashAge = 0;
	uint32 WashChanges = 0;
	bool bWashing = false, bWashClear = false;
	bool bPondering = false;
	uint32 NextTurn = 0;
	std::function<rvui::Preview(const rv::Terrain&)> NextPonder;
	TSharedPtr<TQueue<FPlanned, EQueueMode::Mpsc>, ESPMode::ThreadSafe> Thought;
	TSharedPtr<FRvPreview> Preview, Mark, Fresh;
	/* The building that a tool would place, half clear: RvGhost.cpp. */
	TSharedPtr<FRvGhost> Ghost, GhostShown;
	UPROPERTY() TObjectPtr<USceneComponent> GhostRoot;
	UPROPERTY() TMap<int32, TObjectPtr<UInstancedStaticMeshComponent>> GhostParts;
	UPROPERTY() TObjectPtr<URvPatchComponent> GhostBody;
	TSharedPtr<FRvGhost> TriedGhost;         ///< Of TryGhost.
	FLinearColor GhostLook = FLinearColor(0, 0, 0, 100); ///< The colour of its stripes, and in A how far they are apart: centimetres.
	void PaintGhost(UPrimitiveComponent* Part) const;
	void UpdateGhost();
	UInstancedStaticMeshComponent* GhostPart(int32 Piece);
	std::vector<rv::Draft> DrawingMore, PlannedMore; ///< The drafts after the first, built with it.
	TOptional<rv::Draft> Drawing, Planned;  ///< What the player draws now, and what was worked out last.
	uint32 Changes = 1, PlannedChanges = 0; ///< Counts the changes of the world.
	uint32 Marked = 0;
	bool bPlanning = false;

	UPROPERTY() TObjectPtr<class UVolumetricCloudComponent> Cloud;
	UPROPERTY() TObjectPtr<class UDirectionalLightComponent> SunLight;
	FVector SunShown = FVector::ZeroVector;  ///< Where the light comes from in the picture. It follows the rules in steps: SunStepFor.
	UPROPERTY() TObjectPtr<class USkyLightComponent> SkyLight;
	UPROPERTY() TObjectPtr<class UExponentialHeightFogComponent> Mist;
	UPROPERTY() TObjectPtr<class UPostProcessComponent> Grade;
	void UpdateSky(float Delta);
	UPROPERTY() TArray<TObjectPtr<URvPatchComponent>> Kept;
	TMap<uint32, URvPatchComponent*> LockWater; ///< The water in the chamber of each lock that is at work. It only moves up and down. In Kept as well.
	TArray<URvPatchComponent*> BridgeWater;     ///< The water on each aqueduct. In Kept as well.
	TMap<int32, URvPatchComponent*> ExtraWater; ///< For each tile of land with water that the map does not have. They are in Kept as well.
	UPROPERTY() TArray<TObjectPtr<URvPatchComponent>> Spare;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> KeptPlants;
	UPROPERTY() TObjectPtr<URvPatchComponent> PreviewPart;
	UPROPERTY() TObjectPtr<URvPatchComponent> WashPart;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Vehicles; ///< Four for each train.
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> PlantMeshes;
	UPROPERTY() TMap<int32, TObjectPtr<UStaticMesh>> BareMeshes; ///< For each piece that loses its leaves, SM_..._Winter.
	UPROPERTY() TMap<TObjectPtr<UStaticMesh>, TObjectPtr<UStaticMesh>> SimpleMeshes; ///< For a model with leaves its simpler one, see FRvRichness::bCalm: only loaded when asked for.
	UStaticMesh* Simpler(UStaticMesh* Full);
	void EndTrees(UInstancedStaticMeshComponent* Part, int32 Kind) const;
	UStaticMesh* PlantMesh(int32 Kind) { return Showing.bCalm ? Simpler(PlantMeshes[Kind]) : PlantMeshes[Kind].Get(); }
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> PieceMeshes;
	TSet<const UStaticMesh*> BareSkins;      ///< The same for those on which no snow stays (art::KeepsBare).
	TSet<const UStaticMesh*> FlatMeshes;     ///< Some of the PieceMeshes, which keep them.
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> GrassMeshes;
	UPROPERTY() TObjectPtr<UStaticMesh> LocoMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> WagonMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> SleeperMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> PlaneMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> PuffMesh;
	UPROPERTY() TObjectPtr<UMaterialInterface> ArtMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> GlassMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> OwnMaterial; ///< For models of add-ons with a picture on them.
	UPROPERTY() TObjectPtr<class UMaterialParameterCollection> GlassValues;
	UPROPERTY() TObjectPtr<UMaterialInterface> LandMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> WaterMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> RiverMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> FieldMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> RoadMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> PavementMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> BallastMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> VergeMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> ShoreMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> DitchMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> WindMaterial; ///< M_Grass that moves.
	UPROPERTY() TObjectPtr<UMaterialInterface> ShoulderMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> RailMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> CloudMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> PreviewMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> WashMaterial;
	TSharedPtr<struct FRvNearShown> NearShown;
	UPROPERTY() TArray<TObjectPtr<class UTextRenderComponent>> KeptWords; ///< Names on boards.
	/* Last, because it is large: the engine keeps the places of the members above in 16 bits. */
	FRvLoose Loose;
};
