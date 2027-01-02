// Riverfold: stations: names, what is in reach, ratings, waiting cargo, loading and unloading.
#include "rv/scenic.h"
#include "rv/addon.h"
#include "rv/airfield.h"
#include "rv/station.h"
#include "rv/town.h"
#include "rv/walk.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <set>

namespace rv {

using namespace tune;

static uint64_t Bit(Cargo kind) { return 1ull << int(kind); }
static std::string Capital(std::string text) { if (!text.empty() && text[0] >= 'a' && text[0] <= 'z') text[0] = char(text[0] - 32); return text; }
/** A part of an amount, where the rest is left to chance, so that small amounts are not always nothing. */
static int32_t Portion(int64_t amount, int64_t part, int64_t whole, Random &random)
{
	int64_t n = amount * part;
	int32_t more = random.Below(uint32_t(whole)) < n % whole ? 1 : 0;
	return int32_t(n / whole) + more;
}

HouseLife LifeOf(const House &house)
{
	/* A large house at a crossing has shops below and offices above. */
	if (house.kind == 3) return {26, 30, 12};
	return {8 + 2 * house.kind, 3, 1};
}

HouseLife LifeOf(const Building &b, int32_t day)
{
	if (b.empty || StepOf(b, day) != BuildStep::Finished) return {};
	HouseLife life{b.Homes(), b.Jobs(), 0, 0};
	if (b.great != GreatStep::None) { life.visits = GreatOf(b.kind).visits; return life; }
	switch (LikeOf(b.kind)) {
		case BuildingKind::Shop: life.shops = 5; break;
		case BuildingKind::Inn: life.shops = 3; life.visits = 25; break;
		case BuildingKind::MarketHall: life.shops = 20; break;
		case BuildingKind::DepartmentStore: life.shops = 30; break;
		case BuildingKind::Supermarket: life.shops = 25; break;
		case BuildingKind::Workshop: case BuildingKind::Offices: case BuildingKind::GlassTower: life.shops = 1; break;
		case BuildingKind::Church: case BuildingKind::School: case BuildingKind::Park: case BuildingKind::Square: life.visits = 40; break;
		case BuildingKind::Museum: case BuildingKind::Hospital: life.visits = 90; break;
		case BuildingKind::Theatre: life.visits = 140; break;
		case BuildingKind::Stadium: life.visits = 400; break;
		default: break;
	}
	return life;
}

/* ---------------------------------------------------------------- Names */

std::string Stations::NameFor(const Station &station, StopKind kind, const Economy &economy, const Place &place) const
{
	Vec2 p{station.x / 1000.0, station.y / 1000.0};
	const TownSpot *town = nullptr;
	double best = 1e18;
	for (const TownSpot &t : place.towns) { double d = (t.centre - p).Length() - t.radius; if (d < best) { best = d; town = &t; } }
	std::string base = town ? town->name : "Riverfold";
	std::vector<std::string> names;
	const double from = town ? (town->centre - p).Length() : 0;
	const bool inside = town && best < 0;

	/* A place at a mine or a factory is called after it. */
	for (uint32_t id : station.industries) if (auto i = economy.industries.find(id); i != economy.industries.end() && kind != StopKind::Bus) {
		std::string works = SpecOf(i->second.kind).name;
		bool capital = true;
		for (char &c : works) { if (capital) c = Capital(std::string(1, c))[0]; capital = c == ' '; }
		if (!inside) names.push_back(base + " " + works);
	}
	if (kind == StopKind::Dock) for (const char *word : {" Harbour", " Docks", " Quay", " Landing"}) names.push_back(base + word);
	if (kind == StopKind::Air) for (const char *word : {" Airport", " Airfield", " Skyport"}) names.push_back(base + word);
	if (inside && kind == StopKind::Rail) names.push_back(base);
	if (inside && from < town->radius * 0.35) { names.push_back(base + " Market Square"); names.push_back(base + " Old Town"); }
	/* What lies around. */
	double wet = 0, high = place.Height(p), around = 0;
	for (int i = 0; i < 12; i++) {
		Vec2 q = p + Vec2{Cos(i * PI / 6), Sin(i * PI / 6)} * 180;
		wet += place.Wet(q) || place.Height(q) < 0.5;
		around += place.Height(p + Vec2{Cos(i * PI / 6), Sin(i * PI / 6)} * 600) / 12;
	}
	if (wet >= 1) { names.push_back(base + " Waterside"); names.push_back(base + " Bankside"); }
	if (place.Woods(p) > 0.5) { names.push_back(base + " Woods"); names.push_back(base + " Glade"); }
	if (high > around + 18) { names.push_back(base + " Heights"); names.push_back(base + " Ridge"); }
	if (!inside && place.Farmland(p) > 0.5) { names.push_back(base + " Fields"); names.push_back(base + " Meadows"); }
	if (town) {
		static const char *ways[] = {" East", " North East", " North", " North West", " West", " South West", " South", " South East"};
		Vec2 d = p - town->centre;
		int way = (int(std::floor(Atan2(d.y, d.x * EAST) / (PI / 4) + 0.5)) + 8) % 8;
		names.push_back(base + ways[way]);
	}
	if (!inside) names.push_back(base + " Halt");
	for (const char *word : {" Lane", " Junction", " Gardens", " Corner", " Parkside", " Mill Road", " Green"}) names.push_back(base + word);
	for (size_t round = 1;; round++) for (const std::string &name : names) {
		std::string full = round == 1 ? name : name + " " + std::to_string(round);
		bool taken = false;
		for (auto &[id, s] : this->all) taken |= id != station.id && s.name == full;
		if (!taken) return full;
	}
}

/* ---------------------------------------------------------------- The parts */

void Stations::Date(int32_t year)
{
	auto now = std::make_shared<Layout>(*this->layout);
	for (auto &[id, s] : now->slabs) if (!s.year && !s.rig) s.year = year;
	this->layout = now;
}

void Stations::SetLayout(LayoutPtr now, Economy &economy, const Place &place, StationStyle style)
{
	/* Which parts each station had, to look only at those that change. */
	std::map<uint32_t, std::vector<uint32_t>> had, has;
	for (auto &[id, b] : this->layout->berths) had[b.station].push_back(id);
	for (auto &[id, b] : now->berths) has[b.station].push_back(id);
	this->layout = std::move(now);
	for (auto it = this->all.begin(); it != this->all.end();) {
		if (this->layout->owners.contains(it->second.part_of ? it->second.part_of : it->first)) { ++it; continue; }
		for (Packet &p : it->second.waiting.packets) economy.Lose(p);
		for (auto w = this->ways.begin(); w != this->ways.end();) w = w->first / 64 == it->first ? this->ways.erase(w) : std::next(w);
		it = this->all.erase(it);
	}
	for (auto &[id, company] : this->layout->owners) {
		if (auto found = this->all.find(id); found != this->all.end()) { if (had[id] != has[id]) { this->Follow(found->second); this->Look(found->second, economy, place); } continue; }
		Station s;
		s.id = id; s.company = company; s.style = style;
		StopKind kind = StopKind::Rail;
		for (auto &[b, berth] : this->layout->berths) if (berth.station == id) {
			Vec2 p = (berth.line[(berth.line.size() - 1) / 2] + berth.line[berth.line.size() / 2]) * 0.5;
			s.x = s.label_x = int32_t(std::lround(p.x * 1000)); s.y = s.label_y = int32_t(std::lround(p.y * 1000));
			kind = berth.kind;
			break;
		}
		this->Look(s, economy, place);
		s.name = this->NameFor(s, kind, economy, place);
		for (const TownSpot &t : place.towns) if (company && t.id == s.town) economy.Settle(company, t.name);
		this->all.emplace(id, std::move(s));
	}
}

/**
 * Trips are paid from the place of a station. It stays where it is as long as a part is near, and otherwise moves to the nearest part,
 * or somebody could walk a station across the map, part by part, and be paid for a long trip.
 */
void Stations::Follow(Station &s)
{
	const Vec2 at{s.x / 1000.0, s.y / 1000.0};
	double best = 1e18;
	Vec2 to;
	for (auto &[id, b] : this->layout->berths) if (b.station == s.id) {
		const Vec2 middle = (b.line[(b.line.size() - 1) / 2] + b.line[b.line.size() / 2]) * 0.5;
		if (const double d = b.Distance(at); d < best) { best = d; to = middle; }
	}
	if (best < STATION_NEAR || best > 1e17) return;
	s.x = int32_t(std::lround(to.x * 1000)); s.y = int32_t(std::lround(to.y * 1000));
	if (Metres(s.x, s.y, s.label_x, s.label_y) > STATION_NEAR) { s.label_x = s.x; s.label_y = s.y; }
}

uint64_t WhatTownTakes(int64_t pull, int64_t neighbours, int64_t shops)
{
	uint64_t takes = 0;
	for (int c = 0; c < CargosEnd(); c++) {
		Cargo kind = Cargo(c);
		if (!TownTakes(kind)) continue;
		bool group = SpecOf(kind).group == CargoGroup::People;
		if (group ? pull >= 20 : neighbours >= 120 && shops >= 8) takes |= Bit(kind);
	}
	return takes;
}

Catchment WhoIsServed(const Layout &layout, uint32_t station, const Place &place, const Economy &economy, uint32_t only)
{
	Neighbours near{economy.Sites(), {}, economy.settings[Setting::Walking], economy.clock.day};
	for (auto &[id, c] : economy.companies) if (c.head.built) near.heads.push_back({id, {c.head.x / 1000.0, c.head.y / 1000.0}});
	return WhoIsServed(layout, station, place, near, only);
}
Catchment WhoIsServed(const Layout &layout, uint32_t station, const Place &place, const Neighbours &around, uint32_t only)
{
	Catchment out;
	std::vector<const Berth *> mine;
	double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
	for (auto &[id, b] : layout.berths) if (b.station == station) {
		mine.push_back(&b);
		const double r = ReachOf(b);
		for (Vec2 p : b.line) { x0 = std::min(x0, p.x - r); y0 = std::min(y0, p.y - r); x1 = std::max(x1, p.x + r); y1 = std::max(y1, p.y + r); }
	}
	if (mine.empty()) return out;
	bool people = false;
	for (const Berth *b : mine) people |= Carries(b->kind, Cargo::People);
	for (const SitePtr &site : *around.sites) {
		if (only && site->id != only) continue;
		const WorksSpec &spec = SpecOf(site->kind);
		const double round = spec.half_width + spec.half_depth;
		const Vec2 m = site->Middle();
		if (m.x < x0 - round || m.y < y0 - round || m.x > x1 + round || m.y > y1 + round) continue;
		bool near = false;
		for (const Berth *b : mine) for (Vec2 p : b->line) near |= site->Distance(p) <= ReachOf(*b);
		if (!near) continue;
		out.industries.push_back(site->id);
		for (Cargo kind : SlotsOf(site->kind).in) out.takes |= Bit(kind);
		for (Cargo kind : SlotsOf(site->kind).out) for (const Berth *b : mine) if (Carries(b->kind, kind)) out.brings |= Bit(kind);
	}
	if (only) return out;
	for (auto &[id, head] : around.heads) for (const Berth *b : mine) if (b->Distance(head) <= ReachOf(*b) + Headquarters::HALF) { out.heads.push_back(id); break; }
	int64_t pull = 0, neighbours = 0, shops = 0;
	const Walk walk(place, layout, mine, Barrier(around.walking));
	auto count = [&](Vec2 p, const HouseLife &life) {
		const bool travels = walk.Reaches(p, Cargo::People), goods = walk.Reaches(p, Cargo::Food);
		if (goods) { neighbours += life.people; shops += life.shops; }
		if (travels) pull += life.people / 3 + life.jobs + life.shops * 3 + life.visits;
		if (travels || goods) { out.people += life.people; out.jobs += life.jobs; out.shops += life.shops; }
		return travels || goods;
	};
	for (const House &h : place.houses) count(h.p.XY(), LifeOf(h));
	if (place.buildings) for (const BuildingPtr &b : place.buildings->Near({x0, y0}, {x1, y1})) if (count(b->p.XY(), LifeOf(*b, around.day))) out.buildings.push_back(b->id);
	if (people) pull += 40 * int64_t(out.industries.size()) + 60 * int64_t(out.heads.size());
	out.takes |= WhatTownTakes(pull, neighbours, shops);
	if (neighbours > 0) {
		uint64_t great = 0;
		double nearest = 1e18;
		for (const TownSpot &t : place.towns) if (const double d = (t.centre - mine[0]->line[0]).Length() - t.radius; d < nearest) { nearest = d; great = t.takes; }
		out.takes |= great;
	}
	if (!out.heads.empty()) out.takes |= Bit(Cargo::People) | Bit(Cargo::Mail);
	if (people && pull > 0) out.brings |= Bit(Cargo::People) | Bit(Cargo::Mail);
	return out;
}

void Stations::Look(Station &station, Economy &economy, const Place &place)
{
	const uint32_t place_of = station.part_of ? station.part_of : station.id;
	std::vector<const Berth *> mine;
	std::vector<std::pair<const Station *, const Berth *>> others;
	double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
	for (auto &[id, b] : this->layout->berths) if (b.station == place_of) {
		mine.push_back(&b);
		double r = ReachOf(b);
		for (Vec2 p : b.line) { x0 = std::min(x0, p.x - r); y0 = std::min(y0, p.y - r); x1 = std::max(x1, p.x + r); y1 = std::max(y1, p.y + r); }
	}
	for (auto &[id, b] : this->layout->berths) {
		if (b.station == place_of || !Carries(b.kind, Cargo::People)) continue;
		const double r = ReachOf(b);
		if (b.line[0].x > x0 - r - PLATFORM_MOST && b.line[0].x < x1 + r + PLATFORM_MOST &&
		    b.line[0].y > y0 - r - PLATFORM_MOST && b.line[0].y < y1 + r + PLATFORM_MOST) {
			if (auto s = this->all.find(b.station); s != this->all.end()) others.push_back({&s->second, &b});
		}
	}

	station.industries.clear();
	station.heads.clear();
	for (const SitePtr &site : *economy.Sites()) {
		if (station.only && site->id != station.only) continue;
		const WorksSpec &spec = SpecOf(site->kind);
		double round = spec.half_width + spec.half_depth;
		Vec2 m = site->Middle();
		if (m.x < x0 - round || m.y < y0 - round || m.x > x1 + round || m.y > y1 + round) continue;
		bool near = false;
		for (const Berth *b : mine) for (Vec2 p : b->line) near |= site->Distance(p) <= ReachOf(*b);
		if (near) station.industries.push_back(site->id);
	}
	auto reached = [&](Vec2 p, double room) { for (const Berth *b : mine) if (b->Distance(p) <= ReachOf(*b) + room) return true; return false; };
	if (!station.only) for (auto &[id, c] : economy.companies) if (c.head.built && reached({c.head.x / 1000.0, c.head.y / 1000.0}, Headquarters::HALF)) station.heads.push_back(id);

	/* The town, and what lives and works there. */
	Vec2 sign{station.x / 1000.0, station.y / 1000.0};
	double nearest = 1e18;
	station.town = 0;
	for (const TownSpot &t : place.towns) { double d = (t.centre - sign).Length() - t.radius; if (d < nearest) { nearest = d; station.town = t.id; } }
	int64_t homes = 0, pull = 0, shops = 0, neighbours = 0;
	auto rating = [](const Station &s) { auto r = s.rated.find(Cargo::People); return r == s.rated.end() ? 0 : int64_t(r->second.rating); };
	const int64_t own = station.rated.contains(Cargo::People) ? std::max<int64_t>(rating(station), 1) : RATE_START; // What it would have with a first line.
	int64_t guests = 0; // The other companies here.
	if (station.part_of) if (auto s = this->all.find(place_of); s != this->all.end()) guests += rating(s->second);
	this->EachPart(place_of, [&](uint32_t id, const Station &o) { if (id != station.id) guests += rating(o); });
	std::map<uint32_t, int64_t> theirs;
	for (auto &[s, b] : others) if (!theirs.contains(s->id)) theirs[s->id] = this->RatingAt(s->id, Cargo::People);
	const Walk walk(place, *this->layout, mine, Barrier(economy.settings[Setting::Walking]));
	auto count = [&](Vec2 p, const HouseLife &life) {
		if (p.x < x0 || p.y < y0 || p.x > x1 || p.y > y1) return;
		const bool people = walk.Reaches(p, Cargo::People), goods = walk.Reaches(p, Cargo::Food);
		if (goods) { neighbours += life.people; shops += life.shops; }
		if (!people) return;
		pull += life.people / 3 + life.jobs + life.shops * 3 + life.visits;
		/* Who lives between two stations chooses the better one more often. */
		int64_t sum = own + guests;
		const Station *last = nullptr;
		for (auto &[s, b] : others) if (s != last && !s->only && b->Distance(p) <= ReachOf(*b)) { sum += rv::ItemOf(theirs, s->id); last = s; }
		homes += life.people * 100 * own / sum;
	};
	if (!station.only) for (const House &h : place.houses) count(h.p.XY(), LifeOf(h));
	if (!station.only && place.buildings) for (const BuildingPtr &b : place.buildings->Near({x0, y0}, {x1, y1})) count(b->p.XY(), LifeOf(*b, economy.clock.day));
	if (station.town == 0) homes = pull = shops = neighbours = 0;
	/* The people of a rig live there, and choose between the companies that come. */
	bool rig = false;
	for (const Berth *b : mine) if (auto slab = this->layout->slabs.find(b->yard); slab != this->layout->slabs.end() && slab->second.rig) rig = true;
	if (rig && station.town) {
		homes = RIG_CREW * 100 * own / (own + guests);
		pull = RIG_CREW;
	}
	bool people = false;
	for (const Berth *b : mine) people |= Carries(b->kind, Cargo::People);
	if (people && station.town) pull += 40 * int64_t(station.industries.size()) + 60 * int64_t(station.heads.size()); // Their workers.
	station.homes = int32_t(homes / 100);
	station.pull = int32_t(pull);
	station.town_takes = WhatTownTakes(pull, neighbours, shops);
	if (neighbours > 0) for (const TownSpot &t : place.towns) if (t.id == station.town) station.town_takes |= t.takes;
	uint64_t accepts = station.town_takes;
	if (!station.heads.empty()) accepts |= Bit(Cargo::People) | Bit(Cargo::Mail);
	for (uint32_t id : station.industries) if (auto i = economy.industries.find(id); i != economy.industries.end() && i->second.state != WorkState::Building) for (Cargo kind : SlotsOf(i->second.kind).in) accepts |= Bit(kind);
	station.accepts = accepts;
	if (!station.looked || station.arrived == 0) { station.told = accepts; station.looked = true; return; }
	for (bool more : {true, false}) {
		uint64_t changed = more ? accepts & ~station.told : station.told & ~accepts;
		std::string list;
		for (int c = 0; c < CargosEnd(); c++) if (changed >> c & 1) list += (list.empty() ? "" : ", ") + std::string(SpecOf(Cargo(c)).name);
		if (!list.empty()) economy.Tell(NewsKind::StationAccepts, 0, station.company, {}, station.x, station.y, station.name + (more ? " now takes " : " no longer takes ") + list + ".", station.name, station.company);
	}
	station.told = accepts;
}

Answer Stations::Do(uint8_t company, const StationCommand &command, const Economy &economy)
{
	Answer answer;
	if (auto *rule = std::get_if<GoalRule>(&command)) {
		if (!Known(rule->kind)) return answer;
		if (rule->real) this->real |= Bit(rule->kind); else this->real &= ~Bit(rule->kind);
		answer.ok = true;
		return answer;
	}
	if (auto *share = std::get_if<ShareStations>(&command)) {
		if (share->company == company || !economy.companies.contains(share->company)) { answer.message = "Choose another company."; return answer; }
		std::vector<uint8_t> &g = this->guests[company];
		std::erase(g, share->company);
		if (share->on) g.insert(std::lower_bound(g.begin(), g.end(), share->company), share->company);
		if (g.empty()) this->guests.erase(company);
		this->layout = std::make_shared<const Layout>(*this->layout); // All vehicles look at their stations again.
		answer.ok = true; answer.id = share->company;
		return answer;
	}
	uint32_t id = std::visit([](auto &c) { if constexpr (requires { c.station; }) return c.station; else return 0u; }, command);
	auto found = this->all.find(id);
	if (found == this->all.end()) { answer.message = "This station no longer exists."; return answer; }
	Station &s = found->second;
	answer.id = id;
	const auto whole = this->all.find(PlaceOf(id));
	if (whole != this->all.end() && whole->second.company == 0) { answer.message = "This station is for everybody, so nobody can change it."; return answer; }
	if (s.company != company || s.part_of) { answer.message = "This station belongs to another company."; return answer; }
	if (auto *c = std::get_if<NameStation>(&command)) {
		std::string name = c->name;
		while (!name.empty() && name.back() == ' ') name.pop_back();
		while (!name.empty() && name.front() == ' ') name.erase(0, 1);
		if (name.empty() || name.size() > 40 || !IsText(name)) { answer.message = "A name has 1 to 40 letters."; return answer; }
		for (auto &[other, o] : this->all) if (other != id && o.name == name) { answer.message = "There is already a station with this name."; return answer; }
		s.name = name; s.named = true;
	} else if (auto *c = std::get_if<MoveLabel>(&command)) {
		if (Metres(s.x, s.y, c->x, c->y) > STATION_SPREAD) { answer.message = "This is too far from the station."; return answer; }
		s.label_x = c->x; s.label_y = c->y;
	} else if (auto *c = std::get_if<ServeOnly>(&command)) {
		if (c->industry && std::find(s.industries.begin(), s.industries.end(), c->industry) == s.industries.end()) { answer.message = "This industry is not in reach of the station."; return answer; }
		s.only = c->industry;
	} else if (auto *c = std::get_if<SetStyle>(&command)) {
		if (!Known(c->style)) return answer;
		if (economy.Today().year < SpecOf(c->style).from) { answer.message = "This kind of station does not exist yet."; return answer; }
		if (c->style != s.style && !SpecOf(c->style).Free()) { answer.message = std::string(SpecOf(c->style).name) + " has rules of its own. Build it as a new station."; return answer; }
		s.style = c->style;
	}
	for (auto o = this->all.lower_bound(PART_STEP); o != this->all.end(); ++o) if (o->second.part_of == id) {
		o->second.name = s.name; o->second.named = s.named; o->second.label_x = s.label_x; o->second.label_y = s.label_y; o->second.only = s.only; o->second.style = s.style;
	}
	answer.ok = true;
	return answer;
}

std::map<uint32_t, uint32_t> Stations::Join(uint32_t into, uint32_t from, Economy &economy)
{
	/* A friend can have a part of its own in both. */
	std::map<uint32_t, uint32_t> moved{{from, into}};
	this->EachPart(from, [&](uint32_t id, const Station &s) {
		uint32_t to = this->PartFor(into, s.company);
		if (!to || to == into) { to = into; do to += PART_STEP; while (this->all.contains(to) || std::any_of(moved.begin(), moved.end(), [&](const auto &m) { return m.second == to; })); }
		moved[id] = to;
	});
	auto now = [&](uint32_t id) { const auto m = moved.find(id); return m == moved.end() ? id : m->second; };
	for (auto &[old, to] : moved) {
		Station b = std::move(rv::ItemOf(this->all, old));
		this->all.erase(old);
		auto found = this->all.find(to);
		if (found == this->all.end()) { b.id = to; b.part_of = into; this->all.emplace(to, std::move(b)); continue; }
		Station &a = found->second;
		for (auto &[kind, r] : b.rated) {
			auto [it, fresh] = a.rated.try_emplace(kind, r);
			if (fresh) continue;
			Station::Rated &w = it->second;
			/* The rating counts for what came to each of them. */
			const int64_t here = int64_t(w.in) + w.in_month + 1, there = int64_t(r.in) + r.in_month + 1;
			w.rating = int32_t((w.rating * here + r.rating * there) / (here + there));
			if (r.last > w.last) { w.last = r.last; w.kmh = r.kmh; w.age = r.age; }
			w.in += r.in; w.in_month += r.in_month; w.gone += r.gone; w.gone_month += r.gone_month; w.part += r.part;
			for (size_t i = 0; i < std::min(w.piles.size(), r.piles.size()); i++) w.piles[w.piles.size() - 1 - i] += r.piles[r.piles.size() - 1 - i];
		}
		for (Packet &p : b.waiting.packets) a.waiting.Add(std::move(p));
		a.here.merge(b.here);
		for (auto &[home, people] : b.back) a.back[home] += people;
		a.arrived |= b.arrived; a.boost = std::max(a.boost, b.boost); a.boost_until = std::max(a.boost_until, b.boost_until); a.statue |= b.statue;
		if (a.only != b.only) a.only = 0;
		a.earned += b.earned; a.earned_before += b.earned_before;
		a.looked = false;
	}
	/* Everything that names one of them. Who wanted to go from one to the other is there. */
	for (auto &[id, s] : this->all) {
		std::map<uint32_t, int32_t> back;
		for (auto &[home, people] : s.back) if (now(home) != id) back[now(home)] += people;
		s.back = std::move(back);
		Load waiting;
		for (Packet &p : s.waiting.packets) {
			p.goal = now(p.goal); p.station = now(p.station);
			if (p.goal && PlaceOf(p.goal) == PlaceOf(id)) economy.Lose(p); else waiting.Add(std::move(p));
		}
		s.waiting = std::move(waiting);
	}
	for (auto &[id, l] : this->lines) for (uint32_t &stop : l.stops) stop = now(stop);
	std::map<Way, Flow> along;
	for (auto &[way, f] : this->flows) {
		const Way w{now(way.from), now(way.to), way.kind};
		if (w.from == w.to) continue;
		along[w].now += f.now; along[w].month += f.month;
	}
	this->flows = std::move(along);
	/* The ways of travellers to it, and past it, are found again in the next ticks. */
	std::erase_if(this->ways, [&](const auto &w) { return w.first / 64 == from || w.first / 64 == into; });
	for (auto &[key, w] : this->ways) for (size_t i = w.from.size(); i-- > 0;) if (moved.contains(w.from[i])) { w.from.erase(w.from.begin() + std::ptrdiff_t(i)); w.ticks.erase(w.ticks.begin() + std::ptrdiff_t(i)); }
	return moved;
}

void Stations::Merged(uint8_t from, uint8_t to)
{
	auto now = std::make_shared<Layout>(*this->layout);
	for (auto &[id, company] : now->owners) if (company == from) company = to;
	this->layout = now;
	for (auto &[id, s] : this->all) if (s.company == from) s.company = to;
	for (auto &[id, l] : this->lines) if (l.company == from) l.company = to;
	this->Leaves(from, to);
}

/* ---------------------------------------------------------------- Stations for everybody, and for friends */

bool Stations::MayStop(uint32_t station, uint8_t company) const
{
	auto s = this->all.find(PlaceOf(station));
	if (s == this->all.end()) return false;
	if (s->second.company == 0 || s->second.company == company) return true;
	auto g = this->guests.find(s->second.company);
	return g != this->guests.end() && std::binary_search(g->second.begin(), g->second.end(), company);
}

void Stations::Leaves(uint8_t company, uint8_t heir)
{
	this->guests.erase(company);
	for (auto &[id, g] : this->guests) if (std::erase(g, company) && heir && heir != id && !std::binary_search(g.begin(), g.end(), heir)) g.insert(std::lower_bound(g.begin(), g.end(), heir), heir);
	std::erase_if(this->guests, [](const auto &g) { return g.second.empty(); });
}

int32_t Stations::RatingAt(uint32_t place, Cargo kind) const
{
	int32_t sum = 0;
	auto add = [&](uint32_t, const Station &s) { if (auto r = s.rated.find(kind); r != s.rated.end()) sum += r->second.rating; };
	if (auto s = this->all.find(place); s != this->all.end()) add(place, s->second);
	this->EachPart(place, add);
	return sum;
}

uint32_t Stations::PartFor(uint32_t station, uint8_t company) const
{
	auto s = this->all.find(station);
	if (s == this->all.end() || s->second.company == company || s->second.part_of) return s == this->all.end() ? 0 : station;
	for (auto &[id, o] : this->all) if (o.part_of == station && o.company == company) return id;
	return 0;
}

uint32_t Stations::OpenPart(uint32_t station, uint8_t company)
{
	if (const uint32_t id = this->PartFor(station, company); id || !this->all.contains(station)) return id;
	Station s = rv::ItemOf(this->all, station);
	s.part_of = station; s.company = company; s.looked = false; s.homes = 0;
	s.rated.clear(); s.waiting = {}; s.here.clear(); s.back.clear(); s.arrived = 0; s.boost = 0; s.boost_until = 0; s.statue = false;
	/* A number that no station will ever have. */
	s.id = station;
	do s.id += PART_STEP; while (this->all.contains(s.id));
	const uint32_t id = s.id;
	this->all.emplace(id, std::move(s));
	return id;
}

/** Parts that no line and no ship uses, and where nothing is left. */
void Stations::DropParts()
{
	std::set<uint32_t> used;
	for (auto &[id, l] : this->lines) used.insert(l.stops.begin(), l.stops.end());
	for (auto it = this->all.begin(); it != this->all.end();) {
		const Station &s = it->second;
		if (!s.part_of || !s.rated.empty() || !s.here.empty() || used.contains(it->first)) { ++it; continue; }
		for (auto w = this->ways.begin(); w != this->ways.end();) w = w->first / 64 == it->first ? this->ways.erase(w) : std::next(w);
		it = this->all.erase(it);
	}
}

bool Stations::Busy(uint32_t berth) const { for (auto &[id, s] : this->all) for (auto &[v, h] : s.here) if (h.berth == berth) return true; return false; }
int Stations::Parts(uint8_t company, uint32_t only) const
{
	int n = 0;
	auto counts = [&](uint32_t station) { return rv::ItemOf(this->layout->owners, station) == company && (!only || station == only); };
	for (auto &[id, b] : this->layout->berths) n += counts(b.station);
	for (auto &[id, s] : this->layout->slabs) if (s.field.size && counts(s.station)) n += FieldUpkeep(s.field);
	return n;
}
int Stations::Served(uint8_t company, int64_t tick) const
{
	int n = 0;
	for (auto &[id, s] : this->all) {
		bool served = false;
		for (auto &[kind, r] : s.rated) served |= tick - r.last < 91 * DAY_TICKS;
		n += s.company == company && served;
	}
	return n;
}

/* ---------------------------------------------------------------- Ratings and waiting */

std::vector<Stations::Pull> Stations::ReasonsOf(const Station &s, Cargo kind, int64_t tick) const
{
	std::vector<Pull> out;
	auto found = s.rated.find(kind);
	if (found == s.rated.end()) return out;
	const Station::Rated &r = found->second;
	auto share = [](int64_t points, int64_t best, int64_t worst, int64_t now) { return int32_t(points * std::clamp<int64_t>(worst - now, 0, worst - best) / (worst - best)); };
	bool ready = false;
	for (auto &[id, h] : s.here) ready |= (h.wants & Bit(kind)) != 0;
	out.push_back({"For every station", RATE_BASE});
	out.push_back({"How often a vehicle comes", share(RATE_OFTEN, OFTEN_BEST, OFTEN_WORST, ready ? 0 : tick - r.last)});
	out.push_back({"One stands ready to load", ready ? RATE_READY : 0});
	out.push_back({"Speed of the last vehicle", int32_t(RATE_SPEED * std::clamp(r.kmh - 30, 0, 170) / 170)});
	out.push_back({"Age of the last vehicle", share(RATE_MODERN, 0, MODERN_YEARS, r.age)});
	/* Full points up to the cargo of one month, nothing at four months, and a loss up to eight. */
	int64_t usual = std::max(r.in_month, 30), waiting = s.waiting.Amount(kind);
	out.push_back({"How much is waiting", int32_t(std::clamp<int64_t>(RATE_FEW * (4 * usual - waiting) / (3 * usual), -RATE_FEW, RATE_FEW))});
	if (s.statue) out.push_back({"The statue in the town", RATE_STATUE});
	if (s.boost && tick < s.boost_until) out.push_back({s.boost > 0 ? "Advertising" : "An accident", s.boost});
	return out;
}

void Stations::Rate(Station &s, Economy &economy)
{
	const int64_t tick = economy.clock.tick;
	for (auto it = s.rated.begin(); it != s.rated.end();) {
		Cargo kind = it->first;
		Station::Rated &r = it->second;
		int32_t goal = 0;
		for (const Pull &p : this->ReasonsOf(s, kind, tick)) goal += p.points;
		goal = std::clamp(goal, 0, 1000);
		r.rating += std::clamp(goal - r.rating, -RATE_STEP, RATE_STEP);

		/* Some of what waits goes home or spoils. More with a poor rating, and much more when there is a pile. */
		int32_t waiting = s.waiting.Amount(kind);
		if (waiting > 0) {
			int64_t part = int64_t(110 - SpecOf(kind).waits) * (1000 - r.rating) * (waiting > 2 * std::max(r.in_month, 30) ? 3 : 1); // Of 5,000,000.
			if (kind == Cargo::People && s.arrived >> int(Fleet::Ships) & 1) part /= DOCK_PATIENCE;
			int32_t gone = std::min(Portion(waiting, part, 5000000, this->random), waiting);
			for (Packet &p : s.waiting.Take(kind, gone).packets) economy.Lose(p);
			r.gone += gone;
		}
		/* Slow ships can be under way for more than a year. As long as their line exists, it goes on. */
		bool comes = false;
		if (tick - r.last > GONE_TICKS) for (auto &[id, l] : this->lines) comes |= (l.carries & Bit(kind)) && std::find(l.stops.begin(), l.stops.end(), s.id) != l.stops.end();
		if (tick - r.last > GONE_TICKS && s.here.empty() && !comes) {
			for (Packet &p : s.waiting.Take(kind, INT32_MAX).packets) economy.Lose(p);
			it = s.rated.erase(it);
			continue;
		}
		++it;
	}
}

void Stations::Claims(const Party &party, Cargo kind, std::vector<Claim> &out) const
{
	for (auto &[id, s] : this->all) {
		auto r = s.rated.find(kind);
		if (r == s.rated.end()) continue;
		bool near = party.type == Party::Type::Industry ? std::binary_search(s.industries.begin(), s.industries.end(), party.id) : party.type == Party::Type::Head && std::find(s.heads.begin(), s.heads.end(), party.id) != s.heads.end();
		if (near) out.push_back({id, s.company, r->second.rating, s.x, s.y});
	}
}

void Stations::Arrive(uint32_t station, Packet p, Economy &economy)
{
	auto s = this->all.find(station);
	if (s == this->all.end() || !s->second.rated.contains(p.kind)) { economy.Lose(p); return; }
	p.station = station; p.x = s->second.x; p.y = s->second.y;
	if (this->real & Bit(p.kind)) {
		p.goal = this->ChooseGoal(s->second, p.kind, false);
		/* People stay at home when there is no way. Other cargo then goes to anybody. */
		if (p.goal == 0 && SpecOf(p.kind).group == CargoGroup::People) { economy.Lose(p); return; }
	}
	s->second.rated[p.kind].in += p.amount;
	s->second.waiting.Add(std::move(p));
}

void Stations::Step(Economy &economy, const Place &place)
{
	const int64_t tick = economy.clock.tick;
	/* A little in each tick, so that no tick is long. */
	if (!this->all.empty()) {
		auto s = this->all.lower_bound(this->next_look);
		if (s == this->all.end()) s = this->all.begin();
		this->Look(s->second, economy, place);
		this->next_look = s->first + 1;
	}
	if (tick % MONTH_TICKS == 0) {
		this->DropParts();
		for (auto &[way, f] : this->flows) { f.month = int32_t((f.month * int64_t(3) + std::min(f.now, 1000000) * int64_t(100)) / 4); f.now = 0; }
		std::erase_if(this->flows, [&](auto &f) { return f.second.month < 25 || !this->all.contains(f.first.from) || !this->all.contains(f.first.to); });
	}
	/* Every kind of cargo uses the same two destinations this tick. */
	uint64_t carried = 0;
	if (this->real && !this->all.empty()) for (const auto &[id, line] : this->lines) carried |= line.carries;
	if (const uint64_t active = carried & this->real) {
		auto s = this->all.lower_bound(this->next_way);
		uint32_t goals[2];
		for (uint32_t &goal : goals) {
			if (s == this->all.end() || s->second.part_of) s = this->all.begin();
			goal = s->first;
			++s;
		}
		for (int c = 0, end = CargosEnd(); c < end; c++) if (active >> c & 1) {
			for (uint32_t goal : goals) this->FindWays(goal * 64 + c);
			this->next_way = goals[1] + 1;
		}
	}

	if (const int32_t y = DateOf(economy.clock.day).year; y != this->year) { if (this->year) for (auto &[id, s] : this->all) { s.earned_before = s.earned; s.earned = 0; } this->early.clear(); this->year = y; }
	for (auto &[id, s] : this->all) {
		if ((tick + id * 37) % WORK_TICKS == 0) {
			this->Wait(s, economy);
			this->Rate(s, economy);
			this->Travel(s, economy);
		}
		if ((tick + id * 37) % MONTH_TICKS == 0) for (auto &[kind, r] : s.rated) {
			r.in_month = (r.in_month + r.in + 1) / 2; r.in = 0;
			r.gone_month = r.gone; r.gone = 0;
			r.ratings.push_back(r.rating); r.piles.push_back(s.waiting.Amount(kind));
			if (r.ratings.size() > 24) { r.ratings.erase(r.ratings.begin()); r.piles.erase(r.piles.begin()); }
		}
	}
}

/* ---------------------------------------------------------------- Loading and unloading */

constexpr int CHANGE_STAY = 200; ///< Ticks for changing wagons at a station: 10 seconds.
constexpr int SHIFT = 120; ///< Ticks for moving a long train to its next part.

Drop Stations::DropAt(const Station &s, const Caller &c, Cargo kind) const
{
	Drop d;
	d.company = c.company; d.fleet = c.fleet; d.vehicle = {Reason::Type::Vehicle, c.vehicle};
	d.station = s.id; d.x = s.x; d.y = s.y;
	d.industries = s.industries;
	d.heads = s.heads;
	d.town = s.town_takes & Bit(kind) ? s.town : 0;
	if (const auto t = this->pays.find(d.town); t != this->pays.end()) if (const auto p = t->second.find(kind); p != t->second.end()) d.pay = p->second;
	return d;
}

uint64_t Stations::Kinds(const std::vector<Hold> &holds) { uint64_t out = 0; for (const Hold &h : holds) if (h.room > 0 && h.kind != NOTHING) out |= Bit(h.kind); return out; }
int Stations::FullOf(const std::vector<Hold> &holds)
{
	int64_t room = 0, in = 0;
	for (const Hold &h : holds) { room += h.room; in += h.load.Amount(); }
	return room ? int(in * 100 / room) : 0;
}

uint32_t Stations::ChooseBerth(const std::vector<Option> &options, double train_length) const
{
	/* In the same unit as the cost of the way: metres. Waiting for a train is worse than a detour of a kilometre. */
	const Option *best = nullptr;
	int64_t least = 0;
	for (const Option &o : options) {
		auto b = this->layout->berths.find(o.berth);
		if (b == this->layout->berths.end()) continue;
		int64_t cost = int64_t(o.cost) + (o.taken ? 1500 : 0) + (b->second.Length() + 0.5 < train_length ? 700 : 0) + (o.turns ? 400 : 0);
		if (!best || cost < least || (cost == least && o.berth < best->berth)) { best = &o; least = cost; }
	}
	return best ? best->berth : 0;
}

void Stations::Begin(Caller &c, uint32_t berth, int32_t train_length, std::vector<Hold> &holds, Economy &economy)
{
	const int64_t tick = economy.clock.tick;
	auto b = this->layout->berths.find(berth);
	c.phase = Caller::Phase::Done;
	c.why.clear();
	c.total = c.earned = 0;
	if (b == this->layout->berths.end()) { c.why = "This station no longer exists."; return; }
	uint32_t at = b->second.station;
	if (!this->MayStop(at, c.company)) { c.why = "This station belongs to another company."; return; }
	if (rv::ItemOf(this->all, at).company != c.company) {
		/* After companies have merged there can be two parts. Then its line knows which one. */
		auto l = this->lines.find(c.line);
		const uint32_t next = l != this->lines.end() && c.stop >= 0 && c.stop < int(l->second.stops.size()) ? l->second.stops[c.stop] : 0;
		auto known = this->all.find(next);
		at = known != this->all.end() && known->second.part_of == at && known->second.company == c.company ? next : this->OpenPart(at, c.company);
	}
	Station &s = rv::ItemOf(this->all, at);
	c.station = s.id; c.berth = berth; c.since = tick; c.window = 0; c.shift = 0; c.idle = 0;
	int32_t platform = std::max(1, int32_t(std::lround(b->second.Length() * 10)));
	/* As many parts as have a wagon. A truck is one, also when its tail is behind the end of the stop. */
	c.windows = 1;
	if (train_length > platform + 5) for (const Hold &h : holds) c.windows = std::max(c.windows, (h.from + h.to) / 2 / platform + 1);
	if (c.windows > 1) c.why = "The platform is too short, so the train is handled in " + std::to_string(c.windows) + " parts.";
	c.phase = Caller::Phase::Unloading;
	for (Hold &h : holds) for (Packet &p : h.load.packets) if (p.kind == Cargo::People) { p.seen += c.seen; p.looks += c.looks; }
	c.seen = c.looks = 0;
	if (std::all_of(holds.begin(), holds.end(), [&](const Hold &h) { return h.kind == c.refit; })) c.refit = NOTHING; // It is right already.
	c.chose = false;
	for (int k = 0; k < CargosEnd(); k++) if (!Carries(b->second.kind, Cargo(k))) c.any &= ~(1ull << k);

	this->Opens(c.line, c.load == Loading::Nothing ? 0 : this->Kinds(holds), c.kmh, economy);
	Station::Here here;
	here.since = tick; here.line = c.line; here.berth = berth;
	uint64_t can = 0;
	for (const Hold &h : holds) {
		if (h.room <= 0 || h.kind == NOTHING || !Carries(b->second.kind, h.kind)) continue;
		can |= Bit(h.kind);
		if (c.load == Loading::Nothing) continue;
		here.wants |= Bit(h.kind);
		if (!s.rated.contains(h.kind)) s.rated[h.kind].rating = RATE_START;
		Station::Rated &r = s.rated[h.kind];
		r.last = tick; r.kmh = c.kmh; r.age = c.age;
	}
	s.here[c.vehicle] = here;
	/* It comes for these too, so they begin to wait here when somebody brings them. */
	can |= c.any;
	for (int k = 0; k < CargosEnd(); k++) {
		const Cargo kind = Cargo(k);
		if (!(c.any & Bit(kind)) || s.rated.contains(kind)) continue;
		bool made = SpecOf(kind).group == CargoGroup::People && s.homes > 0;
		for (uint32_t id : s.industries) if (auto i = economy.industries.find(id); i != economy.industries.end()) made |= SlotsOf(i->second.kind).Out(kind) >= 0;
		if (!made) continue;
		Station::Rated &r = s.rated[kind];
		r.rating = RATE_START; r.last = tick; r.kmh = c.kmh; r.age = c.age;
	}
	/* Who only drives through, or brings nobody and takes nobody, does nothing for the town. */
	if (s.town && (c.load != Loading::Nothing || c.unload != Unloading::Keep)) this->heard.push_back({Heard::Type::Visit, s.town, s.id, c.company, Cargo::People, 1});

	if (auto l = this->lines.find(c.line); l != this->lines.end()) {
		Service &line = l->second;
		line.carries |= can;
		int n = int(line.stops.size());
		if (c.last_station && c.last_stop >= 0 && c.last_stop < n && line.stops[c.last_stop] == c.last_station && (c.last_stop + 1) % n == c.stop && c.stop < n && line.stops[c.stop] == s.id) {
			int32_t took = int32_t(std::clamp<int64_t>(tick - c.last_tick, 1, 1000000));
			line.ride[c.last_stop] = (3 * line.ride[c.last_stop] + took) / 4;
		}
	}
	if (int bit = 1 << int(c.fleet); !(s.arrived & bit)) {
		s.arrived |= uint8_t(bit);
		static const char *first[] = {"The first train", "The first road vehicle", "The first ship", "The first aircraft"};
		static const char *bus = "The first bus", *truck = "The first truck";
		const char *what = c.fleet == Fleet::Road ? b->second.kind == StopKind::Truck ? truck : bus : first[int(c.fleet)];
		economy.Tell(NewsKind::FirstArrival, 2, 0, {Party::Type::Town, s.town}, s.x, s.y, std::string(what) + " arrives in " + s.name + ". The people celebrate.", s.name, s.company, c.ware + 1); // 0: not known, as in games from before.
	}
}

bool Stations::First(const Station &s, const Caller &c, Cargo kind) const
{
	for (auto &[id, h] : s.here) {
		if (id == c.vehicle || !(h.wants & Bit(kind)) || h.since > c.since || (h.since == c.since && id > c.vehicle)) continue;
		if (!(this->real & Bit(kind)) || h.line == c.line) return false;
	}
	return true;
}

/** Who changes here goes to the company with the best way. Other cargo that a guest brings is for the owner, unless another line of the guest takes it on. */
Station &Stations::NextFor(Station &s, const Caller &c, const Packet &p)
{
	uint32_t best = s.id;
	if (p.goal) {
		int64_t least = this->WayFrom(s.id, p.goal, p.kind);
		auto look = [&](uint32_t id, const Station &) { if (const int64_t way = this->WayFrom(id, p.goal, p.kind); way >= 0 && (least < 0 || way < least)) { least = way; best = id; } };
		if (s.part_of) look(s.part_of, s);
		this->EachPart(PlaceOf(s.id), look);
	} else if (s.part_of && rv::ItemOf(this->all, s.part_of).company) {
		bool own = false;
		for (auto &[id, l] : this->lines) own |= id != c.line && (l.carries & Bit(p.kind)) && std::find(l.stops.begin(), l.stops.end(), s.id) != l.stops.end();
		if (!own) best = s.part_of;
	}
	return best == s.id ? s : rv::ItemOf(this->all, best);
}

bool Stations::Unload(Station &s, Caller &c, Hold &hold, Economy &economy, int32_t units)
{
	if (c.unload == Unloading::Keep) return false;
	const Service *line = nullptr;
	if (auto l = this->lines.find(c.line); l != this->lines.end()) line = &l->second;
	enum What { Stay, Deliver, Drop_, Gone };
	auto decide = [&](const Packet &p) -> What {
		const bool forced = c.unload == Unloading::Everything || c.unload == Unloading::Transfer;
		if (p.goal) {
			if (PlaceOf(p.goal) == PlaceOf(s.id)) return Deliver;
			int64_t way = this->WayOn(s.id, p.goal, p.kind), on = line ? this->Aboard(*line, c.stop, p.goal, p.kind) : -1;
			if (way < 0 && on < 0) return Gone; // Their line is closed.
			if (forced) return way >= 0 ? Drop_ : Stay;
			return way >= 0 && (on < 0 || way + CHANGE_TICKS < on) ? Drop_ : Stay;
		}
		if (c.unload == Unloading::Transfer) return p.station == s.id && p.credits.empty() ? Stay : Drop_;
		if (p.station != s.id && economy.Accepts(this->DropAt(s, c, p.kind), p, &c.why)) return Deliver;
		return c.unload == Unloading::Everything ? Drop_ : Stay;
	};
	auto earns = [&](uint32_t from, int64_t money) { if (auto f = this->all.find(from); f != this->all.end()) { f->second.earned += money / 2; money -= money / 2; } s.earned += money; };
	bool more = false;
	for (size_t i = 0; i < hold.load.packets.size(); i++) {
		Packet &p = hold.load.packets[i];
		What what = decide(p);
		if (what == Stay) continue;
		if (units <= 0) { more = true; break; }
		Packet part = Split(p, units);
		units -= part.amount;
		if (what == Deliver) {
			Drop drop = this->DropAt(s, c, part.kind);
			const Packet before = part;
			Paid paid = economy.Deliver(drop, part);
			c.total += paid.total; c.earned += paid.vehicle; earns(before.station, paid.vehicle);
			if (before.kind == Cargo::People) c.view = ScenicPay(before, s.x, s.y);
			if (paid.town > 0) this->heard.push_back({Heard::Type::Got, s.town, s.id, c.company, before.kind, paid.town});
			if (paid.amount > 0 && before.station != s.id) this->flows[{before.station, s.id, before.kind}].now += paid.amount;
			if (paid.amount > 0 && before.goal && !before.home && before.kind == Cargo::People) s.back[PlaceOf(before.station)] += paid.amount;
			if (part.amount > 0 && before.goal) economy.Lose(part);
			else if (part.amount > 0) { units += part.amount; hold.load.Add(std::move(part)); if (paid.amount == 0) break; }
		} else if (what == Gone) {
			economy.Lose(part);
		} else {
			/* For the next vehicle, with a share for this one. */
			if (part.station != s.id) this->flows[{part.station, s.id, part.kind}].now += part.amount;
			const uint32_t from = part.station;
			int64_t share = economy.Transfer(c.company, c.fleet, s.x, s.y, part);
			c.total += share; c.earned += share; earns(from, share);
			part.line = c.line;
			Station &to = this->NextFor(s, c, part); // Perhaps at the platform of another company.
			if (!to.rated.contains(part.kind)) { Station::Rated r; r.rating = RATE_START; r.last = economy.clock.tick; r.kmh = c.kmh; r.age = c.age; to.rated[part.kind] = r; }
			to.waiting.Add(std::move(part));
		}
	}
	std::erase_if(hold.load.packets, [](const Packet &p) { return p.amount == 0; });
	if (!more) for (const Packet &p : hold.load.packets) more |= decide(p) != Stay;
	return more;
}

bool Stations::Boards(const Station &s, const Caller &c, const Packet &p) const
{
	if (p.goal == 0) return p.line == 0 || p.line != c.line;
	auto l = this->lines.find(c.line);
	if (l == this->lines.end() || PlaceOf(p.goal) == PlaceOf(s.id)) return false;
	int64_t on = this->Aboard(l->second, c.stop, p.goal, p.kind), way = this->WayFrom(s.id, p.goal, p.kind);
	/* This one is here now. The best way still has to come. */
	return on >= 0 && (way < 0 || on * 1000 <= way * (p.line && p.line == c.line ? 1000 : BOARD_MORE));
}

bool Stations::LoadUp(Station &s, Caller &c, Hold &hold, Economy &economy, int32_t units)
{
	int32_t room = hold.room - hold.load.Amount();
	if (room <= 0) return false;
	if (economy.settings[Setting::SharedLoading]) {
		/* Those who take the same thing have turns of a second, and load faster in their turn. */
		int count = 1, rank = 0;
		for (auto &[id, h] : s.here) if (id != c.vehicle && (h.wants & Bit(hold.kind)) && (!(this->real & Bit(hold.kind)) || h.line == c.line)) { count++; rank += id < c.vehicle; }
		if (economy.clock.tick / SHARE_TICKS % count != rank) {
			for (const Packet &p : s.waiting.packets) if (p.kind == hold.kind && this->Boards(s, c, p)) return true;
			return false;
		}
		units *= count;
	} else if (!this->First(s, c, hold.kind)) return false;
	bool more = false;
	Load taken;
	for (Packet &p : s.waiting.packets) {
		if (p.kind != hold.kind || !this->Boards(s, c, p)) continue;
		if (room <= 0) break;
		if (units <= 0) { more = true; break; }
		Packet part = Split(p, std::min(units, room));
		units -= part.amount; room -= part.amount;
		if (part.from.type == Party::Type::Town && part.credits.empty() && !part.home) this->heard.push_back({Heard::Type::Left, part.from.id, s.id, c.company, part.kind, part.amount});
		part.line = 0;
		taken.Add(std::move(part));
		if (p.amount > 0) more = room > 0;
	}
	std::erase_if(s.waiting.packets, [](const Packet &p) { return p.amount == 0; });
	economy.PutInto(hold.load, std::move(taken));
	return more;
}

std::map<Cargo, int64_t> Stations::WaitsFor(const Caller &c) const
{
	std::map<Cargo, int64_t> out;
	if (auto s = this->all.find(c.station); s != this->all.end()) for (const Packet &p : s->second.waiting.packets) if ((c.any & Bit(p.kind)) && this->Boards(s->second, c, p)) out[p.kind] += p.amount;
	return out;
}

Cargo Stations::Most(const std::map<Cargo, int64_t> &waits, Cargo now, const SafeFunction<bool(Cargo)> &takes)
{
	const auto own = waits.find(now);
	Cargo best = now;
	int64_t most = own == waits.end() ? 0 : std::max<int64_t>(own->second, 0);
	for (const auto &[kind, amount] : waits) if (amount > most && takes(kind)) { best = kind; most = amount; }
	return best;
}

void Stations::Changed(Caller &c, const std::vector<Hold> &holds, bool any)
{
	if (c.phase != Caller::Phase::Changing) return;
	c.phase = Caller::Phase::Loading;
	c.refit = NOTHING;
	c.chose = true;
	c.shift = (any ? CHANGE_STAY : 0) + (c.windows > 1 ? SHIFT * c.windows : 0);
	c.window = 0;
	auto s = this->all.find(c.station);
	auto b = this->layout->berths.find(c.berth);
	if (!any || s == this->all.end() || b == this->layout->berths.end()) return;
	uint64_t can = 0;
	for (const Hold &h : holds) {
		if (h.room <= 0 || h.kind == NOTHING || !Carries(b->second.kind, h.kind)) continue;
		can |= Bit(h.kind);
		if (c.load == Loading::Nothing) continue;
		auto [r, fresh] = s->second.rated.try_emplace(h.kind);
		if (fresh) r->second.rating = RATE_START;
		r->second.last = c.since; r->second.kmh = c.kmh; r->second.age = c.age;
	}
	if (auto l = this->lines.find(c.line); l != this->lines.end()) l->second.carries |= can;
}

bool Stations::Handle(Caller &c, std::vector<Hold> &holds, Economy &economy)
{
	if (c.phase == Caller::Phase::Done || c.phase == Caller::Phase::Away) return true;
	if (c.phase == Caller::Phase::Changing) return false;
	auto b = this->layout->berths.find(c.berth);
	auto found = this->all.find(c.station);
	if (b == this->layout->berths.end() || found == this->all.end()) { c.phase = Caller::Phase::Done; c.why = "This station no longer exists."; return true; }
	if (c.shift > 0) { c.shift--; return false; }
	Station &s = found->second;
	Station::Here &here = s.here[c.vehicle];
	const int64_t t = economy.clock.tick - c.since;
	const int32_t platform = std::max(1, int32_t(std::lround(b->second.Length() * 10)));
	auto units = [&](const Hold &h) { return int32_t(h.speed * (t + 1) / 20 - h.speed * t / 20); };
	auto here_now = [&](const Hold &h) { return c.windows == 1 || std::min((h.from + h.to) / 2 / platform, c.windows - 1) == c.window; };

	if (c.phase == Caller::Phase::Unloading) {
		bool more = false;
		if (c.idle == 0) for (Hold &h : holds) if (here_now(h)) more |= this->Unload(s, c, h, economy, units(h));
		if (more) return false;
		if (c.refit != NOTHING || (c.any && !c.chose)) {
			/* First all parts of a long train, because wagons only change when they are empty. */
			if (c.window + 1 < c.windows) { c.window++; c.shift = SHIFT; return false; }
			c.phase = Caller::Phase::Changing;
			return false;
		}
		c.phase = Caller::Phase::Loading;
		return false;
	}

	/* What it still has room for, so that the ones behind it know. */
	std::map<Cargo, std::pair<int64_t, int64_t>> full;
	here.wants = 0;
	for (const Hold &h : holds) if (h.room > 0 && Carries(b->second.kind, h.kind)) {
		auto &f = full[h.kind];
		f.first += h.load.Amount(); f.second += h.room;
		if (c.load != Loading::Nothing && h.load.Amount() < h.room) here.wants |= Bit(h.kind);
	}
	bool more = false;
	if (c.load != Loading::Nothing) for (Hold &h : holds) if (here_now(h) && Carries(b->second.kind, h.kind)) more |= this->LoadUp(s, c, h, economy, units(h));
	if (more) return false;
	bool any = full.empty(), whole = true;
	for (auto &[kind, f] : full) { any |= f.first >= f.second; whole &= f.first >= f.second; }
	const bool enough = c.load == Loading::Available || c.load == Loading::Nothing || (c.load == Loading::FullAny ? any : whole);
	if (c.window + 1 < c.windows) {
		c.window++; c.shift = SHIFT;
		c.phase = Caller::Phase::Unloading;
		return false;
	}
	if (enough) { c.phase = Caller::Phase::Done; here.wants = 0; return true; }
	if (c.any && (c.windows > 1 || t % 20 == 0)) {
		/* Nothing came for an empty wagon, and something else did: it looks again, once in a second. */
		const std::map<Cargo, int64_t> waits = this->WaitsFor(c);
		if (!waits.empty() && std::any_of(holds.begin(), holds.end(), [&](const Hold &h) { return h.room > 0 && h.load.Amount() == 0 && !waits.contains(h.kind); })) { c.phase = Caller::Phase::Changing; return false; }
	}
	if (c.windows > 1) { c.window = 0; c.shift = SHIFT * c.windows; c.idle++; }
	return false;
}

void Stations::Leave(Caller &c, std::vector<Hold> &holds, Economy &economy)
{
	const int64_t tick = economy.clock.tick;
	if (auto found = this->all.find(c.station); found != this->all.end() && c.phase != Caller::Phase::Away) {
		Station &s = found->second;
		s.here.erase(c.vehicle);
		if (c.load != Loading::Nothing) for (const Hold &h : holds) if (auto r = s.rated.find(h.kind); r != s.rated.end() && h.room > 0) r->second.last = tick;
		if (auto l = this->lines.find(c.line); l != this->lines.end() && c.stop >= 0 && c.stop < int(l->second.stops.size()) && l->second.stops[c.stop] == s.id) {
			Service &line = l->second;
			if (line.left[c.stop] >= 0) line.every[c.stop] = int32_t((3ll * line.every[c.stop] + std::clamp<int64_t>(tick - line.left[c.stop], 1, 200000)) / 4);
			line.left[c.stop] = tick;
			line.full[c.stop] = (3 * line.full[c.stop] + FullOf(holds) * 10) / 4;
		}
		c.last_station = s.id; c.last_stop = c.stop; c.last_tick = tick;
	}
	c.phase = Caller::Phase::Away;
	c.refit = NOTHING; c.any = 0; c.chose = false;
	c.station = c.berth = 0;
	c.why.clear();
}

void Stations::Vanish(Caller &c, std::vector<Hold> &holds, Economy &economy)
{
	if (auto s = this->all.find(c.station); s != this->all.end()) s->second.here.erase(c.vehicle);
	for (Hold &h : holds) { for (Packet &p : h.load.packets) economy.Lose(p); h.load.packets.clear(); }
	c.phase = Caller::Phase::Away;
	c.refit = NOTHING; c.any = 0; c.chose = false;
	c.station = c.berth = 0;
}

/* ---------------------------------------------------------------- Saving */

uint64_t Stations::Digest() const { Hasher h; h(*this); return h.hash; }

std::vector<uint8_t> Stations::Save() const
{
	Saver s;
	s(*this);
	return Sealed(std::move(s));
}

bool Stations::Healthy() const
{
	size_t whole = 0;
	for (auto &[id, s] : this->all) {
		if (s.id != id) return false;
		if (!s.part_of) { whole++; continue; }
		auto of = this->layout->owners.find(s.part_of);
		if (of == this->layout->owners.end() || s.company == 0 || id % PART_STEP != s.part_of) return false;
	}
	if (whole != this->layout->owners.size()) return false;
	for (auto &[id, company] : this->layout->owners) if (id >= this->layout->next_station || id >= PART_STEP || !this->all.contains(id)) return false;
	for (auto &[id, b] : this->layout->berths) if (id >= this->layout->next || b.id != id || b.line.size() < 2 || !this->all.contains(b.station) || (b.yard ? !this->layout->slabs.contains(b.yard) || rv::ItemOf(this->layout->slabs, b.yard).rails != b.rails : b.rails)) return false;
	for (auto &[id, s] : this->layout->slabs) {
		if (id >= this->layout->next || s.id != id || s.line.size() < 2 || !this->all.contains(s.station)) return false;
		for (uint32_t b : {s.left, s.right}) if (b && !this->layout->berths.contains(b)) return false;
		int bays = 0;
		bool lay = false;
		for (auto &[n, b] : this->layout->berths) bays += b.yard == id, lay |= b.yard == id && b.Lay();
		if (lay && (s.bays != 1 || s.rails || s.dock || s.roof || s.field.size)) return false;
		if (bays != s.bays || s.square >= std::size(SQUARES) || s.field.size > FIELDS || (s.field.size && (s.field.stands != s.bays || !PlanOf(s)))) return false;
	}
	for (auto &[id, l] : this->lines) for (size_t size : {l.ride.size(), l.every.size(), l.full.size(), l.left.size()}) if (size != l.stops.size()) return false;
	for (auto &[key, w] : this->ways) if (w.from.size() != w.ticks.size()) return false;
	return true;
}

bool Stations::Restore(const std::vector<uint8_t> &bytes)
{
	std::vector<uint8_t> inside;
	if (!Unseal(bytes, inside)) return false;
	Stations copy(0);
	Loader l(inside);
	l(copy);
	if (!l.Good() || !l.AtEnd() || !copy.Healthy()) return false;
	*this = std::move(copy);
	return true;
}

} // namespace rv
