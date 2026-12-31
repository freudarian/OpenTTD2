// Riverfold: somebody takes things away while others are just using them: what lies under a vehicle, the station where it loads, the depot it goes to, and what a
// rival has just begun to build. After every round the world must be healthy, and a saved copy must go on in exactly the same way.
// havoc_test open FILE SEED [ROUNDS] begins with a saved game.
// With EACH=1 it looks after each action. havoc_test CLIMATE SIZE SEED [ROUNDS] plays one game, havoc_test wild1 to wild8 the ones for every test, and WHY=1 tells each action.
#include "common.h"
#include "rv/save.h"
#include "rv/survey.h"
#include <array>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <set>

namespace {

struct Havoc {
	std::unique_ptr<World> made;
	World &w;
	Random r;
	std::vector<uint8_t> companies;
	std::map<std::string, std::pair<int, int>> tally; ///< Asked, and done.
	std::string last;
	const bool tells = std::getenv("WHY") != nullptr;
	const bool each = std::getenv("EACH") != nullptr; ///< To find the action behind a fault.

	static NewGame Begin(Climate climate, int size, uint32_t seed)
	{
		MapChoices c;
		c.seed = seed; c.width = c.depth = size; c.climate = climate; c.first_year = 1965;
		c.sea = uint8_t(20 + seed % 3 * 15); c.rivers = seed % 2 ? Amount::Many : Amount::Normal;
		NewGame g;
		g.map = MapPlan::Make(c, Threads);
		g.settings[Setting::FirstYear] = 1965;
		g.settings[Setting::Rivals] = size < 4 ? 2 : size < 16 ? 4 : 6;
		g.settings[Setting::RivalMonths] = 1; g.settings[Setting::RivalSkill] = 2;
		g.settings[Setting::RivalNature] = seed % 4 == 0 ? 0 : int(seed % 4) + 3; // Mixed, or mostly trains, ships or aircraft.
		g.settings[Setting::Unlimited] = seed % 2;
		g.settings[Setting::Disasters] = 1; g.settings[Setting::Breakdowns] = 2;
		return g;
	}
	static std::unique_ptr<World> Open(const char *path)
	{
		std::ifstream in(path, std::ios::binary);
		const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
		std::string why;
		auto w = Unpack(bytes, Threads, why);
		if (!w) { std::printf("%s: %s\n", path, why.c_str()); std::exit(1); }
		return w;
	}
	Havoc(const char *path, uint32_t seed) : made(Open(path)), w(*made) { this->r.state = seed * 7919 + 13; }
	Havoc(Climate climate, int size, uint32_t seed) : made(std::make_unique<World>(Begin(climate, size, seed), Threads)), w(*made) { this->r.state = seed * 7919 + 13; }

	void Run(World &world, int steps) { const Parallel p = Threads; for (int i = 0; i < steps; i++) { world.Step(&p); world.changed.clear(); } }
	uint32_t Below(size_t n) { return this->r.Below(uint32_t(std::max<size_t>(n, 1))); }
	template <class Map> auto Any(const Map &all) { auto i = all.begin(); if (!all.empty()) std::advance(i, this->Below(all.size())); return i; }

	Result Do(const char *what, Command c)
	{
		if (this->tells) { std::printf("%lld %s by %d\n", (long long)this->w.tick, what, c.company); std::fflush(stdout); }
		this->last = what;
		auto &[asked, done] = this->tally[what];
		asked++;
		const Result res = this->w.Do(c, Threads);
		if (!res.ok && this->tells) std::printf("   %s\n", res.message.c_str());
		done += res.ok;
		this->w.changed.clear();
		return res;
	}
	template <class What> Result Do(const char *name, uint8_t company, What what)
	{
		if constexpr (requires { what.ax; what.by; }) if (this->tells) std::printf("  from %.1f, %.1f to %.1f, %.1f\n", what.ax / 1000.0, what.ay / 1000.0, what.bx / 1000.0, what.by / 1000.0);
		if constexpr (requires { what.x; what.y; }) if (this->tells) std::printf("  at %.1f, %.1f\n", what.x / 1000.0, what.y / 1000.0);
		if constexpr (std::is_same_v<What, ChangeRoad>) if (this->tells) std::printf("  change %d to %d\n", int(what.what), what.value);
		 return this->Do(name, Command{3, std::move(what), company});
	}

	/** A place where something is going on, and whose it is. */
	bool Spot(Vec2 &p, uint8_t &who, const char *&name)
	{
		const World &w = this->w;
		const Layout &l = *w.Stops()->Plan();
		switch (this->Below(11)) {
			case 0: case 1: case 2: {
				const Vec2 half = w.Map()->Half();
				const std::vector<Dot> dots = DotsOn(w, half * -1, half);
				if (dots.empty()) return false;
				const Dot &d = dots[this->Below(dots.size())];
				p = d.p.XY(); who = d.company; name = "under a vehicle";
				if (this->Below(2)) { p = p + Vec2{double(this->Below(80)) - 40, double(this->Below(80)) - 40}; name = "near a vehicle"; }
				return true;
			}
			case 3: case 4: { if (l.slabs.empty()) return false; const Slab &s = this->Any(l.slabs)->second; p = s.At(s.Length() * this->Below(100) / 100.0).XY(); auto o = l.owners.find(s.station); who = o == l.owners.end() ? 0 : o->second; name = s.field.size ? "airport" : s.dock ? "dock" : s.bays ? "bays" : "platform"; return true; }
			case 5: { if (l.berths.empty()) return false; const Berth &b = this->Any(l.berths)->second; if (b.line.empty()) return false; p = b.line[b.line.size() / 2]; auto o = l.owners.find(b.station); who = o == l.owners.end() ? 0 : o->second; name = "stop"; return true; }
			case 6: { const auto &all = w.Rail()->Plan()->depots; if (all.empty()) return false; const Depot &d = this->Any(all)->second; p = d.p.XY() + d.in * 6; who = d.company; name = "depot of trains"; return true; }
			case 7: { const auto &all = w.Roads()->Plan()->yards; if (all.empty()) return false; const Yard &d = this->Any(all)->second; p = d.p.XY() + d.in * 6; who = d.company; name = "depot at a road"; return true; }
			case 8: { const auto &all = w.Fleet()->Harbour()->yards; if (all.empty()) return false; const Shipyard &d = this->Any(all)->second; p = d.p; who = d.company; name = "shipyard"; return true; }
			default: {
				/* What a rival plans or has just built. */
				if (w.Others().all.empty()) return false;
				const Rival &x = this->Any(w.Others().all)->second;
				who = x.company; name = "plan of a rival";
				if (!x.drafts.empty() && this->Below(2)) { const Draft &d = x.drafts[this->Below(x.drafts.size())]; p = {(d.ax + d.bx) / 2000.0, (d.ay + d.by) / 2000.0}; if (this->Below(2)) p = {d.ax / 1000.0, d.ay / 1000.0}; return true; }
				p = x.plan.at[this->Below(2)];
				if (this->Below(3) == 0 && !x.lines.empty()) p = x.lines[this->Below(x.lines.size())].at[this->Below(2)];
				return true;
			}
		}
	}
	/** Something for one vehicle, of any fleet. */
	void Vehicle()
	{
		const int which = int(this->Below(4)), what = int(this->Below(5));
		auto go = [&](const auto &units, auto sell, auto wrap) {
			if (units.empty()) return;
			const auto &u = this->Any(units)->second;
			const uint32_t id = u.id;
			const uint8_t c = u.company;
			if (what == 0) this->Do("sell", c, wrap(sell(id)));
			else if (what == 1) this->Do("to the depot", c, wrap(SendToDepot{id, this->Below(2) != 0}));
			else if (what == 2) this->Do("stop or go", c, wrap(RunTrain{id, this->Below(3) != 0}));
			else if (what == 3) this->Do("skip an order", c, wrap(SkipTo{id, -1}));
			else this->Do("orders gone", c, wrap(SetOrders{id, {}}));
		};
		if (which == 0) go(this->w.Rail()->trains, [](uint32_t id) { return SellCars{id, 0, 0}; }, [](auto c) { return TrainCommand{c}; });
		else if (which == 1) go(this->w.Roads()->vehicles, [](uint32_t id) { return SellRoad{id}; }, [](auto c) { return TrafficCommand{c}; });
		else if (which == 2) go(this->w.Fleet()->ships, [](uint32_t id) { return SellShip{id}; }, [](auto c) { return ShipCommand{c}; });
		else go(this->w.Air()->planes, [](uint32_t id) { return SellPlane{id}; }, [](auto c) { return PlaneCommand{c}; });
	}
	void Act()
	{
		Vec2 p;
		uint8_t who = 1;
		const char *name = "";
		const uint32_t kind = this->Below(100);
		if (kind < 8) { this->Vehicle(); return; }
		if (kind < 16) { for (int n = int(this->Below(4)); n >= 0; n--) this->Do(kind < 13 ? "undo" : "redo", kind % 2 && !this->w.Others().all.empty() ? this->Any(this->w.Others().all)->first : 1, Undo{}); if (kind >= 13) this->Do("redo", 1, Redo{}); return; }
		if (kind == 16 && this->Below(6) == 0) {
			if (this->w.Money()->companies.size() < 3) return;
			const uint8_t gone = this->Any(this->w.Money()->companies)->first;
			if (gone == 1) return;
			if (this->Below(2)) this->Do("a company closes", 1, EconomyCommand{CloseCompany{gone}});
			else { for (int i = 0; i < 6; i++) this->w.Do({1, StoryCommand{Sandbox{Sandbox::What::Money, 0, 2000000000000}}}, Threads); this->Do("a company is bought", 1, EconomyCommand{BuyCompany{gone}}); }
			return;
		}
		if (!this->Spot(p, who, name)) return;
		if (who == 0) who = 1;
		if (this->Below(6) == 0) who = 1;
		const int32_t x = Mm(p.x), y = Mm(p.y);
		auto box = [&](double half, bool stations) { Clear c; c.ax = Mm(p.x - half); c.ay = Mm(p.y - half); c.bx = Mm(p.x + half); c.by = Mm(p.y + half); c.stations = stations; return c; };
		std::string what;
		if (kind < 45) { what = std::string("remove ") + name; this->Do(this->Keep(what), who, Remove{x, y}); }
		else if (kind < 52) { RailDraft d; d.tool = RailTool::Remove; d.ax = x; d.ay = y; this->Do("remove signal or depot", who, BuildRails{d}); }
		else if (kind < 59) this->Do("remove road depot", who, BuildRoads{{RoadTool::Remove, x, y, Rule::Auto}});
		else if (kind < 63) this->Do("remove shipyard", who, BuildHarbour{{HarbourTool::Remove, x, y}});
		else if (kind < 71) this->Do(this->Keep(std::string("clear ") + name), who, box(3 + this->Below(60), this->Below(3) != 0));
		else if (kind < 73) this->Do("clear much", who, box(100 + this->Below(300), true));
		else if (kind < 76) { RailDraft d; d.tool = this->Below(3) ? RailTool::Close : RailTool::Open; d.ax = x; d.ay = y; this->Do("close track", who, BuildRails{d}); }
		else if (kind < 80) { ChangeRail c; c.ax = c.bx = x; c.ay = c.by = y; if (this->Below(2)) { c.ax -= 200000; c.ay -= 200000; c.bx += 200000; c.by += 200000; } c.rail = Rail(this->Below(size_t(Rail::COUNT))); this->Do("other track", who, c); }
		else if (kind < 87) { ChangeRoad c; c.ax = c.bx = x; c.ay = c.by = y; c.what = ChangeRoad::What(this->Below(size_t(ChangeRoad::What::COUNT))); c.value = int8_t(int(this->Below(4)) - (c.what == ChangeRoad::What::Flow)); c.houses = this->Below(2); this->Do("other road", who, c); }
		else if (kind < 90) { Sculpt s; s.brush = this->Below(2) ? Brush::Lower : Brush::Raise; s.x = x; s.y = y; s.radius = 40000; s.microseconds = 500000; s.stroke = this->Below(1000) + 1; for (int i = 0; i < 6; i++) this->Do("dig", who, s); }
		else if (kind < 93) this->Do("other bridge", who, NewBridge{x, y, BridgeKind(this->Below(size_t(BridgeKind::COUNT)))});
		else if (kind < 96) { const Vec2 q = p + Vec2{double(this->Below(400)) - 200, double(this->Below(400)) - 200}; Command c = Line(this->Below(2) ? Kind::Road : Kind::Track, p, q); this->Do("build across", who, std::get<Build>(c.what)); }
		else if (kind < 98) this->Do("ring", who, BuildRing{{x, y, 0, this->Below(2) != 0}});
		else if (this->w.Stops()->Plan()->slabs.empty()) return;
		else if (const Slab &s = this->Any(this->w.Stops()->Plan()->slabs)->second; s.field.size) this->Do("close airport", who, PlaneCommand{CloseAirport{s.id, this->Below(3) != 0}});
	}
	const char *Keep(const std::string &s) { static std::set<std::string> all; return all.insert(s).first->c_str(); }

	void Changes(const Network &old)
	{
		for (size_t i = 0; i < this->w.Net()->edges.size(); i++) if (const Edge *a = old.GetEdge(uint32_t(i)), *b = this->w.Net()->GetEdge(uint32_t(i)); a != b) for (const Edge *e : {a, b}) if (e) { for (uint8_t k : e->bridge) std::printf("%d", k); std::printf("  %s %zu: kind %d, road %d, owner %d, from %.1f, %.1f to %.1f, %.1f\n", e == a ? "was" : "now", i, int(e->kind), int(e->road), e->owner, e->line.front().x, e->line.front().y, e->line.back().x, e->line.back().y); }
	}
	bool Sound(std::string &why)
	{
		const World &w = this->w;
		if (!Healthy(w, why)) return false;
		auto bad = [&](const char *what) { why = what; return false; };
		/* What each fleet thinks of itself is asked when a copy is opened: see Copies(). */
		if (!w.Net()->Sound()) return bad("the network is not sound");
		if (!w.Stops()->Healthy()) return bad("the stations are not healthy");
		if (!w.Others().Healthy()) return bad("the rivals are not healthy");
		if (Missed()) return bad("something was asked that is not there");
		return true;
	}
	/** A copy of the game goes on in the same way: that is how somebody joins. */
	bool Copies(std::string &why, int steps)
	{
		auto copy = Unpack(Pack(*this->w.Freeze(), {}, 1, Threads), Threads, why, {}, this->w.Map());
		if (!copy) { why = "a copy is refused: " + why; return false; }
		if (copy->Digest() != this->w.Digest()) { why = "a copy is not the same"; return false; }
		for (int k = 0; k < steps; k++) {
			const NetworkPtr old = this->w.Net();
			this->Run(this->w, 1); this->Run(*copy, 1);
			if (!this->each) continue;
			if (!this->Sound(why)) {
				why += " (at step " + std::to_string(this->w.tick) + ", without a command)";
				this->Changes(*old);
				return false;
			}
		}
		if (copy->Digest() != this->w.Digest()) { why = "a copy goes on in another way"; return false; }
		return true;
	}
};

void Play(Havoc &h, const std::string &game, uint32_t seed, int rounds);

void Play(Climate climate, int size, uint32_t seed, int rounds)
{
	const std::string game = std::string(std::array{"mild", "north", "south", "toy"}[size_t(climate)]) + " " + std::to_string(size) + " km, " + std::to_string(seed);
	Havoc h(climate, size, seed);
	std::string why;
	const int first = World::MONTH * (6 + int(seed % 5) * 9); // Railways and airports take years.
	for (int i = 0; i < first; i++) {
		const NetworkPtr old = h.w.Net();
		h.Run(h.w, 1);
		if (!h.each || old == h.w.Net() || Healthy(h.w, why)) continue;
		h.Changes(*old);
		std::printf("  before anything was taken away, at step %lld: %s\n", (long long)h.w.tick, why.c_str());
		break;
	}
	Play(h, game, seed, rounds);
}

void Play(Havoc &h, const std::string &game, uint32_t seed, int rounds)
{
	const double start = Now();
	if (seed % 3 == 0) h.w.Do({1, StoryCommand{Sandbox{Sandbox::What::RemoveAll, 0, 1}}}, Threads);
	std::string why;
	bool ok = true;
	int round = 0;
	for (; round < rounds && ok; round++) {
		for (int i = 0; i < 25 && ok; i++) { h.Act(); if (h.each && !h.Sound(why)) { ok = false; break; } const int steps = int(h.Below(3) ? h.Below(6) : h.Below(60));
			for (int k = 0; k < (h.each ? steps : 1) && ok; k++) { h.Run(h.w, h.each ? 1 : steps); if (h.each && !h.Sound(why)) { ok = false; h.last = "nothing, at step " + std::to_string(h.w.tick); } }
			 if (Missed()) { ok = false; why = "something was asked that is not there"; } }
		ok = ok && h.Sound(why) && h.Copies(why, round % 4 ? 20 : 200) && h.Sound(why);
		/* Now and then they get time to build again. */
		if (round % 6 == 5) h.Run(h.w, World::MONTH);
	}
	size_t lines = 0;
	for (auto &[id, x] : h.w.Others().all) lines += x.lines.size();
	std::printf("  %s: %zu trains, %zu on the road, %zu ships, %zu aircraft, %zu rivals with %zu lines, %.0f s\n", game.c_str(), h.w.Rail()->trains.size(), h.w.Roads()->vehicles.size(), h.w.Fleet()->ships.size(), h.w.Air()->planes.size(), h.w.Others().all.size(), lines, (Now() - start) / 1000);
	if (std::getenv("TALLY")) for (auto &[what, n] : h.tally) std::printf("    %-34s asked %d, done %d\n", what.c_str(), n.first, n.second);
	int done = 0;
	for (auto &[what, n] : h.tally) done += n.second;
	Check(ok, game + ": things go away while they are used" + (ok ? "" : ". Round " + std::to_string(round) + ", after \"" + h.last + "\": " + why), done);
}

} // namespace

int main(int count, char **args)
{
	std::setvbuf(stdout, nullptr, _IONBF, 0); // Not _IOLBF: with size 0 Windows ends the program.
	if (count > 3 && std::string(args[1]) == "open") { Havoc h(args[2], uint32_t(std::atoi(args[3]))); Play(h, std::string("saved game, ") + args[3], uint32_t(std::atoi(args[3])), count > 4 ? std::atoi(args[4]) : 30); }
	else if (count > 3) Play(Climate(std::atoi(args[1])), std::atoi(args[2]), uint32_t(std::atoi(args[3])), count > 4 ? std::atoi(args[4]) : 30);
	else for (int i = 0; i < 8; i++) if (count < 2 || std::string("wild") + std::to_string(i + 1) == args[1]) Play(Climate(i % 4), i < 4 ? 4 : 8, uint32_t(100 + i), 12);
	std::printf("%d failed\n", failures);
	return failures != 0;
}
