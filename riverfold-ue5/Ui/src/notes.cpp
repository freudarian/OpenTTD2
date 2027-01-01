// Riverfold: how full vehicles are, advice, the books at New Year, and who refuses something.
#include "rvui/notes.h"
#include "firm.h"
#include "garage.h"
#include "rv/lost.h"
#include "rv/survey.h"
#include "rv/safe.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace rvui {

using namespace rv;

/* ---------------------------------------------------------------- How full */

std::vector<Full> Filling(const World &w, uint8_t company, Vec2 low, Vec2 high)
{
	std::vector<Full> out;
	if (!w.Money()) return out;
	for (Kind kind : {Kind::Train, Kind::Road, Kind::Ship, Kind::Plane}) Each(w, kind, company, [&](Kind k, const Unit &u) {
		if (u.state != TrainState::AtStation || (u.caller.phase != Caller::Phase::Loading && u.caller.phase != Caller::Phase::Unloading)) return;
		const Vec2 p = PlaceOf(w, k, u);
		if (p.x < low.x || p.y < low.y || p.x > high.x || p.y > high.y) return;
		int64_t room = 0, has = 0;
		for (const Hold &h : u.holds) { room += h.room; has += h.load.Amount(); }
		if (room <= 0) return;
		Full f;
		f.p = {p.x, p.y, k == Kind::Train ? w.Rail()->HeadOf(static_cast<const RealTrain &>(u)).z : k == Kind::Road ? w.Roads()->HeadOf(static_cast<const RoadVehicle &>(u)).z : k == Kind::Plane ? static_cast<const Plane &>(u).z : w.land.Water(p.x, p.y)};
		if (f.p.z == Terrain::NO_WATER) f.p.z = w.land.Height(p.x, p.y);
		/* Never 100 while there is room, and never 0 when something is in it. */
		f.percent = has >= room ? 100 : has <= 0 ? 0 : int32_t(std::clamp<int64_t>(has * 100 / room, 1, 99));
		f.vehicle = u.id; f.kind = uint8_t(k); f.unloads = u.caller.phase == Caller::Phase::Unloading;
		f.text = std::to_string(f.percent) + "%";
		out.push_back(std::move(f));
	});
	return out;
}

/* ---------------------------------------------------------------- Advice */

/** Whether this advice still holds. */
static bool Needs(const World &w, Kind kind, const Unit &u, AdviceKind what)
{
	using Trouble = Unit::Trouble;
	if (u.state == TrainState::Crashed || (u.stopped && u.state == TrainState::InDepot)) return false; // It waits for the player.
	switch (what) {
		case AdviceKind::Lost: return u.trouble == Trouble::NoWay && u.told;
		case AdviceKind::NoOrders: return u.trouble == Trouble::NoOrders && u.told;
		case AdviceKind::Orders: return u.trouble == Trouble::Endless && u.told;
		case AdviceKind::Loss: return u.losing;
		case AdviceKind::Old: {
			if ((w.Money()->clock.day - BuiltOf(kind, u)) / 365 < LifeOf(kind, u)) return false;
			const Dispatch &all = AllOf(w, kind);
			const auto habit = all.habits.find(u.company);
			return !(habit == all.habits.end() ? Habits().renew : habit->second.renew); // Otherwise a new one comes by itself.
		}
		case AdviceKind::FarDepot: return AllOf(w, kind).Due(u, *w.Money(), 2 * tune::LONG_DUE);
		case AdviceKind::ShortPlatform: return kind == Kind::Train && u.state == TrainState::AtStation && u.caller.windows > 1;
		case AdviceKind::HoldsUp: return kind == Kind::Train && u.speed == 0 && !w.Rail()->HoldText(static_cast<const RealTrain &>(u), Eyes(w).scene).empty();
		case AdviceKind::ShortRunway: {
			if (kind != Kind::Plane) return false;
			const int32_t runway = rv::ItemOf(PlaneModels(), static_cast<const Plane &>(u).model).runway;
			const auto list = w.Air()->lists.find(u.list);
			if (!runway || list == w.Air()->lists.end()) return false;
			const Layout &layout = *w.Stops()->Plan();
			for (const Order &o : list->second.orders) {
				if (o.kind != OrderKind::Station) continue;
				double longest = 0;
				for (auto &[id, s] : layout.slabs) if (s.station == o.target && s.field.runways) longest = std::max(longest, double(s.field.length));
				if (longest > 0 && longest < runway) return true;
			}
			return false;
		}
		default: return false;
	}
}

void Adviser::Look(const World &w, uint8_t me, NewsDesk &desk)
{
	if (!w.Money()) return;
	const bool begins = this->tick == 0 || w.tick < this->tick || me != this->company;
	if (begins) { this->quiet.clear(); this->open.clear(); }
	this->tick = std::max<uint64_t>(w.tick, 1); this->company = me;
	const bool wants = desk.choice[size_t(NewsGroup::Advice)].mine == rv::Show::Page; // With "One line" the news says it already.
	const int32_t day = w.Money()->clock.day;
	std::set<std::pair<AdviceKind, uint32_t>> now;
	for (Kind kind : {Kind::Train, Kind::Road, Kind::Ship, Kind::Plane}) Each(w, kind, me, [&](Kind k, const Unit &u) {
		for (int i = 0; i < int(AdviceKind::COUNT); i++) {
			const AdviceKind what = AdviceKind(i);
			if (!Needs(w, k, u, what)) continue;
			const std::pair<AdviceKind, uint32_t> key{what, u.id};
			now.insert(key);
			if (begins) { this->quiet[key] = day; continue; }
			if (const auto known = this->quiet.find(key); known != this->quiet.end()) { if (day - known->second < 365) continue; this->quiet.erase(known); }
			if (!wants) continue;
			const uint16_t first = k == Kind::Road ? ModelsIn(k, u)[0] : 0;
			desk.Advise(what, key.second, u.name, Fleet(int(k) - 1), k == Kind::Road && ModelOf(k, first).load != Cargo::People, day);
			this->open[key] = day;
		}
	});
	for (auto i = this->open.begin(); i != this->open.end();) if (now.contains(i->first)) ++i; else { desk.Solved(i->first.first, i->first.second); i = this->open.erase(i); }
	std::erase_if(this->quiet, [&](const auto &i) { return !now.contains(i.first); });
}

Ask AdviceAsk(const Advice &a, const Ask &me)
{
	Ask ask;
	ask.window = Window::Advice; ask.company = me.company; ask.player = me.player; ask.count = me.count; ask.host = me.host; ask.taste = me.taste;
	ask.kind = uint8_t(int(a.fleet) + 1);
	ask.about = uint32_t(a.kind) + 1;
	ask.filter = {a.truck ? 1 : 0};
	for (const uint32_t v : a.vehicles) ask.picked.push_back(KeyOf(Kind(ask.kind), v));
	return ask;
}

Sheet MakeAdvice(const World &w, const Ask &ask)
{
	static constexpr size_t SHOWN = 6;
	static const char *const ICONS[] = {"Lost", "Money", "Age", "Orders", "Orders", "Station", "Airport", "Depot", "Signal"};
	static_assert(std::size(ICONS) == size_t(AdviceKind::COUNT));
	Sheet s;
	s.title = "Advice"; s.icon = "Info"; s.company = ask.company;
	const Kind kind = Kind(ask.kind);
	Advice a;
	a.kind = AdviceKind(ask.about - 1); a.fleet = Fleet(ask.kind - 1); a.truck = ask.Filter(0) != 0;
	if (ask.about < 1 || a.kind >= AdviceKind::COUNT || kind == Kind::All || kind >= Kind::COUNT) { s.gone = true; return s; }
	std::vector<const Unit *> all;
	for (const uint64_t key : ask.picked) if (const Unit *u = KindOf(key) == kind ? Find(w, kind, IdOf(key)) : nullptr; u && u->company == ask.company) {
		/* A train that has left a short platform still is too long for it, and one that goes on now waits there again next time. */
		if (a.kind != AdviceKind::ShortPlatform && a.kind != AdviceKind::HoldsUp && !Needs(w, kind, *u, a.kind)) continue;
		all.push_back(u); a.vehicles.push_back(u->id); a.names.push_back(u->name);
	}
	if (all.empty()) { s.gone = true; return s; }
	PutIntoWords(a);
	if (a.kind == AdviceKind::Lost && kind == Kind::Road) a.remedy = "Look for a gap in the road, a one-way road in the wrong direction, or a stop that no longer exists.";
	if (a.kind == AdviceKind::Lost && kind == Kind::Ship) a.remedy = "Look for land in between, a bridge that is too low, or a dock that no longer exists.";
	if (a.kind == AdviceKind::Lost && kind == Kind::Plane) a.remedy = "Look for an airport that is closed, too small, or too far away.";
	LostWhy why;
	if (a.kind == AdviceKind::Lost && kind == Kind::Train) why = WhyLost(w, static_cast<const RealTrain &>(*all[0]));
	if (a.kind == AdviceKind::Lost && kind == Kind::Road) why = WhyLost(w, static_cast<const RoadVehicle &>(*all[0]));
	if (a.kind == AdviceKind::HoldsUp && kind == Kind::Train) why.text = w.Rail()->HoldText(static_cast<const RealTrain &>(*all[0]), Eyes(w).scene);
	if (!why.text.empty()) a.remedy = all.size() > 1 ? all[0]->name + ": " + why.text : why.text; // The others may be lost for another reason.
	Part text;
	Row what = Sentence(a.text);
	what.cells[0].icon = ICONS[size_t(a.kind)];
	text.rows = {what, Sentence(a.remedy, Tone::Dim)};
	s.parts.push_back(std::move(text));

	Part which;
	which.kind = Part::Kind::Buttons;
	for (size_t i = 0; i < std::min(all.size(), SHOWN); i++) which.buttons.push_back(Press(10 + int32_t(i), IconOf(kind, *all[i]), all[i]->name, "Open its window", Go(About(ask, Window::Vehicle, kind, all[i]->id))));
	s.parts.push_back(std::move(which));

	Part more;
	more.kind = Part::Kind::Buttons;
	const Unit &first = *all.front();
	if (all.size() == 1) {
		Act look;
		look.look = Look{PlaceOf(w, kind, first), 250, first.id, uint8_t(kind)};
		more.buttons.push_back(Press(1, "Camera", "Show", "Move the camera there", look));
	}
	if (why.at) { Act look; look.look = Look{why.place, 150, 0, 0}; more.buttons.push_back(Press(6, "Lost", "Where", "Move the camera to what is in the way", look)); }
	if (a.kind == AdviceKind::Lost || a.kind == AdviceKind::Orders || a.kind == AdviceKind::NoOrders || a.kind == AdviceKind::ShortRunway || a.kind == AdviceKind::FarDepot) more.buttons.push_back(Press(2, "Orders", "Orders", "Where it goes: " + first.name, Go(About(ask, Window::Orders, kind, first.id))));
	if (a.kind == AdviceKind::Old) more.buttons.push_back(Press(3, "Renew", "Renewal", "Old vehicles can be replaced by themselves", Go(About(ask, Window::Replace, kind, 0))));
	if (a.kind != AdviceKind::ShortPlatform && a.kind != AdviceKind::ShortRunway && a.kind != AdviceKind::FarDepot) {
		Ask list = About(ask, Window::Fleet, kind, 0);
		list.filter = {int32_t(a.kind == AdviceKind::Loss ? FleetState::Losing : a.kind == AdviceKind::Old ? FleetState::Old : a.kind == AdviceKind::HoldsUp ? FleetState::Jammed : FleetState::Trouble)};
		more.buttons.push_back(Press(4, "List", "All of them", "The list of vehicles with the same problem", Go(list)));
	}
	Ask news = About(ask, Window::News, Kind::All, 0);
	news.tab = 1;
	more.buttons.push_back(Press(5, "News", "Less advice", "Choose there what you want to hear about", Go(news)));
	s.parts.push_back(std::move(more));
	return s;
}

/* ---------------------------------------------------------------- The books, and who refuses */

Closed BooksOf(const World &w, uint8_t company)
{
	const Company *c = w.Money() ? Firm(w, company) : nullptr;
	if (!c || c->years.size() < 2) return {};
	const Year &last = c->years[c->years.size() - 2];
	return {last.year, last.Profit() >= 0};
}

uint8_t RefusedBy(const World &w, uint8_t company, const std::string &message, std::optional<Vec2> at)
{
	if (!w.Money() || message.empty()) return 0;
	for (auto &[id, c] : w.Money()->companies) if (id != company && c.name.size() > 2 && message.find(c.name) != std::string::npos) return id;
	if (!at || (message.find("another company") == std::string::npos && message.find("belongs to somebody") == std::string::npos)) return 0;
	/* The same as the window "What is here" says, first at the place itself and then around it. */
	static constexpr double FAR = 25;
	for (int i = 0; i < 9; i++) {
		const double turn = i * .785398163;
		const Vec2 p = i ? Vec2{at->x + FAR * std::cos(turn), at->y + FAR * std::sin(turn)} : *at;
		if (const Vec2 half = w.land.Reach(); std::abs(p.x) > half.x || std::abs(p.y) > half.y) continue;
		for (const rv::Fact &f : WhatIsHere(w, p, company)) if (f.about == rv::Fact::About::Owner) for (auto &[id, c] : w.Money()->companies) if (id != company && !c.name.empty() && f.text.ends_with(" " + c.name)) return id;
	}
	return 0;
}
std::optional<Face> FaceOf(const World &w, uint8_t company)
{
	const Company *c = w.Money() ? Firm(w, company) : nullptr;
	return c ? std::optional<Face>(PortraitOf(*c)) : std::nullopt;
}

PressPicture PressOf(const World &w, const rv::Page &page)
{
	PressPicture p;
	if (page.look == PageLook::Company) if (p.face = FaceOf(w, page.company); p.face) { p.icon = "Person"; p.name = Firm(w, page.company)->manager; if (p.name.empty()) p.name = Firm(w, page.company)->name; return p; }
	if (page.look == PageLook::Vehicle && page.number >= 0) {
		/* As in FirstWare() of the rules: a thousand numbers for each kind. */
		static constexpr Kind KINDS[] = {Kind::Train, Kind::Road, Kind::Ship, Kind::Plane};
		if (const int32_t at = page.number / 1000, n = page.number % 1000; at < 4 && size_t(n) < ModelsOf(KINDS[at])) { const Model m = ModelOf(KINDS[at], uint16_t(n)); p.icon = m.icon; p.name = m.name; }
		return p;
	}
	p.land = page.look == PageLook::Place && page.has_place;
	return p;
}

const std::vector<Maker> &NoteWindows()
{
	static const std::vector<Maker> LIST = {{Window::Advice, "Advice", MakeAdvice}};
	return LIST;
}

} // namespace rvui
