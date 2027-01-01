// Riverfold: rules for ships.
#include "ship_plan.h"
#include "cargo.h"
#include <algorithm>
#include <cmath>

namespace rv::art {

const ShipPlan &PlanOf(Boat boat)
{
	static const std::vector<ShipPlan> all = [] {
		std::vector<ShipPlan> v(static_cast<size_t>(Boat::End));
		auto at = [&](Boat b) -> ShipPlan & { return v[static_cast<size_t>(b)]; };
		{ ShipPlan &p = at(Boat::Otter); p.size = {26, 6, 1.2, 6}; p.holds = {{-.2, 8.6, 1.85, .9}}; p.funnels = {{{-6.0, 0, 2.7}, .42, 2.75, .03, 1, false}}; p.lamp = {9.6, 0, 4.4}; p.bridge = {-3.5, 0, 3.8}; p.wing = 1.3; p.back = -8.5; }
		{ ShipPlan &p = at(Boat::Beaver); p.size = {54, 6, 1.2, 6}; p.holds = {{-12.6, -1.2, 2.2, 1.2}, {.2, 11.6, 2.2, 1.2}, {13.0, 20.4, 2.2, 1.2}}; p.funnels = {{{-19.6, 1.3, 3.4}, .16, 1.3, 0, 1, false}}; p.radars = {{-16.6, 0, 5.45}}; p.lamp = {22.6, 0, 4.4}; p.bridge = {-16.5, 0, 4.3}; p.wing = 1.9; p.back = -24; }
		{ ShipPlan &p = at(Boat::Duckling); p.size = {24, 6, 1.2, 6}; p.funnels = {{{-1.2, 0, 3.25}, .27, 2.48, .02, 1, false}}; p.lamp = {2.6, 0, 5.5}; p.bridge = {2.5, 0, 4.4}; p.wing = 1.2; p.back = -7; }
		{ ShipPlan &p = at(Boat::Puffin); p.size = {46, 11, 3, 16}; p.funnels = {{{.4, 0, 4.4}, 1.0, 7.4, .05, 1, false}}; p.paddles = {{0, 4.45, 1.75}, {0, -4.45, 1.75}}; p.lamp = {14, 0, 10}; p.bridge = {4.6, 0, 5.9}; p.wing = 3.4; p.back = -16; }
		{ ShipPlan &p = at(Boat::Gannet); p.size = {58, 11, 3, 16}; p.funnels = {{{-3, 0, 8.05}, 1.6, 4.3, .12, .68, false}}; p.radars = {{8.2, 0, 11.35}}; p.lamp = {6.6, 0, 13.6}; p.bridge = {9.2, 0, 9.4}; p.wing = 4.5; p.back = -23; }
		{ ShipPlan &p = at(Boat::Albatross); p.size = {108, 18, 6, 28}; p.funnels = {{{-23, 0, 14.0}, 3.4, 7.4, .22, .62, true}}; p.radars = {{20.5, 0, 17.9}, {17.2, 0, 21.2}}; p.lamp = {17.2, 0, 23}; p.bridge = {21, 0, 15.5}; p.wing = 8.5; p.back = -47; }
		{ ShipPlan &p = at(Boat::Skimmer); p.size = {40, 15, .4, 12}; p.radars = {{9, 0, 8.6}}; p.screws = {{-13.6, 4.0, 8.4}, {-13.6, -4.0, 8.4}}; p.lamp = {8, 0, 9}; p.bridge = {11, 0, 7}; p.wing = 7; p.back = -14; }
		{ ShipPlan &p = at(Boat::Walrus); p.size = {56, 11, 3, 16}; p.holds = {{5.0, 17.0, 3.0, 2.4}, {-11.6, .4, 3.0, 2.4}}; p.goods = 1.3; p.funnels = {{{-19.6, 0, 7.2}, 1.0, 5.8, .04, 1, false}}; p.lamp = {2.7, 0, 12}; p.bridge = {-15.5, 0, 8.6}; p.wing = 4.6; p.back = -24; }
		{ ShipPlan &p = at(Boat::Narwhal); p.size = {98, 18, 6, 28}; p.holds = {{23.4, 34.6, 5.0, 4.4}, {8.4, 19.6, 5.0, 4.4}, {-6.6, 4.6, 5.0, 4.4}, {-21.6, -10.4, 5.0, 4.4}}; p.goods = 1.8; p.cranes = {{21.5, 0, 9.6}, {6.5, 0, 9.6}, {-8.5, 0, 9.6}}; p.funnels = {{{-39.5, 0, 12.9}, 2.3, 6.8, .10, .75, false}}; p.radars = {{-29.4, 0, 16.7}}; p.lamp = {-31, 0, 23}; p.bridge = {-29, 0, 14.4}; p.wing = 8.4; p.back = -44; }
		{ ShipPlan &p = at(Boat::BlueWhale); p.size = {185, 26, 8.5, 35}; for (int i = 0; i < 7; i++) p.holds.push_back({-50 + i * 17.7, -35.6 + i * 17.7, 7.4, 6.4}); p.goods = 2.4; p.funnels = {{{-78.5, 0, 18.1}, 3.6, 9, .06, .7, true}}; p.radars = {{-65, 0, 27.6}, {-67, 0, 31.2}}; p.lamp = {-67, 0, 32.6}; p.bridge = {-65, 0, 25}; p.wing = 12.4; p.back = -82; }
		{ ShipPlan &p = at(Boat::Herring); p.size = {54, 11, 3, 16}; p.funnels = {{{-19.6, 0, 6.95}, .95, 5.6, .04, 1, false}}; p.lamp = {6, 0, 12.4}; p.bridge = {-14.5, 0, 8.3}; p.wing = 4.5; p.back = -23; }
		{ ShipPlan &p = at(Boat::Sturgeon); p.size = {124, 18, 6, 28}; p.funnels = {{{-53, 0, 13.1}, 2.6, 7.2, .12, .7, true}}; p.radars = {{-41.4, 0, 19.7}, {-43.5, 0, 22.6}}; p.lamp = {-43.5, 0, 24.5}; p.bridge = {-41, 0, 17.4}; p.wing = 8.4; p.back = -57; }
		{ ShipPlan &p = at(Boat::PaperBoat); p.size = {24, 6, 1.2, 6}; p.lamp = {2.6, 0, 5.62}; p.bridge = {1.0, 0, 3.4}; p.wing = 1.3; p.back = -7; }
		{ ShipPlan &p = at(Boat::Teacup); p.size = {58, 11, 3, 16}; p.funnels = {{{-9.6, 1.4, 8.2}, .42, 5.6, .12, 1, false}}; p.lamp = {9.2, 0, 14.4}; p.bridge = {3.6, 0, 9.2}; p.wing = 2.5; p.back = -13; }
		{ ShipPlan &p = at(Boat::Bathtub); p.size = {54, 6, 1.2, 6}; p.holds = {{-13.6, 19.8, 2.15, 1.25}}; p.funnels = {{{-22.4, 0, 3.1}, .26, 1.9, .04, 1, false}}; p.lamp = {-16.6, 0, 5.5}; p.bridge = {-17, 0, 4.2}; p.wing = 1.4; p.back = -23; }
		{ ShipPlan &p = at(Boat::ToyCrate); p.size = {98, 18, 6, 28}; p.holds = {{23.4, 34.6, 5.0, 4.4}, {8.4, 19.6, 5.0, 4.4}, {-6.6, 4.6, 5.0, 4.4}, {-21.6, -10.4, 5.0, 4.4}}; p.goods = 1.8; p.cranes = {{21.5, 0, 9.6}, {6.5, 0, 9.6}, {-8.5, 0, 9.6}}; p.funnels = {{{-39.2, 0, 10.3}, 1.9, 9.6, .02, 1, false}}; p.radars = {{-31.4, 0, 20.2}}; p.lamp = {-37.5, 0, 25}; p.bridge = {-30, 0, 15.6}; p.wing = 7.8; p.back = -43; }
		{ ShipPlan &p = at(Boat::Bottle); p.size = {54, 11, 3, 16}; p.funnels = {{{-19.6, 0, 8.2}, .85, 3.8, 0, 1, false}}; p.lamp = {-15.2, 0, 15.2}; p.bridge = {-15, 0, 9.4}; p.wing = 4.2; p.back = -22; }
		/* Later ones. */
		{ ShipPlan &p = at(Boat::Porpoise); p.size = {72, 11, 3, 16}; p.holds = {{9.2, 24.2, 3.7, 2.5}, {-13.2, 1.8, 3.7, 2.5}}; p.goods = 1.5; p.funnels = {{{-30.0, 0, 10.0}, 1.0, 2.9, .10, .8, true}}; p.radars = {{-22.6, 0, 13.0}}; p.lamp = {26.6, 0, 14.6}; p.bridge = {-22, 0, 11}; p.wing = 4.8; p.back = -32; }
		{ ShipPlan &p = at(Boat::Pilchard); p.size = {68, 11, 3, 16}; p.funnels = {{{-28.5, 0, 9.8}, 1.15, 3.2, .14, .7, true}}; p.radars = {{-20.5, 0, 12.8}}; p.lamp = {24, 0, 12}; p.bridge = {-20, 0, 10.6}; p.wing = 4.7; p.back = -30; }
		{ ShipPlan &p = at(Boat::Swordfish); p.size = {185, 26, 8.5, 35}; p.funnels = {{{-81.5, 0, 20.3}, 4.6, 7.4, .04, .95, true}}; p.radars = {{-66.5, 0, 31.0}}; p.lamp = {-69, 0, 34}; p.bridge = {-67, 0, 27}; p.wing = 12.2; p.back = -83; }
		{ ShipPlan &p = at(Boat::Manatee); p.size = {60, 6, 1.2, 6}; p.holds = {{11.4, 24.6, 2.3, 1.25}, {-3.0, 10.2, 2.3, 1.25}, {-17.4, -4.2, 2.3, 1.25}}; p.funnels = {{{-26.8, 1.6, 3.2}, .17, .9, 0, 1, false}}; p.radars = {{-20.6, 0, 5.0}}; p.lamp = {25.6, 0, 4.3}; p.bridge = {-20.4, 0, 4.0}; p.wing = 2.0; p.back = -27; }
		{ ShipPlan &p = at(Boat::FinWhale); p.size = {118, 18, 6, 28}; p.holds = {{24.4, 43.0, 7.3, 5.6}, {3.2, 21.8, 7.3, 5.6}, {-18.0, .6, 7.3, 5.6}, {-35.6, -20.6, 7.3, 5.6}}; p.goods = 1.8; p.cranes = {{23.1, -6.9, 15.2}, {-19.3, -6.9, 15.2}}; p.funnels = {{{-52.0, 0, 18.6}, 2.3, 5.6, .06, .7, true}}; p.radars = {{-41.5, 0, 24.2}}; p.lamp = {-43, 0, 26.8}; p.bridge = {-42, 0, 22.5}; p.wing = 8.6; p.back = -51; }
		{ ShipPlan &p = at(Boat::Petrel); p.size = {48, 11, 3, 16}; p.radars = {{1.6, 0, 11.9}}; p.lamp = {.2, 0, 13.8}; p.bridge = {4, 0, 9.4}; p.wing = 3.6; p.back = -19; }
		{ ShipPlan &p = at(Boat::Kittiwake); p.size = {60, 11, 3, 16}; p.radars = {{0, 0, 13.9}}; p.lamp = {0, 0, 15.6}; p.bridge = {2, 0, 12}; p.wing = 4.9; p.back = -16; }
		{ ShipPlan &p = at(Boat::Beluga); p.size = {80, 11, 3, 16}; p.holds = {{2.6, 23.6, 4.2, 2.6}, {-20.4, .6, 4.2, 2.6}}; p.goods = 1.2; p.radars = {{32.0, 0, 11.6}, {-33.5, 0, 8.6}}; p.lamp = {32, 0, 13.6}; p.bridge = {31, 0, 9}; p.wing = 2.0; p.back = -33; }
		{ ShipPlan &p = at(Boat::FlyingFish); p.size = {20, 6, 1.2, 6}; p.radars = {{1.2, 0, 3.75}}; p.lamp = {.2, 0, 4.7}; p.bridge = {3, 0, 3}; p.wing = 1.5; p.back = -7; }
		{ ShipPlan &p = at(Boat::Bowhead); p.size = {185, 26, 8.5, 35}; for (int i = 0; i < 5; i++) p.holds.push_back({-52 + i * 26.2, -33.4 + i * 26.2, 7.6, 6.4}); p.goods = 2.4; p.sails = {{{50.4, 0, 8.2}, piece::STIFF_SAIL}, {{-2.0, 0, 8.2}, piece::STIFF_SAIL}, {{76.6, 0, 9.4}, piece::STIFF_SAIL}}; p.funnels = {{{-82.0, 0, 15.3}, 2.8, 7.2, .05, .7, true}}; p.radars = {{-66, 0, 26.0}}; p.lamp = {-68, 0, 29}; p.bridge = {-66, 0, 22}; p.wing = 12.2; p.back = -82; }
		{ ShipPlan &p = at(Boat::Marlin); p.size = {126, 18, 6, 28}; p.sails = {{{36, 0, 6.0}, piece::ROTOR_SAIL}, {{2, 0, 6.0}, piece::ROTOR_SAIL}}; p.funnels = {{{-36.6, 5.4, 15.9}, 1.2, 4.6, .05, .8, true}}; p.radars = {{-28.6, 0, 22.6}}; p.lamp = {-30.4, 0, 25}; p.bridge = {-29, 0, 20}; p.wing = 8.6; p.back = -38; }
		return v;
	}();
	return all[std::min(static_cast<size_t>(boat), all.size() - 1)];
}

int BodyPiece(Boat boat) { return boat > Boat::Bottle ? piece::PORPOISE + static_cast<int>(boat) - static_cast<int>(Boat::Porpoise) : boat > Boat::Sturgeon ? piece::PAPER_BOAT + static_cast<int>(boat) - static_cast<int>(Boat::PaperBoat) : piece::OTTER + static_cast<int>(boat); }
BoatSize SizeOf(Boat boat) { return PlanOf(boat).size; }

bool BoardAt(Boat boat, V3 &at)
{
	const BoatSize s = SizeOf(boat);
	switch (boat) {
		case Boat::Duckling: at = {-.35 * s.length, s.beam / 2 - .5, 1.12}; return true;
		case Boat::Teacup: at = {-.35 * s.length, s.beam / 2 - .7, 2.75}; return true;
		case Boat::PaperBoat: at = {-3.2, 1.35, 1.12}; return true;
		case Boat::Puffin: at = {-.15 * s.length, s.beam / 2 - 1.3, 2.62}; return true;
		case Boat::Gannet: at = {-.35 * s.length, s.beam / 2 - .7, 2.75}; return true;
		case Boat::Albatross: at = {-.25 * s.length, s.beam / 2 - .15, 6.25}; return true;
		case Boat::Petrel: at = {-.3 * s.length, s.beam / 2 - .45, 3.0}; return true;
		case Boat::Kittiwake: at = {0, s.beam / 2 - .5, 3.0}; return true;
		case Boat::FlyingFish: at = {-5.0, 1.55, 1.15}; return true;
		case Boat::Skimmer: at = {0, s.beam / 2 - .8, 1.97}; return true;
		default: return false;
	}
}

Frame BodyOf(const BoatArt &b, const Frame &f) { return f.Moved({0, 0, b.boat == Boat::Skimmer && !b.running ? -.45 : b.boat == Boat::FlyingFish && b.running ? FOIL_LIFT : 0}); }

void PoseBoat(const BoatArt &b, const Frame &f, std::vector<Placement> &out)
{
	const ShipPlan &p = PlanOf(b.boat);
	auto add = [&](int piece, const Frame &g, V3 tint, V3 stretch = {1, 1, 1}, double scale = 1) { out.push_back({piece, g, scale, tint, stretch}); };
	add(BodyPiece(b.boat), BodyOf(b, f), b.company);
	for (const V3 &w : p.paddles) add(piece::PADDLE_WHEEL, f.Moved(w).Tipped(b.travelled * 1.1 / PADDLE_R), b.company);
	for (const V3 &w : p.screws) add(piece::AIR_SCREW, f.Moved({w.x, w.y, w.z - (b.running ? 0 : .45)}).Rolled(b.running ? (w.y > 0 ? 1 : -1) * std::fmod(b.time * 14, 2 * Pi) : .4), b.company);
	for (size_t i = 0; i < p.radars.size(); i++) add(piece::RADAR, f.Moved(p.radars[i] + V3{0, 0, b.boat == Boat::FlyingFish && b.running ? FOIL_LIFT : 0}).Turned(std::fmod(b.time * (i == 0 ? 2.4 : 1.5), 2 * Pi)), {1, 1, 1});
	for (size_t i = 0; i < p.cranes.size(); i++) {
		/* Out over the quay, and back over the hold. Each one has a time of its own. */
		const double t = b.cranes > 0 ? b.cranes + i * 9.0 : 0, ease = b.cranes > 0 ? std::min(1.0, b.cranes / 8) : 0, swing = .5 - .5 * std::cos(2 * Pi * t / 34);
		add(piece::SHIP_CRANE, f.Moved(p.cranes[i]).Turned(ease * b.side * (Pi / 2 * swing) * 1.0), b.company);
	}
	/* Sails turn slowly after the wind, each a bit later, and cylinders turn fast. In the harbour both stand still, the sails along the ship. */
	for (size_t i = 0; i < p.sails.size(); i++) add(p.sails[i].piece, f.Moved(p.sails[i].at).Turned(!b.running ? 0 : p.sails[i].piece == piece::ROTOR_SAIL ? std::fmod(b.time * 9, 2 * Pi) : .42 + .16 * std::sin(b.time * .05 - i * .5)), b.company);
	/* What lies in the holds. The first ones are filled first. */
	const double n = static_cast<double>(p.holds.size());
	for (size_t i = 0; i < p.holds.size(); i++) {
		const Hold &h = p.holds[i];
		const double fill = std::clamp(b.fill * n - i, 0.0, 1.0), length = h.x1 - h.x0;
		if (b.look == Goods::Containers) {
			const int along = std::max(1, static_cast<int>(length / 5.5)), across = std::max(1, static_cast<int>((h.half * 2 + .6) / 2.55)), layers = p.goods > 2 ? 4 : p.goods > 1.5 ? 3 : p.goods > 1.1 ? 2 : 1;
			const int shown = static_cast<int>(std::ceil(fill * along * across * layers - 1e-6));
			constexpr uint32_t PAINTS[] = {0xC2473A, 0x3F78A8, 0xE0A93C, 0x4E8F6A, 0xD9D2C2, 0x8A5A86};
			int c = 0;
			for (int l = 0; l < layers; l++) for (int x = 0; x < along; x++) for (int y = 0; y < across; y++, c++) {
				const V3 paint = Rgb(PAINTS[(c * 7 + x * 3 + static_cast<int>(i) * 5 + l) % 6]);
				add(c < shown ? piece::CONTAINER : -1, f.Moved({(h.x0 + h.x1) / 2 + (x - (along - 1) / 2.0) * 5.5, (y - (across - 1) / 2.0) * 2.55, h.z + .10 + l * 2.46}), (c + l) % 4 == 0 ? b.company : paint);
			}
			continue;
		}
		if (b.look == Goods::Safe || b.look == Goods::People || b.look == Goods::Bags || b.look == Goods::Tank) {
			/* Closed with covers. */
			const int parts = std::max(1, static_cast<int>(std::lround(length / 2.6)));
			for (int k = 0; k < parts; k++) add(piece::HATCH_COVER, f.Moved({h.x0 + (k + .5) * length / parts, 0, h.z + (p.size.beam < 7 ? .75 : 1.1)}), b.company, {length / parts / 2.4, (h.half + .16) / 2.4, 1});
			continue;
		}
		const double k = p.goods;
		const int lanes = b.look == Goods::Animals ? std::max(1, static_cast<int>(h.half * 2 / (1.9 * k) + .1)) : std::max(1, static_cast<int>(std::lround(h.half * 2 / (2.4 * k))));
		const double lane = h.half * 2 / lanes, big = b.look == Goods::Animals ? 1 : k;
		const int beasts = b.look == Goods::Animals ? std::max(1, static_cast<int>(h.half * 2 / 1.9)) : lanes;
		const double strip = b.look == Goods::Animals ? h.half * 2 / beasts : lane;
		for (int j = 0; j < beasts; j++) {
			const Frame deck = f.Moved({h.x1, -h.half + (j + .5) * strip, h.z + (b.look == Goods::Heap ? .20 : .07)});
			Stow(b.look, b.goods, fill, Frame{}, length / big, strip / big / 2.4, [&](int piece, const Frame &g, V3 tint, V3 stretch, double scale) {
				Frame w;
				w.o = deck.At(g.o * big); w.x = deck.Way(g.x); w.y = deck.Way(g.y); w.z = deck.Way(g.z);
				add(piece, w, tint, stretch, scale * big);
			});
		}
	}
}

std::vector<BoatMark> MarksOf(Boat boat)
{
	using Kind = BoatMark::Kind;
	const ShipPlan &p = PlanOf(boat);
	std::vector<BoatMark> out;
	for (const Stack &s : p.funnels) out.push_back({Kind::Smoke, s.at + V3{-s.lean * s.high, 0, s.high}, s.r * .8});
	out.push_back({Kind::Mast, p.lamp, .12});
	out.push_back({Kind::Left, {p.bridge.x + 1, p.wing, p.bridge.z}, .1});
	out.push_back({Kind::Right, {p.bridge.x + 1, -p.wing, p.bridge.z}, .1});
	const double step = p.size.length > 90 ? 12 : 7;
	for (double x = p.back + 2; x < p.bridge.x + 1; x += step) out.push_back({Kind::Inside, {x, 0, std::max(2.0, p.bridge.z * .55)}, p.size.beam * .6});
	for (double k : {1.0, -1.0}) out.push_back({Kind::Wake, {p.size.length * .47, k * p.size.beam * .06, 0}, p.size.beam * .1});
	return out;
}

std::vector<Placement> SampleBoats(int look, Shape &body)
{
	const V3 green = Rgb(0x2F6B5E), red = Rgb(0xA8342E), blue = Rgb(0x2E5E93), gold = Rgb(0xD9962E), corn = Rgb(0xE3B04B), wood = Rgb(0xC08A55);
	struct Row { BoatArt art; double x, y; };
	std::vector<Row> rows;
	switch (look) {
		case 0: rows = {{{Boat::Otter, red, Goods::Heap, Rgb(0x2A2B2E), 1}, 6, 0}, {{Boat::Beaver, blue, Goods::Heap, corn, .8}, 0, 14}, {{Boat::Duckling, green}, 4, -12}}; break;
		case 1: rows = {{{Boat::Puffin, red}, 0, 0}, {{Boat::Gannet, blue}, 0, 24}}; break;
		case 2: rows = {{{Boat::Skimmer, red}, 0, 0}, {{Boat::Albatross, green}, 0, 32}}; break;
		case 3: rows = {{{Boat::Walrus, green, Goods::Logs, wood, 1}, 0, 0}, {{Boat::Herring, gold}, 0, 22}}; break;
		case 4: rows = {{{Boat::Narwhal, blue, Goods::Crates, wood, .8}, 0, 0}, {{Boat::Sturgeon, red}, 0, 34}}; rows[0].art.cranes = 17; break;
		default: rows = {{{Boat::BlueWhale, blue, Goods::Containers, wood, .9}, 0, 0}}; break;
	}
	std::vector<Placement> out;
	for (Row &r : rows) { r.art.time = .4; Frame f; f.o = {r.x, r.y, 0}; PoseBoat(r.art, f, out); }
	const Paint water = Made(Surface::Glass, 0x35737A, .06);
	body.Quad({-400, -400, 0}, {400, -400, 0}, {400, 400, 0}, {-400, 400, 0}, water);
	std::erase_if(out, [](const Placement &p) { return p.piece < 0; });
	return out;
}

} // namespace rv::art
