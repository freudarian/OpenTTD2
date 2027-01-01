// Riverfold: where people settle, and which places suit industries.
#include "map_maker.h"

namespace rv {

/** Averages over a square, from sums, so that the size does not matter for the speed. */
struct Sums {
	int w, h;
	std::vector<double> sum;
	template <typename Value> Sums(int w, int h, Value value) : w(w), h(h), sum(size_t(w + 1) * (h + 1), 0)
	{
		for (int j = 0; j < h; j++) {
			double line = 0;
			for (int i = 0; i < w; i++) { line += value(size_t(j) * w + i); this->sum[size_t(j + 1) * (w + 1) + i + 1] = this->sum[size_t(j) * (w + 1) + i + 1] + line; }
		}
	}
	double Mean(int i, int j, int r) const
	{
		int a = std::max(0, i - r), b = std::max(0, j - r), c = std::min(this->w, i + r + 1), d = std::min(this->h, j + r + 1), s = this->w + 1;
		return (this->sum[size_t(d) * s + c] - this->sum[size_t(b) * s + c] - this->sum[size_t(d) * s + a] + this->sum[size_t(b) * s + a]) / ((c - a) * double(d - b));
	}
};

void MapMaker::AddTown(TownPlace t)
{
	MapPlan &m = this->plan;
	double hill = m.Height(t.p.x, t.p.y);
	std::vector<std::string> used;
	for (const TownPlace &o : m.towns) used.push_back(o.name);
	for (const TownWish &o : m.choices.town_wishes) used.push_back(o.name);
	t.river = m.RiverDistance(t.p.x, t.p.y) < t.radius + 60;
	if (t.name.empty()) t.name = TownName(m.choices.names, t.river, t.coast, hill > m.highest * 0.4 && hill > 60, t.size == TownPlace::Size::City, this->random, used);
	m.towns.push_back(std::move(t));
}

static double TownRadius(int people) { return 85 + 7.0 * std::sqrt(double(people)); }
static TownPlace::Size TownSize(int people) { return people < 200 ? TownPlace::Size::Hamlet : people < 1000 ? TownPlace::Size::Village : people < 4000 ? TownPlace::Size::Town : TownPlace::Size::City; }

/** The number of the piece of land that each point belongs to, with the sea between them. -1: sea. */
static std::vector<int32_t> LandsOf(const Level &l, int w, int h)
{
	std::vector<int32_t> out(size_t(w) * h, -1), todo;
	int32_t next = 0;
	for (int32_t from = 0; from < w * h; from++) {
		if (l.kind[size_t(from)] == SEA || out[size_t(from)] >= 0) continue;
		out[size_t(from)] = next;
		todo.push_back(from);
		while (!todo.empty()) {
			const int32_t at = todo.back(), i = at % w, j = at / w;
			todo.pop_back();
			auto go = [&](int32_t n) { if (l.kind[size_t(n)] != SEA && out[size_t(n)] < 0) { out[size_t(n)] = next; todo.push_back(n); } };
			if (i > 0) go(at - 1);
			if (i + 1 < w) go(at + 1);
			if (j > 0) go(at - w);
			if (j + 1 < h) go(at + w);
		}
		next++;
	}
	return out;
}

void MapMaker::PlaceTowns(const Parallel &parallel)
{
	MapPlan &m = this->plan;
	const MapChoices &c = m.choices;
	m.pw = (m.w - 1) / 16 + 1; m.ph = (m.h - 1) / 16 + 1;
	m.town_near.assign(size_t(m.pw) * m.ph, {});
	m.site_near.assign(size_t(m.pw) * m.ph, {});
	double km = std::sqrt(m.half.x * m.half.y * 4 / 1e6);
	const Level &l = this->land;

	Sums steep(m.w, m.h, [&](size_t at) {
		int i = int(at % m.w), j = int(at / m.w);
		if (i + 1 >= m.w || j + 1 >= m.h) return 0.0;
		return std::min(0.6, (std::abs(double(m.height[at + 1]) - m.height[at]) + std::abs(double(m.height[at + m.w]) - m.height[at])) / MapPlan::CELL);
	});
	Sums water(m.w, m.h, [&](size_t at) { return l.kind[at] == SEA || m.lake_of[at] >= 0 ? 1.0 : 0.0; });
	Sums sea(m.w, m.h, [&](size_t at) { return l.kind[at] == SEA ? 1.0 : 0.0; });

	for (const TownWish &wish : c.town_wishes) {
		Vec2 p{double(wish.x), double(wish.y)};
		bool close = false;
		for (const TownPlace &t : m.towns) close |= (t.p - p).Length() < 250;
		if (close || !m.Inside(p.x, p.y, 100) || m.Water(p.x, p.y) != MapPlan::NO_WATER || m.towns.size() >= 2000) { m.missed.push_back(wish); continue; }
		int people = std::clamp(wish.people, 20, 2000000);
		int i = int((p.x - m.corner.x) / MapPlan::CELL), j = int((p.y - m.corner.y) / MapPlan::CELL);
		this->AddTown({p, TownRadius(std::min(people, 60000)), people, TownSize(people), wish.name, false, sea.Mean(i, j, 14) > 0.04});
	}

	static const double MANY[] = {0, 0.5, 1, 1.8};
	int count = c.empty ? 0 : int(MANY[int(c.towns)] * (1.1 + 1.15 * km + 0.05 * km * km) + this->random.Below(1000) / 1000.0);
	if (c.town_number && !c.empty) count = c.town_number;
	int cities = c.cities == 255 ? int(0.4 + km * 0.16 + km * km * 0.0025) : c.cities;
	cities = std::min(cities, count);

	/* First all sizes, the largest first, then the best place for each. */
	std::vector<int> people;
	double largest = 3600 + 700 * km;
	for (int k = 0; k < count; k++) {
		double luck = this->random.Below(10000) / 10000.0;
		if (k < cities) { people.push_back(int(std::max(4000.0, largest * (0.75 + 0.5 * luck) / (1 + 0.45 * k)))); continue; }
		uint32_t kind = this->random.Below(100);
		people.push_back(int(kind < 32 ? 35 + 160 * luck : kind < 68 ? 200 + 750 * luck * luck : 1000 + 2300 * luck * luck));
	}
	std::sort(people.begin(), people.end(), std::greater<int>());

	/* Places to look at: one in each square of 160 m. */
	struct Look { int i, j; double small, large, noise; bool coast, hard; };
	constexpr int GAP = 5;
	int gw = (m.w - 1) / GAP, gh = (m.h - 1) / GAP;
	std::vector<Look> all(size_t(gw) * gh);
	parallel(gh, [&](int b) {
		for (int a = 0; a < gw; a++) {
			Look &q = all[size_t(b) * gw + a];
			q.i = a * GAP + int(Hash(a, b, this->seed + 70) % GAP); q.j = b * GAP + int(Hash(a, b, this->seed + 71) % GAP);
			q.small = q.large = 0;
			q.hard = false;
			size_t at = size_t(q.j) * m.w + q.i;
			Vec2 p{m.corner.x + q.i * double(MapPlan::CELL), m.corner.y + q.j * double(MapPlan::CELL)};
			if (l.kind[at] != LAND || m.lake_of[at] >= 0 || m.height[at] < 1.5 || !m.Inside(p.x, p.y, 220)) continue;
			double away = m.river_away[at];
			if (away < 45 || m.Water(p.x, p.y) != MapPlan::NO_WATER) continue;
			double shore = sea.Mean(q.i, q.j, 13);
			q.coast = shore > 0.03;
			q.noise = Hash01(a, b, this->seed + 72);
			double level = 1 - SmoothStep(0.02, 0.13, steep.Mean(q.i, q.j, 6)), wide = (1 - SmoothStep(0.02, 0.10, steep.Mean(q.i, q.j, 22))) * (1 - SmoothStep(0.10, 0.40, water.Mean(q.i, q.j, 22)));
			if (c.rules >= 7) level *= 1 - 0.85 * SmoothStep(0.05, 0.09, steep.Mean(q.i, q.j, 6)); // A town needs level ground.
			double draw = 0.35 + 0.55 * (1 - SmoothStep(90, 520, away)) + (shore > 0.03 && shore < 0.4 ? 0.45 : 0) + (shore == 0 && water.Mean(q.i, q.j, 13) > 0.05 ? 0.25 : 0);
			double high = 1 - 0.6 * SmoothStep(0.25, 0.8, m.height[at] / std::max(150.0, m.highest));
			double good = 0.6 + 0.4 * m.wet[at];
			q.hard = (!m.dry.empty() && m.dry[at] > 0.06) || m.height[at] > (c.rules < 5 ? m.snow_line : m.SnowFrom(p.x, p.y)) + 3;
			if (!m.dry.empty() && m.dry[at] > 0) good *= 0.45;
			if (m.height[at] > m.snow_line) good *= 0.6;
			double dry = 1 - SmoothStep(0.15, 0.5, water.Mean(q.i, q.j, 7));
			q.small = ((c.rules < 7 ? 0.12 : 0.05) + level) * draw * high * good * dry;
			q.large = wide * (1 - SmoothStep(0.45, 0.75, water.Mean(q.i, q.j, 55))) * level * draw * high * good * dry;
		}
	});
	/* Towns in groups: the first ones are the middles, far from each other. The others go round these in turn, on the same piece of land, and one in eight stays alone. */
	const bool gather = c.spread != Spread::Even;
	const double reach = 3200;
	const int groups = gather ? std::min(count, std::max(km >= 8 ? 2 : 1, int(count / 12.0 + 0.5))) : 0;
	std::vector<int32_t> land;
	std::vector<std::pair<Vec2, int32_t>> middles;
	if (gather) land = LandsOf(l, m.w, m.h);
	/* Some towns must live in the snow or the desert, or nobody would ever have to bring them food and water. Half the share of such land. */
	const int hard_share = c.rules < 4 ? 0 : c.climate == Climate::North ? c.snow / 2 : c.climate == Climate::South ? c.desert / 2 : 0;
	int hard_due = 50;
	for (int k = 0; k < count && m.towns.size() < 2000; k++) {
		bool city = people[k] >= 4000;
		if (!city && people[k] >= 300) hard_due += hard_share * 2; // Villages below that size need nothing.
		const bool hard = !city && people[k] >= 300 && hard_due >= 100;
		double radius = TownRadius(people[k]), best = c.rules >= 7 && people[k] < 1000 ? 0.008 : 0.03; // In the mountains a small village takes what there is.
		const Look *found = nullptr;
		double apart = std::clamp(std::sqrt(m.half.x * m.half.y * 4 / count) * 0.62, 650.0, 2600.0);
		const bool middle = k < groups;
		const int group = gather && !middle && !middles.empty() && k % 8 != 7 ? int(size_t(k) % middles.size()) : -1;
		if (group >= 0) apart = std::min(apart, reach * 0.35);
		for (int pass = hard ? 0 : 1; pass < (group >= 0 ? 3 : 2) && !found; pass++) for (const Look &q : all) {
			if (pass == 0 && !q.hard) continue;
			double near = 1;
			if (group >= 0 && pass < 2) { // When the group is full, the town takes another place.
				const Vec2 p{m.corner.x + q.i * double(MapPlan::CELL), m.corner.y + q.j * double(MapPlan::CELL)};
				near = 1 - SmoothStep(0.45 * reach, 1.3 * reach, (p - middles[size_t(group)].first).Length());
				if (near <= 0 || land[size_t(q.j) * m.w + q.i] != middles[size_t(group)].second) continue;
			}
			double v = (pass ? 1 : 2) * (city ? q.large : people[k] < 200 ? 0.5 * q.small + 0.3 * SmoothStep(0.02, 0.2, q.small) : q.small) * (0.55 + 0.45 * Hash01(q.i, q.j, this->seed + 73 + uint32_t(k))) * near;
			if (v <= best) continue;
			Vec2 p{m.corner.x + q.i * double(MapPlan::CELL), m.corner.y + q.j * double(MapPlan::CELL)};
			if (!m.Inside(p.x, p.y, std::min(radius * 0.8, m.half.x * 0.5) + 120)) continue;
			for (const TownPlace &t : m.towns) {
				double d = (t.p - p).Length(), least = (radius + t.radius) * 1.15 + apart * 0.4;
				if (d < least) { v = 0; break; }
				if ((city && t.people >= 4000) || middle) v *= SmoothStep(0.15, 0.7, d / std::min(this->side, 16000.0));
				else if (c.rules < 7 || city || people[k] >= 1000) v *= 0.45 + 0.55 * SmoothStep(least, least + apart, d);
				else v *= 0.35 + 0.65 * SmoothStep(least, least + 1.8 * apart, d); // Small ones go where nobody lives yet.
			}
			if (v > best) { best = v; found = &q; }
		}
		if (found == nullptr) continue;
		if (hard && found->hard) hard_due -= 100;
		Vec2 p{m.corner.x + found->i * double(MapPlan::CELL), m.corner.y + found->j * double(MapPlan::CELL)};
		this->AddTown({p, radius, people[k], TownSize(people[k]), "", false, found->coast});
		if (middle) middles.push_back({p, land[size_t(found->j) * m.w + found->i]});
	}
	for (size_t id = 0; id < m.towns.size(); id++) {
		const TownPlace &t = m.towns[id];
		double far = t.radius * 1.5 + 260;
		int i0 = std::max(0, int((t.p.x - far - m.corner.x) / 512)), i1 = std::min(m.pw - 1, int((t.p.x + far - m.corner.x) / 512));
		int j0 = std::max(0, int((t.p.y - far - m.corner.y) / 512)), j1 = std::min(m.ph - 1, int((t.p.y + far - m.corner.y) / 512));
		for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) m.town_near[size_t(j) * m.pw + i].push_back(uint16_t(id));
	}
}

/* ---------------------------------------------------------------- Industries */

double MapPlan::Suits(Use use, Vec2 p) const
{
	if (!this->Inside(p.x, p.y, 150)) return 0;
	/* What lies around: eight points on a circle and the middle. */
	double z = this->Height(p.x, p.y), steep = 0, wood = 0, farm = 0, sea = 0, deep = 0, wet = this->Between(this->wet, p.x, p.y);
	double reach = use == Use::Farm || use == Use::Plantation ? 330 : use == Use::Forest ? 260 : 110;
	int water = 0;
	for (int k = 0; k < 9; k++) {
		static const double RX[9] = {0, 1, 0.7, 0, -0.7, -1, -0.7, 0, 0.7}, RY[9] = {0, 0, 0.7, 1, 0.7, 0, -0.7, -1, -0.7};
		Vec2 q = p + Vec2{RX[k], RY[k]} * reach;
		double h = this->Height(q.x, q.y);
		if (this->Water(q.x, q.y) != NO_WATER) water++;
		if (h < 0) sea++;
		deep = std::max(deep, -h);
		steep += this->Slope(q.x, q.y) / 9;
		if (use == Use::Forest || use == Use::Mine || use == Use::Farm) { Ground g = this->GroundAt(q.x, q.y, h); wood += g.forest / 9.0; farm += g.farm / 9.0; }
	}
	Vec2 q = p;
	double town = 1e9, near_people = 0; // Metres from the edge of the nearest town.
	for (const TownPlace &t : this->towns) {
		double d = (t.p - q).Length() - t.radius;
		if (d < town) town = d;
		if (d < 3500) near_people = std::max(near_people, double(t.people) * (1 - std::max(0.0, d) / 3500));
	}
	double desert = this->dry.empty() ? 0 : SmoothStep(-0.02, 0.05, this->Between(this->dry, p.x, p.y));
	double level = 1 - SmoothStep(0.03, 0.11, steep), river = this->RiverDistance(p.x, p.y);
	if (use == Use::Offshore) return sea >= 9 ? SmoothStep(5, 14, deep) * SmoothStep(300, 1200, town) : 0;
	if (z < 1.5 || this->Water(p.x, p.y) != NO_WATER) return 0;
	double high = z / std::max(100.0, this->highest);
	/* A flat world has coal and stone as well, where the land is highest. */
	const bool flat = this->choices.rules >= 7 && this->choices.relief == Relief::Flat;
	if (flat && (use == Use::Mine || use == Use::Quarry)) return water ? 0 : (use == Use::Mine ? 0.8 : 0.55) * (0.3 + 0.7 * SmoothStep(0.25, 0.75, z / std::max(8.0, this->highest))) * SmoothStep(100, 550, town);
	switch (use) {
		case Use::Mine: return water ? 0 : (0.25 + 0.75 * SmoothStep(0.03, 0.12, steep)) * (1 - SmoothStep(0.22, 0.38, steep)) * (0.35 + 0.65 * SmoothStep(0.06, 0.25, high)) * SmoothStep(80, 500, town) * (1 - 0.5 * SmoothStep(0.55, 0.9, high));
		case Use::Quarry: return water ? 0 : SmoothStep(0.10, 0.24, steep) * (1 - SmoothStep(0.45, 0.6, steep)) * SmoothStep(150, 600, town);
		case Use::Wells: { double out = std::max(std::abs(p.x) / this->half.x, std::abs(p.y) / this->half.y); return water ? 0 : level * SmoothStep(300, 900, town) * (this->dry.empty() ? SmoothStep(0.35, 0.8, out) : 0.15 + 0.85 * desert); }
		case Use::Farm: { double s = water > 1 ? 0 : (1 - SmoothStep(0.025, 0.075, steep)) * (1 - desert) * SmoothStep(120, 500, town) * (0.45 + 0.55 * SmoothStep(0.25, 0.6, wet)) * (1 - 0.4 * wood) * (1 - 0.6 * farm); return z > this->snow_line ? s * 0.1 : s; }
		case Use::Plantation: return water > 1 || this->dry.empty() ? 0 : (1 - SmoothStep(0.03, 0.09, steep)) * (1 - desert) * SmoothStep(120, 500, town) * SmoothStep(0.35, 0.65, wet);
		case Use::Forest: return water > 1 ? 0 : SmoothStep(0.30, 0.85, wood) * (1 - SmoothStep(0.16, 0.34, steep)) * SmoothStep(100, 500, town);
		case Use::Works: return water ? 0 : level * SmoothStep(20, 150, town) * (1 - SmoothStep(700, 3500, town)) * (0.4 + 0.6 * SmoothStep(300, 4000, near_people));
		case Use::Waterside: return water == 0 || water > 5 ? 0 : level * std::max(sea >= 1 ? 1.0 : 0.0, 0.45 * (1 - SmoothStep(60, 200, river))) * SmoothStep(60, 350, town) * (0.5 + 0.5 * (1 - SmoothStep(1500, 6000, town)));
		case Use::Power: return level * (water > 0 && water < 5 ? 1.0 : 1 - SmoothStep(100, 500, river)) * SmoothStep(250, 700, town) * (1 - 0.6 * SmoothStep(3000, 9000, town));
		default: return 0;
	}
}

static double SiteRadius(Use use, double luck)
{
	switch (use) {
		case Use::Farm: return 330 + 270 * luck;
		case Use::Plantation: return 260 + 200 * luck;
		case Use::Forest: return 300 + 260 * luck;
		case Use::Works: case Use::Waterside: return 110;
		default: return 90;
	}
}

bool MapPlan::FindSite(Use use, double apart, const std::vector<Site> &others, Random &random, Site &out, bool coast) const
{
	double best = 0.12;
	bool found = false;
	int good = 0;
	/* Good is good enough: always taking the best would put all of them in the same corner. */
	for (int tries = 0; tries < (coast ? 1000 : 260) && good < 5; tries++) {
		double x = (random.Below(20001) / 10000.0 - 1) * this->half.x;
		double y = (random.Below(20001) / 10000.0 - 1) * this->half.y;
		Vec2 p{x, y};
		double v = this->Suits(use, p);
		if (v <= 0.12) continue;
		if (coast) {
			/* So near that also the smallest dock serves it, and deep enough where that dock ends. */
			bool deep = false;
			for (int k = 0; k < 8 && !deep; k++) {
				const Vec2 out{Cos(k * PI / 4), Sin(k * PI / 4)}, near = p + out * 200, far = p + out * 320;
				deep = this->Height(near.x, near.y) < 0 && this->Height(far.x, far.y) < -3.5;
			}
			if (!deep) v *= 0.3;
		}
		for (const Site &o : others) {
			double d = (o.p - p).Length();
			if (d < 260 + (o.radius + SiteRadius(use, 0)) * 0.55) { v = 0; break; }
			if (o.use == use) v *= SmoothStep(0.35, 1.0, d / apart);
		}
		if (v > 0.45) good++;
		if (v > best) { best = v; found = true; out.p = p; }
	}
	if (!found) return false;
	out.use = use;
	out.radius = SiteRadius(use, random.Below(1000) / 1000.0);
	return true;
}

void MapMaker::PlaceSites()
{
	MapPlan &m = this->plan;
	const MapChoices &c = m.choices;
	if (c.empty || (c.industries == Amount::None && !c.site_number && c.site_wishes.empty())) return;
	double km = std::sqrt(m.half.x * m.half.y * 4 / 1e6), many = c.industries == Amount::Few ? 0.5 : c.industries == Amount::Normal ? 1 : 1.9;
	int total = std::max(5, int(many * (3 + 2.6 * km + 0.075 * km * km)));
	if (c.site_number) total = c.site_number;
	auto add = [&](const Site &site) {
		uint16_t id = uint16_t(m.sites.size());
		m.sites.push_back(site);
		double far = site.radius * 1.35;
		int i0 = std::max(0, int((site.p.x - far - m.corner.x) / 512)), i1 = std::min(m.pw - 1, int((site.p.x + far - m.corner.x) / 512));
		int j0 = std::max(0, int((site.p.y - far - m.corner.y) / 512)), j1 = std::min(m.ph - 1, int((site.p.y + far - m.corner.y) / 512));
		for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) m.site_near[size_t(j) * m.pw + i].push_back(id);
	};
	for (const Site &site : c.site_wishes) if (m.Inside(site.p.x, site.p.y, 100) && (m.Water(site.p.x, site.p.y) != MapPlan::NO_WATER) == (site.use == Use::Offshore)) add(site);
	/* Shares of each use, in the order of Use. */
	static const int MILD[] = {20, 6, 6, 20, 0, 16, 14, 7, 7, 4}, NORTH[] = {22, 6, 7, 14, 0, 22, 14, 6, 6, 3}, SOUTH[] = {18, 6, 10, 10, 16, 14, 13, 6, 3, 4};
	const int *share = c.climate == Climate::North ? NORTH : c.climate == Climate::South ? SOUTH : MILD;
	double area = m.half.x * m.half.y * 4;
	if (c.industries == Amount::None && !c.site_number) return;
	std::vector<double> owed(size_t(Use::COUNT), 0);
	std::vector<int> placed(size_t(Use::COUNT), 0);
	/* Always the use that waits longest, so that small maps have a mix as well. */
	for (int k = 0; k < total; k++) {
		int pick = 0;
		for (int u = 0; u < int(Use::COUNT); u++) { owed[u] += share[u] / 100.0; if (owed[u] > owed[pick]) pick = u; }
		owed[pick] -= 1;
		Site site;
		double apart = std::sqrt(area / std::max(1.0, total * share[pick] / 100.0)) * 0.8;
		if (!m.FindSite(Use(pick), std::min(apart, 5000.0), m.sites, this->random, site, c.rules >= 8 && c.sea >= 40 && Use(pick) != Use::Offshore && placed[size_t(pick)]++ % 3 == 0)) continue; // Where the sea is large, ships need something to carry.
		add(site);
	}
}

} // namespace rv
