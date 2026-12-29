// Riverfold: platforms and stops: what a new one looks like, where it fits, and what it costs.
#include "rv/airfield.h"
#include "rv/bays.h"
#include "rv/harbour.h"
#include "rv/rails.h"
#include "rv/streets.h"
#include "rv/station.h"
#include "rv/tuning.h"
#include <cstdio>

namespace rv {

using namespace tune;

/* ---------------------------------------------------------------- Shapes */

double PlatformEdge(double radius)
{
	/* Half a wagon, some air, and what a wagon of 20 m with 14 m between its bogies needs in a bend: inside in its middle, outside at its ends. */
	return 1.5 + 0.08 + std::max(14.0 * 14, 20.0 * 20 - 14.0 * 14) / (8 * std::max(radius, 50.0));
}

double ReachOf(const Berth &b)
{
	if (b.kind == StopKind::Air) return b.to; // Of its airport.
	if (b.kind != StopKind::Dock) return ReachOf(b.kind);
	double reach = DockOf(1).reach;
	for (int size = 2; size <= DOCKS; size++) if (b.Length() > DockOf(size).length - 1) reach = DockOf(size).reach;
	return reach;
}
double ReachOf(StopKind kind) { return kind == StopKind::Air ? AIR_REACH : kind == StopKind::Dock ? DockOf(1).reach : kind == StopKind::Rail ? REACH_RAIL : kind == StopKind::Bus ? REACH_BUS : REACH_TRUCK; }

bool Carries(StopKind kind, Cargo cargo)
{
	bool people = SpecOf(cargo).group == CargoGroup::People;
	if (kind == StopKind::Air) return people || SpecOf(cargo).group == CargoGroup::Valuable || SpecOf(cargo).look == CargoLook::Crates || SpecOf(cargo).look == CargoLook::Safe || SpecOf(cargo).look == CargoLook::Containers;
	return kind == StopKind::Rail || kind == StopKind::Dock || (kind == StopKind::Bus ? people : cargo != Cargo::People);
}

static double Far(const std::vector<Vec2> &line, Vec2 p)
{
	double best = 1e18;
	if (line.size() == 1) return (line[0] - p).Length();
	for (size_t i = 0; i + 1 < line.size(); i++) {
		Vec2 d = line[i + 1] - line[i], to = p - line[i];
		best = std::min(best, (to - d * Clamp01(to.Dot(d) / std::max(d.Dot(d), 1e-9))).Length());
	}
	return best;
}
double Berth::Distance(Vec2 p) const { return Far(this->line, p); }

double Slab::Length() const { double sum = 0; for (size_t i = 0; i + 1 < this->line.size(); i++) sum += (this->line[i + 1] - this->line[i]).Length(); return sum; }
/** The points of a slab lie at equal distances. */
static double PlaceOn(const Slab &slab, double s, size_t &i)
{
	double f = std::clamp(s / std::max(slab.Length(), 1e-9), 0.0, 1.0) * (slab.line.size() - 1);
	i = std::min(size_t(f), slab.line.size() - 2);
	return f - i;
}
Vec3 Slab::At(double s) const
{
	size_t i;
	double t = PlaceOn(*this, s, i);
	Vec2 p = this->line[i] + (this->line[i + 1] - this->line[i]) * t;
	return {p.x, p.y, this->z};
}
Vec2 Slab::Direction(double s) const { size_t i; PlaceOn(*this, s, i); return (this->line[i + 1] - this->line[i]).Unit(); }
Vec2 Slab::HallFront() const { Vec2 out = this->Direction(this->hall).Left(); return this->left ? out * -1 : out; }
Vec3 Slab::DoorAt() const { const Vec2 p = this->At(this->door).XY() + this->Direction(this->door).Left() * this->door_way; return {p.x, p.y, this->z}; }
Vec3 Slab::HallAt() const
{
	Vec2 p = this->At(this->hall).XY() + this->HallFront() * (this->width / 2 + HALL_BEHIND);
	return {p.x, p.y, this->z - 0.12};
}

std::vector<Corridor> PadsOf(const Slab &slab)
{
	/* The ground is the same as under the tracks beside it. */
	const double drop = PLATFORM_TOP + RAIL_TOP + RulesOf(Kind::Track).drop;
	std::vector<Corridor> out;
	if (slab.rig || slab.roof) return out; // It stands on legs, or on a house.
	if (slab.bays) {
		/* Strips beside each other, so that the ends are straight. */
		const int STRIPS = slab.field.size ? int(std::ceil(slab.width / 24)) : 5;
		const Vec2 across = (slab.line.back() - slab.line.front()).Unit().Left();
		/* Of a dock only what stands on land. The line of its middle goes so that Left() is towards the water. */
		const double wide = slab.dock ? slab.shore : slab.width, from = -slab.width / 2;
		for (int i = 0; i < STRIPS; i++) {
			Corridor c{{}, std::vector<uint8_t>(slab.line.size(), 0), wide / STRIPS / 2, 0};
			for (Vec2 p : slab.line) { const Vec2 q = p + across * (from + wide * (i + 0.5) / STRIPS); c.line.push_back({q.x, q.y, slab.z}); }
			out.push_back(c);
		}
		return out;
	}
	Corridor c{{}, std::vector<uint8_t>(slab.line.size(), 0), slab.width / 2, drop};
	for (Vec2 p : slab.line) c.line.push_back({p.x, p.y, slab.z});
	out.push_back(c);
	if (slab.hall < 0) return out;
	Vec2 front = slab.HallFront(), along = front.Left(), middle = slab.HallAt().XY();
	for (double back : {-4.0, 0.0, 4.0}) {
		Corridor h{{}, {}, 2.5, drop};
		for (int i = -7; i <= 7; i++) { Vec2 p = middle + front * back + along * (i * 1.8); h.line.push_back({p.x, p.y, slab.z}); h.bridge.push_back(0); }
		out.push_back(h);
	}
	return out;
}

bool HoldsStop(const Layout &layout, uint32_t edge) { for (auto &[id, b] : layout.berths) if (b.edge == edge) return true; return false; }

static bool OnSlab(const Slab &s, Vec2 p, double room)
{
	if (s.bays) return OnBays(s, p, room);
	if ((s.line.front() - p).Length() > PLATFORM_MOST + 30 + room) return false;
	if (Far(s.line, p) < s.width / 2 + room) return true;
	if (s.door >= 0 && (s.DoorAt().XY() - p).Length() < 3 + room) return true;
	if (s.hall < 0) return false;
	Vec2 front = s.HallFront(), to = p - s.HallAt().XY();
	return std::abs(to.Dot(front)) < HALL_DEPTH / 2 + room && std::abs(to.Cross(front)) < HALL_WIDTH / 2 + room;
}
bool OnPlatform(const Layout &layout, Vec2 p, double room) { for (auto &[id, s] : layout.slabs) if (OnSlab(s, p, room)) return true; return false; }

bool Surroundings::OnStation(Vec3 p, double room) const
{
	if (this->layout) for (auto &[id, s] : this->layout->slabs) if (p.z < s.z + 9 && OnSlab(s, p.XY(), room)) return true;
	return false;
}

std::vector<Paved> PavedIn(const Layout *layout, const Rails *rails, const Streets *streets, Vec2 low, Vec2 high)
{
	std::vector<Paved> out;
	auto add = [&](Vec2 p, double radius) { if (p.x > low.x - radius && p.y > low.y - radius && p.x < high.x + radius && p.y < high.y + radius) out.push_back({p, radius}); };
	constexpr double FAR = PLATFORM_MOST + 30;
	if (rails) for (auto &[id, d] : rails->depots) for (double at = 2; at < SHED; at += 4) add(d.p.XY() + d.in * at, SHED_HALF + 0.8);
	if (streets) for (auto &[id, y] : streets->yards) for (double a : {-YARD_WIDE / 4, YARD_WIDE / 4}) for (double d : {YARD_DEEP / 4, YARD_DEEP * 3 / 4}) add(y.p.XY() + y.in * d + y.in.Left() * a, 6.1);
	if (layout) for (auto &[id, s] : layout->slabs) {
		Vec2 a = s.line.front();
		if (a.x < low.x - FAR || a.y < low.y - FAR || a.x > high.x + FAR || a.y > high.y + FAR) continue;
		if (s.bays) {
			const Vec2 across = (s.line.back() - s.line.front()).Unit().Left();
			for (double d = 3 - s.width / 2; d < s.width / 2; d += 4) for (size_t i = 0; i < s.line.size(); i += 2) add(s.line[i] + across * d, 3.3);
			continue;
		}
		for (Vec2 p : s.line) add(p, s.width / 2 + 0.3);
		if (s.door >= 0) add(s.DoorAt().XY(), 3);
		if (s.hall >= 0) for (int i = -1; i <= 1; i++) add(s.HallAt().XY() + s.HallFront().Left() * (i * 7.5), 6);
	}
	return out;
}

uint32_t PartAt(const Layout &layout, Vec2 p, double room)
{
	uint32_t found = 0;
	double best = room;
	for (auto &[id, s] : layout.slabs) if (double d = s.bays ? FromBays(s, p) : Far(s.line, p) - s.width / 2; d < best) { best = d; found = id; }
	for (auto &[id, b] : layout.berths) if (double d = b.Distance(p) - 3; b.kind != StopKind::Rail && !b.yard && d < best) { best = d; found = id; }
	return found;
}

LayoutPtr LayoutWithout(const LayoutPtr &now, const Layout &before, const Layout &after)
{
	auto out = std::make_shared<Layout>(*now);
	bool possible = true;
	auto back = [&](auto &list, const auto &old, const auto &made, auto same) {
		for (auto &[id, x] : made) if (!old.contains(id)) list.erase(id);
		for (auto &[id, x] : old) {
			auto m = made.find(id);
			if (m != made.end() && same(m->second, x)) continue;
			if (auto n = list.find(id); m != made.end() && (n == list.end() || !same(n->second, m->second))) possible = false;
			list.insert_or_assign(id, x);
		}
	};
	back(out->berths, before.berths, after.berths, [](const Berth &a, const Berth &b) { return a.edge == b.edge && a.from == b.from && a.to == b.to && a.station == b.station; });
	back(out->slabs, before.slabs, after.slabs, [](const Slab &a, const Slab &b) { return a.left == b.left && a.right == b.right && a.hall == b.hall && a.stairs == b.stairs && a.station == b.station && a.field == b.field && a.door == b.door && a.door_way == b.door_way && a.cover == b.cover && a.rails == b.rails; });
	/* A station stays as long as it has a part, also when that part came later. */
	for (auto &[id, company] : before.owners) if (!after.owners.contains(id)) out->owners.insert_or_assign(id, company);
	for (auto &[id, company] : after.owners) if (!before.owners.contains(id)) {
		bool left = false;
		for (auto &[n, b] : out->berths) left |= b.station == id;
		if (!left) out->owners.erase(id);
	}
	for (auto &[id, b] : out->berths) possible &= out->owners.contains(b.station);
	return possible ? out : nullptr;
}

LayoutPtr FollowSplit(const LayoutPtr &layout, const Network &before, const Network &after, const std::map<uint32_t, std::vector<uint32_t>> &split)
{
	std::shared_ptr<Layout> now;
	for (auto &[id, b] : layout->berths) {
		auto parts = split.find(b.edge);
		if (parts == split.end() || !before.GetEdge(b.edge)) continue;
		if (!now) now = std::make_shared<Layout>(*layout);
		double at = 0;
		bool found = false;
		for (uint32_t part : parts->second) {
			double length = after.GetEdge(part)->Length();
			if (b.from >= at - 0.01 && b.to <= at + length + 0.01) {
				Berth &n = now->berths.at(id);
				n.edge = part;
				n.from = std::max(b.from - at, 0.0); n.to = std::min(b.to - at, length);
				found = true;
				break;
			}
			at += length;
		}
		if (!found) return nullptr;
	}
	return now ? now : layout;
}

/* ---------------------------------------------------------------- Planning */

namespace {

/** The same line, some metres to the left of it. */
Path Beside(const Path &path, double off)
{
	Path out;
	for (const Arc &a : path.arcs) {
		double shrink = 1 - a.curve * off;
		Arc b{a.start + a.dir.Left() * off, a.dir, a.curve / shrink, a.length * shrink};
		out.arcs.push_back(b);
		out.length += b.length;
	}
	return out;
}

struct Builder {
	const Place &place;
	const Layout &old;
	uint8_t company;
	const StationDraft &draft;
	const Area &area;
	const Surroundings *around;
	StationPlan plan;
	std::shared_ptr<Layout> now;

	struct Ground { Vec2 p; double height, metres; }; ///< One small square under the new part.
	std::vector<Ground> ground;

	bool Fail(Vec2 p, const std::string &why)
	{
		if (this->plan.problem.empty()) { this->plan.problem = why; this->plan.where = {p.x, p.y, this->place.Height(p)}; }
		return false;
	}
	template <class... T> static std::string Text(const char *format, T... values) { char text[200]; std::snprintf(text, sizeof text, format, values...); return text; }

	/** Squares on both sides of a line, between two distances to its left. */
	void Cover(const Path &path, double lo, double hi)
	{
		int along = std::max(2, int(std::ceil(path.length / 4))), across = std::max(1, int(std::ceil((hi - lo) / 3)));
		for (int i = 0; i <= along; i++) {
			double s = path.length * i / along;
			Vec2 p = path.At(s), left = path.Direction(s).Left();
			for (int k = 0; k <= across; k++) {
				Vec2 q = p + left * Lerp(lo, hi, double(k) / across);
				this->ground.push_back({q, 0, path.length * (hi - lo) / ((along + 1.0) * (across + 1))});
			}
		}
	}

	/** Trees on a strip have to go. One line, so that none is counted twice. */
	void Fell(const Path &path, double lo, double hi)
	{
		Path middle = Beside(path, (lo + hi) / 2);
		this->plan.felling = {middle.Points(std::max(2, int(middle.length / 2) + 1))};
		this->plan.clear = (hi - lo) / 2 + 3;
	}

	bool ReadGround()
	{
		for (Ground &g : this->ground) {
			if (g.p.x < this->area.x0 + 45 || g.p.y < this->area.y0 + 45 || g.p.x > this->area.x1 - 45 || g.p.y > this->area.y1 - 45) return this->Fail({std::clamp(g.p.x, this->area.x0, this->area.x1), std::clamp(g.p.y, this->area.y0, this->area.y1)}, "This is too close to the edge of the map.");
			g.height = this->place.Height(g.p);
			if (g.height < 0.8 || this->place.Wet(g.p)) return this->Fail(g.p, "A part of the station would lie in the water.");
		}
		return true;
	}

	/** The plane that fits the land best gives the slope: small bumps don't matter. */
	bool CheckSlope()
	{
		Vec2 m;
		double mz = 0, n = double(this->ground.size());
		for (const Ground &g : this->ground) { m = m + g.p; mz += g.height; }
		m = m * (1 / n); mz /= n;
		double xx = 0, xy = 0, yy = 0, xz = 0, yz = 0;
		for (const Ground &g : this->ground) { Vec2 d = g.p - m; double z = g.height - mz; xx += d.x * d.x; xy += d.x * d.y; yy += d.y * d.y; xz += d.x * z; yz += d.y * z; }
		double det = xx * yy - xy * xy;
		if (det > 1e-6) {
			Vec2 rise{(xz * yy - yz * xy) / det, (yz * xx - xz * xy) / det};
			this->plan.slope = rise.Length();
		}
		if (this->plan.slope > STATION_SLOPE * 1.02) return this->Fail(m, Text("The land is too steep for a station: %.1f%%, and at most %.0f%% is possible.", this->plan.slope * 100, STATION_SLOPE * 100));
		return true;
	}

	/** Puts the ground at one height, and pays for the earth. */
	bool Level(double z)
	{
		double earth = 0;
		for (const Ground &g : this->ground) {
			double off = z - g.height;
			if (std::abs(off) > STATION_CUT) return this->Fail(g.p, off > 0 ? Text("The ground lies %.0f m too low here for a level platform.", off) : Text("The ground lies %.0f m too high here for a level platform.", -off));
			earth += EarthPrice(std::abs(off)) * g.metres;
		}
		this->plan.cost += std::llround(earth);
		return true;
	}

	/** Whether something else stands there. @param mine Tracks that belong to the plan. @param start Tracks may end here. */
	bool CheckFree(double z, const std::vector<uint32_t> &mine, const Vec2 *start, Vec2 way)
	{
		double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
		for (const Ground &g : this->ground) { x0 = std::min(x0, g.p.x); y0 = std::min(y0, g.p.y); x1 = std::max(x1, g.p.x); y1 = std::max(y1, g.p.y); }
		/* Squares of the ground lie at most 4 m apart, so a corner between them is 2.5 m away. */
		auto touches = [&](Vec2 p, double room) {
			if (p.x < x0 - room || p.y < y0 - room || p.x > x1 + room || p.y > y1 + room) return false;
			for (const Ground &g : this->ground) if ((g.p - p).Length() < room) return true;
			return false;
		};
		for (const House &h : this->place.houses) if (touches(h.p.XY(), h.kind == 3 ? 7.5 : 6)) return this->Fail(h.p.XY(), "A house is in the way. Choose another place, or remove the house first.");
		if (this->around) for (const Ground &g : this->ground) if (this->around->ForeignLand(g.p)) return this->Fail(g.p, "This land belongs to another company.");
		if (this->around) for (const Ground &g : this->ground) if (const char *what = this->around->InTheWay({g.p.x, g.p.y, g.height}, 2)) return this->Fail(g.p, std::string(what) + " is in the way. Choose another place.");
		for (auto &[id, s] : this->old.slabs) for (const Ground &g : this->ground) if (OnSlab(s, g.p, 1)) return this->Fail(g.p, "Another platform is in the way.");
		for (uint32_t id : this->place.net.Near(x0 - 12, y0 - 12, x1 + 12, y1 + 12)) {
			if (std::find(mine.begin(), mine.end(), id) != mine.end()) continue;
			const Edge &e = *this->place.net.GetEdge(id);
			double room = e.kind == Kind::Road ? RulesOf(e).side + 0.8 : e.kind == Kind::Canal ? RulesOf(e).side + 1 : 2.3;
			for (size_t i = 0; i < e.line.size(); i++) {
				if (e.bridge[i] && e.z[i] > z + 9) continue; // High above the roofs.
				if (start && (e.line[i] - *start).Dot(way) <= 0.5 && (e.line[i] - *start).Length() < 200) continue;
				if (touches(e.line[i], room)) return this->Fail(e.line[i], e.kind == Kind::Road ? "A road is in the way." : e.kind == Kind::Canal ? "A canal is in the way." : "Another track is in the way.");
			}
		}
		return true;
	}

	uint32_t AddBerth(StopKind kind, uint32_t edge, const Path &path, double from, double to, int side)
	{
		Berth b;
		b.id = this->now->next++; b.station = this->plan.station; b.kind = kind; b.edge = edge; b.from = from; b.to = to; b.side = int8_t(side);
		int parts = std::max(1, int(std::ceil((to - from) / 10)));
		for (int i = 0; i <= parts; i++) b.line.push_back(path.At(Lerp(from, to, double(i) / parts)));
		this->now->berths[b.id] = b;
		return b.id;
	}
	/** A platform to the left of a line, from @p off on. */
	Slab &AddSlab(const Path &path, double off, double width, double z, uint32_t left, uint32_t right)
	{
		Slab s;
		s.id = this->now->next++; s.station = this->plan.station; s.left = left; s.right = right; s.width = width; s.z = z + RAIL_TOP + PLATFORM_TOP;
		Path middle = Beside(path, off);
		s.line = middle.Points(std::max(2, int(std::ceil(middle.length / 2)) + 1));
		this->plan.cost += std::llround(middle.length * width) * PLATFORM_PRICE;
		return this->now->slabs[s.id] = s;
	}
	/** A building behind the first platform where there is room. */
	void AddHall(Slab &slab, const std::vector<uint32_t> &mine)
	{
		if (slab.Length() < 40 || (slab.left && slab.right)) return;
		for (auto &[id, s] : this->now->slabs) if (s.station == slab.station && s.hall >= 0) return;
		std::vector<Ground> before = std::move(this->ground);
		for (double part : {0.5, 0.35, 0.65}) {
			slab.hall = slab.Length() * part;
			Vec2 front = slab.HallFront(), along = front.Left(), middle = slab.HallAt().XY();
			this->ground.clear();
			bool good = true;
			const double base = slab.z - PLATFORM_TOP - RAIL_TOP - RulesOf(Kind::Track).drop;
			for (int i = -4; i <= 4; i++) for (int k = -1; k <= 2; k++) {
				Vec2 p = middle + along * (i * 3.2) + front * (k * 3.5);
				double h = this->place.Height(p);
				good &= h > 0.8 && !this->place.Wet(p) && std::abs(h - base) < STATION_CUT;
				this->ground.push_back({p, h, 0});
			}
			Builder probe{this->place, this->old, this->company, this->draft, this->area, this->around, {}, nullptr, this->ground};
			if (good && probe.CheckFree(base, mine, nullptr, {})) { this->ground = std::move(before); return; }
		}
		slab.hall = -1;
		this->ground = std::move(before);
	}

	/** Chooses the station for the new part, whose points are in plan.area. */
	bool FindStation()
	{
		auto far = [&](const Berth &b) { double d = 1e18; for (const Vec3 &p : this->plan.area) d = std::min(d, b.Distance(p.XY())); return d; };
		auto fits = [&](uint32_t station) {
			double wide = 0;
			for (auto &[id, b] : this->old.berths) if (b.station == station) for (Vec2 q : {b.line.front(), b.line.back()}) for (const Vec3 &p : this->plan.area) wide = std::max(wide, (p.XY() - q).Length());
			return wide <= STATION_SPREAD;
		};
		Vec2 here = this->plan.area.front().XY();
		uint32_t found = 0;
		if (this->draft.join != JOIN_NONE && this->draft.join != JOIN_NEAREST) {
			auto o = this->old.owners.find(this->draft.join);
			if (o == this->old.owners.end()) return this->Fail(here, "This station no longer exists.");
			if (o->second != this->company) return this->Fail(here, "That station belongs to another company.");
			if (!fits(this->draft.join)) return this->Fail(here, Text("Too far away: a station can be at most %.0f m long.", STATION_SPREAD));
			found = this->draft.join;
		} else if (this->draft.join == JOIN_NEAREST) {
			double best = JOIN_NEAR;
			for (auto &[id, b] : this->old.berths) {
				if (this->old.owners.at(b.station) != this->company || b.station == found) continue;
				if (double d = far(b); d < best && fits(b.station)) { best = d; found = b.station; }
			}
		}
		this->plan.fresh_station = found == 0;
		this->plan.station = found ? found : this->now->next_station++;
		if (!found) this->now->owners[this->plan.station] = this->company;
		return true;
	}

	bool Stop()
	{
		const Network &net = this->place.net;
		Vec2 a{this->draft.ax / 1000.0, this->draft.ay / 1000.0};
		Hit h = net.Nearest(a, 14, Kind::Road);
		if (h.edge == 0) return this->Fail(a, "Put a stop on a road.");
		const Edge &e = *net.GetEdge(h.edge);
		if (SpecOf(e.road).path) return this->Fail(a, "No vehicle comes on this path. Put the stop on a road.");
		if (e.owner && e.owner != this->company && !(this->around && this->around->stops_for_all)) return this->Fail(a, "This road belongs to another company.");
		double lo = std::max(e.cut_a, 2.0) + 3 + STOP_LENGTH / 2, hi = e.Length() - std::max(e.cut_b, 2.0) - 3 - STOP_LENGTH / 2;
		if (lo > hi) return this->Fail(a, "This piece of road is too short for a stop.");
		double s = std::clamp(h.s, lo, hi), from = s - STOP_LENGTH / 2, to = s + STOP_LENGTH / 2;
		Vec3 p = e.At(s);
		for (double at : {from, s, to}) if (e.On(at) != Bed::Ground) return this->Fail(p.XY(), "A stop on a bridge or in a tunnel is not possible.");
		this->plan.slope = std::abs(e.Slope(s));
		if (this->plan.slope > STOP_SLOPE) return this->Fail(p.XY(), Text("The road is too steep for a stop: %.1f%%, and at most %.1f%% is possible.", this->plan.slope * 100, STOP_SLOPE * 100));
		for (double c : e.crossings) if (c > from - 12 && c < to + 12) return this->Fail(p.XY(), "Too close to a level crossing.");
		if (this->around && this->around->streets) for (auto &[id, y] : this->around->streets->yards) if (y.edge == e.id && y.s > from - 9 && y.s < to + 9) return this->Fail(p.XY(), "Too close to a depot: waiting vehicles would stand before its gate.");
		std::vector<int> sides{1, -1};
		if (!this->draft.both_sides) sides = {this->draft.other_side ? -1 : 1};
		if (e.one_way && this->around && this->around->streets) {
			/* Nobody stops on the far side of a one-way road. */
			std::erase_if(sides, [&](int side) { return ((side == 1) == !this->around->streets->left_hand) != (e.one_way > 0); });
			if (sides.empty()) return this->Fail(p.XY(), "On a one-way road vehicles only stop on the other side.");
		}
		for (auto &[id, b] : this->old.berths) {
			if (b.edge != e.id || b.to < from - 4 || b.from > to + 4) continue;
			std::erase(sides, int(b.side));
		}
		if (sides.empty()) return this->Fail(p.XY(), "There is a stop here already.");
		for (double at : {from, s, to}) this->plan.area.push_back(e.At(at));
		if (!this->FindStation()) return false;
		for (int side : sides) { this->AddBerth(this->draft.kind, e.id, e.path, from, to, side); this->plan.cost += STOP_PRICE; }
		this->plan.length = STOP_LENGTH;
		return true;
	}

	/** A second entrance on the other side of the tracks. */
	bool Door()
	{
		const Vec2 mouse{this->draft.ax / 1000.0, this->draft.ay / 1000.0};
		const Slab *best = nullptr;
		double far = DOOR_FAR;
		for (auto &[id, s] : this->old.slabs) if (!s.bays && this->old.owners.at(s.station) == this->company) if (const double d = Far(s.line, mouse); d < far) { far = d; best = &s; }
		if (!best) return this->Fail(mouse, "There is no platform of yours near enough for an entrance here.");
		Slab s = *best;
		const double length = s.Length();
		double at = 0, close = 1e18;
		for (double d = std::min(4.0, length / 2); d <= std::max(length - 4, length / 2); d += 2) if (const double q = (s.At(d).XY() - mouse).Length(); q < close) { close = q; at = d; }
		const Vec2 left = s.Direction(at).Left(), from = s.At(at).XY();
		const double side = (mouse - from).Dot(left) >= 0 ? 1 : -1;
		if (s.door >= 0) return this->Fail(mouse, "This platform has a second entrance already. Remove the platform, or choose another one.");
		/* The first free place behind the last track. */
		std::string why = "There is no room for an entrance here.";
		for (double d = s.width / 2 + 4; d <= DOOR_FAR; d += 1) {
			const Vec2 p = from + left * (side * d);
			bool free = true, track = false;
			for (uint32_t id : this->place.net.Near(p.x - 14, p.y - 14, p.x + 14, p.y + 14)) {
				const Edge &e = *this->place.net.GetEdge(id);
				const double room = e.kind == Kind::Track ? 5 : RulesOf(e).side + 3.5;
				for (Vec2 q : e.line) if ((q - p).Length() < room) { free = false; track |= e.kind == Kind::Track; }
			}
			for (auto &[id, o] : this->old.slabs) if (OnSlab(o, p, 3)) { free = false; track = true; }
			if (track) continue;
			if (!free) { why = "A road is in the way."; continue; }
			for (const House &h : this->place.houses) if ((h.p.XY() - p).Length() < 9) { free = false; why = "A house is in the way."; }
			if (this->around) { if (this->around->ForeignLand(p)) { free = false; why = "This land belongs to another company."; } else if (const char *what = this->around->InTheWay({p.x, p.y, this->place.Height(p)}, 3.5)) { free = false; why = std::string(what) + " is in the way."; } }
			if (this->place.Wet(p)) { free = false; why = "There is water behind the tracks."; }
			else if (std::abs(this->place.Height(p) - s.z) > STATION_CUT) { free = false; why = "The land behind the tracks is much too high or too low."; }
			if (!free) break;
			/* Where the station building stands, or right beside the platform, everybody can walk in already. */
			if (d < s.width / 2 + 5) return this->Fail(p, "This side of the platform is open already.");
			for (auto &[id, o] : this->old.slabs) if (o.station == s.station && o.hall >= 0 && (o.HallAt().XY() - p).Dot(left * side) > -12) return this->Fail(p, "The station building is on this side already.");
			for (auto &[id, o] : this->old.slabs) if (o.station == s.station && o.door >= 0 && (o.DoorAt().XY() - p).Length() < 60) return this->Fail(p, "There is an entrance here already.");
			s.door = at; s.door_way = side * d;
			this->plan.cost += DOOR_PRICE + std::llround(d) * DOOR_METRE;
			this->plan.station = s.station;
			this->plan.length = d;
			for (Vec2 q : s.line) this->plan.area.push_back({q.x + left.x * side * d, q.y + left.y * side * d, s.z});
			this->plan.reach = ReachOf(StopKind::Rail);
			this->now->slabs[s.id] = s;
			return true;
		}
		return this->Fail(mouse, why);
	}

	/** A landing for helicopters on the headquarters. */
	bool Roof()
	{
		const Vec2 mouse{this->draft.ax / 1000.0, this->draft.ay / 1000.0};
		const WorksSite *head = nullptr;
		if (this->around) for (const SitePtr &s : this->around->heads) if (s->id == this->company) head = s.get();
		if (!head) return this->Fail(mouse, "Build a headquarters first. Helicopters can land on its roof.");
		const Vec2 p = head->Middle(), along{Cos(head->turn), Sin(head->turn)};
		if ((mouse - p).Length() > 60) return this->Fail(mouse, "Helicopters can only land on the roof of your own headquarters.");
		if (this->around->year < FieldOf(5).from) return this->Fail(mouse, Text("The first helicopters come in %d.", FieldOf(5).from));
		for (auto &[id, s] : this->old.slabs) if (s.roof == this->company) return this->Fail(mouse, "There is a landing on this roof already.");
		const double z = head->parts.front().p.z + ROOF_TOP;
		this->plan.area.push_back({p.x, p.y, z});
		if (!this->FindStation()) return false;
		Slab s;
		s.id = this->now->next++; s.station = this->plan.station; s.width = 2 * ROOF_HALF; s.z = z; s.bays = 1; s.roof = this->company;
		for (int i = -int(ROOF_HALF); i <= int(ROOF_HALF); i += 2) s.line.push_back(p + along * double(i));
		Berth b;
		b.id = this->now->next++; b.station = s.station; b.kind = StopKind::Air; b.to = AIR_REACH / 2; b.yard = s.id;
		b.line = {p, p + along * 10};
		this->now->berths[b.id] = b;
		this->now->slabs[s.id] = s;
		this->plan.reach = b.to;
		this->plan.cost += ROOF_PRICE;
		return true;
	}

	/** A dock at the shore: a yard on land and a deck on piles. */
	bool Dock()
	{
		const int size = this->draft.bays;
		const Vec2 mouse{this->draft.ax / 1000.0, this->draft.ay / 1000.0}, pull = Vec2{this->draft.dx / 1000.0, this->draft.dy / 1000.0} - mouse;
		if (size < 1 || size > DOCKS) return this->Fail(mouse, "Choose how large the dock will be.");
		const DockSpec &spec = DockOf(size);
		if (this->around && this->around->year < spec.from) return this->Fail(mouse, Text("Cranes like these are made from %d on.", spec.from));
		const Quay q = FindQuay(this->place, mouse, this->draft.has_dir ? pull : Vec2{}, spec.length, spec.yard, spec.depth);
		if (!q.ok) return this->Fail(mouse, q.problem);
		const Vec2 along = q.out.Left() * -1, middle = (q.back + q.front) * 0.5; // So that Left() of the line is towards the water.
		for (double part : {-0.5, 0.0, 0.5}) if (LeafWithin(this->place.net, q.front + along * (spec.length * part), LEAF_DOCK)) return this->Fail(mouse, "This is too close to a bridge that opens for ships. They need room to wait before it.");
		const double deep = (q.front - q.back).Length(), z = q.level + DOCK_TOP;
		Vec2 where;
		if (std::string why = Blocked(this->place, this->around, q.back, q.out, spec.length, deep + 45, where); !why.empty()) return this->Fail(where, why);
		if (std::max({std::abs(q.front.x), std::abs(q.back.x)}) > this->area.x1 - 45 || std::max(std::abs(q.front.y), std::abs(q.back.y)) > this->area.y1 - 45) return this->Fail(mouse, "This is too close to the edge of the map.");
		/* The part on land is levelled. */
		const Path back = Path::Straight(q.back - along * (spec.length / 2), q.back + along * (spec.length / 2));
		this->Cover(back, 0, q.shore);
		this->Fell(back, 0, q.shore);
		for (Ground &g : this->ground) g.height = this->place.Height(g.p);
		if (!this->Level(z)) return false;
		for (double d : {0.0, deep}) for (double s : {0.0, 0.5, 1.0}) { const Vec2 p = back.At(spec.length * s) + q.out * d; this->plan.area.push_back({p.x, p.y, z}); }
		if (!this->FindStation()) return false;
		Slab s;
		s.id = this->now->next++; s.station = this->plan.station; s.width = deep; s.z = z; s.bays = 1; s.dock = uint8_t(size); s.shore = q.shore;
		const int parts = int(spec.length / 2);
		for (int i = 0; i <= parts; i++) s.line.push_back(middle + along * (spec.length * (double(i) / parts - 0.5)));
		Berth b;
		b.id = this->now->next++; b.station = this->plan.station; b.kind = StopKind::Dock; b.to = spec.length; b.side = 1; b.yard = s.id;
		for (int i = 0; i <= 4; i++) b.line.push_back(q.front + along * (spec.length * (i / 4.0 - 0.5)));
		this->now->berths[b.id] = b;
		this->now->slabs[s.id] = s;
		this->plan.pads = PadsOf(s);
		this->plan.length = spec.length; this->plan.depth = q.depth; this->plan.reach = spec.reach;
		this->plan.cost += spec.price;
		return true;
	}

	/** An airport, or the change of one. */
	bool AirPlace()
	{
		const Vec2 mouse{this->draft.ax / 1000.0, this->draft.ay / 1000.0}, pull = Vec2{this->draft.dx / 1000.0, this->draft.dy / 1000.0} - mouse;
		FieldWish wish{mouse, this->draft.has_dir && pull.Length() > 1 ? pull.Unit() : Vec2{1, 0}, this->draft.field, this->draft.other_side};
		wish.field.size = this->draft.bays;
		const Slab *old = nullptr;
		if (this->draft.along) {
			for (auto &[id, s] : this->old.slabs) if (s.field.size && OnSlab(s, mouse, 3)) old = &s;
			if (!old) return this->Fail(mouse, "There is no airport here.");
			if (this->old.owners.at(old->station) != this->company) return this->Fail(mouse, "This airport belongs to another company.");
		}
		FieldGround g = GroundFor(this->place, this->around, wish, old);
		if (!g.problem.empty()) return this->Fail(g.where, g.problem);
		if (std::string why = TooLoud(this->place, this->old, g.slab, old ? old->id : 0); !why.empty()) return this->Fail(mouse, why);
		for (const Berth &b : g.stands) for (Vec2 p : b.line) this->plan.area.push_back({p.x, p.y, g.slab.z});
		if (old) { this->plan.station = old->station; g.slab.id = old->id; }
		else { if (!this->FindStation()) return false; g.slab.id = this->now->next++; }
		g.slab.station = this->plan.station;
		for (Berth &b : g.stands) {
			b.station = this->plan.station; b.yard = g.slab.id;
			for (auto &[id, o] : this->old.berths) if (old && o.yard == old->id && o.bay == b.bay) b.id = id;
			if (!b.id) b.id = this->now->next++;
			this->now->berths[b.id] = b;
		}
		this->now->slabs[g.slab.id] = g.slab;
		this->plan.pads = PadsOf(g.slab);
		this->plan.length = g.slab.field.length; this->plan.reach = FieldOf(g.slab.field.size).reach;
		this->plan.felling = {g.slab.line}; this->plan.clear = g.slab.width / 2 + 3;
		this->plan.cost += g.cost;
		return true;
	}

	/** A building over the bays of a yard that exists. Vehicles go on meanwhile. */
	bool Cover()
	{
		const Vec2 mouse{this->draft.ax / 1000.0, this->draft.ay / 1000.0};
		for (auto &[id, s] : this->old.slabs) {
			if (s.bays < 2 || s.dock || s.rig || s.roof || s.field.size || this->old.owners.at(s.station) != this->company || !OnBays(s, mouse, 4)) continue;
			if (s.cover) return this->Fail(mouse, "There is a building over these bays already.");
			this->now->slabs.at(id).cover = 1;
			this->plan.cost += BAYS_HALL + BAY_HALL * s.bays;
			this->plan.station = s.station;
			for (Vec2 p : s.line) this->plan.area.push_back({p.x, p.y, s.z});
			return true;
		}
		return this->Fail(mouse, "There is no yard with bays of yours here.");
	}

	/** A yard with bays beside the road. */
	bool Bays()
	{
		const int count = this->draft.bays;
		const Vec2 mouse{this->draft.ax / 1000.0, this->draft.ay / 1000.0};
		if (count != 1 && (count < BAYS_LEAST || count > BAYS_MOST)) return this->Fail(mouse, Text("A yard has %d to %d bays.", BAYS_LEAST, BAYS_MOST));
		const Hit h = this->place.net.Nearest(mouse, 30, Kind::Road);
		if (h.edge == 0) return this->Fail(mouse, "Put a yard beside a road.");
		const Edge &e = *this->place.net.GetEdge(h.edge);
		const RoadSpec &spec = SpecOf(e.road);
		if (e.owner && e.owner != this->company && !(this->around && this->around->stops_for_all)) return this->Fail(mouse, "This road belongs to another company.");
		if (e.road == RoadKind::Highway) return this->Fail(mouse, "Nothing can drive out on to a highway. Choose another road.");
		if (spec.path) return this->Fail(mouse, "No vehicle comes on this path. Choose a road.");
		const bool rails = this->draft.rails || !spec.cars;
		if (rails && !e.tram && spec.cars) return this->Fail(mouse, "A yard for trams needs a road with rails.");
		if (count == 1 && (rails || this->draft.cover)) return this->Fail(mouse, rails ? "Trams can't leave their rails: they need a yard with at least two bays." : "This needs a yard with at least two bays.");
		const double length = BaysLong(count, rails), lo = std::max(e.cut_a, 2.0) + 3, hi = e.Length() - std::max(e.cut_b, 2.0) - 3 - length;
		if (lo > hi) return this->Fail(mouse, count == 1 ? Text("This piece of road is too short for a bay beside it: it needs %.0f m without a crossing.", length + 6) : Text("This piece of road is too short for %d bays: it needs %.0f m without a crossing.", count, length + 6));
		const double from = std::clamp(h.s - length / 2, lo, hi), to = from + length;
		const Vec2 a = e.path.At(from), b = e.path.At(to), along = (b - a).Unit(), middle = e.path.At((from + to) / 2);
		const int side = e.path.Direction(h.s).Cross(mouse - e.path.At(h.s)) >= 0 ? 1 : -1;
		if (e.one_way && this->around && this->around->streets && ((side == 1) == !this->around->streets->left_hand) != (e.one_way > 0)) return this->Fail(mouse, "On a one-way road vehicles only reach the other side. Choose that side.");
		double low = 1e9, high = -1e9;
		for (double s = from; s < to + 2; s += 2) {
			const double at = std::min(s, to);
			low = std::min(low, e.Z(at)); high = std::max(high, e.Z(at));
			if (count == 1 && e.On(at) != Bed::Ground) return this->Fail(e.path.At(at), "There is no room for a bay beside a bridge or in a tunnel.");
			if (e.On(at) != Bed::Ground) return this->Fail(e.path.At(at), "A yard on a bridge or in a tunnel is not possible.");
			if (std::abs((e.path.At(at) - a).Cross(along)) > BAYS_BEND) return this->Fail(e.path.At(at), "The road bends too much here. A yard needs a straight one.");
		}
		if (high - low > BAYS_FALL) return this->Fail(middle, "The road is too steep here for a yard.");
		for (double c : e.crossings) if (c > from - 12 && c < to + 12) return this->Fail(e.path.At(c), "Too close to a level crossing.");
		for (auto &[id, o] : this->old.berths) if (o.edge == e.id && o.side == side && o.to > from - 4 && o.from < to + 4) return this->Fail(o.line.front(), "There is a stop where vehicles would drive in or out.");
		const double z = (low + high) / 2, near = side * (spec.half + spec.side), deep = near + side * (count == 1 ? LAY_WIDE : ShapeOf(rails).Deep());
		const Path ground = Path::Straight(a + along * 3, b - along * 3);
		this->Cover(ground, std::min(near, deep), std::max(near, deep));
		this->Fell(ground, std::min(near, deep), std::max(near, deep));
		if (!this->ReadGround() || !this->CheckFree(z, {e.id}, nullptr, {}) || !this->Level(z)) return false;
		for (double d : {near, deep}) for (double s : {0.0, 0.5, 1.0}) { const Vec2 p = ground.At(ground.length * s) + along.Left() * d; this->plan.area.push_back({p.x, p.y, z}); }
		if (!this->FindStation()) return false;
		Slab &yard = AddBays(*this->now, this->plan.station, this->draft.kind, e, from, count, side, z, rails);
		if (this->draft.cover) { yard.cover = 1; this->plan.cost += BAYS_HALL + BAY_HALL * count; }
		this->plan.pads = PadsOf(yard);
		this->plan.length = length;
		this->plan.cost += count == 1 ? LAY_PRICE : BAYS_PRICE + (BAY_PRICE + (rails ? TRAM_BAY_RAILS : 0)) * count;
		return true;
	}

	bool CheckLength(Vec2 p)
	{
		if (this->plan.length < PLATFORM_LEAST) return this->Fail(p, Text("Too short. A platform is at least %.0f m long.", PLATFORM_LEAST));
		if (this->plan.length > PLATFORM_MOST + 0.01) return this->Fail(p, Text("Too long. A platform is at most %.0f m long.", PLATFORM_MOST));
		this->plan.wagons = int((this->plan.length + 0.01) / 20);
		return true;
	}
	bool CheckRadius(Vec2 p, double radius)
	{
		if (radius < PLATFORM_RADIUS - 0.01) return this->Fail(p, Text("This bend is too tight for a platform: %.0f m. It needs at least %.0f m.", radius, PLATFORM_RADIUS));
		return true;
	}

	/** New tracks with platforms between them. */
	bool NewTracks()
	{
		const Network &net = this->place.net;
		const Rules &rules = RulesOf(Kind::Track);
		Vec2 a{this->draft.ax / 1000.0, this->draft.ay / 1000.0}, b{this->draft.bx / 1000.0, this->draft.by / 1000.0};
		int tracks = std::clamp<int>(this->draft.tracks, 1, 12);
		Snap snap = FindSnap(net, Kind::Track, a);
		Path path;
		if (snap.type == Snap::AtNode && net.GetNode(snap.id)->edges.size() == 1) {
			const Edge &e = *net.GetEdge(net.GetNode(snap.id)->edges[0]);
			if (e.owner && e.owner != this->company) return this->Fail(a, "This track belongs to another company.");
			Vec2 way = e.Away(snap.id) * -1;
			a = snap.p.XY();
			double ahead = (b - a).Dot(way);
			if (ahead > 0 && std::abs(way.Cross(b - a)) < 0.03 * (b - a).Length()) b = a + way * ahead;
			if (ahead <= 0) return this->Fail(b, "The track cannot turn back here. Draw the platform further on.");
			if (std::abs(e.Slope(e.a == snap.id ? 0 : e.Length() - 0.01)) > 0.012) return this->Fail(a, "The track still climbs here. A platform needs a level track before it.");
			path = Path::Bend(a, way, b);
		} else {
			snap = {};
			Vec2 pull = Vec2{this->draft.dx / 1000.0, this->draft.dy / 1000.0} - a;
			path = this->draft.has_dir && pull.Length() > 1 && (b - a).Length() > 1 ? Path::Bend(a, pull.Unit(), b) : Path::Straight(a, b);
		}
		if (path.arcs.empty()) return this->Fail(b, "Too short.");
		this->plan.length = path.length;
		if (!this->CheckLength(b)) return false;

		/* Places of the tracks and platforms, all to one side of the first track. */
		const double edge = PlatformEdge(PLATFORM_RADIUS), sign = this->draft.other_side ? -1 : 1;
		std::vector<double> track_off;
		struct Between { double off, width; int one, two; };
		std::vector<Between> between;
		double off = 0;
		for (int i = 0; i < tracks; i++) {
			track_off.push_back(off * sign);
			if (i % 2 == 0) {
				bool last = i + 1 == tracks;
				double width = last ? SLAB_ONE : SLAB_TWO;
				between.push_back({(off + edge + width / 2) * sign, width, i, last ? -1 : i + 1});
				off += edge * 2 + width;
			} else off += 4.6;
		}
		double lo = 0, hi = 0;
		for (double t : track_off) { lo = std::min(lo, t - 2.2); hi = std::max(hi, t + 2.2); }
		for (const Between &g : between) { lo = std::min(lo, g.off - g.width / 2); hi = std::max(hi, g.off + g.width / 2); }
		double tight = 1e9;
		for (const Arc &arc : path.arcs) for (double o : track_off) if (std::abs(arc.curve) > 1e-9) tight = std::min(tight, std::abs(1 / arc.curve - o) * (1 / arc.curve * (1 / arc.curve - o) > 0 ? 1 : -1));
		if (!this->CheckRadius(path.At(path.length / 2), tight)) return false;

		this->Cover(path, lo, hi);
		this->Fell(path, lo, hi);
		if (!this->ReadGround() || !this->CheckSlope()) return false;
		double z = snap.type ? snap.p.z : 0;
		if (!snap.type) {
			double low = 1e9, high = -1e9;
			for (const Ground &g : this->ground) { low = std::min(low, g.height); high = std::max(high, g.height); }
			/* As for tracks: some metres above the water, so that a flood does not reach it. Rivers in hills have heights of their own. */
			double water = 0;
			if (this->place.map) for (const Ground &g : this->ground) water = std::max(water, this->place.land ? this->place.land->Water(g.p.x, g.p.y, g.height) : this->place.map->Water(g.p.x, g.p.y, g.height));
			z = std::max((low + high) / 2 + rules.drop, water + rules.water);
		}
		Vec2 start = path.At(0), way = path.Direction(0);
		if (!this->CheckFree(z, {}, &start, way) || !this->Level(z - rules.drop)) return false;

		for (int i = 0; i <= int(path.length / 10); i++) for (double o : {track_off.front(), track_off.back()}) { double s = std::min(i * 10.0, path.length); Vec2 p = path.At(s) + path.Direction(s).Left() * o; this->plan.area.push_back({p.x, p.y, z}); }
		if (!this->FindStation()) return false;
		this->plan.after = std::make_shared<Network>(net);
		std::vector<uint32_t> berths;
		for (size_t i = 0; i < track_off.size(); i++) {
			Path line = Beside(path, track_off[i]);
			Vec2 p = line.At(0), q = line.At(line.length);
			uint32_t from = i == 0 && snap.type ? snap.id : this->plan.after->AddNode({p.x, p.y, z}), to = this->plan.after->AddNode({q.x, q.y, z});
			int count = std::max(3, int(std::ceil(line.length / 2)) + 1);
			uint32_t id = this->plan.after->AddEdge(Kind::Track, from, to, line, std::vector<double>(count, z), std::vector<uint8_t>(count, 0), this->company);
			this->plan.fresh.push_back(id);
			this->plan.cost += std::llround(line.length) * rules.price;
			berths.push_back(this->AddBerth(StopKind::Rail, id, line, 0, line.length, 0));
		}
		std::vector<uint32_t> made;
		for (const Between &g : between) {
			uint32_t one = berths[g.one], two = g.two < 0 ? 0 : berths[g.two];
			made.push_back(this->AddSlab(path, g.off, g.width, z, sign > 0 ? two : one, sign > 0 ? one : two).id);
		}
		for (uint32_t id : made) {
			Slab &slab = this->now->slabs.at(id);
			if (made.size() > 1 && slab.Length() >= 50) slab.stairs = slab.Length() * 0.62;
			this->AddHall(slab, {});
		}
		for (uint32_t id : made) for (Corridor &c : PadsOf(this->now->slabs.at(id))) this->plan.pads.push_back(std::move(c));
		return true;
	}

	/** A platform beside a track that exists. The track becomes level there. */
	bool Along()
	{
		const Network &net = this->place.net;
		const Rules &rules = RulesOf(Kind::Track);
		Vec2 a{this->draft.ax / 1000.0, this->draft.ay / 1000.0}, b{this->draft.bx / 1000.0, this->draft.by / 1000.0};
		Hit ha = net.Nearest(a, 15, Kind::Track), hb = net.Nearest(b, 15, Kind::Track);
		if (ha.edge == 0) return this->Fail(a, "Begin beside a track.");
		if (hb.edge != ha.edge) return this->Fail(b, "Stay beside one track, without switches.");
		const Edge &e = *net.GetEdge(ha.edge);
		if (e.owner && e.owner != this->company) return this->Fail(a, "This track belongs to another company.");
		double from = std::min(ha.s, hb.s), to = std::max(ha.s, hb.s);
		Vec2 middle = e.path.At((from + to) / 2);
		this->plan.length = to - from;
		if (!this->CheckLength(middle)) return false;
		Path path = e.path.Part(from, to);
		if (!this->CheckRadius(middle, path.SmallestRadius())) return false;
		for (double s : e.crossings) if (s > from - 8 && s < to + 8) return this->Fail(e.path.At(s), "A level crossing is in the way.");
		for (double s = from; s <= to; s += 2) if (e.On(s) != Bed::Ground) return this->Fail(e.path.At(s), "A platform on a bridge or in a tunnel is not possible.");
		for (uint32_t id : net.Near(middle.x - 300, middle.y - 300, middle.x + 300, middle.y + 300)) if (const Edge &r = *net.GetEdge(id); r.kind == Kind::Road) {
			/* The road keeps no list on the track, so look where it crosses. */
			for (double s : r.crossings) if (Hit h = net.Nearest(r.path.At(s), 1, Kind::Track); h.edge == e.id && h.s > from - 8 && h.s < to + 8) return this->Fail(r.path.At(s), "A level crossing is in the way.");
		}
		const Berth *shared = nullptr;
		for (auto &[id, o] : this->old.berths) {
			if (o.edge != e.id || o.to < from + 0.5 || o.from > to - 0.5) continue;
			if (this->old.owners.at(o.station) != this->company) return this->Fail(middle, "This platform belongs to another company.");
			if (o.from > from + 1 || o.to < to - 1) return this->Fail(middle, "There is a platform beside a part of this already. Stay beside that one, or beside another part.");
			shared = &o;
		}

		/* New heights: level beside the platform, and the rest of the track as it was as far as possible. */
		const double step = e.Spacing();
		const int last = int(e.z.size()) - 1, i0 = std::max(0, int(from / step)), i1 = std::min(last, int(std::ceil(to / step)));
		double z = 0, low = 1e9, high = -1e9;
		for (int i = i0; i <= i1; i++) { low = std::min(low, e.z[i]); high = std::max(high, e.z[i]); }
		this->plan.slope = (high - low) / this->plan.length;
		z = (low + high) / 2;
		if (i0 == 0) z = e.z[0];
		if (i1 == last) z = e.z[last];
		if (shared) z = e.Z((from + to) / 2);
		std::vector<double> heights = e.z;
		if (high - low > 0.01) {
			ProfileWish wish;
			wish.spacing = step; wish.ground = e.z; wish.limit = rules.grade; wish.soft = rules.soft;
			wish.fixed[0] = e.z[0]; wish.fixed[last] = e.z[last];
			wish.has_start = i0 > 0; wish.has_end = i1 < last;
			wish.start = e.Slope(0); wish.end = e.Slope(e.Length() - 0.01);
			for (int i = 1; i < last; i++) if (e.bridge[i]) wish.fixed[i] = e.z[i];
			for (uint32_t id : net.Near(middle.x - e.Length(), middle.y - e.Length(), middle.x + e.Length(), middle.y + e.Length())) if (const Edge &r = *net.GetEdge(id); r.kind == Kind::Road) {
				for (double s : r.crossings) if (Hit h = net.Nearest(r.path.At(s), 1, Kind::Track); h.edge == e.id) for (int i = std::max(1, int(h.s / step) - 2); i <= std::min(last - 1, int(h.s / step) + 3); i++) wish.fixed[i] = e.z[i];
			}
			/* Where it crosses another track at the same height or shares its bed beside a switch, both stay as they are. The same below and on top of a bridge. */
			std::vector<std::pair<int, double>> beside; // Other tracks on the same bed.
			for (int i = 1; i < last; i++) for (uint32_t id : net.Near(e.line[i].x - 12, e.line[i].y - 12, e.line[i].x + 12, e.line[i].y + 12)) {
				const Edge &o = *net.GetEdge(id);
				if (id == e.id) continue;
				const Hit h = NearestOf(o, e.line[i]);
				const double up = o.Z(h.s) - e.z[i];
				if (h.distance > rules.side + RulesOf(o).side || std::abs(up) > 14) continue;
				if (std::abs(up) > 3 || h.distance < 3.5) wish.fixed[i] = e.z[i]; else if (o.kind == Kind::Track) beside.push_back({i, o.Z(h.s)});
			}
			for (auto &[id, o] : this->old.berths) if (o.edge == e.id) for (int i = int(o.from / step); i <= std::min(last, int(std::ceil(o.to / step))); i++) wish.fixed[i] = e.z[i];
			for (int i = i0; i <= i1; i++) { if (auto f = wish.fixed.find(i); f != wish.fixed.end() && i > 0 && i < last && std::abs(f->second - z) > 0.3 && !shared) return this->Fail(e.line[i], "Another track or a bridge is here, so this one cannot become level."); wish.fixed[i] = z; }
			if ((i0 == 0 || i1 == last) && (std::abs(e.z[0] - (i0 == 0 ? z : e.z[0])) > 0.01 || std::abs(e.z[last] - (i1 == last ? z : e.z[last])) > 0.01)) return this->Fail(middle, "The whole track climbs here, so it cannot become level.");
			heights = Profile(wish);
			for (int i = 0; i < last; i++) if (std::abs(heights[i + 1] - heights[i]) / step > rules.grade * 1.04) return this->Fail(e.line[i], "The track is too steep here for a level platform. Leave more room to climb before and after it.");
			for (auto [i, other] : beside) if (std::abs(heights[i] - other) > std::max(1.0, std::abs(e.z[i] - other) + 0.3)) return this->Fail(e.line[i], "The track beside this one is not level here. Build the platform where both are level.");
		}

		const double edge = PlatformEdge(PLATFORM_RADIUS), side = this->draft.other_side ? -1 : 1, off = side * (edge + SLAB_ONE / 2);
		this->Cover(path, std::min(side * edge, side * (edge + SLAB_ONE)), std::max(side * edge, side * (edge + SLAB_ONE)));
		this->Fell(path, side > 0 ? edge : -edge - SLAB_ONE, side > 0 ? edge + SLAB_ONE : -edge);
		if (!this->ReadGround() || !this->CheckFree(z, {e.id}, nullptr, {}) || !this->Level(z - rules.drop)) return false;
		for (int i = 0; i <= int(path.length / 10) + 1; i++) { Vec2 p = path.At(std::min(i * 10.0, path.length)); this->plan.area.push_back({p.x, p.y, z}); }
		uint32_t berth;
		if (shared) { this->plan.station = shared->station; berth = shared->id; }
		else {
			if (!this->FindStation()) return false;
			berth = this->AddBerth(StopKind::Rail, e.id, e.path, from, to, 0);
		}
		if (heights != e.z) {
			this->plan.after = std::make_shared<Network>(net);
			auto changed = std::make_shared<Edge>(e);
			double earth = 0;
			for (int i = 0; i <= last; i++) earth += EarthPrice(std::abs(heights[i] - e.z[i])) * step * 2 * rules.flat;
			changed->z = std::move(heights);
			this->plan.after->Replace(changed);
			this->plan.fresh.push_back(e.id);
			this->plan.cost += std::llround(earth);
		}
		Slab &slab = this->AddSlab(path, off, SLAB_ONE, z, side > 0 ? 0 : berth, side > 0 ? berth : 0);
		this->AddHall(slab, {e.id});
		this->plan.pads = PadsOf(slab);
		return true;
	}

	StationPlan Run()
	{
		this->now = std::make_shared<Layout>(this->old);
		this->plan.style = this->draft.style;
		this->plan.reach = ReachOf(this->draft.kind);
		bool ok = this->draft.door ? this->Door() : this->draft.roof ? this->Roof() : this->draft.kind == StopKind::Air ? this->AirPlace() : this->draft.kind == StopKind::Dock ? this->Dock() : this->draft.kind != StopKind::Rail ? this->draft.cover && !this->draft.bays ? this->Cover() : this->draft.bays ? this->Bays() : this->Stop() : this->draft.along ? this->Along() : this->NewTracks();
		this->plan.ok = ok && this->plan.problem.empty();
		const StyleSpec &style = SpecOf(this->draft.style);
		if (this->plan.ok && !style.Free() && !this->draft.door && !this->draft.roof) {
			std::string no;
			const bool rail = this->draft.kind == StopKind::Rail;
			if (!(style.stops >> int(this->draft.kind) & 1)) no = "is not made for this.";
			else if (rail && (this->draft.tracks < style.least_tracks || this->draft.tracks > style.most_tracks)) no = Text(style.least_tracks == style.most_tracks ? "has %d tracks." : "has %d to %d tracks.", int(style.least_tracks), int(style.most_tracks));
			else if (rail && this->plan.length < style.least - 0.01) no = Text("needs platforms of at least %d m.", int(style.least));
			else if (rail && style.most && this->plan.length > style.most + 0.01) no = Text("has platforms of at most %d m.", int(style.most));
			if (!no.empty()) { this->plan.ok = false; this->plan.problem = std::string(style.name) + " " + no; }
		}
		if (this->plan.ok && this->around) {
			/* Marsh, rock and fields cost more than grass. */
			double extra = 0;
			for (const Ground &g : this->ground) extra += g.metres * (GroundCost(this->around->map->GroundAt(g.p.x, g.p.y, g.height)) - 1);
			this->plan.cost += std::llround(extra * PLATFORM_PRICE / 2);
			for (const std::vector<Vec2> &line : this->plan.felling) this->plan.trees += this->around->woods->CountAlong(line, this->plan.clear);
			this->plan.cost += this->plan.trees * TREE_PRICE;
			this->plan.cost = this->plan.cost / 1000 * this->around->rate / 1000;
			this->plan.cost = this->plan.cost * style.price / 100;
		}
		if (this->plan.ok && this->plan.after && this->around && this->around->rails && !rv::FollowSplit(this->around->rails, *this->plan.after, {})) {
			this->plan.ok = false;
			this->plan.problem = "A depot stands at the end of this track. Choose another place.";
		}
		if (this->plan.ok) this->plan.layout = this->now;
		else { this->plan.after = nullptr; this->plan.fresh.clear(); this->plan.pads.clear(); this->plan.station = 0; }
		return std::move(this->plan);
	}
};

} // namespace

StationPlan PlanStation(const Place &place, const LayoutPtr &layout, uint8_t company, const StationDraft &draft, const Area &area, const Surroundings *around)
{
	return Builder{place, *layout, company, draft, area, around, {}, nullptr, {}}.Run();
}

LayoutPtr WithRoofs(const LayoutPtr &layout, const std::vector<std::pair<uint8_t, Vec2>> &heads)
{
	std::vector<uint32_t> gone;
	for (auto &[id, s] : layout->slabs) if (s.roof) {
		bool there = false;
		for (auto &[company, p] : heads) there |= company == s.roof && (p - (s.line.front() + s.line.back()) * 0.5).Length() < 1.5;
		if (!there) gone.push_back(id);
	}
	if (gone.empty()) return layout;
	auto now = std::make_shared<Layout>(*layout);
	for (uint32_t id : gone) {
		const uint32_t station = now->slabs.at(id).station;
		now->slabs.erase(id);
		std::erase_if(now->berths, [&](const auto &b) { return b.second.yard == id; });
		bool left = false;
		for (auto &[n, b] : now->berths) left |= b.station == station;
		if (!left) now->owners.erase(station);
	}
	return now;
}

StationPlan PlanRemoval(const LayoutPtr &layout, uint8_t company, Vec2 p, int64_t rate)
{
	StationPlan plan;
	plan.where = {p.x, p.y, 0};
	const uint32_t part = PartAt(*layout, p, 3);
	const auto on_slab = layout->slabs.find(part);
	const auto on_stop = layout->berths.find(part);
	const Slab *slab = on_slab == layout->slabs.end() ? nullptr : &on_slab->second;
	const Berth *stop = slab || on_stop == layout->berths.end() ? nullptr : &on_stop->second;
	if (!slab && !stop) { plan.problem = "There is no platform or stop here."; return plan; }
	plan.station = slab ? slab->station : stop->station;
	if (slab && slab->rig) { plan.problem = "This belongs to the oil rig."; return plan; }
	if (layout->owners.at(plan.station) != company) { plan.problem = "This belongs to another company."; return plan; }
	auto now = std::make_shared<Layout>(*layout);
	if (slab) {
		plan.cost = std::llround(slab->Length() * slab->width) * PLATFORM_PRICE / 10; // Taking it down costs a tenth.
		if (slab->bays) { plan.cost = slab->roof ? ROOF_PRICE / 10 : slab->field.size ? FieldPrice(slab->field) / 10 : slab->dock ? DockOf(slab->dock).price / 10 : slab->bays == 1 ? LAY_PRICE / 10 : (BAYS_PRICE + (BAY_PRICE + (slab->rails ? TRAM_BAY_RAILS : 0)) * slab->bays + (slab->cover ? BAYS_HALL + BAY_HALL * slab->bays : 0)) / 10; std::erase_if(now->berths, [&](auto &b) { return b.second.yard == part; }); }
		now->slabs.erase(slab->id);
		for (uint32_t berth : {slab->left, slab->right}) {
			bool used = berth == 0;
			for (auto &[id, s] : now->slabs) used |= s.left == berth || s.right == berth;
			if (!used) now->berths.erase(berth);
		}
	} else {
		plan.cost = STOP_PRICE / 10;
		now->berths.erase(stop->id);
	}
	plan.cost = plan.cost / 1000 * rate / 1000;
	bool left = false;
	for (auto &[id, b] : now->berths) left |= b.station == plan.station;
	if (!left) now->owners.erase(plan.station);
	plan.layout = now;
	plan.ok = true;
	return plan;
}

} // namespace rv
