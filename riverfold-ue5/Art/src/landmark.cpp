// Riverfold: rules for lighthouses and transmitters.
#include "rvart/landmark.h"
#include <algorithm>

namespace rv::art {

namespace {

constexpr V3 PLAIN{1, 1, 1};
void Add(std::vector<Placement> &out, int piece, const Frame &f, V3 tint = PLAIN, V3 stretch = {1, 1, 1}, double scale = 1) { out.push_back({piece, f, scale, tint, stretch}); }

constexpr double GALLERY = 19; ///< Where the lamp room of a lighthouse begins.
constexpr int PARTS = 8;       ///< Of a mast. Each has the same shape as the one below it, but is smaller.
constexpr double SHRINK = .8, PART = 19.2;
double PartAt(int i) { return PART * (1 - std::pow(SHRINK, i)) / (1 - SHRINK); }

using Land = LandmarkArt::Land;
V3 ColourOf(const LandmarkArt &a)
{
	Random r(a.seed * 2 + 501);
	constexpr uint32_t REAL[] = {0xC23B2C, 0xC23B2C, 0x2E5E93, 0x2B4F4A}, TOY[] = {0xE0567F, 0x3FA0C8, 0xE8A02E, 0x8A5AB0};
	const int pick = r.Below(4);
	return Rgb(a.land == Land::Toy ? TOY[pick] : REAL[pick]);
}
int LookOf(const LandmarkArt &a) { Random r(a.seed * 2 + 503); return a.land == Land::Toy ? 1 : r.Below(4); }
/** Something green that fits the land. */
int GreenOf(Land land, int pick)
{
	switch (land) {
		case Land::North: return pick == 0 ? piece::HAZEL_SNOW : piece::ROCKS;
		case Land::South: return pick == 0 ? piece::CACTUS : pick == 1 ? piece::ROCKS : piece::FLOWERS;
		default: return pick == 0 ? piece::BUSH : pick == 1 ? piece::ROCKS : piece::FLOWERS;
	}
}

} // namespace

WorksLook BuildLandmark(const LandmarkArt &a)
{
	WorksLook out;
	Random r(a.seed * 2 + 505);
	const Frame &f = a.frame;
	auto add = [&](int piece, V3 at, double yaw = 0, V3 tint = PLAIN, V3 stretch = {1, 1, 1}, double scale = 1) { Add(out.still, piece, f.Moved(at).Turned(yaw), tint, stretch, scale); };
	auto lamp = [&](V3 at, double reach) { out.marks.push_back({Mark::Kind::Lamp, f.At(at), reach}); };
	/** Around the edge, with a gate where the path is. */
	auto ring = [&](int piece, int gate, double radius, int sides, V3 tint) {
		const double wide = 2 * radius * std::sin(Pi / sides);
		for (int i = 0; i < sides; i++) { const double t = 2 * Pi * i / sides, in = radius * std::cos(Pi / sides); add(i == 0 ? gate : piece, {in * std::cos(t), in * std::sin(t), 0}, t, tint, {1, wide / 2, 1}); }
	};
	if (a.kind == LandmarkArt::Kind::Transmitter) {
		const V3 red = Rgb(a.land == Land::Toy ? 0xE0567F : 0xC8402F), white = Rgb(0xF3EFE4);
		for (double x : {-3.0, 3.0}) for (double y : {-3.0, 3.0}) add(piece::MAST_FOOT, {x, y, 0});
		for (int i = 0; i < PARTS; i++) add(piece::MAST_PART, {0, 0, PartAt(i)}, -Pi / 2, i % 2 ? white : red, PLAIN, std::pow(SHRINK, i));
		add(piece::MAST_TOP, {0, 0, PartAt(PARTS)}, 0, red);
		/* Places to stand, with dishes that look to other hills. */
		for (int i : {3, 5}) {
			const double size = std::pow(SHRINK, i);
			add(piece::MAST_FLOOR, {0, 0, PartAt(i)}, 0, white, {size, size, 1});
			const int count = 2 + r.Below(2);
			double yaw = r.In(0, 2 * Pi);
			for (int n = 0; n < count; n++) { const double t = yaw + n * 2 * Pi / count + r.Around(.3), far = 3 * size * 1.05 / std::max(std::abs(std::cos(t)), std::abs(std::sin(t))); add(piece::MAST_DISH, {far * std::cos(t), far * std::sin(t), PartAt(i) + 1.75}, t, PLAIN, PLAIN, i == 3 ? 1 : .75); }
		}
		add(piece::MAST_HUT, {-.1, 5.35, 0}, 0, Rgb(a.land == Land::Toy ? 0xF6D36A : a.land == Land::South ? 0xE6C798 : 0xE9DFCB));
		add(piece::MAST_CABLE, {.78, 3.2, 0}); // From the hut to the cables beside the ladder.
		lamp({2.2, 5.35, 2.4}, 7);
		ring(piece::MAST_FENCE, piece::MAST_GATE, 8.6, 12, PLAIN);
		for (int i = 0; i < 3; i++) add(piece::LIGHT_PATH, {3.9 + i * 1.7, 0, 0});
		for (int i = 0; i < 5; i++) { const double t = Pi + (i - 2) * .42 + r.Around(.1), d = r.In(5.6, 6.9), turn = r.In(0, 6), size = r.In(.6, .85); const int what = GreenOf(a.land, r.Below(3)); add(what, {d * std::cos(t), d * std::sin(t), 0}, turn, PLAIN, {1, 1, 1}, what == piece::CACTUS || what == piece::HAZEL_SNOW ? size * .5 : size); }
		return out;
	}
	const int look = LookOf(a);
	const V3 colour = ColourOf(a);
	add(piece::LIGHT_TOWER + look, {0, 0, 0}, 0, colour);
	add(piece::LIGHT_ROOM, {0, 0, GALLERY}, 0, colour);
	lamp({3.5, 0, 2.9}, 7);
	for (int i = 0; i < 3; i++) add(piece::LIGHT_PATH, {3.9 + i * 1.7, 0, 0});
	/* The keeper lives beside it. */
	const double side = r.Chance(.5) ? 1 : -1;
	add(piece::LIGHT_HOME, {-.4, side * 5.65, 0}, 0, look == 2 ? Rgb(0xC4694A) : look == 3 ? Rgb(0xE6D9BE) : Rgb(0xF7F1E3));
	lamp({3.4, side * 5.65, 2.4}, 6);
	ring(piece::LIGHT_FENCE, piece::LIGHT_GATE, 8.75, 16, look == 1 && a.land == Land::Toy ? colour : Rgb(0xF6F1E4));
	/* A garden on the other side. */
	add(piece::LIGHT_GARDEN, {-1.0, -side * 5.6, 0}, 0);
	add(piece::BENCH, {2.3, -side * 3.1, 0}, side * -Pi / 2);
	add(piece::FLAG_POLE, {4.9, -side * 4.6, 0}, 0, PLAIN, PLAIN, .8);
	out.moving.push_back({Mover::Way::Swing, {piece::FLAG, f.Moved({4.9, -side * 4.6, 4.68}).Turned(2.2), .8, colour, PLAIN}, .22, .25, r.In(0, 6), 0});
	add(piece::LIGHT_BOAT, {-5.6, -side * 1.3, 0}, Pi / 2 + r.Around(.3), colour);
	if (r.Chance(.6)) add(piece::BARREL, {-3.3, side * 2.2, 0}, r.In(0, 6));
	for (int i = 0; i < 6; i++) { const double t = (i % 2 ? 1 : -1) * r.In(.35, .60), d = r.In(6.9, 7.6), turn = r.In(0, 6), size = r.In(.55, .8); const int what = GreenOf(a.land, r.Below(3)); add(what, {d * std::cos(t), d * std::sin(t), 0}, turn, PLAIN, {1, 1, 1}, what == piece::CACTUS || what == piece::HAZEL_SNOW ? size * .4 : size * .8); }
	return out;
}

void PoseLandmark(const LandmarkArt &a, double beam, double light, std::vector<Placement> &out)
{
	const double u = std::clamp(light, 0.0, 1.0);
	if (a.kind == LandmarkArt::Kind::Lighthouse) {
		Frame f; f.o = a.frame.At({0, 0, LIGHT_HIGH});
		Add(out, piece::LIGHT_LENS, f.Turned(beam), PLAIN);
		/* Without light the beams are so short that they lie in the lens. */
		for (double k : {0.0, 1.0}) Add(out, piece::LIGHT_BEAM, f.Turned(beam + k * Pi), PLAIN, u > 0 ? V3{u, 1, 1} : V3{.004, .15, .15});
		return;
	}
	const V3 tint = Mix(Rgb(0x5E1D18), Rgb(0xFF3B2A), u);
	for (double k : {-1.0, 1.0}) Add(out, piece::MAST_LAMP, a.frame.Moved({0, k * .17, MAST_HIGH - .42}), tint);
	const double half = 3 * std::pow(SHRINK, 3) + .22;
	for (double x : {-1.0, 1.0}) for (double y : {-1.0, 1.0}) Add(out, piece::MAST_LAMP, a.frame.Moved({x * half, y * half, PartAt(3) + 1.12}), tint);
}

std::vector<V3> LightsOf(const LandmarkArt &a)
{
	if (a.kind == LandmarkArt::Kind::Lighthouse) return {a.frame.At({0, 0, LIGHT_HIGH})};
	return {a.frame.At({0, 0, MAST_HIGH - .3}), a.frame.At({0, 0, PartAt(3) + 1.2})};
}

std::vector<Placement> SampleLandmark(int which, Shape &body)
{
	std::vector<Placement> out;
	const Paint grass = Made(Surface::Plain, 0x8DB457, .95);
	body.Quad({-80, -80, -.02}, {80, -80, -.02}, {80, 80, -.02}, {-80, 80, -.02}, grass);
	auto stand = [&](LandmarkArt a, double x, double y, double yaw, double beam, double light) { a.frame.o = {x, y, 0}; a.frame = a.frame.Turned(yaw); const WorksLook l = BuildLandmark(a); out.insert(out.end(), l.still.begin(), l.still.end()); for (const Mover &m : l.moving) out.push_back(m.part); PoseLandmark(a, beam, light, out); };
	LandmarkArt a;
	if (which == 2) { a.kind = LandmarkArt::Kind::Transmitter; a.seed = 3; stand(a, 0, 0, -.5, 0, 1); return out; }
	/* One of each look. */
	for (int look = 0, seed = 1; look < 4; look++) { for (; LookOf([&] { LandmarkArt b; b.seed = seed; return b; }()) != look; seed++) {} a.seed = seed; if (which == 0) stand(a, (look - 1.5) * 21, 0, -1.2, .4 + look, 0); else if (look == 1) stand(a, 0, 0, -.6, -.4, 1); seed = 1; }
	return out;
}

} // namespace rv::art
