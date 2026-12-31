// Riverfold: makes saved games of what seldom happens, for the check "scenes" of the game (RvChecks.cpp, Scripts/dev.sh checks scenes).
// rv_scenes FOLDER [NAME]
// Each game is saved some seconds before it happens, so that the game shows it. FOLDER/scenes.txt has a line for each picture:
//     saved game, what happens, x, y, direction of the camera, metres to it, its slope, and the most seconds until it has happened.
// What happens is one of the words of rv::Happened (rv/scene.h): the game asks the same question.
#include "../tests/common.h"
#include "rv/save.h"
#include "rv/scene.h"
#include <fstream>

static std::string folder, list;
static void Write(const std::string &name, const std::vector<uint8_t> &bytes) { std::ofstream(folder + "/" + name + ".riverfold", std::ios::binary).write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size())); }
static std::vector<uint8_t> Packed(const World &w) { return Pack(*w.Freeze(), {}, 1, Threads); }
static void Picture(const std::string &name, const char *what, Vec2 p, double turn, double far, double slope, double seconds)
{
	char line[200];
	std::snprintf(line, sizeof line, "%s %s %.1f %.1f %.0f %.0f %.0f %.0f\n", name.c_str(), what, p.x, p.y, turn, far, slope, seconds);
	list += line;
}
static World Begin(uint32_t seed, Climate climate, int year, int size = 8)
{
	MapChoices c;
	c.seed = seed; c.width = c.depth = size; c.climate = climate; c.first_year = year;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::FirstYear] = year; g.settings[Setting::Rivals] = 0; g.settings[Setting::Disasters] = 0; g.settings[Setting::Unlimited] = 1;
	return World(g, Threads);
}
/** Goes on until it happens, and saves the world as it was a while before. Where: the place, once it has happened. */
static void Record(const std::string &name, const char *what, World &w, int most, const std::function<Vec2()> &where, double turn, double far, double slope)
{
	constexpr int EVERY = 400; // 20 seconds.
	const Parallel threads = Threads;
	std::vector<uint8_t> before, last = Packed(w);
	int from = 0, tick = 0;
	Vec2 p;
	for (; tick < most; tick++) {
		p = where();
		if (Happened(w, what, p)) break;
		if (tick % EVERY == 0 && tick) { before = std::move(last); last = Packed(w); from = tick - EVERY; }
		w.Step(&threads);
		w.changed.clear();
	}
	if (before.empty()) before = std::move(last);
	std::string why;
	const auto again = Unpack(before, Threads, why, {}, w.Map());
	Check(tick < most && again && !Happened(*again, what, p), name + ": it is saved before it happens " + why, (tick - from) * World::STEP);
	if (!again) return;
	for (int i = from; i < tick; i++) again->Step(&threads);
	Check(Happened(*again, what, p), name + ": and it happens again after that");
	Write(name, before);
	Picture(name, what, p, turn, far, slope, (tick - from) * World::STEP + 15);
}

static void Land(const std::string &name, Climate climate, std::initializer_list<Works> works)
{
	World w = Begin(6, climate, 1960);
	const TownData *town = nullptr;
	for (auto &[id, t] : w.Cities()->list) if (!town || t.people > town->people) town = &t;
	Check(town != nullptr, name + ": a town");
	if (!town) return;
	Write(name, Packed(w));
	Picture(name, "homes", town->Centre(), -60, 420, -28, 5);
	int found = 0;
	for (Works kind : works) for (auto &[id, i] : w.Money()->industries) if (i.kind == kind) { Picture(name, "works", i.site->Middle(), -40, 260, -26, 5); found++; break; }
	Check(found > 0, name + ": industries that are only there", found);
}

/** A hole behind a beach, and then the bank between them goes: as in canal_test. */
static void Water()
{
	World w = Begin(5, Climate::Mild, 1960);
	Random r{4};
	auto low = [&](Vec2 p, double least, double most) { const double h = w.land.Height(p.x, p.y); return h > least && h < most; };
	auto dry = [&](Vec2 p) { for (int i = 0; i < 81; i++) if (w.land.Water(p.x + (i % 9 - 4) * 10, p.y + (i / 9 - 4) * 10) != Terrain::NO_WATER) return false; return true; };
	Vec2 p, sea;
	bool found = false;
	for (int k = 0; k < 400000 && !found; k++) {
		const double x = r.Below(7601) - 3800.0;
		const double y = r.Below(7601) - 3800.0;
		const double turn = r.Below(6283) / 1000.0;
		p = {x, y}; sea = p + Vec2{Cos(turn), Sin(turn)} * 70;
		found = low(p, 1, 4) && w.land.Height(sea.x, sea.y) < -0.5 && dry(p) && w.Net()->Near(x - 90, y - 90, x + 90, y + 90).empty();
	}
	Check(found, "flood: a coast");
	if (!found) return;
	uint32_t stroke = 0;
	auto dig = [&](Vec2 at, int radius) { stroke++; Result last; for (int i = 0; i < 60; i++) last = w.Do({1, Sculpt{Brush::Flatten, Mm(at.x), Mm(at.y), radius * 1000, 10000, 50000, -2000, stroke}}, Threads); return last; };
	Check(dig(p, 25).ok, "flood: a hole");
	dig(p + (sea - p) * 0.6, 30);
	Check(!w.Floods().fronts.empty(), "flood: the water comes");
	Record("scene-flood", "water", w, 4000, [&] { return p; }, std::atan2(sea.y - p.y, sea.x - p.x) * 57.3, 170, -32);
}

/** Large jets at small airports, with the real risk. */
static void Crash()
{
	World w = Begin(8, Climate::Mild, 1970);
	w.Do({1, EconomyCommand{ChangeSetting{Setting::AirAccidents, 2}}}, Threads);
	Random r{8};
	std::vector<Order> way;
	uint32_t slab = 0;
	Vec2 first;
	const int32_t reach = int32_t(w.land.Reach().x) - 500;
	for (int k = 0; k < 20000 && way.size() < 2; k++) {
		const double x = r.Below(uint32_t(2 * reach)), y = r.Below(uint32_t(2 * reach)), turn = r.Below(6283) / 1000.0;
		const Vec2 p{x - reach, y - reach};
		if (!way.empty() && (p - first).Length() < 3000) continue;
		StationDraft d;
		d.kind = StopKind::Air; d.bays = 2; d.ax = Mm(p.x); d.ay = Mm(p.y); d.dx = Mm(p.x + Cos(turn) * 100); d.dy = Mm(p.y + Sin(turn) * 100); d.has_dir = true; d.join = JOIN_NONE;
		const Result built = w.Do({1, BuildStation{d}}, Threads);
		if (!built.ok) continue;
		for (auto &[id, s] : w.Stops()->Plan()->slabs) if (s.station == built.id) slab = id;
		first = p;
		way.emplace_back().target = built.id;
	}
	Check(way.size() == 2, "crash: two airports");
	if (way.size() < 2) return;
	uint16_t swan = 0;
	for (size_t i = 0; i < PlaneModels().size(); i++) if (!std::strcmp(PlaneModels()[i].name, "Swan")) swan = uint16_t(i);
	for (int i = 0; i < 4; i++) {
		const Result plane = w.Do({1, PlaneCommand{BuyPlane{slab, swan}}}, Threads);
		Check(plane.ok && w.Do({1, PlaneCommand{SetOrders{plane.id, way}}}, Threads).ok && w.Do({1, PlaneCommand{RunTrain{plane.id, true}}}, Threads).ok, "crash: an aircraft " + plane.message);
	}
	Record("scene-crash", "wreck", w, 60000, [&] { return w.Air()->wrecks.empty() ? first : w.Air()->wrecks.back().p.XY(); }, 30, 260, -24);
}

/** Two bus lines in one town that meet at one stop: people change there. */
static void Change()
{
	World w = Begin(23, Climate::Mild, 1960);
	const TownData *t = nullptr;
	for (auto &[id, o] : w.Cities()->list) if (!t || o.people > t->people) t = &o;
	if (!t) { Check(false, "change: a town"); return; }
	const Vec2 centre = t->Centre();
	const double wide = t->Radius();
	std::vector<uint32_t> stops;
	std::vector<Vec2> at;
	uint32_t yard = 0;
	for (int k = 0; k < 4000 && (stops.size() < 3 || !yard); k++) {
		const double far = wide * 0.8 * std::sqrt(Hash01(k, 1, 5)), a = 6.28 * Hash01(k, 2, 5);
		const Hit h = w.Net()->Nearest(centre + Vec2{Cos(a), Sin(a)} * far, 40, Kind::Road);
		if (!h.edge) continue;
		const Vec2 p = w.Net()->GetEdge(h.edge)->path.At(h.s);
		bool free = true;
		for (Vec2 q : at) free &= (q - p).Length() > 250;
		if (!free) continue;
		if (stops.size() < 3) {
			StationDraft d; d.kind = StopKind::Bus; d.ax = Mm(p.x); d.ay = Mm(p.y); d.join = JOIN_NONE;
			if (const Result built = w.Do({1, BuildStation{d}}, Threads); built.ok) { stops.push_back(built.id); at.push_back(p); }
		} else if (const Result built = w.Do({1, BuildRoads{{RoadTool::Yard, Mm(p.x), Mm(p.y), Rule::Auto, true}}}, Threads); built.ok) yard = built.id;
	}
	Check(stops.size() == 3 && yard, "change: three stops and a depot");
	if (stops.size() < 3 || !yard) return;
	uint16_t bus = 0;
	for (size_t i = 0; i < RoadModels().size(); i++) if (const RoadModel &m = RoadModels()[i]; m.load == Cargo::People && !m.tram && OnSale(m, 1960)) { bus = uint16_t(i); break; }
	for (int line = 0; line < 2; line++) for (int i = 0; i < 3; i++) {
		std::vector<Order> way(2);
		way[0].target = stops[size_t(line)]; way[1].target = stops[size_t(line) + 1];
		const Result car = w.Do({1, TrafficCommand{BuyRoad{yard, bus}}}, Threads);
		Check(car.ok && w.Do({1, TrafficCommand{SetOrders{car.id, way}}}, Threads).ok && w.Do({1, TrafficCommand{RunTrain{car.id, true}}}, Threads).ok, "change: a bus " + car.message);
	}
	Record("scene-change", "change", w, 40000, [&] { return at[1]; }, -30, 120, -26);
}

/** A lumber works fells the trees around it. */
static void Lumber()
{
	for (uint32_t seed = 1; seed < 20; seed++) {
		World w = Begin(seed, Climate::South, 1960);
		for (auto &[id, i] : w.Money()->industries) if (LikeOf(i.kind) == Works::LumberWorks) {
			const Vec2 p = i.site->Middle();
			Record("scene-lumber", "felled", w, 4 * World::MONTH, [&] { return p; }, -50, 200, -30);
			return;
		}
	}
	Check(false, "lumber: a map with a lumber works");
}

/** A town plans a great work, the goods come, and it opens. */
static void GreatOpens()
{
	World w = Begin(21, Climate::Mild, 1960);
	const TownData *t = nullptr;
	for (auto &[id, o] : w.Cities()->list) if (!t || o.people > t->people) t = &o;
	if (!t) { Check(false, "great: a town"); return; }
	const GreatWork &g = t->great;
	const Parallel threads = Threads;
	const auto month = [&] {
		w.Service()->Judge(t->id, 1, 100);
		for (int k = 0; k < World::MONTH; k++) { if (k % (World::MONTH / 4) == 0) for (uint32_t s = 0; s < 5; s++) w.Service()->Visit(t->id, s, 1, t->x + int32_t(s) * 150000, t->y, w.Money()->clock.day); w.Step(&threads); w.changed.clear(); }
	};
	for (int k = 0; k < 96 && g.state != GreatWork::State::Wished; k++) month();
	Check(g.state == GreatWork::State::Wished && w.Do({1, TownCommand{BuildGreat{t->id}}}, Threads).ok, "great: a town plans one, and gets a sponsor");
	for (size_t k = 0; k < 2; k++) if (g.kind[k] != NOTHING) w.Service()->Got(t->id, 1, g.kind[k], 1000000, w.Money()->clock.day);
	const uint32_t id = g.building;
	const Vec2 middle = g.Middle();
	const auto now = [&] { return w.Cities()->buildings.Find(id, middle); };
	for (int k = 0; k < 48 && now() && now()->great < GreatStep::Roof; k++) month();
	if (!now()) { Check(false, "great: it is there"); return; }
	const Vec2 front = now()->Front();
	Record("scene-great", "opens", w, 12 * World::MONTH, [&] { return middle; }, std::atan2(-front.y, -front.x) * 57.3 + 25, 60 + 1.4 * now()->width, -24);
}

int main(int count, char **args)
{
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	if (count < 2) { std::printf("rv_scenes FOLDER [NAME]\n"); return 1; }
	folder = args[1];
	struct { const char *name; std::function<void()> make; } const all[] = {
		{"north", [] { Land("scene-north", Climate::North, {Works::PaperWorks, Works::GoldMine}); }},
		{"south", [] { Land("scene-south", Climate::South, {Works::RubberFarm, Works::GemMine, Works::FruitFarm}); }},
		{"toy", [] { Land("scene-toy", Climate::Toy, {Works::ButtonHill, Works::KiteWorks, Works::JamKitchen}); }},
		{"flood", Water}, {"crash", Crash}, {"change", Change}, {"lumber", Lumber}, {"great", GreatOpens}};
	for (const auto &s : all) if (count < 3 || !std::strcmp(args[2], s.name)) { const double began = Now(); s.make(); std::printf("  %s: %.1f s\n", s.name, (Now() - began) / 1000); }
	std::ofstream(folder + "/scenes.txt", std::ios::binary) << list;
	std::printf("%d failed\n", failures);
	return failures != 0;
}
