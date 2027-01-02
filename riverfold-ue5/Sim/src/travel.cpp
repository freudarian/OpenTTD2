// Riverfold: where people and mail want to go, and how they get there with the lines that exist.
#include "rv/station.h"
#include "rv/tuning.h"

namespace rv {

using namespace tune;

static uint64_t Bit(Cargo kind) { return 1ull << int(kind); }
constexpr int64_t NO_WAY = INT64_MAX / 4;

/** A ride feels longer in a full vehicle: up to 30%. */
static int64_t RideOf(const Service &l, int stop) { return int64_t(l.ride[stop]) * (1000 + std::max(0, l.full[stop] - 700)) / 1000; }
/** Half the time between two vehicles, and twice as long when many don't get in. */
static int64_t WaitOf(const Service &l, int stop) { return int64_t(l.every[stop]) / 2 * (l.full[stop] > 950 ? 2 : 1); }

void Stations::SetLine(uint32_t id, uint8_t company, const std::vector<uint32_t> &orders, int vehicles, int kmh)
{
	if (id == 0) return;
	if (orders.size() < 2 || vehicles <= 0) { this->DropLine(id); return; }
	/* In a station for everybody or of a friend it has a part of its own. */
	std::vector<uint32_t> stops = orders;
	for (uint32_t &s : stops) if (auto at = this->all.find(s); at != this->all.end() && at->second.company != company) s = this->MayStop(s, company) ? this->OpenPart(s, company) : 0; // 0: nobody can count on it.
	Service &l = this->lines[id];
	const int n = int(stops.size());
	if (l.stops != stops) {
		Service now;
		now.id = id; now.stops = stops; now.carries = l.carries;
		now.full.assign(n, 0); now.left.assign(n, -1); now.every.assign(n, 0);
		for (int i = 0; i < n; i++) {
			/* A ride that was there before is known. Others take the straight line at two thirds of the speed. */
			int32_t ride = 0;
			for (size_t k = 0; k < l.stops.size(); k++) if (l.stops[k] == stops[i] && l.stops[(k + 1) % l.stops.size()] == stops[(i + 1) % n]) ride = l.ride[k];
			auto a = this->all.find(stops[i]), b = this->all.find(stops[(i + 1) % n]);
			if (ride == 0 && a != this->all.end() && b != this->all.end()) ride = int32_t(std::min<int64_t>(200 + int64_t(Metres(a->second.x, a->second.y, b->second.x, b->second.y)) * 108 / std::max(kmh, 5), 1000000));
			now.ride.push_back(std::max(ride, 1));
		}
		l = now;
	}
	l.company = company;
	int64_t round = 0;
	for (int32_t r : l.ride) round += r + STAY_TICKS;
	for (int32_t &e : l.every) e = int32_t(std::min<int64_t>(round / vehicles, 1000000));
}

void Stations::DropLine(uint32_t id) { this->lines.erase(id); }

/** Who lives near a new stop has read the timetable: as many wait as usually come in the first month. So the first trip is not empty. Cargo of a works still waits for the first vehicle. In a year only so many for one company in one town, or a new stop each month would be worth more than an old one. */
void Stations::Opens(uint32_t line, uint64_t carries, int32_t kmh, Economy &economy)
{
	auto l = this->lines.find(line);
	if (l == this->lines.end()) return;
	const std::vector<uint32_t> &stops = l->second.stops;
	for (Cargo kind : {Cargo::People, Cargo::Mail}) if (carries & Bit(kind)) {
		bool found = false;
		for (uint32_t id : stops) {
			auto at = this->all.find(id);
			if (at == this->all.end()) continue;
			Station &s = at->second;
			if (s.part_of || !s.looked || !s.town || s.rated.contains(kind)) continue;
			if (auto right = this->rights.find(s.town); right != this->rights.end() && right->second != s.company) continue;
			if (std::none_of(this->layout->berths.begin(), this->layout->berths.end(), [&](const auto &b) { return b.second.station == id && Carries(b.second.kind, kind); })) continue;
			if (!found) { l->second.carries |= Bit(kind); for (uint32_t goal : stops) this->FindWays(PlaceOf(goal) * 64 + uint32_t(kind)); found = true; }
			Station::Rated &r = s.rated[kind];
			r.rating = RATE_START; r.last = economy.clock.tick; r.kmh = kmh;
			int32_t n = int32_t(std::min<int64_t>(int64_t(s.homes) * (kind == Cargo::People ? TRIPS : LETTERS) * RATE_START / 1000000, FIRST_WAIT));
			int32_t &had = this->early[s.town * 256 + s.company][kind == Cargo::Mail];
			n = std::min(n, FIRST_YEAR - had);
			for (const int32_t group = std::max(2, (n + 7) / 8); n > 0; n -= group) this->Arrive(id, economy.Make(kind, std::min(n, group), {Party::Type::Town, s.town}), economy);
			had += r.in; // Not those who found no goal and stayed at home.
		}
	}
}

int64_t Stations::WayFrom(uint32_t station, uint32_t goal, Cargo kind) const
{
	if (PlaceOf(station) == PlaceOf(goal)) return 0;
	auto w = this->ways.find(PlaceOf(goal) * 64 + uint32_t(kind));
	if (w == this->ways.end()) return -1;
	auto at = std::lower_bound(w->second.from.begin(), w->second.from.end(), station);
	return at != w->second.from.end() && *at == station ? w->second.ticks[at - w->second.from.begin()] : -1;
}

int64_t Stations::WayOn(uint32_t station, uint32_t goal, Cargo kind) const
{
	int64_t best = this->WayFrom(station, goal, kind);
	auto look = [&](uint32_t id, const Station &) { if (const int64_t way = this->WayFrom(id, goal, kind); way >= 0 && (best < 0 || way < best)) best = way; };
	if (PlaceOf(station) != station) if (auto s = this->all.find(PlaceOf(station)); s != this->all.end()) look(s->first, s->second);
	if (this->all.lower_bound(PART_STEP) != this->all.end()) this->EachPart(PlaceOf(station), look);
	return best;
}

int64_t Stations::Aboard(const Service &l, int stop, uint32_t goal, Cargo kind) const
{
	const int n = int(l.stops.size());
	if (stop < 0 || stop >= n) return -1;
	int64_t time = 0, best = NO_WAY;
	for (int k = 0; k < n; k++) {
		int i = (stop + k) % n, next = (i + 1) % n;
		time += RideOf(l, i);
		if (PlaceOf(l.stops[next]) == PlaceOf(goal)) { best = std::min(best, time); break; }
		if (l.stops[next] == l.stops[stop]) break; // Back where they began.
		if (int64_t way = this->WayOn(l.stops[next], goal, kind); way >= 0) best = std::min(best, time + CHANGE_TICKS + way);
		time += STAY_TICKS;
	}
	return best == NO_WAY ? -1 : best;
}

void Stations::FindWays(uint32_t key)
{
	const uint32_t goal = PlaceOf(key / 64);
	const Cargo kind = Cargo(key % 64);
	std::map<uint32_t, int64_t> best{{goal, 0}};
	auto at = [&](uint32_t s) { auto f = best.find(s); return f == best.end() ? NO_WAY : f->second; };
	/* Who gets out can go on with any company that stops there. */
	std::map<uint32_t, std::vector<uint32_t>> shared;
	for (auto s = this->all.lower_bound(PART_STEP); s != this->all.end(); ++s) shared[s->second.part_of].push_back(s->first);
	std::map<uint32_t, uint32_t> next_of;
	auto place = [&](uint32_t s) {
		int64_t least = at(s);
		if (shared.empty()) return least;
		if (auto f = shared.find(PlaceOf(s)); f != shared.end()) { least = std::min(least, at(f->first)); for (uint32_t o : f->second) least = std::min(least, at(o)); }
		return least;
	};
	/* From the goal backwards, until nothing becomes better. Each round allows one more change. */
	for (int round = 0; round < 12; round++) {
		bool better = false;
		for (auto &[id, l] : this->lines) {
			if (!(l.carries & Bit(kind))) continue;
			const int n = int(l.stops.size());
			uint32_t out = 0;    // Where they get out.
			int64_t on = NO_WAY; // For somebody who sits in the vehicle when it leaves stop i.
			for (int k = 2 * n - 1; k >= 0; k--) {
				int i = k % n, next = (i + 1) % n;
				const uint32_t there = l.stops[next];
				const bool arrived = PlaceOf(there) == goal;
				const int64_t change = arrived ? 0 : place(there) + CHANGE_TICKS;
				const int64_t stay = on + STAY_TICKS;
				const bool leave = arrived || change <= stay;
				if (leave) out = there;
				on = std::min(NO_WAY, (leave ? change : stay) + RideOf(l, i));
				if (int64_t all = on + WaitOf(l, i); all < at(l.stops[i])) { best[l.stops[i]] = all; better = true; if (!shared.empty()) next_of[l.stops[i]] = out; }
			}
		}
		if (!better) break;
	}
	/* Nobody goes out and back only to change to another company at the place where they began. */
	auto round_trip = [&](uint32_t from) {
		uint32_t s = from;
		for (int k = 0; k < 12; k++) {
			auto n = next_of.find(s);
			if (n == next_of.end() || PlaceOf(n->second) == goal) return false;
			if (PlaceOf(n->second) == PlaceOf(from)) return true;
			s = n->second;
			if (auto f = shared.find(PlaceOf(s)); f != shared.end()) { if (at(f->first) < at(s)) s = f->first; for (uint32_t o : f->second) if (at(o) < at(s)) s = o; }
		}
		return false;
	};
	for (auto &[root, parts] : shared) {
		if (next_of.contains(root) && round_trip(root)) best.erase(root);
		for (uint32_t s : parts) if (next_of.contains(s) && round_trip(s)) best.erase(s);
	}
	Ways found;
	for (auto &[s, ticks] : best) if (s && PlaceOf(s) != goal && ticks < INT32_MAX) { found.from.push_back(s); found.ticks.push_back(int32_t(ticks)); }
	if (found.from.empty()) this->ways.erase(key); else this->ways[key] = std::move(found);
}

/** How much a place attracts, in thousandths of its size. */
static int64_t Charm(int64_t ticks, int32_t metres)
{
	int64_t far = int64_t(TRIP_TIME) * TRIP_TIME, share = 1000 * far / (far + ticks * ticks);
	if (metres < TRIP_WALK) share = share * metres / TRIP_WALK * metres / TRIP_WALK;
	return share;
}

uint32_t Stations::ChooseGoal(const Station &from, Cargo kind, bool may_stay)
{
	const bool people = SpecOf(kind).group == CargoGroup::People;
	std::vector<std::pair<uint32_t, int64_t>> goals;
	int64_t sum = 0;
	for (auto &[id, s] : this->all) {
		if (s.part_of || id == PlaceOf(from.id) || !(s.accepts & Bit(kind))) continue;
		int64_t way = this->WayFrom(from.id, id, kind);
		if (way < 0) continue;
		int64_t want = (people ? std::max(s.pull, 1) : 100) * Charm(way, people ? Metres(from.x, from.y, s.x, s.y) : TRIP_WALK);
		if (want <= 0) continue;
		sum += want;
		goals.push_back({id, sum});
	}
	if (goals.empty()) return 0;
	int64_t all = sum + (may_stay ? TRIP_WISH * 1000ll : 0);
	int64_t pick = MulDiv(all, this->random.Below(1000000), 1000000);
	for (auto &[id, upto] : goals) if (pick < upto) return id;
	return may_stay ? 0 : goals.back().first;
}

/** People and mail of the houses around, and visitors who go home. */
void Stations::Travel(Station &s, Economy &economy)
{
	const Party town{Party::Type::Town, s.town};
	/* Without anybody who takes people, visitors find another way home. Letters need only a mail van. */
	if (!s.rated.contains(Cargo::People) || s.town == 0) s.back.clear();
	if (s.town == 0) return;
	auto leave = [&](Cargo kind, int32_t amount, uint32_t goal, bool home) {
		Packet p = economy.Make(kind, amount, town);
		p.station = s.id; p.x = s.x; p.y = s.y; p.goal = goal; p.home = home;
		s.rated[kind].in += amount;
		s.waiting.Add(std::move(p));
	};
	constexpr int64_t ONE = 1000ll * 1000 * 1000 * MONTH_TICKS / WORK_TICKS;
	const auto right = this->rights.find(s.town);
	if (right == this->rights.end() || right->second == s.company) for (Cargo kind : {Cargo::People, Cargo::Mail}) {
		auto r = s.rated.find(kind);
		if (r == s.rated.end()) continue;
		r->second.part += int64_t(s.homes) * (kind == Cargo::People ? TRIPS : LETTERS) * r->second.rating * economy.Activity();
		int32_t n = int32_t(r->second.part / ONE);
		r->second.part -= n * ONE;
		const bool real = (this->real & Bit(kind)) != 0;
		if (!real && n > 0) { leave(kind, n, 0, false); continue; }
		/* Small groups, each with its own wish. */
		int32_t group = std::max(2, (n + 7) / 8);
		while (n > 0) {
			int32_t part = std::min(n, group);
			n -= part;
			if (uint32_t goal = this->ChooseGoal(s, kind, true)) leave(kind, part, goal, false);
		}
	}
	for (auto it = s.back.begin(); it != s.back.end();) {
		uint32_t part = this->random.Below(BACK_PART);
		int32_t n = std::min(it->second, (it->second + int32_t(part)) / BACK_PART);
		it->second -= n;
		if (n > 0 && this->WayFrom(s.id, it->first) >= 0) leave(Cargo::People, n, it->first, true);
		if (it->second <= 0) it = s.back.erase(it); else ++it;
	}
}

/** People on a platform whose line is gone look for another way, or go home. */
void Stations::Wait(Station &s, Economy &economy)
{
	bool lost = false;
	for (Packet &p : s.waiting.packets) {
		if (p.goal == 0 || this->WayFrom(s.id, p.goal, p.kind) >= 0) continue;
		uint32_t other = !p.home && p.credits.empty() ? this->ChooseGoal(s, p.kind, false) : 0;
		if (other) { p.goal = other; continue; }
		if (auto r = s.rated.find(p.kind); r != s.rated.end()) r->second.gone += p.amount;
		economy.Lose(p);
		lost = true;
	}
	if (lost) std::erase_if(s.waiting.packets, [](const Packet &p) { return p.amount == 0; });
	/* Changed goals can make two groups equal. */
	Load joined;
	for (Packet &p : s.waiting.packets) joined.Add(std::move(p));
	s.waiting = std::move(joined);
}

std::vector<Stations::Wish> Stations::WishesOf(uint32_t town, const Place &place) const
{
	std::vector<Wish> out;
	const TownSpot *home = nullptr;
	for (const TownSpot &t : place.towns) if (t.id == town) home = &t;
	if (!home) return out;
	int64_t sum = TRIP_WISH * 1000ll;
	std::vector<std::pair<uint32_t, int64_t>> wants;
	std::set<uint32_t> there;                                                      // Towns that somebody can reach from here.
	for (auto &[a, from] : this->all) if (from.town == town) for (auto &[b, to] : this->all) if (!there.contains(to.town) && this->WayFrom(a, b) >= 0) there.insert(to.town);
	for (const TownSpot &t : place.towns) {
		if (t.id == town) continue;
		const bool reached = there.contains(t.id);
		int32_t metres = int32_t((t.centre - home->centre).Length());
		int64_t want = int64_t(t.people) * Charm(int64_t(metres) * 72 / 60, metres); // As if a train of 60 km/h went there.
		sum += want;
		if (!reached) wants.push_back({t.id, want});
	}
	for (auto &[id, want] : wants) if (int32_t n = int32_t(int64_t(home->people) * TRIPS / 1000 * want / sum); n > 0) out.push_back({id, n});
	std::stable_sort(out.begin(), out.end(), [](const Wish &a, const Wish &b) { return a.people > b.people; });
	return out;
}

} // namespace rv
