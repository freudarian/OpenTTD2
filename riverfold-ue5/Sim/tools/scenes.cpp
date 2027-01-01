// Riverfold: makes saved games of what seldom happens, for the check "scenes" of the game (RvChecks.cpp, Scripts/dev.sh checks scenes).
// rv_scenes FOLDER [NAME]
// Each game is saved some seconds before it happens, so that the game shows it.
#include "scene.h"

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
	if (const std::optional<Vec2> sand = Sand(w)) Picture(name, "here", *sand, -60, 150, -20, 5);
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

/** What a scene waits for while it goes on by itself, before it is worth keeping saves. */
static bool Until(World &w, int most, const std::function<bool()> &good)
{
	const Parallel threads = Threads;
	for (int i = 0; i < most; i++) { if (good()) return true; w.Step(&threads); w.changed.clear(); }
	return good();
}
static uint32_t Halt(World &w, StationDraft d, Vec2 a, int &steps)
{
	d.ax = Mm(a.x); d.ay = Mm(a.y);
	const Result r = w.Do({1, BuildStation{d}}, Threads);
	steps += r.ok;
	return r.ok ? r.id : 0;
}
static bool Serves(const World &w, uint32_t station, uint32_t works) { const auto &all = w.Stops()->all.at(station).industries; return std::find(all.begin(), all.end(), works) != all.end(); }

/** A line of trucks: a road, a stop at each end and a depot. The cargo waits already, so that nobody has to look at the work of a month first. */
struct Haul { uint32_t from = 0, to = 0; std::vector<uint32_t> trucks; };
struct End { Vec2 p; double wide = 0; uint32_t works = 0, join = JOIN_NONE; std::optional<Vec2> stop{}; }; ///< Works: its stop must serve this one. Stop: in the street there, and the new road only comes to a street at the edge of that town.
static Vec2 OnStreet(const World &w, Vec2 p) { const Hit h = w.Net()->Nearest(p, 120, Kind::Road); return h.edge ? w.Net()->GetEdge(h.edge)->path.At(h.s) : p; }
static End At(const Industry &i) { return {i.site->Middle(), double(std::max(SpecOf(i.kind).half_width, SpecOf(i.kind).half_depth)), i.id}; }
static Haul Trucks(World &w, const End &a, const End &b, Cargo cargo, int count, Unloading unload = Unloading::Accepted)
{
	Haul h;
	uint16_t model = 0xffff;
	for (size_t i = 0; i < RoadModels().size(); i++) if (const RoadModel &m = RoadModels()[i]; m.Takes(cargo) && !m.tram && OnSale(m, w.Money()->Today().year, int(w.Map()->Choices().climate))) { model = uint16_t(i); break; }
	if (model == 0xffff) return h;
	const double way = std::atan2(b.p.y - a.p.y, b.p.x - a.p.x);
	for (int k = 0; k < 49; k++) {
		static constexpr double TURNS[7] = {0, 0.6, -0.6, 1.2, -1.2, 1.9, -1.9};
		const auto side = [&](const End &e, double turn) { return e.p + Vec2{Cos(turn), Sin(turn)} * (e.wide + 30); };
		RouteWish wish;
		wish.a = side(a, way + TURNS[k % 7]); wish.b = side(b, way + 3.14159 + TURNS[k / 7]);
		if (b.stop) wish.b = OnStreet(w, wish.b);
		if (b.stop && !w.Net()->Nearest(wish.b, 1, Kind::Road).edge) continue; // No street of the town on this side.
		int steps = 0;
		const std::vector<uint32_t> road = Lay(w, wish, &steps);
		const auto along = [&](size_t i, double s) { const Edge *e = w.Net()->GetEdge(w.Net()->Nearest(i ? wish.b : wish.a, 30, Kind::Road).edge); if (!e) return wish.a; return e->path.At((e->path.At(0) - (i ? wish.b : wish.a)).Length() < 30 ? s : e->Length() - s); };
		if (!road.empty()) {
			StationDraft d; d.kind = StopKind::Truck; d.join = a.join;
			for (double s = 25; s < 200 && !h.from; s += 15) h.from = Halt(w, d, along(0, s), steps);
			d.join = b.join;
			if (b.stop) h.to = Halt(w, d, *b.stop, steps);
			for (double s = 25; s < 200 && !h.to && !b.stop; s += 15) h.to = Halt(w, d, along(1, s), steps);
			uint32_t yard = 0;
			for (double s = 90; s < 400 && !yard; s += 25) yard = Shed(w, along(0, s));
			steps += yard != 0;
			w.Step(); w.changed.clear();
			if (h.from && h.to && yard && (!a.works || Serves(w, h.from, a.works)) && (!b.works || Serves(w, h.to, b.works))) {
				Order there, back;
				there.target = h.to; there.unload = unload; back.target = h.from; back.load = Loading::FullAny;
				for (int i = 0; i < count; i++) if (const Result car = w.Do({1, TrafficCommand{BuyRoad{yard, model, cargo}}}, Threads); car.ok && w.Do({1, TrafficCommand{SetOrders{car.id, {back, there}}}}, Threads).ok && w.Do({1, TrafficCommand{RunTrain{car.id, true}}}, Threads).ok) h.trucks.push_back(car.id);
				Packet p; p.kind = cargo; p.amount = 200; p.from = a.works ? Party{Party::Type::Industry, a.works} : Party{}; p.station = h.from;
				Station &s = const_cast<Stations &>(*w.Stops()).all.at(h.from);
				p.x = s.x; p.y = s.y;
				s.rated[cargo].rating = 600;
				s.waiting.Add(std::move(p));
				return h;
			}
		}
		while (steps-- > 0) w.Do({1, Undo{}}, Threads);
		h = {};
	}
	return h;
}

/** Whether a truck with cargo comes near. */
static bool Near(const World &w, const Haul &h, Vec2 p, double far)
{
	for (uint32_t id : h.trucks) { const RoadVehicle &v = w.Roads()->vehicles.at(id); if (!v.holds.empty() && v.holds[0].load.Amount() > 0 && (w.Roads()->HeadOf(v).XY() - p).Length() < far) return true; }
	return false;
}
/** The two that stand closest to each other, one that makes it and one that takes it. */
static std::pair<const Industry *, const Industry *> Closest(const World &w, Cargo cargo, Works to, double least)
{
	std::pair<const Industry *, const Industry *> best{};
	double far = 1e9;
	for (auto &[i, a] : w.Money()->industries) if (SlotsOf(a.kind).Out(cargo) >= 0) for (auto &[j, b] : w.Money()->industries) if (b.kind == to) if (const double d = (a.site->Middle() - b.site->Middle()).Length(); d > least && d < far) { far = d; best = {&a, &b}; }
	return best;
}

/** One load for an industry that only this climate has. */
static void Bring(const std::string &name, Climate climate, Cargo cargo, Works to)
{
	for (uint32_t seed = 6; seed < 12; seed++) {
		World w = Begin(seed, climate, 1960);
		const auto [a, b] = Closest(w, cargo, to, 500);
		if (!a) continue;
		const Vec2 p = b->site->Middle();
		const Haul h = Trucks(w, At(*a), At(*b), cargo, 3);
		if (h.trucks.empty() || !Until(w, 40000, [&] { return Near(w, h, p, 600); })) continue;
		const Station &s = w.Stops()->all.at(h.to);
		Record(name, "brought", w, 8000, [&] { return p; }, std::atan2(p.y - s.y / 1000.0, p.x - s.x / 1000.0) * 57.3 + 30, 240, -30);
		return;
	}
	Check(false, name + ": a line of trucks");
}

/** A town in the snow or the desert that waits for food, and for water: the last of it comes, and later a new building begins. */
static void Hungry(const std::string &name, Climate climate)
{
	const bool dry = climate == Climate::South;
	for (uint32_t seed = 3; seed < 12; seed++) {
		World w = Begin(seed, climate, 1960);
		TownRules rules; rules.growth = 4;
		w.Do({1, TownCommand{ChangeTownRules{rules}}}, Threads);
		struct Pair { const TownData *t; const Industry *food; double far; };
		std::vector<Pair> all;
		for (auto &[id, t] : w.Cities()->list) if (!w.Cities()->Lacks(t, *w.Map(), w.Money()->clock.day).empty()) for (auto &[n, i] : w.Money()->industries) if (SlotsOf(i.kind).Out(Cargo::Food) >= 0) all.push_back({&t, &i, (t.Centre() - i.site->Middle()).Length()});
		std::sort(all.begin(), all.end(), [](const Pair &a, const Pair &b) { return a.far < b.far; });
		if (all.size() > 3) all.resize(3);
		for (const Pair &one : all) {
			const Vec2 c = one.t->Centre();
			const auto town = [&](Vec2 stop, uint32_t works) { return End{c, one.t->Radius() * 0.7, works, JOIN_NONE, OnStreet(w, stop)}; };
			std::vector<Haul> lines;
			if (dry) {
				const Industry *tower = nullptr, *spring = nullptr;
				for (auto &[n, i] : w.Money()->industries) {
					if (LikeOf(i.kind) == Works::WaterTower && i.site->Distance(c) < one.t->Radius() + 100) tower = &i;
					if (LikeOf(i.kind) == Works::Spring && (!spring || i.site->Distance(c) < spring->site->Distance(c))) spring = &i;
				}
				if (!tower || !spring) continue;
				lines.push_back(Trucks(w, At(*spring), town(tower->site->Middle(), tower->id), Cargo::Water, 3));
				if (lines[0].trucks.empty()) continue;
			}
			lines.push_back(Trucks(w, At(*one.food), town(c + (one.food->site->Middle() - c).Unit() * 40, 0), Cargo::Food, 3));
			if (lines.back().trucks.empty()) continue;
			const auto lacks = [&] { return w.Cities()->Lacks(*one.t, *w.Map(), w.Money()->clock.day); };
			const auto last_one = [&] { const std::vector<Cargo> now = lacks(); return now.size() == 1 && Near(w, lines[now[0] == Cargo::Food ? lines.size() - 1 : 0], c, std::min(900.0, one.far * 0.6)); }; // On its way, no longer loading.
			if (!Until(w, 40000, last_one)) continue;
			Record(name + "-food", "fed", w, 12000, [&] { return c; }, -60, 380, -30);
			uint32_t last = 0;
			const auto homes = [&](const std::function<void(const Building &)> &each) { const double r = one.t->Radius() + 400; for (const BuildingPtr &b : w.Homes()->Near(c - Vec2{r, r}, c + Vec2{r, r})) each(*b); };
			homes([&](const Building &b) { last = std::max(last, b.id); });
			w.Do({1, EconomyCommand{ChangeSetting{Setting::Councils, 0}}}, Threads);
			w.Do({1, TownCommand{AskTown{one.t->id, Favour::NewBuildings}}}, Threads); // One line of trucks alone may bring no house in a whole year.
			Record(name + "-grows", "builds", w, 12 * World::MONTH, [&] { Vec2 p = c; homes([&](const Building &b) { if (b.id > last && b.town == one.t->id) p = b.p.XY(); }); return p; }, -60, 120, -26);
			return;
		}
	}
	Check(false, name + ": a town that waits for food");
}

/** Trucks bring coal to a station, and a train takes it on: the trucks have their share. */
static void HandOver()
{
	for (uint32_t seed = 6; seed < 30; seed++) {
		World w = Begin(seed, Climate::Mild, 1960);
		const auto [a, b] = Closest(w, Cargo::Coal, Works::PowerStation, 2500);
		if (!a) continue;
		const Vec2 from = a->site->Middle(), to = b->site->Middle(), way = (to - from).Unit();
		uint16_t engine = 0xffff, wagon = 0xffff;
		for (size_t i = 0; i < TrainModels().size(); i++) if (const TrainModel &m = TrainModels()[i]; OnSale(m, 1960)) { if (m.power > 0 && engine == 0xffff && m.needs == Rail::Plain) engine = uint16_t(i); if (!m.power && m.load == Cargo::Coal) wagon = uint16_t(i); }
		for (int k = 0; k < 70; k++) {
			int steps = 0;
			const Vec2 first = from + way * (700.0 + 100 * (k % 5)) + way.Left() * (100.0 * (k / 5 % 7 - 3)), last = to - way * (220.0 + 60 * (k / 35)) + way.Left() * (k % 2 ? 130 : -130);
			StationDraft d;
			d.tracks = 1; d.join = JOIN_NONE;
			const auto station = [&](Vec2 p) { d.bx = Mm(p.x + way.x * 130); d.by = Mm(p.y + way.y * 130); return Halt(w, d, p, steps); };
			const uint32_t one = station(first), two = one ? station(last) : 0;
			RouteWish wish;
			wish.kind = Kind::Track; wish.a = first + way * 130; wish.b = last; wish.leave = wish.arrive = way;
			const auto done = [&](const Command &c) { const Result r = w.Do(c, Threads); steps += r.ok; return r; };
			RailDraft shed;
			const Vec2 gate = first - way * 90;
			shed.tool = RailTool::Depot; shed.ax = Mm(gate.x); shed.ay = Mm(gate.y);
			Result depot;
			if (two && !Lay(w, wish, &steps).empty() && done(Line(Kind::Track, first, gate)).ok) depot = done({1, BuildRails{shed}});
			w.Step(); w.changed.clear();
			if (depot.ok && Serves(w, two, b->id)) {
				std::vector<uint16_t> cars{engine};
				for (int i = 0; i < 5; i++) cars.push_back(wagon);
				Order here, there;
				here.target = one; here.load = Loading::FullAny; there.target = two;
				const Result train = w.Do({1, TrainCommand{BuyTrain{w.Rail()->Plan()->depots.begin()->first, cars, 0}}}, Threads);
				if (!train.ok) std::printf("  %s\n", train.message.c_str());
				w.Do({1, TrainCommand{SetOrders{train.id, {here, there}}}}, Threads);
				const Haul h = Trucks(w, At(*a), {first + way * 65 + way.Left() * 75, -30, 0, one}, Cargo::Coal, 3, Unloading::Transfer);
				if (!h.trucks.empty() && train.ok && w.Do({1, TrainCommand{RunTrain{train.id, true}}}, Threads).ok && Until(w, 40000, [&] { return Near(w, h, first, 600); })) {
					Record("scene-handed", "handed", w, 8000, [&] { return first + way * 65; }, std::atan2(way.y, way.x) * 57.3 + 50, 190, -30);
					return;
				}
				break; // This land is not good for it.
			}
			while (steps-- > 0) w.Do({1, Undo{}}, Threads);
		}
	}
	Check(false, "handed: a line of trucks and a railway");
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
		{"flood", Water}, {"crash", Crash}, {"change", Change}, {"lumber", Lumber}, {"great", GreatOpens},
		{"snow", [] { Hungry("scene-snow", Climate::North); }}, {"desert", [] { Hungry("scene-desert", Climate::South); }}, {"handed", HandOver},
		{"paper", [] { Bring("scene-paper", Climate::North, Cargo::Wood, Works::PaperWorks); }},
		{"smelter", [] { Bring("scene-smelter", Climate::South, Cargo::CopperOre, Works::Smelter); }},
		{"kites", [] { Bring("scene-kites", Climate::Toy, Cargo::Yarn, Works::KiteWorks); }}};
	for (const auto &s : all) if (count < 3 || !std::strcmp(args[2], s.name)) { const double began = Now(); s.make(); std::printf("  %s: %.1f s\n", s.name, (Now() - began) / 1000); }
	Lists();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
