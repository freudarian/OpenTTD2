// Riverfold: how soft people move. See soft.h.
#include "soft_bones.h"

namespace rv::art {

using namespace walk;
using namespace bones;

const SoftLook &LookOf(int piece)
{
	using namespace rv::art::piece;
	static constexpr SoftLook ALL[] = {
		{BODY_GENT, 0}, {BODY_LADY, 0}, {BODY_ELDER, 0}, {BODY_GRANNY, 1}, {BODY_WORKER, 1}, {BODY_CASUAL, 1}, {BODY_PACK, 2}, {BODY_COAT, 0}, {BODY_BOY, 0}, {BODY_GIRL, 1},
		{BODY_SUIT_A, 0}, {BODY_SUIT_B, 2}, {BODY_SMART, 1}, {BODY_STRAW, 1}, {BODY_LONG, 0}, {BODY_TEE, 2, true}, {BODY_SUMMER, 1, true}, {BODY_PUFFER, 1}, {BODY_SCARF, 0},
		{BODY_WORKER, 1, true}, {BODY_STRAW, 1, true}, {BODY_BOY, 0, true}, {BODY_GIRL, 1, true},
		{BODY_GENT, 1, false, 1}, {BODY_GENT, 0, false, 2}, {BODY_LADY, 0, false, 3}, {BODY_LADY, 2, false, 4}, {BODY_LONG, 1, false, 5}, {BODY_CASUAL, 0, false, 6}, {BODY_CASUAL, 2, false, 7}, {BODY_COAT, 2, false, 8}, {BODY_SUIT_A, 1, false, 9}, {BODY_SMART, 0, false, 10}, {BODY_SCARF, 1, false, 11},
	};
	static_assert(std::size(ALL) == SOFT_KINDS);
	return ALL[std::clamp(piece - SOFT_GENT, 0, SOFT_KINDS - 1)];
}

int SoftOf(int body, bool bare, uint64_t who)
{
	int found[8], n = 0;
	for (int i = 0; i < piece::SOFT_KINDS && n < 8; i++) if (const SoftLook &l = LookOf(piece::SOFT_GENT + i); l.body == body && l.bare == bare) found[n++] = piece::SOFT_GENT + i;
	return n ? found[who % n] : piece::SOFT_GENT + piece::BodyKind(body);
}

double SoftStep(int piece, SoftClip c) { return GaitOf(LookOf(piece).body).step * (c == SoftClip::Brisk ? 1.05 : 1); }

V3 SoftNumbers(int piece, const SoftMotion &m)
{
	const double base = piece::BodyKind(LookOf(piece).body) * SOFT_ROWS;
	auto row = [&](SoftClip c, double at) { return base + (static_cast<int>(c) + std::clamp(at - std::floor(at), 0.0, .9999)) * SOFT_FRAMES; };
	return {row(m.first, m.at), row(m.second, m.then), std::round(255 * std::clamp(m.much, 0.0, 1.0)) + std::clamp(m.passed * SOFT_FRAMES / 8, 0.0, .999)};
}

std::array<V3, 2> SoftHands(int piece, const SoftMotion &m)
{
	std::array<V3, 2> out{};
	for (int q = 0; q < 2; q++) {
		const double w = q ? 1 - m.much : m.much;
		if (w <= 0) continue;
		const Pose b = BonesOf(GaitOf(LookOf(piece).body), q ? m.second : m.first, q ? m.then : m.at, nullptr);
		for (int i = 0; i < 2; i++) out[i] = out[i] + b[i ? FORE_R : FORE_L].At(V3{.07, 0, -HAND} - ELBOW) * w;
	}
	return out;
}

SoftWork WorkOf(SoftClip clip, double at)
{
	const double u = at - std::floor(at), turn = 2 * Pi * u, beat = std::sin(turn);
	SoftWork w;
	switch (clip) {
		case SoftClip::Hammers: w.right = u < .7 ? 1.0 + 1.1 * Soft(u / .7) : 2.1 - 1.1 * Soft((u - .7) / .14); w.left = .95; w.bend = .10; break;
		case SoftClip::Shovels: { const double up = Soft(u / .35) - Soft((u - .6) / .3); w.bend = .42 - .30 * up; w.left = 1.05 + .15 * up; w.right = .55 + .35 * up; w.turn = .5 * up; break; }
		case SoftClip::Sweeps: w.left = .80 + .12 * beat; w.right = .45 - .12 * beat; w.bend = .16; w.turn = .16 * beat; break;
		case SoftClip::Points: w.right = .1 + 1.45 * Soft(.5 + .6 * std::sin(2 * turn)); w.left = .15; w.turn = .25 * beat; break;
		case SoftClip::Cheers: w.left = 2.5 + .30 * std::sin(3 * turn); w.right = 2.5 + .30 * std::sin(3 * turn + 1); w.hop = .10 * std::abs(std::sin(3 * turn)) * Soft(beat * 3); break;
		case SoftClip::Waves: w.right = 2.55 + .22 * beat; break;
		default: break;
	}
	return w;
}

namespace bones {

Gait GaitOf(int body)
{
	using namespace rv::art::piece;
	switch (body) {
		case BODY_ELDER: return {.50, .13, .65};
		case BODY_GRANNY: return {.46, .11, .65};
		case BODY_LONG: return {.52, 0, .70};
		case BODY_SMART: return {.54, 0, .85};
		case BODY_LADY: case BODY_SUMMER: return {.58, 0, .90};
		case BODY_BOY: case BODY_GIRL: return {.64, 0, 1.15};
		default: return {.67, 0, 1};
	}
}

double Rise(double a, double b, double x) { return Soft((x - a) / (b - a)); }

Frame Rest(int b)
{
	Frame f;
	auto arm = [](double k) { return Frame{}.Moved({-.005, k * .166, SHOULDER}).Rolled(k * .085); };
	switch (b) {
		case SPINE: f.o = {0, 0, .08}; break; case CHEST: f.o = {0, 0, .30}; break; case NECK: f.o = {0, 0, .58}; break; case HEAD: f.o = {0, 0, .66}; break;
		case ARM_L: return arm(1); case ARM_R: return arm(-1); case FORE_L: return arm(1).Moved(ELBOW); case FORE_R: return arm(-1).Moved(ELBOW);
		case THIGH_L: f.o = {0, .085, 0}; break; case THIGH_R: f.o = {0, -.085, 0}; break; case CALF_L: f.o = {0, .085, -THIGH}; break; case CALF_R: f.o = {0, -.085, -THIGH}; break;
		case FOOT_L: f.o = {0, .085, -THIGH - SHANK}; break; case FOOT_R: f.o = {0, -.085, -THIGH - SHANK}; break;
		default: if (b >= COAT) { f.o = {0, 0, WAIST}; f = f.Turned((b - COAT) * Pi / 4); } break;
	}
	return f;
}

/** `at` once around is two steps, or SOFT_SECONDS: everything below must be the same after a whole circle. */
Pose BonesOf(const Gait &body, SoftClip clip, double at, const SoftCoat *coat, bool hangs)
{
	using enum SoftClip;
	const bool walks = clip < Stands;
	const bool sits = clip >= Sits && clip <= SitsDrives, rides = clip == Cycles, works = clip >= Hammers;
	const SoftWork work = works ? WorkOf(clip, at) : SoftWork{};
	const double stoop = rides ? .18 : .75 * work.bend, on = walks ? 1 : 0, rest = clip >= Stands && clip < Sits ? 1 : 0, step = body.step * (clip == Brisk ? 1.05 : 1), turn = 2 * Pi * at, sways = clip == Brisk ? 1.15 : .9, leans_ = clip == Brisk ? .035 : clip == Cane ? .03 : .01, much = (clip == Brisk ? 1.12 : .95) * body.swing;
	const Steps steps((40 + 2 * (at - std::floor(at))) * step, 1e9, step); // From far enough that nobody begins or ends.
	auto swing = [&](double late) { return -std::sin(turn - late) * on; }; // 1 when the left foot is in front.
	/* Who stands puts their weight on one leg, and after a while on the other. */
	const double leans = rest * std::sin(turn + .8 * std::sin(turn)), side = .030 * leans + .024 * sways * on * std::cos(turn), look = (sits ? clip == Sits ? 1 : .3 : rest) * .6 * std::sin(2 * turn) * std::sin(turn + 1);
	const Frame feet;
	Frame hip = feet.Moved({0, side, .862 - .028 * on + .020 * on * std::cos(2 * turn)}).Turned(-.13 * swing(0)).Rolled(.05 * leans + .055 * sways * on * std::cos(turn - .5)).Tipped(.03 * on);
	if (sits) hip = feet.Moved({0, 0, .505}).Tipped(-.08 + .02 * std::sin(turn));
	if (rides) hip = feet.Moved({-.24, 0, .95}).Tipped(.10);
	if (works) hip = feet.Moved({-.10 * work.bend, 0, .855 - .05 * std::abs(work.bend) + work.hop}).Turned(.3 * work.turn).Tipped(.25 * work.bend);
	Pose b;
	struct Step { V3 ankle; double pitch; Frame place; } foot_at[2];
	/* The ankle above a foot that rolls over its heel or its toes. These are one piece, so they turn close to their tip: farther back they would dip into the ground. */
	auto rolled = [&](const Frame &f, double a) { const double x = a > 0 ? .118 : HEEL; return f.o + f.x * (x - x * std::cos(a) + ANKLE * std::sin(a)) + f.z * (x * std::sin(a) + ANKLE * std::cos(a)); };
	for (int i = 0; i < 2; i++) {
		const double k = i ? -1 : 1;
		if (sits || rides || works) {
			const double t = turn + i * Pi;
			const Frame f = sits ? feet.Moved({.38 + .05 * i, k * .10, 0}).Turned(k * .12) : rides ? feet.Moved({-.06 + .17 * std::cos(t), k * .10, .33 - .17 * std::sin(t)}) : feet.Moved({.07 * k * (clip <= Sweeps), k * .095, work.hop}).Turned(k * .12);
			foot_at[i] = {rolled(f, 0), 0, f}; continue;
		}
		if (!walks) { const Frame f = feet.Moved({i ? .05 : 0, k * .085, 0}).Turned(k * .16); foot_at[i] = {rolled(f, 0), 0, f}; continue; }
		const Steps::Foot foot = steps.Of(i);
		auto place = [&](double s) { return feet.Moved({s - (40 + 2 * (at - std::floor(at))) * step, k * .070, 0}).Turned(k * .09); };
		const Frame from = place(foot.from);
		const double off = .9 * std::pow(std::clamp((foot.stands - .48) / .52, 0.0, 1.0), 1.7);
		foot_at[i] = {rolled(from, off), off, from};
		if (foot.swings > 0) {
			const Frame to = place(foot.to);
			const double down = -.34, s = Soft(foot.swings);
			foot_at[i].ankle = Mix(rolled(from, off), rolled(to, down), s) + feet.z * (.045 * std::sin(Pi * std::pow(foot.swings, .8)));
			foot_at[i].pitch = off + (down - off) * Soft(foot.swings * 1.15);
			foot_at[i].place.o = Mix(from.o, to.o, s);
		} else if (const double a = -.34 * (1 - Soft(foot.stands / .16)); a < 0) foot_at[i] = {rolled(from, a), a, from};
	}
	/* Low enough for both legs. */
	double low = 0;
	for (int i = 0; i < 2; i++) { const V3 d = hip.At({0, i ? -.085 : .085, 0}) - foot_at[i].ankle; const double most = THIGH + SHANK - .006; low = std::max(low, d.z - std::sqrt(std::max(0.0, most * most - d.x * d.x - d.y * d.y))); }
	hip.o.z -= low;
	b[PELVIS] = hip;
	V3 joint[2][3];
	for (int i = 0; i < 2; i++) {
		const V3 h = hip.At({0, i ? -.085 : .085, 0}), d = foot_at[i].ankle - h, front = hip.x;
		const double l = std::clamp(Len(d), .05, THIGH + SHANK - .001), along = (THIGH * THIGH + l * l - SHANK * SHANK) / (2 * l);
		const V3 to = Norm(d), o = Norm(front - to * Dot(front, to)), knee = h + to * along + o * std::sqrt(std::max(0.0, THIGH * THIGH - along * along)), end = h + to * l;
		auto bone = [&](V3 from, V3 down) { Frame f; f.o = from; f.z = Norm(from - down); f.y = Norm(Cross(f.z, front)); f.x = Cross(f.y, f.z); return f; };
		const int T = i ? THIGH_R : THIGH_L;
		b[T] = bone(h, knee); b[T + 1] = bone(knee, end); b[T + 2] = foot_at[i].place.Tipped(foot_at[i].pitch); b[T + 2].o = end;
		joint[i][0] = h; joint[i][1] = knee; joint[i][2] = end;
	}
	/* The back turns against the hips, and its upper part comes a little later. */
	b[SPINE] = hip.Moved({0, 0, .08}).Turned((.06 + .09 * body.swing) * swing(.15)).Rolled(-.06 * leans - .045 * sways * on * std::cos(turn - .6)).Tipped(-.03 * on + leans_ * .5 + body.bent * .6 + .5 * stoop).Turned(.35 * work.turn);
	b[CHEST] = b[SPINE].Moved({0, 0, .22}).Turned(.20 * body.swing * swing(.35) + .25 * look + .35 * work.turn).Rolled(-.025 * sways * on * std::cos(turn - .9)).Tipped(leans_ + body.bent * .7 + .5 * stoop + .010 * rest * std::sin(3 * turn) + .012 * on * std::cos(2 * turn - .8));
	const double reads = clip == Reads || clip == SitsReads ? .24 : clip == Phones ? .32 : 0, nods = clip == Talks ? .05 * std::sin(6 * turn) : 0;
	b[NECK] = b[CHEST].Moved({0, 0, .28}).Turned(-.10 * body.swing * swing(.35) + .15 * look).Tipped(-leans_ * .6 - body.bent * .5 + reads * .4);
	b[HEAD] = b[NECK].Moved({0, 0, .08}).Turned(-.10 * body.swing * swing(.35) + .6 * look).Tipped(-leans_ - body.bent * .6 - .8 * stoop - .010 * on * std::cos(2 * turn - 1.2) + reads * .6 + nods).Rolled(.012 * on * std::cos(turn - 1.2));
	for (int i = 0; i < 2; i++) {
		const double k = i ? -1 : 1, free = much * (i ? 1 : .82);
		double forward = -k * .60 * free * swing(.25), bend = .20 + on * (.14 + .34 * free * std::max(0.0, -k * swing(.55) + .25)), out = .115 + .03 * rest + .02 * std::sin(turn) * on;
		auto held = [&](double f, double e) { forward = f; bend = e; };
		/* What the hands hold keeps them where they are. The left one first. */
		if (sits && clip != SitsReads) clip == SitsDrives ? held(1.05, 1.0) : held(i ? .50 : .54, i ? .62 : .68);
		else if (rides) held(.90, .34);
		else if (works) held(i ? work.right : work.left, .4);
		else if (i == 0) {
			if (clip == Grip) { forward *= .25; bend = .16; }
			else if (clip == Umbrella || clip == PullUmbrella || clip == StandsUmbrella) held(1.20 + .02 * swing(.3), .70);
			else if (clip == Push || clip == StandsPush) held(.78, .45);
			else if (clip == Talks) held(.34 + .30 * std::sin(4 * turn), 1.25);
			else if (clip == Reads || clip == SitsReads) held(.80 + .01 * std::sin(turn), 1.15);
		} else {
			if (clip == Pull || clip == PullUmbrella || clip == StandsPull) held(.41 + .05 * swing(.3), .25);
			else if (clip == Push || clip == StandsPush) held(.78, .45);
			else if (clip == Cane) held(.20 + .25 * swing(.25), .3);
			else if (clip == Talks) held(.18 + .18 * std::sin(3 * turn + 2), 1.0);
			else if (clip == Reads || clip == SitsReads) held(.80 + .01 * std::sin(turn), 1.15);
			else if (clip == Phones) held(.69 + .02 * std::sin(2 * turn), 1.55);
			else if (clip == HandAtSide) { held(-.24, .85); out += .30; }
		}
		const Frame arm = b[CHEST].Moved({-.005 - k * .026 * body.swing * swing(.25), k * .166, SHOULDER - .30 + .010 * body.swing * on * std::cos(2 * turn - 1)}).Rolled(k * (out - .02)).Tipped(-forward + bend * .35).Turned(-k * .12);
		b[i ? ARM_R : ARM_L] = arm; b[i ? FORE_R : FORE_L] = arm.Moved(ELBOW).Tipped(-bend).Turned(-k * .15);
	}
	/* The coat: eight strips around the hips. Each leans out as far as a leg needs, and falls back a little later. */
	if (!coat) return b;
	double lean[8], far[8] = {1, 1, 1, 1, 1, 1, 1, 1};
	for (int q = 0; q < 8; q++) {
		const Frame f = hip.Moved({0, 0, WAIST}).Turned(q * Pi / 4);
		lean[q] = -.02;
		for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) for (int n = 0; n <= 8; n++) {
			const V3 p = Mix(joint[i][j], joint[i][j + 1], n / 8.0) - f.o;
			const double deep = -Dot(p, f.z), out = Dot(p, f.x), aside = std::abs(Dot(p, f.y));
			if (deep < .08 || deep > WAIST - coat->hem + .05 || out < 0 || aside >= .19) continue;
			const auto &wall = coat->wall[q];
			const int d = std::clamp(static_cast<int>(deep / .06), 0, 15);
			const double leg = .080 * (1 - .25 * deep / .8) + .014, need = out + std::sqrt(std::max(0.0, leg * leg - std::pow(std::max(0.0, aside - .10), 2))), has = wall[d] > 0 ? wall[d] : wall[std::max(0, d - 1)];
			if (has > 0) lean[q] = std::max(lean[q], std::atan2(need - has, deep));
		}
		lean[q] = std::min(lean[q], .9);
		if (rides) {
			/* As far as the thigh below it goes up. What is done for a walk would jump here, where a knee comes as high as the hips. */
			constexpr double ON[2][8] = {{1, 1, .35, 0, 0, 0, 0, .3}, {1, .3, 0, 0, 0, 0, .35, 1}};
			lean[q] = 0;
			for (int i = 0; i < 2; i++) { const V3 d = joint[i][1] - joint[i][0]; lean[q] = std::max(lean[q], ON[i][q] * std::max(0.0, std::atan2(Dot(d, hip.x), -Dot(d, hip.z)) - .12)); }
		}
		if (sits) {
			/* In front the cloth lies on the thighs. Behind and beside them it is drawn together, so that it ends on the seat. */
			constexpr double ON[] = {1.20, .75, .25, .05, 0, .05, .25, .75};
			const double deep = WAIST - coat->hem, wall = coat->wall[q][std::clamp(static_cast<int>(deep / .06) - 1, 0, 15)];
			lean[q] = ON[q]; far[q] = std::clamp((WAIST + wall * std::sin(ON[q]) + .045) / (deep * std::cos(ON[q])), .1, 1.0);
		}
	}
	if (hangs && walks) {
		/* What it was a moment ago, for cloth that hangs on. */
		const Pose was = BonesOf(body, clip, at - .09 / (2 * step), coat, false);
		for (int q = 0; q < 8; q++) lean[q] = std::max(lean[q], .65 * std::asin(std::clamp(-Dot(was[COAT + q].z, was[PELVIS].Turned(q * Pi / 4).x), -1.0, 1.0)));
	}
	for (int q = 0; q < 8; q++) b[COAT + q] = hip.Moved({0, 0, WAIST}).Turned(q * Pi / 4).Tipped(-lean[q]), b[COAT + q].z = b[COAT + q].z * far[q];
	return b;
}

} // namespace bones

} // namespace
