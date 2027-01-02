#include "RvHomes.h"
#include "RvOwn.h"
#include "rvart/nook.h"
#include "rvart/far.h"
#include "rvart/place.h"
#include "rvart/panel.h"
#include "rvart/yard.h"
#include "rv/coach.h"
#include "rvart/head.h"
#include "rv/coach.h"
#include "rv/economy.h"
#include "RvLines.h"
#include "RvNear.h"
#include <atomic>

using namespace rv;

FTransform PlaceOf(const art::Placement& P)
{
	const art::Frame& F = P.frame;
	auto V = [](art::V3 A) { return FVector(A.x, A.y, A.z); };
	return FTransform(FQuat(FMatrix(V(F.x), V(F.y), V(F.z), FVector::ZeroVector)), V(F.o) * 100, V(P.stretch) * P.scale);
}

art::Frame FrameAt(const Vec3& P, Vec2 Way)
{
	art::Frame F;
	F.o = {P.x, P.y, P.z};
	F.x = {Way.x, Way.y, 0};
	F.y = {-Way.y, Way.x, 0};
	return F;
}

/* For each company and kind of vehicle its first colour and 1, and 256 times its second one. 0: not known yet. The last one is that of the whole company. */
static std::atomic<uint16> GPaints[256][int32(Livery::COUNT) + 1];
static std::atomic<uint32> GPaintTurn{0};
static int32 PaintNumber(uint8 Company, Livery Kind)
{
	const int32 Known = GPaints[Company][int32(Kind)].load(std::memory_order_relaxed);
	return Known ? (Known & 255) - 1 : FMath::Max(0, int32(Company) - 1);
}
art::V3 RvPaint(uint8 Company, Livery Kind) { return art::PaintOf(PaintNumber(Company, Kind)); }
art::V3 RvPaints(uint8 Company, Livery Kind)
{
	const int32 First = PaintNumber(Company, Kind), Second = GPaints[Company][int32(Kind)].load(std::memory_order_relaxed) >> 8;
	return Second && Second != First + 1 ? art::BothPaints(art::PaintOf(First), art::PaintOf(Second - 1)) : art::PaintOf(First);
}
FLinearColor RvPaintColour(uint8 Company) { const art::V3 C = RvPaint(Company); return FLinearColor(FMath::Pow(C.x, 1 / 2.2) , FMath::Pow(C.y, 1 / 2.2), FMath::Pow(C.z, 1 / 2.2)); }
void RvTakePaints(const Economy& Money)
{
	bool bOther = false;
	for (const auto& [Id, C] : Money.companies) for (int32 i = 0; i <= int32(Livery::COUNT); i++)
	{
		const auto Own = C.liveries.find(Livery(i));
		const auto& Both = Own != C.liveries.end() ? Own->second : C.colours;
		const uint16 Now = uint16((Both[0] % COLOURS + 1) | (Both[1] % COLOURS + 1) << 8);
		const uint16 Was = GPaints[uint8(Id)][i].exchange(Now, std::memory_order_relaxed);
		if (Was && ((Was ^ Now) & 255) && i == int32(Livery::COUNT)) bOther = true; // Of a new company nothing stands yet.
	}
	if (bOther) GPaintTurn++;
}
uint32 RvPaintTurn() { return GPaintTurn.load(); }

art::LandmarkArt RvLandmarkOf(const MapPlan& Map, const Landmark& Mark, const Terrain& Land)
{
	art::LandmarkArt Art;
	Art.kind = art::LandmarkArt::Kind(LikeOf(Mark.kind));
	Art.land = art::LandmarkArt::Land(FMath::Min(int32(Map.Choices().climate), 3));
	Art.frame.o = {Mark.p.x, Mark.p.y, Land.Height(Mark.p.x, Mark.p.y)};
	Art.frame = Art.frame.Turned(Mark.turn);
	Art.seed = Mark.seed;
	return Art;
}

double RvLandmarkSize(const Landmark& Mark)
{
	/* The models of the game are 24 and 95 m high. */
	const double High = LikeOf(Mark.kind) == LandmarkKind::Lighthouse ? art::LIGHT_HIGH + 3 : art::MAST_HIGH;
	return Mark.height <= 0 ? 1 : FMath::Clamp(Mark.height / High, 0.02, 10.0);
}
void RvResize(std::span<art::Placement> Parts, const art::V3& About, double Size)
{
	if (Size == 1) return;
	for (art::Placement& Q : Parts)
	{
		const art::V3 P = Q.frame.o;
		Q.frame.o = {About.x + (P.x - About.x) * Size, About.y + (P.y - About.y) * Size, About.z + (P.z - About.z) * Size};
		Q.scale *= Size;
	}
}

bool StopArtOf(const Network& Net, const Lanes& Lanes, const Berth& B, int32 Year, art::StopArt& Out)
{
	const Edge* E = Net.GetEdge(B.edge);
	if (!E || E->kind != Kind::Road) return false;
	const RoadSpec& Spec = SpecOf(E->road);
	const double Middle = (B.from + B.to) / 2, Side = B.side;
	Out.what = B.kind == StopKind::Truck ? art::StopFor::Truck : E->tram || !Spec.cars ? art::StopFor::Tram : art::StopFor::Bus;
	Out.length = FMath::Max(6.0, B.to - B.from);
	Out.pavement = Spec.side;
	Out.kerb = Spec.kerb;
	Out.forward = !Lanes.streets->left_hand;
	Out.year = Year;
	Out.company = CompanyColour;
	Out.seed = B.id;
	/* x points away from the road, and y along the kerb so that z is up. */
	Out.along = [E, Middle, Side, Half = Spec.half](double S) {
		const double At = FMath::Clamp(Middle - Side * S, 0.0, E->Length());
		const Vec2 D = E->path.Direction(At), Away = D.Left() * Side, P = E->path.At(At) + Away * Half;
		art::Frame F;
		F.o = {P.x, P.y, E->Z(At)};
		F.x = {Away.x, Away.y, 0};
		F.y = {-Away.y, Away.x, 0};
		return F;
	};
	return true;
}

bool RvLayOf(const Network& Net, const Lanes& Lanes, const Berth& B, int32 Year, art::LayArt& Out)
{
	art::StopArt Stop;
	if (!StopArtOf(Net, Lanes, B, Year, Stop)) return false;
	const RoadSpec& Spec = SpecOf(Net.GetEdge(B.edge)->road);
	Out.truck = B.kind == StopKind::Truck;
	Out.along = Stop.along;
	Out.half = Spec.half; Out.side = Spec.side; Out.kerb = Spec.kerb;
	Out.lane = FMath::Abs(Lanes.OffsetOf(Lane(BaySide(Lanes, B), 0)));
	Out.forward = Stop.forward;
	Out.year = Year;
	Out.seed = B.yard;
	return true;
}

/** The first bay of a yard whose road is still there. */
static const Berth* FirstBay(const FRvMoment& Now, const Slab& S)
{
	const Berth* Bay = nullptr;
	for (const auto& [Id, B] : Now.Layout->berths) if (B.yard == S.id && (!Bay || B.bay < Bay->bay)) Bay = &B;
	return Bay && Now.Net->GetEdge(Bay->edge) && Now.Lanes && Now.Lanes->Of(Bay->edge) ? Bay : nullptr;
}

bool RvBaysOf(const Terrain& Land, const FRvMoment& Now, const Slab& S, art::BayYardArt& Art)
{
	const Berth* Bay = FirstBay(Now, S);
	if (!Bay || Bay->Lay()) return false;
	const Edge* E = Now.Net->GetEdge(Bay->edge);
	const Way In = BaySide(*Now.Lanes, *Bay);
	const double At = In.forward ? Bay->from : Bay->to, Side = Bay->side, Turn = In.forward ? 1 : -1;
	const Vec2 D = E->path.Direction(At), Away = D.Left() * Side, P = E->path.At(At) + Away * (SpecOf(E->road).half + SpecOf(E->road).side), Out2 = D * Turn;
	Art.truck = Bay->kind == StopKind::Truck;
	Art.bays = S.bays;
	Art.tram = S.rails;
	Art.corner.o = {P.x, P.y, S.z};
	Art.corner.x = {Away.x, Away.y, 0};
	Art.corner.y = {Out2.x, Out2.y, 0};
	/* The models turn their axes around with traffic on the left, so z stays up. */
	Art.road = [E, At, Turn, Z = S.z](double Y) { return E->Z(FMath::Clamp(At + Turn * Y, 0.0, E->Length())) - Z; };
	Art.year = Now.Date.year;
	if (RvStreetWorlds()) { Art.clime = RvClimeOf(Now.Map.get()); Art.dry = RvDryAt(Land, P); RvLoadOf(Now, S.station, Art.goods, Art.load); }
	Art.seed = S.id;
	static const bool bHalls = RvHas(TEXT("Halls"));
	Art.hall = S.cover && bHalls;
	return true;
}

bool RvKerbOf(const Network& Net, const Lanes& Lanes, const Berth& B, int32 Year, art::StopArt& Out)
{
	if (!B.yard) return StopArtOf(Net, Lanes, B, Year, Out);
	art::LayArt Lay;
	if (!B.Lay() || !Lanes.Of(B.edge) || !RvLayOf(Net, Lanes, B, Year, Lay)) return false;
	Out = art::StopOf(Lay);
	return true;
}

int32 LevelOf(int32 Piece)
{
	/* Two savings to measure: Docs/near.md, "Speed of a low flight". */
	static const bool bCropsNear = FParse::Param(FCommandLine::Get(), TEXT("RvCropsNear")), bNoFarRails = FParse::Param(FCommandLine::Get(), TEXT("RvNoFarRails"));
	if (Piece >= art::piece::CROP_GREEN && Piece <= art::piece::SCARECROW) return bCropsNear ? 3 : 2;
	if (bNoFarRails && (Piece == art::piece::RAIL_PLAIN || Piece == art::piece::RAIL_TIMBER || Piece == art::piece::RAILING || Piece == art::piece::RAILING_POST || Piece == art::piece::COPING)) return 2;
	if (Piece >= art::piece::COUNT) return 1; // Of an add-on: a whole vehicle or house.
	return FMath::Clamp(art::DetailOf(Piece), 0, 3);
}

/** An airport as the models want it. Everything follows from the plan of the rules. Stands come in the order of the rules, and hangars too. */
bool AirportArtOf(const Slab& S, const Layout& Stops, art::AirportArt& Art)
{
	const FieldPtr Plan = PlanOf(S);
	if (!Plan) return false;
	const FieldPlan& P = *Plan;
	const int32 Size = S.field.size;
	Art.field = Size == 1 ? art::Field::Grass : Size == 3 ? art::Field::City : Size == 4 ? art::Field::Large : Size == 7 ? art::Field::Commuter : Size == 8 ? art::Field::Hub : art::Field::Town;
	if (const auto Who = Stops.owners.find(S.station); Who != Stops.owners.end()) Art.company = RvPaint(Who->second);
	else Art.company = CompanyColour;
	Art.seed = S.id;
	auto V = [&](Vec2 Q) { return art::V3{Q.x, Q.y, P.z}; };
	auto TurnOf = [](Vec2 D) { return FMath::Atan2(D.y, D.x); };
	if (P.spec.length > 0) for (int32 R = 0; R < FMath::Max(1, int32(S.field.runways)); R++)
		Art.runways.push_back({{V(P.At(0, -R * P.height)), V(P.At(S.field.length, -R * P.height))}, P.spec.width});
	/* Lanes: links that follow each other become one line, so that the marks for waiting come once. */
	using EWay = FieldPlan::Way;
	std::vector<std::pair<EWay, std::vector<Vec2>>> Lanes;
	for (const FieldPlan::Link& L : P.links)
	{
		if (L.line.size() < 2) continue;
		if (L.way == EWay::Slot) { std::vector<art::V3> Line; for (Vec2 Q : L.line) Line.push_back(V(Q)); Art.guides.push_back(Line); continue; }
		if (L.way != EWay::Clear && L.way != EWay::Wait && L.way != EWay::Cross && L.way != EWay::Join && L.way != EWay::Outer && L.way != EWay::Turn && L.way != EWay::Row && L.way != EWay::Hold) continue;
		bool bJoined = false;
		for (auto& [Way, Line] : Lanes) if (Way == L.way && (Line.back() - L.line.front()).Length() < 0.2) { Line.insert(Line.end(), L.line.begin() + 1, L.line.end()); bJoined = true; break; }
		if (!bJoined) Lanes.push_back({L.way, L.line});
	}
	for (const auto& [Way, Line] : Lanes) { art::AirportArt::Way W; W.width = P.spec.lane; for (Vec2 Q : Line) W.line.push_back(V(Q)); Art.taxiways.push_back(W); }
	Art.deep = FMath::Max(0.0, P.wall - (P.row_y + P.spec.lane / 2));
	/* Stands: where the nose stops, 12 m before the wall. A field for helicopters has only its circles. */
	int32 StandSize = 0;
	while (StandSize < 2 && art::SizeOfStand(StandSize).wings < P.spec.span) StandSize++;
	double Low = 1e9, High = -1e9;
	TArray<TPair<double, const Berth*>> Rows;
	for (const auto& [Id, B] : Stops.berths) if (B.kind == StopKind::Air && B.yard == S.id && B.line.size() >= 2) Rows.Emplace((StandOf(B).p - P.start).Dot(P.along), &B);
	Rows.Sort([](const TPair<double, const Berth*>& A, const TPair<double, const Berth*>& B) { return A.Key < B.Key; });
	for (const TPair<double, const Berth*>& Row : Rows)
	{
		const Stand At = StandOf(*Row.Value);
		if (P.spec.length <= 0) { Art.pads.push_back({V(At.p), TurnOf(At.dir), 0}); continue; }
		const double X = Row.Key;
		Art.stands.push_back({V(P.At(X, P.wall - art::STAND_STOP)), TurnOf(P.aside), StandSize});
		Low = FMath::Min(Low, X); High = FMath::Max(High, X);
	}
	if (High >= Low)
	{
		Art.terminals.push_back({V(P.At((Low + High) / 2, P.wall)), TurnOf(P.aside * -1), FMath::Max(24.0, High - Low + P.spec.pitch)});
		if (P.spec.tower > 0) Art.towers.push_back({V(P.At(Size == 7 ? (Low + High) / 2 : High + P.spec.pitch / 2 + 18, P.wall + 10)), TurnOf(P.aside * -1), 0});
	}
	/* Hangars: the way into each one ends where the aircraft stops, half the depth of the hangar behind its door. */
	int32 HangarSize = 0;
	while (HangarSize < 2 && Size != 5 && Size != 6 && art::SizeOfHangar(HangarSize).wide < P.spec.span + 6) HangarSize++;
	for (int32 H = 0; H < int32(S.field.hangars) && H < int32(P.slots.size()); H++)
	{
		const FieldPlan::Link& L = P.links[P.slots[H]];
		if (L.line.size() < 2) continue;
		const Vec2 Stop = L.line.back(), In = (L.line.back() - L.line[L.line.size() - 2]).Unit(), Out2 = In * -1;
		const art::HangarSize Box = art::SizeOfHangar(HangarSize);
		const Vec2 Door = Stop + Out2 * (Box.deep / 2);
		Art.hangars.push_back({V(Door), TurnOf(Out2), HangarSize});
		const double Far = FMath::Max(6.0, (L.line.front() - Door).Dot(Out2) + P.spec.lane / 2);
		Art.ramps.push_back({V(Door + Out2 * (Far / 2)), TurnOf(Out2), Box.wide, Far});
	}
	return true;
}

/** The same bytes as in the pieces, see RvMakeAssetsCommandlet. */
void AddShape(FRvMesh& M, const art::Shape& S, const FVector& Origin)
{
	for (const art::Triangle& T : S.triangles)
	{
		auto Byte = [](double V) { return uint8(FMath::Clamp(FMath::Pow(FMath::Clamp(V, 0.0, 1.0), 1 / 2.2) * 255 + 0.5, 0.0, 255.0)); };
		const FColor Colour(Byte(T.paint.rgb.x), Byte(T.paint.rgb.y), Byte(T.paint.rgb.z), uint8(FMath::Clamp(T.paint.rough, 0.0, 1.0) * 255));
		const FVector2f UV(T.paint.surface == art::Surface::Lamp ? -1.f : T.paint.surface == art::Surface::Glass ? -2.f : 0.f, T.paint.surface == art::Surface::Metal ? 1.f : 0.f);
		const uint32 First = M.Positions.Num();
		for (int32 i = 0; i < 3; i++)
		{
			const FVector3f P(FVector(T.p[i].x, T.p[i].y, T.p[i].z) * 100 - Origin);
			M.Positions.Add(P); M.Normals.Add(FVector3f(T.n[i].x, T.n[i].y, T.n[i].z)); M.UVs.Add(UV); M.Colours.Add(Colour); M.Box += P;
		}
		M.Indices.Append({First, First + 2, First + 1});
	}
}

static std::atomic<bool> GRvFar = false; // Squares are made on other threads.
void RvSetFar(bool bOn) { GRvFar = bOn; }
static bool FarTowns() { static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("RvFarTowns")); return bOn || GRvFar; }
static bool FarWorks() { static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("RvFarWorks")); return bOn || GRvFar; }
bool RvFarOn() { return FarTowns() || FarWorks(); }
bool RvFar(int32 Piece) { return RvFarOn() && Piece < art::piece::COUNT && art::HasFar(Piece) && (art::InTown(Piece) ? FarTowns() : FarWorks()); }

bool RvVaried() { static const bool bOn = RvHas(TEXT("Varied")); return bOn; }
bool RvStreetWorlds() { static const bool bOn = RvVaried() && RvHas(TEXT("StreetWorlds")); return bOn; }
bool RvDepotLooks() { static const bool bOn = RvVaried() && RvHas(TEXT("DepotLooks")); return bOn; }
bool RvRegions() { static const bool bOn = RvHas(TEXT("Regions")); return bOn; }
art::Clime RvClimeOf(const MapPlan* Map) { return Map ? art::Clime(FMath::Clamp(int32(Map->Choices().climate), 0, 3)) : art::Clime::Mild; }
void RvDiffer(const TArray<FTransform>& Old, const float* OldTint, const TArray<FTransform>& New, const float* NewTint, TArray<int32>& Gone, TArray<int32>& Came)
{
	/* Sorted by place, so that only things at the same centimetre are compared. What lies just over the edge of its centimetre goes and comes again: that is only less quick. */
	using FAt = std::pair<uint64, int32>;
	auto Sorted = [](const TArray<FTransform>& Of) {
		std::vector<FAt> All;
		All.reserve(size_t(Of.Num()));
		for (int32 i = 0; i < Of.Num(); i++)
		{
			const FVector P = Of[i].GetLocation();
			All.push_back({uint64(int64(std::floor(P.X + 0.5)) & 0x3FFFFF) << 42 | uint64(int64(std::floor(P.Y + 0.5)) & 0x3FFFFF) << 20 | uint64(int64(std::floor(P.Z + 0.5)) & 0xFFFFF), i});
		}
		std::sort(All.begin(), All.end());
		return All;
	};
	const std::vector<FAt> A = Sorted(Old), B = Sorted(New);
	std::vector<bool> Stays(A.size());
	size_t From = 0;
	for (const FAt& N : B)
	{
		while (From < A.size() && A[From].first < N.first) From++;
		size_t i = From;
		for (; i < A.size() && A[i].first == N.first; i++)
			if (const int32 O = A[i].second; !Stays[i] && Old[O].Equals(New[N.second], 0.01) && (!NewTint || std::equal(NewTint + N.second * 4, NewTint + N.second * 4 + 4, OldTint + O * 4))) break;
		if (i < A.size() && A[i].first == N.first) Stays[i] = true; else Came.Add(N.second);
	}
	for (size_t i = 0; i < A.size(); i++) if (!Stays[i]) Gone.Add(A[i].second);
	Gone.Sort([](int32 A, int32 B) { return A > B; });
	Came.Sort();
}

bool RvDryAt(const Terrain& Land, Vec2 P) { const Cover C = Land.CoverAt(P.x, P.y, Land.Height(P.x, P.y)); return C.jungle <= C.desert; }

art::PlatformSite RvPlatformOf(const Terrain& Land, const Slab& S, art::V3 Paint, const MapPlan* Map)
{
	art::PlatformSite Site;
	Site.varied = RvVaried(); Site.station = S.station; Site.clime = RvClimeOf(Map); Site.dry = RvDryAt(Land, S.At(S.Length() / 2).XY());
	Site.length = S.Length();
	Site.width = S.width;
	Site.left = S.left != 0;
	Site.right = S.right != 0;
	Site.seed = S.id;
	Site.accent = Paint;
	/* A copy, because the site may live longer than the layout. */
	Site.along = [S](double At) {
		const Vec3 P = S.At(At);
		const Vec2 Way = S.Direction(At);
		art::Frame F;
		F.o = {P.x, P.y, S.z};
		F.x = {Way.y, -Way.x, 0};
		F.y = {Way.x, Way.y, 0};
		return F;
	};
	if (S.stairs >= 0) Site.stairs.push_back(S.stairs);
	static const bool bDoors = RvHas(TEXT("Doors"));
	if (S.door >= 0 && bDoors) art::AddDoorStairs(Site, S.door);
	if (S.hall_way != 0 && bDoors) art::AddDoorStairs(Site, S.HallStairs());
	return Site;
}

FRvDock RvDockOf(const Slab& S, const art::V3& Paint)
{
	const double Long = S.Length();
	const Vec3 Middle = S.At(Long / 2);
	/* The rules lay the line of every dock so that Left() of it is towards the water; `left` is for platforms only. Until version 35 each harbour stood the wrong way round. */
	static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("RvOldDocks"));
	const Vec2 Out = S.Direction(Long / 2).Left() * (bOld && !S.left ? -1.0 : 1.0);
	FRvDock D;
	D.Art.size = S.dock; D.Art.length = Long; D.Art.deep = S.width; D.Art.shore = S.shore;
	D.Art.company = Paint;
	D.Art.seed = S.id;
	static const bool bPlain = FParse::Param(FCommandLine::Get(), TEXT("RvPlainDocks"));
	D.Art.plain = bPlain;
	const Vec2 Front = Middle.XY() + Out * (S.width / 2);
	/* A little above the levelled ground, so that no grass shows through the paving of its yard. */
	D.Frame = FrameAt({Front.x, Front.y, S.z + 0.08}, Out);
	return D;
}

/** People at work in harbours, shipyards and airports, and what else is seen there from close by. */
static bool RvPortLife() { static const bool bOn = RvHas(TEXT("PortLife")); return bOn; }
static bool RvPortWorlds() { static const bool bOn = RvHas(TEXT("PortWorlds")); return bOn; } ///< Harbours and airports in the look of their world.

art::TownArt RvTownArt(const Terrain& Land, const Network& Net, const Building& B, const std::vector<TownSpot>* Towns)
{
	static const bool bPeriods = RvHas(TEXT("Periods")), bRural = RvHas(TEXT("VillageShops")), bPanels = RvHas(TEXT("Panels"));
	art::TownArt Art;
	Art.periods = bPeriods; Art.panels = bPanels; Art.local = RvRegions();
	if (bRural && Towns) for (const TownSpot& T : *Towns) if (T.id == B.town) Art.village = T.people < 1000; // As RvFolkAt.
	Art.kind = art::Town(LikeOf(B.kind));
	Art.seed = B.seed;
	Art.frame = FrameAt(B.p, B.Front());
	Art.width = B.width; Art.depth = B.depth; Art.floors = B.floors; Art.base = B.base; Art.year = B.year;
	Art.left = B.touches & 1; Art.right = B.touches & 2;
	const Hit H = Net.Nearest(B.p.XY(), 45, Kind::Road);
	const Edge* E = Net.GetEdge(H.edge);
	Art.front = B.zone == Zone::Core ? 0 : FMath::Clamp(H.distance - (E ? RulesOf(*E).side : ROAD_HALF + PAVEMENT) - B.depth / 2 - 0.2, 0.0, 15.0);
	const art::Frame Frame = Art.frame;
	Art.ground = [&Land, Frame](double X, double Y) { const art::V3 Q = Frame.At({X, Y, 0}); return Land.Height(Q.x, Q.y) - Frame.o.z; };
	return Art;
}

namespace {

/** Collects pieces for one square. */
struct FBuilder
{
	const Terrain& Land;
	const Network& Net;
	FRvHomes Out;
	uint8 Is = NOTHING_SEEN;         ///< To which rvui::Thing belongs what comes now. The material and ARvWorld::UpdateGlass use it.
	static constexpr uint8 NOTHING_SEEN = 7;
	static bool IsTree(int32 Piece) { return (Piece >= art::piece::OAK && Piece <= art::piece::GORSE) || (Piece >= art::piece::BEECH && Piece <= art::piece::BARE_SPRUCE); }

	std::vector<art::Placement> Town; ///< What has a simple shape for far away, with -RvFarTowns or -RvFarWorks.

	void Add(const art::Placement& P)
	{
		if (art::IsStock(P.piece)) { Out.Movers.Add({0, art::StockOf(P)}); return; } // Hens and cows of gardens and greens: they move, and get a head.
		if (P.piece == art::piece::STREET_LAMP && Clime == art::Clime::Toy && RvStreetWorlds())
		{
			/* Squares, parks, yards and industries choose their lamps without knowing the world. Its light hangs beside the stick, so it moves to the middle. */
			art::Placement Q = P;
			Q.piece = art::piece::LAMP_TOY; Q.frame = P.frame.Moved({0.31 * P.scale, 0, 0});
			Add(Q);
			return;
		}
		if (RvFar(P.piece)) Town.push_back(P);
		const uint8 Thing = Is == uint8(rvui::Thing::Houses) && IsTree(P.piece) ? uint8(rvui::Thing::Trees) : Is; // Trees in gardens are trees.
		Out.Things[P.piece] |= 1 << Thing;
		Out.Where[P.piece].Add(PlaceOf(P));
		if (!bLooked && P.piece < art::piece::COUNT) art::LampsOf({&P, 1}, {}, Out.Lights);
		/* How worn it is and the height of its foot travel in the same number: 3 bits for the kind, 3 for the wear, 14 for the height in steps of 12 cm, and 3 for a town or a city, in the desert or not. A float keeps that exactly. */
		int32 Kind = Thing;
		if (Wear)
		{
			/* The land under a house is often a bit lower than its street. Only on a slope its walls really go down to the land. */
			const double Ground = Land.Height(P.frame.o.x, P.frame.o.y);
			Kind += 8 * (Wear + 8 * FMath::Clamp(FMath::RoundToInt(((Ground < Floor - 0.6 ? Ground : Floor - 0.1) + 1024) * 8), 0, 16383) + 8 * 16384 * Dust);
		}
		Out.Tint[P.piece].Append({float(P.tint.x), float(P.tint.y), float(P.tint.z), float(Kind)});
	}
	int32 Wear = 0;                  ///< Of the building that comes now, 0 to 7. M_Art draws it.
	int32 Dust = 0;                  ///< RvDustAt for that building, and 3 more in the desert: see M_Art.
	double Floor = 0;                ///< The height of its ground floor.
	/** Old houses are more worn than new ones, and each one in its own way. In steps of years, so that a town is not sent again every year. */
	int32 WearOf(const Building& B) const
	{
		static const bool bOn = RvHas(TEXT("Wear"));
		if (!bOn || !bRich || Clime == art::Clime::Toy) return 0;
		const double Age = Year - B.year, Own = 0.65 + 0.35 * (B.seed * 2654435761u >> 24) / 255.0;
		return Age < 3 ? 0 : FMath::Clamp(FMath::RoundToInt(7 * Own * FMath::Sqrt(FMath::Min(Age / 70, 1.0)) * (B.zone == Zone::Core ? 0.8 : 1)), 1, 7);
	}
	bool bLooked = false;            ///< The lamps of these pieces are in Out.Lights already.
	/** Pieces, and light from every lamp in them and from marks where no piece has a lamp. Share: how many of the lamps are on, for an industry that sleeps. */
	template <class L> void AddStill(const L& Look, double Share = 1, uint32 Site = 0)
	{
		for (const art::Mark& M : Look.marks) if (M.kind != art::Mark::Kind::Lamp) Out.Smoke.Add({Site, M});
		art::LampsOf(Look.still, Look.marks, Out.Lights, Share);
		bLooked = true;
		for (const art::Placement& Q : Look.still) Add(Q);
		bLooked = false;
	}
	/** With its moving parts. */
	template <class L> void AddLook(const L& Look)
	{
		AddStill(Look);
		for (const art::Mover& M : Look.moving) Out.Movers.Add({0, M});
	}
	void Put(int32 Piece, double X, double Y, double Turn, double Scale)
	{
		art::Placement P;
		P.piece = Piece;
		P.scale = Scale;
		P.frame.o = {X, Y, Land.Height(X, Y)};
		P.frame = P.frame.Turned(Turn);
		Add(P);
	}
	/** Metres from the front of a house to the pavement. */
	double Garden(Vec2 P, double Front, double Most = 5) const
	{
		const Hit H = Net.Nearest(P, 45, Kind::Road);
		const Edge* E = Net.GetEdge(H.edge);
		return FMath::Clamp(H.distance - (E ? RulesOf(*E).side : ROAD_HALF + PAVEMENT) - Front - 0.2, 0.0, Most);
	}

	/* Gardens behind houses and courts behind shops and flats: see Art/BUILDINGS.md. */
	const rv::Buildings* Homes = nullptr;
	const MapPlan* Chart = nullptr;
	const FRvMoment* When = nullptr;
	bool ByStation(double X, double Y) const;
	int32 Year = 1900;
	art::Clime Clime = art::Clime::Mild;
	bool bRich = true;               ///< Roofs in many colours, shop windows, gardens and courts. Off with -RvNoYards, to compare.
	TMap<uint32, art::Lot> Lots;     ///< The walls of each building that was asked for.
	art::TownArt ArtOf(const Building& B) const
	{
		art::TownArt Art = RvTownArt(Land, Net, B, When ? When->Towns.get() : nullptr);
		static const bool bTones = RvHas(TEXT("TowerTones")), bSettled = RvHas(TEXT("Settled")), bDressed = RvHas(TEXT("WindowDress")), bHuts = RvHas(TEXT("Huts")), bSouth = RvHas(TEXT("SouthHalls")), bAerials = RvHas(TEXT("Aerials")); // Never as a member of the class: that is asked before main(), when there is no command line yet.
		if (bRich) { Art.varied = true; Art.tones = bTones; Art.settled = bSettled; Art.dressed = bDressed; Art.town = B.town; Art.clime = Clime; Art.halls = bSouth; Art.now = bAerials ? Year : 0; Art.dry = Clime != art::Clime::Hot || !bHuts || RvDryAt(Land, B.p.XY()); }
		else Art.periods = Art.village = Art.local = false;
		if (When && When->Trade) if (const auto T = When->Trade->find(B.town); T != When->Trade->end()) Art.trade = T->second;
		return Art;
	}
	const art::Lot& LotFor(const Building& B)
	{
		if (const art::Lot* Known = Lots.Find(B.id)) return *Known;
		return Lots.Add(B.id, art::LotOf(ArtOf(B)));
	}
	/** Who lives there, for the squares, gardens and pavements: asked once for each square of 64 m, as ARvWorld::FolkAt does. */
	art::Folk FolkAt(Vec2 P)
	{
		static const bool bOn = RvHas(TEXT("Districts"));
		if (!bOn || !bRich || !When) return art::Folk::City;
		const FIntPoint Cell(FMath::FloorToInt32(P.x / 64), FMath::FloorToInt32(P.y / 64));
		if (const art::Folk* Known = FolkSeen.Find(Cell)) return *Known;
		return FolkSeen.Add(Cell, RvFolkAt(*When, {(Cell.X + 0.5) * 64, (Cell.Y + 0.5) * 64}));
	}
	TMap<FIntPoint, art::Folk> FolkSeen;
	TMap<uint32, art::YardArt> Grounds; ///< What lies behind each building that was asked for: with use None there is no room, or it has no yard.
	const art::YardArt& YardFor(const Building& B);
	TMap<uint32, CoachYard> Coaches; ///< The way to the coach house of each building that was asked for. Most have none.
	const CoachYard& CoachFor(const Building& B)
	{
		if (const CoachYard* Known = Coaches.Find(B.id)) return *Known;
		static const std::vector<House> Old;
		static const std::vector<TownSpot> Nobody;
		return Coaches.Add(B.id, When && When->Around ? CoachYardOf({&Land, Net, Old, Nobody}, *When->Around, B) : CoachYard());
	}
	/** Whether a road with its pavement, a track, water or the way to a coach house is there. */
	bool Taken(double X, double Y)
	{
		if (Homes && Homes->Any({X - 45, Y - 45}, {X + 45, Y + 45}, [&](const Building& B) { const CoachYard& C = CoachFor(B); return C && C.Covers({X, Y}, 0.3); })) return true;
		if (Land.Water(X, Y) != Terrain::NO_WATER) return true;
		const Hit Road = Net.Nearest({X, Y}, 14, Kind::Road);
		if (const Edge* E = Net.GetEdge(Road.edge); E && Road.distance < RulesOf(*E).side) return true;
		const Hit Track = Net.Nearest({X, Y}, 6, Kind::Track);
		return Net.GetEdge(Track.edge) && Track.distance < 3.2;
	}

	void AddHouse(const House& H, bool bTree);
	void AddBuilding(const Building& B, int32 Day);
	void AddHouses(const Building& B, art::Body Body, BuildStep Step);
	void AddHall(const Building& B, art::Style Style, BuildStep Step);
	void AddPark(const Building& B);
	art::V3 Paint = CompanyColour; ///< The colour of the company whose station is built now.
	TOptional<uint8> Owner;        ///< Of all of it, when it is only a preview: nobody knows its station yet.
	void PaintOf(uint32 Station, const FRvMoment& Now)
	{
		if (Owner) { Paint = RvPaint(*Owner); return; }
		const FRvStationInfo* I = Now.Infos ? Now.Infos->Stations.FindByPredicate([&](const FRvStationInfo& T) { return T.Id == Station; }) : nullptr;
		Paint = RvPaint(I ? I->Company : 1);
	}
	void AddWorks(const WorksSite& Site, bool bAwake, const FRvMoment& Now, int32 Opened, FRvMesh& Bodies); ///< Opened: the year, or 0 for the look without one.
	void AddHands(const art::WorksLook& Look, uint32 Site, uint32 Station);
	void AddKerbsides(const FRvMoment& Now, const FBox2D& Square);
	void AddGreens(const FRvMoment& Now, const FBox2D& Square);
	void AddLanes(const FRvMoment& Now, const FBox2D& Square);
	void AddEntrances(const FRvMoment& Now, const FBox2D& Square);
	void AddGround(const WorksSite& Site, FRvMesh& Mesh);
	void AddFields(const WorksSite& Site, const FRvMoment& Now, FRvMesh& Mesh);
	void AddPlatform(const Slab& S, const FRvMoment& Now, FRvMesh& Mesh, uint8 Style = 1);
	TMap<uint32, art::CourtArt> Courts; ///< The square before each station building that was asked for. half 0: there is no room.
	const art::CourtArt& CourtOf(const Slab& S, const FRvMoment& Now);
	void AddDepot(const Depot& D, FRvMesh& Mesh);
	void AddYard(const Yard& Y);
	void AddCanal(uint32 Id, const FRvMoment& Now);
	void AddDock(const Slab& S);
	void AddWay(uint32 Id, const FRvMoment& Now, FRvMesh& Mesh);
	void AddAirport(const Slab& S, const FRvMoment& Now, FRvMesh& Mesh);
	void AddShipyard(const Shipyard& Y);
	void AddTram(uint32 Id, const FRvMoment& Now, FRvMesh& Mesh);
	void AddStop(const Berth& B, const FRvMoment& Now, FRvMesh& Mesh);
	void AddBays(const Slab& S, const FRvMoment& Now, FRvMesh& Mesh);
	void InStone(std::vector<art::Placement>& All, Vec2 P) const;
	void AddBridges(const Edge& E, const FRvMoment& Now);
	void AddPortal(const FRvPortal& P);
};

art::Site SiteAt(const Terrain& Land, Vec2 P, double Turn, art::Body Body, uint64 Seed)
{
	art::Site Site;
	Site.body = Body;
	Site.seed = Seed;
	Site.frame.o = {P.x, P.y, Land.Height(P.x, P.y)};
	Site.frame = Site.frame.Turned(Turn);
	const art::Frame Frame = Site.frame;
	Site.ground = [&Land, Frame](double X, double Y) { const art::V3 Q = Frame.At({X, Y, 0}); return Land.Height(Q.x, Q.y) - Frame.o.z; };
	return Site;
}

/** The test region. */
void FBuilder::AddHouse(const House& H, bool bTree)
{
	const uint64 Seed = uint64(uint32(FMath::RoundToInt(H.p.x * 100))) << 32 | uint32(FMath::RoundToInt(H.p.y * 100));
	art::Site Site = SiteAt(Land, H.p.XY(), H.turn, H.kind == 0 ? art::Body::Cottage : H.kind == 3 ? art::Body::Shop : H.kind == 1 ? art::Body::Merchant : art::Random(Seed).Chance(0.5) ? art::Body::Corner : art::Body::Gable, Seed);
	Site.front = Site.body == art::Body::Shop ? 0 : Garden(H.p.XY(), art::PlanOf(Site.body).High().x);
	for (const art::Placement& P : art::BuildHouse(Site)) Add(P);
	if (!bTree) return;
	art::Random R(Seed + 1);
	const int32 Kind = R.Chance(0.5) ? art::piece::OAK : art::piece::BIRCH;
	const double Scale = R.In(0.75, 1.1), Back = R.In(-13, -9), Side = R.Around(3), Turn = R.In(0, UE_DOUBLE_TWO_PI);
	const art::V3 P = Site.frame.At({Back, Side, 0});
	Put(Kind, P.x, P.y, H.turn + Turn, Scale);
}

/** Houses that fill the plot side by side. Large kinds that have no model yet look like a row. */
void FBuilder::AddHouses(const Building& B, art::Body Body, BuildStep Step)
{
	const art::V3 Low = art::PlanOf(Body).Low(), High = art::PlanOf(Body).High();
	const double Wide = High.y - Low.y;
	const int32 Count = FMath::Clamp(FMath::FloorToInt((B.width + 0.8) / Wide), 1, 6);
	const Vec2 Front = B.Front(), Left = Front.Left();
	for (int32 i = 0; i < Count; i++)
	{
		/* The door side stands at the front of the plot. */
		const Vec2 P = B.p.XY() + Front * FMath::Max(0.0, B.depth / 2 - High.x) + Left * ((i - (Count - 1) / 2.0) * Wide);
		art::Site Site = SiteAt(Land, P, B.turn, Body, Hash(int32(B.seed), i, 77));
		Site.left = i > 0 || (B.touches & 1);
		Site.right = i < Count - 1 || (B.touches & 2);
		Site.floor = B.p.z - Site.frame.o.z;
		Site.front = Body == art::Body::Shop || B.zone == Zone::Core ? 0 : Garden(P, High.x, Body == art::Body::School ? 12 : 5);
		for (const art::Placement& Q : art::BuildHouse(Site))
		{
			const int32 k = Q.piece;
			if (Step == BuildStep::Ground && k < art::piece::FEET) continue;
			if (Step == BuildStep::Frame && k >= art::piece::ROOFS && k < art::piece::FEET) continue;
			if (Step != BuildStep::Finished && k >= art::piece::WINDOW) continue;
			if (B.empty && (k == art::piece::FLOWER_BOX || k == art::piece::FLOWERS || k == art::piece::POTS || k == art::piece::LAUNDRY || k == art::piece::BICYCLE || k == art::piece::BENCH || k == art::piece::AWNING)) continue;
			Add(Q);
		}
	}
}

/** A wide building as a hall with bays. */
void FBuilder::AddHall(const Building& B, art::Style Style, BuildStep Step)
{
	art::WorksArt Works;
	Works.style = Style;
	Works.seed = B.seed;
	art::WorksPart Part;
	Part.at = {B.p.x, B.p.y, B.p.z};
	Part.turn = B.turn + UE_DOUBLE_HALF_PI;
	Part.width = B.width;
	Part.depth = B.depth;
	Part.height = 1.6 + 3.4 * FMath::Max<int32>(B.floors, 1);
	Works.parts.push_back(Part);
	for (const art::Placement& Q : art::BuildWorks(Works).still)
	{
		if (Step == BuildStep::Ground && Q.piece != art::piece::WORKS_FOOT) continue;
		if (Step == BuildStep::Frame && Q.piece >= art::piece::WORKS_ROOF && Q.piece != art::piece::WORKS_FOOT) continue;
		Add(Q);
	}
}

void FBuilder::AddPark(const Building& B)
{
	art::Random R(B.seed);
	const Vec2 Front = B.Front(), Left = Front.Left();
	auto At = [&](double X, double Y) { return B.p.XY() + Front * X + Left * Y; };
	const bool bPark = LikeOf(B.kind) == BuildingKind::Park;
	for (int32 i = 0; i < (bPark ? 12 : 4); i++)
	{
		const double A = i * UE_DOUBLE_TWO_PI / (bPark ? 12 : 4) + (bPark ? R.Around(0.2) : UE_DOUBLE_PI / 4), Far = bPark ? R.In(0.55, 0.85) : 0.8;
		const Vec2 P = At(FMath::Cos(A) * Far * B.depth / 2, FMath::Sin(A) * Far * B.width / 2);
		Put(R.Chance(0.6) ? art::piece::OAK : art::piece::BIRCH, P.x, P.y, R.In(0, 6), R.In(0.7, 1.0));
	}
	for (int32 i = 0; i < 6; i++)
	{
		const double A = i * UE_DOUBLE_TWO_PI / 6;
		const Vec2 P = At(FMath::Cos(A) * 6, FMath::Sin(A) * 6), Q = At(FMath::Cos(A + 0.5) * 6.5, FMath::Sin(A + 0.5) * 6.5);
		Put(art::piece::BENCH, P.x, P.y, B.turn + A + UE_DOUBLE_PI, 1);
		Put(art::piece::FLOWERS, Q.x, Q.y, B.turn + A, 1.2);
	}
	Put(art::piece::STREET_LAMP, B.p.x, B.p.y, B.turn, 1);
}

/** What stands on the line between two squares belongs to one of them. IsInside of Unreal says no for both: a street in the middle of a village had no lamps and no trees. */
static bool Within(const FBox2D& Square, Vec2 P) { return P.x >= Square.Min.X && P.x < Square.Max.X && P.y >= Square.Min.Y && P.y < Square.Max.Y; }

/** From a place to a rectangle, 0 inside it. */
static double FromRect(Vec2 D, Vec2 Ahead, double Back, double Front, double Low, double High)
{
	const double X = D.Dot(Ahead), Y = D.Dot(Ahead.Left());
	return FMath::Sqrt(FMath::Square(FMath::Max3(0.0, Back - X, X - Front)) + FMath::Square(FMath::Max3(0.0, Low - Y, Y - High)));
}

/** Whether a platform or the building of a station is there, or the way to its door. A garden stops before it. */
bool FBuilder::ByStation(double X, double Y) const
{
	static const bool bOn = RvHas(TEXT("Courts"));
	if (!bOn || !When || !When->Around || !When->Layout) return false;
	if (When->Around->OnStation({X, Y, Land.Height(X, Y)}, 1)) return true;
	for (const auto& [Id, S] : When->Layout->slabs)
	{
		if (S.hall < 0 || S.bays) continue;
		const Vec2 D = Vec2{X, Y} - S.HallAt().XY();
		if (FMath::Abs(D.x) < 20 && FMath::Abs(D.y) < 20 && FromRect(D, S.HallFront(), 0, 13, -8, 8) < 0.5) return true;
	}
	return false;
}

const art::YardArt& FBuilder::YardFor(const Building& B)
{
	if (const art::YardArt* Known = Grounds.Find(B.id)) return *Known;
	art::YardArt Yard;
	if (const art::Lot Mine = LotFor(B); Homes && !B.empty && B.great == GreatStep::None && Mine.use != art::YardUse::None)
	{
		std::vector<art::Lot> Near;
		for (const BuildingPtr& H : Homes->Near({B.p.x - 45, B.p.y - 45}, {B.p.x + 45, B.p.y + 45})) if (H->id != B.id) Near.push_back(LotFor(*H));
		std::vector<SitePtr> Works; // Such as the water tower of a town in the desert.
		if (When && When->Sites) for (const SitePtr& S : *When->Sites) if (S->Distance(B.p.XY()) < 45) Works.push_back(S);
		Yard = art::YardOf(Mine, Near, [&](double X, double Y) { return Taken(X, Y) || ByStation(X, Y) || std::any_of(Works.begin(), Works.end(), [&](const SitePtr& S) { return S->Distance({X, Y}) < 1; }); });
	}
	return Grounds.Add(B.id, Yard);
}

void FBuilder::AddBuilding(const Building& Given, int32 Day)
{
	/* A square or a park is a neighbour without walls: windows look out on it, and are not walled up. */
	Building B = Given;
	if (Homes) for (const int32 Side : {1, 2}) if (B.touches & Side)
	{
		const BuildingPtr H = Homes->At(B.p.XY() + B.Front().Left() * ((B.width / 2 + 3) * (Side == 2 ? 1 : -1)), 1);
		if (H && H->id != B.id && (H->kind == BuildingKind::Square || H->kind == BuildingKind::Park)) B.touches = uint8(B.touches & ~Side);
	}
	if (B.great != GreatStep::None) return; // A thing of RvNear.
	const BuildStep Step = StepOf(B, Day);
	/* What rises and the scaffold around it are things of RvNear. Here comes only the building itself, as soon as its walls are up. */
	const bool bSite = Step != BuildStep::Finished && RvHas(ERvNear::Site) && B.kind != BuildingKind::Square && B.kind != BuildingKind::Park && B.kind != BuildingKind::Stadium;
	if (Step != BuildStep::Finished)
	{
		int32 Next = Day + 1;
		while (Next < Day + BUILD_DAYS && StepOf(B, Next) == Step) Next++;
		Out.Until = FMath::Min(Out.Until, Next);
		if (bSite && Step != BuildStep::Scaffolding) return;
	}
	if (Step == BuildStep::Finished || bSite)
	{
		static_assert(int(art::Town::End) == int(BuildingKind::COUNT));
		art::TownArt Art = ArtOf(B);
		/* What rises above a lower neighbour is not a bare wall. */
		static const bool bBare = FParse::Param(FCommandLine::Get(), TEXT("RvBareSides"));
		if (bRich && Homes && !bBare) for (const bool bRight : {false, true}) if (bRight ? Art.right : Art.left)
		{
			const art::V3 At = Art.frame.At({0, (B.width / 2 + 3) * (bRight ? 1 : -1), 0});
			const BuildingPtr H = Homes->At({At.x, At.y}, 1);
			const double Top = H && H->id != B.id ? H->p.z - B.p.z + art::TopOf(ArtOf(*H)) : -1;
			(bRight ? Art.right_high : Art.left_high) = Top < 0 ? 1e9 : Top;
		}
		/* What lies behind it: each place belongs to the nearest building, so no two yards overlap. */
		art::YardArt Yard;
		if (bSite) Art.front = 0;
		else if (bRich && Homes && !B.empty)
		{
			Yard = YardFor(B);
			if (Yard.use != art::YardUse::None)
			{
				Yard.seed = Art.seed; Yard.year = Year; Yard.clime = Art.clime; Yard.dry = Art.dry; Yard.folk = FolkAt(B.p.XY());
				const art::Frame At = Yard.frame;
				Yard.ground = [this, At](double X, double Y) { const art::V3 Q = At.At({X, Y, 0}); return Land.Height(Q.x, Q.y) - At.o.z; };
			}
		}
		Art.yard = Yard.use != art::YardUse::None;
		/* Its coach house, a garage since 1925, with the way there. -RvNoCoachHouses: what drives in there goes through grass. */
		static const bool bCoaches = RvHas(TEXT("CoachHouses"));
		if (const CoachYard& C = CoachFor(B); C && bCoaches && !B.empty)
		{
			art::CoachArt Coach;
			const Vec3 Door = C.At(C.door), Mouth = C.At(C.kerb);
			Coach.door = FrameAt({Door.x, Door.y, Door.z}, C.in * -1);
			Coach.start = {Mouth.x, Mouth.y, Mouth.z};
			if (const Edge* E = Net.GetEdge(C.edge)) Coach.start.z += SpecOf(E->road).kerb;
			Coach.year = Art.year; Coach.clime = Clime; Coach.dry = Clime != art::Clime::Hot || RvDryAt(Land, B.p.XY()); Coach.seed = B.id;
			Coach.ground = [this](double X, double Y) { return Land.Height(X, Y); };
			for (const art::Placement& Q : art::BuildCoach(Coach)) Add(Q);
		}
		static const bool bGrass = RvHas(TEXT("WallGrass")), bVines = RvHas(TEXT("Vines"));
		const bool bGrows = Art.clime != art::Clime::Hot || !Art.dry; // Not in the desert.
		Art.grass = bGrows && bGrass ? Wear / 7.0 : 0; Art.vines = bGrows && bVines ? Wear / 7.0 : 0;
		if (const int32 Own = RvOwnPiece(Good::House, int32(B.kind)))
		{
			if (Art.yard) for (const art::Placement& Q : art::BuildYard(Yard)) Add(Q);
			Add(RvOwnAt(Own, Art.frame, {1, 1, 1}));
			return;
		}
		const art::TownLook Look = art::BuildTown(Art);
		if (Art.yard) for (const art::Placement& Q : art::BuildYard(Yard)) Add(Q);
		for (const art::Placement& Q : Look.still)
		{
			const int32 k = Q.piece;
			if (B.empty && (k == art::piece::FLOWER_BOX || k == art::piece::FLOWERS || k == art::piece::POTS || k == art::piece::LAUNDRY || k == art::piece::BICYCLE || k == art::piece::BENCH || k == art::piece::AWNING)) continue;
			if (k == art::piece::WALL_GRASS || k == art::piece::WALL_WEEDS)
			{
				/* At the street it stands on the earth against the pavement, which can lie higher than the land: AddVerge in RvLines.cpp. */
				art::Placement Up = Q;
				const Hit H = Net.Nearest({Q.frame.o.x, Q.frame.o.y}, 14, Kind::Road);
				if (const Edge* E = Net.GetEdge(H.edge); E && H.distance < RulesOf(*E).side + 1.9) Up.frame.o.z = FMath::Max(Up.frame.o.z, Lerp(E->Z(H.s) + SpecOf(E->road).kerb, Up.frame.o.z, FMath::Clamp((H.distance - RulesOf(*E).side) / 1.9, 0.0, 1.0)));
				Add(Up);
				continue;
			}
			Add(Q);
		}
		art::SpillOf(Look.still, Out.Lights); // What falls out of the shops on the pavement.
		if (!B.empty) for (const art::Placement& Q : Look.still) if (Q.piece >= art::piece::CHIMNEY && Q.piece < art::piece::CHIMNEY + art::CHIMNEYS) Out.Smoke.Add({RV_HEARTH, {art::Mark::Kind::Smoke, Q.frame.At({0, 0, 2.0 * Q.scale})}}); // Its top is at 1.95.
		for (const art::Mover& M : Look.moving) Out.Movers.Add({0, M});
		return;
	}
	switch (LikeOf(B.kind))
	{
		case BuildingKind::GableHouse: AddHouses(B, art::Body::Gable, Step); break;
		case BuildingKind::Cottage: AddHouses(B, art::Body::Cottage, Step); break;
		case BuildingKind::Farmhouse: AddHouses(B, art::Body::Farm, Step); break;
		case BuildingKind::WorkersRow: AddHouses(B, art::Body::Row, Step); break;
		case BuildingKind::WingHouse: case BuildingKind::Villa: case BuildingKind::GardenHouse: AddHouses(B, art::Body::Corner, Step); break;
		case BuildingKind::Shop: case BuildingKind::Workshop: AddHouses(B, art::Body::Shop, Step); break;
		case BuildingKind::Inn: AddHouses(B, art::Body::Inn, Step); break;
		case BuildingKind::Chapel: AddHouses(B, art::Body::Chapel, Step); break;
		case BuildingKind::Church: AddHouses(B, art::Body::Church, Step); break;
		case BuildingKind::School: AddHouses(B, art::Body::School, Step); break;
		case BuildingKind::MarketHall: case BuildingKind::Supermarket: case BuildingKind::Warehouse: case BuildingKind::Museum: case BuildingKind::Theatre: AddHall(B, art::Style::Mill, Step); break;
		case BuildingKind::FireStation: case BuildingKind::Hospital: case BuildingKind::TownHall: case BuildingKind::PostOffice: AddHall(B, art::Style::Mine, Step); break;
		case BuildingKind::Square: case BuildingKind::Park: case BuildingKind::Stadium: AddPark(B); break;
		default: AddHouses(B, art::Body::Merchant, Step);
	}
}

void FBuilder::AddWorks(const WorksSite& Site, bool bAwake, const FRvMoment& Now, int32 Opened, FRvMesh& Bodies)
{
	const int32 Day = Now.Day;
	if (const int32 Own = RvOwnPiece(Good::Industry, int32(Site.kind)); Own && !Site.parts.empty())
	{
		/* One model for the whole site, at the height of its most important part. */
		const Vec2 P = Site.Middle();
		Add(RvOwnAt(Own, FrameAt({P.x, P.y, Site.parts.front().p.z}, {FMath::Cos(Site.turn), FMath::Sin(Site.turn)}), {1, 1, 1}));
		return;
	}
	art::WorksArt Works;
	const art::Trade Trade = art::Trade(LikeOf(Site.kind));
	static_assert(int32(art::Trade::End) == rv::WORKS && int32(art::Part::End) == int32(PartKind::COUNT));
	Works.seed = Site.seed;
	Works.style = art::StyleOf(Trade);
	Works.goods = art::GoodsOf(Trade);
	for (const WorksSite::Part& P : Site.parts)
	{
		const double Built = P.Built(Day);
		Works.parts.push_back({art::Part(P.kind), {P.p.x, P.p.y, P.p.z}, P.turn, P.width, P.depth, P.height, P.since >= 0, Built, Opened == 0 ? 0 : P.since < 0 ? FMath::Min(Opened, Year) : rv::DateOf(P.since + Now.BookShift).year});
		if (Built >= 1) continue;
		int32 Next = Day + 1;
		while (art::WorksStage(P.Built(Next)) == art::WorksStage(Built)) Next++;
		Out.Until = FMath::Min(Out.Until, Next);
	}
	Works.year = Year;
	art::WorksLook Look;
	if (Trade == art::Trade::OilRig)
	{
		/* It stands on legs in the sea. Its frame is the middle of the deck. */
		if (Site.parts.empty()) return;
		art::RigArt Rig;
		Rig.parts = Works.parts;
		Rig.seed = Site.seed;
		const Vec2 P = Site.Middle();
		Rig.deep = FMath::Max(1.0, -Land.Height(P.x, P.y));
		Look = art::BuildRig(Rig, FrameAt({P.x, P.y, Site.parts.front().p.z}, {FMath::Cos(Site.turn), FMath::Sin(Site.turn)}));
	}
	else
	{
		if (RvVaried())
		{
			Works.varied = true; Works.clime = Clime; Works.dry = RvDryAt(Land, Site.Middle());
			Works.ground = [this](double X, double Y) { return Land.Height(X, Y); };
			static const bool bSettled = RvHas(TEXT("Settled"));
			Works.settled = bSettled;
			static const bool bWays = RvHas(TEXT("WorksWays"));
			Works.ways = bWays; Works.local = RvRegions();
		}
		Look = art::BuildWorks(Works);
		/* The trees and small things around it may not stand on a road or a track. */
		if (Works.varied) std::erase_if(Look.still, [&](const art::Placement& Q) {
			const Vec2 P{Q.frame.o.x, Q.frame.o.y};
			for (const WorksSite::Part& Part : Site.parts)
			{
				const Vec2 D = P - Part.p.XY();
				const double C = FMath::Cos(Part.turn), S = FMath::Sin(Part.turn);
				if (FMath::Abs(D.x * C + D.y * S) < Part.width / 2 + 1 && FMath::Abs(D.y * C - D.x * S) < Part.depth / 2 + 1) return false;
			}
			for (const Kind K : {Kind::Road, Kind::Track})
			{
				const Hit H = Net.Nearest(P, 14, K);
				if (const Edge* E = Net.GetEdge(H.edge); E && H.distance < RulesOf(*E).side + 1.5) return true;
			}
			return false;
		});
	}
	AddStill(Look, bAwake ? 1 : 0.3, Site.id);
	for (const art::Mover& M : Look.moving) Out.Movers.Add({Site.id, M});
	AddShape(Bodies, Look.body, Out.Origin);
	AddHands(Look, Site.id, 0);
}

/** The people who work there. Nobody walks over a road or a track. */
void FBuilder::AddHands(const art::WorksLook& Look, uint32 Site, uint32 Station)
{
	const auto OnLine = [&](const art::V3& Q) { for (const Kind K : {Kind::Road, Kind::Track}) { const Hit H = Net.Nearest({Q.x, Q.y}, 14, K); if (const Edge* E = Net.GetEdge(H.edge); E && H.distance < RulesOf(*E).side + 1) return true; } return false; };
	FRvHands Hands;
	Hands.Site = Site; Hands.Station = Station;
	for (const art::WorksWay& W : Look.ways) if (std::none_of(W.line.begin(), W.line.end(), OnLine)) if (art::Pavement P = art::WalkOn(W, uint64(Site + Station) * 4096 + uint64(FMath::Abs(W.line.front().x) * 8) + uint64(FMath::Abs(W.line.front().y) * 64)); P.people) Hands.Walks.push_back(MoveTemp(P));
	for (const art::Crew& C : Look.crew) if (!OnLine(C.at.o)) Hands.Crew.push_back(C);
	if (!Hands.Walks.empty() || !Hands.Crew.empty()) Out.Hands.Add(MoveTemp(Hands));
}

/** Lawns between the buildings of a town that belong to nobody: art::BuildGreen. Each square of 32 m fills its own ground with three at most, the largest first. */
void FBuilder::AddGreens(const FRvMoment& Now, const FBox2D& Square)
{
	static const bool bOn = RvHas(TEXT("Greens"));
	if (!bOn || !bRich || !Homes || !Now.Around) return;
	constexpr double CELL = 32;
	/* Room for the worn paths and dressed corners around stops and depots. */
	std::vector<std::pair<Vec2, double>> Kept;
	if (Now.Layout) for (const auto& [Id, B] : Now.Layout->berths)
	{
		if (B.yard || B.line.empty() || (B.kind != StopKind::Bus && B.kind != StopKind::Truck)) continue;
		const Vec2 P = B.line[B.line.size() / 2];
		constexpr double AROUND = art::TrailAsk::REACH + 4;
		if (P.x < Square.Min.X - AROUND || P.y < Square.Min.Y - AROUND || P.x > Square.Max.X + AROUND || P.y > Square.Max.Y + AROUND) continue;
		const std::vector<std::vector<art::V3>> Paths = B.kind == StopKind::Bus ? RvPaths(Land, Now, B) : std::vector<std::vector<art::V3>>();
		for (const auto& Line : Paths) for (size_t i = 0; i < Line.size(); i += 3) Kept.push_back({{Line[i].x, Line[i].y}, 1.8}); // Points 0.6 m apart.
		for (const art::Frame& F : RvCorners(Land, Now, B, Paths)) Kept.push_back({{F.o.x, F.o.y}, art::NOOK + 0.3});
	}
	if (Now.Lanes && Now.Lanes->streets) for (const auto& [Id, Y] : Now.Lanes->streets->yards) if (Y.p.x > Square.Min.X - 20 && Y.p.y > Square.Min.Y - 20 && Y.p.x < Square.Max.X + 20 && Y.p.y < Square.Max.Y + 20) for (const art::Frame& F : RvCorners(Land, Now, Y)) Kept.push_back({{F.o.x, F.o.y}, art::NOOK + 0.3});
	/* Around a town the land is not at once empty: trees, orchards and vegetables, fewer with each step away from the last house. */
	constexpr double EDGE = 160;
	static const bool bOutskirts = RvHas(TEXT("Outskirts"));
	const bool bEdges = bOutskirts && Homes->Any({Square.Min.X - EDGE, Square.Min.Y - EDGE}, {Square.Max.X + EDGE, Square.Max.Y + EDGE}, [](const Building&) { return true; });
	for (int32 J = FMath::CeilToInt(Square.Min.Y / CELL - 0.5); (J + 0.5) * CELL < Square.Max.Y; J++) for (int32 I = FMath::CeilToInt(Square.Min.X / CELL - 0.5); (I + 0.5) * CELL < Square.Max.X; I++)
	{
		const Vec2 Corner{I * CELL, J * CELL}, Mid = Corner + Vec2{CELL / 2, CELL / 2};
		const auto Cover = Land.CoverAt(Mid.x, Mid.y, Land.Height(Mid.x, Mid.y));
		std::vector<BuildingPtr> Near = Homes->Near({Mid.x - 60, Mid.y - 60}, {Mid.x + 60, Mid.y + 60});
		const bool bEdge = Cover.town < 0.3 || Near.size() < 3;
		if (bEdge)
		{
			if (!bEdges || Cover.forest > 0.4 || Cover.farm > 0.3 || Cover.sand > 0.2 || Cover.rock > 0.3 || Cover.marsh > 0.3) continue;
			double Far = EDGE;
			Homes->Any(Mid - Vec2{EDGE, EDGE}, Mid + Vec2{EDGE, EDGE}, [&](const Building& H) { Far = FMath::Min(Far, (H.p.XY() - Mid).Length()); return false; });
			if (Hash01(I, J, 139) > 1.6 * (1 - Far / EDGE)) continue;
		}
		/* A great work can lie here with its middle farther away. */
		const Vec2 Wide{LONGEST + CELL, LONGEST + CELL};
		Homes->Any(Mid - Wide, Mid + Wide, [&](const Building& H) { if (H.great != GreatStep::None && (FMath::Abs(H.p.x - Mid.x) > 60 || FMath::Abs(H.p.y - Mid.y) > 60)) Near.push_back(std::make_shared<Building>(H)); return false; });
		/* The plots around it, with the gardens in front and behind. */
		struct FPlot { Vec2 At, Ahead; double Back, Front, Low, High; };
		std::vector<FPlot> Plots;
		int32 High = 0;
		for (const BuildingPtr& H : Near)
		{
			const double Reach = (H->p.XY() - Mid).Length() - H->width / 2 - H->depth / 2;
			if (Reach < 60) High += H->floors > 3 || H->zone <= Zone::Centre;
			if (Reach > CELL * 0.71 + 18) continue;
			Plots.push_back({H->p.XY(), H->Front(), -H->depth / 2 - 1, H->depth / 2 + RvTownArt(Land, Net, *H, nullptr).front + 1, -H->width / 2 - 1, H->width / 2 + 1});
			if (const CoachYard& C = CoachFor(*H)) Plots.push_back({C.from, C.in, C.kerb, C.back + CoachYard::WALL, -CoachYard::WIDE / 2, CoachYard::WIDE / 2});
			if (const art::YardArt& Y = YardFor(*H); Y.use != art::YardUse::None) Plots.push_back({{Y.frame.o.x, Y.frame.o.y}, {Y.frame.x.x, Y.frame.x.y}, Y.x0 - 0.4, Y.x1, Y.y0 - 0.4, Y.y1 + 0.4});
		}
		/* The squares before stations, and the paths from there. */
		if (Now.Layout) for (const auto& [Id, S] : Now.Layout->slabs) if (S.hall >= 0 && !S.bays && (S.HallAt().XY() - Mid).Length() < 110) if (const art::CourtArt& C = CourtOf(S, Now); C.half > 0)
		{
			Plots.push_back({{C.frame.o.x, C.frame.o.y}, {C.frame.x.x, C.frame.x.y}, 0, C.x1 + 0.6, -C.half - 1.6, C.half + 1.6});
			if (C.path.size() == 2) { const art::V3 A = C.frame.At(C.path[0]), Z = C.frame.At(C.path[1]); if (const Vec2 W{Z.x - A.x, Z.y - A.y}; W.Length() > 0.1) Plots.push_back({{A.x, A.y}, W.Unit(), 0, W.Length(), -1.8, 1.8}); }
		}
		std::vector<std::pair<Vec2, double>> Here;
		for (const auto& K : Kept) if (FMath::Abs(K.first.x - Mid.x) < CELL && FMath::Abs(K.first.y - Mid.y) < CELL) Here.push_back(K);
		std::vector<Vec2> Wet;
		for (int32 K = 0; K < 144; K++) if (const Vec2 P = Corner + Vec2{(K % 12) * 4 - 6.0, (K / 12) * 4 - 6.0}; Land.Water(P.x, P.y) != Terrain::NO_WATER) Wet.push_back(P);
		/** How large a circle may be here. */
		auto Room = [&](Vec2 P, double Least) {
			double R = FMath::Min(FMath::Min(P.x - Corner.x, Corner.x + CELL - P.x), FMath::Min(P.y - Corner.y, Corner.y + CELL - P.y)) - 0.3;
			for (const FPlot& O : Plots) { if (R <= Least) return 0.0; R = FMath::Min(R, FromRect(P - O.At, O.Ahead, O.Back, O.Front, O.Low, O.High)); }
			if (R <= Least) return 0.0;
			for (const Vec2& W : Wet) R = FMath::Min(R, (W - P).Length() - 4);
			for (const auto& [At, Wide] : Here) R = FMath::Min(R, (At - P).Length() - Wide);
			if (R <= Least) return 0.0;
			if (const Hit H = Net.Nearest(P, 24, Kind::Road); const Edge* E = Net.GetEdge(H.edge)) R = FMath::Min(R, H.distance - RulesOf(*E).side - 0.8);
			for (const Kind K : {Kind::Track, Kind::Canal}) if (const Hit H = Net.Nearest(P, 30, K); const Edge* E = Net.GetEdge(H.edge)) R = FMath::Min(R, H.distance - RulesOf(*E).side - 2.5);
			return R;
		};
		std::vector<std::pair<Vec2, double>> Used;
		for (int32 Turn = 0; Turn < (bEdge ? 1 : 3); Turn++)
		{
			Vec2 Best = Mid;
			double R = 0;
			for (int32 K = 0; K < 49; K++)
			{
				const Vec2 P = Corner + Vec2{4 + (K % 7) * 4 + 2 * Hash01(I, J, 11 + K) - 1, 4 + (K / 7) * 4 + 2 * Hash01(I, J, 71 + K) - 1};
				double Has = Room(P, FMath::Max(R + 0.3, art::GREEN_LEAST));
				for (const auto& [At, Wide] : Used) Has = FMath::Min(Has, (At - P).Length() - Wide - 0.5);
				if (Has > R + 0.3) { R = Has; Best = P; }
			}
			R = FMath::Min(R, art::GREEN_MOST);
			/* Stations, depots, industries and all else that somebody built, and water. */
			auto Free = [&](double Wide) {
				const double Z = Land.Height(Best.x, Best.y);
				if (Now.Around->InTheWay({Best.x, Best.y, Z}, Wide + 1) || Now.Around->OnStation({Best.x, Best.y, Z}, Wide + 2)) return false;
				for (int32 K = 0; K < 8; K++)
				{
					const double X = Best.x + Wide * FMath::Cos(K * UE_DOUBLE_PI / 4), Y = Best.y + Wide * FMath::Sin(K * UE_DOUBLE_PI / 4), G = Land.Height(X, Y);
					if (Land.Water(X, Y) != Terrain::NO_WATER || FMath::Abs(G - Z) > 0.4 + 0.16 * Wide) return false;
				}
				return true;
			};
			if (R < art::GREEN_LEAST) break;
			const double Asked = R;
			while (R >= art::GREEN_LEAST && !Free(R)) R *= 0.75;
			Used.push_back({Best, R < art::GREEN_LEAST ? FMath::Min(Asked, 3.0) : R}); // Where something stands, look elsewhere.
			if (R < art::GREEN_LEAST || (R < 4.5 && Hash01(I, J, 131 + Turn) < 0.25)) continue;
			art::GreenArt Art;
			Art.radius = R;
			Art.seed = uint64(Hash(I, J, 137 + Turn)) << 20 ^ uint64(Now.Map ? Now.Map->Choices().seed : 0);
			Art.year = Year; Art.clime = Clime; Art.dry = Clime != art::Clime::Hot || RvDryAt(Land, Best); Art.city = !bEdge && High * 3 > int32(Near.size()); Art.edge = bEdge; Art.folk = FolkAt(Best);
			/* It looks at the street. */
			Vec2 Way{FMath::Cos(double(I * 3 + J)), FMath::Sin(double(I * 3 + J))};
			Art.street = 60;
			if (const Hit H = Net.Nearest(Best, 60, Kind::Road); const Edge* E = Net.GetEdge(H.edge)) if (const Vec2 To = E->At(H.s).XY() - Best; To.Length() > 1) { Way = To.Unit(); if (SpecOf(E->road).Paved()) Art.street = FMath::Max(0.0, H.distance - RulesOf(*E).side - R); }
			Art.frame = FrameAt({Best.x, Best.y, Land.Height(Best.x, Best.y)}, Way);
			const art::Frame At = Art.frame;
			Art.ground = [this, At](double X, double Y) { const art::V3 Q = At.At({X, Y, 0}); return Land.Height(Q.x, Q.y) - At.o.z; };
			const std::vector<Tree> Trees = Now.Trees ? Now.Trees->In(Best - Vec2{R, R}, Best + Vec2{R, R}) : std::vector<Tree>();
			Art.taken = [&Trees, At](double X, double Y) { const art::V3 Q = At.At({X, Y, 0}); return std::any_of(Trees.begin(), Trees.end(), [&](const Tree& T) { return (T.p - Vec2{Q.x, Q.y}).Length() < 0.9; }); };
			Out.bGreens = true;
			for (const art::Placement& Q : art::BuildGreen(Art)) Add(Q);
		}
	}
}

/** The ground of a farm: trodden earth around the buildings, and grass where the fields begin. Otherwise the corn would grow up to the doors. */
void FBuilder::AddGround(const WorksSite& Site, FRvMesh& Mesh)
{
	static const bool bOn = RvHas(TEXT("FarmGround"));
	const Vec2 Mid = Site.Middle();
	if (!bOn || Site.parts.empty() || Land.CoverAt(Mid.x, Mid.y, Land.Height(Mid.x, Mid.y)).farm < 0.2) return;
	auto Away = [&](Vec2 P) {
		double D = 1e9;
		for (const WorksSite::Part& Q : Site.parts) D = FMath::Min(D, FromRect(P - Q.p.XY(), {FMath::Cos(Q.turn), FMath::Sin(Q.turn)}, -Q.width / 2, Q.width / 2, -Q.depth / 2, Q.depth / 2));
		return D;
	};
	art::Random R(Site.seed ^ 0xFA23);
	constexpr int32 ROUND = 128;
	constexpr double GRASS = 9, STEP = 2.5;
	double Edge[ROUND], Far = 0;
	const double A1 = R.In(0, 6), A2 = R.In(0, 6);
	for (int32 K = 0; K < ROUND; K++)
	{
		const double A = K * UE_DOUBLE_TWO_PI / ROUND;
		const Vec2 To{FMath::Cos(A), FMath::Sin(A)};
		double Q = 140;
		while (Q > 4 && Away(Mid + To * Q) > GRASS + 1.2 * FMath::Sin(A * 5 + A1) + 0.7 * FMath::Sin(A * 13 + A2)) Q -= 0.5;
		Edge[K] = Q;
	}
	/* No sharp corners. */
	for (int32 Pass = 0; Pass < 3; Pass++) { double Old[ROUND]; for (int32 K = 0; K < ROUND; K++) Old[K] = Edge[K]; for (int32 K = 0; K < ROUND; K++) Edge[K] = (Old[(K + ROUND - 1) % ROUND] + 2 * Old[K] + Old[(K + 1) % ROUND]) / 4; }
	/* Up to a road, a track or water. */
	for (int32 K = 0; K < ROUND; K++)
	{
		const double A = K * UE_DOUBLE_TWO_PI / ROUND;
		for (double Q = 6; Q < Edge[K]; Q += 1.5) if (Taken(Mid.x + Q * FMath::Cos(A), Mid.y + Q * FMath::Sin(A))) { Edge[K] = Q - 1.5; break; }
		Far = FMath::Max(Far, Edge[K]);
	}
	const int32 Rings = FMath::Max(2, FMath::CeilToInt(Far / STEP));
	const uint32 First = Mesh.Positions.Num();
	const FLinearColor Earth(0.200f, 0.142f, 0.084f), Lawn(0.096f, 0.138f, 0.036f);
	for (int32 I = 0; I <= Rings; I++) for (int32 K = 0; K < ROUND; K++)
	{
		const double A = K * UE_DOUBLE_TWO_PI / ROUND, Q = Edge[K] * I / Rings, X = Mid.x + Q * FMath::Cos(A), Y = Mid.y + Q * FMath::Sin(A);
		const double Worn = Away({X, Y}) + 1.3 * FMath::Sin(X * 0.7 + A1) * FMath::Sin(Y * 0.6 + A2) + 0.8 * FMath::Sin(X * 0.23 + Y * 0.31);
		/* Its edge goes into the ground, so that no line of light shows under it. */
		const FVector3f P(FVector(X, Y, Land.Height(X, Y) + (I == Rings ? -0.02 : 0.08)) * 100 - Out.Origin);
		Mesh.Positions.Add(P);
		Mesh.Normals.Add(FVector3f(Land.Height(X - 2, Y) - Land.Height(X + 2, Y), Land.Height(X, Y - 2) - Land.Height(X, Y + 2), 4).GetSafeNormal());
		Mesh.UVs.Add(FVector2f(0, 0)); // No rows.
		Mesh.Colours.Add(FMath::Lerp(Earth, Lawn, float(FMath::SmoothStep(1.2, 5.0, Worn))).ToFColor(true));
		Mesh.Box += P;
		if (I == 0) continue;
		const uint32 C = First + I * ROUND + K, D = First + I * ROUND + (K + 1) % ROUND, L = C - ROUND, M = D - ROUND;
		Mesh.Indices.Append({L, D, C, L, M, D});
	}
	/* Weeds and bushes where the plough turns. */
	for (int32 K = 0; K < 26; K++)
	{
		const int32 At = R.Below(ROUND);
		const double A = At * UE_DOUBLE_TWO_PI / ROUND, Q = Edge[At] - R.In(0.3, 1.8), X = Mid.x + Q * FMath::Cos(A), Y = Mid.y + Q * FMath::Sin(A), Which = R.Unit();
		if (Away({X, Y}) < 4 || Taken(X, Y)) continue;
		Put(Which < 0.35 ? art::piece::BUSH : Which < 0.6 ? art::piece::FERN : Which < 0.8 ? art::piece::FLOWERS : art::piece::HAZEL, X, Y, R.In(0, 6), R.In(0.6, 1.0));
	}
}

/** Lamps, trees and flower boxes along the streets of towns: art::BuildPavement. A street belongs to the square that has its middle. */
void FBuilder::AddKerbsides(const FRvMoment& Now, const FBox2D& Square)
{
	static const bool bOn = RvHas(TEXT("Kerbsides")), bTrees = RvHas(TEXT("StreetTrees")), bBaskets = RvHas(TEXT("Baskets"));
	if (!bOn || !Homes) return;
	constexpr double ENDS = 10; // Free at a crossing, for its corners and traffic lights.
	for (const uint32 Id : Net.Near(Square.Min.X, Square.Min.Y, Square.Max.X, Square.Max.Y))
	{
		const Edge* E = Net.GetEdge(Id);
		if (!E || E->kind != Kind::Road || E->Length() < 2 * ENDS + 10) continue;
		const RoadSpec& Spec = SpecOf(E->road);
		const Vec2 Mid = E->path.At(E->Length() / 2);
		if (!Spec.Paved() || Spec.side < 1.8 || !Within(Square, Mid)) continue;
		if (Homes->Near({Mid.x - 45, Mid.y - 45}, {Mid.x + 45, Mid.y + 45}).size() < 2) continue;
		/* Bridges and tunnels have lamps of their own. */
		if (std::any_of(E->bridge.begin(), E->bridge.end(), [](uint8 Bed) { return Bed != 0; }) || !E->leaves.empty()) continue;
		/* What needs the kerb for itself. */
		std::vector<std::vector<Vec2>> Stops;
		std::vector<Vec2> Gates;
		if (Now.Layout) for (const auto& [Number, B] : Now.Layout->berths) if (B.edge == Id && !B.line.empty()) Stops.push_back(B.line);
		if (Now.Lanes && Now.Lanes->streets) for (const auto& [Number, Y] : Now.Lanes->streets->yards) if (FMath::Abs(Y.p.x - Mid.x) < E->Length() + 30 && FMath::Abs(Y.p.y - Mid.y) < E->Length() + 30) Gates.push_back(Y.p.XY());
		std::vector<Vec2> Mouths; ///< Where somebody drives over the pavement to a coach house.
		const auto& Ends = E->line;
		if (!Ends.empty())
		{
			Vec2 Low = Ends[0], High = Low;
			for (const auto& P : Ends) { Low = {FMath::Min(Low.x, P.x), FMath::Min(Low.y, P.y)}; High = {FMath::Max(High.x, P.x), FMath::Max(High.y, P.y)}; }
			for (const BuildingPtr& H : Homes->Near({Low.x - 30, Low.y - 30}, {High.x + 30, High.y + 30})) if (const CoachYard& C = CoachFor(*H); C && C.edge == Id) Mouths.push_back(C.At((Spec.half + C.kerb) / 2).XY());
		}
		for (const double Side : {-1.0, 1.0})
		{
			art::PavementArt Art;
			Art.length = E->Length() - 2 * ENDS;
			Art.width = Spec.side;
			Art.seed = Id;
			Art.trees = bTrees && bRich && !E->tram && Spec.side >= 2; // The wires of a tram need the room.
			Art.year = Year;
			Art.clime = Clime;
			Art.folk = FolkAt(Mid);
			Art.baskets = bBaskets && bRich;
			Art.along = [E, Side, Off = Spec.half, Up = Spec.kerb, ENDS](double S) {
				const double Where = FMath::Clamp(Side > 0 ? E->Length() - ENDS - S : ENDS + S, 0.0, E->Length());
				const Vec2 D = E->path.Direction(Where), Away = D.Left() * Side, Q = E->path.At(Where) + Away * Off;
				art::Frame F;
				F.o = {Q.x, Q.y, E->Z(Where) + Up};
				F.x = {Away.x, Away.y, 0};
				F.y = {-Away.y, Away.x, 0};
				return F;
			};
			Art.taken = [&](double X, double Y) {
				for (const Vec2& G : Gates) if ((G - Vec2(X, Y)).Length() < 16) return true;
				for (const Vec2& M : Mouths) if ((M - Vec2(X, Y)).Length() < 2.8) return true;
				for (const auto& Line : Stops) for (const Vec2& P : Line) if ((P - Vec2(X, Y)).Length() < 13) return true;
				for (const Kind Other : {Kind::Track, Kind::Canal}) if (const Hit H = Net.Nearest({X, Y}, 9, Other); Net.GetEdge(H.edge)) return true;
				/* Another road that comes close, as at a sharp corner. */
				for (const uint32 Near : Net.Near(X - 6, Y - 6, X + 6, Y + 6))
				{
					const Edge* O = Near == Id ? nullptr : Net.GetEdge(Near);
					if (!O || O->kind != Kind::Road) continue;
					for (size_t i = 0; i + 1 < O->line.size(); i++)
					{
						const Vec2 A = O->line[i], B = O->line[i + 1], D = B - A;
						const double Long = D.x * D.x + D.y * D.y, T = Long > 0 ? FMath::Clamp(((X - A.x) * D.x + (Y - A.y) * D.y) / Long, 0.0, 1.0) : 0;
						if ((A + D * T - Vec2(X, Y)).Length() < SpecOf(O->road).half + 0.8) return true;
					}
				}
				return false;
			};
			for (const art::Placement& Q : art::BuildPavement(Art)) Add(Q);
		}
	}
}

/** Lamps on the walls, cloth and arches over the narrow lanes of towns in the desert: art::BuildLane. A lane belongs to the square that has its middle. */
void FBuilder::AddLanes(const FRvMoment& Now, const FBox2D& Square)
{
	static const bool bOn = RvHas(TEXT("LaneLife"));
	if (!bOn || !bRich || !Homes) return;
	constexpr double ENDS = 7;
	for (const uint32 Id : Net.Near(Square.Min.X, Square.Min.Y, Square.Max.X, Square.Max.Y))
	{
		const Edge* E = Net.GetEdge(Id);
		if (!E || E->kind != Kind::Road || E->road != RoadKind::Lane || E->tram || !Within(Square, E->path.At(E->Length() / 2))) continue;
		if (std::any_of(E->bridge.begin(), E->bridge.end(), [](uint8 Bed) { return Bed != 0; })) continue;
		const double Edge = RulesOf(*E).side;
		/* The houses on both sides, and their doors. */
		struct FHouse { int32 Side; double From, To, Away; art::V3 Colour; };
		TArray<FHouse> Houses;
		TArray<std::pair<int32, double>> Doors;
		const Vec2 Mid = E->path.At(E->Length() / 2);
		const double Reach = E->Length() / 2 + 20;
		for (const BuildingPtr& H : Homes->Near(Mid - Vec2{Reach, Reach}, Mid + Vec2{Reach, Reach}))
		{
			if (H->empty || H->great != GreatStep::None || H->kind == BuildingKind::Square || H->kind == BuildingKind::Park) continue;
			const Vec2 Wall = H->p.XY() + H->Front() * (H->depth / 2);
			const Hit On = NearestOf(*E, Wall);
			if (On.distance > Edge + 2.5) continue;
			const Vec2 Left = E->path.Direction(On.s).Left();
			const int32 Side = (Wall - E->path.At(On.s)).Dot(Left) > 0 ? 1 : -1;
			if (H->Front().Dot(Left) * Side > -0.9) continue;
			art::TownArt Art = RvTownArt(Land, Net, *H, Now.Towns.get());
			Art.varied = Art.halls = true; Art.clime = Clime; Art.dry = Clime != art::Clime::Hot || RvDryAt(Land, H->p.XY());
			art::V3 Colour{1, 1, 1};
			for (const art::Placement& P : art::BuildTown(Art).still)
			{
				if (P.piece >= art::piece::ADOBE_BLANK && P.piece <= art::piece::ADOBE_SHOP) Colour = P.tint;
				if (art::IsFrontDoor(P.piece) && P.frame.o.z < H->p.z + 1.2) Doors.Add({Side, NearestOf(*E, {P.frame.o.x, P.frame.o.y}).s});
			}
			Houses.Add({Side, On.s - H->width / 2, On.s + H->width / 2, On.distance, Colour});
		}
		if (Houses.IsEmpty()) continue;
		art::LaneArt Art;
		Art.length = E->Length() - 2 * ENDS;
		Art.seed = Id;
		Art.along = [E, ENDS](double S) {
			const double Where = FMath::Clamp(ENDS + S, 0.0, E->Length());
			const Vec2 D = E->path.Direction(Where), Q = E->path.At(Where), L = D.Left();
			art::Frame F;
			F.o = {Q.x, Q.y, E->Z(Where)}; F.x = {D.x, D.y, 0}; F.y = {L.x, L.y, 0};
			return F;
		};
		Art.wall = [&](double S, int Side) {
			art::LaneWall W;
			for (const FHouse& H : Houses) if (H.Side == Side && S + ENDS >= H.From && S + ENDS <= H.To) { W.away = H.Away; W.edge = FMath::Min(S + ENDS - H.From, H.To - S - ENDS); W.colour = H.Colour; }
			for (const auto& [At, Where] : Doors) if (At == Side) W.door = FMath::Min(W.door, FMath::Abs(Where - S - ENDS));
			return W;
		};
		for (const art::Placement& Q : art::BuildLane(Art)) Add(Q);
	}
}

void FBuilder::AddYard(const Yard& Y)
{
	art::RoadDepotArt Art;
	Art.tram = Y.tram;
	Art.company = RvPaint(Y.company);
	Art.seed = Y.id;
	Art.varied = RvDepotLooks(); Art.local = RvRegions(); Art.year = Year; Art.clime = Clime; Art.dry = Clime != art::Clime::Hot || RvDryAt(Land, Y.p.XY());
	AddStill(art::BuildRoadDepot(Art, GateOf(Y)));
}

/** A dock: its yard on land and its deck on piles. */
static bool FullAirport(const Terrain& Land, const Slab& S, const Layout& Stops, art::Clime Clime, art::AirportArt& Art)
{
	if (!AirportArtOf(S, Stops, Art)) return false;
	static const bool bLanes = RvHas(TEXT("MownLanes"));
	Art.squares = !bLanes; Art.local = RvRegions();
	if (RvPortWorlds()) { Art.clime = Clime; Art.dry = RvDryAt(Land, S.At(S.Length() / 2).XY()); }
	Art.life = RvPortLife();
	return true;
}

static FRvDock FullDock(const Terrain& Land, const Slab& S, const art::V3& Paint, art::Clime Clime)
{
	FRvDock D = RvDockOf(S, Paint);
	const art::Frame At = D.Frame;
	D.Art.ground = [&Land, At](double X, double Y) { const art::V3 Q = At.At({X, Y, 0}); return Land.Height(Q.x, Q.y) - At.o.z; };
	D.Art.life = RvPortLife();
	if (RvPortWorlds()) { const art::V3 Q = At.At({-15, 0, 0}); D.Art.clime = Clime; D.Art.dry = RvDryAt(Land, {Q.x, Q.y}); } // On the land: nothing grows on the water.
	return D;
}

} // namespace: RvNear.cpp asks for this one.
std::vector<art::Placement> RvPortCrowd(const Terrain& Land, const Slab& S, const FRvMoment& Now)
{
	const art::Clime Clime = RvClimeOf(Now.Map.get());
	if (S.dock) { FRvDock D = FullDock(Land, S, RvPaint(1), Clime); D.Art.wait = true; return art::BuildDock(D.Art, D.Frame).people; }
	art::AirportArt Art;
	if (!Now.Layout || !FullAirport(Land, S, *Now.Layout, Clime, Art)) return {};
	Art.wait = true;
	return art::BuildAirport(Art).people;
}
namespace {

/** An airport: its ground as one mesh, and its buildings. */
void FBuilder::AddAirport(const Slab& S, const FRvMoment& Now, FRvMesh& Mesh)
{
	art::AirportArt Art;
	if (!Now.Layout || !FullAirport(Land, S, *Now.Layout, Clime, Art)) return;
	AddShape(Mesh, art::PaveAirport(Art), Out.Origin);
	const art::WorksLook Look = art::BuildAirport(Art);
	AddLook(Look);
	AddHands(Look, 0, S.station);
}

void FBuilder::AddDock(const Slab& S)
{
	const FRvDock D = FullDock(Land, S, Paint, Clime);
	const art::WorksLook Look = art::BuildDock(D.Art, D.Frame);
	AddStill(Look);
	AddHands(Look, 0, S.station);
}

void FBuilder::AddShipyard(const Shipyard& Y)
{
	const Vec2 Gate = Y.Gate();
	const double Water = Land.Water(Gate.x, Gate.y);
	art::ShipyardArt Art;
	Art.slip = Y.slip;
	if (Water != Terrain::NO_WATER) Art.above = FMath::Max(0.3, Y.z - Water);
	Art.company = RvPaint(Y.company);
	Art.seed = Y.id;
	Art.life = RvPortLife();
	if (RvPortWorlds()) { Art.clime = Clime; Art.dry = RvDryAt(Land, Y.p); }
	const art::WorksLook Look = art::BuildShipyard(Art, FrameAt({Y.p.x, Y.p.y, Y.z}, Y.out));
	AddStill(Look);
	AddHands(Look, 0, 0);
}

/** The stone banks of a canal and its locks. Parts in water that was there, and aqueducts, have none. */
void FBuilder::AddCanal(uint32 Id, const FRvMoment& Now)
{
	const Edge* E = Net.GetEdge(Id);
	if (!E || E->kind != Kind::Canal) return;
	const double Long = E->Length();
	auto Along = [E, Long](double At) {
		const double On = FMath::Clamp(At, 0.0, Long);
		const Vec2 P = E->path.At(On);
		return FrameAt({P.x, P.y, E->Z(On)}, E->path.Direction(On));
	};
	/* Stretches on the ground, between the locks. */
	TArray<TPair<double, double>> Shut;
	for (const Lock& L : E->locks)
	{
		/* The lock says how far its own walls and steps reach on each side. */
		art::LockArt Reach;
		const Vec2 Middle = E->path.At(L.s);
		Reach.middle = FrameAt({Middle.x, Middle.y, E->Z(L.s)}, E->path.Direction(L.s));
		Reach.before = L.a; Reach.after = L.b; Reach.seed = L.id;
		Shut.Emplace(L.s - art::LockReach(Reach, false), L.s + art::LockReach(Reach, true));
	}
	double From = -1;
	auto End = [&](double To) {
		if (From >= 0 && To - From > 4)
		{
			art::CanalArt Art;
			Art.along = Along; Art.from = From; Art.to = To;
			const Vec2 First = E->path.At(From);
			Art.seed = uint64(int64(First.x * 7)) * 2654435761u ^ uint64(int64(First.y * 7));
			Art.busy = 0.3;
			Art.ground = [&Land = Land](double X, double Y) { return Land.Height(X, Y); };
			auto Look = art::BuildCanal(Art);
			InStone(Look.still, First);
			AddStill(Look);
		}
		From = -1;
	};
	double At = 0;
	for (size_t k = 0; k + 1 < E->line.size(); k++)
	{
		const double Next = FMath::Min(Long, At + (E->line[k + 1] - E->line[k]).Length());
		const bool bGround = E->bridge[k] == uint8(Bed::Ground) && E->bridge[k + 1] == uint8(Bed::Ground);
		double A = At;
		for (const TPair<double, double>& S : Shut) if (S.Key < Next && S.Value > A)
		{
			if (bGround && S.Key > A) { if (From < 0) From = A; End(S.Key); } else End(FMath::Min(S.Key, A));
			A = FMath::Max(A, S.Value);
		}
		if (bGround && A < Next) { if (From < 0) From = A; } else End(A);
		At = Next;
	}
	End(Long);
	/* Aqueducts: the trough and what carries it. The water on it comes from the world. */
	const int32 Count = int32(E->bridge.size());
	for (int32 i = 0; i < Count; i++)
	{
		if (E->bridge[i] != uint8(Bed::Bridge)) continue;
		int32 Last = i;
		while (Last + 1 < Count && E->bridge[Last + 1] == uint8(Bed::Bridge)) Last++;
		art::AqueductArt Art;
		Art.style = E->bridge_kind == BridgeKind::Iron ? art::AqueductArt::Style::Iron : E->bridge_kind == BridgeKind::Steel ? art::AqueductArt::Style::Steel : E->bridge_kind == BridgeKind::Concrete ? art::AqueductArt::Style::Concrete : art::AqueductArt::Style::Stone;
		Art.along = Along;
		Art.from = FMath::Max(0.0, (i - 1.0) * E->Spacing());
		Art.to = FMath::Min(Long, (Last + 1.0) * E->Spacing());
		Art.ground = [&Land = Land](double X, double Y) { return Land.Height(X, Y); };
		Art.free = [this, E](double S) { return IsFreeBelow(Net, *E, S); };
		art::BridgeLook Look = art::BuildAqueduct(Art);
		InStone(Look.still, E->path.At((Art.from + Art.to) / 2));
		AddStill(Look);
		i = Last;
	}
	for (const Lock& L : E->locks)
	{
		art::LockArt Art;
		Art.middle = Along(L.s);
		Art.before = L.a; Art.after = L.b;
		Art.seed = L.id;
		/* The gates move, so they are drawn with the ships. */
		auto Look = art::BuildLock(Art);
		InStone(Look.still, E->path.At(L.s));
		AddStill(Look);
	}
}

/** Rails in the road, the wire above them and its posts. Trams keep to the lane at the kerb. */
void FBuilder::AddTram(uint32 Id, const FRvMoment& Now, FRvMesh& Mesh)
{
	const Edge* E = Net.GetEdge(Id);
	const Street* S = Now.Lanes && Now.Lanes->net.get() == &Net ? Now.Lanes->Of(Id) : nullptr;
	if (!E || !S || S->to - S->from < 2) return;
	const Lanes& L = *Now.Lanes;
	const RoadSpec& Spec = SpecOf(E->road);
	art::Shape Body;
	std::vector<art::Placement> Hung;
	art::TramPostArt Posts;
	Posts.tracks.clear();
	auto V = [](const Vec3& P) { return art::V3{P.x, P.y, P.z}; };
	for (const bool bForward : {false, true})
	{
		if (!S->lanes[bForward]) continue;
		const Lane Track(Way{Id, bForward}, 0);
		const double From = L.Begin(Track), To = L.End(Track);
		const int32 Parts = FMath::Max(1, FMath::CeilToInt32((To - From) / 2));
		std::vector<art::V3> Line;
		/* Not over a part of a bridge that opens: it has its own rails, and no wire. */
		auto Lay = [&] { if (Line.size() > 1) { art::PaveTramRails(Line, Spec.cars ? art::TramBed::Setts : art::TramBed::None, Body); art::HangTramWire(Line, Hung); } Line.clear(); };
		for (int32 i = 0; i <= Parts; i++)
		{
			const Vec3 P = L.Point(Track, From + (To - From) * i / Parts);
			bool bOpen = false;
			for (const Leaf& Part : E->leaves) { const Vec3 Mid = E->At(Part.s); const Vec2 Dir = E->path.Direction(Part.s); if (FMath::Abs((P.x - Mid.x) * Dir.x + (P.y - Mid.y) * Dir.y) < Part.half) bOpen = true; }
			if (bOpen) Lay(); else Line.push_back(V(P));
		}
		Lay();
		Posts.tracks.push_back(bForward ? L.OffsetOf(Track) : -L.OffsetOf(Track));
		/* Over the crossing at its end, to every road with rails. */
		if (const Crossing* C = L.At(L.EndOf(Track))) for (const Turn& T : C->turns)
		{
			const Street* Next = L.Of(T.to.edge);
			if (!(T.from == Track) || T.back || T.to.index || !Next || !Next->tram || T.line.size() < 2) continue;
			Line.clear();
			for (const Vec3& P : T.line) Line.push_back(V(P));
			art::PaveTramRails(Line, art::TramBed::None, Body);
			art::HangTramWire(Line, Hung);
		}
	}
	Posts.along = [E](double At) {
		const double On = FMath::Clamp(At, 0.0, E->Length());
		art::Frame F = FrameAt({E->path.At(On).x, E->path.At(On).y, E->Z(On)}, E->path.Direction(On));
		return F;
	};
	Posts.half = Spec.half; Posts.kerb = Spec.kerb;
	for (const art::Placement& P : Hung) Add(P);
	if (!Posts.tracks.empty())
	{
		double From = S->from;
		std::vector<Leaf> Open = E->leaves;
		std::sort(Open.begin(), Open.end(), [](const Leaf& A, const Leaf& B) { return A.s < B.s; });
		Open.push_back({0, S->to + 1, 0, 0});
		for (const Leaf& Part : Open)
		{
			Posts.from = From; Posts.to = FMath::Min(S->to, Part.s - Part.half - 1);
			if (Posts.to - Posts.from > 2) for (const art::Placement& P : art::BuildTramPosts(Posts)) Add(P);
			From = Part.s + Part.half + 1;
		}
	}
	AddShape(Mesh, Body, Out.Origin);
}

void FBuilder::AddStop(const Berth& B, const FRvMoment& Now, FRvMesh& Mesh)
{
	art::StopArt Art;
	if (!Now.Lanes || !StopArtOf(Net, *Now.Lanes, B, Now.Date.year, Art)) return;
	PaintOf(B.station, Now);
	Art.company = Paint;
	if (RvStreetWorlds()) { const art::V3 Q = Art.along(0).o; Art.clime = Clime; Art.dry = RvDryAt(Land, {Q.x, Q.y}); RvLoadOf(Now, B.station, Art.goods, Art.load); } else Art.year = FMath::Min(Art.year, 2000);
	AddStill(art::BuildStop(Art));
	AddShape(Mesh, art::PaintStop(Art), Out.Origin);
}

/** A yard with bays for buses or trucks. */
void FBuilder::AddBays(const Slab& S, const FRvMoment& Now, FRvMesh& Mesh)
{
	const Berth* Bay = FirstBay(Now, S);
	if (!Bay) return;
	if (Bay->Lay())
	{
		/* One bay in the place of the pavement. */
		art::LayArt Lay;
		if (!RvLayOf(Net, *Now.Lanes, *Bay, Now.Date.year, Lay)) return;
		if (RvStreetWorlds()) { const art::V3 Q = Lay.along(0).o; Lay.clime = Clime; Lay.dry = RvDryAt(Land, {Q.x, Q.y}); RvLoadOf(Now, S.station, Lay.goods, Lay.load); } else Lay.year = FMath::Min(Lay.year, 2000);
		Lay.company = Paint;
		AddStill(art::BuildLay(Lay));
		AddShape(Mesh, art::PaveLay(Lay), Out.Origin);
		return;
	}
	art::BayYardArt Art;
	if (!RvBaysOf(Land, Now, S, Art)) return;
	Art.company = Paint;
	AddStill(art::BuildBayYard(Art));
	if (Art.hall)
	{
		const BayHall H = HallOver(*Now.Lanes, *Now.Layout, S);
		art::HallArt Hall;
		Hall.frame = FrameAt(H.p, H.front);
		Hall.length = H.length; Hall.depth = H.depth; Hall.height = H.height;
		Hall.bays = S.bays;
		Hall.company = Paint;
		if (H.length > 0) AddLook(art::BuildHall(Hall));
	}
	art::Shape Ground = art::PaveBayYard(Art);
	if (S.rails)
	{
		/* Rails and wires follow the ways of the trams. */
		std::vector<art::Placement> Hung;
		bool bJoined = false;
		for (const auto& [Id, B] : Now.Layout->berths)
		{
			if (B.yard != S.id) continue;
			for (const bool bFar : {false, true})
			{
				if (bFar && !BayFar(*Now.Lanes, B)) continue;
				for (const BayPart Part : {BayPart::In, BayPart::Out, BayPart::Join})
				{
					if (Part == BayPart::Join && bJoined && !bFar) continue;
					std::vector<art::V3> Line;
					for (const Vec3& Q : BayLine(*Now.Lanes, B, S.z, Part, bFar)) Line.push_back({Q.x, Q.y, Q.z});
					if (Line.size() < 2) continue;
					art::PaveTramRails(Line, art::TramBed::None, Ground);
					art::HangTramWire(Line, Hung);
				}
			}
			bJoined = true;
		}
		for (const art::Placement& Q : Hung) Add(Q);
	}
	AddShape(Mesh, Ground, Out.Origin);
}

/** A track that is not plain: masts and wires, or the beam of a monorail, or the guideway of a maglev. */
void FBuilder::AddWay(uint32 Id, const FRvMoment& Now, FRvMesh& Mesh)
{
	const Edge* E = Net.GetEdge(Id);
	if (!E || E->kind != Kind::Track || E->Length() < 1) return;
	const double Long = E->Length();
	auto Along = [E, Long](double S) {
		const double On = FMath::Clamp(S, 0.0, Long);
		const Vec2 P = E->path.At(On);
		return FrameAt({P.x, P.y, E->Z(On)}, E->path.Direction(On));
	};
	auto BedAt = [E](double S) { return Bed(E->bridge[FMath::Clamp(FMath::RoundToInt32(S / E->Spacing()), 0, int32(E->bridge.size()) - 1)]); };
	const art::Way Way = RvWayOf(*E);
	if (Way == art::Way::Rails)
	{
		/* The sleepers of an add-on. AddTrack leaves out those of the game. */
		if (const int32 Own = RvOwnPiece(Good::Track, int32(E->rail)))
		{
			const uint8 Before = Is;
			Is = NOTHING_SEEN; // Who looks through wires still sees the track.
			for (const art::Placement& P : art::BuildTies(Along, 0, Long, Own, RvOwnSize(Own).Along, RvPaint(E->owner), [E](double S) { return !RvInLeaf(*E, S); })) Add(P);
			Is = Before;
		}
		if (LikeOf(E->rail) != Rail::Electric) return;
		art::WireArt Wires;
		Wires.along = Along;
		Wires.free = [E](double S) { for (double Road : E->crossings) if (FMath::Abs(S - Road) < 9) return false; return !RvInLeaf(*E, S, 7); };
		Wires.roof = [BedAt](double S) { return BedAt(S) == Bed::Tunnel; };
		/* No wire over a part that opens. */
		double From = 0;
		std::vector<Leaf> Parts = E->leaves;
		std::sort(Parts.begin(), Parts.end(), [](const Leaf& A, const Leaf& B) { return A.s < B.s; });
		Parts.push_back({0, Long + 1, 0, 0});
		for (const Leaf& L : Parts)
		{
			Wires.from = From; Wires.to = FMath::Min(Long, L.s - L.half);
			if (Wires.to - Wires.from > 4) for (const art::Placement& P : art::BuildWires(Wires)) Add(P);
			From = L.s + L.half;
		}
		return;
	}
	art::WayArt Art;
	Art.way = Way; Art.along = Along;
	Art.lean = [this, E](double S) { return RvLeanAt(Net, *E, S); };
	Art.bed = [BedAt](double S) { const Bed Is = BedAt(S); return Is == Bed::Bridge ? art::WayBed::Bridge : Is == Bed::Tunnel ? art::WayBed::Tunnel : art::WayBed::Ground; };
	art::Shape Body;
	/* No plain track in a switch, where tracks cross, and where a beam lies in a road. */
	TArray<FVector2D, TInlineAllocator<8>> Gaps;
	Gaps.Add(FVector2D(-1, RvClearAt(Net, *E, false)));
	TArray<FRvOver> Over;
	RvOversOn(Net, *E, Over);
	for (const FRvOver& O : Over)
	{
		if (!O.bRoad)
		{
			const FRvJoint J = RvCrossAt(Net, *E, O);
			Gaps.Add(FVector2D(O.S - J.Reach, O.S + J.Reach));
			if (J.Legs[0] == E->id) art::PaveCross(RvCrossOf(Net, J), Body);
			continue;
		}
		art::CrossingArt Gate;
		Gate.way = Way;
		Gate.angle = O.Angle;
		const double Reach = art::RoadReach(Gate);
		if (Reach > 0) Gaps.Add(FVector2D(O.S - Reach, O.S + Reach));
	}
	for (const Leaf& L : E->leaves) Gaps.Add(FVector2D(L.s - L.half, L.s + L.half));
	Gaps.Add(FVector2D(Long - RvClearAt(Net, *E, true), Long + 1));
	Gaps.Sort([](const FVector2D& A, const FVector2D& B) { return A.X < B.X; });
	for (int32 g = 0; g + 1 < Gaps.Num(); g++)
	{
		Art.from = FMath::Max(0.0, Gaps[g].Y); Art.to = FMath::Min(Long, Gaps[g + 1].X);
		if (Art.to - Art.from < 0.05) continue;
		art::PaveWay(Art, Body);
		for (const art::Placement& P : art::DressWay(Art)) Add(P);
	}
	/* The part of a switch or a crossing that stands still, once: with its first edge. */
	for (const bool bAtB : {false, true}) if (const Node* N = Net.GetNode(bAtB ? E->b : E->a))
	{
		TArray<FRvJoint> Joints;
		RvJointsAt(Net, *N, Joints);
		for (const FRvJoint& J : Joints)
		{
			if (J.First() != E->id) continue;
			if (J.bCross) art::PaveCross(RvCrossOf(Net, J), Body); else art::PaveSwitch(RvSwitchOf(Net, J), J.Reach, Body);
		}
	}
	AddShape(Mesh, Body, Out.Origin);
	/* A buffer at an open end, but not in front of a depot. */
	for (const bool bAtB : {false, true})
	{
		const Node* N = Net.GetNode(bAtB ? E->b : E->a);
		if (!N || N->edges.size() != 1) continue;
		bool bDepot = false;
		if (Now.Rails) for (const auto& [Did, D] : Now.Rails->depots) bDepot |= D.node == N->id;
		if (bDepot) continue;
		std::vector<art::Placement> End;
		art::Frame F = Along(bAtB ? Long : 0);
		if (!bAtB) { F.x = F.x * -1.0; F.y = F.y * -1.0; }
		art::AddWayEnd(Way, F, End);
		for (const art::Placement& P : End) Add(P);
	}
}

void FBuilder::AddDepot(const Depot& D, FRvMesh& Mesh)
{
	art::DepotArt Art;
	if (const Node* N = Net.GetNode(D.node); N && !N->edges.empty()) if (const Edge* E = Net.GetEdge(N->edges[0])) Art.way = RvWayOf(*E);
	Art.company = RvPaint(D.company);
	Art.seed = D.id;
	Art.varied = RvDepotLooks(); Art.local = RvRegions(); Art.year = Year; Art.clime = Clime; Art.dry = Clime != art::Clime::Hot || RvDryAt(Land, D.p.XY());
	AddStill(art::BuildDepot(Art, FrameAt(D.p, D.in * -1.0)));
	AddShape(Mesh, art::PaveDepot(Art, FrameAt(D.p, D.in * -1.0)), Out.Origin);
}

/** Room for a square before the building, and for a path from there to the road. */
const art::CourtArt& FBuilder::CourtOf(const Slab& S, const FRvMoment& Now)
{
	if (const art::CourtArt* Known = Courts.Find(S.id)) return *Known;
	art::CourtArt& Art = Courts.Add(S.id);
	Art.half = 0;
	static const bool bOn = RvHas(TEXT("Courts"));
	if (!bOn || !bRich || S.hall < 0 || !Now.Around) return Art;
	const Vec3 P = S.HallAt();
	const Vec2 Front = S.HallFront();
	const art::Site House = SiteAt(Land, P.XY(), FMath::Atan2(Front.y, Front.x), art::Body::Station, S.id);
	Art.frame = House.frame; Art.ground = House.ground; Art.seed = S.id;
	Art.clime = RvClimeOf(Chart); Art.dry = Art.clime != art::Clime::Hot || RvDryAt(Land, P.XY());
	const art::Frame At = Art.frame;
	std::vector<Vec2> Trunks;
	if (Now.Trees) for (const auto& T : Now.Trees->In({P.x - 70, P.y - 70}, {P.x + 70, P.y + 70})) Trunks.push_back(T.p);
	std::vector<art::YardArt> Gardens;
	if (Homes) for (const BuildingPtr& H : Homes->Near({P.x - 70, P.y - 70}, {P.x + 70, P.y + 70})) if (const art::YardArt& Y = YardFor(*H); Y.use != art::YardUse::None) Gardens.push_back(Y);
	auto Free = [&](double X, double Y, double Room) {
		const art::V3 Q = At.At({X, Y, 0});
		if (Taken(Q.x, Q.y) || (Homes && Homes->At({Q.x, Q.y}, Room))) return false;
		for (const Vec2& T : Trunks) if ((T - Vec2{Q.x, Q.y}).Length() < Room + 0.3) return false;
		for (const art::YardArt& G : Gardens) if (FromRect(Vec2{Q.x - G.frame.o.x, Q.y - G.frame.o.y}, Vec2{G.frame.x.x, G.frame.x.y}, G.x0, G.x1, G.y0, G.y1) < Room) return false;
		const Vec3 G{Q.x, Q.y, Land.Height(Q.x, Q.y)};
		return !Now.Around->InTheWay(G, Room) && !Now.Around->OnStation(G, 0.2);
	};
	Out.bCourt = true; // Also when there is no room now.
	double Half = 0;
	/* The rules keep the ground of a larger square free, and say when it was paved. Without one there is a small square where there is room. */
	static const bool bSquares = RvHas(TEXT("Squares"));
	if (bSquares) Art.year = S.square_year;
	if (bSquares && S.square > 0) { Art.size = S.square; art::CourtFit(Art); Half = Art.half; }
	else for (const auto& [Deep, Wide] : {std::pair{12.6, 10.5}, std::pair{12.6, 7.4}, std::pair{9.6, 7.4}})
	{
		bool bFree = true;
		double Low = 1e9, High = -1e9;
		for (int32 I = 0; I < 5 && bFree; I++) for (int32 J = 0; J < 9 && bFree; J++)
		{
			const double X = Art.x0 + 0.4 + (Deep - Art.x0 - 0.4) * I / 4, Y = Wide * (J / 4.0 - 1), Z = Art.ground(X, Y);
			Low = FMath::Min(Low, Z); High = FMath::Max(High, Z);
			bFree = High - Low < 1.3 && Free(X, Y, 1);
		}
		if (bFree) { Half = Wide; Art.x1 = Deep; break; }
	}
	Art.half = Half;
	if (Half == 0) return Art;
	/* Straight to the nearest road, when nothing lies between. */
	const art::V3 Gate = At.At({Art.x1, 0, 0});
	const Hit H = Net.Nearest({Gate.x, Gate.y}, 70, Kind::Road);
	const Edge* E = Net.GetEdge(H.edge);
	if (!E) return Art;
	const Vec3 To = E->At(H.s);
	const art::V3 Way = art::V3{To.x, To.y, 0} - art::V3{Gate.x, Gate.y, 0};
	const double All = FMath::Sqrt(Way.x * Way.x + Way.y * Way.y), Long = All - RulesOf(*E).side - 0.1;
	if (Long < 0.8 || FMath::Abs(To.z - Land.Height(To.x, To.y)) > 1.5) return Art;
	const art::V3 Go{(Way.x * At.x.x + Way.y * At.x.y) / All, (Way.x * At.y.x + Way.y * At.y.y) / All, 0};
	if (Go.x < 0.25) return Art; // The road lies behind the station.
	double Before = Art.ground(Art.x1, 0);
	for (double Q = 1; Q < Long; Q += 1)
	{
		const double X = Art.x1 + Go.x * Q, Y = Go.y * Q, Z = Art.ground(X, Y);
		if (FMath::Abs(Z - Before) > 0.4 || !Free(X, Y, Q > Long - 1.5 ? 0.0 : 1.4)) return Art;
		Before = Z;
	}
	Art.path = {{Art.x1 - 0.1, 0, 0}, {Art.x1 + Go.x * Long, Go.y * Long, 0}};
	return Art;
}

void FBuilder::AddPlatform(const Slab& S, const FRvMoment& Now, FRvMesh& Mesh, uint8 Style)
{
	const Layout& All = *Now.Layout;
	art::PlatformSite Site = RvPlatformOf(Land, S, Paint, Chart);
	static const bool bEnds = RvHas(TEXT("PlatformEnds"));
	if (bEnds)
	{
		Site.land = [this](art::V3 At) { return Land.Height(At.x, At.y); };
		const Vec3 Hall = S.hall >= 0 ? S.HallAt() : Vec3{1e9, 1e9, 0};
		for (const art::Placement& Q : art::PlantPlatform(Site, [&](art::V3 At) { return FMath::Square(At.x - Hall.x) + FMath::Square(At.y - Hall.y) > 15.0 * 15.0 && !Taken(At.x, At.y) && !(Now.Around && Now.Around->OnStation({At.x, At.y, S.z}, 0.1)); })) Add(Q);
	}
	for (const art::Placement& P : art::BuildPlatform(Site)) Add(P);
	AddShape(Mesh, art::PlatformBody(Site), Out.Origin);
	if (S.stairs >= 0)
	{
		/* A bridge to the next platform on the right. */
		const art::Frame Here = Site.along(S.stairs);
		const Slab* Next = nullptr;
		double Near = 40;
		for (const auto& [Id, O] : All.slabs)
		{
			if (Id == S.id || O.station != S.station || O.stairs < 0) continue;
			const Vec3 P = O.At(O.stairs);
			const double Right = (P.x - Here.o.x) * Here.x.x + (P.y - Here.o.y) * Here.x.y, Ahead = (P.x - Here.o.x) * Here.y.x + (P.y - Here.o.y) * Here.y.y;
			if (Right > 1 && Right < Near && FMath::Abs(Ahead) < 4) { Near = Right; Next = &O; }
		}
		if (Next)
		{
			art::Frame There = Here;
			const Vec3 P = Next->At(Next->stairs);
			There.o = {P.x, P.y, Next->z};
			for (const art::Placement& Q : art::BuildFootbridge(Here, There, Paint, RvVaried() ? Clime : art::Clime::Mild, Site.dry)) Add(Q);
		}
	}
	static const bool bDoors = RvHas(TEXT("Doors"));
	if (S.door >= 0 && bDoors) AddLook(art::BuildDoor(Site, S.door, S.door_way, [this](double X, double Y) { return Land.Height(X, Y); }));
	/* A building beyond the tracks has a bridge of its own. */
	if (S.hall_way != 0 && bDoors) AddLook(art::BuildDoor(Site, S.HallStairs(), S.hall_way, [this](double X, double Y) { return Land.Height(X, Y); }));
	if (S.hall < 0) return;
	const Vec3 P = S.HallAt();
	const Vec2 Front = S.HallFront();
	art::Site House = SiteAt(Land, P.XY(), FMath::Atan2(Front.y, Front.x), art::Body::Station, S.id);
	House.floor = S.z - 0.12 - House.frame.o.z;
	House.front = 0;
	/* The building follows the look that the player chose for the station. */
	art::StationArt Art;
	Art.look = art::StationLook(FMath::Min(int32(LikeOf(StationStyle(Style))), int32(art::StationLook::End) - 1));
	Art.seed = S.id;
	Art.frame = House.frame;
	Art.floor = House.floor;
	Art.ground = House.ground;
	Art.accent = Paint;
	Art.varied = RvVaried(); Art.clime = Site.clime; Art.dry = Site.dry;
	Art.local = RvRegions();
	if (RvHas(TEXT("Periods"))) Art.year = S.year; // It looks like the time in which it was built.
	if (RvHas(TEXT("Renewals"))) Art.renewed = S.renewed; // All new, or the old building with a modern part.
	if (const int32 Own = RvOwnPiece(Good::Station, Style))
	{
		Art.frame.o = Art.frame.At({0, 0, Art.floor});
		Add(RvOwnAt(Own, Art.frame, Paint));
	}
	else AddLook(art::BuildStation(Art));
	if (art::CourtArt Court = CourtOf(S, Now); Court.half > 0)
	{
		Court.accent = Paint;
		AddShape(Mesh, art::PaveCourt(Court), Out.Origin);
		AddLook(art::BuildCourt(Court));
	}
}

/** The colour of a crop, with bytes as in a picture. */
FColor CropColour(FieldLook Look)
{
	switch (Look)
	{
		case FieldLook::Ploughed: return FLinearColor(0.135f, 0.082f, 0.046f).ToFColor(true);
		case FieldLook::Green: return FLinearColor(0.095f, 0.165f, 0.032f).ToFColor(true);
		case FieldLook::Ripe: return FLinearColor(0.44f, 0.31f, 0.095f).ToFColor(true);
		case FieldLook::Harvested: return FLinearColor(0.36f, 0.275f, 0.125f).ToFColor(true);
		default: return FLinearColor(0.115f, 0.155f, 0.042f).ToFColor(true);
	}
}

void FBuilder::AddFields(const WorksSite& Site, const FRvMoment& Now, FRvMesh& Mesh)
{
	const Place Here{&Land, *Now.Net, *Now.Houses, *Now.Towns, Now.Map.get(), Now.Homes.get(), Now.Layout.get()};
	const auto Busy = Now.Life ? Now.Life->find(Site.id) : std::map<uint32_t, int>::const_iterator();
	const bool bAwake = Now.Life && Busy != Now.Life->end() && Busy->second > 0;
	for (const Field& F : FieldsOf(Site, Here))
	{
		const FieldLook Look = bAwake ? LookOf(F, Now.Date.day_of_year, Now.Date.year) : FieldLook::Meadow;
		if (bAwake) for (int32 d = 1; d <= 120; d++) if (d == 120 || Now.Date.day_of_year + d > 364 || LookOf(F, Now.Date.day_of_year + d, Now.Date.year) != Look) { Out.Until = FMath::Min(Out.Until, Now.Day + d); break; }
		art::FieldArt Art;
		for (int32 k = 0; k < 4; k++) Art.corner[k] = {F.corner[k].x, F.corner[k].y, 0};
		Art.crop = art::Crop(Look);
		Art.seed = F.seed;
		Art.grow = art::GrowOf(art::Trade(LikeOf(Site.kind)));
		Art.ground = [this](double X, double Y) { return Land.Height(X, Y); };
		for (const art::Placement& P : art::BuildField(Art)) Add(P);
		for (const art::Placement& P : art::BuildHedges(Art)) Add(P);

		/* The same colour on the land itself. */
		const double Long = (F.corner[1] - F.corner[0]).Length(), Deep = (F.corner[3] - F.corner[0]).Length();
		const int32 Nx = FMath::Max(1, FMath::CeilToInt(Long / 4)), Ny = FMath::Max(1, FMath::CeilToInt(Deep / 4));
		const uint32 First = Mesh.Positions.Num();
		const FColor Colour = CropColour(Look);
		for (int32 j = 0; j <= Ny; j++) for (int32 i = 0; i <= Nx; i++)
		{
			const double U = double(i) / Nx, V = double(j) / Ny;
			const Vec2 A = F.corner[0] + (F.corner[1] - F.corner[0]) * U, B = F.corner[3] + (F.corner[2] - F.corner[3]) * U, P = A + (B - A) * V;
			const FVector3f Q(FVector(P.x, P.y, Land.Height(P.x, P.y) + 0.05) * 100 - Out.Origin);
			Mesh.Positions.Add(Q);
			Mesh.Normals.Add(FVector3f(Land.Height(P.x - 2, P.y) - Land.Height(P.x + 2, P.y), Land.Height(P.x, P.y - 2) - Land.Height(P.x, P.y + 2), 4).GetSafeNormal());
			Mesh.UVs.Add(FVector2f(U * Long, V * Deep));
			Mesh.Colours.Add(Colour);
			Mesh.Box += Q;
			if (i == 0 || j == 0) continue;
			const uint32 C = First + j * (Nx + 1) + i, D = C - 1, L = C - Nx - 1, K = L - 1;
			Mesh.Indices.Append({K, C, L, K, D, C});
		}
	}
}

} // namespace

/** The walls of a bridge, a tunnel, a canal or a lock in the stone of their world. */
void FBuilder::InStone(std::vector<art::Placement>& All, Vec2 P) const
{
	static const bool bOn = RvHas(TEXT("StoneWorlds"));
	if (bOn && bRich) art::DressStone(All, Clime, RvDryAt(Land, P));
}

void FBuilder::AddBridges(const Edge& E, const FRvMoment& Now)
{
	if (E.kind == Kind::Canal) return; // An aqueduct comes with the canal.
	const int32 Count = int32(E.bridge.size());
	for (int32 i = 0; i < Count; i++)
	{
		if (E.bridge[i] != uint8(Bed::Bridge)) continue;
		int32 End = i;
		while (End + 1 < Count && E.bridge[End + 1] == uint8(Bed::Bridge)) End++;
		art::BridgeArt Art;
		Art.road = E.kind == Kind::Road;
		if (Art.road) Art.half = SpecOf(E.road).half + SpecOf(E.road).side + 0.38;
		static_assert(int(art::BridgeArt::Style::End) == int(BridgeKind::COUNT));
		Art.style = art::BridgeArt::Style(LikeOf(E.bridge_kind));
		if (const int32 Own = RvOwnPiece(Good::Bridge, int32(E.bridge_kind)))
		{
			const FRvOwnSize Size = RvOwnSize(Own);
			Art.own = {Own, Size.Across, Size.Low, RvPaint(E.owner)};
			Art.apart = SpecOf(E.bridge_kind).span;
		}
		Art.along = [&E](double S) {
			const double T = FMath::Clamp(S, 0.0, E.Length());
			const Vec2 D = E.path.Direction(T);
			const double Climb = E.Slope(T);
			art::Frame F = FrameAt(E.At(T), D);
			F.x = art::Norm({D.x, D.y, Climb});
			F.z = art::Norm({-D.x * Climb, -D.y * Climb, 1});
			return F;
		};
		/* A crossing at an end draws its own part. */
		Art.from = FMath::Max(E.cut_a, (i - 1.0) * E.Spacing());
		Art.to = FMath::Min(E.Length() - E.cut_b, (End + 1.0) * E.Spacing());
		Art.ground = [this](double X, double Y) { return Land.Height(X, Y); };
		Art.free = [this, &E](double S) { return IsFreeBelow(Net, E, S); };
		if (!Art.road) Art.open = [this, &E](double S, bool bLeft) { return SharedSide(Net, E, S, bLeft); }; // A switch or a crossing on the deck. Junctions of roads bring their own walls.
		/* Parts that open for ships: the bridge leaves room, and they bring their piers, house and lamps. */
		for (const Leaf& L : E.leaves)
		{
			if (L.s < Art.from || L.s > Art.to) continue;
			art::LeafArt Part = RvLeafOf(E, L, Now.Lanes && Now.Lanes->net.get() == &Net ? Now.Lanes.get() : nullptr);
			Part.ground = Art.ground;
			const Vec3 Mid = E.At(L.s);
			const double Water = Land.Water(Mid.x, Mid.y);
			if (Water != Terrain::NO_WATER) Part.water = Water;
			Art.half = Part.Side();
			Art.gaps.push_back({L.s, L.half});
			auto Open = art::BuildLeaf(Part);
			InStone(Open.still, Mid.XY());
			AddStill(Open);
		}
		static const bool bHeads = RvHas(TEXT("BridgeHeads"));
		Art.heads = bHeads;
		auto Look = art::BuildBridge(Art);
		InStone(Look.still, E.At(Art.from).XY());
		AddStill(Look);
		i = End;
	}
}

/** A line into the ground, also where it goes on in the next piece. */
struct FRvWay
{
	TArray<Vec3> Points;           ///< One for each metre.
	bool bThrough = false;         ///< It comes out before the end.
	FRvWay(const Network& Net, const Mouth& M, double Long)
	{
		uint32 Id = M.edge;
		double S = M.s;
		bool bUp = Net.GetEdge(Id)->path.Direction(S).Dot(M.in) > 0;
		for (int32 i = 0; i <= Long; i++)
		{
			const Edge* E = Net.GetEdge(Id);
			if (i > 1 && !E->InTunnel(FMath::Clamp(S, 0.0, E->Length()))) { bThrough = true; break; }
			Points.Add(E->At(FMath::Clamp(S, 0.0, E->Length())));
			S += bUp ? 1 : -1;
			if (S >= 0 && S <= E->Length()) continue;
			const uint32 Node = bUp ? E->b : E->a;
			const double Over = bUp ? S - E->Length() : -S;
			uint32 Next = 0;
			for (uint32_t Other : Net.GetNode(Node)->edges) if (Other != Id && !Next) Next = Other;
			if (!Next) break;
			Id = Next;
			E = Net.GetEdge(Id);
			bUp = E->a == Node;
			S = bUp ? Over : E->Length() - Over;
		}
	}
	Vec3 At(double S) const
	{
		const int32 i = FMath::Clamp(FMath::FloorToInt(S), 0, FMath::Max(0, Points.Num() - 2));
		return Points.Num() < 2 ? Points[0] : Mix(Points[i], Points[i + 1], S - i);
	}
};

/** Where a country road becomes a street: a hedge, flowers and two boulders at each side, so that a town has an edge. */
void FBuilder::AddEntrances(const FRvMoment& Now, const FBox2D& Square)
{
	static const bool bOn = RvHas(TEXT("Entrances"));
	if (!bOn || !bRich || !Now.Around) return;
	for (const uint32 Id : Net.Near(Square.Min.X, Square.Min.Y, Square.Max.X, Square.Max.Y))
	{
		const Edge* E = Net.GetEdge(Id);
		if (!E || E->kind != Kind::Road || E->road != RoadKind::Country || E->Length() < 40) continue;
		for (const bool bAtB : {false, true})
		{
			const Node* N = Net.GetNode(bAtB ? E->b : E->a);
			if (!N || !Within(Square, N->p.XY())) continue;
			bool bTown = false;
			for (const uint32 Other : N->edges) if (const Edge* O = Net.GetEdge(Other); O && O->id != E->id && O->kind == Kind::Road && SpecOf(O->road).Paved()) bTown = true;
			if (!bTown) continue;
			const double In = (bAtB ? E->cut_b : E->cut_a) + 8, S = bAtB ? E->Length() - In : In;
			if (In > E->Length() / 2 || !OnGround(*E, FMath::Min(S, bAtB ? E->Length() : 0.0), FMath::Max(S, bAtB ? E->Length() : 0.0))) continue;
			const Vec2 P = E->path.At(S), D = E->path.Direction(S) * (bAtB ? 1.0 : -1.0); // D looks into the town.
			for (const double Side : {-1.0, 1.0})
			{
				art::Random Dice(uint64(N->id) * 4 + (Side > 0 ? 1 : 0) + 77);
				const Vec2 Away = D.Left() * Side;
				auto Place = [&](int32 Piece, double Ahead, double Beside, double Yaw, double Scale) {
					const Vec2 Q = P + D * Ahead + Away * (RulesOf(*E).side + Beside);
					const Vec3 At{Q.x, Q.y, Land.Height(Q.x, Q.y)};
					if (Taken(Q.x, Q.y) || Now.Around->InTheWay(At, 0.8) || (Homes && Homes->At(Q, 1.2)) || FMath::Abs(At.z - E->Z(S)) > 1.3) return;
					art::Frame F = FrameAt(At, D);
					F.o.z -= 0.04;
					Add({Piece, F.Turned(Yaw), Scale, {1, 1, 1}, {1, 1, 1}});
				};
				const bool bDry = Clime == art::Clime::Hot && RvDryAt(Land, P);
				Place(bDry ? art::piece::CLAY_JARS : art::piece::FLOWERS, 0, 1.5, Dice.In(0, 6), 1.25);
				Place(bDry ? art::piece::GORSE : art::piece::FLOWERS, -1.7, 1.7, Dice.In(0, 6), 1.05);
				Place(art::piece::ROCKS, 1.5, 1.6, Dice.In(0, 6), 0.45);
				Place(bDry ? art::piece::GORSE : art::piece::BUSH, -0.6, 3.0, Dice.In(0, 6), 1.1);
				Place(bDry ? art::piece::DUNE_GRASS : art::piece::BUSH, 1.2, 3.1, Dice.In(0, 6), 0.9);
			}
		}
	}
}

void FBuilder::AddPortal(const FRvPortal& P)
{
	/* The bank around a mouth: ferns and boulders beside its walls, and bushes above it. */
	static const bool bBanks = RvHas(TEXT("MouthBanks"));
	if (bBanks && bRich)
	{
		const Vec3 At = P.P;
		const art::Frame F = FrameAt(At, P.In);
		/* Above the mouth only the line below it may be near. */
		auto Other = [&](double X, double Y) {
			for (const Kind K : {Kind::Road, Kind::Track, Kind::Canal}) if (const Hit H = Net.Nearest({X, Y}, 14, K); const Edge* E = Net.GetEdge(H.edge)) if (E->id != P.A.edge && E->id != P.B.edge && H.distance < RulesOf(*E).side + 1) return true;
			return Land.Water(X, Y) != Terrain::NO_WATER;
		};
		const double Half = art::TunnelHalf(P.Kind) + 1;
		const bool bDry = Clime == art::Clime::Hot && RvDryAt(Land, At.XY());
		art::Random Dice(uint64(P.A.edge) * 7 + uint64(P.A.s) + 3);
		for (int32 i = 0; i < 12; i++)
		{
			const bool bAbove = i < 5;
			const double Side = i % 2 ? 1 : -1, X = bAbove ? Dice.In(2.2, 6.5) : Dice.In(-8, -1), Y = bAbove ? Dice.In(-1, 1) * (Half + 2) : Side * (Half + Dice.In(2.2, 5));
			art::Frame Q = F.Moved({X, Y, 0});
			const double Z = Land.Height(Q.o.x, Q.o.y);
			if (Z - At.z < (bAbove ? art::TunnelHigh(P.Kind) - 0.5 : 0.8) || Z - At.z > 16 || (bAbove ? Other(Q.o.x, Q.o.y) : Taken(Q.o.x, Q.o.y)) || (Homes && Homes->At({Q.o.x, Q.o.y}, 1))) continue;
			constexpr int32 GREEN[] = {art::piece::FERN, art::piece::BUSH, art::piece::ROCKS, art::piece::MEADOW, art::piece::FERN}, DRY[] = {art::piece::DUNE_GRASS, art::piece::GORSE, art::piece::ROCKS, art::piece::ROCKS, art::piece::GORSE};
			const int32 Which = (bDry ? DRY : GREEN)[Dice.Below(5)];
			Q.o.z = Z - 0.05;
			Add({Which, Q.Turned(Dice.In(0, 6)), Which == art::piece::ROCKS ? Dice.In(0.35, 0.7) : Dice.In(0.8, 1.2), {1, 1, 1}, {1, 1, 1}});
		}
	}

	const bool bTwo = P.B.edge != 0;
	/* When it comes out before the end, the other side makes the other half. */
	constexpr double LONG = 2400;
	const FRvWay A(Net, P.A, LONG), B(Net, bTwo ? P.B : P.A, LONG);
	const int32 Count = FMath::Min(A.Points.Num(), B.Points.Num());
	if (Count < 4) return;
	art::TunnelArt Art;
	Art.kind = P.Kind;
	Art.between = P.Between;
	Art.last = false;
	Art.along = [&](double S) {
		const Vec3 Here = Mix(A.At(S), B.At(S), 0.5), Back = Mix(A.At(S - 0.5), B.At(S - 0.5), 0.5), Next = Mix(A.At(S + 0.5), B.At(S + 0.5), 0.5);
		return FrameAt(Here, (Next.XY() - Back.XY()).Unit());
	};
	/* The model makes the first 48 m, so ask for one part after the other, or else daylight comes in. */
	const double End = (A.bThrough || B.bThrough) ? (Count - 1) / 2.0 : FMath::Min(Count - 1.0, LONG / 2);
	for (double S = 0; S < End; S += art::TUNNEL_SEEN)
	{
		Art.from = S > 0 ? S - 1.2 : 0;
		Art.to = FMath::Min(S + art::TUNNEL_SEEN, End);
		if (Art.to - Art.from < 1.8) break;
		auto Look = art::BuildTunnel(Art);
		InStone(Look.still, P.P.XY());
		for (const art::Placement& Q : Look.still)
			if (S == 0 || (Q.piece != art::piece::MOUTH_TRACK && Q.piece != art::piece::MOUTH_ROAD && Q.piece != art::piece::MOUTH_DOUBLE)) Add(Q);
	}
}

art::TownLook RvHeadLook(const Terrain& Land, const MapPlan* Map, const FRvHeadView& H)
{
	art::HeadArt Art;
	Art.size = H.Size; Art.seed = H.Company; Art.landing = H.bLanding; Art.year = H.Year;
	if (RvStreetWorlds()) { Art.clime = RvClimeOf(Map); Art.dry = RvDryAt(Land, {H.P.X, H.P.Y}); }
	Art.frame.o = {H.P.X, H.P.Y, H.P.Z};
	Art.frame = Art.frame.Turned(H.Turn);
	Art.colours[0] = RvPaint(H.Company);
	Art.ground = [&Land, F = Art.frame](double X, double Y) { const art::V3 Q = F.At({X, Y, 0}); return Land.Height(Q.x, Q.y) - F.o.z; };
	double Lowest = 0;
	for (double X : {-13.0, 0.0, 13.0}) for (double Y : {-13.0, 0.0, 13.0}) Lowest = FMath::Min(Lowest, Art.ground(X, Y));
	Art.base = 0.5 - Lowest;
	return art::BuildHead(Art);
}

FRvHomes MakeHomes(const Terrain& Land, const FRvHomesWanted& Wanted)
{
	const FRvMoment& Now = *Wanted.Now;
	FBuilder B{Land, *Now.Net, {}};
	const FVector2D Middle = Wanted.Square.GetCenter();
	B.Out.Origin = FVector(Middle.X, Middle.Y, 0) * 100;
	auto Mark = [&B](rvui::Thing Thing) { B.Is = uint8(Thing); };
	Mark(rvui::Thing::Houses);
	for (const House& H : Wanted.Houses) B.AddHouse(H, Wanted.bTrees);
	B.Is = FBuilder::NOTHING_SEEN;
	/* Lighthouses, transmitters and objects of add-ons. Their lamps move, so those come with the vehicles. */
	auto AddMark = [&B, &Now](const Landmark* Mark) {
		const art::LandmarkArt Art = RvLandmarkOf(*Now.Map, *Mark, B.Land);
		if (const int32 Own = RvOwnPiece(Good::Object, int32(Mark->kind))) { B.Add(RvOwnAt(Own, Art.frame, {1, 1, 1})); return; }
		art::WorksLook Look = art::BuildLandmark(Art);
		const art::V3 O = Art.frame.o;
		if (const double Size = RvLandmarkSize(*Mark); Size != 1)
		{
			RvResize(Look.still, O, Size);
			for (art::Mover& M : Look.moving) RvResize(std::span<art::Placement>(&M.part, 1), O, Size);
			for (art::Mark& M : Look.marks) { M.at = {O.x + (M.at.x - O.x) * Size, O.y + (M.at.y - O.y) * Size, O.z + (M.at.z - O.z) * Size}; M.size *= Size; }
			/* A tall one on little ground stands there without its fence and garden, because a road may lie beside it. */
			auto Wide = [&](const art::V3& At) { const double Far = FMath::Sqrt(FMath::Square(At.x - O.x) + FMath::Square(At.y - O.y)); return Far > 4.5 * Size && Far > Mark->Round() + 0.1; };
			std::erase_if(Look.still, [&](const art::Placement& Q) { return Wide(Q.frame.o); });
			std::erase_if(Look.moving, [&](const art::Mover& M) { return Wide(M.part.frame.o); });
			std::erase_if(Look.marks, [&](const art::Mark& M) { return Wide(M.at); });
		}
		B.AddLook(Look);
	};
	const rvui::Ghost* const Ghost = Wanted.Ghost;
	if (Ghost) { B.Owner = Ghost->company; if (Ghost->mark && Now.Map) AddMark(&*Ghost->mark); }
	else if (Now.Map) for (const Landmark* Mark : MarksIn(*Now.Map, Now.Lands.get(), {Wanted.Square.Min.X, Wanted.Square.Min.Y}, {Wanted.Square.Max.X, Wanted.Square.Max.Y})) if (Within(Wanted.Square, Mark->p)) AddMark(Mark);
	static const bool bPlain = FParse::Param(FCommandLine::Get(), TEXT("RvNoYards"));
	B.Homes = Now.Homes.get(); B.Year = Now.Date.year; B.bRich = !bPlain;
	B.Chart = Now.Map.get(); B.When = &Now; B.Clime = RvClimeOf(Now.Map.get());
	Mark(rvui::Thing::Houses);
	std::vector<BuildingPtr> Town;
	if (Ghost) { if (Ghost->house) Town.push_back(Ghost->house); }
	else if (Now.Homes) for (const BuildingPtr& H : Now.Homes->Near({Wanted.Square.Min.X, Wanted.Square.Min.Y}, {Wanted.Square.Max.X - 0.0001, Wanted.Square.Max.Y - 0.0001})) Town.push_back(H);
	for (const BuildingPtr& H : Town)
	{
		B.Wear = B.WearOf(*H); B.Dust = RvDustAt(Now.Towns.get(), H->p.XY()) + (B.Clime == art::Clime::Hot && RvDryAt(Land, H->p.XY()) ? 3 : 0); B.Floor = H->p.z;
		B.AddBuilding(*H, Now.Day);
	}
	B.Wear = 0;
	if (!Ghost)
	{
		B.AddKerbsides(Now, Wanted.Square); B.AddLanes(Now, Wanted.Square);
		B.AddGreens(Now, Wanted.Square); B.AddEntrances(Now, Wanted.Square);
	}
	else if (Ghost->head) { const auto& Is = *Ghost->head; B.AddLook(RvHeadLook(Land, Now.Map.get(), {Ghost->company, uint8(Is.size), 0, false, Now.Date.year, FVector(Is.p.x, Is.p.y, Is.p.z), Is.turn})); }
	FRvMesh Fields, Bodies;
	Mark(rvui::Thing::Industries);
	for (const SitePtr& S : Wanted.Sites)
	{
		const auto Busy = Now.Life ? Now.Life->find(S->id) : std::map<uint32_t, int>::const_iterator();
		const auto Opened = Now.Opened ? Now.Opened->find(S->id) : std::map<uint32_t, int>::const_iterator();
		static const bool bPeriods = RvHas(TEXT("Periods"));
		B.AddWorks(*S, Now.Life && Busy != Now.Life->end() && Busy->second > 0, Now, bPeriods && Now.Opened && Opened != Now.Opened->end() ? Opened->second : 0, Bodies);
		if (Ghost) continue; // Its fields come with it, and the land is not shaped yet.
		B.AddGround(*S, Fields);
		if (SpecOf(S->kind).fields) B.AddFields(*S, Now, Fields);
	}
	Mark(rvui::Thing::Stations);
	if (Now.Layout) for (uint32 Id : Wanted.Slabs) if (const auto S = Now.Layout->slabs.find(Id); S != Now.Layout->slabs.end())
	{
		/* Docks, airports and decks at sea come with water and aircraft. */
		if (S->second.rig) continue;
		B.PaintOf(S->second.station, Now);
		if (S->second.field.size) { B.AddAirport(S->second, Now, Bodies); continue; }
		if (S->second.dock) { B.AddDock(S->second); continue; }
		if (S->second.bays) B.AddBays(S->second, Now, Bodies); else { const FRvStationInfo* Info = Now.Infos ? Now.Infos->Stations.FindByPredicate([&](const FRvStationInfo& T) { return T.Id == S->second.station; }) : nullptr; B.AddPlatform(S->second, Now, Bodies, Ghost ? Ghost->style : Info ? Info->Style : 1); }
	}
	Mark(rvui::Thing::Wires);
	for (uint32 Id : Wanted.Trams) B.AddTram(Id, Now, Bodies);
	for (uint32 Id : Wanted.Ways)
	{
		/* A beam or a guideway is what the train rides on: only wires can be looked through. */
		const Edge* E = B.Net.GetEdge(Id);
		B.Is = E && RvWayOf(*E) == art::Way::Rails ? uint8(rvui::Thing::Wires) : FBuilder::NOTHING_SEEN;
		B.AddWay(Id, Now, Bodies);
	}
	B.Is = FBuilder::NOTHING_SEEN;
	for (uint32 Id : Wanted.Canals) B.AddCanal(Id, Now);
	Mark(rvui::Thing::Stations);
	if (Now.Harbours) for (uint32 Id : Wanted.Shipyards) if (const auto Y = Now.Harbours->yards.find(Id); Y != Now.Harbours->yards.end()) B.AddShipyard(Y->second);
	if (const Streets* Is = Ghost && Ghost->streets ? Ghost->streets.get() : Now.Lanes ? Now.Lanes->streets.get() : nullptr) for (uint32 Id : Wanted.Yards) if (const auto Y = Is->yards.find(Id); Y != Is->yards.end()) B.AddYard(Y->second);
	if (Now.Layout) for (uint32 Id : Wanted.Stops) if (const auto S = Now.Layout->berths.find(Id); S != Now.Layout->berths.end()) B.AddStop(S->second, Now, Bodies);
	if (Now.Rails) for (uint32 Id : Wanted.Depots) if (const auto D = Now.Rails->depots.find(Id); D != Now.Rails->depots.end()) B.AddDepot(D->second, Bodies);
	for (uint32 Id : Wanted.Spans)
	{
		const Edge* E = B.Net.GetEdge(Id);
		if (!E) continue;
		Mark(rvui::Thing::Bridges);
		B.AddBridges(*E, Now);
		B.Is = FBuilder::NOTHING_SEEN;
		if (std::find(E->bridge.begin(), E->bridge.end(), uint8(Bed::Tunnel)) == E->bridge.end()) continue;
		Vec2 Low(1e9, 1e9), High(-1e9, -1e9);
		for (const Vec2& P : E->line) { Low = {FMath::Min(Low.x, P.x), FMath::Min(Low.y, P.y)}; High = {FMath::Max(High.x, P.x), FMath::Max(High.y, P.y)}; }
		for (const FRvPortal& P : PortalsIn(B.Net, Low - Vec2(12, 12), High + Vec2(12, 12))) if (P.A.edge == Id) B.AddPortal(P);
	}
	if (Fields.Indices.Num()) B.Out.Fields = FRvGpuMesh::Make(Fields, nullptr);
	if (Bodies.Indices.Num()) B.Out.Bodies = FRvGpuMesh::Make(Bodies, nullptr);
	/* A few pieces cost less as they are. */
	if (B.Town.size() >= 40)
	{
		art::FarArt Far;
		Far.origin = {B.Out.Origin.X / 100, B.Out.Origin.Y / 100, 0};
		const art::FarTown Joined = art::JoinFar(B.Town, Far);
		FRvMesh Mesh;
		AddShape(Mesh, Joined.shape, FVector::ZeroVector);
		if (Mesh.Indices.Num()) B.Out.Far = FRvGpuMesh::Make(Mesh, nullptr);
	}
	return MoveTemp(B.Out);
}

TSharedPtr<FRvGhost> MakeGhost(const Terrain& Land, const rvui::Ghost& Ghost, const FRvMoment& Moment)
{
	/* The world as it is now, with the new parts in it. Only what the models ask for. */
	const TSharedRef<FRvMoment, ESPMode::ThreadSafe> Now = MakeShared<FRvMoment, ESPMode::ThreadSafe>();
	Now->Net = Ghost.net ? Ghost.net : Moment.Net; Now->Layout = Ghost.layout ? Ghost.layout : Moment.Layout; Now->Rails = Ghost.rails ? Ghost.rails : Moment.Rails; Now->Harbours = Ghost.harbours ? Ghost.harbours : Moment.Harbours;
	Now->Houses = Moment.Houses; Now->Map = Moment.Map; Now->Lands = Moment.Lands; Now->Homes = Moment.Homes; Now->Around = Moment.Around; Now->Towns = Moment.Towns; Now->Trade = Moment.Trade; Now->Lanes = Moment.Lanes; Now->Infos = Moment.Infos;
	Now->Day = Moment.Day; Now->Date = Moment.Date; Now->Tick = Moment.Tick;

	Vec2 Middle;
	if (Ghost.head) Middle = Ghost.head->p.XY(); else if (Ghost.mark) Middle = Ghost.mark->p; else if (Ghost.house) Middle = Ghost.house->p.XY();
	else for (const Vec3& P : Ghost.outline.corners) Middle = Middle + P.XY() * (1.0 / double(Ghost.outline.corners.size()));
	FRvHomesWanted W;
	W.Now = Now; W.Ghost = &Ghost;
	W.Square = FBox2D(FVector2D(Middle.x, Middle.y), FVector2D(Middle.x, Middle.y));
	if (Ghost.site) W.Sites.Add(Ghost.site);
	W.Slabs.Append(Ghost.slabs.data(), Ghost.slabs.size()); W.Stops.Append(Ghost.stops.data(), Ghost.stops.size()); W.Depots.Append(Ghost.depots.data(), Ghost.depots.size());
	W.Yards.Append(Ghost.yards.data(), Ghost.yards.size()); W.Shipyards.Append(Ghost.shipyards.data(), Ghost.shipyards.size());
	FRvHomes Is = MakeHomes(Land, W);

	const TSharedPtr<FRvGhost> Out = MakeShared<FRvGhost>();
	Out->Origin = Is.Origin;
	Out->Bodies = Is.Bodies;
	/* What turns or waits in an industry and on a dock stands still in the picture. */
	for (const FRvMover& M : Is.Movers) { const art::Placement& P = M.Mover.part; Is.Where[P.piece].Add(PlaceOf(P)); Is.Tint[P.piece].Append({float(P.tint.x), float(P.tint.y), float(P.tint.z), 7.f}); }
	for (int32 k = 0; k < RV_PIECES; k++) if (Is.Where[k].Num() && LevelOf(k) < 3) // The small things, which only show from close by, would be most of the work.
	{
		for (FTransform& T : Is.Where[k]) T.SetLocation(T.GetLocation() - Out->Origin);
		Out->Parts.Add({k, MoveTemp(Is.Where[k]), MoveTemp(Is.Tint[k])});
	}
	return Out;
}

/* ---- Signals beside each other hang on one bridge. ---- */

std::vector<art::SignalPlace> RvSignalPlaces(const Network& Net, const Rails& All)
{
	std::vector<art::SignalPlace> Places;
	for (const auto& [Id, S] : All.signals)
	{
		const Edge* E = Net.GetEdge(S.edge);
		if (!E || E->rail != Rail::Plain || S.s < 0 || S.s > E->Length()) continue; // Wires, beams and guideways are in the way.
		const Vec2 P = E->path.At(S.s), Way = E->path.Direction(S.s) * (S.forward ? 1.0 : -1.0);
		Places.push_back({Id, {P.x, P.y, E->Z(S.s)}, {Way.x, Way.y, 0}});
	}
	return Places;
}

bool RvFitBridge(const Terrain& Land, const FRvMoment& Now, art::SignalBridge& Is, std::vector<art::Placement>& Parts)
{
	const Network& Net = *Now.Net;
	const Vec2 A{Is.a.x, Is.a.y}, Z{Is.b.x, Is.b.y}, Way = (Z - A).Unit();
	const double Level = Is.a.z;
	const std::vector<uint32_t> Near = Net.Near(FMath::Min(A.x, Z.x) - 26, FMath::Min(A.y, Z.y) - 26, FMath::Max(A.x, Z.x) + 26, FMath::Max(A.y, Z.y) + 26);
	/* Nothing may cross over the tracks there: another line, a road, a hall. */
	const double Long = (Z - A).Length();
	for (double s = 0; s <= Long; s += 2) for (const uint32 Id : Near) if (const Edge* E = Net.GetEdge(Id))
	{
		const Hit H = NearestOf(*E, A + Way * s);
		if (!H.edge) continue;
		const double High = E->Z(H.s) - Level;
		if ((E->path.At(H.s) - (A + Way * s)).Length() < 8 && High > 1.5 && High < 14) return false;
	}
	auto IsFree = [&](Vec2 P) {
		if (FMath::Abs(Land.Height(P.x, P.y) - Level) > 3) return false;
		for (const uint32 Id : Near) if (const Edge* E = Net.GetEdge(Id))
		{
			const Hit H = NearestOf(*E, P);
			const double Room = E->kind == Kind::Track ? art::BRIDGE_LEG - 0.1 : E->kind == Kind::Canal ? CANAL_HALF + 1 : SpecOf(E->road).half + 1.2;
			if (H.edge && (E->path.At(H.s) - P).Length() < Room) return false;
		}
		if (Now.Layout) for (const auto& [Id, S] : Now.Layout->slabs) if (!S.line.empty() && (S.line[S.line.size() / 2] - P).Length() < S.Length() / 2 + 20)
			for (const Vec2& Q : S.line) if ((Q - P).Length() < S.width / 2 + 1.5) return false;
		const double Water = Land.Water(P.x, P.y);
		return Water == Terrain::NO_WATER || Water < Land.Height(P.x, P.y);
	};
	/* Further out when a track without a signal lies beside the last one. */
	auto Foot = [&](Vec2 From, Vec2 Out, art::V3& To) {
		for (double s = 0; s <= 10; s += 0.8) if (const Vec2 P = From + Out * s; IsFree(P)) { To = {P.x, P.y, Land.Height(P.x, P.y)}; return true; }
		return false;
	};
	if (!Foot(A, Way * -1.0, Is.a) || !Foot(Z, Way, Is.b)) return false;
	const double Deck = Level + art::GANTRY_HIGH;
	Parts = art::BuildGantry(Is.a, Is.b, Deck);
	Is.a.z = Is.b.z = Level; // The signals stand at the height of the tracks and the bridge.
	return true;
}
