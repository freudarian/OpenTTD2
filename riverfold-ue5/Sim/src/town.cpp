// Riverfold: how towns live: service, growth, people, and what the council thinks.
#include "rv/addon.h"
#include "rv/town.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <set>

namespace rv {

const FavourSpec &SpecOf(Favour favour)
{
	/* Cents. A first line costs about 6 million, so the small ones are for everybody and the large ones for later. */
	static const FavourSpec specs[int(Favour::COUNT)] = {
		{"small advertising", 4500000, -700, 60, 700, 90}, {"advertising", 13000000, -500, 90, 1500, 140}, {"large advertising", 34000000, -300, 120, 3000, 200},
		{"road works", 28000000, 0, 120, 0, 0}, {"a statue", 95000000, 150, 0, 0, 0}, {"new buildings", 125000000, 80, 90, 0, 0}, {"exclusive rights", 160000000, 400, 365, 0, 0}, {"a bribe", 55000000, -1000, 0, 0, 0},
	};
	return specs[std::min(int(favour), int(Favour::COUNT) - 1)];
}

std::string Forbidden(const Settings &settings, Favour favour)
{
	if (favour == Favour::Bribe && !settings[Setting::Bribes]) return "Bribes are not allowed in this game.";
	if (favour == Favour::Exclusive && !settings[Setting::TownRights]) return "Exclusive rights are not allowed in this game.";
	return "";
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

/* ---------------------------------------------------------------- What stations tell */

void Towns::Visit(uint32_t town, uint32_t station, uint8_t company, int32_t x, int32_t y, int32_t day)
{
	auto t = this->list.find(town);
	if (t == this->list.end()) return;
	TownStop &s = t->second.stops[station];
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
	GreatWork &g = t->second.great;
	if (g.state == GreatWork::State::Building) for (int k = 0; k < 2; k++) if (g.kind[k] == kind) { const int32_t put = std::min(amount, g.need[k] - g.got[k]); g.got[k] += put; amount -= put; }
	if (amount) t->second.got_month[kind] += amount;
}

void Towns::StopsJoined(uint32_t into, uint32_t from)
{
	for (auto &[id, t] : this->list) if (const auto old = t.stops.find(from); old != t.stops.end()) {
		const TownStop b = old->second;
		t.stops.erase(old);
		if (auto [it, fresh] = t.stops.try_emplace(into, b); !fresh) { TownStop &a = it->second; a.last = std::max(a.last, b.last); a.now += b.now; a.month += b.month; }
	}
}
void Towns::Forget(uint32_t station) { for (auto &[id, t] : this->list) t.stops.erase(station); }

void Towns::Merged(uint8_t from, uint8_t to)
{
	for (auto &[id, t] : this->list) {
		if (to) for (auto &[station, s] : t.stops) if (s.company == from) s.company = to;
		if (!to) std::erase_if(t.stops, [&](const auto &s) { return s.second.company == from; });
		t.served.erase(from); t.opinion.erase(from); t.refused_until.erase(from);
		if (std::erase(t.statues, from) && to && std::find(t.statues.begin(), t.statues.end(), to) == t.statues.end()) t.statues.push_back(to);
		if (std::erase(t.friends, from) && to && std::find(t.friends.begin(), t.friends.end(), to) == t.friends.end()) t.friends.push_back(to);
		if (t.great.patron == from) t.great.patron = to;
		if (t.exclusive == from) t.exclusive = to;
		if (t.founder == from) t.founder = to;
	}
	/* The name on the board of a great work. */
	std::vector<Building> boards;
	for (const auto &[cell, list] : this->buildings.Cells()) for (const BuildingPtr &b : *list) if (b->great != GreatStep::None && b->kept == from) boards.push_back(*b);
	for (Building &b : boards) { b.kept = to; this->buildings.Add(std::make_shared<Building>(b)); }
}

/* ---------------------------------------------------------------- The council */

void Towns::Judge(uint32_t town, uint8_t company, int32_t change, bool harm)
{
	auto t = this->list.find(town);
	if (t == this->list.end() || company == 0) return;
	int32_t &o = t->second.opinion[company];
	const bool friendly = std::find(t->second.friends.begin(), t->second.friends.end(), company) != t->second.friends.end();
	o = std::clamp(o + change, friendly && !harm ? std::min(o, 120) : -1000, 1000);
}

std::string Towns::Refuses(uint32_t town, uint8_t company, const char *what, int strictness) const
{
	auto t = this->list.find(town);
	if (t == this->list.end() || strictness <= 0) return "";
	const int32_t o = t->second.OpinionOf(company);
	if (o >= (strictness == 1 ? -300 : -80)) return "";
	return "The council of " + t->second.name + " doesn't allow " + what + ", because your name is " + OpinionWord(o) + " there. Plant trees near the town, or give it good service.";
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
	TownData &t = rv::ItemOf(this->list, id);
	const double reach = t.Radius() * 1.6 + 200;
	t.homes = t.jobs = t.buildings = t.empty = t.begun = 0;
	t.have.fill(0);
	int32_t live = 0;
	for (const BuildingPtr &b : this->buildings.Near(t.Centre() - Vec2{reach, reach}, t.Centre() + Vec2{reach, reach})) {
		if (b->town != id) continue;
		t.buildings++;
		t.have[size_t(LikeOf(b->kind))] += Counted(b->kind);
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
	const Climate climate = map.Choices().climate;
	if (climate == Climate::North && map.InSnow(c)) out = {Cargo::Food};
	if (climate == Climate::South && map.GroundAt(c.x, c.y, map.Height(c.x, c.y)).desert > 0.5) out = {Cargo::Food, Cargo::Water};
	return out;
}

std::vector<Cargo> Towns::Lacks(const TownData &t, const MapPlan &map, int32_t day) const
{
	std::vector<Cargo> out = Needs(t, map);
	std::erase_if(out, [&](Cargo c) { auto g = t.got.find(c); return g != t.got.end() && day - g->second <= 90; });
	return out;
}

int32_t Towns::ShopFull(const TownData &t, Cargo kind, int32_t more) const
{
	if (!this->rules.shops || !ShopSells(kind)) return 0;
	const auto s = t.shops.find(kind);
	return int32_t(std::min<int64_t>(((s == t.shops.end() ? 0 : int64_t(s->second)) * 2 + more) * 1000 / this->ShopNeed(t), 10000));
}

int32_t Towns::Trade(const TownData &t) const
{
	int32_t food = 0, goods = 0;
	for (const auto &[kind, much] : t.shops) {
		if (kind == Cargo::Fuel) continue; // It is only paid.
		int32_t &most = kind == Cargo::Food || kind == Cargo::Jam ? food : goods;
		most = std::max(most, std::min(1000, this->ShopFull(t, kind)));
	}
	return (food + goods) / 2;
}

int32_t Towns::SpeedOf(const TownData &t, const MapPlan &map, int32_t day, std::string *why) const
{
	static constexpr int GROWTH[5] = {0, 50, 100, 180, 320};
	static constexpr int SERVICE[6] = {9, 60, 92, 118, 138, 150};
	auto say = [&](const std::string &text) { if (why) *why = text; };
	if (this->rules.growth == 0) { say("Towns don't grow in this game."); return 0; }
	if (t.frozen) { say("Somebody has asked it to stop growing."); return 0; }
	if (const std::vector<Cargo> lacks = this->Lacks(t, map, day); !lacks.empty()) {
		if (why) {
			*why = std::string("It needs ") + SpecOf(lacks[0]).name + (lacks.size() > 1 ? std::string(" and ") + SpecOf(lacks[1]).name : "") + " before it can grow in this climate, and again at least every three months.";
			if (lacks.back() == Cargo::Water) *why += " Water goes to its water tower.";
		}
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
	const int32_t trade = this->Trade(t);
	if (why && trade >= 50) *why += " Its shops make it grow " + std::to_string(trade / 10) + "% faster.";
	base += base * trade / 1000;
	if (t.good_until > day) base *= 2;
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
	if (b.great == GreatStep::Wished) return "The town keeps this place for a great " + std::string(GreatOf(b.kind).name) + ", and looks for a sponsor.";
	if (b.great == GreatStep::Finished) return std::string("The great ") + GreatOf(b.kind).name + " of the town. Many people come to see it, so stations near by get more passengers.";
	if (b.great != GreatStep::None) return std::string("A great ") + GreatOf(b.kind).name + " is being built here.";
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
	return out;
}

void Towns::Month(uint32_t id, int32_t day)
{
	TownData &t = rv::ItemOf(this->list, id);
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
	/* Each month a sixth of the shops is sold, so this is the sum of about half a year, and one late train changes little. */
	for (int c = 0; c < CargosEnd(); c++) if (const Cargo kind = Cargo(c); kind != NOTHING && ShopSells(kind)) {
		const auto got = t.got_month.find(kind);
		const auto old = t.shops.find(kind);
		const int32_t now = (old == t.shops.end() ? 0 : old->second * 5 / 6) + (got == t.got_month.end() ? 0 : std::min(got->second, 10000000));
		if (now) t.shops[kind] = now; else t.shops.erase(kind);
	}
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

void Towns::Save(Saver &s) const
{
	s(this->rules, this->list, this->districts, this->next_town, this->next_building, this->next_district);
	s.Short(this->buildings.Count());
	for (const auto &[cell, list] : this->buildings.Cells()) for (const BuildingPtr &b : *list) s(*b);
}

bool Towns::Load(Loader &l)
{
	l(this->rules, this->list, this->districts, this->next_town, this->next_building, this->next_district);
	const uint64_t count = l.Short();
	for (uint64_t i = 0; i < count && l.Good(); i++) {
		if (!l.Take(1, sizeof(Building) + 80)) return false;
		auto b = std::make_shared<Building>();
		l(*b);
		if (b->id == 0 || b->id >= this->next_building || !std::isfinite(b->p.x + b->p.y + b->p.z + b->turn + b->width + b->depth)) return false;
		this->buildings.Add(std::move(b));
	}
	for (auto &[id, t] : this->list) {
		if (id == 0 || id >= this->next_town || t.id != id) return false;
		const GreatWork &g = t.great;
		if (g.which >= GREATS || g.paid > GREAT_PARTS || g.below > GREATS || g.part < 0) return false;
		for (const auto &[kind, much] : t.shops) if (much < 0 || much > 100000000) return false;
		if (g.state != GreatWork::State::None && !this->buildings.Find(g.building, g.Middle())) return false;
		for (size_t k = 0; k < 2; k++) if (g.got[k] < 0 || g.got[k] > g.need[k] || g.need[k] > 1000000) return false;
	}
	return l.Good() && this->buildings.Count() == count;
}

} // namespace rv
