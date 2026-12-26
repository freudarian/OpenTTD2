// The camera, the tools and the speed test.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "RvSim.h"
#include "RvPlayer.generated.h"

class ARvWorld;
class UCameraComponent;

/** The numbers of the tools on the bar. The brushes come first, in the order of rv::Brush. */
enum ERvTool { RvLook, RvRaise, RvLower, RvSmooth, RvFlatten, RvDrawRoad, RvDrawTrack, RvTrain, RvRemove, RvUndo, RvTools };

struct FRvFrame { float Time, Ms, Game, Render, Gpu, Brush, Stream; int32 Part; };

UCLASS()
class ARvPlayer : public APawn
{
	GENERATED_BODY()
public:
	ARvPlayer();
	virtual void BeginPlay() override;
	virtual void Tick(float Delta) override;

	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<ARvWorld> World;
	int32 Tool = RvLook;
	double Radius = 45, Strength = 1;
	bool bHelp = true, bFollow = false, bHasPoint = false, bTest = false, bLoading = false;
	float Loaded = 0;                  ///< From 0 to 1.
	FVector Point = FVector::ZeroVector;
	TArray<float> Recent;              ///< The last frame times.

	/* Drawing roads and tracks. */
	bool bChain = false;               ///< The first point is chosen.
	FVector2D From = FVector2D::ZeroVector, Way = FVector2D::ZeroVector; ///< Metres. Way is a place in the direction to leave.
	double FromUp = 0, Up = 0;         ///< Metres above the ground.
	bool bHasWay = false, bPulling = false, bStraight = false, bOverBar = false;
	rv::Draft Draft;
	rv::Target Target;                 ///< What the remove tool would take.
	FString Message;                   ///< Shown for a few seconds.
	double MessageTime = 0;
	bool bGoodNews = false, bShowPanels = false;
	static FBox2D BarButton(int32 Tool, const FVector2D& Screen); ///< Where a tool lies on the screen.

private:
	void Load(float Delta);
	void Play(float Delta);
	void PressKeys(float Delta);
	void RunTest(float Delta);
	void FinishTest();
	void PlaceCamera(float Delta);
	void FindPlaces();
	const TCHAR* QuickName() const { return bTest ? TEXT("test") : TEXT("quick"); }
	void UseTool(float Delta, const FVector& Start, const FVector& Direction);
	void ChooseTool(int32 NewTool);
	void EndChain();
	bool BuildDraft();
	void Tell(const FString& Text, bool bGood);
	void Undo();
	rv::Draft MakeDraft(const FVector2D& To) const;
	FVector2D Aim(const FVector& Start, const FVector& Direction) const;

	/* Metres and degrees. The camera follows the wanted values softly. */
	FVector Focus = FVector::ZeroVector, WantedFocus = FVector::ZeroVector;
	double Distance = 700, WantedDistance = 700, Yaw = -60, WantedYaw = -60, Pitch = -35, WantedPitch = -35;
	double Level = 0, FocusHeight = 0;
	FVector2D Mouse = FVector2D::ZeroVector;
	bool bDragging = false;
	double Dragged = 0;
	uint32 Stroke = 0;
	FVector Last = FVector::ZeroVector;

	double TestTime = -1, TestWait = 0;
	bool bShots = false, bOneShot = false;
	int32 Shot = 0, Settled = 0, LoadStep = 0;
	double LoadWait = 0;
	uint64 LastCycles = 0;
	FString TestName;

	bool bKeys = false;
	int32 KeyStep = 0;
	double KeyTime = 0, OldYaw = 0, OldDistance = 0, OldHeight = 0;
	FVector OldFocus = FVector::ZeroVector, Spot = FVector::ZeroVector;
	FString KeyReport;
	FVector2D Building = FVector2D::ZeroVector, Shaping = FVector2D::ZeroVector; ///< Free land for the tests.
	double SinceSave = 0;
	int32 Saves = 0, OldTrains = 0;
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
	void DrawLine(const ARvPlayer& P, float S);   ///< The panel, the side view and the marks for a road or track.
	void DrawBar(const ARvPlayer& P, float S);
	void DrawCompany(const ARvPlayer& P, float S);
	uint32 NewsId = 0;
	double NewsTime = 0;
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
