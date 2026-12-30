// Riverfold: makes the saved game that a new version has to be able to open, with something of everything in it.
// rv_rich file=version7.save script=../Scripted/long-winter.txt seed=6 size=8 years=12 from=1975 rivals=8 sea=45
// It stops as soon as there are some vehicles of every kind.
// Run it before the number of the saves goes up, and put the file in tests/data: save_test plays on in it.
#include "../tests/common.h"
#include "rv/rival.h"
#include "rv/save.h"
#include <cstring>
#include <fstream>

static std::string Given(int count, char **args, const char *name, const char *otherwise)
{
	const size_t n = std::strlen(name);
	for (int i = 1; i < count; i++) if (!std::strncmp(args[i], name, n) && args[i][n] == '=') return args[i] + n + 1;
	return otherwise;
}

/** Two groups, one inside the other, with a colour, for what one company has the most of. */
template <class Wrap, class All> static void Groups(World &w, const char *what, const All &all)
{
	std::map<uint8_t, std::vector<uint32_t>> owned;
	for (auto &[id, v] : all) owned[v.company].push_back(id);
	uint8_t who = 0;
	size_t most = 0;
	for (auto &[id, list] : owned) if (list.size() > most) { most = list.size(); who = id; }
	Check(most > 0, std::string("there are ") + what, double(all.size()));
	if (!most) return;
	auto give = [&](auto c) { const Result r = w.Do({who, Wrap{std::move(c)}, who}, Threads); Check(r.ok, std::string("groups of ") + what + " " + r.message); return r.id; };
	const uint32_t outer = give(MakeGroup{std::string("All ") + what, 0}), inner = give(MakeGroup{"The best", outer});
	give(ChangeGroup{inner, "The very best", false, 3});
	for (size_t i = 0; i < std::min<size_t>(3, owned[who].size()); i++) give(JoinGroup{owned[who][i], i ? inner : outer});
}

/** Rivals seldom start with ships and aircraft on a small map, so the player does. */
static void Boats(World &w)
{
	Random r{5};
	uint16_t model = 0;
	for (size_t i = 0; i < ShipModels().size(); i++) if (OnSale(ShipModels()[i], w.Money()->Today().year) && ShipModels()[i].size.draught < 40) { model = uint16_t(i); break; }
	const SeaPtr sea = w.Fleet()->SeaFor(ShipModels()[model].size);
	const int32_t reach = int32_t(w.land.Reach().x) - 300;
	auto place = [&] { const double x = r.Below(uint32_t(2 * reach)); const double y = r.Below(uint32_t(2 * reach)); return Vec2{x - reach, y - reach}; };
	int part = -1;
	std::vector<Order> way;
	Vec2 first;
	for (int k = 0; k < 40000 && way.size() < 2; k++) {
		const Vec2 p = place();
		if (sea->Nearest(p, 200) < 0 || (!way.empty() && (p - first).Length() < 700)) continue;
		StationDraft d;
		d.kind = StopKind::Dock; d.ax = d.bx = Mm(p.x); d.ay = d.by = Mm(p.y); d.bays = 1; d.join = JOIN_NONE;
		const Result built = w.Do({1, BuildStation{d}}, Threads);
		if (!built.ok) continue;
		int here = -1;
		for (auto &[id, b] : w.Stops()->Plan()->berths) if (b.station == built.id) if (const int i = sea->Nearest(MooringAt(b, DockLength(b) / 2, 11).before, 60); i >= 0 && DockFits(*sea, b)) here = sea->part[size_t(i)];
		if (here < 0 || (part >= 0 && here != part)) { w.Do({1, Undo{}}, Threads); continue; }
		part = here; first = p;
		way.emplace_back().target = built.id;
	}
	uint32_t yard = 0;
	for (int k = 0; k < 40000 && way.size() == 2 && !yard; k++) {
		const Vec2 p = place();
		if (sea->Nearest(p, 200) < 0) continue;
		const Result built = w.Do({1, BuildHarbour{{HarbourTool::Shipyard, Mm(p.x), Mm(p.y)}}}, Threads);
		if (!built.ok) continue;
		if (const int i = sea->Nearest(w.Fleet()->Harbour()->yards.at(built.id).Gate(), 40); i < 0 || sea->part[size_t(i)] != part) { w.Do({1, Undo{}}, Threads); continue; }
		yard = built.id;
	}
	Check(yard != 0, "two docks and a shipyard");
	for (int i = 0; yard && i < 3; i++) {
		const Result ship = w.Do({1, ShipCommand{BuyShip{yard, model, NOTHING}}}, Threads);
		Check(ship.ok && w.Do({1, ShipCommand{SetOrders{ship.id, way}}}, Threads).ok && w.Do({1, ShipCommand{RunTrain{ship.id, true}}}, Threads).ok, "a ship " + ship.message);
	}
}

static void Flyers(World &w)
{
	Random r{8};
	std::vector<Vec2> towns;
	for (auto &[id, t] : w.Cities()->list) towns.push_back(t.Centre());
	std::vector<Order> way;
	uint32_t slab = 0;
	Vec2 first;
	for (int k = 0; k < 9000 && way.size() < 2; k++) {
		const Vec2 town = towns[r.Below(uint32_t(towns.size()))];
		const double turn = r.Below(6283) / 1000.0;
		const double to = r.Below(6283) / 1000.0;
		const Vec2 p = town + Vec2{Cos(to), Sin(to)} * (500.0 + r.Below(1500));
		if (!way.empty() && (p - first).Length() < 3000) continue;
		StationDraft d;
		d.kind = StopKind::Air; d.bays = 2; d.ax = Mm(p.x); d.ay = Mm(p.y); d.dx = Mm(p.x + Cos(turn) * 100); d.dy = Mm(p.y + Sin(turn) * 100); d.has_dir = true; d.join = JOIN_NONE;
		const Result built = w.Do({1, BuildStation{d}}, Threads);
		if (!built.ok) continue;
		for (auto &[id, s] : w.Stops()->Plan()->slabs) if (s.station == built.id) slab = id;
		first = p;
		way.emplace_back().target = built.id;
	}
	Check(way.size() == 2, "two airports");
	if (way.size() < 2) return;
	uint16_t model = 0;
	for (size_t i = 0; i < PlaneModels().size(); i++) if (const PlaneModel &m = PlaneModels()[i]; OnSale(m, w.Money()->Today().year) && !m.Rises() && m.runway <= w.Stops()->Plan()->slabs.at(slab).field.length) model = uint16_t(i);
	for (int i = 0; i < 3; i++) {
		const Result plane = w.Do({1, PlaneCommand{BuyPlane{slab, model}}}, Threads);
		Check(plane.ok && w.Do({1, PlaneCommand{SetOrders{plane.id, way}}}, Threads).ok && w.Do({1, PlaneCommand{RunTrain{plane.id, true}}}, Threads).ok, "an aircraft " + plane.message);
	}
}

int main(int count, char **args)
{
	std::setvbuf(stdout, nullptr, _IONBF, 0); // Not _IOLBF: with size 0 Windows ends the program.
	auto number = [&](const char *name, const char *otherwise) { return std::atoi(Given(count, args, name, otherwise).c_str()); };
	MapChoices c;
	c.seed = uint32_t(number("seed", "6")); c.width = c.depth = number("size", "8"); c.first_year = number("from", "1975"); c.sea = uint8_t(number("sea", "45"));
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::FirstYear] = c.first_year;
	g.settings[Setting::Rivals] = number("rivals", "8"); g.settings[Setting::RivalMonths] = 1; g.settings[Setting::RivalSkill] = 2; g.settings[Setting::Unlimited] = 1; g.settings[Setting::Creative] = 1;
	World w(g, Threads);
	const Parallel threads = Threads;
	const double began = Now();
	Boats(w);
	Flyers(w);
	for (int year = 0; year < number("years", "12"); year++) {
		for (int i = 0; i < 12 * World::MONTH; i++) w.Step(&threads);
		std::printf("  %d: %zu trains, %zu on the road, %zu ships, %zu aircraft, %.0f s\n", c.first_year + year, w.Rail()->trains.size(), w.Roads()->vehicles.size(), w.Fleet()->ships.size(), w.Air()->planes.size(), (Now() - began) / 1000);
		if (!w.Rail()->trains.empty() && w.Roads()->vehicles.size() > 20 && !w.Fleet()->ships.empty() && w.Air()->planes.size() > 1) break;
	}
	Groups<TrainCommand>(w, "trains", w.Rail()->trains);
	Groups<TrafficCommand>(w, "road vehicles", w.Roads()->vehicles);
	Groups<ShipCommand>(w, "ships", w.Fleet()->ships);
	Groups<PlaneCommand>(w, "aircraft", w.Air()->planes);

	/* Signs, drawings that were kept, and a story. */
	for (int i = 0; i < 3; i++) Check(w.Do({1, PutSign{0, Mm(100.0 * i), Mm(50), "Sign " + std::to_string(i), i == 2, uint8_t(i * 2)}}, Threads).ok, "a sign");
	KeepDrafts keep;
	keep.name = "For later";
	keep.drafts = {std::get<Build>(Line(Kind::Road, {0, 0}, {200, 40}).what).draft, std::get<Build>(Line(Kind::Track, {0, 60}, {300, 60}).what).draft};
	Check(w.Do({1, keep}, Threads).ok, "drawings are kept");
	std::ifstream file(Given(count, args, "script", "../Scripted/long-winter.txt"), std::ios::binary);
	PutScript put;
	for (std::string line; std::getline(file, line);) put.lines.push_back(line);
	const Result story = w.Do({1, ScriptCommand{put}}, Threads);
	Check(story.ok, "a story " + story.message);
	for (int i = 0; i < World::MONTH; i++) w.Step(&threads);

	std::string why;
	Check(Healthy(w, why), "the world is sound " + why);
	const std::vector<uint8_t> bytes = Pack(*w.Freeze(), {}, 1, Threads);
	const auto again = Unpack(bytes, Threads, why, {}, w.Map());
	Check(again && again->Digest() == w.Digest(), "it opens again " + why, double(bytes.size()) / 1e6);
	std::ofstream(Given(count, args, "file", "rich.save"), std::ios::binary).write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
	std::printf("%d failed\n", failures);
	return failures != 0;
}
