// Riverfold: what the player likes about orders, the mouse, texts and windows.
#include "rvui/likes.h"
#include "rvui/quality.h"
#include "rvui/tools.h"
#include "rvui/vehicles.h"
#include "rv/safe.h"
#include <algorithm>
#include <sstream>

namespace rvui {

namespace {

Act Like(Taste t) { Act a; a.taste = std::move(t); return a; }

/** A choice out of some, and a switch. */
template <class Put> Button Choice(const Taste &now, int32_t id, const char *icon, const std::string &name, const char *tip, const char *question, const std::vector<std::string> &texts, size_t is, Put put)
{
	Input in;
	in.need = Need::Pick; in.question = question;
	for (size_t i = 0; i < texts.size(); i++) in.options.push_back({int64_t(i), "", texts[i], true, "", i == is});
	return Press(id, icon, name + (is < texts.size() ? ": " + Lower(texts[is]) : ""), tip, in, [now, put, count = int64_t(texts.size())](const Given &g) { Taste t = now; put(t, std::clamp<int64_t>(g.number, 0, count - 1)); return Like(std::move(t)); });
}
template <class Put> Button Switch(const Taste &now, int32_t id, const char *icon, const char *name, const char *tip, bool on, Put put)
{
	Taste t = now;
	put(t, !on);
	Button b = Press(id, icon, name, tip, Like(std::move(t)));
	b.pressed = on;
	return b;
}
template <class Put> Button Slide(const Taste &now, int32_t id, const char *icon, const char *name, const char *tip, int32_t value, Put put)
{
	Input in;
	in.need = Need::Number; in.question = tip; in.measure = Measure::Percent; in.least = Steering::SLOWEST; in.most = Steering::FASTEST; in.step = 5;
	in.number = std::clamp(value, Steering::SLOWEST, Steering::FASTEST);
	Button b = Press(id, icon, std::string(name) + ": " + std::to_string(in.number) + "%", tip, in, [now, put](const Given &g) { Taste t = now; put(t, int32_t(std::clamp<int64_t>(g.number, Steering::SLOWEST, Steering::FASTEST))); return Like(std::move(t)); });
	b.shape = Shape::Slider;
	return b;
}

/** Rate: what 100 dollars were worth in 2025 on average, in round numbers: the Federal Reserve's table G.5A (0.88 euro, 0.76 pound, 150 yen, 10 kroner, 0.83 franc), and 3.75 złoty from the Bank of Finland. They never change. */
struct Sign { const char *sign, *name; bool behind; int32_t rate; };
constexpr Sign SIGNS[] = {{"$", "Dollar", false, 100}, {"€", "Euro", false, 90}, {"£", "Pound", false, 75}, {"¥", "Yen", false, 15000}, {"kr", "Krone", true, 1000}, {"zł", "Złoty", true, 375}, {"Fr.", "Franc", false, 80}};

int32_t RateOf(const std::string &sign) { for (const Sign &x : SIGNS) if (sign == x.sign) return x.rate; return 100; }

/** At most four letters, and nothing that looks like a number. Empty: it can't be used. */
std::string CleanSign(const std::string &text)
{
	std::string out;
	int letters = 0;
	for (size_t i = 0; i < text.size();) {
		const uint8_t c = uint8_t(text[i]);
		const size_t many = c < 0x80 ? 1 : c >= 0xC2 && c < 0xE0 ? 2 : c >= 0xE0 && c < 0xF0 ? 3 : c >= 0xF0 && c < 0xF5 ? 4 : 0;
		if (!many || i + many > text.size()) return "";
		for (size_t k = 1; k < many; k++) if ((uint8_t(text[i + k]) & 0xC0) != 0x80) return "";
		if (c <= ' ' || c == 127 || (c >= '0' && c <= '9') || c == '-' || c == ',') { if (c == ' ') { i++; continue; } return ""; }
		if (++letters > 4) return "";
		out += rv::Cut(text, i, many); i += many;
	}
	return out;
}

} // namespace

std::vector<Part> LikesOf(const Ask &ask)
{
	std::vector<Part> out;
	if (!ask.taste) return out;
	const Taste &now = *ask.taste;
	out.resize(7);
	Part &picture = out[0], &screen = out[1], &orders = out[2], &mouse = out[3], &texts = out[4], &example = out[5], &windows = out[6]; // The picture first: who needs it has a slow computer.
	for (Part *p : {&orders, &mouse, &texts, &windows, &picture, &screen}) p->kind = Part::Kind::Buttons;
	orders.title = "What a new stop in the orders does"; mouse.title = "Mouse and camera"; texts.title = "Money, sizes and dates"; windows.title = "Windows and news"; picture.title = "The picture"; screen.title = "Screen and speed";
	orders.buttons = OrderLikes(ask, uint8_t(Kind::All));

	const Steering &s = now.steering;
	mouse.buttons.push_back(Choice(now, 63, "Map", "At the edge", "Move over the land when the mouse is at the edge of the screen", "When must the edge of the screen move the view?", {"Never", "Only on the whole screen", "Also in a window"}, size_t(s.edge), [](Taste &t, int64_t v) { t.steering.edge = Steering::Edge(v); }));
	mouse.buttons.push_back(Choice(now, 64, "Camera", "Turn with", "The other one pulls the land along", "Which button turns the camera while you hold it?", {"The right button", "The middle button"}, s.middle, [](Taste &t, int64_t v) { t.steering.middle = v != 0; }));
	mouse.buttons.push_back(Slide(now, 65, "Speed", "Moving", "How fast keys and the edge move over the land", s.move, [](Taste &t, int32_t v) { t.steering.move = v; }));
	mouse.buttons.push_back(Slide(now, 66, "TurnRound", "Turning speed", "How fast the camera turns", s.turn, [](Taste &t, int32_t v) { t.steering.turn = v; }));
	mouse.buttons.push_back(Slide(now, 67, "Search", "Wheel", "How far one step of the wheel goes", s.wheel, [](Taste &t, int32_t v) { t.steering.wheel = v; }));
	mouse.buttons.push_back(Switch(now, 68, "Down", "Wheel the other way", "Turn the wheel towards you to come nearer", s.wheel_back, [](Taste &t, bool v) { t.steering.wheel_back = v; }));
	mouse.buttons.push_back(Switch(now, 69, "Up", "Tilt the other way", "Pull the mouse down to look up", s.tilt_back, [](Taste &t, bool v) { t.steering.tilt_back = v; }));

	const Style &w = now.style;
	std::vector<std::string> signs;
	size_t sign = std::size(SIGNS);
	for (const Sign &x : SIGNS) { if (w.sign == x.sign) sign = signs.size(); signs.push_back(std::string(x.name) + " (" + x.sign + ")"); }
	Button money = Choice(now, 70, "Money", "Money", "In which money amounts are shown. The game stays the same for all players", "Which money do you want to see?", signs, sign, [](Taste &t, int64_t v) { t.style.sign = SIGNS[v].sign; t.style.behind = SIGNS[v].behind; t.style.rate = SIGNS[v].rate; });
	money.text = "Money: " + w.sign;
	texts.buttons.push_back(std::move(money));
	Input own;
	own.need = Need::Text; own.question = "A sign of your own, at most four letters"; own.text = w.sign; own.filled = true;
	texts.buttons.push_back(Press(71, "Edit", "Own sign", "Any sign for money that you like", own, [now](const Given &g) {
		const std::string clean = CleanSign(g.text);
		Act a;
		if (clean.empty()) { a.done = "Use one to four letters, and no numbers."; return a; }
		a.taste = now; a.taste->style.sign = clean;
		return a;
	}));
	Input much;
	much.need = Need::Number; much.measure = Measure::Count; much.question = "How much of your money is worth 100 dollars?"; much.number = w.rate; much.least = 1; much.most = Style::MOST_RATE; much.step = 5;
	Button rate = Press(98, "Report", "For 100 dollars: " + Count(w.rate), "With your own sign: how much of that money is worth 100 dollars", much, [now](const Given &g) { Taste t = now; t.style.rate = int32_t(std::clamp<int64_t>(g.number, 1, Style::MOST_RATE)); return Like(std::move(t)); });
	texts.buttons.push_back(std::move(rate));
	texts.buttons.push_back(Switch(now, 75, "Next", "Sign behind the amount", "The sign of money stands behind the amount", w.behind, [](Taste &t, bool v) { t.style.behind = v; }));
	texts.buttons.push_back(Choice(now, 72, "Weight", "Sizes", "For lengths, speeds, weights and power", "In what must sizes be told?", {"Metres and kilometres", "Feet and miles"}, size_t(w.units), [](Taste &t, int64_t v) { t.style.units = Style::Units(v); }));
	texts.buttons.push_back(Choice(now, 73, "Calendar", "Dates", "How a day is written", "How must a day be written?", {"Day, month, year", "Month, day, year", "Only numbers, the day first", "Only numbers, the year first"}, size_t(w.days), [](Taste &t, int64_t v) { t.style.days = Style::Days(v); }));
	texts.buttons.push_back(Choice(now, 74, "Sort", "Thousands", "What stands in large numbers", "What must stand between the thousands?", {"A comma", "A dot", "A space"}, size_t(w.groups), [](Taste &t, int64_t v) { t.style.groups = Style::Groups(v); }));
	/* Written as always: the style comes over it as over every window. */
	example.kind = Part::Kind::Facts;
	example.rows = {Fact("Money looks like this", Say("$ 1,250,000")), Fact("Sizes", Say("120 km/h, 340 m, 7.5 km, 80 t")), Fact("Days", Say("3 Mar 1925"))};

	windows.buttons.push_back(Switch(now, 76, "Place", "Keep their places", "A window opens where you left it, and as large as you made it", now.frames, [](Taste &t, bool v) { t.frames = v; }));
	windows.buttons.push_back(Switch(now, 79, "Edit", "Keep the tool", "After building, the tool stays in your hand for the next one", now.keep_tool, [](Taste &t, bool v) { t.keep_tool = v; }));
	windows.buttons.push_back(Switch(now, 78, "Help", "Help with the first line", "One sentence says what comes next, until your first line earns money", now.first_line, [](Taste &t, bool v) { t.first_line = v; }));
	windows.buttons.push_back(Switch(now, 89, "News", "Running news", "Small news runs by at the lower edge. Without this, each line stands there for a moment", now.news_runs, [](Taste &t, bool v) { t.news_runs = v; }));
	windows.buttons.push_back(Switch(now, 91, "Info", "Outline below the mouse", "What a click would open gets a soft line around it, and its name when the mouse rests", now.outline, [](Taste &t, bool v) { t.outline = v; }));
	windows.buttons.push_back(Switch(now, 90, "Search", "Tools for makers", "A console and an inspector, for who makes add-ons and stories or looks for a fault. They only look", now.makers, [](Taste &t, bool v) { t.makers = v; }));
	windows.buttons.push_back(Switch(now, 87, "Money", "The books at New Year", "The income and costs of the year open by themselves when it ends", now.year_books, [](Taste &t, bool v) { t.year_books = v; }));
	windows.buttons.push_back(Choice(now, 88, "Info", "Tips", "How long the mouse must rest on something before a tip comes", "When must a tip come?", {"At once", "After a moment", "A little later", "Much later"}, size_t(std::find(std::begin(Taste::TIP_WAITS), std::end(Taste::TIP_WAITS), now.tip_wait) - std::begin(Taste::TIP_WAITS)), [](Taste &t, int64_t v) { t.tip_wait = Taste::TIP_WAITS[v]; }));
	Act back;
	back.frames_back = true;
	windows.buttons.push_back(Press(77, "Undo", "All as usual", "Forget the places and sizes of all windows", back));

	const Display &c = now.display;
	auto place = [](const auto &all, int32_t v) { return size_t(std::find(std::begin(all), std::end(all), v) - std::begin(all)); };
	std::vector<std::string> sharp, most;
	for (const int32_t v : Display::SHARP) sharp.push_back(std::to_string(v) + "%");
	for (const int32_t v : Display::MOST) most.push_back(v ? std::to_string(v) : "As many as possible");
	screen.buttons.push_back(Choice(now, 80, "FullScreen", "Shown on", "The whole screen, or a window that you can pull", "Where must the game be shown?", {"The whole screen", "A window"}, c.window, [](Taste &t, int64_t v) { t.display.window = v != 0; }));
	/* The picture: four qualities, or each thing by itself. */
	using Level = Display::Level;
	const std::vector<std::string> levels = {"Low", "Medium", "High", "Ultra", "The most"};
	const auto quality = QualityOf(c);
	Button all = Choice(now, 82, "Quality", "Quality", "Of the whole picture. Lower is faster, on any graphics card", "How good must the picture be?", {"Low, for older computers", "Medium", "High", "Ultra"}, quality ? size_t(*quality) : levels.size(), [](Taste &t, int64_t v) { t.display = OfQuality(t.display, Level(v)); t.display.choose = false; });
	all.text = "Quality: " + (c.choose ? "is being chosen" : quality ? Lower(levels[size_t(*quality)]) : "your own");
	picture.buttons.push_back(std::move(all));
	picture.buttons.push_back(Switch(now, 92, "Speed", "Choose for me", "The game looks for some seconds what this computer can show, and takes the best quality that runs well", c.choose, [](Taste &t, bool v) { t.display.choose = v; }));
	picture.buttons.push_back(Choice(now, 81, "Look", "Sharpness", "How much of each picture is really drawn. Less is faster, more is sharper", "How sharp must the picture be?", sharp, place(Display::SHARP, c.sharp), [](Taste &t, int64_t v) { t.display.sharp = Display::SHARP[v]; }));
	const auto level = [&](int32_t id, const char *icon, const char *name, const char *tip, const char *question, Level Display::*which) {
		picture.buttons.push_back(Choice(now, id, icon, name, tip, question, levels, size_t(c.*which), [which](Taste &t, int64_t v) { t.display.*which = Level(v); }));
	};
	level(93, "Trees", "Shadows", "How sharp and soft shadows are, and how far away trees have one", "How good must shadows be?", &Display::shadows);
	picture.buttons.push_back(Choice(now, 83, "Sun", "Soft light", "Land and houses throw light back. Without it the game is faster", "How good must soft light be?", {"None", "Medium", "High", "Ultra", "The most"}, c.light ? size_t(c.glow) : 0, [](Taste &t, int64_t v) { t.display.light = v > 0; t.display.glow = Level(v); }));
	level(94, "Water", "Reflections", "In water and windows", "How good must reflections be?", &Display::mirrors);
	level(95, "Curve", "Smooth edges", "Of wires, rails and roofs, most of all while you move", "How smooth must edges be?", &Display::edges);
	level(96, "Cloud", "Clouds and air", "Clouds, haze and the finish of the picture", "How good must clouds and air be?", &Display::air);
	level(97, "House", "Small things", "How far away you see windows, fences, flowers and people", "How far must small things be seen?", &Display::reach);
	screen.buttons.push_back(Choice(now, 84, "Speed", "Pictures per second", "A limit keeps the computer cooler and quieter", "At most how many pictures per second?", most, place(Display::MOST, c.most), [](Taste &t, int64_t v) { t.display.most = Display::MOST[v]; }));
	screen.buttons.push_back(Switch(now, 85, "Clock", "Wait for the screen", "No picture is torn in two while you move, but the mouse answers a little later", c.wait, [](Taste &t, bool v) { t.display.wait = v; }));
	screen.buttons.push_back(Switch(now, 86, "Graph", "Show the speed", "The pictures per second, small in the corner", c.meter, [](Taste &t, bool v) { t.display.meter = v; }));
	return out;
}

/* ---------------------------------------------------------------- As text */

/* These words stand in the files of players: never change one, and put new ones at the end. */
static const char *const THINGS[] = {"trees", "houses", "industries", "stations", "bridges", "wires"};
static const char *const TAGS[] = {"towns", "stations", "waypoints", "signs", "money", "loading"};
static constexpr std::pair<const char *, Display::Level Display::*> LEVELS[] = {{"shadows", &Display::shadows}, {"soft-light", &Display::glow}, {"reflections", &Display::mirrors}, {"edges", &Display::edges}, {"air", &Display::air}, {"small-things", &Display::reach}};
static_assert(std::size(THINGS) == size_t(Thing::COUNT) && std::size(TAGS) == size_t(Tag::COUNT));

std::string TextOfLikes(const Taste &t)
{
	const Taste usual;
	std::string out;
	auto put = [&](const char *word, int64_t value, int64_t as) { if (value != as) out += std::string(word) + " = " + std::to_string(value) + "\n"; };
	put("order-load", int(t.orders.load), int(usual.orders.load)); put("order-place", t.orders.place, usual.orders.place); put("order-calls", t.orders.calls, usual.orders.calls);
	put("edge", int(t.steering.edge), int(usual.steering.edge)); put("middle-turns", t.steering.middle, usual.steering.middle);
	put("move", t.steering.move, usual.steering.move); put("turn", t.steering.turn, usual.steering.turn); put("wheel", t.steering.wheel, usual.steering.wheel);
	put("wheel-back", t.steering.wheel_back, usual.steering.wheel_back); put("tilt-back", t.steering.tilt_back, usual.steering.tilt_back);
	put("units", int(t.style.units), int(usual.style.units)); put("days", int(t.style.days), int(usual.style.days)); put("thousands", int(t.style.groups), int(usual.style.groups));
	put("save-every", t.save_every, usual.save_every); put("save-slots", t.save_slots, usual.save_slots);
	put("sign-behind", t.style.behind, usual.style.behind); put("frames", t.frames, usual.frames); put("keep-tool", t.keep_tool, usual.keep_tool); put("first-line", t.first_line, usual.first_line); put("news-runs", t.news_runs, usual.news_runs);
	put("lessons", t.lessons, usual.lessons); put("makers", t.makers, usual.makers); put("outline", t.outline, usual.outline); put("year-books", t.year_books, usual.year_books); put("tip-wait", t.tip_wait, usual.tip_wait);
	put("window", t.display.window, usual.display.window); put("sharp", t.display.sharp, usual.display.sharp); put("light", t.display.light, usual.display.light);
	for (const auto &[word, which] : LEVELS) put(word, int(t.display.*which), int(usual.display.*which));
	put("choose", t.display.choose, usual.display.choose);
	put("most-pictures", t.display.most, usual.display.most); put("wait-for-screen", t.display.wait, usual.display.wait); put("meter", t.display.meter, usual.display.meter);
	put("dark", t.dark, usual.dark); put("clear-colours", t.clear, usual.clear); put("size", t.size, usual.size); put("near-mouse", t.near_mouse, usual.near_mouse);
	for (size_t i = 0; i < t.see.size(); i++) put((std::string("see-") + THINGS[i]).c_str(), int(t.see[i]), int(usual.see[i]));
	for (size_t i = 0; i < t.tags.size(); i++) put((std::string("names-") + TAGS[i]).c_str(), t.tags[i], usual.tags[i]);
	if (!t.own.empty()) {
		out += "songs =";
		for (const int32_t song : t.own) out += " " + std::to_string(song);
		out += "\n";
	}
	for (const Favourite &f : t.favourites) {
		out += "favourite = " + std::to_string(f.window) + " " + std::to_string(f.about) + " " + std::to_string(f.tab) + " " + std::to_string(f.filter.size());
		for (const int32_t v : f.filter) out += " " + std::to_string(v);
		out += " " + f.name + "\n";
	}
	for (const Medal &m : t.medals) out += "medal = " + std::to_string(m.what) + " " + std::to_string(m.level) + " " + std::to_string(m.year) + " " + m.company + "\n";
	if (t.style.sign != usual.style.sign) out += "sign = " + t.style.sign + "\n";
	put("rate", t.style.rate, RateOf(t.style.sign));
	return out;
}
void ReadLikes(Taste &t, const std::string &text)
{
	const Taste usual;
	t.orders = usual.orders; t.steering = usual.steering; t.display = usual.display; t.style = usual.style; t.frames = usual.frames; t.keep_tool = usual.keep_tool; t.first_line = usual.first_line; t.news_runs = usual.news_runs; t.year_books = usual.year_books; t.tip_wait = usual.tip_wait; t.save_every = usual.save_every; t.save_slots = usual.save_slots;
	t.lessons = usual.lessons; t.makers = usual.makers; t.outline = usual.outline; t.dark = usual.dark; t.clear = usual.clear; t.size = usual.size; t.near_mouse = usual.near_mouse; t.see = usual.see; t.tags = usual.tags; t.own = usual.own; t.favourites.clear(); t.medals.clear();
	std::istringstream all(text);
	for (std::string line; std::getline(all, line);) {
		while (!line.empty() && line.back() == '\r') line.pop_back();
		const size_t is = line.find(" = ");
		if (is == std::string::npos) continue;
		const std::string word = line.substr(0, is), rest = rv::Cut(line, is + 3);
		if (word == "sign") { if (const std::string clean = CleanSign(rest); !clean.empty()) { t.style.sign = clean; t.style.rate = RateOf(clean); } continue; }
		std::istringstream in(rest);
		if (word == "songs") {
			t.own.clear();
			for (int song; in >> song;) if (song >= 0 && song < int(rv::Songs().size()) && std::find(t.own.begin(), t.own.end(), song) == t.own.end()) t.own.push_back(song);
			continue;
		}
		if (word == "favourite") {
			Favourite f;
			size_t many = 0;
			if (!(in >> f.window >> f.about >> f.tab >> many) || f.tab < 0 || f.tab > 20 || many > 30) continue;
			f.filter.resize(many);
			for (int32_t &x : f.filter) in >> x;
			if (!in || !std::getline(in >> std::ws, f.name)) continue;
			f.name = FavouriteName(f.name);
			if (!f.name.empty() && CanKeep(Window(f.window)) && size_t(std::count_if(t.favourites.begin(), t.favourites.end(), [&](const Favourite &o) { return o.window == f.window; })) < FAVOURITES) t.favourites.push_back(std::move(f));
			continue;
		}
		if (word == "medal") {
			Medal m;
			if (!(in >> m.what >> m.level >> m.year) || m.what < 0 || m.what > 999 || m.level < 1 || m.level > 3 || std::any_of(t.medals.begin(), t.medals.end(), [&](const Medal &o) { return o.what == m.what; })) continue;
			std::getline(in >> std::ws, m.company);
			t.medals.push_back(std::move(m));
			continue;
		}
		int v = -1;
		if (!(in >> v) || v < 0) continue;
		auto one = [&](const char *name, int count, auto put) { if (word == name && v < count) put(v); };
		auto yes = [&](const char *name, bool &on) { if (word == name && v < 2) on = v != 0; };
		auto speed = [&](const char *name, int32_t &much) { if (word == name && v >= Steering::SLOWEST && v <= Steering::FASTEST) much = v; };
		one("order-load", int(rv::Loading::COUNT), [&](int x) { t.orders.load = rv::Loading(x); }); one("order-place", 3, [&](int x) { t.orders.place = uint8_t(x); });
		one("save-every", 1441, [&](int x) { t.save_every = x; }); if (word == "save-slots" && v >= 1 && v <= 10) t.save_slots = v;
		one("edge", int(Steering::Edge::COUNT), [&](int x) { t.steering.edge = Steering::Edge(x); });
		one("units", int(Style::Units::COUNT), [&](int x) { t.style.units = Style::Units(x); }); one("days", int(Style::Days::COUNT), [&](int x) { t.style.days = Style::Days(x); }); one("thousands", int(Style::Groups::COUNT), [&](int x) { t.style.groups = Style::Groups(x); });
		yes("order-calls", t.orders.calls); yes("middle-turns", t.steering.middle); yes("wheel-back", t.steering.wheel_back); yes("tilt-back", t.steering.tilt_back); yes("sign-behind", t.style.behind); yes("frames", t.frames); yes("keep-tool", t.keep_tool); yes("first-line", t.first_line); yes("news-runs", t.news_runs); yes("year-books", t.year_books);
		if (word == "rate" && v >= 1 && v <= Style::MOST_RATE) t.style.rate = v;
		if (word == "tip-wait") for (const int32_t wait : Taste::TIP_WAITS) if (v == wait) t.tip_wait = v;
		if (word == "size") for (const int32_t size : Taste::SIZES) if (v == size) t.size = v;
		yes("window", t.display.window); yes("light", t.display.light); yes("wait-for-screen", t.display.wait); yes("meter", t.display.meter);
		if (word == "sharp") for (const int32_t much : Display::SHARP) if (v == much) t.display.sharp = v;
		if (word == "most-pictures") for (const int32_t many : Display::MOST) if (v == many) t.display.most = v;
		one("detail", 4, [&](int x) { t.display.shadows = t.display.glow = t.display.mirrors = t.display.air = Display::Level(x + 1); }); // Up to version 37.
		for (const auto &[name, which] : LEVELS) one(name, int(Display::Level::COUNT), [&, which = which](int x) { t.display.*which = Display::Level(x); });
		yes("choose", t.display.choose);
		one("lessons", 1 << int(Lesson::COUNT), [&](int x) { t.lessons = x; });
		yes("makers", t.makers); yes("outline", t.outline); yes("dark", t.dark); yes("clear-colours", t.clear); yes("near-mouse", t.near_mouse);
		for (size_t i = 0; i < t.see.size(); i++) one((std::string("see-") + THINGS[i]).c_str(), int(See::COUNT), [&](int x) { t.see[i] = static_cast<enum See>(x); });
		for (size_t i = 0; i < t.tags.size(); i++) yes((std::string("names-") + TAGS[i]).c_str(), t.tags[i]);
		speed("move", t.steering.move); speed("turn", t.steering.turn); speed("wheel", t.steering.wheel);
	}
}

} // namespace rvui
