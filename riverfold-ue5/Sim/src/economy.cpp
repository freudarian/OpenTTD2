// Riverfold: how industries work, change, open and close, and how cargo is handed over and paid.
#include "rv/scenic.h"
#include "rv/addon.h"
#include "rv/economy.h"
#include "rv/tuning.h"
#include "rv/safe.h"

namespace rv {

/* ---------------------------------------------------------------- Settings and time */

const SettingSpec &SpecOf(Setting setting)
{
	static const SettingSpec specs[SETTINGS] = {
		{"Climate", "Mild, north, south or toy world.", 0, 3, false, {0, 0, 0}},
		{"First year", "The year in which the game starts.", 1850, 2100, false, {1925, 1925, 1925}},
		{"Final year", "The final result is shown after this year. You can go on after it. 0: never.", 0, 3000, true, {2050, 2050, 2050}},
		{"Number of industries", "Per cent of the normal number.", 0, 400, true, {120, 100, 80}},
		{"Changes of production", "Frozen, smooth, or lively with jumps.", 0, 2, true, {1, 1, 1}},
		{"New industries by companies", "Not possible, on a place that you choose, mines only by searching, or both.", 0, 3, true, {3, 3, 2}},
		{"Loan at the start", "In thousands.", 0, 100000, false, {12000, 9000, 8000}},
		{"Highest loan", "In thousands. It rises with the costs.", 0, 1000000, true, {30000, 20000, 14000}},
		{"Interest", "In hundredths of a per cent for each year.", 0, 2000, true, {200, 350, 550}},
		{"Building costs", "Everything that you build or buy. 100: normal, 165: slow, 300: very slow.", 10, 500, true, {100, 100, 100}},
		{"Running costs", "Per cent of the normal costs.", 10, 500, true, {80, 100, 130}},
		{"Unlimited money", "You can always pay, also without money.", 0, 1, true, {0, 0, 0}},
		{"Creative", "Everything is free.", 0, 1, true, {0, 0, 0}},
		{"Inflation", "Costs rise faster than payments.", 0, 1, true, {0, 0, 1}},
		{"Recessions", "Now and then everybody makes half for some months.", 0, 1, true, {0, 0, 1}},
		{"Costs of large networks", "Tracks, roads, signals, canals and airports cost money each month.", 0, 1, true, {0, 0, 1}},
		{"Subsidies", "Extra payment for the first connection between two places.", 0, 1, true, {1, 1, 1}},
		{"Payment with a subsidy", "Per cent of the normal payment.", 150, 500, true, {400, 300, 200}},
		{"Years of a subsidy", "How long the winner gets it.", 1, 10, true, {2, 1, 1}},
		{"Buying healthy companies", "Without this only companies in trouble can be bought.", 0, 1, true, {0, 0, 0}},
		{"Breakdowns", "None, few or many.", 0, 2, true, {0, 1, 2}},
		{"Councils", "Friendly, normal or strict.", 0, 2, true, {0, 1, 2}},
		{"Computer rivals", "The largest number.", 0, 14, true, {0, 2, 4}},
		{"Disasters", "Rare accidents.", 0, 1, true, {0, 0, 0}},
		{"Length of a day", "Of the calendar, in twentieths of a second. 0: the calendar stands still. Money and vehicles go on as usual.", 0, 5000, true, {tune::DAY_TICKS, tune::DAY_TICKS, tune::DAY_TICKS}},
		{"Level crossings", "Whether new roads and tracks may cross at the same height. 0: only with a bridge or a tunnel.", 0, 1, true, {1, 1, 1}},
		{"Flooding", "Water runs into low land when its bank is dug away. 0: it stays where it is.", 0, 1, true, {1, 1, 1}},
		{"Most trains", "For each company.", 0, 5000, true, {1000, 1000, 1000}},
		{"Most road vehicles", "For each company.", 0, 5000, true, {1000, 1000, 1000}},
		{"Most ships", "For each company.", 0, 5000, true, {500, 500, 500}},
		{"Most aircraft", "For each company.", 0, 5000, true, {300, 300, 300}},
		{"Stops on roads of others", "Whether you can build a stop on a road of another company. The owner cannot remove that piece of road then.", 0, 1, true, {0, 0, 0}},
		{"Airports near towns", "0: as many as you like. 1: a town only bears so much noise. 2: a fixed number for each town.", 0, 2, true, {1, 1, 1}},
		{"Airports for each town", "When that is a fixed number.", 1, 20, true, {2, 2, 2}},
		{"Months until a rival starts", "Before the first one, and between two of them.", 1, 240, true, {18, 12, 6}},
		{"How good rivals are", "Slow and careless, normal, or quick and sharp. For those that start from now on.", 0, 2, true, {0, 1, 2}},
		{"Characters of rivals", "0: all kinds. Or only buses in towns, buses between towns, trucks, trains, ships, or aircraft.", 0, 6, true, {0, 0, 0}},
		{"Pace of aircraft", "How many times slower than on paper they fly, of what is above 150 km/h. 1: as on paper.", 1, 4, true, {3, 3, 3}},
		{"Accidents of aircraft", "Never, rare, or as often as the risk is.", 0, 2, true, {0, 1, 2}},
		{"Range of aircraft", "Whether an order can be too far away.", 0, 1, true, {1, 1, 1}},
		{"Old wagons slow engines", "Whether a train is only as fast as its slowest wagon. Otherwise only the engine counts.", 0, 1, true, {1, 1, 1}},
		{"Share cargo", "Vehicles that wait for the same cargo share what comes in. Otherwise the one that came first is filled first.", 0, 1, true, {0, 0, 0}},
		{"Walking to stations", "0: straight ahead, also across a river. 1: water without a bridge keeps people away. 2: tracks too, so a station needs an entrance on each side.", 0, 2, true, {1, 1, 1}},
		{"Longest train", "In metres. Trains that are longer already may stay.", 40, int32_t(tune::TRAIN_LONGEST), true, {int32_t(tune::TRAIN_LONGEST), int32_t(tune::TRAIN_LONGEST), int32_t(tune::TRAIN_LONGEST)}},
		{"Weight of trains", "For the engines, in per cent. More asks for stronger engines or shorter trains.", 25, 400, true, {80, 100, 130}},
		{"Hills for trains", "How much a slope pulls, in per cent. 100: as in the real world.", 0, 300, true, {70, 100, 130}},
		{"Old models stay for sale", "Whether models can still be bought after their last year. Nobody makes parts for them any more, so they break down more often.", 0, 1, true, {0, 0, 0}},
		{"Share of the first vehicle", "When cargo changes to another vehicle on its way: how much of what the way so far is worth the vehicle gets that brought it, in per cent. The last one gets the rest.", 25, 100, true, {100, 100, 100}},
		{"Rivals with road vehicles", "Whether companies of the computer may begin new lines with buses, trucks and trams. What they have stays.", 0, 1, true, {1, 1, 1}},
		{"Rivals with trains", "Whether companies of the computer may begin new railways. What they have stays.", 0, 1, true, {1, 1, 1}},
		{"Rivals with ships", "Whether companies of the computer may begin new lines with ships. What they have stays.", 0, 1, true, {1, 1, 1}},
		{"Rivals with aircraft", "Whether companies of the computer may begin new lines with aircraft. What they have stays.", 0, 1, true, {1, 1, 1}},
		{"Real stocks", "Harder: a works needs all its supplies together, and takes no more when its stores are full. Otherwise it takes everything, and makes something of each supply by itself.", 0, 1, false, {0, 0, 1}},
		{"Bribes", "Whether companies may offer a council money in secret.", 0, 1, true, {1, 1, 1}},
		{"Exclusive rights", "Whether a company may ask that only its stations get people and mail of a town. Rights that somebody has already stay until their year is over.", 0, 1, true, {1, 1, 1}},
		{"Giving money", "Whether companies may give each other money.", 0, 1, true, {1, 1, 1}},
	};
	return specs[std::min(int(setting), SETTINGS - 1)];
}

static bool Leap(int32_t y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }
static int32_t DaysBefore(int32_t year) { int32_t y = year - 1; return y * 365 + y / 4 - y / 100 + y / 400; }
static constexpr int32_t MONTHS[13] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365};
static int32_t Before(int32_t month, bool leap) { return MONTHS[month] + (leap && month >= 2); }

Date DateOf(int32_t day)
{
	Date d;
	d.year = int32_t(int64_t(day) * 400 / 146097) + 1;
	while (DaysBefore(d.year) > day) d.year--;
	while (DaysBefore(d.year + 1) <= day) d.year++;
	d.day_of_year = day - DaysBefore(d.year);
	d.month = 1;
	while (Before(d.month, Leap(d.year)) <= d.day_of_year) d.month++;
	d.day = d.day_of_year - Before(d.month - 1, Leap(d.year)) + 1;
	return d;
}

int32_t DayOf(int32_t year, int32_t month, int32_t day) { return DaysBefore(year) + Before(month - 1, Leap(year)) + day - 1; }

std::string TextOf(const Date &d)
{
	static const char *names[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
	return std::to_string(d.day) + " " + names[d.month - 1] + " " + std::to_string(d.year);
}

/* ---------------------------------------------------------------- Start, saving, fingerprint */

Economy::Economy(uint64_t seed, const Settings &chosen, const Area &area) : settings(chosen), area(area)
{
	this->random.state = seed;
	for (int i = 0; i < SETTINGS; i++) this->settings.value[i] = std::clamp(this->settings.value[i], SpecOf(Setting(i)).least, SpecOf(Setting(i)).most);
	this->first_day = this->clock.day = this->clock.calendar = DayOf(this->settings[Setting::FirstYear], 1, 1);
}

uint64_t Economy::Digest() const { Hasher h; h(*this); return h.hash; }

std::vector<uint8_t> Economy::Save() const
{
	Saver s;
	s(*this);
	return Sealed(std::move(s));
}

bool Economy::Healthy() const
{
	for (int i = 0; i < SETTINGS; i++) if (this->settings.value[i] < SpecOf(Setting(i)).least || this->settings.value[i] > SpecOf(Setting(i)).most) return false;
	if (this->clock.day < 0 || this->clock.calendar < 0 || this->costs_index <= 0 || this->pay_index <= 0) return false;
	for (auto &[id, i] : this->industries) {
		if (id == 0 || id >= this->next_industry || i.id != id || i.level <= 0 || i.site->id != id || i.site->kind != i.kind) return false;
		for (size_t s = 0; s < SlotsOf(i.kind).in.size(); s++) if (i.in[s] < 0 || this->RoomFor(i, int(s)) < 0) return false;
		for (size_t s = 0; s < SlotsOf(i.kind).out.size(); s++) if (i.out[s] < 0 || (i.out[s] > MostOut(i.kind, int(s)) && (this->settings[Setting::RealStocks] || SpecOf(i.kind).type == WorksClass::Producer))) return false;
	}
	for (auto &[id, c] : this->companies) if (id == 0 || c.id != id || c.head.size > 4 || c.years.empty() || c.years.back().start + c.years.back().Total() != c.cash) return false;
	return true;
}

bool Economy::Restore(const std::vector<uint8_t> &bytes)
{
	/* The checks after this one are for saves that a wrong version has written. */
	std::vector<uint8_t> inside;
	if (!Unseal(bytes, inside)) return false;
	Economy copy = *this;
	Loader l(inside);
	l(copy);
	if (!l.Good() || !l.AtEnd() || !copy.Loaded()) return false;
	*this = std::move(copy);
	return true;
}

bool Economy::Loaded()
{
	if (!this->Healthy()) return false;
	this->RebuildSites();
	return true;
}

void Economy::RebuildSites()
{
	auto list = std::make_shared<std::vector<SitePtr>>();
	for (auto &[id, i] : this->industries) list->push_back(i.site);
	this->sites = list;
}

uint32_t Economy::Insert(Works kind, int32_t x, int32_t y)
{
	Industry i;
	i.id = this->next_industry++; i.kind = kind; i.name = SpecOf(kind).name; i.state = WorkState::Waiting; i.opens = this->clock.day;
	auto site = std::make_shared<WorksSite>();
	site->id = i.id; site->kind = kind; site->x = x; site->y = y;
	i.site = site;
	this->industries.emplace(i.id, i);
	this->RebuildSites();
	return i.id;
}

/* ---------------------------------------------------------------- Words */

static std::string Capital(std::string text) { if (!text.empty() && text[0] >= 'a' && text[0] <= 'z') text[0] = char(text[0] - 32); return text; }
/** "a, b and c" */
static std::string Listed(const std::vector<Cargo> &kinds, const char *last)
{
	std::string out;
	for (size_t i = 0; i < kinds.size(); i++) out += (i == 0 ? "" : i + 1 == kinds.size() ? std::string(" ") + last + " " : ", ") + SpecOf(kinds[i]).name;
	return out;
}

void Economy::Tell(NewsKind kind, int weight, uint8_t company, Party about, int32_t x, int32_t y, std::string text, std::string who, uint8_t actor, int32_t number)
{
	this->news.push_back({this->next_news++, this->clock.calendar, kind, uint8_t(weight), company, about, x, y, std::move(text), std::move(who), actor, number});
	this->Remember(this->news.back());
	if (this->news.size() > 400) this->news.pop_front();
}

bool ForBook(const News &n)
{
	switch (n.kind) {
		case NewsKind::FirstArrival: case NewsKind::IndustryPlanned: case NewsKind::SubsidyWon: case NewsKind::ScenicLine: case NewsKind::GreatOpens: case NewsKind::TownNew: case NewsKind::TownBribe: case NewsKind::RightsGiven:
		case NewsKind::CompanyBought: case NewsKind::CompanyForSale: case NewsKind::CompanyClosed: case NewsKind::Accident: case NewsKind::GoalDone: case NewsKind::StoryWon: case NewsKind::StoryLost: case NewsKind::Milestone: return n.actor != 0;
		case NewsKind::VehicleOffer: return n.actor && !n.company; // Only when the company has said yes.
		default: return false;
	}
}

void Economy::Remember(const News &n)
{
	if (!ForBook(n)) return;
	std::deque<News> &book = this->history[n.actor];
	book.push_back(n);
	if (book.size() > HISTORY) book.erase(book.begin() + HISTORY_BEGIN);
}

void Economy::Reach(uint8_t company, int32_t feat, int weight, const std::string &text, int32_t last, Party about, int32_t x, int32_t y)
{
	if (auto h = this->history.find(company); h != this->history.end()) for (const News &n : h->second) if (n.kind == NewsKind::Milestone && n.number >= feat && n.number <= std::max(feat, last)) return;
	const std::string name = rv::ItemOf(this->companies, company).name;
	this->Tell(NewsKind::Milestone, weight, company, about.type == Party::Type::None ? Party{Party::Type::Head, company} : about, x, y, name + text, name, company, feat);
}

void Economy::TellServed(const Industry &i, NewsKind kind, const std::string &text)
{
	for (auto &[company, day] : i.companies) if (this->companies.contains(company)) this->Tell(kind, 1, company, {Party::Type::Industry, i.id}, i.site->x, i.site->y, text, i.name);
}

std::string Economy::NameOf(const Party &p, const Place &place) const
{
	if (p.type == Party::Type::Industry) { auto i = this->industries.find(p.id); return i == this->industries.end() ? "an industry that has closed" : i->second.name; }
	if (p.type == Party::Type::Head) { auto c = this->companies.find(uint8_t(p.id)); return c == this->companies.end() ? "a company that has closed" : "Headquarters of " + c->second.name; }
	for (const TownSpot &t : place.towns) if (t.id == p.id) return t.name;
	return "somewhere";
}

std::string Economy::StatusOf(const Industry &i) const
{
	const Slots &slots = SlotsOf(i.kind);
	const WorksSpec &spec = SpecOf(i.kind);
	switch (i.state) {
		case WorkState::Building: return "It is being built, and opens on " + TextOf(DateOf(this->clock.calendar + std::max(0, i.opens - this->clock.day))) + ".";
		case WorkState::Working:
			if (i.blocked && spec.recipes[0].out[1].amount) {
				std::vector<Cargo> full;
				for (size_t s = 0; s < slots.out.size(); s++) if (i.blocked >> s & 1) full.push_back(slots.out[s]);
				return "It works, but nobody collects enough of the " + Listed(full, "and") + ". What does not fit in the store is lost.";
			}
			return this->recession > 0 ? "It works at half speed because of the recession." : "It works.";
		case WorkState::Resting: return !this->settings[Setting::RealStocks] ? "It rests, because no station collects the " + Listed(slots.out, "and") + "." : "It rests. Its store is full, and no station collects the " + Listed(slots.out, "and") + ".";
		case WorkState::Full: {
			std::vector<Cargo> full;
			for (size_t s = 0; s < slots.out.size(); s++) if (i.blocked >> s & 1) full.push_back(slots.out[s]);
			return "It stands still, because its store for " + Listed(full, "and") + " is full.";
		}
		default: break;
	}
	if (LikeOf(i.kind) == Works::LumberWorks) return "It stands still, because there are no trees left around it.";
	/* With one recipe that needs two things, say which one is there. */
	std::vector<Cargo> has, waits;
	const std::vector<Cargo> needs = NeedsOf(i.kind, Climate(this->settings[Setting::Climate]));
	for (size_t s = 0; s < slots.in.size(); s++) if (std::find(needs.begin(), needs.end(), slots.in[s]) != needs.end()) (i.missing >> s & 1 ? waits : has).push_back(slots.in[s]);
	if (!this->settings[Setting::RealStocks]) return "Nobody has brought anything lately. It takes " + Listed(waits, "and") + ".";
	const bool together = spec.recipes[0].in[1].amount > 0;
	if (together && !has.empty()) return "Has " + Listed(has, "and") + ", waits for " + Listed(waits, "and") + ".";
	return "Waits for " + Listed(waits, together ? "and" : "or") + ".";
}

int32_t Economy::RoomFor(const Industry &i, int slot) const { return (this->settings[Setting::RealStocks] ? MostIn(i.kind, slot) : tune::TAKES_ALL) - i.in[size_t(slot)]; }

bool Economy::Crowded(const Industry &i, int slot) const
{
	if (!this->settings[Setting::RealStocks]) return false;
	const bool idle = i.state == WorkState::Full || i.state == WorkState::Waiting; // Then a little room comes back all the time.
	return i.in[size_t(slot)] >= MostIn(i.kind, slot) * (idle ? 7 : 8) / 8;
}

int Economy::LifeOf(const Industry &i) const
{
	if (i.state == WorkState::Building) return 0;
	int64_t some = 0, full = 0;
	Industry::Month m = i.past.empty() ? i.now : i.past.back();
	if (SpecOf(i.kind).type == WorksClass::Producer) {
		if (this->clock.day - i.last_taken > tune::AWAKE_DAYS) return 0;
		for (int s = 0; s < Industry::OUTS; s++) { some += std::max(m.taken[s], i.now.taken[s]); full += m.could[s]; }
		return int(std::clamp<int64_t>(full ? some * 100 / full : 20, 20, 100));
	}
	if (i.state != WorkState::Working) return 0;
	for (int s = 0; s < Industry::INS; s++) some += std::max(m.used[s], i.now.used[s]);
	for (const Recipe &r : SpecOf(i.kind).recipes) { int64_t sum = 0; for (Recipe::Flow f : r.in) sum += int64_t(f.amount) * r.rounds; full = std::max(full, sum); }
	/* A factory is at full life with a third of its greatest speed, because one good mine gives about a quarter. */
	return int(std::clamp<int64_t>(full ? some * 300 / full : 0, some > 0 ? 20 : 0, 100));
}

/* ---------------------------------------------------------------- Opening and closing */

SitePlan Economy::Plan(Works kind, int32_t x, int32_t y, const Place &place, int32_t turn, bool show) const
{
	SitePlan plan = PlanSite(place, *this->sites, this->area, kind, x, y, Hash(x, y, uint32_t(kind) * 77 + 5), turn, show);
	plan.cost = this->Cost(plan.cost);
	const WorksSpec &spec = SpecOf(kind);
	double round = Vec2{double(spec.half_width), double(spec.half_depth)}.Length();
	if (plan.ok) for (auto &[id, c] : this->companies) {
		if (!c.head.built || (Vec2{c.head.x / 1000.0, c.head.y / 1000.0} - plan.site.Middle()).Length() > round + 22) continue;
		plan.ok = false;
		plan.problem = "The headquarters of " + c.name + " is in the way.";
		plan.where = {c.head.x / 1000.0, c.head.y / 1000.0, c.head.z};
	}
	return plan;
}

uint32_t Economy::Open(const SitePlan &plan, Outside &outside, int days)
{
	Industry i;
	i.id = this->next_industry++;
	i.kind = plan.site.kind;
	auto site = std::make_shared<WorksSite>(plan.site);
	site->id = i.id;
	i.site = site;
	i.opens = this->clock.day + days;
	i.state = days > 0 ? WorkState::Building : WorkState::Waiting;
	i.change_day = this->clock.day;
	/* Mines differ from the start. */
	if (SpecOf(i.kind).type == WorksClass::Producer) { int32_t more = int32_t(this->random.Below(601)); i.level = 700 + more; }
	Place place = outside.Here();
	const TownSpot *near = nullptr;
	double best = 1e18;
	for (const TownSpot &t : place.towns) { double d = (t.centre - site->Middle()).Length(); if (d < best) { best = d; near = &t; } }
	std::string name = Capital(SpecOf(i.kind).name) + (near ? (best < near->radius ? " in " : " near ") + near->name : "");
	auto taken = [&](const std::string &n) { for (auto &[id, o] : this->industries) if (o.name == n) return true; return false; };
	i.name = name;
	for (int n = 2; taken(i.name); n++) i.name = name + " " + std::to_string(n);
	if (LikeOf(i.kind) == Works::LumberWorks) {
		/* The woods around it, from a few samples. */
		double woods = 0;
		for (int k = 0; k < 48; k++) { Vec2 q = site->Middle() + Vec2{Cos(k * 2.4), Sin(k * 2.4)} * (30 + 6.5 * k); woods += place.Woods(q); }
		i.trees = i.trees_full = int32_t(woods * 200);
	}
	uint32_t id = i.id;
	this->industries.emplace(id, std::move(i));
	this->RebuildSites();
	outside.SiteChanged({Party::Type::Industry, id});
	return id;
}

void Economy::Close(uint32_t id, Outside &outside, const std::string &why)
{
	Industry i = rv::ItemOf(this->industries, id);
	const Slots &slots = SlotsOf(i.kind);
	for (size_t s = 0; s < slots.out.size(); s++) this->lost[int(slots.out[s])] += i.out[s];
	if (!why.empty()) this->Tell(NewsKind::IndustryCloses, 2, 0, {Party::Type::Industry, id}, i.site->x, i.site->y, i.name + " closes. " + why, i.name);
	this->industries.erase(id);
	Party gone{Party::Type::Industry, id};
	std::erase_if(this->subsidies, [&](const auto &s) { return s.second.from == gone || s.second.to == gone; });
	std::erase_if(this->flows, [&](const auto &f) { return f.first.from == gone || f.first.to == gone; });
	this->RebuildSites();
	outside.SiteChanged(gone);
}

int Economy::Target() const
{
	if (this->map_sites > 0) return this->map_sites * this->settings[Setting::Industries] / 100;
	double km = (this->area.x1 - this->area.x0) * (this->area.y1 - this->area.y0) / 1e6;
	/* Small maps need a few more, or no chain would be complete. */
	return int((km / tune::LAND_FOR_ONE + 5) * this->settings[Setting::Industries] / 100);
}

Works Economy::NextKind(const std::vector<bool> &skip)
{
	Climate climate = Climate(this->settings[Setting::Climate]);
	std::vector<int> have(size_t(WorksEnd()), 0);
	for (auto &[id, i] : this->industries) have[int(i.kind)]++;
	std::array<bool, MOST_CARGOS> made{}, taken{};
	for (int k = 0; k < WorksEnd(); k++) if (have[k]) { for (Cargo c : SlotsOf(Works(k)).out) made[int(c)] = true; for (Cargo c : SlotsOf(Works(k)).in) taken[int(c)] = true; }
	Works best = Works::COUNT;
	int64_t most = 0;
	for (int k = 0; k < WorksEnd(); k++) {
		if (!LivesIn(Works(k), climate) || skip[k] || !InTime(Works(k), this->Today().year)) continue;
		const Slots &slots = SlotsOf(Works(k));
		int64_t score = int64_t(SpecOf(Works(k)).often) * 1000 / (have[k] + 1);
		/* Chains must be complete: first the ones that somebody waits for, and nothing without supplies. */
		bool wanted = false, useful = slots.in.empty();
		for (Cargo c : slots.in) { useful |= made[int(c)] || slots.Out(c) >= 0; wanted |= made[int(c)] && !taken[int(c)] && !TownTakes(c); }
		for (Cargo c : slots.out) wanted |= taken[int(c)] && !made[int(c)];
		/* Gold needs a bank, and a bank needs a town with streets. So the bank must come first. */
		for (Cargo c : slots.out) if (!taken[int(c)] && !TownTakes(c)) {
			std::vector<Works> takers = TakersOf(c, climate);
			if (std::all_of(takers.begin(), takers.end(), [&](Works w) { return w != Works(k) && SpecOf(w).siting == Siting::InTown; })) score = 0;
		}
		if (!useful) score /= 20;
		if (wanted) score *= 10;
		uint32_t chance = this->random.Below(500);
		score = score * (750 + chance) / 1000;
		if (score > most) { most = score; best = Works(k); }
	}
	return best;
}

/** The place itself, or one a little beside it. */
uint32_t Economy::OpenNear(Works kind, Vec2 p, Outside &outside, int days)
{
	for (int n = 0; n < 14; n++) {
		double turn = n * 2.4, far = n * 14;
		Vec2 q = p + Vec2{Cos(turn), Sin(turn)} * far;
		SitePlan plan = this->Plan(kind, int32_t(std::lround(q.x)) * 1000, int32_t(std::lround(q.y)) * 1000, outside.Here());
		if (plan.ok) return this->Open(plan, outside, days);
	}
	return 0;
}

std::vector<const TownSpot *> Economy::DryTowns(const Place &place, int least, bool served) const
{
	std::vector<const TownSpot *> out;
	if (place.map) for (const TownSpot &t : place.towns) if (t.people >= least && place.map->GroundAt(t.centre.x, t.centre.y, place.Height(t.centre)).desert > 0.5) {
		if (served || std::none_of(this->industries.begin(), this->industries.end(), [&](const auto &i) { return LikeOf(i.second.kind) == Works::WaterTower && (i.second.site->Middle() - t.centre).Length() < t.radius; })) out.push_back(&t);
	}
	return out;
}

uint32_t Economy::OpenAnywhere(Works kind, Outside &outside, int attempts, int days)
{
	Place place = outside.Here();
	if (SpecOf(kind).siting == Siting::InTown && place.towns.empty()) return 0;
	const Use use = UseOf(kind);
	if (place.map && use != Use::COUNT) {
		/* The map knows good places. */
		std::vector<Site> others;
		for (auto &[id, i] : this->industries) others.push_back({UseOf(i.kind), i.site->Middle(), 60});
		for (int n = 0; n < std::max(2, attempts / 12); n++) {
			Site found;
			if (!place.map->FindSite(use, 2000, others, this->random, found)) break;
			if (uint32_t id = this->OpenNear(kind, found.p, outside, days)) return id;
			others.push_back(found);
		}
		/* On a small map they would all be too close to each other. Then any place that suits. */
	}
	if (SpecOf(kind).siting == Siting::InTown) attempts *= 4; // Free places between houses are rare.
	/* Water towers stand where the wells are dry, first where there is none yet. */
	std::vector<const TownSpot *> towns;
	if (LikeOf(kind) == Works::WaterTower) for (const auto &[least, served] : {std::pair{tune::TOWER_PEOPLE, false}, {0, false}, {0, true}}) if (towns.empty()) towns = this->DryTowns(place, least, served);
	if (towns.empty()) for (const TownSpot &t : place.towns) towns.push_back(&t);
	for (int n = 0; n < attempts; n++) {
		double u = this->random.Below(1000000) / 1e6;
		double v = this->random.Below(1000000) / 1e6;
		Vec2 p{Lerp(this->area.x0, this->area.x1, u), Lerp(this->area.y0, this->area.y1, v)};
		if (SpecOf(kind).siting == Siting::InTown) {
			const TownSpot &t = *towns[this->random.Below(uint32_t(towns.size()))];
			p = t.centre + Vec2{Cos(u * 2 * PI), Sin(u * 2 * PI)} * (t.radius * 0.8 * v);
		}
		if (SpecOf(kind).siting == Siting::Shore) {
			/* Go in some direction until there is water, and a little back. */
			double turn = this->random.Below(1000000) / 1e6 * 2 * PI;
			Vec2 way{Cos(turn), Sin(turn)};
			int step = 0;
			if (place.Wet(p)) continue;
			while (step < 60) { p = p + way * 40; step++; if (p.x < this->area.x0 || p.y < this->area.y0 || p.x > this->area.x1 || p.y > this->area.y1) step = 60; else if (place.Wet(p)) break; }
			if (step >= 60) continue;
			while (place.Wet(p)) p = p - way * 5;
			p = p - way * (Vec2{double(SpecOf(kind).half_width), double(SpecOf(kind).half_depth)}.Length() + 15);
		}
		SitePlan plan = this->Plan(kind, int32_t(std::lround(p.x)) * 1000, int32_t(std::lround(p.y)) * 1000, place);
		if (plan.ok) return this->Open(plan, outside, days);
	}
	return 0;
}

uint32_t Economy::Begin(Works kind, Vec2 p, Outside &outside) { return this->OpenNear(kind, p, outside, 0); }

void Economy::Populate(Outside &outside)
{
	std::vector<bool> skip(size_t(WorksEnd()), false);
	this->map_sites = 0;
	for (int k = 0; k < WorksEnd(); k++) if (SpecOf(Works(k)).siting == Siting::InTown && LivesIn(Works(k), Climate(this->settings[Setting::Climate])) && this->Target() >= 20) for (int n = 0; n < 2; n++) this->OpenAnywhere(Works(k), outside, 300, 0);
	if (const MapPlan *map = outside.Here().map) {
		/* The map has the places, and chooses their number. Here each gets the kind that the chains need most. */
		this->map_sites = int32_t(map->Sites().size());
		const int most = this->Target();
		for (const Site &site : map->Sites()) {
			if (int(this->industries.size()) >= most) break;
			std::vector<bool> other(size_t(WorksEnd()), false);
			for (int k = 0; k < WorksEnd(); k++) other[k] = UseOf(Works(k)) != site.use;
			for (int tries = 0; tries < 2; tries++) {
				Works kind = this->NextKind(other);
				if (kind == Works::COUNT || this->OpenNear(kind, site.p, outside, 0)) break;
				other[int(kind)] = true;
			}
		}
	}
	int target = this->Target();
	auto fill = [&] {
		while (int(this->industries.size()) < target) {
			Works kind = this->NextKind(skip);
			if (kind == Works::COUNT) break;
			if (!this->OpenAnywhere(kind, outside, 300, 0)) skip[int(kind)] = true;
		}
	};
	fill();
	const Climate climate = Climate(this->settings[Setting::Climate]);
	/* Every larger town in the desert has its water tower, and somewhere there is a spring for them. */
	const MapPlan *land = outside.Here().map;
	if (climate == Climate::South && land && target > 0) {
		int towers = 0, springs = 0;
		for (int n = 0; n < 40 && !this->DryTowns(outside.Here(), tune::TOWER_PEOPLE).empty(); n++) if (!this->OpenAnywhere(Works::WaterTower, outside, 300, 0)) break;
		for (auto &[id, i] : this->industries) { towers += LikeOf(i.kind) == Works::WaterTower; springs += LikeOf(i.kind) == Works::Spring; }
		for (; springs < 1 + towers / 6; springs++) if (!this->OpenAnywhere(Works::Spring, outside, 1000, 0)) break;
	}
	/* On a small map something may still be made that nobody takes. Then there is one more. */
	std::vector<bool> useless(size_t(WorksEnd()), false); // No use here, because nobody takes what they make.
	for (int c = 0; c < CargosEnd() && target > 0; c++) {
		if (TownTakes(Cargo(c))) continue;
		bool made = false, taken = false;
		for (auto &[id, i] : this->industries) { made |= SlotsOf(i.kind).Out(Cargo(c)) >= 0; taken |= SlotsOf(i.kind).In(Cargo(c)) >= 0; }
		if (!made || taken) continue;
		std::vector<Works> takers = TakersOf(Cargo(c), climate);
		/* First the ones that need nothing else. */
		std::stable_sort(takers.begin(), takers.end(), [](Works a, Works b) { bool one = SpecOf(a).recipes[0].in[1].amount > 0, two = SpecOf(b).recipes[0].in[1].amount > 0; return one != two ? two : SpecOf(a).often > SpecOf(b).often; });
		bool opened = false;
		for (Works kind : takers) if (!useless[size_t(kind)] && this->OpenAnywhere(kind, outside, 1000, 0)) { opened = true; break; }
		if (opened) continue;
		/* No place for a taker, such as a refinery without any water. Then those go that make nothing else of use. */
		std::vector<uint32_t> idle;
		for (auto &[id, i] : this->industries) {
			const Slots &s = SlotsOf(i.kind);
			if (s.In(Cargo(c)) < 0 && !s.out.empty() && std::all_of(s.out.begin(), s.out.end(), [&](Cargo o) { return o == Cargo(c); })) idle.push_back(id);
		}
		const bool gone = !idle.empty() && idle.size() < this->industries.size();
		if (gone) for (uint32_t id : idle) { const size_t kind = size_t(rv::ItemOf(this->industries, id).kind); useless[kind] = skip[kind] = true; this->industries.erase(id); }
		this->RebuildSites();
		if (gone) fill();
		if (gone) c = -1; // One of them may have been the only one to take something else. Each round takes a kind away for good.
	}
}

/* ---------------------------------------------------------------- Work */

void Economy::Work(Industry &i, Outside &outside)
{
	const WorksSpec &spec = SpecOf(i.kind);
	const Slots &slots = SlotsOf(i.kind);
	const Party me{Party::Type::Industry, i.id};
	if (i.opens > this->clock.day) return;
	if (i.state == WorkState::Building) {
		this->Tell(NewsKind::IndustryOpens, 2, 0, me, i.site->x, i.site->y, i.name + " opens.", i.name);
		i.state = WorkState::Waiting;
		outside.SiteChanged(me);
	}
	const bool producer = spec.type == WorksClass::Producer;
	const int64_t speed = int64_t(producer ? i.level : 1000) * this->Activity() / 1000;
	constexpr int64_t ONE = 1000ll * tune::MONTH_TICKS;
	std::array<int32_t, Industry::OUTS> could{}, made{};
	i.missing = i.blocked = 0;
	const bool open = !producer && !this->settings[Setting::RealStocks]; // It takes everything, and makes something of it at once.
	if (open) for (size_t s = 0; s < slots.out.size(); s++) { this->lost[int(slots.out[s])] += i.out[s]; i.out[s] = 0; } // What no station took the last time.
	bool works = false, stuck = false;
	for (int r = 0; r < Industry::RECIPES; r++) {
		const Recipe &recipe = spec.recipes[r];
		if (recipe.rounds == 0) continue;
		if (const int32_t whole = recipe.in[0].amount + recipe.in[1].amount; open && whole > 0) {
			/* Each supply by itself, so that both together give what the recipe says. */
			for (Recipe::Flow f : recipe.in) if (f.amount) {
				const int s = slots.In(f.kind);
				/* Other recipes with the same supply get their part of it. */
				int64_t rounds = 0;
				for (int q = r; q < Industry::RECIPES; q++) for (Recipe::Flow g : spec.recipes[q].in) if (g.amount && g.kind == f.kind) rounds += spec.recipes[q].rounds;
				const int32_t can = int32_t(i.in[s] * int64_t(recipe.rounds) / std::max<int64_t>(rounds, 1)) / whole;
				i.in[s] -= can * whole;
				i.now.used[s] += can * whole;
				for (Recipe::Flow g : recipe.out) if (g.amount) { const int o = slots.Out(g.kind); i.out[o] += can * g.amount; made[o] += can * g.amount; could[o] += can * g.amount; this->made[int(g.kind)] += can * g.amount; }
			}
			continue;
		}
		i.round[r] += recipe.rounds * speed * tune::WORK_TICKS;
		int32_t wish = int32_t(i.round[r] / ONE), can = 1 << 20;
		i.round[r] %= ONE;
		for (Recipe::Flow f : recipe.in) if (f.amount) {
			int s = slots.In(f.kind);
			can = std::min(can, i.in[s] / f.amount);
			if (i.in[s] < f.amount) i.missing |= uint8_t(1 << s);
		}
		/* One product that nobody wants does not stop the others for ever: it goes on while there is room for one of them. */
		const bool makes = recipe.out[0].amount || recipe.out[1].amount;
		int32_t fits = makes ? 0 : can;
		for (Recipe::Flow f : recipe.out) if (f.amount) {
			int s = slots.Out(f.kind);
			int32_t room = (MostOut(i.kind, s) - i.out[s]) / f.amount;
			fits = std::max(fits, room);
			if (room < 1) i.blocked |= uint8_t(1 << s);
		}
		can = std::min(can, fits);
		/* It can make nothing. Its supplies slowly run down, so that vehicles still get rid of a part of what they bring. */
		if (can < 1) if (const int32_t gone = int32_t(this->clock.tick * recipe.rounds / (tune::WASTE * tune::MONTH_TICKS) - (this->clock.tick - tune::WORK_TICKS) * recipe.rounds / (tune::WASTE * tune::MONTH_TICKS)))
			for (Recipe::Flow f : recipe.in) if (f.amount) { const int s = slots.In(f.kind); i.in[s] -= std::clamp(i.in[s] - MostIn(i.kind, s) * 3 / 4, 0, gone * f.amount); }
		stuck |= makes && fits < 1; // A power station makes nothing that can be stored: it only waits.
		bool real = false; // Trees of the world itself.
		if (LikeOf(i.kind) == Works::LumberWorks) {
			if (can > 0 && wish > 0) if (int felled = outside.Fell(i.site->Middle(), tune::TREES_AROUND, std::min(can, wish) * tune::TREES_EACH); felled >= 0) { i.trees = felled; real = true; }
			/* Between two rounds the last number tells whether there are trees. */
			if (wish > 0) can = std::min(can, i.trees / tune::TREES_EACH); else if (i.trees < tune::TREES_EACH) can = 0;
		}
		works |= can > 0;
		can = std::min(can, wish);
		for (Recipe::Flow f : recipe.in) if (f.amount) { int s = slots.In(f.kind); i.in[s] -= can * f.amount; i.now.used[s] += can * f.amount; }
		for (Recipe::Flow f : recipe.out) if (f.amount) {
			int s = slots.Out(f.kind);
			const int32_t kept = std::min(can * f.amount, MostOut(i.kind, s) - i.out[s]);
			i.out[s] += kept;
			this->lost[int(f.kind)] += can * f.amount - kept;
			made[s] += can * f.amount;
			could[s] += (producer ? wish : can) * f.amount;
			this->made[int(f.kind)] += can * f.amount;
		}
		if (LikeOf(i.kind) == Works::LumberWorks && !real) i.trees = std::max(0, i.trees - can * tune::TREES_EACH);
	}
	if (open) {
		const auto came = [&](size_t s) { return i.now.got[s] > 0 || (!i.past.empty() && i.past.back().got[s] > 0); };
		for (size_t s = 0; s < slots.in.size(); s++) if (!came(s)) i.missing |= uint8_t(1 << s);
		i.state = this->clock.day - std::max(i.last_got, i.last_taken) <= tune::AWAKE_DAYS ? WorkState::Working : WorkState::Waiting;
	} else if (works || (stuck && !this->settings[Setting::RealStocks] && this->clock.day - i.last_taken <= tune::AWAKE_DAYS)) i.state = WorkState::Working;
	else if (stuck) i.state = producer && this->clock.day - i.last_taken > tune::AWAKE_DAYS ? WorkState::Resting : WorkState::Full;
	else i.state = WorkState::Waiting;

	/* Stations take their share. The rest stays in the store until there is no more room, or until the next time. */
	std::vector<Claim> claims;
	for (size_t s = 0; s < slots.out.size(); s++) {
		i.now.could[s] += could[s];
		i.now.made[s] += made[s];
		if (i.out[s] == 0) continue;
		claims.clear();
		outside.Claims(me, slots.out[s], claims);
		std::erase_if(claims, [](const Claim &c) { return c.rating <= 0; });
		if (claims.empty()) continue;
		int32_t best = 0;
		for (const Claim &c : claims) best = std::max(best, std::min(c.rating, 1000));
		int64_t flow = producer || open ? could[s] * 1000ll : made[s] * 1000ll + i.out[s] * 1000ll * tune::WORK_TICKS / (tune::DAY_TICKS * tune::DRAIN_DAYS);
		i.share[s] += flow * best / 1000 * (open ? 1000 : 1000 + tune::EXTRA_TAKE) / 1000;
		int32_t take = std::min(int32_t(i.share[s] / 1000), i.out[s]);
		i.share[s] = std::min<int64_t>(i.share[s] - take * 1000ll, 3000);
		if (take == 0) continue;
		i.out[s] -= take;
		i.now.taken[s] += take;
		i.last_taken = this->clock.day;
		std::vector<int32_t> parts = this->Divide(take, claims);
		for (size_t c = 0; c < claims.size(); c++) {
			if (parts[c] == 0) continue;
			i.companies[claims[c].company] = this->clock.day;
			Packet p;
			p.kind = slots.out[s]; p.amount = parts[c]; p.from = me; p.station = claims[c].station; p.x = claims[c].x; p.y = claims[c].y;
			outside.Arrive(claims[c].station, std::move(p));
		}
	}
}

/** Each station gets a part by its rating. Parts smaller than one are given by chance, so nobody is left out for ever. */
std::vector<int32_t> Economy::Divide(int32_t amount, const std::vector<Claim> &claims)
{
	int64_t all = 0;
	for (const Claim &c : claims) all += c.rating;
	std::vector<int32_t> out;
	int32_t left = amount;
	for (const Claim &c : claims) { out.push_back(int32_t(int64_t(amount) * c.rating / all)); left -= out.back(); }
	for (; left > 0; left--) {
		int64_t pick = this->random.Below(uint32_t(all));
		size_t n = 0;
		while (pick >= claims[n].rating) pick -= claims[n++].rating;
		out[n]++;
	}
	return out;
}

void Economy::WorkHead(Company &c, Outside &outside)
{
	if (!c.head.built) return;
	const Party me{Party::Type::Head, c.id};
	constexpr int64_t ONE = 1000ll * tune::MONTH_TICKS;
	std::vector<Claim> claims;
	for (int k = 0; k < 2; k++) {
		c.head.made[k] += int64_t(tune::HEAD_PEOPLE[c.head.size]) * (k ? 250 : 1000) * tune::WORK_TICKS;
		Cargo kind = k ? Cargo::Mail : Cargo::People;
		claims.clear();
		if (c.head.made[k] < ONE) continue;
		outside.Claims(me, kind, claims);
		std::erase_if(claims, [](const Claim &q) { return q.rating <= 0; });
		int32_t best = 0;
		for (const Claim &q : claims) best = std::max(best, std::min(q.rating, 1000));
		/* Without a station they walk. */
		if (best == 0) { c.head.made[k] %= ONE; continue; }
		int32_t amount = int32_t(c.head.made[k] * best / 1000 / ONE);
		if (amount == 0) continue;
		c.head.made[k] -= amount * ONE * 1000 / best;
		std::vector<int32_t> parts = this->Divide(amount, claims);
		for (size_t n = 0; n < claims.size(); n++) {
			if (parts[n] == 0) continue;
			Packet p = this->Make(kind, parts[n], me);
			p.station = claims[n].station; p.x = claims[n].x; p.y = claims[n].y;
			outside.Arrive(claims[n].station, std::move(p));
		}
	}
}

/* ---------------------------------------------------------------- Handing over */

Packet Economy::Make(Cargo kind, int32_t amount, Party from)
{
	Packet p;
	p.kind = kind; p.amount = std::max(amount, 0); p.from = from;
	this->made[int(kind)] += p.amount;
	return p;
}

void Economy::Leave(Packet &p) const { if (p.left < 0) p.left = this->clock.tick / tune::LEAVE_TICKS * tune::LEAVE_TICKS; }

void Economy::PutInto(Load &vehicle, Load cargo) const { for (Packet &p : cargo.packets) { this->Leave(p); vehicle.Add(std::move(p)); } }

void Economy::Lose(Packet &p) { this->lost[int(p.kind)] += p.amount; p.amount = 0; p.credits.clear(); }

bool Economy::Accepts(const Drop &drop, const Packet &p, std::string *why) const
{
	auto say = [&](std::string text) { if (why) *why = std::move(text); return false; };
	const bool free = p.to.type == Party::Type::None;
	if (drop.town && (free || p.to == Party{Party::Type::Town, drop.town})) return true;
	if (p.kind == Cargo::People || p.kind == Cargo::Mail) for (uint8_t h : drop.heads) if (free ? p.from != Party{Party::Type::Head, h} : p.to == Party{Party::Type::Head, h}) return true;
	std::string full;
	for (uint32_t id : drop.industries) {
		auto i = this->industries.find(id);
		Party party{Party::Type::Industry, id};
		if (i == this->industries.end() || i->second.state == WorkState::Building || p.from == party || (!free && p.to != party)) continue;
		int s = SlotsOf(i->second.kind).In(p.kind);
		if (s < 0) continue;
		if (this->RoomFor(i->second, s) > 0) return true;
		full = i->second.name;
	}
	if (!full.empty()) return say("The store for " + std::string(SpecOf(p.kind).name) + " is full: " + full + ".");
	if (!free) return say("This cargo wants to go somewhere else.");
	return say("Nobody here takes " + std::string(SpecOf(p.kind).name) + ".");
}

int64_t Economy::Worth(const Packet &p, Fleet fleet, int32_t x, int32_t y) const
{
	const int32_t metres = Metres(p.x, p.y, x, y);
	const int64_t plain = UnitPay(p.kind, fleet == Fleet::Road ? StreetFare(p.kind, metres) : metres, p.left < 0 ? 0 : this->clock.tick - p.left, this->pay_index) * p.amount;
	return plain + MulDiv(plain, ScenicPay(p, x, y), 1000);
}

int64_t Economy::Transfer(uint8_t company, Fleet fleet, int32_t x, int32_t y, Packet &p) const
{
	int64_t share = this->Worth(p, fleet, x, y) - p.Credited();
	if (const int32_t part = this->settings[Setting::FirstShare]; part < 100 && share > 0) share = share * part / 100;
	for (Credit &c : p.credits) if (c.company == company) { c.cents += share; return share; }
	p.credits.push_back({company, share});
	return share;
}

std::vector<Cargo> Economy::ShopCargo() const
{
	std::vector<Cargo> out;
	for (int c = 0; c < CargosEnd(); c++) if (Cargo(c) != NOTHING && ShopSells(Cargo(c)) && std::any_of(this->industries.begin(), this->industries.end(), [&](const auto &i) { return SlotsOf(i.second.kind).Out(Cargo(c)) >= 0; })) out.push_back(Cargo(c));
	return out;
}

Paid Economy::Deliver(const Drop &drop, Packet &packet)
{
	Paid paid;
	while (packet.amount > 0 && this->Accepts(drop, packet, &paid.why)) {
		/* The emptiest store first, then houses. */
		const bool free = packet.to.type == Party::Type::None;
		Party to;
		int32_t room = 0;
		int64_t emptiest = -1;
		for (uint32_t id : drop.industries) {
			auto found = this->industries.find(id);
			Party party{Party::Type::Industry, id};
			if (found == this->industries.end() || found->second.state == WorkState::Building || packet.from == party || (!free && packet.to != party)) continue;
			const Industry &i = found->second;
			int s = SlotsOf(i.kind).In(packet.kind);
			if (s < 0) continue;
			const int32_t left = this->RoomFor(i, s), most = left + i.in[s];
			if (left > 0 && left * 1000ll / most > emptiest) { emptiest = left * 1000ll / most; room = left; to = party; }
		}
		if (to.type == Party::Type::None) {
			room = packet.amount;
			if (packet.to.type != Party::Type::None) to = packet.to;
			else if (drop.town) to = {Party::Type::Town, drop.town};
			else for (uint8_t h : drop.heads) if (packet.from != Party{Party::Type::Head, h}) { to = {Party::Type::Head, h}; break; }
		}
		Packet part = Split(packet, room);
		this->delivered[int(part.kind)] += part.amount;
		if (to.type == Party::Type::Town) paid.town += part.amount;
		if (to.type == Party::Type::Industry) {
			Industry &i = rv::ItemOf(this->industries, to.id);
			int s = SlotsOf(i.kind).In(part.kind);
			i.in[s] += part.amount;
			i.now.got[s] += part.amount;
			i.last_got = this->clock.day;
			i.companies[drop.company] = this->clock.day;
		}

		int64_t total = this->Worth(part, drop.fleet, drop.x, drop.y);
		if (to.type == Party::Type::Town) total = MulDiv(total, drop.pay, 1000);
		/* Other companies that carried it get their share. If the end of the trip was so slow that not enough is left, all get less. */
		int64_t others = 0, given = 0;
		for (const Credit &c : part.credits) if (c.company != drop.company && this->companies.contains(c.company)) others += std::max<int64_t>(c.cents, 0);
		for (const Credit &c : part.credits) {
			if (c.company == drop.company || !this->companies.contains(c.company) || c.cents <= 0) continue;
			int64_t share = others > total ? MulDiv(c.cents, total, others) : c.cents;
			given += share;
			this->Post(c.company, Row::Transfers, share, {Reason::Type::Company, drop.company});
		}
		this->Post(drop.company, EarnRow(drop.fleet), total - given, drop.vehicle);

		int64_t extra = 0;
		for (auto &[id, s] : this->subsidies) {
			if (s.kind != part.kind || s.from != part.from || s.to != to || (s.winner && s.winner != drop.company)) continue;
			auto c = this->companies.find(drop.company);
			if (c == this->companies.end()) continue;
			if (s.winner == 0) {
				s.winner = drop.company;
				s.until = this->clock.day + 365 * this->settings[Setting::SubsidyYears];
				this->Tell(NewsKind::SubsidyWon, 2, 0, to, drop.x, drop.y, c->second.name + " is awarded the subsidy for " + SpecOf(s.kind).name + ", and is paid " + std::to_string(s.factor) + "% of the normal rate until " + TextOf(DateOf(this->clock.calendar + s.until - this->clock.day)) + ".", c->second.name, c->first);
			}
			extra += MulDiv(total, s.factor - 100, 100);
			break;
		}
		this->Post(drop.company, Row::Subsidies, extra, drop.vehicle);
		if (auto c = this->companies.find(drop.company); c != this->companies.end()) {
			c->second.now.delivered += part.amount;
			if (const int32_t more = ScenicPay(part, drop.x, drop.y); !c->second.scenic && more >= SCENIC_MOST / 2) {
				c->second.scenic = true;
				this->Tell(NewsKind::ScenicLine, 1, 0, to, drop.x, drop.y, "Passengers of " + c->second.name + " enjoy the view, and pay " + std::to_string(more / 10) + "% more for the ride.", c->second.name, c->first);
			}
			if (const uint64_t bit = 1ull << int(part.kind); !(c->second.now.kinds & bit)) {
				if (std::none_of(c->second.quarters.begin(), c->second.quarters.end(), [&](const Quarter &q) { return q.kinds & bit; })) this->Reach(c->first, int32_t(Feat::Cargo) + int32_t(part.kind), 0, std::string(" delivers its first ") + SpecOf(part.kind).name + ".", 0, to, drop.x, drop.y);
				c->second.now.kinds |= bit;
			}
			c->second.delivered_ever += part.amount;
		}
		Flowed &flow = this->flows[{part.kind, part.from, to}];
		flow.last = this->clock.day;
		flow.now += part.amount;
		this->handed.push_back({drop.company, part.kind, part.from, to, part.amount});
		paid.amount += part.amount;
		paid.total += total + extra;
		paid.extra += extra;
		paid.vehicle += total + extra - part.Credited();
	}
	return paid;
}

/* ---------------------------------------------------------------- Each month */

bool Economy::ChangeLevel(Industry &i)
{
	const int mode = this->settings[Setting::Production];
	const bool lively = mode == PRODUCTION_LIVELY;
	const bool big = this->Chance(lively ? tune::LIVELY_BIG_MONTHS : tune::BIG_MONTHS);
	const bool small = this->Chance(lively ? tune::LIVELY_MONTHS : tune::SMOOTH_MONTHS);
	if (!big && !small) return false;
	const int share = i.Carried(3);
	const bool up = int(this->random.Below(100)) < tune::UP_LEAST + tune::UP_SERVED * share / 100;
	int64_t size = big ? tune::BIG_LEAST + this->random.Below(tune::BIG_MORE + 1) : tune::SMOOTH_LEAST + this->random.Below(tune::SMOOTH_MORE + 1);
	if (lively && !big) size *= 2;
	int64_t level = i.level * (1000 + (up ? size : -size)) / 1000;
	if (!up && share >= tune::GOOD_SHARE) level = std::max<int64_t>(level, std::min(i.level, tune::SAFE_LEVEL));
	level = std::clamp<int64_t>(level, 50, tune::MOST_LEVEL);
	int per_cent = int(std::abs(level - i.level) * 100 / i.level);
	if (per_cent == 0) return false;
	i.level = int32_t(level);
	i.change_day = this->clock.day;

	std::string why;
	if (big) switch (SpecOf(i.kind).siting) {
		case Siting::Hills: why = up ? "A rich new layer was found" : "The best layer is used up"; break;
		case Siting::Farmland: why = up ? "This was the best harvest for years" : "Insects have eaten a large part of the harvest"; break;
		case Siting::Woods: why = up ? "A new part of the woods is ready" : "A storm has thrown down many trees"; break;
		case Siting::Shore: why = up ? "Large shoals have come to the coast" : "The fish have moved to other waters"; break;
		case Siting::Offshore: if (SlotsOf(i.kind).Out(Cargo::Oil) < 0) why = up ? "A new source in the sea was found" : "The sea gives less here now"; else why = up ? "A new well below the sea gives more" : "The field below the sea is running dry"; break;
		case Siting::Wells: why = up ? "The wells have reached a new layer" : "The pressure in the wells has fallen"; break;
		default: why = up ? "A new source was found" : "An accident has destroyed a part of it"; break;
	} else if (up) why = share >= tune::GOOD_SHARE ? "Most of its cargo is carried away" : "Business is good";
	else why = share >= tune::GOOD_SHARE ? "Demand is a little lower" : share > 0 ? "Too little of its cargo is carried away" : "Nobody carries its cargo away";
	i.change = why + ": production " + (up ? "rises" : "falls") + " by " + std::to_string(per_cent) + "%.";
	NewsKind kind = up ? NewsKind::IndustryGrows : NewsKind::IndustryShrinks;
	if (big) this->Tell(kind, 2, 0, {Party::Type::Industry, i.id}, i.site->x, i.site->y, i.name + ": " + i.change, i.name);
	else this->TellServed(i, kind, i.name + ": " + i.change);
	return true;
}

/** Whether so much goes through it, for so long, that its next building is due. */
static bool Thrives(const Industry &i)
{
	if (i.grown >= GROWTHS || i.past.size() < 12 || !GrowthOf(i.kind)) return false;
	const WorksSpec &spec = SpecOf(i.kind);
	if (spec.type == WorksClass::Producer) return i.level >= tune::GROW_LEVEL[i.grown] && i.Carried(12) >= tune::GOOD_SHARE;
	int64_t used = 0, most = 0;
	for (int32_t n : i.Sum(12).used) used += n;
	for (const Recipe &r : spec.recipes) { int64_t one = 0; for (const Recipe::Flow &f : r.in) one += f.amount; most = std::max(most, one * r.rounds * 12); }
	return used * 1000 >= most * tune::GROW_USED[i.grown];
}

/** Who does well gets another building, so that one sees it from the air. It changes nothing that the industry makes. */
void Economy::GrowSites(Outside &outside)
{
	int left = 3; // In one month, so that no step takes long.
	for (auto &[id, i] : this->industries) {
		if (left == 0) return;
		if (i.state == WorkState::Building || i.gone || !Thrives(i)) continue;
		if (const int32_t last = i.site->parts.empty() ? -1 : i.site->parts.back().since; last >= 0 && this->clock.day - last < 365 * tune::GROW_YEARS) continue;
		left--;
		const PartSpec &part = GrowthOf(i.kind)[i.grown++];
		auto site = std::make_shared<WorksSite>(*i.site);
		if (!GrowSite(outside.Here(), *site, part, this->clock.day)) continue; // Left out for good.
		i.site = site;
		i.change = std::string("Business is good, so it builds ") + AnotherOf(part.kind) + ".";
		i.change_day = this->clock.day;
		this->RebuildSites();
		outside.SiteChanged({Party::Type::Industry, id});
		this->TellServed(i, NewsKind::IndustryGrows, i.name + ": " + i.change);
	}
}

void Economy::MonthOfIndustries(Outside &outside)
{
	const bool frozen = this->settings[Setting::Production] == PRODUCTION_FROZEN;
	std::vector<int> have(size_t(WorksEnd()), 0);
	for (auto &[id, i] : this->industries) have[int(i.kind)]++;
	std::vector<uint32_t> closing;
	for (auto &[id, i] : this->industries) {
		if (i.state == WorkState::Building) continue;
		const Party me{Party::Type::Industry, id};
		if ((i.state == WorkState::Full || i.state == WorkState::Waiting) && !i.past.empty()) {
			/* It takes hardly any supplies now. Vehicles go on, full, and earn nothing: their owners must hear it, once until it works again. */
			auto idle = [](const Industry::Month &m) { return std::all_of(m.used.begin(), m.used.end(), [](int32_t n) { return n == 0; }); };
			int months = idle(i.now) ? 1 : 0;
			for (auto m = i.past.rbegin(); months && m != i.past.rend() && idle(*m); ++m) months++;
			const bool told = std::any_of(this->news.begin(), this->news.end(), [&](const News &n) { return n.kind == NewsKind::StationAccepts && n.about == me && n.day > this->clock.calendar - 31 * months; });
			const Slots &slots = SlotsOf(i.kind);
			std::vector<Cargo> stays, full, lacks;
			for (size_t s = 0; s < slots.in.size(); s++) if (i.missing >> s & 1) lacks.push_back(slots.in[s]);
			for (size_t s = 0; s < slots.in.size(); s++) if (months && !told && i.now.got[s] + i.past.back().got[s] > 0 && Crowded(i, int(s))) stays.push_back(slots.in[s]);
			for (size_t s = 0; s < slots.out.size(); s++) if (i.blocked >> s & 1) full.push_back(slots.out[s]);
			if (!stays.empty() && !full.empty()) this->TellServed(i, NewsKind::StationAccepts, i.name + " has hardly any room for more " + Listed(stays, "and") + ", because its store for " + Listed(full, "and") + " is full. It works again when somebody carries that away" + (std::all_of(full.begin(), full.end(), ShopSells) ? ", to a town for example." : "."));
			else if (!stays.empty() && !lacks.empty()) this->TellServed(i, NewsKind::StationAccepts, i.name + " has hardly any room for more " + Listed(stays, "and") + ", because it waits for " + Listed(lacks, "and") + ". It works again when somebody brings that.");
		}
		i.past.push_back(i.now);
		if (i.past.size() > Industry::HISTORY) i.past.pop_front();
		i.now = {};
		std::erase_if(i.companies, [&](const auto &c) { return this->clock.day - c.second > 365; });
		if (i.trees > 0 && i.trees < i.trees_full) i.trees += std::max(1, (i.trees_full - i.trees) / (tune::TREES_BACK * 12));
		if (frozen) continue;
		if (SpecOf(i.kind).type == WorksClass::Producer) {
			this->ChangeLevel(i);
			const bool good = i.Carried(3) >= tune::GOOD_SHARE;
			if (i.warned >= 0 && (good || i.level > tune::WARN_LEVEL + 100)) i.warned = -1;
			else if (i.warned >= 0) i.warned++;
			else if (!good && i.level <= tune::WARN_LEVEL) {
				i.warned = 0;
				this->Tell(NewsKind::IndustryWarning, 1, 0, me, i.site->x, i.site->y, i.name + " makes very little now. Without good transport it will close.", i.name);
			}
			if (i.warned > tune::WARN_MONTHS && i.level <= tune::CLOSE_LEVEL) closing.push_back(id);
		} else {
			const Industry::Month &m = i.past.back();
			bool used = false;
			for (int32_t n : m.got) used |= n > 0;
			for (int32_t n : m.taken) used |= n > 0;
			if (used) { i.unused = 0; i.warned = -1; continue; }
			if (++i.unused < tune::UNUSED_MONTHS || have[int(i.kind)] < 2 || LikeOf(i.kind) == Works::WaterTower) continue; // Without its tower a town could never grow again.
			if (i.warned < 0) {
				i.warned = 0;
				this->TellServed(i, NewsKind::IndustryWarning, i.name + " has had no supplies for years, and may close.");
				this->Tell(NewsKind::IndustryWarning, 0, 0, me, i.site->x, i.site->y, i.name + " has had no supplies for years, and may close.", i.name);
			} else if (++i.warned > tune::WARN_MONTHS && this->Chance(tune::UNUSED_CLOSE)) { closing.push_back(id); have[int(i.kind)]--; }
		}
	}
	for (uint32_t id : closing) this->Close(id, outside, SpecOf(rv::ItemOf(this->industries, id).kind).type == WorksClass::Producer ? "There is nothing left that is worth the work." : "Nobody has brought supplies for years.");
	auto plan = [&](Works kind) {
		const uint32_t id = this->OpenAnywhere(kind, outside, 60, tune::BUILD_DAYS);
		if (id) { const Industry &i = rv::ItemOf(this->industries, id); this->Tell(NewsKind::IndustryPlanned, 1, 0, {Party::Type::Industry, id}, i.site->x, i.site->y, i.name + " is being built.", i.name); }
		return id;
	};
	/* A village in the desert has grown, or somebody founded a town there. */
	if (!frozen && !this->DryTowns(outside.Here(), tune::TOWER_PEOPLE).empty()) plan(Works::WaterTower);
	const int short_of = frozen ? 0 : this->Target() - int(this->industries.size());
	for (int n = 0; n < (short_of > 0 ? 1 + short_of / tune::OPEN_MORE : 0); n++) {
		if (!this->Chance(tune::OPEN_MONTHS)) continue;
		/* When there is no place for the best kind, take another one. */
		std::vector<bool> skip(size_t(WorksEnd()), false);
		uint32_t id = 0;
		for (int tries = 0; tries < 4 && !id; tries++) {
			Works kind = this->NextKind(skip);
			if (kind == Works::COUNT) break;
			skip[int(kind)] = true;
			id = plan(kind);
		}
	}
}

bool Economy::TakesNow(const Party &p, Cargo kind) const
{
	if (p.type == Party::Type::Town) return TownTakes(kind);
	auto i = this->industries.find(p.id);
	return p.type == Party::Type::Industry && i != this->industries.end() && i->second.state != WorkState::Building && SlotsOf(i->second.kind).In(kind) >= 0;
}

std::string Economy::WhyOf(const Subsidy &s, const Place &place) const
{
	const std::string to = this->NameOf(s.to, place), from = this->NameOf(s.from, place), cargo = SpecOf(s.kind).name;
	switch (s.want) {
		case Want::Grow: return to + " cannot grow without " + cargo + ".";
		case Want::Shops: return "The shops of " + to + " have no " + cargo + " to sell.";
		case Want::Works: return !this->settings[Setting::RealStocks] ? "Nobody brings " + cargo + " to " + to + "." : to + " stands still and waits for " + cargo + ".";
		case Want::Travel: return "Many people of " + from + " want to visit " + to + ".";
		case Want::Jobs: return "Many people of " + from + " want to work in " + to + ".";
		case Want::Harbour: return "Many people of " + from + " want to reach the harbour of " + to + ".";
		case Want::Airport: return "Many people of " + from + " want to reach the airport of " + to + ".";
		default: return "";
	}
}

void Economy::MonthOfSubsidies(Outside &outside)
{
	const int32_t day = this->clock.day;
	for (auto &[flow, f] : this->flows) { f.month = f.now; f.now = 0; }
	std::erase_if(this->flows, [&](const auto &f) { return day - f.second.last > 730; });
	Place place = outside.Here();
	for (auto s = this->subsidies.begin(); s != this->subsidies.end();) {
		if (s->second.until > day) { ++s; continue; }
		const Subsidy &old = s->second;
		this->Tell(NewsKind::SubsidyOver, old.winner ? 1 : 0, old.winner, old.to, 0, 0, std::string(old.winner ? "The subsidy has ended: " : "No company claimed the subsidy: ") + SpecOf(old.kind).name + " from " + this->NameOf(old.from, place) + " to " + this->NameOf(old.to, place) + ".");
		if (!old.winner) this->flows[{old.kind, old.from, old.to}].last = day; // Nobody could do it, so for two years somebody asks for something else, as if it came already.
		s = this->subsidies.erase(s);
	}
	int open = 0;
	for (auto &[id, s] : this->subsidies) open += s.winner == 0;
	if (!this->settings[Setting::Subsidies] || open >= tune::OFFERS || (!this->subsidies.empty() && !this->Chance(tune::OFFER_MONTHS))) return;

	/* Somebody lacks something: ask for it from the nearest place that has it, but sooner where a railway fits. */
	std::vector<const Industry *> all;
	for (auto &[id, i] : this->industries) if (i.state != WorkState::Building) all.push_back(&i);
	const bool people = this->random.Below(4) == 0;
	for (int attempt = 0; attempt < 90; attempt++) {
		Subsidy s;
		Vec2 a, b;
		std::vector<Cargo> lacks;
		const bool travel = people || attempt >= 60; // Also when nobody seems to lack anything.
		const uint32_t pick = this->random.Below(uint32_t(place.towns.size() + (travel ? 0 : all.size())));
		if (pick < place.towns.size()) {
			const TownSpot &t = place.towns[pick];
			s.to = {Party::Type::Town, t.id}; b = t.centre;
			if (travel) lacks = {Cargo::People};
			else if (lacks = outside.Lacks(t.id); !lacks.empty()) s.want = Want::Grow;
			else if (t.people >= tune::OFFER_SHOPS) {
				s.want = Want::Shops;
				for (int c = 0; c < CargosEnd(); c++) if (TownTakes(Cargo(c)) && SpecOf(Cargo(c)).group != CargoGroup::People) lacks.push_back(Cargo(c));
			}
		} else if (pick - place.towns.size() < all.size()) {
			const Industry &to = *all[pick - place.towns.size()];
			s.to = {Party::Type::Industry, to.id}; b = to.site->Middle(); s.want = Want::Works;
			const Slots &slots = SlotsOf(to.kind);
			if (to.state == WorkState::Waiting) for (size_t i = 0; i < slots.in.size(); i++) if (to.missing >> i & 1) lacks.push_back(slots.in[i]);
		}
		if (lacks.empty()) continue;
		s.kind = lacks[this->random.Below(uint32_t(lacks.size()))];
		/* Something comes already, so nobody waits. */
		if (!travel && std::any_of(this->flows.begin(), this->flows.end(), [&](const auto &f) { return f.first.kind == s.kind && f.first.to == s.to && day - f.second.last < 90; })) continue;
		double best = 0;
		auto offer = [&](const Party &from, Vec2 p, double worth) {
			const double far = (p - b).Length();
			if (from == s.to || far < tune::OFFER_NEAR || far > tune::OFFER_FAR || worth / far <= best || this->flows.contains({s.kind, from, s.to})) return;
			best = worth / far; s.from = from; a = p;
		};
		if (travel) { for (const TownSpot &t : place.towns) if (t.people >= tune::OFFER_PEOPLE) offer({Party::Type::Town, t.id}, t.centre, t.people); }
		/* A factory only when it has something to give. */
		else for (const Industry *i : all) if (SlotsOf(i->kind).Out(s.kind) >= 0 && (SpecOf(i->kind).type != WorksClass::Factory || i->state == WorkState::Working)) {
			const double far = (i->site->Middle() - b).Length();
			offer({Party::Type::Industry, i->id}, i->site->Middle(), far > tune::OFFER_RAIL && far < tune::OFFER_RAIL_FAR ? 4 : 1);
		}
		bool twice = best <= 0 || !this->TakesNow(s.to, s.kind);
		for (auto &[id, o] : this->subsidies) twice |= o.kind == s.kind && o.to == s.to && (!travel || o.from == s.from);
		if (twice) continue;
		if (travel) s.want = outside.Draws(s.to.id);
		s.id = this->next_subsidy++;
		s.until = day + tune::OFFER_DAYS;
		s.factor = this->settings[Setting::SubsidyFactor];
		this->Tell(NewsKind::SubsidyOffered, 1, 0, s.from, int32_t(a.x * 1000), int32_t(a.y * 1000), std::string("Subsidy offered: ") + SpecOf(s.kind).name + " from " + this->NameOf(s.from, place) + " to " + this->NameOf(s.to, place) + ". " + this->WhyOf(s, place) + " The first company to deliver is paid " + std::to_string(s.factor) + "% of the normal rate.");
		this->subsidies.emplace(s.id, s);
		return;
	}
}

void Economy::MonthOfTimes()
{
	if (this->settings[Setting::Inflation]) {
		const int32_t years = this->MoneyDate().year - DateOf(this->first_day + this->book_shift).year;
		if (years < tune::RISE_YEARS) {
			this->costs_index += MulDiv(this->costs_index, tune::COSTS_RISE, 1000000);
			this->pay_index += MulDiv(this->pay_index, tune::PAYMENT_RISE, 1000000);
		} else if (years == tune::RISE_YEARS && this->MoneyDate().month == 1) this->Tell(NewsKind::PricesStop, 1, 0, {}, 0, 0, "Prices do not rise any more.");
	}
	if (this->recession > 0) {
		if (--this->recession == 0) { this->quiet_months = 0; this->Tell(NewsKind::RecessionEnds, 2, 0, {}, 0, 0, "The recession is over. Towns and industries work as before."); }
	} else if (++this->quiet_months > 24 && this->settings[Setting::Recessions] && this->Chance(tune::RECESSION_MONTHS)) {
		this->recession = tune::RECESSION_LEAST + int32_t(this->random.Below(tune::RECESSION_MORE));
		this->Tell(NewsKind::RecessionStarts, 2, 0, {}, 0, 0, "A recession begins. For some months towns and industries make only half.");
	}
}

/* ---------------------------------------------------------------- Steps */

void Economy::Step(Outside &outside)
{
	this->clock.tick++;
	const uint32_t turn = uint32_t(this->clock.tick % tune::WORK_TICKS);
	for (auto &[id, i] : this->industries) if (id % tune::WORK_TICKS == turn) this->Work(i, outside);
	for (auto &[id, c] : this->companies) if (id % tune::WORK_TICKS == turn) this->WorkHead(c, outside);

	/* The calendar. */
	if (int32_t length = this->settings[Setting::DayLength]; length > 0 && ++this->clock.part >= length) {
		this->clock.part = 0;
		int32_t before = this->Today().year;
		this->clock.calendar++;
		int32_t last = this->settings[Setting::LastYear];
		if (last > 0 && before == last && this->Today().year > last && !this->finished) {
			this->finished = true;
			this->Tell(NewsKind::Final, 2, 0, {}, 0, 0, "This was the last year. Here is the result. You can go on as long as you like.");
		}
	}
	/* The money clock. The end of a month still belongs to that month. */
	if (this->clock.tick % tune::DAY_TICKS != 0) return;
	Date today = this->MoneyDate(), next = DateOf(this->clock.day + this->book_shift + 1);
	if (today.month != next.month) {
		this->MonthOfIndustries(outside);
		if (this->settings[Setting::Production] != PRODUCTION_FROZEN) this->GrowSites(outside);
		this->MonthOfSubsidies(outside);
		this->MonthOfCompanies(outside);
		this->MonthOfTimes();
		if (today.year != next.year) this->NewYear(outside);
	}
	this->clock.day++;
}

} // namespace rv
