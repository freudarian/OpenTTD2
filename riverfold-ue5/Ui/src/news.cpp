// Riverfold: what has happened, and which news a player wants to see.
#include "garage.h"
#include "places.h"
#include "rv/paper.h"
#include "rvui/ticker.h"
#include "rvui/vehicles.h"
#include <algorithm>
#include <map>

namespace rvui {

using namespace rv;

/* Ask::filter: 0 the group that the list shows, 1 only one's own. From 2 on for each group two numbers, one's own and others: 0 as usual, else a rv::Show + 1. */
static constexpr size_t FIRST = 2;
static constexpr int SAME = 3;                       // So many of one kind in one month stand together in the list.
static constexpr uint64_t BUNDLE = uint64_t(1) << 48; // Keys in Ask::picked: bundles that are open.
static const char *const ICONS[] = {"Finish", "Industries", "Companies", "Money", "Train", "Crash", "Towns", "Station", "Help"};

const char *IconOf(NewsGroup group) { return group < NewsGroup::COUNT ? ICONS[size_t(group)] : "News"; }

NewsWish WishOf(const Ask &news, size_t group)
{
	auto one = [&](size_t at) { const int32_t v = news.Filter(at); return v > 0 && v <= int32_t(rv::Show::COUNT) ? v - 1 : int32_t(rv::Show::Page); };
	return {one(FIRST + 2 * group), one(FIRST + 2 * group + 1)};
}

/** Which vehicles have the trouble of this news now. Any: it is not about that. */
static FleetState TroubleOf(NewsKind kind)
{
	switch (kind) {
		case NewsKind::TrainLoss: return FleetState::Losing;
		case NewsKind::TrainOld: return FleetState::Old;
		case NewsKind::TrainWaits: return FleetState::Inside;
		case NewsKind::TrainLost: case NewsKind::TrainOrders: return FleetState::Trouble;
		default: return FleetState::Any;
	}
}

Sheet MakeNews(const World &w, const Ask &ask)
{
	const Economy &e = *w.Money();
	const int32_t tab = std::clamp(ask.tab, 0, 1);
	Sheet s;
	s.title = "News"; s.icon = "News"; s.company = ask.company;
	Part tabs;
	tabs.kind = Part::Kind::Buttons;
	for (int k = 0; k < 2; k++) { Ask then = ask; then.tab = k; then.from = 0; Button b = Press(1 + k, k ? "Settings" : "List", k ? "What I want to see" : "What happened", k ? "Choose which news opens the newspaper" : "Everything that was in the news", Go(then)); b.shape = Shape::Tab; b.pressed = k == tab; tabs.buttons.push_back(b); }
	s.parts.push_back(tabs);

	if (tab == 1) {
		Part help;
		help.rows.push_back(Sentence("Everything stays in the list, whatever you choose here.", Tone::Dim));
		s.parts.push_back(help);
		Part list;
		list.kind = Part::Kind::Table;
		list.columns = {Title(ask, 0, "News about", "Accidents and disasters", false, true), Title(ask, 0, "Of my company", "Newspaper"), Title(ask, 0, "Of others", "Newspaper")};
		static const char *const HOW[] = {"Only in the list", "One line", "Newspaper"};
		for (int g = 0; g < int(NewsGroup::COUNT); g++) {
			const NewsWish now = WishOf(ask, size_t(g));
			Row r;
			r.key = uint64_t(g);
			Cell name = Say(NameOf(NewsGroup(g)));
			name.icon = ICONS[g];
			r.cells = {name};
			for (int k = 0; k < 2; k++) {
				const int32_t v = k ? now.others : now.mine;
				Cell c = Say(HOW[v], v ? Tone::Normal : Tone::Dim);
				c.tip = "Click for the next choice";
				Ask then = ask.With(FIRST + size_t(2 * g + k), (v + 2) % 3 + 1);
				c.act = Go(then);
				r.cells.push_back(c);
			}
			list.rows.push_back(r);
		}
		list.total = int32_t(list.rows.size());
		s.parts.push_back(list);
		Part all;
		all.kind = Part::Kind::Buttons; all.title = "Everything at once";
		for (int v = 2; v >= 0; v--) {
			Ask then = ask;
			then.filter.resize(FIRST + 2 * size_t(NewsGroup::COUNT));
			for (size_t i = FIRST; i < then.filter.size(); i++) then.filter[i] = v + 1;
			all.buttons.push_back(Press(10 + v, v == 2 ? "News" : v ? "List" : "Hidden", HOW[v], "The same for every kind of news", Go(then)));
		}
		s.parts.push_back(all);
		return s;
	}

	Part tools;
	tools.kind = Part::Kind::Buttons;
	tools.buttons.push_back(Search(20, ask, "something in the news"));
	std::vector<Option> groups{{0, "", "All news"}};
	for (int g = 0; g < int(NewsGroup::COUNT); g++) if (NewsGroup(g) != NewsGroup::Advice) groups.push_back({g + 1, ICONS[g], NameOf(NewsGroup(g))});
	tools.buttons.push_back(Choice(21, ask, 0, "Filter", "All news", "Which news to show", groups));
	Button mine = Press(22, "Owners", "Only mine", "Only news about your own company", Go(ask.With(1, !ask.Filter(1))));
	mine.pressed = ask.Filter(1) != 0;
	tools.buttons.push_back(mine);
	s.parts.push_back(tools);

	Part list;
	list.kind = Part::Kind::Table; list.empty = e.news.empty() ? "Nothing has happened yet." : "No news fits this choice.";
	list.columns = {Title(ask, 0, "Date", "30 Sep 1960"), Title(ask, 0, "What happened", "", false, true)};
	std::vector<const News *> fits;
	for (auto n = e.news.rbegin(); n != e.news.rend(); ++n) {
		if (n->company && n->company != ask.company) continue;
		if (ask.Filter(0) > 0 && int(GroupOf(n->kind)) != ask.Filter(0) - 1) continue;
		if (ask.Filter(1) && n->company != ask.company && n->actor != ask.company) continue;
		if (Found(n->text, ask.find)) fits.push_back(&*n);
	}
	/* Many of the same in one month are one line, at the place of the newest. A click opens it. Someone who searches wants to see each one. */
	struct Entry { const News *news; uint64_t bundle; int many; };
	auto KeyOf = [](const News &n) { const rv::Date d = DateOf(n.day); return BUNDLE | uint64_t(n.kind) << 32 | uint64_t(uint32_t(d.year * 12 + d.month)); };
	std::map<uint64_t, int> many;
	if (ask.find.empty()) for (const News *n : fits) many[KeyOf(*n)]++;
	std::vector<Entry> lines;
	std::map<uint64_t, bool> begun;
	for (const News *n : fits) {
		const uint64_t key = KeyOf(*n);
		const auto same = many.find(key);
		if (same == many.end() || same->second < SAME || OneFor(n->kind, same->second).empty()) { lines.push_back({n, 0, 1}); continue; }
		if (begun.try_emplace(key, true).second) {
			lines.push_back({n, key, same->second});
			if (std::find(ask.picked.begin(), ask.picked.end(), key) != ask.picked.end()) for (const News *each : fits) if (KeyOf(*each) == key) lines.push_back({each, key, 0});
		}
	}
	const int32_t count = std::clamp(ask.count, 1, 500);
	list.total = int32_t(lines.size());
	list.from = s.from = std::clamp(ask.from, 0, std::max(0, list.total - count));
	for (int32_t i = list.from; i < std::min(list.total, list.from + count); i++) {
		const Entry &line = lines[size_t(i)];
		const News &n = *line.news;
		if (line.many > 1) {
			const bool open = std::find(ask.picked.begin(), ask.picked.end(), line.bundle) != ask.picked.end();
			Row all;
			all.key = line.bundle;
			Cell what = Say(OneFor(n.kind, line.many));
			what.icon = ICONS[int(GroupOf(n.kind))];
			what.tip = open ? "Click to close" : "Click to see each of them";
			all.cells = {Say(Date(n.day), Tone::Dim), what};
			all.act = Go(Pick(ask, line.bundle));
			if (const FleetState such = TroubleOf(n.kind); such != FleetState::Any) all.buttons.push_back(Press(1, "List", "Show them", "All vehicles that have this now", Go(OpenAt(ask, Window::Fleet).With(0, int32_t(such)))));
			list.rows.push_back(std::move(all));
			continue;
		}
		Row r;
		r.key = n.id;
		r.depth = line.bundle ? 1 : 0;
		Cell what = Say(n.text, n.weight >= 2 ? Tone::Normal : Tone::Dim);
		what.icon = ICONS[int(GroupOf(n.kind))];
		r.cells = {Say(Date(n.day), Tone::Dim), what};
		if (n.x || n.y) { r.act = Show({n.x / 1000.0, n.y / 1000.0}, 500); r.cells[1].tip = "Click to see where it happened"; }
		if (n.kind == NewsKind::TrainLoss) r.buttons.push_back(Press(2, "List", "Show them", "All vehicles that have this now", Go(OpenAt(ask, Window::Fleet).With(0, int32_t(FleetState::Losing)))));
		if (GroupOf(n.kind) == NewsGroup::Vehicles && n.company == ask.company && n.number > 0) for (Kind k : {Kind::Train, Kind::Road, Kind::Ship, Kind::Plane}) if (const Unit *u = Find(w, k, uint32_t(n.number)); u && u->company == ask.company && u->name == n.who) {
			Ask open = OpenAt(ask, Window::Vehicle, u->id);
			open.kind = uint8_t(k);
			r.buttons.push_back(Press(1, IconOf(k, *u), "Open", "Open the window of " + u->name, Go(open)));
			break;
		}
		if (n.kind == NewsKind::VehicleNew) for (Kind k : {Kind::Train, Kind::Road, Kind::Ship, Kind::Plane}) {
			const int32_t model = n.number - AllOf(w, k).FirstWare();
			if (model < 0 || size_t(model) >= ModelsOf(k)) continue;
			/* The model that most of the player's vehicles could give up for this one. */
			std::map<uint16_t, int> have;
			Each(w, k, ask.company, [&](Kind, const Unit &u) { for (uint16_t m : ModelsIn(k, u)) have[m]++; });
			int32_t old = -1;
			for (auto &[m, many] : have) if ((old < 0 || many > have[uint16_t(old)]) && BetterFor(w, k, ask.company, m) == model) old = m;
			if (old < 0) continue;
			Ask open = OpenAt(ask, Window::Replace);
			open.kind = uint8_t(k);
			r.buttons.push_back(Press(3, "Renew", "Compare", "Compare it with your " + AllOf(w, k).ModelName(ask.company, uint16_t(old)) + ", and replace all of those", Go(open.With(3, old + 1).With(4, model + 1))));
		}
		list.rows.push_back(std::move(r));
	}
	s.parts.push_back(std::move(list));
	return s;
}

} // namespace rvui
