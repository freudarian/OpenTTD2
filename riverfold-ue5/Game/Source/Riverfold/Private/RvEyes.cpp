/* All cameras beside the hands of the player: the one that travels behind the main menu, riding along with a vehicle, the small views in windows, what can be
   seen through, and pictures. How a camera moves, and what fades, stands in rvui/camera.h: here the engine gets it. See Docs/cameras.md.
   MoveEyes() comes first in each frame. Everything that needs the world asks ARvWorld::Peek(), and when a step of the rules runs just then the camera goes
   on as fast as it went: so the rules never wait for a camera, and no camera waits for them. */
#include "RvPaper.h"
#include "RvNear.h"
#include "RvWorld.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraTypes.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/TextureRenderTarget2D.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMemory.h"
#include "HighResScreenshot.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Tasks/Task.h"
#include "HAL/PlatformProcess.h"
#include "RenderingThread.h"
#include "RHICommandList.h"
#include "RHIGPUReadback.h"
#include "TextureResource.h"
#include "UnrealClient.h"
#include "rvart/icon.h"

using rvui::Deed;
using rvui::Thing;

namespace
{
	const FLinearColor EyeInk(0.93f, 0.9f, 0.82f), EyeDim(0.93f, 0.9f, 0.82f, 0.6f), EyeGold(1, 0.68f, 0.25f); // Over the land and on a dark screen. On paper: GRvInks.
	FString Words(const std::string& Text) { return FString(UTF8_TO_TCHAR(Text.c_str())); }
	FVector At(const rv::Vec3& P) { return FVector(P.x, P.y, P.z); }
	rv::Vec3 Of(const FVector& P) { return {P.X, P.Y, P.Z}; }

	constexpr int32 VIEW_WIDE = 480, VIEW_HIGH = 270; ///< Points of a small view.
	constexpr double VIEW_WAIT = 1.0 / 15;            ///< Seconds between two pictures of one view.
	constexpr int32 LARGEST = 16384;                  ///< Points on one side: more than this no graphics card can make at once.
	constexpr int32 TILE = 2048;                      ///< Points on one side of a piece of the whole map.
}

/** Pictures that are ready, or why not. Other threads write here. */
struct FRvShotDone { FString File, Wrong; };

struct FRvEyes
{
	/* The large camera, when something else than the player moves it. */
	TOptional<rvui::Shot> Shot;
	FVector RealEye = FVector::ZeroVector, RealAt = FVector::ZeroVector; ///< At the last moment that the world could be asked.
	FVector Speed = FVector::ZeroVector, SpeedAt = FVector::ZeroVector;  ///< Metres in a second.
	double Owed = 0;                         ///< Seconds since that moment.
	FVector Own = FVector::ZeroVector;       ///< Where the camera of the player would be.
	double Lens = 60;                        ///< Degrees that the camera has now.

	TUniquePtr<rvui::Tour> Tour;
	bool bAsked = false;                     ///< The player asked for this journey, in a game. Otherwise it is the one behind the main menu.
	bool bLetGo = false;                     ///< Keys that were down when it began, or that ended it, must come up first.
	bool bHeldBack = false;                  ///< It has just ended: the key that ended it does nothing else.
	FString Name;
	double NameAge = 0;
	FVector Next = FVector::ZeroVector;      ///< Where the next scene is.

	/* Darkness, while the land around a new place is made. */
	bool bLoads = false;
	int32 Frames = 0;
	double Waited = 0, Veil = 0;

	TOptional<rvui::Way> Along;              ///< Riding along with the vehicle that is followed. None: the player turns the camera.
	rvui::Chaser Chase;

	/* In the place of the driver: Along is Way::Ride. The keys, the mouse and the wheel go on to change what the camera of the player wants, and here that turns the head. */
	rvui::Driver Driver;
	rvui::Dash Dash;
	uint32 DashOf = 0;
	uint32 SitsIn = 0;
	double DashAge = 0, OldYaw = 0, OldPitch = 0, OldFar = 0;

	struct FView
	{
		rvui::Chaser Chase;
		rvui::Subject Subject;
		rvui::Way Way = rvui::Way::Round;
		uint64 Seen = 0;                     ///< The last frame in which its window was drawn.
		double Since = 1e9, Owed = 0;
		FVector Eye = FVector::ZeroVector;
		bool bPicture = false;
		int32 Faded = 0;                     ///< As a photo of an older time: see RvFade.
	};
	FView Views[RV_PANES];

	rvui::Fader Fader;
	rvui::Glass Glass;
	FVector Mouse = FVector::ZeroVector;

	/* Pictures. */
	bool bPhoto = false;                     ///< The window for photos is open.
	rvui::Photo Photo;
	TSet<FString> Names;                     ///< Of all pictures since the start.
	struct FPicture { rvui::Shoot What; int32 Frames = 0; bool bTaken = false; double Waited = 0, Shape = 0; FString File; };
	TOptional<FPicture> Picture;
	FDelegateHandle Taken;
	TSharedPtr<TQueue<FRvShotDone, EQueueMode::Mpsc>, ESPMode::ThreadSafe> Done = MakeShared<TQueue<FRvShotDone, EQueueMode::Mpsc>, ESPMode::ThreadSafe>();
	int32 Writing = 0;
	FString Told;                            ///< The name of the last picture.
	double TellUntil = 0;

	/* The small picture of a saved game: see PoseThen. */
	TArray<TFunction<void(rvui::GameLoop&)>> Poses; ///< What waits for it.
	int32 PoseShots = 0;
	double PoseWaited = 0;
	struct FFilmBack
	{
		TUniquePtr<FRHIGPUTextureReadback> Back; ///< Only the thread that draws touches it, and Points until bDone.
		TArray<FColor> Points;
		std::atomic<bool> bDone{false};
	};
	TSharedPtr<FFilmBack, ESPMode::ThreadSafe> PoseFilm;

	struct FWhole
	{
		std::vector<rvui::Tile> Tiles;
		size_t Next = 0;
		double Metres = 4, Waited = 0;
		int32 Wide = 0, High = 0, Frames = 0, Shots = 0;
		TArray64<FColor> Points;
		FString File;
	};
	TOptional<FWhole> Whole;

	bool bWindow = false;                    ///< The small window of the camera is open.
};

FRvEyes& ARvPlayer::Cameras()
{
	if (!Eyes) Eyes = MakeShared<FRvEyes>();
	return *Eyes;
}
bool ARvPlayer::IsTravelling() const { return Eyes && (Eyes->Tour || Eyes->Whole); }
/** -RvNoCabs: riding along looks from before the front, without a cab. */
static bool HasCabs() { static const bool bOn = RvHas(TEXT("Cabs")); return bOn; }
bool ARvPlayer::IsDriving() const { return Eyes && Eyes->Along && *Eyes->Along == rvui::Way::Ride && HasCabs(); }
/** Where the driver sits in the vehicle as it was drawn last. */
static std::optional<rvui::Driver::Seat> SeatNow(const ARvWorld& World)
{
	const auto& D = World.Driven;
	if (!D.Is) return {};
	auto V = [](const rv::art::V3& P) { return rv::Vec3{P.x, P.y, P.z}; };
	rvui::Driver::Seat S;
	S.eye = V(D.Is->At(D.Seat.eye)); S.x = V(D.Is->x); S.y = V(D.Is->y); S.z = V(D.Is->z); S.down = D.Seat.down; S.side = D.Seat.side;
	return S;
}

/** Epic's order of a frame: all actors, then the cameras. So the vehicle has its place already, and the eyes never tremble in the cab. */
void ARvPlayer::CalcCamera(float Delta, FMinimalViewInfo& Out)
{
	Super::CalcCamera(Delta, Out);
	if (!IsDriving() || !World || !Eyes->Driver.Inside() || Eyes->Tour || Eyes->Whole) return;
	const rvui::Driver::Seat S = Eyes->Driver.From(SeatNow(*World));
	Out.Location = At(S.eye) * 100;
	Out.Rotation = FRotationMatrix::MakeFromXZ(At(S.x), At(S.z)).Rotator();
}
bool ARvPlayer::EyesReady(int32 What) const
{
	if (!Eyes) return false;
	bool bPicture = false;
	for (const FRvEyes::FView& V : Eyes->Views) bPicture |= V.bPicture && GFrameCounter - V.Seen < 5; // Closed: its window is no longer drawn.
	return What == 0 ? Eyes->bWindow : What == 1 ? bPicture : What == 2 ? Eyes->Tour.IsValid() : !Eyes->Told.IsEmpty() && Eyes->Writing == 0;
}
bool ARvPlayer::CanSee(Thing What, const FVector2D& Place) const { return !Eyes || Eyes->Glass.Catches(What, {Place.X, Place.Y}); }

/* ---------------------------------------------------------------- The large camera */

/** Takes a new place for the camera. @param Seconds Since the last one. */
static void Take(FRvEyes& E, const rvui::Shot& New, double Seconds, bool bJump)
{
	const FVector Eye = At(New.eye), To = At(New.at);
	if (bJump || Seconds <= 0) E.Speed = E.SpeedAt = FVector::ZeroVector;
	else { E.Speed = (Eye - E.RealEye) / Seconds; E.SpeedAt = (To - E.RealAt) / Seconds; }
	E.RealEye = Eye; E.RealAt = To;
	E.Shot = New;
}

/** The camera goes back to the player. When that is far away, or the land there is not ready, it is dark for a moment. */
static void GiveBack(FRvEyes& E, const FVector& Place)
{
	if (E.Shot && FVector::Dist(At(E.Shot->eye), Place) > 300) { E.Veil = 1; E.bLoads = true; E.Frames = 0; E.Waited = 0; }
	else if (E.Shot) E.Veil = E.Shot->dark;
	E.Shot.Reset();
	E.Speed = E.SpeedAt = FVector::ZeroVector;
}

void ARvPlayer::Travel(bool bOn)
{
	FRvEyes& E = Cameras();
	if (!bOn)
	{
		if (!E.Tour) return;
		E.bHeldBack = E.bAsked;
		E.Tour.Reset();
		E.Name.Reset();
		GiveBack(E, E.Own);
		return;
	}
	if (E.Tour || E.Whole || !World->Now().Map) return;
	ChooseTool(RvLook);
	/* When the player asks for it, it leaves from where the camera is. */
	rvui::Shot Here;
	if (E.Shot) Here = *E.Shot;
	else { Here.eye = Of(Last); Here.at = Of(Last + FRotator(Pitch, Yaw, 0).Vector() * FMath::Max(Distance, 20.0)); }
	E.Along.Reset();
	E.bAsked = !World->Evening->Now.bMenu;
	E.bLetGo = true;
	E.Tour = MakeUnique<rvui::Tour>(FPlatformTime::Cycles(), uint8(E.bAsked ? RvMe() : 0), !E.bAsked);
	E.Shot.Reset();
	E.Owed = 0;
	if (!E.bAsked) return;
	E.Tour->From(Here);
	Take(E, Here, 0, true);
}

void ARvPlayer::RideAlong(const rvui::Way* Way)
{
	FRvEyes& E = Cameras();
	if (IsDriving()) E.Veil = 1;
	if (!Way || !Chosen) { E.Along.Reset(); E.Shot.Reset(); return; }
	if (!E.Along) { E.Chase = rvui::Chaser(); E.Owed = 0; if (WantedDistance > 400) WantedDistance = 90; }
	E.Along = *Way;
	bFollow = true;
	if (!IsDriving()) return;
	ChooseTool(RvLook); DropHand();
	WantedDistance = FMath::Max(WantedDistance, 20.0);
	WantedPitch = FMath::Max(WantedPitch, -60.0); // From straight above, the limit of the pitch would hold the head of the driver.
	E.Driver = rvui::Driver(); E.Shot.Reset(); E.DashAge = 1e9; E.SitsIn = Chosen;
	E.OldYaw = WantedYaw; E.OldPitch = WantedPitch; E.OldFar = WantedDistance;
}

/** Comes first in each frame. @return The player has no hands now: no key and no button does anything else. */
/** -RvNoEyes: no journey, small view, riding along, photos or seeing through. */
static bool HasEyes() { static const bool bOn = RvHas(TEXT("Eyes")); return bOn; }

bool ARvPlayer::MoveEyes(APlayerController* PC, float Delta)
{
	if (!HasEyes()) return false;
	FRvEyes& E = Cameras();
	Develop();
	const bool bLand = World->Now().Map != nullptr;
	const bool bHands = (E.Tour || E.bLetGo || E.bHeldBack) && AnyKey(PC);
	if (!bHands) E.bLetGo = E.bHeldBack = false;

	/* Behind the main menu, as long as nobody has begun to play: then Play goes straight on at the place of the player. */
	const bool bBehind = World->Evening->Now.bMenu && !World->Evening->Now.Offers.can_go_back && bLand && World->Now().Books && !bKeys && !bTest;
	if (bBehind && !E.Tour) Travel(true);
	if (E.Tour && !E.bAsked && !bBehind) Travel(false);
	if (E.Tour && E.bAsked && bHands && !E.bLetGo) Travel(false);
	if (IsDriving() && (Tool != RvLook || HasHand() || Chosen != E.SitsIn)) RideAlong(nullptr); // To build, or to follow another one, one gets out.
	if (E.Along && (!bFollow || !Chosen || bMenu)) { E.Along.Reset(); if (!E.Tour) E.Shot.Reset(); }
	World->Driven.Id = IsDriving() && !E.Tour ? Chosen : 0;

	/* The window for photos: the hour, the weather and the lens, only here and only as long as it is open. */
	const FPane* Window = Panes.FindByPredicate([](const FPane& P) { return P.Ask.window == rvui::Window::Photo; });
	E.bPhoto = Window != nullptr;
	if (Window) E.Photo = rvui::PhotoOf(Window->Ask);
	if (E.Whole) { rvui::Photo Noon; Noon.hour = 13; Noon.sky = rvui::Photo::Sky::Fine; World->Pose = Noon; }
	else if (Window) World->Pose = E.Photo;
	else World->Pose = PoseInTest;

	/* What is glass now. The tools that take things away must hit them, so with those nothing fades near the mouse. */
	{
		static const TPair<Deed, Thing> Each[] = {{Deed::GlassTrees, Thing::Trees}, {Deed::GlassHouses, Thing::Houses}, {Deed::GlassIndustries, Thing::Industries}, {Deed::GlassStations, Thing::Stations}, {Deed::GlassBridges, Thing::Bridges}, {Deed::GlassWires, Thing::Wires}};
		uint32 Bits = Held(Deed::Glass) ? (1u << int32(Thing::COUNT)) - 1 : 0;
		for (const auto& [Which, What] : Each) if (Held(Which)) Bits |= rvui::BitOf(What);
		if (bHasPoint) E.Mouse = Point;
		const bool bBuilds = ((Tool != RvLook && Tool != RvRemove && Tool != RvTrain) || (HasHand() && InHand() != rvui::Window::ClearArea && InHand() != rvui::Window::Demolish)) && !E.Tour;
		E.Glass = E.Fader.Step(Delta, GRvTaste, Bits, bBuilds, Of(E.Mouse), FVector::Dist(Last, E.Mouse));
		World->UseGlass(E.Glass);
	}

	TakeStep(Delta);
	PoseStep(Delta);
	if (E.Whole) { MapStep(PC, Delta); return true; }

	double Part = 0;
	const rv::World* W = bLand ? World->Peek(Delta, Part) : nullptr;
	E.Owed = FMath::Min(E.Owed + Delta, 1.0);
	E.NameAge += Delta;

	if (E.bLoads)
	{
		/* The world needs some frames before it knows that something is missing here. */
		E.Frames++; E.Waited += Delta;
		if ((E.Frames > 5 && World->IsComplete()) || E.Waited > 5) E.bLoads = false;
	}
	else if (!E.Tour) E.Veil = FMath::Max(0.0, E.Veil - Delta / 0.6);

	if (E.Tour && W)
	{
		const double Goes = E.bLoads ? 0 : E.Owed;
		const rvui::Tour::Now Is = E.Tour->Step(Goes, *W, Part);
		const bool bJump = !E.Shot || FVector::Dist(At(Is.shot.eye), E.RealEye) > 300;
		if (bJump && Is.shot.dark > 0.9) { E.bLoads = true; E.Frames = 0; E.Waited = 0; }
		Take(E, Is.shot, Goes, bJump);
		if (const FString Name = Words(Is.name); !(Name == E.Name)) { E.Name = Name; E.NameAge = 0; }
		E.Next = At(Is.next);
		E.Owed = 0;
	}
	else if (World->Driven.Id)
	{
		E.Driver.Turn(FMath::DegreesToRadians(WantedYaw - E.OldYaw), FMath::DegreesToRadians(WantedPitch - E.OldPitch));
		E.Driver.Zoom(E.OldFar / FMath::Max(WantedDistance, 1.0));
		WantedYaw = E.OldYaw; WantedPitch = E.OldPitch; WantedDistance = E.OldFar;
		const std::optional<rvui::Driver::Seat> Seat = SeatNow(*World);
		const FIntPoint Size = GEngine->GameViewport && GEngine->GameViewport->Viewport ? GEngine->GameViewport->Viewport->GetSizeXY() : FIntPoint(16, 9);
		const double Shape = double(Size.X) / FMath::Max(1, Size.Y);
		E.Driver.Step(Delta, Seat, Shape);
		E.DashAge += Delta;
		if ((E.DashAge > 0.3 || E.DashOf != Chosen) && World->Glance([&](const rv::World& Is) { E.Dash = rvui::DashOf(Is, uint8(RvFleetOf(Chosen) + 1), Chosen); }))
		{
			E.DashAge = 0; E.DashOf = Chosen; World->Driven.Most = E.Dash.most;
			if (E.Dash.name.empty()) bFollow = false; // It is sold.
		}
		if (E.Driver.Inside())
		{
			const rvui::Driver::Seat S = E.Driver.From(Seat);
			if (!E.Shot && FVector::Dist(At(S.eye), Last) > 300) { E.bLoads = true; E.Frames = 0; E.Waited = 0; }
			rvui::Shot New;
			New.eye = S.eye; New.at = Of(At(S.eye) + At(S.x) * 60);
			New.lens = E.Driver.Lens(Shape);
			Take(E, New, 0, true);
		}
		else E.Shot.Reset(); // In a depot one looks from outside.
		E.Owed = 0;
	}
	else if (E.Along && W)
	{
		rvui::Subject S;
		S.kind = uint8(RvFleetOf(Chosen) + 1); S.id = Chosen; S.far = FMath::Clamp(WantedDistance, 20.0, 3000.0);
		const double Goes = E.Owed;
		const bool bFirst = !E.Shot;
		rvui::Shot New;
		do { New = E.Chase.Step(FMath::Min(E.Owed, 0.1), *W, S, *E.Along, Part); E.Owed -= 0.1; } while (E.Owed > 0);
		E.Owed = 0;
		if (E.Chase.Lost()) { E.Along.Reset(); E.Shot.Reset(); bFollow = false; }
		else Take(E, New, Goes, bFirst || FVector::Dist(At(New.eye), E.RealEye) > 300);
	}
	else if (E.Shot && !E.bLoads)
	{
		E.Shot->eye = Of(At(E.Shot->eye) + E.Speed * Delta);
		E.Shot->at = Of(At(E.Shot->at) + E.SpeedAt * Delta);
	}
	if (!E.Tour && !E.Along) E.Owed = 0;

	ShowViews(W, Part, Delta);
	World->MoreEyes.Reset();
	for (const FRvEyes::FView& V : E.Views) if (V.bPicture && GFrameCounter - V.Seen < 3) World->MoreEyes.Add(V.Eye);
	MovePress(Delta);
	/* The land of the next scene is made while this one goes on. */
	if (E.Tour && E.Shot && FVector::Dist2D(E.Next, At(E.Shot->eye)) > 1800) World->MoreEyes.Add(E.Next);
	return (E.Tour && E.bAsked) || E.bHeldBack;
}

/** After the camera of the player has its place: something else may move it, and it gets its lens. */
void ARvPlayer::DriveCamera(FVector& Place, FRotator& Turn)
{
	if (!Eyes || !HasEyes()) return;
	FRvEyes& E = *Eyes;
	E.Own = Place;
	if (E.Whole) World->bHold = true; // The world stands still for the picture.
	double Wanted = 60;
	if (E.Shot)
	{
		Place = At(E.Shot->eye);
		Turn = (At(E.Shot->at) - Place).Rotation();
		Wanted = E.Shot->lens;
	}
	if (E.bPhoto && E.Photo.lens) Wanted = E.Photo.Degrees();
	if (!Camera) return;
	if (Wanted != E.Lens) { E.Lens = Wanted; Camera->SetFieldOfView(float(Wanted)); }
	FPostProcessSettings& S = Camera->PostProcessSettings;
	const bool bSoft = E.bPhoto && E.Photo.focus > 0;
	S.bOverride_DepthOfFieldFocalDistance = S.bOverride_DepthOfFieldFstop = S.bOverride_DepthOfFieldSensorWidth = bSoft;
	if (!bSoft) return;
	S.DepthOfFieldFocalDistance = float(E.Photo.focus * 100);
	S.DepthOfFieldFstop = float(16 * FMath::Pow(1.4 / 16, (E.Photo.blur - 1) / 9.0)); // f/16 to f/1.4.
	/* Through a real camera everything beyond some metres is sharp. This one grows with the distance, as if the land were a model on a table. */
	S.DepthOfFieldSensorWidth = float(FMath::Max(36.0, E.Photo.focus * 28));
}

/* ---------------------------------------------------------------- Small views */

/** A camera of its own, and the film for it. Number RV_PANES is for the whole map. */
USceneCaptureComponent2D* ARvPlayer::LensFor(int32 Number, int32 Wide, int32 High)
{
	while (Lenses.Num() <= Number) { Lenses.Add(nullptr); Films.Add(nullptr); }
	if (!Films[Number])
	{
		UTextureRenderTarget2D* Film = NewObject<UTextureRenderTarget2D>(this);
		Film->RenderTargetFormat = RTF_RGBA8_SRGB;
		Film->ClearColor = FLinearColor::Black;
		Film->InitAutoFormat(Wide, High);
		Films[Number] = Film;
	}
	if (!Lenses[Number])
	{
		USceneCaptureComponent2D* C = NewObject<USceneCaptureComponent2D>(this);
		C->bCaptureEveryFrame = false;
		C->bCaptureOnMovement = false;
		C->bAlwaysPersistRenderingState = true;   // Otherwise the edges are never smoothed, and the light begins again in each picture.
		C->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
		C->TextureTarget = Films[Number];
		/* Without the light that bounces: that costs most, and in a small picture nobody misses it. */
		FPostProcessSettings& S = C->PostProcessSettings;
		S.bOverride_DynamicGlobalIlluminationMethod = true; S.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
		S.bOverride_ReflectionMethod = true; S.ReflectionMethod = EReflectionMethod::None;
		C->ShowFlags.SetMotionBlur(false);
		/* Without Lumen the engine asks the coarse distance fields of the houses how much of the sky a wall sees, and the answer for a wall is often: nothing. So shaded walls were black. */
		C->ShowFlags.SetDistanceFieldAO(false);
		C->RegisterComponent();
		Lenses[Number] = C;
	}
	return Lenses[Number];
}

/** One picture for one view at most in each frame: the one that has waited longest. */
void ARvPlayer::ShowViews(const rv::World* W, double Part, float Delta)
{
	FRvEyes& E = Cameras();
	int32 Best = -1;
	for (int32 i = 0; i < RV_PANES; i++)
	{
		FRvEyes::FView& V = E.Views[i];
		if (GFrameCounter - V.Seen > 2) { V.Since = 1e9; V.Owed = 0; continue; }    // Closed, or another window covers it.
		V.Since += Delta; V.Owed = FMath::Min(V.Owed + Delta, 1.0);
		if (V.Since >= VIEW_WAIT && (Best < 0 || V.Since > E.Views[Best].Since)) Best = i;
	}
	if (Best < 0 || !W) return;
	FRvEyes::FView& V = E.Views[Best];
	rvui::Shot New;
	do { New = V.Chase.Step(FMath::Min(V.Owed, 0.1), *W, V.Subject, V.Way, Part); V.Owed -= 0.1; } while (V.Owed > 0);
	V.Owed = 0; V.Since = 0;
	if (V.Chase.Lost()) return; // Its window says so itself.
	const FVector Eye = At(New.eye);
	USceneCaptureComponent2D* C = LensFor(Best, VIEW_WIDE, VIEW_HIGH);
	C->FOVAngle = float(New.lens);
	C->MaxViewDistanceOverride = 600000;
	C->bCameraCutThisFrame = !V.bPicture || FVector::Dist(Eye, V.Eye) > 300;
	C->SetWorldLocationAndRotation(Eye * 100, (At(New.at) - Eye).Rotation());
	RvFade(C->PostProcessSettings, V.Faded);
	C->CaptureSceneDeferred(); // Together with the large picture of this frame.
	V.Eye = Eye;
	V.bPicture = true;
}

void ARvPlayer::TryLens()
{
	if (!HasEyes()) return;
	USceneCaptureComponent2D* C = LensFor(0, VIEW_WIDE, VIEW_HIGH);
	C->MaxViewDistanceOverride = 600000;
	C->bCameraCutThisFrame = true;
	C->SetWorldLocationAndRotation(GetActorLocation(), GetActorRotation());
	C->CaptureSceneDeferred();
}

/** In a window. @param bCovered Another window lies over it: then it stands still. */
void ARvHud::DrawView(ARvPlayer& P, int32 Slot, const rvui::Part& Part, const FBox2D& Box, const FBox2D& Uv, bool bCovered)
{
	if (Part.image) { DrawImage(*Part.image, Box, Uv); return; }
	FRvEyes::FView& V = P.Cameras().Views[Slot];
	if (V.Subject.kind != Part.subject.kind || V.Subject.id != Part.subject.id || FMath::Abs(V.Subject.p.x - Part.subject.p.x) > 1 || FMath::Abs(V.Subject.p.y - Part.subject.p.y) > 1 || GFrameCounter - V.Seen > 300) { V.Chase.Jump(); V.bPicture = false; V.Since = 1e9; }
	V.Subject = Part.subject;
	V.Way = Part.way;
	V.Faded = Part.faded;
	if (!bCovered) V.Seen = GFrameCounter;
	const FVector2D Size = Box.GetSize();
	if (V.bPicture && P.Films.IsValidIndex(Slot) && P.Films[Slot]) DrawTexture(P.Films[Slot], Box.Min.X, Box.Min.Y, Size.X, Size.Y, Uv.Min.X, Uv.Min.Y, Uv.GetSize().X, Uv.GetSize().Y, FLinearColor::White, BLEND_Opaque);
	else DrawRect(FLinearColor(0.012f, 0.03f, 0.028f), Box.Min.X, Box.Min.Y, Size.X, Size.Y);
	if (Part.faded > 1 && Look) for (double Line = 0; Line < Size.Y; Line += 3 * Look->Unit) DrawRect(FLinearColor(0.74f, 0.62f, 0.42f, 0.2f), Box.Min.X, Box.Min.Y + Line, Size.X, FMath::Max(1.0, Look->Unit)); // As an engraving in an old book.
}

/* ---------------------------------------------------------------- Pictures */

/** Not in the folder of pictures of Windows: a guard of Windows often forbids new programs to write there. */
static FString PictureFolder() { return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Pictures")); }

/** A name that is not there yet, with the town that is nearest. */
static FString FreeName(FRvEyes& E, const std::string& What, int32 Day)
{
	/* A picture of a moment ago can still be on its way to the disk. */
	for (int32 i = 1; i < 10000; i++) if (const FString File = PictureFolder() / Words(rvui::PictureName(What, Day, i)); !E.Names.Contains(File) && !IFileManager::Get().FileExists(*File)) { E.Names.Add(File); return File; }
	return PictureFolder() / TEXT("Riverfold.png");
}

/** Cuts it to its shape and writes it, beside the game. */
static void Write(FRvEyes& E, TArray64<FColor>&& Points, int32 Wide, int32 High, double Shape, const FString& File)
{
	E.Writing++;
	UE::Tasks::Launch(TEXT("RvPicture"), [Points = MoveTemp(Points), Wide, High, Shape, File, Done = E.Done]() mutable {
		int32 W = Wide, H = High;
		if (Shape > 0) { if (double(W) / H > Shape) W = FMath::Max(1, int32(H * Shape)); else H = FMath::Max(1, int32(W / Shape)); }
		const int32 X0 = (Wide - W) / 2, Y0 = (High - H) / 2;
		for (int32 y = 0; y < H; y++)
		{
			FColor* To = Points.GetData() + int64(y) * W;
			if (W != Wide || Y0) FMemory::Memmove(To, Points.GetData() + int64(y + Y0) * Wide + X0, W * sizeof(FColor));
			for (int32 x = 0; x < W; x++) To[x].A = 255;
		}
		TArray64<uint8> Bytes;
		FRvShotDone Is;
		Is.File = File;
		if (!FImageUtils::CompressImage(Bytes, TEXT("png"), FImageView(Points.GetData(), W, H), 0)) Is.Wrong = TEXT("The picture could not be made");
		else if (!FFileHelper::SaveArrayToFile(Bytes, *File)) Is.Wrong = TEXT("The picture could not be written on the disk");
		Done->Enqueue(MoveTemp(Is));
	}, UE::Tasks::ETaskPriority::BackgroundNormal);
}

/** Says what has become of the pictures. */
void ARvPlayer::Develop()
{
	FRvEyes& E = Cameras();
	FRvShotDone Is;
	while (E.Done->Dequeue(Is))
	{
		E.Writing--;
		if (!Is.Wrong.IsEmpty()) { Tell(Is.Wrong, false); continue; }
		E.Told = FPaths::GetBaseFilename(Is.File);
		E.TellUntil = FPlatformTime::Seconds() + 12;
	}
}

/** A button wants a picture. */
void ARvPlayer::TakePicture(const rvui::Shoot& What)
{
	FRvEyes& E = Cameras();
	if (E.Picture || E.Whole || !World->Now().Map || !GEngine->GameViewport || !GEngine->GameViewport->Viewport) return;
	const FRvMoment& Now = World->Now();
	if (What.what == rvui::Shoot::What::Map)
	{
		FRvEyes::FWhole Whole;
		const rv::Vec2 Half = Now.Map->Half();
		Whole.Metres = FMath::Max3(What.metres, 0.25, FMath::Max(Half.x, Half.y) * 2 / LARGEST);
		/* The points, and as much again for the file. With little memory the picture becomes coarser. */
		const double Free = double(FPlatformMemory::GetStats().AvailablePhysical) * 0.6;
		while (Half.x * Half.y * 4 / (Whole.Metres * Whole.Metres) * sizeof(FColor) * 2 > Free && Whole.Metres < 64) Whole.Metres *= 1.25;
		Whole.Tiles = rvui::TilesOf(Half, Whole.Metres, TILE);
		for (const rvui::Tile& T : Whole.Tiles) { Whole.Wide = FMath::Max(Whole.Wide, T.x + T.wide); Whole.High = FMath::Max(Whole.High, T.y + T.tall); }
		Whole.Points.SetNumUninitialized(int64(Whole.Wide) * Whole.High);
		Whole.File = FreeName(E, "map", Now.Day);
		Travel(false);
		E.Along.Reset();
		E.bLetGo = true;
		E.Whole = MoveTemp(Whole);
		return;
	}
	std::string Near;
	double Best = 1e18;
	if (Now.Books) for (const FRvTownInfo& T : Now.Books->Towns) if (const double Far = FVector2D::Distance(T.Place, FVector2D(Focus)); Far < Best) { Best = Far; Near = TCHAR_TO_UTF8(*T.Name); }
	FRvEyes::FPicture New;
	New.What = What;
	New.Shape = What.what == rvui::Shoot::What::Clean && E.bPhoto ? E.Photo.Shape() : 0;
	New.File = FreeName(E, Near, Now.Day);
	E.Picture = MoveTemp(New);
}

/** A picture of the screen: without windows it waits until they are gone. The engine then gives the points, a frame or some later. */
void ARvPlayer::TakeStep(float Delta)
{
	FRvEyes& E = Cameras();
	if (!E.Picture)
	{
		if (E.Taken.IsValid()) { GEngine->GameViewport->OnScreenshotCaptured().Remove(E.Taken); E.Taken.Reset(); }
		return;
	}
	FRvEyes::FPicture& P = *E.Picture;
	P.Waited += Delta;
	if (P.Waited > 20) { E.Picture.Reset(); Tell(TEXT("The picture could not be taken"), false); return; }
	if (P.bTaken || ++P.Frames < 3) return;
	P.bTaken = true;
	E.Taken = GEngine->GameViewport->OnScreenshotCaptured().AddLambda([Weak = TWeakPtr<FRvEyes>(Eyes)](int32 Wide, int32 High, const TArray<FColor>& Bitmap) {
		const TSharedPtr<FRvEyes> E = Weak.Pin();
		if (!E || !E->Picture || int64(Wide) * High > Bitmap.Num() || Wide <= 0 || High <= 0) return;
		TArray64<FColor> Points;
		Points.Append(Bitmap.GetData(), Bitmap.Num());
		const FRvEyes::FPicture Copy = *E->Picture;
		E->Picture.Reset();
		Write(*E, MoveTemp(Points), Wide, High, Copy.Shape, Copy.File);
	});
	FViewport* Seen = GEngine->GameViewport->Viewport;
	const FIntPoint Size = Seen->GetSizeXY();
	const double Times = FMath::Min(double(FMath::Clamp(P.What.times, 1, 4)), double(LARGEST) / FMath::Max3(Size.X, Size.Y, 1));
	if (P.What.what == rvui::Shoot::What::Screen || Times <= 1.01) { FScreenshotRequest::RequestScreenshot(false); return; }
	GetHighResScreenshotConfig().SetResolution(uint32(Size.X * Times), uint32(Size.Y * Times), 1);
	Seen->TakeHighResScreenShot();
}

/** What the player sees, without windows, for the list of saved games. Then does something, such as saving: about ten frames later, and after a second also without a picture.
 *  A small camera makes it, as in the windows. Until 48 the whole screen was read back from the card at once, which took 57 to 93 ms. */
void ARvPlayer::PoseThen(TFunction<void(rvui::GameLoop&)> Then)
{
	if (!HasEyes()) { Then(World->Loop()); return; }
	Cameras().Poses.Add(MoveTemp(Then));
}

void ARvPlayer::PoseStep(float Delta)
{
	constexpr int32 FINE = 3, W = 384 * FINE, H = 216 * FINE, SHOTS = 5; // Drawn larger than it is kept, for smooth edges. Some pictures first, so that shadows are ready.
	FRvEyes& E = Cameras();
	if (E.Poses.IsEmpty()) return;
	E.PoseWaited += Delta;
	if (E.PoseShots < SHOTS && Camera)
	{
		USceneCaptureComponent2D* C = LensFor(RV_PANES + 2, W, H);
		C->bCameraCutThisFrame = E.PoseShots == 0;
		if (E.PoseShots++ == 0)
		{
			/* The middle of a wide screen. */
			const FIntPoint Size = GEngine->GameViewport && GEngine->GameViewport->Viewport ? GEngine->GameViewport->Viewport->GetSizeXY() : FIntPoint(W, H);
			const double Part = FMath::Min(1.0, double(W) / H * Size.Y / FMath::Max(1, Size.X));
			C->FOVAngle = float(FMath::RadiansToDegrees(2 * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(E.Lens / 2)) * Part)));
			C->MaxViewDistanceOverride = 600000;
			C->SetWorldLocationAndRotation(Camera->GetComponentLocation(), Camera->GetComponentRotation());
		}
		C->CaptureSceneDeferred();
		return;
	}
	if (E.PoseShots == SHOTS)
	{
		/* The card copies it when it gets there, and nobody waits for that. */
		E.PoseShots++;
		E.PoseWaited = 0;
		E.PoseFilm = MakeShared<FRvEyes::FFilmBack, ESPMode::ThreadSafe>();
		ENQUEUE_RENDER_COMMAND(RvPose)([Film = E.PoseFilm, Of = Films[RV_PANES + 2]->GameThread_GetRenderTargetResource()](FRHICommandListImmediate& RHICmdList) {
			FRHITexture* From = Of ? Of->TextureRHI.GetReference() : nullptr;
			if (!From) return;
			Film->Back = MakeUnique<FRHIGPUTextureReadback>(FName(TEXT("RvPose")));
			RHICmdList.Transition(FRHITransitionInfo(From, ERHIAccess::CopySrc));
			Film->Back->EnqueueCopy(RHICmdList, From, FIntVector(0, 0, 0), 0, FIntVector(W, H, 1));
			RHICmdList.Transition(FRHITransitionInfo(From, ERHIAccess::SRVMask));
		});
		return;
	}
	if (E.PoseFilm && E.PoseFilm->bDone)
	{
		World->Evening->Pack(MoveTemp(E.PoseFilm->Points), W, H, FINE);
		E.PoseFilm.Reset();
	}
	if (E.PoseFilm)
	{
		const bool bLate = E.PoseWaited > 1;
		ENQUEUE_RENDER_COMMAND(RvPosed)([Film = E.PoseFilm, bLate](FRHICommandListImmediate&) {
			if (!Film->Back) return;
			if (!Film->Back->IsReady()) { if (bLate) Film->Back.Reset(); return; }
			int32 Row = 0; // How far apart two rows are. In points.
			if (const FColor* From = static_cast<const FColor*>(Film->Back->Lock(Row, nullptr)))
			{
				Film->Points.SetNumUninitialized(W * H);
				for (int32 y = 0; y < H; y++) FMemory::Memcpy(&Film->Points[y * W], From + y * Row, W * sizeof(FColor));
				Film->bDone = true;
			}
			Film->Back->Unlock();
			Film->Back.Reset();
		});
		if (!bLate) return;
		E.PoseFilm.Reset();
	}
	if (World->Evening->IsPacking() && E.PoseWaited < 2) return;
	E.PoseShots = 0; E.PoseWaited = 0;
	TArray<TFunction<void(rvui::GameLoop&)>> Now;
	Swap(Now, E.Poses);
	for (const auto& Then : Now) if (!World->IsGone()) Then(World->Loop());
}

/** The whole land from above, piece by piece. The large camera goes over each piece, so that the land, houses and trees there are made, and a second one takes
 *  the picture without perspective. North is up, and west is at the left, where x is large: as in the game itself, see Docs/map-window.md. */
void ARvPlayer::MapStep(APlayerController* PC, float Delta)
{
	FRvEyes& E = Cameras();
	FRvEyes::FWhole& M = *E.Whole;
	auto End = [&] { E.Whole.Reset(); E.bHeldBack = true; E.Shot.Reset(); E.Veil = 1; E.bLoads = true; E.Frames = 0; E.Waited = 0; if (Films.IsValidIndex(RV_PANES)) Films[RV_PANES] = nullptr; if (Lenses.IsValidIndex(RV_PANES) && Lenses[RV_PANES]) { Lenses[RV_PANES]->DestroyComponent(); Lenses[RV_PANES] = nullptr; } };
	if (PC->WasInputKeyJustPressed(EKeys::Escape)) { End(); Tell(TEXT("The picture of the map was stopped"), true); return; }
	const rvui::Tile& T = M.Tiles[M.Next];
	const double Side = TILE * M.Metres, Limit = World->Reach() - 10;
	const FVector2D Middle(T.low.x + Side / 2, T.high.y - Side / 2); // The pieces at the south and the side with the largest x are taken as large as the others, and only a part of them is used.
	const FVector2D Over(FMath::Clamp(Middle.X, -Limit, Limit), FMath::Clamp(Middle.Y, -Limit, Limit));
	const double Ground = World->Surface(Over.X, Over.Y);
	rvui::Shot High;
	High.eye = {Over.X, Over.Y, Ground + 1200}; High.at = {Over.X, Over.Y + 1, Ground};
	E.Shot = High;
	World->MoreEyes.Reset();
	M.Frames++; M.Waited += Delta;
	if (M.Shots == 0 && !(M.Frames > 6 && World->IsComplete() && (M.Next || M.Waited > 1.5)) && M.Waited < 12) return;
	USceneCaptureComponent2D* C = LensFor(RV_PANES, TILE, TILE);
	if (M.Shots == 0)
	{
		C->ProjectionType = ECameraProjectionMode::Orthographic;
		C->OrthoWidth = float(Side * 100);
		C->ShowFlags.SetFog(false);
		C->ShowFlags.SetCloud(false);
		/* Each piece as bright as the next one, also at its edges. */
		FPostProcessSettings& S = C->PostProcessSettings;
		S.bOverride_VignetteIntensity = true; S.VignetteIntensity = 0;
		S.bOverride_BloomIntensity = true; S.BloomIntensity = 0;
		S.bOverride_AutoExposureMinBrightness = S.bOverride_AutoExposureMaxBrightness = true;
		S.AutoExposureMinBrightness = S.AutoExposureMaxBrightness = 13.4f;
		C->SetWorldLocationAndRotation(FVector(Middle, 3500) * 100, FRotator(-90, 90, 0));
		C->bCameraCutThisFrame = true;
	}
	/* Some pictures first, so that shadows and edges are ready. */
	if (++M.Shots < 5) { C->CaptureSceneDeferred(); return; }
	C->CaptureScene();
	TArray<FColor> Points;
	FTextureRenderTargetResource* Film = Films[RV_PANES]->GameThread_GetRenderTargetResource();
	if (!Film || !Film->ReadPixels(Points) || Points.Num() < TILE * TILE) { End(); Tell(TEXT("The picture of the map could not be made"), false); return; }
	/* The first column is the one with the largest x, in the west. */
	const int32 X0 = M.Wide - (T.x + T.wide), From = TILE - T.wide;
	for (int32 y = 0; y < T.tall; y++) FMemory::Memcpy(M.Points.GetData() + int64(T.y + y) * M.Wide + X0, Points.GetData() + int64(y) * TILE + From, T.wide * sizeof(FColor));
	M.Shots = M.Frames = 0; M.Waited = 0;
	if (++M.Next < M.Tiles.size()) return;
	Write(E, MoveTemp(M.Points), M.Wide, M.High, 0, M.File);
	Tell(TEXT("Writing the picture of the map..."), true);
	End();
}

/* ---------------------------------------------------------------- On the screen */

/** Before everything else. @return Nothing else belongs on the screen now. */
bool ARvHud::DrawEyes(ARvPlayer& P, float S)
{
	if (!P.Eyes || !HasEyes()) return false;
	const FRvEyes& E = *P.Eyes;
	UFont* Font = GEngine->GetMediumFont();
	const float Wide = Canvas->ClipX, High = Canvas->ClipY;
	if (E.Whole)
	{
		const float W = 420 * S, X = (Wide - W) / 2, Y = High * 0.52f;
		DrawRect(FLinearColor(0.012f, 0.03f, 0.028f), 0, 0, Wide, High);
		WriteText(TEXT("Taking a picture of the whole map"), EyeInk, X, Y - 40 * S, Font, 1.3f * S);
		DrawRect(EyeInk.CopyWithNewOpacity(0.15f), X, Y, W, 6 * S);
		DrawRect(EyeGold, X, Y, W * float(E.Whole->Next) / FMath::Max(1.f, float(E.Whole->Tiles.size())), 6 * S);
		WriteText(TEXT("Escape: stop"), EyeDim, X, Y + 18 * S, Font, S);
		return true;
	}
	if (E.Picture && E.Picture->What.what == rvui::Shoot::What::Clean) return true;
	if (const double Shape = E.bPhoto ? E.Photo.Shape() : 0; Shape > 0)
	{
		/* Beside the part that will be in the picture. */
		const FLinearColor Bar(0, 0, 0, 0.75f);
		const float W = FMath::Min(Wide, float(High * Shape)), H = FMath::Min(High, float(Wide / Shape));
		if (W < Wide - 1) { DrawRect(Bar, 0, 0, (Wide - W) / 2, High); DrawRect(Bar, (Wide + W) / 2, 0, (Wide - W) / 2, High); }
		if (H < High - 1) { DrawRect(Bar, 0, 0, Wide, (High - H) / 2); DrawRect(Bar, 0, (High + H) / 2, Wide, (High - H) / 2); }
	}
	const float Dark = float(E.bLoads ? 1.0 : E.Shot && E.Tour ? E.Shot->dark : P.IsDriving() ? FMath::Max(E.Veil, E.Driver.Dark()) : E.Veil);
	if (Dark > 0.003f) DrawRect(FLinearColor(0, 0, 0, Dark), 0, 0, Wide, High);
	if (!E.Tour) return false;
	const float Shown = float(FMath::Clamp(E.NameAge - 0.6, 0.0, 1.0) * FMath::Clamp(9 - E.NameAge, 0.0, 1.0)) * (1 - Dark);
	float W = 0, H = 0;
	GetTextSize(E.Name, W, H, Font, 1.5f * S);
	if (Shown > 0.01f && !E.Name.IsEmpty())
	{
		DrawRect(FLinearColor(0.02f, 0.03f, 0.03f, 0.45f * Shown), (Wide - W) / 2 - 16 * S, High - 78 * S, W + 32 * S, H + 14 * S);
		WriteText(E.Name, EyeInk.CopyWithNewOpacity(Shown), (Wide - W) / 2, High - 71 * S, Font, 1.5f * S);
	}
	return E.bAsked;
}

/** What the buttons of the camera do. */
void ARvPlayer::CameraButton(int32 Which)
{
	FRvEyes& E = Cameras();
	rvui::Ask From;
	From.company = RvMe(); From.player = RvSeat();
	From.eye = {Focus.X, Focus.Y};
	From.taste = std::make_shared<const rvui::Taste>(GRvTaste);
	auto Open = [&](rvui::Window Window) { rvui::Ask Next = From; Next.window = Window; OpenUi(Next); E.bWindow = false; };
	switch (Which)
	{
		case RvCamera: E.bWindow = !E.bWindow; break;
		case RvCameraPhoto: Open(rvui::Window::Photo); break;
		case RvCameraSee: Open(rvui::Window::SeeThrough); break;
		case RvCameraView:
			/* Of the vehicle that the camera follows, or of the place that it looks at. */
			if (bFollow && Chosen) OpenUi(rvui::ViewOf(From, uint8(RvFleetOf(Chosen) + 1), Chosen));
			else OpenUi(rvui::ViewAt(From, {Focus.X, Focus.Y}, FMath::Clamp(Distance, 60.0, 1500.0)));
			E.bWindow = false;
			break;
		case RvCameraTravel: E.bWindow = false; Travel(true); break;
		case RvCameraFolder: IFileManager::Get().MakeDirectory(*PictureFolder(), true); FPlatformProcess::ExploreFolder(*PictureFolder()); break;
		case RvCameraOwn: RideAlong(nullptr); break;
		case RvCameraHorn: Honk(Chosen); break;
		case RvCameraAhead: E.Driver.LookAhead(); break;
		case RvCameraInfo: { rvui::Ask Next = From; Next.window = rvui::Window::Vehicle; Next.about = Chosen; Next.kind = uint8(RvFleetOf(Chosen) + 1); OpenUi(Next); break; }
		case RvCameraHome: DoDeed(rvui::Deed::Home); break;
		case RvCameraAbove: DoDeed(rvui::Deed::NorthUp); break;
		case RvCameraLand: E.bWindow = false; DoDeed(rvui::Deed::HideAll); break;
		default:
			if (Which >= RvCameraGo && Which < RvCameraWays) DoDeed(rvui::Deed(Which < RvCameraKeep ? int32(rvui::Deed::GoPlace1) + Which - RvCameraGo : int32(rvui::Deed::KeepPlace1) + Which - RvCameraKeep));
			else if (const int32 i = Which - RvCameraWays; i >= 0 && i < int32(rvui::Way::COUNT)) { const rvui::Way Way = rvui::Way(i); RideAlong(&Way); }
			break;
	}
}

/** The small window of the camera, and what has become of a picture. */
void ARvHud::DrawCameras(ARvPlayer& P, float S)
{
	if (!P.Eyes || !HasEyes()) return;
	FRvEyes& E = *P.Eyes;
	UFont* Font = GEngine->GetMediumFont();
	const bool bDrives = P.IsDriving() && !E.Dash.name.empty() && E.DashOf == P.Chosen;
	if (bDrives)
	{
		/* What the driver sits in, where it goes, and what one can do here. */
		const FString Name = RvAsIs(Words(E.Dash.name)), Does = RvSay(Words(E.Dash.status)), Load = E.Dash.load.empty() ? FString() : RvSay(TEXT("Load")) + TEXT(" ") + RvAsIs(Words(E.Dash.load));
		float Nw = 0, Dw = 0, Lw = 0, H = 0;
		GetTextSize(Name, Nw, H, Font, 1.15f * S); GetTextSize(Does, Dw, H, Font, S); GetTextSize(Load, Lw, H, Font, S);
		const bool bHorn = P.Honk(P.Chosen, true), bAside = E.Driver.Aside();
		const float Right = (bHorn ? 216 : 180) * S, W = FMath::Min(Canvas->ClipX - 20 * S, FMath::Max(Nw + (Lw > 0 ? Lw + 24 * S : 0) + Right, Dw) + 32 * S), X = (Canvas->ClipX - W) / 2, Y = 72 * S;
		PaperBox(X, Y, W, 66 * S);
		P.Buttons.Add({FBox2D(FVector2D(X, Y), FVector2D(X + W, Y + 66 * S)), ERvAct::Ui, -1000000 - RV_PANES});
		WriteText(Name, GRvInks.Gold, X + 14 * S, Y + 9 * S, Font, 1.15f * S);
		if (Lw > 0) WriteText(Load, GRvInks.Ink, X + 38 * S + Nw, Y + 11 * S, Font, S);
		WriteText(Does, GRvInks.Ink, X + 14 * S, Y + 40 * S, Font, S);
		float Bx = X + W - Right;
		if (bHorn) IconButton(P, int32(rv::art::Icon::Sound), TEXT("Sound the horn"), Bx, Y + 4 * S, S, ERvAct::Sheet, RvCameraHorn, false, true, 30);
		IconButton(P, int32(rv::art::Icon::Up), TEXT("Look ahead again. Pull with the mouse to look around"), Bx, Y + 4 * S, S, ERvAct::Sheet, RvCameraAhead, false, bAside, 30);
		IconButton(P, int32(rv::art::Icon::Info), TEXT("Open the window of this vehicle"), Bx, Y + 4 * S, S, ERvAct::Sheet, RvCameraInfo, false, true, 30);
		Button(P, TEXT("Get out"), Bx, Y + 7 * S, S, ERvAct::Sheet, RvCameraOwn, false, true);
	}
	if (E.Writing > 0 || FPlatformTime::Seconds() < E.TellUntil)
	{
		const FString Text = E.Writing > 0 ? FString(TEXT("Writing the picture...")) : TEXT("Saved: ") + E.Told;
		float W = 0, H = 0;
		GetTextSize(Text, W, H, Font, S);
		const float Bw = W + (E.Writing > 0 ? 28 : 190) * S, X = (Canvas->ClipX - Bw) / 2, Y = (bDrives ? 146 : 72) * S;
		PaperBox(X, Y, Bw, 38 * S);
		P.Buttons.Add({FBox2D(FVector2D(X, Y), FVector2D(X + Bw, Y + 38 * S)), ERvAct::Ui, -1000000 - RV_PANES});
		WriteText(Text, GRvInks.Ink, X + 14 * S, Y + 10 * S, Font, S);
		float Bx = X + W + 28 * S;
		if (E.Writing <= 0) Button(P, TEXT("Open the folder"), Bx, Y + 7 * S, S, ERvAct::Sheet, RvCameraFolder, false, true);
	}
	if (!E.bWindow || P.bMenu) return;
	const bool bRides = P.bFollow && P.Chosen;
	const float X = FMath::Min(Canvas->ClipX / 2 + 300 * S, Canvas->ClipX - 444 * S), Y = 72 * S, W = 430 * S, H = 400 * S;
	PaperBox(X, Y, W, H);
	P.Buttons.Add({FBox2D(FVector2D(X, Y), FVector2D(X + W, Y + H)), ERvAct::Ui, -1000000 - RV_PANES});
	WriteText(TEXT("Camera"), GRvInks.Gold, X + 14 * S, Y + 10 * S, Font, 1.25f * S);
	float Bx = X + W - 32 * S;
	Button(P, TEXT("x"), Bx, Y + 8 * S, S, ERvAct::Sheet, RvCamera, false, true);
	struct FLine { rv::art::Icon Icon; FString Text; int32 Does; };
	const FLine Lines[] = {{rv::art::Icon::Camera, RvWithKey(TEXT("Take a picture"), Deed::Picture), RvCameraPhoto}, {rv::art::Icon::Seen, TEXT("What to see, and what to see through"), RvCameraSee},
		{rv::art::Icon::Look, bRides ? TEXT("A small view of this vehicle") : TEXT("A small view of this place"), RvCameraView}, {rv::art::Icon::Play, TEXT("Travel around by itself, until a key is pressed"), RvCameraTravel},
		{rv::art::Icon::Home, RvWithKey(TEXT("To your headquarters, or where you began"), Deed::Home), RvCameraHome}, {rv::art::Icon::Map, RvWithKey(TEXT("Straight from above, and back"), Deed::NorthUp), RvCameraAbove},
		{rv::art::Icon::Hidden, RvWithKey(TEXT("Only the land, without windows"), Deed::HideAll), RvCameraLand}};
	float Ly = Y + 44 * S;
	for (const FLine& L : Lines)
	{
		Icon(int32(L.Icon), X + 14 * S, Ly, 24 * S);
		Bx = X + 46 * S;
		Button(P, L.Text, Bx, Ly, S, ERvAct::Sheet, L.Does, false, true);
		Ly += 32 * S;
	}
	/* Four places to come back to. */
	for (const bool bKeep : {false, true})
	{
		Icon(int32(bKeep ? rv::art::Icon::Save : rv::art::Icon::Place), X + 14 * S, Ly, 24 * S);
		WriteText(bKeep ? TEXT("Remember this place as") : TEXT("Go back to place"), GRvInks.Ink, X + 48 * S, Ly + 4 * S, Font, S);
		Bx = X + 230 * S;
		for (int32 i = 0; i < 4; i++) Button(P, FString::FromInt(i + 1), Bx, Ly, S, ERvAct::Sheet, (bKeep ? RvCameraKeep : RvCameraGo) + i, false, bKeep || P.HasPlace(i));
		Ly += 32 * S;
	}
	Ly += 6 * S;
	if (!bRides) { WriteText(TEXT("Follow a vehicle, and here you can ride along with it."), GRvInks.Soft, X + 14 * S, Ly + 4 * S, Font, 0.95f * S); return; }
	static const rv::art::Icon Pictures[] = {rv::art::Icon::Renew, rv::art::Icon::Locked, rv::art::Icon::Look, rv::art::Icon::Next, rv::art::Icon::Down, rv::art::Icon::Drive};
	const TCHAR* Tips[] = {TEXT("Go round it slowly"), TEXT("Look from one side"), TEXT("Travel beside it"), TEXT("Travel behind it"), TEXT("Look from above"), TEXT("See the world as its driver does")};
	static_assert(UE_ARRAY_COUNT(Pictures) == int32(rvui::Way::COUNT));
	WriteText(TEXT("Go along"), GRvInks.Ink, X + 14 * S, Ly + 4 * S, Font, S);
	Bx = X + 96 * S;
	Button(P, TEXT("My own way"), Bx, Ly, S, ERvAct::Sheet, RvCameraOwn, !E.Along, true);
	for (int32 i = 0; i < int32(rvui::Way::COUNT); i++) IconButton(P, int32(Pictures[i]), Tips[i], Bx, Ly - 3 * S, S, ERvAct::Sheet, RvCameraWays + i, E.Along && *E.Along == rvui::Way(i), true, 30);
}
