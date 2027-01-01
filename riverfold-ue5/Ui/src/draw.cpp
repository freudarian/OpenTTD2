// Riverfold: drawing tracks, roads, tram tracks and canals: a click for each point, as smooth as the player likes. Also bridges and tunnels on their own, a second track, and a passing loop. See Docs/bars.md.
#include "toolkit.h"
#include "rvui/bars.h"
#include "rvui/measure.h"
#include "rv/route.h"
#include "rv/ships.h"
#include <algorithm>
#include <mutex>
#include <set>
#include <utility>

namespace rvui {

using namespace rv;

enum { L_SORT, L_STRAIGHT, L_STEADY, L_BRIDGE, L_WISH, L_OPENS, L_ONEWAY, L_RAILS, L_UP, L_SIDE, L_PLAN, L_FLAT, L_BUILD }; // L_BUILD: the button for a whole line was pressed. Use() takes it away again.
static_assert(L_PLAN == DRAW_PLAN);
static constexpr int UP_LEAST = -15, UP_MOST = 60; ///< Metres. In the filter: from 0.
enum class Mode { Free, Bridge, Tunnel, Second, Loop, Slip, Whole };
static Mode ModeOf(const Ask &ask)
{
	switch (ask.about) {
		case uint32_t(BarItem::Bridge): return Mode::Bridge;
		case uint32_t(BarItem::Tunnel): return Mode::Tunnel;
		case uint32_t(BarItem::SecondTrack): return Mode::Second;
		case uint32_t(BarItem::Loop): return Mode::Loop;
		case uint32_t(BarItem::Slip): return Mode::Slip;
		case uint32_t(BarItem::WholeLine): return Mode::Whole;
		default: return Mode::Free;
	}
}
static double UpOf(const Ask &ask) { return Or(ask, L_UP, -UP_LEAST) + UP_LEAST; }

/* ---------------------------------------------------------------- What will be drawn */

static Draft Begin(const Hand &h, Vec2 to)
{
	const Ask &ask = h.ask;
	const Mode mode = ModeOf(ask);
	Draft d;
	d.kind = ask.tab == 0 ? rv::Kind::Track : ask.tab == 3 ? rv::Kind::Canal : rv::Kind::Road;
	d.ax = Mm(h.line.from.x); d.ay = Mm(h.line.from.y); d.bx = Mm(to.x); d.by = Mm(to.y);
	d.a_up = Mm(h.line.from_up); d.b_up = Mm(UpOf(ask));
	d.has_dir = h.line.leaves;
	if (h.line.leaves) { d.dx = Mm(h.line.way.x); d.dy = Mm(h.line.way.y); }
	if (d.kind != rv::Kind::Canal) {
		d.steady = Yes(ask, L_STEADY, mode == Mode::Bridge || mode == Mode::Tunnel);
		d.wish = Draft::Wish(std::clamp(Or(ask, L_WISH, int(mode == Mode::Bridge || mode == Mode::Tunnel ? Draft::Wish::Structures : Draft::Wish::Usual)), 0, int(Draft::Wish::COUNT) - 1));
		d.opens = Yes(ask, L_OPENS, false);
	}
	d.bridge = BridgeKind(std::clamp(Or(ask, L_BRIDGE, 0), 0, int(BridgeKind::COUNT) - 1));
	const int sort = Or(ask, L_SORT, -1);
	if (d.kind == rv::Kind::Track) {
		if (sort >= 0) d.rail = Rail(std::min(sort, int(Rail::COUNT) - 1));
		if (mode == Mode::Second || mode == Mode::Loop) { d.beside = mode == Mode::Loop ? Draft::Beside::Loop : Draft::Beside::Parallel; if (ask.Filter(L_SIDE) == 2) d.apart = -d.apart; d.has_dir = false; }
	}
	if (d.kind == rv::Kind::Road) {
		d.straight = Yes(ask, L_STRAIGHT, mode == Mode::Bridge || mode == Mode::Tunnel);
		d.road = ask.tab == 2 ? sort == 1 ? RoadKind::Street : RoadKind::Tramway : RoadKind(std::clamp(sort, 0, int(RoadKind::COUNT) - 1));
		d.one_way = ask.tab == 1 && Yes(ask, L_ONEWAY, false) && d.road != RoadKind::Highway ? 1 : 0; // A highway always goes one way, and takes over the direction of the one that it goes on from.
		d.tram = ask.tab == 2 ? sort == 1 : Yes(ask, L_RAILS, false) && !SpecOf(d.road).path && d.road != RoadKind::Highway;
	}
	return d;
}
/** A highway with both directions: each piece gets the other half beside it. */
static bool Both(const Ask &ask) { return ask.tab == 1 && Or(ask, L_SORT, -1) == int(RoadKind::Highway) && !Yes(ask, L_ONEWAY, false); }
/** The pieces of a line: one, or two where one piece would have to turn too far to arrive in the chosen direction. */
static std::vector<Draft> Pieces(const Network &net, const Hand &h)
{
	const Vec2 end = h.line.pinned ? h.line.pin : h.at;
	Draft d = Begin(h, end);
	if (!h.line.arrives || d.beside != Draft::Beside::No) return {d};
	Vec2 arrive = h.line.turn - end;
	if (arrive.Length() < 1) return {d};
	arrive = arrive.Unit();
	const Snap from = FindSnap(net, d.kind, h.line.from), to = FindSnap(net, d.kind, end);
	if (to.type != Snap::None) return {d}; // It joins something there, and that decides.
	const Vec2 a = from.type != Snap::None ? from.p.XY() : h.line.from;
	std::vector<Vec2> ways; // In which it can leave.
	if (from.type == Snap::AtNode) {
		const Node &n = *net.GetNode(from.id);
		if (d.kind == rv::Kind::Track || n.edges.size() == 1) for (uint32_t id : n.edges) ways.push_back(net.GetEdge(id)->Away(n.id) * -1);
	} else if (from.type == Snap::OnEdge && d.kind == rv::Kind::Track) {
		const Vec2 way = net.GetEdge(from.id)->path.Direction(from.s);
		ways = {way, way * -1};
	}
	if (d.straight && d.kind == rv::Kind::Road) ways.clear();
	if (ways.empty() && d.has_dir) if (const Vec2 pull = h.line.way - a; pull.Length() > 1) ways.push_back(pull.Unit());
	d.has_end = true; d.exact = true; d.ex = Mm(h.line.turn.x); d.ey = Mm(h.line.turn.y);
	if (ways.empty()) return {d};
	auto best = [&](Vec2 goal) { size_t at = 0; for (size_t i = 1; i < ways.size(); i++) if (ways[i].Dot(goal) > ways[at].Dot(goal)) at = i; return at; };
	const size_t chosen = best(end - a);
	const Path both = Path::Join(a, ways[chosen], end, arrive);
	if (both.arcs.size() != 2 || !(both.length > 1) || both.Turn() <= 4.3) return {d};
	const Vec2 middle = both.arcs[1].start;
	if (best(middle - a) != chosen) return {d};
	Draft second = d;
	d.has_end = false;
	d.bx = Mm(middle.x); d.by = Mm(middle.y);
	d.b_up = int32_t(d.a_up + (d.b_up - d.a_up) * (both.arcs[0].length / both.length));
	second.ax = d.bx; second.ay = d.by; second.a_up = d.b_up; second.has_dir = false; second.straight = false;
	return {d, second};
}

/** The curves of a slip that the player chose: both, or one of them. Nothing where there is no room for them, and @p why. */
static std::vector<Draft> Curves(const Network &net, const Hand &h, std::string &why)
{
	std::vector<Draft> all = SlipsAt(net, h.at, true, why);
	if (const int one = h.ask.Filter(L_SIDE); one && all.size() == 2) all.erase(all.begin() + (one == 1));
	return all;
}

/** Straight through the hill in front of the mouse: up to where the land is as low again. */
static std::optional<std::pair<Vec2, Vec2>> Through(const Ground &g, const Terrain &land, const Ask &ask, Vec2 at, std::string &why)
{
	const rv::Kind kind = ask.tab == 0 ? rv::Kind::Track : rv::Kind::Road;
	Vec2 from = at, way;
	/* On from the end of a road or track. Otherwise straight up the slope. */
	if (const Snap s = FindSnap(*g.net, kind, at); s.type == Snap::AtNode) {
		const Node &n = *g.net->GetNode(s.id);
		if (n.edges.size() == 1) { from = n.p.XY(); way = g.net->GetEdge(n.edges[0])->Away(n.id) * -1; }
	}
	if (way.Length() < 0.5) {
		const double e = 15;
		way = {land.Height(at.x + e, at.y) - land.Height(at.x - e, at.y), land.Height(at.x, at.y + e) - land.Height(at.x, at.y - e)};
		if (way.Length() / (2 * e) < 0.05) { why = "Point at the foot of a slope, where the tunnel must begin."; return {}; }
		way = way.Unit();
	}
	const double low = land.Height(from.x, from.y), grade = RulesOf(kind).grade * 0.8;
	bool up = false;
	for (double s = 10; s <= 3000; s += 10) {
		const Vec2 p = from + way * s;
		if (g.map && !g.map->Inside(p.x, p.y)) break;
		const double z = land.Height(p.x, p.y);
		if (z > low + TUNNEL_DEPTH + 2) up = true;
		if (up && z <= low + std::min(grade * s, 25.0)) return std::pair{from, p};
		if (!up && (s > 150 || z < low - 6)) { why = "The hill is not high enough here for a tunnel."; return {}; }
	}
	why = "The hill is too wide here: no other side within 3 km.";
	return {};
}

/** Whether ships still fit below new bridges, where they could go until now. A low bridge closes a bay without a word otherwise. */
static void Below(const Ground &g, const Terrain &land, const std::vector<Plan> &plans, Preview &p)
{
	if (!g.chart) return;
	int32_t least = 1 << 30, most = 0;
	for (const ShipModel &m : ShipModels()) { least = std::min(least, m.size.height); most = std::max(most, m.size.height); }
	double free = 1e9;
	std::set<int> cells;
	for (const Plan &plan : plans) for (uint32_t id : plan.fresh) {
		const Edge *e = plan.after ? plan.after->GetEdge(id) : nullptr;
		if (!e || !e->leaves.empty()) continue;
		for (size_t i = 0; i < e->line.size(); i++) {
			const Vec2 at = e->line[i];
			const int c = g.chart->IndexOf(at);
			if (e->bridge[i] != uint8_t(Bed::Bridge) || c < 0 || g.chart->depth[size_t(c)] < 12) continue;
			const double air = e->z[i] - (e->kind == Kind::Canal ? TROUGH : tune::DECK_THICK) - land.Water(at.x, at.y);
			/* Where a bridge as low as this one stands already, nothing changes. */
			if (g.chart->head[size_t(c)] != Chart::OPEN && g.chart->head[size_t(c)] / 2.0 <= air + 0.5) continue;
			cells.insert(c);
			free = std::min(free, air);
		}
	}
	if (cells.size() < 2 || free * 10 >= most) return; // A ditch, or high enough for all.
	if (free * 10 < least) p.facts.push_back(Fact("Look out", Say("no ship fits below this bridge: draw it " + Long(std::ceil(least / 10.0 - free)) + " higher, or let it open for ships", Tone::Warning)));
	else p.facts.push_back(Fact("Ships below it", Say("up to " + Long(std::floor(free)) + " high")));
}

/** Which towns, or stations of the company, can reach each other because of this and could not before. */
static void Joins(const Ground &g, const std::vector<Plan> &plans, Preview &p)
{
	const Network *net = plans.back().after.get();
	const rv::Kind kind = plans.back().draft.kind;
	if (!net) return;
	std::vector<int> part(net->edges.size(), 0); // 0: not reached. -1: new. Above 0: what was joined before.
	std::vector<uint32_t> open, fresh;
	for (const Plan &plan : plans) for (uint32_t id : plan.fresh) if (net->GetEdge(id)) { part[id] = -1; fresh.push_back(id); }
	int parts = 0;
	auto reach = [&](uint32_t id) {
		const Edge *e = net->GetEdge(id);
		if (!e || part[id] || e->kind != kind || (kind == rv::Kind::Track ? e->owner != g.company : SpecOf(e->road).path)) return;
		part[id] = parts; open.push_back(id);
	};
	for (uint32_t id : fresh) for (uint32_t node : {net->GetEdge(id)->a, net->GetEdge(id)->b}) {
		parts++; // One for each end. An end without anything stays empty.
		for (uint32_t to : net->GetNode(node)->edges) reach(to);
		while (!open.empty()) { const Edge &e = *net->GetEdge(open.back()); open.pop_back(); for (uint32_t n : {e.a, e.b}) for (uint32_t to : net->GetNode(n)->edges) reach(to); }
	}
	if (parts < 2) return;
	if (kind == rv::Kind::Track) {
		const auto &layout = plans.back().layout;
		if (!layout) return;
		std::vector<std::set<uint32_t>> stations(size_t(parts) + 1);
		for (auto &[id, b] : layout->berths) if (b.edge && b.edge < part.size() && part[b.edge] > 0) if (const auto o = layout->owners.find(b.station); o != layout->owners.end() && o->second == g.company) stations[size_t(part[b.edge])].insert(b.station);
		std::sort(stations.begin(), stations.end(), [](const auto &a, const auto &b) { return a.size() != b.size() ? a.size() > b.size() : a < b; });
		if (!stations[1].empty()) p.facts.push_back(Fact("Connects", Say(Many(int64_t(stations[0].size()), "station", "stations") + " with " + std::to_string(stations[1].size()) + " more", Tone::Good)));
		return;
	}
	std::vector<std::vector<const TownSpot *>> towns(size_t(parts) + 1);
	for (const TownSpot &t : g.towns) if (const rv::Hit h = net->Nearest(t.centre, 250, kind); h.edge && part[h.edge] > 0) towns[size_t(part[h.edge])].push_back(&t);
	for (auto &all : towns) std::sort(all.begin(), all.end(), [](const TownSpot *a, const TownSpot *b) { return a->people != b->people ? a->people > b->people : a->id < b->id; });
	std::sort(towns.begin(), towns.end(), [](const auto &a, const auto &b) { return a.size() != b.size() ? a.size() > b.size() : !a.empty() && a[0]->id < b[0]->id; });
	if (towns[1].empty()) return;
	auto names = [](const std::vector<const TownSpot *> &all) { return all[0]->name + (all.size() > 1 ? " and " + Many(int64_t(all.size()) - 1, "other town", "other towns") : ""); };
	p.facts.push_back(Fact("Connects", Say(names(towns[0]) + " with " + names(towns[1]), Tone::Good)));
	for (size_t i = 0; i < 2; i++) p.marks.push_back(Spot(Vec3{towns[i][0]->centre.x, towns[i][0]->centre.y, 0}, "Towns", Tone::Good));
}

/* ---------------------------------------------------------------- Drawings for later */

const Kept *DrawingOf(const World &w, const Ask &ask)
{
	const int from = ask.Filter(L_PLAN);
	if (from <= 0) return nullptr;
	for (auto k = w.Drafts().lower_bound(uint32_t(from)); k != w.Drafts().end(); ++k) if (k->second.company == ask.company) return &k->second;
	return nullptr;
}

/** What a drawing would make of the land. The last one stays, because each move of the mouse needs it again. */
struct Planned {
	NetworkPtr on;
	std::shared_ptr<const Surroundings> beside;
	std::vector<Draft> drafts;
	std::vector<Plan> plans;
	Surroundings around;                   ///< With all of them.
	NetworkPtr after;
};
static std::shared_ptr<const Planned> PlannedOn(const Ground &g, const Terrain &land, const std::vector<House> &houses)
{
	static std::mutex lock;
	static std::shared_ptr<const Planned> last;
	{
		const std::lock_guard<std::mutex> hold(lock);
		if (last && last->on == g.net && last->beside == g.around && last->drafts == g.drawing.drafts) return last;
	}
	auto p = std::make_shared<Planned>();
	p->on = g.net; p->beside = g.around; p->drafts = g.drawing.drafts;
	p->plans = MakePlans(land, *g.net, houses, p->drafts, g.around.get());
	if (g.around) p->around = *g.around;
	for (const Plan &plan : p->plans) if (plan.ok) {
		p->after = plan.after;
		if (plan.layout) p->around.layout = plan.layout;
		if (plan.rails) p->around.rails = plan.rails;
		if (plan.streets) p->around.streets = plan.streets;
	}
	const std::lock_guard<std::mutex> hold(lock);
	last = p;
	return p;
}
/** The lines that were drawn before, paler than the new one. @return False: they no longer fit. */
static bool ShowDrawing(const Planned &was, Preview &p)
{
	for (const Plan &plan : was.plans) if (plan.line.size() > 1) {
		Mark m;
		m.points = plan.line; m.hangs = true; m.tone = plan.ok ? Tone::Dim : Tone::Bad; m.wide = 2 * (plan.draft.kind == rv::Kind::Canal ? CANAL_HALF : RulesOf(plan.draft.kind, plan.draft.road).side);
		p.marks.push_back(std::move(m));
	}
	if (was.plans.empty() || was.plans.back().ok) return true;
	p.ok = false; p.problem = "This drawing no longer fits here: " + was.plans.back().problem; p.where = was.plans.back().where;
	return false;
}

/* ---------------------------------------------------------------- A whole line */

/** What was found last. Looking takes some hundredths of a second, so each question is asked once: a move of the mouse needs the same one again. */
struct Proposal {
	NetworkPtr on;
	std::shared_ptr<const Buildings> beside; ///< A new house can stand in the way.
	SitesPtr works;
	uint8_t company = 0;
	LineWish wish;
	WholeLine line;
};
static std::mutex found_lock;
static std::vector<std::shared_ptr<const Proposal>> found; ///< The newest last: the cheap and the flat one, and those before.
static LineWish WishOf(const Hand &h, bool flat)
{
	LineWish wish;
	wish.like = Begin(h, h.at);
	wish.like.ax = wish.like.ay = wish.like.bx = wish.like.by = wish.like.a_up = wish.like.b_up = wish.like.dx = wish.like.dy = 0;
	wish.like.has_dir = false;
	wish.points = {h.line.from};
	if (h.line.ends) wish.points.insert(wish.points.end(), h.line.through.begin(), h.line.through.end());
	wish.points.push_back(h.line.ends ? h.line.to : h.at);
	wish.flat = flat; wish.both = Both(h.ask);
	return wish;
}
/** Whether nothing was built or taken away beside it since then. In a busy world somebody builds every few seconds, but hardly ever here. */
static bool Fits(const Proposal &p, const NetworkPtr &net)
{
	if (p.on == net) return true;
	if (!p.line.problem.empty()) return false;
	constexpr double BESIDE = 40;
	struct Box { double x0 = 1e18, y0 = 1e18, x1 = -1e18, y1 = -1e18; void Add(Vec2 q) { this->x0 = std::min(this->x0, q.x); this->y0 = std::min(this->y0, q.y); this->x1 = std::max(this->x1, q.x); this->y1 = std::max(this->y1, q.y); } };
	std::vector<Box> pieces(p.line.plans.size());
	for (size_t i = 0; i < pieces.size(); i++) for (const Vec3 &q : p.line.plans[i].line) pieces[i].Add(q.XY());
	const auto &was = p.on->edges, &now = net->edges;
	for (size_t i = 0; i < std::max(was.size(), now.size()); i++) {
		const Edge *a = i < was.size() ? was[i].get() : nullptr, *b = i < now.size() ? now[i].get() : nullptr;
		if (a != b) for (const Edge *e : {a, b}) if (e) {
			Box it;
			for (Vec2 q : e->line) it.Add(q);
			for (const Box &o : pieces) if (it.x0 < o.x1 + BESIDE && o.x0 < it.x1 + BESIDE && it.y0 < o.y1 + BESIDE && o.y0 < it.y1 + BESIDE) return false;
		}
	}
	return true;
}
/** @param net Only one that can still be built like that in this network. Null: the newest, that the player has seen. */
static std::shared_ptr<const Proposal> Known(const NetworkPtr &net, uint8_t company, const LineWish &wish)
{
	auto same = [&](const LineWish &o) { return o.flat == wish.flat && o.both == wish.both && o.like == wish.like && std::equal(o.points.begin(), o.points.end(), wish.points.begin(), wish.points.end(), [](Vec2 a, Vec2 b) { return a.x == b.x && a.y == b.y; }); };
	const std::lock_guard<std::mutex> hold(found_lock);
	for (size_t i = found.size(); i-- > 0;) if (found[i]->company == company && same(found[i]->wish) && (!net || Fits(*found[i], net))) return found[i];
	return nullptr;
}
static std::shared_ptr<const Proposal> LookFor(const Ground &g, const Terrain &land, const Hand &h, bool flat)
{
	static const std::vector<House> NONE;
	const LineWish wish = WishOf(h, flat);
	/* A click on the button builds what the player saw. The command looks itself whether a new house is in the way. */
	if (auto old = Known(g.net, g.company, wish); old && ((old->beside == g.around->buildings && old->works == g.around->sites) || h.ask.Filter(L_BUILD))) return old;
	auto now = std::make_shared<Proposal>();
	now->on = g.net; now->beside = g.around->buildings; now->works = g.around->sites; now->company = g.company; now->wish = wish;
	now->line = FindLine(land, *g.net, g.houses ? *g.houses : NONE, *g.around, wish);
	const std::lock_guard<std::mutex> hold(found_lock);
	found.push_back(now);
	if (found.size() > 6) found.erase(found.begin());
	return now;
}
static void ShowWhole(const WholeLine &line, Tone tone, double wide, Preview &p)
{
	for (const Plan &plan : line.plans) if (plan.line.size() > 1) {
		Mark m;
		m.points = plan.line; m.hangs = true; m.tone = plan.ok ? tone : Tone::Bad; m.wide = wide;
		p.marks.push_back(std::move(m));
	}
}
/** Where the game found no way: straight from there to the points that are left, so that the player has something to pull. */
static std::vector<Vec3> RestOf(const Proposal &p)
{
	std::vector<Vec3> out;
	if (p.line.problem.empty() || p.wish.points.empty()) return out;
	const Vec2 from = !p.line.plans.empty() && !p.line.plans.back().line.empty() ? p.line.plans.back().line.back().XY() : p.wish.points[p.line.leg];
	out.push_back({from.x, from.y, 0});
	for (size_t i = p.line.leg + 1; i < p.wish.points.size(); i++) out.push_back({p.wish.points[i].x, p.wish.points[i].y, 0});
	return out;
}
/** "3, 240 m together": the stretches of a line on a bridge (1) or in a tunnel (3). */
static std::string Stretches(const std::vector<Plan> &plans, uint8_t state)
{
	int count = 0;
	double metres = 0;
	bool in = false;
	for (const Plan &plan : plans) for (size_t i = 0; i < plan.state.size(); i++) {
		const bool now = plan.state[i] == state;
		count += now && !in;
		if (now && plan.state.size() > 1 && i) metres += plan.length / double(plan.state.size() - 1);
		in = now;
	}
	return !count ? "" : count == 1 ? Long(metres) : std::to_string(count) + ", " + Long(metres) + " together";
}
static Preview WholeWork(const Ground &g, const Terrain &land, const Hand &h)
{
	const Hand::Line &l = h.line;
	const bool track = h.ask.tab == 0;
	const char *const icon = track ? "Track" : "Street";
	Preview p;
	p.shown = true; p.what = track ? "A whole line" : "A whole road";
	auto points = [&](Preview &to) {
		if (l.on) to.marks.push_back(Spot({l.from.x, l.from.y, 0}, icon, Tone::Normal));
		for (Vec2 q : l.through) to.marks.push_back(Spot({q.x, q.y, 0}, "Place", Tone::Normal));
		if (l.ends) to.marks.push_back(Spot({l.to.x, l.to.y, 0}, "Finish", Tone::Normal));
	};
	if (!l.on || (!l.ends && (h.at - l.from).Length() < 100)) {
		p.problem = l.on ? "Click where it ends." : "Click where it begins.";
		points(p);
		if (!l.on) p.marks.push_back(Spot({h.at.x, h.at.y, 0}, icon, Tone::Normal));
		return p;
	}
	const bool flat = Yes(h.ask, L_FLAT, false);
	const std::shared_ptr<const Proposal> mine = LookFor(g, land, h, flat);
	const WholeLine &line = mine->line;
	const Draft &like = mine->wish.like;
	const double wide = 2 * RulesOf(like.kind, like.road).side;
	/* The other proposal, paler. Not while something moves, because each place would need both. */
	if (l.ends && l.grip < 0 && !h.ask.Filter(L_BUILD)) { // Nor for the click that builds: it does not wait for a search.
		const std::shared_ptr<const Proposal> other = LookFor(g, land, h, !flat);
		if (other->line.problem.empty()) {
			ShowWhole(other->line, Tone::Dim, wide, p);
			double steepest = 0;
			for (const Plan &plan : other->line.plans) steepest = std::max(steepest, plan.grade);
			p.facts.push_back(Fact(flat ? "The cheap way" : "The flat way", Say(Long(other->line.length) + ", at most " + Percent(steepest))));
			p.facts.push_back(Fact(flat ? "Price of the cheap way" : "Price of the flat way", Number(double(other->line.cost), Measure::Money)));
		}
	}
	ShowWhole(line, line.problem.empty() ? Tone::Good : Tone::Dim, wide, p);
	if (Mark rest; !line.problem.empty()) { rest.points = RestOf(*mine); rest.wide = 2; rest.tone = Tone::Bad; if (rest.points.size() > 1) p.marks.push_back(std::move(rest)); }
	points(p);
	if (!line.problem.empty()) {
		p.problem = line.problem;
		if (l.ends) p.problem += " Pull the line to lead it around this place.";
		p.where = line.where;
		return p;
	}
	std::vector<const Plan *> all;
	Measured m;
	double bend = 1e9;
	int trees = 0;
	for (const Plan &plan : line.plans) { if (plan.draft.beside == Draft::Beside::No) all.push_back(&plan); m.steepest = std::max(m.steepest.value_or(0), plan.grade); bend = std::min(bend, plan.radius); trees += plan.trees; }
	p.what = Long(line.length) + " of " + (track ? Lower(SpecOf(like.rail).name) + (like.rail == Rail::Plain ? " track" : "") : Lower(SpecOf(like.road).name));
	m.length = line.length; m.rise = line.plans.back().line.back().z - line.plans.front().line.front().z;
	std::vector<Row> facts = m.Rows();
	if (bend < 5000) facts.push_back(Fact("Tightest bend", Number(bend, Measure::Metres)));
	if (const std::string s = Stretches(line.plans, 1); !s.empty()) facts.push_back(Fact("Bridges", Say(s)));
	if (const std::string s = Stretches(line.plans, 3); !s.empty()) facts.push_back(Fact("Tunnels", Say(s)));
	if (trees > 0) facts.push_back(Fact("Trees to fell", Number(trees, Measure::Count)));
	if (line.crosses) facts.push_back(Fact("Look out", Say("it crosses " + Many(line.crosses, "track", "tracks") + " of yours at the same height: trains wait there for each other", Tone::Warning)));
	p.facts.insert(p.facts.begin(), std::make_move_iterator(facts.begin()), std::make_move_iterator(facts.end()));
	AddRide(p, all, g.ride);
	AddView(p, all, land, g.around->woods.get());
	Below(g, land, line.plans, p);
	Joins(g, line.plans, p);
	Finish(g, p, line.cost, false);
	if (p.lacks) { const auto far_on = BeyondMoney(line.plans, g.purse.cash); for (size_t i = 0; i < far_on.size(); i++) p.beyond.insert(p.beyond.end(), line.plans[i].line.begin() + far_on[i].first, line.plans[i].line.begin() + far_on[i].second); }
	Build build{line.plans[0].draft, {}};
	for (size_t i = 1; i < line.plans.size(); i++) build.more.push_back(line.plans[i].draft);
	p.commands = {By(h.ask, std::move(build))};
	p.after = line.plans.back().after;
	for (const Plan &plan : line.plans) p.edges.insert(p.edges.end(), plan.fresh.begin(), plan.fresh.end());
	return p;
}
/** The points of a line, first the beginning and then the end, and how the mouse moves them. */
static Reply UseWhole(const World &w, const Hand &hand, const Mouse &m)
{
	Reply r;
	r.hand = hand;
	Hand &h = r.hand;
	Hand::Line &l = h.line;
	const bool pressed = m.down && !hand.down && m.over;
	h.at = m.at; h.over = m.over; h.far = m.far; h.other = m.other; h.down = m.down && (hand.down || m.over);
	for (size_t i = 0; i < h.ask.prices.size(); i++) {
		const auto way = l.ends ? Known(nullptr, h.ask.company, WishOf(h, i == 1)) : nullptr;
		h.ask.prices[i] = way && way->line.problem.empty() ? way->line.cost : -1;
	}
	if (h.ask.Filter(L_BUILD)) {
		h.ask = h.ask.With(L_BUILD, 0);
		const auto seen = l.ends ? Known(nullptr, h.ask.company, WishOf(h, Yes(h.ask, L_FLAT, false))) : nullptr;
		if (!l.ends) r.say = "Click where it begins, and then where it ends.";
		else if (!seen) r.say = "One moment: the game is still looking for the way. Then you see what it costs.";
		else if (!seen->line.problem.empty()) r.say = seen->line.problem;
		else {
			l.price = seen->line.cost;
			if (!Known(w.Net(), h.ask.company, seen->wish)) r.say = "Something was built beside this line. The game looks at it once more, and then builds it.";
		}
		if (l.price < 0) return r;
	}
	if (l.price >= 0 && !pressed) {
		const auto known = Known(w.Net(), h.ask.company, WishOf(h, Yes(h.ask, L_FLAT, false)));
		if (!known) return r;
		const int64_t price = std::exchange(l.price, -1);
		if (known->line.problem.empty() && known->line.cost > price + price / 20) { r.say = "Something was built beside this line, and now it costs more. Press the button again if that is fine."; return r; }
		Hand build = h;
		build.ask = h.ask.With(L_BUILD, 1);
		const Preview p = See(w, build);
		if (p.ok) r.act = Send(h.ask, p.commands); else r.say = p.problem;
		return r;
	}
	l.price = -1; // A click in the land: it is not finished yet.
	if (!l.on) { if (pressed) { l = {}; l.on = true; l.from = m.at; } return r; }
	if (!l.ends) {
		if (!pressed) return r;
		if ((m.at - l.from).Length() < 100) r.say = "This is too close. Click where it ends.";
		else { l.ends = true; l.to = m.at; }
		return r;
	}
	const double reach = std::max(12.0, m.far * 0.02);
	if (l.grip >= 0) {
		const int last = int(l.through.size()) + 1;
		Vec2 &held = l.grip == 0 ? l.from : l.grip == last ? l.to : l.through[size_t(l.grip) - 1];
		if (m.over && m.down && (l.moved || (m.at - h.from).Length() > reach / 2)) { l.moved = true; held = m.at; }
		if (m.down) return r;
		if (!l.moved && l.grip > 0 && l.grip < last) l.through.erase(l.through.begin() + (l.grip - 1));
		l.grip = -1; l.moved = false;
		return r;
	}
	if (!pressed) return r;
	h.from = m.at;
	std::vector<Vec2> all{l.from};
	all.insert(all.end(), l.through.begin(), l.through.end());
	all.push_back(l.to);
	double best = reach;
	for (size_t i = 0; i < all.size(); i++) if (const double off = (all[i] - m.at).Length(); off < best) { best = off; l.grip = int(i); }
	if (l.grip >= 0) return r;
	/* On the line itself: a new point, between those before and after it. */
	if (const auto known = Known(w.Net(), h.ask.company, WishOf(h, Yes(h.ask, L_FLAT, false)))) {
		std::vector<size_t> passed(all.size(), 0);
		std::vector<double> least(all.size(), 1e18);
		size_t n = 0, place = 0;
		auto pass = [&](Vec2 q) {
			n++;
			if (const double off = (q - m.at).Length(); off < best) { best = off; place = n; }
			for (size_t i = 0; i < all.size(); i++) if (const double off = (q - all[i]).Length(); off < least[i]) { least[i] = off; passed[i] = n; }
		};
		for (const Plan &plan : known->line.plans) if (plan.draft.beside == Draft::Beside::No) for (const Vec3 &q : plan.line) pass(q.XY());
		const std::vector<Vec3> rest = RestOf(*known);
		for (size_t i = 0; i + 1 < rest.size(); i++) { const Vec2 a = rest[i].XY(), on = rest[i + 1].XY() - a; const int parts = int(on.Length() / 10) + 1; for (int k = 0; k <= parts; k++) pass(a + on * (double(k) / parts)); }
		if (place) {
			size_t before = 0;
			while (before + 2 < all.size() && passed[before + 1] < place) before++;
			l.through.insert(l.through.begin() + long(before), m.at);
			l.grip = int(before) + 1;
			return r;
		}
	}
	r.say = "Pull the line to change it. The button builds it.";
	return r;
}

static Preview DrawWork(const Ground &g, const Terrain &land, const Hand &h)
{
	if (ModeOf(h.ask) == Mode::Whole) return WholeWork(g, land, h);
	static const std::vector<House> NONE;
	static const char *const NAMES[] = {"Track", "Road", "Tram track", "Canal"};
	const int tab = std::clamp(h.ask.tab, 0, 3);
	const Mode mode = ModeOf(h.ask);
	Hand hand = h;
	if (mode == Mode::Tunnel) {
		std::string why;
		const auto way = Through(g, land, h.ask, h.at, why);
		if (!way) return Fail("A tunnel", why, Vec3{h.at.x, h.at.y, 0});
		hand.line = {}; hand.line.on = true; hand.line.from = way->first; hand.line.from_up = UpOf(h.ask); hand.at = way->second;
	}
	if (mode == Mode::Slip) hand.line.on = true; // One click is enough.
	const char *const icon = tab == 0 ? "Track" : tab == 1 ? "Street" : tab == 2 ? "TramRails" : "Canal";
	if (!hand.line.on || hand.line.pulls) {
		Preview p;
		p.shown = true; p.what = mode == Mode::Bridge ? "A bridge" : NAMES[tab];
		p.problem = hand.line.on ? "Pull to choose the direction, or let go." : mode == Mode::Second || mode == Mode::Loop ? "Click on your track, where it begins." : mode == Mode::Bridge ? "Click where the bridge begins." : "Click where it begins.";
		if (hand.line.on) {
			Mark m;
			m.points = {{hand.line.from.x, hand.line.from.y, 0}, {h.at.x, h.at.y, 0}}; m.wide = 2; m.arrows = true;
			if (hand.line.leaves) p.marks.push_back(m);
		}
		if (!g.drawing.drafts.empty()) ShowDrawing(*PlannedOn(g, land, g.houses ? *g.houses : NONE), p);
		p.marks.push_back(Spot(hand.line.on ? Vec3{hand.line.from.x, hand.line.from.y, 0} : Vec3{h.at.x, h.at.y, 0}, icon, Tone::Normal));
		return p;
	}
	const std::vector<House> &houses = g.houses ? *g.houses : NONE;
	const bool only = h.ask.Filter(L_PLAN) > 0; // It is only planned.
	const std::shared_ptr<const Planned> was = g.drawing.drafts.empty() ? nullptr : PlannedOn(g, land, houses);
	if (was) { Preview p; p.shown = true; p.what = g.drawing.name; if (!ShowDrawing(*was, p)) return p; }
	const Network &net = was && was->after ? *was->after : *g.net;
	const Surroundings *around = was ? &was->around : g.around.get();
	std::string why;
	std::vector<Draft> pieces = mode == Mode::Slip ? Curves(net, hand, why) : Pieces(net, hand);
	if (pieces.empty()) return Fail("A slip", why, Vec3{h.at.x, h.at.y, 0});
	std::vector<Plan> plans = pieces.size() == 1 ? std::vector<Plan>{MakePlan(land, net, houses, pieces[0], around)} : MakePlans(land, net, houses, pieces, around);
	const size_t own = plans.size();
	if (mode != Mode::Slip && Both(h.ask) && plans.back().ok) {
		const bool left = around && around->streets && around->streets->left_hand;
		for (size_t i = 0; i < own; i++) pieces.push_back(OtherHalf(plans[i], left));
		plans = MakePlans(land, net, houses, pieces, around);
	}
	const Plan *bad = nullptr;
	int64_t cost = 0;
	double metres = 0;
	for (size_t i = 0; i < plans.size(); i++) { if (!plans[i].ok && !bad) bad = &plans[i]; cost += plans[i].cost; if (i < own) metres += plans[i].length; }
	const Plan &last = bad ? *bad : plans[own - 1];
	Preview p = TipOf(last);
	if (bad && size_t(bad - plans.data()) >= own) p.problem = "For the other half: " + p.problem + " Or choose One way, and draw each half by itself.";
	/* Traffic needs a way from one half to the other at each end. */
	if (!bad && plans.size() > own && !pieces[0].steady) for (bool end : {false, true}) {
		const Snap &one = end ? plans[own - 1].b : plans[0].a, &other = end ? plans.back().b : plans[own].a;
		const Hit road = one.type ? net.Nearest(one.p.XY(), 2, rv::Kind::Road) : Hit{};
		if (road.edge && net.GetEdge(road.edge)->road != RoadKind::Highway && !other.type) p.facts.push_back(Fact("Look out", Say("only one half joins the road there: end it on the side of a road, and both do", Tone::Warning)));
	}
	const std::string kind = tab == 0 ? Lower(SpecOf(pieces[0].rail).name) + (pieces[0].rail == Rail::Plain ? " track" : "") : tab == 3 ? "canal" : Lower(SpecOf(pieces[0].road).name);
	p.what = mode == Mode::Slip ? "A slip: " + Many(int64_t(pieces.size()), "curve", "curves") : mode == Mode::Tunnel ? "A tunnel" : mode == Mode::Bridge && last.bridge != BridgeKind::Auto ? SpecOf(last.bridge).name : Long(metres) + " of " + (tab == 2 ? "tram track" : kind);
	if (plans.size() > 1) for (Row &r : p.facts) if (r.cells[0].text == "Length") r.cells[1] = Say(Long(metres));
	for (const Plan &plan : plans) if (plan.line.size() > 1) {
		Mark m;
		m.points = plan.line; m.hangs = true; m.tone = bad ? Tone::Bad : Tone::Good; m.arrows = plan.draft.one_way != 0 || plan.draft.road == RoadKind::Highway;
		m.wide = 2 * (tab == 3 ? CANAL_HALF : RulesOf(plan.draft.kind, plan.draft.road).side);
		p.marks.push_back(std::move(m));
	}
	if (last.bridge != BridgeKind::Auto) p.facts.push_back(Fact("Kind of bridge", Say(std::string(SpecOf(last.bridge).name) + ", " + std::to_string(SpecOf(last.bridge).speed) + " km/h")));
	if (tab != 3) { std::vector<const Plan *> rides; for (size_t i = 0; i < std::min(own, plans.size()); i++) rides.push_back(&plans[i]); AddRide(p, rides, g.ride); if (tab != 1 || !SpecOf(pieces[0].road).path) AddView(p, rides, land, around ? around->woods.get() : nullptr); }
	if (was) ShowDrawing(*was, p);
	if (bad) return p;
	if (tab != 3) Below(g, land, plans, p);
	if (tab < 2) Joins(g, plans, p);
	Build build{pieces[0], {pieces.begin() + 1, pieces.end()}};
	if (mode == Mode::Free && tab != 3 && !h.ask.picked.empty()) {
		const Design design = DesignOf(h.ask);
		const LayerPlan more = LayOut(net, plans[0], design);
		if (!more.problem.empty()) { p.ok = false; p.problem = more.problem; return p; }
		build.more.insert(build.more.end(), more.more.begin(), more.more.end());
		build.rows = more.rows; build.walls = more.walls; build.plots = more.plots;
		if (!design.left.empty() || !design.right.empty()) p.facts.push_back(Fact("Beside it", Say((design.name.empty() ? std::string("your design") : design.name) + ", not in this price")));
	}
	if (only) {
		/* Nothing is built, so nothing is paid and no council is asked. */
		int64_t all = cost;
		KeepDrafts keep{g.drawing.id, {}, g.drawing.drafts};
		if (was) for (const Plan &plan : was->plans) all += plan.cost;
		keep.drafts.push_back(build.draft);
		keep.drafts.insert(keep.drafts.end(), build.more.begin(), build.more.end());
		p.ok = true; p.problem.clear(); p.cost.reset();
		p.what = "Only planned: " + p.what;
		p.facts.push_back(Fact("This piece", Number(double(cost), Measure::Money)));
		if (was) p.facts.push_back(Fact("The whole drawing", Number(double(all), Measure::Money)));
		p.commands = {By(h.ask, std::move(keep))};
		if (last.line.size() > 1 && mode == Mode::Free) p.end = last.line.back();
		return p;
	}
	Finish(g, p, cost, false);
	if (p.lacks) { const auto far = BeyondMoney(plans, g.purse.cash); for (size_t i = 0; i < plans.size(); i++) p.beyond.insert(p.beyond.end(), plans[i].line.begin() + far[i].first, plans[i].line.begin() + far[i].second); }
	p.commands = {By(h.ask, std::move(build))};
	p.after = plans.back().after; p.edges = last.fresh;
	if (plans.size() > own) for (size_t i = own; i < plans.size(); i++) p.edges.insert(p.edges.end(), plans[i].fresh.begin(), plans[i].fresh.end());
	if (last.line.size() > 1 && mode == Mode::Free) p.end = last.line.back();
	return p;
}

/* ---------------------------------------------------------------- The mouse */

Reply UseLine(const World &w, const Hand &hand, const Mouse &m)
{
	if (ModeOf(hand.ask) == Mode::Whole) return UseWhole(w, hand, m);
	Reply r;
	r.hand = hand;
	Hand &h = r.hand;
	Hand::Line &l = h.line;
	const bool pressed = m.down && !hand.down && m.over;
	h.at = m.at; h.over = m.over; h.far = m.far; h.other = m.other; h.down = m.down && (hand.down || m.over);
	const Mode mode = ModeOf(h.ask);
	const double pull = std::max(6.0, m.far * 0.02);
	auto build = [&] {
		const Preview p = See(w, h);
		if (!p.ok) { r.say = p.problem; return false; }
		r.act = Send(h.ask, p.commands);
		/* The next piece goes on from here. */
		if (p.end) { l = {}; l.on = true; l.from = p.end->XY(); l.from_up = UpOf(h.ask); } else l = {};
		return true;
	};
	if (mode == Mode::Tunnel || mode == Mode::Slip) { if (pressed) build(); return r; }
	if (!l.on) {
		if (!pressed) return r;
		l = {};
		l.on = l.pulls = true; l.from = m.at; l.from_up = UpOf(h.ask);
		return r;
	}
	if (l.pulls) {
		if (!m.down) l.pulls = false;
		else if (m.over && (m.at - l.from).Length() > pull) { l.leaves = true; l.way = m.at; }
		return r;
	}
	if (l.pinned) {
		if (m.over && m.down) { if ((m.at - l.pin).Length() > pull) { l.arrives = true; l.turn = m.at; } return r; }
		if (m.down) return r;
		if (!build()) l.pinned = l.arrives = false;
		return r;
	}
	if (pressed) { l.pinned = true; l.arrives = false; l.pin = m.at; }
	return r;
}

/* ---------------------------------------------------------------- The panel */

static std::string NotYet(int32_t from, int32_t year) { return !from ? "Nobody makes this yet." : from > year ? "Not before " + std::to_string(from) + "." : ""; }
static Part Group(std::string title, std::vector<Button> list) { Part p; p.kind = Part::Kind::Buttons; p.title = std::move(title); p.buttons = std::move(list); return p; }
static Part Bridges(const Ask &ask, int32_t year, bool canal, bool pictures)
{
	static const char *const PICTURES[] = {"", "BridgeTimber", "BridgeStone", "BridgeIron", "BridgeSteel", "BridgeConcrete", "BridgeSteelArch", "BridgeHanging", "BridgeCables", "BridgeTube"};
	static_assert(std::size(PICTURES) == size_t(BridgeKind::COUNT));
	const int now = Or(ask, L_BRIDGE, 0);
	std::vector<Button> list;
	for (int i = 0; i < int(BridgeKind::COUNT); i++) {
		const BridgeSpec &s = SpecOf(BridgeKind(i));
		if (canal && i && !s.water) continue;
		Button b = Pictured(200 + i, ask, L_BRIDGE, i, i == now, PICTURES[i], "Bridge", i ? s.name : "What fits best",
			i ? std::to_string(s.speed) + " km/h, up to " + Long(s.longest) + " long and " + Long(s.highest) + " high. " + Percent(s.price / 1000.0) + " of the usual price" : "The game chooses for each bridge, by its length and height");
		list.push_back(i ? Grey(std::move(b), NotYet(std::max(s.from, 1), year)) : std::move(b));
	}
	/* A window for bridges alone has them all as pictures. Elsewhere one button is enough. */
	if (!pictures) {
		std::vector<Option> options;
		for (const Button &b : list) options.push_back({b.id - 200, "Bridge", b.text, b.enabled, b.why, false, -1});
		Button menu = Menu(199, ask, L_BRIDGE, 0, "The kind for all bridges of this line", std::move(options));
		KeyOn(menu, ask, Deed::Bridge);
		return Group("Kind of bridge", {std::move(menu)});
	}
	list[0].picture = "BridgeStone"; list[0].badge = "Star";
	KeyNext(list, ask, Deed::Bridge);
	return Group("Kind of bridge", std::move(list));
}
/** Lines that wait to be built: the switch, and what was drawn before. */
static Part Drawings(const World &w, const Ask &ask)
{
	Part p;
	p.kind = Part::Kind::Table; p.title = "Draw now, build later"; p.empty = "No drawing waits to be built.";
	p.columns.resize(1);
	p.columns[0].grows = true;
	const int from = ask.Filter(L_PLAN);
	const Kept *now = DrawingOf(w, ask);
	uint32_t newest = 0;
	for (auto &[id, k] : w.Drafts()) newest = std::max(newest, id);
	Button only = Press(700, "Edit", "Only plan it", from ? "Build at once again" : "Lines are kept as a drawing. You build them later, all at once", Go(ask.With(L_PLAN, from ? 0 : int32_t(newest) + 1)));
	only.pressed = from > 0;
	p.buttons.push_back(std::move(only));
	if (now) p.buttons.push_back(Press(701, "Plus", "Another drawing", "The next line begins a new one", Go(ask.With(L_PLAN, int32_t(newest) + 1))));
	for (auto &[id, k] : w.Drafts()) {
		if (k.company != ask.company || k.drafts.empty()) continue;
		Row r;
		r.key = id; r.picked = now && now->id == id;
		Cell name = Say(k.name);
		name.icon = "Edit"; name.tip = Many(int64_t(k.drafts.size()), "piece", "pieces");
		r.cells = {name};
		r.act = Go(ask.With(L_PLAN, r.picked ? 0 : int32_t(id)));
		/* Its first commands build it, and the last one throws the drawing away. When it cannot be built, it stays. */
		const Draft &first = k.drafts[0];
		Input sure;
		sure.need = Need::Sure; sure.question = "Build all of " + k.name + " now?";
		r.buttons.push_back(Press(1, "Check", "Build", "Build all of it now", sure, [ask, k = k](const Given &) {
			Act a = Send(ask, {By(ask, Build{k.drafts[0], {k.drafts.begin() + 1, k.drafts.end()}}), By(ask, KeepDrafts{k.id, {}, {}})}, "Built");
			a.go = ask.With(L_PLAN, 0);
			return a;
		}));
		Act look;
		look.look = Look{{Metres(first.ax), Metres(first.ay)}, 600};
		r.buttons.push_back(Press(2, "Look", "", "Go there", look));
		Input called;
		called.need = Need::Text; called.question = "Name of this drawing"; called.text = k.name; called.filled = true;
		r.buttons.push_back(Press(3, "Edit", "", "Another name", called, [ask, k = k](const Given &g) { return Send(ask, {By(ask, KeepDrafts{k.id, g.text, k.drafts})}); }));
		Act away = Send(ask, {By(ask, k.drafts.size() > 1 && r.picked ? KeepDrafts{id, {}, {k.drafts.begin(), k.drafts.end() - 1}} : KeepDrafts{id, {}, {}})});
		if (r.picked) r.buttons.push_back(Press(4, "Undo", "", "Take away its last piece", away));
		Input gone;
		gone.need = Need::Sure; gone.question = "Throw " + k.name + " away?";
		Button bin = Press(5, "Bin", "", "Throw it away", gone, [ask, id = id](const Given &) { Act a = Send(ask, {By(ask, KeepDrafts{id, {}, {}})}); a.go = ask.With(L_PLAN, 0); return a; });
		bin.shape = Shape::Danger;
		r.buttons.push_back(std::move(bin));
		p.rows.push_back(std::move(r));
	}
	p.total = int32_t(p.rows.size());
	return p;
}
static Sheet DrawPanel(const World &w, const Ask &given)
{
	const Ask ask = given.With(L_BUILD, 0); // Or after a line that could not be built each other button would build it.
	const int32_t year = w.Money()->Today().year;
	const int tab = std::clamp(ask.tab, 0, 3);
	const Mode mode = ModeOf(ask);
	std::vector<Part> parts;
	std::vector<Button> kinds;
	if (tab == 0) {
		static const char *const PICTURES[] = {"TrackPlain", "TrackElectric", "TrackMonorail", "TrackMaglev"}, *const ICONS[] = {"Track", "Wires", "Monorail", "Maglev"};
		const int now = Or(ask, L_SORT, 0);
		for (int i = 0; i < int(Rail::COUNT); i++) { const RailSpec &s = SpecOf(Rail(i)); kinds.push_back(Grey(Pictured(100 + i, ask, L_SORT, i, i == now, PICTURES[i], ICONS[i], s.name, s.kmh ? "Up to " + std::to_string(s.kmh) + " km/h" : "Only bends and slopes hold trains up"), i ? NotYet(s.from, year) : "")); }
	} else if (tab == 1) {
		static const char *const PICTURES[] = {"RoadStreet", "RoadCountry", "RoadAvenue", "RoadHighway", "RoadTramway", "RoadFootpath", "RoadCyclepath", "RoadLane"}, *const ICONS[] = {"Street", "Country", "Avenue", "Highway", "TramRails", "Footpath", "Cycleway", "Lane"};
		const int now = std::max(0, Or(ask, L_SORT, 0));
		for (int i = 0; i < int(RoadKind::COUNT); i++) if (RoadKind(i) != RoadKind::Tramway) {
			const RoadSpec &s = SpecOf(RoadKind(i));
			kinds.push_back(Grey(Pictured(100 + i, ask, L_SORT, i, i == now, PICTURES[i], ICONS[i], s.name, s.path ? "No vehicles come here" : Many(s.lanes, "lane", "lanes") + " in each direction, up to " + std::to_string(s.kmh) + " km/h"), NotYet(s.from, year)));
		}
	} else if (tab == 2) {
		const int now = Or(ask, L_SORT, 0) == 1;
		const std::string no = NotYet(SpecOf(RoadKind::Tramway).from, year);
		kinds.push_back(Grey(Pictured(100, ask, L_SORT, 0, now == 0, "RoadTramway", "TramRails", "Tram track", "Only for trams, on grass"), no));
		kinds.push_back(Grey(Pictured(101, ask, L_SORT, 1, now == 1, "RoadStreet", "Street", "Street with rails", "Trams and other traffic together"), no));
	}
	if (!kinds.empty()) { KeyNext(kinds, ask, Deed::NextKind); if (mode != Mode::Slip && (mode != Mode::Bridge || tab == 1)) parts.push_back(Group("Kind", std::move(kinds))); } // The bar has the kind of track.
	if (mode == Mode::Bridge) parts.push_back(Bridges(ask, year, false, true));

	if (mode == Mode::Whole) {
		const bool flat = Yes(ask, L_FLAT, false);
		auto priced = [&](const char *name, int i) { return std::string(name) + (ask.prices[i] < 0 ? "" : ": " + Cash(ask.prices[i])); };
		parts.push_back(Group("Which way", {Pictured(40, ask, L_FLAT, 0, !flat, "", "Money", priced("Cheap", 0), "What costs least of the ways that the game finds"), Pictured(41, ask, L_FLAT, 1, flat, "", "KeepSlope", priced("Flat", 1), tab == 0 ? "With half of the usual slopes, so that heavy trains stay fast. It is longer or dearer" : "With half of the usual slopes. It is longer or dearer")}));
		parts.push_back(Group("", {Press(45, "Check", ask.prices[flat] < 0 ? "Build it" : "Build it for " + Cash(ask.prices[flat]), "Builds the line that you see", Go(ask.With(L_BUILD, 1)))}));
	}

	std::vector<Button> how;
	auto toggle = [&](int id, size_t filter, bool usual, const char *icon, const char *text, const char *tip, std::optional<Deed> deed) { Button b = Toggle(id, ask, filter, usual, icon, text, tip); if (deed) KeyOn(b, ask, *deed); return b; };
	if ((tab == 1 || tab == 2) && mode != Mode::Whole) how.push_back(toggle(10, L_STRAIGHT, mode == Mode::Bridge || mode == Mode::Tunnel, "Straight", "Straight", "Straight pieces. Otherwise smooth bends", Deed::Straight));
	if (tab < 3 && mode != Mode::Second && mode != Mode::Loop && mode != Mode::Slip) {
		if (mode != Mode::Whole) how.push_back(toggle(11, L_STEADY, mode == Mode::Bridge || mode == Mode::Tunnel, "KeepSlope", "Steady slope", "One even slope, through hills and over valleys. Otherwise it follows the land", Deed::Steady));
		if (mode != Mode::Tunnel) how.push_back(toggle(12, L_OPENS, false, "OpenBridge", "Opens for ships", "Low bridges, with a part that opens", Deed::Opens));
	}
	if (tab == 1) {
		const int sort = std::max(0, Or(ask, L_SORT, 0));
		const RoadSpec &s = SpecOf(RoadKind(std::min(sort, int(RoadKind::COUNT) - 1)));
		how.push_back(Grey(toggle(13, L_ONEWAY, false, "OneWay", "One way", sort == int(RoadKind::Highway) ? "Only one half of the highway. Otherwise both directions beside each other" : "Traffic only goes in the direction in which you draw", Deed::OneWay), s.path ? "No vehicles come here." : ""));
		how.push_back(Grey(toggle(14, L_RAILS, false, "TramRails", "Tram rails", "With rails for trams", Deed::Rails), s.path ? "Trams cannot use a path." : sort == int(RoadKind::Highway) ? "Trams cannot use a highway." : NotYet(SpecOf(RoadKind::Tramway).from, year)));
	}
	if (mode == Mode::Second || mode == Mode::Loop) { Button b = Press(15, "Mirror", "Other side", "On the other side of that track", Go(ask.With(L_SIDE, ask.Filter(L_SIDE) == 2 ? 0 : 2))); b.pressed = ask.Filter(L_SIDE) == 2; how.push_back(std::move(b)); }
	if (mode == Mode::Slip) {
		static const char *const WORDS[][2] = {{"Both curves", "Trains can change from each track to the other"}, {"One curve", "Trains can change on one side of the crossing"}, {"The other curve", "Trains can change on the other side of the crossing"}};
		for (int i = 0; i < 3; i++) how.push_back(Pictured(50 + i, ask, L_SIDE, i - 1, i == ask.Filter(L_SIDE), "", i ? "Curve" : "Join", WORDS[i][0], WORDS[i][1]));
	}
	if (mode == Mode::Free && tab < 3) {
		Ask beside = ask;
		beside.window = Window::Beside; beside.filter.clear(); beside.about = 0; beside.kind = 0; beside.tab = 0; beside.other = 0;
		Button b = Press(16, "Design", "Beside it", "Paths, trees, tracks, walls and houses that come with each new line", Go(beside));
		b.pressed = !ask.picked.empty();
		KeyOn(b, ask, Deed::Beside);
		how.push_back(std::move(b));
	}
	if (!how.empty()) parts.push_back(Group("How it runs", std::move(how)));
	if (tab < 3 && (mode == Mode::Free || mode == Mode::Whole)) {
		std::vector<Button> wish;
		const int now = Or(ask, L_WISH, 0);
		static const char *const WORDS[][3] = {{"Convert", "As usual", "What is cheapest"}, {"Bridge", "Bridges and tunnels", "As soon as they are possible"}, {"Cliff", "Banks and cuttings", "As long as they are possible"}};
		for (int i = 0; i < 3; i++) wish.push_back(Pictured(20 + i, ask, L_WISH, i, i == now, "", WORDS[i][0], WORDS[i][1], WORDS[i][2]));
		parts.push_back(Group("Through hills and valleys", std::move(wish)));
	}
	if (mode == Mode::Free || mode == Mode::Whole) parts.push_back(Bridges(ask, year, tab == 3, false));
	if (mode == Mode::Free || mode == Mode::Bridge) {
		const int up = int(UpOf(ask));
		auto step = [&](int id, const char *icon, const char *text, const char *tip, int to, Deed deed) { Button b = Press(id, icon, text, tip, Go(ask.With(L_UP, std::clamp(to, UP_LEAST, UP_MOST) - UP_LEAST + 1))); KeyOn(b, ask, deed); return Grey(std::move(b), to < UP_LEAST || to > UP_MOST ? "It cannot go farther." : ""); };
		Button level = Press(32, "Back", "On the ground", "The end lies on the land again", Go(ask.With(L_UP, 0)));
		level.pressed = up == 0;
		parts.push_back(Group("Its end: " + (up ? std::to_string(std::abs(up)) + " m " + (up > 0 ? "above" : "below") + " the ground" : std::string("on the ground")), {step(30, "Up", "Higher", "The end of the next piece goes up by 1 m. Hold the key to go on", up + 1, Deed::Higher), step(31, "Down", "Lower", "The end of the next piece goes down by 1 m. Hold the key to go on", up - 1, Deed::Deeper), level}));
	}
	std::vector<std::string> help;
	switch (mode) {
		case Mode::Free: help = {"Click where it begins, and then for each next point. It joins what is there by itself.", "Hold the button at a point and pull to choose its direction. The right button ends the line."}; if (tab == 3) help.push_back("Locks and aqueducts come by themselves where the land rises or falls."); break;
		case Mode::Bridge: help = {"Click on one side, and then on the other. It goes over the roads and tracks in between.", "Bridges also come by themselves while you draw."}; break;
		case Mode::Tunnel: help = {"Click at the foot of a slope, or at the end of your road or track in front of a hill.", "The game finds the other side, and shows it before you click."}; break;
		case Mode::Second: help = {"Click on your track where the second one begins, and then where it ends."}; break;
		case Mode::Whole: help = {"Click where it begins, and then where it ends. The game finds the way.", "Pull the line to lead it over another place. A click on such a point takes it away again.", "An end on a track or a road joins it. Nothing is built before you choose Build it."}; break;
		case Mode::Slip: help = {"Click where two of your tracks cross at the same height. You see the curves before you click.", "The tracks must cross at a small angle, with no switch near by."}; break;
		case Mode::Loop: help = {"Click on your track where the loop leaves it, and then where it comes back. Trains can pass each other there."}; break;
	}
	if (mode != Mode::Whole) parts.push_back(Drawings(w, ask));
	Sheet s = Panel(ask, {}, {}, std::move(help));
	static const char *const TITLES[] = {"Track", "Road", "Tram track", "Canal"}, *const ICONS[] = {"Track", "Street", "TramRails", "Canal"};
	s.title = mode == Mode::Bridge ? "Bridge" : mode == Mode::Tunnel ? "Tunnel" : mode == Mode::Second ? "Second track" : mode == Mode::Loop ? "Passing loop" : mode == Mode::Slip ? "Slip" : mode == Mode::Whole ? tab == 0 ? "Whole line" : "Whole road" : TITLES[tab];
	s.icon = mode == Mode::Bridge ? "Bridge" : mode == Mode::Tunnel ? "Tunnel" : mode == Mode::Whole ? "Curve" : ICONS[tab];
	s.parts.insert(s.parts.begin(), std::make_move_iterator(parts.begin()), std::make_move_iterator(parts.end()));
	return s;
}

const std::vector<Kit> &DrawKits()
{
	static const std::vector<Kit> LIST = {{Window::Draw, "Draw", "Track", "Roads, tracks and canals", Kit::Grip::Click, nullptr, DrawPanel, DrawWork}};
	return LIST;
}

} // namespace rvui
