// Riverfold: tests of the windows for vehicles.
#include "look.h"
#include "rvui/vehicles.h"

namespace rvui {

/** The company with the most vehicles of a kind. */
static uint8_t Largest(const World &w, Kind kind)
{
	std::map<uint8_t, int> many;
	auto count = [&](Kind k, const auto &all) { if (kind == Kind::All || kind == k) for (auto &[id, u] : all) many[u.company]++; };
	count(Kind::Train, w.Rail()->trains); count(Kind::Road, w.Roads()->vehicles); count(Kind::Ship, w.Fleet()->ships); count(Kind::Plane, w.Air()->planes);
	uint8_t best = 1;
	for (auto &[c, n] : many) if (n > many[best]) best = c;
	return best;
}
static Ask For(const World &w, Window window, Kind kind) { Ask a; a.window = window; a.kind = uint8_t(kind); a.company = a.player = Largest(w, kind); return a; }

static void TestLook()
{
	auto w = Busy(3);
	for (Kind k : {Kind::All, Kind::Train, Kind::Road, Kind::Ship, Kind::Plane}) {
		Ask a = For(*w, Window::Fleet, k);
		a.count = 6;
		const Sheet s = Make(*w, a);
		Show(s); Keep(s, "fleet" + std::to_string(int(k)));
		const std::string bad = Wrong(s, a);
		Check(bad.empty(), "the list of vehicles " + std::to_string(int(k)) + " " + bad);
	}
}

} // namespace rvui

int main(int count, char **args)
{
	const std::string part = count > 1 ? args[1] : "";
	if (part.empty() || part == "look") rvui::TestLook();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
