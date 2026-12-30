// Riverfold: the list of subsidies, open and won.
#include "firm.h"
#include "places.h"
#include <algorithm>
#include <cmath>

namespace rvui {

using namespace rv;

/** A factor in per cent: "3 x", "2.5 x" */
static std::string Times(int32_t factor) { return std::to_string(factor / 100) + (factor % 100 ? "." + std::to_string(factor % 100 / 10) : "") + " x"; }

/** Why somebody asks, in a word or two. */
static const char *Short(Want want)
{
	switch (want) {
		case Want::Grow: return "Cannot grow";
		case Want::Shops: return "Empty shops";
		case Want::Works: return "Stands still";
		case Want::Travel: return "Many visitors";
		case Want::Jobs: return "Work";
		case Want::Harbour: return "Harbour";
		case Want::Airport: return "Airport";
		default: return "";
	}
}

void AddWishes(Part &part, const World &w, const Ask &ask, const Party &party)
{
	const Economy &e = *w.Money();
	const Place place = w.Here();
	for (auto &[id, s] : e.subsidies) if (s.winner == 0 && (s.to == party || s.from == party)) {
		const std::string why = e.WhyOf(s, place);
		Row r = Sentence(std::string("Subsidy offered: ") + SpecOf(s.kind).name + " from " + e.NameOf(s.from, place) + " to " + e.NameOf(s.to, place) + ", at " + Times(s.factor) + " the normal rate." + (why.empty() ? "" : " " + why), Tone::Good);
		r.act = Go(OpenAt(ask, Window::Subsidies));
		part.rows.push_back(std::move(r));
	}
}

Sheet MakeSubsidies(const World &w, const Ask &ask)
{
	const Economy &e = *w.Money();
	const Place place = w.Here();
	Sheet s;
	s.title = "Subsidies"; s.icon = "Subsidy"; s.company = ask.company;
	for (const bool won : {false, true}) {
		Part list;
		list.kind = Part::Kind::Table;
		list.title = won ? "Awarded" : "On offer: the first company to deliver wins";
		list.empty = !e.settings[Setting::Subsidies] ? "This game has no subsidies." : won ? "No subsidy is running now." : "No subsidies on offer now. One comes when a town or an industry lacks something.";
		list.columns.resize(7);
		static const char *const TITLES[] = {"Cargo", "From", "To", "Distance", "Pays", "Time left", "Why"}, *const WIDEST[] = {"Moonberries", "", "", "100 km", "2.5 x", "12 months", "Many visitors"};
		for (size_t i = 0; i < 7; i++) { list.columns[i].title = TITLES[i]; list.columns[i].widest = WIDEST[i]; }
		list.columns[1].grows = list.columns[2].grows = true;
		list.columns[3].right = list.columns[4].right = list.columns[5].right = true;
		if (won) { list.columns[3].title = "Company"; list.columns[3].widest = "Company 100 Lines"; list.columns[3].right = false; }
		std::vector<const Subsidy *> all;
		for (auto &[id, sub] : e.subsidies) if ((sub.winner != 0) == won) all.push_back(&sub);
		/* What ends first stands first. */
		std::stable_sort(all.begin(), all.end(), [](const Subsidy *a, const Subsidy *b) { return a->until < b->until; });
		list.total = int32_t(all.size());
		const int32_t year = won ? std::max(1, e.settings[Setting::SubsidyYears]) : 1;
		for (const Subsidy *sub : all) {
			Row r;
			r.key = sub->id; r.picked = won && sub->winner == ask.company;
			Cell cargo = Say(CargoName(sub->kind));
			cargo.icon = IconOf(sub->kind);
			r.cells.push_back(cargo);
			const auto a = PlaceOf(w, sub->from), b = PlaceOf(w, sub->to);
			auto end = [&](const Party &p, const std::optional<Vec2> &at) {
				Cell c = Say(e.NameOf(p, place));
				c.icon = p.type == Party::Type::Town ? "Towns" : p.type == Party::Type::Head ? "Headquarters" : "Industries";
				if (at) { Act look; look.look = Look{*at, 600}; c.act = look; c.tip = "Go there"; }
				r.cells.push_back(c);
			};
			end(sub->from, a); end(sub->to, b);
			if (won) {
				const Company *c = Firm(w, sub->winner);
				Cell who = c ? Named(*c) : Say("Somebody", Tone::Dim);
				if (c) who.act = Go(Open(ask, Window::Company, c->id));
				r.cells.push_back(who);
			} else r.cells.push_back(a && b ? Number(std::hypot(a->x - b->x, a->y - b->y), Measure::Metres) : Say(""));
			const int32_t factor = won && sub->factor ? sub->factor : e.settings[Setting::SubsidyFactor];
			Cell pays = Say(Times(factor), Tone::Good);
			pays.number = factor / 100.0; pays.measure = Measure::Count; pays.tip = "So many times the normal rate";
			r.cells.push_back(pays);
			const int32_t days = std::max(0, sub->until - e.clock.day), months = (days + 29) / 30;
			Cell left = Number(days, Measure::Days, days < 90 ? Tone::Warning : Tone::Normal);
			if (months > 2) left.text = Count(months) + " months";
			left.share = std::clamp(days / (365.0 * year), 0.0, 1.0);
			r.cells.push_back(left);
			Cell why = Say(Short(sub->want), Tone::Dim);
			why.tip = e.WhyOf(*sub, place);
			r.cells.push_back(why);
			list.rows.push_back(std::move(r));
		}
		s.parts.push_back(std::move(list));
	}
	return s;
}

} // namespace rvui
