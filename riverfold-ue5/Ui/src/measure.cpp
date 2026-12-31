// Riverfold: length, height difference and area beside the mouse.
#include "rvui/measure.h"
#include "rvui/style.h"
#include "toolkit.h"
#include "rv/scenic.h"
#include "rv/terrain.h"
#include "rv/woods.h"
#include <algorithm>

namespace rvui {

using namespace rv;

static std::string Slope(double part)
{
	const long tenths = std::lround(std::abs(part) * 1000);
	return std::to_string(tenths / 10) + (tenths < 100 && tenths % 10 ? "." + std::to_string(tenths % 10) : "") + "%";
}
/** Near the ground tenths matter: a platform must be level. */
static std::string High(double m)
{
	const long tenths = std::lround(std::abs(m) * 10);
	return tenths < 100 ? std::to_string(tenths / 10) + (tenths % 10 ? "." + std::to_string(tenths % 10) : "") + " m" : Count(std::lround(std::abs(m))) + " m";
}
std::string AreaText(double m2)
{
	if (m2 < 9999.5) return Count(std::llround(m2)) + " m²";
	const int64_t tenths = std::llround(m2 / 1000);
	if (tenths == 10) return "1 hectare";
	return tenths < 100 ? std::to_string(tenths / 10) + (tenths % 10 ? "." + std::to_string(tenths % 10) : "") + " hectares" : Count(std::llround(m2 / 10000)) + " hectares";
}

std::vector<Row> Measured::Rows() const
{
	std::vector<Row> out;
	if (this->length > 0) out.push_back(Fact("Length", Say(Long(this->length))));
	if (this->wide > 0 && this->deep > 0) { out.push_back(Fact("Size", Say(Long(this->wide) + " x " + Long(this->deep)))); out.push_back(Fact("Area", Say(AreaText(this->wide * this->deep)))); }
	if (this->height) out.push_back(Fact("Height", Say(High(*this->height) + (*this->height < -0.05 ? " below the sea" : " above the sea"))));
	if (this->rise) out.push_back(Fact("Height difference", Say(std::abs(*this->rise) < 0.05 ? std::string("level") : High(*this->rise) + (*this->rise > 0 ? " up" : " down"))));
	if (this->relief) out.push_back(Fact("Height difference", Say(*this->relief < 0.05 ? std::string("level") : High(*this->relief))));
	if (this->steepest && *this->steepest >= 0.0005) out.push_back(Fact("Steepest", Say(Slope(*this->steepest))));
	return out;
}

Measured AlongLand(const Terrain &land, Vec2 a, Vec2 b)
{
	Measured m;
	m.length = (b - a).Length();
	if (m.length < 1) return {};
	const double from = land.Height(a.x, a.y);
	m.rise = land.Height(b.x, b.y) - from;
	/* Pieces of ten metres or more: a stone does not count as a hill. */
	const int parts = std::clamp(int(m.length / 10), 1, 100);
	double last = from, most = 0;
	for (int i = 1; i <= parts; i++) { const Vec2 p = a + (b - a) * (double(i) / parts); const double z = land.Height(p.x, p.y); most = std::max(most, std::abs(z - last) * parts / m.length); last = z; }
	m.steepest = most;
	return m;
}
static double Relief(const Terrain &land, const std::vector<Vec2> &places)
{
	double low = 1e18, high = -1e18;
	for (Vec2 p : places) { const double z = land.Height(p.x, p.y); low = std::min(low, z); high = std::max(high, z); }
	return high - low;
}
Measured OverArea(const Terrain &land, Vec2 a, Vec2 b)
{
	Measured m;
	m.wide = std::abs(b.x - a.x); m.deep = std::abs(b.y - a.y);
	if (m.wide < 1 || m.deep < 1) return {};
	std::vector<Vec2> places;
	for (int i = 0; i <= 12; i++) for (int k = 0; k <= 12; k++) places.push_back({a.x + (b.x - a.x) * i / 12, a.y + (b.y - a.y) * k / 12});
	m.relief = Relief(land, places);
	return m;
}
Measured AtBrush(const Terrain &land, Vec2 p, double radius)
{
	Measured m;
	m.height = land.Height(p.x, p.y);
	std::vector<Vec2> places{p};
	for (double part : {0.35, 0.7, 1.0}) for (int k = 0; k < 16; k++) places.push_back(p + Vec2{Cos(k * PI / 8), Sin(k * PI / 8)} * (radius * part));
	m.relief = Relief(land, places);
	return m;
}

/* ---------------------------------------------------------------- What the game plans itself */

Preview TipOf(std::string what, bool ok, std::string problem, Vec3 where, int64_t cost, const Taste *taste)
{
	Preview p;
	p.shown = true; p.ok = ok; p.what = std::move(what);
	if (ok) p.cost = cost; else { p.problem = problem.empty() ? "This is not possible here." : std::move(problem); if (where.x || where.y) p.where = where; }
	if (taste) Dress(taste->style, p);
	return p;
}
Riding RidingOn(const World &world, uint8_t company, rv::Kind kind)
{
	Riding r;
	if (kind == rv::Kind::Track || kind == rv::Kind::Road) r.rider = UsualRider(world, company, kind, r.name);
	return r;
}
void AddRide(Preview &p, const std::vector<const Plan *> &plans, const Riding &riding)
{
	if (!riding.rider.Good()) return;
	Course all;
	for (const Plan *plan : plans) {
		if (plan->line.size() < 2) return;
		if (plan->draft.kind == rv::Kind::Road && SpecOf(plan->draft.road).path) return; // Nobody drives there.
		if (all.at.empty()) all = CourseOf(*plan); else all.Add(CourseOf(*plan));
	}
	const Journey j = JourneyOver(all, riding.rider);
	if (!j.ok) return;
	p.facts.push_back(Fact("A ride over it", Say(Clock(int64_t(std::llround(j.seconds / World::STEP))) + " for " + riding.name)));
	if (j.heavy) p.facts.push_back(Fact("Slowest place", Say("Too steep: only at walking speed", Tone::Warning)));
	else if (j.slowest < riding.rider.top * 0.95) p.facts.push_back(Fact("Slowest place", Number(j.slowest * 3.6, Measure::Speed)));
	else return;
	Mark m;
	m.points = {{j.where.x, j.where.y, 0}};
	/* On the line itself, also where that is a bridge. */
	double best = 1e18;
	for (const Plan *plan : plans) for (const Vec3 &q : plan->line) if (const double d = (q.XY() - j.where).Length(); d < best) { best = d; m.points[0] = q; }
	m.shape = Mark::Shape::Spot; m.hangs = true; m.icon = "Speed"; m.tone = Tone::Warning;
	p.marks.push_back(std::move(m));
}

void AddView(Preview &p, const std::vector<const Plan *> &plans, const Terrain &land, const Woods *woods)
{
	int64_t seen = 0;
	int looks = 0;
	std::vector<Vec3> fine;
	auto stretch = [&] { if (!fine.empty()) p.marks.push_back(Spot(fine[fine.size() / 2], "Seen", Tone::Good)); fine.clear(); };
	for (const Plan *plan : plans) {
		double since = SCENIC_STEP / 2;
		for (size_t i = 1; i < plan->line.size(); i++) {
			if ((since += (plan->line[i].XY() - plan->line[i - 1].XY()).Length()) < SCENIC_STEP) continue;
			since = 0;
			const Vec3 q = plan->line[i];
			const int32_t view = q.z < land.Height(q.x, q.y) - 6 ? 0 : ViewAt(land, woods, q.XY()); // Deeper than a cutting: a tunnel.
			seen += view; looks++;
			if (ScenicPay(view)) fine.push_back(q); else stretch();
		}
	}
	stretch();
	if (!looks) return;
	const int32_t view = int32_t(seen / looks), more = ScenicPay(view);
	p.facts.push_back(Fact("View", Say(Percent(view / 1000.0) + (more ? ", passengers pay " + Percent(more / 1000.0) + " more" : ", nothing extra"), more ? Tone::Good : Tone::Dim)));
}

Preview TipOf(const Plan &plan, const Taste *taste, const Riding *riding)
{
	static const char *const NAMES[] = {"Road", "Track", "Canal"};
	const size_t kind = plan.draft.kind == rv::Kind::Track ? 1 : plan.draft.kind == rv::Kind::Canal ? 2 : 0;
	Preview p = TipOf(NAMES[kind], plan.ok, plan.problem, plan.where, plan.cost);
	if (plan.line.size() > 1) {
		Measured m;
		m.length = plan.length; m.rise = plan.line.back().z - plan.line.front().z; m.steepest = plan.grade;
		if (kind == 2) m.steepest.reset(); // It climbs in locks.
		p.facts = m.Rows();
		if (plan.radius < 5000) p.facts.push_back(Fact("Tightest bend", Number(plan.radius, Measure::Metres)));
		if (plan.bridge_length > 0) p.facts.push_back(Fact("Bridge", Say(Long(plan.bridge_length) + ", " + High(plan.bridge_height) + " high")));
		if (plan.tunnel_length > 0) p.facts.push_back(Fact("Tunnel", Say(Long(plan.tunnel_length))));
		if (!plan.locks.empty()) p.facts.push_back(Fact("Locks", Number(double(plan.locks.size()), Measure::Count)));
		if (plan.trees > 0) p.facts.push_back(Fact("Trees to fell", Number(plan.trees, Measure::Count)));
		if (riding) AddRide(p, {&plan}, *riding);
	}
	if (taste) Dress(taste->style, p);
	return p;
}
Preview TipOf(const StationPlan &plan, const Taste *taste)
{
	Preview p = TipOf(plan.fresh_station || !plan.station ? "New station" : "A part of this station", plan.ok, plan.problem, plan.where, plan.cost);
	Measured m;
	m.length = plan.length;
	/* A platform is as steep everywhere. */
	if (plan.length > 0) m.rise = std::abs(plan.slope) * plan.length;
	p.facts = m.Rows();
	if (m.rise && *m.rise >= 0.05) { p.facts.back() = Fact("Height difference", Say(High(*m.rise))); p.facts.push_back(Fact("Slope", Say(Slope(plan.slope)))); }
	if (plan.wagons > 0) p.facts.push_back(Fact("Room for", Say(Many(plan.wagons, "wagon", "wagons") + " on each platform")));
	if (plan.trees > 0) p.facts.push_back(Fact("Trees to fell", Number(plan.trees, Measure::Count)));
	if (taste) Dress(taste->style, p);
	return p;
}

} // namespace rvui
