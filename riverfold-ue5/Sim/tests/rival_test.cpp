// Riverfold: checks of the computer rivals. rival_test PART runs one part.
#include "common.h"
#include "rv/survey.h"
#include "rv/route.h"
#include "rv/save.h"

static World NewWorld(uint32_t seed, int size, int rivals, int nature, int skill = 1, int year = 1950, int sea = 0)
{
	MapChoices c;
	c.rules = LandRules();
	c.seed = seed; c.width = c.depth = size; if (sea || nature == 5) c.sea = sea ? sea : 45;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::FirstYear] = year;
	g.settings[Setting::Rivals] = rivals; g.settings[Setting::RivalMonths] = 1; g.settings[Setting::RivalNature] = nature; g.settings[Setting::RivalSkill] = skill;
	return World(g, Threads);
}
struct Timing { double most = 0, sum = 0; int count = 0; };
static Timing Run(World &w, int steps)
{
	const Parallel p = Threads;
	Timing t;
	for (int i = 0; i < steps; i++) { const double from = Now(); w.Step(&p); const double took = Now() - from; t.most = std::max(t.most, took); t.sum += took; t.count++; w.changed.clear(); }
	return t;
}
static void Show(const World &w)
{
	static const char *kinds[] = {"town", "coach", "truck", "train", "ship", "air", "tram"}, *stages[] = {"rests", "looks", "checks", "saves", "first", "lays", "second", "shed", "buys", "tears"};
	for (auto &[id, r] : w.Others().all) {
		const Company &c = w.Money()->companies.at(id);
		std::printf("  %d %-24s %-28s %s part %u tries %u, cash %lldK loan %lldK, avoids %zu\n", id, c.name.c_str(), NameOf(r.nature), stages[int(r.stage)], r.part, r.tries, (long long)(c.cash / 100000), (long long)(c.loan / 100000), r.avoid.size());
		for (const RivalLine &l : r.lines) {
			int64_t won = 0;
			auto add = [&](const auto &all, uint32_t v) { if (auto t = all.find(v); t != all.end()) won += t->second.earned - t->second.cost + t->second.earned_before - t->second.cost_before; };
			for (uint32_t v : l.vehicles) if (l.kind == RivalLine::Kind::Train) add(w.Rail()->trains, v); else if (l.kind == RivalLine::Kind::Ship) add(w.Fleet()->ships, v); else if (l.kind == RivalLine::Kind::Air) add(w.Air()->planes, v); else add(w.Roads()->vehicles, v);
			std::printf("    %-5s %-10s %s > %s: %zu vehicles, %lldK of %lldK%s%s\n", kinds[int(l.kind)], SpecOf(l.cargo).name, w.Stops()->all.contains(l.stops[0]) ? w.Stops()->all.at(l.stops[0]).name.c_str() : "-", w.Stops()->all.contains(l.stops[1]) ? w.Stops()->all.at(l.stops[1]).name.c_str() : "-", l.vehicles.size(), (long long)(won / 100000), (long long)(l.income / 100000), l.closing ? ", closing" : "", l.loop == 1 ? ", passing loop" : l.loop == 2 ? ", no place for a loop" : "");
			if (std::getenv("RV")) for (uint32_t at : l.stops) if (auto x = w.Stops()->all.find(at); x != w.Stops()->all.end()) std::printf("       %s: %d wait, homes %d, pull %d\n", x->second.name.c_str(), int(x->second.waiting.Amount()), int(x->second.homes), int(x->second.pull));
			if (std::getenv("RV")) for (uint32_t v : l.vehicles) {
				const Place place = w.Here();
				if (auto b = w.Fleet()->ships.find(v); l.kind == RivalLine::Kind::Ship && b != w.Fleet()->ships.end()) std::printf("       %s %s: %s, order %d, %d%% full, trouble %d, earned %lldK cost %lldK\n", b->second.name.c_str(), b->second.Model().name, w.Fleet()->StatusOf(b->second, {const_cast<Economy &>(*w.Money()), const_cast<Stations &>(*w.Stops()), place}).c_str(), b->second.order, b->second.fill, int(b->second.trouble), (long long)(b->second.earned / 100000), (long long)(b->second.cost / 100000));
				if (auto b = w.Roads()->vehicles.find(v); l.kind < RivalLine::Kind::Train && b != w.Roads()->vehicles.end()) { const Vec3 h = w.Roads()->HeadOf(b->second); std::printf("       %u at %.0f %.0f: %s, order %d, %d%% full, trouble %d\n", v, h.x, h.y, w.Roads()->StatusOf(b->second, {const_cast<Economy &>(*w.Money()), const_cast<Stations &>(*w.Stops()), place}).c_str(), b->second.order, Stations::FullOf(b->second.holds), int(b->second.trouble)); }
			}
		}
	}
}

/** The search for a railway takes several steps. Whoever joins in the middle of one goes on in the same way. */
static void TestSearch()
{
	World w = NewWorld(5, 16, 3, 4, 2);
	const_cast<Economy &>(*w.Money()).settings[Setting::Unlimited] = 1;
	int found = 0, differ = 0;
	for (int i = 0; i < World::MONTH * 24 && found < 3; i++) {
		Run(w, 1);
		if (std::none_of(w.Others().all.begin(), w.Others().all.end(), [](const auto &r) { return r.second.stage == Rival::Stage::Rests && r.second.part > 0; })) continue;
		found++;
		std::string why;
		auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
		if (!copy) { differ++; continue; }
		Run(w, 400); Run(*copy, 400);
		differ += w.Digest() != copy->Digest();
	}
	Check(found > 0, "a search for a railway takes several steps", found);
	Check(differ == 0, "a copy from the middle of it goes on in the same way", differ);
}

/** One company of each character, for some years. */
static void TestNature(int nature)
{
	const char *other = std::getenv("RV_SEED");
	World w = NewWorld(other ? uint32_t(std::atoi(other)) : nature == 3 ? 7 : 11, 8, 1, nature);
	Timing all;
	for (int year = 0; year < 4; year++) { const Timing t = Run(w, World::MONTH * 12); all.most = std::max(all.most, t.most); all.sum += t.sum; all.count += t.count; Show(w); }
	std::printf("  slowest step %.1f ms, mean %.2f ms\n", all.most, all.sum / all.count);
	Check(w.Others().all.size() == 1 && !w.Others().all.begin()->second.lines.empty(), "it has lines");
	if (nature > 4) {
		int own = 0;
		for (const RivalLine &l : w.Others().all.begin()->second.lines) own += int(l.kind) == nature - 1 && !l.closing && !l.vehicles.empty();
		Check(own > 0, nature == 5 ? "one of them with ships" : "one of them with aircraft", own);
	}
	std::string why;
	auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
	Check(copy && copy->Digest() == w.Digest(), "saved " + why);
	if (nature == 3) {
		/* Far too many trucks on one line. Those that stand behind their own truck that loads are in the way of everybody, so some of them go. */
		Rival &r = const_cast<Rival &>(w.Others().all.begin()->second);
		RivalLine *l = nullptr;
		for (RivalLine &x : r.lines) if (x.kind == RivalLine::Kind::Truck && !x.closing && !x.vehicles.empty() && x.from.type == Party::Type::Industry) { l = &x; break; }
		Check(l, "a line with trucks");
		if (!l) return;
		const uint32_t line = l->id;
		const_cast<Economy &>(*w.Money()).industries.at(l->from.id).level = 30; // Its works gives little from now on, and goes on like that. Much less, and the whole line closes.
		w.Do({0, EconomyCommand{ChangeSetting{Setting::Production, PRODUCTION_FROZEN}}}, Threads);
		w.Do({0, EconomyCommand{ChangeSetting{Setting::Unlimited, 1}}}, Threads); // For the trucks.
		for (int i = 0; i < 12 && l->vehicles.size() < 16; i++) { Command c; c.company = r.company; c.what = TrafficCommand{CopyRoad{l->vehicles[0], l->yard, true}}; const Result now = w.Do(c, Threads); if (now.ok) { l->vehicles.push_back(now.id); c.what = TrafficCommand{RunTrain{now.id, true}}; w.Do(c, Threads); } }
		w.Do({0, EconomyCommand{ChangeSetting{Setting::Unlimited, 0}}}, Threads);
		const size_t many = l->vehicles.size();
		/* The coal that lies there is enough for a year. */
		size_t left = many;
		for (int month = 0; month < 36 && left * 4 > many * 3; month++) { Run(w, World::MONTH); left = 0; for (const RivalLine &x : r.lines) if (x.id == line && !x.closing) left = x.vehicles.size(); }
		Check(many > 8 && left > 0 && left * 4 <= many * 3, "of " + std::to_string(many) + " trucks some go, and there remain", double(left));
	}
	if (nature == 6) {
		/* Its aircraft are worn out, and nothing that is sold now lands on a runway that short and also flies that far. */
		Rival &r = const_cast<Rival &>(w.Others().all.begin()->second);
		for (RivalLine &l : r.lines) if (l.kind == RivalLine::Kind::Air) { l.size = 1; l.at[0].x = l.at[1].x + 30000; for (uint32_t id : l.vehicles) const_cast<Planes *>(w.Air())->planes.at(id).built -= 60 * 365; }
		const_cast<Economy &>(*w.Money()).clock.calendar += 80 * 365;
		Run(w, World::MONTH * 6);
		int left = 0;
		for (const RivalLine &l : r.lines) left += l.kind == RivalLine::Kind::Air && l.size == 1 && !l.closing;
		Check(left == 0, "a line with worn aircraft and no new ones for its airports is closed", left);
	}
	if (nature != 4) return;
	/* When its railways close, no piece of track may stay behind. It first finishes what it is building, and that can take a year. */
	Rival &r = const_cast<Rival &>(w.Others().all.begin()->second);
	auto railways = [&] { size_t n = r.stage != Rival::Stage::Rests && r.plan.kind == RivalLine::Kind::Train; for (const RivalLine &l : r.lines) n += l.kind == RivalLine::Kind::Train; return n; };
	auto track = [&] { double sum = 0; for (const EdgePtr &e : w.Net()->edges) if (e && e->kind == Kind::Track && e->owner == r.company) sum += e->Length(); return sum; };
	const double before = track();
	for (int k = 0; k < World::MONTH * 40 && railways(); k += 10) { for (RivalLine &l : r.lines) l.closing |= l.kind == RivalLine::Kind::Train; Run(w, 10); }
	Check(before > 1000 && !railways() && track() == 0, "a closed railway leaves no track behind, metres", track());
}

/** Oil by ship from a rig: docks beside a refinery that lies at the shore itself, no years of waiting for a full load, and money at the end. */
static void TestOil()
{
	MapChoices c;
	c.rules = LandRules();
	c.seed = 1; c.width = c.depth = 16;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::FirstYear] = 1950;
	g.settings[Setting::Rivals] = 3; g.settings[Setting::RivalMonths] = 1; g.settings[Setting::RivalNature] = 5; g.settings[Setting::RivalSkill] = 2;
	World w(g, Threads);
	int64_t earned = 0;
	int year = 0;
	for (; year < 5 && earned <= 0; year++) {
		Run(w, World::MONTH * 12);
		for (auto &[id, s] : w.Fleet()->ships) if (!s.holds.empty() && s.holds[0].kind == Cargo::Oil) earned += s.earned + s.earned_before;
	}
	Show(w);
	Check(earned > 0, "a tanker brings oil from a rig to the refinery, and is paid", double(earned / 100000));
}

/** Two trains on one line, that pass each other halfway. */
static void TestLoop()
{
	/* Whether there is need and room for one differs from map to map. */
	int two = 0;
	int64_t least = 0, sum = 0;
	size_t jams = 0;
	for (uint32_t seed : {11u, 2u, 9u, 5u, 7u}) {
		World w = NewWorld(seed, 8, 2, 4);
		std::vector<uint32_t> both;
		std::pair<uint8_t, uint32_t> line; // Its company and its number there.
		for (int half = 0; half < 8 && !two; half++) {
			Run(w, World::MONTH * 6);
			jams += w.Rail()->jams.size();
			both.clear();
			for (auto &[id, r] : w.Others().all) for (const RivalLine &l : r.lines) if (both.empty() && l.loop == 1 && l.vehicles.size() == 2) { both = l.vehicles; line = {id, l.id}; }
			if (both.empty()) continue;
			two = int(both.size());
			Run(w, World::MONTH * 12);
			/* Two years, because a trip of a full train can fall just outside one. */
			std::array<int64_t, 2> earned{};
			for (int year = 0; year < 2; year++) {
				Run(w, World::MONTH * 12);
				for (int k = 0; k < 2; k++) if (auto t = w.Rail()->trains.find(both[size_t(k)]); t != w.Rail()->trains.end()) earned[size_t(k)] += t->second.earned_before;
			}
			jams += w.Rail()->jams.size();
			least = std::min(earned[0], earned[1]);
			sum = earned[0] + earned[1];
		}
		if (!two) continue;
		/* A works that gives too little for two trains: its railway closes by itself, and another map has a better one. */
		bool open = false;
		for (auto &[id, r] : w.Others().all) for (const RivalLine &l : r.lines) open |= line == std::pair(id, l.id) && !l.closing;
		if (!open) { two = 0; continue; }
		Show(w);
		/* When both lose money, the line goes on with one of them. */
		size_t had = 0, left = 0;
		for (int k = 0; k < 40 && left >= had; k++) {
			for (auto &[id, t] : const_cast<Railway *>(w.Rail())->trains) { t.earned = t.earned_before = 100; t.cost_before = 100000000; }
			Run(w, World::MONTH);
			had = std::max(had, left);
			for (auto &[id, r] : w.Others().all) for (const RivalLine &l : r.lines) if (l.kind == RivalLine::Kind::Train && line == std::pair(id, l.id)) left = l.closing ? 0 : l.vehicles.size();
		}
		Check(left > 0 && left == had - 1, "a railway that loses money goes on with one train less", double(left));
		break;
	}
	Check(two > 0, "two trains on a line with a passing loop", two);
	/* They share the passengers, so the second one may find fewer of them. */
	Check(least > 0, "and both earn money", double(least) / 100);
	Check(sum > 2 * 200000 * 100, "and the line as a whole earns well in two years", double(sum) / 100);
	Check(jams == 0, "nobody stands face to face", double(jams));
}

/** Three or four trains on one line, with more places to pass each other. */
static void TestLoops()
{
	size_t most = 0, jams = 0, trains = 0, paid = 0;
	int64_t sum = 0;
	/* All such lines of two worlds together, because a single railway can have poor years. */
	for (uint32_t seed : {11u, 2u}) {
		World w = NewWorld(seed, 8, 2, 4);
		auto look = [&] {
			jams += w.Rail()->jams.size();
			for (auto &[id, r] : w.Others().all) for (const RivalLine &l : r.lines) if (l.kind == RivalLine::Kind::Train) { most = std::max(most, l.vehicles.size()); Check(l.vehicles.size() <= l.loops + 1, "never more trains than fit", double(l.vehicles.size())); }
		};
		for (int half = 0; half < 14; half++) { Run(w, World::MONTH * 6); look(); }
		std::set<uint32_t> all;
		for (auto &[id, r] : w.Others().all) for (const RivalLine &l : r.lines) if (l.kind == RivalLine::Kind::Train && l.vehicles.size() > 1) all.insert(l.vehicles.begin(), l.vehicles.end());
		trains += all.size();
		std::map<uint32_t, int64_t> earned;
		for (int year = 0; year < 2; year++) {
			Run(w, World::MONTH * 12);
			look();
			for (uint32_t v : all) if (auto t = w.Rail()->trains.find(v); t != w.Rail()->trains.end()) earned[v] += t->second.earned_before;
		}
		for (auto &[v, cents] : earned) { sum += cents; paid += cents > 0; }
		Show(w);
	}
	Check(most > 2, "more than two trains on a line", double(most));
	Check(paid > 2 && paid * 8 >= trains * 7, "nearly all of them earn money", double(trains - paid)); // A train that waits until it is full may arrive only once in two years.
	Check(trains > 2 && sum / int64_t(trains) > 2 * 150000 * 100, "and trains that share a line earn well, each one in two years", double(sum) / 100 / double(std::max<size_t>(trains, 1)));
	Check(jams == 0, "nobody stands face to face", double(jams));
}

/** One of them buys another one that is in debt, and goes on with its lines. */
static void TestTakeover()
{
	World w = NewWorld(5, 8, 2, 0, 2);
	std::string why;
	for (int k = 0; k < 24 && (w.Others().all.size() < 2 || w.Others().all.rbegin()->second.lines.size() < 2); k++) Run(w, World::MONTH * 2);
	Check(w.Others().all.size() == 2, "two companies", double(w.Others().all.size()));
	if (w.Others().all.size() < 2) return;
	const uint8_t rich = w.Others().all.begin()->first, poor = w.Others().all.rbegin()->first;
	const size_t mine = w.Others().all.at(rich).lines.size(), theirs = w.Others().all.at(poor).lines.size();
	Economy &e = const_cast<Economy &>(*w.Money());
	auto cash = [&](uint8_t id, int64_t to) { Company &c = e.companies.at(id); c.years.back().start += to - c.cash; c.cash = to; }; // The books must agree with it.
	int months = 0;
	for (; months < 8 && e.companies.contains(poor); months++) {
		cash(rich, 5000000000); cash(poor, -10000000); e.companies.at(poor).for_sale = true; e.companies.at(poor).debt_months = 12;
		Run(w, World::MONTH);
	}
	Check(!e.companies.contains(poor) && !w.Others().all.contains(poor), "the rich one buys the other", months);
	Check(w.PriceOf(rich) > 0 && w.PriceOf(poor) == 0, "a price for the one that is left", double(w.PriceOf(rich)));
	Check(theirs > 0 && w.Others().all.at(rich).lines.size() + 2 >= mine + theirs, "with its lines", double(theirs));
	auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
	const bool same = copy && copy->Digest() == w.Digest();
	Check(same, "saved " + why);
	Run(w, World::MONTH * 12);
	int64_t lost = 0;
	for (const RivalLine &l : w.Others().all.at(rich).lines) lost += l.vehicles.empty() && !l.closing;
	Check(lost == 0, "and all of them go on", double(lost));
	const Vec2 half = w.Map()->Half();
	size_t out = 0, wrong = 0;
	for (auto &[id, v] : w.Roads()->vehicles) out += v.state != TrainState::InDepot;
	for (auto &[id, t] : w.Rail()->trains) out += t.state != TrainState::InDepot;
	for (auto &[id, s] : w.Fleet()->ships) out += s.state != TrainState::InDepot;
	for (auto &[id, s] : w.Air()->planes) out += s.state != TrainState::InDepot;
	const std::vector<Dot> dots = DotsOn(w, half * -1, half);
	for (const Dot &d : dots) wrong += !e.companies.contains(d.company) || d.id == 0;
	Check(dots.size() == out && out > 10 && wrong == 0 && DotsOn(w, half, half * -1).empty(), "a dot on the map for each vehicle outside", double(dots.size()));
	Show(w);
}

/** A player goes on with a company of the computer, breaks much of it, and gives it back. */
static void TestHands()
{
	World w = NewWorld(5, 8, 2, 0, 2);
	w.Do({1, EconomyCommand{StartCompany{}}, 1}, Threads);
	for (int k = 0; k < 24 && (w.Others().all.size() < 2 || w.Others().all.begin()->second.lines.size() < 2); k++) Run(w, World::MONTH * 2);
	Check(w.Others().all.size() == 2 && w.Others().all.begin()->second.lines.size() > 1, "a rival with lines");
	const uint8_t id = w.Others().all.begin()->first;
	auto hand = [&](uint32_t company, bool on) { return w.Do({1, StoryCommand{Sandbox{Sandbox::What::Play, company, on}}, 1}, Threads).ok; };
	Check(!hand(99, true) && !hand(256 + id, true) && hand(1, true) && !w.Money()->companies.at(1).by_hand, "only companies that exist, and one of a player has no computer");
	Check(hand(id, true) && w.Money()->companies.at(id).by_hand && w.Tale().used, "a player takes it, and the scores of this game say so");
	auto doing = [&] { const Rival &r = w.Others().all.at(id); int64_t n = int64_t(r.stage) * 1000000 + r.part * 1000 + r.tries; for (const RivalLine &l : r.lines) n = n * 31 + int64_t(l.vehicles.size()) + l.bought; return n; };
	const int64_t was = doing();
	const int64_t others = w.Others().all.rbegin()->second.next;
	Run(w, World::MONTH * 12);
	Check(doing() == was && w.Others().all.rbegin()->second.next > others, "its computer waits a whole year, and the other one goes on");
	int gone = 0;
	const std::vector<RivalLine> lines = w.Others().all.at(id).lines;
	for (const RivalLine &l : lines) for (const Vec2 &p : {l.at[0], l.shed, l.at[1]}) gone += w.Do({1, Remove{Mm(p.x), Mm(p.y)}, id}, Threads).ok;
	Check(gone > 0, "the player takes stops and depots away", gone);
	std::string why;
	auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
	Check(copy && copy->Digest() == w.Digest() && copy->Money()->companies.at(id).by_hand, "saved while somebody plays it " + why);
	Check(hand(id, false) && !w.Money()->companies.at(id).by_hand, "and given back");
	Run(w, World::MONTH * 12);
	Check(!w.Money()->companies.contains(id) || doing() != was, "its computer goes on with what is left");
	Show(w);
}

/** A plan that is given up takes only its own track away, also where that crossed an older railway of the same company. */
static void TestKeeps()
{
	/* When a new plan divides an older track, its halves get new numbers, but they belong to the older railway. */
	Network before, after;
	auto lay = [](Network &n, Vec2 from, Vec2 to) { const Path way = Path::Straight(from, to); const uint32_t a = n.AddNode({from.x, from.y, 50}), b = n.AddNode({to.x, to.y, 50}); return n.AddEdge(Kind::Track, a, b, way, {50, 50, 50}, {0, 0, 0}); };
	const uint32_t whole = lay(before, {0, 0}, {400, 0});
	after = before;
	after.RemoveEdge(whole);
	const uint32_t half = lay(after, {0, 0}, {200, 0}), other = lay(after, {200, 0}, {400, 0}), branch = lay(after, {200, 0}, {200, 300});
	Check(!IsNew(before, *after.GetEdge(half)) && !IsNew(before, *after.GetEdge(other)) && IsNew(before, *after.GetEdge(branch)), "halves of an older track are no new track");

	/* Plans seldom fail, so three of them are made to: just before the last piece of track, as if there was no way for it. */
	const Parallel threads = Threads;
	int failed = 0, pieces = 0, lost = 0;
	for (uint32_t seed : {1u, 2u, 3u, 4u}) {
		World w = NewWorld(seed, 8, 1, 4);
		for (int i = 0; i < 13500 && failed < 3; i++) {
			w.Step(&threads); w.changed.clear();
			if (w.Others().all.empty()) continue;
			Rival &r = const_cast<Rival &>(w.Others().all.begin()->second);
			const bool rail = std::any_of(r.lines.begin(), r.lines.end(), [](const RivalLine &l) { return l.kind == RivalLine::Kind::Train && !l.closing; });
			if (rail && r.stage == Rival::Stage::Lays && r.plan.kind == RivalLine::Kind::Train && r.part + 1 == r.drafts.size()) { r.drafts.clear(); r.part = r.tries = 0; r.stage = Rival::Stage::Tears; failed++; }
			if (r.stage != Rival::Stage::Tears) continue;
			for (const RivalLine &l : r.lines) if (l.kind == RivalLine::Kind::Train && !l.closing) for (Vec2 p : l.track) { pieces++; lost += !w.Net()->Nearest(p, 5, Kind::Track, true).edge; }
		}
	}
	Check(failed == 3 && pieces > 1000, "plans were given up beside railways that work", pieces);
	Check(lost == 0, "and all of those railways stay", lost);
}

/** A rival that pays for the great work of a town also brings what it asks for. Without that wish it takes nine months in this world. */
static void TestGreat()
{
	World w = NewWorld(9, 8, 1, 3, 2);
	Run(w, World::MONTH * 2);
	const uint8_t company = w.Others().all.begin()->first;
	TownData *town = nullptr;
	Cargo kind = NOTHING;
	double nearest = 1e9;
	for (auto &[id, i] : w.Money()->industries) if (SlotsOf(i.kind).in.empty() && !TownTakes(SlotsOf(i.kind).out[0])) for (auto &[t, data] : const_cast<Towns &>(*w.Cities()).list) if (data.people > 800) {
		const double d = (data.Centre() - i.site->Middle()).Length();
		if (d > 1500 && d < nearest) { nearest = d; town = &data; kind = SlotsOf(i.kind).out[0]; }
	}
	Check(town, "a mine or a forest near a town");
	if (!town) return;
	town->great.state = GreatWork::State::Wished; town->great.part = 1000; town->great.kind = {kind, NOTHING}; town->great.need = {100000, 0};
	Command c;
	c.company = company; c.what = TownCommand{BuildGreat{town->id}};
	Check(w.Do(c, Threads).ok, "a rival is the sponsor");
	int months = 0;
	for (int m = 1; m <= 5 && !months; m++) {
		Run(w, World::MONTH);
		for (const RivalLine &l : w.Others().all.begin()->second.lines) if (l.to == Party{Party::Type::Town, town->id} && l.cargo == kind) months = m;
	}
	Check(months > 0, std::string("it brings ") + SpecOf(kind).name + ", after months", months);
}

/** Hardly anybody takes down again what is half built: the places for the stops are there, and it waits for money or finds another way. */
static void TestHalf()
{
	int half = 0;
	size_t lines = 0;
	/* Three worlds together, because in a single one it is chance whether two companies want the same place. */
	for (uint32_t seed : {3u, 4u, 5u}) {
		World w = NewWorld(seed, 8, 7, 0, 1);
		std::map<uint8_t, Rival::Stage> before;
		for (int i = 0; i < World::MONTH * 30; i++) {
			Run(w, 1);
			for (auto &[id, r] : w.Others().all) {
				Rival::Stage &was = before[id];
				half += r.stage == Rival::Stage::Tears && was >= Rival::Stage::First && was <= Rival::Stage::Buys;
				was = r.stage;
			}
		}
		for (auto &[id, r] : w.Others().all) lines += r.lines.size();
	}
	Check(lines > 45 && half * 10 <= int(lines), "of " + std::to_string(lines) + " lines so many were given up halfway", half); // One of three, before they looked well.
}

/** Who has many lines still thinks of new ones, and old vehicles become the best model on sale, one by one. */
/** Kinds of transport that the settings forbid. */
static void TestKinds()
{
	World w = NewWorld(7, 8, 3, 0, 2);
	for (Setting no : {Setting::RivalTrains, Setting::RivalShips, Setting::RivalAircraft}) Check(w.Do({0, EconomyCommand{ChangeSetting{no, 0}}}, Threads).ok, "the host forbids it");
	Run(w, World::MONTH * 14);
	size_t lines = 0, others = 0;
	auto count = [&] {
		lines = others = 0;
		for (auto &[id, r] : w.Others().all) for (const RivalLine &l : r.lines) { lines++; others += l.kind == RivalLine::Kind::Train || l.kind == RivalLine::Kind::Ship || l.kind == RivalLine::Kind::Air; }
	};
	count();
	Check(w.Others().all.size() == 3 && lines > 2 && !others, "only lines with road vehicles", double(lines));
	for (auto &[id, r] : w.Others().all) Check(r.nature < Nature::Railwayman, "and nobody who loves what is forbidden");
	const size_t before = lines;
	Check(w.Do({0, EconomyCommand{ChangeSetting{Setting::RivalRoads, 0}}}, Threads).ok, "roads too");
	Run(w, World::MONTH * 6);
	size_t new_ones = 0;
	for (auto &[id, r] : w.Others().all) new_ones += r.stage == Rival::Stage::Looks || r.stage == Rival::Stage::Checks;
	count();
	Check(lines <= before + 3 && !new_ones, "then only what was begun is finished", double(lines) - double(before));
}

static void TestLate()
{
	World w = NewWorld(7, 8, 1, 1, 2);
	for (int k = 0; k < 24 && (w.Others().all.empty() || w.Others().all.begin()->second.lines.empty()); k++) Run(w, World::MONTH);
	Check(!w.Others().all.empty() && !w.Others().all.begin()->second.lines.empty(), "a first line");
	Rival &r = const_cast<Rival &>(w.Others().all.begin()->second);
	if (r.lines.empty()) return;
	/* As many as take longer than a month to look after. */
	Company &me = const_cast<Economy &>(*w.Money()).companies.at(r.company);
	me.years.back().start += 5000000000 - me.cash; me.cash = 5000000000;
	const RivalLine first = r.lines[0];
	while (r.lines.size() < 48) { r.lines.push_back(first); r.lines.back().id = r.next_line++; }
	Run(w, World::MONTH * 8);
	Check(r.lines.size() > 48, "with 48 lines it still builds new ones", double(r.lines.size()));
	/* Twenty years later. */
	r.lines.resize(1);
	r.turn = 0;
	std::set<uint16_t> old, now;
	for (auto &[id, v] : w.Roads()->vehicles) old.insert(v.model);
	Economy &e = const_cast<Economy &>(*w.Money());
	const size_t many = w.Roads()->vehicles.size();
	e.clock.calendar += 365 * 25;
	Run(w, World::MONTH * 3);
	for (auto &[id, v] : w.Roads()->vehicles) now.insert(v.model);
	bool rule = false;
	for (const Swap &s : w.Roads()->swaps) rule |= s.company == r.company && old.contains(s.from) && s.old;
	Check(rule, "a better model for what grows old", double(w.Roads()->swaps.size()));
	bool stay = false;
	for (uint16_t m : old) stay |= now.contains(m);
	Check(many > 0 && stay, "and what is not old stays", double(now.size()));
}

namespace rv { struct TestVehicles {
	static std::vector<RivalIdea> Ideas(World &w, Rival &r) { std::vector<RivalIdea> all; w.FindIdea(r, &all); return all; }
	static void Invest(World &w, Rival &r) { w.Invest(r); }
	static bool Prepare(World &w, Rival &r) { return w.Prepare(r); }
	static void Think(World &w, Rival &r) { w.Think(r); }
}; }
/** Shops that have more than they can sell pay less, so a rival expects less from them. */
static void TestShops()
{
	World w = NewWorld(1, 8, 1, 3, 1);
	for (int k = 0; k < 24 && w.Others().all.empty(); k++) Run(w, World::MONTH);
	Rival &r = const_cast<Rival &>(w.Others().all.begin()->second);
	const_cast<Economy &>(*w.Money()).companies.at(r.company).cash = 5000000000;
	for (auto &[id, i] : const_cast<Economy &>(*w.Money()).industries) for (size_t k = 0; k < SlotsOf(i.kind).out.size(); k++) if (ShopSells(SlotsOf(i.kind).out[k])) i.now.could[k] = 60; // As if they work a little.
	auto hopes = [&] { double shops = 0, others = 0; for (const RivalIdea &i : TestVehicles::Ideas(w, r)) (i.line.to.type == Party::Type::Town && ShopSells(i.line.cargo) ? shops : others) += i.profit; return std::pair{shops, others}; };
	const auto [empty, same] = hopes();
	for (auto &[id, t] : const_cast<Towns &>(*w.Cities()).list) for (int c = 0; c < CargosEnd(); c++) if (ShopSells(Cargo(c))) t.shops[Cargo(c)] = 100000;
	const auto [full, still] = hopes();
	Check(empty > 0 && full > 0 && full < empty * 0.8 && still == same, "a rival expects less from full shops, and the same from everything else", full / empty);
}

/** What a rich company doesn't need goes to towns and works, as far as the difficulty allows. */
static void TestRich()
{
	World w = NewWorld(7, 8, 1, 2, 2);
	for (int k = 0; k < 24 && (w.Others().all.empty() || w.Others().all.begin()->second.lines.empty()); k++) Run(w, World::MONTH);
	Rival &r = const_cast<Rival &>(w.Others().all.begin()->second);
	Check(!r.lines.empty(), "a first line");
	if (r.lines.empty()) return;
	Company &me = const_cast<Economy &>(*w.Money()).companies.at(r.company);
	const_cast<Towns &>(*w.Cities()).list.at(r.lines[0].to.id).opinion[r.company] = 500; // After years of good service.
	me.loan = 0;
	constexpr int64_t MILLION = 100000000;
	/* Forty months, each with the same money, and nobody has paid for the town yet. */
	auto spends = [&](int64_t cash, uint8_t skill) {
		int64_t all = 0;
		r.skill = skill;
		for (int k = 0; k < 40; k++) {
			for (auto &[id, t] : const_cast<Towns &>(*w.Cities()).list) t.new_buildings_until = 0;
			me.cash = cash;
			TestVehicles::Invest(w, r);
			all += cash - me.cash;
		}
		return all;
	};
	const Random before = r.random;
	Check(spends(39 * MILLION, 2) == 0 && r.random.state == before.state, "who has less than 40 million keeps it");
	const int64_t careless = spends(60 * MILLION, 0), sharp = spends(60 * MILLION, 2);
	Check(careless > 0 && sharp > careless * 3, "a sharp rival gives much more than a careless one", double(sharp) / double(std::max<int64_t>(careless, 1)));
	const TownData &t = w.Cities()->list.at(r.lines[0].to.id);
	Check(std::count(t.statues.begin(), t.statues.end(), r.company) == 1, "one statue in a town that it serves");
}
/** A rich company builds only the piece of road that is missing. A small one builds the whole road, else rivals would grow faster than a beginner. */
static void TestPieces()
{
	World w = NewWorld(7, 8, 1, 3, 2);
	for (int k = 0; k < 24 && (w.Others().all.empty() || w.Others().all.begin()->second.lines.empty()); k++) Run(w, World::MONTH);
	Rival &r = const_cast<Rival &>(w.Others().all.begin()->second);
	Company &me = const_cast<Economy &>(*w.Money()).companies.at(r.company);
	me.loan = 0;
	me.cash = 5000000000;
	auto metres = [&](const RivalIdea &i, int64_t cash) {
		me.cash = cash;
		r.plan = i.line; r.tries = 0; r.part = 0;
		double sum = 0;
		if (TestVehicles::Prepare(w, r)) for (const Draft &d : r.drafts) sum += Vec2{double(d.bx - d.ax), double(d.by - d.ay)}.Length() / 1000;
		return sum;
	};
	const std::vector<RivalIdea> ideas = TestVehicles::Ideas(w, r);
	for (const RivalIdea &i : ideas) {
		if (i.line.kind != RivalLine::Kind::Truck || metres(i, 1900000000) < 1500 || r.drafts.size() < 3) continue;
		/* All of that road but its first piece is there already. */
		const std::vector<Draft> way = r.drafts;
		size_t built = 0;
		for (size_t k = way.size() - 1; k > 0 && w.Do({0, Build{way[k]}, r.company}, Threads).ok; k--) built++;
		if (built + 1 < way.size()) continue;
		const double small = metres(i, 1900000000), rich = metres(i, 5000000000);
		std::printf("a road of %zu pieces: a small company builds %.0f m, a rich one %.0f m\n", way.size(), small, rich);
		Check(rich > 0 && rich < small * 0.6, "a rich rival builds only what is missing", rich / small);
		return;
	}
	Check(false, "no such road could be tried");
}

/** Railways that a rival plans can be built: it tries several ways between two platforms, and platforms where the land is level enough. */
static void TestRails()
{
	World w = NewWorld(1, 8, 1, 4, 2);
	for (int k = 0; k < 24 && w.Others().all.empty(); k++) Run(w, World::MONTH);
	const Rival &one = w.Others().all.begin()->second;
	const_cast<Economy &>(*w.Money()).companies.at(one.company).cash = 200000000000;
	Rival r = one;
	std::vector<RivalIdea> ideas = TestVehicles::Ideas(w, r);
	std::erase_if(ideas, [](const RivalIdea &i) { return i.line.kind != RivalLine::Kind::Train; });
	std::stable_sort(ideas.begin(), ideas.end(), [](const RivalIdea &p, const RivalIdea &q) { return p.profit / p.cost > q.profit / q.cost; });
	int tried = 0, good = 0;
	for (; tried < std::min<int>(30, int(ideas.size())); tried++) {
		r = one;
		r.plan = ideas[size_t(tried)].line; r.stage = Rival::Stage::Looks; r.tries = r.part = 0; r.joined = false; r.price = 0; r.drafts.clear();
		while (r.stage == Rival::Stage::Looks || r.stage == Rival::Stage::Checks) TestVehicles::Think(w, r);
		good += r.stage == Rival::Stage::Saves;
	}
	std::printf("%d of %d railways can be built\n", good, tried);
	Check(good >= 13, "a rival can build about half of the railways that it plans", good); // 9 with one way between two platforms, 17 with three.
}

/** An airline with money flies to a third town from an airport that it has. */
static void TestShares()
{
	World w = NewWorld(5, 16, 1, 6, 2);
	auto flights = [&] { int n = 0; if (!w.Others().all.empty()) for (const RivalLine &l : w.Others().all.begin()->second.lines) n += l.kind == RivalLine::Kind::Air; return n; };
	for (int k = 0; k < 36 && !flights(); k++) Run(w, World::MONTH);
	Check(flights() > 0, "a first airline");
	if (!flights()) return;
	Rival &r = const_cast<Rival &>(w.Others().all.begin()->second);
	Company &me = const_cast<Economy &>(*w.Money()).companies.at(r.company);
	me.loan = 0; me.cash = 100000000000;
	std::map<uint32_t, int> uses;
	int most = 0;
	for (int k = 0; k < 12 && most < 2; k++) { Run(w, World::MONTH); uses.clear(); for (const RivalLine &l : r.lines) if (l.kind == RivalLine::Kind::Air) for (uint32_t s : l.stops) most = std::max(most, ++uses[s]); }
	Check(most >= 2, "two lines share an airport", most);
	/* From each other town to one where it has an airport: when the first place for the new one doesn't fit, it still knows its own. */
	const std::vector<RivalLine> lines = r.lines;
	int again = 0, forgot = 0;
	for (const RivalLine &l : lines) if (l.kind == RivalLine::Kind::Air) for (auto &[id, t] : w.Cities()->list) {
		if (again >= 3 || l.to.type != Party::Type::Town || l.to.id == id || l.from.id == id) continue;
		r.plan = {}; r.plan.kind = l.kind; r.plan.size = l.size; r.plan.from = {Party::Type::Town, id}; r.plan.to = l.to;
		r.stage = Rival::Stage::Looks; r.part = r.tries = 0;
		bool had = false;
		for (int k = 0; k < 400 && r.stage == Rival::Stage::Looks && r.tries < 4; k++) {
			r.next = 0; r.turn = uint32_t(r.lines.size()); // No other work before it.
			Run(w, 1);
			had |= r.plan.stops[1] != 0;
			if (had && r.tries > 1 && r.stage <= Rival::Stage::Checks && r.stage >= Rival::Stage::Looks) { again++; forgot += !r.plan.stops[1]; break; }
		}
		r.plan = {}; r.drafts.clear(); r.stage = Rival::Stage::Rests; r.part = r.tries = 0;
	}
	Check(again > 0 && !forgot, "of " + std::to_string(again) + " times it looked again, so often it forgot its own airport", forgot);
}

/** Ten companies with forty lines each: they look after all of them, and still go on with their plans. */
static void TestMany()
{
	World w = NewWorld(5, 8, 10, 0, 2);
	Run(w, World::MONTH * 12);
	for (auto &[id, r] : w.Others().all) { Company &c = const_cast<Economy &>(*w.Money()).companies.at(id); c.loan = 0; c.cash = 5000000000; }
	std::map<uint8_t, std::pair<int, int>> did; // Looks after a line, and steps of a plan.
	std::map<uint8_t, Rival> was;
	for (int i = 0; i < World::MONTH * 6; i++) {
		for (auto &[id, one] : w.Others().all) {
			Rival &r = const_cast<Rival &>(one);
			/* The same lines again and again, because real ones take decades. */
			for (size_t k = 0, n = r.lines.size(); n && r.lines.size() < 40; k++) { const RivalLine l = r.lines[k % n]; r.lines.push_back(l); }
			was[id] = r;
		}
		Run(w, 1);
		for (auto &[id, r] : w.Others().all) if (const Rival &o = was[id]; r.next != o.next) { did[id].first += o.turn < o.lines.size(); did[id].second += o.stage != Rival::Stage::Rests && o.turn >= o.lines.size(); }
	}
	int care = 0, plans = 1000;
	for (auto &[id, d] : did) { std::printf("  company %d looked after a line %d times, and took %d steps of a plan\n", id, d.first, d.second); care += d.first; plans = std::min(plans, d.second); }
	Check(did.size() == 10 && care >= 80 * 10, "ten companies look after all their lines twice in half a year", care);
	Check(plans >= 20, "and each goes on with its plans", plans); // Two, when looking after the lines took the turns of a plan.
}

/** Several companies for many years, each year a copy that goes on in the same way. */
static uint64_t Contest(uint32_t seed, int years, int rivals, bool check)
{
	World w = NewWorld(seed, 8, rivals, 0, 2);
	std::string why;
	Timing all;
	for (int year = 0; year < years; year++) {
		const Timing t = Run(w, World::MONTH * 12);
		all.most = std::max(all.most, t.most); all.sum += t.sum; all.count += t.count;
		if (!check) continue;
		auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
		bool same = copy && copy->Digest() == w.Digest();
		if (same) { Run(w, 300); Run(*copy, 300); same = copy->Digest() == w.Digest(); }
		Check(same && w.Stops()->Healthy(), "a copy in year " + std::to_string(year) + " " + why);
	}
	if (!check) return w.Digest();
	std::map<std::pair<int, int32_t>, int> losses;
	for (const News &n : w.Money()->news) if (n.kind == NewsKind::TrainLoss) losses[{n.company, n.day}]++;
	int most = 0;
	for (auto &[key, n] : losses) most = std::max(most, n);
	Check(!losses.empty() && most <= 4, "one message about losses in a year for each kind of vehicle", most);
	Show(w);
	std::printf("  slowest step %.1f ms, mean %.2f ms\n", all.most, all.sum / all.count);
	size_t lines = 0;
	int healthy = 0;
	for (auto &[id, r] : w.Others().all) { lines += r.lines.size(); healthy += w.Money()->companies.at(id).cash > -500000 * 100; }
	Check(lines >= w.Others().all.size() * 2, "they have lines", double(lines));
	Check(healthy >= rivals - 1, "and money", healthy);
	if (const char *file = std::getenv("RV_MAP")) {
		FILE *f = std::fopen(file, "w");
		const Vec2 half = w.land.Reach();
		std::fprintf(f, "size %.0f\n", half.x);
		for (int y = 0; y < 400; y++) for (int x = 0; x < 400; x++) { const double px = (x + 0.5) / 400 * 2 * half.x - half.x, py = (y + 0.5) / 400 * 2 * half.y - half.y; std::fprintf(f, "%.1f%s", w.land.Height(px, py) * (w.land.Water(px, py) != Terrain::NO_WATER ? 0 : 1) - (w.land.Water(px, py) != Terrain::NO_WATER ? 99 : 0), x == 399 ? "\n" : " "); }
		for (const EdgePtr &e : w.Net()->edges) if (e) { std::fprintf(f, "e %d %d %d", int(e->kind), e->owner, int(e->line.size() / 3 + 1)); for (size_t i = 0; i < e->line.size(); i += 3) std::fprintf(f, " %.0f %.0f", e->line[i].x, e->line[i].y); std::fprintf(f, " %.0f %.0f\n", e->line.back().x, e->line.back().y); }
		for (auto &[id, t] : w.Cities()->list) std::fprintf(f, "t %.0f %.0f %d %s\n", t.Centre().x, t.Centre().y, t.people, t.name.c_str());
		for (auto &[id, i] : w.Money()->industries) std::fprintf(f, "i %.0f %.0f %s\n", i.site->Middle().x, i.site->Middle().y, SpecOf(i.kind).name);
		for (auto &[id, s] : w.Stops()->all) std::fprintf(f, "s %.0f %.0f %d\n", s.x / 1000.0, s.y / 1000.0, s.company);
		for (auto &[id, c] : w.Money()->companies) std::fprintf(f, "c %d %s\n", id, c.name.c_str());
		std::fclose(f);
	}
	/* The two largest become one company. */
	auto many = [&](uint8_t id) { int n = 0; for (auto &[k, v] : w.Roads()->vehicles) n += v.company == id; return n; };
	std::vector<uint8_t> by;
	for (auto &[id, c] : w.Money()->companies) by.push_back(id);
	std::sort(by.begin(), by.end(), [&](uint8_t a, uint8_t b) { return std::pair(-many(a), a) < std::pair(-many(b), b); });
	auto &firms = const_cast<Economy &>(*w.Money()).companies;
	firms.at(by[0]).cash = 100000000000; firms.at(by[1]).for_sale = true;
	const int together = many(by[0]) + many(by[1]);
	const bool two = many(by[1]) > 0;
	const Result bought = w.Do({1, EconomyCommand{BuyCompany{by[1]}}, by[0]}, Threads);
	std::set<std::string> names;
	for (auto &[k, v] : w.Roads()->vehicles) if (v.company == by[0]) names.insert(v.name);
	Check(bought.ok && two && int(names.size()) == together, "after buying a company no two vehicles have one name: " + std::to_string(together) + (bought.ok ? "" : ", not bought: " + bought.message), double(names.size()));
	return 0;
}
/** Somebody can join at any moment: what isn't saved must follow from what is. */
static void TestCopies(uint32_t seed, int nature)
{
	World w = NewWorld(seed, 8, 5, nature, 2);
	Run(w, 9000);
	int differ = 0, refused = 0;
	for (int i = 0; i < 2600; i++) {
		Run(w, 7);
		Traffic copy(0);
		if (!copy.Restore(w.Roads()->Save(), w.Net())) refused++; else differ += copy.Standing() != w.Roads()->Standing();
	}
	Check(w.Roads()->vehicles.size() > 20, "buses and trucks", double(w.Roads()->vehicles.size()));
	Check(refused == 0, "every copy can be opened", refused);
	Check(differ == 0, "and everybody stands in the same order", differ);
}
static void TestSame()
{
	static constexpr uint64_t EXPECTED = 0x7231ca35683a7fca;
	const uint64_t now = Contest(5, 3, 4, false);
	std::printf("  0x%016llx\n", (unsigned long long)now);
	Check(now == EXPECTED, "a game with rivals is the same as on other computers");
}

/** A company with buses carries the letters too, as a line of its own at the same stops, and that pays. */
static void TestMail()
{
	World w = NewWorld(11, 8, 1, 2);
	std::set<uint32_t> lines;
	int64_t earned = 0;
	int wrong = 0;
	for (int month = 0; month < 72; month++) {
		Run(w, World::MONTH);
		earned = 0;
		for (auto &[company, r] : w.Others().all) for (const RivalLine &l : r.lines) if (l.cargo == Cargo::Mail) { // In the first months nobody has come yet.
			lines.insert(l.id);
			for (uint32_t id : l.vehicles) if (auto v = w.Roads()->vehicles.find(id); v != w.Roads()->vehicles.end()) { earned += v->second.earned + v->second.earned_before; wrong += v->second.kind != Cargo::Mail; }
		}
	}
	Check(!lines.empty() && !wrong, "lines with mail vans", double(lines.size()));
	Check(earned > 0, "and letters are paid", double(earned) / 100);
	/* The bus line closes, when its owner has finished what it plans, and its stops and depot stay for the van. */
	Rival &r = const_cast<Rival &>(w.Others().all.begin()->second);
	const auto van = std::find_if(r.lines.begin(), r.lines.end(), [](const RivalLine &l) { return l.cargo == Cargo::Mail && !l.closing && !l.vehicles.empty(); });
	const auto bus = van == r.lines.end() ? van : std::find_if(r.lines.begin(), r.lines.end(), [&](const RivalLine &l) { return l.cargo == Cargo::People && l.stops[0] == van->stops[0] && l.stops[1] == van->stops[1] && l.kind == van->kind; });
	Check(bus != r.lines.end(), "a van at the stops of a bus");
	if (bus == r.lines.end()) return;
	const uint32_t mail = van->id, people = bus->id, yard = van->yard, stops[2] = {van->stops[0], van->stops[1]};
	bus->closing = true;
	auto has = [&](uint32_t id) { return std::any_of(r.lines.begin(), r.lines.end(), [&](const RivalLine &l) { return l.id == id; }); };
	for (int month = 0; month < 36 && has(people); month++) Run(w, World::MONTH);
	Run(w, World::MONTH);
	Check(!has(people) && has(mail) && w.Roads()->Plan()->yards.contains(yard) && w.Stops()->all.contains(stops[0]) && w.Stops()->all.contains(stops[1]), "the buses go, and the van keeps the stops and the depot");
}

/** So much money, and the books agree with it. */
static void Rich(World &w, uint8_t company, int64_t cash) { Company &c = const_cast<Economy &>(*w.Money()).companies.at(company); c.years.back().start += cash - c.cash; c.cash = cash; }

/** A rich railway company sells its trains when they are home, lays a monorail in the place of its track, and as many new trains leave. */
static void TestRenews()
{
	World w = NewWorld(3, 8, 2, 4, 1, 1985);
	auto find = [&](uint32_t id) { const RivalLine *out = nullptr; for (auto &[company, r] : w.Others().all) for (const RivalLine &l : r.lines) if (!out && l.kind == RivalLine::Kind::Train && !l.closing && !l.vehicles.empty() && (id ? l.id == id : l.rail == Rail::Plain)) out = &l; return out; };
	const RivalLine *line = nullptr;
	for (int month = 0; month < 60 && !(line = find(0)); month++) Run(w, World::MONTH);
	Check(line, "a railway with plain track");
	if (!line) return;
	const uint32_t id = line->id;
	std::vector<uint32_t> old = line->vehicles;
	bool same = true, half = false;
	std::string why;
	for (int part = 0; part < 200 && line && (line->rail == Rail::Plain || line->vehicles == old); part++) {
		old = line->vehicles;
		for (auto &[company, r] : w.Others().all) Rich(w, company, 10000000000);
		Run(w, World::MONTH / 4);
		line = find(id);
		if (!line || half || line->rail == Rail::Plain || line->vehicles != old) continue;
		half = true; // It has decided, and its trains are on their way home. Who joins now does the same.
		auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
		if (copy) { Run(w, World::MONTH); Run(*copy, World::MONTH); }
		same = copy && copy->Digest() == w.Digest();
		line = find(id);
	}
	Check(line && line->rail > Rail::Plain, "it chooses a better kind of track", line ? double(line->rail) : -1);
	Check(half && same, "a copy from halfway goes on in the same way " + why);
	if (!line || line->rail == Rail::Plain) return;
	Check(line->vehicles != old && line->vehicles.size() >= old.size(), "as many new trains as before", double(line->vehicles.size()));
	int plain = 0;
	for (Vec2 p : line->track) if (const Hit h = w.Net()->Nearest(p, 5, Kind::Track); h.edge) plain += w.Net()->GetEdge(h.edge)->rail != line->rail;
	Check(plain == 0, "all of its track has changed", plain);
	Run(w, World::MONTH * 18);
	line = find(id);
	int64_t earned = 0;
	if (line) for (uint32_t v : line->vehicles) if (auto t = w.Rail()->trains.find(v); t != w.Rail()->trains.end()) earned += t->second.earned + t->second.earned_before;
	Check(earned > 0, "and they earn money", double(earned) / 100);
	Check(Healthy(w, why), "the network is healthy " + why);
}

/** An airline flies to an oil rig, carries cargo from a works, and the letters of its passengers' lines. The first two are given to it as its plan, because people bring more in most worlds. */
static void TestFreight()
{
	World w = NewWorld(3, 16, 1, 6, 2, 1985, 60);
	for (int month = 0; month < 12 && w.Others().all.empty(); month++) Run(w, World::MONTH);
	if (w.Others().all.empty()) { Check(false, "an airline begins"); return; }
	const uint8_t company = w.Others().all.begin()->first;
	auto lines = [&] { return w.Others().all.contains(company) ? w.Others().all.at(company).lines : std::vector<RivalLine>(); };
	auto earned = [&](auto &&which) { int64_t sum = 0; for (const RivalLine &l : lines()) if (l.kind == RivalLine::Kind::Air && which(l)) for (uint32_t v : l.vehicles) if (auto p = w.Air()->planes.find(v); p != w.Air()->planes.end()) sum += p->second.earned + p->second.earned_before; return sum; };
	auto to_rig = [](const RivalLine &l) { return l.to.type == Party::Type::Industry && l.cargo == Cargo::People; };
	auto cargo = [](const RivalLine &l) { return l.cargo != Cargo::People && l.cargo != Cargo::Mail; };
	auto mail = [](const RivalLine &l) { return l.cargo == Cargo::Mail; };
	auto flies = [](Cargo c) { return c != Cargo::People && std::any_of(PlaneModels().begin(), PlaneModels().end(), [&](const PlaneModel &m) { return m.Takes(c) && OnSale(m, 1988); }); };
	/* The nearest pairs that an aircraft is for. */
	std::vector<std::pair<double, RivalLine>> plans[2];
	for (auto &[id, works] : w.Money()->industries) for (auto &[town, t] : w.Cities()->list) {
		const double far = (works.site->Middle() - t.Centre()).Length();
		RivalLine l;
		l.kind = RivalLine::Kind::Air; l.wanted = 2; l.income = 100000000;
		const bool rig = SpecOf(works.kind).siting == Siting::Offshore;
		if (rig) { l.size = 6; l.from = {Party::Type::Town, town}; l.to = {Party::Type::Industry, id}; if (far > 1000 && t.people > 700) plans[0].push_back({far, l}); continue; }
	}
	/* What comes out of the ground or the sea by itself, and not what waits for somebody else. */
	for (auto &[id, works] : w.Money()->industries) if (SlotsOf(works.kind).in.empty()) for (Cargo c : SlotsOf(works.kind).out) for (auto &[other, goal] : w.Money()->industries) {
		const double far = (works.site->Middle() - goal.site->Middle()).Length();
		if (!flies(c) || SlotsOf(goal.kind).In(c) < 0 || far < 4000) continue;
		RivalLine l;
		l.kind = RivalLine::Kind::Air; l.wanted = 2; l.income = 100000000; l.size = 2; l.cargo = c; l.from = {Party::Type::Industry, id}; l.to = {Party::Type::Industry, other};
		plans[1].push_back({far, l});
	}
	size_t next[2] = {};
	for (auto &p : plans) std::sort(p.begin(), p.end(), [](auto &a, auto &b) { return a.first < b.first; });
	auto has = [&](int kind) { const auto all = lines(); return std::any_of(all.begin(), all.end(), [&](const RivalLine &l) { return l.kind == RivalLine::Kind::Air && (kind ? cargo(l) : to_rig(l)); }); };
	for (int month = 0; month < 120 && w.Others().all.contains(company) && !(earned(to_rig) > 0 && earned(mail) > 0 && earned(cargo) > 0); month++) {
		Rich(w, company, std::max<int64_t>(w.Money()->companies.at(company).cash, 2000000000));
		Rival &r = const_cast<Rival &>(w.Others().all.at(company));
		auto mine = [&] { return r.stage != Rival::Stage::Rests && r.plan.kind == RivalLine::Kind::Air && (to_rig(r.plan) || cargo(r.plan)); };
		for (int kind = 0; kind < 2; kind++) if (!mine() && (r.stage == Rival::Stage::Rests || r.stage == Rival::Stage::Looks) && !has(kind) && next[kind] < plans[kind].size()) { r.plan = plans[kind][next[kind]++].second; r.drafts.clear(); r.tries = r.part = 0; r.price = 0; r.joined = false; r.stage = Rival::Stage::Looks; }
		Run(w, World::MONTH);
	}
	Show(w);
	Check(earned(to_rig) > 0, "helicopters to an oil rig earn money", double(earned(to_rig)) / 100);
	Check(earned(mail) > 0, "aircraft with letters earn money", double(earned(mail)) / 100);
	Check(earned(cargo) > 0, "aircraft with cargo earn money", double(earned(cargo)) / 100);
	std::string why;
	Check(Healthy(w, why), "the network is healthy " + why);
}

int main(int count, char **args)
{
	struct Part { const char *name; std::function<void()> run; } parts[] = {{"copies1", [] { TestCopies(7, 1); }}, {"copies2", [] { TestCopies(17, 3); }}, {"bus", [] { TestNature(1); }}, {"coach", [] { TestNature(2); }}, {"truck", [] { TestNature(3); }}, {"train", [] { TestNature(4); }}, {"great", TestGreat}, {"keeps", TestKeeps}, {"search", TestSearch}, {"loop", TestLoop}, {"loops", TestLoops}, {"takeover", TestTakeover}, {"shops", TestShops}, {"hands", TestHands}, {"late", TestLate}, {"rich", TestRich}, {"pieces", TestPieces}, {"rails", TestRails}, {"shares", TestShares}, {"many", TestMany}, {"half", TestHalf}, {"kinds", TestKinds}, {"ship", [] { TestNature(5); }}, {"air", [] { TestNature(6); }}, {"mail", TestMail}, {"renews", TestRenews}, {"freight", TestFreight}, {"oil", TestOil}, {"contest", [] { Contest(7, 5, 5, true); }}, {"same", TestSame}};
	for (const Part &p : parts) if (count < 2 || !std::strcmp(args[1], p.name)) p.run();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
