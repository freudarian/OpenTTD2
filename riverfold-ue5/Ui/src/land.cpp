// Riverfold: tools for land and water: an area to clear, brushes, trees, land to buy, signs and rivers.
#include "toolkit.h"
#include "rvui/measure.h"
#include "firm.h"
#include "rv/canal.h"
#include "rv/flood.h"
#include "rv/safe.h"
#include <algorithm>

namespace rvui {

using namespace rv;

/* ---------------------------------------------------------------- An area to clear */

static Sheet ClearPanel(const World &, const Ask &ask)
{
	std::vector<Button> options = {Toggle(10, ask, 0, true, "Street", "Roads", "Roads and walls go"), Toggle(11, ask, 1, true, "Track", "Tracks", "Tracks go, with their signals"), Toggle(12, ask, 2, true, "Canal", "Canals", "Canals go")};
	if (ask.tab == 0) {
		options.push_back(Toggle(13, ask, 3, true, "Station", "Stations", "Stations, stops and depots go"));
		options.push_back(Toggle(14, ask, 4, false, "House", "Buildings", "Houses of towns go. The council doesn't like that"));
		options.push_back(Toggle(15, ask, 5, false, "Trees", "Trees", "Trees go"));
	}
	return Panel(ask, {Tab(1, ask, 0, "Clear", "An area", "Everything in a rectangle"), Tab(2, ask, 1, "Track", "Along a line", "A part of one road, track or canal")}, std::move(options),
		{ask.tab ? "Pull along a road, track or canal: that part of it goes." : "Pull a rectangle. What is red goes, when you let go.", "Within a minute you can take it back with Undo."});
}
static Preview ClearWork(const Ground &g, const Terrain &, const Hand &h)
{
	Preview p;
	p.what = "Clear";
	if (!h.down) { p.shown = false; return p; }
	if (!h.Pulls()) return Fail("Clear", h.ask.tab ? "Pull along a line to choose a part of it." : "Pull a rectangle around what must go.");
	Clear c;
	c.ax = Mm(h.from.x); c.ay = Mm(h.from.y); c.bx = Mm(h.at.x); c.by = Mm(h.at.y);
	c.roads = Yes(h.ask, 0, true); c.tracks = Yes(h.ask, 1, true); c.canals = Yes(h.ask, 2, true);
	c.along = h.ask.tab == 1;
	c.stations = !c.along && Yes(h.ask, 3, true); c.buildings = !c.along && Yes(h.ask, 4, false); c.trees = !c.along && Yes(h.ask, 5, false);
	ClearPlan plan = PlanClear(*g.net, *g.around, c);
	const auto of_town = [&](const ClearPlan::Piece &x) { const Edge &e = *g.net->GetEdge(x.edge); return e.kind == Kind::Road && e.owner == 0; };
	/* The council keeps the houses and streets. The rest can still go. */
	std::string stays = plan.why;
	const bool council = !g.council.empty() && (!plan.buildings.empty() || std::any_of(plan.pieces.begin(), plan.pieces.end(), of_town));
	if (council) {
		plan.skipped += int(plan.buildings.size() + std::erase_if(plan.pieces, of_town));
		plan.buildings.clear();
		if (stays.empty()) stays = g.council;
		if (plan.pieces.empty() && plan.platforms.empty() && plan.depots.empty() && plan.yards.empty() && plan.harbours.empty() && plan.walls.empty() && plan.marks.empty() && !c.trees) return Fail("Clear", g.council);
	}
	const size_t woods = c.trees ? g.around->woods->In({std::min(h.from.x, h.at.x), std::min(h.from.y, h.at.y)}, {std::max(h.from.x, h.at.x), std::max(h.from.y, h.at.y)}).size() : 0;
	if (plan.ok && !woods && plan.pieces.empty() && plan.platforms.empty() && plan.depots.empty() && plan.yards.empty() && plan.harbours.empty() && plan.walls.empty() && plan.marks.empty() && plan.buildings.empty()) return Fail("Clear", stays.empty() ? "There is nothing to clear here." : stays);
	const Vec2 low{std::min(h.from.x, h.at.x), std::min(h.from.y, h.at.y)}, high{std::max(h.from.x, h.at.x), std::max(h.from.y, h.at.y)};
	if (!plan.ok) { p = Fail("Clear", plan.problem); if (!c.along) p.marks.push_back(Rect(low, high, Tone::Normal)); return p; }
	if (!c.along) p.marks.push_back(Rect(low, high, Tone::Bad));
	double metres = 0;
	for (const ClearPlan::Piece &x : plan.pieces) { p.marks.push_back(LineOf(*g.net->GetEdge(x.edge), Tone::Bad, x.from, x.to)); metres += x.to - x.from; }
	for (Vec2 m : plan.marks) p.marks.push_back(Round(m, 6, Tone::Bad));
	const Layout &l = *g.around->layout;
	for (uint32_t id : plan.platforms) if (auto s = l.slabs.find(id); s != l.slabs.end()) for (const Corridor &pad : PadsOf(s->second)) p.marks.push_back(OfPad(pad, Tone::Bad)); else if (auto b = l.berths.find(id); b != l.berths.end()) p.marks.push_back(Round(b->second.line[b->second.line.size() / 2], 8, Tone::Bad));
	for (uint32_t id : plan.depots) for (const Corridor &pad : PadsOf(rv::ItemOf(g.around->rails->depots, id))) p.marks.push_back(OfPad(pad, Tone::Bad));
	for (uint32_t id : plan.yards) for (const Corridor &pad : PadsOf(rv::ItemOf(g.around->streets->yards, id))) p.marks.push_back(OfPad(pad, Tone::Bad));
	if (!plan.buildings.empty()) for (const BuildingPtr &b : g.around->buildings->Near(low, high)) if (std::binary_search(plan.buildings.begin(), plan.buildings.end(), b->id)) p.marks.push_back(Round(b->p.XY(), 9, Tone::Bad));
	int64_t cost = plan.cost;
	const size_t stops = plan.platforms.size(), sheds = plan.depots.size() + plan.yards.size() + plan.harbours.size();
	if (metres >= 1) p.facts.push_back(Fact("Roads and tracks", Number(metres, Measure::Metres)));
	if (stops) p.facts.push_back(Fact("Platforms and stops", Number(double(stops), Measure::Count, Tone::Warning)));
	if (sheds) p.facts.push_back(Fact("Depots", Number(double(sheds), Measure::Count, Tone::Warning)));
	if (!plan.buildings.empty()) p.facts.push_back(Fact("Buildings", Number(double(plan.buildings.size()), Measure::Count, Tone::Warning)));
	if (c.trees) { cost += g.Cost(int64_t(woods) * TREE_PRICE); p.facts.push_back(Fact("Trees", Number(double(woods), Measure::Count))); }
	if (plan.skipped) p.facts.push_back(Fact("Stays", Say(Many(plan.skipped, "thing", "things") + ". " + stays, Tone::Warning)));
	Finish(g, p, cost, false);
	p.most = true;
	if (!plan.buildings.empty() || stops || sheds) p.sure = "This takes away " + (stops + sheds ? Many(int64_t(stops + sheds), "part of a station or depot", "parts of stations and depots") : std::string()) + (stops + sheds && !plan.buildings.empty() ? " and " : "") + (plan.buildings.empty() ? "" : Many(int64_t(plan.buildings.size()), "building", "buildings")) + ". Go on?";
	p.commands = {By(h.ask, c)};
	return p;
}

/* ---------------------------------------------------------------- Brushes */

static Sheet ShapePanel(const World &w, const Ask &ask)
{
	std::vector<Button> tabs = {Tab(1, ask, 0, "Slope", "Slope", "An even slope from one place to another"), Tab(2, ask, 1, "Terrace", "Terraces", "Level steps with banks of grass"), Tab(3, ask, 2, "Cliff", "Cliffs", "Level steps with walls of rock"), Tab(4, ask, 3, "Beach", "Beach", "A gentle shore of sand"),
		Grey(Tab(5, ask, 4, "Design", "Ground", "Paint desert, rocks or green land"), w.Creative() ? "" : "Only possible in Creative.")};
	if (ask.tab == 4) return Panel(ask, std::move(tabs), {Menu(13, ask, 3, int(GroundPaint::Desert), "What to paint", {{int(GroundPaint::Desert), "Beach", "Desert"}, {int(GroundPaint::Rock), "Cliff", "Rocks"}, {int(GroundPaint::Green), "Plant", w.Map() && w.Map()->Choices().climate == Climate::South ? "Rainforest" : "Green land"}, {int(GroundPaint::AsMade), "Undo", "As the map was"}}),
		Slider(10, ask, 0, 45, "Look", "Size", "How wide the brush is. Ctrl and the wheel do the same", 8, 200, 1, " m")}, {"Keep the button down and move.", "Trees go where you paint desert or rocks. In the south a town in the desert needs water and food to grow."});
	std::vector<Button> options = {Slider(10, ask, 0, 45, "Look", "Size", "How wide the brush is. Ctrl and the wheel do the same", 8, 200, 1, " m"), Slider(11, ask, 1, 100, "Fast", "Strength", "How fast it works", 25, 400, 25, "%", Measure::Percent)};
	if (ask.tab == 1 || ask.tab == 2) options.push_back(Slider(12, ask, 2, 6, "Cliff", "Steps", "How high each step is", 1, 40, 1, " m"));
	static const char *const HELP[] = {"First pull from the beginning of the slope to its end. Then brush between them. The right button begins again.", "Keep the button down and move over a hill.", "Keep the button down and move over a hill.", "Keep the button down at a shore, on land and in the water."};
	return Panel(ask, std::move(tabs), std::move(options), {HELP[std::clamp(ask.tab, 0, 3)], "Moving earth costs more, the higher or deeper you go."});
}
static double WaterNear(const Terrain &land, Vec2 p, double reach)
{
	for (double r = 0; r <= reach; r += std::max(4.0, reach / 6)) for (int k = 0; k < (r > 0 ? 16 : 1); k++) {
		const Vec2 q = p + Vec2{Cos(k * PI / 8), Sin(k * PI / 8)} * r;
		if (const double w = land.Water(q.x, q.y); w != Terrain::NO_WATER) return w;
	}
	return Terrain::NO_WATER;
}
void WarnOfWater(const Ground &g, const Terrain &land, Vec2 at, double radius, std::optional<double> down_to, Preview &p)
{
	constexpr double DEEP = 8; // Metres. Who would have to dig deeper than that hears nothing yet.
	if (!g.flooding || !p.ok) return;
	const FloodPlan plan = FloodIf(land, at, radius);
	if (!plan.wet) return;
	double lowest = 1e9;
	const double step = std::max(2.0, radius / 12);
	for (double y = -radius; y <= radius; y += step) for (double x = -radius; x <= radius; x += step) if (const Vec2 q = at + Vec2{x, y}; x * x + y * y < radius * radius && land.Water(q.x, q.y) == Terrain::NO_WATER) lowest = std::min(lowest, land.Height(q.x, q.y));
	const double left = lowest - plan.level;
	if (left > DEEP || (down_to && *down_to >= plan.level)) return;
	/* How much of it lies outside the brush. */
	std::vector<Vec2> beside;
	for (int32_t b : plan.blocks) if (const Vec2 q = MiddleOf(b); (q - at).Length() > radius && land.Water(q.x, q.y) == Terrain::NO_WATER) beside.push_back(q);
	const std::string when = left < 0.5 ? "a little deeper, and " : std::to_string(int(std::ceil(left))) + " m deeper, and ";
	if (plan.away) p.facts.push_back(Fact("Look out", Say(when + "the water would run away over the land. The ground stays as it is then", Tone::Bad)));
	else p.facts.push_back(Fact("Look out", Say(when + "water runs in" + (beside.size() > 60 ? ", also over " + std::to_string(std::lround(double(beside.size()) * FLOOD_BLOCK * FLOOD_BLOCK / 10000 + 0.5)) + " hectares beside it" : ""), Tone::Warning)));
	/* Where it goes: a stripe for each row of blocks that lie beside each other. */
	std::sort(beside.begin(), beside.end(), [](Vec2 a, Vec2 b) { return a.y != b.y ? a.y < b.y : a.x < b.x; });
	constexpr double HALF = FLOOD_BLOCK / 2.0;
	for (size_t i = 0, from = 0, rows = 0; i < beside.size() && rows < 400; i++) if (i + 1 == beside.size() || beside[i + 1].y != beside[i].y || beside[i + 1].x > beside[i].x + FLOOD_BLOCK + 0.5) {
		p.marks.push_back(Rect(beside[from] - Vec2{HALF, HALF}, beside[i] + Vec2{HALF, HALF}, Tone::Warning));
		from = i + 1; rows++;
	}
}
/** While it works, Hand::level holds the seconds of this frame. */
static Preview ShapeWork(const Ground &g, const Terrain &land, const Hand &h)
{
	if (h.ask.tab == 4) {
		if (!g.creative) return Fail("Paint the ground", "This is only possible in Creative.");
		const int radius = std::clamp(Or(h.ask, 0, 45), 8, 200);
		Preview p;
		p.shown = p.ok = true; p.what = "Paint the ground"; p.marks = {Round(h.at, radius, Tone::Good)};
		p.commands = {By(h.ask, PaintGround{Mm(h.at.x), Mm(h.at.y), radius * 1000, GroundPaint(std::clamp(Or(h.ask, 3, int(GroundPaint::Desert)), 0, int(GroundPaint::COUNT) - 1)), h.stroke})};
		return p;
	}
	static const Brush BRUSHES[] = {Brush::Slope, Brush::Terrace, Brush::Cliff, Brush::Beach};
	static const char *const NAMES[] = {"A slope", "Terraces", "Cliffs", "A beach"};
	const int tab = std::clamp(h.ask.tab, 0, 3);
	const double radius = std::clamp(Or(h.ask, 0, 45), 8, 200);
	Preview p;
	p.shown = true; p.what = NAMES[tab]; p.marks = {Round(h.at, radius, Tone::Normal)};
	Sculpt c;
	c.brush = BRUSHES[tab];
	c.x = Mm(h.at.x); c.y = Mm(h.at.y); c.radius = Mm(radius); c.strength = std::clamp(Or(h.ask, 1, 100), 25, 400) * 10;
	c.microseconds = int32_t(std::clamp(h.level, 0.0, 0.1) * 1e6); c.stroke = h.stroke;
	auto top = [&](Vec2 q) { return Vec3{q.x, q.y, land.Height(q.x, q.y)}; };
	if (tab == 0) {
		if (h.ends.size() < 2) {
			if (h.down) { p.marks.push_back({Mark::Shape::Line, {top(h.from), top(h.at)}, 2, Tone::Good, true}); }
			p.problem = "Pull from the beginning of the slope to its end.";
			return p;
		}
		const Vec3 a = h.ends[0], b = h.ends[1];
		p.marks.push_back({Mark::Shape::Line, {a, b}, 2, Tone::Good, true});
		c.from_x = Mm(a.x); c.from_y = Mm(a.y); c.level = Mm(a.z); c.to_x = Mm(b.x); c.to_y = Mm(b.y); c.to_level = Mm(b.z);
	} else if (tab == 3) {
		const double water = WaterNear(land, h.at, radius + 20);
		if (water == Terrain::NO_WATER) { p.problem = "There is no water near this place."; p.where = top(h.at); return p; }
		c.level = Mm(water);
	} else c.level = std::clamp(Or(h.ask, 2, 6), 1, 40) * 1000;
	p.problem = g.council; p.ok = p.problem.empty();
	if (tab == 0) WarnOfWater(g, land, h.at, radius, std::min(h.ends[0].z, h.ends[1].z), p);
	p.commands = {By(h.ask, c)};
	return p;
}

/* ---------------------------------------------------------------- Trees */

static const char *TreeName(int kind)
{
	static const char *const NAMES[] = {"Broad trees", "Tall trees", "Pines", "Bushes", "Willows", "Spruces", "Birches", "Palms", "Acacias", "Cactuses", "Jungle trees", "Lollipop trees", "Cone trees"};
	return kind < int(TreeKind::COUNT) ? NAMES[kind] : "What grows here";
}
static Sheet TreePanel(const World &w, const Ask &ask)
{
	std::vector<Button> options;
	if (ask.tab == 0) {
		std::vector<Option> kinds = {{int(TreeKind::Mix), "Dice", TreeName(255), true, "", false, -1}};
		const bool toys = w.Map() && w.Map()->Choices().climate == Climate::Toy;
		for (int i = 0; i < int(TreeKind::COUNT); i++) if (toys || (i != int(TreeKind::Lolly) && i != int(TreeKind::Cone))) kinds.push_back({i, "Trees", TreeName(i), true, "", false, -1});
		options.push_back(Menu(10, ask, 0, int(TreeKind::Mix), "Which trees", kinds));
		options.push_back(Slider(11, ask, 2, 50, "Trees", "Dense", "How close together they stand", 5, 100, 5, "%", Measure::Percent));
	}
	options.push_back(Slider(12, ask, 1, 30, "Look", "Size", "How wide the brush is. Ctrl and the wheel do the same", 5, 200, 1, " m"));
	return Panel(ask, {Tab(1, ask, 0, "Plant", "Plant", "Plant trees"), Tab(2, ask, 1, "Fell", "Fell", "Fell trees")}, std::move(options), {"Click, or keep the button down and move.", "Towns like trees near them, and remember it when you fell them."});
}
static Preview TreeWork(const Ground &g, const Terrain &, const Hand &h)
{
	const double radius = std::clamp(Or(h.ask, 1, 30), 5, 200);
	const bool fell = h.ask.tab == 1;
	const int now = g.around->woods->Count({Metres(Mm(h.at.x)), Metres(Mm(h.at.y))}, radius); // A tree on the edge counts as in the command.
	Preview p;
	p.shown = true; p.what = fell ? "Fell trees" : "Plant trees"; p.marks = {Round(h.at, radius, fell ? Tone::Bad : Tone::Good)};
	p.facts = {Fact("Trees here", Number(now, Measure::Count))};
	if (fell && !now) { p.problem = "There are no trees here."; return p; }
	if (std::string no = g.around->lands ? g.NotYours(g.around->lands->At(h.at)) : ""; !no.empty()) { p.problem = no; return p; }
	if (fell) Finish(g, p, g.Cost(int64_t(now) * TREE_PRICE), false);
	else { Finish(g, p, g.Cost(World::PLANT_PRICE), false); p.facts.push_back(Fact("Each new tree", Say(Cash(*p.cost)))); p.cost.reset(); }
	if (fell) p.commands = {By(h.ask, FellTrees{Mm(h.at.x), Mm(h.at.y), Mm(radius)})};
	else {
		PlantTrees c;
		c.x = Mm(h.at.x); c.y = Mm(h.at.y); c.radius = Mm(radius); c.thick = std::clamp(Or(h.ask, 2, 50), 1, 100);
		const int kind = Or(h.ask, 0, int(TreeKind::Mix));
		c.kind = kind < int(TreeKind::COUNT) ? TreeKind(kind) : TreeKind::Mix;
		p.commands = {By(h.ask, c)};
	}
	return p;
}

/* ---------------------------------------------------------------- Land to buy */

static Sheet LandPanel(const World &w, const Ask &ask)
{
	int64_t mine = 0;
	for (auto &[at, who] : w.Bought()->owner) mine += who == ask.company;
	const double hectares = double(mine) * Lands::SQUARE * Lands::SQUARE / 10000;
	Sheet s = Panel(ask, {Tab(1, ask, 0, "BuyLand", "Buy", "Keep land free for yourself"), Tab(2, ask, 1, "Sell", "Sell", "Half of the price comes back")}, {}, {"Pull a rectangle.", "On your land nobody else can build. They can only cross it with bridges and tunnels, and towns do not grow there."});
	Part facts;
	facts.kind = Part::Kind::Facts;
	facts.rows = {Fact("You own", Say(std::to_string(std::lround(hectares)) + " hectares")), Fact("Price of a hectare", Say(Cash(w.Money()->Cost(LAND_PRICE * 10000 / (Lands::SQUARE * Lands::SQUARE))))), Fact("In a town", Say("five times as much"))};
	for (size_t i = 0; i < facts.rows.size(); i++) facts.rows[i].key = i + 1;
	s.parts.push_back(std::move(facts));
	return s;
}
/** Squares in a row become one area. */
static void Runs(std::vector<Mark> &marks, const std::vector<Vec2> &squares, Tone tone, uint8_t company)
{
	const double half = Lands::SQUARE / 2.0;
	for (size_t i = 0, from = 0; i < squares.size(); i++) if (i + 1 == squares.size() || squares[i + 1].y != squares[i].y || squares[i + 1].x > squares[i].x + Lands::SQUARE + 0.5) {
		Mark m = Rect(squares[from] - Vec2{half, half}, squares[i] + Vec2{half, half}, tone);
		m.company = company;
		marks.push_back(std::move(m));
		from = i + 1;
	}
}
static Preview LandWork(const Ground &g, const Terrain &land, const Hand &h)
{
	const Lands &lands = *g.around->lands;
	Preview p;
	const bool sell = h.ask.tab == 1;
	p.shown = true; p.what = sell ? "Sell land" : "Buy land";
	/* What is owned near the mouse. */
	std::map<uint8_t, std::vector<Vec2>> owned;
	for (auto &[at, who] : lands.owner) if (const Vec2 m = Lands::MiddleOf(at); std::abs(m.x - h.at.x) < 800 && std::abs(m.y - h.at.y) < 800) owned[who].push_back(m);
	for (auto &[who, squares] : owned) Runs(p.marks, squares, Tone::Company, who);
	/* In whole millimetres, as the command has them: at the edge of a square that decides whether it belongs to it. */
	const Vec2 a = h.down ? h.from : h.at, one{Mm(a.x) / 1000.0, Mm(a.y) / 1000.0}, two{Mm(h.at.x) / 1000.0, Mm(h.at.y) / 1000.0}, low{std::min(one.x, two.x), std::min(one.y, two.y)}, high{std::max(one.x, two.x), std::max(one.y, two.y)};
	if (high.x - low.x > CLEAR_MOST || high.y - low.y > CLEAR_MOST) { p.problem = "This area is too large. Choose at most 2 km at once."; return p; }
	const Place place = g.At(land);
	const Vec2 far{LONGEST + Lands::SQUARE, LONGEST + Lands::SQUARE}, square{Lands::SQUARE, Lands::SQUARE};
	const std::vector<Paved> paved = PavedIn(place.layout, place.rails, place.streets, low - far, high + far);
	std::vector<Vec2> good;
	int64_t cost = 0;
	int full = 0, poor = 0;
	const Vec2 start = Lands::MiddleOf(std::max(0, Lands::PlaceOf(low)));
	for (double y = start.y; y - Lands::SQUARE / 2.0 <= high.y; y += Lands::SQUARE) for (double x = start.x; x - Lands::SQUARE / 2.0 <= high.x; x += Lands::SQUARE) {
		const Vec2 m{x, y}, from = m - square * 0.5, to = m + square * 0.5;
		if (Lands::PlaceOf(m) < 0 || !g.map->Inside(x, y, 8)) continue;
		const uint8_t owner = lands.At(m);
		if (sell) { if (owner == g.company) { good.push_back(m); cost -= LAND_PRICE / 2; } continue; }
		if (MarkAt(g.map.get(), &lands, m, 8)) { full++; continue; }
		if (owner == g.company) continue;
		int64_t price = LAND_PRICE;
		for (const TownSpot &t : g.towns) if ((t.centre - m).Length() < t.radius + 30) { price *= 5; break; }
		bool free = owner == 0 && !place.Wet(m);
		auto inside = [&](Vec2 q, double room) { return q.x > from.x - room && q.y > from.y - room && q.x < to.x + room && q.y < to.y + room; };
		if (free) for (uint32_t id : g.net->Near(from.x - 11, from.y - 11, to.x + 11, to.y + 11)) {
			const Edge &e = *g.net->GetEdge(id);
			if (e.owner == g.company) continue;
			for (size_t i = 0; i < e.line.size() && free; i++) free = e.bridge[i] || !inside(e.line[i], RulesOf(e).side);
		}
		if (free) for (const BuildingPtr &b : g.around->buildings->Near(from - far, to + far)) free &= b->Distance(m) > Lands::SQUARE * 0.71;
		if (free) for (const SitePtr &s : *g.around->sites) free &= s->Distance(m) > Lands::SQUARE * 0.71;
		if (free) for (const Paved &q : paved) free &= (q.p - m).Length() > q.radius + Lands::SQUARE * 0.71;
		if (!free) { full++; continue; }
		if (g.purse.Lacks(g.Cost(cost + price))) { poor++; continue; }
		good.push_back(m);
		cost += price;
	}
	if (good.empty()) { p.problem = sell ? "You own no land here." : poor ? "You cannot pay for this land." : full ? "This land is not empty, or it belongs to somebody." : "You own this land already."; return p; }
	Runs(p.marks, good, sell ? Tone::Bad : Tone::Good, 0);
	p.facts.push_back(Fact(sell ? "To sell" : "To buy", Say(AreaText(double(good.size()) * Lands::SQUARE * Lands::SQUARE))));
	if (full) p.facts.push_back(Fact("Left out", Say(Many(full, "square is", "squares are") + " not free", Tone::Warning)));
	if (poor) p.facts.push_back(Fact("Left out", Say("no money for " + Many(poor, "square", "squares"), Tone::Warning)));
	Finish(g, p, g.Cost(cost), false);
	p.commands = {By(h.ask, BuyLand{Mm(a.x), Mm(a.y), Mm(h.at.x), Mm(h.at.y), sell})};
	return p;
}

/* ---------------------------------------------------------------- Signs */

/** The colours of a sign: 0 is that of the company. */
static std::vector<Option> SignColours(int now)
{
	std::vector<Option> out{{0, "Companies", "Of the company"}};
	for (int i = 0; i < COLOURS; i++) { out.push_back({i + 1, "", PaintName(i)}); out.back().colour = i; }
	for (Option &o : out) o.now = o.value == now;
	return out;
}
static Sheet SignPanel(const World &w, const Ask &ask)
{
	Sheet s = Panel(ask, {}, {Toggle(10, ask, 0, false, "Hidden", "Only for us", "Other companies do not see new signs"), Choice(11, ask, 1, "Colours", "Of the company", "The colour of new signs", SignColours(std::clamp(ask.Filter(1), 0, COLOURS)))}, {"Click on the land to put a sign there. Click on one of your signs to change it.", "Pull a sign to move it."});
	Part table;
	table.kind = Part::Kind::Table; table.title = "Your signs"; table.empty = "You have no signs yet.";
	table.columns = {Title(ask, 0, "Sign", "A long name for a place", false, true)};
	std::vector<Item> items;
	for (auto &[id, x] : w.Signs()) if (x.company == ask.company && Found(x.text, ask.find)) items.push_back({id, 0, Lower(x.text)});
	Choose(items, ask, false, table);
	for (const Item &i : items) {
		const Sign &x = rv::ItemOf(w.Signs(), uint32_t(i.key));
		Row r;
		r.key = i.key; r.cells = {Say(x.text)}; r.cells[0].icon = x.own ? "Hidden" : "Sign";
		Act go;
		go.look = Look{{Metres(x.x), Metres(x.y)}, 400};
		r.act = go;
		if (x.colour) r.cells[0].colour = x.colour - 1;
		Input paint;
		paint.need = Need::Pick; paint.question = "The colour of this sign"; paint.options = SignColours(x.colour);
		r.buttons = {Press(2, "Colours", "", "Another colour", paint, [ask, x](const Given &g) { return Send(ask, {By(ask, PutSign{x.id, x.x, x.y, x.text, x.own, uint8_t(g.number)})}); }), Press(1, "Bin", "", "Take this sign away", Send(ask, {By(ask, PutSign{x.id, x.x, x.y, "", x.own})}, "The sign is gone"))};
		table.rows.push_back(std::move(r));
	}
	s.from = table.from;
	s.parts.push_back(std::move(table));
	return s;
}
static Preview SignWork(const Ground &g, const Terrain &, const Hand &h)
{
	const double reach = std::max(8.0, h.far * 0.03);
	auto at = [](const Sign &s) { return Vec2{Metres(s.x), Metres(s.y)}; };
	const Vec2 start = h.down ? h.from : h.at;
	const Sign *near = nullptr;
	for (auto &[id, s] : g.signs) if (s.company == g.company && (at(s) - start).Length() < (near ? (at(*near) - start).Length() : reach)) near = &s;
	Preview p;
	p.shown = p.ok = true;
	if (g.map && !g.map->Inside(h.at.x, h.at.y)) return Fail("A sign", "This is beyond the edge of the map.");
	if (near && h.Pulls()) {
		p.what = "Move \"" + near->text + "\""; p.marks = {Spot({h.at.x, h.at.y, 0}, "Sign", Tone::Good, near->text)};
		p.commands = {By(h.ask, PutSign{near->id, Mm(h.at.x), Mm(h.at.y), near->text, near->own, near->colour})};
		return p;
	}
	const Sign now = near ? *near : Sign{0, g.company, Mm(h.at.x), Mm(h.at.y), "", Yes(h.ask, 0, false), uint8_t(std::clamp(h.ask.Filter(1), 0, COLOURS))};
	p.what = near ? near->text : "A new sign";
	p.marks = {Spot({Metres(now.x), Metres(now.y), 0}, "Sign", Tone::Good, now.text)};
	Input in;
	in.need = Need::Text; in.question = near ? "Other words. Leave it empty to take the sign away" : "What must stand on the sign?"; in.text = now.text; in.filled = !near;
	p.ask = Press(1, "Sign", near ? "Change" : "Put it here", near ? "Other words on this sign" : "A sign on this place", in, [ask = h.ask, now](const Given &given) { return Send(ask, {By(ask, PutSign{now.id, now.x, now.y, given.text, now.own, now.colour})}); });
	return p;
}

/* ---------------------------------------------------------------- Rivers */

static Sheet RiverPanel(const World &w, const Ask &ask)
{
	const bool fresh = ask.tab == 1;
	return Panel(ask, {Tab(1, ask, 0, "River", "Deepen", "Make a river wider and deeper, for ships"), Grey(Tab(2, ask, 1, "Plus", "New river", "Draw a river where there is none"), w.Creative() ? "" : "Only possible in Creative.")},
		{Slider(10, ask, 0, 30, "River", "Width", fresh ? "How wide the river becomes. It begins as a small stream" : "How wide the water becomes. Where it is wider, it stays so", RIVER_LEAST, RIVER_WIDEST, 1, " m"), Slider(11, ask, 1, 4, "Down", "Depth", "How deep the water becomes. Large ships need more", 2, RIVER_DEEPEST / 10, 1, " m")},
		fresh ? std::vector<std::string>{"Pull from the spring to the sea, a lake or another river.", "The river finds its own way through the valleys."} : std::vector<std::string>{"Pull along a river, from one place to another.", "Then larger ships can come through. Bridges above it do not become higher."});
}
static Preview RiverWork(const Ground &g, const Terrain &land, const Hand &h)
{
	Preview p;
	const bool fresh = h.ask.tab == 1;
	const char *const what = fresh ? "A new river" : "Deepen a river";
	if (!h.Pulls()) return Fail(what, fresh ? "Pull from the spring to the sea, a lake or another river." : "Pull along a river.");
	const RiverDraft d{Mm(h.from.x), Mm(h.from.y), Mm(h.at.x), Mm(h.at.y), std::clamp(Or(h.ask, 0, 30), RIVER_LEAST, RIVER_WIDEST), std::clamp(Or(h.ask, 1, 4), 1, RIVER_DEEPEST / 10) * 10, fresh};
	const RiverPlan plan = PlanRiver(land, *g.net, d, *g.around);
	if (!plan.ok) return Fail(what, plan.problem, plan.where);
	p.what = (fresh ? "A river of " : "Deepen ") + Long(plan.length) + (fresh ? "" : " of river");
	Mark m;
	m.points = plan.line; m.hangs = true;
	for (double half : plan.half) m.wide = std::max(m.wide, half * 2);
	p.marks = {m};
	if (plan.trees) p.facts.push_back(Fact("Trees to fell", Number(plan.trees, Measure::Count)));
	Finish(g, p, plan.cost);
	p.commands = {By(h.ask, DeepenRiver{d})};
	return p;
}

/* ---------------------------------------------------------------- Objects */

/** What can be placed here: by companies, or in Creative by anybody. */
static std::vector<int> Placeable(bool creative)
{
	std::vector<int> out;
	for (int i = 0; i < int(rv::Beyond<LandmarkKind>()); i++) if (rv::Known(LandmarkKind(i)) && (creative || SpecOf(LandmarkKind(i)).build)) out.push_back(i);
	return out;
}
static int ObjectOf(const Ask &ask, const std::vector<int> &all) { const int now = Or(ask, 0, all[0]); return std::find(all.begin(), all.end(), now) == all.end() ? all[0] : now; }
static Sheet ObjectPanel(const World &w, const Ask &ask)
{
	const bool creative = w.Money()->settings[Setting::Creative] != 0;
	const std::vector<int> all = Placeable(creative);
	if (all.empty()) return Panel(ask, {}, {}, {"There is nothing to place in this game. Add-ons can bring objects. In Creative there are also lighthouses and transmitters."});
	const int32_t year = w.Money()->Today().year;
	std::vector<Option> kinds;
	for (int i : all) {
		const MarkSpec &spec = SpecOf(LandmarkKind(i));
		const bool can = creative || (year >= spec.from && year <= spec.until);
		kinds.push_back({i, "Statue", creative ? spec.name : std::string(spec.name) + ", " + Cash(w.Money()->Cost(spec.price)), can, can ? "" : year < spec.from ? "From " + std::to_string(spec.from) : "Until " + std::to_string(spec.until), false, -1});
	}
	return Panel(ask, {}, {Menu(10, ask, 0, ObjectOf(ask, all), "What to place", std::move(kinds))}, {"Click where it must stand, on dry and fairly level land.", "The tool \"Remove\" takes it away again, if it can be removed."});
}
static Preview ObjectWork(const Ground &g, const Terrain &land, const Hand &h)
{
	const std::vector<int> all = Placeable(g.creative);
	if (all.empty()) return Fail("An object", "There is nothing to place in this game.");
	const int kind = ObjectOf(h.ask, all), turn = h.ask.Filter(1);
	const PutMark c{LandmarkKind(kind), Mm(h.at.x), Mm(h.at.y), turn > 0 ? int32_t(std::lround((turn - 1) * STEP * 1000)) : 0};
	const MarkPlan plan = PlanMark(g.At(land), *g.around, c, g.creative);
	Preview p;
	p.shown = true;
	p.what = SpecOf(c.kind).name;
	auto ghost = std::make_shared<Ghost>();
	ghost->company = g.company; ghost->mark = plan.mark;
	ghost->mark->kind = c.kind; ghost->mark->p = h.at; ghost->mark->turn = c.turn / 1000.0; ghost->mark->z = land.Height(h.at.x, h.at.y);
	if (ghost->mark->height <= 0) ghost->mark->height = SpecOf(c.kind).height;
	p.ghost = ghost;
	if (plan.ok) { p.facts.push_back(Fact("Height", Number(SpecOf(c.kind).height, Measure::Metres))); Finish(g, p, plan.cost, false); }
	else p.problem = plan.problem;
	p.tone = p.ok ? Tone::Good : p.lacks ? Tone::Warning : Tone::Bad;
	p.marks = {Round(h.at, SpecOf(c.kind).room, p.tone)};
	p.commands = {By(h.ask, c)};
	return p;
}

/* ---------------------------------------------------------------- Houses */

/** What people come for, in the order of a town. */
static const char *HouseSort(BuildingKind kind) { const BuildingSpec &s = SpecOf(kind); return s.homes ? "House" : s.jobs ? "Companies" : "Trees"; }
static BuildingKind HouseOf(const Ask &ask) { return BuildingKind(std::clamp(Or(ask, 0, 0), 0, BuildingsEnd() - 1)); }
PutBuilding PutOf(const Hand &h) { return {HouseOf(h.ask), Mm(h.at.x), Mm(h.at.y)}; }
static Sheet HousePanel(const World &w, const Ask &ask)
{
	if (!w.Money()->settings[Setting::Creative]) return Panel(ask, {}, {}, {"Towns build their houses themselves. Only in Creative you can place one of a chosen kind. Creative is a rule of a new game."});
	std::vector<Option> kinds;
	for (int i = 0; i < BuildingsEnd(); i++) {
		const BuildingSpec &s = SpecOf(BuildingKind(i));
		if (i == BUILDINGS || !s.name || !*s.name) continue; // That number stands for none.
		kinds.push_back({i, HouseSort(BuildingKind(i)), s.name, true, "", false, -1});
	}
	std::sort(kinds.begin(), kinds.end(), [](const Option &a, const Option &b) { return a.text < b.text; });
	return Panel(ask, {}, {Menu(10, ask, 0, int(HouseOf(ask)), "Which building", std::move(kinds))}, {"Click beside a street of a town. What stands there makes room.", "The town leaves it alone, as if you protect it."});
}
static Preview HouseWork(const Ground &g, const Terrain &land, const Hand &h)
{
	const BuildingKind kind = HouseOf(h.ask);
	const BuildingSpec &spec = SpecOf(kind);
	if (!g.creative) return Fail(spec.name, "This is only possible in Creative.");
	if (!g.house) return Fail(spec.name, g.no_house);
	const rv::Building &b = *g.house;
	const TownSpot *town = nullptr;
	for (const TownSpot &t : g.towns) if (t.id == b.town) town = &t;
	Preview p;
	p.shown = p.ok = true;
	p.what = std::string(spec.name) + (town ? " in " + town->name : "");
	auto ghost = std::make_shared<Ghost>();
	ghost->house = std::make_shared<const rv::Building>(b);
	const Vec2 front = b.Front() * (b.depth / 2), side = b.Front().Left() * (b.width / 2), at = b.p.XY() + front;
	for (const Vec2 q : {b.p.XY() + front - side, b.p.XY() + front + side, b.p.XY() - front + side, b.p.XY() - front - side}) ghost->outline.corners.push_back({q.x, q.y, land.Height(q.x, q.y)});
	ghost->outline.front = {at.x, at.y, b.p.z}; ghost->outline.way = b.Front();
	p.ghost = ghost;
	Frame(land, ghost->outline, p);
	p.facts.push_back(Fact("Floors", Number(b.floors, Measure::Count)));
	if (spec.homes) p.facts.push_back(Fact("Homes on each floor", Number(spec.homes, Measure::Count)));
	if (spec.jobs) p.facts.push_back(Fact("Jobs on each floor", Number(spec.jobs, Measure::Count)));
	p.commands = {By(h.ask, TownCommand{PutOf(h)})};
	return p;
}

const std::vector<Kit> &LandKits()
{
	using G = Kit::Grip;
	static const std::vector<Kit> LIST = {
		{Window::ClearArea, "Clear an area", "Clear", "Take away many things at once", G::Pull, "demolishing", ClearPanel, ClearWork},
		{Window::ShapeLand, "Shape land", "Terrace", "Slopes, terraces, cliffs and beaches", G::Brush, "digging", ShapePanel, ShapeWork, 0, 8, 200, 45},
		{Window::Trees, "Trees", "Plant", "Plant or fell trees", G::Brush, nullptr, TreePanel, TreeWork, 1, 5, 200, 30},
		{Window::Land, "Land", "BuyLand", "Buy land, so that nobody else builds there", G::Pull, nullptr, LandPanel, LandWork},
		{Window::Signs, "Signs", "Sign", "Put names and notes on the map", G::Pull, nullptr, SignPanel, SignWork},
		{Window::Objects, "Objects", "Statue", "Put things in the landscape", G::Click, nullptr, ObjectPanel, ObjectWork, -1, 0, 0, 0, 1, 24},
		{Window::Houses, "Houses", "House", "Place a building of a chosen kind, in Creative", G::Click, nullptr, HousePanel, HouseWork},
		{Window::River, "Deepen a river", "River", "Make room for larger ships", G::Pull, "digging", RiverPanel, RiverWork},
	};
	return LIST;
}

} // namespace rvui
