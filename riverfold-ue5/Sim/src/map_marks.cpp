// Riverfold: lighthouses on capes, transmitters on hills, and the objects of add-ons.
#include "map_maker.h"
#include "rv/property.h"
#include "rv/addon.h"
#include "rv/tuning.h"
#include <algorithm>

namespace rv {

const Landmark *MapPlan::LandmarkAt(Vec2 p, double room, const Lands *lands) const
{
	if (this->landmarks.empty()) return nullptr;
	const double most = Landmark::MOST_ROOM + room;
	const int32_t low = Landmark::CellOf(p - Vec2{most, most}), high = Landmark::CellOf(p + Vec2{most, most}), wide = high % Landmark::CELLS - low % Landmark::CELLS;
	for (int32_t row = low; row <= high; row += Landmark::CELLS) for (auto i = std::lower_bound(this->landmark_cells.begin(), this->landmark_cells.end(), std::pair<int32_t, uint32_t>{row, 0}); i != this->landmark_cells.end() && i->first <= row + wide; ++i) {
		const Landmark &l = this->landmarks[i->second];
		if ((l.p - p).Length() < l.Round() + room && !(lands && lands->gone.contains(i->second))) return &l;
	}
	return nullptr;
}

double Landmark::Beam(double seconds) const
{
	/* Each lighthouse has its own rhythm, so that sailors know which one they see. */
	const double round = tune::BEAM_LEAST + (this->seed % 7);
	const double part = seconds / round;
	return (part - std::floor(part)) * 2 * PI - PI;
}

double Landmark::Light(Vec2 towards, double seconds) const
{
	if (LikeOf(this->kind) == LandmarkKind::Transmitter) { const double part = seconds / tune::MAST_BLINK + (this->seed % 8) / 8.0; return part - std::floor(part) < 0.5 ? 1 : 0; }
	const double far = towards.Length();
	if (far < 1e-6) return 1;
	const double beam = this->Beam(seconds);
	/* Two beams, so the same line both ways. */
	const double along = std::abs(towards.Dot({Cos(beam), Sin(beam)})) / far;
	return SmoothStep(Cos(tune::BEAM_HALF), 1, along);
}

void MapMaker::PlaceLandmarks()
{
	MapPlan &m = this->plan;
	if (m.choices.empty || m.choices.rules < 3) return;
	constexpr double MARGIN = 200, STEP = 128;
	const int w = int((m.half.x - MARGIN) * 2 / STEP) + 1, h = int((m.half.y - MARGIN) * 2 / STEP) + 1;
	auto place = [&](int i, int j) { return Vec2{-m.half.x + MARGIN + i * STEP, -m.half.y + MARGIN + j * STEP}; };
	std::vector<float> z(size_t(w) * h);
	for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) { const Vec2 p = place(i, j); z[size_t(j) * w + i] = float(m.Height(p.x, p.y)); }
	auto sea = [&](Vec2 p) { return m.Height(p.x, p.y) < -1.5 && m.LakeAt(p.x, p.y) <= 0; };
	/* Level, dry, and in nobody's way. */
	auto good = [&](Vec2 p, double lowest, double steep, double round = Landmark::ROUND) {
		double low = 1e9, high = -1e9;
		for (int k = 0; k < 9; k++) {
			const Vec2 q = k == 8 ? p : p + Vec2{Cos(k * PI / 4), Sin(k * PI / 4)} * (round + 2);
			const double v = m.Height(q.x, q.y);
			if (m.Water(q.x, q.y, v) != MapPlan::NO_WATER) return false;
			low = std::min(low, v); high = std::max(high, v);
		}
		if (low < lowest || high - low > steep) return false;
		for (const TownPlace &t : m.towns) if ((t.p - p).Length() < t.radius + 160) return false; // Harbours come beside the houses.
		for (const Site &s : m.sites) if ((s.p - p).Length() < (s.use == Use::Farm || s.use == Use::Plantation ? s.radius + 40 : 260)) return false;
		return !(m.RiverDistance(p.x, p.y) < 40);
	};
	struct Find { double worth; int order; Vec2 p; double turn; };
	auto take = [&](std::vector<Find> &found, LandmarkKind kind, double apart, size_t most, double height) {
		std::sort(found.begin(), found.end(), [](const Find &a, const Find &b) { return a.worth != b.worth ? a.worth > b.worth : a.order < b.order; });
		size_t count = 0;
		for (const Find &f : found) {
			if (count == most) break;
			bool free = true;
			for (const Landmark &l : m.landmarks) free &= (l.p - f.p).Length() >= (l.kind == kind ? apart : apart > 0 ? 400 : 0);
			if (!free) continue;
			Landmark l{kind, f.p, f.turn, height, uint32_t(Hash01(f.order, int(kind), this->seed + 71) * 1e6), {}};
			const TownPlace *near = nullptr;
			for (const TownPlace &t : m.towns) if (!near || (t.p - f.p).Length() < (near->p - f.p).Length()) near = &t;
			l.name = SpecOf(kind).name;
			if (near) l.name += " of " + near->name;
			m.landmarks.push_back(std::move(l));
			count++;
		}
	};
	const double area = m.half.x * m.half.y * 4 / 1e6;

	/* Lighthouses: from many directions the sea, near by and farther away. */
	std::vector<Find> found;
	for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
		const float here = z[size_t(j) * w + i];
		if (here < 1 || here > tune::LIGHT_HIGHEST) continue;
		bool shore = false;
		for (int b = std::max(0, j - 2); b <= std::min(h - 1, j + 2) && !shore; b++) for (int a = std::max(0, i - 2); a <= std::min(w - 1, i + 2); a++) shore |= z[size_t(b) * w + a] < -1.5f;
		if (!shore) continue;
		/* The best spot of this square. */
		Find best{0, j * w + i, {}, 0};
		for (int b = 0; b < 4; b++) for (int a = 0; a < 4; a++) {
			const Vec2 p = place(i, j) + Vec2{(a - 1.5) * STEP / 4, (b - 1.5) * STEP / 4};
			int near = 0, far = 0;
			Vec2 out{0, 0};
			for (int k = 0; k < 16; k++) {
				const Vec2 way{Cos(k * PI / 8), Sin(k * PI / 8)};
				if (sea(p + way * 180)) { near++; out = out + way; }
				far += sea(p + way * 600);
			}
			const double worth = near + 1.5 * far;
			if (near < 5 || far < 7 || worth <= best.worth || !good(p, 2.5, 3.5)) continue;
			best.worth = worth; best.p = p;
			best.turn = out.Length() > 0.1 ? Atan2(-out.y, -out.x) : 0;
		}
		if (best.worth > 0) found.push_back(best);
	}
	take(found, LandmarkKind::Lighthouse, tune::LIGHT_APART, size_t(2 + area / 14), tune::LIGHT_HEIGHT);

	/* Transmitters: the highest place far around, well above the land below it. */
	found.clear();
	const int reach = int(tune::MAST_REACH / STEP);
	for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
		const float here = z[size_t(j) * w + i];
		if (here < 10) continue;
		bool top = true;
		double sum = 0;
		int count = 0;
		for (int b = std::max(0, j - reach); b <= std::min(h - 1, j + reach) && top; b++) for (int a = std::max(0, i - reach); a <= std::min(w - 1, i + reach); a++) {
			if ((a - i) * (a - i) + (b - j) * (b - j) > reach * reach || (a == i && b == j)) continue;
			const float other = z[size_t(b) * w + a];
			if (other > here) { top = false; break; }
			sum += std::max(0.0f, other); count++;
		}
		if (!top || !count || here - sum / count < tune::MAST_ABOVE) continue;
		/* The highest good spot near by, and nothing much higher around it: the grid misses narrow peaks. */
		Find best{0, j * w + i, {}, 0};
		double height = 0;
		for (int k = 0; k < 17; k++) {
			const Vec2 p = place(i, j) + (k ? Vec2{Cos(k * PI / 4), Sin(k * PI / 4)} * (k > 8 ? 60.0 : 30.0) : Vec2{0, 0});
			const double v = m.Height(p.x, p.y);
			if (v > height && good(p, 5, 5)) { height = v; best.p = p; }
		}
		if (!(height > 0)) continue;
		bool free = true;
		for (int k = 0; k < 16 && free; k++) for (double far : {200.0, 400.0, 650.0, 900.0}) free &= m.Height(best.p.x + Cos(k * PI / 8) * far, best.p.y + Sin(k * PI / 8) * far) < height + 6;
		if (!free) continue;
		best.worth = here - sum / count;
		best.turn = Hash01(i, j, this->seed + 72) * 2 * PI - PI;
		found.push_back(best);
	}
	take(found, LandmarkKind::Transmitter, tune::MAST_APART, size_t(1 + area / 20), tune::MAST_HEIGHT);

	/* What add-ons bring: chosen by chance, where it fits. Without add-ons nothing changes. */
	const std::vector<MarkSpec> &kinds = Goods().marks;
	for (size_t kind = 0; kind < kinds.size(); kind++) {
		const MarkSpec &spec = kinds[kind];
		if (kind == size_t(LandmarkKind::COUNT) || !spec.many || !(spec.climates >> int(m.choices.climate) & 1)) continue;
		const uint32_t salt = this->seed + 80 + uint32_t(kind) * 7;
		const int want = int(area * spec.many / 100 + Hash01(0, 0, salt));
		std::vector<Find> spots;
		for (int n = 0; n < want * 40 && int(spots.size()) < want && m.landmarks.size() + spots.size() < 4000; n++) {
			const double x = Hash01(n, 1, salt), y = Hash01(n, 2, salt);
			const Vec2 p{(x * 2 - 1) * (m.half.x - MARGIN), (y * 2 - 1) * (m.half.y - MARGIN)};
			const double here = m.Height(p.x, p.y);
			if (here < 2) continue;
			bool free = true;
			for (const Landmark &l : m.landmarks) free &= (l.p - p).Length() >= 150;
			for (const Find &f : spots) free &= (f.p - p).Length() >= 150;
			if (!free) continue;
			if (spec.place == MarkPlace::Woods && m.GroundAt(p.x, p.y, here).forest < 0.5) continue;
			int shore = 0;
			double around = 0;
			if (spec.place == MarkPlace::Shore || spec.place == MarkPlace::Hills) for (int k = 0; k < 8; k++) {
				const Vec2 way{Cos(k * PI / 4), Sin(k * PI / 4)}, far = p + way * 300;
				shore += sea(p + way * 130);
				around += m.Height(far.x, far.y) / 8;
			}
			if ((spec.place == MarkPlace::Shore && !shore) || (spec.place == MarkPlace::Hills && here < around + 8)) continue;
			if (!good(p, 2, spec.place == MarkPlace::Flat ? 1.5 : 4, spec.room)) continue;
			spots.push_back({0, n, p, Hash01(n, 3, salt) * 2 * PI - PI});
		}
		take(spots, LandmarkKind(kind), 0, spots.size(), spec.height);
	}
	for (size_t i = 0; i < m.landmarks.size(); i++) m.landmark_cells.push_back({Landmark::CellOf(m.landmarks[i].p), uint32_t(i)});
	std::sort(m.landmark_cells.begin(), m.landmark_cells.end());
}

} // namespace rv
