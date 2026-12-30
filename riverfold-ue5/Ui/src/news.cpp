// Riverfold: what has happened, and which news a player wants to see.
#include "places.h"
#include "rv/paper.h"
#include "rvui/ticker.h"
#include <algorithm>

namespace rvui {

using namespace rv;

/* Ask::filter: 0 the group that the list shows, 1 only one's own. From 2 on for each group two numbers, one's own and others: 0 as usual, else a rv::Show + 1. */
static constexpr size_t FIRST = 2;
static const char *const ICONS[] = {"Finish", "Industries", "Companies", "Money", "Train", "Crash", "Towns", "Station", "Help"};

const char *IconOf(NewsGroup group) { return group < NewsGroup::COUNT ? ICONS[size_t(group)] : "News"; }

NewsWish WishOf(const Ask &news, size_t group)
{
	auto one = [&](size_t at) { const int32_t v = news.Filter(at); return v > 0 && v <= int32_t(rv::Show::COUNT) ? v - 1 : int32_t(rv::Show::Page); };
	return {one(FIRST + 2 * group), one(FIRST + 2 * group + 1)};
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
	const int32_t count = std::clamp(ask.count, 1, 500);
	list.total = int32_t(fits.size());
	list.from = s.from = std::clamp(ask.from, 0, std::max(0, list.total - count));
	for (int32_t i = list.from; i < std::min(list.total, list.from + count); i++) {
		const News &n = *fits[size_t(i)];
		Row r;
		r.key = n.id;
		Cell what = Say(n.text, n.weight >= 2 ? Tone::Normal : Tone::Dim);
		what.icon = ICONS[int(GroupOf(n.kind))];
		r.cells = {Say(Date(n.day), Tone::Dim), what};
		if (n.x || n.y) { r.act = Show({n.x / 1000.0, n.y / 1000.0}, 500); r.cells[1].tip = "Click to see where it happened"; }
		list.rows.push_back(std::move(r));
	}
	s.parts.push_back(std::move(list));
	return s;
}

} // namespace rvui
