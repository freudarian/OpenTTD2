// What the player likes: new orders, the mouse, the style of texts, and the places of windows.
#include "look.h"
#include "rvui/field.h"
#include "rvui/drag.h"
#include "rvui/follow.h"
#include "rvui/frames.h"
#include "rvui/game.h"
#include "rvui/likes.h"
#include "rvui/mouse.h"
#include "rvui/quality.h"
#include "rvui/style.h"
#include "rvui/tools.h"
#include "rvui/vehicles.h"

namespace rvui {

static Style In(Style::Units u, Style::Days d = Style::Days::DayMonth, Style::Groups g = Style::Groups::Comma, std::string sign = "$", bool behind = false) { Style s; s.units = u; s.days = d; s.groups = g; s.sign = sign; s.behind = behind; return s; }

static void TestTexts()
{
	const Style miles = In(Style::Units::Imperial), dutch = In(Style::Units::Metric, Style::Days::Numbers, Style::Groups::Dot, "€"), krone = In(Style::Units::Metric, Style::Days::YearFirst, Style::Groups::Space, "kr", true), american = In(Style::Units::Imperial, Style::Days::MonthDay);
	bool good = true;
	auto is = [&](const Style &s, const char *from, const char *to) { const std::string now = Written(s, from); if (now != to) { good = false; std::printf("     \"%s\": \"%s\", not \"%s\"\n", from, now.c_str(), to); } if (Written(s, now) != now) { good = false; std::printf("     twice: \"%s\" \"%s\"\n", now.c_str(), Written(s, now).c_str()); } };
	is(miles, "120 km/h", "75 mph"); is(miles, "At most 80 km/h.", "At most 50 mph."); is(miles, "340 m of road", "1,115 ft of road"); is(miles, "7.5 km", "4.7 mi"); is(miles, "12,000 km", "7,456 mi");
	is(miles, "A roundabout has a radius of 16 to 40 m.", "A roundabout has a radius of 52 to 131 ft."); is(miles, "a site of at most 60 by 44 m", "a site of at most 197 by 144 ft");
	is(miles, "Each side of the map must be 2, 4, 8, 16 or 32 km.", "Each side of the map must be 1.2, 2.5, 5, 9.9 or 20 mi."); is(miles, "Platform 3, 12 m", "Platform 3, 39 ft"); is(miles, "to Riverton 2, 80 km/h", "to Riverton 2, 50 mph");
	is(miles, "900 kW, 300 kN, 80 t", "1,207 hp, 67,400 lbf, 88 tons"); is(miles, "0 m", "0 ft"); is(miles, "4.2 m", "14 ft"); is(miles, "1.5 m deep", "4.9 ft deep"); is(miles, "2 ha", "4.9 acres"); is(miles, "250 m²", "2,691 sq ft");
	is(miles, "12 tonnes of coal", "12 tonnes of coal"); is(miles, "800 tonnes, 20 km/h", "882 tons, 12 mph"); is(miles, "5 months", "5 months"); is(miles, "12 trains", "12 trains"); is(miles, "3 times", "3 times"); is(miles, "$ 1,250", "$ 1,250"); is(miles, "3 Mar 1925", "3 Mar 1925");
	is(dutch, "$ 1,250,000", "€ 1.250.000"); is(dutch, "- $ 30", "- € 30"); is(dutch, "7.5 km", "7,5 km"); is(dutch, "3 Mar 1925", "03-03-1925"); is(dutch, "Join 192.168.1.250", "Join 192.168.1.250"); is(dutch, "version 5.9", "version 5.9"); is(dutch, "2.4%", "2,4%"); is(dutch, "7.5", "7,5"); is(dutch, "12,500 passengers", "12.500 passengers"); is(dutch, "2, 4", "2, 4");
	is(krone, "$ 1,250", "1\u00A0" "250\u00A0kr"); is(krone, "31 Dec 1999.", "1999-12-31."); is(krone, "32 Dec 1999", "32 Dec 1999");
	is(american, "On 3 Mar 1925, 100 km/h", "On Mar 3, 1925, 62 mph"); is(american, "May 1925", "May 1925"); is(american, "", ""); is(american, "$", "$"); is(american, "3 Mar", "3 Mar"); is(american, "9,", "9,"); is(american, "1 to ", "1 to ");
	Check(good, "money, sizes and dates in other styles");
	Check(Written(Style{}, "120 km/h, $ 5, 3 Mar 1925") == "120 km/h, $ 5, 3 Mar 1925", "as usual nothing changes");

	/* In another language the style comes after the translation. */
	std::vector<rv::Language::Problem> wrong;
	rv::Language l;
	l.Read("language nl\nlikes thousands = 1\nlikes sign = €\nen {1} km/h\nto {1} km/u\nen {1} Mar {2}\nto {1} mrt {2}\nen {1} to {2}\nto {1} tot {2}\nen {1} tonnes\nto {1} ton\nen {1} tons\nto {1} ton\nen {1}, top speed {2} km/h\nto {1}, topsnelheid {2} km/u\nen Costs $ {1}\nto Kost $ {1}\nen {1} trains\nto {1} treinen\none {1} trein\n", wrong);
	auto says = [&](const Style &s, const char *from, const char *to) { Finish(l, s); const std::string now = l.Say(from); if (now != to) { good = false; std::printf("     \"%s\": \"%s\", not \"%s\"\n", from, now.c_str(), to); } };
	const Style theirs = StyleOf(&l);
	Style euros = In(Style::Units::Metric, Style::Days::DayMonth, Style::Groups::Dot, "€");
	euros.rate = 90; // With the sign of a real money comes what it is worth.
	good = wrong.empty() && theirs == euros && StyleOf(nullptr) == Style{};
	says(theirs, "Costs $ 1,250", "Kost €\u00A01.125"); says(theirs, "1,250 trains", "1.250 treinen"); says(theirs, "1 trains", "1 trein"); says(theirs, "Heron, top speed 12.5 km/h", "Heron, topsnelheid 12,5 km/u"); says(theirs, "3 Mar 1925", "3 mrt 1925"); says(theirs, "2.5 to 20 tonnes", "2,5 tot 20 ton");
	says(Style{}, "Costs $ 1,250", "Kost $ 1,250"); says(dutch, "3 Mar 1925", "03-03-1925"); says(american, "3 Mar 1925", "mrt 3, 1925"); says(american, "Heron, top speed 120 km/h", "Heron, topsnelheid 75 mph"); says(american, "10 to 20 tonnes", "11 tot 22 ton");
	Check(good, "the same in another language");

	/* Anything at all: it ends, and gives no broken text. */
	uint32_t seed = 5;
	auto random = [&](size_t n) { seed = seed * 1664525 + 1013904223; return size_t(seed >> 8) % n; };
	static const char *const BITS[] = {"1", "23", ",", ".", " ", "-", " m", " km/h", "$ ", " to ", " or ", ", ", " Mar ", "1925", "²", "999", "x", "é", " t", "%", "99999999999999999999", "000"};
	size_t letters = 0;
	for (int i = 0; i < 200000; i++) { std::string t; for (size_t k = random(12); k > 0; k--) t += BITS[random(std::size(BITS))]; for (const Style *s : {&miles, &dutch, &krone, &american}) letters += Written(*s, t).size(); }
	Check(letters > 0, "800,000 strange texts", double(letters));

	/* Fields. */
	Input in;
	in.need = Need::Number; in.measure = Measure::Speed; in.number = 97; in.least = 5; in.most = 301; in.step = 5; in.question = "How fast? At most 301 km/h";
	int64_t got = 0;
	Button b = Press(1, "Speed", "97 km/h", "Speed", in, [&](const Given &g) { got = g.number; Act a; a.done = "Now 97 km/h"; return a; });
	Dress(miles, b);
	auto give = [&](int64_t n) { Given g; g.number = n; const Act a = b.Do(g); return a.done == "Now 60 mph" ? got : -1; };
	Check(b.input.number == 60 && b.input.least == 3 && b.input.most == 187 && b.input.question == "How fast? At most 187 mph" && TextOf(b.input, 60) == "60 mph" && b.text == "60 mph", "a field in miles");
	Check(give(60) == 97 && give(187) == 301 && give(3) == 5 && give(100) == 161 && give(5000) == 301, "gives the rules what they expect");
	in.measure = Measure::Money; in.number = 125000; in.most = 100000000;
	Button m = Press(1, "Money", "", "Money", in, [&](const Given &g) { got = g.number; return Act{}; });
	Dress(dutch, m);
	Given g; g.number = 777;
	m.Do(g);
	Check(TextOf(m.input, 125000) == "€ 1.250" && got == 777 && TextOf(in, 125000) == "$ 1,250", "a sign of one's own: the same amount");
	/* Another money: also other amounts, and the rules get dollars. The space behind the sign can't break, and shows that a text is done. */
	Style euro = dutch, pound = In(Style::Units::Metric, Style::Days::DayMonth, Style::Groups::Comma, "£"), yen = pound, crown = pound, australian = pound;
	euro.rate = 90; pound.rate = 75; yen.sign = "¥"; yen.rate = 15000; crown.sign = "kr"; crown.behind = true; crown.rate = 1000; australian.sign = "$"; australian.rate = 150;
	is(euro, "It costs $ 1,250 now", "It costs €\u00A01.125 now"); is(euro, "$ 5", "€\u00A04,50"); is(euro, "$ 10", "€\u00A09"); is(euro, "- $ 0", "- €\u00A00"); is(euro, "$ 1.5 m", "€\u00A01,35 m");
	is(pound, "$ 12 k", "£\u00A09 k"); is(pound, "$ 999", "£\u00A0749"); is(pound, "$ 1", "£\u00A00.75"); is(pound, "$ 3.2 m", "£\u00A02.4 m");
	is(yen, "$ 900", "¥\u00A0135,000"); is(crown, "$ 1,250,000", "12,500,000\u00A0kr"); is(australian, "$ 100", "$\u00A0150"); is(yen, "$ 99,999,999,999", "¥\u00A014,999,999,999,850");
	Check(good, "amounts in another money, and never twice");
	for (const Style &s : {euro, pound, yen, crown, australian}) {
		in.step = 10000;
		Button field = Press(1, "Money", "", "Money", in, [&](const Given &given) { got = given.number; return Act{}; });
		Dress(s, field);
		Check(field.input.number == 1250ll * s.rate && field.input.step == 100ll * s.rate && TextOf(field.input, field.input.number) == Written(s, "$ 1,250") && Written(s, TextOf(field.input, field.input.number)) == TextOf(field.input, field.input.number), "a field in " + s.sign + ": " + TextOf(field.input, field.input.number));
		for (const auto &[types, gets] : {std::pair<int64_t, int64_t>{field.input.number, 125000}, {field.input.most, 100000000}, {100ll * s.rate, 10000}, {int64_t(1) << 60, 100000000}}) { Given money; money.number = types; field.Do(money); Check(got == gets, "the rules get dollars", double(got)); }
	}
}

/** Every window in feet, and in the style of others: no metric unit is left, and it still works. */
static void TestWindows()
{
	auto w = Busy(3);
	Taste t;
	t.style = In(Style::Units::Imperial, Style::Days::YearFirst, Style::Groups::Comma, "€");
	Ask ask;
	ask.taste = std::make_shared<Taste>(t); ask.count = 60;
	Ask usual = ask;
	usual.taste = std::make_shared<Taste>();
	static const std::regex left("[0-9] (km/h|km|m|kW|kN|t|m²|ha|hectares)([^a-zA-Z/]|$)|\\$ [0-9]|[0-9] (Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec) [0-9]{4}");
	int windows = 0, texts = 0, changed = 0;
	bool good = true;
	double slow = 0;
	auto look = [&](Ask a) {
		Ask b = a;
		a.taste = ask.taste; b.taste = usual.taste;
		Make(*w, a); // Some windows look something up once.
		const double before = Now();
		const Sheet x = Make(*w, a);
		const double middle = Now();
		const Sheet y = Make(*w, b);
		slow = std::max(slow, (middle - before) - (Now() - middle));
		if (x.gone) return;
		if (const std::string bad = Wrong(x, a); !bad.empty()) { good = false; std::printf("     window %d: %s\n", int(a.window), bad.c_str()); }
		windows++;
		if (x.stamp != y.stamp) changed++;
		auto see = [&](const std::string &s) { texts++; if (std::smatch m; std::regex_search(s, m, left)) { good = false; std::printf("     window %d: \"%s\"\n", int(a.window), s.c_str()); } };
		auto button = [&](const Button &p) { see(p.text); see(p.tip); see(p.why); see(p.input.question); for (const Option &o : p.input.options) see(o.text); };
		see(x.title);
		for (const Part &p : x.parts) { see(p.title); see(p.empty); for (const Column &c : p.columns) { see(c.title); see(c.tip); see(c.widest); } for (const Button &q : p.buttons) button(q); for (const Row &r : p.rows) { for (const Cell &c : r.cells) { see(c.text); see(c.tip); } for (const Button &q : r.buttons) button(q); } for (const std::string &s : p.along) see(s); }
		if (int(a.window) == int(Window::Vehicle)) Keep(x, "likes-vehicle");
	};
	for (int n = 1; n < 330; n++) for (int tab = 0; tab < 4; tab++) { Ask a = ask; a.window = Window(n); a.tab = tab; look(a); a.about = 1; look(a); }
	int kinds = 0;
	for (Kind k : {Kind::Train, Kind::Road, Kind::Ship, Kind::Plane}) {
		Ask a = ask;
		a.kind = uint8_t(k); a.window = Window::Shop; look(a); a.window = Window::Models; look(a);
		for (uint8_t c = 1; c < 9; c++) { a.company = c; a.window = Window::Fleet; a.about = 0; const Sheet s = Make(*w, a); for (const Part &p : s.parts) if (p.kind == Part::Kind::Table && !p.rows.empty()) { Ask v = a; v.about = IdOf(p.rows[0].key); for (Window x : {Window::Vehicle, Window::Orders, Window::Times}) { v.window = x; look(v); } kinds++; } }
	}
	Check(good && windows > 200, "all windows in miles and euros", windows);
	Check(changed > 30 && kinds > 3, "and they look different", changed);
	Check(slow < 25, "without taking long, in ms at most", slow);
	std::printf("     %d texts\n", texts);
}

static void TestOrders()
{
	auto w = Busy(3);
	Taste t;
	t.orders = {Loading::FullAny, true, 2};
	bool train = false, road = false, click = false;
	for (Kind k : {Kind::Train, Kind::Road}) for (uint8_t c = 1; c < 9; c++) {
		Ask a;
		a.company = c; a.kind = uint8_t(k); a.window = Window::Fleet;
		uint32_t id = 0;
		const Sheet list = Make(*w, a);
		for (const Part &p : list.parts) if (p.kind == Part::Kind::Table && !p.rows.empty()) id = IdOf(p.rows[0].key);
		if (!id) continue;
		a.about = id; a.window = Window::Orders; a.taste = std::make_shared<Taste>(t);
		auto fits = [&](const std::vector<Order> &orders) {
			for (const Order &o : orders) if (o.kind == OrderKind::Station && o.load == Loading::FullAny && (k == Kind::Train ? o.calls && o.place == 2 : !o.calls && o.place == 1)) return true;
			return false;
		};
		auto sent = [&](const Act &act) { bool any = false; for (const Command &x : act.commands) std::visit([&](const auto &group) { using G = std::decay_t<decltype(group)>; if constexpr (std::is_same_v<G, TrainCommand> || std::is_same_v<G, TrafficCommand>) if (const SetOrders *s = std::get_if<SetOrders>(&group)) any |= fits(s->orders); }, x.what); return any; };
		const Sheet s = Make(*w, a);
		for (const Part &p : s.parts) for (const Button &b : p.buttons) if (b.id == 2 && b.enabled && b.input.need == Need::Pick) for (const Option &o : b.input.options) if (o.enabled) { Given g; g.number = o.value; if (sent(b.Do(g))) (k == Kind::Train ? train : road) = true; break; }
		/* And with a click on the map. */
		for (auto &[number, station] : w->Stops()->all) {
			Hand h;
			h.ask = a; h.ask.window = Window::AddOrders; h.at = {station.x / 1000.0, station.y / 1000.0}; h.over = true;
			const Preview p = See(*w, h);
			if (p.ok && p.act && sent(*p.act)) { click = true; bool told = false; for (const Row &r : p.facts) told |= r.cells[0].text == "There"; Check(told, "and beside the mouse it says so"); Ask panel = h.ask; const Sheet side = Make(*w, panel); Check(Wrong(side, panel).empty() && side.parts.back().buttons.size() == (k == Kind::Train ? 3 : 1), "the choice stands beside the tool"); break; }
		}
		if (train && road && click) break;
	}
	Check(train && road, "a new stop from the list does as the player likes, and only trains what is for trains");
	Check(click, "one from a click too");
}

static void TestSettings()
{
	Shelf shelf;
	auto taste = std::make_shared<Taste>();
	Ask a;
	a.window = Window::Settings; a.tab = int(SettingsTab::You); a.count = 60;
	/* By chance: each button of the page gives something that can be kept. */
	uint32_t seed = 3;
	auto random = [&](size_t n) { seed = seed * 1664525 + 1013904223; return size_t(seed >> 8) % n; };
	bool good = true, same = true;
	std::set<int32_t> used;
	for (int i = 0; i < 3000; i++) {
		a.taste = taste;
		const Sheet s = Make(shelf, a);
		if (const std::string bad = Wrong(s, a); !bad.empty()) { good = false; std::printf("     %s\n", bad.c_str()); break; }
		std::vector<const Button *> all;
		for (const Part &p : s.parts) for (const Button &b : p.buttons) if (((b.id >= 60 && b.id < 90) || (b.id > 91 && b.id < 99)) && b.enabled) all.push_back(&b);
		const Button &b = *all[random(all.size())];
		Given g;
		if (b.input.need == Need::Pick) g.number = b.input.options[random(b.input.options.size())].value;
		if (b.input.need == Need::Number) g.number = b.input.least + int64_t(random(size_t(b.input.most - b.input.least + 1)));
		if (b.input.need == Need::Text) { static const char *const OWN[] = {"ƒ", "gold", "12", "", "toolong", "a b", "\xff", "₿"}; g.text = OWN[random(8)]; }
		const Act act = b.Do(g);
		used.insert(b.id);
		if (act.taste) taste = std::make_shared<Taste>(*act.taste); else if (!act.frames_back && act.done.empty()) good = false;
		Taste back;
		ReadLikes(back, TextOfLikes(*taste));
		if (!(back == *taste)) { same = false; std::printf("     %s\n", TextOfLikes(*taste).c_str()); }
	}
	Check(good && used.size() == 37, "every button of the page, by chance", double(used.size()));
	Check(same, "kept as text and read again");
	/* Every choice in all pages of the settings stays, except those that the game keeps in its own way: volumes, whose music, and keys. */
	bool all_stay = true;
	std::set<std::string> turned;
	taste = std::make_shared<Taste>();
	for (int i = 0; i < 6000 && all_stay; i++) {
		Ask page;
		page.window = Window::Settings; page.tab = int32_t(random(size_t(SettingsTab::COUNT))); page.count = 60; page.taste = taste;
		const Sheet s = Make(shelf, page);
		std::vector<Button> all;
		for (const Part &p : s.parts) {
			for (const Button &b : p.buttons) if (b.enabled) all.push_back(b);
			for (const Row &r : p.rows) {
				for (const Button &b : r.buttons) if (b.enabled) all.push_back(b);
				for (const Cell &c : r.cells) if (c.act) { Button b; b.act = *c.act; all.push_back(b); }
			}
		}
		if (all.empty()) continue;
		const Button &b = all[random(all.size())];
		Given g;
		if (b.input.need == Need::Pick && !b.input.options.empty()) g.number = b.input.options[random(b.input.options.size())].value;
		if (b.input.need == Need::Number) g.number = b.input.least + int64_t(random(size_t(b.input.most - b.input.least + 1)));
		if (b.input.need == Need::Text) g.text = "gold";
		const Act act = b.Do(g);
		if (!act.taste) continue;
		taste = std::make_shared<Taste>(*act.taste);
		Taste back;
		back.music = taste->music; back.music_loud = taste->music_loud; back.loud = taste->loud; back.all_loud = taste->all_loud; back.from = taste->from; back.keys = taste->keys;
		back.mute = taste->mute; back.song = taste->song; back.second = taste->second; back.paused = taste->paused; back.mine = taste->mine;
		ReadLikes(back, TextOfLikes(*taste));
		all_stay = back == *taste;
		if (!all_stay) std::printf("     %s: %s\n", b.text.c_str(), TextOfLikes(*taste).c_str());
		if (taste->dark) turned.insert("dark");
		if (taste->clear) turned.insert("clear");
		if (taste->size != 100) turned.insert("size");
		if (!taste->own.empty()) turned.insert("songs");
	}
	Check(all_stay && turned.size() == 4, "every choice of all pages stays after a restart", double(turned.size()));
	/* Each money of the list with its own rate, also in the file of an older version, which had no rate. */
	{
		Taste old, own;
		ReadLikes(old, "sign = €\n"); ReadLikes(own, "sign = €\nrate = 92\n");
		Taste again;
		ReadLikes(again, TextOfLikes(own));
		Check(old.style.rate == 90 && own.style.rate == 92 && again.style == own.style && TextOfLikes(old).find("rate") == std::string::npos, "a rate belongs to the money", double(old.style.rate));
		ReadLikes(own, "sign = £\nrate = 0\n"); Check(own.style.rate == 75, "and nonsense is left out", own.style.rate);
	}
	/* What is seen through, and the names over the land: chosen in the window of the camera. */
	Taste seen, seen_back;
	seen.near_mouse = false; seen.see[size_t(Thing::Houses)] = See::Glass; seen.see[size_t(Thing::Wires)] = See::Hidden; seen.tags[size_t(Tag::Money)] = false;
	ReadLikes(seen_back, TextOfLikes(seen));
	Check(seen_back == seen, "also what is seen through and which names are shown");
	Taste odd;
	ReadLikes(odd, "songs = 99 -4 x\nsee-trees = 7\ndark = 2\nnames-money = -1\nedge = 9\nunits = -1\nsign = 5\nmove = 100000\nmove = x\n= \nsign\nturn = 99999999999999999\nfuture = 3\r\nwheel = 50\r\nsize = 1000\nsize = 0\n");
	Taste want;
	want.steering.wheel = 50;
	Check(odd == want && TextOfLikes(Taste{}).empty(), "a strange file does no harm");
	/* What was kept up to version 37 looks as it did. */
	Taste older;
	ReadLikes(older, "detail = 0\nsharp = 50\n");
	using Level = Display::Level;
	Check(older.display.shadows == Level::Medium && older.display.air == Level::Medium && older.display.edges == Level::Ultra && older.display.reach == Level::Ultra && older.display.sharp == 50, "the detail of an older version");
	taste = std::make_shared<Taste>();
	taste->style = In(Style::Units::Imperial, Style::Days::MonthDay, Style::Groups::Comma, "£");
	a.taste = taste;
	const Sheet s = Make(shelf, a);
	Keep(s, "likes-page");
	bool example = false;
	for (const Part &p : s.parts) for (const Row &r : p.rows) for (const Cell &c : r.cells) example |= c.text == "75 mph, 1,115 ft, 4.7 mi, 88 tons";
	Check(example, "the example shows the choice");
	a.find = "wheel"; a.tab = 1;
	size_t found = 0;
	const Sheet hits = Make(shelf, a);
	for (const Part &p : hits.parts) for (const Button &b : p.buttons) found += b.id == 67 || b.id == 68;
	Check(found == 2, "and the search finds it");
}

/** Computers that need so many milliseconds for Ultra, and a part of that for the lower ones. */
static void TestQuality()
{
	using Level = Display::Level;
	auto found = [](double ultra, int32_t most, double frame, double stutter) {
		static constexpr double PART[] = {0.3, 0.5, 0.75, 1};
		Display d;
		d.choose = true; d.most = most; d.wait = true;
		Chooser looks;
		double all = 0;
		for (int i = 0; d.choose && all < 600; i++, all += frame) looks.Frame(d, frame, ultra * PART[size_t(QualityOf(d).value_or(Level::Ultra))] * (i % 5 ? 1 : stutter));
		Check(!d.choose && all < 60 && d.most == most && d.wait && QualityOf(d), "it comes to an end, and leaves the rest alone", all);
		return QualityOf(d).value_or(Level::Most);
	};
	Check(QualityOf(Display{}) == Level::Ultra && OfQuality(Display{}, Level::Ultra) == Display{}, "the usual picture is Ultra, unchanged");
	Check(found(14.0, 0, 0.016, 1) == Level::Ultra, "a quick card keeps all of it");
	Check(found(19, 0, 0.02, 1) == Level::High && found(28, 0, 0.03, 1) == Level::Medium && found(50, 0, 0.05, 1) == Level::Low, "slower ones get less");
	Check(found(900, 0, 0.9, 1) == Level::Low, "the slowest gets Low, however slow that is");
	Check(found(14.0, 0, 0.016, 20) == Level::Ultra, "a frame now and then that waits for something counts for nothing");
	Check(found(25, 30, 0.03, 1) == Level::Ultra && found(14.0, 144, 0.016, 1) < Level::High, "who wants 30 or 144 pictures gets the quality for that");
	{
		/* The world is made again for five seconds after each change, and that is slow. Or it is never whole. */
		for (const double busy : {5.0, 1e9}) {
			Display d; d.choose = true;
			Chooser looks;
			double all = 0, since = 0;
			for (; d.choose && all < 600; all += 0.016, since += 0.016) if (looks.Frame(d, 0.016, since < busy && busy < 100 ? 90 : 14.0, since >= busy)) since = 0;
			Check(!d.choose && all < 60 && QualityOf(d) == Level::Ultra, "it waits for the world, but not for ever", all);
		}
	}
	/* The card does not tell its time, and each picture waits for a screen of 60 in a second: 16.7 ms, or two or three times that. */
	auto waits = [](double ultra) {
		static constexpr double PART[] = {0.3, 0.5, 0.75, 1};
		Display d; d.choose = true;
		Chooser looks;
		for (int i = 0; d.choose && i < 6000; i++) looks.Frame(d, std::ceil(ultra * PART[size_t(QualityOf(d).value_or(Level::Ultra))] * 0.06) / 60, 0);
		return QualityOf(d).value_or(Level::Most);
	};
	Check(waits(14) == Level::Ultra && waits(20) == Level::High && waits(30) == Level::Medium && waits(90) == Level::Low, "without the time of the card, by the pictures that wait for the screen");
	Display own;
	own.sharp = 100;
	Check(!QualityOf(own), "a choice of their own is none of the four");
	Chooser rests;
	Check(!rests.Frame(own, 1, 99) && own.sharp == 100, "and nothing changes when nobody asked");
	/* Each lower quality takes nothing back that the one above it saved. */
	bool less = true;
	for (int i = 0; i < 3; i++) { const Display a = OfQuality({}, Level(i)), b = OfQuality({}, Level(i + 1)); less &= a.sharp <= b.sharp && a.light <= b.light && a.shadows < b.shadows && a.glow < b.glow && a.mirrors < b.mirrors && a.edges < b.edges && a.air < b.air && a.reach < b.reach; }
	Check(less, "lower is less of everything");
	Check(LoadedPart(0, 2786, 2786) == 0 && LoadedPart(1, 0, 2786) == 1 && LoadedPart(1, 3, 9) == 1 && LoadedPart(0, 0, 0) == 0, "the bar begins empty and ends full, also when a few programs never come");
	Check(LoadedPart(0, 1393, 2786) > 0.4 && LoadedPart(0, 0, 2786) > 0.85, "a first start: the bar goes with the programs, not with the views");
	Check(std::abs(LoadedPart(0.5, 0, 9) - 0.5) < 0.02, "a later start: with the views");
}

static void TestMouse()
{
	Steering s;
	EdgeScroll e;
	auto after = [&](double seconds, double x, double y, bool full = false, bool busy = false) { e = {}; Vec2 v; for (double t = 0; t < seconds; t += 0.01) v = e.Step(0.01, s, x, y, 1920, 1080, full, busy); return v; };
	Check(after(1, 0, 500).Length() == 0, "usually the edge does nothing");
	s.edge = Steering::Edge::Full;
	Check(after(1, 0, 500).Length() == 0 && after(1, 0, 500, true).x == -1, "only on the whole screen");
	s.edge = Steering::Edge::Always;
	Check(after(0.1, 0, 500).Length() == 0 && after(0.25, 0, 500).Length() < 0.9 && after(1, 1919, 500).x == 1 && after(1, 900, 0).y == 1 && after(1, 900, 1079).y == -1, "after a moment, to all sides");
	const Vec2 corner = after(1, 1919, 20);
	Check(corner.x > 0.6 && corner.y > 0.6 && std::abs(corner.Length() - 1) < 1e-9, "at a slant in the corners, not faster");
	Check(after(1, 960, 540).Length() == 0 && after(1, -5, 500).Length() == 0 && after(1, 0, 500, true, true).Length() == 0, "not in the middle, outside, or while something is held");
	Check(PullOf(s, MouseButton::Right) == Pull::Turn && PullOf(s, MouseButton::Middle) == Pull::Move, "the right button turns");
	s.middle = s.wheel_back = s.tilt_back = true; s.move = 200;
	const Speeds v = SpeedsOf(s);
	Check(PullOf(s, MouseButton::Right) == Pull::Move && PullOf(s, MouseButton::Middle) == Pull::Turn && v.move == 2 && v.wheel == -1 && v.tilt == -1 && v.turn == 1, "or the other way round");
}

/** One window follows the player: follow.h. */
static void TestFollow()
{
	using W = Window;
	using All = std::vector<Opened>;
	auto heir = [](const All &open, W wanted, int from = -1, bool menu = false) { return Heir(open, wanted, from, menu); };
	Check(heir({}, W::Town) < 0 && heir({{W::Towns}}, W::Town, 0) == 0 && heir({{W::Towns}}, W::Vehicle) == 0, "what a click asks for takes the place of the window that is there");
	Check(heir({{W::Towns}, {W::Industries, false}}, W::Industry, 1) == 0 && heir({{W::Industries, false}}, W::Industry, 0) < 0, "never of one that is pinned");
	Check(heir({{W::Fleet}}, W::Groups, 0) < 0 && heir({{W::Shed}}, W::Shop, 0) < 0 && heir({{W::Fleet}, {W::Groups}}, W::Vehicle, 0) == 0 && heir({{W::Fleet}, {W::Groups}}, W::Town) == 1, "the list and the groups stand beside each other, and a depot and its shop");
	Check(heir({{W::Town}}, W::View, 0) < 0 && heir({{W::Town}, {W::Help}}, W::Towns, 1) == 0 && heir({{W::Chat}}, W::Town) < 0 && heir({{W::RailBar}}, W::Town) < 0 && heir({{W::Station}}, W::Draw) < 0, "a camera, the chat, the help and the bars stand on their own");
	Check(heir({{W::Settings}}, W::Help, 0, true) == 0 && heir({{W::Help}}, W::Keys, -1, true) == 0, "in the main menu there is one window for everything");
	auto ask = [](W w, uint32_t about = 0, int tab = 0, uint8_t kind = 0) { Ask a; a.window = w; a.about = about; a.tab = tab; a.kind = kind; return a; };
	Trail t;
	t.Leave({ask(W::Fleet, 0, 2, 1), false, 40}, ask(W::Fleet, 0, 2, 2));
	Check(t.Empty(), "another page of the same list is no step");
	t.Leave({ask(W::Fleet, 0, 2), false, 40}, ask(W::Vehicle, 7));
	t.Leave({ask(W::Vehicle, 7), false, 0}, ask(W::Vehicle, 8));
	t.Leave({ask(W::Vehicle, 8), false, 0}, ask(W::Orders, 8));
	t.Leave({ask(W::Orders, 8), false, 0}, ask(W::Vehicle, 8)); // A link to where the player came from.
	const auto one = t.Back(), two = t.Back();
	Check(one && one->ask.about == 7 && two && two->ask.window == W::Fleet && two->ask.tab == 2 && two->scroll == 40 && !t.Back(), "the arrow goes back step by step, to the same page and place");
	t.Leave({ask(W::Towns), false, 0}, ask(W::Town, 3));
	t.Turn(ask(W::Industries));
	Check(!t.Empty(), "another page of the strip is no step");
	t.Turn(ask(W::Towns));
	Check(t.Empty(), "but the page where the last step was is that step back");
	for (uint32_t i = 1; i < 100; i++) t.Leave({ask(W::Town, i)}, ask(W::Town, i + 1));
	size_t n = 0;
	while (t.Back()) n++;
	Check(n == Trail::MOST, "and does not remember for ever", double(n));
}

static void TestPages()
{
	using W = Window;
	auto pages = [](W window, uint32_t about = 0, uint8_t owner = 1, bool menu = false) {
		Ask a; a.window = window; a.about = about; a.company = 1; a.kind = 1;
		Sheet s; s.company = owner;
		return PagesOf(a, s, menu);
	};
	auto lit = [](const std::vector<Button> &all) { std::string out; for (const Button &b : all) if (b.pressed) out += b.tip; return out; };
	auto to = [](const Button &b) { return b.act.go ? b.act.go->window : W::None; };
	const auto places = pages(W::Town, 7), towns = pages(W::Towns);
	Check(places.size() == 4 && lit(places) == "Towns" && to(places[0]) == W::Towns && to(places[1]) == W::Industries && to(towns[0]) == W::None, "a town lies under the page of all towns");
	const auto one = pages(W::Orders, 9);
	Check(one.size() == 4 && lit(one) == "Orders" && to(one[1]) == W::Vehicle && one[1].act.go->about == 9 && one[0].act.go->about == 0, "the pages of a vehicle are about that vehicle");
	Check(pages(W::Vehicle, 9, 2).empty() && pages(W::Fleet).empty() && pages(W::News).empty() && pages(W::Saves).empty(), "a rival keeps its orders to itself, and some windows stand alone");
	const auto rival = pages(W::Books, 2, 2), own = pages(W::Books);
	Check(own.size() == 7 && rival.size() == 5 && rival[0].act.go->about == 2 && lit(rival) == "Income and costs", "the pages of a rival stay with the rival");
	Check(pages(W::Settings, 0, 0, true).size() == 8 && pages(W::Settings).size() == 6, "other pages in the main menu than in a game");
	Check(places[1].key == "F4" && places[2].key == "F6" && one[1].key.empty() && pages(W::Settings, 0, 0, true)[0].key.empty(), "the keys of the pages, but not in the main menu");
	for (const W x : {W::Times, W::Groups, W::Shop}) Check(TopOf(x) == W::Fleet, "vehicles");
	for (const W x : {W::Station, W::Chain, W::Districts}) Check(TopOf(x) == W::Towns, "places");
	Check(TopOf(W::Medals) == W::Company && TopOf(W::Saves) == W::Game && TopOf(W::News) == W::News, "and the other buttons at the top");
}

static void TestFrames()
{
	Frames f;
	const Screen small{1920, 1080, 48, 96}, large{3440, 1440, 48, 96};
	Ask a, b;
	a.window = Window::Vehicle; b.window = Window::Orders;
	auto at = [](const Box &p, double x, double y) { return std::abs(p.x - x) < 1 && std::abs(p.y - y) < 1; };
	const Box first = f.Where(a, {400, 300}, small, {}), next = f.Where(b, {400, 300}, small, {first});
	Check(at(first, 24, 72) && next.x >= first.x + 400, "the first at the left, the next one beside it");
	f.Put(a, {1500, 100, 400, 300}, small, false);
	Check(at(f.Where(a, {400, 300}, small, {}), 1500, 100) && at(f.Where(a, {400, 300}, large, {}), 3020, 100), "at the right side it stays at the right side, also on a larger screen");
	Check(at(f.Where(a, {600, 300}, small, {}), 1300, 100), "and when the window itself became wider");
	f.Put(a, {760, 354, 400, 300}, small, false);
	Check(at(f.Where(a, {400, 300}, large, {}), 1520, 534), "in the middle it stays in the middle");
	f.Put(b, {100, 600, 700, 380}, small, true);
	const Box sized = f.Where(b, {400, 300}, large, {});
	Check(sized.wide == 700 && sized.high == 380 && at(sized, 100, 960), "as large as the player made it");
	Ask rails, roads;
	rails.window = Window::RailBar; roads.window = Window::RoadBar;
	f.Put(rails, {300, 200, 1200, 110}, small, false);
	Check(f.Knows(roads) && std::abs(f.Where(roads, {1000, 110}, small, {}).y - 200) < 1, "all build bars have one place");
	const Box page{1500, 400, 400, 500};
	const Screen full{1920, 1080, 60, 130};
	const auto left = Beside(page, full, {{1200, 60, 700, 700}}), under = Beside({1500, 400, 400, 200}, full, {{0, 60, 1900, 600}});
	Check(Beside(page, full, {{20, 60, 700, 800}})->x == 1500 && left && left->x == 792 && left->y == 400 && under && under->y == 668 && !Beside(page, full, {{100, 60, 1700, 800}}), "the newspaper goes beside the windows, or says that there is no room");
	{
		/* The words about a building, as in the first pictures of 49: they lay over it, over the arrow or under the buttons. */
		const auto hits = [](const Box &p, const Box &q) { return p.x < q.x + q.wide && q.x < p.x + p.wide && p.y < q.y + q.high && q.y < p.y + p.high; };
		const Screen s{1920, 1080, 56, 108};
		const Box window{1447, 72, 458, 640}, buttons{704, 892, 510, 74}, arrow{810, 385, 80, 80};
		const std::vector<Vec2> head{{768, 506}, {1008, 442}, {1160, 578}, {900, 664}}, airport{{-900, 0}, {332, 12}, {1900, 640}, {2400, 1300}, {1216, 1080}, {454, 576}, {0, 268}};
		const Box beside = BesideGround({340, 110}, {960, 560}, s, {head}, {window, buttons, arrow}), low = BesideGround({490, 245}, {960, 560}, s, {airport}, {window, buttons});
		Check(!hits(beside, {768, 442, 392, 222}) && !hits(beside, arrow) && !hits(beside, buttons) && std::abs(beside.x - 960) < 500, "the words about a building stand near it, and not over it, its arrow or its buttons");
		Check(!hits(low, window) && !hits(low, buttons) && low.x + low.wide < 800 && low.y > 500 && low.y + low.high <= 972, "beside a large airport they go to the free corner of the screen");
		const Box full = BesideGround({400, 200}, {960, 540}, s, {{{-500, -500}, {3000, -500}, {3000, 3000}, {-500, 3000}}}, {window});
		Check(full.x >= 0 && full.x + 400 <= 1920 && full.y >= 56 && !hits(full, window) && !hits(full, {955, 535, 10, 10}), "and when the ground fills the screen they stand beside the mouse");
		const Box tiny = BesideGround({4000, 3000}, {NAN, 540}, {300, 200, 56, 108}, {{}}, {window});
		Check(std::isfinite(tiny.x) && std::isfinite(tiny.y), "a screen that is too small breaks nothing");
	}
	const Box one = f.Where(a, {400, 300}, small, {}), two = f.Where(a, {400, 300}, small, {one});
	Check(std::abs(one.x - two.x) > 10, "a second one of the same sort does not cover the first");
	Taste no;
	no.frames = false;
	a.taste = std::make_shared<Taste>(no);
	Check(at(f.Where(a, {400, 300}, small, {}), 24, 72), "or never keep a place");
	a.taste.reset();
	Frames back;
	f.Put(b, {100, 600, 700, 380}, small, true);
	Check(at(f.Where(a, {400, 300}, small, {}), 100, 680) && !f.SizeOf(a), "another window opens at the same place, as large as it is by itself");
	a.window = Window::View;
	Check(at(f.Where(a, {400, 300}, small, {}), 24, 72), "but not one that stands on its own");
	a.window = Window::Vehicle;
	back.Read(f.Text() + "window 7\nwindow -3 0 0 1 1 1 1\nwindow 8 5 0 1 1 1 1\nwindow 9 0 0 1 1 99999999 1\nrubbish\n");
	Check(back.Text() == f.Text() && !back.Empty(), "kept as text");
	/* By chance: always on the screen. */
	uint32_t seed = 7;
	auto random = [&](int from, int to) { seed = seed * 1664525 + 1013904223; return from + int(seed >> 8) % (to - from + 1); };
	bool inside = true, stays = true;
	for (int i = 0; i < 100000; i++) {
		Screen s{double(random(200, 5000)), double(random(200, 3000)), double(random(0, 60)), double(random(0, 100))};
		Ask q;
		q.window = Window(random(1, 20));
		const Box put = Inside({double(random(-500, 6000)), double(random(-500, 4000)), double(random(1, 2500)), double(random(1, 2500))}, s);
		f.Put(q, put, s, random(0, 1));
		const Box again = f.Where(q, {put.wide, put.high}, s, {});
		if (f.Where(q, {put.wide, put.high}, s, {}).wide == put.wide && again.high == put.high && !at(again, put.x, put.y)) stays = false;
		s.wide = random(200, 5000); s.high = random(200, 3000);
		const Box p = f.Where(q, {double(random(100, 1500)), double(random(50, 1500))}, s, {again, put});
		if (p.x < -0.01 || p.y < s.top - 0.01 || p.x + p.wide > s.wide + 0.01 || p.y + p.high > s.high - s.bottom + 0.01) inside = false;
	}
	Check(inside, "100,000 windows on other screens, all to be seen");
	Check(stays, "and on the same screen exactly where they were");
	/* Sizes that a player can choose, and edges that windows cling to. */
	bool fits = true, clings = true;
	for (int i = 0; i < 20000; i++) {
		const Screen s{double(random(200, 5000)), double(random(200, 3000)), double(random(0, 60)), double(random(0, 100))};
		const double usual = random(300, 900);
		const Size size = Fitting({double(random(-500, 6000)), double(random(-500, 6000))}, usual, s);
		fits &= size.wide <= s.wide && size.high <= s.high && size.wide >= std::min(180.0, s.wide) && size.high > 0;
		const Box box{double(random(0, 3000)), double(random(0, 2000)), 400, 300}, to = Cling(box, s, {{500, 300, 400, 300}});
		clings &= std::abs(to.x - box.x) <= 9.001 && std::abs(to.y - box.y) <= 9.001 && to.wide == box.wide && to.high == box.high;
	}
	Check(fits, "each size fits on its screen");
	Check(clings, "a window never jumps further than nine points");
	const Box side = Cling({906, 304, 400, 300}, small, {{500, 300, 400, 300}});
	Check(at(side, 908, 300) || at(side, 900, 300), "beside another one it lies straight", side.x);
	Check(at(Cling({4, 60, 400, 300}, small, {}), 0, 60) && at(Cling({4, 50, 400, 300}, small, {}), 0, 48), "at the edge, too");
	/* A page that is lower than the player allows: only its place counts. */
	Frames low;
	low.Put(b, {100, 700, 500, 200}, small, false);
	low.Resize(b, {500, 600});
	Check(low.SizeOf(b) && low.SizeOf(b)->high == 600 && at(low.Where(b, {500, 200}, small, {}, true), 100, 700), "a short page stays where it was");
	low.Resize(a, {500, 600});
	Check(!low.SizeOf(a) && !low.Knows(a), "a size only with a place");
	f.Clear();
	Check(!f.Knows(b), "forgotten");
	Check(f.Empty() && f.Text().empty(), "all as usual again");
}

/** What the keyboard does in a field. */
static void TestField()
{
	Input name;
	name.need = Need::Text; name.text = "Jo";
	Field f;
	auto type = [&](const Input &in, std::u32string_view all) { for (char32_t c : all) f.Put(in, c); };
	f.Begin(name); type(name, U"ë ł😀\t\x7f");
	Check(f.text == "Joë ł😀", "letters of every keyboard: " + f.text);
	type(name, U"\b\b\b");
	Check(f.text == "Joë", "and one is taken back at a time: " + f.text);
	for (int i = 0; i < 10; i++) f.Put(name, 8);
	Check(f.text.empty(), "down to nothing");
	for (int i = 0; i < 1000; i++) f.Put(name, U'€');
	Check(f.text.size() <= Field::LONGEST && f.text.size() % 3 == 0, "never half a letter at the end");
	Input world;
	world.need = Need::Number; world.number = 17; world.least = 1; world.most = 999999999;
	f.Begin(world); type(world, U"4711");
	Check(f.Answer(world) == 4711, "a number takes the place of the old one", double(f.number));
	type(world, U"\b"); Check(f.Answer(world) == 471, "one figure back");
	type(world, U"x 9"); Check(f.Answer(world) == 4719, "only figures count");
	type(world, U"999999999999"); Check(f.Answer(world) == 999999999, "not more than there may be");
	f.Begin(world); type(world, U"\b"); Check(f.Answer(world) == 1, "taking away from what stood there");
	f.Begin(world); type(world, U"\b\b\b\b0"); Check(f.Answer(world) == 1, "not less than there may be");
	f.Begin(world); f.Step(world, 1); Check(f.number == 18, "the buttons beside it still work");
	Input money;
	money.need = Need::Number; money.measure = Measure::Money; money.number = 1000000; money.most = 1000000000; money.step = 100000;
	f.Begin(money); type(money, U"25000");
	Check(f.Answer(money) == 2500000 && rvui::TextOf(money, f.number) == "$ 25,000", "money is typed in whole dollars: " + rvui::TextOf(money, f.number));
	Input high;
	high.need = Need::Number; high.least = -20; high.most = 60;
	f.Begin(high); type(high, U"-15"); Check(f.Answer(high) == -15, "below nothing");
	type(high, U"\b\b\b"); Check(f.Answer(high) == 0, "and back");
}

} // namespace rvui

int main(int count, char **words)
{
	const std::string part = count > 1 ? words[1] : "";
	if (part.empty() || part == "field") rvui::TestField();
	if (part.empty() || part == "texts") rvui::TestTexts();
	if (part.empty() || part == "windows") rvui::TestWindows();
	if (part.empty() || part == "orders") rvui::TestOrders();
	if (part.empty() || part == "settings") rvui::TestSettings();
	if (part.empty() || part == "quality") rvui::TestQuality();
	if (part.empty() || part == "mouse") rvui::TestMouse();
	if (part.empty() || part == "frames") { rvui::TestFollow(); rvui::TestPages(); rvui::TestFrames(); }
	std::printf("%d failed\n", failures);
	return failures != 0;
}
