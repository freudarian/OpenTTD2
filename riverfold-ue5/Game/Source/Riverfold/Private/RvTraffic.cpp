// Everything that moves: trains, signals, doors, wheels of the industries, and smoke.
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "RvWorld.h"
#include "RvNear.h"
#include "RvOwn.h"
#include "rvui/shelf.h"
#include "rvart/board.h"
#include "rvart/puff.h"
#include "rvart/soft.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Misc/App.h"
#include "Misc/ScopeExit.h"

using namespace rv;

static FVector ToV(const art::V3& P) { return FVector(P.x, P.y, P.z); }
static art::V3 ToA(const FVector& P) { return {P.X, P.Y, P.Z}; }
/** A number from 0 to 1 that is always the same for the same A and B. */
static double Dice(uint32 A, uint32 B) { return HashCombineFast(::GetTypeHash(A * 2654435761u + 7), ::GetTypeHash(B * 40503u + 3)) % 10007 / 10006.0; }

/** Metres up to which trains and road vehicles show the model of an add-on. Behind that comes the built-in one that they are like, which gets simpler far away. */
constexpr double OWN_FAR = 2000;

void FRvLoose::Add(const art::Placement& P)
{
	if (P.piece < 0 || P.piece >= RV_PIECES) return;
	Tint[P.piece].Append({float(P.tint.x), float(P.tint.y), float(P.tint.z)});
	if (art::IsSoft(P.piece))
	{
		/* Its stretch is its motion: SoftNumbers. */
		art::Placement Body = P;
		Body.stretch = {1, 1, 1};
		Where[P.piece].Add(PlaceOf(Body));
		Tint[P.piece].Append({float(P.stretch.x), float(P.stretch.y), float(P.stretch.z)});
	}
	else Where[P.piece].Add(PlaceOf(P));
}

/**
 * Changes only what is different, so that things that stand still cost nothing.
 * The number of instances only grows: the engine loses the speed of all of them when some are taken away, and then what moves gets smeared.
 */
void ARvWorld::ShowLoose()
{
	static const FTransform Hidden(FQuat::Identity, FVector(0, 0, -30000), FVector(0.001));
	for (int32 k = 0; k < RV_PIECES; k++)
	{
		TArray<FTransform>& Where = Loose.Where[k];
		TArray<float>& Tint = Loose.Tint[k];
		TArray<FTransform>& Last = Loose.Last[k];
		if (Where.IsEmpty() && Last.IsEmpty()) continue;
		UInstancedStaticMeshComponent*& Part = Loose.Parts[k];
		if (!Part) { Part = AddInstances(PieceMeshes[k], {}); Part->SetNumCustomDataFloats(art::IsSoft(k) ? 6 : 3); Part->SetHasPerInstancePrevTransforms(true); Part->bAffectDistanceFieldLighting = !bLooseUnlit; if (k == art::piece::LIGHT_BEAM || k == art::piece::HEAD_BEAM || k == art::piece::LIGHT_POOL || k == art::piece::LIGHT_AHEAD || k == art::piece::WINDOW_FOLK || k == art::piece::WINDOW_FOLK_CAP) Part->SetCastShadow(false); }
		const int32 Before = Last.Num();
		if (Where.Num() > Before)
		{
			const int32 Room = FMath::Max(Where.Num(), Before * 3 / 2);
			TArray<FTransform> More;
			for (int32 i = Before; i < Room; i++) More.Add(Where.IsValidIndex(i) ? Where[i] : Hidden);
			RvCheckPlaces(Part, More);
			Part->AddInstances(More, false, true, false);
			Last.Append(More);
		}
		while (Where.Num() < Last.Num()) { Where.Add(Hidden); Tint.Append({1, 1, 1}); if (art::IsSoft(k)) Tint.Append({0, 0, 0}); }
		bool bMoved = false;
		for (int32 i = 0; i < Where.Num() && !bMoved; i++) bMoved = !Where[i].Equals(Last[i], 0.001);
		/* With the places of the frame before. Once more after it has stopped. */
		if (bMoved || Loose.bMoved[k])
		{
			/* Only those that moved, and once more those that have just stopped. A parked car, a signal or a place that is free keeps its shadow; -RvSendAll sends all of them, as until version 35. */
			TArray<bool>& Moving = Loose.Moving[k];
			Moving.SetNumZeroed(Where.Num());
			TArray<bool> Now;
			Now.SetNumZeroed(Where.Num());
			for (int32 i = 0; i < Where.Num(); i++) { Now[i] = !Where[i].Equals(Last[i], 0.001); if (FVector::DistSquared(Where[i].GetLocation(), Last[i].GetLocation()) > 1e6) Last[i] = Where[i]; }
			RvCheckPlaces(Part, Where);
			int64 Count = 0;
			if (bSendAll) { Part->BatchUpdateInstancesTransforms(0, Where, Last, true, false, false); Count = Where.Num(); }
			else RvStretches(Where.Num(), [&](int32 i) { return Now[i] || Moving[i]; }, [&](int32 From, int32 Num) {
				Part->BatchUpdateInstancesTransforms(From, TArray<FTransform>(&Where[From], Num), TArray<FTransform>(&Last[From], Num), true, false, false);
				Count += Num;
			});
			Sent += Count; Spared += Where.Num() - Count;
			Moving = MoveTemp(Now);
		}
		Loose.bMoved[k] = bMoved;
		if (Tint != Loose.Shown[k]) Part->SetCustomData(0, Where.Num() - 1, Tint, false);
		::Swap(Where, Last);
		::Swap(Tint, Loose.Shown[k]);
		Where.Reset();
		Tint.Reset();
	}
}

double ARvWorld::MastAhead() const
{
	if (!Driven.Is) return -1;
	const FVector Eye = ToV(Driven.Is->At(Driven.Seat.eye)), X = ToV(Driven.Is->x), Y = ToV(Driven.Is->y);
	double Next = 1e9;
	for (const auto& [Key, C] : HomeCells) for (const FTransform& T : C.In().Where[art::piece::MAST])
	{
		const FVector To = T.GetLocation() / 100 - Eye;
		const double Far = To | X;
		if (Far > 0 && Far < Next && FMath::Abs(To | Y) < 4) Next = Far; // Farther to the side it is that of another track.
	}
	return Next < 1e9 ? Next : -1;
}

TArray<FVector> ARvWorld::ShownOf(int32 Piece, const FVector2D& Near, double Far) const
{
	TArray<FVector> Out;
	const UInstancedStaticMeshComponent* Part = Piece >= 0 && Piece < RV_PIECES ? Loose.Parts[Piece] : nullptr;
	if (!Part || !Part->IsVisible() || !Part->GetStaticMesh() || Part->GetInstanceCount() < Loose.Last[Piece].Num()) return Out;
	for (const FTransform& T : Loose.Last[Piece]) if (const FVector P = T.GetLocation() / 100; T.GetScale3D().X > 0.01 && FVector2D::Distance(FVector2D(P.X, P.Y), Near) < Far) Out.Add(P);
	return Out;
}

/** Wheels, belts and animals of the industries near the camera, and their smoke. */
void ARvWorld::UpdateMovers(float Delta)
{
	/* Homes make a fire when it is cold, most of them in the morning and the evening. Only the first few hundred metres, and never so many that trains and works lose their smoke. */
	static const bool bHearths = RvHas(TEXT("Hearths"));
	const double Early = FMath::Clamp(1 - FMath::Abs(Light.hour - 7.5) / 2.5, 0.0, 1.0), Late = FMath::Clamp(1 - FMath::Abs(Light.hour - 19.5) / 4, 0.0, 1.0);
	/* In a large town fewer of them, everywhere: 150 fires fill most of the 1,000 puffs. */
	const double Fires = !bHearths || Showing.bCalm ? 0 : FMath::Min(150.0 / FMath::Max(1, HearthsNear), FMath::Clamp((13 - Sky.degrees) / 13, 0.0, 1.0) * (0.35 + 0.45 * FMath::Max(Early, Late)) * (Showing.Detail < 0.8 ? 0.5 : 1));
	int32 Hearths = 0;
	TArray<TPair<double, const art::Mover*>> Stock; ///< Farm animals, and how far away they are.
	if (Moment->Life) for (auto& [Key, C] : HomeCells)
	{
		if (C.Level < 1 || (C.In().Movers.IsEmpty() && C.In().Smoke.IsEmpty())) continue;
		const double Far = FVector::Dist2D(C.In().Origin / 100, ViewPoint);
		if (Far > 1800) continue;
		uint32 Last = 0;
		int32 Busy = 0;
		double Run = 0;
		static const bool bMoves = RvHas(TEXT("Movers")), bSmokes = RvHas(TEXT("WorksSmoke"));
		if (bMoves && C.Level >= 2 && Far < 900) for (const FRvMover& M : C.In().Movers)
		{
			if (!M.Site)
			{
				/* Flags, lifts and fountains of a town. */
				if (Far > 600) continue;
				if (art::IsStock(M.Mover.part.piece)) { Stock.Emplace(EyesTo(ToV(M.Mover.part.frame.o)), &M.Mover); continue; }
				art::Placement P = M.Mover.part;
				P.frame = art::MovedAt(M.Mover, Seconds);
				Loose.Add(P);
				continue;
			}
			if (M.Site != Last)
			{
				Last = M.Site;
				const auto L = Moment->Life->find(Last);
				Busy = L == Moment->Life->end() ? 0 : L->second;
				Run = Runs.FindOrAdd(Last) += Delta * Busy / 100.0;
			}
			if (Busy < M.Mover.least) continue;
			if (art::IsStock(M.Mover.part.piece)) { Stock.Emplace(EyesTo(ToV(M.Mover.part.frame.o)), &M.Mover); continue; }
			art::Placement P = M.Mover.part;
			P.frame = art::MovedAt(M.Mover, Run);
			Loose.Add(P);
		}
		if (bSmokes) for (int32 i = 0; i < C.In().Smoke.Num(); i++)
		{
			const FRvSmoke& M = C.In().Smoke[i];
			if (M.Site == RV_HEARTH)
			{
				if (Fires <= 0 || Far > 800 || FVector::DistSquared(ToV(M.Mark.at), ViewPoint) > FMath::Square(600.0)) continue;
				Hearths++;
				const uint32 Own = uint32(int32(M.Mark.at.x * 10)) * 31 + uint32(int32(M.Mark.at.y * 10));
				const double Every = 1.1, Shift = Dice(Own, 5) * Every;
				if (Dice(Own, 4) >= Fires || Puffs.Num() > 1000 || FMath::FloorToDouble((Seconds + Shift) / Every) == FMath::FloorToDouble((Seconds - Delta + Shift) / Every)) continue;
				Puff(ToV(M.Mark.at), FVector(0.9, 0.35, 0.9), 0.22f, 0.30f, 6, FLinearColor(0.72f, 0.72f, 0.73f, 0.20f));
				continue;
			}
			/* A stove in the office of a dock or in a depot: a little, near by. */
			if (!M.Site && Far > 600) continue;
			const auto L = Moment->Life->find(M.Site);
			const int32 Life = !M.Site ? 25 : L == Moment->Life->end() ? 0 : L->second;
			if (Life < 5) continue;
			using Kind = art::Mark::Kind;
			const Kind K = M.Mark.kind;
			const double Every = K == Kind::Flame ? 0.12 : K == Kind::Dust ? 1.6 : 0.55, Shift = Dice(M.Site, i) * Every;
			if (FMath::FloorToDouble((Seconds + Shift) / Every) == FMath::FloorToDouble((Seconds - Delta + Shift) / Every)) continue;
			const FVector At = ToV(M.Mark.at);
			const float Size = FMath::Clamp(float(M.Mark.size), 0.25f, 3.f), Part = 0.35f + 0.65f * Life / 100;
			if (K == Kind::Flame) Puff(At, FVector(0.2, 0, 1.6), Size * 0.6f, -Size * 0.3f, 0.6f, FLinearColor(1, 0.36f, 0.05f, 0.8f));
			else if (K == Kind::Dust) Puff(At, FVector(0.5, 0.2, 0.25), Size * 0.6f, 0.35f, 3.5f, FLinearColor(0.45f, 0.38f, 0.28f, 0.16f * Part));
			else if (K == Kind::Steam) Puff(At, FVector(0.8, 0.3, 2.2), Size, 0.7f, 5, FLinearColor(0.92f, 0.94f, 0.95f, 0.3f * Part));
			else Puff(At, FVector(1.1, 0.4, 1.9), Size, 0.75f, 9, FLinearColor(0.17f, 0.16f, 0.155f, 0.34f * Part));
		}
	}
	HearthsNear = Hearths;
	/* Farm animals near the camera are those of the pack, the nearest first. Further away, for more than these and in the toy world ours are shown. */
	int32 Left = Stock.Num() && RvClimeOf(Moment->Map.get()) != art::Clime::Toy && PackFarm() ? (Showing.bCalm ? 12 : Showing.Detail < 0.8 ? 20 : Showing.Detail < 0.95 ? 30 : 40) : 0;
	const double Reach = 130 * FMath::Min(Showing.Detail, 1.2);
	if (Left) Stock.Sort([](const auto& A, const auto& B) { return A.Key < B.Key; });
	std::vector<art::Placement> Parts;
	for (const auto& [Off, M] : Stock) art::PoseStock(*M, Seconds, Parts, Off < Reach && Left-- > 0 ? &Pullers : nullptr);
	for (const art::Placement& P : Parts) Loose.Add(P);
}

static art::V3 GoodsColour(Cargo Kind)
{
	switch (Kind)
	{
		case Cargo::Coal: return {0.022, 0.022, 0.026};
		case Cargo::IronOre: return {0.26, 0.08, 0.035};
		case Cargo::CopperOre: return {0.10, 0.22, 0.16};
		case Cargo::Stone: return {0.36, 0.34, 0.31};
		case Cargo::Grain: return {0.60, 0.40, 0.11};
		case Cargo::Wood: case Cargo::Planks: return {0.33, 0.19, 0.09};
		case Cargo::Fruit: case Cargo::Food: return {0.55, 0.20, 0.05};
		default: return {0.30, 0.25, 0.19};
	}
}

static art::Frame OnTrack(const FVector& Place, const FVector& Way)
{
	const FVector X = Way.GetSafeNormal(), Y = FVector(-X.Y, X.X, 0).GetSafeNormal(), Z = X ^ Y;
	return {ToA(Place), ToA(X), ToA(Y), ToA(Z)};
}

/** The middle of a road vehicle that is one stiff piece: from its front, and its last wheels. */
static art::Frame OnRoad(const art::V3& First, const art::V3& Last, int32 Model, bool bTurned)
{
	const FVector A = ToV(First), Way = (A - ToV(Last)).GetSafeNormal(1e-6, FVector::ForwardVector);
	const double Long = size_t(Model) < RoadModels().size() ? RoadModels()[Model].length / 10.0 : 0;
	return OnTrack(A - Way * (Long / 2), bTurned ? -Way : Way);
}

bool ARvWorld::TrainAt(uint32 Id, FVector& Place, FVector& Forward) const
{
	if (RvFleetOf(Id) == 3)
	{
		const FRvPlaneView* V = Moment->Planes.FindByPredicate([Id](const FRvPlaneView& S) { return S.Id == Id; });
		if (!V) return false;
		Place = FVector(V->P, V->Z);
		Forward = FVector(V->Dir, 0);
		return true;
	}
	if (RvFleetOf(Id) == 2)
	{
		const FRvShipView* V = Moment->Ships.FindByPredicate([Id](const FRvShipView& S) { return S.Id == Id; });
		if (!V) return false;
		Place = FVector(V->P, V->Z);
		Forward = FVector(V->Dir, 0);
		return true;
	}
	if (RvFleetOf(Id) == 1)
	{
		/* A bus, a truck or a tram. */
		const FRvRoadView* V = Moment->Wheels.FindByPredicate([Id](const FRvRoadView& R) { return R.Id == Id; });
		if (!V || V->Holds.Num() < 2) return false;
		Place = V->Holds[0];
		Forward = (V->Holds[0] - V->Holds.Last()).GetSafeNormal();
		return true;
	}
	const FRvTrainView* T = Train(Id);
	if (!T) return false;
	if (T->State == TrainState::InDepot || T->Cars.IsEmpty() || !T->Cars[0].bShown)
	{
		Place = T->Head;
		if (const auto D = Moment->Rails->depots.find(T->Depot); D != Moment->Rails->depots.end()) { Place = FVector(D->second.p.x, D->second.p.y, D->second.p.z); Forward = FVector(-D->second.in.x, -D->second.in.y, 0); }
		return true;
	}
	FVector F = T->Cars[0].Front, B = T->Cars[0].Back;
	if (Earlier) if (const FRvTrainView* O = Earlier->Fleet.FindByPredicate([Id](const FRvTrainView& V) { return V.Id == Id; }))
		if (O->Cars.Num() == T->Cars.Num() && O->bFlipped == T->bFlipped && O->Cars[0].bShown && FVector::Dist(O->Cars[0].Front, F) < 8)
		{
			const double Part = FMath::Clamp(SimTime / World::STEP, 0.0, 1.0);
			F = FMath::Lerp(O->Cars[0].Front, F, Part);
			B = FMath::Lerp(O->Cars[0].Back, B, Part);
		}
	Place = (F + B) / 2;
	Forward = (F - B).GetSafeNormal();
	return true;
}

/** What moves between two steps of the rules, by the numbers of the rules. It goes with its world: in the next one the same numbers are other things. */
struct FRvMoving
{
	struct FLook { double Turns = 0, Gear = 1, Ground = 1, Open = 0; int32 Seen = 0; }; ///< Of a plane.
	struct FField { uint32 Slab = 0; int32 Hangars = 0; bool bPads = false; FVector2D Middle; art::AirportArt Art; };
	struct FCranes { double Time = 0, Share = 0; };
	TMap<uint32, FLook> Looks;
	int32 Frame = 0;
	LayoutPtr SeenStops;                   ///< The airports of this layout, as the models want them.
	TArray<FField> Fields;
	TMap<uint64, double> Doors, Served;
	TMap<uint32, FCranes> Working;         ///< For each dock.
	TMap<uint32, double> CraneTime;        ///< For each ship with cranes of its own.
	NetworkPtr SeenNet;
	TArray<TPair<uint32, art::LockArt>> SeenLocks;
	TMap<uint64, TPair<uint8, double>> Lamps; ///< Of traffic lights: what they showed, and since when.
};

/** Looks at all signals again after a change of the tracks. A bridge that was there before stays until its room is checked again, so nothing flickers. */
void ARvWorld::FindSignalBridges()
{
	static const bool bOn = RvHas(TEXT("SignalBridges"));
	if (!bOn || !Moment->Net || !Moment->Rails) return;
	if (BridgesFor != Moment->Rails || BridgesOn != Moment->Net)
	{
		BridgesFor = Moment->Rails; BridgesOn = Moment->Net;
		const std::vector<art::SignalPlace> Places = RvSignalPlaces(*Moment->Net, *Moment->Rails);
		std::vector<FSignalBridge> Fresh;
		TMap<uint32, int32> Of;
		for (art::SignalBridge& B : art::BridgesOver(Places))
		{
			FSignalBridge N;
			if (const int32* Old = BridgeOf.Find(B.ids[0]); Old && SignalBridges[*Old].Is.ids == B.ids) { N.bFits = SignalBridges[*Old].bFits; N.Parts = SignalBridges[*Old].Parts; }
			for (const uint32 Id : B.ids) Of.Add(Id, int32(Fresh.size()));
			N.Is = std::move(B);
			Fresh.push_back(std::move(N));
		}
		SignalBridges = std::move(Fresh);
		BridgeOf = MoveTemp(Of);
	}
	/* Each new road anywhere lets all of them be looked at again, so only a little in each frame. */
	const double Began = FPlatformTime::Seconds();
	for (FSignalBridge& B : SignalBridges)
	{
		if (B.bChecked || FVector::Dist(FVector(B.Is.a.x, B.Is.a.y, B.Is.a.z), ViewPoint) > 1700) continue;
		B.bChecked = true;
		B.bFits = RvFitBridge(Land(), *Moment, B.Is, B.Parts);
		if (FPlatformTime::Seconds() - Began > 0.0007) break;
	}
}

/** The body comes first. With a model of an add-on the driver gets a plain cab. */
static bool RvIsOwn(const std::vector<art::Placement>& Parts) { return !Parts.empty() && Parts[0].piece >= art::piece::COUNT; }

void ARvWorld::SitIn(const art::Seat& Seat, const art::Frame& Is, const art::V3& Company, double Speed, double Fill, float Delta, std::vector<art::Placement>& Parts)
{
	FRvDriven& D = Driven;
	/* How sharp the bend is tells how far the steering wheel is turned. */
	const double Turned = FMath::Atan2(D.Ahead.x * Is.x.y - D.Ahead.y * Is.x.x, D.Ahead.x * Is.x.x + D.Ahead.y * Is.x.y), Gone = Speed * Delta;
	D.Wheel = FMath::FInterpTo(D.Wheel, Gone > 0.01 && FMath::Abs(Turned) < 0.5 ? FMath::Clamp(-Turned / Gone * 14, -1.0, 1.0) : 0.0, double(Delta), 4.0);
	D.Pulls = FMath::FInterpTo(D.Pulls, Speed < 0.2 ? 0.0 : FMath::Clamp(0.35 + (Speed - D.Speed) / FMath::Max(double(Delta), 0.001) * 0.5, 0.0, 1.0), double(Delta), 2.0);
	D.Ahead = Is.x; D.Speed = Speed; D.Seat = Seat; D.Is = Is;
	if (Seat.cab == art::Cab::None) return;
	art::CabArt Art;
	Art.company = Company; Art.speed = FMath::Clamp(Speed / FMath::Max(D.Most * 1.15, 1.0), 0.0, 1.0); Art.load = Fill; Art.power = D.Pulls; Art.turn = D.Wheel; Art.hour = Light.hour;
	Art.wipe = D.Wipers.Step(Delta, FMath::Max(Sky.rain, Sky.snow));
	art::PoseRide(Seat, Art, Is, Parts);
}

/** A soft light behind the driver. The windows let in too little of the sky: the light that Lumen bounces around does not know so small a room. -RvCabLight=2: twice as much. */
void ARvWorld::LightCab()
{
	static const double Much = [] { float V = 1; FParse::Value(FCommandLine::Get(), TEXT("RvCabLight="), V); return double(V); }();
	const bool bOn = Driven.Is && Driven.Seat.cab != art::Cab::None && Much > 0;
	if (!CabLight && bOn)
	{
		CabLight = NewObject<UPointLightComponent>(this);
		CabLight->SetMobility(EComponentMobility::Movable);
		CabLight->SetupAttachment(RootComponent);
		CabLight->SetIntensityUnits(ELightUnits::Candelas);
		CabLight->SetSourceRadius(20);
		CabLight->SetCastShadows(false);
		CabLight->SetAttenuationRadius(260);
		CabLight->SetLightColor(FLinearColor(1, 0.95f, 0.88f));
		CabLight->RegisterComponent();
	}
	if (!CabLight) return;
	if (CabLight->IsVisible() != bOn) CabLight->SetVisibility(bOn);
	if (!bOn) return;
	const art::V3 Eye = Driven.Seat.eye;
	CabLight->SetWorldLocation(ToV(Driven.Is->At({Eye.x - 0.35, Eye.y, Eye.z + 0.3})) * 100);
	CabLight->SetIntensity(float(Much * FMath::Max(25.0, 0.06 * (SunLight ? double(SunLight->Intensity) : 0))));
}

/** Trains, signals and the doors of depots. */
void ARvWorld::UpdateTraffic(float Delta)
{
	Seconds += Delta;
	Gangways.Reset();
	Driven.Is.Reset();
	ON_SCOPE_EXIT { LightCab(); };
	if (!Moving) Moving = MakeShared<FRvMoving>();
	FRvMoving& Kept = *Moving;
	if (!Moment->Rails) return;
	const double Part = FMath::Clamp(SimTime / World::STEP, 0.0, 1.0);
	std::vector<art::Placement> Out;
	TMap<uint32, const FRvTrainView*> Old;
	if (Earlier) for (const FRvTrainView& T : Earlier->Fleet) Old.Add(T.Id, &T);
	const std::vector<TrainModel>& Models = TrainModels();
	static const bool bDressed = RvHas(TEXT("ToyTrains"));
	const bool bToyTrains = bDressed && RvClimeOf(Moment->Map.get()) == art::Clime::Toy;

	for (const FRvTrainView& T : Moment->Fleet)
	{
		if (T.State == TrainState::InDepot || T.Cars.IsEmpty() || EyesTo(T.Head) > 5000) continue;
		const FRvTrainView* const* Found = Old.Find(T.Id);
		const FRvTrainView* O = Found && (*Found)->Cars.Num() == T.Cars.Num() && (*Found)->bFlipped == T.bFlipped ? *Found : nullptr;
		const Wreck* Hit = nullptr;
		for (const Wreck& W : Moment->Wrecks) if (T.State == TrainState::Crashed && (W.first == T.Id || W.second == T.Id)) Hit = &W;
		/* Where the wheels stand now. */
		struct FStand { FVector F, B; bool bShown; };
		TArray<FStand, TInlineAllocator<32>> Stand;
		for (int32 c = 0; c < T.Cars.Num(); c++)
		{
			const FRvCarView& C = T.Cars[c];
			FStand S{C.Front, C.Back, C.bShown};
			if (O && O->Cars[c].bShown && C.bShown && FVector::Dist(O->Cars[c].Front, C.Front) < 8) { S.F = FMath::Lerp(O->Cars[c].Front, C.Front, Part); S.B = FMath::Lerp(O->Cars[c].Back, C.Back, Part); }
			Stand.Add(S);
		}
		const double Travelled = O && FMath::Abs(O->Travelled - T.Travelled) < 8 ? FMath::Lerp(O->Travelled, T.Travelled, Part) : T.Travelled;
		bool bAsked = false;
		for (int32 c = 0; c < Stand.Num(); c++)
		{
			if (!Stand[c].bShown) continue;
			const FRvCarView& C = T.Cars[c];
			const TrainModel& M = Models[FMath::Min<size_t>(C.Model, Models.size() - 1)];
			art::CarArt Car;
			Car.car = art::Car(FMath::Min<int32>(RvDrawn(Good::Train, C.Model), int32(art::Car::End) - 1)); // In the same order.
			if (Cargo(C.Cargo) != NOTHING) Car.look = art::Goods(SpecOf(Cargo(C.Cargo)).look);
			else if (M.load != NOTHING) Car.look = art::Goods(SpecOf(M.load).look);
			Car.company = RvPaints(T.Company, rvui::LiveryOf(Good::Train, C.Model));
			Car.goods = GoodsColour(Cargo(C.Cargo));
			Car.fill = C.Fill;
			Car.wire = T.State != TrainState::InDepot;
			Car.toy = bToyTrains;
			FVector F = Stand[c].F, B = Stand[c].B, Way = (F - B).GetSafeNormal();
			if (Way.IsNearlyZero()) continue;
			/* In a bend each set of wheels follows the track. */
			const double Long = FVector::Dist(F, B);
			auto Bend = [&](const FVector& P, const FVector& Q) {
				const FVector Gap = (P - Q).GetSafeNormal();
				if (Gap.IsNearlyZero() || (Gap | Way) < 0.7) return Way;
				return FMath::Lerp(Way, Gap, Long / (Long + FVector::Dist(P, Q))).GetSafeNormal();
			};
			/* The rules give its own front and back. So Way is where its nose points, and Goes where the train goes. */
			const FVector Goes = C.bTurned ? -Way : Way;
			const int32 First = T.bFlipped ? Stand.Num() - 1 : 0, Last = T.bFlipped ? 0 : Stand.Num() - 1;
			FVector FrontWay = Way, BackWay = Way;
			if (c > 0 && Stand[c - 1].bShown) FrontWay = Bend(Stand[c - 1].B, F);
			if (c + 1 < Stand.Num() && Stand[c + 1].bShown) BackWay = Bend(B, Stand[c + 1].F);
			const double Pivot = art::SizeOf(Car.car).pivot;
			const FVector Middle = (F + B) / 2;
			art::Frame Front = OnTrack(Middle + Way * Pivot, FrontWay), Back = OnTrack(Middle - Way * Pivot, BackWay);
			/* On a beam or a guideway it leans with the track. */
			if (const Rail Needs = LikeOf(M.needs); (Needs == Rail::Monorail || Needs == Rail::Maglev) && Moment->Net) for (art::Frame* Wheels : {&Front, &Back})
			{
				const rv::Hit Under = Moment->Net->Nearest({Wheels->o.x, Wheels->o.y}, 4, Kind::Track, true);
				const Edge* Rides = Under.edge ? Moment->Net->GetEdge(Under.edge) : nullptr;
				if (!Rides || RvWayOf(*Rides) == art::Way::Rails) continue;
				const Vec2 Dir = Rides->path.Direction(Under.s);
				const double Lean = RvLeanAt(*Moment->Net, *Rides, Under.s) * (Dir.x * Wheels->x.x + Dir.y * Wheels->x.y < 0 ? -1 : 1);
				art::Frame Line = *Wheels;
				Line.o.z = Rides->Z(Under.s);
				*Wheels = art::OnWay(RvWayOf(*Rides), Line, Lean);
			}
			if (Hit)
			{
				/* Thrown off the rails, most of all where they met. */
				const double Age = FMath::Max(0.0, double(int64(Moment->Tick) - Hit->tick) * World::STEP + SimTime - World::STEP);
				const double Move = 1 - FMath::Pow(1 - FMath::Clamp(Age / 1.1, 0.0, 1.0), 3);
				const FVector Met(Hit->p.x, Hit->p.y, Hit->p.z);
				const double Force = Move * FMath::Clamp(Hit->speed / 18, 0.4, 1.0) * FMath::Exp(-FVector::Dist(Met, Middle) / 45);
				const double Side = (c + T.Id) % 2 ? 1 : -1, A = Dice(T.Id, c), D = Dice(T.Id + 77, c);
				const double Turn = Side * (0.15 + 0.6 * A) * Force, Roll = Side * (0.25 + 1.05 * D) * Force;
				const FVector X = Way.RotateAngleAxis(FMath::RadiansToDegrees(Turn), FVector::UpVector);
				const FVector Y(-Way.Y, Way.X, 0);
				/* A body that lies on its side rests on its edge, not in the ground. */
				const FVector Now = Middle + Y * Side * (0.8 + 2.6 * D) * Force + FVector(0, 0, FMath::Sin(FMath::Abs(Roll)) * 1.35 - 0.25 * Force + FMath::Sin(Move * UE_PI) * 0.9 * Force * A);
				Front = OnTrack(Now + X * Pivot, X).Rolled(-Roll);
				Back = OnTrack(Now - X * Pivot, X).Rolled(-Roll);
			}
			Out.clear();
			if (const int32 Own = EyesTo(Middle) < OWN_FAR ? RvOwnPiece(Good::Train, C.Model) : 0) RvOwnDrives(Own, art::BodyOf(Car, Front, Back), Car.company, C.bTurned != T.bFlipped ? -Travelled : Travelled, Out);
			else
			{
				art::PoseCar(Car, Front, Back, C.bTurned != T.bFlipped ? -Travelled : Travelled, Out);
				if (const FCarDoor* Door = CarDoors.Find(uint64(T.Id) << 8 | uint8(c))) art::PoseCarDoors(Car, art::BodyOf(Car, Front, Back), Door->bLeft, FMath::SmoothStep(0.f, 1.f, Door->Open), Out);
			}
			if (!Hit && Car.look == art::Goods::People) PoseBoard(C.Fill, uint64(T.Id) << 8 | uint8(c), Middle, Out);
			if (T.Id == Driven.Id && c == First)
			{
				const double Half = RvIsOwn(Out) ? TrainModels()[C.Model].length / 20.0 : art::SizeOf(Car.car).length / 2;
				art::Seat Seat = RvIsOwn(Out) ? art::PlainSeat(art::SeatOf(Car.car), Half) : art::SeatOf(Car.car);
				const art::Frame Is = art::SeatFrame(Seat, art::BodyOf(Car, Front, Back), ToA(Goes), Half * 2);
				SitIn(Seat, Is, Car.company, T.Speed, C.Fill, Delta, Out);
			}
			for (const art::Placement& P : Out) Loose.Add(P);
			if (!Hit && HasNight(Middle, 900) && (c == 0 || c + 1 == Stand.Num()) && Shared->World->land.Height(Middle.X, Middle.Y) < Middle.Z + 6)
			{
				art::NightPose Pose;
				art::LightCar(Car.car, art::BodyOf(Car, Front, Back), ToA(Goes), c == First, c == Last, Pose);
				ShowNight(Pose);
			}

			if (!M.engine || Hit || FVector::Dist(Middle, ViewPoint) > 1600) continue;
			const bool bWorks = T.State == TrainState::Driving && T.Speed > 0.3;
			if (Shared->World->land.Height(Middle.X, Middle.Y) > Middle.Z + 6) continue; // In a tunnel.
			if (!bAsked)
			{
				/* Broken down: dark smoke out of its first engine, also out of an electric one. The others wait. */
				bAsked = true;
				const art::Frame Body = art::BodyOf(Car, Front, Back);
				art::V3 From{0, 0, 3.6};
				for (const art::CarMark& K : art::MarksOf(Car.car)) if (K.kind == art::CarMark::Kind::Smoke) { From = K.at; break; }
				SmokeTrouble(T.Id, T.State == TrainState::Broken, Body.At(From), ToA(Goes) * -T.Speed, 0.5, Delta);
			}
			if (T.State == TrainState::Broken) continue;
			const double Before = O ? O->Speed : T.Speed;
			const bool bPulls = T.Speed > Before + 1e-4, bCoal = Car.car <= art::Car::Marigold;
			/* Steam comes in beats, that can be told apart when the train sets off. */
			static const bool bBillows = RvHas(TEXT("Billows"));
			const double Every = !bWorks ? 0.8 : bCoal && bBillows ? FMath::Clamp(1.3 / T.Speed, 0.08, bPulls ? 0.42 : 0.6) : FMath::Clamp(0.75 / T.Speed, 0.05, bPulls ? 0.09 : 0.16);
			if (FMath::FloorToDouble(Seconds / Every) == FMath::FloorToDouble((Seconds - Delta) / Every)) continue;
			const art::Frame Body = art::BodyOf(Car, Front, Back);
			for (const art::CarMark& K : art::MarksOf(Car.car))
			{
				if (K.kind == art::CarMark::Kind::Smoke && bCoal && bBillows && bWorks)
				{
					/* Each ball has its own size, way and tone: white steam with some grey in it, and no brown pipe. */
					const float Tone = bPulls ? FMath::FRandRange(0.46f, 0.80f) : FMath::FRandRange(0.76f, 0.90f);
					const FVector Side(FMath::FRandRange(-0.45, 0.45), FMath::FRandRange(-0.45, 0.45), 0);
					Puff(ToV(Body.At(K.at)), Goes * T.Speed * 0.35 + Side + FVector(0.4, 0.2, FMath::FRandRange(2.6, 3.9)), FMath::FRandRange(0.36f, 0.56f), FMath::FRandRange(0.65f, 1.25f), bPulls ? 5.f : 3.8f, FLinearColor(Tone, Tone * 0.995f, Tone * 0.985f, bPulls ? 0.46f : 0.32f));
				}
				else if (K.kind == art::CarMark::Kind::Smoke) Puff(ToV(Body.At(K.at)), Goes * T.Speed * 0.35 + FVector(0.4, 0.2, bWorks ? 3.2 : 1.1), bCoal ? 0.42f : 0.2f, (bWorks ? 0.8f : 0.4f) * (bCoal ? 1.f : 0.6f), (bWorks ? 4.5f : 3.f) * (bCoal ? 1.f : 0.5f), !bCoal ? FLinearColor(0.22f, 0.22f, 0.23f, bPulls ? 0.3f : 0.12f) : bPulls ? FLinearColor(0.30f, 0.29f, 0.28f, 0.5f) : FLinearColor(0.80f, 0.80f, 0.79f, bWorks ? 0.42f : 0.22f));
				if (K.kind == art::CarMark::Kind::Steam && bPulls && T.Speed < 5) Puff(ToV(Body.At(K.at)), ToV(Body.Way(K.way)) * 1.6, 0.18f, 0.9f, 1.4f, FLinearColor(0.93f, 0.94f, 0.95f, 0.3f));
			}
		}
	}

	const bool bToys = RvStreetWorlds() && RvClimeOf(Moment->Map.get()) == art::Clime::Toy;
	/* Buses, trucks, trams and cars. Both moments have them in the same order. */
	{
		const TArray<FRvRoadView>* Was = Earlier ? &Earlier->Wheels : nullptr;
		auto Before = [](const FRvRoadView& A, const FRvRoadView& B) { return A.bCar != B.bCar ? B.bCar : A.Id < B.Id; };
		int32 o = 0;
		const int32 Year = Moment->Date.year;
		TArray<art::V3, TInlineAllocator<6>> Holds;
		for (const FRvRoadView& V : Moment->Wheels)
		{
			const FRvRoadView* O = nullptr;
			if (Was)
			{
				while (o < Was->Num() && Before((*Was)[o], V)) o++;
				if (o < Was->Num() && (*Was)[o].Id == V.Id && (*Was)[o].bCar == V.bCar && (*Was)[o].Holds.Num() == V.Holds.Num() && (*Was)[o].bTurned == V.bTurned && FVector::DistSquared((*Was)[o].Holds[0], V.Holds[0]) < 64) O = &(*Was)[o];
			}
			const double Far = EyesTo(V.Holds[0]);
			if (Far > (V.bCar ? 1500 : 5000)) continue;
			Holds.Reset();
			for (int32 h = 0; h < V.Holds.Num(); h++) Holds.Add(ToA(O ? FMath::Lerp(O->Holds[h], V.Holds[h], Part) : V.Holds[h]));
			const double Travelled = O && FMath::Abs(O->Travelled - V.Travelled) < 8 ? FMath::Lerp(O->Travelled, V.Travelled, Part) : V.Travelled;
			Out.clear();
			const bool bNight = !V.bBroken && HasNight(V.Holds[0], 600) && Shared->World->land.Height(V.Holds[0].X, V.Holds[0].Y) < V.Holds[0].Z + 5;
			art::NightPose Pose;
			if (V.bCart)
			{
				static const bool bCarts = RvHas(TEXT("Carts"));
				if (!bCarts) continue;
				const art::Clime Clime = RvClimeOf(Moment->Map.get());
				art::LifeView View = PeopleView(120); // Further away nobody sits on it.
				art::PoseCart(V.Look, std::span<const art::V3>(Holds.GetData(), Holds.Num()), V.Speed, Travelled, Clime, Clime == art::Clime::Hot && RvDryAt(Shared->World->land, {V.Holds[0].X, V.Holds[0].Y}), View, Out, false, Far < 160 && PackPulls() ? &Pullers : nullptr); // Further away ours are cheaper, and nobody sees the difference.
				if (bNight) { art::NightLight& L = Pose.lights.emplace_back(); L.kind = art::NightLight::Kind::Always; L.at = Holds[1] + art::V3{0, 0, 1.7}; L.colour = {1, 0.72, 0.40}; L.reach = 5; }
			}
			else if (bNight && V.bCar) art::LightCar(std::span<const art::V3>(Holds.GetData(), Holds.Num()), Pose);
			if (V.bCar && !V.bCart) art::PoseCar(V.Look, Year, std::span<const art::V3>(Holds.GetData(), Holds.Num()), Travelled, Out, bToys);
			else if (!V.bCar)
			{
				art::RoadArt Art;
				Art.road = art::Road(RvDrawn(Good::Road, V.Model));
				Art.company = RvPaints(V.Company, rvui::LiveryOf(Good::Road, V.Model));
				if (Cargo(V.Cargo) != NOTHING) Art.goods = art::Goods(SpecOf(Cargo(V.Cargo)).look);
				Art.colour = GoodsColour(Cargo(V.Cargo));
				Art.fill = V.Fill;
				float& Doors = DoorsOpen.FindOrAdd(V.Id);
				Doors = FMath::FInterpConstantTo(Doors, V.bDoors ? 1.f : 0.f, Delta, 1.2f);
				Art.doors = Doors;
				Art.turned = V.bTurned;
				if (const int32 Own = Far < OWN_FAR ? RvOwnPiece(Good::Road, V.Model) : 0) RvOwnDrives(Own, OnRoad(Holds[0], Holds.Last(), V.Model, Art.turned), Art.company, Art.turned ? -Travelled : Travelled, Out);
				else art::PoseRoad(Art, std::span<const art::V3>(Holds.GetData(), Holds.Num()), Travelled, Out);
				if (bNight) art::LightRoad(Art, std::span<const art::V3>(Holds.GetData(), Holds.Num()), V.bTurned, Pose);
				if (Art.goods == art::Goods::People) PoseBoard(V.Fill, V.Id, V.Holds[0], Out);
				if (V.Id == Driven.Id)
				{
					const bool bOwn = RvIsOwn(Out);
					const art::Frame Is = bOwn ? OnRoad(Holds[0], Holds.Last(), V.Model, false) : art::SeatFrame(Art.road, std::span<const art::V3>(Holds.GetData(), Holds.Num()));
					SitIn(bOwn ? art::PlainSeat(art::SeatOf(Art.road), RoadModels()[V.Model].length / 20.0) : art::SeatOf(Art.road), Is, Art.company, V.Speed, V.Fill, Delta, Out);
				}
				if (Far < 900 && Shared->World->land.Height(V.Holds[0].X, V.Holds[0].Y) < V.Holds[0].Z + 5) SmokeRoad(V.Id, Art, std::span<const art::V3>(Holds.GetData(), Holds.Num()), V.Speed, O && V.Speed > O->Speed + 1e-3, V.bBroken, Delta); // Not in a tunnel.
			}
			if (bNight) ShowNight(Pose);
			/* From far away the wheels are not seen. */
			const size_t Most = V.bCar && Far > 500 ? 1 : Out.size();
			for (size_t i = 0; i < Most; i++) Loose.Add(Out[i]);
		}
	}

	/* What a train has hit stands there for a minute, and smokes. */
	for (const RoadWreck& W : Moment->RoadWrecks)
	{
		const FVector At(W.p.x, W.p.y, W.p.z), Way = FVector(W.along.x, W.along.y, 0).RotateAngleAxis(35 + 40 * Dice(W.id, 3), FVector::UpVector);
		if (FVector::Dist(At, ViewPoint) > 2500) continue;
		{
			TArray<art::V3, TInlineAllocator<6>> Holds;
			Out.clear();
			if (W.vehicle && RvDrawn(Good::Road, W.model) < int32(art::Road::End))
			{
				art::RoadArt Art;
				Art.road = art::Road(RvDrawn(Good::Road, W.model));
				Art.company = RvPaints(RvMe(), rvui::LiveryOf(Good::Road, W.model)); // The rules forget whose it was.
				for (double B : art::HoldsOf(Art.road)) Holds.Add(ToA(At - Way * B));
				if (const int32 Own = RvOwnPiece(Good::Road, W.model)) RvOwnDrives(Own, OnRoad(Holds[0], Holds.Last(), W.model, false), Art.company, 0, Out);
				else art::PoseRoad(Art, std::span<const art::V3>(Holds.GetData(), Holds.Num()), 0, Out);
			}
			else if (W.model == 1) // A cart, without its horse.
			{
				for (double B : art::CART_HOLDS) Holds.Add(ToA(At - Way * B));
				art::PoseCart(W.look, std::span<const art::V3>(Holds.GetData(), Holds.Num()), 0, 0, RvClimeOf(Moment->Map.get()), RvDryAt(Shared->World->land, {At.X, At.Y}), PeopleView(120), Out, true);
			}
			else
			{
				for (double B : art::CAR_HOLDS) Holds.Add(ToA(At - Way * B));
				art::PoseCar(W.look, Moment->Date.year, std::span<const art::V3>(Holds.GetData(), Holds.Num()), 0, Out, bToys);
			}
			for (const art::Placement& P : Out) Loose.Add(P);
		}
		if (FMath::FloorToDouble(Seconds / 0.35) != FMath::FloorToDouble((Seconds - Delta) / 0.35)) Puff(At + FVector(0, 0, 1.3), FVector(0.8, 0.3, 2.4), 0.7f, 1.0f, 7, FLinearColor(0.06f, 0.06f, 0.06f, 0.4f));
	}

	/* Level crossings: the arms take 3 s. */
	/* Aircraft, and what moves at an airport: the doors of hangars, and the people and trucks at a stand. */
	{
		using EPhase = Plane::Phase;
		const double Part = FMath::Clamp(SimTime / World::STEP, 0.0, 1.0);
		using FLook = FRvMoving::FLook;
		TMap<uint32, FLook>& Looks = Kept.Looks;
		const int32 Now = ++Kept.Frame;
		std::vector<art::Placement> Out;
		TMap<uint32, art::PlaneArt> Arts;
		auto Towards = [Delta](double& Value, double To, double Seconds) { Value = To > Value ? FMath::Min(To, Value + Delta / Seconds) : FMath::Max(To, Value - Delta / Seconds); };
		for (const FRvPlaneView& V : Moment->Planes)
		{
			if (EyesTo(FVector(V.P, V.Z)) > 9000) continue;
			FVector2D P = V.P, Dir = V.Dir;
			double Z = V.Z, Bank = V.Bank, Pitch = V.Pitch;
			if (Earlier) if (const FRvPlaneView* O = Earlier->Planes.FindByPredicate([&](const FRvPlaneView& S) { return S.Id == V.Id; }); O && FVector2D::DistSquared(O->P, V.P) < 2500)
			{
				P = FMath::Lerp(O->P, V.P, Part); Dir = FMath::Lerp(O->Dir, V.Dir, Part).GetSafeNormal(); Z = FMath::Lerp(O->Z, V.Z, Part);
				Bank = FMath::Lerp(double(O->Bank), Bank, Part); Pitch = FMath::Lerp(double(O->Pitch), Pitch, Part);
			}
			const EPhase Phase = EPhase(V.Phase);
			const bool bAloft = Phase >= EPhase::Flying && Phase <= EPhase::Sinking, bRises = PlaneModels()[V.Model].Rises();
			FLook& L = Looks.FindOrAdd(V.Id);
			if (L.Seen != Now - 1) { L.Gear = bAloft && Phase != EPhase::Landing ? 0 : 1; L.Ground = bAloft ? 0 : 1; L.Open = 0; }
			L.Seen = Now;
			/* Propellers and rotors: fast in the air, slower on the ground, and still at a stand. A helicopter keeps turning while it rolls. */
			const double Spin = bAloft ? 25 : Phase == EPhase::Parked || Phase == EPhase::Wreck ? 0 : bRises ? 22 : 9 + FMath::Min(16.0, double(V.Speed) * 0.4);
			L.Turns = FMath::Fmod(L.Turns + Spin * Delta, 2000 * UE_DOUBLE_PI);
			Towards(L.Gear, Phase == EPhase::Flying || Phase == EPhase::Circling ? 0 : 1, 4);
			Towards(L.Ground, bAloft ? 0 : 1, 2.5);
			Towards(L.Open, Phase == EPhase::Parked ? 1 : 0, 6);
			art::PlaneArt& Art = Arts.Add(V.Id);
			Art.plane = art::Plane(RvDrawn(Good::Aircraft, V.Model));
			Art.company = RvPaints(V.Company, Livery::Aircraft);
			Art.turns = L.Turns; Art.gear = L.Gear; Art.ground = L.Ground; Art.open = L.Open;
			art::Frame F;
			const double C = FMath::Cos(Pitch), S2 = FMath::Sin(Pitch);
			F.o = {P.X, P.Y, Z};
			F.x = {Dir.X * C, Dir.Y * C, S2};
			F.y = {-Dir.Y, Dir.X, 0};
			F.z = {-Dir.X * S2, -Dir.Y * S2, C};
			/* The rules lean to the left above 0, and the frame turns the other way. */
			F = F.Rolled(-Bank);
			Out.clear();
			if (const int32 Own = RvOwnPiece(Good::Aircraft, V.Model)) Out.push_back(RvOwnAt(Own, F, Art.company));
			else art::PosePlane(Art, F, Out);
			if (bAloft) TrailPlane(V.Id, V.Model, F, Z - Shared->World->land.Height(P.X, P.Y));
			if (Phase == EPhase::Pushing) art::PosePush(Art.plane, F, Out);
			/* Its lamps, also by day. The strong ones while it lands or takes off. */
			const FVector Here(P.X, P.Y, Z);
			const bool bStrong = Phase == EPhase::Landing || Phase == EPhase::Rising || Phase == EPhase::Sinking || (Phase == EPhase::Rolling && V.Speed > 25);
			static const bool bLamps = RvHas(TEXT("PlaneLamps"));
			if (bLamps && Phase != EPhase::Parked && Phase != EPhase::Wreck && FVector::DistSquared(Here, ViewPoint) < FMath::Square(NightIs.lamps > 0 ? 5000.0 : 1500.0)) art::PosePlaneLamps(Art.plane, F, bStrong, Seconds, V.Id, Out);
			if (bStrong && HasNight(Here, 2500))
			{
				art::NightPose Pose;
				art::LightPlane(Art.plane, F, true, Pose);
				ShowNight(Pose);
			}
			PoseBoard(V.Fill, V.Id, Here, Out); // Above 0 only with people.
			if (V.Id == Driven.Id) SitIn(RvIsOwn(Out) ? art::PlainSeat(art::SeatOf(Art.plane), PlaneModels()[V.Model].length / 20.0) : art::SeatOf(Art.plane), F, Art.company, V.Speed, V.Fill, Delta, Out);
			for (const art::Placement& Q : Out) if (Q.piece >= 0) Loose.Add(Q);
		}
		for (const FRvAirWreck& K : Moment->AirWrecks)
		{
			if (FVector::DistSquared(K.P, ViewPoint) > FMath::Square(4000.0) || K.Model >= PlaneModels().size()) continue;
			art::PlaneArt Art;
			Art.plane = art::Plane(RvDrawn(Good::Aircraft, K.Model));
			Art.company = RvPaints(RvMe(), Livery::Aircraft);
			Art.gear = 0;
			art::Frame F = FrameAt({K.P.X, K.P.Y, K.P.Z + 0.6}, {K.Dir.X, K.Dir.Y});
			F = F.Rolled(0.16);
			Out.clear();
			if (const int32 Own = RvOwnPiece(Good::Aircraft, K.Model)) Out.push_back(RvOwnAt(Own, F, Art.company));
			else art::PosePlane(Art, F, Out);
			for (const art::Placement& Q : Out) if (Q.piece >= 0) Loose.Add(Q);
			if (FMath::FloorToDouble(Seconds / 0.3) != FMath::FloorToDouble((Seconds - Delta) / 0.3)) Puff(K.P + FVector(0, 0, 3), FVector(1.5, 0.6, 3.5), 2.2f, 3.0f, 9, FLinearColor(0.05f, 0.05f, 0.05f, 0.5f));
		}
		using FField = FRvMoving::FField;
		LayoutPtr& SeenStops = Kept.SeenStops;
		TArray<FField>& Fields = Kept.Fields;
		TMap<uint64, double>&Doors = Kept.Doors, &Served = Kept.Served;
		if (Moment->Layout != SeenStops)
		{
			SeenStops = Moment->Layout;
			Fields.Reset();
			if (SeenStops) for (const auto& [Id, S] : SeenStops->slabs) if (S.field.size && !S.rig && !S.line.empty())
			{
				FField& A = Fields.AddDefaulted_GetRef();
				if (!AirportArtOf(S, *SeenStops, A.Art)) { Fields.Pop(); continue; }
				const Vec3 Middle = S.At(S.Length() / 2);
				A.Slab = Id; A.Hangars = S.field.hangars; A.bPads = A.Art.stands.empty(); A.Middle = FVector2D(Middle.x, Middle.y);
			}
		}
		for (const FField& A : Fields)
		{
			if (FVector2D::DistSquared(A.Middle, FVector2D(ViewPoint)) > FMath::Square(3500.0)) continue;
			for (int32 H = 0; H < int32(A.Art.hangars.size()); H++)
			{
				/* The doors open for whoever is near them. */
				const art::Spot& Spot = A.Art.hangars[H];
				bool bNear = false;
				for (const FRvPlaneView& V : Moment->Planes) bNear |= V.Field == A.Slab && V.Z < Spot.at.z + 5 && FVector2D::DistSquared(V.P, FVector2D(Spot.at.x, Spot.at.y)) < FMath::Square(75.0);
				double& Open = Doors.FindOrAdd(uint64(A.Slab) << 8 | H);
				Towards(Open, bNear ? 1 : 0, 5);
				Out.clear();
				art::PoseHangar(Spot, Open, A.Art.company, Out);
				for (const art::Placement& Q : Out) if (Q.piece >= 0) Loose.Add(Q);
			}
			for (int32 K = 0; K < int32(A.Art.stands.size()); K++)
			{
				art::StandArt Stand;
				Stand.stand = A.Art.stands[K];
				Stand.bridge = Moment->Date.year >= 1965 && Stand.stand.size >= 1;
				Stand.company = A.Art.company;
				Stand.seed = uint64(A.Slab) * 64 + K;
				const FRvPlaneView* Here = Moment->Planes.FindByPredicate([&](const FRvPlaneView& V) { return V.Field == A.Slab && V.Place == A.Hangars + K && EPhase(V.Phase) == EPhase::Parked; });
				/* The rules say how far the stairs and trucks are. Between two steps it moves on smoothly. */
				double& Busy = Served.FindOrAdd(uint64(A.Slab) << 8 | K);
				Towards(Busy, Here ? double(Here->Served) : 0, 3);
				if (Here) if (const art::PlaneArt* Art = Arts.Find(Here->Id)) Stand.plane = Art;
				Stand.served = Busy;
				Out.clear();
				art::PoseStand(Stand, Out);
				for (const art::Placement& Q : Out) if (Q.piece >= 0) Loose.Add(Q);
			}
		}
	}

	/* Ships, and the buoys that show them the way. */
	{
		const double Part = FMath::Clamp(SimTime / World::STEP, 0.0, 1.0);
		std::vector<art::Placement> Out;
		/* Cranes turn above a cargo ship at a quay, and people get a gangway: -RvNoCranes. */
		static const bool bCranes = RvHas(TEXT("Cranes"));
		struct FMoored { int32 Side = 1; bool bCranes = false; };
		using FCranes = FRvMoving::FCranes;
		TMap<uint32, FCranes>& Working = Kept.Working;
		TMap<uint32, double>& CraneTime = Kept.CraneTime;
		TMap<uint32, FMoored> AtDock;
		Wakes.clear();
		if (bCranes && Moment->Layout) for (const auto& [Id, S] : Moment->Layout->slabs)
		{
			if (!S.dock || S.rig) continue;
			const Vec3 Mid = S.At(S.Length() / 2);
			if (EyesTo(FVector(Mid.x, Mid.y, Mid.z)) > 3500) continue;
			const FRvStationInfo* I = Moment->Infos ? Moment->Infos->Stations.FindByPredicate([&](const FRvStationInfo& T) { return T.Id == S.station; }) : nullptr;
			const FRvDock D = RvDockOf(S, RvPaint(I ? I->Company : 1));
			bool bBusy = false;
			Out.clear();
			for (const FRvShipView& V : Moment->Ships)
			{
				if (!V.bMoored || V.bBroken) continue;
				/* Seen from the quay: how far its nearest side is, and where along it. */
				const art::V3 To = art::V3{V.P.X, V.P.Y, V.Z} - D.Frame.o;
				const double Away = art::Dot(To, D.Frame.x), On = art::Dot(To, D.Frame.y);
				const art::Boat Boat = art::Boat(RvDrawn(Good::Ship, V.Model));
				const art::BoatSize Size = art::SizeOf(Boat);
				const double Gap = Away - Size.beam / 2;
				if (Gap < -2 || Gap > 6 || FMath::Abs(On) > S.Length() / 2 + 4) continue;
				const FVector2D Left(-V.Dir.Y, V.Dir.X);
				const int32 Side = Left.X * D.Frame.x.x + Left.Y * D.Frame.x.y < 0 ? 1 : -1; // The quay lies to its y, or not.
				AtDock.Add(V.Id, {Side, S.dock >= 3});
				art::V3 Door;
				if (RvOwnPiece(Good::Ship, V.Model)) continue;
				if (!art::BoardAt(Boat, Door)) { bBusy = true; continue; }
				const double DoorOn = On + Door.x * (V.Dir.X * D.Frame.y.x + V.Dir.Y * D.Frame.y.y), Across = Away - Door.y, High = V.Z + Door.z - D.Frame.o.z;
				if (FMath::Abs(DoorOn) > S.Length() / 2 - 0.8) continue;
				const art::V3 Quay = D.Frame.At({-0.7 - FMath::Min(6.0, FMath::Abs(High) * 1.3), DoorOn, 0.05}), Deck = D.Frame.At({FMath::Max(Across, 0.3), DoorOn, High});
				art::PoseGangway(Quay, Deck, Out);
				Gangways.Add({V.Id, uint32(Id), Quay, Deck});
			}
			if (S.dock >= 3)
			{
				FCranes& C = Working.FindOrAdd(Id);
				C.Share = FMath::Clamp(C.Share + (bBusy ? Delta : -Delta) / 10, 0.0, 1.0);
				if (C.Share > 0) C.Time += Delta; else C.Time = 0;
				art::PoseDockCranes(D.Art, D.Frame, C.Time, Out, C.Share);
			}
			for (const art::Placement& Q : Out) Loose.Add(Q);
		}
		for (auto It = CraneTime.CreateIterator(); It; ++It) if (!AtDock.Contains(It.Key())) It.RemoveCurrent();
		for (const FRvShipView& V : Moment->Ships)
		{
			if (EyesTo(FVector(V.P, V.Z)) > 6000) continue;
			FVector2D P = V.P, Dir = V.Dir;
			double Travelled = V.Travelled, Z = V.Z;
			if (Earlier) if (const FRvShipView* O = Earlier->Ships.FindByPredicate([&](const FRvShipView& S) { return S.Id == V.Id; }); O && FVector2D::DistSquared(O->P, V.P) < 400)
			{
				P = FMath::Lerp(O->P, V.P, Part); Dir = FMath::Lerp(O->Dir, V.Dir, Part).GetSafeNormal(); Travelled = FMath::Lerp(O->Travelled, V.Travelled, Part); Z = FMath::Lerp(O->Z, V.Z, Part);
			}
			art::BoatArt Art;
			Art.boat = art::Boat(RvDrawn(Good::Ship, V.Model));
			Art.company = RvPaints(V.Company, Livery::Ship);
			if (Cargo(V.Cargo) != NOTHING) Art.look = art::Goods(SpecOf(Cargo(V.Cargo)).look);
			Art.goods = GoodsColour(Cargo(V.Cargo));
			Art.fill = V.Fill; Art.travelled = Travelled; Art.time = Seconds; Art.running = !V.bMoored;
			if (V.bMoored && bCranes) if (const FMoored* M = AtDock.Find(V.Id)) { Art.side = M->Side; if (!M->bCranes) Art.cranes = CraneTime.FindOrAdd(V.Id) += Delta; }
			art::Frame F;
			F.o = {P.X, P.Y, Z};
			F.x = {Dir.X, Dir.Y, 0};
			F.y = {-Dir.Y, Dir.X, 0};
			/* A slow roll, so that it lies in the water and not on it. */
			F = F.Rolled(FMath::Sin(Seconds * 0.7 + V.Id) * 0.014);
			Out.clear();
			if (const int32 Own = RvOwnPiece(Good::Ship, V.Model)) Out.push_back(RvOwnAt(Own, F, Art.company));
			else art::PoseBoat(Art, F, Out);
			/* Gulls go with every second ship: AddAnimals. */
			if (const art::BoatSize Size = art::SizeOf(Art.boat); !V.bBroken && Dice(V.Id, 9) < 0.5) Wakes.push_back({F, V.bMoored ? 0.0 : double(V.Speed), Size.length, Size.high, FMath::Clamp(int32(Size.length / 14), 3, 6), V.Id});
			SmokeShip(V.Id, V.Model, F, V.Speed, V.bMoored, V.bBroken, Delta);
			if (HasNight(FVector(P.X, P.Y, Z), 2500))
			{
				art::NightPose Pose;
				art::LightBoat(Art.boat, F, Pose);
				ShowNight(Pose);
			}
			if (Art.look == art::Goods::People) PoseBoard(V.Fill, V.Id, FVector(P.X, P.Y, Z), Out);
			if (V.Id == Driven.Id) SitIn(RvIsOwn(Out) ? art::PlainSeat(art::SeatOf(Art.boat), ShipModels()[V.Model].length / 20.0) : art::SeatOf(Art.boat), art::BodyOf(Art, F), Art.company, V.Speed, V.Fill, Delta, Out);
			for (const art::Placement& Q : Out) Loose.Add(Q);
		}
		/* The gates of all locks. A lock without ships rests with closed gates. */
		NetworkPtr& SeenNet = Kept.SeenNet;
		TArray<TPair<uint32, art::LockArt>>& SeenLocks = Kept.SeenLocks;
		if (Moment->Net != SeenNet)
		{
			SeenNet = Moment->Net;
			SeenLocks.Reset();
			if (SeenNet) for (const EdgePtr& E : SeenNet->edges) if (E && E->kind == Kind::Canal) for (const Lock& L : E->locks)
			{
				art::LockArt Art;
				const Vec2 Middle = E->path.At(L.s);
				Art.middle = FrameAt({Middle.x, Middle.y, E->Z(L.s)}, E->path.Direction(L.s));
				Art.before = L.a; Art.after = L.b; Art.seed = L.id;
				SeenLocks.Emplace(L.id, Art);
			}
		}
		for (const auto& [Id, Art] : SeenLocks)
		{
			if (FVector2D::DistSquared(FVector2D(Art.middle.o.x, Art.middle.o.y), FVector2D(ViewPoint)) > FMath::Square(5000.0)) continue;
			auto Of = [Id = Id](const FRvMoment& M) { return M.Sluices.FindByPredicate([&](const FRvSluice& S) { return S.Id == Id; }); };
			double Lower = 0, Upper = 0;
			if (const FRvSluice* S = Of(*Moment))
			{
				Lower = S->Lower; Upper = S->Upper;
				if (const FRvSluice* O = Earlier ? Of(*Earlier) : nullptr) { Lower = FMath::Lerp(double(O->Lower), Lower, Part); Upper = FMath::Lerp(double(O->Upper), Upper, Part); }
			}
			Out.clear();
			art::PoseLock(Art, Lower, Upper, Out);
			for (const art::Placement& Q : Out) Loose.Add(Q);
		}
		if (Moment->Harbours) for (const auto& [Id, B] : Moment->Harbours->buoys)
		{
			if (FVector2D::DistSquared(FVector2D(B.p.x, B.p.y), FVector2D(ViewPoint)) > FMath::Square(3000.0)) continue;
			art::Frame F;
			F.o = {B.p.x, B.p.y, Surface(B.p.x, B.p.y)};
			Out.clear();
			art::PoseBuoy(F, Seconds + Id, Out);
			for (const art::Placement& Q : Out) Loose.Add(Q);
		}
	}
	/* Traffic lights: amber for a moment after each change. */
	if (Moment->Arms && Moment->Lanes) for (int32 i = 0; i < Moment->Lamps.Num() && i < int32(Moment->Arms->size()); i++)
	{
		const uint8 Lamp = Moment->Lamps[i];
		const rv::LampArm& A = (*Moment->Arms)[i];
		if (!Lamp || FVector::DistSquared(FVector(A.place.x, A.place.y, A.place.z), ViewPoint) > FMath::Square(700.0)) continue;
		const double Clock = FPlatformTime::Seconds();
		TPair<uint8, double>& Was = Kept.Lamps.FindOrAdd(uint64(A.edge) << 1 | uint64(A.forward));
		if (Was.Key != Lamp) { Was.Value = Was.Key ? Clock : Clock - 100; Was.Key = Lamp; }
		art::RoadLightArt Art;
		Art.show = art::ShowOf(Lamp == 2, Clock - Was.Value);
		Art.wide = A.wide; Art.kerb = A.kerb;
		if (RvStreetWorlds()) { Art.year = Moment->Date.year; Art.toy = RvClimeOf(Moment->Map.get()) == art::Clime::Toy; }
		Art.left_hand = !Moment->Lanes->streets->left_hand; ///< Unreal counts y to the right, the models to the left.
		art::Frame F;
		F.o = {A.place.x, A.place.y, A.place.z};
		F.x = {A.back.x, A.back.y, 0};
		F.y = {-A.back.y, A.back.x, 0};
		std::vector<art::Placement> Out;
		art::PoseRoadLight(Art, F, Out);
		for (const art::Placement& Q : Out) Loose.Add(Q);
	}
	/* The doors of depots beside a road, and who waits at the stops. */
	if (Moment->Lanes) for (const auto& [Id, Y] : Moment->Lanes->streets->yards)
	{
		float& Open = DoorsOpen.FindOrAdd(Id | 1u << 30);
		Open = FMath::Clamp(Open + (Moment->DoorsWanted.Contains(Id) ? Delta : -Delta) / 1.5f, 0.f, 1.f);
		if (FVector2D::DistSquared(FVector2D(Y.p.x, Y.p.y), FVector2D(ViewPoint)) > FMath::Square(1200.0)) continue;
		art::RoadDepotArt Art;
		Art.tram = Y.tram; Art.company = RvPaint(Y.company); Art.seed = Y.id;
		Art.varied = RvDepotLooks(); Art.year = Moment->Date.year; Art.clime = RvClimeOf(Moment->Map.get()); Art.dry = Art.clime != art::Clime::Hot || RvDryAt(Land(), Y.p.XY());
		std::vector<art::Placement> Out;
		art::PoseRoadDepotDoor(Art, GateOf(Y), FMath::SmoothStep(0.f, 1.f, Open), Out);
		for (const art::Placement& Q : Out) Loose.Add(Q);
	}
	if (Moment->Lanes && Moment->Layout && Moment->Infos && Moment->Net == Moment->Lanes->net) for (const auto& [Id, B] : Moment->Layout->berths)
	{
		if (B.line.empty() || (B.kind != StopKind::Bus && B.kind != StopKind::Truck)) continue;
		if (FVector2D::DistSquared(FVector2D(B.line[0].x, B.line[0].y), FVector2D(ViewPoint)) > FMath::Square(350.0)) continue;
		/* A stop for buses shows each person who waits there, and one for trucks a share of the goods: never one for the other. */
		const FRvCrowd* Crowd = Moment->More ? Moment->More->Crowds.Find(Stations::PlaceOf(B.station)) : nullptr;
		const int32 There = !Crowd ? 0 : B.kind == StopKind::Bus ? Crowd->At(FRvCrowd::Stop(Id)) : FMath::Min((Crowd->Goods + 7) / 8, art::STOP_WAITING);
		art::StopArt Art;
		if (!There || !RvKerbOf(*Moment->Net, *Moment->Lanes, B, Moment->Date.year, Art)) continue;
		if (RvStreetWorlds()) RvLoadOf(*Moment, B.station, Art.goods, Art.load);
		std::vector<art::Placement> Out;
		if (B.kind == StopKind::Bus)
		{
			/* Looking for free places takes time, so each stop does it once, and again when something about it changed. */
			const art::V3 A = Art.along(-15).o, M = Art.along(0).o, E = Art.along(15).o;
			const std::array<double, 15> Now{A.x, A.y, A.z, M.x, M.y, M.z, E.x, E.y, E.z, Art.pavement, Art.kerb, Art.length, Art.room, Art.forward ? 1.0 : 0.0, double(art::ShelterOf(Art.year, Art.clime, Art.dry))};
			FStopCrowd& Crowds = StopCrowds.FindOrAdd(Id);
			if (Crowds.Of != Now) { Crowds.Of = Now; Crowds.All.clear(); art::PoseWaiting(Art, art::CROWD_MOST, Crowds.All); }
			Out.assign(Crowds.All.begin(), Crowds.All.begin() + std::min(Crowds.All.size(), size_t(There)));
		}
		else art::PoseWaiting(Art, There, Out);
		if (B.kind == StopKind::Bus && WaitersWhole() >= 0)
		{
			art::LifeView View = PeopleView(120);
			View.folk = FolkAt(B.line[0].x, B.line[0].y);
			std::vector<art::Placement> Live;
			art::PoseWaiters(Out, View, WaitersWhole(), Live);
			Out.swap(Live);
		}
		for (const art::Placement& Q : Out) Loose.Add(Q);
	}
	if (Moment->Gates && Moment->Net) for (int32 i = 0; i < Moment->Gates->Num(); i++)
	{
		const FRvGate& G = (*Moment->Gates)[i];
		if (FVector::Dist(G.Place, ViewPoint) > 1300) continue;
		const Edge* E = Moment->Net->GetEdge(G.Edge);
		if (!E) continue;
		const bool bShut = Moment->Shut.IsValidIndex(i) && Moment->Shut[i];
		float& Now = Barriers.FindOrAdd(uint64(G.Edge) << 8 | G.Index, bShut ? 1.f : 0.f);
		Now = FMath::FInterpConstantTo(Now, bShut ? 1.f : 0.f, Delta, 1 / 3.f);
		art::CrossingArt Art;
		Art.road = [E, Middle = G.Middle](double S) {
			const double At = FMath::Clamp(Middle + S, 0.0, E->Length());
			const Vec2 P = E->path.At(At);
			return FrameAt({P.x, P.y, E->Z(At)}, E->path.Direction(At));
		};
		Art.angle = G.Angle;
		Art.tracks = G.Tracks;
		Art.way = art::Way(G.Way);
		if (RvStreetWorlds()) { Art.year = Moment->Date.year; Art.toy = RvClimeOf(Moment->Map.get()) == art::Clime::Toy; }
		for (const art::Placement& Q : art::BuildCrossing(Art)) Loose.Add(Q);
		Out.clear();
		art::PoseCrossing(Art, Now, Seconds, Out);
		for (const art::Placement& Q : Out) Loose.Add(Q);
	}

	/* The beam of a monorail's switch bends to the leg that a train has claimed, and where two cross, the one that it needs comes up. */
	if (Moment->Net)
	{
		const Network& Net = *Moment->Net;
		if (JointsOf != Moment->Net)
		{
			JointsOf = Moment->Net;
			Joints.Reset();
			TSet<uint32> Seen;
			for (const EdgePtr& E : Net.edges) if (E && E->kind == Kind::Track && RvWayOf(*E) != art::Way::Rails) for (const uint32 End : {E->a, E->b})
			{
				bool bWas = false;
				Seen.Add(End, &bWas);
				if (const Node* N = bWas ? nullptr : Net.GetNode(End)) RvJointsAt(Net, *N, Joints);
			}
			/* Tracks that cross without a node, once for each pair. */
			for (const EdgePtr& E : Net.edges) if (E && E->kind == Kind::Track && RvWayOf(*E) != art::Way::Rails)
			{
				TArray<FRvOver> Over;
				RvOversOn(Net, *E, Over);
				for (const FRvOver& O : Over) if (!O.bRoad && E->id < O.Other) Joints.Add(RvCrossAt(Net, *E, O));
			}
		}
		for (int32 j = 0; j < Joints.Num(); j++)
		{
			const FRvJoint& J = Joints[j];
			if (FVector::Dist(J.Place, ViewPoint) > 2500) continue;
			auto Holds = [&](const TArray<uint32>& Of, uint32 Train) { for (uint32 Id : Of) if (const uint32* By = Moment->Held.Find(Id); By && (!Train || *By == Train)) return true; return false; };
			FRvTurn& Is = Turned.FindOrAdd(J.Node ? uint64(J.Node) << 20 | uint64(J.First() & 0xFFFFF) : uint64(1) << 62 | uint64(J.Legs[0]) << 31 | uint64(J.Other[0]));
			Out.clear();
			if (J.bCross)
			{
				const bool bFirst = Holds(J.Legs, 0), bSecond = Holds(J.Other, 0);
				if (bFirst != bSecond) Is.To = bSecond;
				Is.T = FMath::FInterpConstantTo(Is.T == 1 && Is.From == 0 && Is.To == 0 ? 0.f : Is.T, float(Is.To), Delta, 1 / 1.5f);
				Is.From = 1; // From here on T is how far the second one is up.
				art::PoseCross(RvCrossOf(Net, J), Is.T, Out);
			}
			else
			{
				/* The leg of the train that also holds the track before the switch, or else any leg that is held. */
				int32 Wanted = -1;
				for (int32 l = 0; l < J.Legs.Num() && Wanted < 0; l++) if (const uint32* By = Moment->Held.Find(J.Legs[l]); By && (J.Other.IsEmpty() || Holds(J.Other, *By))) Wanted = l;
				for (int32 l = 0; l < J.Legs.Num() && Wanted < 0; l++) if (Moment->Held.Contains(J.Legs[l])) Wanted = l;
				if (Is.T >= 1 && Wanted >= 0 && Wanted != Is.To) { Is.From = Is.To; Is.To = Wanted; Is.T = 0; }
				Is.T = FMath::Min(1.f, Is.T + Delta / 2);
				Is.From = FMath::Min(Is.From, J.Legs.Num() - 1); Is.To = FMath::Min(Is.To, J.Legs.Num() - 1);
				art::PoseSwitch(RvSwitchOf(Net, J), J.Reach, Is.From, Is.To, Is.T, Out);
			}
			for (const art::Placement& Q : Out) Loose.Add(Q);
		}
	}

	AddLife();
	AddAnimals();
	UpdateBoarding(Moment->Tick * World::STEP + SimTime);

	/* Lighthouses turn their lens, and transmitters blink, in the dark. The nearest lighthouse throws two real beams. */
	if (Moment->Map)
	{
		const double Clock = Moment->Tick * World::STEP + SimTime;
		const bool bDark = Darkness(Light, Sky) > 0.35;
		const Landmark* Nearest = nullptr;
		double Least = 5000;
		std::vector<art::Placement> Parts;
		constexpr double SEEN = 9000;
		for (const Landmark* Is : MarksIn(*Moment->Map, Moment->Lands.get(), {ViewPoint.X - SEEN, ViewPoint.Y - SEEN}, {ViewPoint.X + SEEN, ViewPoint.Y + SEEN}))
		{
			const Landmark& Mark = *Is;
			const double Size = RvLandmarkSize(Mark);
			const double Far = FVector2D::Distance(FVector2D(Mark.p.x, Mark.p.y), FVector2D(ViewPoint));
			if (Far > SEEN * FMath::Min(1.0, Size) || RvOwnPiece(Good::Object, int32(Mark.kind))) continue; // A model of an add-on has its own lamps.
			const art::LandmarkArt Art = RvLandmarkOf(*Moment->Map, Mark, Land());
			Parts.clear();
			const double Bright = !bDark ? 0 : LikeOf(Mark.kind) == LandmarkKind::Lighthouse ? 1 : Mark.Light({ViewPoint.X - Mark.p.x, ViewPoint.Y - Mark.p.y}, Clock);
			art::PoseLandmark(Art, Mark.Beam(Clock), Bright, Parts);
			RvResize(Parts, Art.frame.o, Size);
			for (const art::Placement& Q : Parts) Loose.Add(Q);
			if (bDark && LikeOf(Mark.kind) == LandmarkKind::Lighthouse && Size > 0.4 && Far < Least) { Least = Far; Nearest = &Mark; }
		}
		for (int32 i = 0; i < 2; i++)
		{
			if (!Nearest) { if (BeamLights.IsValidIndex(i)) BeamLights[i]->SetVisibility(false); continue; }
			if (!BeamLights.IsValidIndex(i))
			{
				USpotLightComponent* Made = NewObject<USpotLightComponent>(this);
				Made->SetMobility(EComponentMobility::Movable);
				Made->SetupAttachment(RootComponent);
				Made->SetIntensityUnits(ELightUnits::Candelas);
				Made->SetIntensity(40000000);
				Made->SetLightColor(FLinearColor(1, 0.93f, 0.78f));
				Made->SetAttenuationRadius(160000);
				Made->SetInnerConeAngle(3);
				Made->SetOuterConeAngle(7);
				Made->SetCastShadows(false);
				Made->SetVolumetricScatteringIntensity(6);
				Made->RegisterComponent();
				BeamLights.Add(Made);
			}
			const art::LandmarkArt Art = RvLandmarkOf(*Moment->Map, *Nearest, Land());
			const std::vector<art::V3> From = art::LightsOf(Art);
			if (From.empty()) continue;
			const double Way = Nearest->Beam(Clock) + i * UE_DOUBLE_PI;
			const FVector Foot(Art.frame.o.x, Art.frame.o.y, Art.frame.o.z);
			BeamLights[i]->SetWorldLocationAndRotation((Foot + (FVector(From[0].x, From[0].y, From[0].z) - Foot) * RvLandmarkSize(*Nearest)) * 100, FRotator(-5, FMath::RadiansToDegrees(Way), 0));
			BeamLights[i]->SetVisibility(true);
		}
	}

	/* Bridges that open for ships: the part that moves, its barriers and lamps. */
	for (const FRvLeafView& V : Moment->Leaves)
	{
		float& Shut = LeafShut.FindOrAdd(V.Id);
		Shut = FMath::FInterpConstantTo(Shut, V.bShut ? 1.f : 0.f, Delta, 0.5f);
		if (FVector::Dist(V.Place, ViewPoint) > 3000) continue;
		const Edge* E = Moment->Net->GetEdge(V.Edge);
		if (!E) continue;
		for (const Leaf& L : E->leaves)
		{
			if (L.id != V.Id) continue;
			const art::LeafArt Art = RvLeafOf(*E, L, Moment->Lanes && Moment->Lanes->net == Moment->Net ? Moment->Lanes.get() : nullptr);
			std::vector<art::Placement> Parts;
			/* For pictures: -RvLeafUp=0.5 holds every one half open. */
			static const float Forced = [] { float F = -1; FParse::Value(FCommandLine::Get(), TEXT("RvLeafUp="), F); return F; }();
			art::PoseLeaf(Art, Forced >= 0 ? Forced : V.Up, Forced >= 0 ? 1.f : Shut, Seconds, Parts);
			for (const art::Placement& Q : Parts) Loose.Add(Q);
		}
	}

	/* Wrecks burn, and the smoke gets less. */
	for (const Wreck& W : Moment->Wrecks)
	{
		const FVector At(W.p.x, W.p.y, W.p.z);
		if (FVector::Dist(At, ViewPoint) > 4000) continue;
		const double Age = double(int64(Moment->Tick) - W.tick) * World::STEP + SimTime, Strong = FMath::Clamp(1.15 - Age / 60, 0.15, 1.0);
		auto Now = [&](double Every, int32 Shift) { return FMath::FloorToDouble((Seconds + Shift * 0.037) / Every) != FMath::FloorToDouble((Seconds - Delta + Shift * 0.037) / Every); };
		auto Random = [] { return FVector(FMath::FRandRange(-1., 1.), FMath::FRandRange(-1., 1.), 0); };
		if (Age < 0.5) for (int32 i = 0; i < 3; i++) Puff(At + Random() * 2 + FVector(0, 0, 1.5), Random() * 6 + FVector(0, 0, FMath::FRandRange(1., 5.)), 0.8f, i ? 2.0f : 1.1f, i ? 3.2f : 0.9f, i ? FLinearColor(0.34f, 0.31f, 0.28f, 0.3f) : FLinearColor(1, 0.34f, 0.05f, 0.5f));
		for (int32 i = 0; i < 3; i++)
		{
			const FVector Fire = At + FVector(Dice(W.id, i) - 0.5, Dice(W.id + 9, i) - 0.5, 0) * 9 + FVector(0, 0, 1);
			if (Now(0.32, i * 3)) Puff(Fire + Random() * 0.7, Random() * 0.4 + FVector(1.1, 0.4, 3.0), 0.8f, 1.15f, 10, FLinearColor(0.035f, 0.033f, 0.033f, float(0.34 * Strong)));
			if (Age < 42 && Now(0.09, i * 5)) Puff(Fire + Random() * 0.8, FVector(0.2, 0.1, 2.4), 0.75f, -0.55f, 0.8f, FLinearColor(1, 0.30f + 0.2f * FMath::FRand(), 0.03f, float(0.75 * Strong)));
		}
	}

	/* Signals: the arm takes .6 s. */
	FindSignalBridges();
	for (const FSignalBridge& B : SignalBridges)
	{
		if (!B.bFits || FVector::Dist(FVector(B.Is.a.x, B.Is.a.y, B.Is.a.z), ViewPoint) > 1500) continue;
		for (const art::Placement& Q : B.Parts) Loose.Add(Q);
	}
	if (Moment->Net) for (const auto& [Id, S] : Moment->Rails->signals)
	{
		const Edge* E = Moment->Net->GetEdge(S.edge);
		if (!E) continue;
		const Vec2 P = E->path.At(S.s);
		const double Z = E->Z(S.s);
		if (FVector::Dist(FVector(P.x, P.y, Z), ViewPoint) > 1500) continue;
		const auto G = Moment->Green ? Moment->Green->find(Id) : std::map<uint32_t, bool>::const_iterator();
		const float Goal = Moment->Green && G != Moment->Green->end() && G->second ? 1.f : 0.f;
		float& Now = Clear.FindOrAdd(Id, Goal);
		Now = FMath::FInterpConstantTo(Now, Goal, Delta, 1 / 0.6f);
		const Vec2 Way = E->path.Direction(S.s) * (S.forward ? 1.0 : -1.0);
		const Vec2 Post = P + Way.Left() * -art::SIGNAL_BESIDE;
		art::SignalArt Art;
		using Kind = art::SignalArt::Kind;
		Art.kind = S.kind == SignalKind::Path ? (S.one_way ? Kind::OneWay : Kind::Path) : S.kind == SignalKind::Block ? Kind::Block : S.kind == SignalKind::Entrance ? Kind::Entrance : S.kind == SignalKind::Exit ? Kind::Exit : Kind::Combined;
		Art.look = S.look == SignalLook::Lamps || (S.look == SignalLook::ByYear && Moment->Date.year >= 1965) ? art::SignalArt::Look::Lights : art::SignalArt::Look::Arms;
		Art.clear = Now;
		Out.clear();
		if (const int32* B = BridgeOf.Find(Id); B && SignalBridges[*B].bFits)
		{
			Art.hanging = true;
			art::PoseSignal(Art, art::OnBridge(SignalBridges[*B].Is, {Id, {P.x, P.y, Z}, {Way.x, Way.y, 0}}, 0.55), Out);
		}
		else art::PoseSignal(Art, FrameAt({Post.x, Post.y, Z}, Way * -1.0), Out);
		for (const art::Placement& Q : Out) Loose.Add(Q);
	}

	/* Doors open for a train that comes or goes, in 2 s. */
	for (const auto& [Id, D] : Moment->Rails->depots)
	{
		const FVector P(D.p.x, D.p.y, D.p.z);
		if (FVector::Dist(P, ViewPoint) > 2500) continue;
		bool bOpen = false;
		for (const FRvTrainView& T : Moment->Fleet)
		{
			if (T.State == TrainState::InDepot || T.State == TrainState::Crashed || FVector::Dist2D(T.Head, P) > 900) continue;
			for (const FRvCarView& C : T.Cars) if (C.bShown && FVector::Dist2D(C.Front, P) < 38) { bOpen = true; break; }
		}
		float& Now = Open.FindOrAdd(Id);
		Now = FMath::FInterpConstantTo(Now, bOpen ? 1.f : 0.f, Delta, 0.5f);
		art::DepotArt Art;
		Art.company = RvPaint(D.company);
		Art.seed = Id;
		Art.varied = RvDepotLooks(); Art.year = Moment->Date.year; Art.clime = RvClimeOf(Moment->Map.get()); Art.dry = Art.clime != art::Clime::Hot || RvDryAt(Land(), D.p.XY());
		Out.clear();
		art::PoseDoors(Art, FrameAt(D.p, D.in * -1.0), 0, Now, Out);
		for (const art::Placement& Q : Out) Loose.Add(Q);
	}
}

void ARvWorld::Puff(const FVector& Place, const FVector& Speed, float Size, float Grow, float Life, const FLinearColor& Colour)
{
	if (Puffs.Num() < 2000) Puffs.Add({Place, Speed, 0, Life * FMath::FRandRange(0.8f, 1.2f), Size, Grow, Colour});
}

void ARvWorld::UpdateSmoke(float Delta)
{
	if (!PuffMesh) return;
	if (!PuffPart)
	{
		PuffPart = AddInstances(PuffMesh, {});
		PuffPart->SetNumCustomDataFloats(4);
		PuffPart->SetCastShadow(false);
	}
	TArray<FRvSoft> All;
	AddTrails(All);
	for (int32 i = Puffs.Num() - 1; i >= 0; i--)
	{
		FRvPuff& P = Puffs[i];
		P.Age += Delta;
		if (P.Age >= P.Life) { Puffs.RemoveAtSwap(i, EAllowShrinking::No); continue; }
		P.Speed.Z *= FMath::Exp(-0.25f * Delta);
		P.Place += P.Speed * Delta;
		P.Size = FMath::Max(0.05f, P.Size + P.Grow * Delta);
	}
	for (const FRvPuff& P : Puffs)
	{
		const float Part = P.Age / P.Life, Fade = FMath::Min(1.f, P.Age / 0.12f) * FMath::Square(1 - Part);
		All.Add({FTransform(FRotator(0, P.Life * 900, 0), P.Place * 100, FVector(P.Size)), FLinearColor(P.Colour.R, P.Colour.G, P.Colour.B, P.Colour.A * Fade), FVector::DistSquared(P.Place, ViewPoint)});
	}
	/* Those far away first, because they are drawn over each other. */
	All.Sort([](const FRvSoft& A, const FRvSoft& B) { return A.Far > B.Far; });
	TArray<FTransform> Where;
	TArray<float> Data;
	Where.Reserve(All.Num()); Data.Reserve(All.Num() * 4);
	for (const FRvSoft& S : All) { Where.Add(S.Where); Data.Append({S.Colour.R, S.Colour.G, S.Colour.B, S.Colour.A}); }
	RvCheckPlaces(PuffPart, Where);
	if (Where.Num() == PuffPart->GetInstanceCount()) { if (Where.Num()) PuffPart->BatchUpdateInstancesTransforms(0, Where, true, false, true); }
	else { PuffPart->ClearInstances(); if (Where.Num()) PuffPart->AddInstances(Where, false, true, false); }
	if (Where.Num()) PuffPart->SetCustomData(0, Where.Num() - 1, Data, true);
}

bool FRvWish::Same(const FRvWish& O) const
{
	if (bStation != O.bStation || bRoad != O.bRoad || bHarbour != O.bHarbour) return false;
	if (bHarbour) return Harbour == O.Harbour;
	if (bRoad) return Road == O.Road;
	if (!bStation) return Rail == O.Rail;
	if (bAt != O.bAt || (bAt && (Mouse != O.Mouse || Way != O.Way || Long != O.Long))) return false;
	const StationDraft &A = Station, &B = O.Station;
	return A.kind == B.kind && A.ax == B.ax && A.ay == B.ay && A.bx == B.bx && A.by == B.by && A.has_dir == B.has_dir && A.dx == B.dx && A.dy == B.dy && A.along == B.along && A.bays == B.bays && A.tracks == B.tracks && A.other_side == B.other_side && A.both_sides == B.both_sides && A.join == B.join && A.style == B.style;
}

static TSharedPtr<FRvAnswer> Think(const FRvShared& Shared, const FRvMoment& Now, const FRvWish& Wish)
{
	auto A = MakeShared<FRvAnswer>();
	A->Wish = Wish;
	if (!Now.Map || !Now.Towns) { A->Problem = TEXT("Only on a map."); return A; }
	const Place Here{&Shared.World->land, *Now.Net, *Now.Houses, *Now.Towns, Now.Map.get(), Now.Homes.get(), Now.Layout.get(), Now.Rails.get(), Now.Lanes ? Now.Lanes->streets.get() : nullptr, nullptr, Now.Chart.get()};
	std::vector<std::vector<Vec3>> Lines;
	double Half = 2;
	if (Wish.bHarbour)
	{
		if (!Now.Harbours || !Now.Chart) { A->Problem = TEXT("There is no water for ships here."); return A; }
		const HarbourPlan P = PlanHarbours(Here, Now.Harbours, RvMe(), Wish.Harbour, Now.Around.get());
		A->bOk = P.ok; A->Problem = UTF8_TO_TCHAR(P.problem.c_str()); A->Cost = P.cost; A->Where = FVector(P.where.x, P.where.y, P.where.z);
		A->About = Wish.Harbour.tool == HarbourTool::Buoy ? FString(TEXT("a point on the water for orders")) : FString::Printf(TEXT("water of %.1f m at its gate"), P.depth / 10.0);
		for (const Corridor& C : P.pads) { Lines.push_back(C.line); Half = FMath::Max(2.0, C.half_width - 0.5); }
	}
	else if (Wish.bRoad)
	{
		if (!Now.Lanes) { A->Problem = TEXT("There are no roads here."); return A; }
		const RoadPlan P = PlanStreets(Here, Now.Lanes, Now.Layout, RvMe(), Wish.Road, Now.Around.get());
		A->bOk = P.ok; A->Problem = UTF8_TO_TCHAR(P.problem.c_str()); A->Cost = P.cost; A->Where = FVector(P.where.x, P.where.y, P.where.z);
		A->About = TEXT("its gate opens on this road");
		for (const Corridor& C : P.pads) { Lines.push_back(C.line); Half = FMath::Max(2.0, C.half_width - 0.5); }
	}
	else if (Wish.bStation)
	{
		const Vec2 H = Now.Map->Half();
		const Area All{-H.x, -H.y, H.x, H.y};
		A->Draft = Wish.Station;
		if (Wish.bAt) A->Draft = StationAt(Here, Now.Layout, RvMe(), {Wish.Mouse.X, Wish.Mouse.Y}, Wish.Long, {Wish.Way.X, Wish.Way.Y}, Wish.Station, Now.Around.get());
		StationPlan P = PlanStation(Here, Now.Layout, RvMe(), A->Draft, All, Now.Around.get());
		if (!P.ok && A->Draft.kind == StopKind::Rail)
		{
			/* It does not fit here: the nearest place along the track where it does. */
			StationSpot Spot = NearestStation(Here, Now.Layout, RvMe(), A->Draft, All, Now.Around.get());
			if (Spot.found) { A->First = UTF8_TO_TCHAR(P.problem.c_str()); A->bMoved = true; A->Moved = FMath::Abs(Spot.moved); A->Draft = Spot.draft; P = std::move(Spot.plan); }
		}
		A->bAlong = P.along; A->Long = P.length;
		A->bOk = P.ok; A->Problem = UTF8_TO_TCHAR(P.problem.c_str()); A->Cost = P.cost; A->Where = FVector(P.where.x, P.where.y, P.where.z);
		A->About = FString::Printf(TEXT("%.0f m, room for %d wagons%s"), P.length, P.wagons, P.fresh_station ? TEXT(", a new station") : TEXT(", joins a station"));
		if (Wish.Station.kind == StopKind::Dock) A->About = FString::Printf(TEXT("water of %.1f m at the quay%s"), P.depth / 10.0, P.fresh_station ? TEXT(", a new station") : TEXT(", joins the station near it"));
		else if (Wish.Station.kind != StopKind::Rail) A->About = P.fresh_station ? TEXT("a new station") : TEXT("joins the station near it");
		for (const Corridor& C : P.pads) { Lines.push_back(C.line); Half = FMath::Max(2.0, C.half_width - 0.5); }
		if (P.after) for (uint32 Id : P.fresh) if (const Edge* E = P.after->GetEdge(Id))
		{
			std::vector<Vec3> L;
			for (size_t i = 0; i < E->line.size(); i++) L.push_back({E->line[i].x, E->line[i].y, E->z[i]});
			Lines.push_back(L);
		}
	}
	else
	{
		const RailPlan P = PlanRails(Here, Now.Tracks, Now.Layout, RvMe(), Wish.Rail, Now.Longest, Now.Around.get());
		A->bOk = P.ok; A->bTight = P.tight; A->Problem = UTF8_TO_TCHAR(P.problem.c_str()); A->Cost = P.cost; A->Where = FVector(P.where.x, P.where.y, P.where.z);
		for (const Corridor& C : P.pads) { Lines.push_back(C.line); Half = C.half_width; }
		if (P.room < 1e8) A->About = FString::Printf(TEXT("%.0f m to the next switch%s"), P.room, P.tight ? TEXT(": too short for your longest train") : TEXT(""));
		if (P.rails) for (uint32 Id : P.fresh) if (const auto S = P.rails->signals.find(Id); S != P.rails->signals.end())
			if (const Edge* E = Now.Net->GetEdge(S->second.edge))
			{
				const Vec2 At = E->path.At(S->second.s) + E->path.Direction(S->second.s).Left() * (S->second.forward ? -art::SIGNAL_BESIDE : art::SIGNAL_BESIDE);
				A->Marks.Add(FVector(At.x, At.y, E->Z(S->second.s)));
			}
	}
	A->bShort = A->bOk && Now.Purse.Lacks(A->Cost) > 0;
	if (Lines.empty() && Wish.bStation)
	{
		/* It can't be there: show the place anyway. */
		std::vector<Vec3> L;
		const Vec2 P{A->Draft.ax / 1000.0, A->Draft.ay / 1000.0}, Q{A->Draft.bx / 1000.0, A->Draft.by / 1000.0};
		for (int32 i = 0; i <= 40; i++) { const Vec2 At = P + (Q - P) * (i / 40.0); L.push_back({At.x, At.y, FMath::Max(0.0, Shared.World->land.Height(At.x, At.y))}); }
		Lines.push_back(L);
	}
	A->Look = MakeSite(Lines, Half, A->bOk, A->bShort);
	return A;
}

void ARvWorld::WantSite(const FRvWish* Wish)
{
	TSharedPtr<FRvAnswer> Done;
	while (Answers->Dequeue(Done)) { bAnswering = false; Answered = Done; }
	if (!Wish) { Wished.Reset(); Answered.Reset(); return; }
	Wished = *Wish;
	if (bAnswering || (Answered && Answered->Wish.Same(*Wish) && AnsweredChanges == Changes && Answered->bShort == (Answered->bOk && Moment->Purse.Lacks(Answered->Cost) > 0))) return;
	bAnswering = true;
	AnsweredChanges = Changes;
	UE::Tasks::Launch(TEXT("RvSite"), [Shared = Shared, Answers = Answers, Now = Moment, Wish = *Wish] {
		const FRvReading May(*Shared);
			if (May) Answers->Enqueue(Think(*Shared, *Now, Wish));
	}, UE::Tasks::ETaskPriority::High);
}


/** What lives near the camera. Found again when the camera has moved, or when something was built. */
struct FRvLifeFound { NetworkPtr Roads; std::vector<art::Pavement> Walks, Rides; std::vector<FVector2D> WalkAt, RideAt; std::vector<art::Gathering> Squares; std::vector<art::Frame> Seats; };
struct FRvLife
{
	UE::Tasks::TTask<TSharedPtr<FRvLifeFound>> Finding;
	NetworkPtr Held;                       ///< The network of the edges that the pavements point to.
	NetworkPtr Net;                        ///< For which the pavements were asked last.
	LayoutPtr Layout;                      ///< The same: a new square before a station has people too.
	FVector2D At = FVector2D(1e9, 1e9);
	std::vector<art::Pavement> Walks, Rides;
	std::vector<FVector2D> WalkAt, RideAt;
	std::vector<art::Gathering> Squares;
	std::vector<art::Frame> Seats;         ///< Benches of squares and parks on which somebody sits.
	double Far = 140;                      ///< Metres to which people are seen: less when there are too many.
};
static int32 GLifePeople = -1;

void ARvWorld::PoseBoard(double Fill, uint64 Id, const FVector& At, std::vector<art::Placement>& Parts)
{
	/* -RvNoAboard: nobody on board, and empty seats. */
	static const bool bOn = RvHas(TEXT("Aboard"));
	if (bOn && !bNoPeople && Fill > 0 && EyesTo(At) < 500) art::PoseAboard(Parts, Fill, Id, PeopleView(120));
}

art::LifeView ARvWorld::PeopleView(double Far)
{
	art::LifeView View;
	View.eye = {ViewPoint.X, ViewPoint.Y, ViewPoint.Z}; View.far = Far;
	View.seconds = Moment->Tick * World::STEP + SimTime;
	View.rain = Sky.rain;
	View.year = Moment->Date.year;
	/* -RvNoWardrobe: clothes don't follow the decade and the season. -RvNoLimbs: people near the camera have no elbows, and no feet and head that turn, as at Low and Medium. */
	static const bool bWardrobe = RvHas(TEXT("Wardrobe")), bLimbs = RvHas(TEXT("Limbs"));
	View.wardrobe = bWardrobe;
	/* -RvNoSoft: everybody of stiff pieces, as until version 48. */
	static const bool bSoft = RvHas(TEXT("Soft"));
	View.soft = bSoft && !bStiffPeople;
	if (PeopleFrame != GFrameCounter) { PeoplePassed = PeopleFrame ? FMath::Clamp(View.seconds - PeopleSeconds, 0.0, 0.25) : 0; PeopleSeconds = View.seconds; PeopleFrame = GFrameCounter; }
	View.passed = PeoplePassed;
	View.fine = bLimbs && !Showing.bCalm && Showing.Detail >= 0.8 ? 45 : 0;
	if (Moment->Map)
	{
		const Climate Land = Moment->Map->Choices().climate;
		View.land = art::LifeLand(FMath::Min(int32(Land), 3));
		/* By the calendar and not by the thermometer, or people would change their coats every night. */
		const double Winter = SeasonOf(Moment->Date.day_of_year, Land).winter;
		View.cold = (Land == Climate::Mild || Land == Climate::North) && Winter > (Land == Climate::North ? 0 : 0.35);
		View.warm = Land == Climate::Mild ? Winter < -0.35 : Land == Climate::North ? Winter < -0.7 : View.land == art::LifeLand::South;
	}
	View.hour = [Shift = SkyShift, Choices = SkyIs](double At) { return HourAt(FMath::Max(0.0, At + Shift), Choices); };
	return View;
}

art::Folk ARvWorld::FolkAt(double X, double Y)
{
	if (FolkOf != Moment->Homes || FolkSeen.Num() > 4000) { FolkOf = Moment->Homes; FolkSeen.Reset(); }
	const FIntPoint Square(FMath::FloorToInt(X / 64), FMath::FloorToInt(Y / 64));
	if (const art::Folk* Have = FolkSeen.Find(Square)) return *Have;
	return FolkSeen.Add(Square, RvFolkAt(*Moment, {(Square.X + 0.5) * 64, (Square.Y + 0.5) * 64}));
}

void ARvWorld::AddLife()
{
	if (GLifePeople < 0)
	{
		GLifePeople = 100;
		FParse::Value(FCommandLine::Get(), TEXT("RvPeople="), GLifePeople);
	}
	if (!Moment || !Moment->Net || !Moment->Map || GLifePeople <= 0 || bNoPeople) return;
	const Terrain& Ground = Land();
	/* -RvCrowd=400: so many people on a meadow, to measure what they cost. RvCosts.cpp places the camera there. */
	static const int32 Crowd = [] { int32 N = 0; FParse::Value(FCommandLine::Get(), TEXT("RvCrowd="), N); return FMath::Clamp(N, 0, 4000); }();
	if (Crowd > 0)
	{
		static const Vec2 Spot = Meadow();
		std::vector<art::Placement> Many;
		art::PoseCrowd({Spot.x, Spot.y, 0}, Crowd, [&](double X, double Y) { return Ground.Height(X, Y); }, PeopleView(200), Many);
		for (const art::Placement& P : Many) Loose.Add(P);
	}
	const double High = ViewPoint.Z - Ground.Height(ViewPoint.X, ViewPoint.Y);
	if (High > 420) return;
	const FVector2D Eye(ViewPoint.X, ViewPoint.Y);
	const bool bNight = Darkness(Light, Sky) > 0.6;

	if (!LifeShown) LifeShown = MakeShared<FRvLife>();
	FRvLife& GLife = *LifeShown;
	/* The search runs beside the frames, and its answer is taken when it is ready. */
	if (GLife.Finding.IsValid() && GLife.Finding.IsCompleted())
	{
		const TSharedPtr<FRvLifeFound> Found = GLife.Finding.GetResult();
		GLife.Finding = {};
		if (Found) { GLife.Walks = MoveTemp(Found->Walks); GLife.Rides = MoveTemp(Found->Rides); GLife.WalkAt = MoveTemp(Found->WalkAt); GLife.RideAt = MoveTemp(Found->RideAt); GLife.Squares = MoveTemp(Found->Squares); GLife.Seats = MoveTemp(Found->Seats); GLife.Held = Found->Roads; }
	}
	if (!GLife.Finding.IsValid() && High < 150 && (GLife.Net != Moment->Net || GLife.Layout != Moment->Layout || FVector2D::Distance(GLife.At, Eye) > 30))
	{
		GLife.Net = Moment->Net; GLife.Layout = Moment->Layout; GLife.At = Eye;
		GLife.Finding = UE::Tasks::Launch(TEXT("RvLife"), [Roads = Moment->Net, Now = Moment, Homes = Moment->Homes, Towns = Moment->Towns, Map = Moment->Map, Year = Moment->Date.year, Layout = Moment->Layout, Shared = Shared, Eye] {
		TSharedPtr<FRvLifeFound> Out = MakeShared<FRvLifeFound>();
		Out->Roads = Roads;
		/* Doors that open on the pavement, for people who go into a shop or come out of a house: -RvNoFrontDoors. Those behind a garden stay shut. */
		static const bool bDoors = RvHas(TEXT("FrontDoors"));
		std::vector<Vec2> Doors;
		/* As far as the people walk: a street that gets other doors gives its people other places, and they must not be seen to jump. */
		if (const FRvReading May(*Shared); May && bDoors && Homes) for (const BuildingPtr& H : Homes->Near({Eye.X - 200, Eye.Y - 200}, {Eye.X + 200, Eye.Y + 200}))
		{
			if (H->empty || H->great != GreatStep::None || H->kind == BuildingKind::Square || H->kind == BuildingKind::Park) continue;
			const Vec2 Ahead = H->Front();
			art::TownArt Art = RvTownArt(Shared->World->land, *Roads, *H, Towns.get());
			Art.varied = Art.halls = true; Art.clime = RvClimeOf(Map.get()); Art.dry = Art.clime != art::Clime::Hot || RvDryAt(Shared->World->land, H->p.XY());
			for (const art::Placement& P : art::BuildTown(Art).still) if (art::IsFrontDoor(P.piece) && P.frame.x.x * Ahead.x + P.frame.x.y * Ahead.y > 0.9 && P.frame.o.z < H->p.z + 1.2) Doors.push_back({P.frame.o.x, P.frame.o.y});
		}
		TSet<uint32> WithStop;
		if (Layout) for (const auto& [Id, B] : Layout->berths) WithStop.Add(B.edge);
		constexpr double REACH = 190, ENDS = 12;
		for (const uint32 Id : Roads->Near(Eye.X - REACH, Eye.Y - REACH, Eye.X + REACH, Eye.Y + REACH))
		{
			const Edge* E = Roads->GetEdge(Id);
			if (!E || E->kind != Kind::Road || E->Length() < 2 * ENDS + 15 || !E->leaves.empty() || WithStop.Contains(Id)) continue;
			const RoadSpec& Spec = SpecOf(E->road);
			const bool bPath = E->road == RoadKind::Footpath, bCycle = E->road == RoadKind::Cyclepath;
			if (!bPath && !bCycle && (!Spec.Paved() || (Spec.side < 1.3 && E->road != RoadKind::Lane))) continue;
			if (!Roads->MeetsOf(Id).empty()) continue;
			const double Long = E->Length() - 2 * ENDS;
			const Vec2 Mid = E->path.At(E->Length() / 2);
			if (FVector2D::Distance(FVector2D(Mid.x, Mid.y), Eye) > REACH + Long / 2) continue;
			/* More people where more houses stand, most near offices. */
			int32 Houses = 0;
			if (Homes) Houses = int32(Homes->Near({Mid.x - 45, Mid.y - 45}, {Mid.x + 45, Mid.y + 45}).size());
			const double Each = Houses && RvFolkAt(*Now, Mid) == art::Folk::Office ? 12 : Houses >= 14 ? 9 : Houses >= 6 ? 6 : Houses >= 1 ? 3 : 0.7;
			for (const double Side : {-1.0, 1.0})
			{
				if ((bPath || bCycle) && Side > 0) continue;
				art::Pavement P;
				P.length = Long;
				P.seed = uint64(Id) * 2 + (Side > 0 ? 1 : 0);
				const double Off = bPath || bCycle ? 0 : Spec.half, Up = bPath || bCycle ? 0.02 : Spec.kerb;
				P.along = [E, Side, Off, Up, ENDS](double S) {
					/* y of the frame is against the edge on its left side, so there the distance counts back. Or people walk backwards. */
					const double Where = FMath::Clamp(Side > 0 ? E->Length() - ENDS - S : ENDS + S, 0.0, E->Length());
					const Vec2 D = E->path.Direction(Where), Away = D.Left() * Side, Q = E->path.At(Where) + Away * Off;
					art::Frame F;
					F.o = {Q.x, Q.y, E->Z(Where) + Up};
					F.x = {Away.x, Away.y, 0};
					F.y = {-Away.y, Away.x, 0};
					return F;
				};
				if (bCycle) { P.from = -1; P.to = 1; P.people = FMath::CeilToInt(Long / 100 * 2.5); Out->Rides.push_back(P); Out->RideAt.push_back(FVector2D(Mid.x, Mid.y)); continue; }
				if (bPath) { P.from = -0.8; P.to = 0.8; }
				else { P.from = FMath::Min(0.9, Spec.side * 0.4); P.to = FMath::Max(P.from + 0.4, Spec.side - 0.4); }
				P.people = FMath::CeilToInt(Long / 100 * Each);
				if (!bPath) for (const Vec2& D : Doors)
				{
					const rv::Hit On = NearestOf(*E, D);
					const Vec2 Foot = E->path.At(On.s);
					const double Away = (D - Foot).Dot(E->path.Direction(On.s).Left()) * Side - Off;
					if (On.s < ENDS + 1 || On.s > E->Length() - ENDS - 1 || Away < Spec.side - 0.3 || Away > Spec.side + 2.2) continue;
					P.doors.push_back({Side > 0 ? E->Length() - ENDS - On.s : On.s - ENDS, Away + 0.3});
				}
				if (P.doors.size() > 1) P.people *= 2; // Most of them are inside more than half of the time: see TravelAt. Or a street with doors has half the people of one without.
				Out->Walks.push_back(P); Out->WalkAt.push_back(FVector2D(Mid.x, Mid.y));
			}
		}
		/* The squares before stations, between their lamps and beds. */
		static const bool bCourts = RvHas(TEXT("Courts")) && RvHas(TEXT("Squares"));
		if (Layout && bCourts) for (const auto& [Id, S] : Layout->slabs) if (S.hall >= 0 && S.square > 0)
		{
			const SquareSize& Size = SQUARES[FMath::Min<int32>(S.square, int32(UE_ARRAY_COUNT(SQUARES)) - 1)];
			const Vec3 P = S.HallAt();
			const Vec2 M = P.XY() + S.HallFront() * (SQUARE_IN + (Size.out - SQUARE_IN) * 0.55);
			if (FMath::Abs(M.x - Eye.X) > REACH || FMath::Abs(M.y - Eye.Y) > REACH) continue;
			art::Gathering Sq;
			Sq.middle = {M.x, M.y, P.z}; Sq.radius = FMath::Min((Size.out - SQUARE_IN) / 2 - 1, 5.0); Sq.people = 2 + 3 * S.square; Sq.seed = Id;
			Sq.ground = [Shared](double x, double y) { return Shared->World->land.Height(x, y) + 0.11; }; // As CourtArt::Up.
			if (S.square > 1) Sq.free = [M](double x, double y) { return FMath::Square(x - M.x) + FMath::Square(y - M.y) > 7; }; // A statue or a fountain.
			Out->Squares.push_back(Sq);
		}
		/* Squares and parks of the towns. */
		if (Homes) for (const BuildingPtr& H : Homes->Near({Eye.X - REACH, Eye.Y - REACH}, {Eye.X + REACH, Eye.Y + REACH}))
		{
			const bool bGreat = H->great != GreatStep::None;
			if (H->kind != BuildingKind::Square && H->kind != BuildingKind::Park && !(bGreat && (H->kind == BuildingKind::Museum || H->kind == BuildingKind::GlassTower))) continue;
			if (bGreat && H->great != GreatStep::Finished) continue;
			art::Gathering Sq;
			Sq.middle = {H->p.x, H->p.y, H->p.z};
			Sq.radius = FMath::Clamp(FMath::Min(H->width, H->depth) / 2 - 1.5, 3.0, 14.0);
			Sq.people = H->kind == BuildingKind::Square ? 9 : 6;
			Sq.seed = H->id;
			/* The middle has a fountain, a statue or a bandstand, and nobody has his place among the pigeons. */
			static const bool bPigeons = RvHas(TEXT("Pigeons"));
			art::V3 Flock;
			double Birds = 0;
			if (const FRvReading May(*Shared); May && !bGreat)
			{
				if (bPigeons && H->kind == BuildingKind::Square) Birds = RvFlockOn(Shared->World->land, *Roads, *H, Flock);
				Sq.ground = [Shared](double x, double y) { return Shared->World->land.Height(x, y) + 0.03; }; // As the paving.
			}
			Sq.free = [M = Sq.middle, Flock, Wide = Birds > 0 ? Birds + 1 : 0](double x, double y) { return FMath::Square(x - M.x) + FMath::Square(y - M.y) > 14 && FMath::Square(x - Flock.x) + FMath::Square(y - Flock.y) > FMath::Square(Wide); };
			if (bGreat && H->kind != BuildingKind::Park)
			{
				/* A botanical garden: on the path around the sundial. A museum or a tower: on the paving before the door. As in Art/src/great.cpp. */
				const bool bGarden = H->kind == BuildingKind::Square, bMuseum = H->kind == BuildingKind::Museum;
				const double K = bGarden ? FMath::Min(H->depth / 80.0, H->width / 110.0) : bMuseum ? FMath::Min(H->depth / 60.0, H->width / 90.0) : FMath::Clamp(FMath::Min(H->depth, H->width) / 50.0, 0.8, 1.1);
				const Vec2 M = H->p.XY() + H->Front() * ((bGarden ? 4.5 : bMuseum ? 22.5 : 20) * K);
				Sq.middle = {M.x, M.y, H->p.z}; Sq.radius = (bGarden ? 8 : bMuseum ? 4 : 3) * K; Sq.people = bGarden ? 9 : bMuseum ? 8 : 5;
				if (bGarden) Sq.free = [M, Ahead = H->Front(), K](double x, double y) { const Vec2 Q = Vec2{x, y} - M; return Q.Length() > 3 * K && FMath::Abs(Q.Dot(Ahead)) < 4 * K; };
				else Sq.free = nullptr;
			}
			else if (bGreat)
			{
				/* Around the fountain, between the gate, the lake and the coffee tables. */
				const Vec2 M = H->p.XY() + H->Front() * (8 * H->depth / 70);
				Sq.middle = {M.x, M.y, H->p.z}; Sq.radius = 8; Sq.people = 9;
				Sq.free = [M, Ahead = H->Front(), Lake = 6 * H->width / 90](double x, double y) { const Vec2 Q = Vec2{x, y} - M; const double X = Q.Dot(Ahead), Y = Q.Dot(Ahead.Left()); return Q.Length() > 3 && Y < Lake && (X < 2 || Y > -2.5); };
			}
			Out->Squares.push_back(Sq);
			/* Somebody sits on some of the benches. */
			static const bool bSitters = RvHas(TEXT("Sitters"));
			const FRvReading May(*Shared);
			if (!bSitters || !May || Out->Seats.size() > 24) continue;
			for (const art::Placement& P : bGreat ? art::BuildGreat(RvGreatArt(Shared->World->land, *H, Map.get(), Year)).still : art::BuildTown(RvTownArt(Shared->World->land, *Roads, *H, nullptr)).still)
				if (P.piece == art::piece::BENCH && art::Random(uint64(H->id) * 64 + Out->Seats.size() * 7 + uint64(FMath::Abs(P.frame.o.x * 10))).Chance(0.55)) Out->Seats.push_back(P.frame.Moved({0.02, P.frame.o.y > H->p.y ? 0.35 : -0.35, 0.45}));
		}
		return Out;
		});
	}
	art::LifeView View = PeopleView(GLife.Far);
	const double Hour = Light.hour;
	const double Out = (Hour >= 8 && Hour < 19 ? 1.0 : Hour >= 6 && Hour < 23 ? 0.4 : 0.06) * (Sky.rain > 0.6 ? 0.5 : 1.0);
	View.busy = [Out](double) { return Out; };
	std::vector<art::Placement> Parts;

	if (GLifePeople > 0 && High < 150)
	{
		/* A person is about ten pieces, and fourteen near the camera. */
		const size_t Most = size_t(GLifePeople) * (View.fine > 0 ? 14 : 10);
		TArray<TPair<double, int32>> Order;
		for (size_t i = 0; i < GLife.Walks.size(); i++) Order.Add({FVector2D::Distance(GLife.WalkAt[i], Eye), int32(i)});
		Order.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key < B.Key; });
		/* With -RvLifeCheck: do the pieces of the walkers look where they go? Once, for each stretch nearby. */
		static bool bCheck = FParse::Param(FCommandLine::Get(), TEXT("RvLifeCheck"));
		if (bCheck && !Order.IsEmpty())
		{
			bCheck = false;
			for (const auto& [Far, i] : Order)
			{
				std::vector<art::Placement> A, B;
				art::LifeView First = View;
				First.fine = 0; // Feet that carry stand still.
				art::LifeView Later = First;
				Later.seconds += 0.2;
				art::PoseWalkers(GLife.Walks[i], First, A);
				art::PoseWalkers(GLife.Walks[i], Later, B);
				int32 Right = 0, Wrong = 0;
				if (A.size() == B.size()) for (size_t k = 0; k < A.size(); k++)
				{
					const art::V3 D{B[k].frame.o.x - A[k].frame.o.x, B[k].frame.o.y - A[k].frame.o.y, 0};
					const double Long = FMath::Sqrt(D.x * D.x + D.y * D.y);
					if (A[k].piece != B[k].piece || Long < 0.15 || Long > 0.5) continue;
					(D.x * A[k].frame.x.x + D.y * A[k].frame.x.y > 0 ? Right : Wrong)++;
				}
				UE_LOG(LogTemp, Display, TEXT("Riverfold life: stretch %llu (side %d), %d pieces: %d look where they go, %d look back"), GLife.Walks[i].seed / 2, int32(GLife.Walks[i].seed % 2), int32(A.size()), Right, Wrong);
			}
		}
		if (Out > 0.3 && Sky.rain < 0.3) for (size_t i = 0; i < GLife.Seats.size(); i++) { View.folk = FolkAt(GLife.Seats[i].o.x, GLife.Seats[i].o.y); art::PoseSitter(GLife.Seats[i], uint64(FMath::Abs(GLife.Seats[i].o.x * 10)) * 31 + uint64(FMath::Abs(GLife.Seats[i].o.y * 10)), View, Parts); }
		for (const art::Gathering& Sq : GLife.Squares) { View.folk = FolkAt(Sq.middle.x, Sq.middle.y); art::PoseGathering(Sq, View, Parts); }
		const size_t BeforeWalkers = Parts.size();
		for (const auto& [Far, i] : Order) { View.folk = FolkAt(GLife.WalkAt[i].X, GLife.WalkAt[i].Y); art::PoseWalkers(GLife.Walks[i], View, Parts); }
		WalkersSeen.Reset();
		if (bWantWalkers) for (size_t k = BeforeWalkers; k < Parts.size(); k++) { const art::Frame& F = Parts[k].frame; WalkersSeen.Add(FVector4(F.o.x, F.o.y, F.o.z, FMath::RadiansToDegrees(FMath::Atan2(F.x.y, F.x.x)))); }
		for (size_t i = 0; i < GLife.Rides.size(); i++) { View.folk = FolkAt(GLife.RideAt[i].X, GLife.RideAt[i].Y); art::PoseCyclists(GLife.Rides[i], View, Parts); }
		/* At work in the industries that are awake. */
		if (!bNight && Moment->Life) for (auto& [Key, C] : HomeCells) if (C.Level >= 2 && !C.In().Hands.IsEmpty() && FVector::Dist2D(C.In().Origin / 100, ViewPoint) < 500) for (const FRvHands& H : C.In().Hands)
		{
			if (H.Site) { const auto L = Moment->Life->find(H.Site); if (L == Moment->Life->end() || L->second <= 0) continue; }
			if (H.Station) { const FRvStationInfo* I = Moment->Infos ? Moment->Infos->Stations.FindByPredicate([&](const FRvStationInfo& T) { return T.Id == H.Station; }) : nullptr; if (!I || I->Waiting <= 0) continue; }
			art::PoseCrew(H.Crew, true, H.Site + H.Station, View, Parts);
			for (const art::Pavement& W : H.Walks) art::PoseWalkers(W, View, Parts);
		}
		/* Too many: all are seen a little less far, so that they go one by one, the farthest first. Until version 43 the pavements beyond the limit stayed empty, and with each step that somebody took it was another one. */
		if (const double Full = double(Parts.size()) / Most; Full > 1 || Full < 0.85) GLife.Far = FMath::Clamp(GLife.Far * (1 + FMath::Max(0.95 - Full, -1.0) * 1.5 * FMath::Min(FApp::GetDeltaTime(), 0.1)), 40.0, 140.0);
		for (const art::Placement& Q : Parts) if (Q.piece >= 0) Loose.Add(Q);
	}
}
