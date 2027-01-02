#include "RvNear.h"
#include "RvEvening.h"
#include "rvart/fence.h"
#include "rvart/head.h"
#include "rvart/nook.h"
#include "rvart/panel.h"
#include "rvart/roadside.h"
#include "rvart/trouble.h"
#include "rvart/wait.h"
#include "rvart/wall.h"
#pragma push_macro("PI")
#undef PI
#include "rv/bays.h"
#include "rv/ring.h"
#include "rv/scenic.h"
#include "rv/walls.h"
#pragma pop_macro("PI")

using namespace rv;

const TCHAR* RvNearName(ERvNear What)
{
	static const TCHAR* Names[] = {TEXT("Sites"), TEXT("Works"), TEXT("Heads"), TEXT("Statues"), TEXT("Points"), TEXT("Banks"), TEXT("Goods"), TEXT("Feasts"), TEXT("Walls"), TEXT("Tolls"), TEXT("Rings"), TEXT("RoadSigns"), TEXT("WordSigns"), TEXT("LandPosts"), TEXT("Closed"), TEXT("Fences"), TEXT("Rocks"), TEXT("Verges"), TEXT("Ditches"), TEXT("TreeFeet"), TEXT("Slopes"), TEXT("Views"), TEXT("Greats"), TEXT("Paths"), TEXT("Stairs"), TEXT("Corners"), TEXT("Hedges"), TEXT("TrackSides")};
	static_assert(UE_ARRAY_COUNT(Names) == int32(ERvNear::COUNT));
	return Names[int32(What)];
}
bool RvHas(const TCHAR* Name) { return !FParse::Param(FCommandLine::Get(), *(FString(TEXT("RvNo")) + Name)); }
bool RvHas(ERvNear What)
{
	static const TArray<bool> All = [] { TArray<bool> A; for (int32 i = 0; i < int32(ERvNear::COUNT); i++) A.Add(RvHas(RvNearName(ERvNear(i)))); return A; }();
	return All[int32(What)];
}

/** Metres from which each kind is there. */
static double FarOf(ERvNear What)
{
	switch (What)
	{
		case ERvNear::Head: case ERvNear::Great: return 6000;
		case ERvNear::Wall: return 2500;
		case ERvNear::Ring: return 1800;
		case ERvNear::Site: case ERvNear::Works: case ERvNear::Land: return 1000;
		case ERvNear::Goods: case ERvNear::Feast: return 600;
		case ERvNear::Bank: return 380;
		case ERvNear::RoadSign: case ERvNear::Fence: case ERvNear::Rock: case ERvNear::Ditch: case ERvNear::Hedge: return 420; // M_Land paints wider strips where the hedges end.
		case ERvNear::Slope: case ERvNear::Path: case ERvNear::Stair: return 300;
		case ERvNear::Corner: return 260;
		case ERvNear::Foot: return 160;
		default: return 900;
	}
}

static uint32 Join(uint32 A, uint32 B) { return HashCombineFast(A, B * 2654435761u + 77); }
static uint32 Join(uint32 A, double Metres) { return Join(A, uint32(FMath::RoundToInt32(Metres * 20))); }
static FVector ToV(const Vec3& P) { return FVector(P.x, P.y, P.z); }
static art::V3 ToA(const Vec3& P) { return {P.x, P.y, P.z}; }

TSharedPtr<const FRvMore, ESPMode::ThreadSafe> TakeMore(const World& W, const FRvMore* Before)
{
	const Economy* E = W.Money();
	if (!E) return nullptr;
	RvTakePaints(*E);
	TSharedRef<FRvMore, ESPMode::ThreadSafe> M = MakeShared<FRvMore, ESPMode::ThreadSafe>();
	M->Lands = W.Bought();
	for (const auto& [Id, D] : W.Trouble().now) M->Troubles.push_back(D);
	const LayoutPtr Layout = W.Stops() ? W.Stops()->Plan() : nullptr;
	const int32 Year = E->Today().year;
	for (const auto& [Id, C] : E->companies)
	{
		if (!C.head.built) continue;
		FRvHeadView H;
		H.Company = uint8(Id); H.Size = C.head.size; H.Second = C.colours[1];
		H.P = FVector(C.head.x / 1000.0, C.head.y / 1000.0, C.head.z); H.Turn = C.head.turn;
		if (Layout) for (const auto& [Sid, S] : Layout->slabs) if (S.roof == H.Company) { H.bLanding = true; break; }
		/* A tower keeps the style of the year when it grew. Of a loaded game nobody knows that year any more. */
		const FRvHeadView* Old = Before ? Before->Heads.FindByPredicate([&](const FRvHeadView& O) { return O.Company == H.Company; }) : nullptr;
		H.Year = Old && Old->Size == H.Size ? Old->Year : Before ? Year : FMath::Min(Year, 1945);
		M->Heads.Add(H);
	}
	for (const auto& [Id, C] : E->companies) M->Names.Add(uint8(Id), UTF8_TO_TCHAR(C.name.c_str()));
	if (const Towns* All = W.Cities()) for (const auto& [Id, T] : All->list) if (const GreatWork& G = T.great; G.state == GreatWork::State::Building)
	{
		FRvGreatView V;
		V.Building = G.building; V.Part = G.Part(E->clock.day);
		for (int32 i = 0; i < 2; i++) { V.Kind[i] = G.kind[i]; V.Share[i] = G.need[i] > 0 ? double(G.got[i]) / G.need[i] : 0; }
		M->Greats.Add(V);
	}
	if (const Towns* All = W.Cities()) for (const auto& [Id, T] : All->list) if (!T.statues.empty()) { TArray<uint8>& List = M->Statues.Add(Id); for (uint8 C : T.statues) List.Add(C); }
	/* First arrivals. What was in the news before the picture began is over. */
	const uint64 Minute = uint64(60 / World::STEP);
	if (Before) { M->News = Before->News; for (const FRvFeastView& F : Before->Feasts) if (W.tick - F.Tick < Minute) M->Feasts.Add(F); }
	uint32 Newest = M->News;
	for (auto N = E->news.rbegin(); N != E->news.rend() && N->id > M->News; ++N)
	{
		Newest = FMath::Max(Newest, uint32(N->id));
		if (!Before || N->kind != NewsKind::FirstArrival || !W.Stops()) continue;
		for (const auto& [Id, S] : W.Stops()->all) if (S.x == N->x && S.y == N->y) { M->Feasts.Add({N->id, Id, S.company, W.tick}); break; }
	}
	M->News = Newest;
	for (const auto& [Id, S] : W.Signs()) if (!S.own || S.company == RvMe()) M->Signs.Add(S);
	if (W.Stops()) for (const auto& [Id, S] : W.Stops()->all)
	{
		if (S.waiting.packets.empty()) continue;
		TMap<uint8, int32> Sum;
		for (const Packet& P : S.waiting.packets) Sum.FindOrAdd(uint8(P.kind)) += P.amount;
		TArray<TPair<uint8, int32>>& List = M->Goods.FindOrAdd(Stations::PlaceOf(Id));
		for (const auto& [Kind, Amount] : Sum)
		{
			if (Amount <= 0) continue;
			TPair<uint8, int32>* Known = List.FindByPredicate([Kind](const TPair<uint8, int32>& P) { return P.Key == Kind; });
			if (Known) Known->Value += Amount; else List.Emplace(Kind, Amount);
		}
		/* Always in the same order, so that what waits keeps its place. */
		List.Sort([](const TPair<uint8, int32>& A, const TPair<uint8, int32>& B) { return A.Key < B.Key; });
	}
	if (Layout && M->Goods.Num())
	{
		for (const auto& [Station, List] : M->Goods)
		{
			FRvCrowd& C = M->Crowds.Add(Station);
			for (const auto& [Kind, Amount] : List) (art::Goods(SpecOf(Cargo(Kind)).look) == art::Goods::People ? C.People : C.Goods) += Amount;
		}
		TSet<uint32> Trucks; ///< Yards with bays for trucks.
		for (const auto& [Id, B] : Layout->berths) if (B.kind == StopKind::Truck && B.yard) Trucks.Add(B.yard);
		for (const auto& [Id, S] : Layout->slabs)
			if (FRvCrowd* C = M->Crowds.Find(S.station); C && C->People && !S.rig && !S.roof && (S.dock || S.field.size || (S.bays ? !Trucks.Contains(Id) && S.bays > 1 : S.Length() > 24))) C->Places.Add(Id);
		for (const auto& [Id, B] : Layout->berths)
			if (FRvCrowd* C = M->Crowds.Find(B.station); C && C->People && B.kind == StopKind::Bus && (!B.yard || B.Lay())) C->Places.Add(FRvCrowd::Stop(Id));
	}
	return M;
}

/** Of so many, those at place number Index: what is left over goes to the first ones. */
static int32 PartOf(int32 All, int32 Index, int32 Count) { return Index < 0 ? 0 : (All + Count - 1 - Index) / Count; }
int32 FRvCrowd::At(uint64 Place) const { return PartOf(art::CrowdOf(People), Places.Find(Place), FMath::Max(1, Places.Num())); }
int32 FRvCrowd::Most(uint64 Place) const { return PartOf(art::CROWD_MOST, Places.Find(Place), FMath::Max(1, Places.Num())); }

void FRvThing::Add(const art::Placement& P)
{
	if (P.piece < 0 || P.piece >= art::piece::COUNT || LevelOf(P.piece) > Level) return;
	Where.FindOrAdd(P.piece).Add(PlaceOf(P));
	Tint.FindOrAdd(P.piece).Append({float(P.tint.x), float(P.tint.y), float(P.tint.z)});
}

namespace {

art::V3 CargoColour(Cargo Kind)
{
	/* Our own colours. */
	switch (Kind)
	{
		case Cargo::Coal: return {0.03, 0.03, 0.035};
		case Cargo::IronOre: return {0.30, 0.10, 0.05};
		case Cargo::CopperOre: return {0.10, 0.26, 0.19};
		case Cargo::Stone: return {0.42, 0.40, 0.36};
		case Cargo::Grain: return {0.72, 0.48, 0.13};
		case Cargo::Fruit: return {0.75, 0.24, 0.05};
		case Cargo::Food: case Cargo::Jam: return {0.55, 0.12, 0.08};
		case Cargo::Goods: return {0.55, 0.36, 0.16};
		case Cargo::Paper: return {0.85, 0.82, 0.72};
		case Cargo::Steel: return {0.34, 0.37, 0.40};
		case Cargo::Copper: return {0.62, 0.25, 0.10};
		case Cargo::Chemicals: return {0.10, 0.33, 0.30};
		case Cargo::Oil: return {0.08, 0.08, 0.09};
		case Cargo::Moonberries: return {0.20, 0.12, 0.50};
		default: return {0.62, 0.42, 0.22};
	}
}

/** Works out what is near, and makes what is new or has changed. */
struct FFinder
{
	const Terrain& Land;
	const FRvNearAsk& Ask;
	const FRvMoment& Now;
	const FRvMore& More;
	FRvNearFound Out;
	TSet<uint64> Seen;
	const double Began = FPlatformTime::Seconds();
	const uint32 Paints = RvPaintTurn();
	struct FSlabAt { const Slab* S; Vec2 M; double Length; };
	TArray<FSlabAt> Slabs;                             ///< Platforms and docks, with their middle.
	bool bLines = true;                                ///< Whether roads, tracks or canals are near the bank that is being made.
	const Vec2 Low, High;                              ///< The square with the farthest distance around the camera.

	FFinder(const Terrain& InLand, const FRvNearAsk& InAsk) : Land(InLand), Ask(InAsk), Now(*InAsk.Now), More(*InAsk.Now->More)
	{
		if (Now.Layout) for (const auto& [Id, S] : Now.Layout->slabs) { const double L = S.Length(); const Vec3 M = S.At(L / 2); Slabs.Add({&S, {M.x, M.y}, L}); }
	}
	double Away(double X, double Y) const { return FVector::Dist(FVector(X, Y, Land.Height(X, Y)), Ask.Eye); }
	/** A thing to fill in, or nothing when it is too far away or still the same. */
	FRvThingPtr Want(ERvNear What, uint64 Id, const FVector& P, uint32 State, double Size = 0)
	{
		if (!RvHas(What) || (What == ERvNear::Slope && Ask.bNoSlopes)) return nullptr;
		State = Join(State, Paints); // Most of them show a colour of a company.
		const uint64 Key = uint64(What) << 56 | Id;
		const TPair<uint32, uint8>* Have = Ask.Have.Find(Key);
		const double Far = FMath::Max(0.0, FVector::Dist(P, Ask.Eye) - Size) / Ask.Reach;
		/* A little further than where it came, so that it does not come and go at the border. */
		if (Far > FarOf(What) * (Have ? 1.12 : 1)) return nullptr;
		/* What is only seen from close by has all its pieces at once. Else it would be made again a moment later. */
		uint8 Level = FarOf(What) < 450 ? 3 : 1;
		if (Level < 3) for (const double Reach : {1300.0, 330.0}) if (Far < Reach * (Have && Have->Value > Level ? 1.15 : 1)) Level++; else break;
		Seen.Add(Key);
		if (Have && Have->Key == State && Have->Value == Level) return nullptr;
		/* At least one in each look, so there is always progress. */
		if (Ask.Most > 0 && Out.Fresh.Num() && FPlatformTime::Seconds() - Began > Ask.Most) { Out.bMore = true; return nullptr; }
		FRvThingPtr T = MakeShared<FRvThing, ESPMode::ThreadSafe>();
		T->Key = Key; T->State = State; T->What = What; T->Level = Level; T->Middle = P; T->Seed = Id;
		Out.Fresh.Add(T);
		return T;
	}
	void Body(FRvThing& T, const art::Shape& S) const
	{
		if (S.triangles.empty()) return;
		FRvMesh Mesh;
		AddShape(Mesh, S, T.Middle * 100);
		T.Body = FRvGpuMesh::Make(Mesh, nullptr);
	}
	template <class L> void Look(FRvThing& T, const L& Look) const
	{
		T.Add(Look.still);
		for (const art::Mover& M : Look.moving) T.Moving.Add(M);
		art::LampsOf(Look.still, Look.marks, T.Lights);
	}
	std::function<double(double, double)> Seen_(const art::Frame& F) const { return [this, F](double X, double Y) { const art::V3 Q = F.At({X, Y, 0}); return Land.Height(Q.x, Q.y) - F.o.z; }; }

	std::vector<uint32_t> Edges(double Far) const { const double R = Far * Ask.Reach; return Now.Net->Near(Ask.Eye.X - R, Ask.Eye.Y - R, Ask.Eye.X + R, Ask.Eye.Y + R); }

	/* ---- Buildings that are not finished yet. ---- */
	void Sites()
	{
		if (!Now.Homes) return;
		const double R = FarOf(ERvNear::Site) * Ask.Reach;
		for (const BuildingPtr& H : Now.Homes->Near({Ask.Eye.X - R, Ask.Eye.Y - R}, {Ask.Eye.X + R, Ask.Eye.Y + R}))
		{
			const Building& B = *H;
			const BuildStep Step = StepOf(B, Now.Day);
			if (Step == BuildStep::Finished) continue;
			if (B.great != GreatStep::None) continue; // See Greats.
			if (B.kind == BuildingKind::Square || B.kind == BuildingKind::Park || B.kind == BuildingKind::Stadium) continue;
			/* How far this step is: the rules say only which one it is. */
			int32 First = Now.Day, Last = Now.Day + 1;
			while (First > B.started && StepOf(B, First - 1) == Step) First--;
			while (Last < Now.Day + rv::BUILD_DAYS && StepOf(B, Last) == Step) Last++;
			const double Part = double(Now.Day - First) / FMath::Max(1, Last - First);
			const int32 Stage = int32(Step) * 3 + art::StageOf(Part);
			FRvThingPtr T = Want(ERvNear::Site, B.id, ToV(B.p), Join(Stage, uint32(B.floors)), FMath::Max(B.width, B.depth) / 2);
			if (!T) continue;
			art::TownArt House = RvTownArt(Land, *Now.Net, B, Now.Towns.get());
			House.clime = RvClimeOf(Now.Map.get()); House.halls = true; House.dry = House.clime != art::Clime::Hot || RvDryAt(Land, B.p.XY()); // So that the walls grow where those of the finished building will stand.
			art::BuildSiteArt Art = art::SiteOf(House);
			Art.step = art::BuildSiteArt::Step(Step);
			Art.part = Part;
			Art.back = 3;
			const art::SiteLook Site = art::BuildSite(Art);
			Look(*T, Site);
			T->Crew = Site.crew;
		}
	}

	/* ---- Great works of towns: the marked plot, the building site, and what is finished. ---- */
	void Greats()
	{
		if (!Now.Homes) return;
		FRvNearMemory Own, &M = Ask.Memory ? *Ask.Memory : Own;
		if (M.Homes != Now.Homes)
		{
			M.Homes = Now.Homes; M.Great.clear();
			for (const auto& [Cell, List] : Now.Homes->Cells()) for (const BuildingPtr& B : *List) if (B->great != GreatStep::None) M.Great.push_back(B);
		}
		for (const BuildingPtr& H : M.Great)
		{
			const Building& B = *H;
			const int32 Step = int32(B.great) - int32(GreatStep::Fence);
			const FRvGreatView* Work = More.Greats.FindByPredicate([&](const FRvGreatView& V) { return V.Building == B.id; });
			const FString* Name = B.great == GreatStep::Finished ? More.Names.Find(B.kept) : nullptr;
			const double Part = Work ? Work->Part : 0;
			uint32 State = Join(Join(uint32(B.great), uint32(art::GreatStage(Step, Part) + 1)), Name ? GetTypeHash(*Name) : 0u);
			if (Work && Step == 0) for (const double Share : Work->Share) State = Join(State, uint32(art::HeapsOf(Share)));
			FRvThingPtr T = Want(ERvNear::Great, B.id, ToV(B.p), State, FMath::Max(B.width, B.depth) / 2);
			if (!T) continue;
			art::GreatArt Art = RvGreatArt(Land, B, Now.Map.get(), Now.Date.year);
			Art.step = Step; Art.part = Part; Art.company = RvPaint(B.kept);
			if (Work) for (int32 i = 0; i < 2; i++) if (const Cargo Kind = Work->Kind[i]; Kind != NOTHING) Art.goods[i] = {art::Goods(SpecOf(Kind).look), CargoColour(Kind), Work->Share[i], true};
			art::SiteLook Site = art::BuildGreat(Art);
			if (B.great == GreatStep::Finished)
			{
				/* Paving over the lawn, from its steps to the pavement. */
				const double Room = RvTownArt(Land, *Now.Net, B, nullptr).front + 0.2;
				const int32 Many = FMath::CeilToInt32(Room / 3);
				for (int32 i = 0; i < Many && Room > 0.5; i++)
				{
					const double X0 = B.depth / 2 + Room * i / Many, X1 = B.depth / 2 + Room * (i + 1) / Many, Z0 = Art.ground(X0, 0), Z1 = Art.ground(X1, 0);
					Site.still.push_back({art::piece::GREAT_GROUND + art::WorldOf(Art.clime, Art.dry), Art.frame.Moved({(X0 + X1) / 2, 0, (Z0 + Z1) / 2 + 0.05 + 0.005 * (i % 2)}).Tipped(-std::atan2(Z1 - Z0, X1 - X0)), 1, {1, 1, 1}, {(X1 - X0 + 0.1) / 10, Art.kind == art::Great::Park || Art.kind == art::Great::Garden ? 0.5 : 0.8, 1}});
				}
			}
			if (!Name) std::erase_if(Site.still, [](const art::Placement& P) { return P.piece == art::piece::WORD_SIGN; });
			else
			{
				const art::Frame Board = art::GreatBoard(Art);
				const art::V3 Q = Board.At({0.07, 0, 1.6});
				T->Words.Add({*Name, FVector(Q.x, Q.y, Q.z), FVector(Board.x.x, Board.x.y, 0), 2.2, Name->Len() > 22 ? 0.26 : 0.36});
			}
			Look(*T, Site);
			T->Crew = Site.crew;
		}
	}

	/* ---- Streets that are dug up. ---- */
	void Works()
	{
		if (!Now.Lanes || Now.Lanes->net != Now.Net) return;
		for (const auto& [Id, Until] : Now.Lanes->streets->works)
		{
			const Edge* E = Now.Net->GetEdge(Id);
			const Street* S = Now.Lanes->Of(Id);
			if (!E || !S || uint64(Until) <= Now.Tick) continue;
			FRvThingPtr T = Want(ERvNear::Works, Id, ToV(E->At(E->Length() / 2)), 1, E->Length() / 2);
			if (!T) continue;
			const RoadSpec& Spec = SpecOf(E->road);
			art::RoadWorksArt Art;
			Art.along = [E](double At) { const double On = FMath::Clamp(At, 0.0, E->Length()); return FrameAt(E->At(On), E->path.Direction(On)); };
			Art.from = S->from + 1; Art.to = S->to - 1;
			Art.half = Spec.half; Art.kerb = Spec.kerb;
			Art.year = Now.Date.year; Art.seed = Id;
			const art::RoadWorksLook Dug = art::BuildRoadWorks(Art);
			Look(*T, Dug);
			Body(*T, Dug.surface);
			T->Crew = Dug.crew;
			T->Machines.machines = Dug.machines;
		}
	}

	void Heads()
	{
		for (const FRvHeadView& H : More.Heads)
		{
			FRvThingPtr T = Want(ERvNear::Head, H.Company, H.P, Join(H.Size * 2 + H.bLanding, uint32(H.Year < 1955)), Headquarters::HALF);
			if (!T) continue;
			art::HeadArt Art;
			Art.size = H.Size; Art.seed = H.Company; Art.landing = H.bLanding; Art.year = H.Year;
			if (RvStreetWorlds()) { Art.clime = RvClimeOf(Now.Map.get()); Art.dry = RvDryAt(Land, {H.P.X, H.P.Y}); }
			Art.frame.o = {H.P.X, H.P.Y, H.P.Z};
			Art.frame = Art.frame.Turned(H.Turn);
			Art.colours[0] = RvPaint(H.Company);
			Art.ground = Seen_(Art.frame);
			double Lowest = 0;
			for (double X : {-13.0, 0.0, 13.0}) for (double Y : {-13.0, 0.0, 13.0}) Lowest = FMath::Min(Lowest, Art.ground(X, Y));
			Art.base = 0.5 - Lowest;
			Look(*T, art::BuildHead(Art));
		}
	}

	/** Statues stand on the square nearest to the middle of the town. */
	void Statues()
	{
		if (!Now.Homes || !Now.Towns) return;
		for (const auto& [Town, All] : More.Statues)
		{
			const TownSpot* Spot = nullptr;
			for (const TownSpot& S : *Now.Towns) if (S.id == Town) Spot = &S;
			if (!Spot || Away(Spot->centre.x, Spot->centre.y) > (FarOf(ERvNear::Statue) * 1.12 + 260) * Ask.Reach) continue;
			BuildingPtr Best;
			double Least = 1e9;
			for (const BuildingPtr& B : Now.Homes->Near(Spot->centre - Vec2(250, 250), Spot->centre + Vec2(250, 250)))
				if (const double D = (B->p.XY() - Spot->centre).Length(); B->town == Town && B->kind == BuildingKind::Square && B->great == GreatStep::None && D < Least) { Least = D; Best = B; }
			if (!Best) continue;
			uint32 State = Best->id;
			for (uint8 C : All) State = Join(State, uint32(C));
			FRvThingPtr T = Want(ERvNear::Statue, Town, ToV(Best->p), State, 10);
			if (!T) continue;
			const double Room = FMath::Min(Best->width, Best->depth) / 2;
			int32 i = 0;
			for (art::Frame F : art::StatuePlaces(FrameAt(Best->p, Best->Front()), Room >= 10 ? 7.5 : FMath::Max(3.6, Room - 2.5), All.Num()))
			{
				F.o.z = Land.Height(F.o.x, F.o.y);
				T->Add(art::BuildStatue(F, RvPaint(All[i]), RvVaried() ? RvClimeOf(Now.Map.get()) : art::Clime::Mild, RvDryAt(Land, Best->p.XY())));
				i++;
			}
		}
	}

	void Waypoint(uint32 Id, uint8 Company, const std::string& Name, uint32 EdgeId, double S)
	{
		const Edge* E = Now.Net->GetEdge(EdgeId);
		if (!E) return;
		const bool bRails = E->kind == Kind::Track;
		const double At = FMath::Clamp(S, 0.0, E->Length());
		Vec3 P = E->At(At);
		const FString Text = UTF8_TO_TCHAR(Name.c_str());
		FRvThingPtr T = Want(ERvNear::Point, uint64(bRails) << 40 | Id, ToV(P), Join(GetTypeHash(Text), P.x + P.y * 3 + P.z * 7));
		if (!T) return;
		const Vec2 Way = E->path.Direction(At);
		art::Frame F;
		if (bRails) { P.z += RAIL_TOP; F = FrameAt(P, Way); }
		else
		{
			/* Its y leads away from the road, on the side of the kerb. The board can be read from both sides. */
			const double Kerb = Now.Lanes ? Now.Lanes->Kerb() : 1;
			const Vec2 Side = Way.Left() * (Kerb * SpecOf(E->road).half);
			F = FrameAt({P.x + Side.x, P.y + Side.y, P.z}, Way * Kerb);
		}
		const std::vector<art::Placement> All = art::BuildWaypoint(F, bRails, RvPaint(Company));
		T->Add(All);
		if (All.empty()) return;
		const art::Frame& Board = All[0].frame;
		for (const double Front : {1.0, -1.0})
		{
			const art::V3 Q = Board.At(art::WAY_BOARD_AT + art::V3{0.045 * Front, 0, 0});
			T->Words.Add({Text, FVector(Q.x, Q.y, Q.z), FVector(Board.x.x, Board.x.y, 0) * Front, 1.8, 0.34});
		}
	}
	void Points()
	{
		if (Now.Rails) for (const auto& [Id, W] : Now.Rails->waypoints) Waypoint(Id, W.company, W.name, W.edge, W.s);
		if (Now.Lanes) for (const auto& [Id, W] : Now.Lanes->streets->points) Waypoint(Id, W.company, W.name, W.edge, W.s);
	}

	/* ---- What waits on the platforms, and feasts. ---- */
	/** Platforms of a station where goods can stand. */
	TArray<const Slab*> PlatformsOf(uint32 Station) const
	{
		TArray<const Slab*> List;
		for (const auto& [Id, S] : Now.Layout->slabs) if (S.station == Station && !S.bays && !S.dock && !S.rig && !S.field.size && !S.roof && S.Length() > 24) List.Add(&S);
		return List;
	}
	static void Waiting(FRvThing& T, const art::WaitArt& Room, const std::vector<art::Waiting>& All)
	{
		for (const art::Placement& P : art::BuildWaiting(Room, All)) if (P.piece >= art::piece::WAITER_A && P.piece <= art::piece::WAITER_D) T.People.push_back(P); else T.Add(P);
	}
	void Goods()
	{
		if (!Now.Layout) return;
		for (const auto& [Station, List] : More.Goods)
		{
			const TArray<const Slab*> Platforms = PlatformsOf(Station);
			/* -RvNoBayWaits: nobody and nothing waits in yards with bays, as until version 45. */
			static const bool bYards = RvHas(TEXT("BayWaits"));
			TArray<TPair<const Slab*, art::BayYardArt>> Yards;
			if (bYards) for (const auto& [Id, S] : Now.Layout->slabs)
			{
				art::BayYardArt Art;
				if (S.station == Station && S.bays && !S.dock && !S.field.size && RvBaysOf(Land, Now, S, Art)) Yards.Emplace(&S, MoveTemp(Art));
			}
			/* Goods wait on platforms and at trucks: each kind is spread over its places. */
			int32 Places = Platforms.Num();
			for (const auto& [S, Art] : Yards) Places += Art.truck;
			Places = FMath::Max(1, Places);
			/* People have their places for the most that can be there. How many of them are drawn is asked in each frame, so that nothing is made again when one of them comes. */
			const FRvCrowd* Crowd = More.Crowds.Find(Station);
			auto Gather = [&, Station = Station](FRvThing& T, uint64 Place) { T.Station = Station; T.Place = Place; };
			for (const auto& [S, Art] : Yards)
			{
				const int32 Bays = FMath::Clamp(Art.bays, 2, 10);
				TArray<std::vector<art::Waiting>> All;
				All.SetNum(Bays);
				uint32 State = Join(uint32(Bays), Art.corner.o.x + Art.corner.o.y * 3);
				for (const TPair<uint8, int32>& P : List)
				{
					const Cargo Kind = Cargo(P.Key);
					const art::Goods Look = art::Goods(SpecOf(Kind).look);
					if (!Art.truck || Look == art::Goods::People) continue;
					const int32 Here = FMath::DivideAndRoundUp(P.Value, Places);
					for (int32 i = 0; i < Bays; i++)
					{
						const int32 Units = art::UnitsOf((Here + Bays - 1 - i) / Bays); // What is left over waits at the first bays.
						All[i].push_back({Look, CargoColour(Kind), Units});
						State = Join(State, uint32(P.Key) * 100 + Units);
					}
				}
				const int32 Most = Crowd && !Art.truck ? FMath::DivideAndRoundUp(Crowd->Most(S->id), Bays) : 0;
				if (Most) for (int32 i = 0; i < Bays; i++) All[i].push_back({art::Goods::People, art::V3(1, 1, 1), Most});
				State = Join(State, uint32(Most));
				const art::V3 Middle = Art.corner.At({20, art::BayYardLong(Bays, Art.tram) / 2, 0});
				const art::Folk Folk = RvFolkAt(Now, {Middle.x, Middle.y});
				FRvThingPtr T = Want(ERvNear::Goods, S->id, ToV({Middle.x, Middle.y, Middle.z}), Join(State, uint32(Folk)), 30);
				if (!T) continue;
				T->Folk = Folk;
				const std::vector<art::WaitArt> Rooms = art::WaitOnBays(Art);
				std::vector<std::vector<art::Placement>> Rows(Bays);
				for (int32 i = 0; i < Bays; i++) { Waiting(*T, Rooms[i], All[i]); Rows[i].swap(T->People); }
				T->People = art::InTurn(Rows);
				Gather(*T, S->id);
			}
			for (const Slab* S : Platforms)
			{
				std::vector<art::Waiting> All;
				uint32 State = Join(uint32(S->line.size()), S->z);
				for (const TPair<uint8, int32>& P : List)
				{
					const Cargo Kind = Cargo(P.Key);
					const art::Goods Look = art::Goods(SpecOf(Kind).look);
					if (Look == art::Goods::People) continue;
					const int32 Units = art::UnitsOf(FMath::DivideAndRoundUp(P.Value, Places));
					All.push_back({Look, CargoColour(Kind), Units});
					State = Join(State, uint32(P.Key) * 100 + Units);
				}
				if (const int32 Most = Crowd ? Crowd->Most(S->id) : 0) { All.push_back({art::Goods::People, art::V3(1, 1, 1), Most}); State = Join(State, uint32(Most)); }
				const art::Folk Folk = RvFolkAt(Now, S->At(S->Length() / 2).XY());
				FRvThingPtr T = Want(ERvNear::Goods, S->id, ToV(S->At(S->Length() / 2)), Join(State, uint32(Folk)), S->Length() / 2);
				if (!T) continue;
				T->Folk = Folk;
				Waiting(*T, art::WaitOn(RvPlatformOf(Land, *S, RvPaint(1), Now.Map.get())), All);
				Gather(*T, S->id);
			}
			/* On the quay of a harbour, and at an airport: only people. -RvNoCrowds: nobody there, as until version 48. */
			static const bool bCrowds = RvHas(TEXT("Crowds"));
			if (Crowd && bCrowds) for (const uint64 Place : Crowd->Places)
			{
				const auto Found = Now.Layout->slabs.find(uint32(Place));
				if (Place >> 32 || Found == Now.Layout->slabs.end() || (!Found->second.dock && !Found->second.field.size)) continue;
				const Slab& S = Found->second;
				const Vec3 M = S.At(S.Length() / 2);
				const art::Folk Folk = RvFolkAt(Now, M.XY());
				FRvThingPtr T = Want(ERvNear::Goods, S.id, ToV(M), Join(Join(uint32(S.line.size()), S.z), uint32(Folk)), S.Length() / 2);
				if (!T) continue;
				T->Folk = Folk;
				T->People = RvPortCrowd(Land, S, Now);
				Gather(*T, S.id);
			}
		}
	}
	void Feasts()
	{
		if (!Now.Layout) return;
		for (const FRvFeastView& F : More.Feasts)
		{
			art::FeastArt Art;
			Art.company = RvPaint(F.Company); Art.seed = F.Id;
			const TArray<const Slab*> Platforms = PlatformsOf(F.Station);
			FVector Middle;
			if (Platforms.Num())
			{
				const Slab& S = *Platforms[0];
				const art::PlatformSite Site = RvPlatformOf(Land, S, Art.company, Now.Map.get());
				const art::WaitArt Free = art::WaitOn(Site);
				const double Long = Site.length, Half = S.width / 2;
				/* The feast looks at the track: to the right of the platform, or else to the left. */
				const bool bRight = Site.right;
				Art.along = [Site, Long, Half, bRight](double At) { return bRight ? Site.along(Long - At).Moved({Half, 0, 0}).Turned(UE_DOUBLE_PI) : Site.along(At).Moved({-Half, 0, 0}); };
				Art.from = FMath::Max(4.0, Long / 2 - 25); Art.to = FMath::Min(Long - 4, Long / 2 + 25); Art.depth = S.width;
				Art.taken = [Free, Long, Half, bRight](double At, double X) { return Free.taken && Free.taken(bRight ? Long - At : At, bRight ? Half - X : X - Half, 0.35); };
				Middle = ToV(S.At(Long / 2));
			}
			else
			{
				const Berth* Stop = nullptr;
				for (const auto& [Id, B] : Now.Layout->berths) if (B.station == F.Station && !B.yard && (B.kind == StopKind::Bus || B.kind == StopKind::Truck)) { Stop = &B; break; }
				art::StopArt At;
				if (!Stop || !Now.Lanes || Now.Lanes->net != Now.Net || !StopArtOf(*Now.Net, *Now.Lanes, *Stop, Now.Date.year, At)) continue;
				/* On the pavement behind the stop, so that its shelter stays free. */
				Art.along = [Way = At.along, Kerb = At.kerb](double S) { return Way(S).Moved({0, 0, Kerb}); };
				Art.from = At.length / 2 + 2; Art.to = Art.from + 16; Art.depth = At.pavement;
				const art::V3 P = Art.along(Art.from + 8).o;
				Middle = FVector(P.x, P.y, P.z);
			}
			FRvThingPtr T = Want(ERvNear::Feast, F.Id, Middle, 1);
			if (!T) continue;
			const art::SiteLook Party = art::BuildFeast(Art);
			Look(*T, Party);
			T->Crew = Party.crew; T->Feast = Art; T->FeastTick = F.Tick;
		}
	}

	/* ---- Walls and steps. ---- */
	void Walls()
	{
		if (!More.Lands) return;
		constexpr int32 PART = 20;                     ///< Points: about 60 m.
		for (const auto& [Id, W] : More.Lands->walls)
		{
			if (!W || W->line.size() < 2) continue;
			const Vec2 Mid = W->line[W->line.size() / 2];
			if (Away(Mid.x, Mid.y) > (FarOf(ERvNear::Wall) * 1.12 + W->line.size() * 1.5) * Ask.Reach) continue;
			const std::vector<WallFace> Faces = FacesOf(Land, *W);
			for (int32 First = 0; First + 1 < int32(Faces.size()); First += PART)
			{
				const int32 Last = FMath::Min(First + PART, int32(Faces.size()) - 1), Half = (First + Last) / 2;
				uint32 State = Join(W->steps, uint32(Last));
				for (int32 i = First; i <= Last; i++) { State = Join(State, Faces[i].top); State = Join(State, Faces[i].foot); }
				FRvThingPtr T = Want(ERvNear::Wall, uint64(Id) << 16 | uint32(First / PART), FVector(Faces[Half].p.x, Faces[Half].p.y, Faces[Half].top), State, 30);
				if (!T) continue;
				art::WallArt Art;
				for (int32 i = First; i <= Last; i++) { const WallFace& F = Faces[i]; Art.points.push_back({F.p.x, F.p.y, F.out.x, F.out.y, F.top, F.foot, F.run, F.seen}); }
				Art.steps = W->steps;
				Art.seed = uint64(Id) * 64 + First / PART;
				Art.busy = NearTown(Faces[Half].p);
				Art.accent = RvPaint(W->company);
				const Hit Track = Now.Net->Nearest(Faces[Half].p, 9, Kind::Track);
				Art.rail = !Now.Net->GetEdge(Track.edge);
				Art.water = [this](double X, double Y) { const double Z = Land.Water(X, Y); return Z == Terrain::NO_WATER ? -1e9 : Z; };
				Body(*T, art::WallBody(Art));
				Look(*T, art::BuildWall(Art));
			}
		}
	}
	/** 1 in a town, 0 from 600 m outside it. */
	double NearTown(Vec2 P) const
	{
		double Best = 0;
		if (Now.Towns) for (const TownSpot& S : *Now.Towns) Best = FMath::Max(Best, 1 - ((P - S.centre).Length() - FMath::Max(150.0, S.radius)) / 600);
		return FMath::Clamp(Best, 0.0, 1.0);
	}

	/* ---- Tolls, roundabouts and road signs. ---- */
	/** The edge of the asphalt where who drives this way keeps, x back to who comes. S in the direction of travel. */
	art::Frame Beside(Way To, double S) const
	{
		const Edge& E = Now.Lanes->Get(To.edge);
		const double At = FMath::Clamp(Now.Lanes->OnEdge(To, S), 0.0, E.Length());
		const Vec2 D = E.path.Direction(At) * (To.forward ? 1.0 : -1.0), P = E.path.At(At) + D.Left() * (Now.Lanes->Kerb() * SpecOf(E.road).half);
		return FrameAt({P.x, P.y, E.Z(At)}, D * -1);
	}
	void Roads()
	{
		if (!Now.Lanes || Now.Lanes->net != Now.Net) return;
		const Lanes& L = *Now.Lanes;
		/* Unreal counts y to the right and the models count it to the left. So here their left is the right of the game. */
		const bool bLeft = !L.streets->left_hand;
		TSet<uint64> Lights;                           ///< Ways that end at traffic lights.
		if (Now.Arms) for (int32 i = 0; i < FMath::Min(int32(Now.Arms->size()), Now.Lamps.Num()); i++) if (Now.Lamps[i]) Lights.Add(uint64((*Now.Arms)[i].edge) << 1 | uint64((*Now.Arms)[i].forward));
		TSet<uint32> Done;
		for (const uint32 Id : Edges(FarOf(ERvNear::Ring)))
		{
			const Edge* E = Now.Net->GetEdge(Id);
			const Street* S = L.Of(Id);
			if (!E || !S || E->kind != Kind::Road || E->Length() < 1) continue;
			const double Long = E->Length();
			const Vec3 Mid = E->At(Long / 2);
			if (OnRing(*E)) { if (!Done.Contains(Id)) Ring(*E, Done); continue; }
			const RoadSpec& Spec = SpecOf(E->road);
			if (E->toll && Long > 40 && !E->OnBridge(Long / 2) && !E->InTunnel(Long / 2))
			{
				if (FRvThingPtr T = Want(ERvNear::Toll, Id, ToV(Mid), Join(E->owner, Mid.z)))
					for (const bool bForward : {false, true}) if (S->lanes[bForward])
					{
						art::TollArt Art;
						/* Not opposite each other, so that the two arms and houses have room. */
						Art.edge = Beside({Id, bForward}, Long / 2 + 3);
						Art.kerb = Spec.kerb; Art.width = S->lanes[0] && S->lanes[1] ? Spec.half : 2 * Spec.half;
						Art.left_hand = bLeft; Art.company = RvPaint(E->owner);
						Look(*T, art::BuildToll(Art));
						T->Tolls.Add(Art);
					}
			}
			/* Signs at both ends. Most streets have none. */
			TArray<TPair<art::RoadSign, art::Frame>, TInlineAllocator<6>> Signs;
			TArray<art::Frame, TInlineAllocator<2>> Lines; ///< Where who comes has to wait: a white line.
			for (const bool bForward : {false, true})
			{
				const Way To{Id, bForward};
				if (!S->lanes[bForward]) continue;
				const double End = L.End(To), Begin = L.Begin(To);
				if (End - Begin < 24) continue;
				if (!S->lanes[!bForward])
				{
					Signs.Emplace(art::RoadSign::OneWay, Beside(To, Begin + 1.5));
					Signs.Emplace(art::RoadSign::NoEntry, Beside({Id, !bForward}, Long - End + 1.5));
				}
				const Crossing* C = L.At(L.EndOf(To));
				if (!C || C->open || (C->arms < 3 && !C->ring)) continue;
				if (C->ring || Lights.Contains(uint64(Id) << 1 | uint64(bForward))) Lines.Add(Beside(To, End));
				if (C->ring) { Signs.Emplace(art::RoadSign::GiveWay, Beside(To, End - 0.8)); Signs.Emplace(art::RoadSign::Ring, Beside(To, End - 15)); continue; }
				const auto Rule = L.streets->rules.find(C->node);
				if (Rule == L.streets->rules.end() || Rule->second != rv::Rule::Priority) continue;
				int32 Highest = 0;
				if (const Node* N = Now.Net->GetNode(C->node)) for (uint32 Other : N->edges) if (const Street* O = L.Of(Other)) Highest = FMath::Max(Highest, O->rank);
				if (S->rank < Highest) Lines.Add(Beside(To, End));
				Signs.Emplace(S->rank < Highest ? art::RoadSign::GiveWay : art::RoadSign::First, Beside(To, End - 0.8));
			}
			if (Signs.IsEmpty() && Lines.IsEmpty()) continue;
			uint32 State = 0;
			for (const auto& [Sign, F] : Signs) { State = Join(State, uint32(Sign)); State = Join(State, F.o.x + F.o.y * 3 + F.o.z * 5); }
			for (const art::Frame& F : Lines) State = Join(State, F.o.x + F.o.y * 3 + F.o.z * 5 + 1);
			FRvThingPtr T = Want(ERvNear::RoadSign, Id, ToV(Mid), State, Long / 2);
			if (!T) continue;
			for (const auto& [Sign, F] : Signs) T->Add(art::PutRoadSign(Sign, F, Spec.kerb, bLeft));
			art::Shape White;
			art::RoadLightArt Side;
			Side.left_hand = bLeft;
			for (const art::Frame& F : Lines) art::PaintWait(Side, F.Moved({0, 0, 0.01}), S->lanes[0] && S->lanes[1] ? Spec.half : 2 * Spec.half, White);
			Body(*T, White);
		}
	}
	/** All pieces of one roundabout lie around the same middle. */
	void Ring(const Edge& First, TSet<uint32>& Done)
	{
		const Arc& A = First.path.arcs[0];
		const double Radius = 1 / FMath::Abs(A.curve);
		const Vec2 Middle = A.start + A.dir.Left() * (1 / A.curve);
		art::RingArt Art;
		Art.inner = Radius - SpecOf(First.road).half;
		if (RvStreetWorlds()) { Art.clime = RvClimeOf(Now.Map.get()); Art.dry = Art.clime != art::Clime::Hot || RvDryAt(Land, Middle); }
		Art.left_hand = !Now.Lanes->streets->left_hand; ///< As for the signs.
		double Z = 0;
		int32 Count = 0;
		uint32 Least = First.id, State = Join(0, Radius);
		TSet<uint32> Nodes;
		for (const uint32 Id : Now.Net->Near(Middle.x - Radius - 2, Middle.y - Radius - 2, Middle.x + Radius + 2, Middle.y + Radius + 2))
		{
			const Edge* E = Now.Net->GetEdge(Id);
			if (!E || !OnRing(*E)) continue;
			const Arc& B = E->path.arcs[0];
			if ((B.start + B.dir.Left() * (1 / B.curve) - Middle).Length() > 1) continue;
			Done.Add(Id); Nodes.Add(E->a); Nodes.Add(E->b);
			Least = FMath::Min(Least, Id);
			Z += E->Z(0); Count++;
		}
		if (Count < 2) return;
		Z /= Count;
		for (const uint32 Id : Nodes) if (const Node* N = Now.Net->GetNode(Id)) for (uint32 Other : N->edges)
		{
			const Edge* E = Now.Net->GetEdge(Other);
			if (!E || Done.Contains(Other)) continue;
			Art.arms.push_back(FMath::Atan2(N->p.y - Middle.y, N->p.x - Middle.x));
			State = Join(State, Art.arms.back());
		}
		/* A bridge or a hill in the middle: leave it as it is. */
		if (Land.Height(Middle.x, Middle.y) > Z + 1.5) return;
		FRvThingPtr T = Want(ERvNear::Ring, Least, FVector(Middle.x, Middle.y, Z), State, Radius);
		if (!T) return;
		Art.frame.o = {Middle.x, Middle.y, Z};
		/* From the place, so that it is the same after loading. */
		Art.seed = uint64(uint32(FMath::RoundToInt32(Middle.x))) * 7919 + uint32(FMath::RoundToInt32(Middle.y));
		Art.accent = RvPaint(First.owner);
		Body(*T, art::PaveRingIsland(Art));
		Look(*T, art::BuildRingIsland(Art));
	}

	/* ---- Signs of players, bought land and closed tracks. ---- */
	void Property()
	{
		for (const Sign& S : More.Signs)
		{
			const double X = S.x / 1000.0, Y = S.y / 1000.0, Z = Land.Height(X, Y);
			const FString Text = UTF8_TO_TCHAR(S.text.c_str());
			FRvThingPtr T = Want(ERvNear::WordSign, S.id, FVector(X, Y, Z), Join(GetTypeHash(Text), Z + S.colour * 1000.0));
			if (!T) continue;
			const double Yaw = (S.id * 0.7548777 - FMath::Floor(S.id * 0.7548777) - 0.5) * 0.8 - UE_DOUBLE_HALF_PI;
			const art::Placement Board = art::PutWordSign({X, Y, Z}, Yaw, S.colour ? art::PaintOf(S.colour - 1) : RvPaint(S.company));
			T->Add(Board);
			for (const double Front : {1.0, -1.0})
			{
				const art::V3 Q = Board.frame.At({0.07 * Front, 0, 1.6});
				T->Words.Add({Text, FVector(Q.x, Q.y, Q.z), FVector(Board.frame.x.x, Board.frame.x.y, 0) * Front, 2.2, Text.Len() > 22 ? 0.26 : 0.36});
			}
		}
		if (More.Lands && !More.Lands->owner.empty() && RvHas(ERvNear::Land))
		{
			constexpr int32 SIDE = 8;                  ///< Squares in a part: 128 m.
			const double Part = SIDE * Lands::SQUARE, R = FarOf(ERvNear::Land) * 1.12 * Ask.Reach;
			const Vec2 Corner = Lands::MiddleOf(0) - Vec2(Lands::SQUARE / 2.0, Lands::SQUARE / 2.0);
			const auto OwnerAt = [&](int32 X, int32 Y) { if (X < 0 || Y < 0 || X >= Lands::COUNT || Y >= Lands::COUNT) return uint8(0); const auto O = More.Lands->owner.find(Y * Lands::COUNT + X); return O == More.Lands->owner.end() ? uint8(0) : O->second; };
			for (int32 Py = FMath::FloorToInt32((Ask.Eye.Y - R - Corner.y) / Part); Py <= FMath::FloorToInt32((Ask.Eye.Y + R - Corner.y) / Part); Py++)
				for (int32 Px = FMath::FloorToInt32((Ask.Eye.X - R - Corner.x) / Part); Px <= FMath::FloorToInt32((Ask.Eye.X + R - Corner.x) / Part); Px++)
				{
					/* One square more on each side, so that the border is right there. */
					TMap<uint8, std::vector<std::pair<int, int>>> Of;
					uint32 State = 0;
					for (int32 y = -1; y <= SIDE; y++) for (int32 x = -1; x <= SIDE; x++) if (const uint8 O = OwnerAt(Px * SIDE + x, Py * SIDE + y)) { Of.FindOrAdd(O).push_back({x, y}); State = Join(State, uint32((y + 1) * 100 + x + 1) * 16 + O); }
					if (Of.IsEmpty()) continue;
					const Vec2 At = Corner + Vec2(Px * Part, Py * Part), Mid = At + Vec2(Part / 2, Part / 2);
					FRvThingPtr T = Want(ERvNear::Land, uint64(uint32(Py)) << 16 | uint32(Px), FVector(Mid.x, Mid.y, Land.Height(Mid.x, Mid.y)), State, Part / 2);
					if (!T) continue;
					for (const auto& [Company, Squares] : Of)
						for (const art::Placement& P : art::BuildLandPosts(Squares, Lands::SQUARE, {At.x, At.y, 0}, RvPaint(Company), [this](double X, double Y) { return Land.Height(X, Y); }))
							/* Those on the edge belong to the part to the right of it. */
							if (P.frame.o.x > At.x - 0.01 && P.frame.o.y > At.y - 0.01 && P.frame.o.x < At.x + Part - 0.01 && P.frame.o.y < At.y + Part - 0.01) T->Add(P);
				}
		}
		if (Now.Rails) for (const auto& [Id, S] : Now.Rails->shuts)
		{
			const Edge* E = Now.Net->GetEdge(S.edge);
			if (!E) continue;
			for (const bool bEnd : {false, true})
			{
				/* Not where another closed piece goes on. */
				bool bGoesOn = false;
				for (const auto& [Other, O] : Now.Rails->shuts) bGoesOn |= Other != Id && O.edge == S.edge && FMath::Abs((bEnd ? O.from - S.to : O.to - S.from)) < 0.5;
				if (bGoesOn) continue;
				const double At = FMath::Clamp(bEnd ? S.to - 1 : S.from + 1, 0.0, E->Length());
				Vec3 P = E->At(At);
				P.z += RAIL_TOP;
				if (FRvThingPtr T = Want(ERvNear::Shut, uint64(Id) * 2 + bEnd, ToV(P), Join(uint32(E->id), At))) T->Add(art::PutClosedBoard(FrameAt(P, E->path.Direction(At) * (bEnd ? 1.0 : -1.0))));
			}
		}
	}

	/* ---- Banks of rivers, lakes and the sea, and small boats. ---- */
	static constexpr double SQUARE = 128, GRID = 4;
	static constexpr int32 CELLS = 32;
	bool Wet(double X, double Y) const { return Land.Water(X, Y) != Terrain::NO_WATER; }
	void Banks()
	{
		if (!Now.Map || !RvHas(ERvNear::Bank)) return;
		const double R = FarOf(ERvNear::Bank) * 1.12 * Ask.Reach;
		struct FSquare { int32 x, y; double Far; };
		TArray<FSquare> Squares;
		for (int32 Cy = FMath::FloorToInt32((Ask.Eye.Y - R) / SQUARE); Cy <= FMath::FloorToInt32((Ask.Eye.Y + R) / SQUARE); Cy++)
			for (int32 Cx = FMath::FloorToInt32((Ask.Eye.X - R) / SQUARE); Cx <= FMath::FloorToInt32((Ask.Eye.X + R) / SQUARE); Cx++)
			{
				const Vec2 Mid{(Cx + 0.5) * SQUARE, (Cy + 0.5) * SQUARE};
				const double Far = (Mid - Vec2(Ask.Eye.X, Ask.Eye.Y)).Length();
				if (Far < R + SQUARE * 0.7 && Now.Map->Inside(Mid.x, Mid.y, SQUARE)) Squares.Add({Cx, Cy, Far});
			}
		/* The nearest first, for the time may be over before all are made. */
		Squares.Sort([](const FSquare& A, const FSquare& B) { return A.Far < B.Far; });
		for (const FSquare& Q : Squares)
		{
			const Vec2 At{Q.x * SQUARE, Q.y * SQUARE};
			const uint64 Id = uint64(uint32(Q.y + 4096)) << 16 | uint32(Q.x + 4096);
			const FRvNearMemory::FWater Water = WaterIn(Id, At);
			if (!Water.Wet) continue;
			uint32 State = Join(Water.State, uint32(Ask.bPeople));
			/* What the player builds there counts too. */
			for (const uint32 Edge : Now.Net->Near(At.x, At.y, At.x + SQUARE, At.y + SQUARE)) State = Join(State, Edge);
			if (FRvThingPtr T = Want(ERvNear::Bank, Id, FVector(At.x + SQUARE / 2, At.y + SQUARE / 2, Water.Z), State, SQUARE * 0.7)) Bank(*T, At, uint32(Q.y + 4096) * 8192 + Q.x + 4096);
		}
	}
	/** A quick look: where is water in this square? Remembered until the land there changes. */
	FRvNearMemory::FWater WaterIn(uint64 Id, Vec2 At) const
	{
		FRvNearMemory::FWater W;
		const int32 Tx = (FMath::FloorToInt32(At.x) + REGION_HALF) / TILE, Ty = (FMath::FloorToInt32(At.y) + REGION_HALF) / TILE;
		for (int32 i = 0; i < 9; i++) { const int32 x = Tx + i % 3, y = Ty + i / 3; if (x >= 0 && y >= 0 && x < TILE_COUNT && y < TILE_COUNT) W.Tiles[i] = Land.At(y * TILE_COUNT + x); }
		FRvNearMemory* Memory = Ask.Memory.Get();
		if (Memory && (Memory->Map != Now.Map || Memory->Water.Num() > 2000)) { Memory->Water.Empty(); Memory->Map = Now.Map; }
		if (Memory) if (const FRvNearMemory::FWater* Known = Memory->Water.Find(Id)) if (std::equal(W.Tiles, W.Tiles + 9, Known->Tiles)) return *Known;
		for (int32 y = 0; y <= 16; y++) for (int32 x = 0; x <= 16; x++)
		{
			const double H = Land.Water(At.x + x * 8, At.y + y * 8);
			if (H != Terrain::NO_WATER) { W.Wet++; W.Z = H; W.State = Join(W.State, uint32(y * 17 + x)); }
		}
		if (Memory) Memory->Water.Add(Id, W);
		return W;
	}

	/** Whether something of the game is there. */
	bool Taken(double X, double Y, double Room) const
	{
		if (bLines) for (const Kind K : {Kind::Road, Kind::Track, Kind::Canal})
		{
			const Hit H = Now.Net->Nearest({X, Y}, 26 + Room, K);
			if (const Edge* E = Now.Net->GetEdge(H.edge); E && H.distance < RulesOf(*E).side + Room) return true;
		}
		for (const auto& [Of, M, Length] : Slabs)
		{
			const Slab& S = *Of;
			if (FMath::Abs(M.x - X) + FMath::Abs(M.y - Y) > Length + 140) continue;
			for (const Vec2& P : S.line) if ((P - Vec2(X, Y)).Length() < S.width / 2 + Room + (S.dock ? 30 : 4)) return true;
		}
		if (Now.Harbours) for (const auto& [Id, Y2] : Now.Harbours->yards) if ((Y2.p - Vec2(X, Y)).Length() < 60) return true;
		if (Now.Harbours) for (const auto& [Id, B] : Now.Harbours->buoys) if ((Vec2(B.p.x, B.p.y) - Vec2(X, Y)).Length() < 25) return true;
		if (Now.Homes && Now.Homes->At({X, Y}, 2 + Room)) return true;
		if (Now.Sites) for (const SitePtr& S : *Now.Sites) if ((S->Middle() - Vec2(X, Y)).Length() < 90) return true;
		return false;
	}

	/** Whether the water ends at something that was built: a canal, a lock, a dock or a shipyard. */
	bool Walled(double X, double Y) const
	{
		const Hit H = bLines ? Now.Net->Nearest({X, Y}, 26, Kind::Canal) : Hit{};
		if (const Edge* E = Now.Net->GetEdge(H.edge); E && H.distance < RulesOf(*E).side + 2) return true;
		for (const auto& [Of, M, Length] : Slabs)
		{
			const Slab& S = *Of;
			if (!S.dock || FMath::Abs(M.x - X) + FMath::Abs(M.y - Y) > Length + 80) continue;
			for (const Vec2& P : S.line) if ((P - Vec2(X, Y)).Length() < S.width / 2 + 6) return true;
		}
		if (Now.Harbours) for (const auto& [Id, Y2] : Now.Harbours->yards) if ((Y2.p - Vec2(X, Y)).Length() < 30) return true;
		return false;
	}

	void Bank(FRvThing& T, Vec2 At, uint32 Number)
	{
		bLines = Now.Net->Near(At.x - 80, At.y - 80, At.x + SQUARE + 80, At.y + SQUARE + 80).size() > 0;
		/* Heights at whole metres are asked many times in the same place. */
		constexpr int32 EDGE = 40, WIDE = int32(SQUARE) + EDGE * 2;
		std::vector<float> Kept(WIDE * WIDE, NAN);
		auto Sample = [&](int32 X, int32 Y) {
			const int32 x = X - int32(At.x) + EDGE, y = Y - int32(At.y) + EDGE;
			if (x < 0 || y < 0 || x >= WIDE || y >= WIDE) return Land.Sample(X, Y);
			float& H = Kept[y * WIDE + x];
			if (std::isnan(H)) H = Land.Sample(X, Y);
			return H;
		};
		auto GroundAt = [&](double X, double Y) {
			const int32 x = FMath::FloorToInt32(X), y = FMath::FloorToInt32(Y);
			return FMath::Lerp(FMath::Lerp(double(Sample(x, y)), double(Sample(x + 1, y)), X - x), FMath::Lerp(double(Sample(x, y + 1)), double(Sample(x + 1, y + 1)), X - x), Y - y);
		};
		/* Where the water begins, on a net of 4 m. One more square on each side, because of its bends. */
		constexpr int32 N = CELLS + 3;
		bool Is[N][N];
		for (int32 y = 0; y < N; y++) for (int32 x = 0; x < N; x++) Is[y][x] = Wet(At.x + (x - 1) * GRID, At.y + (y - 1) * GRID);
		auto Point = [&](int32 x, int32 y) { return Vec2(At.x + (x - 1) * GRID, At.y + (y - 1) * GRID); };
		/** The place between a dry and a wet corner. Numbered, so that lines find each other. */
		auto Between = [&](Vec2 Dry, Vec2 InWater) { for (int32 i = 0; i < 5; i++) { const Vec2 M = (Dry + InWater) * 0.5; (Wet(M.x, M.y) ? InWater : Dry) = M; } return (Dry + InWater) * 0.5; };
		TMap<int32, Vec2> Places;
		TMap<int32, int32> Next, Before;               ///< With the water on the right.
		auto Side = [&](int32 x, int32 y, int32 Of) { // 0: below, 1: right, 2: above, 3: left.
			const int32 X0 = Of == 1 ? x + 1 : x, Y0 = Of == 2 ? y + 1 : y;
			const bool bFlat = Of == 0 || Of == 2;
			const int32 Name = (Y0 * N + X0) * 2 + bFlat;
			if (!Places.Contains(Name)) { const Vec2 A = Point(X0, Y0), B = bFlat ? Point(X0 + 1, Y0) : Point(X0, Y0 + 1); Places.Add(Name, Is[Y0][X0] ? Between(B, A) : Between(A, B)); }
			return Name;
		};
		for (int32 y = 0; y + 1 < N; y++) for (int32 x = 0; x + 1 < N; x++)
		{
			const bool C[4] = {Is[y][x], Is[y][x + 1], Is[y + 1][x + 1], Is[y + 1][x]};
			/* Around the square: a line goes in where dry becomes wet, and out where wet becomes dry. */
			int32 In = -1, Way = -1, Changes = 0;
			for (int32 k = 0; k < 4; k++) if (C[k] != C[(k + 1) % 4]) { Changes++; (C[k] ? Way : In) = k; }
			if (Changes != 2) continue;
			const int32 A = Side(x, y, Way), B = Side(x, y, In);
			Next.Add(B, A); Before.Add(A, B);
		}
		/* Lines through these places, cut into stretches of at most 100 m. */
		std::vector<std::vector<Vec2>> Lines;
		TSet<int32> Used;
		for (const auto& [Start, Ignored] : Next)
		{
			if (Used.Contains(Start)) continue;
			int32 First = Start;
			for (int32 Steps = 0; Steps < N * N; Steps++) { const int32* B = Before.Find(First); if (!B || *B == Start || Used.Contains(*B)) break; First = *B; }
			std::vector<Vec2> Line;
			for (const int32* P = &First; P && !Used.Contains(*P); P = Next.Find(*P)) { Used.Add(*P); Line.push_back(Places[*P]); }
			if (Line.size() >= 3) Lines.push_back(Line);
		}
		const art::LifeLand Climate = art::LifeLand(FMath::Min(int32(Now.Map->Choices().climate), 3));
		const double Houses = NearTown(At + Vec2(SQUARE / 2, SQUARE / 2)), Level = T.Middle.Z;
		FRvMesh Shore;
		TMap<int32, bool> Closed;                     ///< Walled, for squares of 4 m.
		TArray<FVector2D> Posts;                       ///< Jetties and huts: no boats there.
		int32 Part = 0;
		for (std::vector<Vec2>& Line : Lines)
		{
			for (int32 Round = 0; Round < 3; Round++) { std::vector<Vec2> Soft = Line; for (size_t i = 1; i + 1 < Line.size(); i++) Soft[i] = (Line[i - 1] + Line[i] * 2 + Line[i + 1]) * 0.25; Line = Soft; }
			std::vector<double> S{0};
			for (size_t i = 1; i < Line.size(); i++) S.push_back(S.back() + (Line[i] - Line[i - 1]).Length());
			/* The height of the water, which goes down along a river. */
			std::vector<double> Levels;
			for (size_t i = 0; i < Line.size(); i++)
			{
				const Vec2 Way = (Line[FMath::Min(i + 1, Line.size() - 1)] - Line[i > 0 ? i - 1 : 0]).Unit(), P = Line[i] - Way.Left() * 1.5;
				const double Here = Land.Water(P.x, P.y);
				Levels.push_back(Here != Terrain::NO_WATER ? Here : i > 0 ? Levels.back() : Level);
			}
			const auto OnLine = [Line, S, Levels](double On) {
				On = FMath::Clamp(On, 0.0, S.back());
				const size_t i = FMath::Clamp<int32>(int32(std::upper_bound(S.begin(), S.end(), On) - S.begin()) - 1, 0, int32(S.size()) - 2);
				const Vec2 Way = (Line[i + 1] - Line[i]).Unit(), P = Line[i] + Way * (On - S[i]);
				/* x to the water, on the right of the line. */
				return FrameAt({P.x, P.y, FMath::Lerp(Levels[i], Levels[i + 1], FMath::Clamp((On - S[i]) / FMath::Max(S[i + 1] - S[i], 0.01), 0.0, 1.0))}, Way.Left() * -1);
			};
			const auto Sandy = [this, &GroundAt](double X, double Y) { return double(Land.CoverAt(X, Y, GroundAt(X, Y)).sand); };
			/* Water on the other side within 60 m: a river. */
			auto WaterOf = [&](const art::Frame& F) {
				bool bLand = false;
				for (double X = 12; X <= 60; X += 6) { const art::V3 P = F.At({X, 0, 0}); bLand |= !Wet(P.x, P.y); }
				return bLand ? art::Water::River : FMath::Abs(Level) < 0.05 ? art::Water::Sea : art::Water::Lake;
			};
			static const bool bStrips = RvHas(TEXT("Shores")), bLush = RvHas(TEXT("LushBanks"));
			if (bStrips)
			{
				art::BankArt Whole;
				Whole.length = S.back();
				Whole.along = OnLine;
				Whole.height = [&GroundAt, OnLine](double D, double X) { const art::Frame F = OnLine(D); const art::V3 P = F.At({X, 0, 0}); return GroundAt(P.x, P.y) - F.o.z; };
				Whole.sandy = Sandy;
				Whole.water = WaterOf(OnLine(S.back() / 2));
				const art::ShoreStrip Strip = art::BuildShoreStrip(Whole, [&](double X, double Y) {
					if (X < At.x || Y < At.y || X >= At.x + SQUARE || Y >= At.y + SQUARE) return false;
					const int32 Cell = FMath::FloorToInt32((Y - At.y) / 4) * 64 + FMath::FloorToInt32((X - At.x) / 4);
					const bool* Known = Closed.Find(Cell);
					return !(Known ? *Known : Closed.Add(Cell, Walled(X, Y)));
				});
				const uint32 First = Shore.Positions.Num();
				for (const art::ShorePoint& P : Strip.points)
				{
					const FVector3f Q((FVector(P.at.x, P.at.y, P.at.z) - T.Middle) * 100);
					Shore.Positions.Add(Q); Shore.Normals.Add(FVector3f(0, 0, 1)); Shore.UVs.Add(FVector2f(P.across, P.high)); Shore.Box += Q;
					Shore.Colours.Add(FColor(uint8(FMath::Clamp(P.sand, 0.f, 1.f) * 255), uint8(P.waves * 255), Whole.water == art::Water::River ? 255 : 0, uint8(P.there * 255)));
				}
				for (size_t i = 0; i < Strip.triangles.size(); i += 3) Shore.Indices.Append({First + Strip.triangles[i], First + Strip.triangles[i + 2], First + Strip.triangles[i + 1]});
			}
			for (double From = 0; S.back() - From > 20; From += 100, Part++)
			{
				art::BankArt Art;
				Art.length = FMath::Min(100.0, S.back() - From);
				Art.along = [OnLine, From](double D) { return OnLine(From + D); };
				Art.height = [&GroundAt, Along = Art.along](double D, double X) { const art::Frame F = Along(D); const art::V3 P = F.At({X, 0, 0}); return GroundAt(P.x, P.y) - F.o.z; };
				Art.sandy = Sandy; Art.lush = bLush;
				Art.taken = [this, At](double X, double Y) { return X < At.x || Y < At.y || X >= At.x + SQUARE || Y >= At.y + SQUARE || Taken(X, Y, 3); };
				Art.water = WaterOf(Art.along(Art.length / 2));
				Art.land = Climate; Art.houses = Houses; Art.people = Ask.bPeople; Art.year = Now.Date.year;
				Art.seed = uint64(Number) * 8 + Part;
				const std::vector<art::Placement> All = art::BuildBank(Art);
				T.Add(All);
				for (const art::Placement& P : All) if (P.piece == art::piece::JETTY || P.piece == art::piece::JETTY_HEAD || P.piece == art::piece::BOAT_HUT) Posts.Add(FVector2D(P.frame.o.x, P.frame.o.y));
			}
		}
		if (Shore.Indices.Num()) T.Shore = FRvGpuMesh::Make(Shore, nullptr);
		/* Boats keep near the shore, for ships of the game sail further out. In every fourth square. */
		if (Hash(int32(Number), 5, 77) % 4 && Houses < 0.6) return;
		art::Pond Pond;
		Pond.middle = {At.x + SQUARE / 2, At.y + SQUARE / 2, Level};
		Pond.radius = SQUARE / 2;
		Pond.free = [this, &Posts](double X, double Y) {
			if (!Wet(X, Y)) return false;
			int32 Dry = 0;
			for (int32 i = 0; i < 8; i++) { const double A = i * UE_DOUBLE_PI / 4, C = FMath::Cos(A), Q = FMath::Sin(A); if (!Wet(X + C * 5, Y + Q * 5)) return false; Dry += !Wet(X + C * 38, Y + Q * 38); }
			if (!Dry) return false;
			for (const FVector2D& P : Posts) if (FVector2D::Distance(P, FVector2D(X, Y)) < 6) return false;
			return !Taken(X, Y, 8);
		};
		Pond.land = Climate; Pond.most = 2; Pond.year = Now.Date.year; Pond.seed = Number;
		T.Boats = art::PlanBoats(Pond);
	}

	/* ---- Fences where a track goes through fields. ---- */
	void Fences()
	{
		if (!RvHas(ERvNear::Fence) || !Now.Map || !Now.Sites) return;
		const double R = FarOf(ERvNear::Fence);
		/* Farms with fields that may reach so far. */
		std::vector<SitePtr> Farms;
		for (const SitePtr& S : *Now.Sites) if (SpecOf(S->kind).fields && (S->Middle() - Vec2(Ask.Eye.X, Ask.Eye.Y)).Length() < R * Ask.Reach + 2500) Farms.push_back(S);
		if (Farms.empty()) return;
		const Place Here = Around();
		std::vector<Field> All;
		bool bKnown = false;
		for (const uint32 Id : Edges(R))
		{
			const Edge* E = Now.Net->GetEdge(Id);
			if (!E || E->kind != Kind::Track) continue;
			const Vec3 Mid = E->At(E->Length() / 2);
			/* What lies around it: another road there makes another gap. */
			uint32 State = Join(uint32(E->crossings.size()), E->Length());
			const double Half = E->Length() / 2 + 20;
			for (const uint32 Other : Now.Net->Near(Mid.x - Half, Mid.y - Half, Mid.x + Half, Mid.y + Half)) State = Join(State, Other);
			FRvThingPtr T = Want(ERvNear::Fence, Id, ToV(Mid), State, E->Length() / 2);
			if (!T) continue;
			if (!bKnown) { bKnown = true; for (const SitePtr& S : Farms) for (const Field& F : FieldsOf(*S, Here)) All.push_back(F); }
			uint32 Part = 0;
			for (const std::vector<Vec3>& Line : FencesOf(*E, All, Here))
			{
				std::vector<art::V3> Points;
				for (const Vec3& P : Line) Points.push_back(ToA(P));
				T->Add(art::BuildTrackFence(Points, uint64(Id) * 16 + Part++, RvClimeOf(Now.Map.get())));
			}
		}
	}

	/* ---- What stands beside a road or a track. ---- */
	struct FBeside
	{
		const Edge* E = nullptr;
		std::vector<Paved> Built;
		std::vector<Tree> Trees;
		TArray<const std::vector<Vec2>*> Stops;
		TArray<SitePtr> Works;
	};
	/** Another number when something was built or moved around it. */
	/** A street that becomes another kind keeps its number. */
	uint32 JoinEdge(uint32 State, uint32 Id) const { const Edge* E = Now.Net->GetEdge(Id); return Join(Join(State, Id), E ? uint32(E->road) : 0u); }
	uint32 AroundLine(const Edge& E, uint32 State, FBeside& L) const
	{
		const Vec3 Mid = E.At(E.Length() / 2);
		const double Half = E.Length() / 2;
		L.E = &E;
		for (const uint32 Other : Now.Net->Near(Mid.x - Half, Mid.y - Half, Mid.x + Half, Mid.y + Half)) State = JoinEdge(State, Other);
		for (int32 i = 1; i < 8; i++) { const Vec2 P = E.path.At(E.Length() * i / 8); State = Join(State, Land.Height(P.x, P.y)); }
		for (const FSlabAt& S : Slabs) if ((S.M - Mid.XY()).Length() < Half + S.Length / 2 + 20) State = Join(State, S.S->id);
		if (Now.Layout) for (const auto& [Number, B] : Now.Layout->berths) if (B.edge == E.id && !B.line.empty()) { L.Stops.Add(&B.line); State = Join(State, uint32(Number)); }
		return State;
	}
	/** Trees count up to `Wide` metres from the middle of the line. */
	void Gather(FBeside& L, double Wide) const
	{
		const Edge& E = *L.E;
		const Vec3 Mid = E.At(E.Length() / 2);
		const double Half = E.Length() / 2;
		const Vec2 Low{Mid.x - Half - 12, Mid.y - Half - 12}, High{Mid.x + Half + 12, Mid.y + Half + 12};
		L.Built = PavedIn(Now.Layout.get(), Now.Rails.get(), Now.Lanes ? Now.Lanes->streets.get() : nullptr, Low, High);
		if (Now.Trees) L.Trees = Now.Trees->In(Low, High);
		std::erase_if(L.Trees, [&](const Tree& Q) { return NearestOf(E, Q.p).distance > Wide; });
		if (Now.Sites) for (const SitePtr& S : *Now.Sites) if ((S->Middle() - Mid.XY()).Length() < Half + 160) L.Works.Add(S);
	}
	/** Something is less than Room away. Bank: a steep bank is no reason to say so. */
	bool Full(const FBeside& L, double X, double Y, double Room, bool bBank = false) const
	{
		const Vec2 P{X, Y};
		const Hit Own = NearestOf(*L.E, P);
		if (!OnGround(*L.E, FMath::Max(0.0, Own.s - 5), FMath::Min(L.E->Length(), Own.s + 5))) return true;
		for (const double C : L.E->crossings) if (FMath::Abs(C - Own.s) < 9) return true;
		if (Wet(X, Y)) return true;
		/* On a steep bank there is a wall, or what Slopes() puts there. */
		if (bBank ? More.Lands && WallAt(*More.Lands, P, Room + 3) : FMath::Abs(Land.Height(X, Y) - L.E->Z(Own.s)) > 1.4) return true;
		for (const uint32 Other : Now.Net->Near(X - 16, Y - 16, X + 16, Y + 16))
		{
			const Edge* O = Other == L.E->id ? nullptr : Now.Net->GetEdge(Other);
			/* A bank between two lines belongs to the nearest one, or both would plant it. */
			if (const double Off = O && bBank ? NearestOf(*O, P).distance - Own.distance : 1e9; Off < (Other < L.E->id ? 0.5 : -0.5)) return true;
			/* The line itself goes on in another piece, just as far away as this one. */
			if (O && NearestOf(*O, P).distance < (O->kind == Kind::Road ? SpecOf(O->road).half + 0.5 : RulesOf(*O).side + (O->kind == Kind::Track && L.E->kind == Kind::Track ? 0.8 : 1)) + Room) return true;
		}
		if (Now.Homes && Now.Homes->At(P, Room + 0.6)) return true;
		for (const Paved& C : L.Built) if ((C.p - P).Length() < C.radius + Room) return true;
		for (const std::vector<Vec2>* Line : L.Stops) for (const Vec2& Q : *Line) if ((Q - P).Length() < 11 + Room) return true;
		for (const Tree& Q : L.Trees) if ((Q.p - P).Length() < Room + 0.5) return true;
		for (const SitePtr& S : L.Works) for (const WorksSite::Part& Part : S->parts)
		{
			const Vec2 D = P - Part.p.XY();
			const double C = FMath::Cos(Part.turn), N = FMath::Sin(Part.turn);
			if (FMath::Abs(D.x * C + D.y * N) < Part.width / 2 + 2 + Room && FMath::Abs(D.y * C - D.x * N) < Part.depth / 2 + 2 + Room) return true;
		}
		return false;
	}

	/* ---- Ditches: only how they look, the land stays as it is. ---- */
	/** Along one side, Off metres from the middle. */
	art::Ditch DitchOf(const FBeside& L, int32 Side, double From, double Long, double Off, double Half, double Lift) const
	{
		const Edge* E = L.E;
		art::DitchArt Art;
		Art.length = Long; Art.half = Half; Art.lift = Lift; Art.seed = uint64(E->id) * 2 + Side; Art.clime = RvClimeOf(Now.Map.get());
		Art.dry = Art.clime != art::Clime::Hot || RvDryAt(Land, E->At(E->Length() / 2).XY());
		Art.along = [E, Side, From, Long, Off](double S) {
			const double Where = From + FMath::Clamp(S, 0.0, Long);
			const Vec2 Out2 = E->path.Direction(Where).Left() * (Side ? 1.0 : -1.0), Q = E->path.At(Where) + Out2 * Off;
			art::Frame F;
			F.o = {Q.x, Q.y, E->Z(Where)};
			F.x = {Out2.x, Out2.y, 0};
			F.y = {-Out2.y, Out2.x, 0};
			return F;
		};
		Art.ground = [this](double X, double Y) { return Land.Height(X, Y); };
		Art.taken = [this, &L](double X, double Y, double Room) { return Full(L, X, Y, Room); };
		return art::BuildDitch(Art);
	}
	static void PutDitch(FRvThing& T, FRvMesh& Mesh, const art::Ditch& D)
	{
		const uint32 First = Mesh.Positions.Num();
		for (const art::DitchPoint& P : D.points)
		{
			const FVector3f Q((FVector(P.at.x, P.at.y, P.at.z) - T.Middle) * 100);
			Mesh.Positions.Add(Q); Mesh.Normals.Add(FVector3f(P.up.x, P.up.y, P.up.z)); Mesh.UVs.Add(FVector2f(P.across, P.along)); Mesh.Box += Q;
			Mesh.Colours.Add(FColor(uint8(FMath::Clamp(P.wet, 0.f, 1.f) * 255), 0, 0, uint8(FMath::Clamp(P.there, 0.f, 1.f) * 255)));
		}
		for (size_t i = 0; i < D.triangles.size(); i += 3) Mesh.Indices.Append({First + D.triangles[i], First + D.triangles[i + 2], First + D.triangles[i + 1]});
		T.Add(D.plants);
	}
	/** Those of roads belong to their verges, which leave room for them. */
	void Ditches()
	{
		if (!RvHas(ERvNear::Ditch) || !Now.Map) return;
		constexpr double ENDS = 1;
		for (const uint32 Id : Edges(FarOf(ERvNear::Ditch)))
		{
			const Edge* E = Now.Net->GetEdge(Id);
			if (!E || E->kind != Kind::Track || E->Length() < 24) continue;
			const Vec3 Mid = E->At(E->Length() / 2);
			FBeside L;
			const uint32 State = AroundLine(*E, Join(uint32(E->crossings.size()), E->Length()), L);
			FRvThingPtr T = Want(ERvNear::Ditch, Id, ToV(Mid), State, E->Length() / 2);
			if (!T) continue;
			Gather(L, 8);
			FRvMesh Mesh;
			/* Between the ballast and the place of a fence, on the worn strip: see AddVerge in RvLines.cpp. */
			for (int32 Side = 0; Side < 2; Side++) PutDitch(*T, Mesh, DitchOf(L, Side, ENDS, E->Length() - 2 * ENDS, 4.15, 1, 0.07));
			if (Mesh.Indices.Num()) T->Ditch = FRvGpuMesh::Make(Mesh, nullptr);
		}
	}

	/* ---- What stands beside roads outside towns: hedges, walls, rows of trees, rails and lamps. ---- */
	void Verges()
	{
		if (!RvHas(ERvNear::Verge) || !Now.Map) return;
		constexpr double ENDS = 7; // Free at a crossing, for its corners and signs.
		const art::Clime Clime = RvClimeOf(Now.Map.get());
		const int32 Years = Now.Date.year;
		for (const uint32 Id : Edges(FarOf(ERvNear::Verge) * 1.12))
		{
			const Edge* E = Now.Net->GetEdge(Id);
			if (!E || E->kind != Kind::Road || (E->road != RoadKind::Country && E->road != RoadKind::Avenue && E->road != RoadKind::Highway)) continue;
			const double From = E->cut_a + ENDS, Long = E->Length() - E->cut_b - ENDS - From;
			if (Long < 16) continue;
			const Vec3 Mid = E->At(E->Length() / 2);
			const double Half = E->Length() / 2;
			if (Away(Mid.x, Mid.y) - Half > FarOf(ERvNear::Verge) * 1.12 * Ask.Reach) continue;
			/* In a town there are gardens, or lamps and trees on the pavement: see FBuilder::AddKerbsides. */
			const size_t Close = Now.Homes ? Now.Homes->Near({Mid.x - 45, Mid.y - 45}, {Mid.x + 45, Mid.y + 45}).size() : 0;
			if (E->road != RoadKind::Highway && Close >= (E->road == RoadKind::Avenue ? 2u : 3u)) continue;
			const bool bLit = Now.Homes && Now.Homes->Near({Mid.x - 200, Mid.y - 200}, {Mid.x + 200, Mid.y + 200}).size() >= 3;
			/* What was built or moved around it makes other gaps. */
			uint32 State = Join(uint32(Close) * 2 + bLit, E->Length());
			State = Join(State, uint32((Years >= 1935) + (Years >= 1950) + (Years >= 1955)));
			FBeside Near;
			State = AroundLine(*E, State, Near);
			FRvThingPtr T = Want(ERvNear::Verge, Id, ToV(Mid), State, Half);
			if (!T) continue;
			const RoadSpec& Spec = SpecOf(E->road);
			Gather(Near, Spec.half + Spec.side + 9);
			static const bool bDitches = RvHas(ERvNear::Ditch);
			FRvMesh Mesh;
			std::vector<art::Placement> Found;
			for (int32 Side = 0; Side < 2; Side++)
			{
				art::VergeArt Art;
				Art.kind = E->road == RoadKind::Country ? art::VergeArt::Kind::Country : E->road == RoadKind::Avenue ? art::VergeArt::Kind::Avenue : art::VergeArt::Kind::Highway;
				Art.length = Long; Art.strip = Spec.side; Art.seed = Id; Art.side = Side; Art.year = Years; Art.clime = Clime; Art.lit = bLit;
				Art.dry = Clime != art::Clime::Hot || RvDryAt(Land, Mid.XY());
				Art.along = [E, Side, From, Long, Off = Spec.half + Spec.side](double S) {
					const double Where = From + FMath::Clamp(Side ? Long - S : S, 0.0, Long);
					const Vec2 Out = E->path.Direction(Where).Left() * (Side ? 1.0 : -1.0), Q = E->path.At(Where) + Out * Off;
					art::Frame F;
					F.o = {Q.x, Q.y, E->Z(Where)};
					F.x = {Out.x, Out.y, 0};
					F.y = {-Out.y, Out.x, 0};
					return F;
				};
				Art.ground = [this](double X, double Y) { return Land.Height(X, Y); };
				Art.taken = [&](double X, double Y, double Room) { return Full(Near, X, Y, Room); };
				const std::vector<art::Placement> All = art::BuildVerge(Art);
				/* A ditch beyond the hedge, the wall or the row of trees. Bushes make room for it. */
				constexpr double Off = 3.35, Half = 1.1;
				art::Ditch Dug;
				if (bDitches) Dug = DitchOf(Near, Side, From, Long, Spec.half + Spec.side + Off, Half, 0.03);
				PutDitch(*T, Mesh, Dug);
				for (const art::Placement& P : All)
				{
					if (!Dug.parts.empty())
					{
						const Hit At = NearestOf(*E, {P.frame.o.x, P.frame.o.y});
						if (At.distance > Spec.half + Spec.side + Off - Half - 0.15 && Dug.Has(At.s - From)) continue;
					}
					Found.push_back(P);
				}
			}
			if (Mesh.Indices.Num()) T->Ditch = FRvGpuMesh::Make(Mesh, nullptr);
			T->Add(Found);
			art::LampsOf(Found, {}, T->Lights);
		}
	}

	/* ---- What grows and stands beside tracks outside towns: fences, shrubs, tall grass and telegraph poles. ---- */
	void TrackSides()
	{
		if (!RvHas(ERvNear::TrackSide) || !Now.Map) return;
		constexpr double PART = 200; // As in Slopes.
		const art::Clime Clime = RvClimeOf(Now.Map.get());
		const double R = FarOf(ERvNear::TrackSide) * 1.12;
		const Place Here = Around();
		for (const uint32 Id : Edges(R))
		{
			const Edge* E = Now.Net->GetEdge(Id);
			if (!E || E->kind != Kind::Track || E->Length() < 12) continue;
			const int32 Parts = FMath::CeilToInt32(E->Length() / PART);
			const double Long = E->Length() / Parts;
			FBeside L;
			uint32 Line = 0;
			std::vector<Vec3> Posts; // Fences of fields, see Fences().
			bool bGathered = false;
			for (int32 Part = 0; Part < Parts; Part++)
			{
				const double From = Part * Long;
				const Vec3 Mid = E->At(From + Long / 2);
				if (Away(Mid.x, Mid.y) - Long / 2 > R * Ask.Reach) continue;
				if (Now.Homes && Now.Homes->Near({Mid.x - 45, Mid.y - 45}, {Mid.x + 45, Mid.y + 45}).size() >= 3) continue; // Gardens.
				if (!Line)
				{
					Line = AroundLine(*E, Join(uint32(E->crossings.size()), E->Length()), L) | 1;
					if (Now.Sites) for (const SitePtr& S : *Now.Sites) if (SpecOf(S->kind).fields && (S->Middle() - E->At(E->Length() / 2).XY()).Length() < E->Length() / 2 + 600) Line = Join(Line, S->id) | 1;
				}
				FRvThingPtr T = Want(ERvNear::TrackSide, uint64(Id) << 8 | uint64(Part & 255), ToV(Mid), Line, Long / 2);
				if (!T) continue;
				if (!bGathered)
				{
					bGathered = true;
					Gather(L, 13);
					std::vector<Field> All;
					if (RvHas(ERvNear::Fence) && Now.Sites) for (const SitePtr& S : *Now.Sites) if (SpecOf(S->kind).fields && (S->Middle() - E->At(E->Length() / 2).XY()).Length() < E->Length() / 2 + 600) for (const Field& F : FieldsOf(*S, Here)) All.push_back(F);
					for (const std::vector<Vec3>& One : FencesOf(*E, All, Here)) Posts.insert(Posts.end(), One.begin(), One.end());
				}
				for (int32 Side = 0; Side < 2; Side++)
				{
					art::TrackSideArt Art;
					Art.length = Long; Art.seed = (uint64(Id) << 9 | uint64(Part)) * 2 + Side; Art.clime = Clime; Art.near = T->Level >= 3;
					Art.dry = Clime != art::Clime::Hot || RvDryAt(Land, Mid.XY());
					Art.along = [E, Side, From, Long](double At) {
						const double Where = From + FMath::Clamp(At, 0.0, Long);
						const Vec2 Out2 = E->path.Direction(Where).Left() * (Side ? 1.0 : -1.0), Q = E->path.At(Where);
						art::Frame F;
						F.o = {Q.x, Q.y, E->Z(Where)};
						F.x = {Out2.x, Out2.y, 0};
						F.y = {-Out2.y, Out2.x, 0};
						return F;
					};
					/* One side for the whole line, also where its pieces run the other way: to the left of who travels to this half of the compass. Of two tracks beside each other, the outer one has the poles. */
					if (E->rail == Rail::Plain || E->rail == Rail::Electric) Art.poles = [E, Side, From](double At) {
						const Vec2 D = E->path.Direction(From + At);
						return (D.x * 0.94 + D.y * 0.34 > 0) == (Side == 1); // An odd angle: many lines lead straight north or east.
					};
					Art.ground = [this](double X, double Y) { return Land.Height(X, Y); };
					Art.taken = [this, &L](double X, double Y, double Room) { return Full(L, X, Y, Room); };
					Art.fenced = [&Posts](double X, double Y) { for (const Vec3& P : Posts) if (FMath::Abs(P.x - X) < 4 && FMath::Abs(P.y - Y) < 4) return true; return false; };
					T->Add(art::BuildTrackSide(Art));
				}
			}
		}
	}

	/* ---- The banks beside tracks and roads outside towns. ---- */
	void Slopes()
	{
		if (!RvHas(ERvNear::Slope) || !Now.Map) return;
		constexpr double ENDS = 6, PART = 200; // Free at a crossing. A long line comes in parts, so only what is near is made.
		const art::Clime Clime = RvClimeOf(Now.Map.get());
		for (const uint32 Id : Edges(FarOf(ERvNear::Slope) * 1.12))
		{
			const Edge* E = Now.Net->GetEdge(Id);
			if (!E || (E->kind != Kind::Track && (E->kind != Kind::Road || (E->road != RoadKind::Country && E->road != RoadKind::Avenue && E->road != RoadKind::Highway)))) continue;
			const bool bTrack = E->kind == Kind::Track;
			const double Begin = E->cut_a + ENDS, All = E->Length() - E->cut_b - ENDS - Begin;
			if (All < 16) continue;
			const int32 Parts = FMath::CeilToInt32(All / PART);
			const double Long = All / Parts;
			FBeside L;
			uint32 Line = 0;
			bool bGathered = false;
			for (int32 Part = 0; Part < Parts; Part++)
			{
				const double From = Begin + Part * Long;
				const Vec3 Mid = E->At(From + Long / 2);
				if (Away(Mid.x, Mid.y) - Long / 2 > FarOf(ERvNear::Slope) * 1.12 * Ask.Reach) continue;
				if (!bTrack && Now.Homes && Now.Homes->Near({Mid.x - 45, Mid.y - 45}, {Mid.x + 45, Mid.y + 45}).size() >= 3) continue; // Gardens.
				if (!Line) Line = AroundLine(*E, Join(uint32(E->crossings.size()), E->Length()), L) | 1;
				/* Beside a road, beyond the hedge and the ditch where there are any: those stand on level land. */
				const double Off = bTrack ? 3.2 : SpecOf(E->road).half + SpecOf(E->road).side + 0.6;
				uint32 State = Line;
				for (int32 i = 0; i < 8; i++)
				{
					const double At = From + Long * (i / 2 + 0.5) / 4;
					const Vec2 P = E->path.At(At) + E->path.Direction(At).Left() * ((i % 2 ? 1 : -1) * (Off + 5));
					State = Join(State, Land.Height(P.x, P.y));
				}
				FRvThingPtr T = Want(ERvNear::Slope, uint64(Id) << 8 | uint64(Part & 255), ToV(Mid), State, Long / 2);
				if (!T) continue;
				if (!bGathered) { bGathered = true; Gather(L, 22); }
				for (int32 Side = 0; Side < 2; Side++)
				{
					art::SlopeArt Art;
					Art.length = Long; Art.seed = (uint64(Id) << 9 | uint64(Part)) * 2 + Side; Art.track = bTrack; Art.clime = Clime;
					Art.dry = Clime != art::Clime::Hot || RvDryAt(Land, Mid.XY());
					Art.along = [E, Side, From, Long, Off](double At) {
						const double Where = From + FMath::Clamp(At, 0.0, Long);
						const Vec2 Out2 = E->path.Direction(Where).Left() * (Side ? 1.0 : -1.0), Q = E->path.At(Where) + Out2 * Off;
						art::Frame F;
						F.o = {Q.x, Q.y, E->Z(Where)};
						F.x = {Out2.x, Out2.y, 0};
						F.y = {-Out2.y, Out2.x, 0};
						return F;
					};
					Art.ground = [this](double X, double Y) { return Land.Height(X, Y); };
					Art.taken = [this, &L](double X, double Y, double Room) { return Full(L, X, Y, Room, true); };
					T->Add(art::BuildSlope(Art));
				}
			}
		}
	}

	/* ---- Lookouts beside beautiful lines: at most one in each square kilometre. ---- */
	/* Where passengers pay more, as in rv/scenic.h, and nothing stands right before it. */
	void Views()
	{
		if (!RvHas(ERvNear::View) || !Now.Map) return;
		constexpr double CELL = 1000;
		constexpr int32 TRIES = 40;
		struct FTry { const Edge* E; double At; Vec2 Out; Vec2 P; };
		const double R = FarOf(ERvNear::View) * 1.12 * Ask.Reach;
		const art::Clime Clime = RvClimeOf(Now.Map.get());
		for (int32 Cy = FMath::FloorToInt32((Ask.Eye.Y - R) / CELL); Cy <= FMath::FloorToInt32((Ask.Eye.Y + R) / CELL); Cy++)
			for (int32 Cx = FMath::FloorToInt32((Ask.Eye.X - R) / CELL); Cx <= FMath::FloorToInt32((Ask.Eye.X + R) / CELL); Cx++)
			{
				const Vec2 Low2{Cx * CELL, Cy * CELL}, High2 = Low2 + Vec2(CELL, CELL), Mid = Low2 + Vec2(CELL / 2, CELL / 2);
				std::vector<const Edge*> Lines;
				uint32 State = Now.Homes ? uint32(Now.Homes->Near(Low2, High2).size()) : 1;
				for (const uint32 Id : Now.Net->Near(Low2.x, Low2.y, High2.x, High2.y))
				{
					State = Join(State, Id);
					const Edge* E = Now.Net->GetEdge(Id);
					if (E && E->Length() - E->cut_a - E->cut_b > 60 && (E->kind == Kind::Track || (E->kind == Kind::Road && (E->road == RoadKind::Country || E->road == RoadKind::Avenue || E->road == RoadKind::Highway)))) Lines.push_back(E);
				}
				if (Lines.empty()) continue;
				/* The same places each time, as long as the lines stay. */
				std::sort(Lines.begin(), Lines.end(), [](const Edge* A, const Edge* B) { return A->id < B->id; });
				const uint64 Id = uint64(uint32(Cy + 4096)) << 16 | uint32(Cx + 4096);
				TArray<FTry> Tries;
				for (int32 i = 0; i < TRIES; i++)
				{
					const uint32 Dice = HashCombineFast(uint32(Id) * 2654435761u, uint32(i / 2) * 40503u + 11);
					const Edge* E = Lines[Dice % Lines.size()];
					const double From = E->cut_a + 25, At = From + (E->Length() - E->cut_b - 25 - From) * ((Dice >> 12) % 1000) / 1000.0;
					const double Off = E->kind == Kind::Track ? 9 : SpecOf(E->road).half + SpecOf(E->road).side + 4;
					const Vec2 Aside = E->path.Direction(At).Left() * (i % 2 ? 1.0 : -1.0), P = E->path.At(At) + Aside * Off;
					if (P.x < Low2.x || P.y < Low2.y || P.x >= High2.x || P.y >= High2.y) continue; // Belongs to the next square.
					Tries.Add({E, At, Aside, P});
					State = Join(State, Land.Height(P.x, P.y)); State = Join(State, Land.Height(P.x + Aside.x * 28, P.y + Aside.y * 28)); State = Join(State, uint32(OwnerOf(More.Lands.get(), P)));
				}
				FRvThingPtr T = Want(ERvNear::View, Id, FVector(Mid.x, Mid.y, Land.Height(Mid.x, Mid.y)), State, CELL * 0.7);
				if (!T) continue;
				for (const FTry& Q : Tries)
				{
					art::ViewAsk View;
					View.from = {Q.P.x, Q.P.y, 0}; View.out = std::atan2(Q.Out.y, Q.Out.x);
					View.ground = [this](double X, double Y) { return Land.Height(X, Y); };
					View.water = [this](double X, double Y) { return Wet(X, Y); };
					double Turn = 0;
					if (!ScenicPay(ViewAt(Land, Now.Trees.get(), Q.P)) || art::ViewFrom(View, Turn) <= 0 || !FreeForView(*Q.E, Q.P, Q.Out)) continue;
					art::ViewArt Art;
					/* It stands along the line, so that nothing of it comes near the track. */
					Art.frame.o = {Q.P.x, Q.P.y, Land.Height(Q.P.x, Q.P.y)}; Art.frame.x = {Q.Out.x, Q.Out.y, 0}; Art.frame.y = {-Q.Out.y, Q.Out.x, 0};
					Art.clime = Clime; Art.dry = Clime != art::Clime::Hot || RvDryAt(Land, Q.P); Art.year = Now.Date.year; Art.seed = Id * 31 + 7;
					Art.ground = View.ground;
					const art::ViewLook Look = art::BuildView(Art);
					if (Look.still.empty()) continue;
					T->Middle = FVector(Q.P.x, Q.P.y, Art.frame.o.z);
					T->Add(Look.still);
					T->Crew = Look.crew; T->Seats = Look.seats;
					break;
				}
			}
	}
	/** Nothing stands where the lookout and its picnic come, and no wood right before it. */
	bool FreeForView(const Edge& E, const Vec2& P, const Vec2& Out2) const
	{
		if (OwnerOf(More.Lands.get(), P)) return false;
		if (Now.Homes && !Now.Homes->Near(P - Vec2(55, 55), P + Vec2(55, 55)).empty()) return false; // Gardens and parks of a town have trees of their own.
		FBeside L;
		AroundLine(E, 0, L);
		Gather(L, 60);
		for (const double X : {-1.0, 1.5, 4.0}) for (const double Y : {-7.0, -4.5, -2.0, 0.0, 2.0, 4.5, 7.0}) { const Vec2 Q = P + Out2 * X + Out2.Left() * Y; if (Full(L, Q.x, Q.y, 1)) return false; }
		int32 Before = 0;
		for (const Tree& Q : L.Trees) { const Vec2 D = Q.p - P; const double X = D.x * Out2.x + D.y * Out2.y; Before += X > 3 && X < 45 && FMath::Abs(D.x * Out2.y - D.y * Out2.x) < 4 + X / 3; }
		if (Before > 5) return false;
		/* Nor in a field. */
		const Place Here = Around();
		if (Now.Sites) for (const SitePtr& S : *Now.Sites) if (SpecOf(S->kind).fields && (S->Middle() - P).Length() < 2500) for (const Field& F : FieldsOf(*S, Here))
		{
			const Vec2 C = (F.corner[0] + F.corner[1] + F.corner[2] + F.corner[3]) * 0.25;
			double Wide = 0;
			for (const Vec2& K : F.corner) Wide = FMath::Max(Wide, (K - C).Length());
			if ((C - P).Length() < Wide + 6) return false;
		}
		return true;
	}

	/* ---- Loose rocks. ---- */
	/** Groups of dry plants and stones on the bare sand of a desert, which else has nothing but a cactus here and there. -RvNoScrub. */
	void Scrub(FRvThing& T, const Vec2& At) const
	{
		constexpr int32 KINDS[] = {art::piece::DUNE_GRASS, art::piece::DUNE_GRASS, art::piece::GORSE, art::piece::PEBBLES, art::piece::ROCKS};
		art::Random Dice(uint64(uint32(FMath::RoundToInt32(At.x))) * 7919 + uint64(uint32(FMath::RoundToInt32(At.y))) + 23);
		std::vector<art::Placement> Out2;
		for (int32 Group = 0; Group < 16; Group++)
		{
			const Vec2 Mid{At.x + Dice.In(0, SQUARE), At.y + Dice.In(0, SQUARE)};
			for (int32 i = 0, Many = 1 + Dice.Below(5); i < Many; i++)
			{
				const int32 Kind = KINDS[Dice.Below(5)];
				const double X = Mid.x + Dice.Around(4), Y = Mid.y + Dice.Around(4), Size = Dice.In(0.6, 1.3), Turn = Dice.In(0, 6), Z = Land.Height(X, Y);
				if (Land.CoverAt(X, Y, Z).desert < 0.6f || Land.Kept(FMath::RoundToInt32(X), FMath::RoundToInt32(Y)) > 60 || Land.Water(X, Y) != Terrain::NO_WATER) continue;
				if (!Now.Net->Near(X - 9, Y - 9, X + 9, Y + 9).empty() || (Now.Homes && Now.Homes->At({X, Y}, 3))) continue;
				if (std::any_of(Now.Sites->begin(), Now.Sites->end(), [&](const SitePtr& S) { return (S->Middle() - Vec2{X, Y}).Length() < 110; })) continue;
				const bool bStone = Kind == art::piece::PEBBLES || Kind == art::piece::ROCKS;
				art::Placement P;
				P.piece = Kind; P.scale = Kind == art::piece::ROCKS ? Size * 0.4 : Size;
				if (bStone) P.tint = art::V3{1.22, 0.92, 0.66}; // The stones of PutRock in a desert.
				P.frame = art::Frame{}.Moved({X, Y, Z - 0.05 * Size}).Turned(Turn);
				Out2.push_back(P);
			}
		}
		T.Add(Out2);
	}
	void Rocks()
	{
		if (!RvHas(ERvNear::Rock) || !Now.Map || !Now.Sites) return;
		const double R = FarOf(ERvNear::Rock) * 1.12 * Ask.Reach;
		const Place Here = Around();
		const art::Clime Clime = RvClimeOf(Now.Map.get());
		static const bool bScrub = RvHas(TEXT("Scrub"));
		for (int32 Cy = FMath::FloorToInt32((Ask.Eye.Y - R) / SQUARE); Cy <= FMath::FloorToInt32((Ask.Eye.Y + R) / SQUARE); Cy++)
			for (int32 Cx = FMath::FloorToInt32((Ask.Eye.X - R) / SQUARE); Cx <= FMath::FloorToInt32((Ask.Eye.X + R) / SQUARE); Cx++)
			{
				const Vec2 At{Cx * SQUARE, Cy * SQUARE}, Mid = At + Vec2(SQUARE / 2, SQUARE / 2);
				if (!Now.Map->Inside(Mid.x, Mid.y, 0)) continue;
				uint32 State = 1;
				for (const uint32 Id : Now.Net->Near(At.x, At.y, At.x + SQUARE, At.y + SQUARE)) State = Join(State, Id);
				if (Now.Homes) State = Join(State, uint32(Now.Homes->Near(At, At + Vec2(SQUARE, SQUARE)).size()));
				/* The land may be moved, and land may be bought. */
				for (int32 i = 0; i < 9; i++) { const Vec2 P = At + Vec2((i % 3 + 0.5) * SQUARE / 3, (i / 3 + 0.5) * SQUARE / 3); State = Join(State, Land.Height(P.x, P.y)); State = Join(State, uint32(OwnerOf(More.Lands.get(), P))); }
				FRvThingPtr T = Want(ERvNear::Rock, uint64(uint32(Cy + 4096)) << 16 | uint32(Cx + 4096), FVector(Mid.x, Mid.y, Land.Height(Mid.x, Mid.y)), State, SQUARE * 0.7);
				if (!T) continue;
				for (const Stone& S : StonesIn(Here, *Now.Sites, {At.x, At.y, At.x + SQUARE, At.y + SQUARE}))
				{
					art::RockArt Art;
					Art.kind = art::RockArt::Kind(S.kind); Art.at = ToA(S.p); Art.size = S.size; Art.turn = S.turn;
					Art.seed = uint64(FMath::RoundToInt32(S.p.x * 100)) * 7919 + uint64(FMath::RoundToInt32(S.p.y * 100));
					Art.clime = Clime; Art.dry = Clime != art::Clime::Hot || RvDryAt(Land, S.p.XY());
					Art.ground = [this](double X, double Y) { return Land.Height(X, Y); };
					std::vector<art::Placement> Out2;
					art::PutRock(Art, Out2);
					T->Add(Out2);
				}
				if (Clime == art::Clime::Hot && bScrub) Scrub(*T, At);
			}
	}
	/* ---- Between the fields that M_Land paints: hedges, low walls and wild strips. The fields of farms have their own. ---- */
	void Hedges()
	{
		if (!RvHas(ERvNear::Hedge) || !Now.Map || !Now.Sites) return;
		const double R = FarOf(ERvNear::Hedge) * 1.12 * Ask.Reach;
		const Place Here = Around();
		TMap<uint32, std::vector<Field>> Known;
		const art::Clime Clime = RvClimeOf(Now.Map.get());
		for (int32 Cy = FMath::FloorToInt32((Ask.Eye.Y - R) / SQUARE); Cy <= FMath::FloorToInt32((Ask.Eye.Y + R) / SQUARE); Cy++)
			for (int32 Cx = FMath::FloorToInt32((Ask.Eye.X - R) / SQUARE); Cx <= FMath::FloorToInt32((Ask.Eye.X + R) / SQUARE); Cx++)
			{
				const Vec2 At{Cx * SQUARE, Cy * SQUARE}, To = At + Vec2(SQUARE, SQUARE), Mid = At + Vec2(SQUARE / 2, SQUARE / 2);
				if (!Now.Map->Inside(Mid.x, Mid.y, 0)) continue;
				uint32 State = 1;
				float Farm = 0;
				/* The land may be moved. */
				for (int32 i = 0; i < 16; i++) { const Vec2 P = At + Vec2(i % 4 * SQUARE / 3, i / 4 * SQUARE / 3); const double High = Land.Height(P.x, P.y); State = Join(State, High); Farm = FMath::Max(Farm, Land.CoverAt(P.x, P.y, High).farm); }
				if (Farm < 0.4f) continue;
				const std::vector<uint32> Lines = Now.Net->Near(At.x - 12, At.y - 12, To.x + 12, To.y + 12);
				for (const uint32 Id : Lines) State = JoinEdge(State, Id);
				if (Now.Homes) State = Join(State, uint32(Now.Homes->Near(At, To).size()));
				std::vector<SitePtr> Close;
				for (const SitePtr& S : *Now.Sites) if ((S->Middle() - Mid).Length() < 2500) if (SpecOf(S->kind).fields || (S->Middle() - Mid).Length() < 250) { Close.push_back(S); State = Join(State, S->id); }
				const std::vector<Paved> Built = PavedIn(Now.Layout.get(), Now.Rails.get(), Now.Lanes ? Now.Lanes->streets.get() : nullptr, At - Vec2(20, 20), To + Vec2(20, 20));
				State = Join(State, uint32(Built.size()));
				FRvThingPtr T = Want(ERvNear::Hedge, uint64(uint32(Cy + 4096)) << 16 | uint32(Cx + 4096), FVector(Mid.x, Mid.y, Land.Height(Mid.x, Mid.y)), State, SQUARE * 0.7);
				if (!T) continue;
				std::vector<Field> Fields;
				for (const SitePtr& S : Close) if (SpecOf(S->kind).fields)
				{
					std::vector<Field>* Of = Known.Find(S->id);
					if (!Of) Of = &Known.Add(S->id, FieldsOf(*S, Here));
					Fields.insert(Fields.end(), Of->begin(), Of->end());
				}
				art::FieldEdgeArt Art;
				Art.x = At.x; Art.y = At.y; Art.size = SQUARE; Art.clime = Clime; Art.dry = Clime != art::Clime::Hot || RvDryAt(Land, Mid);
				Art.ground = [this](double X, double Y) { return Land.Height(X, Y); };
				Art.free = [&](double X, double Y) {
					const Vec2 P{X, Y};
					const Cover C = Land.CoverAt(X, Y, Land.Height(X, Y));
					if (Clime == art::Clime::Hot && Art.dry && Now.Towns && std::any_of(Now.Towns->begin(), Now.Towns->end(), [&](const TownSpot& S) { return (P - S.centre).Length() < S.radius; })) return false; // Sand: see PaintTowns.
					if (C.farm < 0.55f || C.town > 0.3f || C.rock > 0.5f || Wet(X, Y) || (Now.Homes && Now.Homes->At(P, 3))) return false;
					for (const uint32 Id : Lines) if (const Edge* E = Now.Net->GetEdge(Id)) if (NearestOf(*E, P).distance < (E->kind == Kind::Road ? SpecOf(E->road).half + SpecOf(E->road).side : RulesOf(*E).side) + 4) return false;
					for (const Paved& B : Built) if ((B.p - P).Length() < B.radius + 3) return false;
					for (const SitePtr& S : Close) for (const WorksSite::Part& Part : S->parts) if ((Part.p.XY() - P).Length() < FMath::Max(Part.width, Part.depth) * 0.71 + 6) return false;
					for (const Field& F : Fields)
					{
						/* Inside, or less than 5 m from it. The corners go around in one direction. */
						double Least = 1e9, Most = -1e9;
						for (int32 i = 0; i < 4; i++)
						{
							const Vec2 A = F.corner[i], Way = F.corner[(i + 1) % 4] - A, To2 = P - A;
							const double Off = (Way.x * To2.y - Way.y * To2.x) / FMath::Max(Way.Length(), 0.1);
							Least = FMath::Min(Least, Off); Most = FMath::Max(Most, Off);
						}
						if (Least > -5 || Most < 5) return false;
					}
					return true;
				};
				T->Add(art::BuildFieldEdges(Art));
			}
	}
	/* ---- What grows at the foot of trees that stand alone, so that they don't look put down on a lawn. A wood has a floor of its own. ---- */
	void Feet()
	{
		if (!RvHas(ERvNear::Foot) || !Now.Map || !Now.Trees) return;
		const double R = FarOf(ERvNear::Foot) * 1.12 * Ask.Reach;
		const art::Clime Clime = RvClimeOf(Now.Map.get());
		for (int32 Cy = FMath::FloorToInt32((Ask.Eye.Y - R) / SQUARE); Cy <= FMath::FloorToInt32((Ask.Eye.Y + R) / SQUARE); Cy++)
			for (int32 Cx = FMath::FloorToInt32((Ask.Eye.X - R) / SQUARE); Cx <= FMath::FloorToInt32((Ask.Eye.X + R) / SQUARE); Cx++)
			{
				const Vec2 At{Cx * SQUARE, Cy * SQUARE}, Mid = At + Vec2(SQUARE / 2, SQUARE / 2);
				if (!Now.Map->Inside(Mid.x, Mid.y, 0)) continue;
				std::vector<Tree> Near = Now.Trees->In(At - Vec2(14, 14), At + Vec2(SQUARE + 14, SQUARE + 14)), Lone;
				uint32 State = 1;
				for (const Tree& Q : Near)
				{
					if (Q.p.x < At.x || Q.p.y < At.y || Q.p.x >= At.x + SQUARE || Q.p.y >= At.y + SQUARE || Q.size < 0.5f || Q.kind == TreeKind::Bush || Q.kind == TreeKind::Cactus) continue;
					int32 Others = 0;
					for (size_t i = 0; i < Near.size() && Others <= 4; i++) Others += (Near[i].p - Q.p).Length() < 14;
					if (Others > 4 || Lone.size() >= 24) continue;
					const double High = Land.Height(Q.p.x, Q.p.y);
					if (Land.CoverAt(Q.p.x, Q.p.y, High).town >= 0.3) continue; // In a town many have a seat around them.
					Lone.push_back(Q);
					State = Join(Join(Join(State, Q.p.x), Q.p.y), High); // The land may be moved.
				}
				if (Lone.empty()) continue;
				FRvThingPtr T = Want(ERvNear::Foot, uint64(uint32(Cy + 4096)) << 16 | uint32(Cx + 4096), FVector(Mid.x, Mid.y, Land.Height(Mid.x, Mid.y)), State, SQUARE * 0.7);
				if (!T) continue;
				std::vector<art::Placement> Found;
				for (const Tree& Q : Lone)
				{
					art::Random Dice(uint64(uint32(FMath::RoundToInt32(Q.p.x * 10))) * 7919 + uint64(uint32(FMath::RoundToInt32(Q.p.y * 10))));
					constexpr int32 MILD[] = {art::piece::GRASS, art::piece::FERN, art::piece::MEADOW, art::piece::BUSH, art::piece::MEADOW}, COLD[] = {art::piece::FERN, art::piece::GRASS, art::piece::SEDGE, art::piece::ROCKS, art::piece::MEADOW}, DRY[] = {art::piece::DUNE_GRASS, art::piece::GORSE, art::piece::DUNE_GRASS, art::piece::ROCKS, art::piece::GRASS}, SWEET[] = {art::piece::FLOWERS, art::piece::MEADOW, art::piece::BUSH, art::piece::FLOWERS, art::piece::GRASS};
					const bool bDry = Clime == art::Clime::Hot && RvDryAt(Land, Q.p);
					const double Turn = Dice.In(0, 2 * UE_DOUBLE_PI);
					const int32 Many = 1 + Dice.Below(3);
					for (int32 i = 0; i < Many; i++)
					{
						const int32 Which = (bDry ? DRY : Clime == art::Clime::Cold ? COLD : Clime == art::Clime::Toy ? SWEET : MILD)[Dice.Below(5)];
						const double A = Turn + i * 1.3 + Dice.Around(0.4), Off = Dice.In(0.45, 1.3), X = Q.p.x + Off * FMath::Cos(A), Y = Q.p.y + Off * FMath::Sin(A);
						if (Land.Water(X, Y) != Terrain::NO_WATER) continue;
						art::Placement P;
						P.piece = Which; P.scale = Dice.In(0.7, 1.2); 
						P.frame = art::Frame{}.Moved({X, Y, Land.Height(X, Y) - 0.04}).Turned(Dice.In(0, 6));
						Found.push_back(P);
					}
				}
				T->Add(Found);
			}
	}

	/* ---- What comes by itself around something new: rvart/nook.h. ---- */
	/** Another number when a road or a building came or went around it, or the land was moved. */
	uint32 AroundPlace(const Vec2& P, double Reach, uint32 State) const
	{
		const Vec2 R{Reach, Reach};
		for (const uint32 Id : Now.Net->Near(P.x - Reach, P.y - Reach, P.x + Reach, P.y + Reach)) State = JoinEdge(State, Id);
		if (Now.Homes) for (const BuildingPtr& H : Now.Homes->Near(P - R, P + R)) State = Join(State, H->id);
		if (Now.Trees && Reach < 20) State = Join(State, uint32(Now.Trees->In(P - R, P + R).size()));
		for (int32 i = 0; i < 9; i++) State = Join(State, Land.Height(P.x + (i % 3 - 1) * Reach / 2, P.y + (i / 3 - 1) * Reach / 2));
		return State;
	}
	void Stops()
	{
		if (!Now.Layout || !Now.Map || !Now.Homes || !Now.Lanes) return;
		const art::Clime Clime = RvClimeOf(Now.Map.get());
		for (const auto& [Id, B] : Now.Layout->berths)
		{
			if (B.yard || B.line.empty() || (B.kind != StopKind::Bus && B.kind != StopKind::Truck)) continue;
			const Vec2 P = B.line[B.line.size() / 2];
			const double Far = Away(P.x, P.y);
			if (Far > (FarOf(ERvNear::Path) + art::TrailAsk::REACH) * 1.12 * Ask.Reach) continue;
			const FVector Mid(P.x, P.y, Land.Height(P.x, P.y));
			const bool bDry = Clime != art::Clime::Hot || RvDryAt(Land, P);
			const auto Ground = [this](double X, double Y) { return Land.Height(X, Y); };
			/* Of stops close together only the oldest has paths: see RvPaths. */
			uint32 Others = 1;
			for (const auto& [Id2, B2] : Now.Layout->berths) if (!B2.yard && B2.kind == StopKind::Bus && !B2.line.empty() && (B2.line[B2.line.size() / 2] - P).Length() < 45) Others = Join(Others, Id2);
			if (RvHas(ERvNear::Path) && B.kind == StopKind::Bus) if (FRvThingPtr T = Want(ERvNear::Path, Id, Mid, AroundPlace(P, art::TrailAsk::REACH, Others), art::TrailAsk::REACH))
			{
				art::Shape Earth;
				int32 Number = 0;
				for (const std::vector<art::V3>& Line : RvPaths(Land, Now, B))
				{
					art::TrailArt Art;
					Art.line = Line; Art.seed = uint64(Id) * 16 + Number++; Art.clime = Clime; Art.dry = bDry; Art.ground = Ground;
					T->Add(art::BuildTrail(Art, Earth));
				}
				Body(*T, Earth);
			}
			Corner(uint64(Id) * 2, P, Others, [&] { return RvCorners(Land, Now, B, B.kind == StopKind::Bus ? RvPaths(Land, Now, B) : std::vector<std::vector<art::V3>>()); });
		}
		/* Depots for buses, trucks and trams. */
		if (Now.Lanes->streets) for (const auto& [Id, Y] : Now.Lanes->streets->yards) Corner(uint64(Id) * 2 + 1, Y.p.XY(), 1, [&, &Y2 = Y] { return RvCorners(Land, Now, Y2); });
	}
	template <class F> void Corner(uint64 Id, const Vec2& P, uint32 Others, const F& Places)
	{
		if (!RvHas(ERvNear::Corner) || Away(P.x, P.y) > (FarOf(ERvNear::Corner) + 12) * 1.12 * Ask.Reach) return;
		FRvThingPtr T = Want(ERvNear::Corner, Id, FVector(P.x, P.y, Land.Height(P.x, P.y)), AroundPlace(P, 19, Join(Others, uint32(Now.Date.year / 5))), 12);
		if (!T) return;
		int32 Number = 0;
		for (const art::Frame& At : Places())
		{
			art::NookArt Art;
			Art.frame = At; Art.seed = Id * 4 + Number; Art.year = Now.Date.year; Art.clime = RvClimeOf(Now.Map.get()); Art.dry = Art.clime != art::Clime::Hot || RvDryAt(Land, P);
			Art.ground = [this](double X, double Y) { return Land.Height(X, Y); };
			Art.lamp = Number++ == 0; // The lamps of the street make room for a stop and a gate: see FBuilder::AddKerbsides.
			const std::vector<art::Placement> Found = art::BuildNook(Art);
			T->Add(Found);
			art::LampsOf(Found, {}, T->Lights);
		}
	}
	/** Streets of towns that run above the land beside them. */
	void Stairs()
	{
		if (!RvHas(ERvNear::Stair) || !Now.Map) return;
		constexpr double ENDS = 6;
		const art::Clime Clime = RvClimeOf(Now.Map.get());
		for (const uint32 Id : Edges(FarOf(ERvNear::Stair) * 1.12))
		{
			const Edge* E = Now.Net->GetEdge(Id);
			if (!E || E->kind != Kind::Road || E->owner != 0 || !SpecOf(E->road).Paved() || SpecOf(E->road).path) continue;
			const RoadSpec& Spec = SpecOf(E->road);
			const double From = E->cut_a + ENDS, Long = E->Length() - E->cut_b - ENDS - From, Off = Spec.half + Spec.side;
			if (Long < 8) continue;
			const Vec3 Mid = E->At(E->Length() / 2);
			if (Away(Mid.x, Mid.y) - Long / 2 > FarOf(ERvNear::Stair) * 1.12 * Ask.Reach) continue;
			/* Most streets lie as high as the land. */
			bool bFalls = false;
			for (double S = 2; S < Long && !bFalls; S += 4) for (const double Side : {-1.0, 1.0})
			{
				const Vec2 Q = E->path.At(From + S) + E->path.Direction(From + S).Left() * (Side * (Off + 4));
				bFalls |= E->Z(From + S) - Land.Height(Q.x, Q.y) > 0.7;
			}
			if (!bFalls) continue;
			FBeside L;
			const uint32 State = AroundLine(*E, AroundPlace(Mid.XY(), E->Length() / 2 + 16, uint32(E->crossings.size())), L);
			FRvThingPtr T = Want(ERvNear::Stair, Id, ToV(Mid), State, E->Length() / 2);
			if (!T) continue;
			Gather(L, Off + 15);
			int32 High = 0;
			if (Now.Homes) for (const BuildingPtr& H : Now.Homes->Near(Mid.XY() - Vec2(60, 60), Mid.XY() + Vec2(60, 60))) High += H->zone <= Zone::Centre ? 1 : -1;
			for (int32 Side = 0; Side < 2; Side++)
			{
				art::LedgeArt Art;
				Art.length = Long; Art.seed = uint64(Id) * 2 + Side; Art.clime = Clime; Art.dry = Clime != art::Clime::Hot || RvDryAt(Land, Mid.XY()); Art.city = High > 0;
				Art.along = [E, Side, From, Long, Off, Up = Spec.kerb](double At) {
					const double Where = From + FMath::Clamp(At, 0.0, Long);
					const Vec2 Out2 = E->path.Direction(Where).Left() * (Side ? 1.0 : -1.0), Q = E->path.At(Where) + Out2 * Off;
					art::Frame F;
					F.o = {Q.x, Q.y, E->Z(Where) + Up};
					F.x = {Out2.x, Out2.y, 0};
					F.y = {-Out2.y, Out2.x, 0};
					return F;
				};
				Art.ground = [this](double X, double Y) { return Land.Height(X, Y); };
				/* A house close behind it has its door at the street. */
				Art.taken = [this, &L](double X, double Y, double Room) { return Full(L, X, Y, Room, true) || (Now.Homes && Now.Homes->At({X, Y}, 5)); };
				T->Add(art::BuildLedge(Art));
			}
		}
	}

	/** The world for rules that only follow from what is there. */
	Place Around() const
	{
		static const std::vector<House> NoHouses;
		static const std::vector<TownSpot> NoTowns;
		return {&Land, *Now.Net, Now.Houses ? *Now.Houses : NoHouses, Now.Towns ? *Now.Towns : NoTowns, Now.Map.get(), Now.Homes.get(), Now.Layout.get(), Now.Rails.get(), Now.Lanes ? Now.Lanes->streets.get() : nullptr, More.Lands.get()};
	}

	void All()
	{
		Sites(); Greats(); Works(); Heads(); Statues(); Points(); Goods(); Feasts(); Walls(); Roads(); Property(); Banks(); Fences(); TrackSides(); Rocks(); Hedges(); Feet(); Verges(); Ditches(); Slopes(); Views(); Stops(); Stairs();
		for (const auto& [Key, State] : Ask.Have) if (!Seen.Contains(Key)) Out.Gone.Add(Key);
	}
};

} // namespace

std::vector<std::vector<art::V3>> RvPaths(const Terrain& Land, const FRvMoment& Now, const Berth& Stop)
{
	const Edge* E = Now.Net->GetEdge(Stop.edge);
	if (!RvHas(ERvNear::Path) || !E || Stop.line.empty() || !Now.Homes || !Now.Layout) return {};
	const Vec2 P = Stop.line[Stop.line.size() / 2], R{art::TrailAsk::REACH, art::TrailAsk::REACH}, Low = P - R, High = P + R, More{24, 24};
	/* The stop on the other side of the street would give the same paths. */
	for (const auto& [Id, B] : Now.Layout->berths) if (Id < Stop.id && !B.yard && B.kind == StopKind::Bus && !B.line.empty() && (B.line[B.line.size() / 2] - P).Length() < 45) return {};
	art::TrailAsk Ask;
	Ask.from = {P.x, P.y, 0};
	for (const uint32 Id : Now.Net->Near(Low.x, Low.y, High.x, High.y))
	{
		const Edge* O = Now.Net->GetEdge(Id);
		if (!O) continue;
		const bool bRoad = O->kind == Kind::Road, bWalk = bRoad && (SpecOf(O->road).Paved() || SpecOf(O->road).path);
		/* Beside others there may be a ditch, a hedge or a fence. */
		art::TrailAsk::Street S{{}, bWalk ? SpecOf(O->road).half + SpecOf(O->road).side + 0.4 : RulesOf(*O).side + 5, bWalk};
		for (double At = 0; At < O->Length() + 1.5; At += 1.5) if (const Vec2 Q = O->path.At(FMath::Min(At, O->Length())); Q.x > Low.x - 12 && Q.y > Low.y - 12 && Q.x < High.x + 12 && Q.y < High.y + 12) S.line.push_back({Q.x, Q.y, 0});
		if (!S.line.empty()) Ask.streets.push_back(std::move(S));
	}
	for (const BuildingPtr& H : Now.Homes->Near(Low - More, High + More))
	{
		const Vec2 F = H->Front(), Q = H->p.XY(), Door = Q + F * (H->depth / 2 + 4);
		/* 15 m is the deepest garden: see art::YardOf. */
		Ask.plots.push_back({{Q.x, Q.y, 0}, {F.x, F.y, 0}, H->depth / 2 + 15.5, H->depth / 2 + 6, H->width / 2 + 1.6});
		if (!H->empty) Ask.goals.push_back({Door.x, Door.y, 0});
	}
	for (const Paved& C : PavedIn(Now.Layout.get(), Now.Rails.get(), Now.Lanes ? Now.Lanes->streets.get() : nullptr, Low, High)) Ask.spots.push_back({{C.p.x, C.p.y, 0}, C.radius + 1});
	if (Now.Trees) for (const Tree& T : Now.Trees->In(Low, High)) Ask.spots.push_back({{T.p.x, T.p.y, 0}, 0.6});
	if (Now.Sites) for (const SitePtr& S : *Now.Sites) if ((S->Middle() - P).Length() < 300) for (const WorksSite::Part& Q : S->parts) Ask.spots.push_back({{Q.p.x, Q.p.y, 0}, FMath::Sqrt(Q.width * Q.width + Q.depth * Q.depth) / 2 + 3});
	Ask.ground = [&Land](double X, double Y) { return Land.Height(X, Y); };
	Ask.wet = [&Land, &Now, P](double X, double Y) { return Land.Water(X, Y) != Terrain::NO_WATER || (Now.Around && Now.Around->InTheWay({X, Y, Land.Height(X, Y)}, 1.5)); };
	return art::FindTrails(Ask);
}

/** The first two of these where nothing stands. */
static std::vector<art::Frame> FreeCorners(const Terrain& Land, const FRvMoment& Now, const std::vector<art::Frame>& Tries, const std::vector<std::vector<art::V3>>& Paths)
{
	std::vector<art::Frame> Found;
	if (!RvHas(ERvNear::Corner) || !Now.Around) return Found;
	for (art::Frame F : Tries)
	{
		if (Found.size() == 2) break;
		const Vec2 P{F.o.x, F.o.y};
		const double Street = F.o.z;
		F.o.z = Land.Height(P.x, P.y); F.z = {0, 0, 1};
		/* A front garden is 5 m deep at most. */
		bool bFree = FMath::Abs(F.o.z - Street) < 1.2 && !(Now.Homes && Now.Homes->At(P, 6)) && !Now.Around->InTheWay({P.x, P.y, F.o.z}, art::NOOK) && !Now.Around->OnStation({P.x, P.y, F.o.z}, art::NOOK);
		for (int32 K = 0; K < 8 && bFree; K++)
		{
			const double X = P.x + art::NOOK * FMath::Cos(K * UE_DOUBLE_PI / 4), Y = P.y + art::NOOK * FMath::Sin(K * UE_DOUBLE_PI / 4);
			bFree = Land.Water(X, Y) == Terrain::NO_WATER && FMath::Abs(Land.Height(X, Y) - F.o.z) < 0.5;
			for (const uint32 Id : Now.Net->Near(X - 1, Y - 1, X + 1, Y + 1)) if (const Edge* E = Now.Net->GetEdge(Id); E && NearestOf(*E, {X, Y}).distance < RulesOf(*E).side + 0.2) bFree = false;
		}
		if (bFree && Now.Trees) for (const Tree& T : Now.Trees->In(P - Vec2(4, 4), P + Vec2(4, 4))) bFree &= (T.p - P).Length() > art::NOOK + 0.6;
		if (bFree) for (const auto& Line : Paths) for (const art::V3& Q : Line) bFree &= (Vec2{Q.x, Q.y} - P).Length() > art::NOOK + 0.8;
		if (bFree) Found.push_back(F);
	}
	return Found;
}
void RvLoadOf(const FRvMoment& Now, uint32 Station, art::Goods& Goods, art::V3& Colour)
{
	const FRvStationInfo* Info = Now.Infos ? Now.Infos->Stations.FindByPredicate([&](const FRvStationInfo& T) { return T.Id == Station; }) : nullptr;
	if (!Info || Info->Load.kind < 0) return;
	Goods = art::Goods(SpecOf(Cargo(Info->Load.kind)).look);
	Colour = CargoColour(Cargo(Info->Load.kind));
}
std::vector<art::Frame> RvCorners(const Terrain& Land, const FRvMoment& Now, const Berth& Stop, const std::vector<std::vector<art::V3>>& Paths)
{
	art::StopArt Art;
	if (!Now.Lanes || !StopArtOf(*Now.Net, *Now.Lanes, Stop, Now.Date.year, Art)) return {};
	/* The nearest places first: at both ends of the stop, behind its shelter, and further along the street. */
	const double End = Art.length / 2 + 1.5;
	std::vector<art::Frame> Tries;
	for (const auto& [S, Off] : {std::pair{End, 3.0}, std::pair{-End, 3.0}, std::pair{0.0, 5.6}, std::pair{End + 6, 3.0}, std::pair{-End - 6, 3.0}, std::pair{End + 12, 3.0}, std::pair{-End - 12, 3.0}})
	{
		art::Frame F = Art.along(S).Moved({Art.pavement + Off, 0, 0});
		F.x = F.x * -1.0; F.y = F.y * -1.0;
		Tries.push_back(F);
	}
	return FreeCorners(Land, Now, Tries, Paths);
}
std::vector<art::Frame> RvCorners(const Terrain& Land, const FRvMoment& Now, const Yard& Depot)
{
	std::vector<art::Frame> Tries;
	for (const double Deep : {3.2, 9.0}) for (const double Side : {-1.0, 1.0})
	{
		const Vec2 P = Depot.p.XY() + Depot.in * Deep + Depot.in.Left() * (Side * (tune::YARD_WIDE / 2 + art::NOOK + 0.6));
		Tries.push_back(FrameAt({P.x, P.y, Depot.p.z}, Depot.in * -1));
	}
	return FreeCorners(Land, Now, Tries, {});
}

art::GreatArt RvGreatArt(const Terrain& Land, const Building& B, const MapPlan* Map, int32 Year)
{
	art::GreatArt Art;
	const BuildingKind Kind = LikeOf(B.kind);
	/* The larger ones use the kinds of ordinary buildings, see GREAT in Sim/src/great.cpp. */
	Art.kind = B.kind == BuildingKind::Square ? art::Great::Garden : B.kind == BuildingKind::Museum ? art::Great::Museum : B.kind == BuildingKind::GlassTower ? art::Great::Tower : Kind == BuildingKind::MarketHall ? art::Great::MarketHall : Kind == BuildingKind::Theatre ? art::Great::Theatre : Kind == BuildingKind::Stadium ? art::Great::Stadium : art::Great::Park;
	Art.frame = FrameAt(B.p, B.Front());
	Art.width = B.width; Art.depth = B.depth; Art.year = Year; Art.seed = B.seed;
	Art.clime = RvClimeOf(Map); Art.dry = Art.clime != art::Clime::Hot || RvDryAt(Land, B.p.XY());
	Art.ground = [&Land, F = Art.frame](double X, double Y) { const art::V3 Q = F.At({X, Y, 0}); return Land.Height(Q.x, Q.y) - F.o.z; };
	return Art;
}

/** The town to which this place belongs. Null: none. */
static const TownSpot* TownAround(const std::vector<TownSpot>& Towns, Vec2 P)
{
	const TownSpot* Town = nullptr;
	double Least = 120; // Metres beyond the last houses where a road or station still belongs to the town.
	for (const TownSpot& S : Towns) if (const double Out = (P - S.centre).Length() - S.radius; Out < Least) { Least = Out; Town = &S; }
	return Town;
}

int32 RvDustAt(const std::vector<TownSpot>* Towns, Vec2 P)
{
	static const bool bOn = RvHas(TEXT("CityDust"));
	const TownSpot* Town = bOn && Towns ? TownAround(*Towns, P) : nullptr;
	return !Town || Town->people < 1000 ? 0 : Town->people < 4000 ? 1 : 2; // As the rules count, see RvFolkAt.
}

art::Folk RvFolkAt(const FRvMoment& Now, Vec2 P)
{
	static const bool bFolk = RvHas(TEXT("Folk"));
	if (!bFolk || !Now.Towns || !Now.Homes) return art::Folk::City;
	const TownSpot* Town = TownAround(*Now.Towns, P);
	/* As the rules count: a village has less than 1000 people, and a city 4000 or more. */
	if (!Town || Town->people < 1000) return art::Folk::Country;
	if (Town->people < 4000) return art::Folk::City;
	int32 Floors = 0;
	for (const BuildingPtr& B : Now.Homes->Near(P - Vec2(90, 90), P + Vec2(90, 90))) if ((B->kind == BuildingKind::Offices || B->kind == BuildingKind::GlassTower) && B->great == GreatStep::None && !B->empty) Floors += B->floors;
	return Floors >= 12 ? art::Folk::Office : art::Folk::City; // Two or three houses with offices, or one glass tower.
}

TSharedPtr<FRvNearFound> FindNear(const Terrain& Land, const FRvNearAsk& Ask)
{
	TSharedPtr<FRvNearFound> Found = MakeShared<FRvNearFound>();
	if (!Ask.Now || !Ask.Now->More || !Ask.Now->Net) return Found;
	FFinder F(Land, Ask);
	F.All();
	*Found = MoveTemp(F.Out);
	return Found;
}

void PoseNear(const FRvThing& T, const FRvMoment& Now, const FRvNearPose& Pose, std::vector<art::Placement>& Out)
{
	const double Far = FVector::Dist(T.Middle, FVector(Pose.View.eye.x, Pose.View.eye.y, Pose.View.eye.z));
	if (Far < 700) for (const art::Mover& M : T.Moving) { art::Placement P = M.part; P.frame = art::MovedAt(M, Pose.Seconds); Out.push_back(P); }
	if (Far < 500 && !T.Machines.machines.empty() && !Pose.bNight) art::PoseMachines(T.Machines, Pose.View.seconds, T.Seed, Out);
	if (!T.People.empty() && Far < 600)
	{
		art::LifeView View = Pose.View;
		View.far = Pose.Whole < 0 ? 0 : 120; View.folk = T.Folk;
		const FRvCrowd* Crowd = Now.More ? Now.More->Crowds.Find(T.Station) : nullptr;
		const size_t There = Crowd ? std::min(T.People.size(), size_t(Crowd->At(T.Place))) : 0;
		art::PoseWaiters(std::span(T.People).first(There), View, FMath::Max(0, Pose.Whole), Out);
	}
	/* By night nobody works, but a feast goes on. */
	if (!T.Crew.empty() && Far < Pose.View.far + 80 && (T.What == ERvNear::Feast || !Pose.bNight)) art::PoseCrew(T.Crew, T.What != ERvNear::Feast && T.What != ERvNear::View, T.Seed, Pose.View, Out);
	if (!Pose.bNight && !Pose.bStorm && Far < Pose.View.far + 80) for (size_t i = 0; i < T.Seats.size(); i++) art::PoseSitter(T.Seats[i], T.Seed * 31 + i, Pose.View, Out);
	if (T.What == ERvNear::Feast && Far < 300) art::PoseConfetti(T.Feast, double(Pose.Tick - T.FeastTick) * World::STEP, Out);
	if (!T.Boats.empty() && !Pose.bNight && !Pose.bStorm)
	{
		/* Out of the way of ships. */
		std::vector<art::Course> Free;
		for (const art::Course& C : T.Boats)
		{
			bool bShip = false;
			for (const FRvShipView& S : Now.Ships) bShip |= FVector2D::Distance(S.P, FVector2D(C.middle.x, C.middle.y)) < FMath::Max(C.long_, C.wide) + 45;
			if (!bShip) Free.push_back(C);
		}
		art::LifeView View = Pose.View;
		View.far = 380;
		art::PoseBoats(Free, View, Pose.Wind, Out);
	}
	for (const art::TollArt& A : T.Tolls)
	{
		if (Far > 600) break;
		/* The arm goes up while a vehicle comes near, so it needs no memory: 15 m before it until 5 m behind. */
		double Open = 0;
		const FVector Gate(A.edge.o.x, A.edge.o.y, A.edge.o.z), Back(A.edge.x.x, A.edge.x.y, 0);
		for (const FRvRoadView& V : Now.Wheels)
		{
			if (V.Holds.IsEmpty() || FVector::DistSquared(V.Holds[0], Gate) > 900) continue;
			const double Before = FVector::DotProduct(V.Holds[0] - Gate, Back), Behind = FVector::DotProduct(V.Holds.Last() - Gate, Back);
			const double Aside = FMath::Abs(FVector::DotProduct(V.Holds[0] - Gate, FVector(-Back.Y, Back.X, 0)));
			if (Aside > A.width + 1) continue;
			Open = FMath::Max(Open, Before > 0 ? FMath::Clamp((22 - Before) / 9, 0.0, 1.0) : FMath::Clamp((Behind + 8) / 5, 0.0, 1.0));
		}
		art::PoseTollArm(A, FMath::SmoothStep(0.0, 1.0, Open), Out);
	}
}

void PoseTroubles(const FRvMoment& Now, const Terrain& Land, const FVector& Eye, double Part, std::vector<art::Placement>& Out, std::vector<art::Mark>& Marks, double& Shake)
{
	static const bool bShow = RvHas(TEXT("Troubles"));
	if (!bShow || !Now.More) return;
	static_assert(int(art::TroubleArt::Kind::End) == int(DisasterKind::COUNT) && int(art::TroubleArt::Phase::End) == int(Disaster::Phase::COUNT));
	for (const Disaster& D : Now.More->Troubles)
	{
		art::TroubleArt Art;
		Art.kind = art::TroubleArt::Kind(D.kind); Art.phase = art::TroubleArt::Phase(D.phase);
		Art.part = D.Part(int64(Now.Tick), Part);
		Art.seconds = Art.part * D.length * World::STEP;
		Art.seed = D.seed;
		Art.at = ToA(D.Where(int64(Now.Tick), Part)); Art.from = ToA(D.from); Art.to = ToA(D.to);
		const double Far = FVector::Dist(FVector(Art.at.x, Art.at.y, Art.at.z), Eye);
		if (Far > 5000) continue;
		Art.ground = [&Land](double X, double Y) { return Land.Height(X, Y); };
		art::TroubleLook Look;
		art::PoseTrouble(Art, Look);
		Out.insert(Out.end(), Look.parts.begin(), Look.parts.end());
		Marks.insert(Marks.end(), Look.marks.begin(), Look.marks.end());
		Shake = FMath::Max(Shake, Look.shake * FMath::Clamp(1.5 - Far / 400, 0.0, 1.0));
	}
}
