// Riverfold: dragging in windows. Each command is one that a button gives too, so nothing is possible here that is not possible with clicks.
#include "rvui/drag.h"
#include "rvui/style.h"
#include "garage.h"
#include <algorithm>

namespace rvui {

using namespace rv;

static constexpr uint32_t LOOSE = ~0u;     ///< The row of those in no group: as in groups.cpp.

static const Cell *CellAt(const Sheet &s, const Spot &spot, size_t *at = nullptr, const Row **of = nullptr)
{
	for (const Part &p : s.parts) if (p.kind == Part::Kind::Strip) for (const Row &r : p.rows) if (r.key == spot.row) for (size_t i = 1; i < r.cells.size(); i++) if (r.cells[i].key == spot.cell) { if (at) *at = i; if (of) *of = &r; return &r.cells[i]; }
	return nullptr;
}

std::optional<Load> Lift(const World &w, const Ask &from, const Spot &spot)
{
	if (!w.Money() || spot.row == NO_ROW || spot.button) return {};
	Load l;
	l.ask = from; l.kind = from.kind;
	if (from.window == Window::Fleet) {
		if (from.Filter(7) || (from.other && from.other != from.company)) return {}; // Rows of orders, or those of another company.
		const Kind kind = KindOf(spot.row);
		const Unit *u = kind != Kind::All && kind < Kind::COUNT ? Find(w, kind, IdOf(spot.row)) : nullptr;
		if (!u || u->company != from.company) return {};
		l.what = Load::What::Vehicles; l.kind = uint8_t(kind); l.icon = IconOf(kind, *u);
		/* One of the chosen ones takes the others along, as far as they are of the same kind. */
		if (Picked(from, spot.row)) for (uint64_t key : from.picked) if (KindOf(key) == kind) if (const Unit *x = Find(w, kind, IdOf(key)); x && x->company == from.company) l.keys.push_back(key);
		if (l.keys.empty()) l.keys = {spot.row};
		l.text = l.keys.size() == 1 ? u->name : Count(int64_t(l.keys.size())) + " " + Word(kind, true);
		return l;
	}
	const Kind kind = Kind(from.kind);
	if (from.window == Window::Groups) {
		l.kind = uint8_t(kind == Kind::All || kind >= Kind::COUNT ? Kind::Train : kind); // As that window does.
		const auto &groups = AllOf(w, Kind(l.kind)).groups;
		const auto g = spot.row <= LOOSE ? groups.find(uint32_t(spot.row)) : groups.end();
		if (g == groups.end() || g->second.company != from.company) return {};
		l.what = Load::What::Group; l.id = g->first; l.icon = "Group"; l.text = g->second.name;
		return l;
	}
	if (kind == Kind::All || kind >= Kind::COUNT) return {};
	if (from.window == Window::Orders) {
		const Unit *u = Find(w, kind, from.about);
		if (!u || u->company != from.company || u->state == TrainState::Crashed) return {};
		const auto list = AllOf(w, kind).lists.find(u->list);
		if (list == AllOf(w, kind).lists.end() || !spot.row || spot.row > list->second.orders.size()) return {};
		l.what = Load::What::Order; l.id = u->id; l.place = int32_t(spot.row) - 1; l.orders = list->second.orders; l.icon = "Orders";
		const Eyes eyes(w);
		l.text = AllOf(w, kind).NameOf(l.orders[size_t(l.place)], eyes.scene);
		return l;
	}
	if (from.window == Window::Shed && kind == Kind::Train && from.about) {
		if (!spot.cell) return {};
		const Sheet s = Make(w, from);
		const Cell *c = CellAt(s, spot);
		if (!c || c->gap || !c->act || !c->act->go) return {}; // The train is about to leave.
		l.what = Load::What::Wagons; l.id = from.about; l.icon = c->icon;
		if (!Picked(from, spot.cell)) {
			/* Another one than the chosen ones: only this, with what belongs to it. */
			Ask alone = from;
			alone.picked.clear();
			const Sheet now = Make(w, alone);
			const Cell *x = CellAt(now, spot);
			if (!x || !x->act || !x->act->go) return {};
			l.ask = *x->act->go;
		}
		l.keys = l.ask.picked;
		l.text = l.keys.size() == 1 ? c->text : Count(int64_t(l.keys.size())) + " wagons";
		return l;
	}
	return {};
}

static Landing No(std::string why) { Landing l; l.tip = std::move(why); return l; }

static Landing IntoGroup(const World &w, const Load &load, const Ask &on, uint32_t group, Landing l)
{
	const Kind kind = Kind(load.kind);
	const Dispatch &all = AllOf(w, kind);
	const auto g = all.groups.find(group);
	if (group && (g == all.groups.end() || g->second.company != on.company)) return No("This group no longer exists.");
	const std::string name = group ? g->second.name : "";
	if (load.what == Load::What::Group) {
		const auto me = all.groups.find(load.id);
		if (me == all.groups.end()) return No("This group no longer exists.");
		if (group == load.id) return No("");
		if (group && Within(all, group, load.id)) return No("A group can't go into itself.");
		if (me->second.parent == group) return No(group ? "It is in " + name + " already." : "It is in no other group already.");
		l.act = Send(on, {Tell(on, kind, MoveGroup{load.id, group})});
		l.tip = group ? "Into " + name + ", with everything inside" : "Out of the other group";
	} else {
		l.act.each = true;
		for (uint64_t key : load.keys) if (const Unit *u = Find(w, kind, IdOf(key)); u && u->company == on.company && u->group != group) l.act.commands.push_back(Tell(on, kind, JoinGroup{u->id, group}));
		if (l.act.commands.empty()) return No(group ? "In " + name + " already" : "In no group already");
		l.tip = group ? "Into " + name : "Out of " + std::string(load.keys.size() == 1 ? "its group" : "their groups");
	}
	l.ok = true;
	return l;
}

static Landing Down(const World &w, const Load &load, const Ask &on, const Spot &spot)
{
	if (!w.Money() || on.window == Window::None) return {};
	if (on.company != load.ask.company || on.player != load.ask.player) return {};
	const Kind kind = Kind(load.kind);
	Landing l;
	l.row = spot.row;
	switch (load.what) {
		case Load::What::Vehicles:
		case Load::What::Group: {
			if (on.window == Window::Groups) {
				const uint8_t here = on.kind && on.kind < uint8_t(Kind::COUNT) ? on.kind : uint8_t(Kind::Train);
				if (here != load.kind) return No(std::string("These groups are for ") + Word(Kind(here), true) + ".");
				if (spot.row == NO_ROW || spot.row > LOOSE) return No("Let go above a group.");
				l.where = Landing::Where::Row;
				return IntoGroup(w, load, on, spot.row == LOOSE ? 0 : uint32_t(spot.row), l);
			}
			/* The list of one group: anywhere in it. */
			if (on.window == Window::Fleet && load.what == Load::What::Vehicles && on.kind == load.kind && on.Filter(2) && (!on.other || on.other == on.company)) {
				l.where = Landing::Where::All; l.row = NO_ROW;
				return IntoGroup(w, load, on, on.Filter(2) < 0 ? 0 : uint32_t(on.Filter(2)), l);
			}
			return {};
		}
		case Load::What::Order: {
			if (on.window != Window::Orders) return {};
			if (on.kind != load.kind || on.about != load.id) return No("An order can only move in its own list.");
			const Unit *u = Find(w, kind, load.id);
			const auto list = u ? AllOf(w, kind).lists.find(u->list) : AllOf(w, kind).lists.end();
			if (list == AllOf(w, kind).lists.end() || list->second.orders != load.orders) return No("The orders have changed. Try again.");
			if (!spot.row || spot.row > load.orders.size()) return No("");
			/* Between which two: counted while it still stands at its old place. */
			const int gap = int(spot.row) - 1 + spot.after, to = gap > load.place ? gap - 1 : gap;
			if (to == load.place) return No("");
			const std::string why = MoveOrder(w, on, load.place, to, l.act);
			if (!why.empty()) return No(why);
			l.where = spot.after ? Landing::Where::After : Landing::Where::Before;
			l.ok = true; l.tip = "Becomes order " + Count(to + 1);
			return l;
		}
		case Load::What::Wagons: {
			if (on.window != Window::Shed) return {};
			if (on.kind != load.kind || on.about != load.id) return No("Wagons can only move within their depot.");
			Ask chosen = on;
			chosen.picked = load.keys;
			const Sheet s = Make(w, chosen);
			if (spot.button) {
				/* On "New train", "Turn round", "Refit" or "Sell": as if it was clicked. */
				for (const Part &p : s.parts) for (const Button &b : p.buttons) if (b.id == spot.button && b.id >= 20 && b.id <= 23) {
					if (!b.enabled) return No(b.why);
					l.where = Landing::Where::Button; l.button = b.id; l.ok = true; l.tip = b.tip;
					if (b.input.need == Need::Nothing) l.act = b.act; else l.ask = b;
					return l;
				}
				return No("");
			}
			size_t at = 0;
			const Row *row = nullptr;
			const Cell *c = spot.cell ? CellAt(s, spot, &at, &row) : nullptr;
			if (!c) {
				/* Beside the wagons of a train: at its end. */
				for (const Part &p : s.parts) if (p.kind == Part::Kind::Strip) for (const Row &r : p.rows) if (r.key == spot.row && !r.cells.empty() && r.cells.back().gap) { row = &r; at = r.cells.size() - 1; c = &r.cells.back(); }
				if (!c) return No("Let go between two wagons, or above \"New train\".");
			}
			/* Above a wagon: the nearest gap at that side. Wagons that belong together have none between them. */
			if (!c->gap) { if (spot.after) while (at + 1 < row->cells.size() && !row->cells[at].gap) at++; else while (at > 1 && !row->cells[at].gap) at--; c = &row->cells[at]; }
			if (!c->gap) return No("");
			l.cell = c->key;
			if (!c->act) return No(c->tip);
			l.where = Landing::Where::Cell; l.ok = true; l.tip = "Put here"; l.act = *c->act;
			return l;
		}
		default: return {};
	}
}

Landing Over(const World &w, const Load &load, const Ask &on, const Spot &spot)
{
	Landing l = Down(w, load, on, spot);
	if (on.taste) { l.tip = Written(on, l.tip); if (l.ask) Dress(on.taste->style, *l.ask); }
	return l;
}

} // namespace rvui
