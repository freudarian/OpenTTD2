// Riverfold: what lies under the mouse, and vehicles in a box.
#include "firm.h"
#include "garage.h"
#include "places.h"
#include "toolkit.h"
#include "rv/airfield.h"
#include "rv/harbour.h"
#include "rv/safe.h"
#include "rvui/places.h"
#include "rvui/select.h"
#include "rvui/vehicles.h"
#include <algorithm>

namespace rvui {

using namespace rv;

namespace {

/** The outline around all of them together. */
Mark Around(const std::vector<Corridor> &pads)
{
	std::vector<Vec2> all;
	for (const Corridor &pad : pads) for (size_t i = 0; i < pad.line.size(); i++) {
		const Vec2 at = pad.line[i].XY(), on = i + 1 < pad.line.size() ? pad.line[i + 1].XY() - at : i ? at - pad.line[i - 1].XY() : Vec2{1, 0};
		const double long_ = on.Length();
		const Vec2 side = long_ > 1e-6 ? on.Left() * (pad.half_width / long_) : Vec2{0, pad.half_width};
		all.push_back(at + side); all.push_back(at - side);
	}
	Mark m;
	m.shape = Mark::Shape::Area; m.tone = Tone::Normal;
	if (all.size() < 3) return m;
	std::sort(all.begin(), all.end(), [](Vec2 a, Vec2 b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });
	/* The hull: once along the lower side and once back. */
	std::vector<Vec2> hull;
	auto walk = [&](Vec2 p, size_t least) { while (hull.size() >= least + 2 && (hull.back() - hull[hull.size() - 2]).Cross(p - hull.back()) <= 0) hull.pop_back(); hull.push_back(p); };
	for (Vec2 p : all) walk(p, 0);
	const size_t half = hull.size() - 1;
	for (size_t i = all.size() - 1; i-- > 0;) walk(all[i], half);
	hull.pop_back();
	for (Vec2 p : hull) m.points.push_back({p.x, p.y, 0});
	return m;
}
/** A long thing that may bend: its two sides. */
Mark Band(const Corridor &pad)
{
	Mark m;
	m.shape = Mark::Shape::Area; m.tone = Tone::Normal; m.hangs = true;
	const size_t n = pad.line.size(), step = std::max<size_t>(1, n / 40);
	std::vector<Vec3> back;
	for (size_t i = 0; i < n; i = i + step < n || i == n - 1 ? i + step : n - 1) {
		const Vec2 on = pad.line[std::min(i + 1, n - 1)].XY() - pad.line[i ? i - 1 : 0].XY();
		const double long_ = on.Length();
		if (long_ < 1e-6) continue;
		const Vec2 side = on.Left() * (pad.half_width / long_);
		const Vec3 at = pad.line[i];
		m.points.push_back({at.x + side.x, at.y + side.y, at.z}); back.push_back({at.x - side.x, at.y - side.y, at.z});
	}
	m.points.insert(m.points.end(), back.rbegin(), back.rend());
	return m;
}
Mark Walls(const Building &b)
{
	Mark m;
	m.shape = Mark::Shape::Area; m.tone = Tone::Normal; m.hangs = true;
	const Vec2 front = b.Front() * (b.depth / 2 + 0.6), side = b.Front().Left() * (b.width / 2 + 0.6);
	for (const Vec2 q : {front + side, front - side, front * -1 - side, side - front}) m.points.push_back({b.p.x + q.x, b.p.y + q.y, b.p.z});
	return m;
}

} // namespace

Pointed PointAtVehicle(const World &w, const Ask &ask, Kind kind, uint32_t id)
{
	Pointed to;
	const Unit *u = kind < Kind::COUNT ? Find(w, kind, id) : nullptr;
	if (!u) return to;
	to.name = u->name; to.more = StatusOf(Eyes(w), kind, *u);
	if (u->company != ask.company) to.company = u->company;
	to.opens = About(ask, Window::Vehicle, kind, id);
	return to;
}

Pointed PointAt(const World &w, const Ask &ask, Vec2 p, double reach)
{
	Pointed to;
	to.p = p;
	const Economy &money = *w.Money();
	const Layout &layout = *w.Stops()->Plan();
	auto whose = [&](uint8_t company) { if (company != ask.company) to.company = company; };
	auto shed = [&](Kind kind, uint32_t id, const std::string &name, const char *what, uint8_t company) {
		to.name = name.empty() ? what : name;
		whose(company);
		if (company == ask.company) to.opens = About(ask, Window::Shed, kind, id);
	};
	/* Depots first: they can lie in the middle of a station. */
	for (auto &[id, s] : layout.slabs) if (s.field.size && s.field.hangars && !s.rig && w.Stops()->all.contains(s.station)) {
		const Station &t = ItemOf(w.Stops()->all, s.station);
		if (t.company != ask.company || (Vec2{t.x / 1000.0, t.y / 1000.0} - p).Length() > 5000) continue;
		if (const FieldPtr plan = PlanOf(s)) for (size_t h = 0; h < s.field.hangars && h < plan->slots.size(); h++) {
			const std::vector<Vec2> &way = plan->links[plan->slots[h]].line;
			if (way.empty() || (way.back() - p).Length() > 32) continue;
			shed(Kind::Plane, id, "Hangar of " + t.name, "Hangar", t.company);
			to.p = way.back(); to.marks.push_back(Round(way.back(), 24, Tone::Normal));
			return to;
		}
	}
	for (auto &[id, y] : w.Fleet()->Harbour()->yards) if ((y.p - p).Length() < 30) { shed(Kind::Ship, id, y.name, "Shipyard", y.company); to.p = y.p; to.marks.push_back(Around(PadsOf(y))); return to; }
	for (auto &[id, y] : w.Roads()->Plan()->yards) if ((y.p.XY() - p).Length() < 80 + reach && InYard(y, p, std::max(2.0, reach))) { shed(Kind::Road, id, y.name, "Depot", y.company); to.p = y.p.XY(); to.marks.push_back(Around(PadsOf(y))); return to; }
	for (auto &[id, d] : w.Rail()->Plan()->depots) if ((d.p.XY() - p).Length() < 120 + reach && InDepot(d, p, std::max(4.0, reach))) { shed(Kind::Train, id, d.name, "Train depot", d.company); to.p = d.p.XY(); to.marks.push_back(Around(PadsOf(d))); return to; }

	/* A station: all of it, whichever part the mouse is over. */
	uint32_t station = 0;
	double near = std::max(9.0, reach * 1.5);
	for (auto &[id, s] : layout.slabs) {
		if (s.line.empty() || (s.line[s.line.size() / 2] - p).Length() > s.Length() + near) continue;
		for (double at = 0; at <= s.Length(); at += 6) if (const double d = (s.At(at).XY() - p).Length(); d < near) { near = d; station = s.station; }
	}
	if (!station) { near = std::max(7.0, reach * 1.5); for (auto &[id, b] : layout.berths) if (b.kind != StopKind::Rail && !b.line.empty() && (b.line[0] - p).Length() < b.Length() + near) if (const double d = b.Distance(p); d < near) { near = d; station = b.station; } }
	if (const auto found = w.Stops()->all.find(station); found != w.Stops()->all.end()) {
		const Station &t = found->second;
		to.name = t.name; whose(t.company);
		for (auto &[id, s] : layout.slabs) if (s.station == station && to.marks.size() < 40) for (const Corridor &pad : PadsOf(s)) to.marks.push_back(Band(pad));
		for (auto &[id, b] : layout.berths) if (b.station == station && b.kind != StopKind::Rail && !b.yard && b.line.size() > 1 && to.marks.size() < 40) {
			Mark m;
			m.tone = Tone::Normal; m.wide = 3;
			for (Vec2 q : b.line) m.points.push_back({q.x, q.y, 0});
			to.marks.push_back(std::move(m));
		}
		/* An oil rig or a roof has no ground of its own. */
		if (to.marks.empty()) {
			Corridor all{{}, {}, 4, 0};
			for (auto &[id, s] : layout.slabs) if (s.station == station) for (double at = 0; at <= s.Length(); at += 4) all.line.push_back({s.At(at).x, s.At(at).y, s.z});
			Mark around = Around({all});
			if (around.points.size() > 2) to.marks.push_back(std::move(around)); else to.marks.push_back(Round(p, 12, Tone::Normal));
		}
		to.opens = Open(ask, Window::Station, station);
		return to;
	}
	for (const SitePtr &s : *money.Sites()) if ((s->Middle() - p).Length() < 600 && s->Distance(p) < 2) {
		const auto i = money.industries.find(s->id);
		if (i == money.industries.end()) continue;
		to.name = i->second.name; to.more = money.StatusOf(i->second); to.p = s->Middle();
		to.marks.push_back(Around(PadsOf(*s)));
		if (to.marks[0].points.size() < 3) to.marks = {Round(s->Middle(), 40, Tone::Normal)};
		to.opens = Open(ask, Window::Industry, s->id);
		return to;
	}
	for (const BuildingPtr &b : w.Cities()->buildings.Near(p - Vec2{LONGEST, LONGEST}, p + Vec2{LONGEST, LONGEST})) if (b->Distance(p) < 1) {
		to.name = SpecOf(b->kind).name;
		if (!to.name.empty() && to.name[0] >= 'a' && to.name[0] <= 'z') to.name[0] = char(to.name[0] - 32);
		if (const auto t = w.Cities()->list.find(b->town); t != w.Cities()->list.end()) to.more = "In " + t->second.name;
		to.p = b->p.XY(); to.marks.push_back(Walls(*b));
		to.opens = AboutBuilding(ask, *b);
		return to;
	}
	return to;
}

Preview Words(const Pointed &pointed, const Ask &ask, const World &w)
{
	Preview p;
	p.shown = !pointed.name.empty(); p.ok = true; p.what = pointed.name;
	auto line = [&](const std::string &text, Tone tone) { Row r; r.cells.resize(2); r.cells[1].text = text; r.cells[1].tone = tone; p.facts.push_back(std::move(r)); };
	if (!pointed.more.empty()) line(pointed.more, Tone::Normal);
	if (pointed.company && pointed.company != ask.company) if (const auto c = w.Money()->companies.find(pointed.company); c != w.Money()->companies.end()) line("It belongs to " + c->second.name, Tone::Dim);
	return p;
}

std::vector<uint64_t> InBox(const World &w, const Ask &ask, const SafeFunction<bool(Vec3)> &inside)
{
	std::vector<uint64_t> keys;
	auto take = [&](Kind kind, uint32_t id, Vec3 at) { if (keys.size() < 5000 && inside(at)) keys.push_back(KeyOf(kind, id)); };
	for (auto &[id, t] : w.Rail()->trains) if (t.company == ask.company && t.state != TrainState::InDepot) take(Kind::Train, id, w.Rail()->HeadOf(t));
	for (auto &[id, v] : w.Roads()->vehicles) if (Vec3 at; v.company == ask.company && v.state != TrainState::InDepot && w.Roads()->Point(v, v.body / 2, at)) take(Kind::Road, id, at);
	for (auto &[id, s] : w.Fleet()->ships) if (s.company == ask.company && s.state != TrainState::InDepot) take(Kind::Ship, id, {s.p.x, s.p.y, w.land.Water(s.p.x, s.p.y, 0) > -1000 ? w.land.Water(s.p.x, s.p.y, 0) : 0});
	for (auto &[id, a] : w.Air()->planes) if (a.company == ask.company && a.state != TrainState::InDepot) take(Kind::Plane, id, {a.p.x, a.p.y, a.z});
	return keys;
}

Ask ListOf(const Ask &ask, const std::vector<uint64_t> &keys, const Ask *open, bool turn)
{
	Ask list = open ? *open : Open(ask, Window::Fleet);
	bool one = true;
	for (uint64_t key : keys) {
		const bool has = Picked(list, key);
		if (!has || turn) list = Pick(list, key);
	}
	for (uint64_t key : list.picked) one &= KindOf(key) == KindOf(list.picked[0]);
	/* The list of that kind, or of all when there are several. */
	const Kind kind = list.picked.empty() ? Kind(list.kind) : one ? KindOf(list.picked[0]) : Kind::All;
	if (Kind(list.kind) != Kind::All && Kind(list.kind) != kind) { const auto kept = list.picked; list = Open(ask, Window::Fleet); list.picked = kept; }
	if (Kind(list.kind) != Kind::All || !open) list.kind = uint8_t(kind);
	return list;
}

} // namespace rvui
