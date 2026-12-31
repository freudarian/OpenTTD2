// Animals near the camera: herds in woods and fields, gulls at harbours and behind ships, pigeons on squares. How they move: rvart/life.h. What they may not do, costs and switches: Docs/near.md.
#include "RvWorld.h"
#include "RvNear.h"

using namespace rv;

/** The animals of one square of LIFE_CELL metres. */
struct FRvLifeCell { std::vector<art::Herd> Herds; uint32 Made = 0; art::V3 Pool; double Deep = 0; }; ///< Made: FRvAnimals::Version when it was asked for.
using FRvLifeCells = TArray<TPair<FIntPoint, FRvLifeCell>>;
struct FRvAnimals
{
	struct FOwn { art::Nerves Nerves; std::vector<art::V3> Seats; double Looked = -1e9; };
	TMap<FIntPoint, FRvLifeCell> Cells;    ///< An old one stays until the new one is there.
	UE::Tasks::TTask<TSharedPtr<FRvLifeCells>> Digging;
	NetworkPtr Net;                        ///< For this, the night and the month the squares are right.
	bool bNight = false;
	int32 Month = 0;
	uint32 Version = 1;
	TMap<uint64, FOwn> Own;                ///< What deer and pigeons remember, by the seed of their herd.
};

/** What may not be walked on, in squares of 4 m: 1 roads, tracks, houses and everything outside, 2 water. */
struct FRvGround
{
	Vec2 Low;
	int32 N;
	std::vector<uint8> Is;
	int32 Wet = 0, Houses = 0;
	FRvGround(const Terrain& Ground, const FRvMoment& Now, const Vec2& From, int32 Side) : Low(From), N(Side), Is(Side * Side, 0)
	{
		const Vec2 Top = Low + Vec2(N * 4, N * 4);
		for (int32 y = 0; y < N; y++) for (int32 x = 0; x < N; x++) if (Ground.Water(Low.x + (x + 0.5) * 4, Low.y + (y + 0.5) * 4) != Terrain::NO_WATER) { Is[y * N + x] = 2; Wet++; }
		for (const uint32 Id : Now.Net->Near(Low.x, Low.y, Top.x, Top.y)) if (const Edge* E = Now.Net->GetEdge(Id))
			for (double s = 0; s <= E->Length(); s += 4) Mark(E->path.At(s), 7);
		if (Now.Homes) for (const BuildingPtr& H : Now.Homes->Near(Low - Vec2(LONGEST, LONGEST), Top + Vec2(LONGEST, LONGEST))) { Mark(H->p.XY(), FMath::Max(H->width, H->depth) * 0.6); Houses += H->p.x >= Low.x && H->p.y >= Low.y && H->p.x <= Top.x && H->p.y <= Top.y; }
	}
	void Mark(const Vec2& P, double R)
	{
		for (int32 y = FMath::Max(0, FMath::FloorToInt((P.y - R - Low.y) / 4)); y <= FMath::Min(N - 1, FMath::FloorToInt((P.y + R - Low.y) / 4)); y++)
			for (int32 x = FMath::Max(0, FMath::FloorToInt((P.x - R - Low.x) / 4)); x <= FMath::Min(N - 1, FMath::FloorToInt((P.x + R - Low.x) / 4)); x++) if (!Is[y * N + x]) Is[y * N + x] = 1;
	}
	uint8 At(double x, double y) const { const int32 X = FMath::FloorToInt((x - Low.x) / 4), Y = FMath::FloorToInt((y - Low.y) / 4); return X < 0 || Y < 0 || X >= N || Y >= N ? 1 : Is[Y * N + X]; }
};

/** The animals in one square of LIFE_CELL metres. Runs on a worker. What it gives may only be used while the world is there. */
static std::vector<art::Herd> AnimalsOn(const TSharedPtr<FRvShared, ESPMode::ThreadSafe>& Shared, const FRvMoment& Now, const FIntPoint& Key, art::LifeLand Climate, bool bNight)
{
	/* Our deer wait until they move more naturally: Joris, 2026-12-31. To see them as they are: -RvDeer. */
	static const bool bDeer = FParse::Param(FCommandLine::Get(), TEXT("RvDeer")), bGulls = RvHas(TEXT("Gulls")), bPigeons = RvHas(TEXT("Pigeons"));
	std::vector<art::Herd> Herds;
	constexpr double CELL = art::LIFE_CELL;
	const Terrain& Ground = Shared->World->land;
	const Vec2 Low{Key.X * CELL, Key.Y * CELL}, Top{Low.x + CELL, Low.y + CELL};
	if (!Now.Map->Inside(Low.x + CELL / 2, Low.y + CELL / 2, CELL)) return Herds;
	auto Here = [&](const Vec2& P) { return P.x >= Low.x && P.y >= Low.y && P.x < Top.x && P.y < Top.y; };
	const auto Is = std::make_shared<const FRvGround>(Ground, Now, Low, 32);
	art::LifeSpot Spot;
	Spot.water = double(Is->Wet) / (32 * 32);
	Spot.houses = FMath::Min(1.0, Is->Houses / 25.0);
	Spot.trees = Now.Trees ? FMath::Min(1.0, Now.Trees->In(Low, Top).size() / 160.0) : 0;
	Spot.dry = Climate == art::LifeLand::South && Spot.trees < 0.1 ? 0.7 : 0;
	Spot.land = Climate;
	Spot.night = bNight;
	Spot.month = Now.Date.month;
	for (art::Herd H : art::AnimalsIn(Key.X, Key.Y, Spot))
	{
		using art::Animal;
		if ((H.kind == Animal::Deer && !bDeer) || (H.kind == Animal::Gulls && !bGulls) || (H.kind == Animal::Pigeons && !bPigeons)) continue;
		const bool bSwims = H.kind == Animal::Ducks || H.kind == Animal::Swans, bGull = H.kind == Animal::Gulls;
		if (bSwims) H.free = [Is](double x, double y) { return Is->At(x, y) == 2 && Is->At(x + 3, y) == 2 && Is->At(x - 3, y) == 2 && Is->At(x, y + 3) == 2 && Is->At(x, y - 3) == 2; };
		else if (bGull) H.free = [Is](double x, double y) { return Is->At(x, y) == 2; };
		else H.free = [Is](double x, double y) { return Is->At(x, y) == 0; };
		if (H.kind == Animal::Deer)
		{
			/* They stand at the edge of a wood, and may run away into the squares around this one. */
			const Vec2 From = Low - Vec2(CELL / 2, CELL / 2);
			const auto Wide = std::make_shared<const FRvGround>(Ground, Now, From, 64);
			const auto Woods = std::make_shared<std::vector<uint8>>(16 * 16, 0); // Trees in squares of 16 m.
			if (Now.Trees) for (const Tree& T : Now.Trees->In(From, From + Vec2(2 * CELL, 2 * CELL))) if (const int32 X = FMath::FloorToInt((T.p.x - From.x) / 16), Y = FMath::FloorToInt((T.p.y - From.y) / 16); X >= 0 && Y >= 0 && X < 16 && Y < 16) (*Woods)[Y * 16 + X]++;
			H.free = [Wide](double x, double y) { return Wide->At(x, y) == 0; };
			H.cover = [Woods, From](double x, double y) { const int32 X = FMath::FloorToInt((x - From.x) / 16), Y = FMath::FloorToInt((y - From.y) / 16); return X < 0 || Y < 0 || X >= 16 || Y >= 16 ? 0.0 : FMath::Min(1.0, (*Woods)[Y * 16 + X] / 3.0); };
			H.size = 1.35;
			if (!art::ToEdge(H, {Low.x, Low.y, 0}, CELL)) continue;
		}
		if (!bGull && !H.free(H.middle.x, H.middle.y)) continue;
		const double Water = Ground.Water(H.middle.x, H.middle.y);
		H.middle.z = (bSwims || bGull) && Water != Terrain::NO_WATER ? Water : Ground.Height(H.middle.x, H.middle.y);
		Herds.push_back(H);
	}
	/* Pigeons on each square of a town. */
	if (bPigeons && Now.Homes) for (const BuildingPtr& S : Now.Homes->Near(Low, Top))
	{
		if (S->kind != BuildingKind::Square || !Here(S->p.XY()) || (S->great != GreatStep::None && S->great != GreatStep::Finished)) continue;
		/* Beside the fountain or statue in its middle. On a great one that is not between its gate, the lake and the coffee tables. */
		const bool bGreat = S->great != GreatStep::None;
		const double Turn = S->id * 2.4, Wide = FMath::Clamp((FMath::Min(S->width, S->depth) / 2 - 3.2) / 2, 1.2, 2.8);
		const Vec2 M = S->p.XY() + (bGreat ? S->Front() * (8 * S->depth / 70 - 3.2 - Wide) : Vec2{FMath::Cos(Turn), FMath::Sin(Turn)} * (3.2 + Wide));
		art::Herd H;
		H.kind = art::Animal::Pigeons; H.middle = {M.x, M.y, S->p.z}; H.radius = Wide;
		H.count = 10 + S->id % 5; H.seed = uint64(S->id) | 1ull << 46; H.size = 1.6;
		H.high = 12;
		for (const BuildingPtr& B : Now.Homes->Near(M - Vec2(45, 45), M + Vec2(45, 45))) if (B->kind != BuildingKind::Square && B->kind != BuildingKind::Park) H.high = FMath::Max(H.high, B->p.z + B->floors * art::CITY_FLOOR + 6 - S->p.z);
		if (H.high < 45) Herds.push_back(H); // shortcut: none between towers, which they would have to fly around. Give InFlight a way between them when somebody misses them there.
	}
	/* Gulls before each dock, over the water and beyond the ships at its quay. */
	if (bGulls && Now.Layout) for (const auto& [Id, S] : Now.Layout->slabs)
	{
		if (!S.dock || S.rig || S.line.size() < 2 || !Here(S.At(S.Length() / 2).XY())) continue;
		const Vec2 Out = S.Direction(S.Length() / 2).Left(), Quay = S.At(S.Length() / 2).XY() + Out * (S.width / 2), M = Quay + Out * 34;
		const double Water = Ground.Water(M.x, M.y);
		if (Water == Terrain::NO_WATER) continue;
		art::Herd H;
		H.kind = art::Animal::Gulls; H.middle = {M.x, M.y, Water}; H.radius = 30; H.count = 5 + FMath::Min<int32>(S.dock, 3) + Id % 3; H.seed = uint64(Id) | 1ull << 45; H.size = 1.8;
		H.free = [Shared, Quay, Out](double x, double y) { return (Vec2{x, y} - Quay).Dot(Out) > 20 && Shared->World->land.Water(x, y) != Terrain::NO_WATER; };
		Herds.push_back(H);
	}
	/* A square is paved at one height, whatever the land below it does. */
	for (art::Herd& H : Herds) { H.land = Climate; if (H.high <= 0) H.ground = [Shared](double x, double y) { return Shared->World->land.Height(x, y); }; }
	return Herds;
}

/** A place in that square with water all around, where fish jump. False when there is none. */
static bool PoolOn(const Terrain& Ground, const FIntPoint& Key, art::V3& Middle, double& Wide)
{
	art::Random R(uint64(uint32(Key.X)) << 32 | uint32(Key.Y));
	for (int32 Try = 0; Try < 6; Try++)
	{
		const double x = (Key.X + R.In(0.15, 0.85)) * art::LIFE_CELL, y = (Key.Y + R.In(0.15, 0.85)) * art::LIFE_CELL, Level = Ground.Water(x, y);
		if (Level == Terrain::NO_WATER || Level - Ground.Height(x, y) < 0.8) continue;
		for (const double Reach : {16.0, 7.0})
		{
			bool bFree = true;
			for (int32 k = 0; k < 8 && bFree; k++) { const double a = k * UE_DOUBLE_PI / 4, W = Ground.Water(x + Reach * FMath::Cos(a), y + Reach * FMath::Sin(a)); bFree = W != Terrain::NO_WATER && FMath::Abs(W - Level) < 0.3; }
			if (bFree) { Middle = {x, y, Level}; Wide = Reach - 2; return true; }
		}
	}
	return false;
}

/** Metres up to which each kind is shown. Large enough that a player sees them from the height at which most people play. */
static double SeenTo(art::Animal Kind)
{
	using art::Animal;
	switch (Kind)
	{
		case Animal::Geese: return 600;
		case Animal::Gulls: return 420;
		case Animal::Pigeons: return 380;
		case Animal::Swallows: case Animal::Crows: case Animal::Parrots: return 300;
		case Animal::Deer: return 240;
		default: return 140;
	}
}

void ARvWorld::AddAnimals()
{
	Callers.clear();
	static const int32 Asked = [] { int32 Most = -1; FParse::Value(FCommandLine::Get(), TEXT("RvAnimals="), Most); return Most; }();
	static const bool bFish = RvHas(TEXT("Fish")), bShipGulls = RvHas(TEXT("ShipGulls"));
	const int32 Most = Asked >= 0 ? Asked : Showing.bCalm ? 16 : Showing.Detail < 0.8 ? 28 : Showing.Detail < 0.95 ? 40 : 60;
	const FVector2D Eye(ViewPoint.X, ViewPoint.Y);
	if (!Moment || !Moment->Net || !Moment->Map || Most == 0) return;
	const double High = ViewPoint.Z - Land().Height(Eye.X, Eye.Y);
	if (High > 600) return;
	if (!AnimalsShown) AnimalsShown = MakeShared<FRvAnimals>();
	FRvAnimals& Is = *AnimalsShown;

	/* The squares around the camera, made beside the frames. A new street anywhere, the evening or another month: all are looked at again, the nearest first. */
	constexpr int32 RINGS = 5;
	const int32 Cx = FMath::FloorToInt(Eye.X / art::LIFE_CELL), Cy = FMath::FloorToInt(Eye.Y / art::LIFE_CELL);
	auto Around = [&](auto&& Do) { for (int32 Ring = 0; Ring <= RINGS; Ring++) for (int32 Dy = -Ring; Dy <= Ring; Dy++) for (int32 Dx = -Ring; Dx <= Ring; Dx++) if (FMath::Max(FMath::Abs(Dx), FMath::Abs(Dy)) == Ring) Do(FIntPoint(Cx + Dx, Cy + Dy)); };
	const double Dark = Darkness(Light, Sky);
	const bool bNight = Dark > 0.6;
	if (Is.Net != Moment->Net || Is.bNight != bNight || Is.Month != Moment->Date.month) { Is.Net = Moment->Net; Is.bNight = bNight; Is.Month = Moment->Date.month; Is.Version++; }
	if (Is.Digging.IsValid() && Is.Digging.IsCompleted())
	{
		for (auto& [Key, Cell] : *Is.Digging.GetResult()) Is.Cells.Add(Key, MoveTemp(Cell));
		Is.Digging = {};
	}
	if (Is.Cells.Num() > 600) for (auto It = Is.Cells.CreateIterator(); It; ++It) if (FMath::Max(FMath::Abs(It.Key().X - Cx), FMath::Abs(It.Key().Y - Cy)) > RINGS + 2) It.RemoveCurrent();
	if (!Is.Digging.IsValid())
	{
		TArray<FIntPoint> Wanted;
		Around([&](const FIntPoint& Key) { if (const FRvLifeCell* Cell = Is.Cells.Find(Key); Wanted.Num() < 12 && (!Cell || Cell->Made != Is.Version)) Wanted.Add(Key); });
		const art::LifeLand Climate = art::LifeLand(FMath::Min(int32(Moment->Map->Choices().climate), 3));
		if (Wanted.Num()) Is.Digging = UE::Tasks::Launch(TEXT("RvAnimals"), [Shared = Shared, Now = Moment, Wanted = MoveTemp(Wanted), Climate, bNight, Version = Is.Version]() -> TSharedPtr<FRvLifeCells> {
			auto Out = MakeShared<FRvLifeCells>();
			const FRvReading May(*Shared);
			if (May) for (const FIntPoint& Key : Wanted) {
				FRvLifeCell Cell{AnimalsOn(Shared, *Now, Key, Climate, bNight), Version};
				if (bFish && Now->Map->Inside((Key.X + 0.5) * art::LIFE_CELL, (Key.Y + 0.5) * art::LIFE_CELL, art::LIFE_CELL)) PoolOn(Shared->World->land, Key, Cell.Pool, Cell.Deep);
				Out->Emplace(Key, MoveTemp(Cell));
			}
			return Out;
		}, UE::Tasks::ETaskPriority::BackgroundNormal);
	}

	art::LifeView View = PeopleView(160);
	const double Seconds = View.seconds, Reach = FMath::Min(Showing.Detail, 1.2), Above = FMath::Max(Reach, 0.85); ///< Gulls and pigeons are also seen from 300 m high at Low.
	const double Day = 1 - FMath::Clamp((Dark - 0.45) / 0.15, 0.0, 1.0); ///< Birds go to sleep softly.
	std::vector<art::Placement> Parts;

	/* Who could be seen. When they are too many, all distances shrink together until it fits, so that nobody vanishes at once. */
	struct FSeen { double Share, Far; int32 Count; art::Herd* Herd = nullptr; const art::Wake* Wake = nullptr; };
	TArray<FSeen> Seen;
	auto Look = [&](const art::V3& At, double Wide, double Far, int32 Count) -> FSeen* {
		const double Share = (FVector::Dist(FVector(At.x, At.y, At.z), ViewPoint) - Wide) / Far;
		return Share < 1 ? &Seen.Add_GetRef({FMath::Max(Share, 0.0), Far, Count}) : nullptr;
	};
	Around([&](const FIntPoint& Key) {
		FRvLifeCell* Cell = Is.Cells.Find(Key);
		if (!Cell) return;
		if (Cell->Deep > 0 && High < 120 && Sky.white < 0.4) art::PoseFish(Cell->Pool, Cell->Deep, {}, uint64(uint32(Key.X)) * 7919 + uint32(Key.Y), View, Parts);
		for (art::Herd& H : Cell->Herds)
		{
			const bool bBird = H.kind >= art::Animal::Swallows || H.kind == art::Animal::Gulls || H.kind == art::Animal::Pigeons;
			if ((H.kind == art::Animal::Butterflies && Sky.rain > 0.25) || (bBird && Day <= 0)) continue;
			H.show = bBird ? Day : 1;
			/* Deer that ran away are somewhere else now. */
			const FRvAnimals::FOwn* Own = H.kind == art::Animal::Deer ? Is.Own.Find(H.seed) : nullptr;
			FSeen* S = Look(Own ? Own->Nerves.to : H.middle, H.radius, SeenTo(H.kind) * (H.kind == art::Animal::Gulls || H.kind == art::Animal::Pigeons ? Above : Reach), H.count);
			if (!S) continue;
			S->Herd = &H;
			/* What the player hears of them: RvNature.cpp. */
			if (H.kind == art::Animal::Gulls) Callers.push_back({art::Voices::Gull, H.middle + art::V3{0, 0, 16}, H.radius * 0.6, H.seed});
			else if (H.kind == art::Animal::Ducks) Callers.push_back({art::Voices::Duck, H.middle, H.radius * 0.6, H.seed});
			else if (H.kind == art::Animal::Geese) Callers.push_back({art::Voices::Goose, H.middle + art::V3{0, 0, 50}, H.radius * 0.5, H.seed});
		}
	});
	if (bShipGulls && Day > 0) for (art::Wake& W : Wakes) { W.size = 1.8; W.show = Day; if (FSeen* S = Look(W.ship.o, W.length / 2, SeenTo(art::Animal::Gulls) * Above, W.count)) S->Wake = &W; }
	Seen.Sort([](const FSeen& A, const FSeen& B) { return A.Share < B.Share; });
	double Fits = 1;
	int32 Sum = 0;
	bool bNerves = false;
	for (const FSeen& S : Seen)
	{
		if ((Sum += S.Count) > Most) { Fits = S.Share; break; }
		bNerves |= S.Herd && (S.Herd->kind == art::Animal::Deer || S.Herd->kind == art::Animal::Pigeons);
	}

	/* What frightens them. Pigeons of a town only mind what comes close. */
	std::vector<art::Threat> ForDeer, ForPigeons;
	if (bNerves)
	{
		auto Comes = [&](const FVector& P, double Deer, double Pigeon) { if (FVector2D::DistSquared(FVector2D(P.X, P.Y), Eye) < 400.0 * 400) { ForDeer.push_back({{P.X, P.Y, P.Z}, Deer}); ForPigeons.push_back({{P.X, P.Y, P.Z}, Pigeon}); } };
		for (const FRvTrainView& T : Moment->Fleet) if (T.Speed > 1) for (const FRvCarView& C : T.Cars) if (C.bShown) Comes(C.Front, 45, 8);
		for (const FRvRoadView& V : Moment->Wheels) if (V.Speed > 1 && V.Holds.Num()) Comes(V.Holds[0], 26, 4);
		for (const auto& [First, Last] : {std::pair(art::piece::BODY_GENT, art::piece::BODY_GIRL), std::pair(art::piece::BODY_SUIT_A, art::piece::BODY_STRAW)})
			for (int32 k = First; k <= Last; k++) for (const FTransform& T : Loose.Where[k]) Comes(T.GetLocation() / 100, 20, 1);
	}
	if (Is.Own.Num() > 200) for (auto It = Is.Own.CreateIterator(); It; ++It) if (FMath::Abs(Seconds - It.Value().Nerves.now) > 120) It.RemoveCurrent();
	for (const FSeen& S : Seen)
	{
		if (S.Share >= Fits) break;
		View.far = S.Far * Fits;
		if (S.Wake) { art::PoseFollowers(*S.Wake, View, Parts); continue; }
		const art::Herd& H = *S.Herd;
		const bool bPigeons = H.kind == art::Animal::Pigeons;
		if (!bPigeons && H.kind != art::Animal::Deer) { art::PoseAnimals(H, View, Parts); continue; }
		FRvAnimals::FOwn& Own = Is.Own.FindOrAdd(H.seed);
		if (bPigeons && FMath::Abs(Seconds - Own.Looked) > 2)
		{
			/* They also sit on chimneys, but not on warm ones. */
			Own.Looked = Seconds;
			Own.Seats.clear();
			const FVector M(H.middle.x, H.middle.y, H.middle.z);
			if (Sky.degrees > 13) for (const auto& [Key, C] : HomeCells) if (FVector::Dist2D(C.In().Origin / 100, M) < 500) for (const FRvSmoke& T : C.In().Smoke)
				if (T.Site == RV_HEARTH && Own.Seats.size() < 14 && FVector::Dist2D(FVector(T.Mark.at.x, T.Mark.at.y, 0), M) < 45) Own.Seats.push_back(T.Mark.at - art::V3{0, 0, 0.05});
		}
		art::Stir(H, Own.Nerves, bPigeons ? ForPigeons : ForDeer, Own.Seats, Seconds, bNight);
		art::PoseAnimals(H, View, Parts, &Own.Nerves);
	}
	for (const art::Placement& Q : Parts) if (Q.piece >= 0) Loose.Add(Q);
}
