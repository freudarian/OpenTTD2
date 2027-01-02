// Riverfold: the layout and the drawing of windows: clicks, questions, contrast, scrolling, strange texts, a full atlas, and the time it takes.
#include "look.h"
#include "rvui/bars.h"
#include "rvui/finds.h"
#include "rvui/game.h"
#include "rvui/opening.h"
#include "rv/language.h"
#include <chrono>
#include <fstream>
#include <set>
#include <sstream>

namespace rvui {

static Sheet Big()
{
	Sheet s;
	s.icon = "Train"; s.title = "All kinds of things"; s.company = 2; s.back = Ask{};
	Part tabs; tabs.kind = Part::Kind::Buttons;
	auto button = [](int32_t id, const char *icon, std::string text, Shape shape = Shape::Normal) { Button b; b.id = id; b.icon = icon; b.text = std::move(text); b.tip = "Tip " + std::to_string(id); b.shape = shape; b.act.next_song = true; return b; };
	for (int i = 0; i < 9; i++) { tabs.buttons.push_back(button(i + 1, "Bus", "Page " + std::to_string(i), Shape::Tab)); tabs.buttons.back().pressed = i == 2; }
	Part tools; tools.kind = Part::Kind::Buttons; tools.title = "Tools";
	for (int i = 0; i < 12; i++) { tools.buttons.push_back(button(20 + i, i % 2 ? "Money" : "", i % 3 ? "Tool " + std::to_string(i) : "", i == 4 ? Shape::Main : i == 5 ? Shape::Danger : Shape::Normal)); if (tools.buttons.back().text.empty()) tools.buttons.back().icon = "Undo"; }
	tools.buttons[1].enabled = false; tools.buttons[1].why = "No money."; tools.buttons[2].key = "Ctrl + Z";
	Button slide = button(40, "Sound", "Volume", Shape::Slider);
	slide.input.need = Need::Number; slide.input.least = 0; slide.input.most = 100; slide.input.step = 10; slide.input.number = 30;
	tools.buttons.push_back(slide);
	Button arrows = button(41, "Train", "Colour", Shape::Arrows);
	arrows.input.need = Need::Pick;
	for (int i = 0; i < 5; i++) { Option o; o.value = i * 7; o.text = "Choice " + std::to_string(i); o.now = i == 1; o.enabled = i != 2; if (!o.enabled) o.why = "Not now."; arrows.input.options.push_back(o); }
	tools.buttons.push_back(arrows);
	Part list; list.kind = Part::Kind::Table; list.total = 500; list.from = 100;
	list.columns.resize(3);
	list.columns[0].title = "Name"; list.columns[0].grows = true; list.columns[1].title = "Worth"; list.columns[1].right = true; list.columns[1].sorted = -1; list.columns[2].title = "Words";
	Act act; act.next_song = true;
	list.columns[1].act = act;
	for (int i = 0; i < 24; i++) {
		Row r;
		r.key = uint64_t(i) + 1; r.picked = i == 3; r.act = act;
		r.cells.resize(3);
		r.cells[0].text = i == 5 ? "\xC3\x84nna \xC5\x81\xC3\xB3" "d\xC5\xBA" : i == 6 ? "\xFF\xC3" "bad\xE2\x82" : i == 7 ? "\xE6\xB1\x9F\xE5\xB7\x9D" : i == 8 ? std::string(400, 'W') : "Vehicle " + std::to_string(i); r.cells[0].icon = "Bus"; r.cells[0].key = 77;
		r.cells[1].text = "$ 1,250,000"; r.cells[1].tone = i % 2 ? Tone::Good : Tone::Bad; r.cells[1].share = i / 24.0;
		r.cells[2].text = "Some words that are too long for one line in this place, and even for two"; r.cells[2].tone = Tone::Dim;
		r.buttons.push_back(button(1, "Place", "")); r.buttons.push_back(button(2, "Bin", "", Shape::Danger));
		list.rows.push_back(r);
	}
	s.parts = {tabs, tools, list};
	return s;
}

static void TestClicks()
{
	Atlas atlas;
	const Sheet s = Big();
	PageLook look;
	look.wide = 700; look.tall = 800;
	Page page = Lay(s, look, atlas);
	const std::string bad = Crooked(page, &s);
	if (!bad.empty()) std::printf("     %s\n", bad.c_str());
	Check(bad.empty(), "nothing lies over something else");
	Check(page.high <= 800 && page.most > 100, "a window that is too high can be scrolled", page.most);
	Check(page.hits[size_t(page.At(300, 15))].what == Hit::What::Title && page.hits[size_t(page.At(page.wide - 20, 20))].what == Hit::What::Close && page.hits[size_t(page.At(page.wide - 55, 20))].what == Hit::What::Back && page.At(-3, 5) < 0 && page.At(page.wide / 2, page.high + 9) < 0, "the title, the corner, and the land beside it");
	{
		/* Rolled up it is only its title, with the same width. The pin is only there when the game asks for it, and not in the way of the other two. */
		PageLook small = look;
		small.rolled = true;
		const Page only = Lay(s, small, atlas);
		int buttons = 0;
		for (const Hit &h : only.hits) buttons += h.what == Hit::What::Button || h.what == Hit::What::Act || h.what == Hit::What::Pan;
		Check(only.high < 60 && only.wide == page.wide && only.most == 0 && buttons == 0 && Crooked(only, nullptr).empty(), "a window that is rolled up is only its title", only.high);
		auto pins = [&](const PageLook &l) { int n = 0; for (const Hit &h : Lay(s, l, atlas).hits) n += h.what == Hit::What::Pin; return n; };
		small.rolled = false;
		const int without = pins(small);
		small.pins = true;
		Check(without == 0 && pins(small) == 1 && Crooked(Lay(s, small, atlas), &s).empty(), "a pin in the title");
	}
	/* The middle of each place answers with that place, or with a smaller one on it. */
	int wrong = 0, seen = 0;
	for (const double scroll : {0.0, page.most / 2, page.most}) {
		look.scroll = scroll;
		page = Lay(s, look, atlas);
		for (size_t i = 0; i < page.hits.size(); i++) {
			const Hit &h = page.hits[i];
			const double x = h.x + 2, y = h.y + h.h / 2 - (h.body ? page.scroll : 0);
			if (h.body && (y < page.top || y > page.bottom)) continue;
			const int at = page.At(x, y);
			seen++;
			if (at < int(i)) wrong++;
		}
	}
	Check(!wrong && seen > 100, "every place can be clicked, also after scrolling", seen);
	const Hit *slide = nullptr, *left = nullptr, *right = nullptr, *title = nullptr;
	look.scroll = 0;
	page = Lay(s, look, atlas);
	for (const Hit &h : page.hits) { if (h.what == Hit::What::Slide) slide = &h; if (h.button && h.button->id == 41) (left ? right : left) = &h; if (h.act && h.act == &*s.parts[2].columns[1].act) title = &h; }
	Check(slide && page.SlideTo(*slide, slide->x) == 0 && page.SlideTo(*slide, slide->x + slide->w) == 100 && page.SlideTo(*slide, slide->x + slide->w * .55) % 10 == 0, "a slider goes from the least to the most, in steps");
	Check(left && right && left->option == 0 && right->option == 3, "arrows go past a choice that is not possible");
	Check(title && title->row == ~uint64_t(0), "the title of a column sorts");
	Check(page.rows >= 5 && page.rows < 24, "it says how many rows fit", page.rows);
	/* Below the mouse something looks different, but nothing moves. */
	int moved = 0, same = 0;
	for (size_t i = 1; i < page.hits.size(); i += 3) {
		PageLook over = look;
		over.hover = int32_t(i);
		const Page other = Lay(s, over, atlas);
		if (other.hits.size() != page.hits.size() || other.high != page.high) moved++; else for (size_t k = 0; k < page.hits.size(); k++) moved += page.hits[k].x != other.hits[k].x || page.hits[k].y != other.hits[k].y;
		same++;
	}
	Check(!moved, "nothing moves below the mouse", same);
}

static void TestQuestions()
{
	Atlas atlas;
	Sheet s = Big();
	PageLook look;
	look.wide = 520; look.tall = 800;
	for (int n = 0; n < 6; n++) {
		Sheet small = s;
		if (n % 2) small.parts.resize(1);
		Button b = small.parts[0].buttons[0];
		b.input.question = "A question with quite a number of words, so that it needs more than one line to be asked?";
		b.input.need = n < 2 ? Need::Pick : n < 3 ? Need::Text : n < 4 ? Need::Number : n < 5 ? Need::Sure : Need::Key;
		if (b.input.need == Need::Pick) for (int i = 0; i < (n ? 30 : 5); i++) { Option o; o.value = i; o.text = "Station " + std::to_string(i); o.now = i == 2; o.colour = i % 16; b.input.options.push_back(o); }
		b.input.least = 0; b.input.most = 9; look.number = 9; look.typed = std::string(n == 2 ? 200 : 3, 'a'); look.asked = &b;
		const Page page = Lay(small, look, atlas);
		const std::string bad = Crooked(page, nullptr);
		if (!bad.empty()) std::printf("     %d: %s\n", n, bad.c_str());
		int gives = 0, off = 0, below = 0;
		for (const Hit &h : page.hits) if (h.what == Hit::What::Give) { gives++; off += !h.enabled; const int at = page.At(h.x + 3, h.y + 3); below += at < 0 || page.hits[size_t(at)].give != h.give; }
		/* While it asks, the window behind it does nothing. */
		int through = 0;
		for (double y = 60; y < page.high - 4; y += 11) for (double x = 8; x < page.wide; x += 17) { const int at = page.At(x, y); through += at >= 0 && page.hits[size_t(at)].layer < 2 && page.hits[size_t(at)].what != Hit::What::Pan; }
		Check(bad.empty() && gives >= (b.input.need == Need::Pick ? int(b.input.options.size()) + 1 : b.input.need == Need::Key ? 1 : 2) && !below && !through && (b.input.need != Need::Number || off == 1), "a question, and nothing behind it can be clicked", gives);
	}
}

/** The main menu in all its situations and both languages: every button is there once, can be clicked, and has its whole text. */
static void TestStart()
{
	Atlas atlas;
	rv::Language dutch;
	std::stringstream all; all << std::ifstream(DUTCH, std::ios::binary).rdbuf();
	std::vector<rv::Language::Problem> problems;
	Check(dutch.Read(all.str(), problems), "the Dutch language");
	for (int n = 0; n < 16; n++) {
		const int state = n % 4; // 0: for the first time, 1: with a saved game, 2: a game has begun, 3: in the game of somebody else.
		finds_on_web = n >= 8;
		StartMenu menu;
		menu.can_continue = state > 0; menu.can_go_back = state > 1; menu.guest = state == 3;
		if (state == 1) { menu.company = "Northam Railway and Shipping Company of the North"; menu.date = "28 september 1950"; }
		PageLook look;
		if (n & 4) look.say = [&](const std::string &text) { return dutch.Say(text); };
		look.tall = 0;
		const double least = StartPage(menu, look, atlas).high;
		look.tall = 700;
		Page page = StartPage(menu, look, atlas);
		std::set<Start> want = {Start::New, Start::Saves, Start::Together, Start::Tales, Start::Lessons, Start::Scores, Start::Medals, Start::Choices, Start::Languages, Start::Help, Start::Credits, Start::SaveAndQuit}, has;
		if (finds_on_web) want.insert(Start::Finds);
		if (state == 1) want.insert(Start::Continue);
		if (state > 1) want.insert({Start::Back, state == 2 ? Start::Quit : Start::Leave});
		std::string bad = Crooked(page, nullptr);
		const std::vector<Hit> hits = page.hits;
		for (const Hit &h : hits) if (h.what == Hit::What::Give) {
			if (!has.insert(Start(h.give)).second) bad = "twice: " + std::to_string(h.give);
			look.hover = page.At(h.x + h.w / 2, h.y + h.h / 2);
			if (look.hover < 0 || page.hits[size_t(look.hover)].give != h.give) bad = "covered: " + std::to_string(h.give);
			page = StartPage(menu, look, atlas);
			for (const Element &i : page.items) if (i.text.ends_with("...") && !i.text.starts_with("Northam")) bad = "cut: " + i.text;
			if (bad.empty()) bad = Crooked(page, nullptr);
		}
		if (!bad.empty()) std::printf("     %d: %s\n", n, bad.c_str());
		Check(bad.empty() && has == want && least <= 501 && page.high == 700, "the main menu has all its signs, and room with twice as large letters", double(has.size()));
	}
}

/** What everybody accepts once: whole in both languages, with its buttons, and on the screen with twice as large letters. */
static void TestTerms()
{
	Atlas atlas;
	rv::Language dutch;
	std::stringstream all; all << std::ifstream(DUTCH, std::ios::binary).rdbuf();
	std::vector<rv::Language::Problem> problems;
	dutch.Read(all.str(), problems);
	for (int n = 0; n < 2; n++) {
		PageLook look;
		if (n & 1) look.say = [&](const std::string &text) { return dutch.Say(text); };
		const Page page = TermsPage(look, atlas);
		std::set<Start> has;
		bool whole = page.items.front().h == page.high;
		for (const Hit &h : page.hits) { has.insert(Start(h.give)); whole &= h.what == Hit::What::Give && page.At(h.x + 5, h.y + 5) >= 0; }
		for (const Element &i : page.items) whole &= i.text.find("...") == std::string::npos;
		const std::string bad = Crooked(page, nullptr);
		if (!bad.empty()) std::printf("     %d: %s\n", n, bad.c_str());
		Check(bad.empty() && whole && page.high <= 500 && has == std::set<Start>{Start::Agree, Start::SaveAndQuit}, "the text that everybody accepts", page.high);
	}
}

/** Every work of others is named with its maker, licence and source, in every language as its maker wrote it, and the title and the cross stay in sight. */
static void TestCredits()
{
	Atlas atlas;
	rv::Language dutch;
	std::stringstream all; all << std::ifstream(DUTCH, std::ios::binary).rdbuf();
	std::vector<rv::Language::Problem> problems;
	dutch.Read(all.str(), problems);
	std::string seen, links;
	const Shelf none;
	for (int n = 0; n < 8; n++) {
		Ask ask;
		ask.window = Window::Credits; ask.tab = n / 2;
		const Sheet s = Make(none, ask);
		PageLook look;
		look.wide = WideOf(Window::Credits, s); look.tall = 540; // With twice as large letters.
		if (n & 1) look.say = [&](const std::string &text) { return dutch.Say(text); };
		const Page page = Lay(s, look, atlas);
		std::string bad = Crooked(page, &s);
		for (const Element &i : page.items) { if (i.text.find("...") != std::string::npos || i.text.find("](") != std::string::npos) bad = "cut: " + i.text; if (n & 1) seen += i.text + " "; }
		bool close = false;
		for (const Hit &h : page.hits) { close |= h.what == Hit::What::Close && !h.body && h.y >= 0 && h.y + h.h < 60; if (h.act && !h.act->web.empty()) links += h.act->web + "\n"; }
		if (!bad.empty()) std::printf("     %d: %s\n", n, bad.c_str());
		Check(!s.gone && bad.empty() && close && page.high <= 540, "a page of the credits", page.high);
		Shown(s, "credits-" + std::to_string(n / 2));
	}
	/* The wheel goes through the recordings when not all of them fit. */
	Ask few;
	few.window = Window::Credits; few.tab = 2; few.count = 9; few.from = 99;
	const Sheet end = Make(none, few);
	for (const Part &p : end.parts) if (p.kind == Part::Kind::Table) Check(p.rows.size() == 9 && p.from == p.total - 9 && end.from == p.from && p.total > 9, "the last recordings", p.from);
	std::ifstream in(CREDITS, std::ios::binary);
	int works = 0, lost = 0;
	auto squeezed = [](std::string t) { std::erase(t, ' '); return t; }; // A long title stands on two lines.
	const std::string words = squeezed(seen);
	for (std::string line; std::getline(in, line);) {
		if (line.find("[CC BY") == std::string::npos) continue;
		std::vector<std::string> cells;
		std::stringstream row(line.substr(2));
		for (std::string c; std::getline(row, c, '|');) cells.push_back(c);
		auto link = [](const std::string &c) { const size_t at = c.find("https://"); return c.substr(at, c.find_first_of(") ", at) - at); };
		works++;
		for (const std::string &what : {cells[1], cells[2]}) if (words.find(squeezed(what)) == std::string::npos) { lost++; std::printf("     not there: %s\n", what.c_str()); }
		for (const std::string &what : {link(cells[3]), link(cells[4])}) if (links.find(what + "\n") == std::string::npos) { lost++; std::printf("     no link: %s\n", what.c_str()); }
	}
	Check(works > 30 && !lost, "each work of others with its maker, licence and source, also in Dutch", works);
	Check(seen.find("Riverfold is gemaakt door Cooler Sheep.") != std::string::npos, "who made the game");
	Check(seen.find("Riverfold uses Unreal") != std::string::npos && seen.find("All rights reserved.") != std::string::npos, "and what Epic asks for");
	for (const rv::Song &song : rv::Songs()) Check(seen.find(song.title) != std::string::npos, song.title);
}

/** WCAG asks 4.5 for texts. Texts for what can't be done now may have less, but here they must be read too. */
static void TestContrast()
{
	double least = 99, faint = 99;
	using S = rv::art::Skin;
	for (const rv::art::Mood mood : {rv::art::Mood::Day, rv::art::Mood::Evening}) {
		Atlas atlas;
		atlas.Set(4.0 / 3, mood);
		auto ground = [&](S skin, rv::art::V3 under, int paint = 0) {
			const uint32_t q = atlas.Ground(skin, paint);
			const rv::art::V3 c = rv::art::Rgb(q & 0xFFFFFF);
			/* Mixed as the screen does it, in sRGB. */
			const double part = (q >> 24) / 255.0 * (skin == S::RowOver ? .6 : 1);
			if (part > .995) return c;
			auto s = [](double v) { return v <= .0031308 ? 12.92 * v : 1.055 * std::pow(v, 1 / 2.4) - .055; };
			auto l = [](double v) { return v <= .04045 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4); };
			return rv::art::V3{l(s(c.x) * part + s(under.x) * (1 - part)), l(s(c.y) * part + s(under.y) * (1 - part)), l(s(c.z) * part + s(under.z) * (1 - part))};
		};
		const rv::art::V3 paper = ground(S::Window, {}), card = ground(S::Card, paper);
		auto test = [&](Ink ink, rv::art::V3 on, const char *what, int paint = 0) { const double c = rv::art::Contrast(rv::art::Rgb(atlas.ColourOf(ink, paint)), on); if (c < 4.5) std::printf("     %s %s: %.2f\n", mood == rv::art::Mood::Day ? "light" : "dark", what, c); least = std::min(least, c); };
		for (const Ink ink : {Ink::Ink, Ink::Soft, Ink::Good, Ink::Bad, Ink::Gold}) { test(ink, paper, "on the window"); test(ink, card, "on a card"); test(ink, ground(S::RowOver, card), "on the row below the mouse"); }
		test(Ink::Ink, ground(S::RowOn, card), "on the chosen row");
		for (const S skin : {S::Button, S::ButtonOver, S::ButtonDown, S::Field, S::TabOn, S::TabOver}) test(Ink::Ink, ground(skin, paper), "on a button");
		test(Ink::Soft, ground(S::Tab, paper), "on a tab"); test(Ink::Soft, ground(S::Field, paper), "in a field"); test(Ink::OnAmber, ground(S::ButtonOn, paper), "on the chosen one"); test(Ink::OnTip, ground(S::Tip, paper), "on a tip");
		test(Ink::OnDanger, ground(S::Danger, paper), "on what can't be undone"); test(Ink::OnDanger, ground(S::DangerOver, paper), "on what can't be undone, below the mouse");
		for (int i = 0; i < 16; i++) { test(Ink::OnPaint, ground(S::Title, paper, i), "on a title", i); test(Ink::OnPaint, ground(S::Main, paper, i), "on the main button", i); test(Ink::OnPaint, ground(S::MainOver, paper, i), "on the main button below the mouse", i); }
		faint = std::min(faint, rv::art::Contrast(rv::art::Rgb(atlas.ColourOf(Ink::Soft)), ground(S::ButtonOff, paper)));
	}
	Check(least >= 4.5, "all texts can be read, light and dark, in all company colours", least);
	Check(faint >= 4.5, "also on buttons that do nothing now", faint);
}

static void TestAtlas()
{
	/* A small one gets full, begins again, and still draws everything. */
	const Sheet s = Big();
	Atlas atlas(1024);
	PageLook look;
	look.wide = 700; look.tall = 2000;
	uint32_t turns = 0;
	bool whole = true, inside = true;
	for (int i = 0; i < 24; i++) {
		atlas.Set(1 + i * .06, i % 2 ? rv::art::Mood::Evening : rv::art::Mood::Day);
		const Page page = Lay(s, look, atlas);
		Mesh mesh;
		for (int k = 0; k < 8 && (!mesh.whole || mesh.turn != atlas.Turn()); k++) { atlas.Begin(1000); mesh = atlas.Weave(page); }
		whole &= mesh.whole;
		for (const Quad &q : mesh.quads) inside &= q.u >= 0 && q.v >= 0 && q.u + q.uw <= 1024 && q.v + q.vh <= 1024 && q.w > 0 && q.h > 0;
		for (const Area &a : atlas.Dirty()) inside &= a.x0 >= 0 && a.y0 >= 0 && a.x1 <= 1024 && a.y1 <= 1024 && a.x0 < a.x1 && a.y0 < a.y1;
		turns = atlas.Turn();
	}
	Check(turns > 1 && whole && inside, "a full atlas begins again", turns);
	/* Little time: the icons come one after the other. */
	Atlas slow;
	const Page page = Lay(s, look, slow);
	int frames = 0;
	Mesh mesh;
	while (!mesh.whole && frames < 100) { slow.Begin(0); mesh = slow.Weave(page); frames++; }
	Check(mesh.whole && frames > 2, "new icons are spread over some frames", frames);
	/* Nothing of the body may be drawn over the title or below the edge. */
	look.tall = 500; look.scroll = 333.3;
	const Page low = Lay(s, look, slow);
	slow.Begin(1000);
	mesh = slow.Weave(low);
	int out = 0;
	const double k = slow.Scale();
	for (const Quad &q : mesh.quads) out += q.y + q.h > float(low.high * k + 60);
	Check(!out && low.scroll > 300, "what is scrolled away is cut off", double(mesh.quads.size()));
	/* The time that five windows cost. */
	using Clock = std::chrono::steady_clock;
	auto ms = [](Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); };
	look.tall = 900; look.scroll = 0;
	Lay(s, look, slow);
	auto t = Clock::now();
	for (int i = 0; i < 100; i++) Lay(s, look, slow);
	const double lay = ms(t) / 100;
	const Page five = Lay(s, look, slow);
	do { slow.Begin(1000); mesh = slow.Weave(five); } while (!mesh.whole);
	t = Clock::now();
	for (int i = 0; i < 100; i++) mesh = slow.Weave(five);
	Check(lay + ms(t) / 100 < 5, "a large window that changes takes little time, in ms", lay + ms(t) / 100);
	std::printf("     layout %.3f ms, weave %.3f ms, %d rectangles in %d strokes\n", lay, ms(t) / 100, int(mesh.quads.size()), int(mesh.strokes.size()));
	/* Letters. */
	Check(std::abs(slow.Wide("Riverfold", 16, false) * 2 - slow.Wide("RiverfoldRiverfold", 16, false)) < 1 && slow.Wide("", 16, false) == 0 && slow.Wide("\xE2\x80\xAE", 16, false) == 0, "widths add up, and signs that turn the direction are nothing", slow.Wide("Riverfold", 16, false));
	bool all = true;
	for (const uint32_t c : {0x24u, 0xA3u, 0xA5u, 0x20ACu, 0xE9u, 0xF1u, 0xDFu, 0x142u, 0x2013u, 0x2019u}) all &= slow.Has(c);
	Check(all, "money and letters of Europe");
}

} // namespace rvui

int main(int, char **argv)
{
	using namespace rvui;
	const std::string part = argv[1] ? argv[1] : "";
	if (part.empty() || part == "clicks") TestClicks();
	if (part.empty() || part == "questions") TestQuestions();
	if (part.empty() || part == "contrast") TestContrast();
	if (part.empty() || part == "atlas") TestAtlas();
	if (part.empty() || part == "start") { TestStart(); TestTerms(); TestCredits(); }
	std::printf("%d failed\n", failures);
	return failures != 0;
}
