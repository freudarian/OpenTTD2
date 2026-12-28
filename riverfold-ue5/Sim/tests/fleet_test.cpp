// Riverfold: checks of ships in the whole world: building at the shore, undo, saving, floods and other players.
// fleet_test PART runs one part. The parts are in main().
#include "common.h"
#include "rv/save.h"
#include <set>

static const Parallel PARALLEL = Threads;

static World NewWorld(uint32_t seed, int size)
{
	MapChoices c;
	c.seed = seed; c.width = c.depth = size; c.sea = 35;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::Unlimited] = 1;
	g.settings[Setting::Disasters] = 0;
	g.settings[Setting::FirstYear] = 1930;
	return World(g, Threads);
}
static Command DockAt(Vec2 p, int size) { StationDraft d; d.kind = StopKind::Dock; d.ax = d.bx = Mm(p.x); d.ay = d.by = Mm(p.y); d.bays = size; d.join = JOIN_NONE; return {1, BuildStation{d}}; }
static Command At(HarbourTool tool, Vec2 p) { return {1, BuildHarbour{{tool, Mm(p.x), Mm(p.y)}}}; }
static uint16_t Coaster(const World &w)
{
	for (size_t i = 0; i < ShipModels().size(); i++) if (const ShipModel &m = ShipModels()[i]; OnSale(m, w.Money()->Today().year) && m.size.draught < 40) return uint16_t(i);
	return 0;
}
static bool SameCopy(const World &w, std::string &why)
{
	auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
	if (copy && copy->Digest() != w.Digest()) why = "another game after loading";
	return copy && copy->Digest() == w.Digest();
}
/** The chart is changed bit by bit. It must be the same as a new one. */
static bool SoundChart(const World &w, std::string &why)
{
	const ChartPtr fresh = Chart::Make(w.Here(), w.land.Reach(), Threads), have = w.Fleet()->Water();
	if (*fresh == *have) return true;
	for (size_t i = 0; i < fresh->depth.size(); i++) if (fresh->depth[i] != have->depth[i] || fresh->head[i] != have->head[i]) {
		const Vec2 p = fresh->PointOf(int(i));
		why = "the chart is old at " + std::to_string(p.x) + ", " + std::to_string(p.y) + ": depth " + std::to_string(have->depth[i]) + " but " + std::to_string(fresh->depth[i]) + ", head " + std::to_string(have->head[i]) + " but " + std::to_string(fresh->head[i]);
		return false;
	}
	why = "the chart has another size";
	return false;
}

struct Line2 { bool ok = false; uint32_t from = 0, to = 0, yard = 0; Vec2 a, b, shed; std::string why; };
/** Two docks and a shipyard on the same water. */
static Line2 Connect(World &w, uint32_t seed)
{
	Line2 out;
	Random r{seed};
	const SeaPtr sea = w.Fleet()->SeaFor(ShipModels()[Coaster(w)].size);
	const int32_t reach = int32_t(w.land.Reach().x) - 300;
	int part = -1;
	auto place = [&]() { const double x = r.Below(uint32_t(2 * reach)); const double y = r.Below(uint32_t(2 * reach)); return Vec2{x - reach, y - reach}; };
	for (int k = 0; k < 40000 && !out.to; k++) {
		const Vec2 p = place();
		if (sea->Nearest(p, 200) < 0 || (out.from && (p - out.a).Length() < 700)) continue;
		const Result built = w.Do(DockAt(p, 1), Threads);
		if (!built.ok) { out.why = built.message; continue; }
		int here = -1;
		for (auto &[id, b] : w.Stops()->Plan()->berths) if (b.station == built.id) { const Mooring m = MooringAt(b, DockLength(b) / 2, 11); if (const int i = sea->Nearest(m.before, 60); i >= 0 && DockFits(*sea, b)) here = sea->part[size_t(i)]; }
		if (here < 0 || (part >= 0 && here != part)) { w.Do({1, Undo{}}, Threads); continue; }
		part = here;
		if (!out.from) { out.from = built.id; out.a = built.end.XY(); } else { out.to = built.id; out.b = built.end.XY(); }
	}
	for (int k = 0; k < 40000 && out.to && !out.yard; k++) {
		const Vec2 p = place();
		if (sea->Nearest(p, 200) < 0) continue;
		const Result built = w.Do(At(HarbourTool::Shipyard, p), Threads);
		if (!built.ok) { out.why = built.message; continue; }
		const Shipyard &y = w.Fleet()->Harbour()->yards.at(built.id);
		if (const int i = sea->Nearest(y.Gate(), 40); i < 0 || sea->part[size_t(i)] != part) { w.Do({1, Undo{}}, Threads); continue; }
		out.yard = built.id; out.shed = y.p - y.out * 10;
	}
	out.ok = out.yard != 0;
	return out;
}
static uint32_t Buy(World &w, const Line2 &l, const Parallel &parallel = PARALLEL)
{
	const Result r = w.Do({1, ShipCommand{BuyShip{l.yard, Coaster(w), NOTHING}}}, parallel);
	if (!r.ok) { std::printf("      %s\n", r.message.c_str()); return 0; }
	Order there, back;
	there.target = l.to; back.target = l.from;
	w.Do({1, ShipCommand{SetOrders{r.id, {there, back}}}}, parallel);
	w.Do({1, ShipCommand{RunTrain{r.id, true}}}, parallel);
	return r.id;
}

static void TestLine()
{
	World w = NewWorld(6, 8);
	std::string why;
	const uint64_t before = w.land.Digest();
	Line2 l = Connect(w, 5);
	Check(l.ok, "two docks and a shipyard " + l.why);
	if (!l.ok) return;
	Check(SoundChart(w, why), "the chart is right " + why);
	const Shipyard yard = w.Fleet()->Harbour()->yards.at(l.yard);
	for (double s : {4.0, 14.0, 24.0}) { const Vec2 q = yard.p + yard.out * s; Check(std::abs(w.land.Height(q.x, q.y) - (yard.z - 0.3 - 0.16 * s)) < 0.4, "the ground slopes into the water", w.land.Height(q.x, q.y) - yard.z); }
	Check(FindTarget(*w.Net(), *w.Houses(), l.shed, w.Around().get()).harbour == l.yard, "the mouse finds the shipyard");
	Check(!w.Do(Line(Kind::Road, l.shed - yard.out.Left() * 80, l.shed + yard.out.Left() * 80), Threads).ok, "no road through it");
	for (int i = 0; i < 3; i++) Check(w.Do({1, Undo{}}, Threads).ok, "undo");
	Check(w.land.Digest() == before && w.Fleet()->Harbour()->yards.empty(), "the shore is as it was");
	for (int i = 0; i < 3; i++) { const Result again = w.Do({1, Redo{}}, Threads); Check(again.ok, "and again " + again.message); }
	l.from = w.Stops()->all.begin()->first; l.to = std::next(w.Stops()->all.begin())->first; l.yard = w.Fleet()->Harbour()->yards.begin()->first;
	std::vector<uint32_t> ids;
	for (int i = 0; i < 3; i++) ids.push_back(Buy(w, l));
	Check(ids[2] != 0, "three ships are bought");
	Check(!w.Do(At(HarbourTool::Remove, l.shed), Threads).ok, "a shipyard with ships stays");
	Check(!w.Do({1, Remove{Mm(l.shed.x), Mm(l.shed.y)}}, Threads).ok, "also with the bulldozer");
	const double t = Now();
	double worst = 0;
	std::set<std::pair<uint32_t, uint32_t>> calls; // Which ship was at which dock.
	for (int i = 0; i < 60000 && calls.size() < 6; i++) { const double s = Now(); w.Step(&PARALLEL); worst = std::max(worst, Now() - s); w.changed.clear(); for (auto &[id, x] : w.Fleet()->ships) if (x.state == TrainState::AtStation) calls.insert({id, x.berth}); }
	std::printf("      a step takes %.3f ms, at most %.1f ms\n", (Now() - t) / 60000, worst);
	for (uint32_t id : ids) { const Ship &s = w.Fleet()->ships.at(id); std::printf("      %s: %.0f m\n", s.name.c_str(), double(s.travelled)); }
	Check(calls.size() == 6, "all three call at both docks", double(calls.size()));
	/* A copy right after a command goes on the same. */
	w.Do(DockAt(l.a + (l.b - l.a).Unit() * 40, 1), Threads);
	auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
	bool same = copy != nullptr;
	for (int i = 0; i < 2000 && same; i++) { w.Step(&PARALLEL); copy->Step(); if (i % 100 == 0) same = copy->Digest() == w.Digest(); }
	Check(same, "saved and loaded, it goes on the same " + why);
	Check(w.Fleet()->ships.size() == 3 && w.Stops()->all.size() >= 2, "all is there");
	/* Land under a ship. */
	const Ship *afloat = nullptr;
	for (auto &[id, s] : w.Fleet()->ships) if (w.Fleet()->Afloat(s) && s.state == TrainState::Driving) afloat = &s;
	if (afloat) {
		Sculpt s;
		s.brush = Brush::Flatten; s.x = Mm(afloat->p.x); s.y = Mm(afloat->p.y); s.radius = 80000; s.strength = 10000; s.level = 5000; s.microseconds = 50000; s.stroke = 9;
		Result r;
		for (int i = 0; i < 80; i++) r = w.Do({1, s}, Threads);
		Check(!r.ok && w.land.Water(afloat->p.x, afloat->p.y) != Terrain::NO_WATER, "no land under a ship: " + r.message);
	}
	Check(SoundChart(w, why), "the chart is still right " + why);
	/* The end of the company. */
	for (uint32_t id : ids) w.Do({1, ShipCommand{RunTrain{id, false}}}, Threads);
	const Result r = w.Do({0, EconomyCommand{CloseCompany{1}}, 0}, Threads);
	Check(r.ok && w.Fleet()->ships.empty() && w.Fleet()->Harbour()->yards.empty(), "a company goes with its ships " + r.message);
	for (int i = 0; i < 100; i++) w.Step(&PARALLEL);
	Check(SameCopy(w, why), "and the game goes on " + why);
}

static uint64_t Wilder(uint32_t seed, int times, const Parallel &parallel, bool check)
{
	World w = NewWorld(6, 8);
	const Line2 l = Connect(w, 5);
	if (!l.ok) { Check(false, "a line " + l.why); return 0; }
	w.Do({0, Settle{}, 0}, Threads);
	Random r{seed};
	std::string why;
	int bought = 0, docks = 0, yards = 0, bridges = 0, dug = 0, undone = 0, refused = 0;
	double longest = 0;
	for (int i = 0; i < times; i++) {
		const std::vector<Vec2> places{l.a, l.b, l.shed};
		const Vec2 middle = places[r.Below(3)];
		const double x = r.Below(700);
		const double y = r.Below(700);
		const Vec2 p = middle + Vec2{x - 350, y - 350};
		const uint32_t what = r.Below(100);
		const double turn = r.Below(6283) / 1000.0;
		Command c = Wild(w, r, middle, 400);
		if (std::holds_alternative<PlaceTrain>(c.what)) c.what = Undo{};
		if (what < 12) c = DockAt(p, 1 + int(what % 3));
		else if (what < 20) c = At(what % 2 ? HarbourTool::Shipyard : HarbourTool::Buoy, p);
		else if (what < 24) c = At(HarbourTool::Remove, p);
		else if (what < 32) { if (w.Fleet()->Harbour()->yards.contains(l.yard) && w.Fleet()->ships.size() < 10) bought += Buy(w, l, parallel) != 0; continue; }
		else if (what < 40 && !w.Fleet()->ships.empty()) {
			auto s = w.Fleet()->ships.begin();
			std::advance(s, r.Below(uint32_t(w.Fleet()->ships.size())));
			c.what = what % 2 ? ShipCommand{SendToDepot{s->first, false}} : ShipCommand{SellShip{s->first}};
		} else if (what < 60) {
			Sculpt s;
			s.brush = what % 4 ? Brush::Flatten : Brush::Raise; s.x = Mm(p.x); s.y = Mm(p.y); s.radius = 20000 + int32_t(r.Below(60000)); s.strength = 10000; s.level = int32_t(r.Below(12000)) - 8000; s.microseconds = 50000; s.stroke = 100 + uint32_t(i);
			c.what = s;
			for (int k = 0; k < 15; k++) w.Do(c, parallel);
		} else if (what < 70) c = Line(Kind::Road, p, p + Vec2{Cos(turn), Sin(turn)} * 400, 12, 12);
		else if (what < 78) c.what = Undo{};
		const Result done = w.Do(c, parallel);
		if (done.ok) { docks += what < 12; yards += what >= 12 && what < 20; dug += what >= 40 && what < 60; bridges += what >= 60 && what < 70; undone += std::holds_alternative<Undo>(c.what); } else refused++;
		std::unique_ptr<World> guest;
		if (check && i % 10 == 5) guest = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
		bool sound = true;
		for (int k = 0; k < 100 && sound; k++) {
			const double t = Now();
			w.Step(&parallel);
			longest = std::max(longest, Now() - t);
			if (guest && k < 20) { guest->Step(&parallel); if (guest->Digest() != w.Digest()) { sound = false; why = "a copy goes on differently after " + std::to_string(k); } }
			if (check && k % 25 == 0) for (auto &[id, s] : w.Fleet()->ships) if (w.Fleet()->Afloat(s) && w.land.Water(s.p.x, s.p.y) == Terrain::NO_WATER) { sound = false; why = s.name + " lies on land at " + std::to_string(s.p.x) + ", " + std::to_string(s.p.y); }
		}
		w.changed.clear();
		if (!check) continue;
		if (sound && i % 4 == 0) sound = Healthy(w, why) && SoundChart(w, why);
		if (!sound) { Check(false, "wild building with ships, step " + std::to_string(i) + " what " + std::to_string(what) + ": " + why); return 0; }
	}
	if (check) {
		std::printf("      %d ships, %d docks, %d shipyards and buoys, %d brushes, %d bridges, %d undone, %d refused; longest step %.1f ms\n", bought, docks, yards, dug, bridges, undone, refused, longest);
		Check(bought > 3 && docks > 0 && yards > 0 && dug > 10 && undone > 3, "wild building with ships leaves everything sound");
	}
	return w.Digest();
}

static void TestSame()
{
	constexpr uint64_t EXPECTED = 0x323522eae5169251;
	uint64_t digest[2];
	std::thread other([&] { digest[1] = Wilder(5, 100, Serial, false); });
	digest[0] = Wilder(5, 100, Threads, false);
	other.join();
	Check(digest[0] == digest[1], "one and eight threads give the same game with ships");
	std::printf("digest: 0x%016llx\n", static_cast<unsigned long long>(digest[0]));
	Check(digest[0] == EXPECTED, "a game with ships is the same as on the other computers");
}

int main(int count, char **words)
{
	struct Part { const char *name; std::function<void()> run; } parts[] = {{"line", TestLine}, {"wild1", [] { Wilder(1, 200, Threads, true); }}, {"wild2", [] { Wilder(2, 200, Threads, true); }}, {"wild3", [] { Wilder(3, 200, Threads, true); }}, {"same", TestSame}};
	for (const Part &p : parts) if (count < 2 || !std::strcmp(words[1], p.name)) p.run();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
