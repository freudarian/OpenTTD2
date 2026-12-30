// Smoke of ships and road vehicles, sparks at the wires of trams, and the white trails of aircraft. The sums are in rvart/puff.h.
#include "RvWorld.h"
#include "RvNear.h"
#include "rvart/puff.h"

using namespace rv;

/** Where an aircraft was. */
struct FRvTrail
{
	static constexpr int32 KEEP = 56;      ///< Places, half a second apart: a little more than TRAIL_SECONDS.
	static constexpr double STEP = 0.5;
	art::V3 Past[KEEP];                    ///< The newest first.
	int32 Known = 0;
	art::V3 Here;
	double Last = 0, Seen = 0;             ///< Seconds of the newest place in Past, and of Here.
	double Began = -1, Ended = -1;         ///< Seconds, -1: not.
	art::Plane Plane = art::Plane::Wren;

	art::V3 At(double Now, double Ago) const
	{
		const double Back = Now - Ago;
		if (!Known) return Here;
		if (Back >= Last) return Seen > Last ? Past[0] + (Here - Past[0]) * FMath::Clamp((Back - Last) / (Seen - Last), 0.0, 1.0) : Here;
		const double F = (Last - Back) / STEP;
		const int32 i = FMath::FloorToInt32(F);
		return i + 1 >= Known ? Past[Known - 1] : Past[i] + (Past[i + 1] - Past[i]) * (F - i);
	}
};
struct FRvTrails
{
	TMap<uint32, FRvTrail> Planes;
	TMap<uint32, float> Work;              ///< How hard the engine of each ship and road vehicle works. It changes slowly, so that no smoke jumps.
	TMap<uint32, float> Sick;              ///< Trains and ships that have broken down: how thick their dark smoke is now, from 0 to 1.
	std::vector<art::Puff> Soft;           ///< Of this frame.
	double Swept = 0;
};

/** The wind of the smoke of industries. */
static const art::V3 GTrailWind{0.8, 0.3, 0};

FRvTrails& ARvWorld::Trails()
{
	if (!TrailsShown) TrailsShown = MakeShared<FRvTrails>();
	return *TrailsShown;
}

void ARvWorld::TrailPlane(uint32 Id, int32 Model, const art::Frame& F, double High)
{
	static const bool bOn = RvHas(TEXT("Trails"));
	if (!bOn || Model < 0 || Model >= int32(art::Plane::End)) return;
	const art::Plane Kind = art::Plane(Model);
	const bool bLeaves = art::LeavesTrail(Kind, High);
	FRvTrail* T = Trails().Planes.Find(Id);
	if (!T) { if (!bLeaves) return; T = &Trails().Planes.Add(Id); }
	/* Out of sight for a while, back in time, or a jump on the map: begin again. */
	if (T->Known && (Seconds < T->Seen || Seconds - T->Seen > 2 || art::Len(F.o - T->Here) > 40 + 400 * (Seconds - T->Seen))) *T = {};
	T->Plane = Kind;
	if (!T->Known) { T->Past[0] = F.o; T->Known = 1; T->Last = T->Seen = Seconds; }
	const art::V3 From = T->Here;
	const double Since = T->Seen;
	while (Seconds - T->Last >= FRvTrail::STEP)
	{
		for (int32 i = FMath::Min(T->Known, FRvTrail::KEEP - 1); i > 0; i--) T->Past[i] = T->Past[i - 1];
		T->Known = FMath::Min(T->Known + 1, FRvTrail::KEEP);
		T->Last += FRvTrail::STEP;
		T->Past[0] = Seconds > Since ? From + (F.o - From) * FMath::Clamp((T->Last - Since) / (Seconds - Since), 0.0, 1.0) : F.o;
	}
	T->Here = F.o;
	T->Seen = Seconds;
	if (bLeaves && (T->Began < 0 || T->Ended >= 0) && (T->Ended < 0 || Seconds - T->Ended > art::TRAIL_SECONDS)) { T->Began = Seconds; T->Ended = -1; }
	else if (!bLeaves && T->Began >= 0 && T->Ended < 0) T->Ended = Seconds;
}

void ARvWorld::SmokeTrouble(uint32 Id, bool bBroken, const art::V3& At, const art::V3& Back, double Size, float Delta)
{
	static const bool bOn = RvHas(TEXT("Trouble"));
	FRvTrails& All = Trails();
	float* Sick = All.Sick.Find(Id);
	if (!bOn || (!bBroken && !Sick)) return;
	if (!Sick) Sick = &All.Sick.Add(Id, 0.f);
	*Sick = FMath::FInterpConstantTo(*Sick, bBroken ? 1.f : 0.f, Delta, 0.4f);
	const float Thick = *Sick;
	if (!bBroken && Thick <= 0) { All.Sick.Remove(Id); return; }
	const size_t First = All.Soft.size();
	art::PoseSmoke(art::SmokeKind::Trouble, [&At, &Back](double Ago) { return At + Back * Ago; }, Size, 1, GTrailWind, Seconds, uint64(Id) * 8 + 7, All.Soft);
	for (size_t i = First; i < All.Soft.size(); i++) All.Soft[i].thick *= Thick;
}

void ARvWorld::SmokeShip(uint32 Id, int32 Model, const art::Frame& F, double Speed, bool bMoored, bool bBroken, float Delta)
{
	static const bool bOn = RvHas(TEXT("ShipSmoke"));
	if (Model < 0 || Model >= int32(art::Boat::End) || FVector::DistSquared(FVector(F.o.x, F.o.y, F.o.z), ViewPoint) > FMath::Square(2000.0)) return;
	{
		/* From its first funnel, or from the middle of the deck when it has none. */
		art::V3 From{0, 0, art::SizeOf(art::Boat(Model)).high * 0.4};
		double Size = 0.3;
		for (const art::BoatMark& M : art::MarksOf(art::Boat(Model))) if (M.kind == art::BoatMark::Kind::Smoke) { From = M.at; Size = M.size; break; }
		SmokeTrouble(Id, bBroken, F.At(From), F.x * -Speed, FMath::Clamp(Size * 1.6, 0.4, 1.4), Delta);
	}
	if (!bOn) return;
	float& Work = Trails().Work.FindOrAdd(Id);
	/* Hard at work until it is on its way. */
	Work = FMath::FInterpConstantTo(Work, bMoored || bBroken ? 0.f : Speed < 1.5 ? 0.9f : 0.45f, Delta, 0.25f);
	const art::Boat Kind = art::Boat(Model);
	const bool bCoal = Kind == art::Boat::Otter || Kind == art::Boat::Puffin;
	int32 i = 0;
	for (const art::BoatMark& M : art::MarksOf(Kind))
	{
		if (M.kind != art::BoatMark::Kind::Smoke) continue;
		const art::V3 At = F.At(M.at), Back = F.x * -Speed;
		art::PoseSmoke(bCoal ? art::SmokeKind::ShipCoal : art::SmokeKind::ShipDiesel, [At, Back](double Ago) { return At + Back * Ago; }, FMath::Clamp(M.size, 0.08, 1.0), Work, GTrailWind, Seconds, uint64(Id) * 8 + i++, Trails().Soft);
	}
}

void ARvWorld::SmokeRoad(uint32 Id, const art::RoadArt& Art, std::span<const art::V3> Holds, double Speed, bool bPulls, bool bBroken, float Delta)
{
	static const bool bOn = RvHas(TEXT("RoadSmoke")), bSparks = RvHas(TEXT("Sparks"));
	const double Far = FVector::DistSquared(FVector(Holds[0].x, Holds[0].y, Holds[0].z), ViewPoint);
	if (Far > FMath::Square(bBroken ? 900.0 : 350.0)) return;
	float& Work = Trails().Work.FindOrAdd(Id);
	Work = FMath::FInterpConstantTo(Work, bBroken ? 1.f : bPulls ? 0.9f : Speed > 0.3 ? 0.2f : 0.05f, Delta, 0.7f);
	const art::RoadFrames Frames = art::FramesOf(Art, Holds);
	int32 i = 0;
	for (const art::RoadMark& M : art::MarksOf(Art))
	{
		const art::Frame& F = Frames.part[M.part];
		const uint64 Seed = uint64(Id) * 8 + i++;
		const double Way = Art.turned ? -1 : 1;
		const art::V3 At = F.At(M.at), Back = F.x * (-Speed * Way);
		if (M.kind == art::RoadMark::Kind::Smoke && bOn)
			art::PoseSmoke(bBroken ? art::SmokeKind::Trouble : art::SmokeKind::Diesel, [At, Back](double Ago) { return At + Back * Ago; }, FMath::Clamp(M.size, 0.05, 0.4) * (bBroken ? 2 : 1), Work, GTrailWind, Seconds, Seed, Trails().Soft);
		if (M.kind == art::RoadMark::Kind::Spark && bSparks && Speed > 1 && Far < FMath::Square(250.0)) art::PoseSparks(At, Back + art::V3{0, 0, 1}, 0.3, Seconds, Seed, Trails().Soft);
	}
}

/** All of them as places and colours for the balls of M_Smoke. */
void ARvWorld::AddTrails(TArray<FRvSoft>& Out)
{
	if (!TrailsShown) return;
	FRvTrails& All = *TrailsShown;
	/* The trails of the nearest aircraft. */
	TArray<TPair<double, uint32>> Near;
	TArray<uint32> Gone;
	for (const auto& [Id, T] : All.Planes)
	{
		const double Over = T.Ended >= 0 ? T.Ended : T.Seen + 2;
		if (Seconds < T.Seen || Seconds > Over + art::TRAIL_SECONDS) { Gone.Add(Id); continue; }
		const double Far = FVector::Dist(FVector(T.Here.x, T.Here.y, T.Here.z), ViewPoint);
		if (T.Began >= 0 && Far < 7000) Near.Add({Far, Id});
	}
	for (const uint32 Id : Gone) All.Planes.Remove(Id);
	Near.Sort([](const TPair<double, uint32>& A, const TPair<double, uint32>& B) { return A.Key < B.Key; });
	for (int32 k = 0; k < FMath::Min(Near.Num(), 10); k++)
	{
		const FRvTrail& T = All.Planes[Near[k].Value];
		int32 i = 0;
		for (const art::PlaneMark& M : art::MarksOf(T.Plane))
		{
			if (M.kind != art::PlaneMark::Kind::Engine) continue;
			/* The engine beside the way that the aircraft had at that moment. */
			auto Path = [&T, At = M.at, Now = Seconds](double Ago) {
				const art::V3 P = T.At(Now, Ago), D = T.At(Now, FMath::Max(0.0, Ago - 0.4)) - T.At(Now, Ago + 0.4);
				const double Long = FMath::Sqrt(D.x * D.x + D.y * D.y);
				if (Long < 0.01) return P + art::V3{0, 0, At.z};
				const art::V3 X{D.x / Long, D.y / Long, 0};
				return P + X * At.x + art::V3{-X.y, X.x, 0} * At.y + art::V3{0, 0, At.z};
			};
			/* Not further back than what is known. */
			const double Known = Seconds - T.Last + (T.Known - 1) * FRvTrail::STEP;
			const double Began = FMath::Min(Seconds - T.Began, Known), Ended = FMath::Max(T.Ended >= 0 ? Seconds - T.Ended : 0.0, Seconds - T.Seen);
			if (Began > Ended) art::PoseTrail(Path, Began, Ended, uint64(Near[k].Value) * 4 + i, All.Soft);
			i++;
		}
	}
	Out.Reserve(Out.Num() + int32(All.Soft.size()));
	for (const art::Puff& P : All.Soft)
	{
		if (Out.Num() > 6000) break;
		FRvSoft& S = Out.AddDefaulted_GetRef();
		const FVector Way(P.way.x, P.way.y, P.way.z);
		/* The ball has a radius of 1 m. */
		S.Where = FTransform(Way.Rotation(), FVector(P.at.x, P.at.y, P.at.z) * 100, FVector(P.size.x, P.size.y, P.size.z) * 0.5);
		S.Colour = FLinearColor(float(P.colour.x), float(P.colour.y), float(P.colour.z), float(P.thick));
		S.Far = FVector::DistSquared(FVector(P.at.x, P.at.y, P.at.z), ViewPoint);
	}
	All.Soft.clear();
	/* Forget engines that are gone, now and then. All that still work come back by themselves. */
	if (FMath::Abs(Seconds - All.Swept) > 600) { All.Swept = Seconds; if (All.Work.Num() > 2000) All.Work.Empty(); All.Sick.Empty(); }
}
