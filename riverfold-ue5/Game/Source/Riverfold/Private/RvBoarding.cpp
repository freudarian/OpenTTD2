// People who get on and off trains, buses, trams and ferries, the doors of coaches, and who carry goods between a vehicle and its stop. The ways are in rvart/life.h.
#include "RvWorld.h"
#include "RvNear.h"
#include "RvOwn.h"

using namespace rv;

/** What the picture remembers of vehicles that stand at a stop. Nothing in the rules asks for it. */
struct FRvBoarding
{
	struct FHold
	{
		float Fill = 0;                       ///< So much of the load is shown already.
		int32 Count = 0;                      ///< People who came or went since it stands here.
		double Busy = -1e9;                   ///< When goods were moved last.
		bool bLoads = false, bSeen = false;
		art::Errand Work;                     ///< Who carries them.
	};
	struct FWalk { art::Errand Way; uint32 Vehicle = 0; bool bIn = false; };
	struct FSite { art::PlatformSite Site; art::WaitArt Room; };
	TMap<uint64, FHold> Holds;                ///< Vehicle << 8 | wagon.
	TMap<uint64, double> Free;                ///< When the next one can go through a door: the same << 1 | door. Of wagons beyond the platform people come to the doors of others.
	TArray<FWalk> Walks;
	double Last = 0;                          ///< Now, one frame ago.
	LayoutPtr Stops;                          ///< Sites are right for these.
	TMap<uint32, TSharedPtr<FSite>> Sites;    ///< Platforms where somebody got off lately.
};

static constexpr double REACH = 180;          ///< Metres from the camera.
static constexpr float SHARE = 0.125f;        ///< One is shown for each eighth of a wagon or bus.

static uint64 SeedOf(uint32 Id, int32 Car, int32 Count) { return uint64(HashCombineFast(::GetTypeHash(Id), ::GetTypeHash(Car * 131 + 7))) * 1024 + Count; }

int32 ARvWorld::WaitersWhole() const
{
	/* -RvNoStir: who waits stands still, as until version 40. */
	static const bool bStir = RvHas(TEXT("Stir"));
	return !bStir || Showing.bCalm ? -1 : Showing.Detail < 0.8 ? 1 : 5;
}

void ARvWorld::UpdateBoarding(double Now)
{
	/* -RvNoBoarding: nobody gets on or off, so no door opens. -RvNoPorters: nobody carries goods. -RvNoCoachDoors: doors of trains stay shut. */
	static const bool bCarDoors = RvHas(TEXT("CoachDoors")), bPeople = RvHas(TEXT("Boarding")), bPorters = RvHas(TEXT("Porters"));
	/* A person is about ten pieces. Nobody at Low, fewer at Medium. */
	const int32 Most = Showing.bCalm ? 0 : Showing.Detail < 0.8 ? 14 : 40;
	if (Most == 0 || !Moment || !Moment->Layout || !Moment->Net || ViewPoint.Z - Land().Height(ViewPoint.X, ViewPoint.Y) > REACH) { Boarding = nullptr; CarDoors.Reset(); return; }
	if (!Boarding) Boarding = MakeShared<FRvBoarding>();
	FRvBoarding& Is = *Boarding;
	if (Is.Stops != Moment->Layout) { Is.Stops = Moment->Layout; Is.Sites.Reset(); }

	art::LifeView View = PeopleView(REACH);
	std::vector<art::Placement> Parts;
	TSet<uint32> Stand;
	int32 Porters = 0;
	for (auto& [Key, H] : Is.Holds) H.bSeen = false;

	/* What changed in one wagon or bus. Way(seed, door, on board): the way of one person through one of so many Doors, where door << 1 | 0 or 1 of a wagon may become that of another wagon, and Carry(seed): from the vehicle to the goods. Both are empty when there is none. */
	auto Changed = [&](uint32 Id, int32 Car, Cargo Kind, float Fill, const FVector& Top, int32 Doors, auto&& Way, auto&& Carry) {
		if (Kind == NOTHING) return;
		const art::Goods Look = art::Goods(SpecOf(Kind).look);
		const uint64 Key = uint64(Id) << 8 | uint8(Car);
		FRvBoarding::FHold* H = Is.Holds.Find(Key);
		if (!H) { H = &Is.Holds.Add(Key); H->Fill = Fill; }
		H->bSeen = true;
		const float More = Fill - H->Fill;
		if (Look == art::Goods::People)
		{
			/* One for the first few, and then one for each part. */
			if (!bPeople || FMath::Abs(More) < (H->Count ? SHARE : 0.01f)) return;
			H->Fill = FMath::Abs(More) < SHARE ? Fill : H->Fill + (More > 0 ? SHARE : -SHARE);
			uint64 Gate = Key << 1 | uint64(H->Count % Doors);
			const uint64 Seed = SeedOf(Id, Car, ++H->Count);
			if (Is.Walks.Num() >= Most) return;
			FRvBoarding::FWalk W;
			W.Vehicle = Id; W.bIn = More > 0; W.Way.seed = Seed;
			W.Way.line = Way(Seed, Gate, W.bIn);
			if (W.Way.line.size() < 2) return;
			double& Free = Is.Free.FindOrAdd(Gate);
			const double Begun = FMath::Max(Now + 0.7, Free); // The door opens first.
			if (Begun > Now + 12) return;
			W.Way.begun = Begun;
			Free = Begun + 0.9;
			if (FCarDoor* D = CarDoors.Find(Gate >> 1))
			{
				double Long = 2;
				if (W.bIn) for (size_t i = 1; i < W.Way.line.size(); i++) Long += art::Len(W.Way.line[i] - W.Way.line[i - 1]);
				D->Until = FMath::Max(D->Until, Begun + Long / W.Way.speed + 2);
			}
			Is.Walks.Add(MoveTemp(W));
			return;
		}
		if (!bPorters) return;
		if (FMath::Abs(More) > 0.004f)
		{
			if (H->bLoads != (More > 0) || Now - H->Busy > 6) H->Work.line.clear();
			H->bLoads = More > 0; H->Busy = Now; H->Fill = Fill;
		}
		if (Now - H->Busy > 6) return;
		if (Look == art::Goods::Heap)
		{
			/* Nobody carries coal: it dusts. */
			if (FMath::FloorToDouble(Now / 0.4 + Car * 0.37) != FMath::FloorToDouble(Is.Last / 0.4 + Car * 0.37)) Puff(Top, FVector(0.5, 0.2, 0.35), 0.7f, 0.45f, 3, FLinearColor(0.40f, 0.35f, 0.29f, 0.16f));
			return;
		}
		const int Piece = art::CarriedOf(Look);
		if (Piece < 0 || ++Porters > Most / 3) return;
		if (H->Work.line.empty())
		{
			H->Work.seed = SeedOf(Id, Car, 700); H->Work.begun = Now; H->Work.speed = 1.2;
			H->Work.carry = Piece; H->Work.colour = Piece == art::piece::SACK_LOAD ? art::Rgb(0xE6D9B8) : art::Rgb(0xD9B27C);
			H->Work.line = Carry(H->Work.seed);
			if (H->bLoads) std::reverse(H->Work.line.begin(), H->Work.line.end());
		}
		art::PoseErrand(H->Work, View, Parts);
	};

	for (const FRvTrainView& T : Moment->Fleet)
	{
		if (T.State != TrainState::AtStation || FVector::DistSquared(T.Head, ViewPoint) > FMath::Square(700.0)) continue;
		Stand.Add(T.Id);
		for (int32 c = 0; c < T.Cars.Num(); c++)
		{
			const FRvCarView& C = T.Cars[c];
			const FVector Mid = (C.Front + C.Back) / 2;
			if (!C.bShown || FVector::DistSquared(Mid, ViewPoint) > FMath::Square(REACH)) continue;
			/* The platform beside a door, the place along it and the side of the track. With one on both sides everybody takes the one that the number of the wagon says. */
			auto Beside = [&](const FVector& P, int32 Car, double& S, bool& bRight) -> const Slab* {
				const Slab* Best = nullptr;
				for (const auto& [Id, L] : Moment->Layout->slabs)
				{
					if (L.bays || L.dock || L.rig || L.field.size || L.roof || L.line.size() < 8 || FMath::Abs(L.z - P.Z) > 3) continue;
					const Vec2 Q{P.X, P.Y}, M = L.line[L.line.size() / 2];
					if ((Q - M).Length() > L.line.size() + 12.0) continue;
					size_t Near = 0;
					for (size_t i = 1; i < L.line.size(); i++) if ((Q - L.line[i]).Length() < (Q - L.line[Near]).Length()) Near = i;
					const double Long = L.Length(), At = Long * Near / (L.line.size() - 1), On = At + (Q - L.At(At).XY()).Dot(L.Direction(At));
					const Vec2 Dir = L.Direction(At);
					const double X = (Q - L.At(At).XY()).Dot({Dir.y, -Dir.x}), Gap = FMath::Abs(X) - L.width / 2;
					if (On < 3 || On > Long - 3 || Gap < 0.4 || Gap > 3 || !(X > 0 ? L.right : L.left)) continue;
					if (Best && Car % 2) continue;
					Best = &L; S = On; bRight = X > 0;
				}
				return Best;
			};
			auto SiteOf = [&](const Slab& L) -> const FRvBoarding::FSite& {
				TSharedPtr<FRvBoarding::FSite>& Site = Is.Sites.FindOrAdd(L.id);
				if (!Site) { Site = MakeShared<FRvBoarding::FSite>(); Site->Site = RvPlatformOf(Land(), L, RvPaint(1), Moment->Map.get()); Site->Room = art::WaitOn(Site->Site); }
				return *Site;
			};
			const int32 Drawn = FMath::Min<int32>(RvDrawn(Good::Train, C.Model), int32(art::Car::End) - 1);
			const std::vector<art::CarDoor> Doors = art::DoorsOf(art::Car(Drawn));
			Changed(T.Id, c, Cargo(C.Cargo), C.Fill, Mid + FVector(0, 0, 3), FMath::Clamp(int32(Doors.size()), 1, 2),
				[&](uint64 Seed, uint64& Gate, bool bIn) -> std::vector<art::V3> {
					/* A door beyond the end of the platform: people walk through the train to the nearest one beside it. */
					double S = 0; bool bRight = false;
					const Slab* L = nullptr;
					for (int32 k = 0; k < T.Cars.Num() * 2 && !L; k++)
					{
						const int32 i = k % 2 ? c - (k + 1) / 2 : c + k / 2;
						if (!T.Cars.IsValidIndex(i) || !T.Cars[i].bShown || (i != c && T.Cars[i].Cargo != C.Cargo)) continue;
						const FRvCarView& Other = T.Cars[i];
						const std::vector<art::CarDoor> Has = i == c ? Doors : art::DoorsOf(art::Car(FMath::Min<int32>(RvDrawn(Good::Train, Other.Model), int32(art::Car::End) - 1)));
						const FVector Way = (Other.Front - Other.Back).GetSafeNormal();
						for (int32 d = 0; d < FMath::Clamp(int32(Has.size()), i == c ? 1 : 0, 2) && !L; d++)
						{
							const int32 Door = Has.size() > 1 ? (d + int32(Gate & 1)) % 2 : 0;
							const FVector P = (Other.Front + Other.Back) / 2 + Way * (Has.empty() ? 0 : Has[Door].x * (RvLooksBack(T, i) ? -1 : 1));
							L = Beside(P, i, S, bRight);
							if (!L) continue;
							Gate = (uint64(T.Id) << 8 | uint8(i)) << 1 | uint64(Door);
							if (!bCarDoors) continue;
							const Vec3 On = L->At(S);
							CarDoors.FindOrAdd(Gate >> 1).bLeft = (On.y - P.Y) * Way.X - (On.x - P.X) * Way.Y > 0;
						}
					}
					if (!L) return {};
					const FRvBoarding::FSite& At = SiteOf(*L);
					return bIn ? art::WayToTrain(At.Site, S, bRight, Seed) : art::WayOffTrain(At.Site, At.Room, L->hall_way != 0 ? -1 : L->hall, S, bRight, Seed);
				},
				[&](uint64 Seed) -> std::vector<art::V3> {
					double S = 0; bool bRight = false;
					const Slab* L = Beside(Mid, c, S, bRight);
					if (!L) return {};
					const FRvBoarding::FSite& At = SiteOf(*L);
					return art::WayOfGoods(At.Site, At.Room, S, bRight, Seed);
				});
		}
	}

	if (Moment->Lanes && Moment->Net == Moment->Lanes->net) for (const FRvRoadView& V : Moment->Wheels)
	{
		if (V.bCar || !V.bDoors || V.Holds.IsEmpty() || FVector::DistSquared(V.Holds[0], ViewPoint) > FMath::Square(REACH)) continue;
		Stand.Add(V.Id);
		/* The stop where it stands. */
		auto StopOf = [&](art::StopArt& Best) {
			double Least = 4.5;
			for (const auto& [Id, B] : Moment->Layout->berths)
			{
				art::StopArt Art;
				if (B.line.empty() || (B.kind != StopKind::Bus && B.kind != StopKind::Truck) || FVector2D::DistSquared(FVector2D(B.line[0].x, B.line[0].y), FVector2D(V.Holds[0])) > 3600 || !RvKerbOf(*Moment->Net, *Moment->Lanes, B, Moment->Date.year, Art)) continue;
				const art::Frame F = Art.along(0);
				const art::V3 D = art::V3{V.Holds[0].X, V.Holds[0].Y, V.Holds[0].Z} - F.o;
				if (FMath::Abs(art::Dot(D, F.y)) > Art.length / 2 + 4 || FMath::Abs(art::Dot(D, F.x)) > Least) continue;
				Least = FMath::Abs(art::Dot(D, F.x)); Best = Art;
			}
			return bool(Best.along);
		};
		const FVector Back = V.Holds.Last();
		const FVector Dir = V.Holds.Num() > 1 ? (V.Holds[0] - Back).GetSafeNormal2D() : FVector(1, 0, 0);
		auto InBay = [&] {
			for (const auto& [Id, L] : Moment->Layout->slabs) if (L.bays && !L.dock && !L.field.size && OnBays(L, {V.Holds[0].X, V.Holds[0].Y}, 0)) return true;
			return false;
		};
		Changed(V.Id, 0, Cargo(V.Cargo), V.Fill, Back + Dir * 2 + FVector(0, 0, 2.4), 2,
			[&](uint64 Seed, uint64 Gate, bool bIn) -> std::vector<art::V3> {
				const size_t Door = Gate & 1;
				art::RoadArt Art;
				Art.road = art::Road(RvDrawn(Good::Road, V.Model)); Art.turned = V.bTurned;
				std::vector<art::V3> Holds;
				for (const FVector& H : V.Holds) Holds.push_back({H.X, H.Y, H.Z});
				const std::vector<art::Frame> Doors = art::DoorsOf(Art, Holds);
				if (Doors.empty()) return {};
				art::StopArt Stop;
				if (!StopOf(Stop))
				{
					if (!InBay()) return {};
					const art::Frame& At = Doors[Door % Doors.size()];
					const art::V3 Ahead{Dir.X, Dir.Y, 0};
					return bIn ? art::WayToBay(At, Ahead, Seed) : art::WayOffBay(At, Ahead, FMath::Clamp(art::Dot(Holds[0] - At.o, Ahead), 0.0, 30.0), Seed);
				}
				const art::Frame Zero = Stop.along(0);
				const art::V3 From = Doors[Door % Doors.size()].o - Zero.o;
				const double S = art::Dot(From, Zero.y), Walk = FMath::Clamp(Stop.pavement * 0.6, 0.8, 2.2);
				auto On = [&](double At, double X) { return Stop.along(At).At({X, 0, X > 0 ? Stop.kerb : 0.05}); };
				art::Random R(Seed);
				const art::V3 In = On(S, FMath::Min(-0.6, art::Dot(From, Zero.x) - 0.4));
				if (bIn) return {On(S + R.In(1.5, 4) * (R.Chance(0.5) ? 1 : -1), 0.75), On(S, 0.5), In};
				/* Home, or to work: into a house on this side of the street. */
				std::vector<art::V3> Line{In, On(S, 0.7)};
				std::vector<art::V3> Into; ///< Along the street, away from it, and the number of the house.
				std::vector<BuildingPtr> Near;
				if (Moment->Homes) Near = Moment->Homes->Near({Zero.o.x - 50, Zero.o.y - 50}, {Zero.o.x + 50, Zero.o.y + 50});
				for (size_t i = 0; i < Near.size(); i++)
				{
					const Building& H = *Near[i];
					if (H.kind == BuildingKind::Square || H.kind == BuildingKind::Park || H.great != GreatStep::None || H.empty) continue;
					const Vec2 P = H.p.XY() + H.Front() * (H.depth / 2);
					const art::V3 D = art::V3{P.x, P.y, Zero.o.z} - Zero.o;
					const double At = art::Dot(D, Zero.y), Away = art::Dot(D, Zero.x);
					if (Away > 1 && Away < Stop.pavement + 8 && FMath::Abs(At - S) > 3 && FMath::Abs(At) < 40) Into.push_back({At, Away, double(i)});
				}
				const double To = Into.empty() ? (R.Chance(0.5) ? 1 : -1) * (Stop.length / 2 + 14) : 0;
				const art::V3 Goal = Into.empty() ? art::V3{To, 0, -1} : Into[R.Below(int(Into.size()))];
				const int32 Steps = FMath::Max(1, int32(FMath::Abs(Goal.x - S) / 6));
				for (int32 i = 0; i <= Steps; i++) Line.push_back(On(S + (Goal.x - S) * i / Steps, Walk));
				if (Goal.z >= 0)
				{
					const Building& H = *Near[size_t(Goal.z)];
					const Vec2 P = H.p.XY() + H.Front() * (H.depth / 2 - 0.7);
					Line.push_back({P.x, P.y, H.p.z});
				}
				return Line;
			},
			[&](uint64 Seed) -> std::vector<art::V3> {
				art::StopArt Stop;
				const FVector Rear = Back - Dir * 1.8;
				if (!StopOf(Stop))
				{
					if (!InBay()) return {};
					/* To the island beside the bay, along the goods in its middle. */
					const FVector Beside = Rear + FVector(Dir.Y, -Dir.X, 0) * 1.75, Far = Beside + Dir * 4;
					return {{Rear.X, Rear.Y, Rear.Z + 0.03}, {Beside.X, Beside.Y, Rear.Z + 0.16}, {Far.X, Far.Y, Rear.Z + 0.16}};
				}
				const art::Frame Zero = Stop.along(0);
				const double S = art::Dot(art::V3{Rear.X, Rear.Y, Rear.Z} - Zero.o, Zero.y), To = FMath::Clamp(S, -Stop.length / 2 + 1, Stop.length / 2 - 1);
				const art::V3 End = Stop.along(To).At({FMath::Clamp(Stop.pavement - 0.4, 0.6, 1.9), 0, Stop.kerb});
				return {{Rear.X, Rear.Y, Rear.Z + 0.03}, Stop.along(S).At({0.35, 0, Stop.kerb}), End};
			});
	}

	for (const FGangway& G : Gangways)
	{
		const FRvShipView* V = Moment->Ships.FindByPredicate([&](const FRvShipView& S) { return S.Id == G.Ship; });
		const auto S = Moment->Layout->slabs.find(G.Slab);
		const FVector Deck(G.Deck.x, G.Deck.y, G.Deck.z);
		if (!V || S == Moment->Layout->slabs.end() || FVector::DistSquared(Deck, ViewPoint) > FMath::Square(REACH)) continue;
		Stand.Add(G.Ship);
		Changed(G.Ship, 0, Cargo(V->Cargo), V->Fill, Deck, 1,
			[&](uint64 Seed, uint64, bool bIn) -> std::vector<art::V3> {
				const FRvDock D = RvDockOf(S->second, RvPaint(1));
				return bIn ? art::WayToShip(D.Art, D.Frame, G.Quay, G.Deck, Seed) : art::WayOffShip(D.Art, D.Frame, G.Quay, G.Deck, Seed);
			},
			[&](uint64 Seed) -> std::vector<art::V3> {
				const FRvDock D = RvDockOf(S->second, RvPaint(1));
				std::vector<art::V3> Line = art::WayOffShip(D.Art, D.Frame, G.Quay, G.Deck, Seed);
				if (Line.size() > 4) Line.resize(4); // To the way inland, where the stores are.
				return Line;
			});
	}

	const float Step = float(FMath::Clamp(Now - Is.Last, 0.0, 1.0) / 0.6);
	for (auto It = CarDoors.CreateIterator(); It; ++It)
	{
		FCarDoor& D = It.Value();
		const bool bOpen = D.Until > Now && Stand.Contains(uint32(It.Key() >> 8));
		D.Open = FMath::Clamp(D.Open + (bOpen ? Step : -Step), 0.f, 1.f);
		if (!bOpen && D.Open <= 0) It.RemoveCurrent();
	}

	for (auto It = Is.Holds.CreateIterator(); It; ++It) if (!It.Value().bSeen) It.RemoveCurrent();
	for (auto It = Is.Free.CreateIterator(); It; ++It) if (It.Value() < Now) It.RemoveCurrent();
	for (int32 i = Is.Walks.Num() - 1; i >= 0; i--)
	{
		FRvBoarding::FWalk& W = Is.Walks[i];
		bool bStays = true;
		if (!Stand.Contains(W.Vehicle))
		{
			/* It has gone. Who is still inside goes with it, and who came too late walks back. */
			if (W.Way.begun > Now) bStays = false;
			else if (W.bIn) { W.Way.line = {art::ErrandAt(W.Way, Now), W.Way.line.front()}; W.Way.begun = Now; W.bIn = false; }
		}
		/* All from one station are of the same kind: the end on the platform or the pavement says which. */
		if (bStays) { const art::V3& At = W.bIn ? W.Way.line.front() : W.Way.line.back(); View.folk = FolkAt(At.x, At.y); }
		if (!bStays || !art::PoseErrand(W.Way, View, Parts)) Is.Walks.RemoveAtSwap(i, EAllowShrinking::No);
	}
	Is.Last = Now;
	for (const art::Placement& Q : Parts) if (Q.piece >= 0) Loose.Add(Q);
}
