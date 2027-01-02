// Riverfold: finds the places for people in the models of vehicles, and makes who is seen behind a window. See board.h.
#include "rvart/board.h"
#include "rvart/plane.h"
#include "rvart/road.h"
#include "rvart/seat.h"
#include "rvart/ship.h"
#include "rvart/train.h"
#include "hull.h"
#include "kit.h"
#include <algorithm>
#include <array>
#include <map>
#include <numeric>

namespace rv::art {

void MakeBoard(Shape &s, int index)
{
	const Paint coat = Made(Surface::Cloth, 0xC8C8C8, .9, true);
	if (index <= piece::SITTER_CAP) { Person(s, {}, coat, Made(Surface::Cloth, index == piece::SITTER_CAP ? 0x3E4654 : 0x6B5440, .9), index == piece::SITTER_CAP); return; }
	/* Darker than outside: they sit behind glass. Flat, in layers of 1 mm. */
	const bool cap = index == piece::WINDOW_FOLK_CAP;
	const auto round = [&](double y, double z, double ry, double rz, double x, const Paint &paint) {
		constexpr int N = 14;
		for (int i = 0; i < N; i++) { const double a = 2 * Pi * i / N, b = 2 * Pi * (i + 1) / N; s.Tri({x, y, z}, {x, y + ry * std::cos(a), z + rz * std::sin(a)}, {x, y + ry * std::cos(b), z + rz * std::sin(b)}, paint); }
	};
	const V3 body[] = {{0, -.33, 0}, {0, .33, 0}, {0, .34, .20}, {0, .30, .36}, {0, .20, .45}, {0, .08, .49}, {0, -.08, .49}, {0, -.20, .45}, {0, -.30, .36}, {0, -.34, .20}};
	for (size_t i = 2; i < std::size(body); i++) s.Tri(body[0], body[i - 1], body[i], coat.Times(.62));
	const Paint skin = Made(Surface::Plain, cap ? 0x8A6248 : 0xB08868, .8), hair = Made(Surface::Cloth, cap ? 0x39404C : 0x46352A, .9);
	s.Quad({.001, -.07, .46}, {.001, .07, .46}, {.001, .07, .60}, {.001, -.07, .60}, skin.Times(.85));
	round(0, .77, .155, .20, .001, hair); round(0, .73, .135, .175, .002, skin);
	if (cap) s.Quad({.003, -.19, .83}, {.003, .19, .83}, {.003, .15, .97}, {.003, -.15, .97}, hair);
	else s.Quad({.003, -.13, .84}, {.003, .13, .84}, {.003, .10, .93}, {.003, -.10, .93}, hair);
}

namespace {

/** What a look along y meets from the side `k`: the first glass, and the first thing of all, which can be a bar before it. */
struct Met { bool glass = false; double y = -1e9, first = -1e9; V3 n; };

/** `eyes`: of the drivers, who have the front alone, each with the way that they look: 1 or -1 along x. */
std::vector<BoardPlace> Find(int body, const std::vector<std::pair<V3, double>> &eyes, double room)
{
	std::vector<BoardPlace> out;
	std::vector<Frame> seats;
	open_seats = &seats; const Shape s = MakePiece(body); open_seats = nullptr;
	for (const Frame &f : seats) { BoardPlace p; p.at = f; out.push_back(p); }
	const auto ahead = [&](double x, double z) { return std::any_of(eyes.begin(), eyes.end(), [&](const auto &e) { return std::abs(z - e.first.z) < 1.6 && (x - e.first.x) * e.second > -room; }); };
	for (const double k : {1.0, -1.0}) {
		std::vector<const Triangle *> side, panes;
		for (const Triangle &t : s.triangles) {
			const V3 c = Cross(t.p[1] - t.p[0], t.p[2] - t.p[0]); const double l = Len(c);
			if (l < 1e-9 || c.y * k < .05 * l) continue;
			side.push_back(&t);
			if (t.paint.surface == Surface::Glass && c.y * k > .75 * l) panes.push_back(&t);
		}
		const auto look = [&](double x, double z) {
			Met m;
			for (const Triangle *t : side) {
				const V3 *p = t->p; const auto edge = [&](const V3 &a, const V3 &b) { return (b.x - a.x) * (z - a.z) - (b.z - a.z) * (x - a.x); };
				const double a = edge(p[1], p[2]), b = edge(p[2], p[0]), c = edge(p[0], p[1]), all = a + b + c;
				if (std::abs(all) < 1e-12 || a * all < 0 || b * all < 0 || c * all < 0) continue;
				const double y = (a * p[0].y + b * p[1].y + c * p[2].y) / all * k;
				m.first = std::max(m.first, y);
				if (t->paint.surface == Surface::Glass && y > m.y) { m.glass = true; m.y = y; m.n = Norm(Cross(p[1] - p[0], p[2] - p[0])); }
			}
			return m;
		};
		/* Triangles that touch are one window. */
		std::vector<size_t> up(panes.size()); std::iota(up.begin(), up.end(), 0);
		const auto top = [&](size_t i) { while (up[i] != i) i = up[i] = up[up[i]]; return i; };
		std::map<std::array<long, 3>, size_t> at;
		for (size_t i = 0; i < panes.size(); i++) for (const V3 &p : panes[i]->p) {
			const auto [it, fresh] = at.try_emplace({std::lround(p.x * 500), std::lround(p.y * 500), std::lround(p.z * 500)}, i);
			if (!fresh) up[top(i)] = top(it->second);
		}
		struct Box { double x0 = 1e9, x1 = -1e9, z0 = 1e9, z1 = -1e9; };
		std::map<size_t, Box> windows;
		for (size_t i = 0; i < panes.size(); i++) { Box &b = windows[top(i)]; for (const V3 &p : panes[i]->p) { b.x0 = std::min(b.x0, p.x); b.x1 = std::max(b.x1, p.x); b.z0 = std::min(b.z0, p.z); b.z1 = std::max(b.z1, p.z); } }
		const size_t first = out.size();
		for (const auto &[root, b] : windows) {
			const double w = b.x1 - b.x0, h = b.z1 - b.z0;
			if (w < .22 || h < .24) continue;
			const int n = std::max(1, static_cast<int>(w / .62));
			for (int i = 0; i < n; i++) {
				const double x = b.x0 + w * (i + .5) / n;
				if (ahead(x, (b.z0 + b.z1) / 2)) continue;
				for (double high : {.62, .54, .46, .38, .30, .24}) {
					if (high > h * .97) continue;
					const double wide = std::min({high * .69, w / n * .94});
					const double z = b.z0 + std::min(.02, (h - high) / 2);
					const Met m = look(x, z + high * .5);
					if (!m.glass || m.first > m.y + .15) continue;
					/* The glass must be flat enough, and what is not on glass must lie behind its frame. */
					BoardPlace p; p.at = Frame{}.Turned(std::atan2(m.n.y, m.n.x)).Tipped(-std::asin(std::clamp(m.n.z, -1.0, 1.0)));
					p.high = high; p.wide = wide; p.at.o = V3{x, m.y * k, z + high * .5} - p.at.z * (high * .5);
					struct Spot { V3 at; Met met; }; std::vector<Spot> spots; double most = 0; int seen = 0; bool fits = true;
					for (double u : {-.48, 0.0, .48}) for (double v : {.02, .25, .5, .75, .97}) {
						if (v > .6 && u != 0) continue; // Beside the head.
						const V3 q = p.at.At({0, u * wide, v * high}); const Met g = look(q.x, q.z); spots.push_back({q, g});
						const double over = (g.y - q.y * k) * std::abs(p.at.x.y);
						if (g.glass && g.first < g.y + .15 && std::abs(over) < .08) { seen += g.first < g.y + .01; most = std::max(most, over); }
					}
					p.at = p.at.Moved({most + .012, 0, 0});
					for (const Spot &q : spots) if (q.met.first < (q.at.y * k + (most + .012) * std::abs(p.at.x.y)) - .10) fits = false;
					for (const Spot &q : spots) if (!q.met.glass && q.met.first < q.at.y * k + most + .012) fits = false;
					if (!fits || seen < 6) continue;
					/* Glass that is there twice gives one person. */
					if (std::none_of(out.begin() + first, out.end(), [&](const BoardPlace &o) { return std::abs(o.at.o.x - p.at.o.x) < (o.wide + p.wide) * .45 && std::abs(o.at.o.z - p.at.o.z) < .3; })) out.push_back(p);
					break;
				}
			}
		}
	}
	return out;
}

} // namespace

std::vector<std::pair<int, std::vector<BoardPlace>>> FindBoards()
{
	std::map<int, std::vector<BoardPlace>> all;
	const auto add = [&](const std::vector<Placement> &parts, const Seat &seat, const Frame &at, double room) {
		/* Who drives back sits as far from the other end. */
		double low = 1e9, high = -1e9;
		if (seat.both) for (const Placement &p : parts) if (p.piece >= 0) for (const Triangle &t : MakePiece(p.piece).triangles) { const double x = Dot(p.frame.At(t.p[0]) - at.o, at.x); low = std::min(low, x); high = std::max(high, x); }
		for (const Placement &p : parts) {
			if (p.piece < 0 || all.contains(p.piece)) continue;
			std::vector<std::pair<V3, double>> eyes;
			const double way = Dot(at.x, p.frame.x) < 0 ? -1 : 1;
			const auto add = [&](V3 e, double k) { const V3 d = at.At(e) - p.frame.o; eyes.push_back({{Dot(d, p.frame.x), Dot(d, p.frame.y), Dot(d, p.frame.z)}, k}); };
			if (seat.cab != Cab::None) { add(seat.eye, way); if (seat.both) add({low + high - seat.eye.x, 0, seat.eye.z}, -way); }
			all[p.piece] = Find(p.piece, eyes, room);
		}
	};
	for (int i = 0; i < static_cast<int>(Road::End); i++) { RoadArt a; a.road = static_cast<Road>(i); std::vector<V3> h; for (double d : HoldsOf(a.road)) h.push_back({-d, 0, 0}); std::vector<Placement> v; PoseRoad(a, h, 0, v); add(v, SeatOf(a.road), SeatFrame(a.road, h), .9); }
	for (int i = 0; i < static_cast<int>(Car::End); i++) for (bool toy : {false, true}) { CarArt a; a.car = static_cast<Car>(i); a.toy = toy; const double d = SizeOf(a.car).pivot; const Frame f = Frame{}.Moved({d, 0, 0}), b = Frame{}.Moved({-d, 0, 0}); std::vector<Placement> v; PoseCar(a, f, b, 0, v); add(v, SeatOf(a.car), BodyOf(a, f, b), .9); }
	for (int i = 0; i < static_cast<int>(Boat::End); i++) { BoatArt a; a.boat = static_cast<Boat>(i); a.look = Goods::People; std::vector<Placement> v; PoseBoat(a, {}, v); add(v, SeatOf(a.boat), BodyOf(a, {}), 3); }
	for (int i = 0; i < static_cast<int>(Plane::End); i++) { PlaneArt a; a.plane = static_cast<Plane>(i); std::vector<Placement> v; PosePlane(a, {}, v); add(v, SeatOf(a.plane), {}, .9); }
	std::vector<std::pair<int, std::vector<BoardPlace>>> out;
	for (auto &[body, places] : all) if (!places.empty()) out.push_back({body, std::move(places)});
	return out;
}

} // namespace rv::art
