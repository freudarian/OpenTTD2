// Riverfold: rules for docks, shipyards and buoys.
#include "rvart/harbour.h"
#include "rvart/ship.h"
#include <algorithm>

namespace rv::art {

namespace {

constexpr V3 PLAIN{1, 1, 1};
void Add(std::vector<Placement> &out, int piece, const Frame &f, V3 tint = PLAIN, V3 stretch = {1, 1, 1}, double scale = 1) { out.push_back({piece, f, scale, tint, stretch}); }

constexpr double SHED_WIDE = 8, SHED_DEEP = 12, CRANE_X = -7.5;
int CranesOf(const DockArt &d) { return d.size >= 3 ? std::max(2, static_cast<int>(d.length / 60)) : 0; }
double CranePlace(const DockArt &d, int i) { const int n = CranesOf(d); return (i + .5) / n * d.length - d.length / 2; }

} // namespace

WorksLook BuildDock(const DockArt &d, const Frame &f)
{
	WorksLook out;
	std::vector<Placement> &s = out.still;
	Random r(d.seed * 2 + 41);
	const bool wood = d.size <= 1;
	const double half = d.length / 2;
	auto lamp = [&](double x, double y) { Add(s, piece::PLATFORM_LAMP, f.Moved({x, y, 0}), d.company); out.marks.push_back({Mark::Kind::Lamp, f.At({x, y, 3.2}), 11}); };
	/* The deck, in squares of about 10 m. */
	const int nx = std::max(1, static_cast<int>(std::lround(d.deep / 10))), ny = std::max(1, static_cast<int>(std::lround(d.length / 10)));
	const double wx = d.deep / nx, wy = d.length / ny;
	for (int i = 0; i < nx; i++) for (int j = 0; j < ny; j++) Add(s, wood ? piece::DOCK_WOOD : piece::DOCK_STONE, f.Moved({-(i + .5) * wx, -half + (j + .5) * wy, 0}), PLAIN, {wx / 10, wy / 10, 1});
	/* The side for ships: fenders, bollards and ladders. */
	const int edges = std::max(1, static_cast<int>(std::lround(d.length / 5)));
	for (int i = 0; i < edges; i++) {
		const double wide = d.length / edges, y = -half + (i + .5) * wide;
		Add(s, wood ? piece::QUAY_WOOD : piece::QUAY_STONE, f.Moved({0, y, 0}), PLAIN, {1, wide / 5, 1});
		if (i % 2 == 0) Add(s, piece::BOLLARD, f.Moved({-.75, y, 0}), PLAIN, {1, 1, 1}, wood ? .8 : 1);
		if (i % 5 == 3) { for (double z = 0; z > -3; z -= 1) Add(s, piece::LOCK_LADDER, f.Moved({-.02, y + 1.2, z - 1}).Turned(Pi)); Add(s, piece::RING_POST, f.Moved({-1.3, y + 2.1, 0}).Turned(Pi)); }
	}
	/* Both ends, and the way along them on the piles. */
	const double pier = d.deep - d.shore;
	for (double k : {1.0, -1.0}) {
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
	auto free = [&](double x, double y, double q) { for (const Box &b : taken) if (x + q > b.x0 && x - q < b.x1 && y + q > b.y0 && y - q < b.y1) return false; return true; };
	const Frame office = f.Moved({-d.deep + 5.2, end * 9.6, 0});
	Add(s, piece::HARBOUR_HOUSE, office, d.company);
	out.marks.push_back({Mark::Kind::Lamp, office.At({3.6, 0, 2.6}), 6}); out.marks.push_back({Mark::Kind::Smoke, office.At({-1.6, 2.4, 7.7}), .15});
	taken.push_back({-d.deep, -d.deep + 10.5, std::min(end * 4, end * 15.5), std::max(end * 4, end * 15.5)});
	constexpr uint32_t WALLS[] = {0xB85A42, 0xD9A566, 0x9C4A3C, 0xE2CFAE, 0xC77B5A, 0x7F9A8C, 0xD8B98C};
	const int sheds = d.size == 1 ? 1 : d.size == 2 ? 5 : 10;
	int color = r.Below(7);
	double ya = -end * 5.4, yb = end * 16.4;
	for (int i = 0; i < sheds; i++) {
		/* On both sides of the way, close to each other. */
		double &y = i % 2 == 0 ? ya : yb;
		const double k = i % 2 == 0 ? -end : end, mid = y + k * SHED_WIDE / 2;
		if (std::abs(mid) + SHED_WIDE / 2 > half - 1) continue;
		color = (color + 1 + r.Below(5)) % 7;
		const Frame shed = f.Moved({row, mid, 0});
		const bool high = d.size > 1 && r.Chance(.5);
		Add(s, high ? piece::HARBOUR_STORE : piece::HARBOUR_SHED, shed, Rgb(WALLS[color]));
		out.marks.push_back({Mark::Kind::Lamp, shed.At({SHED_DEEP / 2 + .6, 0, 3.6}), 6});
		taken.push_back({row - 7, row + 9.5, mid - 4.4, mid + 4.4});
		y += k * (SHED_WIDE + .04);
	}
	/* People wait on benches below a roof, near the quay. */
	for (int i = 0; i < (d.size == 3 ? 2 : 1); i++) { const double y = (i == 0 ? 1 : -1) * end * (d.size == 3 ? 24 : 10.5), x = d.size == 3 ? -17.5 : -6.0; Add(s, piece::DOCK_SHELTER, f.Moved({x, y, 0}), d.company); out.marks.push_back({Mark::Kind::Lamp, f.At({x, y, 2.4}), 5}); taken.push_back({x - 3, x + 4, y - 5, y + 5}); }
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
	/* Goods, nets and boats. Every square has its own chance. */
	for (int i = 0; i < nx * 2; i++) for (int j = 0; j < ny * 2; j++) {
		const double x = -(i + .5) * wx / 2 + r.Around(.6), y = -half + (j + .5) * wy / 2 + r.Around(.6), turn = r.Below(4) * Pi / 2 + r.Around(.12);
		const int pick = r.Below(100), color2 = r.Below(5);
		if (!free(x, y, 1.9) || std::abs(y) > half - 2.6) continue;
		const Frame at = f.Moved({x, y, 0});
		if (pick >= 18 + 42 * d.busy) continue;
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
			case 10: Add(s, d.size == 1 ? piece::BOAT : piece::STEEL_STACK, at.Turned(turn), Rgb(TINTS[color2]), {1, 1, 1}, d.size == 1 ? .8 : 1); break;
			default: if (d.size == 3) for (int l = 0; l < 1 + color2 % 2; l++) Add(s, piece::CONTAINER, at.Moved({0, 0, l * 2.46}).Turned(Pi / 2 * (color2 % 2)), Rgb(TINTS[(color2 + l * 2) % 5]), {1, 1, 1}, .82); else Add(s, piece::CRATES, at.Turned(turn)); break;
		}
	}
	/* Gulls on the bollards. */
	for (int i = 0; i < edges; i += 2) if (r.Chance(.22)) Add(s, piece::GULL, f.Moved({-.75, -half + (i + .5) * d.length / edges, wood ? .62 : .78}).Turned(r.In(0, 2 * Pi)));
	(void)pier;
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

WorksLook BuildShipyard(const ShipyardArt &y, const Frame &f)
{
	WorksLook out;
	std::vector<Placement> &s = out.still;
	Random r(y.seed * 2 + 23);
	/* The ground, with a hall over the slipway. */
	for (int i = 0; i < 3; i++) for (int j = 0; j < 4; j++) Add(s, piece::DOCK_STONE, f.Moved({-(i + .5) * SHIPYARD_BACK / 3, -SHIPYARD_HALF + (j + .5) * 11, -.02}), PLAIN, {SHIPYARD_BACK / 30, 1.1, 1});
	Add(s, piece::SHIP_HALL, f.Moved({-SHIPYARD_BACK / 2 - .5, 0, 0}), y.company);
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
	const double deep = look == 0 ? 26 : look == 1 ? 40 : look == 2 ? 58 : SHIPYARD_BACK, shore = look == 0 ? 14 : look == 1 ? 22 : look == 2 ? 34 : SHIPYARD_BACK, edge = look == 3 ? 0 : -(deep - shore);
	Frame f; // z = 0 is the deck, x the water.
	body.Quad({-400, -400, -DOCK_ABOVE}, {400, -400, -DOCK_ABOVE}, {400, 400, -DOCK_ABOVE}, {-400, 400, -DOCK_ABOVE}, water);
	Random r(5);
	auto high = [&](double x, double y) { const double d = edge - x; return d < 0 ? -.35 + d * .9 : -.15 + std::max(0.0, -deep - 4 - x) * .04 + (x < -deep - 8 ? .5 * std::sin(x * .1) * std::sin(y * .08) : 0); };
	for (double x = edge - 200; x < edge + 5.9; x += 2) for (double y = -200; y < 200; y += 2) body.Quad({x, y, high(x, y)}, {x + 2, y, high(x + 2, y)}, {x + 2, y + 2, high(x + 2, y + 2)}, {x, y + 2, high(x, y + 2)}, land.Times(r.In(.95, 1.04)));
	if (look < 3) {
		DockArt d;
		d.size = look + 1; d.length = look == 0 ? 60 : look == 1 ? 130 : 240; d.deep = deep; d.shore = shore; d.company = colors[look]; d.seed = 6 + look; d.busy = .6;
		const WorksLook built = BuildDock(d, f);
		out = built.still;
		PoseDockCranes(d, f, 34, out);
		BoatArt b;
		b.boat = look == 0 ? Boat::Puffin : look == 1 ? Boat::Walrus : Boat::BlueWhale; b.company = d.company; b.look = look == 1 ? Goods::Sacks : Goods::Containers; b.goods = Rgb(0xD9B98A); b.fill = .6;
		const BoatSize size = SizeOf(b.boat);
		Frame at; at.o = {size.beam / 2 + .5, look == 1 ? -25.0 : 0.0, -DOCK_ABOVE}; at.x = {0, 1, 0}; at.y = {-1, 0, 0};
		PoseBoat(b, at, out);
		if (look == 0) PoseGangway({-.9, 9.5, .05}, {3.4, 9.5, .85}, out);
	} else {
		ShipyardArt y; y.company = colors[3]; y.seed = 3;
		out = BuildShipyard(y, f).still;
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
