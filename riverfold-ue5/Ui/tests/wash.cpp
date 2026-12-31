// Colours on the land: they lie where the roads and houses are, and cost little.
#include "look.h"
#include "rvui/camera.h"
#include "rvui/wash.h"
#include "rv/airfield.h"
#include "rv/forecast.h"
#include "rv/ships.h"
#include "rv/tuning.h"

namespace rvui {

static uint32_t Paint(const rv::Company &c) { return 0x102030u * c.id; }

static void TestWash(const World &w, uint8_t company, Vec2 middle)
{
	double slowest = 0;
	size_t most = 0;
	int bad = 0;
	Vec2 sea = middle;
	double near = 1e9;
	const ChartPtr chart = w.Fleet()->Water();
	for (int i = 0; i < int(chart->depth.size()); i++) if (chart->depth[size_t(i)] > 40) if (const double d = (chart->PointOf(i) - middle).Length(); d < near) { near = d; sea = chart->PointOf(i); }
	const Vec2 town = middle;
	/* The player has no line yet, but others do. */
	uint8_t earner = company;
	Vec2 line = middle;
	for (auto &[id, c] : w.Money()->companies) if (const Earnings earns = EarningsOf(w, id); !earns.edges.empty()) { earner = id; line = w.Net()->GetEdge(earns.edges.begin()->first)->line[0]; }
	for (int i = 1; i < int(Wash::COUNT); i++) for (double half : {500.0, 1000.0, 4000.0}) {
		const Vec2 middle = Wash(i) == Wash::Ships ? sea : Wash(i) == Wash::Profit ? line : town;
		const auto then = std::chrono::steady_clock::now();
		const Washed is = WashLand(w, Wash(i), middle, half, Wash(i) == Wash::Profit ? earner : company, Paint);
		const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - then).count();
		if (!OnlyLand(Wash(i))) slowest = std::max(slowest, ms); // These are made beside the frame.
		most = std::max(most, is.Points());
		size_t seen = is.stripes.size();
		for (uint32_t c : is.field.cells) seen += c != 0;
		std::printf("     %-14s %5.0f m: %4zu lines, %6zu seen, %.2f ms\n", SpecOf(Wash(i)).name, half, is.stripes.size(), seen, ms);
		Check(seen > 0, std::string(SpecOf(Wash(i)).name) + " shows something", double(seen));
		std::set<uint32_t> keys;
		for (const rv::MapKey &k : KeysOf(Wash(i))) keys.insert(k.rgb);
		auto known = [&](uint32_t rgb) { return Wash(i) == Wash::Owners || keys.contains(rgb & 0xffffff); };
		for (uint32_t c : is.field.cells) if (c && !known(c)) bad++;
		for (const Stripe &s : is.stripes) {
			if (!known(s.rgb) || s.line.size() < 2 || s.half <= 0) bad++;
			for (const rv::Vec3 &p : s.line) if (!std::isfinite(p.x + p.y + p.z)) bad++;
		}
	}
	Check(bad == 0, "each colour stands in the legend", bad);
	Check(slowest < 8, "the slowest took so many ms", slowest);
	Check(most < 400000, "at most so many points", double(most));
	/* A middle that moves less than a square gives the same squares. */
	const Washed a = WashLand(w, Wash::Slopes, middle, 1000, company, Paint), b = WashLand(w, Wash::Slopes, {middle.x + 0.01, middle.y}, 1000, company, Paint);
	Check(std::fmod(a.field.low.x - b.field.low.x, a.field.side) == 0, "squares keep their places", 0);
	double before = 0;
	for (double d = 50; d < 20000; d *= 1.1) { Check(WashHalf(d) >= before && WashHalf(d) <= WASH_WIDEST, "wider from farther away", WashHalf(d)); before = WashHalf(d); if (failures) break; }
	Check(WashLand(w, Wash::None, middle, 500, company, Paint).Points() == 0, "nothing for nothing", 0);
}

/** Lines of height lie where the land is that high, and where vehicles came from their depot is joined. */
static void TestLines(const World &w, Vec2 middle)
{
	const Washed high = WashGround(w.land, Wash::Heights, middle, 500);
	double off = 0;
	int uneven = 0;
	for (const Stripe &s : high.stripes) for (const rv::Vec3 &p : s.line) { off = std::max(off, std::abs(w.land.Height(p.x, p.y) - p.z)); uneven += std::abs(std::remainder(p.z, LineStep(500))) > 1e-6; }
	Check(uneven == 0, "a line keeps its height", uneven);
	Check(off < 3, "and lies on the land, metres off", off); // Between two points 8 m apart the land may bend, or somebody dug.
	size_t good = 0, all = 0;
	auto look = [&](uint32_t edge, uint8_t mine) {
		const Edge *e = w.Net()->GetEdge(edge);
		if (!e) return;
		const rv::Vec3 p = e->At(e->Length() / 2);
		if (e->InTunnel(e->Length() / 2)) return;
		all++;
		for (const Stripe &s : WashLand(w, Wash::Access, p.XY(), 500, mine, Paint).stripes) if (s.rgb == 0x3c9a4a && std::any_of(s.line.begin(), s.line.end(), [&](const rv::Vec3 &q) { return (q.XY() - p.XY()).Length() < 2.5 && std::abs(q.z - p.z) < 1; })) { good++; break; }
	};
	for (auto &[id, t] : w.Rail()->trains) if (t.company && !t.way.empty()) look(t.way.back().edge, t.company);
	for (auto &[id, v] : w.Roads()->vehicles) if (v.company && !v.way.empty() && v.way.front().type == rv::Strip::Type::Lane) look(v.way.front().lane.edge, v.company);
	std::printf("     %zu lines of height, %zu of %zu vehicles on ways from their depot\n", high.stripes.size(), good, all);
	Check(all > 0 && good == all, "where vehicles drive, their depots are joined", double(all - good));
}

/** The colours say the same as the rules. */
static void TestRoom(const World &w)
{
	const rv::Place place = w.Here();
	int same = 0, within = 0, near = 0, all = 0, sizes[5] = {};
	const LayoutPtr plan = w.Stops()->Plan();
	for (const rv::TownSpot &t : place.towns) for (int k = 0; k < 36; k++) {
		const double turn = k * 2.4, far = 150.0 * k;
		const Vec2 p = t.centre + Vec2{rv::Cos(turn), rv::Sin(turn)} * far;
		const int is = Quiet(w, p, 0).Largest(p);
		/* One colour stands for every direction of the runway, but a long airport hears louder lengthwise. */
		std::array<int, 6> rules{};
		for (size_t q = 0; q < rules.size(); q++) for (int size = 1; size <= 4; size++) {
			rv::FieldWish wish;
			wish.p = p; wish.dir = {rv::Cos(k * 1.7 + double(q) * PI / 6), rv::Sin(k * 1.7 + double(q) * PI / 6)}; wish.field.size = uint8_t(size);
			const rv::FieldGround g = rv::GroundFor(place, nullptr, wish);
			if (g.slab.line.empty() || !rv::TooLoud(place, *plan, g.slab, 0).empty()) break;
			rules[q] = size;
		}
		const auto [least, most] = std::minmax_element(rules.begin(), rules.end());
		all++; same += is == rules[0]; near += is >= *least - 1 && is <= *most + 1; within += is >= *least && is <= *most; sizes[is]++;
	}
	std::printf("     airports: %d places, %d the same as the rules, %d in one direction or another, %d at most one size away; sizes %d %d %d %d %d\n", all, same, within, near, sizes[0], sizes[1], sizes[2], sizes[3], sizes[4]);
	/* The colour knows no direction of the runway, so about one in four lies one size beside the rules for a certain direction, in every world. But nearly always it is right for some direction. */
	Check(same * 100 >= all * 70 && within * 100 >= all * 97 && near * 100 >= all * 99, "how large an airport may be", double(same) / all);
	int bad = 0;
	for (const rv::ShipModel &m : rv::ShipModels()) for (int depth = 0; depth < 256; depth++) for (int head = 0; head < 256; head++) {
		const bool fits = depth >= m.size.draught + rv::tune::KEEL_ROOM && head >= (m.size.height + rv::tune::MAST_ROOM + 4) / 5;
		if (ShipsAt(uint8_t(depth), uint8_t(head)) >= ShipClass(m.size) && !fits) bad++;
	}
	Check(bad == 0, "a ship fits where its colour says so", bad);
}

static void TestWindow(const World &w, uint8_t company)
{
	Ask ask;
	ask.window = Window::SeeThrough; ask.company = company;
	for (int i = 0; i < int(Wash::COUNT); i++) {
		auto taste = std::make_shared<Taste>();
		taste->wash = Wash(i);
		ask.taste = taste;
		const Sheet s = Make(w, ask);
		Show(s);
		int pressed = 0, spots = 0;
		for (const Part &p : s.parts) {
			for (const Button &b : p.buttons) if (b.id >= 40 && b.id < 40 + int(Wash::COUNT)) { pressed += b.pressed; if (!b.act.taste || b.act.taste->wash != Wash(b.id - 40)) pressed = 99; }
			for (const Row &r : p.rows) for (const Cell &c : r.cells) spots += c.rgb >= 0 || c.colour >= 0;
		}
		Check(pressed == (i ? 1 : 0), "one button is pressed", pressed);
		Check(i ? spots >= 3 : spots == 0, "a legend with colours", spots);
	}
}

} // namespace rvui

int main()
{
	using namespace rvui;
	auto w = Busy(3, 1);
	Vec2 middle;
	size_t most = 0;
	std::map<std::pair<int, int>, size_t> crowd;
	for (auto &[cell, list] : w->Cities()->buildings.Cells()) for (const BuildingPtr &b : *list) if (const size_t n = ++crowd[{int(b->p.x / 500), int(b->p.y / 500)}]; n > most) { most = n; middle = b->p.XY(); }
	const uint64_t before = w->Digest();
	TestWash(*w, 1, middle);
	TestLines(*w, middle);
	TestRoom(*w);
	TestWindow(*w, 1);
	Check(w->Digest() == before, "the world is the same");
	std::printf("%d failed\n", failures);
	return failures != 0;
}
