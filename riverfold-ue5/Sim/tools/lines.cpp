// Trial copy only. rv_lines seed=1 climate=0 year=1950 : real ways over the land for the best places, what their price consists of, and how long each line takes to earn it back.
#define private public
#include "../src/rival_world.cpp"
#undef private
#include <cstdio>
#include <cstdlib>
using namespace rv;
#include <cstring>
static int Arg(int c, char **a, const char *n, int o) { size_t l = std::strlen(n); for (int i = 1; i < c; i++) if (!std::strncmp(a[i], n, l) && a[i][l] == '=') return std::atoi(a[i] + l + 1); return o; }
int main(int count, char **args)
{
	const Parallel one = [](int n, const std::function<void(int)> &work) { for (int i = 0; i < n; i++) work(i); };
	const int seed = Arg(count, args, "seed", 1), year = Arg(count, args, "year", 1950), climate = Arg(count, args, "climate", 0), each = Arg(count, args, "each", 12);
	MapChoices c; c.seed = uint32_t(seed); c.width = c.depth = Arg(count, args, "size", 16); c.climate = Climate(climate); c.first_year = year;
	NewGame g; g.map = MapPlan::Make(c, one);
	g.settings[Setting::FirstYear] = year; g.settings[Setting::Rivals] = 1; g.settings[Setting::RivalMonths] = 1; g.settings[Setting::RivalSkill] = 2;
	World w(g, one);
	for (int i = 0; i < World::MONTH * 3 && w.Others().all.empty(); i++) { w.Step(&one); w.changed.clear(); }
	Rival r = w.Others().all.begin()->second; r.lines.clear(); r.avoid.clear();
	std::vector<RivalIdea> ideas;
	w.economy->settings[Setting::Unlimited] = 1;
	w.FindIdea(r, &ideas);
	const auto around = w.LookAround({std::shared_ptr<void>(), w.woods.get()}, 0);
	for (int kind : {int(RivalLine::Kind::Train), int(RivalLine::Kind::Coach), int(RivalLine::Kind::Truck)}) {
		const bool rail = kind == int(RivalLine::Kind::Train);
		std::vector<const RivalIdea *> good;
		for (const RivalIdea &i : ideas) if (int(i.line.kind) == kind && (!Arg(count, args, "people", 0) || i.line.cargo == Cargo::People) && i.metres >= Arg(count, args, "from", 0) && i.metres < Arg(count, args, "to", 99999)) good.push_back(&i);
		/* The best by a railway with several trains, or by the reckoning of rivals. */
		auto worth = [&](const RivalIdea &i) {
			if (!rail) return i.cost / i.profit;
			const Trainful t(i.line.cargo, year);
			double best = 1e9;
			for (int n = 1; n <= 4; n++) { const Outlook o = OutlookOf(i.line.kind, i.line.cargo, i.units, i.metres, t.room, t.kmh, t.running, 1, n); if (o.profit > 0) best = std::min(best, (i.metres * 1.1 * K + 756 * K + o.count * (t.price) + (o.count - 1) * LOOP_PRICE) / o.profit); }
			return best;
		};
		std::sort(good.begin(), good.end(), [&](auto a, auto b) { return worth(*a) < worth(*b); });
		int done = 0;
		for (const RivalIdea *i : good) {
			if (done >= each) break;
			auto Mid = [&](const Party &p) { return p.type == Party::Type::Town ? w.towns->list.at(p.id).Centre() : w.economy->industries.at(p.id).site->Middle(); };
			auto Out = [&](const Party &p) { return p.type == Party::Type::Town ? w.towns->list.at(p.id).Radius() * 0.8 : std::max(SpecOf(w.economy->industries.at(p.id).kind).half_width, SpecOf(w.economy->industries.at(p.id).kind).half_depth) + 90; };
			Vec2 a = Mid(i->line.from), b = Mid(i->line.to); const Vec2 u = (b - a).Unit(); a = a + u * Out(i->line.from); b = b - u * Out(i->line.to);
			const double direct = (b - a).Length();
			if (direct < 700) continue;
			RouteWish wish; wish.kind = rail ? Kind::Track : Kind::Road; wish.a = a; wish.b = b;
			Route way;
			double best = 1e18; std::vector<Plan> plans;
			for (int manner = 0; manner < (rail ? 3 : 1); manner++) {
				wish.manner = rail ? manner : -1;
				way = FindRoute(w.land, *w.net, *around, wish);
				if (way.drafts.empty()) continue;
				NetworkPtr base = w.net; std::vector<Plan> all; double sum = 0; bool ok = true;
				for (size_t k = 0; k < way.drafts.size() && ok; k++) {
					Draft d = way.drafts[k];
					if (k) { d.ax = Mm(all.back().line.back().x); d.ay = Mm(all.back().line.back().y); }
					all.push_back(MakePlan(w.land, *base, {}, d, around.get()));
					ok = all.back().ok; sum += double(all.back().cost); if (ok) base = all.back().after;
				}
				if (ok && sum < best) { best = sum; plans = std::move(all); }
			}
			if (plans.empty()) { continue; }
			done++;
			const Rules &rules = RulesOf(wish.kind, wish.road);
			double cost = 0, base = 0, bridge = 0, tunnel = 0, length = 0, wet = 0;
			for (const Plan &p : plans) {
				cost += double(p.cost); length += p.length;
				const double step = p.line.size() > 1 ? p.length / double(p.line.size() - 1) : 0;
				for (size_t k = 0; k + 1 < p.line.size(); k++) {
					if (p.state[k] == 1) { bridge += step * (0.68 + 0.04 * std::max(0.0, p.line[k].z - p.ground[k])) * double(rules.bridge) * SpecOf(p.bridge).price / 1000; wet += step; }
					else if (p.state[k] == 3) tunnel += step * double(rules.bridge) * 1.7;
					else base += step * double(rules.price);
				}
			}
			const double other = cost - base - bridge - tunnel;
			double room, kmh, running, price; int most;
			if (rail) { const Trainful t(i->line.cargo, year); room = t.room; kmh = t.kmh; running = t.running; price = t.price; most = 4; }
			else { const RoadModel &m = RoadModels()[size_t(BestRoad(i->line.cargo, year))]; room = RoomFor(m, i->line.cargo); kmh = m.kmh; running = double(m.running); price = double(m.price); most = 1; }
			std::printf("LINE s%d c%d y%d %s %s metres %.0f way %.0f base %.0f bridge %.0f tunnel %.0f other %.0f bridged %.0f units %.0f", seed, climate, year, rail ? "train" : kind == int(RivalLine::Kind::Coach) ? "coach" : "truck", i->line.cargo == Cargo::People ? "people" : std::string(SpecOf(i->line.cargo).name).substr(0, 5).c_str(), i->metres, length, base / 1e5, bridge / 1e5, tunnel / 1e5, other / 1e5, wet, i->units);
			for (int n = 1; n <= most; n++) {
				const Outlook o = OutlookOf(i->line.kind, i->line.cargo, i->units, i->metres, room, kmh, running, 1, n);
				std::printf(" | n%.0f profit %.0f run %.0f cars %.0f fixed %.0f", o.count, o.profit / 1e5, o.count * running / 1e5, o.count * price / 1e5, rail ? 756 + (o.count - 1) * 600 : 150.0);
			}
			std::printf("\n");
		}
	}
	return 0;
}
