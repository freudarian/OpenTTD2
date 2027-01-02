// Riverfold: checks of buses and cars in a whole game: a line through a town, building around it, roundabouts, saving and undo.
// street_test PART runs one part. The parts are in main().
#include "common.h"
#include "rv/save.h"
#include "rv/survey.h"
#include "rv/tuning.h"

static const Parallel PARALLEL = Threads;

static World NewWorld(uint32_t seed, int size)
{
	MapChoices c;
	c.seed = seed; c.width = c.depth = size;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::Unlimited] = 1;
	g.settings[Setting::Disasters] = 0;
	g.settings[Setting::Breakdowns] = 0;
	g.settings[Setting::FirstYear] = 1960;
	return World(g, Threads);
}
static uint16_t BusOf(int32_t year) { for (size_t i = 0; i < RoadModels().size(); i++) if (const RoadModel &m = RoadModels()[i]; !m.tram && m.load == Cargo::People && OnSale(m, year)) return uint16_t(i); std::abort(); }
static Command Work(RoadTool tool, Vec2 p, Rule rule = Rule::Auto) { return {1, BuildRoads{{tool, Mm(p.x), Mm(p.y), rule}}}; }
static Command StopAt(Vec2 p) { StationDraft d; d.kind = StopKind::Bus; d.ax = Mm(p.x); d.ay = Mm(p.y); d.join = JOIN_NONE; return {1, BuildStation{d}}; }

/** Nobody drives through somebody else: points along each vehicle keep a distance from those of others. The first point is 0.4 m from the end, and after a crossing has grown two cars can be as close as 0.5 m. */
static bool Apart(const World &w, std::string &why)
{
	struct Dot { Vec3 p; const Mover *m; };
	const Traffic &t = *w.Roads();
	std::map<std::pair<int, int>, std::vector<Dot>> dots;
	bool fine = true;
	auto add = [&](const Mover &m) {
		double whole = 0;
		for (const Strip &x : m.way) whole += x.Length();
		if (m.speed > 0 && m.Tail() > whole) { if (fine) why = "a vehicle drives on behind the end of its way, tick " + std::to_string(w.tick); fine = false; } // A crossing grew over it while it waited there.
		for (double b = 0.4; b < m.body; b += 1.2) {
			Vec3 p;
			if (!t.Point(m, b, p)) continue;
			const int x = int(std::floor(p.x / 4)), y = int(std::floor(p.y / 4));
			for (int dx = -1; dx <= 1; dx++) for (int dy = -1; dy <= 1; dy++) if (auto l = dots.find({x + dx, y + dy}); l != dots.end()) for (const Dot &o : l->second) if (o.m != &m && std::abs(o.p.z - p.z) < 3 && (o.p.XY() - p.XY()).Length() < 1.25) {
				if (fine) why = "two vehicles touch at " + std::to_string(p.x) + ", " + std::to_string(p.y) + ", tick " + std::to_string(w.tick);
				if (fine) for (const Mover *x : {&m, o.m}) std::printf("  %s %u: head %.1f body %.1f speed %.1f shift %.1f old %d passes %u by %u, on road %u%s lane %d, strips %zu, waiting %lld\n", x->key & CAR ? "car" : "vehicle", x->key & ~CAR, x->head, x->body, x->speed, x->shift, x->old_lane, x->passes & ~CAR, x->passed_by & ~CAR, x->way.back().lane.edge, x->way.back().lane.forward ? "" : " back", x->way.back().lane.index, x->way.size(), (long long)x->waiting);
				fine = false;
			}
			dots[{x, y}].push_back({p, &m});
		}
	};
	for (auto &[id, v] : t.vehicles) add(v);
	for (auto &[id, c] : t.cars) if (std::abs(c.shift) < 0.5 || c.passes) add(c);
	return fine;
}

/** Buses between two stops in the largest town, with a depot. */
struct Bus { bool ok = false; uint32_t from = 0, to = 0, yard = 0; Vec2 a, b, shed, centre; std::string why; };
static Bus Connect(World &w)
{
	Bus out;
	const TownData *town = nullptr;
	for (auto &[id, t] : w.Cities()->list) if (!town || t.people > town->people) town = &t;
	out.centre = town->Centre();
	auto along = [&](double from, double to, const auto &command, Vec2 away, double least, Vec2 &at) {
		Result r;
		for (const EdgePtr &e : w.Net()->edges) {
			if (!e || e->kind != Kind::Road || e->Length() < 40) continue;
			const Vec2 p = e->path.At(e->Length() / 2);
			const double far = (p - out.centre).Length();
			if (far < from || far > to || (p - away).Length() < least) continue;
			for (int side : {1, -1}) {
				r = w.Do(command(p + e->path.Direction(e->Length() / 2).Left() * (5.0 * side)), Threads);
				if (r.ok) { at = p; return r; }
				out.why = r.message;
			}
		}
		return r;
	};
	Result one = along(0, 250, StopAt, {1e6, 0}, 1, out.a);
	if (!one.ok) return out;
	Result two = along(100, 600, StopAt, out.a, 350, out.b);
	if (!two.ok) return out;
	Result shed = along(0, 900, [](Vec2 p) { return Work(RoadTool::Yard, p); }, out.a, 60, out.shed);
	if (!shed.ok) return out;
	out.from = one.id; out.to = two.id; out.yard = shed.id;
	out.ok = true;
	return out;
}
static uint32_t Buy(World &w, const Bus &b, const Parallel &parallel = PARALLEL)
{
	Result r = w.Do({1, TrafficCommand{BuyRoad{b.yard, BusOf(w.Money()->Today().year)}}}, parallel);
	if (!r.ok) { std::printf("  %s\n", r.message.c_str()); return 0; }
	Order there, back;
	there.target = b.to; back.target = b.from;
	w.Do({1, TrafficCommand{SetOrders{r.id, {there, back}}}}, parallel);
	w.Do({1, TrafficCommand{RunTrain{r.id, true}}}, parallel);
	return r.id;
}
static bool Run(World &w, int steps, std::string &why, const Parallel &parallel = PARALLEL)
{
	for (int i = 0; i < steps; i++) { w.Step(&parallel); w.changed.clear(); if (i % 5 == 0 && !Apart(w, why)) return false; }
	return true;
}
static bool SameCopy(const World &w, std::string &why)
{
	auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
	if (copy && copy->Digest() != w.Digest()) why = "another game after loading";
	return copy && copy->Digest() == w.Digest();
}
static uint64_t Undone(const World &w) { return w.land.Digest() * 31 + w.Trees()->Digest() * 7 + w.Bare().Digest(); }

static void TestLine()
{
	World w = NewWorld(29, 4);
	w.Do({1, EconomyCommand{ChangeSetting{Setting::Rivals, 0}}}, Threads); // At the end the roads must be empty.
	std::string why;
	const uint64_t before = Undone(w);
	Bus b = Connect(w);
	Check(b.ok, "two stops and a depot in a town " + b.why);
	if (!b.ok) return;
	for (int i = 0; i < 3; i++) w.Do({1, Undo{}}, Threads);
	Check(Undone(w) == before && w.Roads()->Plan()->yards.empty(), "undo takes them away again");
	for (int i = 0; i < 3; i++) { const Result again = w.Do({1, Redo{}}, Threads); Check(again.ok, "and redo brings them back"); }
	b.from = w.Stops()->all.begin()->first; b.to = std::next(w.Stops()->all.begin())->first;
	Check(w.Roads()->Plan()->yards.size() == 1, "with the depot");
	b.yard = w.Roads()->Plan()->yards.begin()->first;
	const Yard yard = w.Roads()->Plan()->yards.at(b.yard);
	const Vec2 inside = yard.p.XY() + yard.in * 8;
	Check(FindTarget(*w.Net(), *w.Houses(), inside, w.Around().get()).yard == b.yard, "the mouse finds the depot");
	Check(!w.Do(Line(Kind::Road, inside - yard.in.Left() * 60, inside + yard.in.Left() * 60), Threads).ok, "no road through it");
	std::vector<uint32_t> buses;
	for (int i = 0; i < 4; i++) buses.push_back(Buy(w, b));
	Check(buses[3] != 0, "four buses are bought");
	const bool drive = Run(w, 12000, why);
	Check(drive, "they drive among the cars " + why, double(w.Roads()->cars.size()));
	double driven = 0;
	int64_t earned = 0;
	for (uint32_t id : buses) { driven += w.Roads()->vehicles.at(id).travelled; earned += w.Roads()->vehicles.at(id).earned + w.Roads()->vehicles.at(id).earned_before; }
	Check(driven > 4000, "all of them get on, in metres", driven);
	Check(earned > 0, "and earn money", double(earned) / 100);
	/* A flow is known after a whole month. */
	Check(Run(w, 3100, why), "and go on " + why);
	int blue = 0;
	for (uint32_t c : DrawMap(w, MapView::Flows, yard.p.XY() - Vec2{800, 800}, yard.p.XY() + Vec2{800, 800}, 400, 400, 1)) blue += c == KeysOf(MapView::Flows)[0].rgb;
	Check(blue > 20, "the map shows where people go", blue);
	/* A new road that cuts the road below a bus can be undone. */
	int undone = 0;
	for (int i = 0; i < 60 && undone < 5; i++) {
		if (!Run(w, 60, why)) break;
		for (uint32_t id : buses) {
			const RoadVehicle &v = w.Roads()->vehicles.at(id);
			if (v.way.empty() || v.way.back().type != Strip::Type::Lane) continue;
			const uint32_t on = v.way.back().lane.edge;
			const Edge *e = w.Net()->GetEdge(on);
			const Vec2 p = e->path.At(e->Length() / 2), side = e->path.Direction(e->Length() / 2).Left();
			if (!w.Do(Line(Kind::Road, p, p + side * 60), Threads).ok && !w.Do(Line(Kind::Road, p, p - side * 60), Threads).ok) continue;
			const bool cut = !w.Net()->GetEdge(on);
			const Vec3 was = w.Roads()->HeadOf(v);
			const Result back = w.Do({1, Undo{}}, Threads);
			if (!back.ok || !w.Net()->GetEdge(on) || (w.Roads()->HeadOf(v).XY() - was.XY()).Length() > 0.01 || !Healthy(w, why)) { Check(false, "undo of a road that joins the road of a bus " + back.message + why); break; }
			undone += cut;
		}
	}
	Check(undone >= 5, "a road that joins the road of a bus can be undone at once, and the bus stays where it is", undone);
	Check(SameCopy(w, why), "saved and loaded " + why);
	{
		auto one = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
		auto two = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
		for (int i = 0; i < 1500; i++) { one->Step(&PARALLEL); two->Step(); }
		Check(one->Digest() == two->Digest(), "both copies go on the same");
	}
	Result r = w.Do({1, Remove{Mm(inside.x), Mm(inside.y)}}, Threads);
	Check(r.ok || !r.message.empty(), "taking the depot away: " + (r.ok ? "done" : r.message));
	if (r.ok) { r = w.Do({1, Undo{}}, Threads); Check(r.ok, "and back " + r.message); }
	r = w.Do({1, DriveSide{true}}, Threads);
	Check(!r.ok, "nobody changes sides now: " + r.message);
	/* A street becomes an avenue while they drive. */
	int wide = 0, refused = 0;
	for (size_t id = 1; id < w.Net()->edges.size() && wide < 4; id++) {
		const Edge *e = w.Net()->GetEdge(uint32_t(id));
		if (!e || e->kind != Kind::Road || e->road != RoadKind::Street || (e->path.At(e->Length() / 2) - b.a).Length() > 400) continue;
		const Vec2 p = e->path.At(e->Length() / 2);
		r = w.Do({1, ChangeRoad{Mm(p.x), Mm(p.y), Mm(p.x), Mm(p.y), ChangeRoad::What::Type, int8_t(RoadKind::Avenue), true}}, Threads);
		wide += r.ok; refused += !r.ok;
		if (r.ok) Check(Run(w, 300, why), "a street becomes an avenue under them " + why);
	}
	Check(wide > 0, "streets become avenues", refused);
	r = w.Do({1, Undo{}}, Threads);
	Check(r.ok || !r.message.empty(), "back to a street: " + (r.ok ? "done" : r.message));
	Check(Run(w, 1000, why) && Healthy(w, why) && SameCopy(w, why), "everything is sound " + why);
	/* Road works. */
	w.Service()->Judge(w.Cities()->list.begin()->first, 1, 1000);
	uint32_t town = 0;
	for (auto &[id, t] : w.Cities()->list) if ((t.Centre() - b.centre).Length() < 1) town = id;
	w.Service()->Judge(town, 1, 1000);
	r = w.Do({1, TownCommand{AskTown{town, Favour::RoadWorks}}}, Threads);
	Check(r.ok && !w.Roads()->Plan()->works.empty(), "road works " + r.message, double(w.Roads()->Plan()->works.size()));
	Check(Run(w, 2000, why) && SameCopy(w, why), "and traffic goes around " + why);
	/* A copy between a new stop and the next step. */
	int stops = 0;
	for (int i = 0; i < 6; i++) {
		if (i % 2) w.Do({1, Undo{}}, Threads); else for (size_t id = 1; id < w.Net()->edges.size(); id++) {
			const Edge *e = w.Net()->GetEdge(uint32_t(id));
			if (!e || e->kind != Kind::Road || (e->path.At(e->Length() / 2) - b.a).Length() > 500) continue;
			if (w.Do(StopAt(e->path.At(e->Length() / 2)), Threads).ok) { stops++; break; }
		}
		auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
		for (int k = 0; k < 10; k++) { copy->Step(); w.Step(); }
		Check(copy->Digest() == w.Digest(), "a copy right after a command goes on the same", i);
	}
	Check(stops > 1, "with new stops", stops);
	/* The end of a company. */
	for (uint32_t id : buses) w.Do({1, TrafficCommand{RunTrain{id, false}}}, Threads);
	r = w.Do({0, EconomyCommand{CloseCompany{1}}, 0}, Threads);
	Check(r.ok && w.Roads()->vehicles.empty() && w.Roads()->Plan()->yards.empty(), "a company goes with its buses and depots " + r.message);
	Check(Run(w, 200, why) && Healthy(w, why) && SameCopy(w, why), "and the game goes on " + why);
	r = w.Do({1, DriveSide{true}, 0}, Threads);
	const bool left = Run(w, 3000, why);
	Check(r.ok && left, "now everybody can drive on the left " + r.message + why);
}

/** Two stops side by side become one, with everything that goes there. */
static void TestJoined()
{
	World w = NewWorld(29, 4);
	std::string why;
	Bus b = Connect(w);
	Check(b.ok, "two stops and a depot in a town " + b.why);
	if (!b.ok) return;
	const uint32_t first = Buy(w, b);
	Result near;
	for (const EdgePtr &e : w.Net()->edges) {
		if (!e || e->kind != Kind::Road || near.ok) continue;
		for (double at = 15; at < e->Length() - 15 && !near.ok; at += 10) for (int side : {1, -1}) if (const Vec2 p = e->path.At(at); (p - b.b).Length() < 90 && !near.ok) {
			near = w.Do(StopAt(p + e->path.Direction(at).Left() * (5.0 * side)), Threads);
			if (near.ok && !w.CannotJoin(1, b.to, near.id).empty()) { w.Do({1, Undo{}}, Threads); near.ok = false; } // Just too far away.
		}
	}
	Check(near.ok && near.id != b.to, "a third stop beside the second " + near.message);
	if (!near.ok) return;
	Bus c = b;
	c.to = near.id;
	const uint32_t second = Buy(w, c);
	w.Do({0, EconomyCommand{StartCompany{}}, 0}, Threads);
	w.Do({1, StationCommand{ShareStations{2}}, 1}, Threads);
	Result shed;
	for (const EdgePtr &e : w.Net()->edges) {
		if (!e || e->kind != Kind::Road || e->Length() < 40 || (e->path.At(e->Length() / 2) - b.centre).Length() > 900) continue;
		Command yard = Work(RoadTool::Yard, e->path.At(e->Length() / 2) + e->path.Direction(e->Length() / 2).Left() * 5);
		yard.company = 2;
		if ((shed = w.Do(yard, Threads)).ok) break;
	}
	const Result guest = w.Do({1, TrafficCommand{BuyRoad{shed.id, BusOf(w.Money()->Today().year)}}, 2}, Threads);
	Order there, back;
	there.target = c.to; back.target = c.from;
	w.Do({1, TrafficCommand{SetOrders{guest.id, {there, back}}}, 2}, Threads);
	w.Do({1, TrafficCommand{RunTrain{guest.id, true}}, 2}, Threads);
	Check(shed.ok && guest.ok && Run(w, 20000, why), "three buses drive, one of a friend " + why);

	auto join = [&](uint32_t into, uint32_t from, uint8_t company = 1) { return w.Do({1, StationCommand{JoinStations{into, from}}, company}, Threads); };
	Result r = join(b.from, b.to);
	Check(!r.ok, "stations far from each other stay two: " + r.message);
	Check(!join(b.to, near.id, 2).ok && !join(b.to, b.to).ok && !join(b.to, 9999).ok, "and those of somebody else, or of nobody");
	there.target = b.to; back.target = near.id;
	w.Do({1, TrafficCommand{SetOrders{second, {there, back}}}}, Threads);
	r = join(b.to, near.id);
	Check(!r.ok && r.message == w.CannotJoin(1, b.to, near.id), "nor when a line goes from one to the other: " + r.message);
	there.target = near.id; back.target = b.from;
	w.Do({1, TrafficCommand{SetOrders{second, {there, back}}}}, Threads);
	Check(Run(w, 3000, why), "they drive on " + why);

	auto people = [&] {
		int64_t sum = 0;
		for (auto &[id, s] : w.Stops()->all) { for (const Packet &p : s.waiting.packets) sum += p.amount; for (auto &[kind, x] : s.rated) for (const auto pile : x.piles) sum += pile; }
		for (auto &[id, v] : w.Roads()->vehicles) for (const Hold &h : v.holds) for (const Packet &p : h.load.packets) sum += p.amount;
		return sum;
	};
	const int64_t before = people(), earned = w.Stops()->all.at(b.to).earned + w.Stops()->all.at(near.id).earned;
	const std::string name = w.Stops()->all.at(b.to).name;
	const uint32_t part = w.Stops()->PartFor(near.id, 2);
	Check(part != 0, "the friend has a part of its own there");
	r = join(b.to, near.id);
	const Stations &s = *w.Stops();
	Check(r.ok && !s.all.contains(near.id) && !s.all.contains(part) && !s.Plan()->owners.contains(near.id) && s.PartFor(b.to, 2), "they become one " + r.message);
	Check(s.all.at(b.to).name == name && s.all.at(b.to).earned == earned, "with the name of the first, and the money of both");
	Check(people() <= before && people() * 10 >= before * 9, "nobody is lost who still has to travel", double(before - people()));
	bool clean = true;
	for (auto &[id, v] : w.Roads()->vehicles) for (const Order &o : w.Roads()->lists.at(v.list).orders) clean &= o.target != near.id;
	for (auto &[id, x] : s.all) for (const Packet &p : x.waiting.packets) clean &= p.goal != near.id && p.goal != part;
	Check(clean, "nothing names the other any more");
	Check(Healthy(w, why) && SameCopy(w, why), "every line and everybody goes there now, saved and loaded " + why);
	/* What each one earns from now on. A new year begins at 0 again. */
	std::map<uint32_t, int64_t> money, seen;
	for (uint32_t id : {first, second, guest.id}) seen[id] = w.Roads()->vehicles.at(id).earned;
	bool fine = true;
	for (int k = 0; k < 40 && fine; k++) {
		fine = Run(w, 500, why);
		for (auto &[id, was] : seen) { const int64_t now = w.Roads()->vehicles.at(id).earned; money[id] += std::max<int64_t>(0, now - was); was = now; }
	}
	Check(fine, "the buses go on " + why);
	for (auto &[id, sum] : money) Check(sum > 0, "and each one earns", double(sum) / 100);
	Check(Healthy(w, why) && SameCopy(w, why), "saved and loaded again " + why);
}

/** A road of another company between two streets, with a stop on it: buses and cars pay there. */
/** A bus of one company at the stops of another. */
static void TestShare()
{
	World w = NewWorld(29, 4);
	std::string why;
	Bus b = Connect(w);
	Check(b.ok, "two stops and a depot in a town " + b.why);
	if (!b.ok) return;
	w.Do({0, EconomyCommand{StartCompany{}}, 0}, Threads);
	Result shed;
	for (const EdgePtr &e : w.Net()->edges) {
		if (!e || e->kind != Kind::Road || e->Length() < 40 || (e->path.At(e->Length() / 2) - b.centre).Length() > 900) continue;
		Command c = Work(RoadTool::Yard, e->path.At(e->Length() / 2) + e->path.Direction(e->Length() / 2).Left() * 5);
		c.company = 2;
		if ((shed = w.Do(c, Threads)).ok) break;
	}
	Check(shed.ok, "the other company has a depot " + shed.message);
	const Result bus = w.Do({1, TrafficCommand{BuyRoad{shed.id, BusOf(w.Money()->Today().year)}}, 2}, Threads);
	Order there, back;
	there.target = b.to; back.target = b.from;
	Result r = w.Do({1, TrafficCommand{SetOrders{bus.id, {there, back}}}, 2}, Threads);
	Check(bus.ok && !r.ok, "it can't stop at the stops of the first one: " + r.message + bus.message);
	Check(w.Do({1, StationCommand{ShareStations{2}}, 1}, Threads).ok && w.Do({1, TrafficCommand{SetOrders{bus.id, {there, back}}}, 2}, Threads).ok, "until that one shares them");
	w.Do({1, TrafficCommand{RunTrain{bus.id, true}}, 2}, Threads);
	Check(SameCopy(w, why), "saved and loaded " + why);
	Buy(w, b);
	Check(Run(w, 24000, why), "both drive " + why);
	const RoadVehicle &v = w.Roads()->vehicles.at(bus.id);
	const uint32_t part = w.Stops()->PartFor(b.to, 2);
	Check(part && w.Stops()->all.at(part).rated.contains(Cargo::People) && v.earned + v.earned_before > 0, "the guest has passengers and earns money", double(v.earned + v.earned_before) / 100);
	Check(SameCopy(w, why), "saved and loaded " + why);
	w.Do({1, StationCommand{ShareStations{2, false}}, 1}, Threads);
	Check(SameCopy(w, why) && Run(w, 3000, why) && SameCopy(w, why), "closed again: the bus waits for other orders " + why);
	const Service &line = w.Stops()->lines.at(w.Roads()->vehicles.at(bus.id).list);
	Check(line.stops == std::vector<uint32_t>{0, 0}, "and nobody counts on it any more", double(line.stops[0]));
	w.Do({1, StationCommand{ShareStations{2}}, 1}, Threads);
	Run(w, 2000, why);
	Check(w.Do({0, EconomyCommand{CloseCompany{2}}, 0}, Threads).ok, "the second company closes");
	Check(Run(w, 200, why) && SameCopy(w, why) && w.Stops()->guests.empty(), "a company that is gone is no guest " + why);
}

static void TestToll()
{
	World w = NewWorld(29, 4);
	std::string why;
	w.Do({0, EconomyCommand{StartCompany{}}, 0}, Threads);
	const uint8_t other = w.Money()->companies.rbegin()->first;
	Check(other != 1, "a second company", other);
	const TownData *town = nullptr;
	for (auto &[id, t] : w.Cities()->list) if (!town || t.people > town->people) town = &t;
	const Vec2 centre = town->Centre();
	std::vector<Vec2> places;
	for (const EdgePtr &e : w.Net()->edges) if (e && e->kind == Kind::Road && e->Length() > 60 && (e->path.At(e->Length() / 2) - centre).Length() < 500) places.push_back(e->path.At(e->Length() / 2));
	Vec2 middle;
	bool built = false;
	for (size_t i = 0; i < places.size() && !built; i++) for (size_t k = i + 1; k < places.size() && !built; k++) {
		const double far = (places[i] - places[k]).Length();
		if (far < 130 || far > 420) continue;
		Command line = Line(Kind::Road, places[i], places[k]);
		std::get<Build>(line.what).draft.road = RoadKind::Country;
		line.player = line.company = other;
		const size_t before = w.Net()->edges.size();
		if (!w.Do(line, Threads).ok) continue;
		double longest = 0;
		for (size_t id = before; id < w.Net()->edges.size(); id++) if (const EdgePtr &e = w.Net()->edges[id]; e && e->owner == other && e->Length() > longest) { longest = e->Length(); middle = e->path.At(longest / 2); }
		built = longest > 70;
		if (!built) w.Do({other, Undo{}, other}, Threads);
	}
	Check(built, "it builds a road between two streets");
	if (!built) return;
	const ChangeRoad ask{Mm(middle.x), Mm(middle.y), Mm(middle.x), Mm(middle.y), ChangeRoad::What::Toll, 2};
	Result r = w.Do({1, ask, 1}, Threads);
	Check(!r.ok, "nobody else can ask money there: " + r.message);
	r = w.Do({other, ask, other}, Threads);
	const uint32_t road = w.Net()->Nearest(middle, 5, Kind::Road).edge;
	Check(r.ok && w.Net()->GetEdge(road)->toll == 2, "the owner asks a toll " + r.message);
	Check(w.Do({other, Undo{}, other}, Threads).ok && !w.Net()->GetEdge(road)->toll && w.Do({other, Redo{}, other}, Threads).ok && w.Net()->GetEdge(road)->toll == 2, "undo and redo");
	auto income = [&] { int64_t sum = 0; for (const Year &y : w.Money()->companies.at(other).years) sum += y.rows[int(Row::Network)]; return sum; };
	const int64_t start = income();
	Check(Run(w, 9000, why), "cars drive there " + why);
	const int64_t cars = income() - start;
	Check(cars > 0, "cars pay", double(cars) / 100);
	StationDraft bay = std::get<BuildStation>(StopAt(middle).what).draft;
	bay.bays = 1;
	auto foreign = [&](const StationDraft &d) { return PlanStation(w.Here(), w.Stops()->Plan(), 1, d, {-1e5, -1e5, 1e5, 1e5}, w.Around().get()).problem.find("another company") != std::string::npos; };
	Check(foreign(bay) && foreign(std::get<BuildStation>(StopAt(middle).what).draft), "no stop or bay on it");
	w.Do({1, EconomyCommand{ChangeSetting{Setting::StopsForAll, 1}}}, Threads);
	Check(!foreign(bay), "unless a setting allows it");
	r = w.Do(StopAt(middle), Threads);
	Check(r.ok, "a stop of the first company on it " + r.message);
	Bus b;
	b.from = r.id;
	for (Vec2 p : places) if (!b.to && (p - middle).Length() > 200) if (const Result s = w.Do(StopAt(p), Threads); s.ok) b.to = s.id;
	for (Vec2 p : places) for (int side : {1, -1}) if (!b.yard) if (const Result s = w.Do(Work(RoadTool::Yard, p + Vec2{5.0 * side, 5.0}), Threads); s.ok) b.yard = s.id;
	const uint32_t bus = b.to && b.yard ? Buy(w, b) : 0;
	Check(bus != 0, "and a bus");
	if (!bus) return;
	const int64_t then = income();
	Check(Run(w, 9000, why), "it drives " + why);
	Check(income() - then > cars / 2, "all of them pay", double(income() - then) / 100);
	Check(w.Roads()->vehicles.at(bus).cost > 0 && SameCopy(w, why), "saved and loaded " + why);
}

static void TestRing()
{
	World w = NewWorld(29, 4);
	std::string why;
	const Bus b = Connect(w);
	Check(b.ok, "two stops and a depot in a town " + b.why);
	if (!b.ok) return;
	for (int i = 0; i < 4; i++) Buy(w, b);
	Check(Run(w, 3000, why), "buses drive " + why);
	int built = 0, undone = 0;
	std::map<std::string, int> problems;
	std::vector<Vec2> crossings;
	for (const NodePtr &n : w.Net()->nodes) if (n && n->edges.size() > 2 && w.Net()->GetEdge(n->edges[0])->kind == Kind::Road) crossings.push_back(n->p.XY());
	for (Vec2 p : crossings) {
		for (auto &[id, t] : w.Cities()->list) w.Service()->Judge(id, 1, 200);
		const uint64_t before = Undone(w);
		const NetworkPtr old = w.Net();
		const Result r = w.Do({1, BuildRing{{Mm(p.x), Mm(p.y), 0, true}}}, Threads);
		if (!r.ok) { problems[r.message]++; continue; }
		built++;
		if (!Healthy(w, why)) { Check(false, "a roundabout is sound: " + why); return; }
		if (built % 2) { const Result u = w.Do({1, Undo{}}, Threads); if (u.ok) { undone++; if (Undone(w) != before || w.Net() != old) { Check(false, "undo of a roundabout"); return; } } else problems[u.message]++; }
		if (!Run(w, 200, why)) { Check(false, why); return; }
	}
	for (auto &[text, n] : problems) std::printf("  %d times: %s\n", n, text.c_str());
	Check(built > 3 && undone > 1, "crossings of real towns become roundabouts", built);
	Check(Run(w, 3000, why) && SameCopy(w, why), "with traffic on them " + why, double(w.Roads()->cars.size()));
}

/** Players who build, dig and take away while buses drive. */
static uint64_t Wilder(uint32_t seed, int times, const Parallel &parallel, bool check)
{
	World w = NewWorld(29, 4);
	const Bus b = Connect(w);
	if (!b.ok) { Check(false, "a line " + b.why); return 0; }
	w.Do({0, Settle{}, 0}, Threads); // The line stays.
	Random r{seed};
	std::string why;
	int yards = 0, bought = 0, undone = 0, rings = 0, changed = 0, points = 0;
	double longest = 0;
	for (int i = 0; i < times; i++) {
		for (auto &[id, t] : w.Cities()->list) w.Service()->Judge(id, 1, 100);
		const std::vector<Vec2> places{b.a, b.b, b.shed};
		const Vec2 middle = places[r.Below(3)];
		Command c = Wild(w, r, middle, 250);
		if (std::holds_alternative<PlaceTrain>(c.what)) c.what = Undo{};
		const uint32_t what = r.Below(100);
		const double x = r.Below(500);
		const double y = r.Below(500);
		Vec2 p = middle + Vec2{x - 250, y - 250};
		if (Hit h = w.Net()->Nearest(p, 250, Kind::Road); h.edge && r.Below(8)) p = w.Net()->GetEdge(h.edge)->path.At(h.s);
		if (what < 20) {
			RoadDraft d;
			d.tool = RoadTool(r.Below(int(RoadTool::COUNT)));
			d.rule = Rule(r.Below(int(Rule::COUNT)));
			const int32_t dx = int32_t(r.Below(12000)) - 6000;
			const int32_t dy = int32_t(r.Below(12000)) - 6000;
			d.x = Mm(p.x) + dx; d.y = Mm(p.y) + dy;
			d.houses = r.Below(2);
			c.what = BuildRoads{d};
		} else if (what < 28 && w.Roads()->Plan()->yards.contains(b.yard) && w.Roads()->vehicles.size() < 12) { bought += Buy(w, b, parallel) != 0; c.what = Undo{}; if (r.Below(2)) continue; }
		else if (what < 34 && !w.Roads()->vehicles.empty()) {
			auto v = w.Roads()->vehicles.begin();
			std::advance(v, r.Below(uint32_t(w.Roads()->vehicles.size())));
			const uint32_t how = r.Below(3);
			c.what = how == 0 ? TrafficCommand{TurnRoad{v->first}} : how == 1 ? TrafficCommand{SendToDepot{v->first, false}} : TrafficCommand{SellRoad{v->first}};
		} else if (what < 42) c.what = Undo{};
		else if (what < 52) {
			double best = 1e9;
			Vec2 at = p;
			for (const NodePtr &n : w.Net()->nodes) if (n && n->edges.size() > 2) if (double far = (n->p.XY() - p).Length(); far < best) { best = far; at = n->p.XY(); }
			c.what = BuildRing{{Mm(at.x), Mm(at.y), r.Below(2) ? 0 : int32_t(16000 + r.Below(20000)), what % 2 == 0}};
		} else if (what < 70) {
			const auto type = ChangeRoad::What(r.Below(3));
			const int32_t value = type == ChangeRoad::What::Type ? int32_t(r.Below(int(RoadKind::COUNT))) : type == ChangeRoad::What::Flow ? int32_t(r.Below(3)) - 1 : int32_t(r.Below(2));
			c.what = ChangeRoad{Mm(p.x), Mm(p.y), Mm(p.x), Mm(p.y), type, int8_t(value), r.Below(2) == 0};
		} else if (what < 73) {
			const int32_t far = int32_t(20000 + r.Below(100000));
			Clear area{Mm(p.x), Mm(p.y), Mm(p.x) + far, Mm(p.y) + far};
			area.stations = r.Below(4) == 0; area.trees = r.Below(3) == 0;
			c.what = area;
		} else if (what < 74) c.what = DriveSide{r.Below(2) == 0};
		const Result done = w.Do(c, parallel);
		if (done.ok) {
			if (auto *d = std::get_if<BuildRoads>(&c.what)) { yards += d->draft.tool == RoadTool::Yard || d->draft.tool == RoadTool::TramYard; points += d->draft.tool == RoadTool::Point; }
			undone += std::holds_alternative<Undo>(c.what); rings += std::holds_alternative<BuildRing>(c.what); changed += std::holds_alternative<ChangeRoad>(c.what);
		}
		bool sound = true;
		/* Somebody can join right after a command, before the next step. */
		std::unique_ptr<World> guest;
		if (check && i % 10 == 5) guest = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
		for (int k = 0; k < 100 && sound; k++) { const double t = Now(); w.Step(&parallel); if (guest && k < 5) { guest->Step(&parallel); if (guest->Digest() != w.Digest()) { sound = false; why = "a copy made right after a command goes on differently"; } } longest = std::max(longest, Now() - t); if (check && k % 10 == 0) sound = Apart(w, why); }
		w.changed.clear();
		if (!check) continue;
		if (sound && !(FitsOn(*w.Roads()->Plan(), *w.Net()) && w.Roads()->Map()->net == w.Net())) { sound = false; why = "a depot without its road"; }
		if (sound && i % 4 == 0) sound = Healthy(w, why);
		if (sound && i % 20 == 0) sound = SameCopy(w, why);
		if (!sound) { Check(false, "wild building with buses, step " + std::to_string(i) + " command " + std::to_string(c.what.index()) + ": " + why); return 0; }
	}
	if (check) {
		std::printf("  %d depots, %d waypoints, %d buses, %d roundabouts, %d roads changed, %d undone, %zu cars; longest step %.1f ms\n", yards, points, bought, rings, changed, undone, w.Roads()->cars.size(), longest);
		Check(yards + points > 5 && bought > 0 && undone > 5 && changed > 5, "wild building with buses leaves everything sound", rings);
	}
	return w.Digest();
}

static void TestSame()
{
	constexpr uint64_t EXPECTED = 0xd04f5e9427bb1ee8;
	uint64_t digest[2];
	std::thread other([&] { digest[1] = Wilder(5, 150, Serial, false); });
	digest[0] = Wilder(5, 150, Threads, false);
	other.join();
	Check(digest[0] == digest[1], "one and eight threads give the same game with buses");
	std::printf("digest: 0x%016llx\n", static_cast<unsigned long long>(digest[0]));
	Check(digest[0] == EXPECTED, "a game with buses is the same as on the other computers");
}

/** In the middle of a town a depot takes the place of houses, when the player says so. */
static void TestHouses()
{
	World w = NewWorld(5, 8);
	std::string why;
	const TownData *town = nullptr;
	for (auto &[id, t] : w.Cities()->list) if (!town || t.people > town->people) town = &t;
	const Vec2 middle = town->Centre();
	int refused = 0, built = 0, important = 0;
	for (const EdgePtr &e : w.Net()->edges) {
		if (!e || e->kind != Kind::Road || e->Length() < 40 || built == 5) continue;
		const Vec2 p = e->path.At(e->Length() / 2) + e->path.Direction(e->Length() / 2).Left() * 6;
		if ((p - middle).Length() > 300) continue;
		RoadDraft d{RoadTool::Yard, Mm(p.x), Mm(p.y), Rule::Auto};
		const RoadPlan no = PlanStreets(w.Here(), w.Roads()->Map(), w.Stops()->Plan(), 1, d, w.Around().get());
		if (no.ok || no.houses.empty()) continue;
		refused++;
		Check(!w.Do({1, BuildRoads{d}}, Threads).ok, "not without asking: " + no.problem);
		d.houses = true;
		const RoadPlan yes = PlanStreets(w.Here(), w.Roads()->Map(), w.Stops()->Plan(), 1, d, w.Around().get());
		if (!yes.ok) { important++; continue; }
		const size_t yards = w.Roads()->Plan()->yards.size();
		const int64_t cash = w.Money()->companies.at(1).cash;
		const Result r = w.Do({1, BuildRoads{d}}, Threads);
		if (!r.ok) { std::printf("  %s\n", r.message.c_str()); continue; }
		built++;
		bool gone = true;
		for (const BuildingPtr &b : yes.houses) gone &= !w.Homes()->Find(b->id, b->p.XY());
		Check(gone && w.Roads()->Plan()->yards.size() == yards + 1 && Healthy(w, why), "a depot in the place of houses " + why, double(yes.houses.size()));
		Check(cash - w.Money()->companies.at(1).cash == yes.cost && r.cost == yes.cost, "for the price that was shown", double(yes.cost) / 100);
		Check(w.Do({1, Undo{}}, Threads).ok && w.Roads()->Plan()->yards.size() == yards && w.Money()->companies.at(1).cash == cash, "one undo brings all of it back");
	}
	Check(built == 5, "tried in the middle of a town: refused, built", refused * 100 + built);
}

int main(int count, char **words)
{
	struct Part { const char *name; std::function<void()> run; } parts[] = {{"line", TestLine}, {"share", TestShare}, {"joined", TestJoined}, {"toll", TestToll}, {"ring", TestRing}, {"houses", TestHouses}, {"wild1", [] { Wilder(1, 300, Threads, true); }}, {"wild2", [] { Wilder(2, 300, Threads, true); }}, {"wild3", [] { Wilder(3, 300, Threads, true); }}, {"more1", [] { for (uint32_t seed = 10; seed < 12; seed++) Wilder(seed, 250, Threads, true); }}, {"more2", [] { for (uint32_t seed = 12; seed < 14; seed++) Wilder(seed, 250, Threads, true); }}, {"more3", [] { for (uint32_t seed = 14; seed < 16; seed++) Wilder(seed, 250, Threads, true); }}, {"same", TestSame}};
	for (const Part &p : parts) if (count < 2 || !std::strcmp(words[1], p.name)) p.run();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
