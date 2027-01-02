// Riverfold: the tools for what stands alone: the headquarters, an industry and a town. See Docs/tools.md.
#include "toolkit.h"
#include "places.h"
#include "rvui/measure.h"
#include <algorithm>

namespace rvui {

using namespace rv;

/** What a click does: the command, then this tool goes away, because nobody wants a second one at once. */
static void Once(const Hand &h, Preview &p, Command command, std::string done, Window then)
{
	p.commands = {command};
	Act a = Send(h.ask, {std::move(command)}, std::move(done));
	a.put_away = h.ask.window;
	if (then != Window::None) { a.go = OpenAt(h.ask, then); a.about_new = true; }
	p.act = std::move(a);
}

/* ---------------------------------------------------------------- Headquarters */

enum { H_TURN };
/** Which of the 24 directions: chosen by hand, or what Use() found. */
static int TurnNow(const Ask &ask, size_t filter) { const int v = ask.Filter(filter); return v > 0 ? (v - 1) % 24 : int(ask.other % 24); }
PlaceHead HeadOf(const Ask &ask, Vec2 at) { return {Mm(at.x), Mm(at.y), TurnNow(ask, H_TURN) * 15000}; }
static Sheet HeadPanel(const World &w, const Ask &ask)
{
	const auto me = w.Money()->companies.find(ask.company);
	if (me == w.Money()->companies.end()) return Panel(ask, {}, {}, {"First you need a company."});
	Sheet s = Panel(ask, {}, {}, {"Click on dry and fairly level ground. The arrow shows the door.", "It grows with your performance, always on the same ground.", me->second.head.built ? "Moving costs a part of the value of your company." : "People and mail of your headquarters travel too, when a station is near."});
	s.parts.insert(s.parts.begin(), Turning(ask, false));
	return s;
}
static Preview HeadWork(const Ground &g, const Terrain &land, const Hand &h)
{
	const HeadPlan &plan = g.head;
	const PlaceHead c = HeadOf(h.ask, h.at);
	Preview p;
	p.shown = true; p.what = "Headquarters"; p.problem = plan.problem;
	if (plan.ok) Finish(g, p, plan.cost, false);
	auto ghost = std::make_shared<Ghost>();
	ghost->company = h.ask.company; ghost->outline = plan.outline;
	ghost->head = Ghost::Head{{h.at.x, h.at.y, plan.outline.corners.empty() ? land.Height(h.at.x, h.at.y) : plan.z}, c.turn / 180000.0 * PI, g.head_size};
	p.ghost = ghost;
	Frame(land, plan.outline, p);
	Once(h, p, By(h.ask, EconomyCommand{c}), "Your headquarters stand here now.", Window::None);
	return p;
}

/* ---------------------------------------------------------------- Industries */

enum { N_TURN };
static Works KindOf(const Ask &ask) { return Works(std::min<uint32_t>(ask.about, 255)); }
FoundIndustry SiteOf(const Ask &ask, Vec2 at)
{
	const int turn = ask.Filter(N_TURN);
	return {KindOf(ask), Mm(at.x), Mm(at.y), turn > 0 ? (turn - 1) % 24 * 15000 : -1};
}
static Sheet SitePanel(const World &w, const Ask &ask)
{
	const Works kind = KindOf(ask);
	if (!Known(kind)) return Panel(ask, {}, {}, {"Choose an industry in the window New industry."});
	const Climate climate = Climate(w.Money()->settings[Setting::Climate]);
	Sheet s = Panel(ask, {}, {}, {"Click where it must stand. The arrow shows its front.", "Everybody may use it, also when you have paid for it."});
	s.title = Capital(SpecOf(kind).name);
	s.back = OpenAt(ask, Window::NewIndustry);
	Part facts;
	facts.kind = Part::Kind::Facts;
	auto list = [&](const char *what, const std::vector<Cargo> &all) { std::string out; for (Cargo c : all) out += (out.empty() ? "" : ", ") + std::string(SpecOf(c).name); if (!out.empty()) facts.rows.push_back(Fact(what, Say(Capital(out)))); };
	list("Needs", NeedsOf(kind, climate)); list("Makes", SlotsOf(kind).out);
	facts.rows.push_back(Fact("Price", Number(double(w.Money()->Cost(SpecOf(kind).price)), Measure::Money)));
	for (size_t i = 0; i < facts.rows.size(); i++) facts.rows[i].key = i + 1;
	s.parts.insert(s.parts.begin(), {std::move(facts), Turning(ask, false)});
	return s;
}
static Preview SiteWork(const Ground &g, const Terrain &land, const Hand &h)
{
	const FoundIndustry c = SiteOf(h.ask, h.at);
	if (!Known(c.kind)) return Fail("An industry", "Choose an industry in the window New industry.");
	const SitePlan &plan = g.site;
	Preview p;
	p.shown = true; p.what = Capital(SpecOf(c.kind).name);
	if (!g.no_site.empty()) p.problem = g.no_site;
	else if (!plan.ok) { p.problem = plan.problem; if (plan.where.x || plan.where.y) p.where = plan.where; }
	else Finish(g, p, plan.cost, false);
	if (!plan.site.parts.empty()) {
		auto ghost = std::make_shared<Ghost>();
		ghost->company = h.ask.company; ghost->outline = plan.outline;
		ghost->site = std::make_shared<const WorksSite>(plan.site);
		p.ghost = ghost;
	}
	Frame(land, plan.outline, p);
	Once(h, p, By(h.ask, EconomyCommand{c}), "It is being built.", Window::Industry);
	return p;
}

/* ---------------------------------------------------------------- Towns */

enum { O_SIZE, O_PATTERN };
struct TownSize { int32_t people; const char *name; };
static constexpr TownSize SIZES[] = {{200, "Village, 200 people"}, {80, "Hamlet, 80 people"}, {400, "Large village, 400 people"}, {600, "Small town, 600 people"}, {1500, "Town, 1,500 people"}, {3000, "Large town, 3,000 people"}};
/** The last two are only for Creative. */
static int SizeNow(const Ask &ask, bool creative) { return std::clamp(Or(ask, O_SIZE, 0), 0, creative ? 5 : 3); }
static Sheet TownPanel(const World &w, const Ask &ask)
{
	const bool creative = Creative(w);
	if (!w.Cities()->rules.founding && !creative) return Panel(ask, {}, {}, {"Companies cannot found towns in this game."});
	std::vector<Option> sizes;
	for (int i = 0; i < int(std::size(SIZES)); i++) {
		Option o{i, "House", SIZES[i].name + (creative ? std::string() : ", " + Cash(w.Money()->Cost(TownPrice(SIZES[i].people))))};
		if (i > 3 && !creative) { o.enabled = false; o.why = "Only possible in Creative."; }
		sizes.push_back(std::move(o));
	}
	Ask now = ask.With(O_SIZE, SizeNow(ask, creative) + 1);
	Sheet s = Panel(ask, {}, {Menu(20, now, O_SIZE, 0, "How large the town begins", std::move(sizes)), Menu(21, ask, O_PATTERN, 0, "How its streets run", {{0, "Street", "Winding streets"}, {1, "Street", "Winding, but well connected"}, {2, "Street", "Small blocks"}, {3, "Street", "Large blocks"}})},
		{"Click on dry and fairly flat land, some hundred metres from other towns.", "You see its first street, and the ground that it will soon need."});
	s.back = OpenAt(ask, Window::Towns);
	return s;
}
static Preview TownWork(const Ground &g, const Terrain &land, const Hand &h)
{
	static const Buildings NONE;
	if (!g.map || !g.around) return Fail("A new town", "This is not possible here.");
	const FoundTown c{Mm(h.at.x), Mm(h.at.y), SIZES[SizeNow(h.ask, g.creative)].people, Pattern(std::clamp(Or(h.ask, O_PATTERN, 0), 0, int(Pattern::COUNT) - 1)), ""};
	const TownLand around{land, *g.net, g.around->buildings ? *g.around->buildings : NONE, *g.around->sites, g.districts, g.around.get(), g.town_rules, g.day, g.year};
	const TownPlan plan = PlanTown(around, *g.map, g.towns, c, g.next_town, g.creative);
	Preview p;
	p.shown = true; p.what = "A new town"; p.problem = plan.problem;
	if (plan.ok) Finish(g, p, g.Cost(plan.cost), false);
	p.facts.push_back(Fact("People", Number(c.people, Measure::Count)));
	p.tone = p.ok ? Tone::Good : p.lacks ? Tone::Warning : Tone::Bad;
	p.marks.push_back(Round(h.at, plan.town.Radius(), p.tone));
	p.marks.push_back(Spot({h.at.x, h.at.y, 0}, "Towns", p.tone));
	if (plan.ok && plan.street.after) { p.after = plan.street.after; p.edges = plan.street.fresh; }
	Once(h, p, By(h.ask, TownCommand{c}), "The town is founded.", Window::Town);
	return p;
}

const std::vector<Kit> &FoundKits()
{
	using G = Kit::Grip;
	static const std::vector<Kit> LIST = {
		{Window::PlaceHead, "Headquarters", "Headquarters", "Where your company lives", G::Click, nullptr, HeadPanel, HeadWork, -1, 0, 0, 0, H_TURN, 24},
		{Window::PlaceIndustry, "New industry", "Industries", "A place for an industry", G::Click, nullptr, SitePanel, SiteWork, -1, 0, 0, 0, N_TURN, 24},
		{Window::PlaceTown, "Found a town", "Towns", "A place for a new town", G::Click, nullptr, TownPanel, TownWork},
	};
	return LIST;
}

} // namespace rvui
