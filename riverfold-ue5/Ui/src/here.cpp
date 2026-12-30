// Riverfold: "What is here?" about one place on the land.
#include "firm.h"
#include "rv/survey.h"
#include "rvui/game.h"
#include "rv/safe.h"
#include <algorithm>
#include <bit>
#include <cmath>

namespace rvui {

using namespace rv;

Ask HereAt(Ask ask, Vec2 p)
{
	Ask a = Open(ask, Window::Here);
	a.filter = {int32_t(std::lround(p.x * 1000)), int32_t(std::lround(p.y * 1000))};
	return a;
}

Sheet MakeHere(const World &w, const Ask &ask)
{
	Sheet s;
	const Vec2 p{ask.Filter(0) / 1000.0, ask.Filter(1) / 1000.0};
	const std::vector<rv::Fact> facts = WhatIsHere(w, p, ask.company);
	if (facts.empty()) { s.gone = true; return s; }
	static const char *const ICONS[] = {"Info", "Owners", "Towns", "Place", "Up", "Water", "Speed", "Bridge", "Trees", "Station", "Service", "Money", "Priority"};
	static_assert(std::size(ICONS) == size_t(rv::Fact::About::COUNT));
	const bool thing = facts[0].about == rv::Fact::About::Thing;
	s.title = thing ? facts[0].text : "What is here?"; s.icon = "Info"; s.company = ask.company;
	const Target t = FindTarget(*w.Net(), *w.Houses(), p, w.Around(ask.company).get());
	std::string problem;
	const int64_t price = RemovalPrice(w, p, ask.company, problem);
	Part list;
	for (const rv::Fact &f : facts) {
		if (&f == &facts[0] && thing) continue;
		Row r = Sentence(f.about == rv::Fact::About::Price && problem.empty() ? "Removing it costs " + Cash(price) : f.text);
		r.cells[0].icon = ICONS[size_t(f.about)];
		list.rows.push_back(std::move(r));
	}
	s.parts.push_back(std::move(list));

	/* What a station reaches. */
	const Layout &layout = *w.Stops()->Plan();
	uint32_t station = 0;
	if (auto b = layout.berths.find(t.platform); t.platform && b != layout.berths.end()) station = b->second.station;
	if (auto b = layout.slabs.find(t.platform); t.platform && b != layout.slabs.end()) station = b->second.station;
	if (station) {
		auto own = w.Stops()->all.find(station);
		const Catchment c = WhoIsServed(layout, station, w.Here(), *w.Money(), own == w.Stops()->all.end() ? 0 : own->second.only);
		Part reach;
		reach.kind = Part::Kind::Facts; reach.title = "Within reach";
		reach.rows.push_back(rvui::Fact("People who live here", Number(c.people, Measure::Count)));
		reach.rows.back().cells[0].icon = "House";
		reach.rows.push_back(rvui::Fact("Jobs", Number(c.jobs, Measure::Count)));
		reach.rows.back().cells[0].icon = "Person";
		s.parts.push_back(std::move(reach));
		for (const bool in : {false, true}) {
			const uint64_t kinds = in ? c.takes : c.brings;
			Part cargo;
			cargo.kind = Part::Kind::Strip; cargo.title = in ? "It takes" : "It brings"; cargo.empty = "Nothing.";
			Row r;
			r.key = 1;
			r.cells.push_back(Say(""));
			for (int i = 0; i < CargosEnd(); i++) if (Cargo(i) != NOTHING && kinds >> i & 1) { Cell k = Say(CargoName(Cargo(i))); k.icon = IconOf(Cargo(i)); k.key = uint64_t(i) + 1; r.cells.push_back(k); }
			if (kinds) cargo.rows.push_back(std::move(r));
			s.parts.push_back(std::move(cargo));
		}
	}

	Part tools;
	tools.kind = Part::Kind::Buttons;
	Act look;
	look.look = Look{p, 250};
	tools.buttons.push_back(Press(1, "Camera", "Look", "Move the camera to this place", look));
	uint8_t owner = 0;
	if (station) owner = rv::ItemOf(layout.owners, station); else if (t.edge) owner = w.Net()->GetEdge(t.edge)->owner; else owner = w.Bought()->At(p);
	if (const Company *c = owner ? Firm(w, owner) : nullptr) tools.buttons.push_back(Press(2, "Companies", c->name, "Open the window of the owner", Go(Open(ask, Window::Company, owner))));
	/* Windows of the maps thread. */
	auto open = [&](int32_t id, Window window, uint32_t about, const char *icon, const char *text, const char *tip) { tools.buttons.push_back(Press(id, icon, text, tip, Go(Open(ask, window, about)))); };
	if (station) open(4, STATION, station, "Station", "Station", "Open the window of this station");
	for (const SitePtr &site : *w.Money()->Sites()) if (site->Distance(p) < 0.5) { open(5, INDUSTRY, site->id, "Industries", "Industry", "Open the window of this industry"); break; }
	if (const TownData *town = w.Cities()->At(p, 300)) open(6, TOWN, town->id, "Towns", "Town", "Open the window of the town");
	if (problem.empty()) {
		Input sure;
		sure.need = Need::Sure; sure.question = "Remove this for " + Cash(price) + "?";
		Button b = Press(3, "Clear", "Remove", "Take this away, for " + Cash(price), sure, [ask](const Given &) { Act a; a.commands = {By(ask, Remove{ask.Filter(0), ask.Filter(1)})}; a.close = true; return a; });
		b.shape = Shape::Danger;
		tools.buttons.push_back(Grey(b, w.Money()->CannotPay(ask.company, price)));
	}
	s.parts.push_back(std::move(tools));
	return s;
}

} // namespace rvui
