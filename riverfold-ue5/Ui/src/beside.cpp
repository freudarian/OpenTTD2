// Riverfold: the panel for own designs: what lies beside a road or track that is being drawn. It keeps the design in its Ask.
#include "rvui/kept.h"
#include "toolkit.h"
#include "rv/town.h"
#include "rv/safe.h"
#include <algorithm>

namespace rvui {

using namespace rv;

/* ---------------------------------------------------------------- A design as numbers, and as text */

static uint64_t Packed(const Layer &l, bool right)
{
	uint64_t v = right;
	v |= uint64_t(l.what) << 1 | uint64_t(std::clamp(l.wide, 0, (1 << 20) - 1)) << 5 | uint64_t(l.road) % 64 << 25 | uint64_t(l.rail) % 64 << 31 | uint64_t(l.tram) << 37 | uint64_t(l.one_way + 1) << 38 | uint64_t(l.tree) << 40;
	return v | uint64_t(l.wish & 15) << 48 | uint64_t(l.floors & 63) << 52 | uint64_t(l.dense & 3) << 58;
}
static bool Opened(uint64_t v, Layer &l)
{
	l.what = Layer::What(v >> 1 & 15); l.wide = int32_t(v >> 5 & 0xFFFFF); l.road = RoadKind(v >> 25 & 63); l.rail = Rail(v >> 31 & 63); l.tram = v >> 37 & 1;
	l.one_way = int8_t(int(v >> 38 & 3) - 1); l.tree = TreeKind(v >> 40 & 255); l.wish = v >> 48 & 15; l.floors = v >> 52 & 63; l.dense = v >> 58 & 3;
	return l.what < Layer::What::COUNT && Known(l.road) && Known(l.rail) && (l.tree < TreeKind::COUNT || l.tree == TreeKind::Mix) && l.one_way <= 1 && l.wish < uint8_t(Wish::COUNT) && l.dense <= 2 && v >> 60 == 0;
}
Design DesignOf(const Ask &ask)
{
	Design d;
	d.name = ask.find;
	Layer l;
	for (uint64_t v : ask.picked) if (Opened(v, l)) (v & 1 ? d.right : d.left).push_back(l);
	return d;
}
Ask WithDesign(Ask ask, const Design &d)
{
	ask.window = Window::Beside; ask.find = d.name; ask.picked.clear();
	for (const Layer &l : d.left) ask.picked.push_back(Packed(l, false));
	for (const Layer &l : d.right) ask.picked.push_back(Packed(l, true));
	return ask;
}
std::string TextOf(const Design &d)
{
	Ask a = WithDesign({}, d);
	std::string out = d.name;
	std::replace(out.begin(), out.end(), '\t', ' ');
	for (uint64_t v : a.picked) { out += '\t'; for (int i = 60; i >= 0; i -= 4) out += "0123456789abcdef"[v >> i & 15]; }
	return out;
}
static constexpr size_t MOST_LAYERS = 12; ///< On each side.
std::optional<Design> DesignFrom(const std::string &text)
{
	Design d;
	size_t at = text.find('\t');
	d.name = text.substr(0, at);
	if (d.name.empty() || d.name.size() > 60 || !IsText(d.name)) return std::nullopt;
	while (at != std::string::npos) {
		const size_t end = text.find('\t', at + 1);
		const std::string one = rv::Cut(text, at + 1, end == std::string::npos ? end : end - at - 1);
		if (one.size() != 16 || one.find_first_not_of("0123456789abcdef") != std::string::npos) return std::nullopt;
		uint64_t v = 0;
		for (char c : one) v = v << 4 | uint64_t(c <= '9' ? c - '0' : c - 'a' + 10);
		Layer l;
		if (!Opened(v, l)) return std::nullopt;
		(v & 1 ? d.right : d.left).push_back(l);
		at = end;
	}
	if (d.left.size() > MOST_LAYERS || d.right.size() > MOST_LAYERS) return std::nullopt;
	return d;
}
std::string Beside(const World &w, const Plan &line, const Design &design, Build &build)
{
	if (design.left.empty() && design.right.empty()) return "";
	if (!line.ok) return line.problem;
	if (line.draft.kind == Kind::Canal) return "Beside a canal only the land is possible.";
	LayerPlan more = LayOut(*w.Net(), line, design);
	if (!more.problem.empty()) return more.problem;
	build.more.insert(build.more.end(), more.more.begin(), more.more.end());
	build.rows.insert(build.rows.end(), more.rows.begin(), more.rows.end());
	build.walls.insert(build.walls.end(), more.walls.begin(), more.walls.end());
	build.plots.insert(build.plots.end(), more.plots.begin(), more.plots.end());
	return "";
}

/* ---------------------------------------------------------------- The panel */

static const char *const WISHES[] = {"Mixed", "Homes", "Shops", "Workshops", "Offices", "Park", "Empty"};
static_assert(std::size(WISHES) == size_t(Wish::COUNT));
static double WideOf(const Layer &l)
{
	switch (l.what) {
		case Layer::What::Road: return 2 * RulesOf(Kind::Road, l.road).side;
		case Layer::What::Track: return 2 * RulesOf(Kind::Track).side;
		case Layer::What::Wall: case Layer::What::Steps: return 1;
		default: return Metres(l.wide);
	}
}
static std::string NameOf(const Layer &l)
{
	switch (l.what) {
		case Layer::What::Trees: return "Trees";
		case Layer::What::Road: return SpecOf(l.road).name;
		case Layer::What::Track: return SpecOf(l.rail).name;
		case Layer::What::Wall: return "Wall";
		case Layer::What::Steps: return "Steps";
		case Layer::What::Plots: return "Building plots";
		default: return "Grass";
	}
}
static const char *IconOf(const Layer &l)
{
	static const char *const ROADS[] = {"Street", "Country", "Avenue", "Highway", "TramRails", "Footpath", "Cycleway", "Street"};
	switch (l.what) {
		case Layer::What::Trees: return "Trees";
		case Layer::What::Road: return l.road < RoadKind::COUNT ? ROADS[size_t(l.road)] : "Street";
		case Layer::What::Track: return l.rail == Rail::Plain ? "Track" : l.rail == Rail::Electric ? "Wires" : l.rail == Rail::Monorail ? "Monorail" : "Maglev";
		case Layer::What::Wall: return "Wall";
		case Layer::What::Steps: return "Steps";
		case Layer::What::Plots: return "House";
		default: return "Smooth";
	}
}
/** All that can be put beside a line. The value is what << 8 | kind. */
static std::vector<Option> Things(int32_t year, bool last)
{
	std::vector<Option> out = {{int(Layer::What::Grass) << 8, "Smooth", "Grass", true, "", false, -1}, {int(Layer::What::Trees) << 8, "Trees", "Trees", true, "", false, -1}};
	auto put = [&](const Layer &l, int kind, int32_t from) { const bool can = from && from <= year; out.push_back({int(l.what) << 8 | kind, IconOf(l), NameOf(l), can, can ? "" : from ? "Not before " + std::to_string(from) + "." : "Nobody makes this yet.", false, -1}); };
	Layer l;
	l.what = Layer::What::Road;
	for (RoadKind r : {RoadKind::Footpath, RoadKind::Cyclepath, RoadKind::Lane, RoadKind::Street, RoadKind::Country, RoadKind::Avenue, RoadKind::Highway, RoadKind::Tramway}) { l.road = r; put(l, int(r), SpecOf(r).from); }
	l.what = Layer::What::Track;
	for (int i = 0; i < int(Rail::COUNT); i++) { l.rail = Rail(i); put(l, i, SpecOf(Rail(i)).from); }
	out.push_back({int(Layer::What::Plots) << 8, "House", "Building plots", true, "", false, -1});
	for (Layer::What x : {Layer::What::Wall, Layer::What::Steps}) { l.what = x; out.push_back({int(x) << 8, IconOf(l), NameOf(l), last, last ? "" : "Only as the last one at the outside.", false, -1}); }
	return out;
}
static Layer Fresh(int64_t value)
{
	Layer l;
	l.what = Layer::What(value >> 8);
	if (l.what == Layer::What::Road) l.road = RoadKind(value & 255);
	if (l.what == Layer::What::Track) l.rail = Rail(value & 255);
	if (l.what == Layer::What::Trees) l.wide = 6000;
	if (l.what == Layer::What::Plots) l.wide = 24000;
	return l;
}
static bool AtTheEnd(const Layer &l) { return l.what == Layer::What::Wall || l.what == Layer::What::Steps; }

/** In Ask::other: 0, or 1 plus the number of the chosen layer, and 100 more on the right side. */
static Sheet BesidePanel(const World &w, const Ask &ask)
{
	const int32_t year = w.Money()->Today().year;
	const Design d = DesignOf(ask);
	Sheet s = Panel(ask, {}, {}, {});
	s.parts.clear();
	auto to = [&](Design now, uint32_t chosen) { Ask a = WithDesign(ask, now); a.other = chosen; return Go(a); };

	Part top;
	top.kind = Part::Kind::Buttons;
	Input known;
	known.need = Need::Pick; known.question = "Begin with one of these";
	const std::vector<Design> &all = OwnDesigns();
	known.options.push_back({0, "Clear", "Nothing beside the line", true, "", false, -1});
	for (size_t i = 0; i < all.size(); i++) known.options.push_back({int64_t(i) + 1, "Design", all[i].name, true, "", false, -1});
	top.buttons.push_back(Press(1, "Design", "Begin with", "Take a design that everybody has, and change it", known, [ask](const Given &g) { Ask a = WithDesign(ask, g.number > 0 && size_t(g.number) <= OwnDesigns().size() ? OwnDesigns()[size_t(g.number) - 1] : Design{}); a.other = 0; return Go(a); }));
	Design mirror = d;
	std::swap(mirror.left, mirror.right);
	const bool none = d.left.empty() && d.right.empty();
	top.buttons.push_back(Grey(Press(2, "TurnRound", "Other way round", "Left becomes right", to(mirror, 0)), none ? "There is nothing beside the line." : ""));
	Input name;
	name.need = Need::Text; name.question = "A name for this design"; name.text = d.name; name.filled = true;
	top.buttons.push_back(Grey(Press(3, "Save", "Keep", "Keep this design for later, also for other games", name, [ask, d](const Given &g) {
		Design now = d;
		now.name = ShortText(g.text, 60);
		Act act = Go(WithDesign(ask, now));
		act.keep = Keep{Keep::What::Design, now.name, TextOf(now)};
		act.done = "\"" + now.name + "\" is kept";
		return act;
	}), none ? "There is nothing beside the line." : ""));
	s.parts.push_back(std::move(top));

	/* The section, as one sees it when looking along the line. */
	Part strip;
	strip.kind = Part::Kind::Strip; strip.title = d.name.empty() ? "Seen along the line" : d.name;
	Row row;
	row.key = 1;
	row.cells.push_back(Say("Left to right", Tone::Dim));
	double wide = 0;
	auto put = [&](const Layer &l, uint32_t key) {
		Cell c = Say(NameOf(l));
		c.icon = IconOf(l); c.key = key; c.picked = ask.other == key; c.length = std::max(120, int32_t(WideOf(l) * 20)); // Wide enough for its icon.
		c.tip = NameOf(l) + (AtTheEnd(l) ? "" : ", " + Long(WideOf(l)) + " wide");
		c.act = to(d, ask.other == key ? 0 : key);
		wide += WideOf(l);
		row.cells.push_back(std::move(c));
	};
	for (size_t i = d.left.size(); i-- > 0;) put(d.left[i], uint32_t(i) + 1);
	Cell line = Say("The line", Tone::Title);
	line.icon = "Next"; line.key = 999; line.tip = "The road or track that you draw"; line.length = 160;
	row.cells.push_back(std::move(line));
	for (size_t i = 0; i < d.right.size(); i++) put(d.right[i], uint32_t(i) + 101);
	strip.rows.push_back(std::move(row));
	s.parts.push_back(std::move(strip));

	/* More of it. */
	Part add;
	add.kind = Part::Kind::Buttons;
	for (int side = 0; side < 2; side++) {
		const std::vector<Layer> &list = side ? d.right : d.left;
		Input in;
		in.need = Need::Pick; in.question = side ? "What comes at the right?" : "What comes at the left?"; in.options = Things(year, true);
		Button b = Press(10 + side, "Plus", side ? "Right" : "Left", side ? "Something more at the right side" : "Something more at the left side", in, [ask, d, side](const Given &g) {
			Design now = d;
			std::vector<Layer> &to_side = side ? now.right : now.left;
			to_side.push_back(Fresh(g.number));
			Ask a = WithDesign(ask, now);
			a.other = uint32_t(to_side.size()) + (side ? 100 : 0);
			return Go(a);
		});
		Grey(b, !list.empty() && AtTheEnd(list.back()) ? "Beyond a wall or steps comes nothing." : list.size() >= MOST_LAYERS ? "There is no room for more on this side." : "");
		add.buttons.push_back(std::move(b));
	}
	s.parts.push_back(std::move(add));

	/* The chosen one. */
	const bool right = ask.other > 100;
	const size_t at = ask.other ? (ask.other - 1) % 100 : 0;
	const std::vector<Layer> &side = right ? d.right : d.left;
	if (ask.other && at < side.size()) {
		const Layer &l = side[at];
		Part one;
		one.kind = Part::Kind::Buttons; one.title = NameOf(l);
		auto change = [&](const Layer &now) { Design x = d; (right ? x.right : x.left)[at] = now; return to(x, ask.other); };
		auto field = [&](int32_t id, const char *icon, const std::string &text, const std::string &tip, int least, int most, int step, int now, Measure m, void (*set)(Layer &, int64_t)) {
			Input in;
			in.need = Need::Number; in.question = tip; in.least = least; in.most = most; in.step = step; in.number = std::clamp(now, least, most); in.measure = m;
			Button b = Press(id, icon, text, tip, in, [ask, d, right, at, set](const Given &g) { Design x = d; set((right ? x.right : x.left)[at], g.number); return Go(WithDesign(ask, x)); });
			b.shape = Shape::Slider;
			one.buttons.push_back(std::move(b));
		};
		auto menu = [&](int32_t id, const char *icon, const std::string &text, const std::string &tip, std::vector<Option> options, void (*set)(Layer &, int64_t)) {
			Input in;
			in.need = Need::Pick; in.question = tip; in.options = std::move(options);
			one.buttons.push_back(Press(id, icon, text, tip, in, [ask, d, right, at, set](const Given &g) { Design x = d; set((right ? x.right : x.left)[at], g.number); return Go(WithDesign(ask, x)); }));
		};
		menu(20, IconOf(l), "Another", "Put something else here", Things(year, at + 1 == side.size()), [](Layer &x, int64_t v) { x = Fresh(v); });
		if (l.what == Layer::What::Grass || l.what == Layer::What::Trees || l.what == Layer::What::Plots) {
			const int least = l.what == Layer::What::Plots ? MIN_PLOTS / 1000 : 1;
			field(21, "Look", Long(Metres(l.wide)) + " wide", "How wide it is", least, l.what == Layer::What::Plots ? 40 : 30, 1, l.wide / 1000, Measure::Metres, [](Layer &x, int64_t v) { x.wide = int32_t(v) * 1000; });
		}
		if (l.what == Layer::What::Plots) {
			std::vector<Option> wishes;
			for (int i = 0; i < int(Wish::Empty); i++) wishes.push_back({i, i == int(Wish::Park) ? "Trees" : "House", WISHES[i], true, "", i == l.wish, -1});
			menu(22, "House", WISHES[l.wish], "What the town builds here", wishes, [](Layer &x, int64_t v) { x.wish = uint8_t(v); });
			field(23, "Up", l.floors ? "Up to " + std::to_string(l.floors) + " floors" : "As high as the town likes", "The highest houses. 0: as the town likes", 0, 30, 1, l.floors, Measure::Count, [](Layer &x, int64_t v) { x.floors = uint8_t(v); });
			menu(24, "Towns", l.dense == 0 ? "Loose" : l.dense == 1 ? "As usual" : "Tight", "How close the houses stand together", {{0, "Towns", "Loose", true, "", l.dense == 0, -1}, {1, "Towns", "As usual", true, "", l.dense == 1, -1}, {2, "Towns", "Tight", true, "", l.dense == 2, -1}}, [](Layer &x, int64_t v) { x.dense = uint8_t(v); });
		}
		if (l.what == Layer::What::Road && !SpecOf(l.road).path && l.road != RoadKind::Tramway) {
			menu(25, "OneWay", l.one_way > 0 ? "Along the line" : l.one_way < 0 ? "Against the line" : "Both ways", "In which direction vehicles drive", {{0, "Street", "Both ways", l.road != RoadKind::Highway, l.road != RoadKind::Highway ? "" : "A highway always has one direction.", l.one_way == 0, -1}, {1, "OneWay", "Along the line", true, "", l.one_way > 0, -1}, {-1, "OneWay", "Against the line", true, "", l.one_way < 0, -1}}, [](Layer &x, int64_t v) { x.one_way = int8_t(v); });
			if (l.road != RoadKind::Highway) { Layer x = l; x.tram = !l.tram; Button b = Press(26, "TramRails", "Tram rails", "Rails for trams in this road", change(x)); b.pressed = l.tram; one.buttons.push_back(Grey(std::move(b), year >= SpecOf(RoadKind::Tramway).from ? "" : "Not before " + std::to_string(SpecOf(RoadKind::Tramway).from) + ".")); }
		}
		auto move = [&](int by) { Design x = d; std::vector<Layer> &list = right ? x.right : x.left; std::swap(list[at], list[size_t(int(at) + by)]); return to(x, uint32_t(int(ask.other) + by)); };
		const bool can_in = at > 0 && !AtTheEnd(l), can_out = at + 1 < side.size() && !AtTheEnd(side[at + 1]);
		one.buttons.push_back(Grey(Press(30, right ? "Back" : "Next", "", "Nearer to the line", can_in ? move(-1) : Act{}), can_in ? "" : AtTheEnd(l) ? "A wall or steps stand at the outside." : "It lies beside the line already."));
		one.buttons.push_back(Grey(Press(31, right ? "Next" : "Back", "", "Further from the line", can_out ? move(1) : Act{}), can_out ? "" : "It is the last one already."));
		Design less = d;
		std::vector<Layer> &list = right ? less.right : less.left;
		list.erase(list.begin() + std::ptrdiff_t(at));
		one.buttons.push_back(Press(32, "Bin", "", "Take this away", to(less, 0)));
		s.parts.push_back(std::move(one));
	}
	Part facts;
	facts.kind = Part::Kind::Facts;
	if (!none) facts.rows.push_back(Fact("Together, beside the line", Number(wide, Measure::Metres)));
	Part text;
	text.rows = {Sentence("Draw a road or track as always. All of this comes with it.", Tone::Dim)};
	if (!facts.rows.empty()) s.parts.push_back(std::move(facts));
	s.parts.push_back(std::move(text));
	if (ask.taste && ask.taste->kept && !ask.taste->kept->designs.empty()) s.parts.push_back(KeptDesigns(ask, ask.taste->kept->designs));
	return s;
}
Part KeptDesigns(const Ask &ask, const std::vector<Design> &kept)
{
	Part p;
	p.kind = Part::Kind::Table; p.title = "Your designs"; p.empty = "You have kept no designs yet.";
	p.columns = {Title(ask, 0, "Name", "A long name for a design", false, true), Title(ask, 0, "Beside the line", "Footpath, Trees, Trees, Footpath")};
	p.total = int32_t(kept.size());
	for (size_t i = 0; i < kept.size(); i++) {
		std::string what;
		for (const auto *side : {&kept[i].left, &kept[i].right}) for (const Layer &l : *side) what += (what.empty() ? "" : ", ") + Lower(NameOf(l));
		Row r;
		r.key = i + 1; r.cells = {Say(kept[i].name), Say(what, Tone::Dim)}; r.picked = kept[i] == DesignOf(ask);
		Ask a = WithDesign(ask, kept[i]);
		a.other = 0;
		r.act = Go(a);
		Act gone;
		gone.keep = Keep{Keep::What::Design, kept[i].name, ""}; gone.done = "\"" + kept[i].name + "\" is gone";
		r.buttons = {Press(1, "Bin", "", "Throw this design away", gone)};
		p.rows.push_back(std::move(r));
	}
	return p;
}
const std::vector<Kit> &BesideKits()
{
	static const std::vector<Kit> LIST = {{Window::Beside, "Beside the line", "Design", "Paths, trees, tracks, walls and houses that come with each new road or track", Kit::Grip::None, nullptr, BesidePanel, nullptr}};
	return LIST;
}

} // namespace rvui
