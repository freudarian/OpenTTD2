// Riverfold: checks of the map window. With RV_MAP=FOLDER it writes each view as a picture.
#include "look.h"
#include "rvui/map.h"

namespace rvui {

static void Write(const MapWindow &m, const World &w, const std::string &name)
{
	const MapPicture &land = m.Land(), &over = m.Over();
	std::vector<uint8_t> rgb;
	for (size_t i = 0; i < land.pixels.size(); i++) {
		const uint32_t a = land.pixels[i], b = i < over.pixels.size() ? over.pixels[i] : 0, part = b >> 24;
		for (int s : {16, 8, 0}) rgb.push_back(uint8_t(((a >> s & 255) * (255 - part) + (b >> s & 255) * part) / 255));
	}
	for (const MapMark &d : m.Marks(w)) for (int j = -1; j < 2; j++) for (int i = -1; i < 2; i++) {
		const int x = int(d.x) + i, y = int(d.y) + j;
		if (x >= 0 && y >= 0 && x < land.width && y < land.height) for (int k = 0; k < 3; k++) rgb[size_t(y * land.width + x) * 3 + size_t(k)] = uint8_t(d.colour >> (16 - 8 * k));
	}
	if (FILE *f = std::fopen(name.c_str(), "wb")) { std::fprintf(f, "P6 %d %d 255\n", land.width, land.height); std::fwrite(rgb.data(), 1, rgb.size(), f); std::fclose(f); }
}

static void TestMap()
{
	const auto world = Busy(3);
	World &w = *world;
	const uint64_t before = w.Digest();
	MapWindow m([](const Company &k) { const uint32_t paints[] = {0xD2503C, 0x3C78D2, 0x3CA050, 0xE0B040}; return paints[k.id % 4]; });
	Ask ask;
	ask.window = Window::Map;
	m.Take(ask);
	m.Resize(700, 500);
	double longest = 0;
	auto rest = [&] { for (int i = 0; i < 120; i++) { const double t = Now(); m.Update(w, 1 / 30.0, Threads); longest = std::max(longest, Now() - t); } };
	rest();
	Check(m.Land().pixels.size() == 350000 && m.Over().pixels.size() == 350000, "two pictures");
	double x, y;
	m.PixelOf({-4000, 4000}, x, y);
	Check(x >= 0 && y >= 0 && m.Land().pixels[0] == 0, "the whole region, and nothing beside it");
	const char *folder = std::getenv("RV_MAP");
	const Sheet first = Make(w, ask);
	Check(first.parts.at(0).buttons.size() == size_t(MapView::COUNT), "a button for each view");
	for (const Button &b : first.parts[0].buttons) {
		const uint32_t old = m.Over().number;
		ask = *b.Do().go;
		m.Take(ask);
		rest();
		size_t drawn = 0;
		for (uint32_t p : m.Over().pixels) drawn += p >> 24 != 0;
		const Sheet s = Make(w, ask);
		const std::string bad = Wrong(s, ask);
		Check(m.Over().number != old && drawn > 0 && s.parts.at(1).rows.size() > 3 && bad.empty(), b.text + ", pixels " + bad, double(drawn));
		Keep(s, "map-" + b.text);
		if (folder) Write(m, w, std::string(folder) + "/" + b.text + ".ppm");
		/* The same for who is colour-blind. Whatever stands in the legend has its meaning in words, both ways. */
		const std::vector<uint32_t> usual = m.Over().pixels;
		auto silent = [&] {
			int none = 0, said = 0;
			for (int i = 0; i < 700; i += 7) for (int j = 0; j < 500; j += 7) for (const rv::MapKey &k : rv::KeysOf(m.View())) if (const uint32_t c = usual[size_t(j * 700 + i)]; c >> 24 && !((c ^ k.rgb) & 0xffffff)) {
				const MapHit hit = m.At(w, i + .5, j + .5);
				if (hit.what == MapHit::What::Land) (hit.means == k.name ? said : none)++;
			}
			return none ? -none : said;
		};
		const int words = silent();
		auto taste = std::make_shared<Taste>();
		taste->clear = true;
		ask.taste = taste;
		m.Take(ask);
		rest();
		size_t other = 0;
		for (size_t i = 0; i < usual.size(); i++) { other += usual[i] != m.Over().pixels[i]; }
		Check(words == silent() && words >= (m.View() == MapView::Owners || m.View() == MapView::Industries ? 0 : 1), b.text + ": every colour says what it means", words);
		if (b.id != 1 + int32_t(MapView::Flows) && b.id != 1 + int32_t(MapView::Profit)) Check(other > 0, b.text + ", with clear colours", double(other));
		if (folder) Write(m, w, std::string(folder) + "/" + b.text + "-clear.ppm");
		ask.taste.reset();
		m.Take(ask);
	}
	std::printf("  the longest frame took %.1f ms\n", longest);
	ask.tab = int32_t(MapView::Owners);
	Show(Make(w, ask));
	Check(Make(w, ask).parts[1].rows.size() == w.Money()->companies.size() + 2, "the legend of owners names the companies");
	/* Switches in the legend. */
	for (MapView v : {MapView::Industries, MapView::Flows, MapView::Owners}) {
		ask = Ask{}; ask.window = Window::Map; ask.tab = int32_t(v);
		m.Take(ask); rest();
		const std::vector<uint32_t> all = m.Over().pixels;
		const Sheet s = Make(w, ask);
		const Row *row = nullptr;
		for (const Part &p : s.parts) for (const Row &r : p.rows) if (r.act && r.picked && (!row || v == MapView::Owners)) row = &r;
		Check(row != nullptr, "a switch in the legend");
		if (!row) continue;
		const size_t dots = m.Marks(w).size();
		ask = *row->act->go;
		m.Take(ask); rest();
		const std::vector<uint32_t> less = m.Over().pixels;
		Check(less != all && (v != MapView::Owners || m.Marks(w).size() < dots), "one is hidden", double(dots));
		const Sheet then = Make(w, ask);
		Check(Wrong(then, ask).empty(), "well-formed " + Wrong(then, ask));
		const Row *back = nullptr;
		for (const Part &p : then.parts) for (const Row &r : p.rows) if (r.key == row->key && r.act) back = &r;
		Check(back && !back->picked, "its row says so");
		if (back) { m.Take(*back->act->go); rest(); Check(m.Over().pixels == all, "and it comes back"); }
		Keep(then, "map-switch-" + std::to_string(int(v)));
	}
	{
		const TownData &t = w.Cities()->list.begin()->second;
		ask = Ask{}; ask.window = Window::Map; ask.tab = int32_t(MapView::Towns); ask.about = t.id;
		m.Take(ask); rest();
		double px, py;
		m.PixelOf(t.Centre(), px, py);
		Check(px > 0 && py > 0 && px < 700 && py < 500 && m.Metres() < 8, "the map goes to a town", m.Metres());
		m.Whole(w); m.Take(ask); m.Update(w, 0.1, Threads);
		Check(m.Metres() > 8, "only once");
		ask = Ask{}; ask.window = Window::Map; ask.tab = int32_t(MapView::Owners);
		m.Take(ask); m.Whole(w); rest();
	}
	/* The wheel holds the place under the mouse. */
	const TownData *town = nullptr;
	for (auto &[id, t] : w.Cities()->list) if (!town || t.people > town->people) town = &t;
	m.GoTo(town->Centre()); m.Zoom(2, 350, 250);
	m.PixelOf(town->Centre(), x, y);
	const Vec2 place = m.PlaceOf(x, y);
	for (int i = 0; i < 4; i++) m.Zoom(1, x, y);
	double x2, y2;
	m.PixelOf(place, x2, y2);
	Check(std::abs(x - x2) + std::abs(y - y2) < 1 || std::abs(place.x) > 3000 || std::abs(place.y) > 3000, "zooming holds the place under the mouse", std::abs(x - x2) + std::abs(y - y2));
	m.GoTo(town->Centre());
	m.PixelOf(town->Centre(), x2, y2);
	const MapHit hit = m.At(w, x2, y2);
	Check(!hit.name.empty() && hit.what != MapHit::What::Nothing, hit.name + ", " + hit.more);
	m.Drag(1e6, -1e6);
	rest();
	m.PixelOf({-4000, -4000}, x, y);
	Check(x > 0 && x < 700 && y > 0 && y < 500, "the map stops at the corner of the region");
	for (int i = 0; i < 100; i++) m.Zoom(1, 300, 300);
	Check(std::abs(m.Metres() - 0.5) < 1e-9, "not closer than half a metre", m.Metres());
	m.Whole(w);
	rest();
	/* Names do not cover each other. */
	const auto names = m.Names(w);
	int over = 0;
	for (size_t i = 0; i < names.size(); i++) for (size_t j = 0; j < i; j++) over += std::abs(names[i].y - names[j].y) < 16 && std::abs(names[i].x - names[j].x) < 7 * double(std::min(names[i].text.size(), names[j].text.size())) / 2;
	Check(!names.empty() && over == 0, "names do not cover each other", double(names.size()));
	/* Vehicles and their switches. */
	const size_t all = m.Marks(w).size();
	{ Ask own = ask.With(1, 1); own.company = m.Marks(w).at(0).company; m.Take(own); }
	const size_t mine = m.Marks(w).size();
	Check(mine < all && mine > 0, "only mine", double(mine));
	m.Take(ask.With(0, 63));
	Check(m.Marks(w).empty(), "all switched off");
	m.Take(ask);
	if (all) { const MapMark one = m.Marks(w)[0]; Check(m.At(w, one.x, one.y).what == MapHit::What::Vehicle, "a vehicle under the mouse: " + m.At(w, one.x, one.y).name); }
	Check(m.At(w, -5, 5).what == MapHit::What::Nothing && m.At(w, 1, 1).what == MapHit::What::Nothing, "nothing outside");
	/* The frame of the camera. */
	const Vec2 inside[4] = {{-500, 500}, {500, 500}, {300, -300}, {-300, -300}}, far[4] = {{-1e5, 1e5}, {1e5, 1e5}, {300, -300}, {-300, -300}}, away[4] = {{9e4, 9e4}, {9.1e4, 9e4}, {9.1e4, 9.1e4}, {9e4, 9.1e4}};
	Check(m.View(inside).size() == 4 && m.View(away).empty(), "the frame of the camera");
	bool good = true;
	for (const MapLine &l : m.View(far)) for (double v : {l.ax, l.bx}) good = good && v > -0.01 && v < 700.01;
	Check(good && !m.View(far).empty(), "is cut at the edge");
	double pixels = 0;
	const std::string ruler = m.Ruler(120, pixels);
	Check(pixels > 40 && pixels <= 120, "a scale of " + ruler, pixels);
	Taste miles;
	miles.style.units = Style::Units::Imperial;
	const std::string other = m.Ruler(120, pixels, &miles);
	Check(pixels > 40 && pixels <= 120 && (other.ends_with(" ft") || other.ends_with(" mi")), "or in miles: " + other, pixels);
	const ShipSize ship = ShipSize();
	m.ShowWater(&ship);
	rest();
	size_t wet = 0;
	for (uint32_t p : m.Over().pixels) wet += p >> 24 != 0;
	m.ShowWater(nullptr);
	rest();
	size_t after = 0;
	for (uint32_t p : m.Over().pixels) after += p >> 24 != 0;
	Check(wet > 3 * after, "the water for a ship, and back again", double(wet));
	Check(w.Digest() == before, "looking changes nothing");
}

} // namespace rvui

int main()
{
	rvui::TestMap();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
