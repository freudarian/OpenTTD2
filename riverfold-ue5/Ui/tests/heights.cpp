// Riverfold: a world from a picture. The pictures are made by data/heights/make.py.
#include "rvui/files.h"
#include "rvui/heights.h"
#include "rvui/start.h"
#include <chrono>
#include <cstdio>
#include <cmath>
#include <fstream>
#include <thread>

namespace rvui {

using namespace rv;
namespace fs = std::filesystem;

static int bad = 0;
static void Check(bool good, const std::string &what, double value = 0) { std::printf("%s  %s (%.4g)\n", good ? "ok  " : "FAIL", what.c_str(), value); bad += !good; }
static void Parts(int n, const std::function<void(int)> &one)
{
	std::vector<std::thread> all;
	for (int t = 0; t < 4; t++) all.emplace_back([&, t] { for (int i = t; i < n; i += 4) one(i); });
	for (std::thread &t : all) t.join();
}
static std::string Read(const std::string &name) { std::string all; const std::string no = ReadFile(fs::path(DATA) / "heights" / (name + ".png"), all); Check(no.empty(), name + " is there " + no); return all; }
static uint32_t SumOf(const std::string &s, size_t from, size_t n) { uint32_t c = ~0u; for (size_t i = from; i < from + n; i++) { c ^= uint8_t(s[i]); for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ c >> 1 : c >> 1; } return ~c; }
static uint32_t Four(const std::string &s, size_t i) { return uint32_t(uint8_t(s[i])) << 24 | uint32_t(uint8_t(s[i + 1])) << 16 | uint32_t(uint8_t(s[i + 2])) << 8 | uint8_t(s[i + 3]); }
static void PutFour(std::string &s, size_t i, uint32_t v) { for (int k = 0; k < 4; k++) s[i + size_t(k)] = char(v >> (24 - 8 * k)); }
/** All sums right again, so that the damage comes further in. */
static void Mend(std::string &s) { for (size_t at = 8; at + 12 <= s.size();) { const size_t n = Four(s, at); if (n > s.size() - at - 12) return; PutFour(s, at + 8 + n, SumOf(s, at + 4, n + 4)); at += n + 12; } }

static void TestKinds()
{
	static constexpr int W = 48, H = 24;
	const struct { const char *name; double off; } KINDS[] = {{"grey16", .001}, {"stored16", .001}, {"colour16", .001}, {"grey8", .01}, {"alpha8", .01}, {"colour8", .01}, {"grey4", .08}, {"palette4", .08}, {"grey1", 1}};
	for (const auto &k : KINDS) {
		HeightPicture p;
		p.highest = 700;
		const std::string no = ReadHeights(Read(k.name), p);
		Check(no.empty() && p.width == W && p.height == H && p.grey.size() == size_t(W * H) && p.highest == 700 && p.turns == 0, std::string(k.name) + " is read " + no);
		if (!no.empty()) continue;
		double off = 0;
		for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) off = std::max(off, std::abs(p.grey[size_t(y * W + x)] / 65535.0 - (x < 4 ? 0 : (3 * x + 5 * y) / 256.0)));
		Check(off <= k.off, "  each point has its height", off);
		Check(p.sea_level > 0 && p.grey[2] < p.sea_level && p.grey[size_t(H * W - 1)] == 65535, "  black is sea, and the lightest is the top");
	}
	HeightPicture steps, fine;
	ReadHeights(Read("grey4"), steps); ReadHeights(Read("grey16"), fine);
	double most = 0;
	for (int y = 0; y < H; y++) for (int x = 6; x < W; x++) most = std::max(most, std::abs(double(steps.grey[size_t(y * W + x)]) - steps.grey[size_t(y * W + x - 1)]) / 65535);
	Check(most < .04, "few greys give slopes, no stairs of 0.067", most);
}

static void TestDamage()
{
	HeightPicture p;
	p.highest = 123;
	auto no = [&](const std::string &s) { return ReadHeights(s, p); };
	const std::string good = Read("grey8");
	Check(!no("").empty() && !no("text").empty() && !no(std::string(100, 'x')).empty(), "no picture: " + no("text"));
	Check(no(Read("interlaced")).find("interlaced") != std::string::npos, "interlaced: " + no(Read("interlaced")));
	auto sized = [&](uint32_t w, uint32_t h) { std::string s = good; PutFour(s, 16, w); PutFour(s, 20, h); Mend(s); return no(s); };
	Check(sized(8193, 24).find("too large") != std::string::npos && sized(0xFFFFFFFF, 0xFFFFFFFF).find("too large") != std::string::npos && sized(0, 24).find("small") != std::string::npos, "sizes are looked at first: " + sized(100000, 2));
	Check(!sized(8192, 8192).empty() && !sized(48, 25).empty(), "and a picture that ends too early: " + sized(48, 25));
	size_t refused = 0;
	for (size_t n = 0; n < good.size(); n++) refused += !no(good.substr(0, n)).empty();
	Check(refused == good.size(), "each shorter file is refused", double(refused));
	std::string one = good;
	one[60] = char(one[60] ^ 1);
	Check(!no(one).empty(), "a bit that fell over is seen");
	Check(p.highest == 123 && p.grey.empty(), "a refused picture changes nothing");
	/* Anything at all, with sums that are right. It must end, and never read or write beside its memory: also run with -fsanitize=address,undefined. */
	uint32_t dice = 7;
	auto roll = [&](size_t n) { dice = dice * 1664525u + 1013904223u; return size_t(dice >> 8) % n; };
	int read = 0, tried = 0;
	for (const char *name : {"grey8", "grey16", "colour16", "palette4", "grey1", "stored16"}) {
		const std::string whole = Read(name);
		for (int i = 0; i < 3000; i++, tried++) {
			std::string s = whole;
			for (size_t k = 1 + roll(4); k--;) s[8 + roll(s.size() - 8)] = char(roll(256));
			Mend(s);
			HeightPicture q;
			if (no(s).empty() && ReadHeights(s, q).empty()) { read++; MapChoices m; m.picture = std::make_shared<const HeightPicture>(q); if (!m.Problem().empty()) { Check(false, "what is read can be used: " + m.Problem()); return; } }
		}
	}
	Check(read > 0 && read < tried, "damaged pictures, of 18000 still a picture", read);
}

static void TestWorld()
{
	/* Lying, standing, and on a large map. */
	auto shape = [](int w, int h, int32_t wide, int32_t deep) { MapChoices m; m.width = wide; m.depth = deep; HeightPicture p; p.width = w; p.height = h; p.grey.assign(size_t(w * h), 9); UseHeights(m, p); return std::pair(m.width, m.depth); };
	Check(shape(48, 24, 8, 8) == std::pair(8, 4) && shape(20, 80, 2, 16) == std::pair(4, 16) && shape(100, 90, 8, 4) == std::pair(8, 8) && shape(1024, 16, 8, 8) == std::pair(8, 2), "the map gets the shape of the picture");
	Shelf shelf;
	shelf.map.width = shelf.map.depth = 4;
	Ask ask;
	ask.window = Window::NewGame;
	auto button = [&](int32_t id) { const Sheet s = Make(shelf, ask); for (const Part &p : s.parts) for (const Button &b : p.buttons) if (b.id == id) return b; return Button(); };
	auto give = [&](const std::string &text) { Given g; g.text = text; return button(6).Do(g); };
	const Act wrong = give("text");
	Check(!wrong.map && wrong.run && wrong.run() == "This is not a PNG picture.", "the window says what is wrong");
	Check(button(7).id == 0, "nothing to take away yet");
	const Act act = give(Read("grey16"));
	Check(act.map && act.map->picture && act.map->width == 4 && act.map->depth == 2, "the window takes a picture");
	if (!act.map) return;
	shelf.map = *act.map;
	const uint64_t before = KeyOf(shelf.map);
	auto row = [&](uint64_t key) { Ask at = ask; for (at.tab = 1; at.tab < 5; at.tab++) { const Sheet s = Make(shelf, at); for (const Part &p : s.parts) for (const Row &r : p.rows) if (r.key == key && !r.buttons.empty()) return r; } return Row(); };
	Check(row(230).key == 230 && row(232).key == 232 && !row(202).buttons.empty() && !row(202).buttons[0].enabled && row(206).key, "its choices are there, and those of the made land wait");
	Given one;
	one.number = 1;
	const Act turned = row(232).buttons[0].Do(one);
	Check(turned.map && turned.map->picture->turns == 1 && turned.map->width == 2 && turned.map->depth == 4 && shelf.map.picture->turns == 0, "a quarter turn turns the map too");
	one.number = 6;
	const Act high = row(230).buttons[0].Do(one);
	Check(high.map && high.map->picture->highest == 600 && KeyOf(*high.map) != before, "the highest place");
	const auto then = std::chrono::steady_clock::now();
	const auto sketch = DrawSketch(shelf.map, Parts);
	Check(sketch && sketch->highest > 330 && sketch->highest < 420 && sketch->water > .04 && sketch->water < .2, "the small map, with mountains and sea", sketch ? sketch->highest : 0);
	std::printf("     %.2f s, water %.2f, %d towns\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - then).count(), sketch ? sketch->water : 0, sketch ? sketch->towns : 0);
	const auto plan = MapPlan::Make(shelf.map, Parts);
	/* Light is at the right and below: the east and the south. East is where x is small. */
	Check(plan && plan->Height(-1700, -850) > plan->Height(1000, 850) + 150 && plan->Height(1950, 0) < 0, "east is at the right, and the south below", plan ? plan->Height(-1700, -850) : 0);
	/* Real towns beside it. */
	auto list = [&](const std::string &text) { Given g; g.text = text; return button(15).Do(g); };
	auto refused = [&](const std::string &text) { const Act a = list(text); return !a.map && a.run ? a.run() : std::string(); };
	Check(refused("One, 10, 10, 200\nTwo, 5\n").starts_with("Line 2 ") && refused("# nothing").starts_with("There are no") && refused("Far, 120, 5").starts_with("Far lies outside") && refused("Ja\xE9n, 5, 5").find("UTF-8") != std::string::npos, "a list that is wrong: " + refused("One, 10, 10, 200\nTwo, 5\n"));
	const Act real = list("\xEF\xBB\xBFsize, 400, 200\r\n# Towns\r\nRight, 300, 60, 3000\r\nLow, 320, 160\r\nWet, 1, 100, 200\r\n");
	Check(real.map && real.map->town_wishes.size() == 3 && real.map->towns == Amount::None, "real towns");
	if (real.map) {
		shelf.map = *real.map;
		const TownWish right = shelf.map.town_wishes[0], low = shelf.map.town_wishes[1];
		Check(right.x == -1000 && right.y == 400 && low.people == 500, "at their places", right.x);
		const auto drawn = DrawSketch(shelf.map, Parts);
		Check(drawn && drawn->towns + drawn->missed == 3 && drawn->towns >= 1, "on the map: " + (drawn ? drawn->missing : ""), drawn ? drawn->towns : 0);
		/* Under the same ground after each quarter, and on a larger map. */
		const double lies = plan->Height(right.x, right.y);
		double worst = 0;
		for (int i = 1; i <= 4; i++) {
			one.number = i % 4;
			shelf.map = *row(232).buttons[0].Do(one).map;
			const TownWish &t = shelf.map.town_wishes[0];
			const auto other = MapPlan::Make(shelf.map, Parts);
			worst = std::max(worst, std::abs(other->Height(t.x, t.y) - lies));
		}
		Check(worst < 12 && shelf.map.town_wishes[0].x == right.x && shelf.map.town_wishes[0].y == right.y, "they turn with the picture", worst);
		one.number = 2; shelf.map = *row(200).buttons[0].Do(one).map;
		Check(shelf.map.width == 8 && shelf.map.town_wishes[0].x == 2 * right.x && shelf.map.town_wishes[0].y == right.y, "and grow with the map");
		const Act without = button(16).Do({});
		Check(without.map && without.map->town_wishes.empty() && without.map->towns == MapChoices().towns && without.map->picture, "without the list again");
	}
	const Act back = button(7).Do({});
	Check(back.map && !back.map->picture, "and without the picture again");
}

static void TestFiles()
{
	const fs::path dir = fs::temp_directory_path() / "rv-files";
	fs::remove_all(dir);
	Check(FilesIn(dir, "png").empty() && WithFiles({}, {}).options.empty(), "no folder, no files");
	fs::create_directories(dir / "folder.png");
	for (const char *name : {"b.png", "A.PNG", "Zoë.png", "text.txt", ".png", "x.png.exe"}) std::ofstream(dir / name) << name;
	fs::last_write_time(dir / "b.png", fs::file_time_type::clock::now() + std::chrono::hours(1));
	const auto all = FilesIn(dir, "png");
	Input in;
	in.need = Need::File; in.text = "png";
	in = WithFiles(in, all);
	Check(in.options.size() == 3 && in.options[0].text == "b.png" && in.options[0].enabled, "three pictures, the newest first", double(in.options.size()));
	std::string text;
	Check(FilesIn(dir, "txt").size() == 1 && ReadFile(all[0], text).empty() && text == "b.png" && !ReadFile(dir / "gone.png", text).empty() && text == "b.png", "one is read");
	for (int i = 0; i < 60; i++) std::ofstream(dir / ("many" + std::to_string(i) + ".png")) << i;
	Check(FilesIn(dir, "png").size() == FILES_SHOWN, "not more than fit");
	fs::remove_all(dir);
}

} // namespace rvui

int main(int argc, char **argv)
{
	using namespace rvui;
	const std::string part = argc > 1 ? argv[1] : "";
	if (part.empty() || part == "kinds") TestKinds();
	if (part.empty() || part == "damage") TestDamage();
	if (part.empty() || part == "world") TestWorld();
	if (part.empty() || part == "files") TestFiles();
	std::printf("%d failed\n", bad);
	return bad ? 1 : 0;
}
