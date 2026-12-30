// Trial copy only, see great.h.
#include "rv/world.h"
#include "rv/town.h"
#include <cstdio>
namespace rv {
void World::GreatMonth(TownData &t)
{
	static const bool on = Knob("G_ON", 0) != 0;
	static const double price = Knob("G_PRICE", 100) / 100, gap = Knob("G_GAP", 6), carts = Knob("G_CARTS", 10) / 100, wait = Knob("G_WAIT", 1), much = Knob("G_TONNES", 100) / 100;
	static const bool given = Knob("G_GIVEN", 0) != 0; // Only to measure: each town has the works that suit its size already.
	static const double boost = Knob("G_BOOST", 100) / 100; // Only to measure: how fast each town grows.
	if (given) { t.speed = int32_t(t.speed * boost); GreatWork &x = this->economy->great[t.id]; if (!x.visits) { x.x = t.Centre().x + t.Radius() * 0.3; x.y = t.Centre().y; for (int k = 0; k < 4; k++) if (t.people >= GreatOf(k).people) x.visits += GreatOf(k).visits; } return; }
	if (!on) return;
	Economy &e = *this->economy;
	const int32_t day = e.clock.day;
	GreatWork &g = e.great[t.id];
	const double years = (day - g.since) / 365.0, now = double(e.costs_index) / 1e6;
	auto say = [&](const char *what) { std::printf("GREAT %d.%02d town %u people %d %s %s by %d, wants %s %.0f and %s %.0f\n", e.Today().year, e.Today().month, t.id, t.people, GreatOf(g.kind).name, what, g.patron, SpecOf(g.want[0]).name, g.need[0], SpecOf(g.want[1]).name, g.need[1]); };
	auto pay = [&] { e.Post(g.patron, Row::Towns, -int64_t(double(g.bill) * now)); g.steps++; };
	/* Most of it is in the bank, or comes in while it is built. */
	auto can = [&](const Company &c) { const double all = double(g.bill) * now * 5; return double(c.cash - c.loan) > all * 0.8 || (double(c.cash) > (double(g.bill) + 3e8) * now && c.years.size() > 1 && double(c.years[c.years.size() - 2].Profit()) * GreatOf(g.kind).years > all * 0.8); };
	auto busy = [&](uint8_t id) { int n = 0; for (auto &[town, o] : e.great) n += o.state == 2 && o.patron == id; return n; };
	if (g.state == 0 && day - g.ended > gap * 365 && t.GoodStops(day) > 0) {
		int kind = -1;
		for (int k = 3 - g.less; k >= 0 && kind < 0; k--) if (g.many[k] < 1 + (t.people - GreatOf(k).people) / 30000 && t.people >= GreatOf(k).people) kind = k;
		int open = 0;
		for (auto &[id, o] : e.great) open += o.state == 1;
		if (open >= std::max(2, int(this->towns->list.size()) / 12)) kind = -1;
		bool liked = false;
		for (auto &[id, o] : t.opinion) liked |= o >= 120;
		if (kind >= 0 && liked && t.random.Below(6) == 0) {
			/* What is made nearest: first something raw, then something from a works. */
			static const Cargo raw[] = {Cargo::Stone, Cargo::Wood, Cargo::Buttons}, fine[] = {Cargo::Planks, Cargo::Steel, Cargo::Copper, Cargo::Kites};
			auto nearest = [&](const Cargo *from, size_t n) { Cargo best = NOTHING; double far = 12000; for (size_t k = 0; k < n; k++) for (auto &[id, i] : e.industries) if (SlotsOf(i.kind).Out(from[k]) >= 0) if (const double d = (i.site->Middle() - t.Centre()).Length(); d < far) { far = d; best = from[k]; } return best; };
			g.kind = kind; g.state = 1; g.since = day; g.patron = 0; g.steps = 0; g.carts = 0;
			g.want[0] = nearest(raw, 3); for (auto &[id, i] : e.industries) if (SlotsOf(i.kind).Out(Cargo::Stone) >= 0 && (i.site->Middle() - t.Centre()).Length() < Knob("G_QUARRY", 4) * 1000) g.want[0] = Cargo::Stone; // Stone suits a building best.
			g.want[1] = nearest(fine, 4);
			if (g.want[0] == NOTHING) std::swap(g.want[0], g.want[1]);
			const double size = std::clamp(0.8 + 0.15 * (double(t.people) / GreatOf(kind).people - 1), 0.8, 1.25);
			for (int k = 0; k < 2; k++) { g.need[k] = GreatOf(kind).tonnes[k] * size * much; g.got[k] = 0; }
			if (g.want[1] == NOTHING || g.need[1] == 0) { g.need[0] += g.need[1]; g.need[1] = 0; g.want[1] = NOTHING; }
			g.bill = int64_t(GreatOf(kind).million * 1e8 * size * price / 5);
			say("asked");
		}
	} else if (g.state == 1) {
		if (years > 3) { say("not wanted"); g.state = 0; g.less = g.kind > 0 ? 4 - g.kind : 0; g.ended = day - int32_t((gap - 3) * 365); }
		else if (years >= wait) {
			int32_t most = 119;
			for (auto &[id, o] : t.opinion) if (auto c = e.companies.find(id); o > most && c != e.companies.end() && c->second.computer && can(c->second) && busy(id) < 2) { most = o; g.patron = id; }
			if (g.patron) {
				g.state = 2; g.since = g.last = day; g.x = t.Centre().x + t.Radius() * 0.3; g.y = t.Centre().y;
				for (Cargo c : g.want) if (c != NOTHING) g.takes |= 1ull << int(c);
				pay();
				say("began");
			}
		}
	} else if (g.state == 2) {
		const double all = g.need[0] + g.need[1];
		double left = all * carts / 12;
		for (int k : {1, 0}) { const double put = std::min(std::max(0.0, g.need[k] - g.got[k]), left); g.got[k] += put; g.carts += put; left -= put; }
		const double share = all <= 0 ? 1 : (std::min(g.got[0], g.need[0]) + std::min(g.got[1], g.need[1])) / all, far = std::min(share, years / GreatOf(g.kind).years);
		auto c = e.companies.find(g.patron);
		if (c == e.companies.end()) { say("lost its company"); g.state = 0; g.ended = day; }
		else {
			if (g.steps < 5 && far * 5 >= g.steps && double(c->second.cash) > double(g.bill) * now) { pay(); g.last = day; }
			if (g.steps == 5 && far >= 0.999) {
				g.many[g.kind]++; g.less = 0; g.state = 0; g.ended = day; g.visits += GreatOf(g.kind).visits; 
				this->towns->Judge(t.id, g.patron, 100);
				std::printf("GREAT %d.%02d town %u people %d %s opened by %d after %.1f years, %.0f t of %.0f t brought by companies, %s %.0f and %s %.0f, for %.1f million\n", e.Today().year, e.Today().month, t.id, t.people, GreatOf(g.kind).name, g.patron, years, all - g.carts, all, SpecOf(g.want[0]).name, g.got[0], SpecOf(g.want[1]).name, g.got[1], double(g.bill) * 5 / 1e8);
			}
		}
	}
	if (g.many[0] + g.many[1] + g.many[2] + g.many[3] > 0 && day - g.ended < 3 * 365 && g.state != 1) t.speed = t.speed * 2; // Three good years.
}
} // namespace rv
