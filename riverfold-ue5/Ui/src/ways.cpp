// Riverfold: tools for tracks and roads that exist: another kind, crossings, tolls, closing, waypoints, and what goes when something is removed.
#include "toolkit.h"
#include "rv/ring.h"
#include "rv/survey.h"
#include "rv/safe.h"
#include <algorithm>

namespace rvui {

using namespace rv;

/** Names that players see for things that stand on a road or track without a name of their own. */
static const char *IconOf(Rail r) { switch (SpecOf(r).like) { case Rail::Electric: return "Wires"; case Rail::Monorail: return "Monorail"; case Rail::Maglev: return "Maglev"; default: return "Track"; } }
static const char *IconOf(RoadKind r)
{
	static const char *const NAMES[] = {"Street", "Country", "Avenue", "Highway", "TramRails", "Footpath", "Cycleway", "Lane"};
	return r < RoadKind::COUNT ? NAMES[size_t(r)] : "Street";
}
static std::string NotBefore(int32_t year) { return "Not before " + std::to_string(year) + "."; }

/* ---------------------------------------------------------------- Another kind of track */

static int UsualRail(int32_t year) { const int32_t from = SpecOf(Rail::Electric).from; return from && year >= from ? int(Rail::Electric) : int(Rail::Plain); }
static Sheet TrackPanel(const World &w, const Ask &ask)
{
	const int32_t year = w.Money()->Today().year;
	std::vector<Option> kinds;
	for (int i = 0; i < int(Rail::COUNT); i++) {
		const RailSpec &s = SpecOf(Rail(i));
		const bool can = s.from && s.from <= year;
		kinds.push_back({i, IconOf(Rail(i)), s.name, can, can ? "" : s.from ? NotBefore(s.from) : "Nobody makes this yet.", false, -1});
	}
	return Panel(ask, {}, {Menu(1, ask, 0, UsualRail(year), "What your tracks become", kinds)}, {"Click on a track to change it up to the next switches.", "Or pull a rectangle: all your tracks in it change.", "Trains go on, but a track with a train on it can only get wires."});
}
static Preview TrackWork(const Ground &g, const Terrain &, const Hand &h)
{
	const Rail rail = Rail(Or(h.ask, 0, UsualRail(g.year)));
	const RailSpec &spec = SpecOf(rail);
	const std::string what = std::string("Change to ") + Lower(spec.name);
	/* In whole millimetres, as the command: on a joint of two tracks less than that decides which one is nearest. */
	auto whole = [](Vec2 q) { return Vec2{Mm(q.x) / 1000.0, Mm(q.y) / 1000.0}; };
	const Vec2 at = whole(h.at), a = h.Pulls() ? whole(h.from) : at, low{std::min(a.x, at.x), std::min(a.y, at.y)}, high{std::max(a.x, at.x), std::max(a.y, at.y)};
	Preview p;
	p.what = what;
	int foreign = 0, busy = 0;
	int64_t cost = 0;
	double metres = 0;
	auto take = [&](const Edge &e) {
		if (e.kind != Kind::Track || e.rail == rail) return;
		if (!g.NotYours(e.owner).empty()) { foreign++; return; }
		if (!Carries(rail, e.rail) && g.busy.contains(e.id)) { busy++; p.marks.push_back(LineOf(e, Tone::Warning)); return; }
		p.marks.push_back(LineOf(e, Tone::Good));
		p.edges.push_back(e.id);
		metres += e.Length();
		cost += std::llround(e.Length()) * (std::abs(spec.extra - SpecOf(e.rail).extra) + 5000);
	};
	if ((high - low).Length() < 3) { if (const Hit x = g.net->Nearest(low, 5, Kind::Track, true); x.edge) take(*g.net->GetEdge(x.edge)); }
	else {
		p.marks.push_back(Rect(low, high, Tone::Normal));
		for (uint32_t id : g.net->Near(low.x, low.y, high.x, high.y)) {
			const Edge &e = *g.net->GetEdge(id);
			if (std::any_of(e.line.begin(), e.line.end(), [&](Vec2 q) { return q.x >= low.x && q.y >= low.y && q.x <= high.x && q.y <= high.y; })) take(e);
		}
	}
	p.shown = true;
	if (!spec.from || spec.from > g.year) p.problem = spec.from ? NotBefore(spec.from) : "Nobody makes this yet.";
	else if (p.edges.empty()) p.problem = foreign ? "This track belongs to another company." : busy ? "A train is on this track, or on its way there. Try again when it has passed." : "There is no other track here.";
	if (!p.problem.empty()) return p;
	p.what = "Change " + Long(metres) + " to " + Lower(spec.name);
	if (busy) p.facts.push_back(Fact("Left out", Say(Many(busy, "piece with a train", "pieces with trains"), Tone::Warning)));
	if (foreign) p.facts.push_back(Fact("Left out", Say("tracks of others", Tone::Warning)));
	Finish(g, p, g.Cost(cost), false);
	p.commands = {By(h.ask, ChangeRail{Mm(a.x), Mm(a.y), Mm(h.at.x), Mm(h.at.y), rail})};
	return p;
}

/* ---------------------------------------------------------------- Another road */

static Sheet RoadPanel(const World &w, const Ask &ask)
{
	const int32_t year = w.Money()->Today().year;
	std::vector<Button> tabs = {Tab(1, ask, 0, "Convert", "Kind", "Make a wider, faster or smaller road of it"), Tab(2, ask, 1, "OneWay", "Direction", "One way, or both ways"), Tab(3, ask, 2, "TramRails", "Tram rails", "Rails and wires for trams in the road"), Tab(4, ask, 3, "Toll", "Toll", "What others pay on your roads")}, options;
	std::vector<std::string> help = {"Click on a road to change it up to the next crossings.", "Or pull along the roads, from the first place to the last one."};
	switch (ask.tab) {
		case 1:
			options.push_back(Menu(10, ask, 1, 1, "In which direction vehicles drive", {{1, "OneWay", "One way", true, "", false, -1}, {0, "Street", "Both ways", true, "", false, -1}}));
			help.push_back("The way in which you pull is the way in which they drive. Another click turns it round.");
			break;
		case 2: {
			const int32_t from = SpecOf(RoadKind::Tramway).from;
			Button lay = Menu(11, ask, 2, 1, "Lay rails, or take them out", {{1, "TramRails", "Lay rails", year >= from, year >= from ? "" : NotBefore(from), false, -1}, {0, "Remove", "Take rails out", true, "", false, -1}});
			options.push_back(std::move(lay));
			break;
		}
		case 3:
			options.push_back(Menu(12, ask, 3, 2, "How much others pay", {{0, "Unlocked", "No toll", true, "", false, -1}, {1, "Toll", "Low toll", true, "", false, -1}, {2, "Toll", "Normal toll", true, "", false, -1}, {3, "Toll", "High toll", true, "", false, -1}}));
			help.push_back("Only on roads of your own company. With a high toll more drivers look for another way.");
			break;
		default: {
			std::vector<Option> kinds;
			for (int i = 0; i < int(RoadKind::COUNT); i++) { const RoadSpec &s = SpecOf(RoadKind(i)); kinds.push_back({i, IconOf(RoadKind(i)), s.name, s.from <= year, s.from <= year ? "" : NotBefore(s.from), false, -1}); }
			options.push_back(Menu(13, ask, 0, int(RoadKind::Avenue), "What the road becomes", kinds));
			help.push_back("The road keeps its place, and the traffic goes on. A town street can only become wider.");
		}
	}
	return Panel(ask, std::move(tabs), std::move(options), std::move(help));
}
static Preview RoadWork(const Ground &g, const Terrain &, const Hand &h)
{
	const Vec2 a = h.Pulls() ? h.from : h.at;
	ChangeRoad c;
	c.ax = Mm(a.x); c.ay = Mm(a.y); c.bx = Mm(h.at.x); c.by = Mm(h.at.y);
	std::string to;
	switch (h.ask.tab) {
		case 1:
			c.what = ChangeRoad::What::Flow; c.value = int8_t(Or(h.ask, 1, 1)); to = c.value ? "one way" : "both ways";
			/* A click on a road that has this direction already turns it round. */
			if (c.value && !h.Pulls()) if (const Hit x = g.net->Nearest(h.at, 11, Kind::Road, true); x.edge && g.net->GetEdge(x.edge)->one_way == 1) c.value = -1;
			break;
		case 2: c.what = ChangeRoad::What::Tram; c.value = int8_t(Or(h.ask, 2, 1)); to = c.value ? "tram rails" : "no tram rails"; break;
		case 3: { static const char *const NAMES[] = {"no toll", "a low toll", "a normal toll", "a high toll"}; c.what = ChangeRoad::What::Toll; c.value = int8_t(std::clamp(Or(h.ask, 3, 2), 0, 3)); to = NAMES[c.value]; break; }
		default: c.what = ChangeRoad::What::Type; c.value = int8_t(std::clamp(Or(h.ask, 0, int(RoadKind::Avenue)), 0, int(RoadKind::COUNT) - 1)); to = Lower(SpecOf(RoadKind(c.value)).name);
	}
	RoadChange plan = PlanRoadChange(*g.net, *g.houses, c, g.around.get());
	std::string sure;
	if (!plan.ok && !plan.houses.empty()) {
		c.houses = true;
		RoadChange more = PlanRoadChange(*g.net, *g.houses, c, g.around.get());
		if (more.ok) { plan = std::move(more); sure = Many(int64_t(plan.houses.size()), "house of the town stands", "houses of the town stand") + " too close. Pull down?"; }
	}
	if (!plan.ok) return Fail("Change to " + to, plan.problem, plan.where);
	Preview p;
	double metres = 0;
	for (uint32_t id : plan.edges) {
		const Edge &e = *plan.after->GetEdge(id);
		Mark m = LineOf(e, Tone::Good);
		if (e.one_way) { m.arrows = true; if (e.one_way < 0) std::reverse(m.points.begin(), m.points.end()); }
		p.marks.push_back(std::move(m));
		metres += e.Length();
	}
	p.what = "Change " + Long(metres) + " to " + to;
	for (const BuildingPtr &b : plan.houses) p.marks.push_back(Round(b->p.XY(), 9, Tone::Bad));
	if (!plan.houses.empty()) p.facts.push_back(Fact("Houses to pull down", Number(double(plan.houses.size()), Measure::Count, Tone::Warning)));
	if (plan.trees) p.facts.push_back(Fact("Trees to fell", Number(plan.trees, Measure::Count)));
	p.after = plan.after; p.edges = plan.edges;
	p.sure = sure;
	Finish(g, p, plan.cost, plan.town || !plan.houses.empty());
	p.commands = {By(h.ask, c)};
	return p;
}

/* ---------------------------------------------------------------- Another bridge */

static const char *BRIDGE_ICON = "Bridge";
static Sheet BridgePanel(const World &w, const Ask &ask)
{
	const int32_t year = w.Money()->Today().year;
	std::vector<Option> kinds = {{0, "List", "Ask me each time", true, "", false, -1}};
	for (int i = 1; i < int(BridgeKind::COUNT); i++) { const BridgeSpec &s = SpecOf(BridgeKind(i)); kinds.push_back({i, BRIDGE_ICON, s.name, s.from <= year, s.from <= year ? "" : NotBefore(s.from), false, -1}); }
	return Panel(ask, {}, {Menu(1, ask, 0, 0, "What the bridge becomes", kinds)}, {"Click on a bridge to choose another kind for it.", "It gets a higher speed, or another look. The traffic goes on."});
}
static Preview BridgeWork(const Ground &g, const Terrain &land, const Hand &h)
{
	const Vec2 at{Mm(h.at.x) / 1000.0, Mm(h.at.y) / 1000.0}; // As the command says it: at the end of a bridge a millimetre decides.
	Hit hit;
	for (Kind kind : {Kind::Road, Kind::Track}) if (const Hit x = g.net->Nearest(at, 9, kind); x.edge && g.net->GetEdge(x.edge)->OnBridge(x.s) && (!hit.edge || g.net->GetEdge(x.edge)->Z(x.s) > g.net->GetEdge(hit.edge)->Z(hit.s))) hit = x;
	if (!hit.edge) return Fail("Another bridge", "There is no bridge here.");
	const Edge &e = *g.net->GetEdge(hit.edge);
	if (std::string no = g.NotYours(e.owner); !no.empty()) return Fail("Another bridge", no, e.At(hit.s));
	double longest = 0, highest = 0, metres = 0;
	std::vector<Vec3> high_line;
	for (size_t i = 0; i < e.line.size(); i++) high_line.push_back({e.line[i].x, e.line[i].y, e.z[i]});
	const Rules &rules = RulesOf(e);
	for (size_t i = 0, from = 0; i < e.line.size(); i++) {
		if (e.bridge[i] != uint8_t(Bed::Bridge)) { from = i + 1; continue; }
		const double high = e.z[i] - rules.drop - land.Height(e.line[i].x, e.line[i].y);
		longest = std::max(longest, double(i - from + 1) * e.Spacing());
		highest = std::max(highest, high);
		metres += e.Spacing() * (0.68 + 0.04 * std::max(0.0, high));
	}
	const double room = RoomBeside(*g.net, DeckHalf(e.kind, e.road), high_line, e.bridge, e.id);
	auto price = [&](BridgeKind k) { return g.Cost(std::llround(metres) * rules.bridge / 1000 * SpecOf(k).price); };
	auto unfit = [&](BridgeKind k) -> std::string {
		if (k == e.bridge_kind) return "This bridge is of that kind already.";
		if (e.owner == 0 && SpecOf(k).speed < SpecOf(e.bridge_kind).speed) return "The town does not want a worse bridge.";
		if (std::string no = Unfit(k, g.year, longest, highest, room); !no.empty()) return no;
		if (!e.leaves.empty() && !CanOpen(k)) return std::string(SpecOf(k).name) + " cannot open for ships.";
		return g.purse.Words(price(k));
	};
	Preview p;
	p.shown = true;
	const BridgeSpec &now = SpecOf(e.bridge_kind);
	p.facts = {Fact("Now", Say(now.name)), Fact("Speed", Number(now.speed, Measure::Speed)), Fact("Length", Number(longest, Measure::Metres)), Fact("Height", Number(highest, Measure::Metres))};
	for (size_t i = 0, from = 0; i <= e.line.size(); i++) if (i == e.line.size() || e.bridge[i] != uint8_t(Bed::Bridge)) { if (i > from + 1) p.marks.push_back(LineOf(e, Tone::Good, double(from) * e.Spacing(), double(i - 1) * e.Spacing())); from = i + 1; }
	const BridgeKind want = BridgeKind(Or(h.ask, 0, 0));
	if (want != BridgeKind::Auto && Known(want)) {
		p.what = "Change to " + Lower(SpecOf(want).name);
		p.problem = unfit(want); p.ok = p.problem.empty(); p.cost = price(want);
		p.commands = {By(h.ask, NewBridge{Mm(h.at.x), Mm(h.at.y), want})};
		return p;
	}
	p.what = "Another bridge";
	Input in;
	in.need = Need::Pick; in.question = "What should this bridge become?";
	for (int i = 1; i < int(BridgeKind::COUNT); i++) {
		const std::string no = unfit(BridgeKind(i));
		const BridgeSpec &s = SpecOf(BridgeKind(i));
		in.options.push_back({i, BRIDGE_ICON, std::string(s.name) + ", " + std::to_string(s.speed) + " km/h, " + Cash(price(BridgeKind(i))), no.empty(), no, BridgeKind(i) == e.bridge_kind, -1});
		p.ok |= no.empty();
	}
	if (!p.ok) { p.problem = "No other kind of bridge fits here now."; return p; }
	const Ask ask = h.ask;
	p.ask = Press(1, BRIDGE_ICON, "Change", "Choose another kind of bridge", in, [ask, at](const Given &given) { return Send(ask, {By(ask, NewBridge{Mm(at.x), Mm(at.y), BridgeKind(given.number)})}); });
	return p;
}

/* ---------------------------------------------------------------- Crossings */

static Sheet CrossingPanel(const World &w, const Ask &ask)
{
	std::vector<Button> tabs = {Tab(1, ask, 0, "Priority", "Who goes first", "Lights, or a main road"), Tab(2, ask, 1, "Roundabout", "Roundabout", "Make a roundabout of a crossing")}, options;
	std::vector<std::string> help;
	if (ask.tab == 1) {
		options.push_back(Slider(11, ask, 1, 0, "Roundabout", "Radius", "How large the roundabout becomes. 0: as large as fits, up to 28 m", 0, 60, 1, " m"));
		help = {"Click on a crossing of roads to make a roundabout of it.", "It takes more room than the crossing. Who drives around goes first."};
	} else {
		options.push_back(Menu(10, ask, 0, int(Rule::Lights), "Who goes first at a crossing", {{int(Rule::Lights), "TrafficLight", "Traffic lights", true, "", false, -1}, {int(Rule::Priority), "Priority", "The larger road first", true, "", false, -1}, {int(Rule::Auto), "Check", "As it comes", true, "", false, -1}}));
		help = {"Click on a crossing of roads.", "\"As it comes\": the larger road goes first, and lights appear when vehicles wait long."};
	}
	/* On which side everybody drives. */
	const bool left = w.Roads()->Plan()->left_hand;
	Input in;
	in.need = Need::Sure; in.question = left ? "Everybody will drive on the right, on all roads. Go on?" : "Everybody will drive on the left, on all roads. Go on?";
	Button side = Press(20, "Convert", left ? "Drive on the right" : "Drive on the left", "The side of the road for the whole world. Only while there are no vehicles", in, [ask, left](const Given &) { return Send(ask, {By(ask, DriveSide{!left})}, left ? "Everybody drives on the right now" : "Everybody drives on the left now"); });
	auto next = std::make_shared<Streets>(*w.Roads()->Plan());
	next->left_hand = !left;
	options.push_back(Grey(std::move(side), !ask.host ? "Only the host of the game can change this." : w.Roads()->vehicles.empty() ? w.Roads()->Danger(StreetsPtr(next)) : "There are vehicles on the roads already."));
	return Panel(ask, std::move(tabs), std::move(options), std::move(help));
}
static Preview CrossingWork(const Ground &g, const Terrain &land, const Hand &h)
{
	const Place place = g.At(land);
	Preview p;
	if (h.ask.tab == 1) {
		RingDraft d;
		d.x = Mm(h.at.x); d.y = Mm(h.at.y); d.radius = std::clamp(Or(h.ask, 1, 0), 0, 60) * 1000;
		RingPlan plan = PlanRing(place, g.lanes, g.around->layout, g.company, d, g.around.get());
		if (!plan.ok && !plan.houses.empty()) {
			d.houses = true;
			RingPlan more = PlanRing(place, g.lanes, g.around->layout, g.company, d, g.around.get());
			if (more.ok) { plan = std::move(more); p.sure = Many(int64_t(plan.houses.size()), "house of the town stands", "houses of the town stand") + " in the way. Pull down?"; }
		}
		if (!plan.ok) return Fail("A roundabout", plan.problem, plan.where);
		p.what = "A roundabout";
		p.facts.push_back(Fact("Radius", Number(plan.radius, Measure::Metres)));
		for (uint32_t id : plan.fresh) p.marks.push_back(LineOf(*plan.after->GetEdge(id), Tone::Good));
		for (uint32_t id : plan.gone) p.marks.push_back(LineOf(*plan.divided->GetEdge(id), Tone::Bad));
		for (const BuildingPtr &b : plan.houses) p.marks.push_back(Round(b->p.XY(), 9, Tone::Bad));
		if (!plan.houses.empty()) p.facts.push_back(Fact("Houses to pull down", Number(double(plan.houses.size()), Measure::Count, Tone::Warning)));
		p.after = plan.after; p.edges = plan.fresh;
		bool town = !plan.houses.empty();
		for (auto &[id, parts] : plan.split) town |= g.net->GetEdge(id)->owner == 0;
		Finish(g, p, plan.cost, town);
		p.commands = {By(h.ask, BuildRing{d})};
		return p;
	}
	RoadDraft d;
	d.tool = RoadTool::Rule; d.x = Mm(h.at.x); d.y = Mm(h.at.y); d.rule = Rule(std::clamp(Or(h.ask, 0, int(Rule::Lights)), 0, int(Rule::COUNT) - 1));
	const RoadPlan plan = PlanStreets(place, g.lanes, g.around->layout, g.company, d, g.around.get());
	static const char *const NAMES[] = {"As it comes", "The larger road first", "Traffic lights"}, *const ICONS[] = {"Check", "Priority", "TrafficLight"};
	if (!plan.ok) return Fail(NAMES[int(d.rule)], plan.problem, plan.where);
	p.what = NAMES[int(d.rule)];
	const Node &n = *g.net->GetNode(plan.fresh);
	p.marks = {Round(n.p.XY(), 14, Tone::Good), Spot(n.p, ICONS[int(d.rule)], Tone::Good)};
	Finish(g, p, plan.cost, false);
	p.commands = {By(h.ask, BuildRoads{d})};
	return p;
}

/* ---------------------------------------------------------------- Closing a track */

static Sheet ClosePanel(const World &, const Ask &ask)
{
	return Panel(ask, {Tab(1, ask, 0, "Closed", "Close", "No train enters this track any more"), Tab(2, ask, 1, "Unlocked", "Open", "Trains may use this track again")}, {},
		{"Click on a track: up to the next switches. Or pull along it.", "Trains that are on a closed track leave it, and nobody new comes. Useful before you rebuild something."});
}
static Preview CloseWork(const Ground &g, const Terrain &land, const Hand &h)
{
	RailDraft d;
	const bool open = h.ask.tab == 1;
	const Vec2 a = h.Pulls() ? h.from : h.at;
	d.tool = open ? RailTool::Open : RailTool::Close;
	d.ax = Mm(a.x); d.ay = Mm(a.y); d.bx = Mm(h.at.x); d.by = Mm(h.at.y); d.drag = h.Pulls();
	const RailPlan plan = PlanRails(g.At(land), g.tracks, g.around->layout, g.company, d, g.longest, g.around.get());
	Preview p = plan.ok ? Preview{} : Fail(open ? "Open a track" : "Close a track", plan.problem, plan.where);
	const Rails &old = *g.around->rails;
	double metres = 0;
	auto draw = [&](const Shut &x, Tone tone) { if (const Edge *e = g.net->GetEdge(x.edge)) p.marks.push_back(LineOf(*e, tone, x.from, x.to)); };
	/* What is closed already shows all the time, and what changes on top of it. */
	for (auto &[id, x] : old.shuts) if (x.company == g.company) {
		const bool goes = plan.ok && open && !plan.rails->shuts.contains(id);
		draw(x, goes ? Tone::Good : Tone::Warning);
		if (goes) metres += x.to - x.from;
	}
	if (!plan.ok) return p;
	for (uint32_t id : plan.fresh) if (auto x = plan.rails->shuts.find(id); x != plan.rails->shuts.end()) { draw(x->second, open ? Tone::Warning : Tone::Bad); metres += open ? x->second.from - x->second.to : x->second.to - x->second.from; }
	p.what = (open ? "Open " : "Close ") + Long(std::max(1.0, metres)) + " of track";
	Finish(g, p, plan.cost, false);
	p.commands = {By(h.ask, BuildRails{d})};
	return p;
}

/* ---------------------------------------------------------------- Waypoints and buoys */

namespace {
struct Point { enum class On : uint8_t { None, Track, Road, Water, Air } on = On::None; uint32_t id = 0; std::string name; Vec3 p; };
}
/** The own point nearest to a place. */
static Point PointAt(const Ground &g, bool high, Vec2 at, double reach)
{
	Point best;
	auto look = [&](Point::On on, uint32_t id, const std::string &name, Vec3 p) { if (const double d = (p.XY() - at).Length(); d < reach) { reach = d; best = {on, id, name, p}; } };
	if (high) {
		for (auto &[id, x] : g.air) look(Point::On::Air, id, x.name, {x.At().x, x.At().y, 0});
		return best;
	}
	for (auto &[id, x] : g.around->rails->waypoints) if (x.company == g.company) if (const Edge *e = g.net->GetEdge(x.edge)) look(Point::On::Track, id, x.name, e->At(x.s));
	for (auto &[id, x] : g.around->streets->points) if (x.company == g.company) if (const Edge *e = g.net->GetEdge(x.edge)) look(Point::On::Road, id, x.name, e->At(x.s));
	for (auto &[id, x] : g.harbours->buoys) look(Point::On::Water, id, x.name, {x.p.x, x.p.y, 0});
	return best;
}
static Sheet PointPanel(const World &, const Ask &ask)
{
	return Panel(ask, {Tab(1, ask, 0, "Waypoint", "On the ground", "On a track, on a road, or a buoy on the water"), Tab(2, ask, 1, "Aircraft", "In the air", "A point that aircraft fly over")}, {},
		{"Click on a track, a road or water. Orders can go by this point.", "Click on a point that is there to give it another name, or to take it away."});
}
static Preview PointWork(const Ground &g, const Terrain &land, const Hand &h)
{
	const Place place = g.At(land);
	const Vec2 at = h.at;
	Preview p;
	const Point old = PointAt(g, h.ask.tab == 1, at, h.ask.tab == 1 ? tune::POINT_APART : 10);
	if (old.on != Point::On::None) {
		p.shown = p.ok = true; p.what = old.name; p.marks = {Round(old.p.XY(), 6, Tone::Good)};
		p.facts = {Fact("A click", Say("changes its name, or takes it away"))};
		Input in;
		in.need = Need::Text; in.question = "Another name. Leave it empty to take the point away"; in.text = old.name;
		p.ask = Press(1, old.on == Point::On::Water ? "Buoy" : old.on == Point::On::Air ? "Aircraft" : "Waypoint", "Rename", "Give it another name, or take it away", in, [ask = h.ask, old](const Given &given) {
			const int32_t x = Mm(old.p.x), y = Mm(old.p.y);
			if (given.text.empty() && old.on == Point::On::Air) return Send(ask, {By(ask, PlaneCommand{DropPoint{old.id}})}, old.name + " is gone");
			if (given.text.empty()) {
				RailDraft r; r.tool = RailTool::Remove; r.ax = x; r.ay = y;
				RoadDraft s; s.tool = RoadTool::Remove; s.x = x; s.y = y;
				return Send(ask, {old.on == Point::On::Track ? By(ask, BuildRails{r}) : old.on == Point::On::Road ? By(ask, BuildRoads{s}) : By(ask, BuildHarbour{{HarbourTool::Remove, x, y}})}, old.name + " is gone");
			}
			if (given.text == old.name) return Go(ask);
			const NameMark name{old.id, given.text};
			return Send(ask, {old.on == Point::On::Air ? By(ask, PlaneCommand{name}) : old.on == Point::On::Track ? By(ask, TrainCommand{name}) : old.on == Point::On::Road ? By(ask, TrafficCommand{name}) : By(ask, ShipCommand{name})});
		});
		return p;
	}
	if (h.ask.tab == 1) {
		p.what = "A point for aircraft"; p.marks = {Spot({at.x, at.y, 0}, "Aircraft", Tone::Good)};
		if (g.map && !g.map->Inside(at.x, at.y)) return Fail(p.what, "This is beyond the edge of the map.");
		Finish(g, p, 0, false);
		p.commands = {By(h.ask, PlaneCommand{PutPoint{Mm(at.x), Mm(at.y)}})};
		return p;
	}
	const Hit track = g.net->Nearest(at, 8, Kind::Track), road = g.net->Nearest(at, 12, Kind::Road);
	if (track.edge && (!road.edge || track.distance <= road.distance)) {
		RailDraft d;
		d.tool = RailTool::Waypoint; d.ax = Mm(at.x); d.ay = Mm(at.y);
		const RailPlan plan = PlanRails(place, g.tracks, g.around->layout, g.company, d, g.longest, g.around.get());
		if (!plan.ok) return Fail("A waypoint for trains", plan.problem, plan.where);
		p.what = "A waypoint for trains"; p.marks = {Spot(g.net->GetEdge(track.edge)->At(track.s), "Waypoint", Tone::Good)};
		Finish(g, p, plan.cost, false);
		p.commands = {By(h.ask, BuildRails{d})};
	} else if (road.edge) {
		RoadDraft d;
		d.tool = RoadTool::Point; d.x = Mm(at.x); d.y = Mm(at.y);
		const RoadPlan plan = PlanStreets(place, g.lanes, g.around->layout, g.company, d, g.around.get());
		if (!plan.ok) return Fail("A waypoint for road vehicles", plan.problem, plan.where);
		p.what = "A waypoint for road vehicles"; p.marks = {Spot(g.net->GetEdge(road.edge)->At(road.s), "Waypoint", Tone::Good)};
		Finish(g, p, plan.cost, false);
		p.commands = {By(h.ask, BuildRoads{d})};
	} else {
		if (!place.Wet(at)) return Fail("A waypoint", "Point at a track, a road or water.");
		const HarbourDraft d{HarbourTool::Buoy, Mm(at.x), Mm(at.y)};
		const HarbourPlan plan = PlanHarbours(place, g.harbours, g.company, d, g.around.get());
		if (!plan.ok) return Fail("A buoy", plan.problem, plan.where);
		p.what = "A buoy"; p.marks = {Spot({at.x, at.y, 0}, "Buoy", Tone::Good)};
		Finish(g, p, plan.cost, false);
		p.commands = {By(h.ask, BuildHarbour{d})};
	}
	return p;
}

/* ---------------------------------------------------------------- Removing */

static Sheet DemolishPanel(const World &, const Ask &ask) { return Panel(ask, {}, {}, {"Click on what must go. The price stands beside the mouse.", "For many things at once, take the tool \"Clear an area\"."}); }
Preview DemolishWork(const Ground &g, const Terrain &land, const Hand &h)
{
	const Target t = FindTarget(*g.net, *g.houses, h.at, g.around.get());
	Preview p;
	p.shown = true;
	const int32_t x = Mm(h.at.x), y = Mm(h.at.y);
	auto none = [&](const std::string &no) { p.problem = no; p.ok = false; return p; };
	p.commands = {By(h.ask, rv::Remove{x, y})};
	if (t.building) {
		const BuildingPtr b = g.around->buildings->Find(t.building, h.at);
		p.what = "Pull down a building"; p.marks = {Round(b->p.XY(), 12, Tone::Bad)};
		if (b->Homes()) p.facts.push_back(Fact("Homes", Number(b->Homes(), Measure::Count)));
		if (b->Jobs()) p.facts.push_back(Fact("Jobs", Number(b->Jobs(), Measure::Count)));
		if (SpecOf(b->kind).once || b->great != rv::GreatStep::None) return none("The town will not give up this building.");
		Finish(g, p, g.Cost(PullPrice(*b)));
		return p;
	}
	if (t.platform || t.depot || t.yard || t.harbour) {
		const Place place = g.At(land);
		p.what = t.platform ? "Remove a part of a station" : t.harbour ? "Remove from the water" : "Remove a depot";
		int64_t cost = 0;
		if (t.platform) {
			const StationPlan plan = PlanRemoval(g.around->layout, g.company, h.at, g.around->rate);
			if (!plan.ok) return none(plan.problem);
			if (auto s = g.around->layout->slabs.find(t.platform); s != g.around->layout->slabs.end()) for (const Corridor &pad : PadsOf(s->second)) p.marks.push_back(OfPad(pad, Tone::Bad));
			else p.marks.push_back(Round(h.at, 10, Tone::Bad));
			cost = plan.cost;
		} else if (t.depot) {
			RailDraft d; d.tool = RailTool::Remove; d.ax = x; d.ay = y;
			const RailPlan plan = PlanRails(place, g.tracks, g.around->layout, g.company, d, g.longest, g.around.get());
			if (!plan.ok) return none(plan.problem);
			for (const Corridor &pad : PadsOf(rv::ItemOf(g.around->rails->depots, t.depot))) p.marks.push_back(OfPad(pad, Tone::Bad));
			cost = plan.cost;
		} else if (t.yard) {
			RoadDraft d; d.tool = RoadTool::Remove; d.x = x; d.y = y;
			const RoadPlan plan = PlanStreets(place, g.lanes, g.around->layout, g.company, d, g.around.get());
			if (!plan.ok) return none(plan.problem);
			for (const Corridor &pad : PadsOf(rv::ItemOf(g.around->streets->yards, t.yard))) p.marks.push_back(OfPad(pad, Tone::Bad));
			cost = plan.cost;
		} else {
			const HarbourPlan plan = PlanHarbours(place, g.harbours, g.company, {HarbourTool::Remove, x, y}, g.around.get());
			if (!plan.ok) return none(plan.problem);
			p.marks.push_back(Round(h.at, 20, Tone::Bad));
			cost = plan.cost;
		}
		Finish(g, p, cost, false);
		return p;
	}
	if (t.edge) {
		const Edge &e = *g.net->GetEdge(t.edge);
		p.what = std::string("Remove ") + Long(e.Length()) + " of " + (e.kind == Kind::Track ? "track" : e.kind == Kind::Canal ? "canal" : "road");
		p.marks = {LineOf(e, Tone::Bad)};
		if (std::string no = g.NotYours(e.owner); !no.empty()) return none(no);
		if (HoldsStop(*g.around->layout, t.edge)) return none("There is a platform or a stop here. Remove that first.");
		if (e.kind == Kind::Track && HoldsRails(*g.around->rails, *g.net, t.edge)) return none("There is a depot or a waypoint here. Remove that first.");
		if (e.kind == Kind::Road && HoldsStreets(*g.around->streets, t.edge)) return none("There is a depot or a waypoint here. Remove that first.");
		Finish(g, p, g.Cost(std::llround(e.Length()) * 5000), e.owner == 0);
		return p;
	}
	if (t.wall) {
		const Wall &wall = *rv::ItemOf(g.around->lands->walls, t.wall);
		double metres = 0;
		Mark m;
		m.tone = Tone::Bad; m.wide = 2;
		for (size_t i = 0; i < wall.line.size(); i++) { m.points.push_back({wall.line[i].x, wall.line[i].y, 0}); if (i) metres += (wall.line[i] - wall.line[i - 1]).Length(); }
		p.what = std::string("Remove ") + Long(metres) + (wall.steps ? " of steps" : " of wall"); p.marks = {m};
		if (std::string no = g.NotYours(wall.company); !no.empty()) return none(no);
		Finish(g, p, g.Cost(std::llround(metres) * (WALL_PRICE / 4)), false);
		return p;
	}
	if (const Landmark *l = MarkAt(g.map.get(), g.around->lands.get(), h.at, 0)) {
		p.what = "Remove: " + l->name; p.marks = {Round(l->p, l->Round(), Tone::Bad)};
		if (std::string no = KeepsMark(*l, g.company, g.creative); !no.empty()) return none(no);
		Finish(g, p, g.creative ? 0 : g.Cost(MarkGone(*l)), false);
		return p;
	}
	return Preview{};
}
Preview Removal(const World &w, const Ask &ask, Vec2 at)
{
	Hand h;
	h.ask = ask; h.ask.window = Window::Demolish; h.at = at; h.over = true;
	return See(w, h);
}

const std::vector<Kit> &WayKits()
{
	using G = Kit::Grip;
	static const std::vector<Kit> LIST = {
		{Window::ChangeTrack, "Change tracks", "Wires", "Put up wires, or make another kind of track", G::Pull, nullptr, TrackPanel, TrackWork},
		{Window::ChangeRoad, "Change roads", "Convert", "Another kind of road, one way, tram rails or a toll", G::Pull, "road works", RoadPanel, RoadWork},
		{Window::ChangeBridge, "Change a bridge", "Bridge", "A faster or more beautiful bridge in the same place", G::Click, nullptr, BridgePanel, BridgeWork},
		{Window::Crossing, "Crossings", "TrafficLight", "Traffic lights, who goes first, and roundabouts", G::Click, "road works", CrossingPanel, CrossingWork},
		{Window::CloseTrack, "Close a track", "Closed", "Keep trains out of a track for some time", G::Pull, nullptr, ClosePanel, CloseWork},
		{Window::Points, "Waypoints", "Waypoint", "Points and buoys for orders", G::Click, nullptr, PointPanel, PointWork},
		{Window::Demolish, "Remove", "Remove", "Remove one thing, with its price", G::Click, "demolishing", DemolishPanel, DemolishWork},
	};
	return LIST;
}

} // namespace rvui
