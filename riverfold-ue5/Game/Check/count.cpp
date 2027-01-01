// What a camera sees at a place, from 30 m to 3 km away: components, pieces, triangles, materials and shadows. For comparing two versions, without Unreal.
// COUNT="name x y;name x y" scene SAVE steps. RICH=0 counts Low, RICH=1 Medium. WHO=6 also lists the 6 pieces with most triangles on the screen, AROUND=1 how many of each piece there are around the camera, in how many components. The same levels and squares as ARvWorld::UpdateHomes and UpdateNear.
#include "RvNear.h"
#pragma push_macro("PI")
#undef PI
#include "rv/world.h"
#pragma pop_macro("PI")
#include <cstdio>
#include <sstream>
using namespace rv;
#ifdef RV_OLD /* Versions before 35 don't have these. */
#define SMALL(k) false
#define FLAT(k) false
#else
#define SMALL(k) art::SmallFromAfar(k)
#define FLAT(k) art::LiesFlat(k)
#endif
struct FPieceFacts { double Radius = 0, Middle[3] = {}, Area = 0, Faces[3] = {}; /* The share of its surface that looks along each axis. */ int Triangles = 0; bool bLeaf = false; };
static const FPieceFacts& PieceFacts(int32 k, int Simple = 0)
{
	static std::vector<std::unique_ptr<FPieceFacts>> All(art::piece::COUNT * 3);
	auto& F = All[k + Simple * art::piece::COUNT]; if (F) return *F;
	F = std::make_unique<FPieceFacts>(); const art::Shape S = Simple && art::PieceAt(k).leaves ? Simple == 2 ? art::CalmTree(k) : art::LightTree(k) : art::MakePiece(k); art::V3 Lo{1e9, 1e9, 1e9}, Hi{-1e9, -1e9, -1e9};
	for (auto& t : S.triangles) { for (auto& p : t.p) { Lo = {std::min(Lo.x, p.x), std::min(Lo.y, p.y), std::min(Lo.z, p.z)}; Hi = {std::max(Hi.x, p.x), std::max(Hi.y, p.y), std::max(Hi.z, p.z)}; } const art::V3 N = art::Cross(t.p[1] - t.p[0], t.p[2] - t.p[0]); F->Area += art::Len(N) / 2; F->Faces[0] += std::abs(N.x); F->Faces[1] += std::abs(N.y); F->Faces[2] += std::abs(N.z); F->bLeaf |= t.paint.surface == art::Surface::Leaf; }
	F->Triangles = int(S.triangles.size()); if (const double All = F->Faces[0] + F->Faces[1] + F->Faces[2]; All > 0) for (double& Face : F->Faces) Face /= All; if (!S.triangles.empty()) { const art::V3 m = (Lo + Hi) * .5; F->Middle[0] = m.x; F->Middle[1] = m.y; F->Middle[2] = m.z; F->Radius = art::Len(Hi - Lo) / 2; }
	return *F;
}
struct FSum { double Parts = 0, Pieces = 0, Tiny = 0, Triangles = 0, Drawn = 0, Shadows = 0, All = 0, AllParts = 0; };
/* A camera of 60 degrees on 3440 x 1440, looking down at 35 degrees. */
struct FLook { FVector Eye, X, Y, Z; static constexpr double Wide = .57735, High = .57735 * 1440 / 3440, Dots = 3440 / 2 / .57735; };
static bool Inside(const FLook& L, const FVector& P, double R) { const FVector D = P - L.Eye; const double z = FVector::DotProduct(D, L.X), x = std::abs(FVector::DotProduct(D, L.Y)), y = std::abs(FVector::DotProduct(D, L.Z)); return z > -R && x < z * L.Wide + R * std::hypot(1, L.Wide) && y < z * L.High + R * std::hypot(1, L.High); }

/** RICH=0 to 3, from Low to Ultra. */
FRvRichness RvRich() { const int Q = std::getenv("RICH") ? atoi(std::getenv("RICH")) : 3; const FRvRichness R = FRvRichness::Of(Q, Q); RvSetFar(R.bFar); return R; }

void CountScene(const World& W, const TSharedPtr<FRvMoment>& M, const char* Places)
{
	static const bool bAllFar = FParse::Param(FCommandLine::Get(), TEXT("RvFarSmall")), bFlat = FParse::Param(FCommandLine::Get(), TEXT("RvFlatShades")); static float ShadowFrom = 0; FParse::Value(FCommandLine::Get(), TEXT("RvShadowFrom="), ShadowFrom);
	const FRvRichness Rich = RvRich();
	const auto Net = W.Net(); const Vec2 Half = W.land.Reach(); std::map<std::pair<int, int>, FRvHomes> Cells;
	auto Cell = [&](int x, int y) -> FRvHomes& {
		const auto [It, bNew] = Cells.try_emplace({x, y}); if (!bNew) return It->second;
		const double X0 = x * 256., Y0 = y * 256.; auto In = [&](Vec2 p) { return p.x >= X0 && p.x < X0 + 256 && p.y >= Y0 && p.y < Y0 + 256; };
		FRvHomesWanted Q; Q.Now = M; Q.Square = FBox2D(FVector2D(X0, Y0), FVector2D(X0 + 256, Y0 + 256));
		for (uint32 Id : Net->Near(X0, Y0, X0 + 256, Y0 + 256)) { const Edge* E = Net->GetEdge(Id); if (!E || !In(E->At(E->Length() / 2).XY())) continue; if (std::any_of(E->bridge.begin(), E->bridge.end(), [](uint8 b) { return b != 0; })) Q.Spans.Add(Id); if (E->kind == Kind::Road && (E->tram || !SpecOf(E->road).cars)) Q.Trams.Add(Id); if (E->kind == Kind::Track && E->rail != Rail::Plain) Q.Ways.Add(Id); if (E->kind == Kind::Canal) Q.Canals.Add(Id); }
		for (auto& [Id, S] : M->Layout->slabs) if (In(S.At(S.Length() / 2).XY())) Q.Slabs.Add(Id); for (auto& [Id, D] : M->Rails->depots) if (In(D.p.XY())) Q.Depots.Add(Id); for (auto& [Id, D] : M->Lanes->streets->yards) if (In(D.p.XY())) Q.Yards.Add(Id); for (auto& [Id, D] : M->Harbours->yards) if (In(D.p)) Q.Shipyards.Add(Id);
		for (auto& [Id, B] : M->Layout->berths) if (!B.yard && !B.line.empty() && (B.kind == StopKind::Bus || B.kind == StopKind::Truck) && In(B.line[B.line.size() / 2])) Q.Stops.Add(Id); for (auto& S : *M->Sites) if (In(S->Middle())) Q.Sites.Add(S);
		It->second = MakeHomes(W.land, Q); return It->second;
	};
	std::stringstream All(Places); std::string One;
	while (std::getline(All, One, ';'))
	{
		std::stringstream In(One); std::string Name; double X = 0, Y = 0; In >> Name >> X >> Y;
		for (const double Away : {30., 100., 500., 3000.})
		{
			FLook L; const double Down = 35 * 3.14159265 / 180, Turn = .6; L.X = FVector(std::cos(Down) * std::cos(Turn), std::cos(Down) * std::sin(Turn), -std::sin(Down)); L.Y = FVector(-std::sin(Turn), std::cos(Turn), 0); L.Z = FVector(std::sin(Down) * std::cos(Turn), std::sin(Down) * std::sin(Turn), std::cos(Down));
			L.Eye = FVector(X, Y, W.land.Height(X, Y) + 3) - L.X * Away; const double High = std::max(0., L.Eye.Z - W.land.Height(L.Eye.X, L.Eye.Y));
			FSum Home, Near, Woods; std::map<int32, std::array<double, 3>> Who; std::map<int32, std::array<double, 2>> Around; std::set<int> Leaves;
			auto Part = [&](FSum& S, int32 k, const TArray<FTransform>& Where, int Simple = 0, bool bShade = true) {
				if (k >= art::piece::COUNT || Where.IsEmpty()) return; const FPieceFacts& F = PieceFacts(k, Simple); int Seen = 0; S.All += Where.Num(); S.AllParts++; auto& g = Around[k]; g[0] += Where.Num(); g[1]++;
				for (int32 i = 0; i < Where.Num(); i++) {
					const FTransform& T = Where[i]; const double Big = std::max({std::abs(T.S.X), std::abs(T.S.Y), std::abs(T.S.Z)}), R = F.Radius * Big; const FVector P = T.T / 100 + FVector(T.Q.X) * (F.Middle[0] * T.S.X) + FVector(T.Q.Y) * (F.Middle[1] * T.S.Y) + FVector(T.Q.Z) * (F.Middle[2] * T.S.Z);
					if (!Inside(L, P, R)) continue; Seen++; const double Wide = std::abs(F.Faces[0] * T.S.Y * T.S.Z) + std::abs(F.Faces[1] * T.S.X * T.S.Z) + std::abs(F.Faces[2] * T.S.X * T.S.Y); const double Dot = L.Dots / std::max(1., FVector::Dist(P, L.Eye)); S.Triangles += F.Triangles; const double Drawn = std::min(double(F.Triangles), 4 + F.Area * Wide * Dot * Dot / 4); S.Drawn += Drawn; if (R * Dot < 4) S.Tiny++;
					if (bShade && F.Radius >= ShadowFrom && (bFlat || !FLAT(k))) S.Shadows++; auto& w = Who[k]; w[0]++; w[1] += F.Triangles; w[2] += Drawn;
				}
				S.Pieces += Seen; S.Parts += Seen > 0; if (Seen && F.bLeaf) Leaves.insert(k);
			};
			for (int y = int(std::floor(std::max(-Half.y, L.Eye.Y - 9000) / 256)); y * 256. < std::min(Half.y, L.Eye.Y + 9000); y++) for (int x = int(std::floor(std::max(-Half.x, L.Eye.X - 9000) / 256)); x * 256. < std::min(Half.x, L.Eye.X + 9000); x++) {
				const double dx = std::max({x * 256. - L.Eye.X, L.Eye.X - x * 256. - 256, 0.}), dy = std::max({y * 256. - L.Eye.Y, L.Eye.Y - y * 256. - 256, 0.}), D = std::sqrt(dx * dx + dy * dy + High * High);
				const int Level = D < 330 * Rich.Detail ? 3 : D < 1300 * Rich.Detail ? 2 : D < 9000 ? 1 : 0; if (!Level) continue; const FRvHomes& H = Cell(x, y);
				for (int32 k = 0; k < art::piece::COUNT; k++) if (std::max(1, LevelOf(k)) <= Level && !(Level == 1 && D > 3500 * Rich.Detail && !bAllFar && SMALL(k)) && !(Level == 1 && H.Far && RvFar(k))) Part(Home, k, H.Where[k], Rich.bCalm ? 2 : 0);
				if (Level == 1 && H.Far) Home.AllParts++; // The simple shape: -RvFarTowns, -RvFarWorks.
			}
			FRvNearAsk A; A.Now = M; A.Eye = L.Eye; A.Reach = Rich.Detail; const auto F = FindNear(W.land, A); std::map<int32, TArray<FTransform>> Loose; int Strips = 0; for (auto& T : F->Fresh) { for (auto& [k, w] : T->Where) Loose[k].Append(w); Strips += T->Shore != nullptr; }
			for (auto& [k, w] : Loose) Part(Near, k, w, Rich.bCalm ? 2 : 0);
			/* The trees of the land, as UpdatePlants and ShadeTrees show them, in summer and without snow. */
			const double Plants = std::min(3600., Rich.Plants);
			for (int y = int(std::floor((L.Eye.Y - Plants) / 512)); y * 512. < L.Eye.Y + Plants; y++) for (int x = int(std::floor((L.Eye.X - Plants) / 512)); x * 512. < L.Eye.X + Plants; x++) {
				const double D = std::hypot(x * 512. + 256 - L.Eye.X, y * 512. + 256 - L.Eye.Y, High); std::map<int32, TArray<FTransform>> Kinds; auto Beyond = [D](double From) { return From < 0 || (From > 0 && D > From); };
				for (const GrownPlant& Q : PlantsIn(W.land, *W.Trees(), x * 512, y * 512, 512)) { const int32 k = art::TreePiece(art::Wild(Q.kind), false, Q.dying, uint32(int(Q.p.x * 7) * 31 + int(Q.p.y * 7)) % 8); if (std::hypot(Q.p.x - L.Eye.X, Q.p.y - L.Eye.Y) < Plants * .89) Kinds[k].Add(FTransform(FRotator(0, Q.turn * 57.29578, 0), FVector(Q.p.x, Q.p.y, Q.p.z) * 100, FVector(Q.size))); }
				for (auto& [k, w] : Kinds) Part(Woods, k, w, Rich.bCalm ? 2 : 0, !Beyond(Rich.TreeShade) && !((k == art::piece::HAZEL || k == art::piece::GORSE) && Beyond(Rich.BushShade)));
			}
			auto Say = [&](const char* What, const FSum& S) { printf("%-9s %4.0f m %-5s | %6.0f parts %7.0f pieces %6.0f tiny | %6.2f M triangles, about %5.2f M drawn | %7.0f with shadow | all around: %6.0f parts %7.0f pieces\n", Name.c_str(), Away, What, S.Parts, S.Pieces, S.Tiny, S.Triangles / 1e6, S.Drawn / 1e6, S.Shadows, S.AllParts, S.All); };
			Say("homes", Home); Say("near", Near); Say("woods", Woods); printf("%-9s %4.0f m strips of water %d, kinds with leaves %d\n", Name.c_str(), Away, Strips, int(Leaves.size()));
			if (std::getenv("AROUND")) for (auto& [k, g] : Around) printf("  around %s %.0f %.0f %.0f %.2f %d\n", art::PieceAt(k).name.c_str(), Away, g[0], g[1], PieceFacts(k).Radius, LevelOf(k));
			if (std::getenv("WHO")) { std::vector<std::pair<double, int32>> V; for (auto& [k, w] : Who) V.push_back({w[2], k}); std::sort(V.rbegin(), V.rend()); for (int i = 0; i < std::min<int>(atoi(std::getenv("WHO")), int(V.size())); i++) { auto& w = Who[V[i].second]; printf("    %-24s %7.0f pieces %8.3f M %8.3f M drawn, radius %.2f\n", art::PieceAt(V[i].second).name.c_str(), w[0], w[1] / 1e6, w[2] / 1e6, PieceFacts(V[i].second).Radius); } }
		}
	}
}
