// Riverfold: how towns live: service, growth, people, and what the council thinks.
#include "rv/town.h"
#include "rv/tuning.h"
#include <set>

namespace rv {

const FavourSpec &SpecOf(Favour favour)
{
	/* Cents. A first line costs about 6 million, so the small ones are for everybody and the large ones for later. */
	static const FavourSpec specs[int(Favour::COUNT)] = {
		{"small advertising", 4500000, -700, 60}, {"advertising", 13000000, -500, 90}, {"large advertising", 34000000, -300, 120},
		{"road works", 28000000, 0, 120}, {"a statue", 95000000, 150, 0}, {"new buildings", 125000000, 80, 90}, {"exclusive rights", 160000000, 400, 365}, {"a bribe", 55000000, -1000, 0},
	};
	return specs[std::min(int(favour), int(Favour::COUNT) - 1)];
}

const char *OpinionWord(int32_t o)
{
	return o < -650 ? "terrible" : o < -300 ? "bad" : o < -80 ? "poor" : o < 120 ? "fair" : o < 350 ? "good" : o < 700 ? "very good" : "excellent";
}

bool District::Has(Vec2 p) const
{
	bool in = false;
	const size_t n = this->corners.size() / 2;
	for (size_t i = 0, k = n - 1; i < n; k = i++) {
		Vec2 a{this->corners[2 * i] / 1000.0, this->corners[2 * i + 1] / 1000.0}, b{this->corners[2 * k] / 1000.0, this->corners[2 * k + 1] / 1000.0};
		if ((a.y > p.y) != (b.y > p.y) && p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x) in = !in;
	}
	return in;
}

TownPlace::Size TownData::Size() const
{
	const int32_t n = std::max(this->people, this->homes + this->begun);
	return n < 200 ? TownPlace::Size::Hamlet : n < 1000 ? TownPlace::Size::Village : n < 4000 ? TownPlace::Size::Town : TownPlace::Size::City;
}

int TownData::GoodStops(int32_t day) const
{
	/* Two stations beside each other count once. */
	std::vector<Vec2> good;
	for (const auto &[id, s] : this->stops) {
		if (day - s.last > 45 || std::max(s.now, s.month) < 2) continue;
		Vec2 p{s.x / 1000.0, s.y / 1000.0};
		if ((p - this->Centre()).Length() > this->Radius() + 350) continue;
		bool own = true;
		for (Vec2 q : good) own &= (q - p).Length() > 130;
		if (own) good.push_back(p);
	}
	return int(good.size());
}

/* ---------------------------------------------------------------- Houses */

HouseWork WorkOf(const Building &b, int32_t day)
{
	if (b.empty || StepOf(b, day) != BuildStep::Finished) return {};
	HouseWork w{(b.Homes() * 55 + b.Jobs() * 35) / 100 + 1, (b.Homes() * 14 + b.Jobs() * 25) / 100};
	switch (b.kind) { // Visitors.
		case BuildingKind::Inn: w.people += 25; break;
		case BuildingKind::Church: case BuildingKind::School: case BuildingKind::Park: case BuildingKind::Square: w.people += 40; break;
		case BuildingKind::MarketHall: case BuildingKind::DepartmentStore: case BuildingKind::Supermarket: case BuildingKind::Museum: case BuildingKind::Hospital: w.people += 90; break;
		case BuildingKind::Theatre: w.people += 140; break;
		case BuildingKind::Stadium: w.people += 400; break;
		case BuildingKind::PostOffice: w.mail += 120; break;
		default: break;
	}
	return w;
}

bool Takes(const Building &b, Cargo kind, int32_t day)
{
	if (b.empty || StepOf(b, day) != BuildStep::Finished) return false;
	const bool store = b.kind == BuildingKind::Shop || b.kind == BuildingKind::MarketHall || b.kind == BuildingKind::DepartmentStore || b.kind == BuildingKind::Supermarket;
	switch (kind) {
		case Cargo::People: case Cargo::Mail: return true;
		case Cargo::Food: case Cargo::Jam: return store || b.kind == BuildingKind::Inn || b.kind == BuildingKind::Hospital || b.kind == BuildingKind::School;
		case Cargo::Goods: return store || b.kind == BuildingKind::Offices || b.kind == BuildingKind::Workshop || b.kind == BuildingKind::GlassTower;
		case Cargo::Fuel: return b.kind == BuildingKind::Workshop || b.kind == BuildingKind::Warehouse || b.kind == BuildingKind::FireStation || b.kind == BuildingKind::Supermarket;
		case Cargo::Kites: case Cargo::Plush: return store || b.kind == BuildingKind::School;
		default: return false;
	}
}

/* ---------------------------------------------------------------- What stations tell */

void Towns::Visit(uint32_t town, uint32_t station, uint8_t company, int32_t x, int32_t y, int32_t day)
{
	auto t = this->list.find(town);
	if (t == this->list.end()) return;
	Stop &s = t->second.stops[station];
	s.company = company; s.x = x; s.y = y; s.last = day;
	s.now++;
}

void Towns::Left(uint32_t town, uint8_t company, Cargo kind, int32_t amount)
{
	auto t = this->list.find(town);
	if (t == this->list.end()) return;
	Served &s = t->second.served[company];
	if (kind == Cargo::People) s.people += amount;
	if (kind == Cargo::Mail) s.mail += amount;
}

void Towns::Got(uint32_t town, uint8_t, Cargo kind, int32_t amount, int32_t day)
{
	auto t = this->list.find(town);
	if (t == this->list.end() || amount <= 0) return;
	t->second.got[kind] = day;
	t->second.got_month[kind] += amount;
}

void Towns::Forget(uint32_t station) { for (auto &[id, t] : this->list) t.stops.erase(station); }

/* ---------------------------------------------------------------- The council */

void Towns::Judge(uint32_t town, uint8_t company, int32_t change)
{
	auto t = this->list.find(town);
	if (t == this->list.end() || company == 0) return;
	int32_t &o = t->second.opinion[company];
	o = std::clamp(o + change, -1000, 1000);
}

std::string Towns::Refuses(uint32_t town, uint8_t company, const char *what, int strictness) const
{
	auto t = this->list.find(town);
	if (t == this->list.end() || strictness <= 0) return "";
	const int32_t o = t->second.OpinionOf(company);
	if (o >= (strictness == 1 ? -300 : -80)) return "";
	return "The council of " + t->second.name + " doesn't allow " + what + ", because your name is " + OpinionWord(o) + " there. Plant trees near the town, or give it good service.";
}

bool Towns::MayTake(uint32_t town, uint8_t company, int32_t day) const
{
	auto t = this->list.find(town);
	return t == this->list.end() || t->second.exclusive == 0 || t->second.exclusive_until <= day || t->second.exclusive == company;
}

int Towns::AdvertBonus(uint8_t company, Vec2 p, int32_t day) const
{
	static constexpr double REACH[3] = {700, 1500, 3000};
	static constexpr int MORE[3] = {90, 140, 200};
	int adverts = 0, statue = 0;
	for (const auto &[id, t] : this->list) {
		const double d = (t.Centre() - p).Length();
		if (auto a = t.adverts.find(company); a != t.adverts.end()) for (int k = 0; k < 3; k++) if (a->second[size_t(k)] > day && d < REACH[k] + t.Radius()) adverts = std::max(adverts, MORE[k]);
		if (d < t.Radius() + 300 && std::find(t.statues.begin(), t.statues.end(), company) != t.statues.end()) statue = 70;
	}
	return adverts + statue;
}

const TownData *Towns::At(Vec2 p, double beyond) const
{
	const TownData *best = nullptr;
	double near = 0;
	for (const auto &[id, t] : this->list) {
		double d = (t.Centre() - p).Length() - t.Radius() - beyond;
		if (d < near) { near = d; best = &t; }
	}
	return best;
}

/* ---------------------------------------------------------------- Growth */

void Towns::Count(uint32_t id, int32_t day)
{
	TownData &t = this->list.at(id);
	const double reach = t.Radius() * 1.6 + 200;
	t.homes = t.jobs = t.buildings = t.empty = t.begun = 0;
	t.have.fill(0);
	int32_t live = 0;
	for (const BuildingPtr &b : this->buildings.Near(t.Centre() - Vec2{reach, reach}, t.Centre() + Vec2{reach, reach})) {
		if (b->town != id) continue;
		t.buildings++;
		t.have[size_t(b->kind)]++;
		if (StepOf(*b, day) != BuildStep::Finished) { t.begun += b->Homes(); continue; }
		t.homes += b->Homes();
		if (b->empty) { t.empty++; continue; }
		live += b->Homes(); t.jobs += b->Jobs();
	}
	t.people = live;
}

/** What a town in a hard climate needs before it grows on. */
static std::vector<Cargo> Needs(const TownData &t, const MapPlan &map)
{
	std::vector<Cargo> out;
	if (t.people < 300) return out;
	const Vec2 c = t.Centre();
	const double z = map.Height(c.x, c.y);
	const Climate climate = map.Choices().climate;
	if (climate == Climate::North && z > map.SnowLine()) out = {Cargo::Food};
	if (climate == Climate::South && map.GroundAt(c.x, c.y, z).desert > 0.5) out = {Cargo::Food, Cargo::Water};
	return out;
}

int32_t Towns::SpeedOf(const TownData &t, const MapPlan &map, int32_t day, std::string *why) const
{
	static constexpr int GROWTH[5] = {0, 50, 100, 180, 320};
	static constexpr int SERVICE[6] = {9, 60, 92, 118, 138, 150};
	auto say = [&](const std::string &text) { if (why) *why = text; };
	if (this->rules.growth == 0) { say("Towns don't grow in this game."); return 0; }
	if (t.frozen) { say("Somebody has asked it to stop growing."); return 0; }
	for (Cargo c : Needs(t, map)) if (auto g = t.got.find(c); g == t.got.end() || day - g->second > 90) {
		say(std::string("It needs ") + SpecOf(c).name + " before it can grow in this climate.");
		return 0;
	}
	const int stops = t.GoodStops(day);
	int service = SERVICE[std::min(stops, 5)];
	const bool paid = t.new_buildings_until > day;
	if (paid) service = std::max(service + 40, 170);
	if (paid) say("A company pays for new buildings.");
	else if (stops == 0) say("No station here is visited often, so it hardly grows.");
	else say(stops == 1 ? "One station with regular service helps it grow. More in other parts would help more." : std::to_string(stops) + (stops >= 5 ? " stations with regular service make it grow as fast as it can." : " stations with regular service make it grow. More in other parts would help more."));
	int64_t base = 260 + int64_t(t.buildings) * 3;
	if (t.empty * 12 > t.buildings) base /= 2; // First the empty houses.
	return int32_t(base * service / 100 * GROWTH[std::clamp(this->rules.growth, 0, 4)] / 100);
}

std::string Towns::StateOf(const TownData &t, const MapPlan &map, int32_t day) const
{
	std::string why;
	const int32_t speed = this->SpeedOf(t, map, day, &why);
	std::string out = speed == 0 ? "It doesn't grow." : speed < 60 ? "It grows very slowly." : speed < 400 ? "It grows slowly: about " + std::to_string(std::max(1, speed / 100)) + (speed < 200 ? " building" : " buildings") + " in a year." : "It grows by about " + std::to_string(speed / 100) + " buildings in a year.";
	out += " " + why;
	if (speed > 0 && t.failed > 25) out += " There is hardly any room for new streets and houses.";
	else if (t.homes > 0 && (t.jobs + t.work_near) * 100 < t.homes * 25) out += " Many people look for work.";
	return out;
}

std::string Towns::WhyOf(const Building &b, int32_t day) const
{
	const BuildingSpec &s = SpecOf(b.kind);
	std::string out;
	if (StepOf(b, day) != BuildStep::Finished) out = "It is being built, and is ready in " + std::to_string(std::max(1, BUILD_DAYS - (day - b.started))) + " days. ";
	else if (b.empty) out = "Nobody lives here now. Better service would bring people back. ";
	else if (b.Homes() > 0 && b.Jobs() > 0) out = std::to_string(b.Homes()) + " people live here, and " + std::to_string(b.Jobs()) + " work here. ";
	else if (b.Homes() > 0) out = std::to_string(b.Homes()) + " people live here. ";
	else if (b.Jobs() > 0) out = std::to_string(b.Jobs()) + " people work here. ";
	switch (b.reason) {
		case 1: out += "It was built because people wanted to live here."; break;
		case 2: out += "It was built because the town needed more work."; break;
		case 3: out += "It took the place of something smaller, because this place has become better."; break;
		case 4: out += "The town was large enough for " + std::string(b.kind == BuildingKind::Offices || b.kind == BuildingKind::Inn ? "an " : "a ") + s.name + "."; break;
		case 5: out += "A player chose it."; break;
		default: out += "It stood here when the game began."; break;
	}
	if (b.kept) out += " It is protected, so the town leaves it alone.";
	else if (!s.once && b.floors < 4 && b.zone <= Zone::Centre) out += " When it is old, the town may build something larger here.";
	return out;
}

void Towns::Month(uint32_t id, int32_t day)
{
	TownData &t = this->list.at(id);
	std::map<uint8_t, int32_t> good, bad;
	TownData::Month m;
	for (auto &[station, s] : t.stops) {
		s.month = s.now; s.now = 0;
		m.visits += s.month;
		if (s.month >= 2) good[s.company]++;
		if (day - s.last > 60 && day - s.last < 700) bad[s.company]++;
	}
	std::erase_if(t.stops, [&](const auto &s) { return day - s.second.last > 700; });
	for (auto &[company, s] : t.served) { s.people_month = s.people; s.mail_month = s.mail; m.left_people += s.people; m.left_mail += s.mail; s.people = s.mail = 0; }
	for (auto [company, n] : good) this->Judge(id, company, 8 * std::min(n, 4));
	for (auto [company, n] : bad) this->Judge(id, company, -6 * std::min(n, 3));
	/* Time heals, and also forgets. */
	for (auto &[company, o] : t.opinion) o += o < 0 ? std::min(4, -o) : o > 400 ? -2 : 0;
	t.got_month.clear();

	/* Houses become empty in a town that nobody serves, and fill up again with good service. */
	this->Count(id, day);
	int quiet = 0;
	for (size_t k = t.past.size(); k-- > 0 && t.past[k].visits == 0;) quiet++;
	const int32_t may = quiet >= 24 ? t.buildings * 7 / 100 : 0;
	if (t.empty != may && t.buildings > 12 && t.random.Below(3) == 0) {
		const bool leave = t.empty < may;
		const double reach = t.Radius();
		uint32_t turn = t.random.Next();
		Vec2 c = t.Centre();
		BuildingPtr pick;
		uint32_t best = 0;
		for (const BuildingPtr &b : this->buildings.Near(c - Vec2{reach, reach}, c + Vec2{reach, reach})) {
			if (b->town != id || (b->empty != 0) == leave || SpecOf(b->kind).once || (leave && b->floors > 3)) continue;
			if (uint32_t luck = Hash(int32_t(b->id), 0, turn) | 1; luck > best) { best = luck; pick = b; }
		}
		if (pick) { auto now = std::make_shared<Building>(*pick); now->empty = leave; this->buildings.Add(now); this->Count(id, day); }
	}
	m.people = t.people; m.jobs = t.jobs;
	t.past.push_back(m);
	if (t.past.size() > 120) t.past.pop_front();
	if (t.exclusive && t.exclusive_until <= day) t.exclusive = 0;
}

uint64_t Towns::Digest() const
{
	Hasher h;
	h(this->rules, this->list, this->districts, this->next_town, this->next_building, this->next_district);
	for (const auto &[cell, list] : this->buildings.Cells()) { h.Add(uint64_t(cell)); for (const BuildingPtr &b : *list) h(*b); }
	return h.hash;
}

} // namespace rv
