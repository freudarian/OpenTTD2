// Riverfold: kinds of buildings, and the list of all buildings.
#include "own.h"
#include "rv/building.h"

namespace rv {

const BuildingSpec &OwnHouse(BuildingKind kind)
{
	using S = TownPlace::Size;
	constexpr int16_t EVER = 0, NEVER = 9999;
	/* Sizes and years as in Art/BUILDINGS.md. People are a little more than real, so that a town of 1,000 has about 120 buildings. */
	static const BuildingSpec specs[BUILDINGS] = {
		/*                      width depth floors homes jobs  years          core centre middle edge  size  once row */
		{"gable house",             6,  9,  2, 2,   4,  0, EVER, NEVER, {0, 14, 40, 8, 2},  S::Hamlet, false, true},
		{"cottage",                10,  7,  1, 1,   5,  0, EVER, NEVER, {0, 0, 14, 34, 30},  S::Hamlet, false, false},
		{"house with a wing",       9,  9,  2, 2,   3,  0, EVER, NEVER, {0, 0, 20, 34, 18},  S::Hamlet, false, false},
		{"merchant's house",        6,  9,  3, 3,   3,  0, EVER, 1930,  {12, 40, 8, 0, 0},  S::Village, false, true},
		{"farmhouse",              20, 10,  1, 1,   8,  3, EVER, NEVER, {0, 0, 0, 4, 34},    S::Hamlet, false, false},
		{"workers' house",          5,  8,  2, 2,   4,  0, 1870, 1940,  {0, 0, 40, 4, 0},   S::Village, false, true},
		{"villa",                  12, 11,  2, 2,   3,  0, 1890, NEVER, {0, 0, 4, 24, 6},   S::Village, false, false},
		{"garden house",           13,  9,  2, 2,   5,  0, 1920, NEVER, {0, 0, 10, 40, 12},  S::Village, false, false},
		{"town flats",             14, 12,  4, 5,  11,  0, 1880, NEVER, {40, 48, 5, 0, 0},  S::Town, false, true},
		{"modern flats",           18, 12,  4, 10, 11,  0, 1955, NEVER, {10, 24, 26, 2, 0}, S::Town, false, false},
		{"terraced flats",         22, 16,  5, 8,  15,  0, 1995, NEVER, {10, 20, 22, 0, 0}, S::Town, false, false},
		{"shop",                    9,  8,  2, 2,   2,  4, EVER, NEVER, {14, 44, 10, 0, 0}, S::Village, false, true},
		{"inn",                    14, 10,  2, 3,   2,  4, EVER, NEVER, {6, 14, 3, 1, 1},   S::Village, false, true},
		{"workshop",               10,  9,  1, 2,   2,  7, EVER, 1960,  {0, 3, 22, 8, 12},   S::Village, false, false},
		{"market hall",            24, 16,  1, 1,   0, 30, 1860, NEVER, {4, 4, 0, 0, 0},    S::Town, false, false},
		{"department store",       24, 20,  4, 4,   0, 24, 1890, NEVER, {24, 5, 0, 0, 0},   S::City, false, true},
		{"offices",                18, 14,  5, 7,   0, 20, 1900, NEVER, {44, 10, 0, 0, 0},  S::Town, false, true},
		{"glass tower",            22, 22, 10, 20,  0, 18, 1970, NEVER, {60, 2, 0, 0, 0},   S::City, false, false},
		{"supermarket",            30, 22,  1, 1,   0, 45, 1965, NEVER, {0, 0, 2, 7, 4},    S::Village, false, false},
		{"warehouse",              16, 12,  2, 4,   0,  8, EVER, NEVER, {0, 0, 8, 6, 5},    S::Town, false, true},
		{"chapel",                  7, 12,  1, 1,   0,  1, EVER, NEVER, {0, 0, 0, 0, 0},    S::Hamlet, true, false},
		{"church",                 14, 30,  1, 1,   0,  4, EVER, NEVER, {0, 0, 0, 0, 0},    S::Village, true, false},
		{"town hall",              20, 16,  3, 3,   0, 20, EVER, NEVER, {0, 0, 0, 0, 0},    S::Town, true, false},
		{"school",                 22, 12,  2, 2,   0,  8, EVER, NEVER, {0, 0, 0, 0, 0},    S::Village, true, false},
		{"post office",            14, 12,  2, 2,   0, 10, EVER, NEVER, {0, 0, 0, 0, 0},    S::Town, true, true},
		{"theatre",                24, 30,  2, 2,   0, 20, 1850, NEVER, {0, 0, 0, 0, 0},    S::Town, true, false},
		{"museum",                 34, 22,  2, 2,   0, 20, 1860, NEVER, {0, 0, 0, 0, 0},    S::City, true, false},
		{"hospital",               32, 16,  3, 3,   0, 30, 1870, NEVER, {0, 0, 0, 0, 0},    S::Town, true, false},
		{"stadium",                70, 90,  1, 1,   0, 40, 1900, NEVER, {0, 0, 0, 0, 0},    S::City, true, false},
		{"fire station",           18, 12,  2, 2,   0, 10, 1860, NEVER, {0, 0, 0, 0, 0},    S::Town, true, false},
		{"square",                 26, 24,  1, 1,   0,  0, EVER, NEVER, {0, 0, 0, 0, 0},    S::Village, true, false},
		{"park",                   38, 32,  1, 1,   0,  1, 1850, NEVER, {0, 0, 1, 0, 0},    S::Town, false, false},
	};
	return specs[std::min(int(kind), BUILDINGS - 1)];
}

double Building::Distance(Vec2 q) const
{
	Vec2 d = q - this->p.XY(), f = this->Front();
	return Vec2{std::max(std::abs(d.Dot(f.Left())) - this->width / 2, 0.0), std::max(std::abs(d.Dot(f)) - this->depth / 2, 0.0)}.Length();
}

bool Overlap(const Building &a, const Building &b, double room)
{
	Vec2 d = b.p.XY() - a.p.XY(), axes[4] = {a.Front(), a.Front().Left(), b.Front(), b.Front().Left()};
	for (Vec2 axis : axes) {
		double reach = (a.depth * std::abs(axis.Dot(axes[0])) + a.width * std::abs(axis.Dot(axes[1])) + b.depth * std::abs(axis.Dot(axes[2])) + b.width * std::abs(axis.Dot(axes[3]))) / 2;
		if (std::abs(d.Dot(axis)) >= reach + room) return false;
	}
	return true;
}

BuildStep StepOf(const Building &b, int32_t day)
{
	int32_t age = day - b.started;
	if (b.great != GreatStep::None) return b.great == GreatStep::Finished ? BuildStep::Finished : b.great < GreatStep::Frame ? BuildStep::Ground : b.great < GreatStep::Roof ? BuildStep::Frame : BuildStep::Scaffolding;
	return age < 20 ? BuildStep::Ground : age < 70 ? BuildStep::Frame : age < BUILD_DAYS ? BuildStep::Scaffolding : BuildStep::Finished;
}

/* ---------------------------------------------------------------- The list */

static int CellAt(Vec2 p) { return Buildings::CellOf(p.y) * Buildings::COLUMNS + Buildings::CellOf(p.x); }

LandRect Buildings::RectOf(int cell)
{
	int x = cell % COLUMNS * CELL - REGION_HALF, y = cell / COLUMNS * CELL - REGION_HALF;
	return {x, y, x + CELL, y + CELL};
}

void Buildings::Add(BuildingPtr b)
{
	ListPtr &cell = this->cells[CellAt(b->p.XY())];
	auto now = cell ? std::make_shared<List>(*cell) : std::make_shared<List>();
	auto place = std::lower_bound(now->begin(), now->end(), b, [](const BuildingPtr &x, const BuildingPtr &y) { return x->id < y->id; });
	if (place != now->end() && (*place)->id == b->id) *place = std::move(b); else { now->insert(place, std::move(b)); this->count++; }
	cell = now;
}

void Buildings::Remove(const Building &b)
{
	auto cell = this->cells.find(CellAt(b.p.XY()));
	if (cell == this->cells.end()) return;
	auto now = std::make_shared<List>(*cell->second);
	this->count -= std::erase_if(*now, [&](const BuildingPtr &o) { return o->id == b.id; });
	if (now->empty()) this->cells.erase(cell); else cell->second = now;
}

std::vector<BuildingPtr> Buildings::Near(Vec2 low, Vec2 high) const
{
	std::vector<BuildingPtr> out;
	for (int j = CellOf(low.y); j <= CellOf(high.y); j++) for (int i = CellOf(low.x); i <= CellOf(high.x); i++) {
		auto cell = this->cells.find(j * COLUMNS + i);
		if (cell == this->cells.end()) continue;
		for (const BuildingPtr &b : *cell->second) if (b->p.x >= low.x && b->p.y >= low.y && b->p.x <= high.x && b->p.y <= high.y) out.push_back(b);
	}
	std::sort(out.begin(), out.end(), [](const BuildingPtr &a, const BuildingPtr &b) { return a->id < b->id; });
	return out;
}

BuildingPtr Buildings::At(Vec2 p, double room) const
{
	BuildingPtr best;
	double near = room + 1e-9;
	for (const BuildingPtr &b : this->Near(p - Vec2{LONGEST + room, LONGEST + room}, p + Vec2{LONGEST + room, LONGEST + room})) if (double d = b->Distance(p); d < near) { near = d; best = b; }
	return best;
}

BuildingPtr Buildings::Find(uint32_t id, Vec2 near) const
{
	for (const BuildingPtr &b : this->Near(near - Vec2{LONGEST, LONGEST}, near + Vec2{LONGEST, LONGEST})) if (b->id == id) return b;
	return nullptr;
}

} // namespace rv
