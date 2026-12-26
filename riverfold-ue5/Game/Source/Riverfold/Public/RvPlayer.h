// The camera, the tools and the speed test.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "RvPlayer.generated.h"

class ARvWorld;
class UCameraComponent;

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
	int32 Tool = 0;                    ///< 0 is looking around, then the brushes of rv::Brush.
	double Radius = 45, Strength = 1;
	bool bHelp = true, bFollow = false, bHasPoint = false, bTest = false, bLoading = false;
	float Loaded = 0;                  ///< From 0 to 1.
	FVector Point = FVector::ZeroVector;
	TArray<float> Recent;              ///< The last frame times.

private:
	void Load(float Delta);
	void Play(float Delta);
	void PressKeys(float Delta);
	void RunTest(float Delta);
	void FinishTest();
	void PlaceCamera(float Delta);

	/* Metres and degrees. The camera follows the wanted values softly. */
	FVector Focus = FVector::ZeroVector, WantedFocus = FVector::ZeroVector;
	double Distance = 700, WantedDistance = 700, Yaw = -60, WantedYaw = -60, Pitch = -35, WantedPitch = -35;
	double Level = 0, FocusHeight = 0;
	FVector2D Mouse = FVector2D::ZeroVector;
	bool bDragging = false;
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
	TArray<FRvFrame> Frames;
};

UCLASS()
class ARvHud : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;
};

UCLASS()
class ARvGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ARvGameMode();
	virtual void StartPlay() override;
};
