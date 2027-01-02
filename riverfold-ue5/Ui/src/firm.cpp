// Riverfold: what the windows for companies share, and the list of them.
#include "firm.h"
#include "rvui/medals.h"
#include "rv/tuning.h"
#include <algorithm>

namespace rvui {

using namespace rv;

const Company *Firm(const World &w, uint8_t id) { auto c = w.Money()->companies.find(id); return c == w.Money()->companies.end() ? nullptr : &c->second; }
const Company *FirmOf(const World &w, const Ask &ask) { return Firm(w, ask.about ? uint8_t(std::min(ask.about, 255u)) : ask.company); }
Ask Open(const Ask &from, Window window, uint32_t about)
{
	Ask a;
	a.window = window; a.company = from.company; a.player = from.player; a.eye = from.eye; a.host = from.host; a.taste = from.taste; a.about = about;
	return a;
}
Face PortraitOf(const Company &c) { return {c.face, c.colours}; }
Cell Named(const Company &c) { Cell n = Say(c.name); n.colour = c.colours[0]; n.company = c.id; return n; }
Tone Gain(int64_t cents) { return cents < 0 ? Tone::Bad : cents > 0 ? Tone::Good : Tone::Dim; }
std::string CargoName(Cargo kind) { std::string s = SpecOf(kind).name; if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = char(s[0] - 'a' + 'A'); return s; }

void LoanButtons(const World &w, const Ask &ask, int32_t id, Part &part)
{
	const Company *me = Firm(w, ask.company);
	if (!me) return;
	const Economy &e = *w.Money();
	const int64_t room = (e.MostLoan() - me->loan) / tune::LOAN_STEP * tune::LOAN_STEP;
	const int64_t back = me->cash >= me->loan ? me->loan : std::max<int64_t>(me->cash / tune::LOAN_STEP * tune::LOAN_STEP, 0);
	const int64_t more = std::min(room, tune::LOAN_STEP), less = std::min(back, tune::LOAN_STEP);
	const std::string full = room > 0 ? "" : me->loan > e.MostLoan() ? "The loan is more than you may borrow yourself. The loan of a company that you buy comes on top." : "The loan is as high as possible.";
	const std::string stuck = back > 0 ? "" : !me->loan ? "There is no loan." : "Paying back starts at " + Cash(std::min(me->loan, tune::LOAN_STEP)) + ".";
	auto add = [&](int32_t n, const char *badge, std::string text, std::string tip, EconomyCommand what, const std::string &why) {
		Button b = Press(id + n, "Loan", std::move(text), std::move(tip), Send(ask, {By(ask, what)}));
		b.badge = badge;
		part.buttons.push_back(Grey(b, why));
	};
	/* A step that no longer fits exactly is the same as all that is left. */
	add(0, "Plus", "Borrow", "Borrow " + Cash(room > 0 ? more : tune::LOAN_STEP) + ". Interest: " + std::to_string(e.settings[Setting::Interest] / 100) + "." + std::to_string(e.settings[Setting::Interest] / 10 % 10) + "% in a year", Borrow{tune::LOAN_STEP}, full);
	add(1, "Plus", "Borrow all", "Borrow as much as possible: " + Cash(std::max<int64_t>(room, 0)), Borrow{0}, full);
	add(2, "Minus", "Pay back", "Pay back " + Cash(back > 0 ? less : tune::LOAN_STEP), Repay{less}, stuck);
	add(3, "Minus", "Pay all", "Pay back as much as possible: " + Cash(back), Repay{0}, stuck);
}

std::optional<Vec2> PlaceOf(const World &w, const Party &party)
{
	const Economy &e = *w.Money();
	if (party.type == Party::Type::Industry) { auto i = e.industries.find(party.id); if (i != e.industries.end() && i->second.site) return Vec2{i->second.site->x / 1000.0, i->second.site->y / 1000.0}; }
	if (party.type == Party::Type::Head) { const Company *c = Firm(w, uint8_t(party.id)); if (c && c->head.built) return Vec2{c->head.x / 1000.0, c->head.y / 1000.0}; }
	if (party.type == Party::Type::Town) for (const TownSpot &t : w.Here().towns) if (t.id == party.id) return t.centre;
	return {};
}

const std::vector<Maker> &CompanyWindows()
{
	/* What a company is worth is counted over all vehicles, stations and tracks: that takes some time in a large game. */
	static const std::vector<Maker> LIST = {
		{Window::Company, "Company", MakeCompany, true},
		{Window::FaceMaker, "Your face", MakeFaceMaker, false},
		{Window::Books, "Books", MakeBooks, true},
		{Window::Subsidies, "Subsidies", MakeSubsidies, false},
		{Window::Graphs, "Graphs", MakeGraphs, false},
		{Window::League, "League", MakeLeague, true},
		{Window::Final, "The result", MakeFinal, true},
		{Window::History, "History", MakeHistory, true},
		{Window::Medals, "Achievements", MakeMedals, true},
	};
	return LIST;
}

} // namespace rvui
