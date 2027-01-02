// Riverfold: airports: their lanes, the ground and the air that they need, and their noise.
//
// Everybody goes around the same way, so nobody ever meets another nose to nose: down on the runway, out of it to the lane in front,
// back along that, a half circle to the row of stands, along the stands and into one. Then backwards out of it, on along the row,
// the other half circle, and the lane in front again, up to the start of the runway. With two runways one is for landing and one for
// starting, and those that have landed cross the other one.
#include "rv/airfield.h"
#include "rv/property.h"
#include "rv/bays.h"
#include "rv/harbour.h"
#include "rv/hinder.h"
#include "rv/network.h"
#include "rv/tuning.h"
#include <cstdio>

namespace rv {

using namespace tune;

template <class... T> static std::string Text(const char *format, T... values) { char out[256]; std::snprintf(out, sizeof out, format, values...); return out; }

const FieldSpec &FieldOf(int size)
{
	constexpr int64_t K = 100000; // A thousand, in cents.
	/* Name, years, largest wings and body, runway, lanes, stands, bends, row, stands, hangars, runways, longest, noise, price, reach, tower, earth. */
	static const FieldSpec all[FIELDS] = {
		{"Grass airstrip", 1919, 1968, 30, 24, 450, 30, 10, 36, 20, 180, 3, 6, 1, 2, 1, 600, 14, 90 * K, 420, 0},
		{"Town airport", 1932, 2005, 44, 48, 750, 36, 14, 54, 30, 295, 4, 7, 1, 2, 2, 1200, 45, 420 * K, 560, 18},
		{"City airport", 1948, 9999, 60, 66, 1150, 45, 18, 76, 45, 470, 5, 7, 1, 3, 2, 1750, 85, 1200 * K, 720, 30, 24},
		{"International airport", 1962, 9999, 60, 66, 1650, 50, 23, 76, 45, 545, 8, 12, 2, 4, 2, 2400, 130, 2600 * K, 900, 45, 28},
		{"Helicopter field", 1948, 9999, 24, 20, 0, 0, 10, 36, 16, 0, 1, 6, 0, 0, 0, 0, 8, 40 * K, 380, 0},
		{"Helicopter field with a hangar", 1950, 9999, 24, 20, 0, 0, 10, 36, 16, 60, 2, 8, 1, 2, 0, 0, 10, 110 * K, 380, 0},
		/* Since version 48, at the end, so that saves keep their numbers. */
		{"Commuter airport", 1966, 9999, 30, 28, 640, 26, 10, 36, 20, 190, 4, 8, 1, 2, 1, 900, 12, 230 * K, 480, 12},
		{"Intercontinental airport", 1988, 9999, 60, 66, 1800, 50, 23, 76, 45, 620, 14, 20, 3, 5, 2, 2600, 170, 4600 * K, 1050, 60, 30},
	};
	return all[std::clamp(size, 1, FIELDS) - 1];
}
bool Grows(int size, int into)
{
	if (into < 1 || into > FIELDS || (FieldOf(into).length > 0) != (FieldOf(size).length > 0)) return false;
	return FieldOf(size).length > 0 ? FieldOf(into).length > FieldOf(size).length : into > size;
}
bool Fits(const FieldSpec &f, double span, double body) { return span <= f.span + 1e-6 && body <= f.body + 1e-6; }

/* ---------------------------------------------------------------- Lanes */

namespace {

/** The places of everything, in the airport's own metres. */
struct Measures {
	double free, lane, row, stand, wall, back; ///< y: where the runway is free, the lane in front, the lane along the stands, the middle of an aircraft at its stand, the terminal, and its back.
	double second;                          ///< y of the second runway.
	double y0, y1, x0, x1;                  ///< The rectangle of ground.
};
Measures MeasuresOf(const Airport &field)
{
	const FieldSpec &f = FieldOf(field.size);
	Measures m;
	if (f.length > 0) {
		m.free = std::max(f.width, f.span) / 2 + CLEAR_AIR;
		m.lane = m.free + f.body + 3 + f.span / 2 + WING_AIR;
		m.row = m.lane + f.span + WING_AIR + 1;
	} else { m.free = m.lane = 0; m.row = f.span / 2; }
	m.stand = m.row + f.span / 2 + WING_AIR + f.body / 2;
	m.wall = m.stand + f.body / 2 + WALL_AIR;
	m.back = m.wall + (field.size == 1 || f.length <= 0 ? 8 : TERMINAL_DEEP);
	m.second = -(2 * m.free + f.body + 3);
	m.y0 = (f.length <= 0 ? 0 : field.runways > 1 ? m.second - f.width / 2 : -f.width / 2) - AIR_EDGE;
	m.y1 = m.back + AIR_EDGE;
	m.x0 = -AIR_EDGE;
	m.x1 = (f.length > 0 ? field.length : (field.hangars + field.stands) * f.pitch) + AIR_EDGE;
	return m;
}

struct Pen {
	std::vector<Vec2> line;
	Vec2 dir;
	explicit Pen(Vec2 from, Vec2 way) : line{from}, dir(way) {}
	Pen &Go(double metres) { if (metres > 0.01) this->line.push_back(this->line.back() + this->dir * metres); return *this; }
	/** A bend, positive to the left. */
	Pen &Bend(double radius, double turn)
	{
		const Vec2 in = this->dir.Left() * (turn > 0 ? 1.0 : -1.0), middle = this->line.back() + in * radius;
		const int parts = 12;
		for (int i = 1; i <= parts; i++) {
			const double a = turn * i / parts, c = Cos(a), s = Sin(a);
			const Vec2 r = in * -radius;
			this->line.push_back(middle + Vec2{r.x * c - r.y * s, r.x * s + r.y * c});
		}
		const double c = Cos(turn), s = Sin(turn);
		this->dir = {this->dir.x * c - this->dir.y * s, this->dir.x * s + this->dir.y * c};
		return *this;
	}
};

struct AirLanes {
	FieldPlan &plan;
	const FieldSpec &f;
	Measures m;
	std::vector<std::vector<Vec2>> lines;

	int Add(FieldPlan::Way way, std::vector<Vec2> line, std::vector<int> needs = {})
	{
		FieldPlan::Link l;
		l.way = way;
		l.needs = std::move(needs);
		this->plan.links.push_back(l);
		this->lines.push_back(std::move(line));
		return int(this->plan.links.size()) - 1;
	}

	void Draw()
	{
		using Way = FieldPlan::Way;
		const double left = PI / 2, right = -PI / 2, bend = f.bend, P = f.pitch, S = f.span, B = f.body, L = plan.field.length;
		const int H = plan.field.hangars, N = plan.field.stands, places = H + N;
		const double begin = (f.length > 0 ? f.row : f.hangars ? P * H : 0.0) - H * P; ///< x where the row of hangars and stands begins.
		auto entry = [&](int q) { return begin + (q + 0.5) * P - bend; };
		for (int q = 0; q < places; q++) plan.row.push_back(this->Add(Way::Row, Pen({entry(q), m.row}, {1, 0}).Go(P).line));
		for (int q = 0; q < places; q++) plan.slots.push_back(this->Add(Way::Slot, Pen({entry(q), m.row}, {1, 0}).Bend(bend, left).Go(m.stand - m.row - bend).line, {plan.row[size_t(q)]}));
		if (f.length <= 0) return;

		const double in = entry(0) - B / 2 - 5, out = entry(places - 1) + P, half = (m.row - m.lane) / 2, near = std::min(bend, S / 2 + WING_AIR), start = S / 2 + CLEAR_AIR, stay = S / 2 + 6;
		/* Ways out of the runways, where nothing else comes into the lane. */
		struct Meet { double from, to; }; // x: others stop before `from`, and `to` is where it has come in.
		const Meet back{out + half + stay, out};
		std::vector<Meet> meets;
		for (double part : {1.0, 0.72, 0.5}) {
			const double x = part == 1 ? L - stay - 1 : L * part;
			const Meet w{x + stay, x - near};
			bool free = x > in + near + B + stay && (w.to > back.from || w.from < back.to);
			for (const Meet &o : meets) free &= w.from < o.to;
			if (free) { meets.push_back(w); plan.exits.push_back(x); }
		}
		/* The lane in front, from the far end. */
		std::vector<double> stops{back.from, back.to, in, start + near};
		for (const Meet &w : meets) { stops.push_back(w.from); stops.push_back(w.to); }
		std::sort(stops.begin(), stops.end(), std::greater<>());
		auto meeting = [&](double a, double b) { for (const Meet &w : meets) if (a == w.from && b == w.to) return true; return a == back.from && b == back.to; };
		std::vector<double> ends; // x where each piece ends.
		std::vector<int> merge(meets.size(), -1);
		int merge_back = -1;
		for (size_t i = 0; i + 1 < stops.size(); i++) {
			const double a = stops[i], b = stops[i + 1];
			if (a > meets.front().from && a > back.from) continue;
			const int parts = meeting(a, b) ? 1 : std::max(1, int((a - b) / P));
			for (int k = 0; k < parts; k++) {
				const double from = a + (b - a) * k / parts, to = k + 1 == parts ? b : a + (b - a) * (k + 1) / parts;
				const int id = this->Add(Way::Outer, Pen({from, m.lane}, {-1, 0}).Go(from - to).line);
				plan.outer.push_back(id);
				ends.push_back(to);
				if (from <= out && to >= in) plan.links[size_t(id)].ring = true;
				for (size_t w = 0; w < meets.size(); w++) if (from == meets[w].from && to == meets[w].to) merge[w] = id;
				if (from == back.from && to == back.to) merge_back = id;
			}
		}
		auto after = [&](double x) { int n = 0; for (double e : ends) n += e >= x; return n; }; // The first piece behind this place.
		plan.leave = after(in); plan.back = after(back.to);
		plan.turn_in = this->Add(Way::Turn, Pen({in, m.lane}, {-1, 0}).Bend(half, right).Bend(half, right).Go(entry(0) - in).line, plan.leave < int(plan.outer.size()) ? std::vector<int>{plan.outer[size_t(plan.leave)]} : std::vector<int>{}); // Its wings pass behind whoever waits there for the runway.
		plan.turn_out = this->Add(Way::Turn, Pen({out, m.row}, {1, 0}).Bend(half, right).Bend(half, right).line, {merge_back});
		for (int id : {plan.turn_in, plan.turn_out}) plan.links[size_t(id)].ring = true;
		for (int id : plan.row) plan.links[size_t(id)].ring = true;

		const double turn = std::min(bend, m.free);
		plan.run.resize(size_t(plan.field.runways)); plan.clear.resize(size_t(plan.field.runways));
		for (size_t k = 0; k < meets.size(); k++) {
			const double x = plan.exits[k];
			for (int r = 0; r < plan.field.runways; r++) {
				const double y = r ? m.second : 0;
				plan.run[size_t(r)].push_back(this->Add(Way::Run, Pen({0, y}, {1, 0}).Go(x - turn).line, {-1 - r}));
				plan.clear[size_t(r)].push_back(this->Add(Way::Clear, Pen({x - turn, y}, {1, 0}).Bend(turn, left).Go(m.free - turn).line, {-1 - r}));
			}
			const int wait = this->Add(Way::Wait, Pen({x, m.free}, {0, 1}).Go(B + 3).line);
			plan.wait.push_back(wait);
			if (plan.field.runways > 1) {
				plan.before.push_back(this->Add(Way::Wait, Pen({x, m.second + m.free}, {0, 1}).Go(B + 3).line));
				plan.cross.push_back(this->Add(Way::Cross, Pen({x, -m.free}, {0, 1}).Go(2 * m.free).line, {-1, wait}));
			}
			plan.join.push_back(this->Add(Way::Join, Pen({x, m.free + B + 3}, {0, 1}).Go(m.lane - near - m.free - B - 3).Bend(near, left).line, {merge[k]}));
			plan.enters.push_back(after(meets[k].to));
		}
		plan.inbound = this->Add(Way::Inbound, Pen({start + near, m.lane}, {-1, 0}).Bend(near, left).Go(m.lane - near - m.free - B - 3).line);
		plan.hold = this->Add(Way::Hold, Pen({start, m.free + B + 3}, {0, -1}).Go(B + 3).line);
		plan.line_up = this->Add(Way::LineUp, Pen({start, m.free}, {0, -1}).Go(m.free - turn).Bend(turn, left).line, {-1});
		plan.take_off = this->Add(Way::TakeOff, Pen({start + turn, 0}, {1, 0}).Go(L - start - turn).line, {-1});
	}
};

} // namespace

struct Axes { Vec2 start, along, aside; };
static Axes AxesOf(const Slab &slab, const Measures &m)
{
	Axes x;
	x.along = (slab.line.back() - slab.line.front()).Unit();
	x.aside = x.along.Left() * (slab.field.mirror ? 1.0 : -1.0);
	x.start = slab.line.front() - x.along * m.x0 - x.aside * ((m.y0 + m.y1) / 2);
	return x;
}

FieldPtr PlanOf(const Slab &slab)
{
	const Airport &field = slab.field;
	const FieldSpec &f = FieldOf(field.size);
	if (field.size < 1 || field.size > FIELDS || field.stands < 1 || field.stands > f.most_stands || field.hangars > f.most_hangars || field.runways > f.most_runways || slab.line.size() < 2) return nullptr;
	if (f.length > 0 && (field.runways < 1 || field.length < f.length || field.length > f.most_length)) return nullptr;
	auto plan = std::make_shared<FieldPlan>();
	const Measures m = MeasuresOf(field);
	const Axes x = AxesOf(slab, m);
	plan->spec = f; plan->slab = slab.id; plan->field = field; plan->z = slab.z;
	plan->along = x.along; plan->aside = x.aside; plan->start = x.start;
	plan->height = -m.second; plan->wall = m.wall; plan->row_y = m.row; plan->lane_y = m.lane;
	AirLanes lanes{*plan, f, m, {}};
	lanes.Draw();
	const int links = int(plan->links.size());
	plan->blocks = links + std::max<int>(field.runways, 0);
	for (int i = 0; i < links; i++) {
		FieldPlan::Link &l = plan->links[size_t(i)];
		const std::vector<Vec2> &line = lanes.lines[size_t(i)];
		double sum = 0;
		for (size_t k = 0; k < line.size(); k++) { if (k) sum += (line[k] - line[k - 1]).Length(); l.marks.push_back(sum); l.line.push_back(plan->At(line[k].x, line[k].y)); }
		l.needs.insert(l.needs.begin(), i);
		for (int &n : l.needs) if (n < 0) n = links - 1 - n;
		plan->ring += l.ring;
	}
	return plan;
}

std::vector<int> FieldPlan::FromRunway(int runway, int exit, int slot) const
{
	const size_t k = size_t(exit), r = size_t(runway);
	std::vector<int> way{this->run[r][k], this->clear[r][k]};
	if (runway) { way.push_back(this->before[k]); way.push_back(this->cross[k]); }
	way.push_back(this->wait[k]); way.push_back(this->join[k]);
	for (int i = this->enters[k]; i < this->leave; i++) way.push_back(this->outer[size_t(i)]);
	way.push_back(this->turn_in);
	for (int q = 0; q < slot; q++) way.push_back(this->row[size_t(q)]);
	way.push_back(this->slots[size_t(slot)]);
	return way;
}
std::vector<int> FieldPlan::ToRunway(int slot) const
{
	std::vector<int> way(this->row.begin() + slot, this->row.end());
	way.push_back(this->turn_out);
	way.insert(way.end(), this->outer.begin() + this->back, this->outer.end());
	for (int id : {this->inbound, this->hold, this->line_up, this->take_off}) way.push_back(id);
	return way;
}
std::vector<int> FieldPlan::Between(int slot, int other) const
{
	std::vector<int> way;
	int q = slot;
	if (other <= slot) {
		if (this->turn_out < 0) return {};
		way.assign(this->row.begin() + slot, this->row.end());
		way.push_back(this->turn_out);
		for (int i = this->back; i < this->leave; i++) way.push_back(this->outer[size_t(i)]);
		way.push_back(this->turn_in);
		q = 0;
	}
	for (; q < other; q++) way.push_back(this->row[size_t(q)]);
	way.push_back(this->slots[size_t(other)]);
	return way;
}

Stand StandOf(const Berth &b) { return {b.line.front(), (b.line.back() - b.line.front()).Unit()}; }

/* ---------------------------------------------------------------- The ground */

int64_t FieldPrice(const Airport &field)
{
	const FieldSpec &f = FieldOf(field.size);
	const int64_t stand = f.price / 12, hangar = f.price / 6;
	return f.price + (field.stands - f.stands) * stand + (field.hangars - f.hangars) * hangar + std::llround(f.width) * ((field.runways > 0 ? field.runways * int64_t(field.length) - std::llround(f.length) : 0) * RUNWAY_PRICE);
}
int FieldUpkeep(const Airport &field) { return field.stands + 3 * field.hangars + field.runways * field.length / 100; }

/** The least height for an airport from which aircraft clear every hill before and behind its runways, and where the worst one is. */
static double AboveHills(const Place &place, const Airport &field, const Measures &m, Vec2 start, Vec2 along, Vec2 aside, Vec2 &where)
{
	double least = -1e9;
	for (int r = 0; r < field.runways; r++) for (int end = 0; end < 2; end++) {
		const double x = end ? field.length : 0, y = r ? m.second : 0, out = end ? 1 : -1;
		for (double d = 0; d <= FREE_FAR; d += 25) for (double w = -FREE_WIDE; w <= FREE_WIDE; w += FREE_WIDE / 2) {
			const double px = x + out * d, py = y + w;
			if (px > m.x0 && px < m.x1 && py > m.y0 && py < m.y1) continue; // This is dug off with the rest.
			const Vec2 p = start + along * px + aside * py;
			if (const double z = place.Height(p) - FREE_LOW - d * FREE_RISE; z > least) { least = z; where = p; }
		}
	}
	return least;
}

/** Whether what stands on the land leaves the air before and behind the runways free. */
static std::string AirBlocked(const Place &place, const Surroundings *around, const FieldPlan &plan, Vec2 &where)
{
	auto high = [&](Vec2 p, double off) { where = p; return Text("Something is %.0f m too high here for aircraft that come down or go up.", std::ceil(off)); };
	for (int r = 0; r < plan.field.runways; r++) for (int end = 0; end < 2; end++) {
		const Vec2 from = plan.At(end ? plan.field.length : 0, r ? -plan.height : 0), out = plan.along * (end ? 1.0 : -1.0), side = out.Left();
		auto above = [&](Vec2 p, double top) { const Vec2 to = p - from; const double d = to.Dot(out); return d < -20 || d > FREE_FAR || std::abs(to.Dot(side)) > FREE_WIDE + 10 ? -1.0 : top - plan.z - FREE_LOW - std::max(0.0, d) * FREE_RISE; };
		const Vec2 far = from + out * FREE_FAR;
		const Vec2 low{std::min(from.x, far.x) - 60, std::min(from.y, far.y) - 60}, most{std::max(from.x, far.x) + 60, std::max(from.y, far.y) + 60};
		if (place.buildings) for (const BuildingPtr &b : place.buildings->Near(low, most)) if (const double off = above(b->p.XY(), b->p.z + 4 + 3.2 * b->floors); off > 0) return high(b->p.XY(), off);
		for (const House &h : place.houses) if (const double off = above(h.p.XY(), h.p.z + 9); off > 0) return high(h.p.XY(), off);
		if (place.map) for (const Landmark *l : MarksIn(*place.map, place.lands, low, most)) if (const double off = above(l->p, place.Height(l->p) + l->height); off > 0) return high(l->p, off);
		if (around && around->sites) for (const SitePtr &s : *around->sites) for (const WorksSite::Part &part : s->parts) if (const double off = above(part.p.XY(), part.p.z + part.height); off > 0) return high(part.p.XY(), off);
		for (uint32_t id : place.net.Near(low.x, low.y, most.x, most.y)) { const Edge &e = *place.net.GetEdge(id); for (size_t i = 0; i < e.line.size(); i++) if (const double off = above(e.line[i], e.z[i] + 5); off > 0) return high(e.line[i], off); }
	}
	return "";
}

double FreeAbove(const Layout &layout, Vec2 p)
{
	double free = 1e9;
	for (auto &[id, s] : layout.slabs) {
		if (!s.field.size || !s.field.runways || (p - s.line.front()).Length() > s.field.length + FREE_FAR + 600) continue;
		const Measures m = MeasuresOf(s.field);
		const Axes a = AxesOf(s, m);
		for (int r = 0; r < s.field.runways; r++) {
			const Vec2 to = p - a.start - a.aside * (r ? m.second : 0.0);
			const double x = to.Dot(a.along), d = x < 0 ? -x : x - s.field.length;
			if (std::abs(to.Dot(a.aside)) < FREE_WIDE + 10 && d < FREE_FAR) free = std::min(free, s.z + FREE_LOW + std::max(0.0, d) * FREE_RISE);
		}
	}
	return free;
}

const char *InTheAir(const Layout &layout, Vec3 p, double room) { return p.z + room > FreeAbove(layout, p.XY()) ? "Aircraft come down and go up here, so nothing this high may stand here." : nullptr; }

Vec2 FieldSize(int size)
{
	const FieldSpec &f = FieldOf(size);
	Airport field;
	field.size = uint8_t(size); field.stands = uint8_t(f.stands); field.hangars = uint8_t(f.hangars); field.runways = f.length > 0; field.length = int32_t(f.length);
	const Measures m = MeasuresOf(field);
	return {m.x1 - m.x0, m.y1 - m.y0};
}

FieldGround GroundFor(const Place &place, const Surroundings *around, const FieldWish &wish, const Slab *old, Reds *reds)
{
	FieldGround g;
	const bool show = reds && reds->on; ///< Then it goes on after the first reason, which stays the one that is told.
	auto fail = [&](Vec2 p, const std::string &why) { if (g.problem.empty()) { g.problem = why; g.where = p; } return g; };
	Airport field = wish.field;
	field.mirror = old ? old->field.mirror : wish.mirror;
	const bool other = !old || Grows(old->field.size, field.size); // Another kind than before.
	if (!other) field.size = old->field.size;
	if (field.size < 1 || field.size > FIELDS) return fail(wish.p, "Choose how large the airport will be.");
	const FieldSpec &f = FieldOf(field.size);
	const int32_t year = around ? around->year : f.from;
	if (other && year < f.from) return fail(wish.p, Text("This kind of airport is built from %d on.", f.from));
	if (other && year > f.until) return fail(wish.p, Text("This kind of airport was built until %d. Choose a larger one.", f.until));
	auto usual = [&](uint8_t &n, int now, int usual) { if (!n) n = uint8_t(other ? std::max(now, usual) : now); };
	usual(field.stands, old ? old->field.stands : 0, f.stands); usual(field.hangars, old ? old->field.hangars : 0, f.hangars); usual(field.runways, old ? old->field.runways : 0, f.length > 0 ? 1 : 0);
	if (!field.length) field.length = std::max(old ? old->field.length : 0, int32_t(f.length));
	if (field.stands > f.most_stands) return fail(wish.p, Text("This airport has room for %d stands at most.", f.most_stands));
	if (field.hangars > f.most_hangars) return fail(wish.p, f.most_hangars ? Text("This airport has room for %d hangars at most.", f.most_hangars) : std::string("This field has no hangars. Choose the one with a hangar."));
	if (field.runways > f.most_runways) return fail(wish.p, Text("This airport can have %d runways at most.", f.most_runways));
	if (field.length < f.length || field.length > f.most_length) return fail(wish.p, Text("The runway of this airport is %.0f to %.0f m long.", f.length, f.most_length));
	if (old && (field.stands < old->field.stands || field.hangars < old->field.hangars || field.runways < old->field.runways || field.length < old->field.length)) return fail(wish.p, "An airport can only grow. Remove it to build a smaller one.");
	if (old && field == old->field) return fail(wish.p, "Nothing would change.");

	const Measures m = MeasuresOf(field);
	const Vec2 along = old ? (old->line.back() - old->line.front()).Unit() : wish.dir.Unit(), aside = along.Left() * (field.mirror ? 1.0 : -1.0);
	Vec2 start = wish.p - along * ((m.x0 + m.x1) / 2) - aside * ((m.y0 + m.y1) / 2);
	if (old) start = PlanOf(*old)->start;
	Slab &s = g.slab;
	s.z = old ? old->z : place.Height(wish.p); // Until the ground says better.
	s.width = m.y1 - m.y0; s.bays = field.stands; s.field = field;
	const Vec2 middle = start + aside * ((m.y0 + m.y1) / 2), first = middle + along * m.x0, last = middle + along * m.x1;
	const int parts = int(std::ceil((last - first).Length() / 2));
	for (int i = 0; i <= parts; i++) s.line.push_back(first + (last - first) * (double(i) / parts));

	/* The land: inside the map, dry, and not too far from one height. */
	struct Spot { Vec2 p; double height; };
	std::vector<Spot> spots;
	const double step = 10, long_way = m.x1 - m.x0;
	const int nx = std::max(4, int(std::ceil(long_way / step))), ny = std::max(4, int(std::ceil(s.width / step)));
	const Vec2 reach = place.land ? place.land->Reach() : Vec2{REGION_HALF, REGION_HALF};
	double sum = 0;
	int wet = 0;
	/* Heights and water first, because they take nearly all of the time. */
	struct Look { double height = 0, water = 0; bool wet = false; };
	std::vector<Look> looks(size_t((nx + 1) * (ny + 1)));
	auto spot = [&](int i, int k) { return start + along * Lerp(m.x0, m.x1, double(i) / nx) + aside * Lerp(m.y0, m.y1, double(k) / ny); };
	auto look = [&](int i) {
		for (int k = 0; k <= ny; k++) {
			const Vec2 p = spot(i, k);
			if (std::abs(p.x) > reach.x - 60 || std::abs(p.y) > reach.y - 60) continue;
			Look &l = looks[size_t(i * (ny + 1) + k)];
			l.height = place.Height(p);
			l.water = place.land ? place.land->Water(p.x, p.y, l.height) : place.map ? place.map->Water(p.x, p.y, l.height) : l.height < 0 ? 0 : MapPlan::NO_WATER;
			l.wet = l.water != (place.land ? Terrain::NO_WATER : MapPlan::NO_WATER);
		}
	};
	if (around && around->workers) (*around->workers)(nx + 1, look); else for (int i = 0; i <= nx; i++) look(i);
	for (int i = 0; i <= nx; i++) for (int k = 0; k <= ny; k++) {
		const Vec2 p = spot(i, k);
		auto red = [&](Hindrance::Why why) { return show && reds->Spot({p.x, p.y, looks[size_t(i * (ny + 1) + k)].height}, along, long_way / nx, s.width / ny, why); };
		if (std::abs(p.x) > reach.x - 60 || std::abs(p.y) > reach.y - 60) { fail(p, "This is too close to the edge of the map."); if (!red(Hindrance::Why::Other)) return g; continue; }
		const Look &seen = looks[size_t(i * (ny + 1) + k)];
		const double h = seen.height;
		if (seen.wet || h < 0.8) {
			/* A brook goes through a pipe below it, and a corner of a beach is filled up. A river, a lake, the sea or a canal is too much. */
			if ((seen.wet ? seen.water - h : 0) > BROOK_DEEP || ++wet > (nx + 1) * (ny + 1) * BROOK_PART) { fail(p, "A part of the airport would lie in the water."); if (!red(Hindrance::Why::Water)) return g; continue; }
		}
		if (old && OnBays(*old, p, 0)) continue;
		spots.push_back({p, h}); sum += h;
	}
	if (spots.empty()) return g;
	/* As much earth taken away as brought. But higher when a hill would stand in the way of aircraft, and never further from the ground than may be dug or raised. */
	Vec2 hill;
	const double clear = AboveHills(place, field, m, start, along, aside, hill);
	const auto [lowest, highest] = std::minmax_element(spots.begin(), spots.end(), [](const Spot &a, const Spot &b) { return a.height < b.height; });
	s.z = old ? old->z : std::max(std::min(std::max({sum / double(spots.size()), clear, 0.8}), lowest->height + f.cut), highest->height - f.cut);
	const double metres = long_way * s.width / double((nx + 1) * (ny + 1));
	double earth = 0;
	for (const Spot &o : spots) {
		const double off = s.z - o.height;
		if (std::abs(off) > f.cut) fail(o.p, off > 0 ? Text("The ground lies %.0f m too low here for a level airport.", off) : Text("The ground lies %.0f m too high here for a level airport.", -off));
		if (std::abs(off) > f.cut && !(show && reds->Spot({o.p.x, o.p.y, o.height}, along, long_way / nx, s.width / ny, Hindrance::Why::Steep))) return g;
		earth += EarthPrice(std::abs(off)) * metres;
	}
	/* What stands there. */
	Layout others;
	Place here = place;
	if (place.layout && old) { others = *place.layout; others.slabs.erase(old->id); here.layout = &others; }
	Surroundings without;
	if (around && old) { without = *around; auto now = std::make_shared<Layout>(*around->layout); now->slabs.erase(old->id); without.layout = now; }
	Vec2 where;
	if (std::string why = Blocked(here, around && old ? &without : around, first, along, s.width, long_way, where, reds); !why.empty()) { fail(where, why); if (!show) return g; }
	/* A line that lies higher or lower beside it needs room for its bank, or the level ground would take the land away from below it. */
	const Vec2 half = (first + last) * 0.5;
	const double wide = (long_way + s.width) / 2 + 20;
	for (uint32_t id : place.net.Near(half.x - wide, half.y - wide, half.x + wide, half.y + wide)) {
		const Edge &e = *place.net.GetEdge(id);
		for (size_t i = 0; i < e.line.size(); i++) if (const double room = RulesOf(e).side + 1 + std::min(10.0, std::abs(e.z[i] - s.z)); !e.bridge[i] && FromBays(s, e.line[i]) < room && !(old && FromBays(*old, e.line[i]) < room)) { fail(e.line[i], e.kind == Kind::Road ? "A road beside it lies too high or too low. Leave more room." : "A track beside it lies too high or too low. Leave more room."); if (!show) return g; reds->Line(e, i); }
	}
	if (!g.problem.empty()) return g;
	const FieldPtr plan = PlanOf(s);
	if (!plan) return fail(wish.p, "This airport is not possible.");
	if (clear > s.z) return fail(hill, Text("A hill is %.0f m too high here for aircraft that come down or go up.", std::ceil(clear - s.z)));
	if (std::string why = AirBlocked(place, around, *plan, where); !why.empty()) return fail(where, why);

	for (int n = 0; n < field.stands; n++) {
		const FieldPlan::Link &way = plan->links[size_t(plan->slots[size_t(plan->Stand(n))])];
		Berth b;
		b.kind = StopKind::Air; b.bay = uint8_t(n); b.to = f.reach;
		b.line = {way.line.back(), way.line.back() + plan->aside * (f.body / 2)};
		g.stands.push_back(b);
	}
	g.cost = FieldPrice(field) - (old ? FieldPrice(old->field) : 0) + std::llround(earth);
	return g;
}

/* ---------------------------------------------------------------- Noise */

int32_t NoiseOf(const Airport &field) { return FieldOf(field.size).noise * (field.runways > 1 ? 3 : 2) / 2; }
int32_t HeardAt(const Slab &s, Vec2 centre)
{
	const double far = std::max(0.0, FromBays(s, centre)) / NOISE_FAR;
	return int32_t(std::lround(NoiseOf(s.field) / (1 + far * far)));
}
int32_t NoiseLimit(const TownSpot &town) { return NOISE_BASE + town.people / NOISE_PEOPLE; }

std::string TooLoud(const Place &place, const Layout &layout, const Slab &slab, uint32_t old)
{
	if (layout.airport_rule == 0) return "";
	if (layout.airport_rule == 2) {
		if (old) return "";
		auto town = [&](const Slab &s) { const TownSpot *best = nullptr; double least = NOISE_TOWN; for (const TownSpot &t : place.towns) if (double d = FromBays(s, t.centre); d < least) { least = d; best = &t; } return best; };
		const TownSpot *mine = town(slab);
		if (!mine) return "";
		int count = 0;
		for (auto &[id, s] : layout.slabs) if (s.field.size) if (const TownSpot *t = town(s)) count += t->id == mine->id;
		return count >= layout.airports_most ? Text("%s has %d airports already, and wants no more.", mine->name.c_str(), count) : std::string();
	}
	for (const TownSpot &t : place.towns) {
		if (FromBays(slab, t.centre) > NOISE_TOWN) continue;
		const int32_t mine = HeardAt(slab, t.centre), limit = NoiseLimit(t);
		int32_t others = 0;
		for (auto &[id, s] : layout.slabs) if (s.field.size && id != old && FromBays(s, t.centre) < NOISE_TOWN) others += HeardAt(s, t.centre);
		int32_t before = 0;
		if (auto s = layout.slabs.find(old); s != layout.slabs.end()) before = HeardAt(s->second, t.centre);
		if (others + mine <= limit || mine <= 1 || (old && mine <= before)) continue;
		std::string text = Text("Too loud for %s: %d here, and at most %d is allowed", t.name.c_str(), mine, limit);
		if (others) text += Text(", with %d from other airports", others);
		const double room = limit - others;
		if (room < 2) return text + ". No airport is possible near this town now.";
		const double wanted = NOISE_FAR * std::sqrt(std::max(0.0, NoiseOf(slab.field) / room - 1)), more = wanted - std::max(0.0, FromBays(slab, t.centre));
		return text + Text(". About %.0f m further out it would work.", std::ceil(std::max(more, 10.0) / 50) * 50);
	}
	return "";
}

bool MayLie(const Place &place, const Layout &layout, const FieldWish &wish)
{
	Airport field = wish.field;
	const FieldSpec &f = FieldOf(field.size);
	if (!field.stands) field.stands = uint8_t(f.stands);
	if (!field.hangars) field.hangars = uint8_t(f.hangars);
	if (!field.runways) field.runways = f.length > 0 ? 1 : 0;
	if (!field.length) field.length = int32_t(f.length);
	const Measures m = MeasuresOf(field);
	const Vec2 aside = wish.dir.Left() * (field.mirror ? 1.0 : -1.0), half = wish.dir * ((m.x1 - m.x0) / 2), side = aside * ((m.y1 - m.y0) / 2);
	Slab s;
	s.width = m.y1 - m.y0; s.bays = field.stands; s.field = field; s.line = {wish.p - half, wish.p + half};
	if (!TooLoud(place, layout, s, 0).empty()) return false;
	const Vec2 reach = place.land ? place.land->Reach() : Vec2{REGION_HALF, REGION_HALF};
	double low = 1e9, high = -1e9;
	for (int i = -4; i <= 4; i++) for (int k = -2; k <= 2; k++) {
		const Vec2 p = wish.p + half * (i / 4.0) + side * (k / 2.0);
		if (std::abs(p.x) > reach.x - 60 || std::abs(p.y) > reach.y - 60) return false;
		const double h = place.Height(p);
		low = std::min(low, h); high = std::max(high, h);
		if (high - low > 2 * f.cut || (place.land ? place.land->Water(p.x, p.y, h) - h : -h) > BROOK_DEEP) return false;
	}
	return true;
}

} // namespace rv
