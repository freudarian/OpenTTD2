// Riverfold: how far people walk to a station.
#include "rv/walk.h"
#include "rv/tuning.h"
#include "rv/bays.h"
#include "rv/water.h"
#include <algorithm>
#include <queue>

namespace rv {

using namespace tune;

static bool OnFoot(RoadKind road) { return road == RoadKind::Footpath || road == RoadKind::Cyclepath || (SpecOf(road).cars && road != RoadKind::Highway); }

Walk::Walk(const Place &place, const Layout &layout, const std::vector<const Berth *> &berths, Barrier barrier)
{
	double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
	for (const Berth *b : berths) {
		const double r = ReachOf(*b);
		this->stops.push_back({b, r});
		for (Vec2 p : b->line) { x0 = std::min(x0, p.x - r); y0 = std::min(y0, p.y - r); x1 = std::max(x1, p.x + r); y1 = std::max(y1, p.y + r); }
	}
	if (barrier == Barrier::None || berths.empty()) return;
	/* A rig stands in the sea, and its people live on it. */
	for (const Berth *b : berths) if (auto s = layout.slabs.find(b->yard); s != layout.slabs.end() && s->second.rig) return;

	/* The squares belong to the map, so the same place is in the same square for every station. */
	const int i0 = int(std::floor(x0 / CELL)) - 1, j0 = int(std::floor(y0 / CELL)) - 1;
	this->low = {i0 * CELL, j0 * CELL};
	this->across = int(std::floor(x1 / CELL)) + 2 - i0; this->down = int(std::floor(y1 / CELL)) + 2 - j0;
	const int w = this->across, h = this->down;
	auto cell = [&](Vec2 p) { const int i = int(std::floor((p.x - this->low.x) / CELL)), j = int(std::floor((p.y - this->low.y) / CELL)); return i < 0 || j < 0 || i >= w || j >= h ? -1 : j * w + i; };
	auto middle = [&](int c) { return Vec2{this->low.x + (c % w + 0.5) * CELL, this->low.y + (c / w + 0.5) * CELL}; };
	std::vector<uint8_t> shut(size_t(w) * h, 0);
	bool any = false;
	if (place.chart) for (int c = 0; c < w * h; c++) if (place.chart->Depth(middle(c)) > 0) shut[c] = any = true;
	const std::vector<uint32_t> near = place.net.Near(x0, y0, x1, y1);
	auto along = [&](const Edge &e, auto what) { for (double s = 0;; s += 5) { const double at = std::min(s, e.Length()); if (const int c = cell(e.path.At(at)); c >= 0) what(c, at); if (s >= e.Length()) break; } };
	for (uint32_t id : near) {
		const Edge &e = *place.net.GetEdge(id);
		if (e.kind != Kind::Canal && (e.kind != Kind::Track || barrier != Barrier::Tracks)) continue;
		along(e, [&](int c, double s) { if (e.On(s) == Bed::Ground) shut[c] = any = true; });
	}
	/* A bridge leads over it, and a level crossing through. */
	if (any) for (uint32_t id : near) {
		const Edge &e = *place.net.GetEdge(id);
		if (e.kind == Kind::Road && OnFoot(e.road)) along(e, [&](int c, double s) { if (e.On(s) == Bed::Bridge || e.On(std::max(s - 15, 0.0)) == Bed::Bridge || e.On(std::min(s + 15, e.Length())) == Bed::Bridge) shut[c] = 0; });
		if (e.kind == Kind::Road && OnFoot(e.road) && barrier == Barrier::Tracks) for (double s : e.crossings) for (double off = -25; off <= 25; off += 5) if (const int c = cell(e.path.At(std::clamp(s + off, 0.0, e.Length()))); c >= 0) shut[c] = 0;
	}
	if (!any) return;

	/* Where people come out of the station. */
	const std::vector<uint8_t> ground = shut;
	for (size_t n = 0; n < this->stops.size(); n++) {
		const Berth &b = *this->stops[n].berth;
		/* All platforms of a station have the same way out. */
		int before = -1;
		for (size_t k = 0; k < n && before < 0; k++) if (b.kind == StopKind::Rail && this->stops[k].berth->kind == StopKind::Rail) before = this->same[k];
		if (before >= 0) { this->same.push_back(before); continue; }
		this->same.push_back(int(this->cells.size()));
		shut = ground;
		std::vector<float> best(shut.size(), FAR);
		struct Next { float far; int c; bool operator<(const Next &o) const { return this->far != o.far ? this->far > o.far : this->c > o.c; } };
		std::priority_queue<Next> open;
		auto seed = [&](int c, double far) { if (c < 0) return; shut[c] = 0; if (float(far) < best[c]) { best[c] = float(far); open.push({float(far), c}); } };
		auto beside = [&](const Berth &x) {
			for (Vec2 p : x.line) for (int dj = -2; dj <= 2; dj++) for (int di = -2; di <= 2; di++) if (const int c = cell(p + Vec2{di * CELL, dj * CELL}); c >= 0 && !ground[c]) if (const double far = x.Distance(middle(c)); far < 32) seed(c, far);
		};
		if (b.kind == StopKind::Rail) {
			bool hall = false; // Without a building people walk in from everywhere, as at a halt.
			for (auto &[id, s] : layout.slabs) if (s.station == b.station && !s.bays) {
				auto side = [&](Vec2 off) { for (Vec2 p : s.line) seed(cell(p + off), 15); };
				if (s.door >= 0) side(s.Direction(s.door).Left() * s.door_way);
				if (s.hall >= 0) hall = true;
				if (s.hall >= 0) side(s.HallFront() * (s.width / 2 + HALL_BEHIND + HALL_DEPTH));
			}
			if (!hall || barrier == Barrier::Water) for (const Source &o : this->stops) if (o.berth->kind == StopKind::Rail) beside(*o.berth);
			if (open.empty()) for (const Source &o : this->stops) if (o.berth->kind == StopKind::Rail) for (Vec2 p : o.berth->line) seed(cell(p), 0);
		} else {
			beside(b);
			/* The whole yard of a dock or an airport can be crossed. */
			if (auto y = layout.slabs.find(b.yard); y != layout.slabs.end()) for (int c = 0; c < w * h; c++) if (OnBays(y->second, middle(c), CELL / 2)) seed(c, b.Distance(middle(c)));
			if (open.empty()) for (Vec2 p : b.line) seed(cell(p), 0);
		}
		const double most = this->stops[n].reach * 1.1 + CELL;
		while (!open.empty()) {
			const Next x = open.top();
			open.pop();
			if (x.far > best[x.c] || x.far > most) continue;
			const int i = x.c % w, j = x.c / w;
			for (int dj = -1; dj <= 1; dj++) for (int di = -1; di <= 1; di++) {
				if ((!di && !dj) || i + di < 0 || j + dj < 0 || i + di >= w || j + dj >= h) continue;
				const int c = x.c + dj * w + di;
				if (shut[c] || (di && dj && (shut[x.c + di] || shut[x.c + dj * w]))) continue; // Not between two corners.
				const float far = x.far + float(di && dj ? CELL * 1.41421356 : CELL);
				if (far < best[c]) { best[c] = far; open.push({far, c}); }
			}
		}
		this->cells.push_back(std::move(best));
	}
}

double Walk::On(size_t n, Vec2 p) const
{
	const double straight = this->stops[n].berth->Distance(p);
	if (this->cells.empty()) return straight;
	const int i = int(std::floor((p.x - this->low.x) / CELL)), j = int(std::floor((p.y - this->low.y) / CELL));
	const std::vector<float> &f = this->cells[size_t(this->same[n])];
	/* A house at the water or beside a track stands in a closed square: then from the nearest open one. */
	float best = FAR;
	if (i >= 0 && j >= 0 && i < this->across && j < this->down) {
		best = f[size_t(j) * this->across + i];
		if (best >= FAR) for (int dj = -1; dj <= 1; dj++) for (int di = -1; di <= 1; di++) if (i + di >= 0 && j + dj >= 0 && i + di < this->across && j + dj < this->down) {
			const Vec2 m{this->low.x + (i + di + 0.5) * CELL, this->low.y + (j + dj + 0.5) * CELL};
			if (const double off = (m - p).Length(); off < CELL) best = std::min(best, f[size_t(j + dj) * this->across + i + di] + float(off));
		}
	}
	/* Steps in eight directions are up to 8% too long. */
	return std::max(straight, double(best) / 1.05);
}
bool Walk::Reaches(Vec2 p, Cargo cargo) const
{
	for (size_t n = 0; n < this->stops.size(); n++) if (Carries(this->stops[n].berth->kind, cargo) && this->stops[n].berth->Distance(p) <= this->stops[n].reach && (this->cells.empty() || this->On(n, p) <= this->stops[n].reach)) return true;
	return false;
}
double Walk::Metres(Vec2 p) const { double best = FAR; for (size_t n = 0; n < this->stops.size(); n++) best = std::min(best, this->On(n, p)); return best; }

} // namespace rv
