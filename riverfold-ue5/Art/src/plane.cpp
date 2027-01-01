// Riverfold: rules for aircraft.
#include "plane_plan.h"
#include <algorithm>

namespace rv::art {

const PlanePlan &PlanOf(Plane plane)
{
	static const std::vector<PlanePlan> all = [] {
		std::vector<PlanePlan> v(static_cast<size_t>(Plane::End));
		auto at = [&](Plane b) -> PlanePlan & { return v[static_cast<size_t>(b)]; };
		const int three = piece::PROP_THREE, two = piece::PROP_TWO, four = piece::PROP_FOUR;
		{ PlanePlan &p = at(Plane::Dandelion); p.size = {12, 15, 4.5}; p.screws = {{{5.72, 0, 2.25}, 1.5, two, false}}; p.legs = {{1.9, 1.25, .80, 2}, {1.9, -1.25, .80, 2}}; p.fixed = true; p.tip = {.9, 7.3, 4.0}; p.tail = {-5.9, 0, 2.5}; p.door = {-1.2, .75, 1.75}; p.beacon = 3.2; p.sit = .13; }
		{ PlanePlan &p = at(Plane::Lapwing); p.size = {19, 25, 6}; p.screws = {{{9.3, 0, 2.55}, 1.6, two, false}, {{5.2, 3.9, 2.35}, 1.6, two, false}, {{5.2, -3.9, 2.35}, 1.6, two, false}}; p.legs = {{3.2, 3.9, 1.1, 2}, {3.2, -3.9, 1.1, 2}}; p.fixed = true; p.tip = {2.4, 12.3, 4.35}; p.tail = {-9.3, 0, 3.4}; p.door = {-3.6, 1.1, 1.55}; p.beacon = 4.2; p.sit = .10; }
		{ PlanePlan &p = at(Plane::Curlew); p.size = {24, 30, 8}; p.screws = {{{6.6, 4.6, 3.0}, 2.0, three, true}, {{6.6, -4.6, 3.0}, 2.0, three, false}}; p.legs = {{9.2, 0, .9, 2}, {1.0, 4.6, 1.15, 2}, {1.0, -4.6, 1.15, 2}}; p.tip = {1.2, 14.8, 3.6}; p.tail = {-11.8, 0, 4.0}; p.door = {-6.4, 1.4, 2.2}; p.beacon = 4.7; }
		{ PlanePlan &p = at(Plane::Stork); p.size = {32, 40, 11}; for (double y : {5.4, 10.6}) for (double k : {1.0, -1.0}) p.screws.push_back({{y < 8 ? 7.3 : 6.7, k * y, 5.3}, 2.15, four, k > 0}); p.legs = {{11.6, 0, 1.0, 2}, {1.6, 2.1, 1.25, 4}, {1.6, -2.1, 1.25, 4}}; p.tip = {2.0, 19.8, 5.9}; p.tail = {-15.7, 0, 5.4}; p.door = {9.4, 1.95, 1.7}; p.beacon = 5.7; }
		{ PlanePlan &p = at(Plane::Goldfinch); p.size = {30, 27, 9}; p.legs = {{10.6, 0, 1.0, 2}, {-1.8, 2.6, 1.15, 2}, {-1.8, -2.6, 1.15, 2}}; p.jets = {{{-6.4, 2.45, 3.7}, .72, 4.2}, {{-6.4, -2.45, 3.7}, .72, 4.2}}; p.tip = {-5.4, 13.3, 3.1}; p.tail = {-14.7, 0, 4.0}; p.door = {10.0, 1.4, 2.4}; p.beacon = 4.5; }
		{ PlanePlan &p = at(Plane::Swan); p.size = {46, 43, 13}; p.legs = {{16.6, 0, 1.35, 2}, {-1.6, 3.2, 1.45, 4}, {-1.6, -3.2, 1.45, 4}}; for (double k : {1.0, -1.0}) { p.jets.push_back({{5.6, k * 7.2, 2.3}, .92, 4.6}); p.jets.push_back({{.8, k * 13.0, 2.75}, .92, 4.6}); } p.tip = {-9.2, 21.3, 4.9}; p.tail = {-22.7, 0, 5.2}; p.door = {17.0, 1.75, 3.5}; p.beacon = 5.9; }
		{ PlanePlan &p = at(Plane::Arrowtail); p.size = {60, 26, 12}; p.legs = {{12.5, 0, 1.6, 2}, {-8.6, 3.6, 1.6, 4}, {-8.6, -3.6, 1.6, 4}}; for (double k : {1.0, -1.0}) for (double y : {4.4, 6.3}) p.jets.push_back({{-9.6, k * y, 3.3}, .80, 9.2}); p.tip = {-20.5, 12.8, 4.3}; p.tail = {-29.6, 0, 5.0}; p.door = {17.4, 1.35, 4.4}; p.beacon = 6.6; }
		{ PlanePlan &p = at(Plane::Wren); p.size = {38, 34, 12}; p.legs = {{13.4, 0, 1.15, 2}, {-.2, 2.9, 1.35, 2}, {-.2, -2.9, 1.35, 2}}; p.jets = {{{5.6, 5.8, 2.05}, 1.20, 4.4}, {{5.6, -5.8, 2.05}, 1.20, 4.4}}; p.tip = {-5.4, 16.8, 4.9}; p.tail = {-18.7, 0, 5.2}; p.door = {13.2, 1.85, 3.2}; p.beacon = 5.8; }
		{ PlanePlan &p = at(Plane::Oriole); p.size = {62, 58, 17}; p.legs = {{21.5, 0, 1.75, 2}, {0, 4.6, 1.85, 4}, {0, -4.6, 1.85, 4}}; p.jets = {{{8.6, 10.2, 3.05}, 1.65, 6.2}, {{8.6, -10.2, 3.05}, 1.65, 6.2}, {{-17.6, 0, 9.5}, 1.5, 11}}; p.tip = {-10.6, 28.7, 6.9}; p.tail = {-30.7, 0, 7.0}; p.door = {21.8, 2.85, 4.9}; p.beacon = 8.6; }
		{ PlanePlan &p = at(Plane::Mastodon); p.size = {66, 60, 18}; p.legs = {{21.0, 0, 1.75, 2}, {-.6, 2.2, 1.8, 4}, {-.6, -2.2, 1.8, 4}, {-4.7, 2.2, 1.8, 4}, {-4.7, -2.2, 1.8, 4}}; for (double k : {1.0, -1.0}) { p.jets.push_back({{9.0, k * 11.2, 3.0}, 1.5, 6.0}); p.jets.push_back({{1.6, k * 20.0, 3.7}, 1.5, 6.0}); } p.tip = {-13.0, 29.7, 7.4}; p.tail = {-32.9, 0, 6.9}; p.door = {17.5, 3.1, 4.9}; p.beacon = 8.5; }
		{ PlanePlan &p = at(Plane::Bumblebee); p.size = {12, 11, 4}; p.screws = {}; p.fixed = true; p.rotor = {.5, 0, 3.45}; p.rotor_r = 5.45; p.tip = {.9, .85, 1.5}; p.tail = {-5.1, 0, 2.4}; p.door = {1.4, .8, .75}; p.beacon = 3.0; }
		{ PlanePlan &p = at(Plane::Hoverfly); p.size = {19, 17, 5.5}; p.fixed = true; p.legs = {{5.0, 0, .55, 2}, {-.9, 1.35, .62, 2}, {-.9, -1.35, .62, 2}}; p.rotor = {1.0, 0, 4.7}; p.rotor_r = 8.4; p.tip = {-.8, 1.7, 1.6}; p.tail = {-8.3, 0, 4.4}; p.door = {2.6, 1.25, 1.1}; p.beacon = 4.2; }
		{ PlanePlan &p = at(Plane::PaperDart); p.size = {12, 11, 4}; p.screws = {{{-5.72, 0, 2.05}, .15, piece::PINWHEEL, false}}; p.fixed = true; p.tip = {-4.9, 5.1, 2.9}; p.tail = {-5.6, 0, 3.9}; p.door = {.4, .8, 2.1}; p.beacon = 3.1; }
		{ PlanePlan &p = at(Plane::RubberBand); p.size = {19, 25, 6}; p.screws = {{{9.15, 0, 2.45}, 1.75, two, false}}; p.fixed = true; p.tip = {2.0, 12.4, 5.0}; p.tail = {-8.6, 0, 3.2}; p.door = {-3.9, .85, 2.0}; p.beacon = 4.1; }
		{ PlanePlan &p = at(Plane::PencilJet); p.size = {38, 34, 12}; p.legs = {{12.0, 0, 1.0, 2}, {-1.2, 2.7, 1.25, 2}, {-1.2, -2.7, 1.25, 2}}; p.jets = {{{3.6, 6.4, 1.75}, 1.05, 4.2}, {{3.6, -6.4, 1.75}, 1.05, 4.2}}; p.tip = {-4.4, 16.9, 3.8}; p.tail = {-18.6, 0, 3.9}; p.door = {9.2, 1.7, 3.6}; p.beacon = 5.8; }
		{ PlanePlan &p = at(Plane::PiggyBank); p.size = {32, 40, 11}; for (double y : {5.6, 10.8}) for (double k : {1.0, -1.0}) p.screws.push_back({{y < 8 ? 5.6 : 5.0, k * y, 6.9}, 2.1, three, k > 0}); p.legs = {{10.4, 0, 1.0, 2}, {-1.2, 2.3, 1.15, 4}, {-1.2, -2.3, 1.15, 4}}; p.tip = {1.2, 19.9, 8.0}; p.tail = {-15.7, 0, 5.8}; p.door = {8.4, 2.4, 2.6}; p.beacon = 7.8; }
		{ PlanePlan &p = at(Plane::Whirligig); p.size = {12, 11, 4}; p.fixed = true; p.rotor = {1.0, 0, 3.62}; p.rotor_r = 4.95; p.tip = {1.0, 1.36, 1.5}; p.tail = {-5.0, 0, 2.36}; p.door = {1.0, 1.3, 1.2}; p.beacon = 3.1; }
		for (Plane low : {Plane::Goldfinch, Plane::Swan, Plane::Wren, Plane::Oriole, Plane::PencilJet, Plane::PiggyBank}) at(low).low = true;
		PlanNew(v);
		return v;
	}();
	return all[std::min(static_cast<size_t>(plane), all.size() - 1)];
}

int BodyPiece(Plane plane) { return plane == Plane::Marabou ? piece::CONDOR : plane > Plane::Whirligig ? piece::SPARROW + static_cast<int>(plane) - static_cast<int>(Plane::Sparrow) - (plane > Plane::Marabou) : plane > Plane::Hoverfly ? piece::PAPER_DART + static_cast<int>(plane) - static_cast<int>(Plane::PaperDart) : piece::DANDELION + static_cast<int>(plane); }
PlaneSize SizeOf(Plane plane) { return PlanOf(plane).size; }
bool HasJets(Plane plane) { return !PlanOf(plane).jets.empty(); }

Frame Stance(const PlaneArt &a, const Frame &f)
{
	const PlanePlan &p = PlanOf(a.plane);
	if (p.sit == 0 || a.ground <= 0) return f;
	const double x = p.legs[0].x;
	return f.Moved({x, 0, 0}).Tipped(-p.sit * std::min(1.0, a.ground)).Moved({-x, 0, 0});
}

void PosePlane(const PlaneArt &a, const Frame &frame, std::vector<Placement> &out)
{
	const PlanePlan &p = PlanOf(a.plane);
	const Frame f = Stance(a, frame);
	auto add = [&](int piece, const Frame &g, V3 stretch = {1, 1, 1}, double scale = 1) { out.push_back({piece, g, scale, a.company, stretch}); };
	add(BodyPiece(a.plane), f);
	const double gear = p.fixed ? 1 : std::clamp(a.gear, 0.0, 1.0);
	for (const Screw &w : p.screws) {
		const Frame arm = p.tilt > 0 ? f.Moved(w.at).Tipped(-gear * Pi / 2) : f.Moved(w.at);
		if (p.tilt > 0) add(piece::TILT_ENGINE, arm);
		add(w.piece, arm.Moved({p.tilt, 0, 0}).Rolled((w.left ? -1 : 1) * a.turns + w.at.y), {1, 1, 1}, w.r);
	}
	if (p.engine >= 0) for (const Jet &j : p.jets) if (j.at.y != 0) add(p.engine, f.Moved(j.at), {1, 1, 1}, j.r);
	if (a.plane == Plane::Condor || a.plane == Plane::Marabou) add(a.plane == Plane::Condor ? piece::WIDE_WINDOWS : piece::CARGO_DOOR, f);
	for (const Leg &l : p.legs) {
		/* They fold up around their top, to the back. */
		const bool low = l.y != 0 && p.low;
		const double top = (low ? 2.05 : 2.6) * l.scale;
		add(gear < .05 ? -1 : l.wheels == 6 ? piece::GEAR_SIX : l.wheels == 4 ? (low ? piece::GEAR_FOUR_LOW : piece::GEAR_FOUR) : low ? piece::GEAR_TWO_LOW : piece::GEAR_TWO, f.Moved({l.x, l.y, top}).Tipped((1 - gear) * Pi / 2).Moved({0, 0, -top}), {1, 1, 1}, l.scale);
	}
	if (p.rotor_r > 0) {
		const bool small = p.size.length < 15;
		add(p.blades >= 0 ? p.blades : small ? piece::ROTOR_TWO : piece::ROTOR_FOUR, f.Moved(p.rotor).Turned(a.turns), {1, 1, 1}, p.rotor_r);
		const Frame side = f.Moved(p.tail + V3{.15, small ? -.28 : -.45, 0}).Turned(-Pi / 2);
		add(small ? piece::PROP_TWO : piece::PROP_FOUR, side.Rolled(a.turns * 4.1), {1, 1, 1}, small ? .85 : 1.05);
	}
	const double open = std::clamp(a.open, 0.0, 1.0);
	if (a.plane == Plane::Stork) add(piece::STORK_RAMP, f.Moved({-5.4, 0, 1.62}).Tipped(-open * .20));
	if (a.plane == Plane::Mastodon) add(piece::MASTODON_NOSE, f.Moved({24.0, 0, 8.6}).Tipped(-open * 1.35));
	if (a.plane == Plane::Pelican) for (double k : {1.0, -1.0}) add(k > 0 ? piece::PELICAN_LEFT : piece::PELICAN_RIGHT, f.Moved({PELICAN_HINGE.x, k * PELICAN_HINGE.y, 0}).Turned(k * open * 2.0));
	if (a.plane == Plane::Dove) add(piece::DOVE_NOSE, f.Moved(DOVE_HINGE).Tipped(-open * 1.45));
}

std::vector<PlaneMark> MarksOf(Plane plane)
{
	using Kind = PlaneMark::Kind;
	const PlanePlan &p = PlanOf(plane);
	std::vector<PlaneMark> out;
	out.reserve(24);
	out.push_back({Kind::Left, p.tip, .12});
	out.push_back({Kind::Right, {p.tip.x, -p.tip.y, p.tip.z}, .12});
	out.push_back({Kind::Tail, p.tail, .10});
	out.push_back({Kind::Beacon, {0, 0, p.beacon}, .12});
	out.push_back({Kind::Landing, {p.size.length * .42, 0, p.door.z * .7}, .3});
	const int rooms = std::max(1, static_cast<int>(p.size.length / 14));
	for (int i = 0; i < rooms; i++) out.push_back({Kind::Inside, {(rooms - 1) * 5.0 - i * 10.0, 0, p.door.z + 1.2}, 4});
	for (const Jet &j : p.jets) out.push_back({Kind::Engine, j.at + V3{-j.length - .4, 0, 0}, j.r * .7});
	for (const Screw &w : p.screws) out.push_back({Kind::Engine, V3{std::max(w.at.x - 1.6, -p.size.length / 2), w.at.y, w.at.z - .5}, .15});
	out.push_back({Kind::Door, p.door, 1});
	return out;
}

std::vector<Placement> SamplePlanes(int look, Shape &body)
{
	const V3 green = Rgb(0x2F6B5E), red = Rgb(0xC23B2C), blue = Rgb(0x2E5E93), gold = Rgb(0xE0A02E), teal = Rgb(0x2C8C8C);
	struct Row { PlaneArt art; double x, y, z; };
	std::vector<Row> rows;
	switch (look) {
		case 0: rows = {{{Plane::Dandelion, red}, 4, -9, 0}, {{Plane::Lapwing, green}, 0, 13, 0}}; break;
		case 1: rows = {{{Plane::Curlew, blue}, 6, -14, 0}, {{Plane::Stork, gold, 0, 1, 1, 1}, 0, 24, 0}}; break;
		case 2: rows = {{{Plane::Goldfinch, gold}, 8, -18, 0}, {{Plane::Swan, blue}, 0, 21, 0}}; break;
		case 3: rows = {{{Plane::Arrowtail, red}, 0, 16, 0}, {{Plane::Bumblebee, gold, .4}, 16, -14, 0}, {{Plane::Hoverfly, teal, .5}, -4, -14, 0}}; break;
		case 4: rows = {{{Plane::Wren, teal}, 10, -24, 0}, {{Plane::Oriole, red}, 0, 26, 0}}; break;
		default: rows = {{{Plane::Mastodon, blue, 0, 1, 1, 1}, 0, 0, 0}}; break;
	}
	std::vector<Placement> out;
	for (const Row &r : rows) { Frame f; f.o = {r.x, r.y, r.z}; PosePlane(r.art, f, out); }
	const Paint land = Made(Surface::Plain, 0x86A552, .95), slab = Made(Surface::Stone, 0xBDB6A8, .9);
	Random r(4);
	for (int i = -11; i < 11; i++) for (int j = -11; j < 11; j++) body.Quad({i * 6.0 + .03, j * 6.0 + .03, 0}, {i * 6.0 + 5.97, j * 6.0 + .03, 0}, {i * 6.0 + 5.97, j * 6.0 + 5.97, 0}, {i * 6.0 + .03, j * 6.0 + 5.97, 0}, slab.Times(r.In(.93, 1.05)));
	body.Quad({-400, -400, -.05}, {400, -400, -.05}, {400, 400, -.05}, {-400, 400, -.05}, land);
	std::erase_if(out, [](const Placement &p) { return p.piece < 0; });
	return out;
}

} // namespace rv::art
