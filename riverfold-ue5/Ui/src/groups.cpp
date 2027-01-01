// Riverfold: groups of vehicles, and the rules for renewal and replacement.
#include "garage.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>
#include <map>
#include <set>

namespace rvui {

using namespace rv;

/** The pages for the four kinds, for a window that is always about one of them. */
static Part Kinds(const Ask &ask, Window window)
{
	static const char *const ICONS[] = {"Train", "Bus", "Ship", "Aircraft"}, *const NAMES[] = {"Trains", "Road vehicles", "Ships", "Aircraft"};
	Part p;
	p.kind = Part::Kind::Buttons;
	for (int k = 0; k < 4; k++) { Button b = Press(1 + k, ICONS[k], NAMES[k], std::string("For ") + Word(Kind(k + 1), true), Go(About(ask, window, Kind(k + 1), 0))); b.shape = Shape::Tab; b.pressed = ask.kind == k + 1; p.buttons.push_back(b); }
	return p;
}
static Ask OneKind(Ask ask) { if (!ask.kind || ask.kind >= uint8_t(Kind::COUNT)) ask.kind = uint8_t(Kind::Train); return ask; }

/* ---------------------------------------------------------------- Groups */

static Button NewGroup(const Ask &ask, int32_t id, uint32_t parent, const std::string &in)
{
	Input i;
	i.need = Need::Text; i.question = "Name of the new group";
	Button b = Press(id, "Group", in.empty() ? "New group" : "", in.empty() ? "Make a new group" : "Make a group inside " + in, i, [ask, parent](const Given &g) { return Send(ask, {Tell(ask, Kind(ask.kind), MakeGroup{g.text, parent})}); });
	b.badge = "Plus";
	return b;
}

Sheet MakeGroups(const World &w, const Ask &given)
{
	const Ask ask = OneKind(given);
	const Kind kind = Kind(ask.kind);
	const Dispatch &all = AllOf(w, kind);
	Sheet s;
	s.title = std::string("Groups of ") + Word(kind, true); s.icon = "Group"; s.company = ask.company;
	s.back = About(ask, Window::Fleet, kind, 0);
	s.parts.push_back(Kinds(ask, Window::Groups));

	struct Sum { int many = 0, trouble = 0; int64_t now = 0, before = 0, load = 0, room = 0; };
	constexpr uint32_t LOOSE = ~0u;        ///< Those without a group.
	std::map<uint32_t, Sum> sums; ///< With everything inside. 0: the whole company.
	Each(w, kind, ask.company, [&](Kind, const Unit &u) {
		int64_t load = 0, room = 0;
		for (const Hold &h : u.holds) { load += h.load.Amount(); room += h.room; }
		auto add = [&](uint32_t g) { Sum &x = sums[g]; x.load += load; x.room += room; x.many++; x.trouble += u.trouble != Unit::Trouble::None || u.state == TrainState::Crashed; x.now += u.earned - u.cost; x.before += u.earned_before - u.cost_before; };
		uint32_t g = u.group;
		for (int k = 0; k < 64 && g; k++) { add(g); auto up = all.groups.find(g); g = up == all.groups.end() ? 0 : up->second.parent; }
		add(0);
		if (!u.group) add(LOOSE);
	});
	/* A tree, by name. */
	std::map<uint32_t, std::vector<const Group *>> inside;
	for (auto &[id, g] : all.groups) if (g.company == ask.company) inside[g.parent].push_back(&g);
	for (auto &[id, list] : inside) std::stable_sort(list.begin(), list.end(), [](const Group *a, const Group *b) { return Natural(a->name) < Natural(b->name); });
	std::vector<std::pair<const Group *, int>> order{{nullptr, 0}};
	const rv::SafeFunction<void(uint32_t, int)> walk = [&](uint32_t parent, int depth) { if (depth < 60) for (const Group *g : inside[parent]) { order.push_back({g, depth}); walk(g->id, depth + 1); } };
	walk(0, 0);
	const bool loose = order.size() > 1;   // With groups: a row for the rest.
	if (loose) order.insert(order.begin() + 1, {nullptr, -1});

	Part list;
	list.kind = Part::Kind::Table;
	list.columns = {Title(ask, 0, "Group", "Coal in the north", false, true), Title(ask, 0, "Vehicles", "Vehicles", true), Title(ask, 0, "This year", "- $ 1,000,000", true), Title(ask, 0, "Last year", "- $ 1,000,000", true), Title(ask, 0, "Each", "- $ 100,000", true, false, "Last year, on average for one vehicle"), Title(ask, 0, "Full", "Full", true, false, "How much of the room is in use now, on the way and at stations together")};
	list.buttons.push_back(NewGroup(ask, 10, 0, ""));
	list.total = int32_t(order.size());
	const int32_t count = std::clamp(ask.count, 1, 500);
	list.from = std::clamp(ask.from, 0, std::max(0, list.total - count));
	s.from = list.from;
	for (int32_t n = list.from; n < std::min(list.total, list.from + count); n++) {
		const auto [g, depth] = order[size_t(n)];
		const bool rest = depth < 0;
		const uint32_t id = g ? g->id : rest ? LOOSE : 0;
		const Sum &x = sums[id];
		Row r;
		r.key = id; r.depth = std::max(depth, 0);
		r.act = Go(About(ask, Window::Fleet, kind, 0).With(2, rest ? -1 : int32_t(id)));
		Cell name = Say(g ? g->name : rest ? "In no group" : std::string("All ") + Word(kind, true), g ? Tone::Normal : Tone::Title);
		name.icon = g ? "Group" : rest ? "Minus" : "List";
		if (g) name.colour = g->colour;
		if (x.trouble) name.tip = Count(x.trouble) + " in trouble";
		r.cells = {name, Number(x.many, Measure::Count, x.trouble ? Tone::Bad : Tone::Normal), Number(double(x.now), Measure::Money, Profit(x.now)), Number(double(x.before), Measure::Money, Profit(x.before)), x.many ? Number(double(x.before / x.many), Measure::Money, Profit(x.before)) : Say(""), x.room ? Number(double(x.load) / double(x.room), Measure::Percent) : Say("")};
		if (x.room) r.cells.back().share = std::min(1.0, double(x.load) / double(x.room));
		/* Better or worse than all of them together. */
		if (const Sum &whole = sums[0]; g && x.many && whole.many) { const int64_t usual = whole.before / whole.many, here = x.before / x.many; r.cells[4].tip = here == usual ? "As all others" : std::string(here > usual ? "Better" : "Worse") + " than the average of all, which is " + Cash(usual); }
		if (rest) { list.rows.push_back(std::move(r)); continue; }
		if (g) {
			std::vector<Command> out, in;
			std::set<uint32_t> lists;
			Each(w, kind, ask.company, [&](Kind, const Unit &u) { if (u.group == id) { out.push_back(Tell(ask, kind, JoinGroup{u.id, 0})); lists.insert(u.list); } });
			if (!lists.empty()) Each(w, kind, ask.company, [&](Kind, const Unit &u) { if (u.group != id && lists.contains(u.list)) in.push_back(Tell(ask, kind, JoinGroup{u.id, id})); });
			const size_t more = in.size();
			Act add = Send(ask, std::move(in));
			add.each = true;
			r.buttons.push_back(Grey(Press(12, "Shared", "", "Add " + (more ? Count(int64_t(more)) + " that share" : std::string("all that share")) + " their orders with one in this group", add), more ? "" : "Everybody with the same orders is in it already."));
			Input take;
			take.need = Need::Sure; take.question = "Take all vehicles out of " + g->name + "? They will be in no group.";
			Act away = Send(ask, std::move(out));
			away.each = true;
			const bool none = away.commands.empty();
			r.buttons.push_back(Grey(Press(13, "Clear", "", "Take all vehicles out of this group", take, [away](const Given &) { return away; }), none ? "No vehicle is in this group itself." : ""));

			Input i;
			i.need = Need::Text; i.question = "New name"; i.text = g->name;
			r.buttons.push_back(Press(1, "Edit", "", "Give it another name", i, [ask, kind, id, colour = g->colour](const Given &v) { return Send(ask, {Tell(ask, kind, ChangeGroup{id, v.text, false, colour})}); }));
			Input c;
			c.need = Need::Pick; c.question = "Colour of the group";
			c.options.push_back({-1, "", "None", true, "", g->colour < 0});
			for (int k = 0; k < COLOURS; k++) c.options.push_back({k, "", "Colour " + std::to_string(k + 1), true, "", g->colour == k, k});
			r.buttons.push_back(Press(2, "Colours", "", "A colour for its vehicles, and to find it in lists", c, [ask, kind, id](const Given &v) { return Send(ask, {Tell(ask, kind, ChangeGroup{id, "", false, int32_t(v.number)})}); }));
			r.buttons.push_back(NewGroup(ask, 3, id, g->name));
			Input to;
			to.need = Need::Pick; to.question = "Where does " + g->name + " go, with everything inside?";
			to.options.push_back({0, "List", "In no other group", g->parent != 0, g->parent ? "" : "It is there already.", !g->parent});
			for (const auto &[o, deep] : order) if (o && o->id != id && !Within(all, o->id, id)) to.options.push_back({o->id, "Group", o->name, o->id != g->parent, o->id != g->parent ? "" : "It is there already.", o->id == g->parent, o->colour});
			const bool nowhere = std::none_of(to.options.begin(), to.options.end(), [](const Option &o) { return o.enabled; });
			r.buttons.push_back(Grey(Press(9, "Next", "", "Put it into another group", to, [ask, kind, id](const Given &v) { return Send(ask, {Tell(ask, kind, MoveGroup{id, uint32_t(v.number)})}); }), nowhere ? "There is no other group for it." : ""));
			Button apart = Press(11, g->apart ? "Locked" : "Unlocked", "", g->apart ? "Rules to replace models for the whole company don't hold here. Click to let them hold" : "Keep it apart from rules to replace models for the whole company", Send(ask, {Tell(ask, kind, KeepApart{id, !g->apart})}));
			apart.pressed = g->apart;
			r.buttons.push_back(apart);
		}
		auto run = [&](int32_t button, const char *icon, const char *text, GroupRun::What what) {
			Input i;
			i.need = Need::Sure; i.question = std::string(text) + " " + Count(x.many) + " " + Word(kind, x.many != 1) + "?";
			Button b = Press(button, icon, "", std::string(text) + " all of them", i, [ask, kind, id, what](const Given &) { return Send(ask, {Tell(ask, kind, GroupRun{id, what})}); });
			r.buttons.push_back(Grey(b, x.many ? "" : "It is empty."));
		};
		run(4, "Start", "Start", GroupRun::Start); run(5, "Halt", "Stop", GroupRun::Stop); run(6, "Service", "Service for", GroupRun::Service);
		r.buttons.push_back(Press(7, "Renew", "", "Replace models in this group", Go(About(ask, Window::Replace, kind, 0).With(0, int32_t(id)))));
		if (g) {
			Input i;
			i.need = Need::Sure; i.question = "Remove the group " + g->name + "? Its vehicles stay, and go to the group around it.";
			Button b = Press(8, "Bin", "", "Remove the group. Its vehicles stay", i, [ask, kind, id](const Given &) { return Send(ask, {Tell(ask, kind, ChangeGroup{id, "", true, -1})}); });
			b.shape = Shape::Danger;
			r.buttons.push_back(b);
		}
		list.rows.push_back(std::move(r));
	}
	s.parts.push_back(std::move(list));
	Part help;
	help.rows.push_back(Sentence("Choose vehicles in the list of vehicles to put them into a group.", Tone::Dim));
	s.parts.push_back(std::move(help));
	return s;
}

/* ---------------------------------------------------------------- Renewal and replacement */

/** Whether one model can come in the place of another. The rules say no to the rest. */
static bool CanFollow(Kind kind, const Model &a, const Model &b)
{
	if (kind == Kind::Train) return a.leads == b.leads && (Carries(a.needs, b.needs) || Carries(b.needs, a.needs)) && (a.partner >= 0) == (b.partner >= 0) && (a.leads || a.load == b.load || (a.looks & b.looks));
	return a.tram == b.tram && a.load == b.load;
}

int32_t BetterFor(const World &w, Kind kind, uint8_t company, uint16_t model)
{
	const Dispatch &all = AllOf(w, kind);
	const Model m = ModelOf(kind, model);
	const int32_t year = w.Money()->Today().year;
	int32_t best = -1, from = 0;
	for (size_t k = 0; k < ModelsOf(kind); k++) {
		const Model o = ModelOf(kind, uint16_t(k));
		if (o.from <= m.from || o.from < from || !CanFollow(kind, m, o) || o.needs != m.needs || (o.partner >= 0 && o.partner < int32_t(k)) || !all.Sells(company, uint16_t(k), year) || all.Hidden(company, uint16_t(k))) continue;
		if (o.kmh < m.kmh || o.power < m.power || o.pull < m.pull || o.room < m.room || o.range < m.range || o.runway > m.runway) continue;
		if (o.kmh == m.kmh && o.power == m.power && o.room == m.room) continue;
		if (kind == Kind::Ship) { const rv::ShipSize a = ShipModels()[model].size, b = ShipModels()[k].size; if (b.draught > a.draught || b.beam > a.beam || b.height > a.height) continue; } // It must fit through the same water.
		best = int32_t(k); from = o.from;
	}
	return best;
}

Sheet MakeReplace(const World &w, const Ask &given)
{
	Ask ask = OneKind(given);
	const Kind kind = Kind(ask.kind);
	const Dispatch &all = AllOf(w, kind);
	const Economy &e = *w.Money();
	uint32_t group = uint32_t(std::max(ask.Filter(0), 0));
	if (auto g = all.groups.find(group); g == all.groups.end() || g->second.company != ask.company) group = 0;
	Habits habit;
	if (auto h = all.habits.find(ask.company); h != all.habits.end()) habit = h->second;
	const int32_t day = e.clock.day, year = e.Today().year;

	Sheet s;
	s.title = std::string("Renewal of ") + Word(kind, true); s.icon = "Renew"; s.company = ask.company;
	s.back = About(ask, Window::Fleet, kind, 0);
	s.parts.push_back(Kinds(ask, Window::Replace));

	Part rules;
	rules.kind = Part::Kind::Buttons; rules.title = "For the whole company";
	Button renew = Press(10, habit.renew ? "Check" : "Renew", habit.renew ? "Old ones are renewed" : "Old ones are not renewed", "An old vehicle is replaced by a new one of the same model, when it is in a depot", Send(ask, {Tell(ask, kind, Renewal{!habit.renew, habit.keep, habit.months})}));
	renew.pressed = habit.renew;
	rules.buttons.push_back(renew);
	Input keep;
	keep.need = Need::Number; keep.question = "Only when so much money is left"; keep.number = std::clamp<int64_t>(habit.keep, 0, 100000000000); keep.most = 100000000000; keep.step = 1000000; keep.measure = Measure::Money;
	rules.buttons.push_back(Press(11, "Money", "Keep " + Cash(habit.keep), "Nothing is renewed or replaced when less money would be left", keep, [ask, kind, on = habit.renew, months = habit.months](const Given &g) { return Send(ask, {Tell(ask, kind, Renewal{on, g.number, months})}); }));
	Input when;
	when.need = Need::Number; when.question = "Months after the end of its life. Below 0: before it"; when.number = habit.months; when.least = -Habits::MOST_MONTHS; when.most = Habits::MOST_MONTHS; when.step = 1;
	const std::string months = std::to_string(std::abs(habit.months)) + (std::abs(habit.months) == 1 ? " month " : " months ");
	Button old = Press(14, "Clock", habit.months ? months + (habit.months < 0 ? "before the end" : "after the end") : "At the end of its life", "When a vehicle is old enough to be renewed, or replaced by a rule for old ones only", when, [ask, kind, now = habit](const Given &g) { return Send(ask, {Tell(ask, kind, Renewal{now.renew, now.keep, int32_t(g.number)})}); });
	old.shape = Shape::Slider;
	rules.buttons.push_back(old);
	Input service;
	service.need = Need::Number; service.question = "Days between two services"; service.number = std::clamp(habit.service, 10, 3650); service.least = 10; service.most = 3650; service.step = 10; service.measure = Measure::Days;
	Button often = Press(12, "Service", "Service each " + Count(habit.service) + " days", "How often vehicles look for a depot. One vehicle can have its own number", service, [ask, kind](const Given &g) { return Send(ask, {Tell(ask, kind, ServiceEvery{0, int32_t(g.number)})}); });
	if (e.settings[Setting::Breakdowns] == 0) Grey(often, "Nothing breaks down in this game, so no service is needed.");
	rules.buttons.push_back(often);
	s.parts.push_back(std::move(rules));

	Part list;
	list.kind = Part::Kind::Table; list.title = "Models that you have";
	std::vector<Option> groups{{0, "", "The whole company"}};
	for (auto &[id, g] : all.groups) if (g.company == ask.company) groups.push_back({id, "Group", g.name, true, "", false, g.colour});
	list.buttons.push_back(Choice(13, ask, 0, "Group", "The whole company", "For which group", groups));
	int wait = 0;
	Each(w, kind, ask.company, [&](Kind, const Unit &u) { wait += !u.to_depot && !u.stopped && u.state != TrainState::InDepot && u.state != TrainState::Crashed && Within(all, u.group, group) && all.Stale(u, e); });
	list.buttons.push_back(Grey(Press(20, "ToDepot", wait ? "Replace " + Count(wait) + " now" : "Replace now", "Those for which something new waits go to a depot at once, and then go on. Otherwise they go when they come past one", Send(ask, {Tell(ask, kind, GroupRun{group, GroupRun::Renew})})), wait ? "" : "Nothing new waits for them, or they are on their way already."));
	const int32_t sort_of = kind == Kind::Train ? ask.Filter(1) : 0, needs = kind == Kind::Train ? ask.Filter(2) : 0;
	if (kind == Kind::Train) {
		list.buttons.push_back(Choice(16, ask, 1, "Filter", "Engines and wagons", "What to show", {{0, "", "Engines and wagons"}, {1, "Train", "Engines"}, {2, "Wagon", "Wagons"}}));
		std::vector<Option> tracks{{0, "", "All tracks"}};
		std::set<int> used;
		Each(w, kind, ask.company, [&](Kind k, const Unit &u) { for (uint16_t n : ModelsIn(k, u)) used.insert(int(ModelOf(k, n).needs)); });
		for (int t : used) tracks.push_back({t + 1, "Track", SpecOf(Rail(t)).name});
		list.buttons.push_back(Choice(17, ask, 2, "Track", "All tracks", "For which kind of track", tracks));
	}
	list.empty = std::string("There are no ") + Word(kind, true) + " here.";
	list.columns = {Title(ask, 1, "Model", "Westland Clipper 200", false, true), Title(ask, 2, "Have", "Have", true), Title(ask, 3, "Age", "Age 25", true, false, "Of the oldest one, in years"), Title(ask, 0, "Becomes", "Westland Clipper 200")};

	struct Have { int many = 0; int32_t oldest = 1 << 30; };
	std::map<uint16_t, Have> have;
	Each(w, kind, ask.company, [&](Kind k, const Unit &u) {
		if (!Within(all, u.group, group)) return;
		const std::vector<uint16_t> models = ModelsIn(k, u);
		for (size_t i = 0; i < models.size(); i++) { Have &h = have[models[i]]; h.many++; h.oldest = std::min(h.oldest, k == Kind::Train ? static_cast<const RealTrain &>(u).cars[i].built : BuiltOf(k, u)); }
	});
	for (const rv::Swap &x : all.swaps) if (x.company == ask.company && x.group == group) have[x.from];
	std::vector<Item> items;
	for (auto &[n, h] : have) {
		if (const Model m = ModelOf(kind, n); m.partner >= 0 && m.partner < int32_t(n)) continue; // The first half of a set speaks for both.
		if (const Model m = ModelOf(kind, n); (sort_of == 1 && !m.leads) || (sort_of == 2 && m.leads) || (needs && int(m.needs) != needs - 1)) continue;
		Item i{n, 0, {}};
		if (ask.sort == 2) i.number = h.many; else if (ask.sort == 3) i.number = h.many ? day - h.oldest : -1; else { i.number = !ModelOf(kind, n).leads; i.text = Natural(all.ModelName(ask.company, n)); }
		items.push_back(i);
	}
	Choose(items, ask, ask.sort >= 1 && ask.sort <= 3 && ask.down, list);
	s.from = list.from;
	for (const Item &it : items) {
		const uint16_t n = uint16_t(it.key);
		const Have &h = have[n];
		const Model m = ModelOf(kind, n);
		const rv::Swap *rule = all.RuleOf(ask.company, group, n); // The rule of the innermost group counts.
		const bool own = rule && rule->group == group;
		Row r;
		r.key = n; r.picked = ask.Filter(3) == n + 1;
		r.act = Go(ask.With(3, r.picked ? 0 : n + 1));
		Cell name = Say(all.ModelName(ask.company, n));
		name.icon = m.icon; name.tip = m.about;
		const int32_t age = h.many ? (day - h.oldest) / 365 : 0;
		Cell to = Say(rule ? all.ModelName(ask.company, rule->to) : all.Sells(ask.company, n, year) ? "The same" : "Not for sale any more", rule ? (own ? Tone::Good : Tone::Dim) : all.Sells(ask.company, n, year) ? Tone::Dim : Tone::Warning);
		if (rule && rule->old) to.text += ", when old";
		const int32_t better = rule ? -1 : BetterFor(w, kind, ask.company, n);
		if (better >= 0) { to.text = all.Sells(ask.company, n, year) ? "The same" : "Not for sale"; to.text += ". Better: " + all.ModelName(ask.company, uint16_t(better)); to.tone = Tone::Warning; to.tip = "Click to compare them, and to replace all of them at once"; }
		if (rule && !own) to.tip = rule->group ? "By the rule of the group " + GroupName(w, kind, rule->group) : "By the rule for the whole company";
		r.cells = {name, Number(h.many, Measure::Count), Number(age, Measure::Count, age >= m.life - 1 ? Tone::Warning : Tone::Normal), to};
		if (!h.many) r.cells[2] = Say("");
		Input i;
		i.need = Need::Pick; i.question = "What comes in the place of the " + all.ModelName(ask.company, n) + "?";
		for (size_t k = 0; k < ModelsOf(kind); k++) {
			const Model o = ModelOf(kind, uint16_t(k));
			if (k == n || !all.Sells(ask.company, uint16_t(k), year) || all.Hidden(ask.company, uint16_t(k)) || (o.partner >= 0 && o.partner < int32_t(k)) || !CanFollow(kind, m, o)) continue;
			i.options.push_back({int64_t(k), o.icon, all.ModelName(ask.company, uint16_t(k)) + ", " + (o.kmh ? Count(o.kmh) + " km/h, " : "") + Cash(e.Cost(o.price, Setting::BuildingCosts)), true, "", own && rule->to == k});
		}
		const bool shorten = !own || rule->shorten, only_old = own && rule->old;
		r.buttons.push_back(Grey(Press(1, "Renew", "", "Choose what comes in its place", i, [ask, kind, group, n, shorten, only_old](const Given &g) { return Send(ask, {Tell(ask, kind, ReplaceModel{group, n, uint16_t(g.number), false, shorten, only_old})}); }), i.options.empty() ? "No other model that is for sale now can take its place." : ""));
		r.buttons.push_back(Grey(Press(2, "Bin", "", "Keep this model", Send(ask, {Tell(ask, kind, ReplaceModel{group, n, n, true, true})})), own ? "" : rule ? "This rule belongs to a group around this one." : "There is no rule for it."));
		{
			Button b = Press(4, "Clock", "", only_old ? "Only old ones are replaced. Click to replace all of them" : "All of them are replaced, as soon as they come to a depot. Click to replace only old ones", Send(ask, {Tell(ask, kind, ReplaceModel{group, n, own ? rule->to : n, false, shorten, !only_old})}));
			b.pressed = only_old;
			r.buttons.push_back(Grey(b, own ? "" : "There is no rule for it."));
		}
		if (kind == Kind::Train && m.leads) {
			Button b = Press(3, "Wagon", "", "Leave wagons out when the train would become too long for a station on its line", Send(ask, {Tell(ask, kind, ReplaceModel{group, n, own ? rule->to : n, false, !shorten, only_old})}));
			b.pressed = own && rule->shorten;
			r.buttons.push_back(Grey(b, own ? "" : "There is no rule for it."));
		}
		list.rows.push_back(std::move(r));
	}
	s.parts.push_back(std::move(list));

	/* Two models beside each other. */
	if (const int32_t a = ask.Filter(3) - 1; a >= 0 && size_t(a) < ModelsOf(kind)) {
		const uint16_t n = uint16_t(a);
		const Model m = ModelOf(kind, n);
		const rv::Swap *rule = all.RuleOf(ask.company, group, n);
		const bool own = rule && rule->group == group;
		Input i;
		i.need = Need::Pick; i.question = "Compare the " + all.ModelName(ask.company, n) + " with which model?";
		for (size_t k = 0; k < ModelsOf(kind); k++) if (const Model o = ModelOf(kind, uint16_t(k)); k != n && all.Sells(ask.company, uint16_t(k), year) && !(o.partner >= 0 && o.partner < int32_t(k)) && CanFollow(kind, m, o)) i.options.push_back({int64_t(k) + 1, o.icon, all.ModelName(ask.company, uint16_t(k)), true, "", ask.Filter(4) == int32_t(k) + 1});
		int32_t b = ask.Filter(4) - 1;
		if (std::none_of(i.options.begin(), i.options.end(), [&](const Option &o) { return o.value == b + 1; })) {
			const int32_t better = BetterFor(w, kind, ask.company, n);
			b = rule ? rule->to : better >= 0 ? better : i.options.empty() ? -1 : int32_t(i.options.back().value) - 1;
		}
		Part both;
		both.kind = Part::Kind::Table; both.title = "Beside each other";
		both.columns = {Title(ask, 0, "", "Costs in a year"), Title(ask, 0, all.ModelName(ask.company, n), "Westland Clipper 200", true), Title(ask, 0, b < 0 ? "" : all.ModelName(ask.company, uint16_t(b)), "Westland Clipper 200", true)};
		both.buttons.push_back(Grey(Press(18, "List", "Another model", "Choose which model to compare it with", i, [ask](const Given &g) { return Go(ask.With(4, int32_t(g.number))); }), i.options.empty() ? "No other model that is for sale now can take its place." : ""));
		if (b >= 0) {
			const Model o = ModelOf(kind, uint16_t(b));
			Button use = Press(19, "Renew", "Replace", "From now on this one comes in its place" + (group ? ", in the group " + GroupName(w, kind, group) : std::string()), Send(ask, {Tell(ask, kind, ReplaceModel{group, n, uint16_t(b), false, !own || rule->shorten, own && rule->old})}));
			use.shape = Shape::Main;
			both.buttons.push_back(Grey(Grey(use, own && rule->to == b ? "This is the rule already." : ""), all.Sells(ask.company, uint16_t(b), year) ? "" : "It is not for sale any more."));
			auto line = [&](const char *what, double x, double y, Measure measure, int better, const std::string &unit = {}) {
				if (!x && !y) return;
				Row r;
				r.key = both.rows.size() + 1;
				auto cell = [&](double v, Tone tone) { Cell c = Number(v, measure, tone); c.text += unit; return c; };
				r.cells = {Say(what, Tone::Dim), cell(x, Tone::Normal), cell(y, x == y || !better ? Tone::Normal : (y > x) == (better > 0) ? Tone::Good : Tone::Bad)};
				both.rows.push_back(std::move(r));
			};
			line("Price", double(e.Cost(m.price, Setting::BuildingCosts)), double(e.Cost(o.price, Setting::BuildingCosts)), Measure::Money, -1);
			if (const int many = have[n].many; many > 1) {
				Row r;
				r.key = both.rows.size() + 1;
				r.cells = {Say("For all " + Count(many), Tone::Dim), Say(""), Number(double(many * e.Cost(o.price, Setting::BuildingCosts)), Measure::Money)};
				r.cells[2].tip = "What the old ones are still worth comes off this";
				both.rows.push_back(std::move(r));
			}
			line("Costs in a year", double(e.Cost(m.running, Setting::RunningCosts)), double(e.Cost(o.running, Setting::RunningCosts)), Measure::Money, -1);
			if (m.kmh || o.kmh) line("Highest speed", m.kmh, o.kmh, Measure::Speed, 1);
			line("Power", m.power, o.power, Measure::Count, 1, " kW"); line("Pulls", m.pull, o.pull, Measure::Count, 1, " kN");
			line("Weight", m.tonnes, o.tonnes, Measure::Tonnes, -1); line("Room", m.room, o.room, Measure::Count, 1);
			line("Length", m.length / 10.0, o.length / 10.0, Measure::Metres, 0);
			if (m.leads) line("Reliable", m.reliability / 1000.0, o.reliability / 1000.0, Measure::Percent, 1);
			line("Lasts about", m.life, o.life, Measure::Years, 1); line("Flies as far as", m.range, o.range, Measure::Metres, 1); line("Needs a runway of", m.runway, o.runway, Measure::Metres, -1);
			Row since;
			since.key = both.rows.size() + 1; since.cells = {Say("Sold since", Tone::Dim), Say(std::to_string(m.from)), Say(std::to_string(o.from))};
			both.rows.push_back(std::move(since));
		} else both.empty = "No other model that is for sale now can take its place.";
		both.total = int32_t(both.rows.size());
		s.parts.push_back(std::move(both));
	}
	Part help;
	help.rows.push_back(Sentence("Click on a model to compare it with another one.", Tone::Dim));
	help.rows.push_back(Sentence("It happens in a depot, one vehicle after the other, whenever one comes there for service.", Tone::Dim));
	s.parts.push_back(std::move(help));
	return s;
}

/* ---------------------------------------------------------------- Models: offers, names, and which ones to see */

Sheet MakeModels(const World &w, const Ask &given)
{
	const Ask ask = OneKind(given);
	const Kind kind = Kind(ask.kind);
	const Dispatch &all = AllOf(w, kind);
	const Economy &e = *w.Money();
	const int32_t year = e.Today().year, day = e.clock.day;
	Sheet s;
	s.title = std::string("Models of ") + Word(kind, true); s.icon = "List"; s.company = ask.company;
	s.parts.push_back(Kinds(ask, Window::Models));
	int32_t number = 100;
	for (const Offer &o : all.offers) {
		if (o.company != ask.company) continue;
		const Model m = ModelOf(kind, o.model);
		Part offer;
		offer.kind = Part::Kind::Facts; offer.title = o.taken ? "Already yours to buy" : "An offer for you alone";
		Row r = Fact(m.name, Say(m.about));
		r.cells[0].icon = m.icon; r.cells[0].tone = Tone::Title;
		offer.rows.push_back(r);
		offer.rows.push_back(Fact("Price", Number(double(e.Cost(m.price, Setting::BuildingCosts)), Measure::Money)));
		if (m.kmh) offer.rows.push_back(Fact("Highest speed", Number(m.kmh, Measure::Speed)));
		if (m.power) offer.rows.push_back(Fact("Power", Say(Count(m.power) + " kW")));
		if (m.room) offer.rows.push_back(Fact("Room", Number(m.room, Measure::Count)));
		offer.rows.push_back(Fact("Others can buy it", Say("from " + std::to_string(m.from))));
		if (!o.taken) {
			offer.rows.push_back(Fact("The maker waits", Number(std::max(0, o.until - day), Measure::Days, o.until - day < 15 ? Tone::Warning : Tone::Normal)));
			Button yes = Press(number++, "Check", "We want it", "Only you can buy it for a year. It costs nothing to say yes", Send(ask, {Tell(ask, kind, AnswerOffer{o.model, true})}, "You can buy it now"));
			yes.shape = Shape::Main;
			offer.buttons.push_back(yes);
			offer.buttons.push_back(Press(number++, "Close", "No, thank you", "The maker asks another company", Send(ask, {Tell(ask, kind, AnswerOffer{o.model, false})})));
		}
		s.parts.push_back(std::move(offer));
	}
	Part list;
	list.kind = Part::Kind::Table;
	list.buttons.push_back(Choice(10, ask, 0, "Filter", "For sale now", "Which models to show", {{0, "", "For sale now"}, {1, "Clock", "Not sold any more"}, {2, "Hidden", "Hidden ones"}, {3, "List", "All until now"}}));
	list.buttons.push_back(Search(11, ask, "a model"));
	list.empty = "Nothing fits this choice.";
	list.columns = {Title(ask, 1, "Model", "Westland Clipper 200", false, true), Title(ask, 2, "Sold from", "Sold from", true), Title(ask, 3, "Until", "1950", true), Title(ask, 4, "Price", "$ 1,000,000", true), Title(ask, 5, "You have", "You have", true)};
	std::map<uint16_t, int> have;
	Each(w, kind, ask.company, [&](Kind k, const Unit &u) { for (uint16_t n : ModelsIn(k, u)) have[n]++; });
	std::vector<Item> items;
	for (size_t i = 0; i < ModelsOf(kind); i++) {
		const uint16_t n = uint16_t(i);
		const Model m = ModelOf(kind, n);
		const bool sold = all.Sells(ask.company, n, year), hidden = all.Hidden(ask.company, n);
		if ((m.partner >= 0 && m.partner < int32_t(i)) || (m.from > year && !sold)) continue; // What comes later is a surprise.
		if (const int32_t f = ask.Filter(0); (f == 0 && !sold) || (f == 1 && sold) || (f == 2 && !hidden)) continue;
		if (!Found(all.ModelName(ask.company, n), ask.find) && !Found(m.name, ask.find)) continue;
		Item it{i, 0, {}};
		switch (ask.sort) { case 2: it.number = m.from; break; case 3: it.number = m.until; break; case 4: it.number = double(m.price); break; case 5: it.number = have[n]; break; default: it.number = ask.sort != 1 && !m.leads; it.text = Natural(all.ModelName(ask.company, n)); }
		items.push_back(it);
	}
	Choose(items, ask, ask.sort >= 1 && ask.sort <= 5 && ask.down, list);
	s.from = list.from;
	for (const Item &it : items) {
		const uint16_t n = uint16_t(it.key);
		const Model m = ModelOf(kind, n);
		const bool hidden = all.Hidden(ask.company, n);
		Row r;
		r.key = n;
		Cell name = Say(all.ModelName(ask.company, n), hidden ? Tone::Dim : Tone::Normal);
		name.icon = m.icon; name.tip = (name.text != m.name ? std::string("Made as ") + m.name + ". " : "") + m.about;
		Cell until = m.until < 3000 ? Say(std::to_string(m.until), m.until < year ? Tone::Bad : m.until - year < 3 ? Tone::Warning : Tone::Normal) : Say("");
		r.cells = {name, Say(std::to_string(m.from)), until, Number(double(e.Cost(m.price, Setting::BuildingCosts)), Measure::Money), Number(have[n], Measure::Count, have[n] ? Tone::Normal : Tone::Dim)};
		r.buttons.push_back(Rename(ask, 1, name.text, "Give this model a name of your own", [ask, kind, n](const std::string &text) { return Tell(ask, kind, NameModel{n, text}); }));
		r.buttons.back().text.clear();
		Button hide = Press(2, hidden ? "Hidden" : "Seen", "", hidden ? "Show it again when you buy" : "Hide it when you buy", Send(ask, {Tell(ask, kind, HideModel{n, !hidden})}));
		hide.pressed = hidden;
		r.buttons.push_back(hide);
		list.rows.push_back(std::move(r));
	}
	s.parts.push_back(std::move(list));
	return s;
}

} // namespace rvui
