// Runs the code of the game that puts things together, without Unreal, in a saved game. run SAVE steps [x y z file radius]
#include "RvNear.h"
#include "RvLines.h"
#include "RvOwn.h"
#include "rvui/measure.h"
#pragma push_macro("PI")
#undef PI
#include "rv/save.h"
#pragma pop_macro("PI")
#include <fstream>
#include <thread>
using namespace rv;
std::atomic<uint8> GRvCompany{0}, GRvSeat{0}; // Without a player.
/* RvLines asks these of Ui for the preview of a road, which is not looked at here. */
void rvui::AddView(Preview&, const std::vector<const rv::Plan*>&, const rv::Terrain&, const rv::Woods*) {}
std::vector<std::pair<size_t, size_t>> rvui::BeyondMoney(const std::vector<rv::Plan>&, int64_t) { return {}; }
/* Without add-ons. With OWN=1 pieces of the game stand in for theirs: planks as sleepers, a railing as the side of a bridge, and a silo as station. */
FRvRichness RvRich();
int32 RvOwnPiece(rv::Good What, int32) { static const bool bOwn = std::getenv("OWN"); return !bOwn ? 0 : What == Good::Track ? art::piece::CROSS_PLANKS : What == Good::Bridge ? art::piece::RAIL_TIMBER : What == Good::Station ? art::piece::SILO : 0; }
FRvOwnSize RvOwnSize(int32 Piece) { return Piece == art::piece::RAIL_TIMBER ? FRvOwnSize{0.2, 2, -0.5, 1.2} : FRvOwnSize{2, 2, -0.2, 0}; }
rv::art::Placement RvOwnAt(int32 Piece, const rv::art::Frame& Frame, const rv::art::V3& Company) { rv::art::Placement P; P.piece = Piece; P.frame = Frame; P.tint = Company; return P; }
static void Threads(int count, const std::function<void(int)>& work) { std::atomic<int> next{0}; std::vector<std::thread> all; for (int t = 0; t < 8; t++) all.emplace_back([&] { for (int i; (i = next++) < count;) work(i); }); for (auto& t : all) t.join(); }
static std::map<const FRvGpuMesh*, FRvMesh> Meshes; static std::mutex KeptLock;
TSharedPtr<FRvGpuMesh> FRvGpuMesh::Make(const FRvMesh& M, TSharedPtr<FRvTriangles>) { TSharedPtr<FRvGpuMesh> G(new FRvGpuMesh); std::lock_guard L(KeptLock); Meshes[G.Get()] = M; return G; }
void FRvGpuMesh::Upload() {}
TSharedPtr<FRvMoment> Moment(World& W, const FRvMoment* Before)
{
	auto M = MakeShared<FRvMoment>(); const Economy* E = W.Money();
	M->Net = W.Net(); M->Houses = W.Houses(); M->Tick = W.tick; M->Map = W.Map(); M->Homes = W.Homes(); M->Trees = W.Trees(); M->Around = W.Around(); M->Layout = M->Around->layout; M->Sites = E->Sites(); M->Rails = W.Rail()->Plan();
	M->Lanes = W.Roads()->Map(); M->Harbours = W.Fleet()->Harbour(); M->Towns = std::make_shared<const std::vector<TownSpot>>(W.Here().towns); M->Day = E->clock.day; M->BookShift = RvBookShift(*E); M->Date = E->Today();
	for (const auto& [Id, S] : W.Fleet()->ships) { FRvShipView& V = M->Ships.AddDefaulted_GetRef(); V.Id = Id; V.P = FVector2D(S.p.x, S.p.y); }
	auto Infos = MakeShared<FRvInfos>(); for (const auto& [Id, S] : W.Stops()->all) { FRvStationInfo I; I.Id = Id; I.Company = S.company; I.Style = uint8(S.style); Infos->Stations.Add(I); } M->Infos = Infos;
	auto Life = std::make_shared<std::map<uint32_t, int>>(); for (const auto& [Id, I] : E->industries) (*Life)[Id] = std::getenv("AWAKE") ? atoi(std::getenv("AWAKE")) : E->LifeOf(I); M->Life = Life; M->Opened = RvOpened(*E);
	{ auto Arms = MakeShared<TArray<FRvLampArm>, ESPMode::ThreadSafe>(); for (uint32 i = 1; i < M->Net->edges.size(); i++) { const Edge* E2 = M->Net->GetEdge(i); const Street* S = M->Lanes->Of(i); if (!E2 || !S || E2->kind != Kind::Road) continue; for (bool f : {false, true}) if (S->lanes[f]) if (int l = int(W.Roads()->LampOf(M->Lanes->EndOf(Way{i, f}), Way{i, f}))) { FRvLampArm A; A.Edge = i; A.bForward = f; const Vec3 q = E2->At(M->Lanes->OnEdge(Way{i, f}, M->Lanes->End(Way{i, f}))); A.Place = FVector(q.x, q.y, q.z); Arms->Add(A); M->Lamps.Add(uint8(l)); if (!Before && Arms->Num() < 4) printf("lights at %.0f %.0f\n", q.x, q.y); } } M->Arms = Arms; }
	/* TRADE=80: the shops of all towns are full for 80 per cent. GROW=60: every industry got three more buildings, the last one 60 days ago. */
	auto Trade = std::make_shared<std::map<uint32_t, double>>(); for (const auto& [Id, T] : W.Cities()->list) (*Trade)[Id] = art::TradeOf(std::getenv("TRADE") ? atof(std::getenv("TRADE")) / 100 : W.Cities()->Trade(T) / 1000.0); M->Trade = Trade;
	if (const char* Days = std::getenv("GROW")) { auto All = *M->Sites; int n = 0; for (SitePtr& S : All) if (const PartSpec* Next = GrowthOf(S->kind)) { auto Site = std::make_shared<WorksSite>(*S); for (int i = 0; i < GROWTHS; i++) n += GrowSite(W.Here(), *Site, Next[i], M->Day - atoi(Days) - (GROWTHS - 1 - i) * 800); S = Site; } M->Sites = std::make_shared<const std::vector<SitePtr>>(std::move(All)); printf("%d new parts\n", n); }
	M->More = TakeMore(W, Before ? Before->More.Get() : nullptr);
	return M;
}
static void Put(FILE* f, std::initializer_list<double> all) { for (double v : all) { const float x = float(v); fwrite(&x, 4, 1, f); } }
static void Number(FILE* f, int v) { fwrite(&v, 4, 1, f); }
int main(int argc, char** argv)
{
	if (const char* L = std::getenv("LINE")) FCommandLine::line = L;
	std::ifstream in(argv[1], std::ios::binary); std::string why;
	auto W = Unpack(std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), {}), Threads, why);
	if (!W) { printf("%s\n", why.c_str()); return 1; }
	if (const char* World = std::getenv("WORLD")) const_cast<MapChoices&>(W->Map()->Choices()).climate = Climate(atoi(World)); // The same towns in the cold (1) or in the south (2), to compare.
	const Parallel par = Threads;
	if (std::getenv("STORM")) { extern void Extra(World&, const Parallel&); Extra(*W, par); }
	if (std::getenv("SIGNALS")) { extern void SignalRow(World&, const Parallel&); SignalRow(*W, par); }
	if (const char* File = std::getenv("LARGE")) { extern void LargeStation(World&, const Parallel&, const char*); LargeStation(*W, par, File); return 0; }
	TSharedPtr<FRvMoment> Last = Moment(*W, nullptr); extern void Feast(World&); Feast(*W); extern void Stations_(World&, const Parallel&); Stations_(*W, par);
	for (int i = 0; i < atoi(argv[2]); i++) { W->Step(&par); if (i % 10 == 0) Last = Moment(*W, Last.Get()); }
	const TSharedPtr<FRvMoment> M = Moment(*W, Last.Get());
	/* FLY=1: a flight low over the map, with a look every 0.3 s as in the game. What does each look cost, and how late do things come? */
	if (std::getenv("FLY"))
	{
		const double Fast = atof(std::getenv("FLY")) > 1 ? atof(std::getenv("FLY")) : 150;
		std::vector<double> Costs; double Worst = 0, Closest = 1e9; int Late = 0; FVector At;
		const double Most = std::getenv("MOST") ? atof(std::getenv("MOST")) / 1000 : 0.008;
		for (const auto& [From, To] : std::vector<std::pair<Vec2, Vec2>>{{{-3300, -3400}, {3000, -3300}}, {{-3300, 1500}, {-1500, 1300}}, {{1500, -1700}, {3200, 1200}}, {{-2800, 3500}, {-2700, -3500}}}) {
			FRvNearAsk A; A.Now = M; A.Most = Most; A.Memory = MakeShared<FRvNearMemory, ESPMode::ThreadSafe>(); const Vec2 Way = (To - From).Unit(); const double Long = (To - From).Length();
			for (double d = 0, Step = 0; d < Long; d += Step) {
				const Vec2 P = From + Way * d; A.Eye = FVector(P.x, P.y, W->land.Height(P.x, P.y) + 60);
				const double t = FPlatformTime::Seconds(); const auto F = FindNear(W->land, A); const double c = FPlatformTime::Seconds() - t;
				Step = Fast * (F->bMore ? c + 0.02 : 0.3); Late += F->bMore;
				if (d > Fast) for (auto& T : F->Fresh) if (T->What == ERvNear::Bank && !A.Have.Contains(T->Key)) Closest = std::min(Closest, FVector::Dist2D(T->Middle, A.Eye) - 90);
				if (d > 0) { Costs.push_back(c); if (c > Worst) { Worst = c; At = A.Eye; } } else printf("the first look %.1f ms\n", c * 1000);
				for (const uint64 K : F->Gone) A.Have.Remove(K); for (auto& T : F->Fresh) A.Have.Add(T->Key, {T->State, T->Level});
			}
		}
		std::sort(Costs.begin(), Costs.end()); double Sum = 0; for (double c : Costs) Sum += c;
		printf("%zu looks: middle %.1f ms, mean %.1f, 1 in 20 above %.1f, worst %.1f at %.0f %.0f; %d were not ready, the nearest bank came at %.0f m\n", Costs.size(), Costs[Costs.size() / 2] * 1000, Sum / Costs.size() * 1000, Costs[Costs.size() * 19 / 20] * 1000, Worst * 1000, At.X, At.Y, Late, Closest);
		return 0;
	}
	/* BRIDGES=1: where signals hang on one bridge, and where there is no room for one. */
	std::vector<art::SignalBridge> Over = art::BridgesOver(RvSignalPlaces(*M->Net, *M->Rails)); std::vector<std::vector<art::Placement>> OverParts; std::vector<bool> Fits; for (auto& B : Over) { OverParts.emplace_back(); Fits.push_back(RvFitBridge(W->land, *M, B, OverParts.back())); if (std::getenv("BRIDGES")) printf("signal bridge at %.0f %.0f, %.0f m, %d signals%s\n", B.a.x, B.a.y, art::Len(B.b - B.a), int(B.ids.size()), Fits.back() ? "" : ": no room"); }
	if (std::getenv("DOCKS")) { for (auto& [Id, S2] : M->Layout->slabs) if (S2.dock) { const Vec3 P2 = S2.At(S2.Length() / 2); const FRvDock D2 = RvDockOf(S2, art::V3{1, 1, 1}); const auto Wet = [&](double u) { const art::V3 q = D2.Frame.At({u, 0, 0}); const double w = W->land.Water(q.x, q.y); return w == Terrain::NO_WATER ? -99.0 : w - W->land.Height(q.x, q.y); }; printf("dock at %.0f %.0f, size %d, %.0f by %.0f m, %.0f on land, x to %.2f %.2f; water before it %.1f m deep, behind it %.1f\n", P2.x, P2.y, int(S2.dock), D2.Art.length, D2.Art.deep, D2.Art.shore, D2.Frame.x.x, D2.Frame.x.y, Wet(12), Wet(-D2.Art.deep - 12)); } return 0; }
	/* MEETS=1: where bridges and tunnels begin, shipyards, and buildings on the steepest ground. */
	if (std::getenv("MEETS")) {
		for (uint32 i = 1; i < M->Net->edges.size(); i++) if (const Edge* E2 = M->Net->GetEdge(i)) for (size_t k = 1; k < E2->bridge.size(); k++) if ((E2->bridge[k] == 0) != (E2->bridge[k - 1] == 0)) { const Vec3 p = E2->At(double(k) * E2->Spacing()); printf("%s of a %s at %.0f %.0f\n", E2->bridge[k] + E2->bridge[k - 1] == int(Bed::Bridge) ? "bridge" : "tunnel", E2->kind == Kind::Road ? SpecOf(E2->road).name : E2->kind == Kind::Track ? "track" : "canal", p.x, p.y); }
		for (uint32 i = 1; i < M->Net->nodes.size(); i++) if (const Node* N2 = M->Net->GetNode(i)) { bool a = false, b = false; for (uint32 e : N2->edges) if (const Edge* E2 = M->Net->GetEdge(e); E2 && E2->kind == Kind::Road) { a |= E2->road == RoadKind::Country; b |= SpecOf(E2->road).Paved(); } if (a && b) printf("entrance %.0f %.0f, %d arms\n", N2->p.x, N2->p.y, int(N2->edges.size())); }
		for (auto& [Id, S2] : M->Layout->slabs) if (S2.dock) printf("dock %.0f %.0f\n", S2.At(0).x, S2.At(0).y);
		std::vector<std::pair<double, BuildingPtr>> Steep; for (const BuildingPtr& H : M->Homes->Near({-8000, -8000}, {8000, 8000})) { double lo = 1e9, hi = -1e9; for (int k = 0; k < 9; k++) { const Vec2 q = H->p.XY() + H->Front() * ((k % 3 - 1) * H->depth / 2) + H->Front().Left() * ((k / 3 - 1) * H->width / 2); const double z = W->land.Height(q.x, q.y); lo = std::min(lo, z); hi = std::max(hi, z); } Steep.push_back({hi - lo, H}); }
		std::sort(Steep.begin(), Steep.end(), [](auto& a, auto& b) { return a.first > b.first; }); for (size_t k = 0; k < std::min<size_t>(12, Steep.size()); k++) printf("building kind %d, %.1f m of slope, at %.0f %.0f, looks to %.1f %.1f\n", int(Steep[k].second->kind), Steep[k].first, Steep[k].second->p.x, Steep[k].second->p.y, Steep[k].second->Front().x, Steep[k].second->Front().y);
		return 0; }
	/* ENDS=1: where roads end, and airfields. */
	if (std::getenv("ENDS")) { for (uint32 i = 1; i < M->Net->nodes.size(); i++) if (const Node* N2 = M->Net->GetNode(i); N2 && N2->edges.size() == 1) if (const Edge* E2 = M->Net->GetEdge(N2->edges[0]); E2 && E2->kind == Kind::Road) printf("end at %.0f %.0f, %s, width %.1f and %.1f m, houses near %d\n", N2->p.x, N2->p.y, SpecOf(E2->road).name, SpecOf(E2->road).half * 2, SpecOf(E2->road).side, int(M->Homes->Near({N2->p.x - 40, N2->p.y - 40}, {N2->p.x + 40, N2->p.y + 40}).size())); for (auto& [Id, S2] : M->Layout->slabs) if (S2.field.size) printf("field size %d at %.0f %.0f\n", int(S2.field.size), S2.At(0).x, S2.At(0).y); return 0; }
	/* LONE=1: trees that stand alone. */
	if (std::getenv("LONE")) { int Many = 0; for (const Tree& T2 : M->Trees->In({-6000, -6000}, {6000, 6000})) { if (T2.size < .8f) continue; const int n = int(M->Trees->In(T2.p - Vec2(14, 14), T2.p + Vec2(14, 14)).size()); if (n <= 3 && W->land.CoverAt(T2.p.x, T2.p.y, W->land.Height(T2.p.x, T2.p.y)).town < .1 && Many++ % 1500 == 0) printf("tree %.0f %.0f kind %d\n", T2.p.x, T2.p.y, int(T2.kind)); } printf("%d alone\n", Many); return 0; }
	/* PLATFORMS=1: every platform, how far the land lies below its ends, and the road beside its building. */
	if (std::getenv("PLATFORMS")) { for (auto& [Id, S2] : M->Layout->slabs) if (!S2.bays && !S2.dock && !S2.rig && !S2.field.size) { const double L = S2.Length(); auto Drop = [&](double at) { const Vec3 p = S2.At(at); const Vec2 d = S2.Direction(at) * (at < L / 2 ? -3.0 : 3.0); return p.z - W->land.Height(p.x + d.x, p.y + d.y); }; const Vec3 P2 = S2.At(L / 2); const bool h = S2.hall >= 0; const Vec3 H2 = h ? S2.HallAt() : P2; const Hit Rd = M->Net->Nearest(H2.XY(), 400, Kind::Road); printf("platform at %.0f %.0f, %.0f by %.1f m, below its ends %.1f and %.1f m, left %d right %d%s, road %.0f m\n", P2.x, P2.y, L, S2.width, Drop(0), Drop(L), int(S2.left != 0), int(S2.right != 0), h ? ", building" : "", M->Net->GetEdge(Rd.edge) ? Rd.distance : -1.0); if (h) printf("  building at %.0f %.0f, looks to %.2f %.2f\n", H2.x, H2.y, S2.HallFront().x, S2.HallFront().y); } return 0; }
	if (std::getenv("BRIDGES")) { printf("%d signals\n", int(M->Rails->signals.size())); return 0; }
	/* CHANGE=1200: so many steps later, or after a road through the woods, how many things are sent again when a whole kind of a square goes and comes, and when only what differs does? */
	if (const char* Steps = std::getenv("CHANGE"))
	{
		auto Trees = [&](double X, double Y) { std::map<int, TArray<FTransform>> All; for (const GrownPlant& Q : PlantsIn(W->land, *W->Trees(), X, Y, 512)) All[int(Q.kind)].Add(FTransform(FRotator(0, Q.turn * 57.29578, 0), FVector(Q.p.x, Q.p.y, Q.p.z) * 100, FVector(Q.size))); return All; };
		auto Homes = [&](const TSharedPtr<FRvMoment>& Now, double X, double Y) { FRvHomesWanted Q; Q.Now = Now; Q.Square = FBox2D(FVector2D(X, Y), FVector2D(X + 256, Y + 256)); return MakeHomes(W->land, Q); };
		double Whole[2] = {}, Part[2] = {}, Took = 0; int Kinds[2] = {}, Squares[2] = {}, Wrong = 0;
		auto Compare = [&](int Which, const TArray<FTransform>& A, const float* Ta, const TArray<FTransform>& B, const float* Tb) {
			TArray<int32> Gone, Came; const double t = FPlatformTime::Seconds(); RvDiffer(A, Ta, B, Tb, Gone, Came); Took += FPlatformTime::Seconds() - t;
			if (A.Num() - Gone.Num() + Came.Num() != B.Num()) Wrong++;
			TArray<FTransform> Is; TArray<float> It; for (int32 i = 0, g = Gone.Num() - 1; i < A.Num(); i++) if (g >= 0 && Gone[g] == i) g--; else { Is.Add(A[i]); if (Ta) for (int k = 0; k < 4; k++) It.Add(Ta[i * 4 + k]); }
			for (int32 i : Came) { Is.Add(B[i]); if (Tb) for (int k = 0; k < 4; k++) It.Add(Tb[i * 4 + k]); }
			TArray<int32> G, C; RvDiffer(Is, It.GetData(), B, Tb, G, C); Wrong += G.Num() + C.Num() != 0;
			if (Gone.Num() + Came.Num() == 0) return false;
			Kinds[Which]++; Whole[Which] += B.Num(); Part[Which] += Gone.Num() + Came.Num(); return true;
		};
		std::vector<Vec2> Around; for (const TownSpot& T : *M->Towns) for (double y = -768; y <= 512; y += 256) for (double x = -768; x <= 512; x += 256) Around.push_back({std::floor(T.centre.x / 256) * 256 + x, std::floor(T.centre.y / 256) * 256 + y});
		std::vector<FRvHomes> Old; for (const Vec2& P : Around) Old.push_back(Homes(M, P.x, P.y));
		for (int i = 0; i < atoi(Steps); i++) W->Step(&par);
		const TSharedPtr<FRvMoment> Then = Moment(*W, M.Get());
		for (size_t i = 0; i < Around.size(); i++) { const FRvHomes N = Homes(Then, Around[i].x, Around[i].y); bool bAny = false; for (int32 k = 0; k < RV_PIECES; k++) bAny |= Compare(0, Old[i].Where[k], Old[i].Tint[k].GetData(), N.Where[k], N.Tint[k].GetData()); Squares[0] += bAny; }
		int Roads = 0; for (int i = 0; i < 4000 && Roads < 10; i++) {
			const double X = std::sin(i * 1.7) * 6000, Y = std::sin(i * 2.9) * 6000; if (W->land.CoverAt(X, Y, W->land.Height(X, Y)).forest < .5) continue;
			std::vector<std::map<int, TArray<FTransform>>> Was; const double X0 = std::floor(X / 512) * 512, Y0 = std::floor(Y / 512) * 512; for (int k = 0; k < 9; k++) Was.push_back(Trees(X0 + (k % 3 - 1) * 512, Y0 + (k / 3 - 1) * 512));
			Build Road; Road.draft.ax = int(X * 1000); Road.draft.ay = int(Y * 1000); Road.draft.bx = int((X + 200) * 1000); Road.draft.by = int((Y + 60) * 1000); if (!W->Do({1, Road, 1}, par).ok) continue;
			Roads++; for (int k = 0; k < 9; k++) { auto Is = Trees(X0 + (k % 3 - 1) * 512, Y0 + (k / 3 - 1) * 512); for (auto& [Kind, List] : Was[k]) Is[Kind]; bool bAny = false; for (auto& [Kind, List] : Is) bAny |= Compare(1, Was[k][Kind], nullptr, List, nullptr); Squares[1] += bAny; }
		}
		for (int k = 0; k < 2; k++) printf("%s: %d squares and %d kinds changed; sent again %.0f things as whole kinds, %.0f as differences\n", k ? "trees at 10 roads" : "towns", Squares[k], Kinds[k], Whole[k], Part[k]);
		printf("%d roads, %.1f ms for all comparisons, %d wrong\n", Roads, Took * 1000, Wrong); return 0;
	}
	/* COUNT="name x y;name x y": what a camera sees there from four distances. */
	if (const char* Places = std::getenv("COUNT")) { extern void CountScene(const World&, const TSharedPtr<FRvMoment>&, const char*); CountScene(*W, M, Places); return 0; }
	/* WORKS=1: every industry with what moves and smokes there, asleep and awake. */
	if (std::getenv("WORKS"))
	{
		for (const SitePtr& S : *M->Sites) {
			const Vec2 P = S->Middle(); FRvHomesWanted Q; Q.Now = M; Q.Square = FBox2D(FVector2D(P.x - 1, P.y - 1), FVector2D(P.x + 1, P.y + 1)); Q.Sites.Add(S);
			const FRvHomes H = MakeHomes(W->land, Q); int Pieces = 0, Asleep = 0, Awake = 0, Smoke = 0, Crops = 0; for (auto& w : H.Where) Pieces += w.Num();
			for (auto& V : H.Movers) if (V.Site) (V.Mover.least ? Awake : Asleep)++; for (auto& K : H.Smoke) Smoke += K.Site != 0; Crops = H.Fields ? Meshes[H.Fields.Get()].Indices.Num() / 3 : 0;
			printf("%-18s %6.0f %6.0f life %3d: %5d pieces, %3d move, %3d more when awake, %2d smoke, fields %d, lamps %d\n", SpecOf(S->kind).name, P.x, P.y, M->Life->count(S->id) ? M->Life->at(S->id) : -1, Pieces, Asleep, Awake, Smoke, Crops, int(H.Lights.size()));
		}
		return 0;
	}
	if (argc < 6)
	{
		/* Everything on the map, a square of 1.5 km each time. */
		std::map<int, std::array<double, 4>> All; double Slowest = 0; const Vec2 Half = W->land.Reach();
		std::vector<FVector> Eyes; for (double y = -Half.y + 700; y < Half.y; y += 1500) for (double x = -Half.x + 700; x < Half.x; x += 1500) Eyes.push_back(FVector(x, y, W->land.Height(x, y) + 60));
		std::map<uint64, FVector> Where;
		for (const FVector& E : Eyes) {
			FRvNearAsk A; A.Now = M; A.Eye = E; const double t = FPlatformTime::Seconds(); auto F = FindNear(W->land, A); Slowest = std::max(Slowest, FPlatformTime::Seconds() - t);
			for (auto& T : F->Fresh) { auto& a = All[int(T->What)]; a[0]++; for (auto& [k, w] : T->Where) a[1] += w.Num(); if (T->Ditch && std::getenv("DITCHES")) { int Wet = 0; for (const FColor& c : Meshes[T->Ditch.Get()].Colours) Wet += c.R > 140; if (Wet > 200) printf("%s with a wet ditch at %.0f %.0f, %d\n", RvNearName(T->What), T->Middle.X, T->Middle.Y, Wet); } if (T->Body) a[2] += Meshes[T->Body.Get()].Indices.Num() / 3; a[3] += double(T->Crew.size() + T->Boats.size() + T->Moving.Num()); static const int Has = std::getenv("PIECE") ? atoi(std::getenv("PIECE")) : -1; if (Has < 0 || T->Where.Find(Has)) Where[T->Key] = T->Middle; }
			/* A second look must find nothing new. */
			for (auto& T : F->Fresh) A.Have.Add(T->Key, {T->State, T->Level}); auto G = FindNear(W->land, A); if (G->Fresh.Num() || G->Gone.Num()) printf("NOT STILL: %d fresh %d gone, first kind %d\n", G->Fresh.Num(), G->Gone.Num(), G->Fresh.Num() ? int(G->Fresh[0]->What) : -1);
			FRvNearPose P; P.View.eye = {E.X, E.Y, E.Z}; P.View.far = 1e9; P.Tick = M->Tick; std::vector<art::Placement> Out; for (auto& T : F->Fresh) PoseNear(*T, *M, P, Out);
			for (auto& p : Out) if (p.piece >= art::piece::COUNT || !std::isfinite(p.frame.o.x + p.frame.x.x)) printf("BAD PIECE\n");
		}
		for (auto& [k, a] : All) printf("%-10s %6.0f things %8.0f pieces %8.0f triangles %6.0f moving\n", RvNearName(ERvNear(k)), a[0], a[1], a[2], a[3]);
		if (std::getenv("TOWNS")) { for (const TownSpot& t : *M->Towns) printf("town %u at %.0f %.0f, %.0f m, %d buildings\n", t.id, t.centre.x, t.centre.y, t.radius, int(M->Homes->Near(t.centre - Vec2{t.radius, t.radius}, t.centre + Vec2{t.radius, t.radius}).size())); for (const SitePtr& t : *M->Sites) if (SpecOf(t->kind).fields) printf("%s at %.0f %.0f\n", SpecOf(t->kind).name, t->Middle().x, t->Middle().y); }
		printf("slowest look %.1f ms, year %d, tick %llu\n", Slowest * 1000, M->Date.year, (unsigned long long)M->Tick);
		const int want = std::getenv("KIND") ? atoi(std::getenv("KIND")) : -1; int n = 0; for (auto& [k, p] : Where) if (int(k >> 56) == want && n++ < (std::getenv("ALL") ? 1 << 30 : 12)) printf("%llx at %.0f %.0f %.1f\n", (unsigned long long)k, p.X, p.Y, p.Z);
		return 0;
	}
	const double X = atof(argv[3]), Y = atof(argv[4]), High = atof(argv[5]), R = atof(argv[7]);
	const double Z0 = W->land.Height(X, Y);
	std::vector<art::Placement> Out; art::Shape Body;
	auto Back = [&](int32 k, const FTransform& T, const float* t) { art::Placement P; P.piece = k; const FVector o = T.T / 100; P.frame.o = {o.X - X, o.Y - Y, o.Z - Z0}; P.frame.x = {T.Q.X.X, T.Q.X.Y, T.Q.X.Z}; P.frame.y = {T.Q.Y.X, T.Q.Y.Y, T.Q.Y.Z}; P.frame.z = {T.Q.Z.X, T.Q.Z.Y, T.Q.Z.Z}; P.stretch = {T.S.X, T.S.Y, T.S.Z}; P.tint = {t[0], t[1], t[2]}; Out.push_back(P); };
	auto Mesh = [&](const TSharedPtr<FRvGpuMesh>& G, const FVector& At, int Colour) { if (!G) return; const FRvMesh& M2 = Meshes[G.Get()]; const auto& I = M2.Indices; for (int32 i = 0; i + 2 < I.Num(); i += 3) { art::Triangle T; for (int k = 0; k < 3; k++) { const uint32 q = I[i + (k == 0 ? 0 : k == 1 ? 2 : 1)]; const FVector3f p = M2.Positions[q], n = M2.Normals[q]; T.p[k] = {(p.X + At.X) / 100 - X, (p.Y + At.Y) / 100 - Y, (p.Z + At.Z) / 100 - Z0}; T.n[k] = {n.X, n.Y, n.Z}; } if (Colour < 0) { const FColor c = M2.Colours[I[i]]; T.paint.rgb = {pow(c.R / 255., 2.2), pow(c.G / 255., 2.2), pow(c.B / 255., 2.2)}; T.paint.rough = c.A / 255.; } else { static const uint32_t C[] = {0x57565C, 0xCFC4AE, 0xA09A90, 0x9A8F80, 0x9AA0A4, 0x9BBE62, 0xB5A888, 0xC89A50}; T.paint.rgb = art::Rgb(C[Colour]); } Body.triangles.push_back(T); } };
	/* The strip along the water, with the sum of its material laid over the ground. */
	auto Shore = [&](const FRvThing& T) {
		const FRvMesh& M2 = Meshes[T.Shore.Get()]; const double Time = std::getenv("TIME") ? atof(std::getenv("TIME")) : 2;
		for (int32 i = 0; i + 2 < M2.Indices.Num(); i += 3) {
			const uint32 q[3] = {M2.Indices[i], M2.Indices[i + 2], M2.Indices[i + 1]};
			auto At = [&](double u, double v) { art::ShorePoint P; const double w[3] = {1 - u - v, u, v}; double a = 0, h = 0, s2 = 0, wa = 0, th = 0; for (int k = 0; k < 3; k++) { const FVector3f p = M2.Positions[q[k]]; P.at = P.at + art::V3{p.X / 100. + T.Middle.X, p.Y / 100. + T.Middle.Y, p.Z / 100. + T.Middle.Z} * w[k]; a += M2.UVs[q[k]].X * w[k]; h += M2.UVs[q[k]].Y * w[k]; const FColor c = M2.Colours[q[k]]; s2 += c.R / 255. * w[k]; wa += c.G / 255. * w[k]; th += c.A / 255. * w[k]; } P.across = float(a); P.high = float(h); P.sand = float(s2); P.waves = float(wa); P.there = float(th); return P; };
			const art::ShorePoint A = At(0, 0), B = At(1, 0), C = At(0, 1); if (std::max(std::abs(A.at.x - X), std::abs(A.at.y - Y)) > R) continue;
			const double Long = std::max({art::Len(B.at - A.at), art::Len(C.at - A.at), art::Len(C.at - B.at)}); const int N2 = std::clamp(int(Long / (std::hypot(A.at.x - X, A.at.y - Y) > 24 ? .2 : .06)), 1, 48);
			for (int a = 0; a < N2; a++) for (int b = 0; a + b < N2; b++) for (int up = 0; up < (a + b + 1 < N2 ? 2 : 1); up++) {
				const art::ShorePoint p[3] = {up ? At((a + 1.) / N2, double(b) / N2) : At(double(a) / N2, double(b) / N2), up ? At((a + 1.) / N2, (b + 1.) / N2) : At((a + 1.) / N2, double(b) / N2), At(double(a) / N2, (b + 1.) / N2)};
				art::ShorePoint m = p[0]; m.at = (p[0].at + p[1].at + p[2].at) * (1. / 3); m.across = (p[0].across + p[1].across + p[2].across) / 3; m.high = (p[0].high + p[1].high + p[2].high) / 3;
				const art::ShoreLook L = art::ShoreAt(m, Time, std::getenv("SNOW") ? 1 : 0); if (L.opacity < (std::getenv("SNOW") ? .06 : .02)) continue; /* Two strips can meet in the middle of a river, and they are not see-through here. */
				const Cover c = W->land.CoverAt(m.at.x, m.at.y, m.at.z); const bool bWater = m.across >= 0; const art::V3 Under = bWater ? art::Rgb(0x3F7F8C) : std::getenv("SNOW") ? art::V3{.68, .73, .80} : art::Mix(art::Rgb(0x86AE55), art::Rgb(0xDCC79A), c.sand);
				art::Triangle t; for (int k = 0; k < 3; k++) { t.p[k] = p[k].at - art::V3{X, Y, Z0 + (std::getenv("SNOW") ? -.05 : .024) * std::clamp(p[k].across > 0 ? double(p[k].across) : -p[k].across - 3., 0., 1.)}; t.n[k] = {0, 0, 1}; } t.paint.rgb = art::Mix(Under, L.colour, L.opacity); if (std::getenv("SNOW")) t.paint.surface = art::Surface::Glass; t.paint.rough = std::lerp(bWater ? .15 : .95, L.rough, L.opacity); Body.triangles.push_back(t);
			}
		}
	};
	/* Ditches beside tracks and roads. */
	auto Ditch = [&](const FRvThing& T) {
		const FRvMesh& M2 = Meshes[T.Ditch.Get()];
		for (int32 i = 0; i + 2 < M2.Indices.Num(); i += 3) {
			const uint32 q[3] = {M2.Indices[i], M2.Indices[i + 2], M2.Indices[i + 1]};
			auto At = [&](double u, double v) { art::DitchPoint P; const double w[3] = {1 - u - v, u, v}; double a = 0, wet = 0, th = 0; for (int k = 0; k < 3; k++) { const FVector3f p = M2.Positions[q[k]], n = M2.Normals[q[k]]; P.at = P.at + art::V3{(p.X + T.Middle.X * 100) / 100 - X, (p.Y + T.Middle.Y * 100) / 100 - Y, (p.Z + T.Middle.Z * 100) / 100 - Z0} * w[k]; P.up = P.up + art::V3{n.X, n.Y, n.Z} * w[k]; a += M2.UVs[q[k]].X * w[k]; wet += M2.Colours[q[k]].R / 255. * w[k]; th += M2.Colours[q[k]].A / 255. * w[k]; } P.across = float(a); P.wet = float(wet); P.there = float(th); return P; };
			const art::DitchPoint A = At(0, 0); if (std::max(std::abs(A.at.x), std::abs(A.at.y)) > R) continue;
			const int N2 = std::hypot(A.at.x, A.at.y) > 40 ? 6 : 20;
			for (int a = 0; a < N2; a++) for (int b = 0; a + b < N2; b++) for (int up = 0; up < (a + b + 1 < N2 ? 2 : 1); up++) {
				const art::DitchPoint p[3] = {up ? At((a + 1.) / N2, double(b) / N2) : At(double(a) / N2, double(b) / N2), up ? At((a + 1.) / N2, (b + 1.) / N2) : At((a + 1.) / N2, double(b) / N2), At(double(a) / N2, (b + 1.) / N2)};
				art::DitchPoint m = p[0]; m.across = (p[0].across + p[1].across + p[2].across) / 3; m.wet = (p[0].wet + p[1].wet + p[2].wet) / 3;
				art::Triangle t; for (int k = 0; k < 3; k++) { t.p[k] = p[k].at; t.n[k] = art::Norm(p[k].up); } t.paint.rgb = art::DitchAt(m, std::getenv("SNOW") ? 1 : 0); if (!std::getenv("SNOW") && std::abs(m.across) > .12 + .24 * m.wet) t.paint.rgb = t.paint.rgb * 2.6; if (std::abs(m.across) > .8 && !std::getenv("SNOW")) t.paint.rgb = art::Rgb(0x86AE55); t.paint.rough = m.wet > .4 && std::abs(m.across) < .2 ? .12 : .95; Body.triangles.push_back(t);
			}
		}
	};
	/* The land and the water. */
	const double S = R > 200 ? 4 : R > 60 ? 2 : 1; const int N = int(R / S);
	for (int j = -N; j < N; j++) for (int i = -N; i < N; i++) { auto at = [&](int a, int b) { const double x = X + a * S, y = Y + b * S; return art::V3{a * S, b * S, W->land.Height(x, y) - Z0}; }; art::Paint p; { const double x = X + (i + .5) * S, y = Y + (j + .5) * S; const Cover c = W->land.CoverAt(x, y, W->land.Height(x, y)); p.rgb = art::Mix(art::Rgb(0x86AE55), art::Rgb(0xDCC79A), c.sand); } p.rough = .95; Body.Quad(at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1), p);
		double w = Terrain::NO_WATER; for (int a = -1; a <= 1; a++) for (int b = -1; b <= 1; b++) w = std::max(w, W->land.Water(X + (i + .5 + a) * S, Y + (j + .5 + b) * S)); if (w != Terrain::NO_WATER) { art::Paint q; q.rgb = art::Rgb(0x3F7F8C); q.rough = .15; if (std::getenv("SNOW")) q.surface = art::Surface::Glass; auto c = [&](int a, int b) { double sum = 0, n = 0; for (int k = -2; k <= 2; k++) for (int l = -2; l <= 2; l++) if (const double h = W->land.Water(X + (a + k) * S, Y + (b + l) * S); h != Terrain::NO_WATER) sum += h, n++; return art::V3{a * S, b * S, (n ? sum / n : w) - Z0}; }; Body.Quad(c(i, j), c(i + 1, j), c(i + 1, j + 1), c(i, j + 1), q); } }
	const FVector Zero(X * 100, Y * 100, 0); TArray<uint32> Edges, Nodes;
	FRvHomesWanted Q; Q.Now = M; Q.Square = FBox2D(FVector2D(X - R, Y - R), FVector2D(X + R, Y + R)); auto Inside = [&](Vec2 p) { return std::abs(p.x - X) < R && std::abs(p.y - Y) < R; };
	for (uint32 Id : M->Net->Near(X - R, Y - R, X + R, Y + R)) { const Edge* E = M->Net->GetEdge(Id); Edges.Add(Id); Nodes.AddUnique(E->a); Nodes.AddUnique(E->b); if (std::any_of(E->bridge.begin(), E->bridge.end(), [](uint8 b) { return b != 0; })) Q.Spans.Add(Id); if (E->kind == Kind::Road && (E->tram || !SpecOf(E->road).cars)) Q.Trams.Add(Id); if (E->kind == Kind::Track && (E->rail != Rail::Plain || std::getenv("OWN"))) Q.Ways.Add(Id); if (E->kind == Kind::Canal) Q.Canals.Add(Id); }
	for (auto& [Id, S2] : M->Layout->slabs) if (Inside(S2.At(S2.Length() / 2).XY())) Q.Slabs.Add(Id); for (auto& [Id, D] : M->Rails->depots) if (Inside(D.p.XY())) Q.Depots.Add(Id); for (auto& [Id, D] : M->Lanes->streets->yards) if (Inside(D.p.XY())) Q.Yards.Add(Id); for (auto& [Id, D] : M->Harbours->yards) if (Inside(D.p)) Q.Shipyards.Add(Id);
	for (auto& [Id, B] : M->Layout->berths) if (!B.yard && !B.line.empty() && (B.kind == StopKind::Bus || B.kind == StopKind::Truck) && Inside(B.line[B.line.size() / 2])) Q.Stops.Add(Id); for (auto& S2 : *M->Sites) if (Inside(S2->Middle())) Q.Sites.Add(S2);
	const FRvLines L = MakeLines(W->land, *M->Net, Edges, Nodes, Zero, {}, M->Towns.get()); for (int i = 0; i < RvParts; i++) if (i != RvVerge && i != RvShoulder) Mesh(L.Parts[i], Zero, i);
	const FRvHomes H = MakeHomes(W->land, Q); for (int32 k = 0; k < art::piece::COUNT; k++) for (int32 i = 0; i < H.Where[k].Num(); i++) Back(k, H.Where[k][i], &H.Tint[k][i * 4]);
	if (std::getenv("FAR")) { Out.clear(); Mesh(H.Far, H.Origin, -1); } Mesh(H.Bodies, H.Origin, -1); Mesh(H.Fields, H.Origin, -1);
	/* RICH=0 Low, 1 Medium. WOODS=1: with the trees of the land. */
	const float White[3] = {1, 1, 1};
	if (std::getenv("WOODS")) for (const GrownPlant& Q2 : PlantsIn(W->land, *W->Trees(), int(X - R), int(Y - R), int(2 * R))) Back(art::TreePiece(art::Wild(Q2.kind), false, Q2.dying, uint32(int(Q2.p.x * 7) * 31 + int(Q2.p.y * 7)) % 8), FTransform(FRotator(0, Q2.turn * 57.29578, 0), FVector(Q2.p.x, Q2.p.y, Q2.p.z) * 100, FVector(Q2.size)), White);
	/* Wheels, cows and flags, as UpdateMovers shows them. */
	for (const FRvMover& V : H.Movers) { const auto L2 = M->Life->find(V.Site); const int Busy = !V.Site ? 100 : L2 == M->Life->end() ? 0 : L2->second; if (Busy < V.Mover.least) continue; art::Placement P = V.Mover.part; P.frame = art::MovedAt(V.Mover, Busy ? 7.3 : 0); P.frame.o = P.frame.o - art::V3{X, Y, Z0}; if (P.piece >= 0) Out.push_back(P); }
	FRvNearAsk A; A.Now = M; A.Eye = FVector(X, Y, Z0 + High); const FRvRichness Rich = RvRich(); A.Reach = Rich.Detail; const auto F = FindNear(W->land, A); FRvNearPose P; P.View.eye = {X, Y, Z0 + High}; P.View.far = 1e9; P.View.seconds = M->Tick * World::STEP; P.View.year = M->Date.year; P.Tick = M->Tick; P.Wind = 1; std::vector<art::Placement> Moving;
	/* WHERE=1250: where that piece of the near things stands, to point the camera at it. */
	if (const char* Which = std::getenv("WHERE")) for (auto& T : F->Fresh) for (auto& [k, w] : T->Where) if (k == atoi(Which)) for (int32 i = 0; i < w.Num(); i++) { const FVector P = w[i].GetLocation() / 100; printf("  %s at %.0f %.0f\n", art::PieceAt(k).name.c_str(), P.X, P.Y); }
	for (auto& T : F->Fresh) { if (std::abs(T->Middle.X - X) > R + 60 || std::abs(T->Middle.Y - Y) > R + 60) continue; for (auto& [k, w] : T->Where) for (int32 i = 0; i < w.Num(); i++) Back(k, w[i], &T->Tint[k][i * 3]); Mesh(T->Body, T->Middle * 100, -1); if (T->Shore) Shore(*T); if (T->Ditch) Ditch(*T); PoseNear(*T, *M, P, Moving); }
	for (const FRvHands& V : H.Hands) if (const auto L2 = M->Life->find(V.Site); !V.Site || (L2 != M->Life->end() && L2->second > 0)) { art::PoseCrew(V.Crew, true, V.Site + V.Station, P.View, Moving); for (const art::Pavement& Q2 : V.Walks) art::PoseWalkers(Q2, P.View, Moving); }
	/* Signals, some on bridges. */
	for (const auto& [Id, S2] : M->Rails->signals) if (const Edge* E = M->Net->GetEdge(S2.edge)) {
		const Vec2 P2 = E->path.At(S2.s), Way = E->path.Direction(S2.s) * (S2.forward ? 1.0 : -1.0); const double Z = E->Z(S2.s); if (!Inside(P2)) continue; art::SignalArt Sig; Sig.look = M->Date.year >= 1965 ? art::SignalArt::Look::Lights : art::SignalArt::Look::Arms;
		const Vec2 Post = P2 + Way.Left() * -art::SIGNAL_BESIDE; art::Frame Fr = FrameAt({Post.x, Post.y, Z}, Way * -1.0);
		for (size_t i = 0; i < Over.size(); i++) if (Fits[i] && std::count(Over[i].ids.begin(), Over[i].ids.end(), Id)) { Sig.hanging = true; Fr = art::OnBridge(Over[i], {Id, {P2.x, P2.y, Z}, {Way.x, Way.y, 0}}, .55); }
		art::PoseSignal(Sig, Fr, Moving);
	}
	for (size_t i = 0; i < Over.size(); i++) if (Fits[i]) Moving.insert(Moving.end(), OverParts[i].begin(), OverParts[i].end());
	std::vector<art::Mark> Marks; double Shake = 0; PoseTroubles(*M, W->land, A.Eye, 0, Moving, Marks, Shake);
	for (art::Placement p : Moving) if (p.piece >= 0) { p.frame.o = p.frame.o - art::V3{X, Y, Z0}; Out.push_back(p); }
	/* Buses and cars with their headlights. */
	art::NightPose Night; std::vector<art::Placement> Wheels; const Traffic* Road = W->Roads();
	auto Drive = [&](const Mover& Mv, std::span<const double> Behind, auto&& Pose) { std::vector<art::V3> Holds; for (double b : Behind) { Vec3 p; if (!Road->Point(Mv, b, p) || std::abs(p.x - X) > R || std::abs(p.y - Y) > R) return; Holds.push_back({p.x, p.y, p.z}); } Pose(std::span<const art::V3>(Holds)); };
	for (const auto& [Id, C] : Road->cars) Drive(C, art::CAR_HOLDS, [&](auto Holds) { art::PoseCar(C.look, M->Date.year, Holds, C.travelled, Wheels); art::LightCar(Holds, Night); });
	for (const auto& [Id, C] : Road->vehicles) if (C.state != TrainState::InDepot) Drive(C, art::HoldsOf(art::Road(C.model)), [&](auto Holds) { art::RoadArt Art; Art.road = art::Road(C.model); Art.company = CompanyColour; Art.turned = C.flips & 1; art::PoseRoad(Art, Holds, C.travelled, Wheels); art::LightRoad(Art, Holds, Art.turned, Night); });
	for (const auto& [Id, T] : W->Rail()->trains) for (int c = 0; c < int(T.cars.size()); c++) { Vec3 p, q; if (!W->Rail()->Pose(T, c, 0, p, q) || !Inside(p.XY())) continue; art::CarArt Car; Car.car = art::Car(T.cars[c].model); Car.company = CompanyColour; Car.turned = W->Rail()->Turned(T, c); const Vec2 Way = (p.XY() - q.XY()).Unit(); art::PoseCar(Car, FrameAt(p, Way), FrameAt(q, Way), 0, Wheels); }
	if (std::getenv("NIGHT")) Wheels.insert(Wheels.end(), Night.parts.begin(), Night.parts.end());
	for (art::Placement p : Wheels) if (p.piece >= 0) { p.frame.o = p.frame.o - art::V3{X, Y, Z0}; Out.push_back(p); }
	/* WHERE=name: where a piece stands, and which way its front looks. */
	if (const char* Name = std::getenv("WHERE")) for (auto& p : Out) if (p.piece >= 0 && art::PieceAt(p.piece).name.rfind(Name, 0) == 0) printf("%s at %.0f %.0f, %.1f up, towards %.2f %.2f, size %.2f\n", art::PieceAt(p.piece).name.c_str(), p.frame.o.x + X, p.frame.o.y + Y, p.frame.o.z, p.frame.x.x, p.frame.x.y, p.stretch.z * p.scale);
	std::erase_if(Out, [&](const art::Placement& p) { return std::abs(p.frame.o.x) > R || std::abs(p.frame.o.y) > R; });
	std::erase_if(Out, [&](const art::Placement& p) { return p.piece >= 0 && std::max(1, LevelOf(p.piece)) == 3 && std::hypot(p.frame.o.x, p.frame.o.y) > 330 * Rich.Detail; });
	/* A simpler tree gets a number of its own. */
	for (art::Placement& p : Out) if (p.piece >= 0 && Rich.bCalm && art::PieceAt(p.piece).leaves) p.piece += 2 * art::piece::COUNT;
	Out.push_back({art::piece::COUNT, {}, 1, {1, 1, 1}, {1, 1, 1}});
	std::set<int> used; for (auto& p : Out) used.insert(p.piece);
	FILE* f = fopen(argv[6], "wb"); Number(f, int(used.size()));
	for (int i : used) { const art::Shape s = i == art::piece::COUNT ? Body : i > art::piece::COUNT ? art::CalmTree(i - 2 * art::piece::COUNT) : art::MakePiece(i); Number(f, i); Number(f, int(s.triangles.size())); for (auto& t : s.triangles) { for (int k = 0; k < 3; k++) Put(f, {t.p[k].x, t.p[k].y, t.p[k].z, t.n[k].x, t.n[k].y, t.n[k].z}); Put(f, {t.paint.rgb.x, t.paint.rgb.y, t.paint.rgb.z, t.paint.rough, i == art::piece::HEAD_BEAM || i == art::piece::LIGHT_BEAM ? double(art::Surface::End) : double(t.paint.surface), t.paint.tinted ? 1. : 0.}); } }
	Number(f, int(Out.size())); for (auto& p : Out) { Number(f, p.piece); for (art::V3 v : {p.frame.o, p.frame.x * (p.scale * p.stretch.x), p.frame.y * (p.scale * p.stretch.y), p.frame.z * (p.scale * p.stretch.z), p.tint}) Put(f, {v.x, v.y, v.z}); }
	/* The light of all lamps that are on, as preview.py wants it with NIGHT=1. */
	std::vector<art::NightLight> Lights = H.Lights; for (auto& T : F->Fresh) Lights.insert(Lights.end(), T->Lights.begin(), T->Lights.end()); Lights.insert(Lights.end(), Night.lights.begin(), Night.lights.end());
	const double t0 = FPlatformTime::Seconds(); const art::NightPlan Plan = art::PlanNight(Lights, {X, Y, Z0 + High}, {1, .5}, {.real = 0}); printf("%d lights, %d pools, %.2f ms\n", int(Lights.size()), int(Plan.pools.size()), (FPlatformTime::Seconds() - t0) * 1000);
	std::vector<art::Placement> Pools = Plan.pools; std::erase_if(Pools, [&](const art::Placement& p) { return std::abs(p.frame.o.x - X) > R || std::abs(p.frame.o.y - Y) > R; });
	for (int i = 0; i < 161 * 161; i++) Put(f, {-1000}); Number(f, 0); Number(f, int(Pools.size()));
	for (auto& p : Pools) { Number(f, p.piece == art::piece::LIGHT_AHEAD); for (art::V3 v : {p.frame.o - art::V3{X, Y, Z0}, p.frame.x, p.frame.y, p.frame.z, p.tint}) Put(f, {v.x, v.y, v.z}); Put(f, {p.scale}); }
	fclose(f); printf("%d placed, %d triangles\n", int(Out.size()), int(Body.triangles.size()));
}
