// Riverfold: the pieces of soft people, and the table of their walk. Only to make the assets. See soft.h.
#include "soft_bones.h"

namespace rv::art {

using namespace walk;
using namespace bones;

namespace {
/** Corners that follow one to three bones, by weight. */
struct Maker {
	SoftBody out;
	using Weights = std::initializer_list<std::pair<int, double>>;
	void Set(SoftCorner &c, Weights all)
	{
		int i = 0; double sum = 0;
		for (int k = 0; k < 3; k++) { c.bone[k] = 0; c.weight[k] = 0; }
		for (const auto &[bone, w] : all) if (w > 1e-6 && i < 3) { c.bone[i] = bone; c.weight[i++] = w; sum += w; }
		for (double &w : c.weight) w /= sum;
	}
	/** Triangles taller than 5 cm are cut, up to `cuts` times, where cloth must bend. */
	template <class F> void Take(const Triangle &t, F &&weigh, int cuts)
	{
		double tall = 0;
		for (int i = 0; i < 3; i++) tall = std::max(tall, std::abs(t.p[i].z - t.p[(i + 1) % 3].z));
		if (cuts > 0 && tall > .05) {
			V3 m[3], n[3];
			for (int i = 0; i < 3; i++) { m[i] = Mix(t.p[i], t.p[(i + 1) % 3], .5); n[i] = Norm(Mix(t.n[i], t.n[(i + 1) % 3], .5)); }
			for (const Triangle &part : {Triangle{{t.p[0], m[0], m[2]}, {t.n[0], n[0], n[2]}, t.paint}, Triangle{{m[0], t.p[1], m[1]}, {n[0], t.n[1], n[1]}, t.paint}, Triangle{{m[2], m[1], t.p[2]}, {n[2], n[1], t.n[2]}, t.paint}, Triangle{{m[0], m[1], m[2]}, {n[0], n[1], n[2]}, t.paint}}) this->Take(part, weigh, cuts - 1);
			return;
		}
		std::array<SoftCorner, 3> c;
		for (int i = 0; i < 3; i++) { c[i].p = t.p[i]; c[i].n = t.n[i]; weigh(c[i]); }
		this->out.corners.push_back(c); this->out.paint.push_back(t.paint);
	}
	struct Ring { V3 at; double wide; };
	/** A trouser leg or a sleeve, from the top down. */
	template <class F> void Tube(const Frame &at, const std::vector<Ring> &rings, const Paint &p, F &&weigh)
	{
		constexpr int N = 18;
		auto way = [&](int q) { const double a = 2 * Pi * q / N; return V3{std::cos(a), std::sin(a), 0}; };
		auto on = [&](size_t j, int q) { return at.At(rings[j].at + way(q) * rings[j].wide); };
		for (int q = 0; q < N; q++) {
			const V3 n0 = at.Way(way(q)), n1 = at.Way(way(q + 1));
			this->Take({{at.At(rings[0].at), on(0, q), on(0, q + 1)}, {at.z, at.z, at.z}, p}, weigh, 0);
			for (size_t j = 0; j + 1 < rings.size(); j++) {
				this->Take({{on(j + 1, q), on(j + 1, q + 1), on(j, q + 1)}, {n0, n1, n1}, p}, weigh, 0);
				this->Take({{on(j + 1, q), on(j, q + 1), on(j, q)}, {n0, n1, n0}, p}, weigh, 0);
			}
		}
	}
};
}

SoftBody MakeSoft(int which)
{
	Maker m;
	SoftCoat &coat = m.out.coat;
	const SoftLook &look = LookOf(which);
	const int kind = piece::BodyKind(look.body);
	for (const Triangle &t : MakePiece(piece::BODY_CHEST + kind).triangles) m.Take(t, [&](SoftCorner &v) {
		coat.hem = std::min(coat.hem, v.p.z);
		if (v.p.z > WAIST) { const double a = Rise(.06, .20, v.p.z), b = Rise(.20, .40, v.p.z); m.Set(v, {{PELVIS, 1 - a}, {SPINE, a * (1 - b)}, {CHEST, b}}); return; }
		const double u = std::atan2(v.p.y, v.p.x) / (Pi / 4) + 8, e = Soft(u - std::floor(u)), c = Rise(WAIST, -.02, v.p.z), r = std::hypot(v.p.x, v.p.y);
		const int i = static_cast<int>(std::floor(u)) % 8, next = (i + 1) % 8, d = std::clamp(static_cast<int>((WAIST - v.p.z) / .06), 0, 15);
		m.Set(v, {{PELVIS, 1 - c}, {COAT + i, c * (1 - e)}, {COAT + next, c * e}});
		for (int k : {i, next}) coat.wall[k][d] = std::max(coat.wall[k][d], r);
	}, 3);
	for (auto &w : coat.wall) for (int d = 1; d < 16; d++) if (w[d] == 0 && d * .06 < WAIST - coat.hem) w[d] = w[d - 1];
	for (const Triangle &t : (look.head ? SoftHead(look.head) : MakePiece(piece::BODY_HEAD + kind)).triangles) m.Take(t, [&](SoftCorner &v) { const double a = Rise(.58, .66, v.p.z); m.Set(v, {{NECK, 1 - a}, {HEAD, a}}); }, 0);
	const Paint cloth = Made(Surface::Cloth, 0xFFFFFF, .9, true), skin = SkinOf(look.tone);
	Paint leg = cloth; leg.second = true; // The colour of the legs goes along as the second one: BothPaints.
	const bool skirt = coat.hem < -.30 && look.body != piece::BODY_SCARF, thick = look.body == piece::BODY_PUFFER, old = look.body == piece::BODY_ELDER;
	const double top = skirt ? std::max(0.0, -coat.hem - .18) : 0; // What a skirt always hides is not made.
	for (int i = 0; i < 2; i++) {
		const double k = i ? -1 : 1;
		const int T = i ? THIGH_R : THIGH_L, A = i ? ARM_R : ARM_L;
		if (look.body != piece::BODY_LONG) {
			std::vector<Maker::Ring> trouser;
			for (int j = 0; j <= 26; j++) {
				const double u = j / 26.0, wide = .068 + .006 * Rise(0, .2, u) - .014 * Rise(.2, .6, u) - .004 * Rise(.6, 1, u) + (.004 + .003 * old) * std::sin(j * 1.9) * Rise(.75, 1, u);
				if (.80 * u < top) continue;
				trouser.push_back({{skirt ? -.010 * std::sin(Pi * Rise(.52, 1, u)) : 0, 0, .01 - .80 * u}, skirt ? .066 - .018 * Rise(.25, .55, u) + .007 * std::sin(Pi * Rise(.55, .95, u)) - .015 * Rise(.70, 1, u) : wide}); // In a skirt one sees a calf and an ankle.
			}
			m.Tube(Frame{}.Moved({0, k * .085, 0}), trouser, leg, [&](SoftCorner &v) { const double a = Rise(-THIGH + .07, -THIGH - .07, v.p.z), h = Rise(-.10, .03, v.p.z) * .5; m.Set(v, {{PELVIS, h}, {T, (1 - a) * (1 - h)}, {T + 1, a}}); });
		}
		for (Triangle t : MakePiece(piece::PERSON_SHOE).triangles) { for (V3 &p : t.p) p = p + V3{0, k * .085, -THIGH - SHANK}; m.Take(t, [&](SoftCorner &v) { m.Set(v, {{T + 2, 1}}); }, 0); }
		const Frame up = Rest(A), elbow = Rest(A + 1);
		/* A sleeve to the wrist, or a short one and an arm out of it. */
		auto arm = [&](double from, double to, double wide, const Paint &p, bool begins) {
			std::vector<Maker::Ring> ring;
			if (begins) ring = {{{0, 0, .035}, .030}, {{0, 0, .022}, .046}};
			for (int j = 0; j <= 20; j++) { const double z = from + (to - from) * j / 20, x = z > -.28 ? .012 * Rise(0, 1, -z / .28) : .012 + .056 * (-z - .28) / .24; ring.push_back({{x, 0, z}, (.054 - .012 * Rise(0, .5, -z)) * wide + (begins ? .003 * std::sin(j * 2.3) * Rise(.15, .28, -z) * Rise(.45, .3, -z) + (thick ? .005 * std::sin(-z * 58) : 0) : 0)}); }
			m.Tube(up, ring, p, [&](SoftCorner &v) { const double z = Dot(v.p - up.o, up.z), e = Rise(ELBOW.z + .06, ELBOW.z - .06, z), h = Rise(-.07, .05, z) * .55; m.Set(v, {{CHEST, h}, {A, (1 - h) * (1 - e)}, {A + 1, (1 - h) * e}}); });
		};
		if (look.bare) { arm(0, -.19, 1.08, cloth, true); arm(-.16, -.53, .78, skin, false); } else arm(0, -.52, thick ? 1.16 : 1, cloth, true);
		for (Triangle t : MakePiece((look.bare ? piece::PERSON_BARE_A : piece::PERSON_FORE_A) + look.tone).triangles) {
			if ((t.p[0].z + t.p[1].z + t.p[2].z) / 3 > -.215) continue; // Only the cuff and the hand of it.
			for (int q = 0; q < 3; q++) { t.p[q] = elbow.At(t.p[q]); t.n[q] = elbow.Way(t.n[q]); }
			m.Take(t, [&](SoftCorner &v) { m.Set(v, {{A + 1, 1}}); }, 0);
		}
	}
	for (auto &t : m.out.corners) for (SoftCorner &c : t) c.p.z += HIPS;
	return std::move(m.out);
}

std::vector<float> SoftTable(int which)
{
	const SoftCoat coat = MakeSoft(which).coat;
	const Gait gait = GaitOf(LookOf(which).body);
	std::vector<float> out;
	out.reserve(size_t(SOFT_ROWS) * SOFT_BONES * 12);
	for (int row = 0; row < SOFT_ROWS; row++) {
		const Pose b = BonesOf(gait, static_cast<SoftClip>(row / SOFT_FRAMES), double(row % SOFT_FRAMES) / SOFT_FRAMES, &coat);
		for (int i = 0; i < SOFT_BONES; i++) {
			/* From the axes of the piece to those of the bone as it rests, and from there to where it is now. What is left after p itself is smaller, so half a number is fine enough. */
			Frame r = Rest(i);
			r.o.z += HIPS;
			const Frame &f = b[i];
			auto to = [&](V3 d) { return f.Way({Dot(d, r.x), Dot(d, r.y), Dot(d, r.z)}); };
			const V3 x = to({1, 0, 0}), y = to({0, 1, 0}), z = to({0, 0, 1}), o = f.o - to(r.o);
			for (const auto &line : {std::array{x.x - 1, y.x, z.x, o.x}, std::array{x.y, y.y - 1, z.y, o.y}, std::array{x.z, y.z, z.z - 1, o.z}}) for (double v : line) out.push_back(static_cast<float>(v));
		}
	}
	return out;
}

Shape Bend(const Placement &who)
{
	const SoftBody body = MakeSoft(who.piece);
	const std::vector<float> table = SoftTable(who.piece);
	const double base = piece::BodyKind(LookOf(who.piece).body) * SOFT_ROWS, much = std::floor(who.stretch.z) / 255;
	const V3 first = FirstOf(who.tint), second = SecondOf(who.tint);
	Shape out;
	for (size_t k = 0; k < body.corners.size(); k++) {
		Triangle t; t.paint = body.paint[k];
		if (t.paint.tinted) { const V3 c = t.paint.second ? second : first; t.paint.rgb = {t.paint.rgb.x * c.x, t.paint.rgb.y * c.y, t.paint.rgb.z * c.z}; t.paint.tinted = t.paint.second = false; }
		for (int i = 0; i < 3; i++) {
			const SoftCorner &c = body.corners[k][i];
			double m[12] = {};
			for (int q = 0; q < 2; q++) {
				const double row = (q ? who.stretch.y : who.stretch.x) - base, start = std::floor(row / SOFT_FRAMES) * SOFT_FRAMES, at = row - start, part = at - std::floor(at);
				for (int n = 0; n < 2; n++) for (int b = 0; b < 3; b++) {
					const double w = (q ? 1 - much : much) * (n ? part : 1 - part) * c.weight[b];
					const float *from = &table[(static_cast<size_t>(start) + (static_cast<size_t>(at) + n) % SOFT_FRAMES) * SOFT_BONES * 12 + c.bone[b] * 12];
					for (int j = 0; j < 12; j++) m[j] += w * from[j];
				}
			}
			auto by = [&](V3 v, double one) { return v + V3{m[0] * v.x + m[1] * v.y + m[2] * v.z + m[3] * one, m[4] * v.x + m[5] * v.y + m[6] * v.z + m[7] * one, m[8] * v.x + m[9] * v.y + m[10] * v.z + m[11] * one}; };
			t.p[i] = who.frame.At(by(c.p, 1) * who.scale); t.n[i] = who.frame.Way(Norm(by(c.n, 0)));
		}
		out.triangles.push_back(t);
	}
	return out;
}

} // namespace
