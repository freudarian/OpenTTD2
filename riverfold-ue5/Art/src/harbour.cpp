// Riverfold: rules for docks, shipyards and buoys.
#include "rvart/harbour.h"
#include "rvart/ship.h"
#include "rvart/build.h"
#include "rvart/great.h"
#include <array>
#include "rvart/wait.h"
#include <algorithm>

namespace rv::art {

namespace {

constexpr V3 PLAIN{1, 1, 1};
void Add(std::vector<Placement> &out, int piece, const Frame &f, V3 tint = PLAIN, V3 stretch = {1, 1, 1}, double scale = 1) { out.push_back({piece, f, scale, tint, stretch}); }

constexpr double SHED_WIDE = 8, SHED_DEEP = 12, CRANE_X = -7.5;
int CranesOf(const DockArt &d) { return d.size >= 3 ? std::max(2, static_cast<int>(d.length / 60)) : 0; }
double CranePlace(const DockArt &d, int i) { const int n = CranesOf(d); return (i + .5) / n * d.length - d.length / 2; }

/** Which squares of the deck of a deep dock are blocks, and which are streets. Counted from the quay. */
struct DockPlan {
	static constexpr int QUAY = 2; ///< Rows of squares along the ships.
	int rows = 0;                  ///< Rows of blocks. 0: the dock is not deep enough.
	int Away(int j, int ny) const { return (std::abs(2 * j - (ny - 1))) / 2; } ///< Squares from the street in the middle.
	bool InRow(int i) const { return i >= QUAY && (i - QUAY) / 3 < this->rows && (i - QUAY) % 3 < 2; }
	bool InBlock(int i, int j, int ny) const { const int a = this->Away(j, ny); return this->InRow(i) && a > 0 && (a - 1) % 3 < 2; }
};
DockPlan PlanDock(const DockArt &d, bool wood, int nx, int ny)
{
	DockPlan p;
	/* At the back the houses need 23 m, with a lane before them. */
	if (!wood && !d.plain && ny >= 5) p.rows = std::max(0, (nx - DockPlan::QUAY - 2) / 3);
	return p;
}

/** Dresses a free side of a store. `side` is 1 or -1. */
constexpr uint32_t WALLS[5][7] = {{0xB85A42, 0xD9A566, 0x9C4A3C, 0xE2CFAE, 0xC77B5A, 0x7F9A8C, 0xD8B98C}, {0xA8703F, 0x9C3F30, 0xB98352, 0x8A5A38, 0xC79A62, 0x7A4A34, 0xA2552F}, {0xEBCB97, 0xF3E2C0, 0xE0AE76, 0xD99A6A, 0xF0D7A6, 0xE8BE8C, 0xF6EBD2}, {0x7FC4BE, 0xF2C14E, 0xE98A6B, 0xA9CF7A, 0xF0E2C0, 0x7FA9D6, 0xE9A9B4}, {0xF29AC0, 0xFFD166, 0x8FD3E8, 0xA6DB8C, 0xF7A36B, 0xC2A4EA, 0xFFF1D6}}; ///< Of stores: the mild world, then in the order of PortLook().
void AddSide(std::vector<Placement> &out, const Frame &shed, int side, bool high) { Add(out, high ? piece::HARBOUR_SIDE_HIGH : piece::HARBOUR_SIDE, shed.Moved({0, side * 4.0, 0}).Turned(side * Pi / 2)); }

/** What fills a block between the lanes. `f` is its middle, and `deep` and `wide` its size. */
enum class Block : uint8_t { Cargo, Timber, Steel, Boats, Sheds, Park, Boxes, End };
void FillBlock(Block what, const DockArt &d, const Frame &f, double deep, double wide, Random &r, WorksLook &out)
{
	std::vector<Placement> &s = out.still;
	const int world = PortLook(d.clime, d.dry);
	constexpr uint32_t TINTS[] = {0x5F8A6A, 0xB98458, 0x5F7FA0, 0xC2473A, 0xE0A93C};
	/* Rows of the same thing. Some places are still free, more on a quiet day. */
	auto rows = [&](int piece, double x, double y, double long_, double across, bool tinted) {
		const int nx = std::max(1, static_cast<int>((deep - 1.5) / x)), ny = std::max(1, static_cast<int>((wide - 1.5) / y));
		for (int j = 0; j < ny; j++) {
			const V3 tint = tinted ? Rgb(TINTS[r.Below(5)]) : PLAIN;
			for (int i = 0; i < nx; i++) if (r.Chance(.5 + .45 * d.busy)) Add(s, piece, f.Moved({(i + .5 - nx / 2.0) * x + r.Around(.08), (j + .5 - ny / 2.0) * y + r.Around(.08), 0}).Turned(r.Around(.03)), tint, {long_, across, 1});
		}
	};
	switch (what) {
		case Block::Cargo: rows(piece::CARGO, 5.4, 4.2, 1, 1, true); break;
		case Block::Timber: rows(piece::PLANKS, 5.2, 3.6, 1, 1, false); break;
		case Block::Steel: rows(piece::STEEL_STACK, 6.4, 3.8, 1, 1, true); break;
		case Block::Boxes:
			for (int i = 0; i < static_cast<int>((deep - 1) / 5); i++) for (int j = 0; j < static_cast<int>((wide - 1) / 2.4); j++) { const int high = r.Below(3) + (d.busy > .3); for (int l = 0; l < high; l++) Add(s, piece::CONTAINER, f.Moved({(i + .5) * 5 - static_cast<int>((deep - 1) / 5) * 2.5, (j + .5) * 2.4 - static_cast<int>((wide - 1) / 2.4) * 1.2, l * 2.3}), Rgb(TINTS[r.Below(5)]), {1, 1, 1}, .9); }
			break;
		case Block::Boats:
			/* Boats out of the water for the winter, with nets to dry. */
			for (int j = 0; j < static_cast<int>(wide / 4.4); j++) { const double y = (j + .5) * 4.4 - static_cast<int>(wide / 4.4) * 2.2; if (j % 3 == 2) { for (double x : {-5.0, 0.0, 5.0}) Add(s, piece::NET_RACK, f.Moved({x, y, 0})); continue; } for (double x : {-4.6, 4.6}) if (r.Chance(.8)) Add(s, piece::BOAT, f.Moved({x + r.Around(.4), y, .1}).Turned(r.Around(.08)), Rgb(TINTS[r.Below(5)])); }
			for (int i = 0; i < 4; i++) Add(s, i % 2 ? piece::CRAB_POTS : piece::FISH_BOXES, f.Moved({-deep / 2 + 1.4, r.Around(wide / 2 - 2), 0}).Turned(r.In(0, 6)));
			break;
		case Block::Sheds: {
			const int n = std::max(1, static_cast<int>((wide - 1) / (SHED_WIDE + .04)));
			int color = r.Below(7);
			for (int i = 0; i < n; i++) {
				const Frame shed = f.Moved({-deep / 2 + SHED_DEEP / 2 + .8, (i + .5 - n / 2.0) * (SHED_WIDE + .04), 0});
				color = (color + 1 + r.Below(5)) % 7;
				const bool high = r.Chance(.45) && world < 0;
				Add(s, world >= 0 ? piece::PORT_STORE_LOG + world : high ? piece::HARBOUR_STORE : piece::HARBOUR_SHED, shed, Rgb(WALLS[world + 1][color]));
				if (d.life) { if (i == 0) AddSide(s, shed, -1, high); if (i == n - 1) AddSide(s, shed, 1, high); }
				out.marks.push_back({Mark::Kind::Lamp, shed.At({SHED_DEEP / 2 + .6, 0, 3.6}), 6});
				if (r.Chance(.7)) Add(s, r.Chance(.5) ? piece::SACKS : piece::CRATES, shed.Moved({SHED_DEEP / 2 + 2.4, 2.4, 0}).Turned(r.In(0, 6)));
			}
			break;
		}
		default: {
			/* A small garden, where people wait for their ship. */
			const int ny = std::max(1, static_cast<int>(std::lround((wide - 1.6) / 8)));
			for (int i = 0; i < 2; i++) for (int j = 0; j < ny; j++) Add(s, piece::LAWN, f.Moved({(i - .5) * (deep - 1.6) / 2, (j + .5) * (wide - 1.6) / ny - (wide - 1.6) / 2, .05}), PLAIN, {(deep - 1.6) / 16, (wide - 1.6) / ny / 8, 1});
			for (double x : {-1.0, 1.0}) for (double y : {-1.0, 1.0}) Add(s, r.Chance(.5) ? piece::BIRCH : piece::BEECH, f.Moved({x * (deep / 2 - 4) + r.Around(.6), y * (wide / 2 - 3.6) + r.Around(.6), 0}).Turned(r.In(0, 6)), PLAIN, {1, 1, 1}, r.In(.62, .8));
			Add(s, piece::ROUND_BENCH, f.Moved({0, 0, .06})); Add(s, piece::BIRCH, f.Turned(1), PLAIN, {1, 1, 1}, .7);
			for (int i = 0; i < 6; i++) Add(s, i % 2 ? piece::FLOWERS : piece::MEADOW, f.Moved({r.Around(deep / 2 - 2), r.Around(wide / 2 - 2), .03}).Turned(r.In(0, 6)));
			break;
		}
	}
}

} // namespace

WorksLook BuildDock(const DockArt &d, const Frame &f)
{
	WorksLook out;
	std::vector<Placement> &s = out.still;
	Random r(d.seed * 2 + 41);
	const bool wood = d.size <= 1;
	const int world = PortLook(d.clime, d.dry);
	const double half = d.length / 2;
	auto lamp = [&](double x, double y) { Add(s, piece::PLATFORM_LAMP, f.Moved({x, y, 0}), d.company); out.marks.push_back({Mark::Kind::Lamp, f.At({x, y, 3.2}), 11}); };
	/* The deck, in squares of about 10 m. */
	const int nx = std::max(1, static_cast<int>(std::lround(d.deep / 10))), ny = std::max(1, static_cast<int>(std::lround(d.length / 10)));
	const double wx = d.deep / nx, wy = d.length / ny;
	/* A deep dock is a small harbour quarter: a street along the quay, one from the land to the water, and blocks between lanes. */
	const DockPlan plan = PlanDock(d, wood, nx, ny);
	/* A landing that reaches far out is no floor but a quay, a pier and a yard, with water between them. The way of people in WayOffShip lies on it. */
	constexpr double FRONT = 8, YARD = 19, YARD_HALF = 18, PIER = 4.5;
	const bool open = wood && !d.plain && d.deep >= FRONT + YARD + 5;
	const double pier0 = -d.deep + YARD, pier1 = -FRONT;
	const auto deck = [&](double x, double y, double q) { return !open || x > pier1 + q || std::abs(y) < PIER - q || (x < pier0 - q && std::abs(y) < YARD_HALF - q); };
	if (open) {
		const auto floor = [&](double x0, double x1, double y0, double y1) { const int n = std::max(1, static_cast<int>(std::lround((x1 - x0) / 10))), m = std::max(1, static_cast<int>(std::lround((y1 - y0) / 10))); const double dx = (x1 - x0) / n, dy = (y1 - y0) / m; for (int i = 0; i < n; i++) for (int j = 0; j < m; j++) Add(s, piece::DOCK_WOOD, f.Moved({x0 + (i + .5) * dx, y0 + (j + .5) * dy, 0}), PLAIN, {dx / 10, dy / 10, 1}); };
		const auto rail = [&](V3 a, V3 b, double turn) { const int n = std::max(1, static_cast<int>(std::lround(Len(b - a) / 5))); for (int i = 0; i < n; i++) Add(s, piece::QUAY_RAIL, f.Moved(Mix(a, b, (i + .5) / n)).Turned(turn), Rgb(0x8A5F3E), {1, Len(b - a) / n / 5, 1}); };
		floor(-FRONT, 0, -half, half); floor(pier0, pier1, -PIER, PIER); floor(-d.deep, pier0, -YARD_HALF, YARD_HALF);
		/* Small boats lie in the still water behind the quay, at narrow bridges from the pier. */
		const int bridges = std::max(1, static_cast<int>((pier1 - pier0) / 11)); const double step = (pier1 - pier0) / bridges;
		for (double k : {1.0, -1.0}) {
			rail({pier1, k * (PIER + .6), 0}, {pier1, k * half, 0}, Pi); rail({pier0, k * PIER, 0}, {pier0, k * YARD_HALF, 0}, 0);
			rail({-d.deep, k * (YARD_HALF - .12), 0}, {pier0, k * (YARD_HALF - .12), 0}, k * Pi / 2); rail({-FRONT, k * (half - .12), 0}, {0, k * (half - .12), 0}, k * Pi / 2);
			for (int i = 0; i < bridges; i++) {
				const double x = pier0 + (i + .5) * step; constexpr double REACH = 11;
				floor(x - .7, x + .7, k * PIER - (k > 0 ? 0 : REACH), k * PIER + (k > 0 ? REACH : 0)); Add(s, piece::RING_POST, f.Moved({x, k * (PIER + REACH - .5), 0}));
				if (d.life && i == 0) out.crew.push_back({f.Moved({x, k * (PIER + REACH * .5), 0}).Turned(k > 0 ? 0 : Pi), k > 0 ? Doing::Hammer : Doing::Look});
				rail({x - step / 2, k * (PIER - .12), 0}, {x - .8, k * (PIER - .12), 0}, k * Pi / 2); rail({x + .8, k * (PIER - .12), 0}, {x + step / 2, k * (PIER - .12), 0}, k * Pi / 2);
				constexpr uint32_t HULLS[] = {0x5F8A6A, 0xB98458, 0x5F7FA0, 0xC2473A, 0xE0A93C};
				for (double e : {1.0, -1.0}) {
					const double bx = x + e * 2.5, by = k * (PIER + REACH * .55);
					if (!r.Chance(.72) || (d.ground && d.ground(bx, by) > -DOCK_ABOVE - .5)) continue; // Not where it is dry.
					Add(s, r.Chance(.35) ? piece::FISHING_BOAT : piece::ROW_BOAT, f.Moved({bx, by + r.Around(.6), -DOCK_ABOVE}).Turned(k * Pi / 2 + r.Around(.05)), Rgb(HULLS[r.Below(5)]));
				}
			}
		}
	} else for (int i = 0; i < nx; i++) for (int j = 0; j < ny; j++) Add(s, wood ? piece::DOCK_WOOD : piece::DOCK_STONE, f.Moved({-(i + .5) * wx, -half + (j + .5) * wy, 0}), wood || d.plain ? PLAIN : plan.rows > 0 ? (plan.InBlock(i, j, ny) ? PLAIN : V3{.74, .75, .79}) : i == nx / 2 ? V3{.50, .51, .54} : V3{.72, .67, .60}, {wx / 10, wy / 10, 1}); // Without blocks: worn stones, and a dark street before the stores. All pale it was one large empty floor.
	/* The side for ships: fenders, bollards and ladders. */
	const int edges = std::max(1, static_cast<int>(std::lround(d.length / 5)));
	for (int i = 0; i < edges; i++) {
		const double wide = d.length / edges, y = -half + (i + .5) * wide;
		Add(s, wood ? piece::QUAY_WOOD : piece::QUAY_STONE, f.Moved({0, y, 0}), PLAIN, {1, wide / 5, 1});
		if (i % 2 == 0) Add(s, piece::BOLLARD, f.Moved({-.75, y, 0}), PLAIN, {1, 1, 1}, wood ? .8 : 1);
		if (i % 5 == 3) { for (double z = 0; z > -3; z -= 1) Add(s, piece::LOCK_LADDER, f.Moved({-.02, y + 1.2, z - 1}).Turned(Pi)); Add(s, piece::RING_POST, f.Moved({-1.3, y + 2.1, 0}).Turned(Pi)); }
	}
	/* Both ends, and the way along them on the piles. */
	if (!open) for (double k : {1.0, -1.0}) {
		const int n = std::max(1, static_cast<int>(std::lround(d.deep / 5)));
		for (int i = 0; i < n; i++) Add(s, piece::QUAY_RAIL, f.Moved({-(i + .5) * d.deep / n, k * (half - .12), 0}).Turned(k * Pi / 2), wood ? Rgb(0x8A5F3E) : d.company, {1, d.deep / n / 5, 1});
	}
	/* A tower with a light at one end, on the largest a second one. */
	const double end = r.Chance(.5) ? 1 : -1;
	Add(s, piece::HARBOUR_LIGHT, f.Moved({-2.2, end * (half - 2.2), 0}), Rgb(0xC8412F), {1, 1, 1}, wood ? .62 : 1);
	out.marks.push_back({Mark::Kind::Lamp, f.At({-2.2, end * (half - 2.2), wood ? 5.0 : 8.1}), 30});
	if (d.size >= 3) { Add(s, piece::HARBOUR_LIGHT, f.Moved({-2.2, -end * (half - 2.2), 0}), Rgb(0x2F8F55)); out.marks.push_back({Mark::Kind::Lamp, f.At({-2.2, -end * (half - 2.2), 8.1}), 30}); }

	/* Houses stand at the back, and look to the water. */
	const double row = -d.deep + SHED_DEEP / 2 + 1;
	struct Box { double x0, x1, y0, y1; };
	std::vector<Box> taken{{-d.deep, 0, -4.5, 4.5}}; // The way from the land to the quay stays free.
	auto free = [&](double x, double y, double q) { if (!deck(x, y, q)) return false; for (const Box &b : taken) if (x + q > b.x0 && x - q < b.x1 && y + q > b.y0 && y - q < b.y1) return false; return true; };
	const Frame office = f.Moved({-d.deep + 5.2, end * 9.6, 0});
	Add(s, world >= 0 ? piece::PORT_OFFICE_LOG + world : piece::HARBOUR_HOUSE, office, d.company);
	out.marks.push_back({Mark::Kind::Lamp, office.At({3.6, 0, 2.6}), 6}); out.marks.push_back({Mark::Kind::Smoke, office.At({-1.6, 2.4, 7.7}), .15});
	taken.push_back({-d.deep, -d.deep + 10.5, std::min(end * 4, end * 15.5), std::max(end * 4, end * 15.5)});
	const int sheds = d.size == 1 ? 1 : d.size == 2 ? 5 : 10;
	int color = r.Below(7);
	double ya = -end * 5.4, yb = end * 16.4;
	struct Last { Frame shed; bool high = false, any = false; } last[2]; // On each side of the way.
	for (int i = 0; i < sheds; i++) {
		/* On both sides of the way, close to each other. */
		double &y = i % 2 == 0 ? ya : yb;
		const double k = i % 2 == 0 ? -end : end, mid = y + k * SHED_WIDE / 2;
		if (std::abs(mid) + SHED_WIDE / 2 > half - 1) continue;
		color = (color + 1 + r.Below(5)) % 7;
		const Frame shed = f.Moved({row, mid, 0});
		const bool high = d.size > 1 && r.Chance(.5) && world < 0;
		Add(s, world >= 0 ? piece::PORT_STORE_LOG + world : high ? piece::HARBOUR_STORE : piece::HARBOUR_SHED, shed, Rgb(WALLS[world + 1][color]));
		if (d.life && i == 0) AddSide(s, shed, k > 0 ? -1 : 1, high);
		last[i % 2] = {shed, high, true};
		out.marks.push_back({Mark::Kind::Lamp, shed.At({SHED_DEEP / 2 + .6, 0, 3.6}), 6});
		taken.push_back({row - 7, row + 9.5, mid - 4.4, mid + 4.4});
		y += k * (SHED_WIDE + .04);
	}
	if (d.life) for (int i : {0, 1}) if (last[i].any) AddSide(s, last[i].shed, (i == 0 ? -end : end) > 0 ? 1 : -1, last[i].high);
	/* The blocks. No two beside each other hold the same, and the first behind the quay is for goods. */
	if (plan.rows > 0) {
		std::vector<Block> before(static_cast<size_t>(ny), Block::End);
		for (int row = 0; row < plan.rows; row++) {
			Block last = Block::End;
			for (int j = 0; j < ny;) {
				if (!plan.InBlock(DockPlan::QUAY + row * 3, j, ny)) { j++; continue; }
				int to = j;
				while (to < ny && plan.InBlock(DockPlan::QUAY + row * 3, to, ny) && to - j < 2) to++;
				Block what = last;
				for (int tries = 0; tries < 20 && (what == last || what == before[static_cast<size_t>(j)] || what == Block::End || (what == Block::Boxes && d.size < 3) || (row == 0 && (what == Block::Park || what == Block::Sheds))); tries++) what = static_cast<Block>(r.Below(static_cast<int>(Block::End)));
				if (what == Block::Boxes && d.size < 3) what = Block::Cargo;
				const double y0 = -half + j * wy, y1 = -half + to * wy, x1 = -(DockPlan::QUAY + row * 3) * wx, x0 = x1 - 2 * wx;
				FillBlock(what, d, f.Moved({(x0 + x1) / 2, (y0 + y1) / 2, 0}), x1 - x0, y1 - y0, r, out);
				taken.push_back({x0 - .5, x1 + .5, y0 - .5, y1 + .5});
				for (int k = j; k < to; k++) before[static_cast<size_t>(k)] = what;
				last = what;
				j = to;
			}
			/* Lamps in the lane behind this row. */
			const double lane = -(DockPlan::QUAY + row * 3 + 2.5) * wx;
			for (double y : {-half + 5, -half / 2, -5.4, 5.4, half / 2, half - 5}) if (free(lane, y, .4)) { lamp(lane, y); taken.push_back({lane - .8, lane + .8, y - .8, y + .8}); }
		}
	}
	/* A shallow dock of stone has no blocks, so rows of goods stand on both sides of the way. Always some, also when no ship has come yet. */
	else if (!wood && !d.plain && d.deep > 27 && half > 24) for (double k : {1.0, -1.0}) {
		const double y = k * (half * .5 + 9), x = -d.deep * .5 + 1.5;
		FillBlock(static_cast<Block>(r.Below(3)), d, f.Moved({x, y, 0}), 11, std::min(20.0, half - 20), r, out);
		taken.push_back({x - 6, x + 6, y - 10.5, y + 10.5});
	}
	/* People wait on benches below a roof, near the quay. */
	std::vector<V3> roofs;
	for (int i = 0; i < (d.size == 3 ? 2 : 1); i++) { const double y = (i == 0 ? 1 : -1) * end * (d.size == 3 ? 24 : 10.5), x = d.size == 3 ? -17.5 : -6.0; Add(s, piece::DOCK_SHELTER, f.Moved({x, y, 0}), d.company); out.marks.push_back({Mark::Kind::Lamp, f.At({x, y, 2.4}), 5}); roofs.push_back({x, y, 0}); taken.push_back({x - 3, x + 4, y - 5, y + 5}); }
	/* Rails for the cranes. */
	if (CranesOf(d) > 0) {
		for (int j = 0; j < ny; j++) for (double x : {CRANE_X - 5, CRANE_X + 5}) Add(s, piece::CRANE_RAIL, f.Moved({x, -half + (j + .5) * wy, 0}), PLAIN, {1, wy / 10, 1});
		taken.push_back({CRANE_X - 7, 0, -half, half});
	} else taken.push_back({-3.2, 0, -half, half});
	/* A quay of stone has a street with trees in tubs, seats under parasols, and stalls. */
	if (!wood) {
		int n = 0;
		for (double x = -d.deep + 13; x < (CranesOf(d) > 0 ? CRANE_X - 8.5 : -6); x += 4.6, n++) for (double k : {1.0, -1.0}) if (free(x, k * 5.8, 1.0)) {
			Add(s, n % 2 ? piece::PLANTER : piece::TUB, f.Moved({x, k * 5.8, 0}).Turned(n % 2 ? 0 : 1)); taken.push_back({x - 1.3, x + 1.3, k * 5.8 - 1, k * 5.8 + 1});
		}
		constexpr uint32_t CLOTH[] = {0xE0A030, 0xC8412F, 0x2F7F8A, 0xF3EAD6};
		int made = 0;
		for (double x : {-d.deep + 14.0, -d.deep + 18.5}) for (double y : {11.0, 15.5, 20.0, -11.0, -15.5}) if (made < 4 * (d.size - 1) && free(x, end * y, 1.7) && std::abs(y) < half - 3) {
			const Frame at = f.Moved({x, end * y, 0});
			Add(s, piece::TABLE, at.Turned(x + y)); Add(s, piece::PARASOL, at, made % 2 ? d.company : Rgb(CLOTH[made % 4])); made++;
			taken.push_back({x - 1.9, x + 1.9, end * y - 1.9, end * y + 1.9});
		}
		for (double y : {28.0, 33.0, -24.0}) if (free(-d.deep + 15, end * y, 2.2) && std::abs(y) < half - 4) { Add(s, piece::STALL, f.Moved({-d.deep + 15, end * y, 0}), y > 30 ? Rgb(0x2F7F8A) : d.company); taken.push_back({-d.deep + 12.6, -d.deep + 17.4, end * y - 2.4, end * y + 2.4}); }
	}
	/* Lamps in rows. */
	const double step = d.size == 1 ? 15 : 20;
	const int lamps = std::max(2, static_cast<int>(d.length / step));
	for (double x = d.size == 3 ? -15.5 : -3.6; x > -d.deep + 14; x -= 24) for (int i = 0; i < lamps; i++) { const double y = (i + .5) / lamps * d.length - half; if (free(x, y, .4) || x > -4) { lamp(x, y); taken.push_back({x - .8, x + .8, y - .8, y + .8}); } }
	/* Where people carry things: from the land to the quay, along the quay, and before the stores. No goods may stand there. */
	if (d.life && !d.plain) {
		const double quay = d.size == 3 ? -16.9 : -4.9, stores = -d.deep + 20;
		const auto walk = [&](V3 a, V3 b, bool door) {
			const double long_ = Len(b - a); const V3 way = (b - a) * (1 / long_);
			std::vector<Box> now; double from = -1;
			for (double u = 0; u <= long_ + 1; u += 1) {
				const V3 q = a + way * u;
				if (u <= long_ && (door || free(q.x, q.y, .75))) { if (from < 0) from = u; continue; }
				if (from >= 0 && u - 1 - from > 12) {
					const V3 p = a + way * from, e = a + way * (u - 1);
					out.ways.push_back({{f.At(p), f.At((p + e) * .5), f.At(e)}, door});
					now.push_back({std::min(p.x, e.x) - .9, std::max(p.x, e.x) + .9, std::min(p.y, e.y) - .9, std::max(p.y, e.y) + .9});
				}
				from = -1;
			}
			taken.insert(taken.end(), now.begin(), now.end());
		};
		if (quay + d.deep > 14) walk({-d.deep + 1, 2.2, 0}, {quay - 1.6, 2.2, 0}, true);
		walk({quay, -half + 6, 0}, {quay, half - 6, 0}, false);
		if (quay - stores > 5) walk({stores, -half + 6, 0}, {stores, half - 6, 0}, false);
	}
	const size_t before_goods = s.size();
	/* Goods, nets and boats. Every square has its own chance. */
	for (int i = 0; i < nx * 2; i++) for (int j = 0; j < ny * 2; j++) {
		const double x = -(i + .5) * wx / 2 + r.Around(.6), y = -half + (j + .5) * wy / 2 + r.Around(.6), turn = r.Below(4) * Pi / 2 + r.Around(.12);
		const int pick = r.Below(100), color2 = r.Below(5);
		if (!free(x, y, 1.9) || std::abs(y) > half - 2.6) continue;
		if (plan.rows > 0 && x < -DockPlan::QUAY * wx && x > -d.deep + 14) continue; // The lanes stay free.
		const Frame at = f.Moved({x, y, 0});
		if (pick >= (wood || d.plain ? 18 : 28) + 42 * d.busy) continue;
		constexpr uint32_t TINTS[] = {0x5F8A6A, 0xB98458, 0x5F7FA0, 0xC2473A, 0xE0A93C};
		switch (pick % 12) {
			case 0: case 1: Add(s, piece::CRATES, at.Turned(turn)); break;
			case 2: Add(s, piece::BARREL, at.Turned(turn)); Add(s, piece::BARREL, at.Moved({.8, .2, 0})); Add(s, piece::BARREL, at.Moved({.3, .85, 0})); break;
			case 3: Add(s, piece::SACKS, at.Turned(turn)); break;
			case 4: Add(s, piece::NET_RACK, at.Turned(Pi / 2 * (color2 % 2))); break;
			case 5: Add(s, piece::FISH_BOXES, at.Turned(turn)); break;
			case 6: Add(s, wood ? piece::BENCH : piece::CARGO, at.Turned(wood ? 0 : turn), wood ? PLAIN : Rgb(TINTS[color2])); break;
			case 7: Add(s, piece::ROPE_COIL, at); break;
			case 8: Add(s, piece::GULL, at.Turned(turn)); Add(s, piece::GULL, at.Moved({.9, .6, 0}).Turned(turn + 2)); break;
			case 9: Add(s, piece::TUB, at); break;
			case 10: Add(s, !wood ? piece::STEEL_STACK : d.plain ? piece::BOAT : piece::CRAB_POTS, at.Turned(turn), wood && !d.plain ? PLAIN : Rgb(TINTS[color2]), {1, 1, 1}, wood && d.plain ? .8 : 1); break;
			default: if (d.size == 3) for (int l = 0; l < 1 + color2 % 2; l++) Add(s, piece::CONTAINER, at.Moved({0, 0, l * 2.46}).Turned(Pi / 2 * (color2 % 2)), Rgb(TINTS[(color2 + l * 2) % 5]), {1, 1, 1}, .82); else Add(s, piece::CRATES, at.Turned(turn)); break;
		}
	}
	/* Some goods have somebody beside them, who counts them, ties them up or shows where they go. */
	if (d.life && !d.plain) {
		Random hands(d.seed * 2 + 47);
		for (size_t i = before_goods, most = 3 + d.size * 3; i < s.size() && out.crew.size() < most; i++) {
			const int what = s[i].piece;
			const double off = what == piece::CARGO ? 2.3 : what == piece::CRATES || what == piece::SACKS || what == piece::FISH_BOXES ? 1.5 : what == piece::NET_RACK ? 1.0 : 0;
			if (off == 0 || !hands.Chance(.5)) continue;
			const V3 rel = s[i].frame.o - f.o; const V3 at{Dot(rel, f.x), Dot(rel, f.y), 0};
			const double turn = hands.Below(4) * Pi / 2; const V3 stand{at.x - off * std::cos(turn), at.y - off * std::sin(turn), 0};
			if (!free(stand.x, stand.y, .3) || std::any_of(s.begin() + static_cast<std::ptrdiff_t>(before_goods), s.end(), [&](const Placement &p) { return &p != &s[i] && Len(p.frame.o - f.At(stand)) < 1.6; })) continue;
			out.crew.push_back({f.Moved(stand).Turned(turn), what == piece::NET_RACK || what == piece::FISH_BOXES ? Doing::Hammer : hands.Chance(.5) ? Doing::Point : hands.Chance(.4) ? Doing::Sweep : Doing::Look});
		}
	}
	if (d.wait) {
		/* Below the roof before its bench, and around it. */
		const double edge = CranesOf(d) > 0 ? 3.2 : 1.6; // Without cranes also on this side of the way along the quay, but not where ships are tied up.
		std::erase_if(taken, [&](const Box &b) { return (CranesOf(d) == 0 && b.x0 == -3.2 && b.x1 == 0) || std::ranges::any_of(roofs, [&](const V3 &q) { return b.x0 == q.x - 3 && b.y0 == q.y - 5; }); });
		const auto room = [&](double x, double y, double q) {
			if (!free(x, y, q) || std::abs(y) > half - .5 - q || x < -d.deep + .5 + q || x > -edge - q || std::hypot(x + 2.2, std::abs(y) - half + 2.2) < 1.5 + q) return false; // The last: the lights at its ends.
			for (const V3 &v : roofs) { const double u = x - v.x, w = std::abs(y - v.y); if (w < 4.5 + q && std::abs(u) < 2.0 + q) { if (u < .1 + q || u > 1.1 - q || w > 3.5 - q) return false; } } // On its floor: neither on the bench nor at the columns.
			for (size_t i = before_goods; i < s.size(); i++) if (const double wide = RoomOf(s[i].piece); wide > 0) { const V3 v = s[i].frame.o - f.At({x, y, 0}); if (std::hypot(v.x, v.y) < wide + q) return false; }
			return std::ranges::none_of(out.crew, [&](const Crew &c) { const V3 v = c.at.o - f.At({x, y, 0}); return std::hypot(v.x, v.y) < .8 + q; });
		};
		std::vector<V3> middles; for (const V3 &v : roofs) middles.push_back(v + V3{1, 0, 0});
		out.people = CrowdOn(f, middles, 45, room, d.seed * 2 + 49);
		for (Placement &p : out.people) for (const V3 &v : roofs) { const V3 q = p.frame.o - f.At(v); if (std::abs(Dot(q, f.x)) < 1.7 && std::abs(Dot(q, f.y)) < 4.1) p.frame.o.z += .12; } // Its floor.
	}
	/* Gulls on the bollards. */
	for (int i = 0; i < edges; i += 2) if (r.Chance(.22)) Add(s, piece::GULL, f.Moved({-.75, -half + (i + .5) * d.length / edges, wood ? .62 : .78}).Turned(r.In(0, 2 * Pi)));
	/* Where its walls meet the shore: loose stones at the water, and grass that grows up against them. */
	if (d.ground && !d.plain) {
		Random wild(d.seed * 2 + 43);
		auto grow = [&](double x, double y) {
			const double z = d.ground(x, y);
			if (z < -DOCK_ABOVE - 1.0 || z > 1.5) return;
			const double turn = wild.In(0, 2 * Pi), scale = wild.In(.8, 1.25);
			if (z < -DOCK_ABOVE + .5) Add(s, wild.Chance(.6) ? piece::BANK_BOULDERS : piece::BANK_STONES, f.Moved({x, y, z}).Turned(turn), PLAIN, {1, 1, 1}, scale * 1.3);
			else { constexpr int GREEN[] = {piece::MEADOW, piece::GRASS, piece::DUNE_GRASS, piece::MEADOW, piece::BUSH, piece::FERN}; const int pick = GREEN[wild.Below(6)]; Add(s, pick, f.Moved({x, y, z - .03}).Turned(turn), PLAIN, {1, 1, 1}, scale); }
		};
		for (double k : {1.0, -1.0}) for (double x = -d.deep; x < 0; x += 1.7) grow(x + wild.Around(.5), k * (half + 1.0 + wild.In(0, .9)));
		for (double y = -half; y <= half; y += 2.1) if (std::abs(y) > 5.5) grow(-d.deep - .7 - wild.In(0, .8), y + wild.Around(.6));
	}
	return out;
}

void PoseDockCranes(const DockArt &d, const Frame &f, double work, std::vector<Placement> &out, double share)
{
	for (int i = 0; i < CranesOf(d); i++) {
		const double t = work > 0 ? work + i * 7.3 : 0, ease = share >= 0 ? share * share * (3 - 2 * share) : std::clamp(work / 10, 0.0, 1.0), way = i % 2 ? 1 : -1;
		/* At rest the arm lies along the quay. At work it swings between the ship and the quay behind it. */
		const double turn = way * (Pi / 2 - ease * (Pi / 2) * (1.05 - 1.0 * std::cos(2 * Pi * t / 40)) * .95);
		const Frame foot = f.Moved({CRANE_X, CranePlace(d, i), 0});
		Add(out, piece::QUAY_CRANE_FOOT, foot, d.company);
		const Frame top = foot.Moved({0, 0, 8.6}).Turned(turn);
		Add(out, piece::QUAY_CRANE_TOP, top, d.company);
		const double drop = 8 + ease * 6 * std::sin(2 * Pi * t / 20);
		Add(out, piece::CRANE_ROPE, top.Moved({20.5, 0, 13.6}), PLAIN, {1, 1, drop});
		Add(out, piece::CRANE_HOOK, top.Moved({20.5, 0, 13.6 - drop}));
	}
}

void PoseGangway(V3 quay, V3 ship, std::vector<Placement> &out)
{
	Frame g;
	const V3 way = ship - quay;
	g.o = (quay + ship) * .5;
	g.x = Norm(way); g.y = Norm(Cross({0, 0, 1}, g.x)); g.z = Cross(g.x, g.y);
	Add(out, piece::GANGWAY, g, PLAIN, {Len(way) / 6, 1, 1});
}

/** The hall over a slipway. In the other worlds it is made of the parts of their great works. */
static void ShipHall(const ShipyardArt &y, const Frame &f, std::vector<Placement> &out)
{
	Add(out, piece::SHIP_SHOP, f, y.company);
	const int world = WorldOf(y.clime, y.dry);
	if (world == 0) { Add(out, piece::SHIP_HALL, f, y.company); return; }
	constexpr double HX = 12, HY = 13.4, TALL = 6.9 / GREAT_WALL;
	constexpr uint32_t WALLS[GREAT_WORLDS][3] = {{}, {0xA5432F, 0x4F7185, 0xB9803F}, {0xEBCF9E, 0xE3B27A, 0xF4E6CC}, {0x6FA99A, 0xF0E3C8, 0xE0B04E}, {0xFFFFFF, 0xFFFFFF, 0xFFFFFF}};
	const V3 wall = Rgb(WALLS[world][y.seed % 3]);
	const double wide = 2 * HY / (2 * GREAT_SPAN_HALF);
	for (int i = 0; i < 4; i++) {
		const double x = -HX + (i + .5) * GREAT_BAY_WIDE;
		for (double k : {1.0, -1.0}) { const Frame side = f.Moved({x, k * HY, 0}).Turned(k * Pi / 2); Add(out, piece::GREAT_BAY + world, side, wall, {1, 1, TALL}); Add(out, piece::GREAT_FOOT + world, side.Moved({.02, 0, .02}), PLAIN, {1, 1, .5}); }
		Add(out, piece::GREAT_ROOF + world, f.Moved({x, 0, 6.9}).Turned(Pi / 2), wall, {wide, 1, TALL});
		Add(out, piece::RAFTERS, f.Moved({x + 2.9, 0, 6.6}).Turned(Pi / 2), PLAIN, {HY, 2, 4.6}); // Its beams show from the water.
	}
	Add(out, piece::GREAT_FACE + world, f.Moved({-HX, 0, 0}).Turned(Pi), wall, {1, wide, TALL});
	for (double x : {1.0, -1.0}) for (double k : {1.0, -1.0}) Add(out, piece::GREAT_PILLAR + world, f.Moved({x * HX, k * HY, 0}).Turned(x * k > 0 ? (x > 0 ? 0 : Pi) : (x > 0 ? -Pi / 2 : Pi / 2)), wall, {1.2, 1.2, TALL});
}

WorksLook BuildShipyard(const ShipyardArt &y, const Frame &f)
{
	WorksLook out;
	std::vector<Placement> &s = out.still;
	Random r(y.seed * 2 + 23);
	/* The ground, with a hall over the slipway. */
	for (int i = 0; i < 3; i++) for (int j = 0; j < 4; j++) Add(s, piece::DOCK_STONE, f.Moved({-(i + .5) * SHIPYARD_BACK / 3, -SHIPYARD_HALF + (j + .5) * 11, -.02}), PLAIN, {SHIPYARD_BACK / 30, 1.1, 1});
	ShipHall(y, f.Moved({-SHIPYARD_BACK / 2 - .5, 0, 0}), s);
	for (double k : {1.0, -1.0}) out.marks.push_back({Mark::Kind::Lamp, f.At({1, k * 6, 9}), 14});
	/* Rails go down into the water. */
	const double low = y.above + 6, fall = std::min(.16, low / y.slip);
	const int n = std::max(1, static_cast<int>(std::ceil(y.slip / 10)));
	Frame slope = f;
	slope.x = f.Way(Norm({1, 0, -fall})); slope.z = Cross(slope.x, slope.y);
	const double step = y.slip / n / std::cos(std::atan(fall));
	for (int i = 0; i < n; i++) Add(s, piece::SLIPWAY, slope.Moved({(i + .5) * step, 0, 0}), PLAIN, {step / 10, 1, 1});
	/* A pier on both sides, up to the gate. */
	const int parts = std::max(1, static_cast<int>(std::lround(y.slip / 10)));
	const double wide = y.slip / parts;
	for (double k : {1.0, -1.0}) {
		for (int i = 0; i < parts; i++) {
			Add(s, piece::DOCK_WOOD, f.Moved({(i + .5) * wide, k * 17.4, 0}), PLAIN, {wide / 10, .5, 1});
			for (int j = 0; j < 2; j++) { const double x = (i + (j + .5) / 2) * wide; Add(s, piece::QUAY_WOOD, f.Moved({x, k * 14.9, 0}).Turned(-k * Pi / 2), PLAIN, {1, wide / 10, 1}); Add(s, piece::QUAY_RAIL, f.Moved({x, k * 19.8, 0}).Turned(k * Pi / 2), Rgb(0x8A5F3E), {1, wide / 10, 1}); }
			if (i % 2 == 0) { Add(s, piece::BOLLARD, f.Moved({(i + .5) * wide, k * 15.7, 0}), PLAIN, {1, 1, 1}, .8); }
			else { Add(s, piece::PLATFORM_LAMP, f.Moved({(i + .5) * wide, k * 19.2, 0}), y.company); out.marks.push_back({Mark::Kind::Lamp, f.At({(i + .5) * wide, k * 19.2, 3.2}), 11}); }
		}
		/* The gate: a tower with a light on each side, red and green. */
		Add(s, piece::HARBOUR_LIGHT, f.Moved({y.slip - 2.2, k * 17.4, 0}), Rgb(k > 0 ? 0xC8412F : 0x2F8F55), {1, 1, 1}, .75);
		out.marks.push_back({Mark::Kind::Lamp, f.At({y.slip - 2.2, k * 17.4, 6}), 30});
	}
	/* Beside the hall: a boat of which only the ribs are there, and all that is needed for it. */
	const double k = r.Chance(.5) ? 1 : -1;
	Add(s, piece::BOAT_RIBS, f.Moved({-12.5, k * 18.2, 0}));
	Add(s, piece::PLANKS, f.Moved({-23.5, -k * 19, 0})); Add(s, piece::STEEL_STACK, f.Moved({-17.5, -k * 18.8, 0}).Turned(.1)); Add(s, piece::BARREL, f.Moved({-13.4, -k * 19.6, 0})); Add(s, piece::BARREL, f.Moved({-12.6, -k * 19.1, 0})); Add(s, piece::ROPE_COIL, f.Moved({-10.4, -k * 18.6, 0})); Add(s, piece::CRATES, f.Moved({-7.4, -k * 19, 0}).Turned(.3)); Add(s, piece::SAW_BENCH, f.Moved({-3.8, -k * 18.8, 0}).Turned(Pi / 2)); Add(s, piece::GULL, f.Moved({-1.2, k * 14.2, 0}).Turned(1));
	if (y.life) {
		/* Around the ship in the hall, at the ribs and at the wood. */
		for (const V3 &q : {V3{-6, 5.4, -Pi / 2}, V3{-14, -5.4, Pi / 2}}) out.crew.push_back({f.Moved({q.x, q.y, 0}).Turned(q.z), Doing::Hammer});
		out.crew.push_back({f.Moved({-12.5, k * 15.0, 0}).Turned(k * Pi / 2), Doing::Hammer}); out.crew.push_back({f.Moved({2.5, 3, 0}).Turned(Pi), Doing::Point}); out.crew.push_back({f.Moved({-20.5, -k * 17.2, 0}).Turned(-k * Pi / 2), Doing::Look});
		for (double e : {1.0, -1.0}) out.ways.push_back({{f.At({1.5, e * 17.4, 0}), f.At({y.slip / 2, e * 17.4, 0}), f.At({y.slip - 5, e * 17.4, 0})}, false});
	}
	return out;
}

void PoseBuoy(const Frame &f, double time, std::vector<Placement> &out)
{
	Add(out, piece::BUOY, f.Moved({0, 0, .06 * std::sin(time * 1.3)}).Tipped(.09 * std::sin(time * 1.1)).Rolled(.07 * std::sin(time * .83 + 1)), Rgb(0xD0402F));
}

/* ---- Samples. ---- */

std::vector<Placement> SampleHarbour(int look, Shape &body)
{
	if (look == 4) return SampleRig(body);
	std::vector<Placement> out;
	const Paint water = Made(Surface::Glass, 0x35737A, .06), land = Made(Surface::Plain, 0x86A552, .95);
	const V3 colors[] = {Rgb(0x2F6B5E), Rgb(0x2E5E93), Rgb(0xA8342E), Rgb(0xD9962E)};
	const double deep = look == 0 ? 46 : look == 1 ? 40 : look == 2 ? 58 : SHIPYARD_BACK, shore = look == 0 ? 14 : look == 1 ? 22 : look == 2 ? 34 : SHIPYARD_BACK, edge = look >= 3 ? 0 : -(deep - shore);
	Frame f; // z = 0 is the deck, x the water.
	body.Quad({-400, -400, -DOCK_ABOVE}, {400, -400, -DOCK_ABOVE}, {400, 400, -DOCK_ABOVE}, {-400, 400, -DOCK_ABOVE}, water);
	Random r(5);
	auto high = [&](double x, double y) { const double d = edge - x; return d < 0 ? -.35 + d * .9 : -.15 + std::max(0.0, -deep - 4 - x) * .04 + (x < -deep - 8 ? .5 * std::sin(x * .1) * std::sin(y * .08) : 0); };
	for (double x = edge - 200; x < edge + 5.9; x += 2) for (double y = -200; y < 200; y += 2) body.Quad({x, y, high(x, y)}, {x + 2, y, high(x + 2, y)}, {x + 2, y + 2, high(x + 2, y + 2)}, {x, y + 2, high(x, y + 2)}, land.Times(r.In(.95, 1.04)));
	const auto people = [&](const WorksLook &l) { LifeView v; v.eye = {-20, 0, 5}; v.seconds = 40; v.far = 400; PoseCrew(l.crew, true, 5, v, out); int n = 0; for (const WorksWay &w : l.ways) PoseWalkers(WalkOn(w, n++), v, out); };
	if (look < 3) {
		DockArt d;
		d.size = look + 1; d.length = look == 0 ? 60 : look == 1 ? 130 : 240; d.deep = deep; d.shore = shore; d.company = colors[look]; d.seed = 6 + look; d.busy = .6; d.life = true;
		const WorksLook built = BuildDock(d, f);
		out = built.still; people(built);
		PoseDockCranes(d, f, 34, out);
		BoatArt b;
		b.boat = look == 0 ? Boat::Puffin : look == 1 ? Boat::Walrus : Boat::BlueWhale; b.company = d.company; b.look = look == 1 ? Goods::Sacks : Goods::Containers; b.goods = Rgb(0xD9B98A); b.fill = .6;
		const BoatSize size = SizeOf(b.boat);
		Frame at; at.o = {size.beam / 2 + .5, look == 1 ? -25.0 : 0.0, -DOCK_ABOVE}; at.x = {0, 1, 0}; at.y = {-1, 0, 0};
		PoseBoat(b, at, out);
		if (look == 0) PoseGangway({-.9, 9.5, .05}, {3.4, 9.5, .85}, out);
	} else {
		ShipyardArt y; y.company = colors[3]; y.seed = 3; if (look > 4) { y.clime = std::array{Clime::Cold, Clime::Hot, Clime::Hot, Clime::Toy}[(look - 5) % 4]; y.dry = look == 6; }
		y.life = true; const WorksLook built = BuildShipyard(y, f); out = built.still; people(built);
		BoatArt b; b.boat = Boat::Otter; b.company = colors[2]; b.look = Goods::Logs;
		Frame at; at.o = {48, 0, -DOCK_ABOVE};
		PoseBoat(b, at, out);
		Frame buoy; buoy.o = {74, -22, -DOCK_ABOVE}; PoseBuoy(buoy, 1.2, out);
	}
	constexpr int WHAT[] = {piece::OAK, piece::BIRCH, piece::HAZEL, piece::WILLOW, piece::SPRUCE, piece::ROCKS};
	for (int i = 0; i < 90; i++) { const double x = edge - 6 - r.In(0, 120), y = r.Around(170), size = r.In(.8, 1.2); const int pick = r.Below(6); const double half = look == 0 ? 30 : look == 1 ? 65 : look == 2 ? 120 : 22; if (x > -deep - 8 && std::abs(y) < half + 8) continue; Frame t; t.o = {x, y, high(x, y) - .1}; Add(out, WHAT[pick], t.Turned(x), PLAIN, {1, 1, 1}, size); }
	std::erase_if(out, [](const Placement &p) { return p.piece < 0; });
	return out;
}

} // namespace rv::art
