#include "RvHomes.h"
#include "RvLines.h"

using namespace rv;

FTransform PlaceOf(const art::Placement& P)
{
	const art::Frame& F = P.frame;
	auto V = [](art::V3 A) { return FVector(A.x, A.y, A.z); };
	return FTransform(FQuat(FMatrix(V(F.x), V(F.y), V(F.z), FVector::ZeroVector)), V(F.o) * 100, V(P.stretch) * P.scale);
}

int32 LevelOf(int32 Piece)
{
	if (Piece >= art::piece::CROP_GREEN && Piece <= art::piece::SCARECROW) return 2;
	return FMath::Clamp(art::DetailOf(Piece), 0, 3);
}

namespace {

/** Collects pieces for one square. */
struct FBuilder
{
	const Terrain& Land;
	const Network& Net;
	FRvHomes Out;

	void Add(const art::Placement& P)
	{
		Out.Where[P.piece].Add(PlaceOf(P));
		Out.Tint[P.piece].Append({float(P.tint.x), float(P.tint.y), float(P.tint.z)});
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
	double Garden(Vec2 P, double Front, double Most = 5) const { return FMath::Clamp(Net.Nearest(P, 45, Kind::Road).distance - ROAD_HALF - PAVEMENT - Front - 0.2, 0.0, Most); }

	void AddHouse(const House& H, bool bTree);
	void AddBuilding(const Building& B, int32 Day);
	void AddHouses(const Building& B, art::Body Body, BuildStep Step);
	void AddHall(const Building& B, art::Style Style, BuildStep Step);
	void AddPark(const Building& B);
	void AddWorks(const WorksSite& Site);
	void AddFields(const WorksSite& Site, const FRvMoment& Now, FRvMesh& Mesh);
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
	const bool bPark = B.kind == BuildingKind::Park;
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

void FBuilder::AddBuilding(const Building& B, int32 Day)
{
	const BuildStep Step = StepOf(B, Day);
	if (Step != BuildStep::Finished)
	{
		int32 Next = Day + 1;
		while (Next < Day + BUILD_DAYS && StepOf(B, Next) == Step) Next++;
		Out.Until = FMath::Min(Out.Until, Next);
	}
	switch (B.kind)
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

art::V3 ColourOf(Cargo Kind)
{
	auto RGB = [](double R, double G, double B) { return art::V3{R, G, B}; };
	switch (Kind)
	{
		case Cargo::IronOre: return RGB(0.24, 0.085, 0.045);
		case Cargo::CopperOre: return RGB(0.16, 0.20, 0.13);
		case Cargo::Stone: return RGB(0.34, 0.32, 0.29);
		case Cargo::Grain: return RGB(0.55, 0.36, 0.10);
		case Cargo::Gold: return RGB(0.42, 0.33, 0.17);
		case Cargo::Wood: case Cargo::Planks: return RGB(0.36, 0.22, 0.11);
		default: return RGB(0.024, 0.025, 0.028);
	}
}

void FBuilder::AddWorks(const WorksSite& Site)
{
	art::WorksArt Works;
	const WorksSpec& Spec = SpecOf(Site.kind);
	Works.seed = Site.seed;
	Works.style = Spec.fields ? art::Style::Farm : Site.kind == rv::Works::PowerStation || Site.kind == rv::Works::Steelworks || Site.kind == rv::Works::Refinery || Site.kind == rv::Works::Smelter ? art::Style::Power
		: Site.kind == rv::Works::Mill || Site.kind == rv::Works::FoodWorks || Spec.type == WorksClass::User ? art::Style::Mill : art::Style::Mine;
	const Slots& Goods = SlotsOf(Site.kind);
	if (!Goods.out.empty()) Works.goods = ColourOf(Goods.out[0]);
	else if (!Goods.in.empty()) Works.goods = ColourOf(Goods.in[0]);
	for (const WorksSite::Part& P : Site.parts)
	{
		/* Tanks and towers have no model yet. */
		const art::Part Kind = P.kind == PartKind::Tank || P.kind == PartKind::Tower ? art::Part::Silo : art::Part(P.kind);
		Works.parts.push_back({Kind, {P.p.x, P.p.y, P.p.z}, P.turn, P.width, P.depth, P.height});
	}
	const art::WorksLook Look = art::BuildWorks(Works);
	for (const art::Placement& P : Look.still) Add(P);
	for (const art::Mover& M : Look.moving) Out.Movers.Add({Site.id, M});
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

FRvHomes MakeHomes(const Terrain& Land, const FRvHomesWanted& Wanted)
{
	const FRvMoment& Now = *Wanted.Now;
	FBuilder B{Land, *Now.Net, {}};
	const FVector2D Middle = Wanted.Square.GetCenter();
	B.Out.Origin = FVector(Middle.X, Middle.Y, 0) * 100;
	for (const House& H : Wanted.Houses) B.AddHouse(H, Wanted.bTrees);
	if (Now.Homes) for (const BuildingPtr& H : Now.Homes->Near({Wanted.Square.Min.X, Wanted.Square.Min.Y}, {Wanted.Square.Max.X - 0.0001, Wanted.Square.Max.Y - 0.0001})) B.AddBuilding(*H, Now.Day);
	FRvMesh Fields;
	for (const SitePtr& S : Wanted.Sites)
	{
		B.AddWorks(*S);
		if (SpecOf(S->kind).fields) B.AddFields(*S, Now, Fields);
	}
	if (Fields.Indices.Num()) B.Out.Fields = FRvGpuMesh::Make(Fields, nullptr);
	return MoveTemp(B.Out);
}
