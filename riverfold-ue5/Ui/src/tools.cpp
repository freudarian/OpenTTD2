// Riverfold: how every tool works: the mouse, the panel, the preview and the click. The tools themselves are in ways, land, beside and stops.
#include "toolkit.h"
#include "places.h"
#include "rvui/bars.h"
#include "rvui/wash.h"
#include "rvui/style.h"
#include "rvui/measure.h"
#include "rv/tuning.h"
#include <algorithm>

namespace rvui {

using namespace rv;

/* ---------------------------------------------------------------- The moment */

Place Ground::At(const Terrain &land) const
{
	static const std::vector<House> NONE;
	const Surroundings *a = this->around.get();
	return {&land, *this->net, this->houses ? *this->houses : NONE, this->towns, this->map.get(), a ? a->buildings.get() : nullptr, a ? a->layout.get() : nullptr, a ? a->rails.get() : nullptr, a ? a->streets.get() : nullptr, a ? a->lands.get() : nullptr, this->chart.get()};
}
int64_t Ground::Cost(int64_t base) const { return this->creative ? 0 : MulDiv(MulDiv(base, this->costs, 100), this->index, 1000000); }
std::string Purse::Words(int64_t cost) const
{
	const int64_t lacks = this->Lacks(cost);
	if (!lacks) return "";
	return lacks <= this->room ? "You are " + Cash(lacks) + " short. A loan can cover that." : "You are " + Cash(lacks) + " short.";
}
Purse PurseOf(const World &w, uint8_t company)
{
	Purse p;
	const Economy &e = *w.Money();
	p.endless = e.settings[Setting::Unlimited] || e.settings[Setting::Creative];
	if (auto c = e.companies.find(company); c != e.companies.end()) { p.cash = c->second.cash; p.room = std::max<int64_t>((e.MostLoan() - c->second.loan) / tune::LOAN_STEP * tune::LOAN_STEP, 0); }
	return p;
}
std::string Ground::NotYours(uint8_t owner) const { return owner && owner != this->company ? "This belongs to another company." : ""; }

static std::shared_ptr<const Ground> Moment(const World &w, const Hand &h, const Kit &kit)
{
	auto g = std::make_shared<Ground>();
	const Economy &e = *w.Money();
	g->net = w.Net(); g->houses = w.Houses(); g->map = w.Map(); g->around = w.Around(h.ask.company);
	g->harbours = w.Fleet()->Harbour(); g->chart = w.Fleet()->Water();
	g->lanes = w.Roads()->Map(); g->tracks = w.Rail()->Map();
	g->towns = w.Here().towns;
	g->company = h.ask.company;
	g->year = e.Today().year;
	g->costs = e.settings[Setting::BuildingCosts]; g->index = e.costs_index;
	g->creative = e.settings[Setting::Creative]; g->purse = PurseOf(w, h.ask.company);
	g->climate = e.settings[Setting::Climate]; g->day = e.clock.day; g->walking = e.settings[Setting::Walking]; g->flooding = e.settings[Setting::Flooding] != 0;
	for (auto &[id, c] : e.companies) if (c.head.built) g->heads[id] = {Metres(c.head.x), Metres(c.head.y)};
	for (auto &[id, s] : w.Stops()->all) if (s.only) g->only[id] = s.only;
	g->longest = w.Rail()->LongestOf(h.ask.company);
	if (h.ask.window == Window::Draw && h.ask.tab != 3) g->ride = RidingOn(w, h.ask.company, h.ask.tab == 0 ? rv::Kind::Track : rv::Kind::Road, Rail(std::clamp(Or(h.ask, 0, 0), 0, int(Rail::COUNT) - 1))); // The first choice of that window: L_SORT.
	if (h.ask.window == Window::ChangeTrack) for (auto &[id, t] : w.Rail()->trains) for (const Stretch &s : w.Rail()->ClaimOf(t)) g->busy.insert(s.edge);
	if (h.ask.window >= Window::PlaceStation && h.ask.window <= Window::PlaceAirport) for (auto &[id, s] : w.Stops()->all) if (s.company == h.ask.company) g->names[id] = s.name;
	if (h.ask.window == Window::PlaceHead) {
		const PlaceHead c = HeadOf(h.ask, h.at);
		if (const auto me = e.companies.find(h.ask.company); me != e.companies.end()) g->head_size = me->second.head.size;
		g->head = e.PlanHead(h.ask.company, c.x, c.y, w.AsOutside(), c.turn);
	}
	if (h.ask.window == Window::PlaceIndustry) {
		const FoundIndustry c = SiteOf(h.ask, h.at);
		g->no_site = FoundingNo(w, c.kind);
		if (Known(c.kind)) g->site = e.Plan(c.kind, c.x, c.y, w.Here(), c.turn, true);
	}
	if (h.ask.window == Window::PlaceTown) {
		/* As World::Found sees it: for no company, and with the towns as large as they are now. */
		g->around = w.Around(0);
		g->towns.clear();
		for (auto &[id, t] : w.Cities()->list) g->towns.push_back({id, t.name, t.Centre(), t.Radius(), t.people});
		g->town_rules = w.Cities()->rules; g->districts = w.Cities()->districts; g->next_town = w.Cities()->next_town;
	}
	if (h.ask.window == Window::Houses) g->house = w.Try(PutOf(h), g->no_house);
	if (h.ask.window == Window::Draw) if (const rv::Kept *k = DrawingOf(w, h.ask)) g->drawing = *k;
	if (h.ask.window == Window::Signs) for (auto &[id, s] : w.Signs()) if ((!s.own || s.company == h.ask.company) && (Vec2{Metres(s.x), Metres(s.y)} - h.at).Length() < 600 + h.far * 2) g->signs[id] = s;
	if (h.ask.window == Window::PlaceDock || (h.ask.window == Window::PlaceDepot && h.ask.tab >= 3)) {
		g->canals = w.Fleet()->Canals();
		/* A size that nobody has used yet takes some 25 ms on the largest map, so at most one at a time. */
		bool one = false;
		for (const rv::ShipModel &m : rv::ShipModels()) if (OnSale(m, g->year, g->climate) && !g->seas.contains(m.size) && (w.Fleet()->HasSea(m.size) || !one)) { one |= !w.Fleet()->HasSea(m.size); g->seas[m.size] = w.Fleet()->SeaFor(m.size); }
	}
	if (h.ask.window == Window::PlaceAirport) if (const PlaneModel *m = Farthest(w, h.ask.tab == 1)) g->flight = m->range;
	if (h.ask.window == Window::Points) for (auto &[id, x] : w.Air()->points) if (x.company == h.ask.company) g->air[id] = x;
	if (h.ask.window == Window::AddOrders) ClickOrder(w, h, g->ready);
	const char *asked = h.ask.kind == 1 && kit.window >= Window::Draw ? "demolishing" : kit.council;
	if (asked && !g->creative && !w.Tale().remove_all) if (const TownData *t = w.Cities()->At((h.ask.window == Window::ClearArea || h.ask.window == Window::River) && h.down ? (h.from + h.at) * 0.5 : h.at, 60)) g->council = w.Cities()->Refuses(t->id, h.ask.company, asked, e.settings[Setting::Councils]);
	return g;
}

/* ---------------------------------------------------------------- The list */

static Sheet MakeTools(const World &w, const Ask &ask);
static const std::vector<Kit> &OwnKits()
{
	static const std::vector<Kit> LIST = {{Window::Tools, "Tools", "Edit", "All tools to build with", Kit::Grip::None, nullptr, MakeTools, nullptr}};
	return LIST;
}
const std::vector<const std::vector<Kit> *> &Kits()
{
	static const std::vector<const std::vector<Kit> *> ALL = {&OwnKits(), &WayKits(), &LandKits(), &StopKits(), &BesideKits(), &OrderKits(), &PlaceKits(), &DrawKits(), &FoundKits()};
	return ALL;
}
static Sheet MakePanel(const World &w, const Ask &ask); ///< The window of a tool, with the favourites of the player.
const Kit *KitOf(Window window) { for (const auto *list : Kits()) for (const Kit &k : *list) if (k.window == window) return &k; return nullptr; }
const std::vector<Maker> &ToolWindows()
{
	static const std::vector<Maker> LIST = [] {
		std::vector<Maker> out;
		for (const auto *list : Kits()) for (const Kit &k : *list) out.push_back({k.window, k.name, k.window == Window::AddOrders ? k.panel : MakePanel, k.window == Window::Airfield || k.window == Window::AddOrders});
		return out;
	}();
	return LIST;
}
bool CanKeep(Window window)
{
	switch (window) {
		case Window::Draw: case Window::PlaceDepot: case Window::PlaceStation: case Window::PlaceStop: case Window::PlaceDock: case Window::PlaceAirport: case Window::Houses: return true;
		default: return false;
	}
}
std::string FavouriteName(const std::string &text)
{
	std::string out;
	for (const char c : text) if (uint8_t(c) >= 32 && c != 127) out += c;
	while (!out.empty() && out.back() == ' ') out.pop_back();
	size_t from = 0;
	while (from < out.size() && out[from] == ' ') from++;
	out = Cut(out, from);
	if (out.size() > 40) { out.resize(40); while (!out.empty() && (uint8_t(out.back()) & 0xc0) == 0x80) out.pop_back(); if (!out.empty() && uint8_t(out.back()) >= 0xc0) out.pop_back(); }
	return out;
}
/** What of the settings belongs to a favourite: not the direction, nor a drawing that goes on. */
static Favourite Settings(const Kit &k, const Ask &ask)
{
	Favourite f;
	f.window = int32_t(ask.window); f.about = ask.about; f.tab = ask.tab; f.filter = ask.filter;
	if (k.turn >= 0 && size_t(k.turn) < f.filter.size()) f.filter[size_t(k.turn)] = 0;
	if (ask.window == Window::Draw && f.filter.size() > DRAW_PLAN) f.filter[DRAW_PLAN] = 0;
	while (!f.filter.empty() && !f.filter.back()) f.filter.pop_back();
	return f;
}
/** Below the settings of a tool: the favourites of the player, and a button to keep these. */
static void AddFavourites(const Kit &k, const Ask &ask, Sheet &s)
{
	if (!ask.taste || !CanKeep(ask.window) || ask.kind == 1) return;
	const Favourite now = Settings(k, ask);
	Part p;
	p.kind = Part::Kind::Buttons; p.title = "Own favourites";
	int same = -1, count = 0;
	for (size_t i = 0; i < ask.taste->favourites.size(); i++) {
		const Favourite &f = ask.taste->favourites[i];
		if (f.window != now.window) continue;
		count++;
		Ask to = ask;
		to.about = f.about; to.tab = f.tab; to.filter = f.filter;
		if (k.turn >= 0 && ask.Filter(size_t(k.turn))) to = to.With(size_t(k.turn), ask.Filter(size_t(k.turn)));
		Button b = Press(900 + int32_t(i), s.icon, f.name, "Sets the tool as you kept it", Go(to));
		Favourite plain = now;
		plain.name = f.name;
		b.pressed = plain == f;
		if (b.pressed) same = int(i);
		p.buttons.push_back(std::move(b));
	}
	if (same >= 0) {
		Act a;
		Taste t = *ask.taste;
		t.favourites.erase(t.favourites.begin() + same);
		a.taste = std::move(t); a.done = "It is no longer a favourite";
		p.buttons.push_back(Press(990, "Bin", "", "No longer a favourite", std::move(a)));
	} else {
		Input in;
		in.need = Need::Text; in.question = "Name of this favourite"; in.text = s.title + " " + std::to_string(count + 1);
		Button b = Press(991, "Plus", count ? "" : "Keep these settings", "Keep the settings of this tool as a favourite, for every game", in, [taste = ask.taste, now](const Given &g) {
			Act a;
			Favourite f = now;
			f.name = FavouriteName(g.text);
			if (f.name.empty()) return a;
			Taste t = *taste;
			t.favourites.push_back(std::move(f));
			a.taste = std::move(t); a.done = "Kept as a favourite";
			return a;
		});
		p.buttons.push_back(Grey(std::move(b), size_t(count) >= FAVOURITES ? "Twelve for each tool is the most. Take one away first." : ""));
	}
	s.parts.push_back(std::move(p));
}
static Sheet MakePanel(const World &w, const Ask &ask)
{
	const Kit &k = *KitOf(ask.window);
	Sheet s = k.panel(w, ask);
	if (CanKeep(ask.window)) AddFavourites(k, ask, s);
	if (WashFor(ask) == Wash::Docks) { Part p = LegendOf(w, Wash::Docks); Part n; p.title = "Colours on the water"; n.rows = {Sentence("The numbers on the water are its depth in metres.", Tone::Dim)}; s.parts.push_back(std::move(p)); s.parts.push_back(std::move(n)); }
	/* Nothing else on the screen says how the hand gets empty. */
	if (k.grip != Kit::Grip::None && !s.gone) { Part p; p.rows = {Sentence("The right button puts the tool away.", Tone::Dim)}; s.parts.push_back(std::move(p)); }
	return s;
}

bool IsTool(Window window) { const Kit *k = KitOf(window); return k && k->grip != Kit::Grip::None; }
Wash WashFor(const Ask &tool)
{
	const bool water = tool.window == Window::PlaceDock || tool.window == Window::River || (tool.window == Window::PlaceDepot && tool.tab == 3) || (tool.window == Window::Mould && tool.tab == 1) || (tool.window == Window::Points && tool.about == uint32_t(BarItem::Buoy));
	return water ? Wash::Docks : Wash::None;
}
static bool Within(const std::vector<Vec3> &corners, Vec2 p)
{
	bool in = false;
	for (size_t i = 0, k = corners.size() - 1; i < corners.size(); k = i++) {
		const Vec3 &a = corners[i], &b = corners[k];
		if ((a.y > p.y) != (b.y > p.y) && p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x) in = !in;
	}
	return in;
}
/** Metres of water around the mouse, as numbers on it. They stand still while the mouse moves. */
static void AddDepths(const Ground &g, const Hand &h, Preview &p)
{
	if (!g.chart || !p.shown) return;
	double step = 2 * Chart::CELL;
	while (step < h.far * 0.09) step *= 2;
	for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) {
		const Vec2 q{(std::round(h.at.x / step) + x) * step, (std::round(h.at.y / step) + y) * step};
		const double deep = g.chart->Depth(q);
		if (deep <= 0 || (p.ghost && Within(p.ghost->outline.corners, q))) continue; // Under the dock itself no water stays.
		Mark m;
		m.shape = Mark::Shape::Word; m.tone = Tone::Normal; m.points = {{q.x, q.y, 0}}; m.text = Tenths(deep) + " m";
		p.marks.push_back(std::move(m));
	}
}
bool Turns(Window window) { const Kit *k = KitOf(window); return k && k->turns; }

/** All tools that are not on the bar of the game, in groups. */
static Sheet MakeTools(const World &, const Ask &ask)
{
	Sheet s;
	s.title = "Tools"; s.icon = "Edit"; s.company = ask.company;
	const std::pair<const char *, std::vector<Window>> GROUPS[] = {
		{"Tracks and roads", {Window::ChangeTrack, Window::ChangeRoad, Window::ChangeBridge, Window::Crossing, Window::CloseTrack, Window::Points, Window::Beside}},
		{"Land and water", {Window::ShapeLand, Window::Trees, Window::Land, Window::River, Window::Signs, Window::Objects, Window::Houses}},
		{"Stations", {Window::Improve, Window::Airfield}},
		{"Take away", {Window::ClearArea}},
	};
	for (const auto &[title, list] : GROUPS) {
		Part p;
		p.kind = Part::Kind::Buttons; p.title = title;
		for (Window x : list) {
			const Kit &k = *KitOf(x);
			Ask to = ask;
			to.window = x; to.filter.clear(); to.picked.clear(); to.tab = 0; to.about = to.other = 0; to.from = 0; to.find.clear();
			p.buttons.push_back(Press(int32_t(x), k.icon, k.name, k.tip, Go(to)));
		}
		s.parts.push_back(std::move(p));
	}
	Part last;
	last.kind = Part::Kind::Buttons;
	last.buttons.push_back(Press(1, "Undo", "Undo", "Takes back what you built last, within a minute", Send(ask, {By(ask, Undo{})}, "Taken back")));
	last.buttons.push_back(Press(2, "Redo", "Redo", "Builds again what you took back last", Send(ask, {By(ask, Redo{})}, "Built again")));
	s.parts.push_back(std::move(last));
	return s;
}

/* ---------------------------------------------------------------- Use */

/** How long, how high, how large: in the same words for every tool that pulls something or shapes the land. */
static void AddSizes(const Terrain &land, const Hand &h, const Kit &kit, Preview &p)
{
	if (!p.shown || h.ask.window == Window::Signs) return;
	Measured m;
	if (h.ask.window == Window::ShapeLand) {
		m = h.ends.size() == 2 ? Measured{} : h.ask.tab == 0 ? h.Pulls() ? AlongLand(land, h.from, h.at) : Measured{} : AtBrush(land, h.at, h.ask.Filter(0) > 0 ? h.ask.Filter(0) - 1 : kit.usual);
		if (h.ends.size() == 2) {
			const double far = (h.ends[1].XY() - h.ends[0].XY()).Length();
			m.length = far; m.rise = h.ends[1].z - h.ends[0].z; m.steepest = std::abs(*m.rise) / std::max(1.0, far);
		}
	} else if (kit.grip == Kit::Grip::Pull && h.Pulls()) {
		const bool area = h.ask.window == Window::Land || h.ask.window == Window::ChangeTrack || (h.ask.window == Window::ClearArea && h.ask.tab != 1);
		m = area ? OverArea(land, h.from, h.at) : AlongLand(land, h.from, h.at);
	}
	std::vector<Row> rows = m.Rows();
	p.facts.insert(p.facts.begin(), std::make_move_iterator(rows.begin()), std::make_move_iterator(rows.end()));
}

Hand Take(const World &, const Ask &ask) { Hand h; h.ask = ask; return h; }

static bool LeftBuilt(const Hand &h, Vec2 at, double far) { return (at - *h.built).Length() > std::max(2.0, far * 0.02); }

Thought Think(const World &w, const Hand &h)
{
	Thought t;
	const Kit *k = KitOf(h.ask.window);
	if (!k || !k->work || !w.Money() || (!h.over && !h.down && !h.line.ends) || (h.built && !LeftBuilt(h, h.at, h.far))) return t; // A whole line stays in the picture on the way to the button that builds it.
	t.work = [g = Moment(w, h, *k), h, k](const Terrain &land) {
		Preview p = k->grip == Kit::Grip::Brush && g->map && !g->map->Inside(h.at.x, h.at.y) ? Fail(k->name, "This is beyond the edge of the map.") : h.ask.kind == 1 && k->window >= Window::Draw && k->window <= Window::PlaceAirport ? TakeAway(*g, land, h) : k->work(*g, land, h);
		AddSizes(land, h, *k, p);
		if (WashFor(h.ask) == Wash::Docks) AddDepths(*g, h, p);
		if (p.lacks) for (Mark &m : p.marks) if (m.tone == Tone::Good) m.tone = Tone::Warning;
		if (h.ask.taste) Dress(*h.ask.taste, p);
		return p;
	};
	/* A new answer when the hand has moved by a quarter of a metre, when something was built, and every two seconds.
	 * A whole line stands still below the mouse, and is long: its ribbon is not made again for each move, and every ten seconds is enough for its price. */
	uint64_t key = 1469598103934665603ull;
	auto put = [&](uint64_t v) { key = (key ^ v) * 1099511628211ull; key ^= key >> 29; };
	Ask a = h.ask;
	put(uint64_t(a.window)); put(a.company); put(uint64_t(a.tab)); put(a.about); put(a.other); put(a.kind);
	for (int32_t f : a.filter) put(uint64_t(f) + 1);
	for (uint64_t p : a.picked) put(p);
	if (!h.line.ends) for (Vec2 p : {h.at, h.down ? h.from : h.at}) { put(uint64_t(std::llround(p.x * 4))); put(uint64_t(std::llround(p.y * 4))); }
	if (h.line.on) for (Vec2 p : {h.line.from, h.line.way, h.line.pin, h.line.turn}) { put(uint64_t(std::llround(p.x * 4))); put(uint64_t(std::llround(p.y * 4))); }
	put(uint64_t(h.line.on) | uint64_t(h.line.pulls) << 1 | uint64_t(h.line.leaves) << 2 | uint64_t(h.line.pinned) << 3 | uint64_t(h.line.arrives) << 4); put(uint64_t(std::llround(h.line.from_up * 100) + 100000));
	put(h.line.ends); put(uint64_t(h.line.grip + 1));
	for (Vec2 p : h.line.through) { put(uint64_t(std::llround(p.x * 4))); put(uint64_t(std::llround(p.y * 4))); }
	put(uint64_t(std::llround(h.line.to.x * 4))); put(uint64_t(std::llround(h.line.to.y * 4)));
	put(h.down); put(h.other); put(h.rests >= SEARCH_AFTER); put(h.held); put(h.ends.size());
	put(uint64_t(reinterpret_cast<uintptr_t>(w.Net().get()))); put(w.tick / (h.line.ends ? 200 : 40));
	t.key = key ? key : 1;
	return t;
}
Preview See(const World &w, const Hand &h) { const Thought t = Think(w, h); return t ? t.work(w.land) : Preview{}; }

/** Brushes work as long as the button is down. */
static void Stroke(const World &w, Reply &r, bool pressed, double seconds)
{
	Hand &h = r.hand;
	if (pressed) {
		h.started = true;
		/* Flat is as high as where the stroke began. */
		if (h.ask.window == Window::Mould) h.ends = {{h.at.x, h.at.y, w.land.Height(h.at.x, h.at.y)}};
		h.stroke = std::max(h.stroke + 1, 0x40000000u | uint32_t(w.tick & 0x3FFFFFFF));
	}
	if (!h.started) return;
	/* Trees come at once, so only where the brush has not been yet. */
	if (h.ask.window == Window::Trees) { if (!pressed && (h.at - h.from).Length() < Or(h.ask, 1, 30) * 0.7) return; h.from = h.at; }
	Hand look = h;
	look.level = seconds; // Only for the work: how long the brush has been in use.
	const Preview p = See(w, look);
	if (!p.ok) { if (pressed) r.say = p.problem; return; }
	r.act = Send(h.ask, p.commands);
	r.act.quiet = true;
}

std::string PriceWords(const Preview &p)
{
	if (!p.shown) return "Nothing would happen here.";
	const std::string what = p.what.empty() ? "" : p.what + ". ";
	if (p.lacks && p.cost) return what + "It costs " + Cash(*p.cost) + ". " + p.problem;
	if (!p.problem.empty()) return what + p.problem;
	if (!p.cost || *p.cost == 0) return what + "It costs nothing.";
	return what + (*p.cost < 0 ? "It brings in " + Cash(-*p.cost) : (p.most ? "It costs at most " : "It costs ") + Cash(*p.cost)) + ". Nothing was built.";
}

Reply Use(const World &w, const Hand &before, const Mouse &m)
{
	Hand hand = before;
	if (hand.built && ((m.down && !hand.down) || LeftBuilt(hand, m.at, m.far))) hand.built.reset();
	Reply r;
	r.hand = hand;
	Hand &h = r.hand;
	const Kit *k = KitOf(h.ask.window);
	const bool pressed = m.down && !hand.down && m.over, released = !m.down && hand.down;
	h.rests = m.over && !pressed && (m.at - hand.at).Length() < 1 ? hand.rests + m.seconds : 0;
	h.at = m.at; h.over = m.over; h.far = m.far; h.other = m.other;
	if (!k || !k->work || !w.Money()) { h.down = m.down; return r; }
	if (k->window == Window::Draw && h.ask.kind != 1) return UseLine(w, hand, m);
	/* What lies along the nearest road shows in the panel which way that is, and turning by hand begins there. */
	if (k->turns == 24 && m.over && !h.ask.Filter(size_t(k->turn))) {
		if (h.ask.window == Window::PlaceHead) { if (const Hit road = w.Net()->Nearest(m.at, 120, rv::Kind::Road); road.edge && road.distance > 1) h.ask.other = uint32_t(TurnOf(w.Net()->GetEdge(road.edge)->path.At(road.s) - m.at)); }
		else if (const auto way = WayNear(*w.Net(), m.at)) h.ask.other = uint32_t(TurnOf(*way));
	}
	if (pressed) { h.down = true; h.from = m.at; }
	/* A slope first needs its two ends. */
	if (h.ask.window == Window::ShapeLand && h.ask.tab == 0 && h.ends.size() < 2) {
		if (released && h.Pulls() && m.over) h.ends = {{h.from.x, h.from.y, w.land.Height(h.from.x, h.from.y)}, {h.at.x, h.at.y, w.land.Height(h.at.x, h.at.y)}};
		if (!m.down) h.down = h.started = false;
		return r;
	}
	if (k->grip == Kit::Grip::Brush) {
		if (!m.down) { h.down = h.started = false; if (h.ask.window == Window::Mould) h.ends.clear(); return r; }
		if (!h.down || !m.over) return r;
		Stroke(w, r, pressed, m.seconds);
		return r;
	}
	const bool pulls = k->grip == Kit::Grip::Pull && !(h.ask.kind == 1 && k->window >= Window::Draw && k->window <= Window::PlaceAirport && k->window != Window::PlaceSignals);
	if (!pulls && !pressed) { if (!m.down) h.down = false; return r; }
	if (pulls && !released) return r;
	/* Something happens now: the same as the preview shows. */
	const Preview p = See(w, h);
	h.down = m.down; h.held = 0;
	if (pulls && !m.over) return r; // Let go above a window: never mind.
	if (!p.ok) { r.say = p.problem; return r; }
	const Act act = Send(h.ask, p.commands);
	if (p.act) { r.act = *p.act; return r; }
	if (p.ask) { r.ask = p.ask; return r; }
	if (p.sure.empty()) { r.act = act; return r; }
	Input in;
	in.need = Need::Sure; in.question = p.sure;
	r.ask = Press(1, k->icon, "Yes", p.what, in, [act](const Given &) { return act; });
	return r;
}

bool Cancel(Hand &h)
{
	const bool any = h.down || !h.ends.empty() || h.line.on;
	h.line = {};
	h.down = h.started = false; h.held = 0; h.ends.clear();
	return any;
}
void Wheel(Hand &h, int steps)
{
	const Kit *k = KitOf(h.ask.window);
	if (!k || !steps) return;
	if (k->turns) { h.ask = Turned(h.ask, steps); return; }
	if (k->size < 0) return;
	double now = Or(h.ask, size_t(k->size), k->usual);
	now = steps > 0 ? std::max(now + 1, now * std::pow(1.15, steps)) : std::min(now - 1, now * std::pow(1.15, steps));
	h.ask = h.ask.With(size_t(k->size), std::clamp(int(std::lround(now)), k->least, k->most) + 1);
}

Ask Turned(const Ask &ask, int steps)
{
	const Kit *k = KitOf(ask.window);
	if (!k || !k->turns || !steps) return ask;
	const int now = ask.Filter(size_t(k->turn)), from = now > 0 ? now - 1 : k->turns == 24 ? int(ask.other % 24) : 0;
	return ask.With(size_t(k->turn), ((from + steps) % k->turns + k->turns) % k->turns + 1);
}
int TurnOf(Vec2 way) { return int((std::lround(Atan2(way.y, way.x) / STEP) + 48) % 24); }
std::optional<Vec2> WayNear(const Network &net, Vec2 p, double reach)
{
	Hit best;
	best.distance = reach;
	for (rv::Kind kind : {rv::Kind::Road, rv::Kind::Track}) if (const Hit h = net.Nearest(p, reach, kind); h.edge && h.distance < best.distance) best = h;
	if (!best.edge) return {};
	return net.GetEdge(best.edge)->path.Direction(best.s);
}
void KeyOn(Button &b, const Ask &ask, Deed deed)
{
	static const Taste USUAL;
	b.key = KeyText(ask.taste ? *ask.taste : USUAL, deed);
}
Button Pictured(int32_t id, const Ask &ask, size_t filter, int value, bool now, const char *picture, const char *icon, std::string text, std::string tip)
{
	Button b = Press(id, icon, std::move(text), std::move(tip), Go(ask.With(filter, value + 1)));
	b.pressed = now; b.picture = picture;
	return b;
}
void KeyNext(std::vector<Button> &list, const Ask &ask, Deed next, std::optional<Deed> back)
{
	const int n = int(list.size());
	int now = 0;
	while (now < n && !list[size_t(now)].pressed) now++;
	if (now == n) return;
	auto go = [&](int step, Deed deed) { for (int i = 1; i < n; i++) { int k = now + i * step; if (back) { if (k < 0 || k >= n) return; } else k %= n; if (list[size_t(k)].enabled) { KeyOn(list[size_t(k)], ask, deed); return; } } };
	go(1, next);
	if (back) go(-1, *back);
}

/* ---------------------------------------------------------------- Words */

Part Preview::Panel() const
{
	Part p;
	p.kind = Part::Kind::Facts; p.title = this->what;
	if (this->cost && *this->cost) p.rows.push_back(Fact(*this->cost < 0 ? "Comes back" : this->most ? "Price at most" : "Price", Say(Written(this->style, Cash(std::abs(*this->cost))), *this->cost < 0 ? Tone::Good : this->lacks ? Tone::Bad : Tone::Normal)));
	p.rows.insert(p.rows.end(), this->facts.begin(), this->facts.end());
	if (!this->problem.empty()) p.rows.push_back(Fact("", Say(this->problem, Tone::Bad)));
	for (size_t i = 0; i < p.rows.size(); i++) p.rows[i].key = i + 1;
	return p;
}
std::string Long(double m)
{
	if (m < 995) return std::to_string(std::lround(m)) + " m";
	const long tenths = std::lround(m / 100);
	return std::to_string(tenths / 10) + (tenths % 10 ? "." + std::to_string(tenths % 10) : "") + " km";
}
std::string Tenths(double v) { const long t = std::lround(v * 10); return std::to_string(t / 10) + "." + std::to_string(t % 10); }
std::string Many(int64_t n, const char *one, const char *many) { return Count(n) + " " + (n == 1 ? one : many); }

Preview Fail(std::string what, std::string problem, std::optional<Vec3> where)
{
	Preview p;
	p.shown = true; p.what = std::move(what); p.problem = std::move(problem);
	if (where && (where->x || where->y)) p.where = where;
	return p;
}
void Finish(const Ground &g, Preview &p, int64_t cost, bool ask_council)
{
	p.shown = true; p.cost = cost;
	if (ask_council && !g.council.empty()) p.problem = g.council;
	else { p.problem = g.purse.Words(cost); p.lacks = g.purse.Lacks(cost); }
	p.ok = p.problem.empty();
}

/* ---------------------------------------------------------------- Panels */

Button Menu(int32_t id, const Ask &ask, size_t filter, int usual, std::string tip, std::vector<Option> options)
{
	const int now = Or(ask, filter, usual);
	const char *icon = "Edit";
	std::string text = "Choose";
	for (Option &o : options) { o.now = o.value == now; if (o.now) { icon = o.icon; text = o.text; } }
	Input in;
	in.need = Need::Pick; in.question = tip; in.options = std::move(options);
	return Press(id, icon, text, std::move(tip), std::move(in), [ask, filter](const Given &g) { return Go(ask.With(filter, int32_t(g.number) + 1)); });
}
Button Toggle(int32_t id, const Ask &ask, size_t filter, bool usual, const char *icon, std::string text, std::string tip)
{
	const bool now = Yes(ask, filter, usual);
	Button b = Press(id, icon, std::move(text), std::move(tip), Go(ask.With(filter, now ? 1 : 2)));
	b.pressed = now;
	return b;
}
Button Slider(int32_t id, const Ask &ask, size_t filter, int usual, const char *icon, std::string text, std::string tip, int least, int most, int step, const char *unit, Measure measure)
{
	Input in;
	in.need = Need::Number; in.question = tip; in.number = std::clamp(Or(ask, filter, usual), least, most); in.least = least; in.most = most; in.step = step; in.measure = measure;
	Button b = Press(id, icon, std::move(text) + " " + std::to_string(in.number) + unit, std::move(tip), in, [ask, filter, least, most](const Given &g) { return Go(ask.With(filter, int32_t(std::clamp<int64_t>(g.number, least, most)) + 1)); });
	b.shape = Shape::Slider;
	return b;
}
Button Tab(int32_t id, const Ask &ask, int tab, const char *icon, std::string text, std::string tip)
{
	Ask to = ask;
	to.tab = tab;
	Button b = Press(id, icon, std::move(text), std::move(tip), Go(to));
	b.pressed = ask.tab == tab; b.shape = Shape::Tab;
	return b;
}
Sheet Panel(const Ask &ask, std::vector<Button> tabs, std::vector<Button> options, std::vector<std::string> help)
{
	const Kit &k = *KitOf(ask.window);
	Sheet s;
	s.title = k.name; s.icon = k.icon; s.company = ask.company;
	Ask home = ask;
	home.window = Window::Tools; home.filter.clear(); home.picked.clear(); home.tab = 0; home.about = home.other = 0;
	if (ask.window < Window::Draw || ask.window > Window::Mould) s.back = home;
	for (std::vector<Button> *list : {&tabs, &options}) if (!list->empty()) { Part p; p.kind = Part::Kind::Buttons; p.buttons = std::move(*list); s.parts.push_back(std::move(p)); }
	Part text;
	for (std::string &h : help) text.rows.push_back(Sentence(std::move(h), Tone::Dim));
	s.parts.push_back(std::move(text));
	return s;
}

/* ---------------------------------------------------------------- Marks */

Mark LineOf(const Edge &e, Tone tone, double from, double to)
{
	Mark m;
	m.tone = tone; m.wide = 2 * (e.kind == Kind::Canal ? CANAL_HALF : RulesOf(e).side); m.hangs = true;
	to = std::min(to, e.Length()); from = std::max(0.0, from);
	const int parts = std::max(1, int((to - from) / 4));
	for (int i = 0; i <= parts; i++) m.points.push_back(e.At(from + (to - from) * i / parts));
	return m;
}
Mark Edging(const Terrain &land, const std::vector<Vec3> &corners, Tone tone)
{
	Mark m;
	m.shape = Mark::Shape::Area; m.tone = tone; m.hangs = true; m.edge = true;
	/* It follows the land between the corners. */
	for (size_t i = 0; i < corners.size(); i++) {
		const Vec3 &a = corners[i], &b = corners[(i + 1) % corners.size()];
		const int parts = std::clamp(int((b.XY() - a.XY()).Length() / 12), 1, 60);
		for (int k = 0; k < parts; k++) { const Vec2 q = a.XY() + (b.XY() - a.XY()) * (double(k) / parts); m.points.push_back({q.x, q.y, std::max({Lerp(a.z, b.z, double(k) / parts), land.Height(q.x, q.y), land.Water(q.x, q.y)})}); }
	}
	return m;
}
void Frame(const Terrain &land, const Outline &o, Preview &p, bool warns)
{
	p.tone = p.ok ? warns ? Tone::Warning : Tone::Good : p.lacks ? Tone::Warning : Tone::Bad;
	if (!p.ok && !p.lacks && !o.blocked.empty()) {
		/* The problem names one reason. Here are all of them, because the red places are. */
		static const char *const NAMES[] = {"houses", "industries", "roads or tracks", "a station", "water", "land", "slopes", "land of others", "other things"};
		static_assert(std::size(NAMES) == size_t(Hindrance::Why::COUNT));
		p.blocked = o.blocked;
		std::string all;
		for (size_t i = 0; i < std::size(NAMES); i++) if (std::any_of(o.blocked.begin(), o.blocked.end(), [&](const Hindrance &b) { return size_t(b.why) == i; })) all += (all.empty() ? "" : ", ") + std::string(NAMES[i]);
		p.facts.push_back(Fact("Red on the land", Say(all, Tone::Bad)));
	}
	if (o.corners.size() < 3) return;
	p.marks.push_back(Edging(land, o.corners, p.tone));
	if (o.way.Length() < 0.5) return;
	const Vec2 side = o.way.Left();
	double left = 0, right = 0, deep = 0;
	for (const Vec3 &c : o.corners) { const Vec2 to = c.XY() - o.front.XY(); left = std::max(left, to.Dot(side)); right = std::max(right, -to.Dot(side)); deep = std::max(deep, -to.Dot(o.way)); }
	const double size = std::clamp(0.12 * std::max(left + right, deep), 14.0, 150.0);
	Mark m;
	m.shape = Mark::Shape::Arrow; m.tone = Tone::Normal; m.hangs = true;
	const auto add = [&](double along, double away) {
		const Vec2 from = o.front.XY() + side * along + o.way * away, to = from + o.way * size;
		const double z = std::max({o.front.z, land.Height(from.x, from.y), land.Height(to.x, to.y)}) + 0.5;
		m.points.insert(m.points.end(), {{from.x, from.y, z}, {to.x, to.y, z}});
	};
	/* A little away from the building, so that it is seen beside it. The front of a large airport is often not on the screen: then elsewhere along it, and at last on its ground. */
	for (const double away : {3.0, -deep * 0.3, -deep * 0.55, -deep * 0.8}) {
		add(0, away);
		for (const double part : {0.2, 0.4, 0.6, 0.8}) { add(left * part, away); add(-right * part, away); }
	}
	p.marks.push_back(std::move(m));
}
Mark Rect(Vec2 a, Vec2 b, Tone tone) { Mark m; m.shape = Mark::Shape::Area; m.tone = tone; m.points = {{a.x, a.y, 0}, {b.x, a.y, 0}, {b.x, b.y, 0}, {a.x, b.y, 0}}; return m; }
Mark Round(Vec2 p, double radius, Tone tone) { Mark m; m.shape = Mark::Shape::Circle; m.tone = tone; m.wide = radius; m.points = {{p.x, p.y, 0}}; return m; }
Mark Spot(Vec3 p, const char *icon, Tone tone, std::string text) { Mark m; m.shape = Mark::Shape::Spot; m.tone = tone; m.icon = icon; m.text = std::move(text); m.points = {p}; return m; }
Mark OfPad(const Corridor &pad, Tone tone) { Mark m; m.tone = tone; m.wide = 2 * pad.half_width; m.points = pad.line; m.hangs = true; return m; }

} // namespace rvui
