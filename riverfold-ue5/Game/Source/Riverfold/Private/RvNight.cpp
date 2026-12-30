// Light at night: real lights for the lamps nearest to the camera, light on the ground (M_Pool) below the others, and the lamps of what moves. See Art/NIGHT.md and Docs/night.md.
#include "RvWorld.h"
#include "RvNear.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Tasks/Task.h"

using namespace rv;

using FRvLights = std::shared_ptr<const std::vector<art::NightLight>>;

/** What a worker chose for one place of the camera. */
struct FRvNightAnswer
{
	struct FReal { FVector Place; FLinearColor Colour; double Candela, Radius; };
	TArray<FReal> Real;
	TArray<FTransform> Where;       ///< Pools.
	TArray<float> Tint;
	int32 Lamps = 0;
	double Seconds = 0;
};
struct FRvNightShown
{
	UE::Tasks::TTask<TSharedPtr<FRvNightAnswer>> Task;
	bool bBusy = false;
	double Asked = -1e9;
	TArray<FVector> Slots;          ///< For each real light the lamp that it stands in for. Metres.
	TArray<FTransform> Where;       ///< Pools as they are drawn now.
	TArray<float> Tint;
	double Slowest = 0;
};

/** What a lamp of 9,000 candela gets. All other lights, and the pools, follow. */
static float LampCandela()
{
	static const float V = [] { float Value = float(art::LAMP_CANDELA); FParse::Value(FCommandLine::Get(), TEXT("RvLampLight="), Value); return Value; }();
	return V;
}
static const FTransform& Hidden()
{
	static const FTransform T(FQuat::Identity, FVector(0, 0, -30000), FVector(0.001));
	return T;
}

void ARvWorld::UpdateNight(double Lamps)
{
	NightIs.lamps = Lamps;
	NightIs.windows = LitWindows;
	if (!Night) Night = MakeShared<FRvNightShown>();
	FRvNightShown& N = *Night;
	static const bool bPools = RvHas(TEXT("Pools")), bLog = FParse::Param(FCommandLine::Get(), TEXT("RvNightLog"));
	static const int32 Most = [] { int32 V = 24; FParse::Value(FCommandLine::Get(), TEXT("RvLamps="), V); return V; }();
	static const art::NightBudget Budget = [] {
		art::NightBudget B;
		FParse::Value(FCommandLine::Get(), TEXT("RvPools="), B.pools);
		float Far = float(B.far);
		FParse::Value(FCommandLine::Get(), TEXT("RvPoolFar="), Far);
		B.far = Far; B.real = Most;
		if (!bPools) B.pools = 0;
		return B;
	}();
	constexpr int32 Pool = art::piece::LIGHT_POOL;

	if (N.bBusy && N.Task.IsCompleted())
	{
		N.bBusy = false;
		const TSharedPtr<FRvNightAnswer> A = N.Task.GetResult();
		N.Slowest = FMath::Max(N.Slowest, A->Seconds);
		if (bLog) UE_LOG(LogTemp, Display, TEXT("Riverfold night: %d lamps near, %d real, %d pools, %.1f ms on a worker, slowest %.1f"), A->Lamps, A->Real.Num(), A->Where.Num(), A->Seconds * 1000, N.Slowest * 1000);
		/* A lamp keeps its light for as long as it has one, so nothing jumps. */
		TArray<int32> Slot;
		TArray<bool> Used;
		Slot.Init(-1, A->Real.Num());
		Used.Init(false, FMath::Max(N.Slots.Num(), A->Real.Num()));
		for (int32 i = 0; i < A->Real.Num(); i++) for (int32 k = 0; k < N.Slots.Num(); k++) if (!Used[k] && FVector::DistSquared(N.Slots[k], A->Real[i].Place) < 0.01) { Slot[i] = k; Used[k] = true; break; }
		for (int32 i = 0, k = 0; i < A->Real.Num(); i++) if (Slot[i] < 0) { while (Used[k]) k++; Slot[i] = k; Used[k] = true; }
		N.Slots.Init(FVector(0, 0, -1e6), Used.Num());
		while (LampLights.Num() < Used.Num())
		{
			UPointLightComponent* Fresh = NewObject<UPointLightComponent>(this);
			Fresh->SetMobility(EComponentMobility::Movable);
			Fresh->SetupAttachment(RootComponent);
			Fresh->SetIntensityUnits(ELightUnits::Candelas);
			Fresh->SetSourceRadius(12);
			Fresh->SetCastShadows(false);
			Fresh->RegisterComponent();
			LampLights.Add(Fresh);
		}
		for (int32 i = 0; i < A->Real.Num(); i++)
		{
			const FRvNightAnswer::FReal& R = A->Real[i];
			UPointLightComponent* L = LampLights[Slot[i]];
			N.Slots[Slot[i]] = R.Place;
			L->SetWorldLocation(R.Place * 100);
			L->SetLightColor(R.Colour);
			L->SetIntensity(float(R.Candela));
			L->SetAttenuationRadius(float(R.Radius * 100));
		}
		for (int32 k = 0; k < LampLights.Num(); k++) LampLights[k]->SetVisibility(Used.IsValidIndex(k) && Used[k]);

		/* The number of instances only grows, as in ShowLoose. */
		if (A->Where.Num() && !PoolPart && PieceMeshes.IsValidIndex(Pool) && PieceMeshes[Pool])
		{
			PoolPart = AddInstances(PieceMeshes[Pool], {});
			PoolPart->SetNumCustomDataFloats(3);
			PoolPart->SetCastShadow(false);
		}
		if (PoolPart)
		{
			while (A->Where.Num() < N.Where.Num()) { A->Where.Add(Hidden()); A->Tint.Append({0, 0, 0}); }
			const int32 Before = N.Where.Num();
			if (A->Where.Num() > Before)
			{
				while (A->Where.Num() < Before * 3 / 2) { A->Where.Add(Hidden()); A->Tint.Append({0, 0, 0}); }
				TArray<FTransform> More;
				for (int32 i = Before; i < A->Where.Num(); i++) More.Add(A->Where[i]);
				RvCheckPlaces(PoolPart, More);
				PoolPart->AddInstances(More, false, true, false);
			}
			bool bMoved = Before != A->Where.Num();
			for (int32 i = 0; i < Before && !bMoved; i++) bMoved = !A->Where[i].Equals(N.Where[i], 0.001);
			if (bMoved) RvCheckPlaces(PoolPart, A->Where);
			if (bMoved) PoolPart->BatchUpdateInstancesTransforms(0, A->Where, true, false, true);
			if (A->Where.Num() && (bMoved || A->Tint != N.Tint)) PoolPart->SetCustomData(0, A->Where.Num() - 1, A->Tint, true);
			N.Where = MoveTemp(A->Where);
			N.Tint = MoveTemp(A->Tint);
		}
	}
	/* By day nothing of this is drawn. */
	const bool bDark = Lamps > 0;
	if (PoolPart && PoolPart->IsVisible() != bDark) PoolPart->SetVisibility(bDark);
	if (!bDark)
	{
		for (UPointLightComponent* L : LampLights) if (L->IsVisible()) L->SetVisibility(false);
		N.Slots.Reset();
		N.Asked = -1e9;
		return;
	}
	if (N.bBusy || FMath::Abs(Seconds - N.Asked) < 0.4) return;
	N.Asked = Seconds;

	/* Lists of squares that are near enough. The largest lamps are seen from 2.5 times as far as a street lamp. */
	TArray<FRvLights> Lists;
	const double Reach = Budget.far * 2.5 + 200;
	for (const auto& [Key, C] : HomeCells) if (C.Lights && !C.Lights->empty() && FVector::Dist2D(C.In().Origin / 100, ViewPoint) < Reach) Lists.Add(C.Lights);
	std::vector<art::NightLight> Close;
	NearLamps(Close);
	N.bBusy = true;
	N.Task = UE::Tasks::Launch(TEXT("RvNight"), [Lists = MoveTemp(Lists), Close = MoveTemp(Close), Is = NightIs, Eye = art::V3{ViewPoint.X, ViewPoint.Y, ViewPoint.Z}]() -> TSharedPtr<FRvNightAnswer> {
		const double Start = FPlatformTime::Seconds();
		auto A = MakeShared<FRvNightAnswer>();
		std::vector<art::NightLight> All;
		auto Take = [&](const std::vector<art::NightLight>& From) {
			for (const art::NightLight& L : From)
			{
				const double Far = Budget.far * FMath::Clamp(L.reach / art::LAMP_REACH, 0.35, 2.5);
				if (art::Dot(L.at - Eye, L.at - Eye) < Far * Far && art::IsLit(L, Is)) All.push_back(L);
			}
		};
		Take(Close);
		for (const FRvLights& L : Lists) Take(*L);
		A->Lamps = int32(All.size());
		const art::NightPlan Plan = art::PlanNight(All, Eye, Is, Budget);
		const double Strong = LampCandela() / art::LAMP_CANDELA;
		for (const art::NightPlan::Real& R : Plan.real)
		{
			const art::NightLight& L = All[R.light];
			A->Real.Add({FVector(L.at.x, L.at.y, L.at.z), FLinearColor(float(L.colour.x), float(L.colour.y), float(L.colour.z)), art::CandelaOf(L) * R.share * Strong, art::RadiusOf(L)});
		}
		for (const art::Placement& P : Plan.pools)
		{
			A->Where.Add(PlaceOf(P));
			A->Tint.Append({float(P.tint.x * Strong), float(P.tint.y * Strong), float(P.tint.z * Strong)});
		}
		A->Seconds = FPlatformTime::Seconds() - Start;
		return A;
	});
}

bool ARvWorld::HasNight(const FVector& Place, double Far) const
{
	static const bool bOn = RvHas(TEXT("Headlights"));
	return bOn && NightIs.lamps > 0 && FVector::DistSquared(Place, ViewPoint) < Far * Far;
}

void ARvWorld::ShowNight(const art::NightPose& Pose)
{
	for (const art::Placement& P : Pose.parts) Loose.Add(P);
	/* They go on slowly in the evening. */
	const double Share = FMath::Min(1.0, NightIs.lamps * 1.5) * LampCandela() / art::LAMP_CANDELA;
	for (const art::NightLight& L : Pose.lights) Loose.Add(art::PoolOf(L, Share));
}
