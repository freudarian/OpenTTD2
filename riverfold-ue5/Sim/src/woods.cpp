// Riverfold: trees that grow, die and sow new ones.
#include "rv/woods.h"
#include "rv/safe.h"
#include <bit>

namespace rv {

static constexpr int PATCHES = Woods::PATCHES, SPOTS = PATCHES * Woods::SIDE;
static int SpotOf(double metre) { return std::clamp(int(std::floor((metre + REGION_HALF) / Woods::SPOT)), 0, SPOTS - 1); }
static int PatchOf(int i, int j) { return j / Woods::SIDE * PATCHES + i / Woods::SIDE; }
static int InPatch(int i, int j) { return j % Woods::SIDE * Woods::SIDE + i % Woods::SIDE; }

Woods::Woods(std::shared_ptr<const MapPlan> map) : map(std::move(map)) { this->patches.resize(MANY); }

std::map<int, Woods::PatchPtr> Woods::Kept() const
{
	std::map<int, PatchPtr> out;
	for (int id = 0; id < MANY; id++) if (const PatchPtr &patch = this->patches[size_t(id)]) out.emplace_hint(out.end(), id, patch);
	return out;
}

/** The place of a tree within its spot never changes, so trees keep some distance. */
Vec2 Woods::Place(int i, int j) const
{
	uint32_t seed = this->map->Choices().seed;
	return {(i + 0.1 + 0.8 * Hash01(i, j, seed + 201)) * SPOT - REGION_HALF, (j + 0.1 + 0.8 * Hash01(i, j, seed + 202)) * SPOT - REGION_HALF};
}

Vec2 Woods::Where(int i, int j) const
{
	if (i >= 0 && j >= 0 && i < SPOTS && j < SPOTS) if (const PatchPtr &patch = this->patches[size_t(PatchOf(i, j))]) if (const Own &t = (*patch)[InPatch(i, j)]; t.state == ROW) return {i * SPOT + (t.x + 0.5) * 0.05 - REGION_HALF, j * SPOT + (t.y + 0.5) * 0.05 - REGION_HALF};
	return this->Place(i, j);
}

/** From 40 to 130 years. */
int Woods::Life(int i, int j) const { return 480 + int(1080 * Hash01(i, j, this->map->Choices().seed + 203)); }

/** How likely a tree stands here when nobody touches the land. */
double Woods::Chance(Vec2 p, Ground &g) const
{
	double z = this->map->Height(p.x, p.y);
	g = this->map->GroundAt(p.x, p.y, z);
	if (z < 0.8 || this->map->Water(p.x, p.y, z) != MapPlan::NO_WATER) return 0;
	Amount many = this->map->Choices().trees;
	double lonely = many == Amount::None ? 0 : many == Amount::Few ? 0.006 : many == Amount::Normal ? 0.014 : 0.03;
	double chance = g.forest * 0.92 + lonely * (1 - g.rock);
	if (this->map->RiverDistance(p.x, p.y) < 70) chance += lonely * 8 * (1 - g.farm);
	chance += lonely * 3 * g.town;
	/* Small woods, lines of trees along old borders, and groups of trees on the banks of rivers. Fields leave more room for them than for other trees. */
	if (this->map->Choices().rules >= 9) {
		const uint32_t seed = this->map->Choices().seed;
		double groups = 0.85 * SmoothStep(0.44, 0.50, Noise(p.x / 120, p.y / 120, seed + 211));
		if (std::abs(Noise(p.x / 420, p.y / 420, seed + 212)) < 0.03) groups += 0.6;
		if (this->map->RiverDistance(p.x, p.y) < 40) groups += 0.75 * SmoothStep(0.05, 0.25, Noise(p.x / 50, p.y / 50, seed + 213));
		chance += lonely / 0.014 * groups * (1 - 0.6 * g.farm) / (1 - 0.85 * g.farm);
	}
	chance *= (1 - 0.85 * g.farm) * (1 - 0.6 * g.town) * (1 - 0.95 * g.sand) * (1 - 0.7 * g.rock);
	if (g.desert > 0.5) chance = std::min(chance, 0.02 + 0.5 * g.forest);
	return std::min(chance, 0.92);
}

TreeKind Woods::Choose(Vec2 p, const Ground &g, double luck) const
{
	const MapChoices &c = this->map->Choices();
	double z = this->map->Height(p.x, p.y), river = this->map->RiverDistance(p.x, p.y);
	/* Trees of one kind stand together. */
	double group = 0.5 + 0.5 * Noise(p.x / 260, p.y / 260, c.seed + 210), v = Clamp01(0.55 * luck + 0.45 * group);
	if (g.forest < 0.35 && luck > 0.72) return c.climate == Climate::South && g.desert > 0.5 ? TreeKind::Cactus : TreeKind::Bush;
	switch (c.climate) {
		case Climate::North: return g.snow > 0.3 || v > 0.42 ? (v > 0.72 ? TreeKind::Pine : TreeKind::Spruce) : v > 0.3 ? TreeKind::Pine : TreeKind::Birch;
		case Climate::South: return g.desert > 0.5 ? (river < 200 ? TreeKind::Palm : TreeKind::Cactus) : g.jungle > 0.3 ? (v > 0.8 ? TreeKind::Palm : TreeKind::Jungle) : v > 0.75 && river < 400 ? TreeKind::Palm : TreeKind::Acacia;
		case Climate::Toy: return v > 0.5 ? TreeKind::Lolly : TreeKind::Cone;
		default: break;
	}
	if (river < 60 && luck < 0.5) return TreeKind::Willow;
	double high = SmoothStep(80, 260, z);
	return v > 0.86 - 0.6 * high ? TreeKind::Pine : v > 0.60 ? TreeKind::Birch : v > 0.36 ? TreeKind::Tall : TreeKind::Round;
}

/** The tree of this spot in this month, if nobody ever touched it. After an old tree comes a gap, and then a new one. */
Woods::Own Woods::Natural(int i, int j) const
{
	uint32_t seed = this->map->Choices().seed;
	int life = this->Life(i, j), gap = 20 + int(70 * Hash01(i, j, seed + 204)), turn = life + gap;
	int now = this->month + int(turn * Hash01(i, j, seed + 205)), round = now / turn, age = now % turn - gap;
	if (age < 0) return {};
	double luck = Hash01(i, j, seed + 206 + uint32_t(round) * 16);
	if (luck >= 0.92) return {};
	Ground g;
	Vec2 p = this->Place(i, j);
	if (luck >= this->Chance(p, g)) return {};
	return {this->month - age, uint8_t(this->Choose(p, g, Hash01(i, j, seed + 207 + uint32_t(round) * 16))), 1, 0, 0};
}

Woods::Own Woods::At(int i, int j) const
{
	if (i < 0 || j < 0 || i >= SPOTS || j >= SPOTS) return {};
	const PatchPtr &patch = this->patches[size_t(PatchOf(i, j))];
	return patch ? (*patch)[InPatch(i, j)] : this->Natural(i, j);
}

/** A copy of a patch that may be changed. */
std::shared_ptr<Woods::Patch> Woods::Open(int patch) const
{
	if (const PatchPtr &old = this->patches[size_t(patch)]) return std::make_shared<Patch>(*old);
	auto fresh = std::make_shared<Patch>();
	for (int k = 0; k < SIDE * SIDE; k++) (*fresh)[k] = this->Natural(patch % PATCHES * SIDE + k % SIDE, patch / PATCHES * SIDE + k / SIDE);
	return fresh;
}

void Woods::Put(int i, int j, Own now)
{
	int id = PatchOf(i, j);
	auto patch = this->Open(id);
	(*patch)[InPatch(i, j)] = now;
	this->Set(id, patch);
}

void Woods::Set(int id, PatchPtr now)
{
	PatchPtr &place = this->patches.Change(size_t(id));
	if (this->log) this->log->push_back({id, place, now});
	place = std::move(now);
}

void Woods::Undo(const std::vector<Change> &changes)
{
	for (size_t n = changes.size(); n-- > 0;) {
		const Change &c = changes[n];
		const PatchPtr now = this->patches[size_t(c.patch)];
		if (!now) continue;
		if (now == c.after) { this->patches.Change(size_t(c.patch)) = c.before; continue; }
		auto mixed = std::make_shared<Patch>(*now);
		int left = c.patch % PATCHES * SIDE, low = c.patch / PATCHES * SIDE;
		for (int k = 0; k < SIDE * SIDE; k++) {
			Own old = c.before ? (*c.before)[k] : this->Natural(left + k % SIDE, low + k / SIDE);
			if ((*mixed)[k] == (*c.after)[k]) (*mixed)[k] = old;
		}
		this->patches.Change(size_t(c.patch)) = mixed;
	}
}

/** Spots with their place close to a line, in order. */
std::vector<std::pair<int, int>> Woods::Along(const std::vector<Vec2> &line, double reach) const
{
	std::vector<std::pair<int, int>> out;
	/* A stretch at a time, so that each spot is worked out once for all points of the stretch. An airport is wide. */
	const double most = std::max(reach, 16.0);
	for (size_t from = 0, to = 0; from < line.size(); from = to) {
		Vec2 low = line[from], high = low;
		for (to = from + 1; to < line.size(); to++) {
			const Vec2 l{std::min(low.x, line[to].x), std::min(low.y, line[to].y)}, h{std::max(high.x, line[to].x), std::max(high.y, line[to].y)};
			if (h.x - l.x > most || h.y - l.y > most) break;
			low = l; high = h;
		}
		for (int j = SpotOf(low.y - reach); j <= SpotOf(high.y + reach); j++) for (int i = SpotOf(low.x - reach); i <= SpotOf(high.x + reach); i++) {
			const Vec2 p = this->Where(i, j);
			for (size_t k = from; k < to; k++) if ((p - line[k]).Length() < reach) { out.push_back({j, i}); break; }
		}
	}
	std::sort(out.begin(), out.end());
	out.erase(std::unique(out.begin(), out.end()), out.end());
	return out;
}

int Woods::CountAlong(const std::vector<Vec2> &line, double reach) const
{
	int n = 0;
	for (auto [j, i] : this->Along(line, reach)) n += this->At(i, j).state != 0;
	return n;
}

int Woods::ClearAlong(const std::vector<Vec2> &line, double reach)
{
	int felled = 0;
	std::map<int, std::shared_ptr<Patch>> open;
	for (auto [j, i] : this->Along(line, reach)) {
		auto &patch = open[PatchOf(i, j)];
		if (!patch) patch = this->Open(PatchOf(i, j));
		Own &t = (*patch)[InPatch(i, j)];
		felled += t.state != 0;
		t = {};
	}
	for (auto &[id, patch] : open) this->Set(id, patch);
	return felled;
}

std::vector<Tree> Woods::In(Vec2 low, Vec2 high) const
{
	std::vector<Tree> out;
	uint32_t seed = this->map->Choices().seed;
	for (int j = SpotOf(low.y); j <= SpotOf(high.y); j++) for (int i = SpotOf(low.x); i <= SpotOf(high.x); i++) {
		Vec2 p = this->Where(i, j);
		if (p.x < low.x || p.y < low.y || p.x >= high.x || p.y >= high.y) continue;
		Own t = this->At(i, j);
		if (t.state == 0) continue;
		int age = this->month - t.born;
		/* Fast in the first years, then slower. */
		double young = 1 - Clamp01(age / 300.0), size = (0.12 + 0.88 * (1 - young * young)) * (0.75 + 0.45 * Hash01(i, j, seed + 208));
		out.push_back({p, TreeKind(t.kind), float(size), float(2 * PI * Hash01(i, j, seed + 209)), age, age > this->Life(i, j) - 30});
	}
	return out;
}

int Woods::Count(Vec2 middle, double radius, bool only_grown) const
{
	int n = 0;
	for (const Tree &t : this->In(middle - Vec2{radius, radius}, middle + Vec2{radius, radius})) n += (t.p - middle).Length() <= radius && (!only_grown || t.age >= GROWN);
	return n;
}

int Woods::About(Vec2 middle, double radius) const
{
	constexpr int EACH = 5;
	int n = 0;
	/* These spots touch each row and column equally often, so a row of trees beside a line counts as it should. */
	for (int j = SpotOf(middle.y - radius); j <= SpotOf(middle.y + radius); j++) for (int i = SpotOf(middle.x - radius); i <= SpotOf(middle.x + radius); i++) {
		if (((i + 2 * j) % EACH + EACH) % EACH || (this->Where(i, j) - middle).Length() > radius) continue;
		const Own t = this->At(i, j);
		n += t.state && this->month - t.born >= GROWN;
	}
	return n * EACH;
}

int Woods::Plant(Vec2 middle, double radius, TreeKind kind, int thick, const Free &free)
{
	int planted = 0;
	std::map<int, std::shared_ptr<Patch>> open;
	uint32_t seed = this->map->Choices().seed;
	for (int j = SpotOf(middle.y - radius); j <= SpotOf(middle.y + radius); j++) for (int i = SpotOf(middle.x - radius); i <= SpotOf(middle.x + radius); i++) {
		Vec2 p = this->Place(i, j);
		if ((p - middle).Length() > radius || Hash01(i, j, seed + 211 + uint32_t(this->month) * 16) * 100 >= thick || this->At(i, j).state != 0) continue;
		if (!this->map->Inside(p.x, p.y) || !free(p)) continue;
		TreeKind now = kind;
		if (kind == TreeKind::Mix) {
			Ground g = this->map->GroundAt(p.x, p.y, this->map->Height(p.x, p.y));
			g.forest = 1;
			now = this->Choose(p, g, Hash01(i, j, seed + 212));
		}
		auto &patch = open[PatchOf(i, j)];
		if (!patch) patch = this->Open(PatchOf(i, j));
		(*patch)[InPatch(i, j)] = {this->month, uint8_t(now), 2, 0, 0};
		planted++;
	}
	for (auto &[id, patch] : open) this->Set(id, patch);
	return planted;
}

int Woods::PlantRow(const std::vector<Vec2> &places, TreeKind kind, const Free &free)
{
	if (places.empty()) return 0;
	if (kind == TreeKind::Mix) {
		const Vec2 p = places[places.size() / 2];
		Ground g = this->map->GroundAt(p.x, p.y, this->map->Height(p.x, p.y));
		g.forest = 1;
		kind = this->Choose(p, g, Hash01(SpotOf(p.x), SpotOf(p.y), this->map->Choices().seed + 212));
	}
	int planted = 0;
	std::map<int, std::shared_ptr<Patch>> open;
	for (size_t k = 0; k < places.size(); k++) {
		/* Each spot has one tree. When it is taken by the row, this one stands a little further on. */
		const Vec2 along = places.size() < 2 ? Vec2{} : (k ? places[k] - places[k - 1] : places[1] - places[0]).Unit();
		for (double aside : {0.0, 1.5, -1.5, 3.0, -3.0}) {
			const Vec2 p = places[k] + along * aside;
			if (!this->map->Inside(p.x, p.y) || !free(p)) continue;
			const int i = SpotOf(p.x), j = SpotOf(p.y);
			auto &patch = open[PatchOf(i, j)];
			if (!patch) patch = this->Open(PatchOf(i, j));
			Own &t = (*patch)[InPatch(i, j)];
			if (t.state == ROW) continue;
			auto step = [](double metres) { return uint8_t(std::clamp(int(metres * 20), 0, SPOT * 20 - 1)); };
			t = {this->month, uint8_t(kind), ROW, step(p.x + REGION_HALF - i * SPOT), step(p.y + REGION_HALF - j * SPOT)};
			planted++;
			break;
		}
	}
	for (auto &[id, patch] : open) this->Set(id, patch);
	return planted;
}

int Woods::Fell(Vec2 middle, double radius, int most, bool only_grown)
{
	struct Found { double d; int i, j; };
	std::vector<Found> found;
	for (int j = SpotOf(middle.y - radius); j <= SpotOf(middle.y + radius); j++) for (int i = SpotOf(middle.x - radius); i <= SpotOf(middle.x + radius); i++) {
		double d = (this->Where(i, j) - middle).Length();
		if (d > radius) continue;
		Own t = this->At(i, j);
		if (t.state != 0 && (!only_grown || this->month - t.born >= GROWN)) found.push_back({d, i, j});
	}
	std::sort(found.begin(), found.end(), [](const Found &a, const Found &b) { return a.d < b.d || (a.d == b.d && (a.j < b.j || (a.j == b.j && a.i < b.i))); });
	if (int(found.size()) > most) found.resize(size_t(std::max(0, most)));
	std::map<int, std::shared_ptr<Patch>> open;
	for (const Found &f : found) {
		auto &patch = open[PatchOf(f.i, f.j)];
		if (!patch) patch = this->Open(PatchOf(f.i, f.j));
		(*patch)[InPatch(f.i, f.j)] = {};
	}
	for (auto &[id, patch] : open) this->Set(id, patch);
	return int(found.size());
}

int Woods::Clear(Vec2 low, Vec2 high, const SafeFunction<bool(Vec2)> &gone)
{
	int felled = 0;
	std::map<int, std::shared_ptr<Patch>> open;
	for (int j = SpotOf(low.y); j <= SpotOf(high.y); j++) for (int i = SpotOf(low.x); i <= SpotOf(high.x); i++) {
		Vec2 p = this->Where(i, j);
		if (!gone(p)) continue;
		/* Also an empty spot: a natural tree could grow there later, through the road. */
		auto &patch = open[PatchOf(i, j)];
		if (!patch) patch = this->Open(PatchOf(i, j));
		Own &t = (*patch)[InPatch(i, j)];
		felled += t.state != 0;
		t = {};
	}
	for (auto &[id, patch] : open) this->Set(id, patch);
	return felled;
}

void Woods::NextMonth(const Free &free, int part, int parts)
{
	if (part == 0) this->month++;
	const uint32_t seed = this->map->Choices().seed, now = uint32_t(this->month) * 64;
	std::vector<std::pair<int, int>> sown; // Spots in other patches.
	for (int id = part; id < MANY; id += parts) {
		const PatchPtr old = this->patches[size_t(id)];
		if (!old) continue;
		std::shared_ptr<Patch> next;
		auto change = [&](int k) -> Own & { if (!next) next = std::make_shared<Patch>(*old); return (*next)[k]; };
		int left = id % PATCHES * SIDE, low = id / PATCHES * SIDE;
		for (int k = 0; k < SIDE * SIDE; k++) if ((*old)[k].state != 0 && this->month - (*old)[k].born > 480 && this->month - (*old)[k].born > this->Life(left + k % SIDE, low + k / SIDE)) { if ((*old)[k].state == ROW) change(k).born = this->month; else change(k) = {}; }
		if (this->spreads) {
			/* One spot each month: does a seed fall here from a grown tree near by? */
			int k = int(Hash(id, 1, seed + now) % (SIDE * SIDE)), i = left + k % SIDE, j = low + k / SIDE;
			Vec2 p = this->Place(i, j);
			Ground g{};
			const double here = (*old)[k].state == 0 ? this->Chance(p, g) : 0, luck = Hash01(i, j, seed + now + 2);
			/* Even 24 parents would not be enough: then there is no need to count them. */
			if (here > 0 && luck < here * 3.3 + 0.10) {
				int parents = 0;
				Own parent{};
				uint32_t best = 0;
				for (int b = -2; b <= 2; b++) for (int a = -2; a <= 2; a++) {
					Own t = this->At(i + a, j + b);
					if (t.state == 0 || t.state == ROW || this->month - t.born < GROWN) continue;
					parents++;
					if (uint32_t pick = Hash(i + a, j + b, seed + now + 1) | 1; pick > best) { best = pick; parent = t; }
				}
				/* Woods fill up again. On open land new trees are rare, and woods do not grow without end. */
				double chance = parents == 0 ? 0 : here;
				if (parents > 0 && chance > 0) chance = std::min(1.0, chance * (0.35 + 0.12 * parents) + (parent.state == 2 && g.farm + g.town + g.sand + g.rock < 0.4 ? 0.10 : 0));
				if (chance > luck && this->map->Inside(p.x, p.y) && free(p)) change(k) = {this->month, parent.kind, parent.state, 0, 0};
			}
			/* Planted woods also sow into the next patch. */
			k = int(Hash(id, 3, seed + now) % (SIDE * SIDE));
			if (Own t = (*old)[k]; t.state == 2 && this->month - t.born >= GROWN) {
				int a = left + k % SIDE + int(Hash(id, 4, seed + now) % 5) - 2, b = low + k / SIDE + int(Hash(id, 5, seed + now) % 5) - 2;
				if (a >= 0 && b >= 0 && a < SPOTS && b < SPOTS && PatchOf(a, b) != id && !this->patches[size_t(PatchOf(a, b))] && Hash01(id, 6, seed + now) < 0.10) sown.push_back({a, b});
			}
		}
		if (next) this->patches.Change(size_t(id)) = next;
	}
	for (auto [i, j] : sown) {
		Vec2 p = this->Place(i, j);
		Ground g{};
		if (this->At(i, j).state != 0 || this->Chance(p, g) <= 0 || g.farm + g.town + g.sand + g.rock > 0.4 || !this->map->Inside(p.x, p.y) || !free(p)) continue;
		g.forest = 1;
		this->Put(i, j, {this->month, uint8_t(this->Choose(p, g, Hash01(i, j, seed + 212))), 2, 0, 0});
	}
}

uint64_t Woods::Digest() const
{
	uint64_t h = 1469598103934665603ull;
	auto add = [&](uint64_t v) { h = (h ^ v) * 1099511628211ull; h ^= h >> 29; };
	add(uint64_t(this->month));
	add(this->spreads);
	for (int id = 0; id < MANY; id++) if (const PatchPtr &patch = this->patches[size_t(id)]) { add(uint64_t(id)); for (const Own &t : *patch) if (t.state) { add(uint64_t(int64_t(t.born))); add(t.kind * 4u + t.state); if (t.state == ROW) add(t.x * 256u + t.y); } else add(3); }
	return h;
}

/* ---------------------------------------------------------------- Bare earth */

static constexpr int ROW = 2 * REGION_HALF / Scars::CELL;

void Scars::Mark(Vec2 low, Vec2 high, int32_t month, const SafeFunction<bool(Vec2)> &dug)
{
	auto cell = [](double metre) { return std::clamp(int(std::floor((metre + REGION_HALF) / CELL)), 0, ROW - 1); };
	for (int j = cell(low.y); j <= cell(high.y); j++) for (int i = cell(low.x); i <= cell(high.x); i++) {
		if (dug({(i + 0.5) * CELL - REGION_HALF, (j + 0.5) * CELL - REGION_HALF})) this->Set(j * ROW + i, month);
	}
}

void Scars::MarkAlong(const std::vector<Vec2> &line, double reach, int32_t month)
{
	/* Every second point. A stretch at a time, so that each cell is looked at once for all points of the stretch. */
	const double most = std::max(reach, 16.0);
	for (size_t from = 0, to = 0; from < line.size(); from = to) {
		Vec2 low = line[from], high = low;
		for (to = from + 2; to < line.size(); to += 2) {
			const Vec2 l{std::min(low.x, line[to].x), std::min(low.y, line[to].y)}, h{std::max(high.x, line[to].x), std::max(high.y, line[to].y)};
			if (h.x - l.x > most || h.y - l.y > most) break;
			low = l; high = h;
		}
		this->Mark(low - Vec2{reach, reach}, high + Vec2{reach, reach}, month, [&](Vec2 p) { for (size_t k = from; k < to && k < line.size(); k += 2) if ((p - line[k]).Length() < reach) return true; return false; });
	}
}

void Scars::Set(int32_t cell, int32_t month)
{
	auto [place, fresh] = this->cells.try_emplace(cell, month);
	if (!fresh && place->second == month) return;
	if (this->log) this->log->push_back({cell, fresh ? NEVER : place->second, month});
	place->second = month;
}

void Scars::Undo(const std::vector<Change> &changes)
{
	for (size_t n = changes.size(); n-- > 0;) {
		auto now = this->cells.find(changes[n].cell);
		if (now == this->cells.end() || now->second != changes[n].after) continue;
		if (changes[n].before == NEVER) this->cells.erase(now); else now->second = changes[n].before;
	}
}

double Scars::At(double x, double y, double month) const
{
	if (this->cells.empty()) return 0;
	double u = (x + REGION_HALF) / CELL - 0.5, v = (y + REGION_HALF) / CELL - 0.5;
	int i = int(std::floor(u)), j = int(std::floor(v));
	auto bare = [&](int a, int b) {
		if (a < 0 || b < 0 || a >= ROW || b >= ROW) return 0.0;
		auto found = this->cells.find(b * ROW + a);
		return found == this->cells.end() ? 0.0 : 1 - SmoothStep(1, MONTHS, month - found->second);
	};
	return Lerp(Lerp(bare(i, j), bare(i + 1, j), u - i), Lerp(bare(i, j + 1), bare(i + 1, j + 1), u - i), v - j);
}

void Scars::NextMonth(int32_t month) { std::erase_if(this->cells, [&](const auto &c) { return month - c.second >= MONTHS; }); }

uint64_t Scars::Digest() const
{
	uint64_t h = 1469598103934665603ull;
	for (auto [cell, month] : this->cells) for (uint64_t v : {uint64_t(cell), uint64_t(int64_t(month))}) { h = (h ^ v) * 1099511628211ull; h ^= h >> 29; }
	return h;
}

} // namespace rv
