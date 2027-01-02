// Riverfold: objects in the landscape: finding, placing and removing them. The map maker's part is in map_marks.cpp.
#include "rv/addon.h"
#include "rv/airfield.h"
#include "rv/hinder.h"
#include "rv/property.h"
#include "rv/world.h"
#include <algorithm>

namespace rv {

void FitLand(Terrain &land, const Network &net, const std::vector<uint32_t> &edges, const std::vector<uint32_t> &nodes, const Parallel &parallel, std::vector<LandChange> &log, const std::vector<Corridor> &pads = {}); // world.cpp

/** Calls something with each placed object in the cells that touch this rectangle. It gives true to stop. */
template <class F> static void Placed(const Lands &lands, Vec2 low, Vec2 high, F &&f)
{
	if (lands.marks.empty()) return;
	const int32_t first = Landmark::CellOf(low), last = Landmark::CellOf(high), wide = last % Landmark::CELLS - first % Landmark::CELLS;
	for (int32_t row = first; row <= last; row += Landmark::CELLS) for (auto i = lands.marks.lower_bound(uint64_t(row) << 32); i != lands.marks.end() && int32_t(i->first >> 32) <= row + wide; ++i) if (f(*i->second)) return;
}

const Landmark *MarkAt(const MapPlan *map, const Lands *lands, Vec2 p, double room)
{
	const Landmark *found = map ? map->LandmarkAt(p, room, lands) : nullptr;
	const Vec2 far{Landmark::MOST_ROOM + room, Landmark::MOST_ROOM + room};
	if (!found && lands) Placed(*lands, p - far, p + far, [&](const Landmark &l) { if ((l.p - p).Length() < l.Round() + room) found = &l; return found != nullptr; });
	return found;
}

std::vector<const Landmark *> MarksIn(const MapPlan &map, const Lands *lands, Vec2 low, Vec2 high)
{
	std::vector<const Landmark *> out;
	auto inside = [&](Vec2 p) { return p.x >= low.x && p.y >= low.y && p.x <= high.x && p.y <= high.y; };
	const std::vector<Landmark> &all = map.Landmarks();
	for (size_t i = 0; i < all.size(); i++) if (inside(all[i].p) && !(lands && lands->gone.contains(uint32_t(i)))) out.push_back(&all[i]);
	if (lands) Placed(*lands, low, high, [&](const Landmark &l) { if (inside(l.p)) out.push_back(&l); return false; });
	return out;
}

std::vector<Corridor> PadsOf(const MapPlan &map, const Landmark &l)
{
	WorksSite site;
	const double side = l.Round() * 4 / 3; // The land of the map has its own height where the map maker put something.
	site.x = int32_t(std::lround(l.p.x * 1000)); site.y = int32_t(std::lround(l.p.y * 1000)); site.turn = l.turn;
	site.parts.push_back({PartKind::Tower, {l.p.x, l.p.y, l.id ? l.z : map.Height(l.p.x, l.p.y)}, l.turn, side, side, l.height});
	return PadsOf(site);
}

/* ---------------------------------------------------------------- Placing */

std::string MarkProblem(const Place &place, const Surroundings &around, LandmarkKind kind, Vec2 p, Reds *reds)
{
	Reds none(false);
	if (!reds) reds = &none;
	std::string first; ///< The reason that is told. To show it everything else is asked too.
	auto no = [&](const std::string &why) { if (first.empty()) first = why; };
	const MarkSpec &spec = SpecOf(kind);
	const double room = spec.room;
	if (!place.map || !place.map->Inside(p.x, p.y, room + 10)) return "This is beyond the edge of the map.";
	double low = 1e9, high = -1e9;
	for (int k = 0; k < 17; k++) {
		const Vec2 q = k == 16 ? p : p + Vec2{Cos(k * PI / 4), Sin(k * PI / 4)} * (k < 8 ? room : room / 2);
		const double h = place.Height(q);
		const double big = k == 16 ? room / 2 : room * 0.7;
		if (h < 1.2 || place.Wet(q)) { no("It needs dry ground."); if (!reds->Spot({q.x, q.y, h}, {1, 0}, big, big, Hindrance::Why::Water)) return first; continue; }
		if (const uint8_t owner = OwnerOf(place.lands, q); owner && owner != around.company) if (no("This land belongs to another company."); !reds->Spot({q.x, q.y, h}, {1, 0}, big, big, Hindrance::Why::Foreign)) return first;
		low = std::min(low, h); high = std::max(high, h);
	}
	if (high - low > 5) if (no("The land is too steep here."); !reds->Box({p.x, p.y, place.Height(p)}, {1, 0}, room * 2, room * 2, 0, Hindrance::Why::Steep)) return first;
	const double z = place.Height(p);
	if (const char *what = around.InTheWay({p.x, p.y, z}, room + 1)) if (no(std::string(what) + " is in the way."); !reds->Thing(around, {p.x, p.y, z}, room + 1, {1, 0}, room * 2, room * 2)) return first;
	if (place.layout && z + spec.height > FreeAbove(*place.layout, p)) if (no("It is too high for a place so near an airport."); !reds->Box({p.x, p.y, z}, {1, 0}, room * 2, room * 2, 0, Hindrance::Why::Other)) return first;
	for (const House &h : place.houses) if ((h.p.XY() - p).Length() < room + 9) if (no("A house is in the way."); !reds->House(h)) return first;
	for (uint32_t id : place.net.Near(p.x - room - 20, p.y - room - 20, p.x + room + 20, p.y + room + 20)) {
		const Edge &e = *place.net.GetEdge(id);
		const double near = room + RulesOf(e).side + 1;
		if (NearestOf(e, p, false).distance >= near) continue;
		no(e.kind == Kind::Track ? "A track is in the way." : e.kind == Kind::Canal ? "A canal is in the way." : "A road is in the way.");
		if (!reds->on) return first;
		for (size_t i = 0; i < e.line.size(); i++) if ((e.line[i] - p).Length() < near + 1) reds->Line(e, i);
	}
	const Vec2 far{room + 40, room + 40};
	for (const Paved &c : PavedIn(place.layout, place.rails, place.streets, p - far, p + far)) if ((c.p - p).Length() < room + c.radius) if (no("A station or a depot is in the way."); !reds->Spot({c.p.x, c.p.y, place.Height(c.p)}, {1, 0}, c.radius * 1.6, c.radius * 1.6, Hindrance::Why::Station)) return first;
	return first;
}

MarkPlan PlanMark(const Place &place, const Surroundings &around, const PutMark &c, bool free, bool show)
{
	MarkPlan plan;
	auto no = [&](std::string why) { plan.problem = std::move(why); return plan; };
	if (!Known(c.kind)) return no("This does not exist.");
	const MarkSpec &spec = SpecOf(c.kind);
	Landmark &l = plan.mark;
	l.kind = c.kind; l.p = {c.x / 1000.0, c.y / 1000.0}; l.turn = std::clamp(c.turn, -7000, 7000) / 1000.0; l.height = spec.height;
	l.company = free ? 0 : around.company;
	l.seed = uint32_t(Hash01(c.x, c.y, 73) * 1e6);
	plan.cost = free ? 0 : spec.price / 1000 * around.rate / 1000;
	if (!free && !spec.build) return no("This can only be placed in Creative, to make a world by hand.");
	if (!free && around.year < spec.from) return no("Nobody makes this yet.");
	if (!free && around.year > spec.until) return no("Nobody makes this any more.");
	const Vec3 ground{l.p.x, l.p.y, show ? place.Height(l.p) : 0};
	plan.outline = Outline::Of(l.p, {Cos(l.turn), Sin(l.turn)}, spec.room * 2.0, spec.room * 2.0, ground.z);
	Reds reds(show);
	if (plan.problem = MarkProblem(place, around, c.kind, l.p, &reds); !plan.problem.empty()) { plan.outline.blocked = reds.Take(ground, l.p); return plan; }
	if (place.lands && place.lands->marks.size() >= size_t(MARKS_MOST)) return no("There are 5,000 of these things already. Remove some first.");
	double sum = 0;
	for (int k = 0; k < 8; k++) { const Vec2 q = l.p + Vec2{Cos(k * PI / 4), Sin(k * PI / 4)} * (spec.room / 2.0); sum += place.Height(q); }
	l.z = sum / 8;
	const TownSpot *near = nullptr;
	for (const TownSpot &t : place.towns) if (!near || (t.centre - l.p).Length() < (near->centre - l.p).Length()) near = &t;
	l.name = spec.name;
	if (near) l.name += " of " + near->name;
	plan.ok = true;
	return plan;
}

Result World::Run(uint8_t player, const PutMark &c, const Parallel &parallel)
{
	Result r;
	if (!this->map) { r.message = "This is only possible on a map."; return r; }
	const auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, this->payer);
	MarkPlan plan = PlanMark(this->Here(), *around, c, this->Creative());
	if (!plan.ok) { r.message = plan.problem; return r; }
	if (r.message = this->CannotPay(plan.cost); !r.message.empty()) return r;
	const std::vector<std::pair<Vec2, double>> quays = this->QuaysNear(plan.mark.p, 200);
	auto now = std::make_shared<Lands>(*this->lands);
	auto mark = std::make_shared<Landmark>(std::move(plan.mark));
	mark->id = now->next_mark++;
	Past p;
	const std::vector<Corridor> pads = PadsOf(*this->map, *mark);
	FitLand(this->land, *this->net, {}, {}, parallel, p.land, pads);
	for (auto [q, deep] : quays) if (const double left = this->DepthAt(q); left < deep - 0.05 && left < 12) { this->land.Restore(p.land, r.tiles); r.tiles.clear(); r.message = "Ships sail to a dock or a shipyard here, so the water has to stay deep."; return r; }
	now->marks[Lands::KeyOf(*mark)] = mark;
	this->lands = now;
	p.marks_made.push_back(mark);
	this->Bare(p, pads, true);
	this->woods->Log(&p.woods);
	const Vec2 round{mark->Round() + 2, mark->Round() + 2};
	this->woods->Clear(mark->p - round, mark->p + round, [&](Vec2 q) { return (q - mark->p).Length() < round.x; });
	this->woods->Log(nullptr);
	this->woods_copy = nullptr;
	r.id = mark->id;
	r.end = {mark->p.x, mark->p.y, mark->z};
	this->Pay(plan.cost, p, r);
	for (const LandChange &change : p.land) r.tiles.push_back(change.tile);
	this->Remember(player, std::move(p));
	r.ok = true;
	return r;
}

/* ---------------------------------------------------------------- Removing */

std::string KeepsMark(const Landmark &l, uint8_t company, bool free)
{
	if (free) return "";
	if (l.company && l.company != company) return "This belongs to another company.";
	if (SpecOf(l.kind).remove || (company && l.company == company)) return ""; // Whoever placed it can always take it away.
	return (l.kind == LandmarkKind::Lighthouse ? "The lighthouse shows all ships the way" : l.kind == LandmarkKind::Transmitter ? "The whole region listens to this transmitter" : l.name + " belongs to the landscape") + std::string(". It has to stay.");
}

int64_t MarkGone(const Landmark &l) { return SpecOf(l.kind).price / 10; }

Result World::DropMark(uint8_t player, const Landmark &mark)
{
	Result r;
	if (r.message = KeepsMark(mark, this->payer, this->Creative()); !r.message.empty()) return r;
	const int64_t cost = this->Creative() ? 0 : this->economy->Cost(MarkGone(mark));
	if (r.message = this->CannotPay(cost); !r.message.empty()) return r;
	Past p;
	const std::vector<Corridor> pads = PadsOf(*this->map, mark);
	r.end = {mark.p.x, mark.p.y, this->land.Height(mark.p.x, mark.p.y)};
	auto now = std::make_shared<Lands>(*this->lands);
	if (mark.id) {
		auto i = now->marks.find(Lands::KeyOf(mark));
		p.marks_gone.push_back(i->second);
		now->marks.erase(i);
	} else {
		const uint32_t i = uint32_t(&mark - this->map->Landmarks().data());
		p.marks_map.push_back(i);
		now->gone[i] = 1;
	}
	this->lands = now; // From here on `mark` may be gone.
	this->Pay(cost, p, r);
	this->FreeGround(pads, p.land);
	this->Bare(p, pads, false);
	for (const LandChange &change : p.land) r.tiles.push_back(change.tile);
	this->Remember(player, std::move(p));
	r.ok = true;
	return r;
}

} // namespace rv
