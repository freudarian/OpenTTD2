// Riverfold: checks of "What is here?" and of the map window.
// survey_test runs all. With RV_MAP=FILE it writes the maps as pictures: FILE0.ppm and so on.
#include "common.h"
#include "rv/survey.h"

int main()
{
	MapChoices c;
	c.seed = 29; c.width = c.depth = 8;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::Unlimited] = 1;
	g.settings[Setting::Rivals] = 0;
	g.settings[Setting::FirstYear] = 1960;
	World w(g, Threads);
	w.Do({0, EconomyCommand{StartCompany{}}, 0}, Threads);
	const uint8_t other = w.Money()->companies.rbegin()->first;
	const TownData *town = nullptr;
	for (auto &[id, t] : w.Cities()->list) if (!town || t.people > town->people) town = &t;
	/* Stops of two companies. */
	Vec2 stop;
	int stops = 0;
	for (const EdgePtr &e : w.Net()->edges) {
		if (!e || e->kind != Kind::Road || e->Length() < 60 || stops > 7) continue;
		const Vec2 p = e->path.At(e->Length() / 2);
		if ((p - town->Centre()).Length() > 900) continue;
		StationDraft d; d.kind = StopKind::Bus; d.ax = Mm(p.x); d.ay = Mm(p.y); d.join = JOIN_NONE;
		const uint8_t who = stops % 3 == 2 ? other : 1;
		if (w.Do({who, BuildStation{d}, who}, Threads).ok) { if (!stops++) stop = p; }
	}
	Check(stops > 3, "stops in a town", stops);
	for (int i = 0; i < 1500; i++) w.Step();
	const uint64_t before = w.Digest();

	auto tell = [&](const std::string &what, Vec2 p, uint8_t who = 1) {
		const std::vector<Fact> all = WhatIsHere(w, p, who);
		std::printf("  %s\n", what.c_str());
		for (const Fact &f : all) std::printf("    %d %s\n", int(f.about), f.text.c_str());
		return all;
	};
	auto has = [](const std::vector<Fact> &all, Fact::About about, const std::string &text = "") { for (const Fact &f : all) if (f.about == about && f.text.find(text) != std::string::npos) return true; return false; };
	using About = Fact::About;
	Check(has(tell("a stop", stop), About::Owner, "yours") && has(WhatIsHere(w, stop, other), About::Owner, "belongs to"), "a stop has an owner");
	const BuildingPtr house = w.Cities()->buildings.Near(town->Centre() - Vec2{150, 150}, town->Centre() + Vec2{150, 150}).at(0);
	const std::vector<Fact> home = tell("a house", house->p.XY());
	std::string problem;
	const int64_t price = RemovalPrice(w, house->p.XY(), 1, problem);
	Check(has(home, About::Thing, std::string(SpecOf(house->kind).name).substr(1)) && has(home, About::Town) && price > 0 && problem.empty(), "a house and what it costs to pull down", double(price) / 100);
	Check(has(tell("an industry", w.Money()->Sites()->at(0)->Middle()), About::Work), "an industry says how it does");
	Vec2 wild{};
	for (double x = -3500; x < 3500 && !wild.x; x += 97) if (const double z = w.land.Height(x, 1200); z > 5 && w.Net()->Near(x - 100, 1100, x + 100, 1300).empty() && w.Cities()->buildings.Near({x - 100, 1100}, {x + 100, 1300}).empty()) wild = {x, 1200};
	const std::vector<Fact> land = tell("open land", wild);
	Check(!has(land, About::Thing) && has(land, About::Height) && !has(land, About::Price), "open land");
	Check(WhatIsHere(w, {90000, 0}, 1).empty(), "nothing beyond the map");
	Check(w.Digest() == before, "looking changes nothing");
	/* The price is what it costs. */
	for (auto &[id, t] : w.Cities()->list) w.Service()->Judge(id, 1, 900);
	const Result r = w.Do({1, Remove{Mm(house->p.x), Mm(house->p.y)}}, Threads);
	Check(r.ok && r.cost == price, "the price is right " + r.message, double(r.cost) / 100);
	w.Do({1, Undo{}}, Threads);
	for (auto &[id, t] : w.Cities()->list) w.Service()->Judge(id, 1, -900);

	const Vec2 half = w.Map()->Half();
	/* Lighthouses and transmitters. */
	size_t named = 0, drawn = 0;
	for (const Landmark &l : w.Map()->Landmarks()) {
		const std::vector<Fact> facts = WhatIsHere(w, l.p, 1);
		named += !facts.empty() && facts[0].text == l.name && facts[1].about != Fact::About::Owner;
		const std::vector<uint32_t> map = DrawMap(w, MapView::Network, l.p - Vec2{500, 500}, l.p + Vec2{500, 500}, 101, 101, 1);
		const uint32_t ink = map[50 * 101 + 50];
		for (const MapKey &k : KeysOf(MapView::Network)) drawn += k.rgb == ink && k.name == std::string(l.kind == LandmarkKind::Lighthouse ? "Lighthouses" : "Transmitters");
	}
	Check(!w.Map()->Landmarks().empty() && named == w.Map()->Landmarks().size() && drawn == named, "lighthouses and transmitters have a name and a place on the map", double(named));
	const std::map<uint8_t, uint32_t> colours{{1, 0x2255cc}, {other, 0xcc2255}};
	for (int v = 0; v < int(MapView::COUNT); v++) for (int close = 0; close < 2; close++) {
		const Vec2 low = close ? town->Centre() - Vec2{700, 700} : half * -1, high = close ? town->Centre() + Vec2{700, 700} : half;
		const double t = Now();
		const std::vector<uint32_t> map = DrawMap(w, MapView(v), low, high, 1024, 1024, 1, colours);
		const double ms = Now() - t;
		std::set<uint32_t> seen(map.begin(), map.end());
		bool known = true;
		if (MapView(v) != MapView::Owners && MapView(v) != MapView::Towns) for (const MapKey &k : KeysOf(MapView(v))) known &= k.rgb >> 24 == 255;
		Check(seen.size() > 2 && known && ms < 400, "map " + std::to_string(v) + (close ? " of a town" : " of everything") + ", colours " + std::to_string(seen.size()), ms);
		if (const char *file = std::getenv("RV_MAP")) if (std::FILE *f = std::fopen((file + std::to_string(v * 2 + close) + ".ppm").c_str(), "wb")) {
			const std::vector<uint8_t> land = w.Map()->Picture(low, high, 1024, 1024, Threads, false);
			std::fprintf(f, "P6 1024 1024 255\n");
			for (size_t i = 0; i < map.size(); i++) for (int k = 0; k < 3; k++) { const uint32_t a = map[i] >> 24; std::fputc(int((((map[i] >> (16 - 8 * k)) & 255) * a + land[i * 3 + size_t(k)] * (255 - a)) / 255), f); }
			std::fclose(f);
		}
	}
	Check(DrawMap(w, MapView::Network, half, half * -1, 10, 10, 1).size() == 100 && DrawMap(w, MapView::Network, half * -1, half, 0, 10, 1).empty(), "strange sizes do no harm");
	std::printf("%d failed\n", failures);
	return failures != 0;
}
