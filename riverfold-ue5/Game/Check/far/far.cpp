// Draws the game from high up without Unreal: the same pieces of land, water, roads and trees, with the same materials. See README.md.
// far CLIMATE KM SEED YEARDAY < lines "OUT.ppm eyeX eyeY high turn tilt width height"; high above the ground, tilt degrees down.
#include "RvNear.h"
#include "RvLines.h"
#include "RvHomes.h"
#include "RvOwn.h"
#include "rvart/far.h"
#pragma push_macro("PI")
#undef PI
#include "rv/save.h"
#include "rv/weather.h"
#pragma pop_macro("PI")
#include "shade.h"
#include <chrono>
#include <cstring>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <thread>
using namespace rv;
/* Without a player and without add-ons. */
std::atomic<uint8> GRvCompany{0}, GRvSeat{0};
int32 RvOwnPiece(rv::Good, int32) { return 0; }
FRvOwnSize RvOwnSize(int32) { return {}; }
rv::art::Placement RvOwnAt(int32, const rv::art::Frame&, const rv::art::V3&) { return {}; }
static void Threads(int count, const std::function<void(int)>& work) { std::atomic<int> next{0}; std::vector<std::thread> all; for (int t = 0; t < 4; t++) all.emplace_back([&] { for (int i; (i = next++) < count;) work(i); }); for (auto& t : all) t.join(); }
static std::map<const FRvGpuMesh*, FRvMesh> Meshes; static std::mutex KeptLock;
TSharedPtr<FRvGpuMesh> FRvGpuMesh::Make(const FRvMesh& M, TSharedPtr<FRvTriangles>) { TSharedPtr<FRvGpuMesh> G(new FRvGpuMesh); std::lock_guard L(KeptLock); Meshes[G.Get()] = M; return G; }
void FRvGpuMesh::Upload() {}
static double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static double Env(const char* Name, double Or) { const char* V = std::getenv(Name); return V ? atof(V) : Or; }

struct Vert { double p[3]; float n[3], c[4], uv0[2], uv1[2], uv2[2]; };
struct Mesh { Look look; std::vector<Vert> v; std::vector<uint32_t> i; };
static double Eye[3], Right[3], Up[3], Front[3], Lens; static int W, H;
static double Dt(const double* a, const double* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

/** Puts triangles into rows of nearest depth and of numbers: mesh and triangle. */
struct Screen {
	int w, h; std::vector<std::atomic<uint64_t>> at; ///< Upper half: 1/depth as a float. Lower: the triangle.
	Screen(int w, int h) : w(w), h(h), at(size_t(w) * h) {}
	void Clear() { for (auto& a : at) a.store(0, std::memory_order_relaxed); }
	void Put(const double (*s)[3], uint32_t id) { /* x, y in pixels and 1/depth. */
		const double area = (s[1][0] - s[0][0]) * (s[2][1] - s[0][1]) - (s[2][0] - s[0][0]) * (s[1][1] - s[0][1]);
		if (std::abs(area) < 1e-12) return;
		const int x0 = std::max(0, int(std::ceil(std::min({s[0][0], s[1][0], s[2][0]}) - .5))), x1 = std::min(w - 1, int(std::floor(std::max({s[0][0], s[1][0], s[2][0]}) - .5)));
		const int y0 = std::max(0, int(std::ceil(std::min({s[0][1], s[1][1], s[2][1]}) - .5))), y1 = std::min(h - 1, int(std::floor(std::max({s[0][1], s[1][1], s[2][1]}) - .5)));
		for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
			const double px = x + .5, py = y + .5;
			const double a = ((s[1][0] - px) * (s[2][1] - py) - (s[2][0] - px) * (s[1][1] - py)) / area, b = ((s[2][0] - px) * (s[0][1] - py) - (s[0][0] - px) * (s[2][1] - py)) / area, c = 1 - a - b;
			if (a < 0 || b < 0 || c < 0) continue;
			const float z = float(a * s[0][2] + b * s[1][2] + c * s[2][2]); if (z <= 0) continue;
			uint32_t bits; std::memcpy(&bits, &z, 4); const uint64_t mine = uint64_t(bits) << 32 | id; auto& cell = at[size_t(y) * w + x]; uint64_t old = cell.load(std::memory_order_relaxed);
			while ((old >> 32) < bits && !cell.compare_exchange_weak(old, mine, std::memory_order_relaxed)) {}
		}
	}
};

/* ---- The land, in the pieces that the game shows. As MakeLand and WantsDetail in RvWorld.cpp. */
struct LandPiece { int x, y, size; };
static void Pieces(const Terrain& L, int x, int y, int size, std::vector<LandPiece>& out) {
	auto wants = [&] { if (size <= 64) return false; if (size > 2048) return true; const double dx = std::max({x - Eye[0], 0., Eye[0] - x - size}), dy = std::max({y - Eye[1], 0., Eye[1] - y - size}), dz = Eye[2] - L.Height(std::clamp(Eye[0], -15999., 15998.), std::clamp(Eye[1], -15999., 15998.)); return dx * dx + dy * dy + dz * dz < std::pow(Env("DETAIL", 2.3) * size, 2); };
	if (wants()) { for (int k = 0; k < 4; k++) Pieces(L, x + (k & 1) * size / 2, y + (k >> 1) * size / 2, size / 2, out); return; }
	const double r = L.Reach().x + 3000; if (x > r || y > r || x + size < -r || y + size < -r) return; out.push_back({x, y, size});
}
static std::map<std::tuple<int, int, int>, std::shared_ptr<Mesh>> LandKept;
static std::shared_ptr<Mesh> Land(const Terrain& T, LandPiece q) {
	auto m = std::make_shared<Mesh>(); m->look = LAND; const int G = 64, step = q.size / G, N = G + 1, w = N + 2; std::vector<float> h(w * w);
	for (int j = 0; j < w; j++) for (int i = 0; i < w; i++) h[j * w + i] = T.Sample(q.x + (i - 1) * step, q.y + (j - 1) * step);
	for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) {
		const float* p = &h[(j + 1) * w + i + 1]; Vert v{}; v.p[0] = q.x + i * step; v.p[1] = q.y + j * step; v.p[2] = *p; const float nx = p[-1] - p[1], ny = p[-w] - p[w], nz = 2.f * step, l = std::sqrt(nx * nx + ny * ny + nz * nz); v.n[0] = nx / l; v.n[1] = ny / l; v.n[2] = nz / l;
		const Cover c = T.CoverAt(v.p[0], v.p[1], *p); const auto B = [](float a) { return uint8_t(a * 255) / 255.f; }; v.c[0] = B(c.forest); v.c[1] = B(c.farm); v.c[2] = B(c.sand); v.c[3] = B(c.town); v.uv0[0] = c.jungle; v.uv0[1] = float(1 - FMath::SmoothStep(8.0, 70.0, T.RiverDistance(v.p[0], v.p[1]))); v.uv1[0] = c.rock; v.uv1[1] = c.marsh; v.uv2[0] = c.snow; v.uv2[1] = c.desert; m->v.push_back(v);
	}
	for (int j = 0; j < G; j++) for (int i = 0; i < G; i++) { const uint32_t a = j * N + i; for (uint32_t k : {a, a + 1, a + N + 1, a, a + N + 1, a + N}) m->i.push_back(k); }
	const float deep = step * .9f + .6f; auto skirt = [&](int first, int next) { const uint32_t base = m->v.size(); for (int i = 0; i < N; i++) { Vert v = m->v[first + i * next]; v.p[2] -= deep; m->v.push_back(v); } for (int i = 0; i < G; i++) { const uint32_t a = first + i * next, b = a + next, c = base + i, d = c + 1; for (uint32_t k : {a, b, c, b, d, c}) m->i.push_back(k); } };
	skirt(0, 1); skirt(G * N, 1); skirt(0, N); skirt(G, N); return m;
}
static std::shared_ptr<Mesh> From(const FRvMesh& M, const FVector& Origin, Look look) {
	auto m = std::make_shared<Mesh>(); m->look = look;
	for (int32 i = 0; i < M.Positions.Num(); i++) { Vert v{}; const auto& p = M.Positions[i]; v.p[0] = (p.X + Origin.X) / 100; v.p[1] = (p.Y + Origin.Y) / 100; v.p[2] = (p.Z + Origin.Z) / 100; if (i < M.Normals.Num()) { v.n[0] = M.Normals[i].X; v.n[1] = M.Normals[i].Y; v.n[2] = M.Normals[i].Z; } if (i < M.UVs.Num()) { v.uv0[0] = M.UVs[i].X; v.uv0[1] = M.UVs[i].Y; } const FColor c = i < M.Colours.Num() ? M.Colours[i] : FColor::White; v.c[0] = c.R / 255.f; v.c[1] = c.G / 255.f; v.c[2] = c.B / 255.f; v.c[3] = c.A / 255.f; if (look == PLAIN) for (int k = 0; k < 3; k++) v.c[k] = std::pow(v.c[k], 2.2f); m->v.push_back(v); }
	for (int32 i = 0; i < M.Indices.Num(); i++) m->i.push_back(M.Indices[i]); return m;
}

/* ---- Trees: some of the triangles of each model, larger, so that the crown looks as full. */
static const Mesh& TreeMesh(int piece, int most) {
	static std::map<std::pair<int, int>, Mesh> kept; static std::mutex lock; std::lock_guard g(lock); auto [it, fresh] = kept.try_emplace({piece, most}); Mesh& m = it->second; if (!fresh) return m;
	m.look = LEAF; static const double turned = std::getenv("AUTUMN") ? std::atof(std::getenv("AUTUMN")) : 0, bare = std::getenv("BARE") ? std::atof(std::getenv("BARE")) : 0; const int year = art::SeasonalOf(piece); // As the game: SeasonLeaf and WinterTree.
	art::Shape s = year > 0 && bare > .5 ? art::WinterTree(piece) : art::MakePiece(piece); if (bare <= .5) for (auto& t : s.triangles) if (t.paint.surface == art::Surface::Leaf) t.paint.rgb = art::SeasonLeaf(year, t.paint.rgb, turned, 0); std::vector<double> sum; double all = 0; for (auto& t : s.triangles) { all += art::Len(art::Cross(t.p[1] - t.p[0], t.p[2] - t.p[0])) / 2; sum.push_back(all); }
	const int n = std::min<int>(most, int(s.triangles.size())); art::Random r(uint64_t(piece) + 5);
	for (int k = 0; k < n; k++) {
		const auto& t = s.triangles[std::min(sum.size() - 1, size_t(std::lower_bound(sum.begin(), sum.end(), all * (k + r.Unit()) / n) - sum.begin()))]; const art::V3 mid = (t.p[0] + t.p[1] + t.p[2]) * (1. / 3); const double a = art::Len(art::Cross(t.p[1] - t.p[0], t.p[2] - t.p[0])) / 2, by = std::clamp(1.35 * std::sqrt(all / n / std::max(a, 1e-6)), 1., 8.);
		for (int c = 0; c < 3; c++) { const art::V3 p = mid + (t.p[c] - mid) * by; Vert v{}; v.p[0] = p.x; v.p[1] = p.y; v.p[2] = std::max(p.z, 0.); v.n[0] = float(t.n[c].x); v.n[1] = float(t.n[c].y); v.n[2] = float(t.n[c].z); v.c[0] = float(t.paint.rgb.x); v.c[1] = float(t.paint.rgb.y); v.c[2] = float(t.paint.rgb.z); v.c[3] = 1; m.i.push_back(uint32_t(m.v.size())); m.v.push_back(v); }
	}
	return m;
}
struct Plant1 { float x, y, z, c, s, size, luck; int piece; };

int main(int argc, char** argv)
{
	FCommandLine::line = "-RvFarTowns -RvFarWorks";
	const int climate = argc > 1 ? atoi(argv[1]) : 0, km = argc > 2 ? atoi(argv[2]) : 8, seed = argc > 3 ? atoi(argv[3]) : 7, day = argc > 4 ? atoi(argv[4]) : 170; const Parallel par = Threads;
	double t = Now(); MapChoices c; c.climate = Climate(climate); WhichWorld = float(climate); PlainStreets = float(Env("PLAIN", 0)); c.width = c.depth = km; c.seed = seed; if (std::getenv("RELIEF")) c.relief = Relief(atoi(std::getenv("RELIEF")));
	std::shared_ptr<const MapPlan> plan = MapPlan::Make(c, par); NewGame game; game.map = plan; std::unique_ptr<World> own; if (const char* save = std::getenv("SAVE")) { std::ifstream in(save, std::ios::binary); std::string why; own = Unpack(std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), {}), Threads, why); if (!own) { puts(why.c_str()); return 1; } plan = own->Map(); WhichWorld = float(plan->Choices().climate); } else own = std::make_unique<World>(game, par); World& world = *own; const Terrain& L = world.land; fprintf(stderr, "world %.1f s, highest %.0f m\n", Now() - t, plan->Highest()); t = Now();
	const auto net = world.Net(); const auto woods = world.Trees(); const Season time = SeasonOf(day, c.climate);
	/* The picture of the weather, as in UpdateSky. */
	const double force = Env("WHITE", -1), range = std::max(plan->SnowRange(), 1.);
	Threads(128, [&](int y) { for (int x = 0; x < 128; x++) { const Vec2 p{(x + .5) / 128 * 32000 - 16000, (y + .5) / 128 * 32000 - 16000}; const double mid = SnowFrom(*plan, p, time) + range / 2; const bool none = force < 0 && mid > 1060; const uint8_t line = force >= 0 || none ? 255 : uint8_t(std::clamp((mid + 200) / 5, 0., 254.)); float* o = WeatherPicture[y][x]; o[0] = float(std::clamp(force, 0., 1.)); o[1] = 0; o[2] = line / 255.f; o[3] = uint8_t(std::clamp(range / 2, 1., 255.)) / 255.f; } });
	/* What always stands. */
	std::vector<std::shared_ptr<Mesh>> fixed; std::mutex lock; auto keep = [&](std::shared_ptr<Mesh> m) { std::lock_guard g(lock); fixed.push_back(m); };
	{ auto sea = std::make_shared<Mesh>(); sea->look = WATER; const int n = 120; for (int j = 0; j <= n; j++) for (int i = 0; i <= n; i++) { Vert v{}; v.p[0] = (i - n / 2) * 500.; v.p[1] = (j - n / 2) * 500.; v.n[2] = 1; sea->v.push_back(v); } for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) { const uint32_t a = j * (n + 1) + i; for (uint32_t k : {a, a + 1, a + n + 2, a, a + n + 2, a + n + 1}) sea->i.push_back(k); } keep(sea); }
	const int side = km * 1000 / 1024 + 3; Threads(side * side, [&](int k) { const double x = (k % side - side / 2 - 1) * 1024., y = (k / side - side / 2 - 1) * 1024.; const WaterShape s = plan->WaterIn(x, y, 1024); if (s.indices.empty()) return; auto m = std::make_shared<Mesh>(); m->look = RIVER; for (auto& p : s.points) { Vert v{}; v.p[0] = p.x; v.p[1] = p.y; v.p[2] = p.z; v.n[2] = 1; m->v.push_back(v); } m->i.assign(s.indices.begin(), s.indices.end()); keep(m); });
	{
		TArray<uint32> Edges, Nodes; std::map<std::pair<int, int>, std::pair<TArray<uint32>, TArray<uint32>>> cells; auto cell = [](Vec2 p) { return std::make_pair(int(std::floor(p.x / 256)), int(std::floor(p.y / 256))); };
		for (uint32 i = 1; i < net->nodes.size(); i++) if (auto* n = net->GetNode(i)) cells[cell(n->p.XY())].second.Add(i); for (uint32 i = 1; i < net->edges.size(); i++) if (auto* e = net->GetEdge(i)) cells[cell(e->line[e->line.size() / 2])].first.Add(i);
		std::vector<std::pair<int, int>> keys; for (auto& [k, v] : cells) keys.push_back(k); const Look looks[] = {ROAD, PAVING, PAVING, BALLAST, RAIL, VERGE, SHOULDER};
		Threads(int(keys.size()), [&](int k) { const FVector o((keys[k].first + .5) * 25600, (keys[k].second + .5) * 25600, 0); const auto& q = cells[keys[k]]; const FRvLines l = MakeLines(L, *net, q.first, q.second, o); for (int p = 0; p < RvParts; p++) if (l.Parts[p] && p != 5) { const FRvMesh* M; { std::lock_guard g(KeptLock); M = &Meshes[l.Parts[p].Get()]; } keep(From(*M, l.Origin, looks[p])); } });
	}
	{
		auto M = MakeShared<FRvMoment>(); const Economy* E = world.Money(); M->Net = world.Net(); M->Houses = world.Houses(); M->Tick = world.tick; M->Map = world.Map(); M->Homes = world.Homes(); M->Trees = world.Trees(); M->Around = world.Around(); M->Layout = M->Around->layout; M->Sites = E->Sites(); M->Rails = world.Rail()->Plan(); M->Lanes = world.Roads()->Map(); M->Harbours = world.Fleet()->Harbour(); M->Towns = std::make_shared<const std::vector<TownSpot>>(world.Here().towns); M->Day = E->clock.day; M->Date = E->Today(); M->Infos = MakeShared<FRvInfos>(); M->Life = std::make_shared<std::map<uint32_t, int>>(); M->Arms = MakeShared<TArray<FRvLampArm>, ESPMode::ThreadSafe>(); M->More = TakeMore(world, nullptr);
		const int n = km * 1000 / 256 + 2; Threads(n * n, [&](int k) { const double x = (k % n - n / 2) * 256., y = (k / n - n / 2) * 256.; FRvHomesWanted Q; Q.Now = M; Q.Square = FBox2D(FVector2D(x, y), FVector2D(x + 256, y + 256)); for (auto& s : *M->Sites) { const Vec2 p = s->Middle(); if (p.x >= x && p.y >= y && p.x < x + 256 && p.y < y + 256) Q.Sites.Add(s); }
			const FRvHomes h = MakeHomes(L, Q); auto add = [&](const TSharedPtr<FRvGpuMesh>& g, Look look) { if (!g) return; const FRvMesh* m; { std::lock_guard l(KeptLock); m = &Meshes[g.Get()]; } keep(From(*m, h.Origin, look)); }; add(h.Far, PLAIN); add(h.Bodies, PLAIN); add(h.Fields, FIELD); });
	}
	fprintf(stderr, "things %.1f s\n", Now() - t);
	const double sun[3] = {-std::cos(.7156) * std::cos(.6632), -std::cos(.7156) * std::sin(.6632), std::sin(.7156)}; // FRotator(-41, 38, 0).
	std::string line; std::map<std::pair<int, int>, std::vector<Plant1>> grown;
	while (std::getline(std::cin, line)) {
		std::istringstream in(line); std::string file; double high, turn, tilt; if (!(in >> file >> Eye[0] >> Eye[1] >> high >> turn >> tilt >> W >> H)) continue; t = Now();
		Eye[2] = std::max(0., double(L.Height(std::clamp(Eye[0], -15999., 15998.), std::clamp(Eye[1], -15999., 15998.)))) + high; { const double a = turn * .0174533, b = tilt * .0174533; Front[0] = std::cos(a) * std::cos(b); Front[1] = std::sin(a) * std::cos(b); Front[2] = -std::sin(b); Right[0] = std::sin(a); Right[1] = -std::cos(a); Right[2] = 0; if (!std::getenv("MIRROR")) { Right[0] *= -1; Right[1] *= -1; } Up[0] = std::cos(a) * std::sin(b); Up[1] = std::sin(a) * std::sin(b); Up[2] = std::cos(b); } Lens = W / 2 / std::tan(Env("FOV", 60) / 2 * .0174533);
		std::vector<std::shared_ptr<Mesh>> show = fixed; std::vector<LandPiece> pieces; Pieces(L, -16384, -16384, 32768, pieces); { std::vector<LandPiece> miss; for (auto& p : pieces) if (!LandKept.count({p.x, p.y, p.size})) miss.push_back(p); std::vector<std::shared_ptr<Mesh>> made(miss.size()); Threads(int(miss.size()), [&](int k) { made[k] = Land(L, miss[k]); }); for (size_t k = 0; k < miss.size(); k++) LandKept[{miss[k].x, miss[k].y, miss[k].size}] = made[k]; for (auto& p : pieces) show.push_back(LandKept[{p.x, p.y, p.size}]); }
		/* Trees, up to rv.PlantDistance. */
		const double far = Env("PLANTS", 3600), above = std::max(0., Eye[2]); std::vector<std::pair<int, int>> want, miss; for (int y = -32; y < 32; y++) for (int x = -32; x < 32; x++) if (std::hypot((x + .5) * 512 - Eye[0], (y + .5) * 512 - Eye[1], above) <= far) { want.push_back({x, y}); if (!grown.count({x, y})) miss.push_back({x, y}); }
		{ std::vector<std::vector<Plant1>> made(miss.size()); Threads(int(miss.size()), [&](int k) { for (const GrownPlant& q : PlantsIn(L, *woods, miss[k].first * 512, miss[k].second * 512, 512)) { const uint32 pick = uint32(int(std::floor(q.p.x * 7)) * 31 + int(std::floor(q.p.y * 7))); const int piece = art::TreePiece(art::Wild(q.kind), SnowOn(*plan, q.p, time) > .5 || force > .5, q.dying, pick % 8); made[k].push_back({float(q.p.x), float(q.p.y), float(q.p.z), std::cos(float(q.turn)), std::sin(float(q.turn)), float(q.size), float(pick * 2654435761u >> 8) / 16777216.f, piece}); } }); for (size_t k = 0; k < miss.size(); k++) grown[miss[k]] = made[k]; }
		struct Item { const Mesh* m; const Plant1* p; uint32_t first; }; std::vector<Item> items; uint32_t total = 0; for (auto& m : show) { items.push_back({m.get(), nullptr, total}); total += uint32_t(m->i.size() / 3); }
		size_t trees = 0; for (auto& k : want) for (auto& p : grown[k]) { const double d[3] = {p.x - Eye[0], p.y - Eye[1], p.z - Eye[2]}, z = Dt(d, Front); if (z < 5 || std::abs(Dt(d, Right)) > z * W / 2 / Lens + 60 || std::abs(Dt(d, Up)) > z * H / 2 / Lens + 60) continue; const double away = art::Len({d[0], d[1], d[2]}); if (!std::getenv("SQUARES") && away > far * (.78 + .22 * (p.piece * .618 - std::floor(p.piece * .618)))) continue; const Mesh& m = TreeMesh(p.piece, away < 700 ? 160 : away < 1500 ? 70 : 36); items.push_back({&m, &p, total}); total += uint32_t(m.i.size() / 3); trees++; }
		fprintf(stderr, "%s: %zu pieces of land, %zu trees, %.1f M triangles, %.1f s\n", file.c_str(), pieces.size(), trees, total / 1e6, Now() - t);
		auto place = [](const Item& it, const Vert& v, double* o) { if (!it.p) { for (int k = 0; k < 3; k++) o[k] = v.p[k]; return; } const Plant1& p = *it.p; o[0] = p.x + (v.p[0] * p.c - v.p[1] * p.s) * p.size; o[1] = p.y + (v.p[0] * p.s + v.p[1] * p.c) * p.size; o[2] = p.z + v.p[2] * p.size; };
		/* Shadows of the sun. */
		const int SN = 4096; Screen shade(SN, SN); double sx[3] = {-std::sin(.6632), std::cos(.6632), 0}, sy[3] = {std::sin(.7156) * std::cos(.6632), std::sin(.7156) * std::sin(.6632), std::cos(.7156)}; const double wide = std::min(far * 1.1, std::max(1500., high * 4)), aim[3] = {Eye[0] + Front[0] * wide * .6, Eye[1] + Front[1] * wide * .6, 0}; const bool shadows = !want.empty();
		auto toSun = [&](const double* p, double* o) { const double d[3] = {p[0] - aim[0], p[1] - aim[1], p[2]}; o[0] = Dt(d, sx) / wide * SN / 2 + SN / 2.; o[1] = Dt(d, sy) / wide * SN / 2 + SN / 2.; o[2] = 100000 + Dt(d, sun); };
		if (shadows) Threads(int(items.size() + 255) / 256, [&](int b) { for (size_t k = b * 256; k < std::min(items.size(), size_t(b + 1) * 256); k++) { const Item& it = items[k]; if (it.m->look != LEAF && it.m->look != PLAIN) continue; for (size_t i = 0; i < it.m->i.size(); i += 3) { double s[3][3]; for (int q = 0; q < 3; q++) { double p[3]; place(it, it.m->v[it.m->i[i + q]], p); toSun(p, s[q]); } shade.Put(s, 1); } } });
		std::map<int, std::array<double, 4>> means; const bool measure = std::getenv("MEASURE");
		std::vector<float> sum(size_t(W) * H * 3); const int passes = int(Env("PASSES", 4)); std::vector<std::vector<float>> seen; Screen screen(W, H);
		for (int pass = 0; pass < passes; pass++) {
			const double jx = passes == 1 ? 0 : ((pass * 0.7548776662466927) - std::floor(pass * 0.7548776662466927)) - .5, jy = passes == 1 ? 0 : ((pass * 0.5698402909980532) - std::floor(pass * 0.5698402909980532)) - .5; screen.Clear();
			auto view = [&](const double* p, double* o) { const double d[3] = {p[0] - Eye[0], p[1] - Eye[1], p[2] - Eye[2]}; o[0] = Dt(d, Right); o[1] = Dt(d, Up); o[2] = Dt(d, Front); };
			auto pull = [&](Look k, double* p) { if (k == LAND || k == WATER || k == PLAIN || k == LEAF) return; const double d[3] = {Eye[0] - p[0], Eye[1] - p[1], Eye[2] - p[2]}, l = std::sqrt(Dt(d, d)), by = std::clamp((l - 80) * .006, 0., 90.) / l; for (int q = 0; q < 3; q++) p[q] += d[q] * by; };
			Threads(int(items.size() + 63) / 64, [&](int b) { for (size_t k = b * 64; k < std::min(items.size(), size_t(b + 1) * 64); k++) { const Item& it = items[k]; for (size_t i = 0; i < it.m->i.size(); i += 3) {
				double v[4][3]; bool in[3]; int n = 0; for (int q = 0; q < 3; q++) { double p[3]; place(it, it.m->v[it.m->i[i + q]], p); pull(it.m->look, p); view(p, v[q]); in[q] = v[q][2] > 1; n += in[q]; } if (!n) continue;
				double poly[4][3]; int c2 = 0; for (int q = 0; q < 3; q++) { const int r = (q + 1) % 3; if (in[q]) std::memcpy(poly[c2++], v[q], 24); if (in[q] != in[r]) { const double f = (1 - v[q][2]) / (v[r][2] - v[q][2]); for (int a = 0; a < 3; a++) poly[c2][a] = v[q][a] + (v[r][a] - v[q][a]) * f; c2++; } }
				for (int q = 0; q < c2; q++) { const double z = poly[q][2]; poly[q][0] = W / 2. + poly[q][0] / z * Lens + jx; poly[q][1] = H / 2. - poly[q][1] / z * Lens + jy; poly[q][2] = 1 / z; }
				for (int q = 1; q + 1 < c2; q++) { const double s[3][3] = {{poly[0][0], poly[0][1], poly[0][2]}, {poly[q][0], poly[q][1], poly[q][2]}, {poly[q + 1][0], poly[q + 1][1], poly[q + 1][2]}}; screen.Put(s, it.first + uint32_t(i / 3)); }
			} } });
			std::vector<float> one(size_t(W) * H * 3);
			Threads(H, [&](int y) { for (int x = 0; x < W; x++) {
				float* o = &one[(size_t(y) * W + x) * 3]; const uint64_t cell = screen.at[size_t(y) * W + x].load(std::memory_order_relaxed);
				double ray[3]; auto rayAt = [&](double px, double py) { const double a = (px + .5 - jx - W / 2.) / Lens, b = (H / 2. - (py + .5 - jy)) / Lens; for (int k = 0; k < 3; k++) ray[k] = Front[k] + Right[k] * a + Up[k] * b; };
				rayAt(x, y); const double rl = std::sqrt(Dt(ray, ray)); const float sky[3] = {float(.42 - .25 * std::max(0., ray[2] / rl)), float(.56 - .22 * std::max(0., ray[2] / rl)), float(.70 - .1 * std::max(0., ray[2] / rl))};
				if (!cell) { for (int k = 0; k < 3; k++) o[k] = sky[k]; continue; }
				const uint32_t id = uint32_t(cell); const Item& it = *(std::upper_bound(items.begin(), items.end(), id, [](uint32_t a, const Item& b) { return a < b.first; }) - 1); const uint32_t tri = (id - it.first) * 3; const Vert* v[3]; double p[3][3]; for (int k = 0; k < 3; k++) { v[k] = &it.m->v[it.m->i[tri + k]]; place(it, *v[k], p[k]); }
				double e1[3], e2[3], nn[3]; for (int k = 0; k < 3; k++) { e1[k] = p[1][k] - p[0][k]; e2[k] = p[2][k] - p[0][k]; } nn[0] = e1[1] * e2[2] - e1[2] * e2[1]; nn[1] = e1[2] * e2[0] - e1[0] * e2[2]; nn[2] = e1[0] * e2[1] - e1[1] * e2[0]; const double nl = Dt(nn, nn); Point q[3]{};
				for (int s = 0; s < 3; s++) {
					rayAt(x + (s == 1), y + (s == 2)); const double w0[3] = {p[0][0] - Eye[0], p[0][1] - Eye[1], p[0][2] - Eye[2]}; double den = Dt(ray, nn); if (std::abs(den) < 1e-12) den = 1e-12; const double t2 = Dt(w0, nn) / den; double hit[3], r[3]; for (int k = 0; k < 3; k++) { hit[k] = Eye[k] + ray[k] * t2; r[k] = hit[k] - p[0][k]; }
					double c1[3] = {r[1] * e2[2] - r[2] * e2[1], r[2] * e2[0] - r[0] * e2[2], r[0] * e2[1] - r[1] * e2[0]}, c2[3] = {e1[1] * r[2] - e1[2] * r[1], e1[2] * r[0] - e1[0] * r[2], e1[0] * r[1] - e1[1] * r[0]}; const float b1 = float(Dt(c1, nn) / nl), b2 = float(Dt(c2, nn) / nl), b0 = 1 - b1 - b2;
					Point& P = q[s]; for (int k = 0; k < 3; k++) { P.at[k] = float(hit[k] * 100); P.n[k] = b0 * v[0]->n[k] + b1 * v[1]->n[k] + b2 * v[2]->n[k]; } for (int k = 0; k < 4; k++) P.colour[k] = b0 * v[0]->c[k] + b1 * v[1]->c[k] + b2 * v[2]->c[k]; for (int k = 0; k < 2; k++) { P.uv0[k] = b0 * v[0]->uv0[k] + b1 * v[1]->uv0[k] + b2 * v[2]->uv0[k]; P.uv1[k] = b0 * v[0]->uv1[k] + b1 * v[1]->uv1[k] + b2 * v[2]->uv1[k]; P.uv2[k] = b0 * v[0]->uv2[k] + b1 * v[1]->uv2[k] + b2 * v[2]->uv2[k]; }
					if (it.p) { const float nx = P.n[0], ny = P.n[1]; P.n[0] = nx * it.p->c - ny * it.p->s; P.n[1] = nx * it.p->s + ny * it.p->c; const float r2 = it.p->luck; P.colour[0] *= .78f + .32f * r2; P.colour[1] *= .88f + .14f * r2; P.colour[2] *= .80f + .12f * r2; const float g = P.colour[0] * .3f + P.colour[1] * .6f + P.colour[2] * .1f; for (int k = 0; k < 3; k++) P.colour[k] = g + (P.colour[k] - g) * .84f; }
				}
				const float cam[3] = {float(Eye[0] * 100), float(Eye[1] * 100), float(Eye[2] * 100)}; const Shaded a = Shade(it.m->look, q, cam); float n[3] = {a.n[0], a.n[1], a.n[2]}; if (it.m->look == LEAF && n[0] * ray[0] + n[1] * ray[1] + n[2] * ray[2] > 0) for (float& k : n) k = -k;
				double lit = std::max(0., n[0] * sun[0] + n[1] * sun[1] + n[2] * sun[2]); double open = 1; if (it.m->look == LEAF) lit = lit * .85 + .12;
				if (shadows) { double hit[3], s[3]; for (int k = 0; k < 3; k++) hit[k] = q[0].at[k] / 100.; toSun(hit, s); double dark = 0; int n9 = 0; for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { const int X = int(s[0]) + dx, Y = int(s[1]) + dy; if (X < 0 || Y < 0 || X >= SN || Y >= SN) continue; const uint64_t cc = shade.at[size_t(Y) * SN + X].load(std::memory_order_relaxed); uint32_t bits = uint32_t(cc >> 32); float z; std::memcpy(&z, &bits, 4); n9++; dark += cc && z > s[2] + (it.m->look == LEAF ? 3.5 : 1.2); } if (n9) { lit *= 1 - dark / n9; open = 1 - .35 * dark / n9; } }
				const double up = .5 + .5 * n[2], dist = std::sqrt(std::pow(q[0].at[0] / 100 - Eye[0], 2) + std::pow(q[0].at[1] / 100 - Eye[1], 2) + std::pow(q[0].at[2] / 100 - Eye[2], 2)); const double S[3] = {3.35, 3.05, 2.65}, A[3] = {.52, .62, .78}; const double haze = 1 - std::exp(-dist / 60000);
				double refl = 0; if (it.m->look == WATER || it.m->look == RIVER) { rayAt(x, y); refl = .03 + .97 * std::pow(1 + ray[2] / rl, 5); }
				if (measure && pass == 0) { const double X = q[0].at[0] / 100., Y = q[0].at[1] / 100.; const Cover cv = L.CoverAt(X, Y, L.Height(X, Y)); if (cv.forest > .9 && cv.town < .05 && L.Water(X, Y) == Terrain::NO_WATER) { const int kind = SnowOn(*plan, {X, Y, double(L.Height(X, Y))}, time) > .8 ? 1 : SnowOn(*plan, {X, Y, double(L.Height(X, Y))}, time) > .02 ? 9 : cv.jungle > .5 ? 2 : cv.desert > .5 ? 3 : 0; std::lock_guard g(lock); auto& m = means[kind]; m[3]++; for (int k = 0; k < 3; k++) m[k] += a.rgb[k] * (S[k] * lit + A[k] * up * open) / (S[k] * sun[2] + A[k]); } }
				for (int k = 0; k < 3; k++) { double col = a.rgb[k] * (S[k] * lit + A[k] * up * open); col += (sky[k] - col) * refl; o[k] = float(col + (sky[k] * .95 - col) * haze); }
			} });
			if (std::getenv("SHIMMER")) seen.push_back(one); for (size_t k = 0; k < one.size(); k++) sum[k] += one[k] / passes;
		}
		auto tone = [](double x) { x *= .92; return std::clamp((x * (2.51 * x + .03)) / (x * (2.43 * x + .59) + .14), 0., 1.); }; std::vector<uint8_t> rgb(sum.size()); auto srgb = [&](const float* v, uint8_t* o) { double c3[3], g = 0; for (int k = 0; k < 3; k++) { c3[k] = tone(v[k]); g += c3[k] * (k == 0 ? .3 : k == 1 ? .59 : .11); } for (int k = 0; k < 3; k++) o[k] = uint8_t(std::pow(std::clamp(g + (c3[k] - g) * 1.08, 0., 1.), 1 / 2.2) * 255 + .5); };
		for (size_t k = 0; k < sum.size(); k += 3) srgb(&sum[k], &rgb[k]); if (FILE* f = fopen(file.c_str(), "wb")) { fprintf(f, "P6\n%d %d\n255\n", W, H); fwrite(rgb.data(), 1, rgb.size(), f); fclose(f); }
		for (auto& [k, m] : means) printf("%s woods %s: %.4f %.4f %.4f (%.0f points)\n", file.c_str(), k == 0 ? "green" : k == 1 ? "white" : k == 2 ? "jungle" : k == 3 ? "desert" : "edge", m[0] / m[3], m[1] / m[3], m[2] / m[3], m[3]);
		/* How much a point changes when the camera moves by less than a pixel. */
		if (!seen.empty()) { double all = 0; for (size_t k = 1; k < sum.size(); k += 3) { double m = 0, s = 0; for (auto& a : seen) { uint8_t o[3]; srgb(&a[k - 1], o); m += o[1]; s += double(o[1]) * o[1]; } m /= passes; all += std::sqrt(std::max(0., s / passes - m * m)); } printf("%s shimmer %.2f of 255\n", file.c_str(), all / (sum.size() / 3)); }
		fprintf(stderr, "   %.1f s\n", Now() - t);
	}
}
