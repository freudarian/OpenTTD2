// Riverfold: the levels of a canal, and where it needs locks.
#include "rv/canal.h"
#include <algorithm>

namespace rv {

static constexpr double GRID = 0.5;                ///< Metres between the levels that are tried.
static constexpr double DEEPEST = 22, BANK = 5;    ///< Of a cutting, and the highest bank before an aqueduct is better.
static constexpr double ENDS = 40;                 ///< Metres of level water before and after a lock, so that a ship can wait there.
static constexpr double NO = 1e15;

/** What a metre costs in cents beyond the price of the canal itself. NO: not possible. */
static double CostAt(const CanalPlace &p, double level, bool lock)
{
	if (p.fixed && std::abs(level - p.level) > 1e-6) return NO;
	if (level > p.low && level < p.high) return NO;
	if (p.water > -1e8) {
		if (std::abs(level - p.water) <= 0.3) return lock ? NO : 0;
		if (level < p.water + TROUGH + 3) return NO;
	}
	const double up = level + 0.6 - p.ground;
	if (-up > DEEPEST) return NO;
	if (up > BANK || p.water > -1e8) return lock || up > HIGHEST_BRIDGE ? NO : double(RulesOf(Kind::Canal).bridge) * (0.8 + 0.03 * up);
	const double h = std::abs(up);
	return 2 * RulesOf(Kind::Canal).flat * EarthPrice(h) + 3 * EARTH_PRICE * h * h / 2;
}

/**
 * Goes along the canal and keeps, for each level, the cheapest way to get there. A lock takes a stretch of the canal at once:
 * level water, the lock, and level water again.
 */
static bool Search(const std::vector<CanalPlace> &places, const CanalWish &wish, bool anywhere, std::vector<double> &out, std::vector<Lock> &locks)
{
	const int n = int(places.size());
	double least = 1e9, most = -1e9;
	for (const CanalPlace &p : places) { least = std::min(least, p.ground - DEEPEST); most = std::max(most, p.ground + BANK); }
	const double base = !wish.free_a ? wish.a : !wish.free_b ? wish.b : std::round(wish.a / GRID) * GRID;
	std::vector<double> level;
	for (int k = int(std::ceil((least - base) / GRID)); base + k * GRID <= most; k++) level.push_back(base + k * GRID);
	auto add = [&](double z) { if (std::none_of(level.begin(), level.end(), [&](double l) { return std::abs(l - z) < 1e-6; })) level.push_back(z); };
	if (!wish.free_a) add(wish.a);
	if (!wish.free_b) add(wish.b);
	for (const CanalPlace &p : places) { if (p.fixed) add(p.level); else if (p.water > -1e8 && std::none_of(level.begin(), level.end(), [&](double l) { return std::abs(l - p.water) <= 0.15; })) add(p.water); }
	std::sort(level.begin(), level.end());
	const int m = int(level.size());
	if (m > 1500) return false;
	auto at = [&](int i, int l) { return size_t(i) * size_t(m) + size_t(l); };

	/* Sums, so that the price of a stretch at one level is a difference of two. */
	std::vector<double> sum(size_t(n + 1) * size_t(m), 0), lock_sum = sum;
	for (int i = 0; i < n; i++) for (int l = 0; l < m; l++) {
		sum[at(i + 1, l)] = sum[at(i, l)] + CostAt(places[size_t(i)], level[size_t(l)], false) * wish.spacing;
		lock_sum[at(i + 1, l)] = lock_sum[at(i, l)] + CostAt(places[size_t(i)], level[size_t(l)], true) * wish.spacing;
	}
	std::vector<int> straight(size_t(n) + 1, 0);
	for (int i = 0; i < n; i++) straight[size_t(i) + 1] = straight[size_t(i)] + (anywhere || places[size_t(i)].straight);

	const int wait = int(std::ceil(ENDS / wish.spacing)), body = int(std::ceil(LOCK_ROOM / wish.spacing)), span = 2 * wait + body;
	std::vector<double> best(size_t(n) * size_t(m), NO);
	std::vector<int> from(best.size(), -1); // The level before a lock that ends here, or -1: the same level one place back.
	auto near = [&](double l, bool free, double z) { return free ? l > z - 4 && l < z + 2 : std::abs(l - z) < 1e-6; };
	for (int l = 0; l < m; l++) if (near(level[size_t(l)], wish.free_a, wish.a)) best[at(0, l)] = sum[at(1, l)] - sum[at(0, l)];
	for (int i = 0; i < n; i++) for (int l = 0; l < m; l++) {
		double &here = best[at(i, l)];
		if (i > 0) if (const double before = best[at(i - 1, l)] + (sum[at(i + 1, l)] - sum[at(i, l)]); before < here) { here = before; from[at(i, l)] = -1; }
		/* Is this the last place after a lock? */
		const int start = i - span;
		if (start < 0 || straight[size_t(i - wait + 1)] - straight[size_t(i - wait + 1 - body)] < body) continue;
		const double after = sum[at(i + 1, l)] - sum[at(i + 1 - wait, l)];
		if (after >= NO) continue;
		for (int way : {-1, 1}) for (int k = l + way; k >= 0 && k < m; k += way) {
			const double rise = std::abs(level[size_t(k)] - level[size_t(l)]);
			if (rise > LOCK_RISE + 1e-6) break;
			const double old = best[at(start, k)];
			if (old >= here) continue;
			const int high = std::max(k, l);
			const double cost = old + (sum[at(start + 1 + wait, k)] - sum[at(start + 1, k)]) + (lock_sum[at(i + 1 - wait, high)] - lock_sum[at(start + 1 + wait, high)]) + after + double(LOCK_PRICE) + rise * double(LOCK_METRE);
			if (cost < here) { here = cost; from[at(i, l)] = k; }
		}
	}
	int l = -1;
	for (int k = 0; k < m; k++) if (near(level[size_t(k)], wish.free_b, wish.b) && best[at(n - 1, k)] < NO && (l < 0 || best[at(n - 1, k)] < best[at(n - 1, l)])) l = k;
	if (l < 0) return false;
	out.assign(size_t(n), 0);
	for (int i = n - 1; i >= 0;) {
		const int k = from[at(i, l)];
		if (k < 0) { out[size_t(i--)] = level[size_t(l)]; continue; }
		Lock lock;
		lock.s = (i - span + wait + 0.5 + body / 2.0) * wish.spacing;
		lock.a = level[size_t(k)]; lock.b = level[size_t(l)];
		for (int j = i - span + 1; j <= i; j++) out[size_t(j)] = j * wish.spacing < lock.Gate() ? lock.a : lock.b;
		locks.push_back(lock);
		i -= span;
		l = k;
	}
	std::reverse(locks.begin(), locks.end());
	return true;
}

std::string CanalLevels(const std::vector<CanalPlace> &places, const CanalWish &wish, std::vector<double> &levels, std::vector<Lock> &locks)
{
	locks.clear();
	if (Search(places, wish, false, levels, locks)) return "";
	/* Why not? */
	std::vector<double> l;
	std::vector<Lock> k;
	if (Search(places, wish, true, l, k)) return "A lock is needed here. It has to stand on a straight stretch of " + std::to_string(int(LOCK_ROOM)) + " m, with " + std::to_string(int(ENDS)) + " m of water before and after it.";
	std::vector<CanalPlace> open = places;
	for (CanalPlace &p : open) { p.low = p.high = 1e9; }
	k.clear();
	if (Search(open, wish, true, l, k)) return "A road or track is in the way. It must cross on a bridge, 8 m above the water, or the canal goes over it on an aqueduct.";
	for (CanalPlace &p : open) p.water = -1e9;
	k.clear();
	if (Search(open, wish, true, l, k)) return "This canal runs along a river. Cross the river more directly, or make the river deeper instead.";
	return "The land rises too fast for a canal. Each lock lifts ships " + std::to_string(int(LOCK_RISE)) + " m and needs " + std::to_string(int(LOCK_ROOM + 2 * ENDS)) + " m. Draw a longer way.";
}

/* ---------------------------------------------------------------- On the land */

Channel ChannelOf(const Edge &e)
{
	Channel c;
	const Corridor beside = CorridorOf(e);
	for (size_t i = 0; i < e.line.size(); i++) {
		const double s = double(i) * e.Spacing(), level = e.Z(s);
		Channel::Point p{e.line[i], level, level - CANAL_DEPTH, CANAL_HALF, e.bridge[i] != uint8_t(Bed::Bridge), e.bridge[i] == uint8_t(Bed::Ground), beside.line[i].z + 0.6};
		for (const Lock &l : e.locks) if (std::abs(s - l.s) < LOCK_LONG / 2) { p.half = LOCK_HALF; p.level = l.Low(); p.bed = l.Low() - CANAL_DEPTH; } else if (std::abs(s - l.Gate()) < 3) { p.half = LOCK_HALF; p.bed = l.Low() - CANAL_DEPTH; } // The sill lies behind the gate.
		/* The heads keep the walls 6 m from the middle up to 52 m, then they widen to the banks. */
		for (const Lock &l : e.locks) if (const double far = std::abs(s - l.s); far < LOCK_ROOM / 2) p.half = std::min(p.half, LOCK_HALF + std::max(0.0, far - 52) / 3 * (CANAL_HALF - LOCK_HALF));
		/* Where the land comes down below a lock it has walls, and must not come through them. */
		if (p.banks && !e.LockNear(s, 53) && p.fill > level + 0.61) p.margin = 1.5;
		c.points.push_back(p);
	}
	return c;
}

/* ---------------------------------------------------------------- Locks at work */

bool Locks::Use(const Lock &lock, uint32_t ship, bool upper, AtLock what)
{
	auto [found, fresh] = this->chambers.try_emplace(lock.id);
	Chamber &c = found->second;
	if (fresh) { c.low = c.water = lock.Low(); c.high = lock.High(); }
	auto mine = std::find_if(c.queue.begin(), c.queue.end(), [&](const Chamber::Asking &q) { return q.ship == ship; });
	if (c.ship != ship) {
		if (what != AtLock::Wait) return false;
		if (mine == c.queue.end()) c.queue.push_back({ship, upper, 0, 0}); else { mine->silent = 0; mine->upper = upper; }
		return false;
	}
	c.silent = 0;
	/* Inside, and on the way out, it needs the other side. */
	c.upper = what == AtLock::Inside || what == AtLock::Leave ? !upper : upper;
	return (c.upper ? c.upper_gate : c.lower_gate) == GATE_TICKS;
}

void Locks::Step()
{
	for (auto at = this->chambers.begin(); at != this->chambers.end();) {
		Chamber &c = at->second;
		for (Chamber::Asking &q : c.queue) { q.waited++; q.silent++; }
		std::erase_if(c.queue, [](const Chamber::Asking &q) { return q.silent > FORGET; });
		c.silent = std::min(c.silent + 1, 1 << 20);
		if (c.ship && c.silent > FORGET) { c.ship = 0; c.silent = 0; }
		if (!c.ship && !c.queue.empty()) {
			const bool high = c.water > (c.low + c.high) / 2;
			auto next = c.queue.begin();
			if (next->waited < PATIENCE) if (auto near = std::find_if(c.queue.begin(), c.queue.end(), [&](const Chamber::Asking &q) { return q.upper == high; }); near != c.queue.end()) next = near;
			c.ship = next->ship; c.upper = next->upper; c.silent = 0;
			c.queue.erase(next);
		}
		if (!c.ship && c.silent > REST) c.upper = false;
		/* First the other gate closes, then the water moves, then the gate opens. */
		const double goal = c.upper ? c.high : c.low;
		int32_t &gate = c.upper ? c.upper_gate : c.lower_gate, &other = c.upper ? c.lower_gate : c.upper_gate;
		if (other > 0) other--;
		else if (c.water != goal) c.water = c.water < goal ? std::min(goal, c.water + RISE) : std::max(goal, c.water - RISE);
		else if (c.ship && gate < GATE_TICKS) gate++;
		else if (!c.ship && gate > 0) gate--;
		const bool rests = !c.ship && c.queue.empty() && c.water == c.low && c.lower_gate == 0 && c.upper_gate == 0 && c.silent > REST;
		if (rests) at = this->chambers.erase(at); else ++at;
	}
}

double Locks::Water(const Lock &lock) const
{
	const Chamber *c = this->Find(lock.id);
	return c ? c->water : lock.Low();
}

bool Locks::Healthy() const
{
	for (auto &[id, c] : this->chambers) if (!std::isfinite(c.low + c.high + c.water) || c.low > c.high || c.water < c.low || c.water > c.high || c.lower_gate < 0 || c.upper_gate < 0 || c.lower_gate > GATE_TICKS || c.upper_gate > GATE_TICKS || (c.lower_gate && c.upper_gate) || c.silent < 0) return false;
	return true;
}

} // namespace rv
