// Colours on the land: they lie where the roads and houses are, and cost little.
#include "look.h"
#include "rvui/camera.h"
#include "rvui/wash.h"

namespace rvui {

static uint32_t Paint(const rv::Company &c) { return 0x102030u * c.id; }

static void TestWash(const World &w, uint8_t company, Vec2 middle)
{
	double slowest = 0;
	size_t most = 0;
	int bad = 0;
	for (int i = 1; i < int(Wash::COUNT); i++) for (double half : {500.0, 1000.0, 4000.0}) {
		const auto then = std::chrono::steady_clock::now();
		const Washed is = WashLand(w, Wash(i), middle, half, company, Paint);
		const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - then).count();
		if (Wash(i) != Wash::Slopes) slowest = std::max(slowest, ms); // Slopes are made beside the frame.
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
	TestWindow(*w, 1);
	Check(w->Digest() == before, "the world is the same");
	std::printf("%d failed\n", failures);
	return failures != 0;
}
