// Riverfold: rules for oil rigs at sea.
#include "rvart/harbour.h"
#include "rvart/plane.h"
#include "rvart/ship.h"
#include <algorithm>

namespace rv::art {

namespace {

constexpr V3 PLAIN{1, 1, 1};
void Add(std::vector<Placement> &out, int piece, const Frame &f, V3 tint = PLAIN, V3 stretch = {1, 1, 1}, double scale = 1) { out.push_back({piece, f, scale, tint, stretch}); }

} // namespace

Frame RigPad(const RigArt &rig, const Frame &f)
{
	/* Far from the flame. */
	double way = 1;
	for (const WorksPart &p : rig.parts) if (p.kind == Part::Chimney) way = Dot(p.at - f.o, f.x) > 0 ? -1 : 1;
	const Frame g = f.Moved({way * RIG_PAD_FAR, 0, RIG_PAD_HIGH});
	return way > 0 ? g : g.Turned(Pi);
}

WorksLook BuildRig(const RigArt &rig, const Frame &f)
{
	WorksLook out;
	std::vector<Placement> &s = out.still;
	Random r(rig.seed * 2 + 77);
	constexpr double HX = RIG_HALF_WIDE, HY = RIG_HALF_DEEP;
	const V3 yellow = Rgb(0xF0B32C), steel = Rgb(0xD9583A);
	auto lamp = [&](V3 at, double reach) { out.marks.push_back({Mark::Kind::Lamp, f.At(at), reach}); };

	/* The deck and its rail. */
	for (int i = 0; i < 6; i++) for (int j = 0; j < 4; j++) Add(s, piece::RIG_DECK, f.Moved({-HX + 5 + i * 10, -HY + HY / 4 + j * HY / 2, 0}), PLAIN, {1, HY / 20, 1});
	for (double k : {1.0, -1.0}) {
		for (int i = 0; i < 12; i++) if (i != 4) Add(s, piece::RIG_EDGE, f.Moved({-HX + 2.5 + i * 5, k * HY, 0}).Turned(k * Pi / 2), yellow);
		for (int j = 0; j < 8; j++) Add(s, piece::RIG_EDGE, f.Moved({k * HX, -HY + HY / 8 + j * HY / 4, 0}).Turned(k > 0 ? 0 : Pi), yellow, {1, HY / 20, 1});
		for (double x : {-24.0, 0.0, 24.0}) { Add(s, piece::RIG_LAMP, f.Moved({x, k * (HY - .5), 0}).Turned(k * Pi / 2)); lamp({x, k * (HY - 1.6), 4.6}, 16); }
	}

	/* Four legs down to the bed, with tubes between them. */
	constexpr double LX = 21, LY = 14, UNDER = 2.6;
	const double foot = -std::max(RIG_ABOVE + 3, rig.deep + RIG_ABOVE);
	std::vector<double> z{-UNDER, -RIG_ABOVE + 1.2};
	{ const int n = std::max(1, static_cast<int>(std::ceil((z.back() - foot) / 22))); const double from = z.back(); for (int i = 1; i <= n; i++) z.push_back(from + (foot - from) * i / n); }
	for (double x : {-LX, LX}) for (double y : {-LY, LY}) for (size_t i = 0; i + 1 < z.size(); i++) Add(s, i == 0 ? piece::RIG_LEG : piece::RIG_LEG_WET, f.Moved({x, y, z[i]}), yellow, {1, 1, (z[i] - z[i + 1]) / 10});
	auto tube = [&](V3 a, V3 b, bool wet) { Frame t = f; t.o = f.At((a + b) * .5); t.x = f.Way(Norm(b - a)); t.y = f.Way(Norm(Cross(V3{0, 0, 1}, b - a))); t.z = Cross(t.x, t.y); Add(s, piece::RIG_TUBE, t, wet ? Rgb(0x6F7F6A) : yellow, {Len(b - a) / 10, 1, 1}); };
	for (size_t i = 0; i + 1 < z.size(); i++) {
		const double a = z[i] - .8, b = z[i + 1] + .4;
		const bool wet = i > 0;
		for (double k : {1.0, -1.0}) {
			tube({-LX, k * LY, a}, {LX, k * LY, b}, wet); tube({-LX, k * LY, b}, {LX, k * LY, a}, wet); tube({k * LX, -LY, a}, {k * LX, LY, b}, wet); tube({k * LX, -LY, b}, {k * LX, LY, a}, wet);
			tube({-LX, k * LY, b}, {LX, k * LY, b}, wet); tube({k * LX, -LY, b}, {k * LX, LY, b}, wet);
		}
	}
	/* Pipes from the drill go down in the middle. */
	for (double x : {-1.2, 0.0, 1.2}) Add(s, piece::RIG_TUBE, f.Moved({x, 2, (foot - UNDER) / 2}).Tipped(Pi / 2), Rgb(0x8E979C), {(-UNDER - foot) / 10, .55, .55});

	/* What the rules put on the deck. */
	for (const WorksPart &p : rig.parts) {
		Frame at; at.o = p.at; at = at.Turned(p.turn);
		const V3 q = p.at - f.o;
		const double x = Dot(q, f.x), y = Dot(q, f.y);
		auto fit = [&](double w, double d, double h) { return V3{p.width / w, p.depth / d, p.height / h}; };
		switch (p.kind) {
			case Part::Headframe:
				Add(s, piece::RIG_DERRICK, at, steel, fit(11, 11, 42));
				out.moving.push_back({Mover::Way::Lift, {piece::RIG_BLOCK, at.Moved({0, 0, p.height * .20}), 1, yellow, {1, 1, 1}}, 1.6, p.height * .50, r.Unit() * 20, 0});
				out.marks.push_back({Mark::Kind::Lamp, at.At({0, 0, p.height * .99}), 30});
				break;
			case Part::Hall: {
				/* Its windows look over the water at the end. */
				const Frame g = x > 0 ? at.Turned(Pi) : at;
				Add(s, piece::RIG_HOUSE, g, rig.company, fit(18, 14, 14));
				out.marks.push_back({Mark::Kind::Lamp, g.At({9.6, 0, 2.7}), 8});
				break;
			}
			case Part::Tank: Add(s, piece::RIG_TANK, at.Turned(y > 0 ? 0 : Pi), rig.company, fit(8, 8, 8)); break;
			case Part::Crane: {
				Add(s, piece::RIG_CRANE, at, yellow, fit(5, 5, 20));
				Frame g = at.Turned(y < 0 ? -Pi / 2 : Pi / 2);
				out.moving.push_back({Mover::Way::Swing, {piece::RIG_CRANE_TOP, g.Moved({0, 0, p.height * .5}), 1, yellow, {1, 1, 1}}, .03, .9, r.Unit(), 0});
				break;
			}
			case Part::Chimney: {
				const Frame g = at.Turned(x > 0 ? 0 : Pi);
				Add(s, piece::RIG_FLARE, g, steel, {p.height / 26, 1, p.height / 26});
				out.marks.push_back({Mark::Kind::Flame, g.At({17.0 * p.height / 26, 0, p.height + .1}), 1.0});
				break;
			}
			default: break;
		}
	}
	/* Pipes between them, and things that wait on the deck. */
	auto free = [&](double x, double y, double hx, double hy) { for (const WorksPart &p : rig.parts) { const V3 q = p.at - f.o; if (std::abs(Dot(q, f.x) - x) < p.width / 2 + hx && std::abs(Dot(q, f.y) - y) < p.depth / 2 + hy) return false; } return true; };
	for (double x : {-14.0, -4.0, 6.0, 16.0}) if (free(x, -5.5, 5, .8)) Add(s, piece::RIG_PIPES, f.Moved({x, -5.5, 0}));
	const uint32_t boxes[] = {0xC2422E, 0x2E6E93, 0xE0A02E, 0xEFE6D2, 0x3F8A6A};
	for (int i = 0, made = 0; i < 60 && made < 5; i++) { const double x = r.Around(HX - 6), y = r.Around(HY - 3); const int c = r.Below(5); if (!free(x, y, 4.2, 2.2) || std::abs(y + 5.5) < 3 || (x > -13 && x < -2 && std::abs(y) > HY - 5)) continue; bool far = true; for (const Placement &p : s) if (p.piece == piece::CONTAINER && Len(p.frame.o - f.At({x, y, 0})) < 9) far = false; if (!far) continue; Add(s, piece::CONTAINER, f.Moved({x, y, 0}), Rgb(boxes[c])); made++; }
	for (int i = 0, made = 0; i < 40 && made < 8; i++) { const double x = r.Around(HX - 2), y = r.Around(HY - 2); const double yaw = r.Around(3); if (!free(x, y, 1, 1)) continue; bool far = true; for (const Placement &p : s) if ((p.piece == piece::CONTAINER && Len(p.frame.o - f.At({x, y, 0})) < 6) || (p.piece == piece::RIG_PIPES && std::abs(y + 5.5) < 2)) far = false; if (far) { Add(s, made % 3 == 2 ? piece::CRATES : piece::BARREL, f.Moved({x, y, 0}).Turned(yaw)); made++; } }
	Add(s, piece::GULL, f.Moved({HX - .1, 7, 1.12}));

	/* The place for helicopters, over the water. */
	const Frame pad = RigPad(rig, f);
	Add(s, piece::HELIPAD, pad); Add(s, piece::RIG_PAD_LEGS, pad, yellow);
	for (int i = 0; i < 12; i++) { const double a = Pi / 6 * i; out.marks.push_back({Mark::Kind::Lamp, pad.At({11.8 * std::cos(a), 11.8 * std::sin(a), .15}), 3}); }
	const Frame pole = pad.Moved({-12.6, -8.4, 0});
	Add(s, piece::WINDSOCK_POLE, pole);
	out.moving.push_back({Mover::Way::Swing, {piece::WINDSOCK, pole.Moved({0, 0, WINDSOCK_HIGH}).Turned(.6), 1, PLAIN, {1, 1, 1}}, .11, .35, r.Unit(), 0});

	/* A landing on piles along both sides, with stairs up to the deck. */
	for (double k : {1.0, -1.0}) {
		const Frame line = f.Moved({0, k * (HY + 6), -RIG_ABOVE + DOCK_ABOVE}).Turned(k * Pi / 2); // Its x points to the ships.
		for (int i = 0; i < 16; i++) {
			const double y = -RIG_LANDING / 2 + (i + .5) * RIG_LANDING / 16;
			Add(s, piece::RIG_PIER, line.Moved({0, y, 0}));
			if (i % 2) Add(s, piece::BOLLARD, line.Moved({-.8, y, 0}));
			if (i % 4 == 1) { Add(s, piece::RIG_LAMP, line.Moved({-3.7, y + 3, 0}).Turned(Pi)); out.marks.push_back({Mark::Kind::Lamp, line.At({-2.6, y + 3, 4.6}), 14}); Add(s, piece::RING_POST, line.Moved({-3.6, y - 2, 0})); }
		}
		for (double y : {-6.0, 6.0}) Add(s, piece::RIG_ARM, line.Moved({-2.1, y, 0}), rig.company);
		Add(s, piece::RIG_STAIR, f.Moved({-7.5, k * HY, 0}).Turned(k > 0 ? 0 : Pi), yellow);
	}
	/* Who works on the deck: ways along it where nothing stands, and a few people at their places. */
	auto clear = [&](double x, double y) {
		if (std::abs(x) > HX - 1 || std::abs(y) > HY - 1 || !free(x, y, .8, .8)) return false;
		for (const Placement &p : s) {
			if (p.piece == piece::RIG_DECK || p.piece == piece::RIG_EDGE || p.piece == piece::GULL) continue;
			const V3 d = f.At({x, y, 0}) - p.frame.o;
			if (std::abs(d.z) < 2 && std::abs(Dot(d, p.frame.x)) < (p.piece == piece::RIG_PIPES ? 5.8 : p.piece == piece::CONTAINER ? 4.0 : 1.3) && std::abs(Dot(d, p.frame.y)) < (p.piece == piece::CONTAINER ? 2.2 : 1.4)) return false;
		}
		return true;
	};
	for (bool across : {false, true}) for (double side = -(across ? HX : HY) + 2.6; side < (across ? HX : HY) && out.ways.size() < 4; side += .7) {
		WorksWay way, best;
		const double end = across ? HY : HX;
		for (double t = -end; t <= end + 2; t += 2) {
			if (const double x = across ? side : t, y = across ? t : side; t <= end && clear(x, y)) { way.line.push_back(f.At({x, y, 0})); continue; }
			if (way.line.size() > best.line.size()) best = way;
			way.line.clear();
		}
		if (best.line.size() < 6) continue;
		out.ways.push_back(std::move(best));
		side += 6;
	}
	constexpr Doing DOING[] = {Doing::Hammer, Doing::Sweep, Doing::Look, Doing::Point, Doing::Sweep};
	for (int i = 0; i < 80 && out.crew.size() < std::size(DOING); i++) {
		const double x = r.Around(HX - 2), y = r.Around(HY - 2), yaw = r.In(0, 2 * Pi);
		const Frame at = f.Moved({x, y, 0}).Turned(yaw);
		if (clear(x, y) && std::ranges::none_of(out.crew, [&](const Crew &c) { return Len(c.at.o - at.o) < 6; })) out.crew.push_back({at, DOING[out.crew.size()]});
	}
	return out;
}

std::vector<Placement> SampleRig(Shape &body)
{
	/* Here z = 0 is the deck. */
	body.Quad({-900, -900, -RIG_ABOVE}, {900, -900, -RIG_ABOVE}, {900, 900, -RIG_ABOVE}, {-900, 900, -RIG_ABOVE}, Made(Surface::Glass, 0x2F6C78, .06));
	RigArt rig;
	rig.company = Rgb(0x2C7F86); rig.deep = 40; rig.seed = 5;
	rig.parts = {{Part::Headframe, {0, 2, 0}, 0, 11, 11, 42}, {Part::Hall, {-19, -11, 0}, 0, 18, 14, 14}, {Part::Tank, {19, 12, 0}, 0, 8, 8, 8}, {Part::Tank, {19, -14, 0}, 0, 8, 8, 8}, {Part::Crane, {9, -14, 0}, 0, 5, 5, 20}, {Part::Chimney, {-20, 12, 0}, 0, 3, 3, 26}};
	const Frame f;
	WorksLook look = BuildRig(rig, f);
	std::vector<Placement> out = look.still;
	for (const Mover &m : look.moving) { Placement p = m.part; p.frame = MovedAt(m, 7); out.push_back(p); }
	PlaneArt h; h.plane = Plane::Hoverfly; h.company = Rgb(0xE0A02E); h.turns = .4;
	PosePlane(h, RigPad(rig, f).Turned(2.6), out);
	BoatArt b; b.boat = Boat::Sturgeon; b.company = Rgb(0xA8342E); b.look = Goods::Tank; b.fill = .5;
	Frame at; at.o = {-10, -RIG_HALF_DEEP - 6.5 - SizeOf(b.boat).beam / 2, -RIG_ABOVE};
	PoseBoat(b, at, out);
	std::erase_if(out, [](const Placement &p) { return p.piece < 0; });
	return out;
}

} // namespace rv::art
