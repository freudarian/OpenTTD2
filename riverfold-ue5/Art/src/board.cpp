// Riverfold: rules for who is on board. See board.h.
#include "rvart/board.h"
#include <algorithm>
#include <numeric>

namespace rv::art {

extern const int16_t BOARD_DATA[];
extern const int BOARD_SIZE;

const std::vector<BoardPlace> &BoardOf(int body)
{
	static const std::vector<std::vector<BoardPlace>> all = [] {
		std::vector<std::vector<BoardPlace>> v(piece::COUNT);
		const int16_t *at = BOARD_DATA, *end = BOARD_DATA + BOARD_SIZE;
		if (at == end || *at++ != piece::COUNT) return v; // The numbers of the pieces have changed since: nobody is shown.
		while (at < end) {
			std::vector<BoardPlace> &own = v[std::clamp<int>(*at, 0, piece::COUNT - 1)];
			const int count = at[1]; at += 2;
			for (int i = 0; i < count; i++, at += 7) {
				BoardPlace p; Frame f; f.o = {at[0] * .01, at[1] * .01, at[2] * .01};
				p.at = f.Turned(at[3] * .001).Tipped(at[4] * .001); p.high = at[5] * .01; p.wide = at[6] * .01;
				own.push_back(p);
			}
		}
		return v;
	}();
	static const std::vector<BoardPlace> none;
	return body >= 0 && body < piece::COUNT ? all[body] : none;
}

void PoseAboard(std::vector<Placement> &parts, double fill, uint64_t seed, const LifeView &v)
{
	if (fill <= 0) return;
	struct One { const Placement *body; const BoardPlace *place; };
	static thread_local std::vector<One> all; all.clear();
	const size_t own = parts.size();
	for (size_t i = 0; i < own; i++) for (const BoardPlace &p : BoardOf(parts[i].piece)) all.push_back({&parts[i], &p});
	const int n = static_cast<int>(all.size());
	if (n == 0) return;
	/* A step that meets each place once. */
	int step = std::max(1, static_cast<int>(n * .618)); while (std::gcd(step, n) != 1) step++;
	const int there = std::min(n, static_cast<int>(std::ceil(fill * n - 1e-6)));
	std::vector<Placement> out;
	for (int i = 0; i < there; i++) {
		const int which = static_cast<int>((static_cast<uint64_t>(i) * step + seed) % n);
		const One &o = all[which];
		const V3 k = o.body->stretch * o.body->scale, q = o.place->at.o;
		Frame f; f.o = o.body->frame.At({q.x * k.x, q.y * k.y, q.z * k.z}); f.x = o.body->frame.Way(o.place->at.x); f.y = o.body->frame.Way(o.place->at.y); f.z = o.body->frame.Way(o.place->at.z);
		const uint64_t who = seed * 977 + which;
		if (o.place->high <= 0) { if (Len(f.o - v.eye) < v.far * 3.5) PoseSitter(f, who, v, out, false, true); continue; }
		const V3 d = f.o - v.eye;
		if (Len(d) > v.far * 1.5 || Dot(f.x, d) > 0) continue; // Too far away, or at the other side.
		constexpr uint32_t COATS[] = {0x8A4A44, 0x46688C, 0x9A8150, 0x54785A, 0x7C5A78, 0xA89C86, 0x5A6472, 0x94684E};
		Random r(who * 2 + 5);
		const double high = o.place->high * r.In(.90, 1);
		out.push_back({piece::WINDOW_FOLK + r.Below(2), f, 1, Rgb(COATS[r.Below(8)]), {1, std::min(high, o.place->wide * 1.45), high}});
	}
	parts.insert(parts.end(), out.begin(), out.end());
}

} // namespace rv::art
