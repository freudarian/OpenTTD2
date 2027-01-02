// Animals near the camera: herds in woods and fields, gulls at harbours and behind ships, pigeons on squares. How they move: rvart/life.h. What they may not do, costs and switches: Docs/near.md.
#include "RvWorld.h"
#include "RvNear.h"
#include "RvPlayer.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "UnrealClient.h"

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

double RvFlockOn(const Terrain& Land, const Network& Net, const Building& Square, art::V3& Middle)
{
	if (Square.great == GreatStep::None) return art::FlockSpot(RvTownArt(Land, Net, Square, nullptr), Middle);
	/* A botanical garden: on the path before the houses, beside the people around the sundial. */
	const double K = FMath::Min(Square.depth / 80.0, Square.width / 110.0);
	const Vec2 M = Square.p.XY() + Square.Front() * (5 * K) + Square.Front().Left() * (12.2 * K);
	Middle = {M.x, M.y, Square.p.z};
	return 2.8;
}

/** The animals in one square of LIFE_CELL metres. Runs on a worker. What it gives may only be used while the world is there. */
static std::vector<art::Herd> AnimalsOn(const TSharedPtr<FRvShared, ESPMode::ThreadSafe>& Shared, const FRvMoment& Now, const FIntPoint& Key, art::LifeLand Climate, bool bNight)
{
	static const bool bDeer = RvHas(TEXT("Deer")), bGulls = RvHas(TEXT("Gulls")), bPigeons = RvHas(TEXT("Pigeons"));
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
		art::Herd H;
		H.kind = art::Animal::Pigeons; H.radius = RvFlockOn(Ground, *Now.Net, *S, H.middle);
		if (H.radius <= 0) continue;
		const Vec2 M{H.middle.x, H.middle.y};
		/* The paving of a square follows the land. A great one is level. */
		if (S->great == GreatStep::None) H.ground = [Shared](double x, double y) { return Shared->World->land.Height(x, y) + 0.03; };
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
		case Animal::Deer: return 800; // A game begins with the camera at 700 m. Until 48 it was 240 m, and nobody ever saw them.
		default: return 140;
	}
}

/* ---- The deer of the pack that Joris chose, and its animals before carts and on farms. Its files are only on the computer that makes the game: Docs/near.md, "Deer from a pack". ---- */

struct FRvPack
{
	enum EClip { Idle, Graze, Walk, Run, Lie, CLIPS }; ///< Not everybody has all: see RV_PACK.
	enum EKind { Stag, Doe, Fawn, Horse, Donkey = Horse + 5, Ox = Donkey + 2, Cow, Pig = Cow + 2, Sheep = Pig + 3, Goat = Sheep + 3, Hen = Goat + 2, KINDS = Hen + 3 }; ///< Horses have five coats, donkeys two, and so on.
	static int32 KindOf(const rv::art::Deer& D)
	{
		static constexpr int32 First[] = {Stag, Horse, Donkey, Ox, Cow, Pig, Sheep, Goat, Hen, KINDS}; // In the order of art::Beast.
		const int32 b = int32(D.beast);
		return D.beast == rv::art::Beast::Deer ? (D.young ? Fawn : D.stag ? Stag : Doe) : First[b] + D.coat % (First[b + 1] - First[b]);
	}
	/** All bones of all frames, so that an animal costs little: the animations are only read once. */
	struct FClip { TArray<FTransform> Bones; int32 Frames = 0; };
	struct FSlot { UPoseableMeshComponent* Part; FVector At; bool bUsed = false; };
	FClip Clips[KINDS][CLIPS];
	int32 Bones[KINDS] = {};
	TArray<FSlot> Slots[KINDS];
	uint32 Frame = 0;
	bool bThere = false, bCarts = false, bFarm = false;
};
constexpr double RV_CLIP_RATE = 30;        ///< Frames a second of the pack.

/**
 * The hooves of the pack slide and sink, up to 17 cm a frame on a road, where everybody sees it. Here each hoof goes back as fast as the animal goes on, and stays on the road
 * meanwhile: thigh, shin and foot turn for that, as little as they can. Once, when the clip is read.
 * @param Metres Of one round of the legs. 0: it stands, and its hooves stay where they are.
 */
static void PlantHooves(FRvPack::FClip& Clip, const FReferenceSkeleton& Own, double Metres)
{
	const int32 Num = Own.GetNum(), N = Clip.Frames - 1; // The last frame is the first again.
	const double Pace = Metres * 100 / N;
	auto Whole = [&](TArray<FTransform> Bones) { for (int32 b = 1; b < Num; b++) Bones[b] = Bones[b] * Bones[Own.GetParentIndex(b)]; return Bones; };
	const TArray<FTransform> Rest = Whole(Own.GetRefBonePose());
	for (int32 Leg = 0; Leg < 4; Leg++)
	{
		int32 B[4];
		static const TCHAR* Parts[] = {TEXT("thigh"), TEXT("shin"), TEXT("foot"), TEXT("toe")};
		for (int32 k = 0; k < 4; k++) if ((B[k] = Own.FindBoneIndex(FName(*FString::Printf(TEXT("%s%s_%s"), Leg < 2 ? TEXT("front_") : TEXT(""), Parts[k], Leg % 2 ? TEXT("R") : TEXT("L"))))) == INDEX_NONE) return;
		const FVector Toe = Rest[B[3]].GetLocation(), Under = Rest[B[3]].InverseTransformPosition(FVector(Toe.X, Toe.Y + 3, 0));
		TArray<TArray<FTransform>> All;
		TArray<FVector> Sole;
		double Low = 1e9, High = -1e9;
		for (int32 f = 0; f < N; f++) { All.Add(Whole(TArray<FTransform>(&Clip.Bones[f * Num], Num))); Sole.Add(All[f][B[3]].TransformPosition(Under)); Low = FMath::Min(Low, Sole[f].Y); High = FMath::Max(High, Sole[f].Y); }
		/* When it passes its middle on the way back. */
		const double Middle = (Low + High) / 2, Half = Pace > 0 ? 0.75 * (High - Low) / Pace / 2 : N;
		double When = 0, Least = 1e9;
		for (int32 f = 0; f < N; f++) if (const double Y = Sole[f].Y, Next = Sole[(f + 1) % N].Y; Y >= Middle && Next < Middle && Sole[f].Z < Least) { Least = Sole[f].Z; When = f + (Y - Middle) / (Y - Next); }
		for (int32 f = 0; f < N; f++)
		{
			const double Since = FMath::Fmod(f - When + 1.5 * N, double(N)) - 0.5 * N, Share = 1 - FMath::SmoothStep(0.0, 1.0, (FMath::Abs(Since) - Half) / (0.12 * N));
			/* Along y and up. */
			FVector2D P[4], Q[4];
			for (int32 k = 0; k < 4; k++) { const FVector At = All[f][B[k]].GetLocation(); P[k] = Q[k] = FVector2D(At.Y, At.Z); }
			const FVector2D Goal = P[3] + FVector2D((Middle - Pace * Since - Sole[f].Y) * Share, FMath::Max(0.0, Sole[f].Z) * (1 - Share) - Sole[f].Z);
			double Turn[4] = {};
			for (int32 Try = 0; Try < 12 && !(Goal - Q[3]).IsNearlyZero(0.02); Try++)
			{
				/* The smallest turns of the three joints that bring the toe nearer. */
				const FVector2D Miss = Goal - Q[3];
				FVector2D J[3];
				double a = 30, b = 0, d = 30;
				for (int32 k = 0; k < 3; k++) { const FVector2D Arm = Q[3] - Q[k]; J[k] = FVector2D(-Arm.Y, Arm.X); a += J[k].X * J[k].X; b += J[k].X * J[k].Y; d += J[k].Y * J[k].Y; }
				const double Det = a * d - b * b;
				const FVector2D Pull((d * Miss.X - b * Miss.Y) / Det, (a * Miss.Y - b * Miss.X) / Det);
				double Sum = 0;
				for (int32 k = 0; k < 3; k++)
				{
					Turn[k] += FMath::Clamp(J[k] | Pull, -0.2, 0.2);
					Sum += Turn[k];
					Q[k + 1] = Q[k] + (P[k + 1] - P[k]).GetRotated(FMath::RadiansToDegrees(Sum));
				}
			}
			/* The hoof keeps its own slant. */
			FTransform Above = All[f][Own.GetParentIndex(B[0])];
			double Sum = 0;
			for (int32 k = 0; k < 4; k++)
			{
				Sum = k < 3 ? Sum + Turn[k] : 0;
				FTransform Now = All[f][B[k]];
				Now.SetRotation(FQuat(FVector::ForwardVector, Sum) * Now.GetRotation());
				Now.SetLocation(FVector(Now.GetLocation().X, Q[k].X, Q[k].Y));
				Clip.Bones[f * Num + B[k]] = Now.GetRelativeTransform(Above);
				Above = Now;
			}
		}
	}
	for (int32 b = 0; b < Num; b++) Clip.Bones[N * Num + b] = Clip.Bones[b];
}

/** Where each animal of the pack comes from, in the order of EKind: its skin, the animal whose movements it shares, and their names. Those that differ only in their coat or antlers have the same bones. */
static const struct FRvPackKind { const TCHAR* Folder; const TCHAR* Skin; const TCHAR* Moves; art::Beast Beast; const TCHAR* Graze = nullptr; bool bLies = false; } RV_PACK[FRvPack::KINDS] = {
	{TEXT("Forest"), TEXT("Deer_01"), TEXT("Deer_01_Anim_Deer"), art::Beast::Deer, TEXT("Gesture")}, {TEXT("Forest"), TEXT("Deer_Female_01"), TEXT("Deer_01_Anim_Deer"), art::Beast::Deer, TEXT("Gesture")}, {TEXT("Forest"), TEXT("Deer_Cub_01"), TEXT("Deer_Cub_01_Anim_Deer_Cub"), art::Beast::Deer, TEXT("Gesture")},
	{TEXT("Domestic"), TEXT("Horse_01"), TEXT("Horse_01_Anim_Horse"), art::Beast::Horse}, {TEXT("Domestic"), TEXT("Horse_02"), TEXT("Horse_01_Anim_Horse"), art::Beast::Horse}, {TEXT("Domestic"), TEXT("Horse_03"), TEXT("Horse_01_Anim_Horse"), art::Beast::Horse},
	{TEXT("Domestic"), TEXT("Horse_04"), TEXT("Horse_01_Anim_Horse"), art::Beast::Horse}, {TEXT("Domestic"), TEXT("Horse_05"), TEXT("Horse_01_Anim_Horse"), art::Beast::Horse}, {TEXT("Domestic"), TEXT("Donkey_01"), TEXT("Donkey_01_Anim_Donkey"), art::Beast::Donkey},
	{TEXT("Domestic"), TEXT("Donkey_02"), TEXT("Donkey_01_Anim_Donkey"), art::Beast::Donkey}, {TEXT("Savanna"), TEXT("Bull_01"), TEXT("Bull_01_Anim_Bull"), art::Beast::Ox},
	{TEXT("Domestic"), TEXT("Cow_01"), TEXT("Cow_01_Anim_Cow"), art::Beast::Cow, TEXT("Eat"), true}, {TEXT("Domestic"), TEXT("Cow_02"), TEXT("Cow_01_Anim_Cow"), art::Beast::Cow, TEXT("Eat"), true},
	{TEXT("Domestic"), TEXT("Pig_01"), TEXT("Pig_01_Anim_Pig"), art::Beast::Pig, TEXT("Eat"), true}, {TEXT("Domestic"), TEXT("Pig_02"), TEXT("Pig_01_Anim_Pig"), art::Beast::Pig, TEXT("Eat"), true}, {TEXT("Domestic"), TEXT("Pig_03"), TEXT("Pig_01_Anim_Pig"), art::Beast::Pig, TEXT("Eat"), true},
	{TEXT("Domestic"), TEXT("Sheep_01"), TEXT("Sheep_01_Anim_Sheep"), art::Beast::Sheep, TEXT("Eat")}, {TEXT("Domestic"), TEXT("Sheep_02"), TEXT("Sheep_01_Anim_Sheep"), art::Beast::Sheep, TEXT("Eat")}, {TEXT("Domestic"), TEXT("Sheep_03"), TEXT("Sheep_01_Anim_Sheep"), art::Beast::Sheep, TEXT("Eat")},
	{TEXT("Domestic"), TEXT("Goat_01"), TEXT("Goat_01_Anim_Goat"), art::Beast::Goat, TEXT("Gesture")}, {TEXT("Domestic"), TEXT("Goat_02"), TEXT("Goat_01_Anim_Goat"), art::Beast::Goat, TEXT("Gesture")},
	{TEXT("Domestic"), TEXT("Chicken_01"), TEXT("Chicken_01_Anim_Chicken"), art::Beast::Hen, TEXT("Eat")}, {TEXT("Domestic"), TEXT("Chicken_02"), TEXT("Chicken_01_Anim_Chicken"), art::Beast::Hen, TEXT("Eat")}, {TEXT("Domestic"), TEXT("Chicken_03"), TEXT("Chicken_01_Anim_Chicken"), art::Beast::Hen, TEXT("Eat")}};

/** Reads the skin and the movements of one of them. What it gives is the name of the file that is missing, or nothing. */
static FString ReadKind(FRvPack& Pack, TArray<TObjectPtr<USkeletalMesh>>& Skins, int32 k)
{
	const FRvPackKind& Kind = RV_PACK[k];
	const FString Name = FString(TEXT("SKM_")) + Kind.Skin;
	USkeletalMesh* Skin = LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/Animals/Skeletal_Meshes/%s_Animals/%s.%s"), Kind.Folder, *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Skin) return Name;
	Skins[k] = Skin;
	const FReferenceSkeleton& Own = Skin->GetRefSkeleton();
	const int32 Num = Pack.Bones[k] = Own.GetNum();
	bool bSame = k > 0 && !FCString::Strcmp(Kind.Moves, RV_PACK[k - 1].Moves) && Num == Pack.Bones[k - 1];
	for (int32 b = 0; b < Num && bSame; b++) bSame = Own.GetBoneName(b) == Skins[k - 1]->GetRefSkeleton().GetBoneName(b);
	if (bSame) { for (int32 c = 0; c < FRvPack::CLIPS; c++) Pack.Clips[k][c] = Pack.Clips[k - 1][c]; return {}; }
	const bool bFarm = Kind.Beast >= art::Beast::Cow, bPulls = !bFarm && Kind.Beast != art::Beast::Deer;
	const TCHAR* Names[FRvPack::CLIPS] = {TEXT("Idle"), Kind.Graze, bFarm ? nullptr : TEXT("Walk"), bFarm ? nullptr : TEXT("Run"), Kind.bLies ? TEXT("Lying") : nullptr};
	for (int32 c = 0; c < FRvPack::CLIPS; c++)
	{
		if (!Names[c]) continue;
		const FString Move = FString::Printf(TEXT("ANIM_%s_%s"), Kind.Moves, Names[c]);
		const UAnimSequence* From = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/Animals/Animations/%s_Animals/%s.%s"), Kind.Folder, *Move, *Move), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!From || !From->GetSkeleton()) return Move;
		FRvPack::FClip& Clip = Pack.Clips[k][c];
		Clip.Frames = FMath::Max(2, FMath::RoundToInt(From->GetPlayLength() * RV_CLIP_RATE) + 1);
		Clip.Bones.Reserve(Clip.Frames * Num);
		for (int32 f = 0; f < Clip.Frames; f++)
		{
			FTransform Root = FTransform::Identity;
			for (int32 b = 0; b < Num; b++)
			{
				FTransform Bone = Own.GetRefBonePose()[b];
				if (const int32 There = From->GetSkeleton()->GetReferenceSkeleton().FindBoneIndex(Own.GetBoneName(b)); There != INDEX_NONE)
					From->GetBoneTransform(Bone, FSkeletonPoseBoneIndex(There), FAnimExtractContext(FMath::Min(f / RV_CLIP_RATE, double(From->GetPlayLength())), false, FDeltaTimeRecord(), false), false);
				/* While the bull walks its root lies upside down, and the next bone turns back. Halfway between standing and walking its legs would fly around, so the root always lies as in the model. */
				if (bPulls && b == 0) { Root = Bone.GetRelativeTransform(Own.GetRefBonePose()[0]); Bone = Own.GetRefBonePose()[0]; }
				else if (bPulls && Own.GetParentIndex(b) == 0) Bone = Bone * Root;
				Clip.Bones.Add(Bone);
			}
		}
		if (bPulls && c != FRvPack::Idle) PlantHooves(Clip, Own, c == FRvPack::Walk ? art::PACK_BEASTS[int32(Kind.Beast)].walk : art::PACK_BEASTS[int32(Kind.Beast)].run);
		/* While cows and sheep graze, their front sinks 25 cm into the ground. The others stand well. */
		if (c == FRvPack::Graze && (Kind.Beast == art::Beast::Cow || Kind.Beast == art::Beast::Sheep)) PlantHooves(Clip, Own, 0);
	}
	return {};
}

bool ARvWorld::ReadPack()
{
	if (Pack) return Pack->bThere;
	Pack = MakeShared<FRvPack>();
	if (!RvHas(TEXT("Pack"))) return false;
	const double Start = FPlatformTime::Seconds();
	PackSkins.SetNum(FRvPack::KINDS);
	/* The deer, those before carts, and those on farms. When a file of one of these is missing, the others are still shown. */
	static const TCHAR* Who[] = {TEXT("deer"), TEXT("animals of carts"), TEXT("farm animals")};
	bool bHas[] = {true, RvHas(TEXT("PackCarts")), RvHas(TEXT("PackFarm"))};
	for (int32 k = 0; k < FRvPack::KINDS; k++)
	{
		const int32 w = k < FRvPack::Horse ? 0 : k < FRvPack::Cow ? 1 : 2;
		if (!bHas[w]) continue;
		const FString Missing = ReadKind(*Pack, PackSkins, k);
		if (Missing.IsEmpty()) continue;
		UE_LOG(LogTemp, Display, TEXT("Riverfold %s: our own, because %s of the pack is missing"), Who[w], *Missing);
		bHas[w] = false;
		if (!w) return false;
	}
	Pack->bThere = true; Pack->bCarts = bHas[1]; Pack->bFarm = bHas[2];
	UE_LOG(LogTemp, Display, TEXT("Riverfold deer: those of the pack%s%s, read in %.0f ms"), Pack->bCarts ? TEXT(", and its horses, donkeys and oxen before carts") : TEXT(""), Pack->bFarm ? TEXT(", and its farm animals") : TEXT(""), (FPlatformTime::Seconds() - Start) * 1000);
	return true;
}

bool ARvWorld::PackPulls() { return ReadPack() && Pack->bCarts; }
bool ARvWorld::PackFarm() { return ReadPack() && Pack->bFarm; }

/** Shows these animals of the pack and hides all others. */
void ARvWorld::ShowPack(const std::vector<art::Deer>& Deer)
{
	if (!Pack || !Pack->bThere) return;
	const double Start = FPlatformTime::Seconds();
	Pack->Frame++;
	for (auto& Slots : Pack->Slots) for (FRvPack::FSlot& S : Slots) S.bUsed = false;
	for (const art::Deer& D : Deer)
	{
		const bool bDeer = D.beast == art::Beast::Deer;
		const int32 k = FRvPack::KindOf(D);
		TArray<FRvPack::FSlot>& Slots = Pack->Slots[k];
		const FVector At(D.at.o.x, D.at.o.y, D.at.o.z);
		/* The one that stood there a moment ago, so that nobody gets the speed of another and is smeared. */
		int32 Mine = INDEX_NONE;
		double Near = 4;
		for (int32 i = 0; i < Slots.Num(); i++) if (const double Far = FVector::DistSquared(Slots[i].At, At); !Slots[i].bUsed && Far < Near) { Near = Far; Mine = i; }
		bool bNew = Mine == INDEX_NONE;
		if (bNew) for (int32 i = 0; i < Slots.Num() && Mine == INDEX_NONE; i++) if (!Slots[i].bUsed && !Slots[i].Part->IsVisible()) Mine = i;
		if (Mine == INDEX_NONE)
		{
			UPoseableMeshComponent* Made = NewObject<UPoseableMeshComponent>(this);
			Made->SetMobility(EComponentMobility::Movable);
			Made->SetupAttachment(RootComponent);
			Made->SetSkinnedAssetAndUpdate(PackSkins[k].Get(), true);
			Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Made->SetGenerateOverlapEvents(false);
			Made->SetVisibleInRayTracing(false);
			Made->PrimaryComponentTick.bStartWithTickEnabled = Made->bAutoActivate = false; // We move its bones ourselves. Whoever is activated ticks again.
			Made->RegisterComponent();
			PackParts.Add(Made);
			Mine = Slots.Add({Made, At});
		}
		FRvPack::FSlot& S = Slots[Mine];
		S.bUsed = true; S.At = At;
		/* The pack's fawn is as small as it is. Ours is a small doe. */
		const double Own = !bDeer ? 1 : k == FRvPack::Fawn ? 0.95 / 0.64 : 0.95, Size = D.size * Own, Walked = D.walked / Own;
		const FVector2D Way(D.at.x.x, D.at.x.y);
		const double Half = 0.35 * Size, Front = Land().Height(At.X + Way.X * Half, At.Y + Way.Y * Half), Back = Land().Height(At.X - Way.X * Half, At.Y - Way.Y * Half);
		/* The pack looks along y. An animal before a cart stands as the road does, which may be a bridge, and one of a farm as ours would. */
		S.Part->SetWorldTransform(!bDeer ? FTransform(FRotationMatrix::MakeFromYZ(FVector(D.at.x.x, D.at.x.y, D.at.x.z), FVector(D.at.z.x, D.at.z.y, D.at.z.z)).ToQuat(), At * 100, FVector(Size)) : FTransform(FRotationMatrix::MakeFromYZ(FVector(Way.X, Way.Y, (Front - Back) / (2 * Half)), FVector::UpVector).ToQuat(), FVector(At.X, At.Y, (Front + Back) / 2) * 100, FVector(Size)));
		if (!S.Part->IsVisible()) { S.Part->SetVisibility(true); bNew = true; }
		/* Far away it moves its legs in fewer frames, and nobody sees its shadow. */
		const double Far = FVector::Dist(At, ViewPoint);
		S.Part->SetCastShadow(!Showing.bCalm && Far < 400);
		const uint32 Every = (Far < 60 ? 1 : Far < 130 ? 2 : Far < 300 ? 4 : 8) * (Showing.bCalm ? 2 : 1);
		if ((!bNew && (Pack->Frame + Mine) % Every) || S.Part->BoneSpaceTransforms.Num() != Pack->Bones[k]) continue;
		/* Metres of one round of the legs, at size 1. */
		const art::PackBeast& Gait = art::PACK_BEASTS[int32(D.beast)];
		const double Step = !bDeer ? Gait.walk : k == FRvPack::Fawn ? 0.58 : 1.05, Leap = !bDeer ? Gait.run : k == FRvPack::Fawn ? 1.9 : 3.6;
		auto Put = [&](FRvPack::EClip Which, double Round, double Share) {
			if (Share <= 0) return;
			const FRvPack::FClip& Clip = Pack->Clips[k][Which];
			if (!Clip.Frames) return;
			const double Place = FMath::Frac(Round) * (Clip.Frames - 1);
			const int32 Num = Pack->Bones[k], f = FMath::Clamp(FMath::FloorToInt(Place), 0, Clip.Frames - 2);
			for (int32 b = 0; b < Num; b++)
			{
				FTransform Bone;
				Bone.Blend(Clip.Bones[f * Num + b], Clip.Bones[(f + 1) * Num + b], Place - f);
				if (Share < 1) { const FTransform Before = S.Part->BoneSpaceTransforms[b]; const FTransform Now = Bone; Bone.Blend(Before, Now, Share); }
				S.Part->BoneSpaceTransforms[b] = Bone;
			}
		};
		auto Seconds = [&](FRvPack::EClip Which) { return D.seconds * RV_CLIP_RATE / (Pack->Clips[k][Which].Frames - 1); };
		Put(FRvPack::Idle, Seconds(FRvPack::Idle), 1);
		Put(FRvPack::Graze, Seconds(FRvPack::Graze), D.graze);
		Put(FRvPack::Walk, Walked / Step, D.walks);
		Put(FRvPack::Run, Walked / Leap, D.runs);
		Put(FRvPack::Lie, Seconds(FRvPack::Lie), D.lies);
		S.Part->RefreshBoneTransforms(nullptr);
	}
	for (auto& Slots : Pack->Slots) for (FRvPack::FSlot& S : Slots) if (!S.bUsed && S.Part->IsVisible()) S.Part->SetVisibility(false);
	static const bool bSay = FParse::Param(FCommandLine::Get(), TEXT("RvDeer"));
	if (bSay && Pack->Frame % 60 == 0) UE_LOG(LogTemp, Display, TEXT("Riverfold deer: %d of the pack shown, %.3f ms"), int32(Deer.size()), (FPlatformTime::Seconds() - Start) * 1000);
}

/** For pictures: the deer nearest to a place, within 2 km. */
bool ARvWorld::FindDeer(const FVector2D& Near, FVector2D& Found) const
{
	const FRvReading May(*Shared);
	if (!May || !Moment || !Moment->Map || !Moment->Net) return false;
	const art::LifeLand Climate = art::LifeLand(FMath::Min(int32(Moment->Map->Choices().climate), 3));
	const int32 Cx = FMath::FloorToInt(Near.X / art::LIFE_CELL), Cy = FMath::FloorToInt(Near.Y / art::LIFE_CELL);
	for (int32 Ring = 0; Ring <= 15; Ring++) for (int32 Dy = -Ring; Dy <= Ring; Dy++) for (int32 Dx = -Ring; Dx <= Ring; Dx++)
		if (FMath::Max(FMath::Abs(Dx), FMath::Abs(Dy)) == Ring) for (const art::Herd& H : AnimalsOn(Shared, *Moment, FIntPoint(Cx + Dx, Cy + Dy), Climate, false))
			if (H.kind == art::Animal::Deer) { Found = FVector2D(H.middle.x, H.middle.y); return true; }
	return false;
}

/** Pictures of the nearest deer, with -RvShots -RvDeer: from close by while they graze and walk, then while something frightens them, and last from 90 m. */
void ARvPlayer::ShootDeer(float Delta)
{
	bShowPanels = false;
	const Vec2 H = World->Home();
	if (TestWait == 0 && Shot == 0 && !World->FindDeer(FVector2D(H.x, H.y), Shaping)) { UE_LOG(LogTemp, Error, TEXT("Riverfold deer: there is none within 2 km")); RvQuit(TEXT("the test is done")); return; }
	constexpr int32 CLOSE = 6, RUNS = 14, ALL = 15;
	/* The one that stands nearest to where they were. */
	FVector2D At = Shaping;
	if (World->DeerSeen.Num()) { World->DeerSeen.Sort([&](const FVector& A, const FVector& B) { return FVector2D::DistSquared(FVector2D(A.X, A.Y), Shaping) < FVector2D::DistSquared(FVector2D(B.X, B.Y), Shaping); }); At = Shaping = FVector2D(World->DeerSeen[0].X, World->DeerSeen[0].Y); }
	Focus = WantedFocus = FVector(At, 0);
	Distance = WantedDistance = Shot < CLOSE ? 9 : Shot < RUNS ? 14 : 90;
	Yaw = WantedYaw = 40; Pitch = WantedPitch = Shot < RUNS ? -12 : -35;
	FocusHeight = World->Surface(At.X, At.Y);
	PlaceCamera(0);
	World->bFrighten = Shot >= CLOSE && Shot < RUNS;
	TestWait += Delta;
	Settled = World->IsComplete() ? Settled + 1 : 0;
	const bool bMoves = Shot > 0 && Shot < RUNS; // A row of pictures shortly after each other.
	if (TestWait < 1000 && (bMoves ? TestWait > (Shot < CLOSE ? 1.5 : 0.15) : TestWait > RvEyeWait(4) && (Settled > 20 || TestWait > 12)))
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / FString::Printf(TEXT("%s%02d-deer.png"), *TestName, Shot + 1), false, false);
		TestWait = 1000;
	}
	if (TestWait > 1000.1) { TestWait = 0.001; Settled = 0; if (++Shot >= ALL) { Shot = ALL - 1; RvQuit(TEXT("the test is done")); } }
}

void ARvWorld::AddAnimals()
{
	Callers.clear();
	std::vector<art::Deer> Deer;
	const bool bPack = ReadPack();
	ON_SCOPE_EXIT {
		DeerSeen.Reset();
		for (const art::Deer& D : Deer) DeerSeen.Add(FVector(D.at.o.x, D.at.o.y, D.at.o.z));
		/* Behind the loading picture one of each kind stands in its near views, so that the graphics card has its programs before the first deer come. Not in the last view, which the player may see for a frame. */
		if (bPack && bHurry && FVector2D::Distance(FVector2D(ViewPoint.X, ViewPoint.Y), FVector2D(Home().x, Home().y)) < 100) for (int32 k = 0; k < FRvPack::KINDS; k++)
		{
			if (k >= FRvPack::Cow ? !Pack->bFarm : k >= FRvPack::Horse && !Pack->bCarts) continue;
			art::Deer& D = Deer.emplace_back();
			D.at.o = {Home().x + k % FRvPack::Cow * 3, Home().y + k / FRvPack::Cow * 3, 0}; D.stag = k == FRvPack::Stag; D.young = k == FRvPack::Fawn;
			D.beast = RV_PACK[k].Beast;
			if (D.beast != art::Beast::Deer) while (FRvPack::KindOf(D) != k) D.coat++;
		}
		Deer.insert(Deer.end(), Pullers.begin(), Pullers.end());
		Pullers.clear();
		ShowPack(Deer);
	};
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
	const double Reach = FMath::Min(Showing.Detail, 1.2), Above = FMath::Max(Reach, 0.85); ///< Gulls and pigeons are also seen from 300 m high at Low.
	const double ToDeer = SeenTo(art::Animal::Deer) * FMath::Min(Reach / 0.85, 1.0); ///< All of it from High up.
	const int32 RINGS = FMath::CeilToInt(ToDeer / art::LIFE_CELL);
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
	const double Seconds = View.seconds;
	const double Day = 1 - FMath::Clamp((Dark - 0.45) / 0.15, 0.0, 1.0); ///< Birds go to sleep softly.
	std::vector<art::Placement> Parts;

	/* Who could be seen. When they are too many, all distances shrink together until it fits, so that nobody vanishes at once. Herds of deer far behind the camera don't count, or those before it would be seen less far. */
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
			FSeen* S = Look(Own ? Own->Nerves.to : H.middle, H.radius, H.kind == art::Animal::Deer ? ToDeer : SeenTo(H.kind) * (H.kind == art::Animal::Gulls || H.kind == art::Animal::Pigeons ? Above : Reach), H.count);
			if (!S) continue;
			if (H.kind == art::Animal::Deer && MoreEyes.IsEmpty())
			{
				/* A herd and 20 m more, beside the widest picture: 60 degrees and a screen of 32 : 9. */
				const art::V3& At = Own ? Own->Nerves.to : H.middle;
				const FVector To = FVector(At.x, At.y, At.z) - ViewPoint;
				const double Off = To.Size();
				if (Off > 100 && (To | ViewWay) < Off * 0.60 - (H.radius + 20)) { Seen.Pop(EAllowShrinking::No); continue; }
			}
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
		if (bFrighten) ForDeer.push_back({{ViewPoint.X, ViewPoint.Y, ViewPoint.Z}, 30});
		auto Comes = [&](const FVector& P, double Deer, double Pigeon) { if (FVector2D::DistSquared(FVector2D(P.X, P.Y), Eye) < 400.0 * 400) { ForDeer.push_back({{P.X, P.Y, P.Z}, Deer}); ForPigeons.push_back({{P.X, P.Y, P.Z}, Pigeon}); } };
		for (const FRvTrainView& T : Moment->Fleet) if (T.Speed > 1) for (const FRvCarView& C : T.Cars) if (C.bShown) Comes(C.Front, 45, 8);
		for (const FRvRoadView& V : Moment->Wheels) if (V.Speed > 1 && V.Holds.Num()) Comes(V.Holds[0], 26, 4);
		for (const auto& [First, Last] : std::initializer_list<std::pair<int32, int32>>{{art::piece::BODY_GENT, art::piece::BODY_GIRL}, {art::piece::BODY_SUIT_A, art::piece::BODY_STRAW}, {art::piece::BODY_LONG, art::piece::BODY_SCARF}, {art::piece::BODY_CHEST, art::piece::BODY_HEAD - 1}, {art::piece::SOFT_GENT, art::piece::SOFT_GENT + art::piece::SOFT_KINDS - 1}})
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
		Own.Nerves.tame = bTame;
		art::Stir(H, Own.Nerves, bPigeons ? ForPigeons : ForDeer, Own.Seats, Seconds, bNight);
		art::PoseAnimals(H, View, Parts, &Own.Nerves, bPack && !bPigeons ? &Deer : nullptr);
	}
	for (const art::Placement& Q : Parts) if (Q.piece >= 0) Loose.Add(Q);
}
