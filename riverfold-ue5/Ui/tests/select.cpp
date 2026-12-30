// What lies under the mouse, and vehicles in a box.
#include "look.h"
#include "rvui/select.h"
#include "rvui/vehicles.h"
#include "rv/airfield.h"
#include "rv/harbour.h"

namespace rvui {

static void TestPoint(const World &w, uint8_t company)
{
	Ask ask;
	ask.company = company; ask.taste = std::make_shared<Taste>();
	int asked = 0, named = 0, bad = 0;
	std::map<int, int> windows;
	double slowest = 0;
	auto at = [&](Vec2 p, double reach, Window want, uint32_t about) {
		const auto then = std::chrono::steady_clock::now();
		const Pointed to = PointAt(w, ask, p, reach);
		double took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - then).count();
		/* Other programs may have had the processor meanwhile. */
		for (int n = 0; n < 5 && took > 4; n++) { const auto again = std::chrono::steady_clock::now(); PointAt(w, ask, p, reach); took = std::min(took, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - again).count()); }
		slowest = std::max(slowest, took);
		asked++;
		if (!to) { if (want != Window::None && bad++ < 5) std::printf("     nothing at %.0f %.0f, but window %d\n", p.x, p.y, int(want)); return; }
		named++;
		for (const Mark &m : to.marks) for (const Vec3 &q : m.points) if (!std::isfinite(q.x + q.y + q.z) || (q.XY() - p).Length() > 3000) { if (bad++ < 5) std::printf("     %s: a mark %.0f m away\n", to.name.c_str(), (q.XY() - p).Length()); break; }
		if (to.marks.empty() || !std::isfinite(to.p.x + to.p.y)) { if (bad++ < 5) std::printf("     %s has no outline\n", to.name.c_str()); }
		if (to.opens) {
			windows[int(to.opens->window)]++;
			if (named % 11 == 0 || windows[int(to.opens->window)] < 20) if (const Sheet s = Make(w, *to.opens); s.gone) { if (bad++ < 5) std::printf("     %s opens nothing\n", to.name.c_str()); }
		} else if (!to.company) { if (bad++ < 5) std::printf("     %s of nobody opens nothing\n", to.name.c_str()); }
		const Preview words = Words(to, ask, w);
		if (!words.shown || words.what.empty()) bad++;
		/* A depot, a hangar or a stop can lie on something larger. */
		if (want != Window::None && to.opens && to.opens->window == want && about && to.opens->about != about) windows[-1]++;
	};
	for (auto &[id, s] : w.Stops()->Plan()->slabs) at(s.At(s.Length() / 2).XY(), 0, Window::Station, s.station);
	for (auto &[id, b] : w.Stops()->Plan()->berths) if (b.kind != StopKind::Rail && !b.line.empty()) at(b.line[b.line.size() / 2], 3, Window::Station, b.station);
	for (auto &[id, d] : w.Rail()->Plan()->depots) at(d.p.XY(), 0, Window::Shed, id);
	for (auto &[id, y] : w.Roads()->Plan()->yards) at(y.p.XY(), 0, Window::Shed, id);
	for (auto &[id, y] : w.Fleet()->Harbour()->yards) at(y.p, 0, Window::Shed, id);
	for (const SitePtr &s : *w.Money()->Sites()) at(s->Middle(), 0, Window::Industry, s->id);
	int n = 0;
	for (const BuildingPtr &b : w.Cities()->buildings.Near(w.Map()->Half() * -1, w.Map()->Half())) if (n++ % 5 == 0) at(b->p.XY(), 0, Window::Building, b->id);
	Random r{5};
	const Vec2 half = w.Map()->Half();
	for (int i = 0; i < 4000; i++) at({(r.Below(2000) / 1000.0 - 1) * half.x * 1.1, (r.Below(2000) / 1000.0 - 1) * half.y * 1.1}, r.Below(60), Window::None, 0);
	std::printf("     company %d: %d places, %d with something, windows:", int(company), asked, named);
	for (auto [window, times] : windows) std::printf(" %d x%d", window, times);
	std::printf("\n");
	Check(!bad && named > 100, "what lies under the mouse, and its window", named);
	Check(slowest < 5, "quick enough, in thousandths of a second", slowest);
}

static void TestBox(const World &w, uint8_t company)
{
	Ask ask;
	ask.company = company; ask.taste = std::make_shared<Taste>();
	const std::vector<uint64_t> all = InBox(w, ask, [](Vec3) { return true; }), none = InBox(w, ask, [](Vec3) { return false; });
	int bad = 0;
	for (uint64_t key : all) { const Pointed to = PointAtVehicle(w, ask, KindOf(key), IdOf(key)); if (!to || !to.opens || to.company || Make(w, *to.opens).gone) bad++; }
	const double middle = w.Map()->Half().x * 0;
	const std::vector<uint64_t> left = InBox(w, ask, [&](Vec3 p) { return p.x < middle; }), right = InBox(w, ask, [&](Vec3 p) { return p.x >= middle; });
	Check(!bad && none.empty() && left.size() + right.size() == all.size(), "vehicles in a box", double(all.size()));
	if (all.size() < 2) return;
	const Ask list = ListOf(ask, all);
	Check(list.window == Window::Fleet && list.picked.size() == all.size() && !Make(w, list).gone, "their list opens with all of them chosen", double(list.picked.size()));
	const Ask more = ListOf(ask, {all[0]}, nullptr), added = ListOf(ask, {all[1]}, &more), less = ListOf(ask, {all[0]}, &added, true), same = ListOf(ask, {all[1]}, &added);
	Check(more.picked.size() == 1 && added.picked.size() == 2 && less.picked == std::vector<uint64_t>{all[1]} && same.picked == added.picked, "a click with a held key adds one, or takes it away");
	/* Every one that is chosen stands in the list that opens. */
	int seen = 0;
	const Sheet s = Make(w, more);
	for (const Part &p : s.parts) for (const Row &r : p.rows) seen += r.picked;
	Check(seen >= 1, "the list shows which one", seen);
}

} // namespace rvui

int main()
{
	std::setvbuf(stdout, nullptr, _IONBF, 0); // Not _IOLBF: with size 0 Windows ends the program.
	const auto w = rvui::Busy(3);
	const uint64_t before = w->Digest();
	std::map<uint8_t, int> have;
	for (auto &[id, v] : w->Roads()->vehicles) have[v.company]++;
	uint8_t most = 1;
	for (auto [c, n] : have) if (n > have[most]) most = c;
	rvui::TestPoint(*w, most); rvui::TestPoint(*w, 1);
	for (auto &[id, c] : w->Money()->companies) rvui::TestBox(*w, id);
	Check(w->Digest() == before, "the world is the same");
	std::printf("%d failed\n", failures);
	return failures != 0;
}
