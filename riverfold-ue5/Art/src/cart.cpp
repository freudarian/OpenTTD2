// Riverfold: how a horse pulls a cart through a town. The rules say where it is and how fast it goes.
#include "rvart/road.h"
#include "rvart/life.h"
#include <algorithm>
#include <cmath>

namespace rv::art {

namespace {

constexpr V3 PLAIN{1, 1, 1};
constexpr double BONE = .52;                       ///< Both parts of a leg of a horse.
constexpr double HOME[4][2] = {{.50, .17}, {.50, -.17}, {-.66, .18}, {-.66, -.18}}; ///< Left fore, right fore, left hind, right hind.
struct Gait { double stride, duty, lift; double phase[4]; };
/* A walk has four beats, a trot two: a foreleg goes with the hind leg of the other side. */
constexpr Gait WALK{1.70, .62, .10, {.75, .25, 0, .5}}, TROT{2.40, .40, .18, {.5, 0, 0, .5}};

double Soft(double q) { q = std::clamp(q, 0.0, 1.0); return q * q * (3 - 2 * q); }

/** Where a foot is, before or behind its place below the body, and how high. On the ground it goes back as fast as the horse goes on, so it stands still. */
V3 Step(const Gait &g, int k, double gone)
{
	const double u = gone / g.stride - g.phase[k], q = u - std::floor(u), reach = g.stride * g.duty / 2;
	if (q < g.duty) return {reach - q * g.stride, 0, 0};
	const double t = (q - g.duty) / (1 - g.duty);
	return {-reach * std::cos(Pi * t), 0, g.lift * std::sin(Pi * t)};
}

/** How much of its speed is a walk, and then how much of that is a trot. */
double Goes(double speed) { return Soft(speed / .5); }
double Trots(Beast beast, double speed) { return beast == Beast::Ox ? 0 : Soft((speed - 1.7) / .6); }

/** `f`: on the ground below the middle of its body. */
void PoseBeast(Beast beast, const Frame &f, V3 coat, double speed, double travelled, double seconds, std::vector<Placement> &out)
{
	const double size = beast == Beast::Donkey ? .80 : 1, gone = travelled / size, goes = Goes(speed), trots = Trots(beast, speed);
	const double beat = 2 * Pi * gone / WALK.stride, hop = 2 * Pi * gone / TROT.stride;
	const double bob = goes * ((1 - trots) * .012 * std::cos(2 * beat) + trots * .030 * std::cos(2 * hop + .6)) - .01 * goes;
	const auto add = [&](int piece, const Frame &at, V3 stretch = PLAIN) { out.push_back({piece, at, size, coat, stretch}); };
	const double low = beast == Beast::Ox ? .96 : 1; // Legs of an ox are shorter.
	add(beast == Beast::Ox ? piece::OX_BODY : piece::HORSE, f.Moved({0, 0, bob * size}).Rolled(.012 * goes * std::sin(beat)));
	for (int k = 0; k < 4; k++) {
		const bool fore = k < 2;
		const V3 step = Mix(Step(WALK, k, gone), Step(TROT, k, gone), trots) * goes;
		const double rest = (1 - goes) * (k % 3 ? .04 : -.03); // Nobody stands quite straight.
		const V3 foot{HOME[k][0] + step.x + rest, HOME[k][1], step.z};
		/* The shoulder and the hip go along with the foot, and sink a little so that it reaches the ground. */
		V3 joint{(fore ? .50 : -.58) + .4 * step.x, HOME[k][1], (fore ? 1.01 : 1.02) * low + bob};
		joint.z = std::min(joint.z, foot.z + std::sqrt(std::pow(BONE * 2 * .998, 2) - std::pow(foot.x - joint.x, 2)));
		V3 way = foot - joint;
		const double far = std::min(Len(way), BONE * 2 * .998);
		way = Norm(way);
		/* The knee bends to the front, and the hock to the back. */
		const V3 knee = joint + way * (far / 2) + Norm(V3{-way.z, 0, way.x}) * (std::sqrt(std::max(0.0, BONE * BONE - far * far / 4)) * (fore ? 1 : -1)), end = joint + way * far;
		const auto bone = [&](int piece, V3 a, V3 b) { Frame g; g.o = f.At(a * size); g.z = Norm(f.Way(a - b)); g.y = f.y; g.x = Cross(g.y, g.z); add(piece, g); };
		bone(fore ? piece::HORSE_ARM : piece::HORSE_THIGH, joint, knee);
		bone(piece::HORSE_SHIN, knee, end);
	}
	/* It nods with each step. When it stands it looks around, and lowers its head now and then. */
	const double waits = 1 - goes, sinks = waits * (.10 + .28 * Soft(1.6 * std::sin(seconds * .23) - .3));
	const double nod = goes * ((1 - trots) * .050 * std::sin(2 * beat + .6) + trots * .020 * std::sin(2 * hop)) + sinks + .02 * std::sin(seconds * .9);
	const V3 neck = beast == Beast::Ox ? V3{.86, 0, 1.18} : V3{.60, 0, 1.30};
	add(beast == Beast::Ox ? piece::OX_HEAD : beast == Beast::Donkey ? piece::DONKEY_HEAD : piece::HORSE_HEAD, f.Moved({neck.x * size, 0, (neck.z + bob) * size}).Turned(waits * .25 * std::sin(seconds * .31) * std::sin(seconds * .12)).Tipped(nod));
}

} // namespace

void PoseCart(uint8_t look, std::span<const V3> holds, double speed, double travelled, Clime clime, bool dry, const LifeView &view, std::vector<Placement> &out, bool alone, std::vector<Deer> *pack)
{
	/* Horses in the mild and the cold world, donkeys in the desert and oxen in the rainforest. */
	const bool toy = clime == Clime::Toy, sand = clime == Clime::Hot && dry, wet = clime == Clime::Hot && !dry;
	static constexpr uint32_t coats[] = {0x7A4A2C, 0x9A5A30, 0x3A302C, 0xCFCAC0, 0xC2A06A, 0x5B3A25}, greys[] = {0x8E857B, 0xA79B8C, 0x6E5F52}, hides[] = {0xB9AEA0, 0x8A6B52, 0xD8CDBB, 0x6B625C}, paints[] = {0x2F5D4A, 0x8A2F2A, 0x2B4A6F, 0xC08A2E, 0x5A3A2A, 0x6E7F86};
	const int kind = look % 8, colour = look / 8, hide = colour * 5 + kind;
	const V3 paint = toy ? PLAIN : Rgb(paints[colour % std::size(paints)]), coat = toy ? Rgb(coats[hide % 2 ? 3 : 4]) * 1.1 : Rgb(sand ? greys[hide % std::size(greys)] : wet ? hides[hide % std::size(hides)] : coats[hide % std::size(coats)]);
	const int body = toy ? piece::CART_TOY : sand ? piece::CART_SHADE : wet ? piece::CART_HOOP : kind < 2 ? piece::CART_VAN : kind < 4 ? piece::CART_CARRIAGE : piece::CART_DRAY;
	const bool two = sand || wet;

	const auto between = [](V3 from, V3 to) { Frame f; f.o = to; f.x = Norm(from - to); f.y = Norm(Cross({0, 0, 1}, f.x)); f.z = Cross(f.x, f.y); return f; };
	const Frame front = between(holds[0], holds[1]);
	Frame cart = between(holds[1], holds[2]); cart.o = holds[1];
	const auto add = [&](int piece, const Frame &at, V3 tint = PLAIN, V3 stretch = PLAIN, double scale = 1) { out.push_back({piece, at, scale, tint, stretch}); };
	add(body, cart, paint); // The first piece is the one that is seen from afar.
	const Frame shafts = alone ? cart.Tipped(.42) : front;
	add(piece::CART_SHAFTS, shafts, toy ? Rgb(0xE0533D) : paint);
	const auto wheel = [&](const Frame &on, double x, double radius) {
		for (const double k : {1.0, -1.0}) add(toy ? piece::TOY_WHEEL : piece::WHEEL_SPOKES, on.Moved({x, k * .90, radius}).Tipped(std::fmod(travelled / radius, 2 * Pi)), toy ? Rgb(0xF0B030) : sand || wet ? Rgb(0xB08A58) : Mix(paint, Rgb(0xE8C27A), .5), {1, toy ? 1 : .55, 1}, radius * 2);
	};
	if (two) wheel(cart, -1.95, .70);
	else { Frame steer = alone ? cart : front; steer.o = cart.At({-.35, 0, 0}); wheel(steer, 0, toy ? .46 : .42); wheel(cart, -2.6 - (toy ? 0 : .1), toy ? .46 : .55); }

	/* What it carries. */
	const auto load = [&](int piece, double x, double y, double yaw = 0, double scale = 1, double z = .98) { add(piece, cart.Moved({x, y, z}).Turned(yaw), PLAIN, PLAIN, scale); };
	if (body == piece::CART_DRAY) switch ((kind - 4) + 4 * (colour % 2)) {
		case 0: for (int i = 0; i < 6; i++) load(piece::BARREL, -1.25 - (i / 2) * .78, i % 2 ? .40 : -.40, i * 1.3); break;
		case 1: for (int i = 0; i < 4; i++) load(piece::CRATES, -1.15 - i * .60, .05 * (i % 2), 0, 1.1); break;
		case 2: load(piece::HAY, -2.25, -.24, .05, .85, 1.0); break;
		case 3: for (int i = 0; i < 4; i++) load(piece::MILK_CANS, -1.15 - i * .62, 0, 0, .95, 1.05); break;
		case 4: for (int i = 0; i < 5; i++) load(piece::LOG, -2.3 + (i % 2) * .15, i < 3 ? -.5 + i * .5 : -.25 + (i - 3) * .5, Pi / 2, .78, i < 3 ? 1.27 : 1.68); break;
		case 5: for (int i = 0; i < 4; i++) load(piece::LOAD_BOX, -1.55 - (i / 2) * 1.2, i % 2 ? .38 : -.38, i % 2 * .1, .55); load(piece::BARREL, -3.1, 0, 1, .9); break;
		case 6: load(piece::SACKS, -2.6, -.10, 0, .62, 1.0); break;
		default: for (int i = 0; i < 3; i++) load(piece::VEGETABLES, -1.45 - i * .72, 0, 0, .52, 1.15); break;
	}
	if (sand) for (int i = 0; i < 4; i++) { if ((colour + i) % 3) load(piece::CLAY_JARS, -1.20 - i * .55, 0, i, .85); else load(piece::SACK, -1.20 - i * .55, 0, i, 1.1, 1.95); }
	if (wet) for (int i = 0; i < 3; i++) load(i % 2 ? piece::CRATES : piece::SACK, -1.30 - i * .72, i % 2 ? 0 : .1, i, 1.2, i % 2 ? 1.0 : 2.07);

	/* The driver, and who rides in a carriage. */
	if (!alone) {
		LifeView who = view;
		who.folk = body == piece::CART_CARRIAGE ? Folk::City : Folk::Country;
		PoseSitter(cart.Moved({-.50, two ? 0 : .1, 1.45}), look * 31 + 5, who, out, true);
		if (body == piece::CART_CARRIAGE) for (int i = 0; i < 1 + colour % 3; i++) PoseSitter(i < 2 ? cart.Moved({-2.66, i ? -.28 : .28, 1.38}) : cart.Moved({-1.26, 0, 1.38}).Turned(Pi), look * 31 + 7 + i, who, out);
		const V3 o = holds[0];
		const auto stand = [&](double back) { Frame f = front; f.o = o - front.x * back; return f; };
		const auto reins = [&](const V3 &to) { const V3 from = cart.At({-.06, two ? 0 : .1, 1.80}); Frame f = between(to, from); add(piece::CART_REINS, f, PLAIN, {Len(to - from), 1, 1}); };
		if (toy) {
			/* It rolls, and rocks a little. */
			const Frame f = stand(1.15);
			reins(f.At({0, 0, 1.44}));
			add(piece::TOY_HORSE, f.Moved({0, 0, .02}).Tipped(.03 * Soft(speed) * std::sin(travelled * 2.6)), coat);
			for (const double x : {-.65, .65}) for (const double k : {1.0, -1.0}) add(piece::TOY_WHEEL, f.Moved({x, k * .34, .20}).Tipped(std::fmod(travelled / .20, 2 * Pi)), Rgb(0xF0B030), PLAIN, .40);
		} else {
			const Frame f = stand(wet ? 1.66 : 1.50);
			const Beast beast = sand ? Beast::Donkey : wet ? Beast::Ox : Beast::Horse;
			if (pack) {
				Deer d;
				d.beast = beast; d.coat = hide; d.at = f; d.size = PACK_BEASTS[int(beast)].size; d.walked = travelled / d.size; d.seconds = view.seconds + look;
				d.runs = Trots(beast, speed); d.walks = Goes(speed) * (1 - d.runs);
				pack->push_back(d);
				const PackBeast &q = PACK_BEASTS[int(beast)];
				const double lift = q.size * (d.walks * q.walk_lift * std::cos(4 * Pi * d.walked / q.walk + q.walk_late) + d.runs * q.run_lift * std::cos(2 * Pi * d.walked / q.run + q.run_late));
				reins(f.At(V3{wet ? .66 : .18, 0, (wet ? 1.415 : sand ? 1.25 : 1.455) + lift}));
				add(sand ? piece::HARNESS_SMALL : wet ? piece::YOKE : piece::HARNESS, f.Moved({0, 0, lift}));
				return;
			}
			reins(f.At(wet ? V3{.70, 0, 1.52} : V3{.22, 0, 1.49} * (sand ? .80 : 1)));
			PoseBeast(beast, f, coat, speed, travelled, view.seconds + look, out);
		}
	}
}

} // namespace rv::art
