// Riverfold: achievements.
#include "rvui/medals.h"
#include "firm.h"
#include <algorithm>
#include <bit>
#include <set>

namespace rvui {

using namespace rv;

namespace {
/** In the order of Feats(). */
enum Feat_ : int { Carried, Fleet, Trains, Roads, Ships, Planes, Kinds, Rails, Profit, Cash_, NoLoan, Run, First, Head, Bought, Years, Subsidies, Town, Greats, View, Founder, Safe, Learned, Won };
constexpr int64_t M = 100000000; // A million, in cents.
const char *const METALS[] = {"", "Bronze", "Silver", "Gold"};
const char *const GROUPS[] = {"On the move", "The company", "The country"};
}

const std::array<FeatSpec, FEATS> &Feats()
{
	static const std::array<FeatSpec, FEATS> ALL = {{
		{"People", "Carrier", "Carry travellers and goods with one company.", Measure::Count, {10000, 500000, 10000000}},
		{"Depot", "Large fleet", "Have many vehicles at the same time.", Measure::Count, {10, 75, 300}},
		{"Train", "On rails", "Have many trains at the same time.", Measure::Count, {1, 15, 75}},
		{"Bus", "On the road", "Have many buses, trucks and trams at the same time.", Measure::Count, {5, 40, 150}},
		{"Ship", "On the water", "Have many ships at the same time.", Measure::Count, {1, 8, 25}},
		{"Aircraft", "In the air", "Have many aircraft at the same time.", Measure::Count, {1, 8, 25}},
		{"Goods", "A bit of everything", "Bring many kinds of cargo in a quarter of a year.", Measure::Count, {3, 7, 11}},
		{"Track", "Track layer", "Own many kilometres of track.", Measure::Count, {10, 100, 400}},
		{"Report", "Good year", "Make a large profit in one year.", Measure::Money, {M / 10, M, 10 * M}},
		{"Money", "Money in the bank", "Have much money in the bank.", Measure::Money, {M, 10 * M, 100 * M}},
		{"Loan", "Debt free", "Pay back all that the company has borrowed.", Measure::Count, {1, 0, 0}},
		{"Up", "Well run", "Reach a high performance, out of 1,000.", Measure::Count, {300, 600, 900}},
		{"League", "Top of the league", "Stand above other companies at the top of the league.", Measure::Count, {1, 3, 6}},
		{"Headquarters", "A place of our own", "Build headquarters, and let them grow.", Measure::Count, {1, 3, 5}},
		{"Companies", "Takeover", "Buy other companies.", Measure::Count, {1, 2, 4}},
		{"Calendar", "Here to stay", "Keep one company going for many years.", Measure::Years, {10, 40, 100}},
		{"Subsidy", "First on the line", "Be the first on lines with a subsidy.", Measure::Count, {1, 5, 20}},
		{"Towns", "City builder", "Carry the people of a town until it is a large city.", Measure::Count, {5000, 25000, 100000}},
		{"Stadium", "Great works", "Give towns a park, a theatre or another great work.", Measure::Count, {1, 3, 6}},
		{"Scenic", "Room with a view", "Run a line that people take for its view.", Measure::Count, {1, 0, 0}},
		{"Plant", "Founder", "Found new towns.", Measure::Count, {1, 2, 4}},
		{"Happy", "Safe journey", "Stay without an accident for years, with ten vehicles or more.", Measure::Years, {5, 15, 40}},
		{"Help", "Good student", "Finish the lessons.", Measure::Count, {1, 3, int64_t(Lesson::COUNT) - 1}},
		{"Goals", "The whole story", "Win a scenario.", Measure::Count, {1, 0, 0}},
	}};
	return ALL;
}

std::string NoMedals(const World &w)
{
	const Economy &e = *w.Money();
	if (w.Tale().used) return "The sandbox was used in this game, so it earns no achievements.";
	if (e.settings[Setting::Creative]) return "In Creative everything is free, so it earns no achievements.";
	if (e.settings[Setting::Unlimited]) return "Money has no end in this game, so it earns no achievements.";
	return "";
}

Reached FeatsOf(const World &w, uint8_t company)
{
	Reached out;
	auto &n = out.have;
	const Company *c = w.Money() ? Firm(w, company) : nullptr;
	if (!c || !NoMedals(w).empty()) return out;
	const Economy &e = *w.Money();
	out.counts = true; out.index = e.costs_index; out.year = e.Today().year; out.company = c->name;
	const Facts facts = OutsideOf(w).FactsOf(company);
	auto count = [&](const auto &all) { int64_t k = 0; for (auto &[id, u] : all) k += u.company == company; return k; };
	n[Carried] = c->delivered_ever; n[Fleet] = facts.vehicles;
	n[Trains] = count(w.Rail()->trains); n[Roads] = count(w.Roads()->vehicles); n[Ships] = count(w.Fleet()->ships); n[Planes] = count(w.Air()->planes);
	n[Kinds] = std::popcount(c->quarters.empty() ? c->now.kinds : c->quarters.back().kinds);
	n[Rails] = facts.track / 1000;
	for (const Year &y : c->years) if (y.year < c->years.back().year) n[Profit] = std::max(n[Profit], y.Profit()); // Not the one that still runs: its costs are to come.
	n[Cash_] = std::max<int64_t>(c->cash - c->loan, 0); // Borrowed money is not earned.
	n[NoLoan] = !c->loan && c->years.size() > 1;
	n[Head] = c->head.built ? c->head.size + 1 : 0;
	n[Years] = c->delivered_ever > 0 ? (e.clock.day - c->founded) / 365 : 0;
	n[View] = c->scenic;
	if (!c->quarters.empty()) {
		n[Run] = c->quarters.back().rating;
		int64_t above = 0;
		for (auto &[id, o] : e.companies) if (id != company && !o.quarters.empty()) { if (o.quarters.back().rating >= n[Run]) { above = 0; break; } above++; }
		n[First] = above;
	}
	for (auto &[id, t] : w.Cities()->list) if (const auto s = t.served.find(company); s != t.served.end() && s->second.people_month > 0) n[Town] = std::max<int64_t>(n[Town], t.people);
	int32_t safe = c->founded;
	if (const auto h = e.history.find(company); h != e.history.end()) for (const News &i : h->second) switch (i.kind) {
		case NewsKind::CompanyBought: n[Bought]++; break;
		case NewsKind::SubsidyWon: n[Subsidies]++; break;
		case NewsKind::GreatOpens: n[Greats]++; break;
		case NewsKind::TownNew: n[Founder]++; break;
		case NewsKind::StoryWon: n[Won]++; break;
		case NewsKind::Accident: safe = std::max(safe, i.day); break;
		default: break;
	}
	n[Safe] = facts.vehicles >= 10 ? (e.clock.day - safe) / 365 : 0;
	return out;
}
/** What does not come from a world. */
static void Learn(Reached &r, const Taste &taste) { r.have[Learned] = std::popcount(uint32_t(taste.lessons)); }

/** What a step asks in this world: prices rise through the years. 0: there is no such step. */
static int64_t NeedOf(const FeatSpec &f, int step, int64_t index) { const int64_t need = f.need[size_t(step)]; return f.measure == Measure::Money ? MulDiv(need, index, 1000000) : need; }
/** One with a single step is gold at once. */
static int LevelOf(const FeatSpec &f, int steps) { return steps <= 0 ? 0 : std::min(3, steps + 3 - f.Steps()); }

bool Earn(Reached now, Taste &taste, std::vector<MedalNote> *notes)
{
	if (!now.counts) return false;
	Learn(now, taste);
	bool some = false;
	for (int i = 0; i < FEATS; i++) {
		const FeatSpec &f = Feats()[size_t(i)];
		int steps = 0;
		while (steps < f.Steps() && now.have[size_t(i)] >= NeedOf(f, steps, now.index)) steps++;
		const int level = LevelOf(f, steps);
		auto known = std::find_if(taste.medals.begin(), taste.medals.end(), [&](const Medal &m) { return m.what == i; });
		if (level <= (known == taste.medals.end() ? 0 : known->level)) continue;
		if (known == taste.medals.end()) known = taste.medals.insert(known, Medal{});
		*known = {i, level, now.year, now.company};
		some = true;
		if (notes) notes->push_back({f.icon, f.name, level});
	}
	return some;
}

static Sheet Show(const World *w, const Ask &ask)
{
	Sheet s;
	s.title = "Achievements"; s.icon = "Medal"; s.company = w ? ask.company : 0;
	static const Taste NONE;
	const Taste &taste = ask.taste ? *ask.taste : NONE;
	const std::string no = w ? NoMedals(*w) : "";
	Reached here = w ? FeatsOf(*w, ask.company) : Reached{};
	Learn(here, taste);
	int got = 0, all = 0;
	for (int i = 0; i < FEATS; i++) {
		if (i % 8 == 0) { Part p; p.kind = Part::Kind::Medals; p.title = GROUPS[i / 8]; s.parts.push_back(std::move(p)); }
		const FeatSpec &f = Feats()[size_t(i)];
		const auto known = std::find_if(taste.medals.begin(), taste.medals.end(), [&](const Medal &m) { return m.what == i; });
		const int level = known == taste.medals.end() ? 0 : std::clamp(known->level, 0, 3), steps = level ? std::max(1, level - 3 + f.Steps()) : 0;
		got += steps; all += f.Steps();
		Row r;
		r.key = uint64_t(i) + 1;
		Cell name = Say(f.name);
		name.icon = f.icon; name.key = uint64_t(level); name.tip = f.about;
		if (level) name.tip += std::string("\n") + METALS[level] + ": " + std::to_string(known->year) + ", " + known->company;
		Cell below = Say("", Tone::Dim);
		if (steps < f.Steps()) {
			const int64_t need = NeedOf(f, steps, here.index), now = std::min(here.have[size_t(i)], need);
			const std::string goal = f.measure == Measure::Money ? Cash(need) : Count(need);
			name.tip += std::string("\n") + "Next, " + Lower(METALS[LevelOf(f, steps + 1)]) + ": " + (f.measure == Measure::Money ? Cash(now) + " of " + goal : f.measure == Measure::Years ? Count(now) + " of " + goal + " years" : Count(now) + " of " + goal);
			name.share = need > 0 ? double(now) / double(need) : 0;
			below.text = need == 1 ? "Not yet" : f.measure == Measure::Money || need >= 100000 || !here.counts ? goal : Count(now) + " of " + goal;
			if (need != 1 && f.measure == Measure::Years) below.text += " years";
		} else { below.text = std::to_string(known->year); below.tone = Tone::Warning; }
		r.cells = {std::move(name), std::move(below)};
		s.parts.back().rows.push_back(std::move(r));
	}
	Part words;
	words.kind = Part::Kind::Facts;
	Cell sum = Say(Count(got) + " of " + Count(all));
	sum.share = all ? double(got) / all : 0;
	words.rows.push_back(Fact("Reached in all your games", sum));
	words.rows.back().cells[0].icon = "Medal";
	s.parts.insert(s.parts.begin(), std::move(words));
	Part rule;
	if (!no.empty()) { rule.rows.push_back(Sentence(no, Tone::Warning)); rule.rows.back().cells[0].icon = "Info"; }
	rule.rows.push_back(Sentence("Medals belong to you and stay on this computer, whatever happens to a company or a saved game. Point at one to read what it asks.", Tone::Dim));
	s.parts.push_back(std::move(rule));
	if (w) {
		Part more;
		more.kind = Part::Kind::Buttons;
		more.buttons.push_back(Press(1, "Story", "History book", "What your company did, year after year", Go(Open(ask, Window::History))));
		s.parts.push_back(std::move(more));
	}
	return s;
}
Sheet MakeMedals(const World &w, const Ask &ask) { return Show(&w, ask); }
Sheet MakeMedals(const Shelf &, const Ask &ask) { return Show(nullptr, ask); }

} // namespace rvui
