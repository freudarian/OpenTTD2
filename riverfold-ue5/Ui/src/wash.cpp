// Riverfold: colours on the land itself. See Docs/windows.md, "Colours on the land".
#include "rvui/wash.h"
#include "rv/scenic.h"
#include "rv/woods.h"
#include "rv/property.h"
#include "rv/airfield.h"
#include "rv/bays.h"
#include "rv/ships.h"
#include "rv/world.h"
#include "rv/tuning.h"
#include "rv/station.h"
#include "rv/traffic.h"
#include "rv/forecast.h"
#include "rv/train.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace rvui {

using namespace rv;
using namespace rv::tune;

static constexpr uint32_t GOOD = 0x3c9a4a, QUICK = 0x9cc24a, FAIR = 0xe0b83a, SLOW = 0xe08a3a, BAD = 0xc8402e, QUIET = 0x9a9a9a, WELL = 0x2f5fb8, LITTLE = 0x7fc0e8, LOSS = 0xe06a1a, FRESH = 0xf0e2a0;
static constexpr uint32_t LEVEL = 0x9a6a3a, FIFTH = 0x5a3414, COAST = 0x2f6fb0;
static constexpr uint32_t THIN = 0x58000000, THICK = 0xb0000000; ///< How much of the land they cover.
static constexpr int ACROSS = 128;

const WashSpec &SpecOf(Wash wash)
{
	static const WashSpec all[] = {
		{"Undo", "Nothing", "The land as it is"},
		{"Speed", "Speed limits", "How fast one may go on each road and track"},
		{"Slope", "Slopes", "Where a station fits, and what is too steep"},
		{"Owners", "Owners", "Whose land, roads and tracks these are"},
		{"Traffic", "Jams", "Roads where cars must wait"},
		{"House", "Served houses", "What your stops reach, and which houses nobody serves"},
		{"Noise", "Room for airports", "How large an airport the towns accept, by its noise"},
		{"Ship", "Room for ships", "How deep the water is, and how much room bridges leave"},
		{"Heights", "Lines of height", "Lines along places that are equally high"},
		{"Locked", "Where you may drive", "What your depots are joined to, and which tracks are closed to you"},
		{"Scenic", "Beautiful land", "Where passengers enjoy the view, and pay up to 30% more for the ride"},
		{"Money", "Profit", "Which of your lines earn money and which lose it, this year and last"},
		{"Dock", "Depth for ships of today", "Where the water is deep enough for the ships that are on sale this year"},
	};
	static_assert(std::size(all) == size_t(Wash::COUNT));
	return all[wash < Wash::COUNT ? size_t(wash) : 0];
}

size_t Washed::Points() const
{
	size_t n = this->field.cells.size();
	for (const Stripe &s : this->stripes) n += s.line.size();
	return n;
}

double WashHalf(double distance)
{
	for (double half : {500.0, 1000.0, 2000.0}) if (distance * 1.6 < half) return half;
	return WASH_WIDEST;
}

const std::vector<MapKey> &KeysOf(Wash wash)
{
	static const std::vector<MapKey> all[size_t(Wash::COUNT)] = {
		{},
		{{"No limit, or above 120 km/h", GOOD}, {"At most 120 km/h", QUICK}, {"At most 80 km/h", FAIR}, {"At most 50 km/h", SLOW}, {"At most 30 km/h", BAD}},
		{{"Up to 3%: a station fits", GOOD}, {"Up to 6%: easy to build on", FAIR}, {"Up to 12%: a line must wind", SLOW}, {"Steeper", BAD}},
		{},
		{{"Flows", GOOD}, {"Slow", FAIR}, {"Stands still", BAD}},
		{{"Served by you", GOOD}, {"Only by others", SLOW}, {"By nobody", QUIET}},
		{{"Every airport", GOOD}, {"Up to a city airport", QUICK}, {"Up to a town airport", FAIR}, {"Only an airstrip", SLOW}, {"No airport", BAD}},
		{{"Every ship", GOOD}, {"All but the largest ships", QUICK}, {"Coasters and small ferries", FAIR}, {"Only river boats", SLOW}, {"Too shallow or too low", BAD}},
		{{"Each 5 m, from far away up to 40 m", LEVEL}, {"Each fifth line", FIFTH}, {"The level of the sea", COAST}},
		{{"Joined to a depot of yours", GOOD}, {"Open to you, but not joined to one", FAIR}, {"Closed to you", BAD}},
		{{"Beautiful: passengers pay the most", GOOD}, {"Nice: they pay something more", FAIR}, {"Plain: nothing extra", QUIET}},
		{{"Earns well: twice what it costs, or more", WELL}, {"Earns a little", LITTLE}, {"Loses money: a broken line", LOSS}, {"Too new to tell", FRESH}},
		{{"Deep enough for every ship on sale", GOOD}, {"Only for some of them", FAIR}, {"Too shallow for all of them", BAD}},
	};
	return all[wash < Wash::COUNT ? size_t(wash) : 0];
}

Part LegendOf(const World &world, Wash wash)
{
	Part p;
	p.kind = Part::Kind::Facts;
	auto add = [&](Cell c) { Row r; r.key = p.rows.size() + 1; r.cells = {std::move(c)}; p.rows.push_back(std::move(r)); };
	for (const MapKey &k : KeysOf(wash)) { Cell c = Say(k.name); c.rgb = int32_t(k.rgb); add(std::move(c)); }
	if (wash != Wash::Owners) return p;
	if (world.Money()) for (auto &[id, company] : world.Money()->companies) { Cell c = Say(company.name); c.colour = company.colours[0]; add(std::move(c)); }
	Cell c = Say("Towns, or nobody");
	c.rgb = int32_t(QUIET);
	add(std::move(c));
	return p;
}

/** Chosen with a simulation of the three common kinds of colour blindness (Machado 2009, full strength): what stands in one legend differs at least 10 in CIEDE2000, and most of it 20. A test keeps it so. The pattern
 *  says it too, for who sees no colours at all: nothing for good, more lines for worse. */
enum class Weave : uint8_t { None, Dots, Lines, Bands, Cross };
struct Clear { uint32_t rgb, to; Weave weave; };
static constexpr Clear CLEAR[] = {
	{GOOD, 0x2166ac, Weave::None}, {QUICK, 0x86c5ec, Weave::Dots}, {FAIR, 0xfff3b0, Weave::Lines}, {SLOW, 0xf0932b, Weave::Bands}, {BAD, 0x8b1a1a, Weave::Cross}, {QUIET, 0x8c8c8c, Weave::None},
	{0x8a4ab0, 0x3a1a4a, Weave::Dots},                                                                                       // An overfull shop.
	{0x3c9a8a, 0x86c5ec, Weave::None},                                                                                       // Water for this ship.
	{0x7a5a34, 0x8a3a00, Weave::None}, {0x4f8fb8, 0x2f8ff0, Weave::None}, {0xb5563c, 0xf0a060, Weave::None}, {0x6b5b7b, 0x3a2a9a, Weave::Lines}, {0x8a8a96, 0xa9b4cc, Weave::Dots}, {0xd8443a, 0xc8ff14, Weave::None}, {0xb04a9a, 0xc03aa8, Weave::None}, // The network: trams, canals, buildings, industries, airports, lighthouses, transmitters.
	{0x5c9e4a, 0x2166ac, Weave::None}, {0xc4452f, 0x8b1a1a, Weave::Cross},                                                   // The year of a vehicle.
};
uint32_t ClearAt(uint32_t argb, int x, int y)
{
	const auto c = std::find_if(std::begin(CLEAR), std::end(CLEAR), [&](const Clear &k) { return k.rgb == (argb & 0xffffff); });
	if (c == std::end(CLEAR)) return argb;
	const unsigned a = unsigned(x), b = unsigned(y), down = a + b, up = a - b + 0x40000000u * 3; // A number that 8 and 6 both divide, so that it goes on below 0.
	const bool on = c->weave == Weave::Dots ? (a + 6) % 8 < 2 && (b + 6) % 8 < 2 : c->weave == Weave::Lines ? down % 8 < 2 : c->weave == Weave::Bands ? down % 8 < 4 : c->weave == Weave::Cross ? down % 6 < 2 || up % 6 < 2 : false;
	if (!on) return (argb & 0xff000000) | c->to;
	/* Halfway to black on a light colour, to white on a dark one. */
	const bool light = (c->to >> 16 & 255) * 2 + (c->to >> 8 & 255) * 5 + (c->to & 255) > 4 * 255;
	return (argb & 0xff000000) | ((c->to >> 1 & 0x7f7f7f) + (light ? 0 : 0x7f7f7f));
}

/** A field in steps of its own squares, so that it does not tremble while the camera moves. */
static WashField FieldAround(Vec2 middle, double half)
{
	WashField f;
	f.across = ACROSS;
	f.side = half * 2 / ACROSS;
	f.low = {std::floor((middle.x - half) / f.side) * f.side, std::floor((middle.y - half) / f.side) * f.side};
	f.cells.assign(size_t(ACROSS) * ACROSS, 0);
	return f;
}

double LineStep(double half) { return half <= 500 ? 5 : half <= 1000 ? 10 : half <= 2000 ? 20 : 40; }

Washed WashGround(const Terrain &land, Wash wash, Vec2 middle, double half, const Woods *woods)
{
	Washed out{wash, middle, half, {}, FieldAround(middle, half)};
	WashField &f = out.field;
	if (wash == Wash::Scenic) {
		constexpr int BLOCK = 4; // One look for so many squares: the view changes slowly.
		const Vec2 reach = land.Reach();
		for (int y = 0; y < f.across; y += BLOCK) for (int x = 0; x < f.across; x += BLOCK) {
			const Vec2 p{f.low.x + (x + BLOCK / 2.0) * f.side, f.low.y + (y + BLOCK / 2.0) * f.side};
			if (std::abs(p.x) > reach.x || std::abs(p.y) > reach.y || land.Water(p.x, p.y) != Terrain::NO_WATER) continue;
			const int32_t more = ScenicPay(ViewAt(land, woods, p));
			for (int j = 0; j < BLOCK; j++) for (int i = 0; i < BLOCK; i++) f.cells[size_t((y + j) * f.across + x + i)] = (more >= SCENIC_MOST ? GOOD : more ? FAIR : QUIET) | THIN;
		}
		return out;
	}
	const int n = f.across + 1;
	const double step = LineStep(half);
	std::vector<double> high(size_t(n) * size_t(n));
	for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) high[size_t(j * n + i)] = land.Height(f.low.x + i * f.side, f.low.y + j * f.side);
	for (int j = 0; j < f.across; j++) for (int i = 0; i < f.across; i++) {
		const double a = high[size_t(j * n + i)], b = high[size_t(j * n + i + 1)], c = high[size_t(j * n + n + i)], d = high[size_t(j * n + n + i + 1)];
		if (land.Water(f.low.x + (i + 0.5) * f.side, f.low.y + (j + 0.5) * f.side, (a + b + c + d) / 4) > (a + b + c + d) / 4) continue; // Below water.
		if (wash == Wash::Heights) {
			/* Where a line goes in and out of each half of the square. Halves, because a triangle never has two ways to go. */
			const Vec3 p{f.low.x + i * f.side, f.low.y + j * f.side, a}, q{p.x + f.side, p.y, b}, r{p.x, p.y + f.side, c}, s{q.x, r.y, d};
			for (const auto &t : {std::array{p, q, r}, std::array{q, s, r}}) {
				const auto [least, most] = std::minmax({t[0].z, t[1].z, t[2].z});
				for (int k = std::max(0, int(std::ceil(least / step))); k * step < most; k++) {
					Stripe line;
					for (int m = 0; m < 3; m++) if (const Vec3 &u = t[size_t(m)], &v = t[size_t(m + 1) % 3]; (u.z <= k * step) != (v.z <= k * step)) {
						const double at = (k * step - u.z) / (v.z - u.z);
						line.line.push_back({Lerp(u.x, v.x, at), Lerp(u.y, v.y, at), k * step});
					}
					if (line.line.size() != 2) continue;
					line.half = half / (k % 5 ? 1000 : 500); line.rgb = k == 0 ? COAST : k % 5 ? LEVEL : FIFTH;
					out.stripes.push_back(std::move(line));
				}
			}
			continue;
		}
		const double x = (b + d - a - c) / (2 * f.side), y = (c + d - a - b) / (2 * f.side), slope = std::sqrt(x * x + y * y);
		f.cells[size_t(j * f.across + i)] = (slope <= 0.03 ? GOOD : slope <= 0.06 ? FAIR : slope <= 0.12 ? SLOW : BAD) | THIN;
	}
	return out;
}

/* ---------------------------------------------------------------- Airports and ships */

static constexpr uint32_t LADDER[] = {BAD, SLOW, FAIR, QUICK, GOOD};
/** Half of an airport, halfway between its long and its short side. */
static double HalfOf(int size) { const Vec2 all = FieldSize(size); return (all.x + all.y) / 4; }

Quiet::Quiet(const World &world, Vec2 middle, double half)
{
	const LayoutPtr plan = world.Stops() ? world.Stops()->Plan() : nullptr;
	if (!plan || plan->airport_rule == 0) return;
	this->counts = plan->airport_rule == 2;
	const Place place = world.Here();
	const double far = NOISE_TOWN + HalfOf(4);
	for (const TownSpot &t : place.towns) {
		if (std::abs(t.centre.x - middle.x) > half + far || std::abs(t.centre.y - middle.y) > half + far) continue;
		int32_t room = this->counts ? plan->airports_most : NoiseLimit(t);
		if (!this->counts) for (auto &[id, s] : plan->slabs) if (s.field.size && FromBays(s, t.centre) < NOISE_TOWN) room -= HeardAt(s, t.centre);
		this->ears.push_back({t.centre, room});
	}
	/* Each airport belongs to the town nearest to it. */
	if (this->counts) for (auto &[id, s] : plan->slabs) if (s.field.size) {
		Ear *best = nullptr;
		double least = NOISE_TOWN;
		for (Ear &e : this->ears) if (const double d = FromBays(s, e.p); d < least) { least = d; best = &e; }
		if (best) best->room--;
	}
}

int Quiet::Largest(Vec2 p) const
{
	static const std::array<double, 5> HALF{0, HalfOf(1), HalfOf(2), HalfOf(3), HalfOf(4)};
	if (this->counts) {
		const Ear *best = nullptr;
		double least = NOISE_TOWN + HALF[1];
		for (const Ear &e : this->ears) if (const double d = (e.p - p).Length(); d < least) { least = d; best = &e; }
		return !best || best->room > 0 ? 4 : 0;
	}
	int size = 4;
	for (const Ear &e : this->ears) {
		const double d = (e.p - p).Length();
		for (; size; size--) {
			const double away = d - HALF[size_t(size)], far = std::max(0.0, away) / NOISE_FAR;
			if (away > NOISE_TOWN || std::lround(FieldOf(size).noise / (1 + far * far)) <= std::max(1, e.room)) break;
		}
		if (!size) break;
	}
	return size;
}

/** Decimetres of water and of room under a bridge that each class needs. */
struct Fits { int32_t deep, high; };
static constexpr Fits FITS[] = {{0, 0}, {12, 60}, {30, 160}, {60, 280}, {85, 350}};
int ShipClass(const ShipSize &size) { for (int i = 1; i < 4; i++) if (size.draught <= FITS[i].deep && size.height <= FITS[i].high) return i; return 4; }
int ShipsAt(uint8_t depth, uint8_t head)
{
	for (int i = 4; i; i--) if (depth >= FITS[i].deep + KEEL_ROOM && head >= (FITS[i].high + MAST_ROOM + 4) / 5) return i;
	return 0;
}

std::vector<ShipModel> ShipsNow(const World &world)
{
	std::vector<ShipModel> out;
	if (world.Money()) for (const ShipModel &m : ShipModels()) if (OnSale(m, world.Money()->Today().year, world.Money()->settings[Setting::Climate])) out.push_back(m);
	return out;
}

/** For each edge: whether a train, bus, truck or tram from a depot of this company comes there. */
static std::vector<bool> FromDepots(const World &world, uint8_t company)
{
	const Network &net = *world.Net();
	std::vector<bool> out(net.edges.size(), false);
	if (const Railway *rail = world.Rail()) {
		const TracksPtr tracks = rail->Map();
		std::vector<uint32_t> open;
		auto reach = [&](uint32_t id) { const Edge *e = tracks->Get(id); if (e && !out[id] && rail->Welcome(e->owner, company)) { out[id] = true; open.push_back(id); } };
		for (auto &[id, d] : tracks->rails->depots) if (const Node *n = d.company == company ? net.GetNode(d.node) : nullptr) for (uint32_t e : n->edges) reach(e);
		while (!open.empty()) { const uint32_t id = open.back(); open.pop_back(); for (bool f : {true, false}) for (const auto &p : tracks->After({id, f})) reach(p.edge); }
	}
	if (const Traffic *roads = world.Roads()) for (bool tram : {false, true}) {
		const LanesPtr lanes = roads->Map();
		std::vector<bool> seen(out.size(), false);
		std::vector<uint32_t> open;
		auto reach = [&](uint32_t id) { const Street *s = lanes->Of(id); if (s && !seen[id] && (tram ? s->tram : s->cars)) { seen[id] = out[id] = true; open.push_back(id); } };
		for (auto &[id, y] : lanes->streets->yards) if (y.company == company && y.tram == tram) reach(y.edge);
		while (!open.empty()) { const Edge &e = *net.GetEdge(open.back()); open.pop_back(); for (uint32_t node : {e.a, e.b}) if (const Node *n = net.GetNode(node)) for (uint32_t to : n->edges) reach(to); }
	}
	return out;
}

Washed WashLand(const World &world, Wash wash, Vec2 middle, double half, uint8_t company, const SafeFunction<uint32_t(const Company &)> &paint)
{
	Washed out;
	out.wash = wash; out.middle = middle; out.half = half;
	if (OnlyLand(wash)) return WashGround(world.land, wash, middle, half, world.Trees().get());
	if (wash == Wash::None || wash >= Wash::COUNT || !world.Money() || !world.Net() || !world.Cities()) return out;
	const Vec2 low{middle.x - half, middle.y - half}, high{middle.x + half, middle.y + half};
	std::map<uint8_t, uint32_t> colours;
	if (wash == Wash::Owners && paint) for (auto &[id, c] : world.Money()->companies) colours[id] = paint(c);
	auto of = [&](uint8_t owner) { const auto c = colours.find(owner); return c == colours.end() ? QUIET : c->second; };
	/* From far away, points close to each other can't be seen apart. */
	const double step = std::clamp(half / 125, 4.0, 32.0);
	auto lay = [&](const Edge &e, double from, double to, uint32_t rgb) {
		Stripe s;
		s.half = std::max(RulesOf(e).side, half / 500); // Narrow roads must be seen too.
		s.rgb = rgb;
		auto done = [&] { if (s.line.size() > 1) out.stripes.push_back(s); s.line.clear(); };
		const int n = std::max(1, int(std::ceil((to - from) / step)));
		for (int i = 0; i <= n; i++) {
			const double at = from + (to - from) * i / n;
			if (e.InTunnel(at)) { done(); continue; }
			s.line.push_back(e.At(at));
		}
		done();
	};
	const LayoutPtr plan = world.Stops() ? world.Stops()->Plan() : nullptr;
	const Layout *layout = plan.get();
	const ChartPtr chart = world.Fleet() ? world.Fleet()->Water() : nullptr;

	if (wash == Wash::Noise || wash == Wash::Ships || wash == Wash::Docks) {
		out.field = FieldAround(middle, half);
		WashField &f = out.field;
		const Vec2 reach = world.land.Reach();
		const std::vector<ShipModel> sold = wash == Wash::Docks ? ShipsNow(world) : std::vector<ShipModel>();
		auto suits = [&](uint8_t depth, uint8_t head) -> int { // For the ladder below: 4 every ship on sale, 2 some, 0 none.
			size_t n = 0;
			for (const ShipModel &m : sold) n += depth >= m.size.draught + KEEL_ROOM && head >= (m.size.height + MAST_ROOM + 4) / 5;
			return n == sold.size() ? 4 : n ? 2 : 0;
		};
		const Quiet quiet(world, middle, wash == Wash::Noise ? half : 0);
		for (int y = 0; y < f.across; y++) for (int x = 0; x < f.across; x++) {
			const Vec2 p{f.low.x + (x + 0.5) * f.side, f.low.y + (y + 0.5) * f.side};
			if (std::abs(p.x) > reach.x || std::abs(p.y) > reach.y) continue;
			uint32_t &c = f.cells[size_t(y * f.across + x)];
			if (wash == Wash::Noise) { if (!chart || chart->Depth(p) == 0) c = LADDER[quiet.Largest(p)] | THIN; continue; }
			if (!chart || (wash == Wash::Docks && sold.empty())) break;
			/* A bridge is narrower than a square seen from far away, and must still be seen. */
			int open = -1, below = 9;
			const int n = std::max(1, int(std::ceil(f.side / Chart::CELL)));
			for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
				const int at = chart->IndexOf({f.low.x + (x + (i + 0.5) / n) * f.side, f.low.y + (y + (j + 0.5) / n) * f.side});
				if (at < 0 || !chart->depth[size_t(at)]) continue;
				const uint8_t deep = chart->depth[size_t(at)], head = chart->head[size_t(at)];
				const int fits = wash == Wash::Docks ? suits(deep, head) : ShipsAt(deep, head);
				if (chart->head[size_t(at)] == Chart::OPEN) open = std::max(open, fits); else below = std::min(below, fits);
			}
			if (below < 9) c = LADDER[below] | THICK; else if (open >= 0) c = LADDER[open] | THIN;
		}
		return out;
	}

	if (wash == Wash::Served) {
		out.field = FieldAround(middle, half);
		WashField &f = out.field;
		auto cell = [&](Vec2 p) { const int x = int(std::floor((p.x - f.low.x) / f.side)), y = int(std::floor((p.y - f.low.y) / f.side)); return x < 0 || y < 0 || x >= f.across || y >= f.across ? -1 : y * f.across + x; };
		std::vector<uint8_t> who(f.cells.size(), 0);
		if (layout) for (auto &[id, b] : layout->berths) {
			if (b.line.empty()) continue;
			const uint8_t mark = ItemOf(layout->owners, b.station) == company ? 2 : 1;
			const double r = ReachOf(b);
			Vec2 a = b.line[0], c = a;
			for (Vec2 q : b.line) { a = {std::min(a.x, q.x), std::min(a.y, q.y)}; c = {std::max(c.x, q.x), std::max(c.y, q.y)}; }
			const int x0 = std::max(0, int((a.x - r - f.low.x) / f.side)), x1 = std::min(f.across - 1, int((c.x + r - f.low.x) / f.side)), y0 = std::max(0, int((a.y - r - f.low.y) / f.side)), y1 = std::min(f.across - 1, int((c.y + r - f.low.y) / f.side));
			for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
				uint8_t &now = who[size_t(y * f.across + x)];
				if (now < mark && b.Distance({f.low.x + (x + 0.5) * f.side, f.low.y + (y + 0.5) * f.side}) <= r) now = mark;
			}
		}
		for (size_t i = 0; i < who.size(); i++) if (who[i]) f.cells[i] = (who[i] == 2 ? GOOD : SLOW) | THIN;
		/* Houses stand out in it, and those that nobody serves everywhere. */
		for (const BuildingPtr &b : world.Cities()->buildings.Near(low, high)) if (const int i = cell(b->p.XY()); i >= 0) f.cells[size_t(i)] = (who[size_t(i)] == 2 ? GOOD : who[size_t(i)] == 1 ? SLOW : QUIET) | THICK;
		return out;
	}
	if (wash == Wash::Owners && world.Bought()) {
		out.field = FieldAround(middle, half);
		WashField &f = out.field;
		/* A square of land that somebody bought can be larger than one of the field, or smaller. */
		for (auto &[place, owner] : world.Bought()->owner) {
			const Vec2 m = Lands::MiddleOf(place);
			if (m.x < low.x || m.y < low.y || m.x > high.x || m.y > high.y) continue;
			const double r = Lands::SQUARE / 2.0 - 0.01;
			for (int y = std::max(0, int((m.y - r - f.low.y) / f.side)); y <= std::min(f.across - 1, int((m.y + r - f.low.y) / f.side)); y++)
				for (int x = std::max(0, int((m.x - r - f.low.x) / f.side)); x <= std::min(f.across - 1, int((m.x + r - f.low.x) / f.side)); x++) f.cells[size_t(y * f.across + x)] = of(owner) | THICK;
		}
	}
	if (wash == Wash::Profit) {
		static constexpr uint32_t PAYS[] = {FRESH, LITTLE, WELL, LOSS}; // As Earnings::Pay.
		const double dash = half / 25;
		const Earnings earns = EarningsOf(world, company);
		for (uint32_t id : world.Net()->Near(low.x, low.y, high.x, high.y)) if (const auto e = earns.edges.find(id); e != earns.edges.end()) {
			const Edge &edge = *world.Net()->GetEdge(id);
			EachPiece(e->second, edge.Length(), dash, [&](double from, double to, Earnings::Pay pay) { lay(edge, from, to, PAYS[int(pay)]); });
		}
		for (const Earnings::Way &way : earns.ways) { double far = 0; for (size_t i = 1; i < way.line.size(); i++) {
			const Vec2 a = way.line[i - 1], b = way.line[i];
			const double length = (b - a).Length();
			EachPiece({uint8_t(1 << int(way.pay)), far}, length, dash, [&](double from, double to, Earnings::Pay pay) {
				Stripe s;
				s.half = half / 300; s.rgb = PAYS[int(pay)];
				const int n = std::max(1, int(std::ceil((to - from) / step)));
				for (int k = 0; k <= n; k++) if (const Vec2 p = a + (b - a) * ((from + (to - from) * k / n) / length); p.x > low.x && p.y > low.y && p.x < high.x && p.y < high.y) s.line.push_back({p.x, p.y, std::max(world.land.Height(p.x, p.y), world.land.Water(p.x, p.y))});
				if (s.line.size() > 1) out.stripes.push_back(std::move(s));
			});
			far += length;
		} }
		return out;
	}
	const std::vector<bool> joined = wash == Wash::Access ? FromDepots(world, company) : std::vector<bool>();
	for (uint32_t id : world.Net()->Near(low.x, low.y, high.x, high.y)) {
		const Edge *e = world.Net()->GetEdge(id);
		if (!e) continue;
		const bool path = e->kind == rv::Kind::Road && SpecOf(e->road).path;
		if (wash == Wash::Owners) lay(*e, 0, e->Length(), e->owner ? of(e->owner) : QUIET);
		else if (e->kind == rv::Kind::Canal || path) continue;
		else if (wash == Wash::Access) lay(*e, 0, e->Length(), joined[id] ? GOOD : e->kind == rv::Kind::Road || !world.Rail() || world.Rail()->Welcome(e->owner, company) ? FAIR : BAD);
		else if (wash == Wash::Speed) for (const LimitPiece &l : LimitsOn(*e)) lay(*e, l.from, l.to, l.kmh == 0 || l.kmh > 120 ? GOOD : l.kmh > 80 ? QUICK : l.kmh > 50 ? FAIR : l.kmh > 30 ? SLOW : BAD);
		else if (wash == Wash::Traffic && e->kind == rv::Kind::Road && world.Roads()) {
			const int jam = std::max(world.Roads()->JamOf({id, true}), world.Roads()->JamOf({id, false}));
			lay(*e, 0, e->Length(), jam >= 30 ? BAD : jam >= 10 ? FAIR : GOOD);
		}
	}
	if (wash == Wash::Owners && layout) for (auto &[id, b] : layout->berths) {
		if (b.line.size() < 2 || b.line[0].x < low.x || b.line[0].y < low.y || b.line[0].x > high.x || b.line[0].y > high.y) continue;
		Stripe s;
		s.half = 3; s.rgb = of(ItemOf(layout->owners, b.station));
		for (Vec2 q : b.line) s.line.push_back({q.x, q.y, world.land.Height(q.x, q.y)});
		out.stripes.push_back(std::move(s));
	}
	return out;
}

} // namespace rvui
