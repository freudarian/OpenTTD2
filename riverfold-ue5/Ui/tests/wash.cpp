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

/** How far apart two colours are (CIE 1976), for usual eyes or one of the three common kinds of colour blindness at full strength: Machado, Oliveira and Fernandes 2009. */
static double Apart(uint32_t a, uint32_t b, int eyes)
{
	static constexpr double SEEN[4][3][3] = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
		{{.152286, 1.052583, -.204868}, {.114503, .786281, .099216}, {-.003882, -.048116, 1.051998}},
		{{.367322, .860646, -.227968}, {.280085, .672501, .047413}, {-.011820, .042940, .968881}},
		{{1.255528, -.076749, -.178779}, {-.078411, .930809, .147602}, {.004733, .691367, .303900}}};
	const auto lab = [&](uint32_t rgb) {
		double is[3], sees[3];
		for (int k = 0; k < 3; k++) { const double v = (rgb >> (16 - 8 * k) & 255) / 255.0; is[k] = v <= .04045 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4); }
		for (int k = 0; k < 3; k++) sees[k] = std::clamp(SEEN[eyes][k][0] * is[0] + SEEN[eyes][k][1] * is[1] + SEEN[eyes][k][2] * is[2], 0.0, 1.0);
		const auto f = [](double t) { return t > 216 / 24389.0 ? std::cbrt(t) : (24389 / 27.0 * t + 16) / 116; };
		const double x = f((.4124564 * sees[0] + .3575761 * sees[1] + .1804375 * sees[2]) / .95047), y = f(.2126729 * sees[0] + .7151522 * sees[1] + .0721750 * sees[2]), z = f((.0193339 * sees[0] + .1191920 * sees[1] + .9503041 * sees[2]) / 1.08883);
		return rv::Vec3{116 * y - 16, 500 * (x - y), 200 * (y - z)};
	};
	const rv::Vec3 p = lab(a), q = lab(b);
	return std::sqrt((p.x - q.x) * (p.x - q.x) + (p.y - q.y) * (p.y - q.y) + (p.z - q.z) * (p.z - q.z));
}

/** For who is colour-blind: the colours of one legend stay apart, and so do the patterns of a ladder when all colour is gone. */
static void TestClear()
{
	std::vector<std::vector<rv::MapKey>> all{rv::KeysOfWater()};
	for (int i = 0; i < int(rv::MapView::COUNT); i++) all.push_back(rv::KeysOf(rv::MapView(i)));
	for (int i = 0; i < int(Wash::COUNT); i++) all.push_back(KeysOf(Wash(i)));
	double least = 1e9, was = 1e9;
	std::string which;
	for (const auto &keys : all) for (size_t i = 0; i < keys.size(); i++) for (size_t k = 0; k < i; k++) for (int eyes = 0; eyes < 4; eyes++) {
		const double d = Apart(ClearAt(keys[i].rgb, 4, 1), ClearAt(keys[k].rgb, 4, 1), eyes);
		was = std::min(was, Apart(keys[i].rgb, keys[k].rgb, eyes));
		if (d < least) { least = d; which = std::string(keys[i].name) + " and " + keys[k].name + " for eyes " + std::to_string(eyes); }
	}
	Check(least > 15, "clear colours stay apart: " + which, least);
	Check(was < 5, "the usual ones don't, so the switch is needed", was);
	std::set<std::vector<bool>> patterns;
	for (const rv::MapKey &k : KeysOf(Wash::Speed)) { std::vector<bool> p; for (int y = 0; y < 24; y++) for (int x = 0; x < 24; x++) p.push_back(ClearAt(k.rgb, x, y) != ClearAt(k.rgb, 4, 1)); patterns.insert(p); }
	Check(patterns.size() == 5, "five steps, five patterns", double(patterns.size()));
	Check(ClearAt(0xb03c9a4a, 4, 1) >> 24 == 0xb0 && ClearAt(0xff123456, 1, 1) == 0xff123456, "as much of the land as before, and other colours stay");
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
	TestClear();
	TestWash(*w, 1, middle);
	TestLines(*w, middle);
	TestRoom(*w);
	TestWindow(*w, 1);
	Check(w->Digest() == before, "the world is the same");
	std::printf("%d failed\n", failures);
	return failures != 0;
}
