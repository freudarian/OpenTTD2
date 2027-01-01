#include "rv/world.h"
#include "rv/ring.h"
#include "rv/walls.h"
#include <cstdio>
#include <set>
#pragma push_macro("PI")
#undef PI
#include "rv/save.h"
#pragma pop_macro("PI")
using namespace rv;
static int32_t Mm(double v) { return int32_t(std::lround(v * 1000)); }
void Extra(World& w, const Parallel& par)
{
	auto& e = const_cast<Economy&>(*w.Money());
	e.settings[Setting::Creative] = 1; for (auto& [id, c] : e.companies) c.cash = 100000000000; for (auto& [id, t] : const_cast<Towns&>(*w.Cities()).list) t.opinion[1] = 1000;
	auto run = [&](const char* name, decltype(Command::what) what) { const Result r = w.Do({1, what, 1}, par); if (!r.ok) printf("%s: %s\n", name, r.message.c_str()); return r.ok; };
	const Towns& T = *w.Cities(); const TownData* Big = nullptr; for (auto& [id, t] : T.list) if (!Big || t.people > Big->people) Big = &t;
	const Vec2 C = Big->Centre(); const uint32_t town = Big->id; printf("town %s at %.0f %.0f, %d people\n", Big->name.c_str(), C.x, C.y, Big->people);
	if (!e.companies[1].head.built) for (int i = 0; i < 400; i++) { const double a = i * .7, r = 120 + i * 1.5; if (w.Do({1, EconomyCommand{PlaceHead{Mm(C.x + r * std::cos(a)), Mm(C.y + r * std::sin(a)), int32_t(i * 1000)}}, 1}, par).ok) { printf("head at %.0f %.0f\n", C.x + r * std::cos(a), C.y + r * std::sin(a)); break; } }
	if (const char* s = std::getenv("HEAD")) e.companies[1].head.size = uint8_t(atoi(s));
	run("statue", TownCommand{AskTown{town, Favour::Statue}}); run("works", TownCommand{AskTown{town, Favour::RoadWorks}});
	for (auto& [id, until] : w.Roads()->Map()->streets->works) { const Vec3 p = w.Net()->GetEdge(id)->At(20); printf("works at %.0f %.0f\n", p.x, p.y); break; }
	/* A roundabout, tolls, a rule and a waypoint. */
	const auto Old = std::make_shared<Network>(*w.Net()); int rings = 0; for (const auto& n : Old->nodes) if (n && rings < 3 && n->edges.size() >= 3 && Old->GetEdge(n->edges[0])->kind == Kind::Road) if (w.Do({1, BuildRing{{Mm(n->p.x), Mm(n->p.y), 0, true}}, 1}, par).ok) { printf("ring at %.0f %.0f\n", n->p.x, n->p.y); rings++; }
	/* A road of our own with a wall and a toll. */
	bool road = false, wall = false; for (int i = 0; i < 1500 && !(road && wall); i++) { const double a = i * .9, r = 300 + i * 8, x = C.x + r * std::cos(a), y = C.y + r * std::sin(a); Build b; b.draft.ax = Mm(x); b.draft.ay = Mm(y); b.draft.bx = Mm(x + 160); b.draft.by = Mm(y + 30); if (!wall && road) { const double h0 = w.land.Height(x + 80, y), h1 = w.land.Height(x + 80, y + 50); if (std::abs(h1 - h0) < 6) continue; WallRow row; row.apart = 9000; row.steps = i % 2; b.walls.push_back(row); } if (w.Do({1, b, 1}, par).ok) { if (road && !b.walls.empty()) { wall = true; for (auto& [id, q] : w.Bought()->walls) printf("wall at %.0f %.0f\n", q->line[q->line.size() / 2].x, q->line[q->line.size() / 2].y); } if (!road) { road = run("toll", ChangeRoad{Mm(x + 80), Mm(y + 15), Mm(x + 80), Mm(y + 15), ChangeRoad::What::Toll, 2}); RoadDraft p; p.tool = RoadTool::Point; p.x = Mm(x + 40); p.y = Mm(y + 8); run("point", BuildRoads{p}); printf("toll road at %.0f %.0f\n", x + 80, y + 15); } } }
	const auto Now1 = std::make_shared<Network>(*w.Net()); for (const auto& ed : Now1->edges) if (ed && ed->kind == Kind::Track && ed->owner && ed->Length() > 80) { const Vec3 p = ed->At(ed->Length() / 2); RailDraft d; d.tool = RailTool::Waypoint; d.ax = d.bx = Mm(p.x); d.ay = d.by = Mm(p.y); if (w.Do({ed->owner, BuildRails{d}, 1}, par).ok) { printf("rail waypoint at %.0f %.0f\n", p.x, p.y); break; } }
	const auto Now2 = std::make_shared<Network>(*w.Net()); for (const auto& ed : Now2->edges) if (ed && ed->kind == Kind::Track && ed->owner && ed->Length() > 80) { const Vec3 p = ed->At(ed->Length() / 2); RailDraft d; d.tool = RailTool::Close; d.ax = d.bx = Mm(p.x); d.ay = d.by = Mm(p.y); if (w.Do({ed->owner, BuildRails{d}, 1}, par).ok) { printf("closed at %.0f %.0f\n", p.x, p.y); break; } }
	for (int i = 0; i < 200; i++) { const double a = i * .9, r = 250 + i * 6, x = C.x + r * std::cos(a), y = C.y + r * std::sin(a); if (w.Do({1, BuyLand{Mm(x), Mm(y), Mm(x + 60), Mm(y + 40)}, 1}, par).ok) { printf("land at %.0f %.0f\n", x, y); break; } }
	for (double r = 60; r < 700; r += 9) { RoadDraft p; p.tool = RoadTool::Rule; p.rule = Rule::Lights; p.x = Mm(C.x + r * std::cos(r)); p.y = Mm(C.y + r * std::sin(r)); if (w.Do({1, BuildRoads{p}, 1}, par).ok) { printf("lights at %.0f %.0f\n", p.x / 1000., p.y / 1000.); if (r > 250) break; } }
	/* What comes seldom: a feast, and a disaster of each kind. */
	auto& D = const_cast<Disasters&>(w.Trouble()); for (int k = 0; k < 5; k++) { Disaster d; d.id = D.next++; d.kind = DisasterKind(k); d.phase = Disaster::Phase::Stays; d.begun = int64_t(w.tick); d.length = 4000; d.from = d.to = {C.x + 400, C.y + k * 90, w.land.Height(C.x + 400, C.y + k * 90)}; d.seed = 5; D.now[d.id] = d; }
}
void Feast(World& w) { auto& e = const_cast<Economy&>(*w.Money());
	for (auto& [id, s] : w.Stops()->all) if (id < 1000000) { News n; n.id = e.news.empty() ? 1 : e.news.back().id + 1; n.kind = NewsKind::FirstArrival; n.x = s.x; n.y = s.y; if (std::getenv("FEAST") && int(id) == atoi(std::getenv("FEAST"))) { e.news.push_back(n); printf("feast at %.0f %.0f\n", s.x / 1000., s.y / 1000.); } }
}
void Stations_(World& w, const Parallel& par)
{
	for (auto& [st, o] : const_cast<Layout&>(*w.Stops()->Plan()).owners) if (o == 6) o = 1;
	int doors = 0; const Layout L = *w.Stops()->Plan(); std::string last;
	for (auto& [id, s] : L.slabs) {
		if (s.dock || s.rig || s.field.size || s.bays || s.roof || doors > 1) continue;
		bool ok = false; const Vec3 p = s.At(s.Length() * .5); const Vec2 n = s.Direction(3).Left();
		for (int c = 1; c < 15 && !ok; c++) for (double k : {14.0, -14.0, 22.0, -22.0}) { StationDraft d; d.kind = StopKind::Rail; d.door = true; d.ax = d.bx = Mm(p.x + n.x * k); d.ay = d.by = Mm(p.y + n.y * k); const Result r = w.Do({uint8_t(c), BuildStation{d}, 1}, par); if (r.ok) { ok = true; doors++; printf("door at %.0f %.0f\n", p.x, p.y); break; } last = r.message; if (last.find("no platform") == std::string::npos) printf("%d %s\n", c, last.c_str()); }
	}
	printf("%d doors %s\n", doors, last.c_str());
	int halls = 0; const auto N = std::make_shared<Network>(*w.Net());
	for (auto& e : N->edges) if (e && e->kind == Kind::Road && e->Length() > 110 && halls < 2) for (double k : {-1.0, 1.0}) { const double m = 20; const Vec3 p = e->At(m); const Vec2 n = e->path.Direction(m).Left() * k; StationDraft d; d.kind = halls ? StopKind::Truck : StopKind::Bus; d.bays = 5; d.cover = true; d.ax = d.bx = Mm(p.x + n.x * 14); d.ay = d.by = Mm(p.y + n.y * 14); const Result r = w.Do({1, BuildStation{d}, 1}, par); if (r.ok) { halls++; printf("hall at %.0f %.0f\n", p.x + n.x * 25, p.y + n.y * 25); break; } last = r.message; if (last.find("no platform") == std::string::npos) {}; }
	printf("%d halls %s\n", halls, last.c_str());
}

/** SIGNALS=1: four tracks beside each other with signals, some of them at the same place. */
void SignalRow(World& w, const Parallel& par)
{
	auto& e = const_cast<Economy&>(*w.Money()); e.settings[Setting::Creative] = 1; e.companies[1].cash = 100000000000; const Vec2 Half = w.land.Reach();
	for (int i = 0; i < 4000; i++) {
		const double x = -Half.x * .8 + (i * 137) % int(Half.x * 1.6), y = -Half.y * .8 + (i * 311) % int(Half.y * 1.6), z = w.land.Height(x, y); bool flat = w.land.Water(x, y) == Terrain::NO_WATER; for (double d = 0; d <= 400; d += 40) flat &= std::abs(w.land.Height(x + d, y) - z) < 2 && w.land.Water(x + d, y) == Terrain::NO_WATER; if (!flat) continue;
		Build b; b.draft.kind = Kind::Track; b.draft.ax = Mm(x); b.draft.ay = Mm(y); b.draft.bx = Mm(x + 400); b.draft.by = Mm(y); if (!w.Do({1, b, 1}, par).ok) continue; int tracks = 1;
		for (int k = 1; k < 4; k++) { Build c = b; c.draft.ay = c.draft.by = Mm(y + (k - 1) * 4.5); c.draft.beside = Draft::Beside::Parallel; const Result r = w.Do({1, c, 1}, par); if (r.ok) tracks++; else printf("%s\n", r.message.c_str()); }
		int signals = 0; const auto Net = std::make_shared<Network>(*w.Net()); for (uint32_t id : Net->Near(x, y - 30, x + 400, y + 30)) { const Edge* E = Net->GetEdge(id); if (!E || E->kind != Kind::Track) continue; for (double s : {120., 280.}) { const Vec2 p = E->path.At(std::min(s, E->Length())), n = E->path.Direction(s).Left() * (id % 2 ? 1. : -1.); RailDraft d; d.ax = d.bx = Mm(p.x + n.x); d.ay = d.by = Mm(p.y + n.y); const Result r = w.Do({1, BuildRails{d}, 1}, par); if (r.ok) signals++; else printf("%s\n", r.message.c_str()); } }
		printf("%d tracks with %d signals at %.0f %.0f\n", tracks, signals, x + 200, y); return;
	}
}

/** LARGE=FILE: a station with twelve tracks of 320 m at the edge of the largest town that has room for it, with a train that waits on each track. Writes that game as a save for the PC. */
void LargeStation(World& w, const Parallel& par, const char* File)
{
	auto& e = const_cast<Economy&>(*w.Money()); e.settings[Setting::Creative] = 1; const Result s = w.Do({1, EconomyCommand{StartCompany{}}, 1}, par); if (!s.ok || !e.companies.contains(uint8_t(s.id))) { printf("no new company: %s\n", s.message.c_str()); return; }
	const uint8_t me = uint8_t(s.id); /* The player of the full world went bankrupt long ago. Its money stays as it is: in Creative everything is free. */ for (auto& [id, t] : const_cast<Towns&>(*w.Cities()).list) t.opinion[me] = 1000;
	std::vector<const TownData*> Big; for (auto& [id, t] : w.Cities()->list) Big.push_back(&t);
	std::sort(Big.begin(), Big.end(), [](auto* a, auto* b) { return a->people > b->people; });
	Result r; Vec2 From, Way; std::map<std::string, int> Why;
	for (size_t t = 0; t < std::min<size_t>(Big.size(), 30) && !r.ok; t++) for (int i = 0; i < 900 && !r.ok; i++) {
		const double a = i * 2.4, far = 250 + i * 2.2, turn = (i % 8) * .3927; Way = {std::cos(turn), std::sin(turn)}; From = Big[t]->Centre() + Vec2{std::cos(a), std::sin(a)} * far;
		/* Level and dry land, also for the tracks that lead to it. The rules say the rest. */
		const double z = w.land.Height(From.x, From.y); bool flat = true;
		for (double s = -330; s <= 650 && flat; s += 50) for (double k : {-60., 0., 60.}) { const Vec2 p = From + Way * s + Way.Left() * k; flat &= std::abs(w.land.Height(p.x, p.y) - z) < 5 && w.land.Water(p.x, p.y) == Terrain::NO_WATER; }
		if (!flat) continue;
		StationDraft d; d.ax = Mm(From.x); d.ay = Mm(From.y); d.bx = Mm(From.x + Way.x * 320); d.by = Mm(From.y + Way.y * 320); d.tracks = 12; d.join = JOIN_NONE; d.style = StationStyle::Glass;
		r = w.Do({1, BuildStation{d}, me}, par); if (!r.ok) Why[r.message]++; else printf("beside %s, %d people\n", Big[t]->name.c_str(), Big[t]->people);
	}
	if (!r.ok) { for (auto& [m, n] : Why) printf("%d times: %s\n", n, m.c_str()); return; }
	const uint32_t id = r.id; const Vec2 m = From + Way * 160; printf("station %u at %.0f %.0f, towards %.2f %.2f\n", id, m.x, m.y, Way.x, Way.y);
	std::vector<std::pair<Vec2, Vec2>> Ends; /* Of each track: where a further one begins, and its direction. Even tracks go on at one side and odd ones at the other, as a shed is wider than the room between two tracks. */ { const auto Net = std::make_shared<Network>(*w.Net()); for (auto& [b, x] : w.Stops()->Plan()->berths) if (x.station == id) { const Edge* E = Net->GetEdge(x.edge); const Vec3 p = E->At(0), q = E->At(E->Length()); const Vec2 P{p.x, p.y}, Q{q.x, q.y}; const bool bFirst = (P - Q).Dot(Way) < 0, bOut = Ends.size() % 2; Ends.push_back({bFirst != bOut ? P : Q, bOut ? Way : Way * -1}); } }
	auto Model = [](const char* Name) { for (size_t i = 0; i < TrainModels().size(); i++) if (std::string(TrainModels()[i].name) == Name) return uint16_t(i); return uint16_t(0); };
	int trains = 0;
	for (size_t i = 0; i < Ends.size(); i++) {
		const auto [at, out] = Ends[i]; const Vec2 to = at + out * 300; Build b; b.draft.kind = Kind::Track; b.draft.ax = Mm(at.x); b.draft.ay = Mm(at.y); b.draft.bx = Mm(to.x); b.draft.by = Mm(to.y); b.draft.exact = true;
		Result x = w.Do({1, b, me}, par); if (!x.ok) { printf("track %d: %s\n", int(i), x.message.c_str()); continue; }
		RailDraft s; s.tool = RailTool::Depot; s.ax = Mm(x.end.x); s.ay = Mm(x.end.y); std::set<uint32_t> Had; for (auto& [n, y] : w.Rail()->Plan()->depots) Had.insert(n);
		if (x = w.Do({1, BuildRails{s}, me}, par); !x.ok) { printf("shed %d: %s\n", int(i), x.message.c_str()); continue; }
		uint32_t shed = 0; for (auto& [n, y] : w.Rail()->Plan()->depots) if (!Had.count(n)) shed = n;
		std::vector<uint16_t> cars; if (i % 3 == 0) cars.assign(3, Model("Breeze")); else { cars.push_back(Model(i % 3 == 1 ? "Tundra" : "Comet")); cars.insert(cars.end(), i % 3 == 1 ? 11 : 8, Model("Swift coach")); }
		const Result t = w.Do({1, TrainCommand{BuyTrain{shed, cars, 0}}, me}, par); if (!t.ok) { printf("train %d: %s\n", int(i), t.message.c_str()); continue; }
		Order o; o.target = id; o.load = Loading::FullAll; w.Do({1, TrainCommand{SetOrders{t.id, {o}}}, me}, par); trains += w.Do({1, TrainCommand{RunTrain{t.id, true}}, me}, par).ok;
	}
	for (int i = 0; i < 20 * 120; i++) w.Step(&par); // Two minutes: then they stand beside the platforms.
	SaveCard Card; Card.name = "Large station"; std::string why; const bool bSaved = WriteSave(File, Pack(*w.Freeze(), Card, me, par), why, w.Map(), par); printf("company %d, %d tracks, %d trains, %s\n", me, int(Ends.size()), trains, bSaved ? "saved" : why.c_str());
}
