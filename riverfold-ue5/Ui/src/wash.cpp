// Riverfold: colours on the land itself. See Docs/windows.md, "Colours on the land".
#include "rvui/wash.h"
#include "rv/property.h"
#include "rv/airfield.h"
#include "rv/bays.h"
#include "rv/ships.h"
#include "rv/world.h"
#include "rv/tuning.h"
#include "rv/station.h"
#include "rv/traffic.h"
#include "rv/forecast.h"
#include <algorithm>
#include <cmath>

namespace rvui {

using namespace rv;
using namespace rv::tune;

static constexpr uint32_t GOOD = 0x3c9a4a, QUICK = 0x9cc24a, FAIR = 0xe0b83a, SLOW = 0xe08a3a, BAD = 0xc8402e, QUIET = 0x9a9a9a;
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

Washed WashSlopes(const Terrain &land, Vec2 middle, double half)
{
	Washed out{Wash::Slopes, middle, half, {}, FieldAround(middle, half)};
	WashField &f = out.field;
	const int n = f.across + 1;
	std::vector<double> high(size_t(n) * size_t(n));
	for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) high[size_t(j * n + i)] = land.Height(f.low.x + i * f.side, f.low.y + j * f.side);
	for (int j = 0; j < f.across; j++) for (int i = 0; i < f.across; i++) {
		const double a = high[size_t(j * n + i)], b = high[size_t(j * n + i + 1)], c = high[size_t(j * n + n + i)], d = high[size_t(j * n + n + i + 1)];
		if (land.Water(f.low.x + (i + 0.5) * f.side, f.low.y + (j + 0.5) * f.side, (a + b + c + d) / 4) > (a + b + c + d) / 4) continue; // Below water.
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

Washed WashLand(const World &world, Wash wash, Vec2 middle, double half, uint8_t company, const SafeFunction<uint32_t(const Company &)> &paint)
{
	Washed out;
	out.wash = wash; out.middle = middle; out.half = half;
	if (wash == Wash::Slopes) return WashSlopes(world.land, middle, half);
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

	if (wash == Wash::Noise || wash == Wash::Ships) {
		out.field = FieldAround(middle, half);
		WashField &f = out.field;
		const Vec2 reach = world.land.Reach();
		const Quiet quiet(world, middle, wash == Wash::Noise ? half : 0);
		for (int y = 0; y < f.across; y++) for (int x = 0; x < f.across; x++) {
			const Vec2 p{f.low.x + (x + 0.5) * f.side, f.low.y + (y + 0.5) * f.side};
			if (std::abs(p.x) > reach.x || std::abs(p.y) > reach.y) continue;
			uint32_t &c = f.cells[size_t(y * f.across + x)];
			if (wash == Wash::Noise) { if (!chart || chart->Depth(p) == 0) c = LADDER[quiet.Largest(p)] | THIN; continue; }
			if (!chart) break;
			/* A bridge is narrower than a square seen from far away, and must still be seen. */
			int open = -1, below = 9;
			const int n = std::max(1, int(std::ceil(f.side / Chart::CELL)));
			for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
				const int at = chart->IndexOf({f.low.x + (x + (i + 0.5) / n) * f.side, f.low.y + (y + (j + 0.5) / n) * f.side});
				if (at < 0 || !chart->depth[size_t(at)]) continue;
				const int fits = ShipsAt(chart->depth[size_t(at)], chart->head[size_t(at)]);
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
	for (uint32_t id : world.Net()->Near(low.x, low.y, high.x, high.y)) {
		const Edge *e = world.Net()->GetEdge(id);
		if (!e) continue;
		const bool path = e->kind == rv::Kind::Road && SpecOf(e->road).path;
		if (wash == Wash::Owners) lay(*e, 0, e->Length(), e->owner ? of(e->owner) : QUIET);
		else if (e->kind == rv::Kind::Canal || path) continue;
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
