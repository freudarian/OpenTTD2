// Riverfold: pieces of people and animals that move. x points forward, y to the left. Where a piece turns is its origin.
#include "hull.h"
#include "soft_bones.h"
#include "rvart/life.h"
#include "rvart/safe.h"

namespace rv::art {

namespace {

using namespace colour;
const Paint Coat = Made(Surface::Cloth, 0xFFFFFF, .9, true), Fur = Made(Surface::Cloth, 0xFFFFFF, .85, true), Dark = Made(Surface::Plain, 0x2A211C, .6), Eye = Made(Surface::Glass, 0x15100D, .1), Linen = Made(Surface::Cloth, 0xF6F1E4, .9), Shoe = Made(Surface::Plain, 0x3A2A22, .6), Pale = Made(Surface::Cloth, 0xF7F0E2, .85), Beak = Made(Surface::Plain, 0xE8952E, .5), Leather = Made(Surface::Cloth, 0x8A5A34, .7);
using bones::SkinOf;
SafeFunction<Paint(V3)> All(const Paint &p) { return [p](V3) { return p; }; }

/** Frame for Loft that stands: x goes up, and `down` of a cut is to the front. */
Frame Standing(const Frame &f) { Frame g = f; g.x = f.z; g.y = f.y; g.z = -f.x; return g; }
/** Cut through something that stands: height, how far its middle is forward, half width, and how far it goes back and to the front. */
LoftCut At(double z, double x, double wide, double back, double front) { return {z, -x, wide, back, front}; }

/* ---- People. The origin is at the hips, .86 m above the ground. ---- */

struct Looks { int tone; uint32_t hair, hat, second; };

/** `neck` becomes the number of triangles before it: all that comes later belongs to the head and turns with it. */
void Head(Shape &s, size_t &neck, V3 at, double size, int tone, const Paint &hair, bool smile = true)
{
	neck = s.triangles.size();
	const Placed p(s, s.at.Moved(at));
	const double k = size;
	const Paint skin = SkinOf(tone);
	s.Bar({-.01, 0, -.20}, {0, 0, -.05 * k}, .052, .050, 14, skin, false);
	s.Blob({0, 0, 0}, {.108 * k, .100 * k, .130 * k}, 22, skin);
	s.Blob({.045 * k, 0, -.055 * k}, {.068 * k, .075 * k, .065 * k}, 14, skin);
	s.Blob({.112 * k, 0, -.012 * k}, {.022 * k, .017 * k, .022 * k}, 10, skin.Times(.94));
	for (double q : {-1.0, 1.0}) {
		s.Blob({.098 * k, q * .038 * k, .022 * k}, {.009 * k, .011 * k, .015 * k}, 8, Eye);
		s.Beam({.105 * k, q * .022 * k, .054 * k}, {.091 * k, q * .056 * k, .054 * k}, {0, 0, 1}, .008 * k, .010 * k, hair, .002);
		s.Blob({.082 * k, q * .056 * k, -.022 * k}, {.018 * k, .018 * k, .014 * k}, 8, Mix(skin.rgb, Rgb(0xE07A6A), .35).x > 0 ? Paint{Mix(skin.rgb, Rgb(0xE07A6A), .35), .8, Surface::Plain, false} : skin);
		s.Blob({-.004 * k, q * .101 * k, -.004 * k}, {.020 * k, .012 * k, .028 * k}, 8, skin.Times(.95));
	}
	if (smile) { const V3 lips[] = {{.087 * k, -.038 * k, -.040 * k}, {.104 * k, -.024 * k, -.057 * k}, {.109 * k, 0, -.065 * k}, {.104 * k, .024 * k, -.057 * k}, {.087 * k, .038 * k, -.040 * k}}; s.Tube(lips, .005 * k, .005 * k, 6, Made(Surface::Plain, 0xA8493E, .7)); }
}
void ShortHair(Shape &s, V3 at, double k, const Paint &hair, bool hat = false)
{
	const Placed p(s, s.at.Moved(at));
	s.Blob({-.022 * k, 0, .030 * k}, {(hat ? .104 : .112) * k, (hat ? .106 : .110) * k, (hat ? .100 : .122) * k}, 20, hair);
	if (!hat) for (int i = 0; i < 5; i++) s.Blob({.062 * k, (i - 2) * .034 * k, (.108 - .005 * (i - 2) * (i - 2)) * k}, {.038 * k, .026 * k, .026 * k}, 8, hair);
}
void LongHair(Shape &s, V3 at, double k, const Paint &hair, bool bun, bool hat = false)
{
	const Placed p(s, s.at.Moved(at));
	s.Blob({-.024 * k, 0, .030 * k}, {.118 * k, .116 * k, .124 * k}, 20, hair);
	for (double q : {-1.0, 1.0}) s.Blob({.018 * k, q * .094 * k, -.005 * k}, {.055 * k, .028 * k, .085 * k}, 12, hair);
	if (!hat) for (double q : {-1.0, 1.0}) s.Blob({.058 * k, q * .040 * k, .096 * k}, {.045 * k, .052 * k, .030 * k}, 10, hair);
	if (bun) s.Blob({-.13 * k, 0, .055 * k}, {.055 * k, .06 * k, .055 * k}, 14, hair); else s.Blob({-.072 * k, 0, -.075 * k}, {.060 * k, .100 * k, .115 * k}, 14, hair);
}
/** Chest and coat down to `low`. */
void Torso(Shape &s, const Paint &cloth, double low, double flare, double belly = 0)
{
	const Placed p(s, Standing(s.at));
	std::vector<LoftCut> cut;
	const double room = flare + .17 * std::max(0.0, -low - .05); // For the legs that walk below it.
	if (low < -.05) cut.push_back(At(low, 0, .165 + flare, .125 + room, .125 + room));
	cut.push_back(At(-.03, 0, .162 + flare * .3, .120, .122 + belly * .6)); cut.push_back(At(.12, 0, .146, .110, .117 + belly)); cut.push_back(At(.28, 0, .163, .115, .125 + belly * .5)); cut.push_back(At(.42, -.005, .183, .118, .124)); cut.push_back(At(.51, -.01, .180, .104, .100)); cut.push_back(At(.555, -.01, .148, .086, .082)); cut.push_back(At(.585, -.01, .098, .068, .065)); cut.push_back(At(.61, -.005, .055, .052, .052));
	Loft(s, cut, 28, All(cloth));
}
/** On the front of a Torso, `out` metres before its cloth. What lies on a chest follows it, so that nothing floats when somebody is seen from the side. */
V3 OnChest(double z, double y, double out, double belly = 0)
{
	const double at[][3] = {{-.03, .162, .122 + belly * .6}, {.12, .146, .117 + belly}, {.28, .163, .125 + belly * .5}, {.42, .183, .119}, {.51, .180, .090}, {.555, .148, .072}, {.585, .098, .055}, {.61, .055, .047}};
	size_t i = 1; while (i + 1 < std::size(at) && at[i][0] < z) i++;
	const double w = std::clamp((z - at[i - 1][0]) / (at[i][0] - at[i - 1][0]), 0.0, 1.0), wide = at[i - 1][1] + (at[i][1] - at[i - 1][1]) * w, deep = at[i - 1][2] + (at[i][2] - at[i - 1][2]) * w;
	return {deep * std::sqrt(std::max(.1, 1 - y * y / (wide * wide))) + out, y, z};
}
/** A band over the chest between two places (height and side), from the top down. Its front is `out` metres before the cloth. */
void OverChest(Shape &s, double z0, double y0, double z1, double y1, double wide, double out, const Paint &p)
{
	constexpr int N = 8;
	const V3 across = Norm({0, z0 - z1, y1 - y0}) * (wide / 2);
	auto on = [&](int i, double k, double far) { const double u = double(i) / N; return OnChest(z0 + (z1 - z0) * u + across.z * k, y0 + (y1 - y0) * u + across.y * k, far); };
	for (int i = 0; i < N; i++) {
		s.Quad(on(i + 1, -1, out), on(i + 1, 1, out), on(i, 1, out), on(i, -1, out), p);
		s.Quad(on(i + 1, 1, out), on(i + 1, 1, -.01), on(i, 1, -.01), on(i, 1, out), p); s.Quad(on(i + 1, -1, -.01), on(i + 1, -1, out), on(i, -1, out), on(i, -1, -.01), p);
	}
	s.Quad(on(N, -1, -.01), on(N, 1, -.01), on(N, 1, out), on(N, -1, out), p);
}
void Buttons(Shape &s, double low, double high, int count, const Paint &p, double belly = 0) { for (int i = 0; i < count; i++) s.Blob(OnChest(low + (high - low) * i / std::max(1, count - 1), 0, .004, belly), {.008, .013, .013}, 8, p); }
/** The flaps of two pockets, as round as the coat. `out`: how far it stands out there. */
void Pockets(Shape &s, double z, double out, const Paint &p) { for (double k : {-1.0, 1.0}) s.Beam({.108 + out, k * .070, z}, {.064 + out, k * (.140 + out), z}, {0, 0, 1}, .020, .016, p, .005); }
void Collar(Shape &s, const Paint &p) { for (double k : {-1.0, 1.0}) s.Beam({.082, k * .012, .47}, {.03, k * .088, .605}, {.3, 1, 0}, .055, .022, p, .006); }
void Belt(Shape &s, double z, double wide, double deep, const Paint &p)
{
	std::vector<V3> ring; for (int i = 0; i <= 28; i++) { const double t = 2 * Pi * i / 28; ring.push_back({deep * std::cos(t), wide * std::sin(t), z}); }
	s.Tube(ring, .017, .017, 8, p); s.Box({deep - .005, -.025, z - .024}, {deep + .024, .025, z + .024}, Brass, .005);
}

/** One half of what shows of a shirt between the sides of a jacket that is closed at `low`. */
void Shirt(Shape &s, double k, double low, const Paint &p = Linen)
{
	constexpr int N = 8; auto on = [&](int i, double y) { const double u = double(i) / N; return OnChest(low + (.565 - low) * u, k * y * u, .004); };
	for (int i = 0; i < N; i++) { const V3 a = on(i, 0), b = on(i, .088), c = on(i + 1, .088), d = on(i + 1, 0); k > 0 ? s.Quad(a, b, c, d, p) : s.Quad(a, d, c, b, p); }
}

constexpr V3 HEAD{.012, 0, .765};

void PersonBody(Shape &s, int which, size_t &neck)
{
	const int i = which - piece::BODY_GENT;
	switch (which) {
		case piece::BODY_GENT: {
			const Paint hair = Made(Surface::Plain, 0x4A3322, .9), hat = Made(Surface::Cloth, 0x5A4636, .9);
			Torso(s, Coat, -.24, .02); Collar(s, Coat.Times(.8)); for (double k : {-1.0, 1.0}) Shirt(s, k, .43); OverChest(s, .565, 0, .455, 0, .022, .008, Made(Surface::Cloth, 0xA8402F, .7));
			Buttons(s, -.02, .24, 3, Dark); Pockets(s, -.01, .004, Coat.Times(.75));
			Head(s, neck, HEAD, 1, 0, hair); ShortHair(s, HEAD, .98, hair, true);
			s.Box({.108, -.035, .72}, {.124, .035, .733}, hair, .005);
			s.Lathe(HEAD + V3{-.008, 0, .062}, {{.10, -.004}, {.205, .0}, {.215, .012}, {.205, .020}, {.128, .024}, {.122, .10}, {.100, .135}, {.03, .118}, {0, .118}}, 28, hat); s.Lathe(HEAD + V3{-.008, 0, .084}, {{.126, 0}, {.131, .003}, {.129, .030}, {.122, .032}}, 28, Dark);
			break;
		}
		case piece::BODY_LADY: {
			const Paint hair = Made(Surface::Plain, 0x8A4A26, .9);
			Torso(s, Coat, -.06, 0); { const Placed p(s, Standing(s.at)); Loft(s, {At(-.44, 0, .262, .245, .275), At(-.30, 0, .235, .212, .250), At(-.10, 0, .197, .163, .182), At(.06, 0, .160, .125, .130), At(.13, 0, .140, .108, .115)}, 32, All(Coat)); }
			for (int n = 0; n < 9; n++) { const double t = 2 * Pi * (n + .5) / 9; s.Bar({(std::cos(t) > 0 ? .272 : .240) * std::cos(t), .254 * std::sin(t), -.435}, {.128 * std::cos(t), .150 * std::sin(t), .08}, .012, .006, 6, Coat.Times(.85)); }
			Belt(s, .135, .148, .122, Leather);
			{ const V3 scarf[] = {{.03, .085, .60}, {.092, .03, .555}, {.092, -.03, .555}, {.03, -.085, .60}}; s.Tube(scarf, .024, .024, 8, Made(Surface::Cloth, 0xF2D06A, .8)); }
			Head(s, neck, HEAD, .97, 0, hair); LongHair(s, HEAD, 1, hair, true);
			s.Lathe(HEAD + V3{-.02, 0, .098}, {{.09, -.01}, {.150, .0}, {.155, .012}, {.118, .02}, {.110, .062}, {.07, .076}, {0, .078}}, 26, Coat.Times(.8)); s.Blob(HEAD + V3{.045, .085, .135}, {.03, .02, .03}, 10, Made(Surface::Plain, 0xD8503F, .6));
			break;
		}
		case piece::BODY_ELDER: {
			const Paint hair = Made(Surface::Plain, 0xDDD8CC, .9);
			Torso(s, Coat, -.16, .01, .03); Collar(s, Linen); Buttons(s, .02, .42, 5, Brass, .03);
			Head(s, neck, HEAD + V3{.02, 0, -.01}, 1, 0, hair); s.Blob(HEAD + V3{-.02, 0, -.01}, {.108, .114, .075}, 16, hair); s.Blob(HEAD + V3{.055, 0, -.095}, {.070, .078, .065}, 14, hair); for (double k : {-1.0, 1.0}) s.Blob(HEAD + V3{.118, k * .030, -.045}, {.020, .036, .015}, 8, hair);
			for (double k : {-1.0, 1.0}) { std::vector<V3> o; for (int n = 0; n <= 12; n++) { const double t = 2 * Pi * n / 12; o.push_back(HEAD + V3{.126, k * .040 + .026 * std::cos(t), .010 + .022 * std::sin(t)}); } s.Tube(o, .004, .004, 5, Brass); }
			{ const Paint cap = Made(Surface::Cloth, 0x6E6250, .95); s.Lathe(HEAD + V3{.0, 0, .058}, {{.112, 0}, {.128, .010}, {.142, .032}, {.110, .062}, {0, .072}}, 24, cap); s.Box(HEAD + V3{.07, -.075, .055}, HEAD + V3{.175, .075, .070}, cap.Times(.85), .006); }
			break;
		}
		case piece::BODY_GRANNY: {
			const Paint hair = Made(Surface::Plain, 0xE6E2D8, .9), scarf = Made(Surface::Cloth, 0xC8503F, .85);
			Torso(s, Coat, -.06, 0, .03); { const Placed p(s, Standing(s.at)); Loft(s, {At(-.62, 0, .238, .222, .268), At(-.40, 0, .228, .208, .258), At(-.10, 0, .205, .170, .192), At(.08, 0, .175, .135, .150)}, 30, All(Coat.Times(.75))); }
			{ const V3 a{.262, -.12, -.40}, b{.262, .12, -.40}, c{.168, .10, .09}, d{.168, -.10, .09}; s.Quad(a, b, c, d, Linen); for (double k : {-1.0, 1.0}) s.Beam({.250, k * .12, -.40}, {.158, k * .10, .09}, {0, 1, 0}, .012, .030, Linen, .004); s.Beam({.250, -.12, -.40}, {.250, .12, -.40}, {0, 0, 1}, .012, .030, Linen, .004); } Buttons(s, .16, .48, 4, Linen, .03);
			Head(s, neck, HEAD + V3{.02, 0, -.02}, .97, 1, hair); for (double k : {-1.0, 1.0}) s.Blob(HEAD + V3{.076, k * .034, .068}, {.030, .040, .020}, 10, hair);
			s.Blob(HEAD + V3{-.012, 0, .012}, {.116, .122, .135}, 20, scarf); s.Blob(HEAD + V3{-.06, 0, -.10}, {.085, .10, .09}, 14, scarf); s.Blob(HEAD + V3{.075, 0, -.135}, {.028, .045, .025}, 10, scarf);
			break;
		}
		case piece::BODY_WORKER: {
			const Paint hair = Made(Surface::Plain, 0x2E2622, .9), blue = Made(Surface::Cloth, 0x3F5F86, .9);
			Torso(s, Coat, -.02, 0, .015); { const Placed p(s, Standing(s.at)); Loft(s, {At(-.13, 0, .172, .130, .135), At(-.02, 0, .170, .130, .143), At(.14, 0, .160, .121, .138), At(.17, 0, .158, .119, .136)}, 26, All(blue)); }
			s.Beam({.139, 0, .14}, {.137, 0, .42}, {0, 1, 0}, .20, .02, blue, .008); s.Box({.146, -.055, .24}, {.158, .055, .34}, blue.Times(.8), .005);
			for (double k : {-1.0, 1.0}) { const V3 strap[] = {{.138, k * .08, .41}, {.095, k * .10, .54}, {.0, k * .10, .592}, {-.09, k * .075, .52}, {-.128, k * .05, .30}, {-.125, k * .06, .15}}; s.Tube(strap, .014, .014, 6, blue); s.Blob({.150, k * .08, .405}, {.008, .014, .014}, 8, Brass); }
			Head(s, neck, HEAD, 1.02, 1, hair); ShortHair(s, HEAD, 1, hair, true);
			{ const Paint cap = Made(Surface::Cloth, 0x3A4048, .9); s.Lathe(HEAD + V3{-.01, 0, .055}, {{.118, 0}, {.130, .012}, {.150, .045}, {.12, .075}, {0, .082}}, 24, cap); s.Box(HEAD + V3{.07, -.075, .050}, HEAD + V3{.185, .075, .064}, cap.Times(.8), .006); }
			break;
		}
		case piece::BODY_CASUAL: {
			const Paint hair = Made(Surface::Plain, 0x6E4A2C, .9);
			Torso(s, Coat, -.08, .006); s.Beam({.130, 0, -.07}, {.112, 0, .50}, {0, 1, 0}, .012, .016, Zinc, .003); for (double z : {-.075}) Belt(s, z, .168, .130, Coat.Times(.7));
			{ const V3 hood[] = {{.05, .092, .58}, {-.05, .098, .60}, {-.12, .0, .57}, {-.05, -.098, .60}, {.05, -.092, .58}}; s.Tube(hood, .036, .036, 10, Coat.Times(.88)); }
			for (double k : {-1.0, 1.0}) { s.Box({.08, k * .10 - .045, .02}, {.135, k * .10 + .045, .11}, Coat.Times(.85), .012); s.Bar({.10, k * .03, .54}, {.125, k * .03, .40}, .005, .005, 5, Linen); }
			Head(s, neck, HEAD, 1, 1, hair); ShortHair(s, HEAD, 1.03, hair);
			break;
		}
		case piece::BODY_PACK: {
			const Paint hair = Made(Surface::Plain, 0x2E2622, .9), pack = Made(Surface::Cloth, 0x3F7D74, .85);
			Torso(s, Coat, -.10, .008); s.Box({-.27, -.135, .08}, {-.09, .135, .52}, pack, .05); s.Box({-.31, -.10, .11}, {-.255, .10, .28}, pack.Times(1.25), .025); s.Bar({-.18, -.15, .555}, {-.18, .15, .555}, .05, .05, 14, Made(Surface::Cloth, 0xE0A02E, .85));
			for (double k : {-1.0, 1.0}) { const V3 strap[] = {{-.10, k * .10, .56}, {.0, k * .105, .60}, {.095, k * .10, .52}, {.130, k * .105, .36}, {.09, k * .150, .18}, {-.08, k * .14, .12}}; s.Tube(strap, .017, .017, 7, pack.Times(.8)); }
			Head(s, neck, HEAD, 1, 2, hair); ShortHair(s, HEAD, 1.02, hair, true); { const Paint cap = Made(Surface::Cloth, 0xD8503F, .8); s.Lathe(HEAD + V3{-.012, 0, .058}, {{.120, 0}, {.126, .01}, {.112, .058}, {.06, .088}, {0, .094}}, 24, cap); s.Box(HEAD + V3{.07, -.07, .056}, HEAD + V3{.20, .07, .070}, cap, .006); }
			break;
		}
		case piece::BODY_COAT: {
			const Paint hair = Made(Surface::Plain, 0xC9963F, .9);
			Torso(s, Coat, -.30, .045); Collar(s, Coat.Times(.82)); Belt(s, .12, .156, .124, Coat.Times(.7)); for (double k : {-1.0, 1.0}) for (double z : {.02, .22, .32}) s.Blob({.128, k * .05, z}, {.010, .013, .013}, 8, Dark);
			{ const Paint wool = Made(Surface::Cloth, 0xE0703F, .95); const V3 round[] = {{.07, .07, .60}, {.09, 0, .58}, {.07, -.07, .60}, {-.03, -.085, .625}, {-.075, 0, .63}, {-.03, .085, .625}, {.07, .07, .60}}; s.Tube(round, .034, .034, 10, wool); OverChest(s, .58, .045, .28, .06, .075, .018, wool); for (int n = 0; n < 4; n++) s.Bar(OnChest(.285, .032 + n * .018, .012), OnChest(.245, .032 + n * .018, .012), .005, .005, 5, wool); }
			Head(s, neck, HEAD, .97, 0, hair); LongHair(s, HEAD, 1, hair, false);
			break;
		}
		case piece::BODY_BOY: {
			/* Children are made smaller as a whole, so their heads are large here. */
			const Paint hair = Made(Surface::Plain, 0x8A5A2C, .9);
			Torso(s, Coat, -.06, 0); for (int n = 0; n < 3; n++) { const Placed p(s, Standing(s.at)); const double z = .12 + n * .13; Loft(s, {At(z, 0, .154 + n * .012, .117, .123 + n * .003), At(z + .05, 0, .158 + n * .012, .118, .126 + n * .002)}, 24, All(Linen)); }
			Head(s, neck, HEAD + V3{0, 0, .05}, 1.32, 0, hair); ShortHair(s, HEAD + V3{0, 0, .05}, 1.34, hair); s.Blob(HEAD + V3{-.02, .02, .235}, {.05, .03, .05}, 8, hair);
			break;
		}
		case piece::BODY_SUIT_A: case piece::BODY_SUIT_B: {
			/* A jacket that is open at the chest, with a white shirt and a tie. No hat. */
			const bool other = which == piece::BODY_SUIT_B;
			const Paint hair = Made(Surface::Plain, other ? 0x1E1917 : 0x5A3D26, .9), tie = Made(Surface::Cloth, other ? 0xD9A02E : 0xB23A34, .7);
			Torso(s, Coat, -.17, .012);
			for (double k : {-1.0, 1.0}) Shirt(s, k, .27);
			OverChest(s, .555, 0, .30, 0, .034, .009, tie); s.Blob(OnChest(.560, 0, .006), {.016, .020, .018}, 8, tie);
			for (double k : {-1.0, 1.0}) { OverChest(s, .575, k * .100, .25, k * .016, .040, .011, Coat.Times(.78)); s.Beam({.095, k * .015, .575}, {.03, k * .080, .612}, {.3, 1, 0}, .036, .016, Linen, .004); } Pockets(s, .03, 0, Coat.Times(.78));
			Buttons(s, .10, .21, 2, Dark); s.Beam(OnChest(.395, .078, .002), OnChest(.395, .116, .002), {0, 0, 1}, .018, .010, Linen, .003);
			Head(s, neck, HEAD, 1, other ? 2 : 0, hair); ShortHair(s, HEAD, other ? 1.0 : 1.02, hair);
			if (other) for (double k : {-1.0, 1.0}) { std::vector<V3> o; for (int n = 0; n <= 12; n++) { const double t = 2 * Pi * n / 12; o.push_back(HEAD + V3{.112, k * .038 + .025 * std::cos(t), .022 + .019 * std::sin(t)}); } s.Tube(o, .004, .004, 5, Dark); s.Bar(HEAD + V3{.108, k * .062, .025}, HEAD + V3{.0, k * .104, .025}, .004, .004, 5, Dark); }
			break;
		}
		case piece::BODY_SMART: {
			/* A short jacket over a narrow skirt. */
			const Paint hair = Made(Surface::Plain, 0x33231B, .9);
			Torso(s, Coat, -.10, .030);
			{ const Placed p(s, Standing(s.at)); Loft(s, {At(-.38, 0, .174, .150, .172), At(-.22, 0, .180, .152, .162), At(-.08, 0, .168, .130, .132), At(.04, 0, .140, .105, .108)}, 28, All(Coat.Times(.55))); }
			for (double k : {-1.0, 1.0}) Shirt(s, k, .30);
			for (double k : {-1.0, 1.0}) OverChest(s, .575, k * .096, .28, k * .014, .036, .011, Coat.Times(.8));
			Belt(s, .13, .153, .119, Dark);
			Head(s, neck, HEAD, .97, 1, hair); LongHair(s, HEAD, 1, hair, true); for (double k : {-1.0, 1.0}) s.Blob(HEAD + V3{.0, k * .112, -.045}, {.011, .009, .013}, 8, Brass);
			break;
		}
		case piece::BODY_STRAW: {
			/* A shirt, braces, a red cloth at the neck and a wide hat. */
			const Paint hair = Made(Surface::Plain, 0x5A4028, .9), vest = Made(Surface::Cloth, 0x6A5038, .95), straw = Made(Surface::Cloth, 0xE2C277, .95);
			Torso(s, Coat, -.04, .004, .012);
			for (double k : {-1.0, 1.0}) { const V3 strap[] = {OnChest(0, k * .085, .006, .012), OnChest(.16, k * .085, .006, .012), OnChest(.30, k * .085, .006, .006), OnChest(.42, k * .088, .006), OnChest(.51, k * .096, .006), {.0, k * .100, .592}, {-.09, k * .080, .53}, {-.118, k * .055, .32}, {-.113, k * .06, .0}}; s.Tube(strap, .014, .014, 6, vest); }
			Belt(s, -.02, .163, .126, Leather);
			{ const V3 cloth[] = {{.03, .080, .60}, {.090, .03, .565}, {.090, -.03, .565}, {.03, -.080, .60}, {-.06, 0, .615}, {.03, .080, .60}}; s.Tube(cloth, .022, .022, 8, Made(Surface::Cloth, 0xC0452F, .85)); s.Tri({.110, -.05, .57}, {.130, 0, .47}, {.110, .05, .57}, Made(Surface::Cloth, 0xC0452F, .85)); }
			Head(s, neck, HEAD, 1.02, 1, hair); ShortHair(s, HEAD, 1, hair, true);
			s.Lathe(HEAD + V3{-.008, 0, .060}, {{.10, .004}, {.200, -.014}, {.262, -.004}, {.264, .008}, {.200, .004}, {.130, .020}, {.122, .085}, {.095, .118}, {.03, .110}, {0, .112}}, 30, straw); s.Lathe(HEAD + V3{-.008, 0, .080}, {{.127, 0}, {.132, .003}, {.129, .030}, {.123, .032}}, 28, Made(Surface::Cloth, 0x8A3A2C, .85));
			break;
		}
		case piece::BODY_LONG: {
			/* Until about 1920: a skirt to the shoes, a high collar and a wide hat. */
			const Paint hair = Made(Surface::Plain, 0x5A3622, .9), blouse = Made(Surface::Cloth, 0xEFE6D2, .9), straw = Made(Surface::Cloth, 0xD8C49A, .95);
			Torso(s, blouse, -.04, 0); { const Placed p(s, Standing(s.at)); Loft(s, {At(-.80, -.02, .275, .300, .240), At(-.55, -.01, .235, .245, .205), At(-.25, 0, .200, .185, .165), At(-.04, 0, .165, .130, .130), At(.12, 0, .150, .114, .121)}, 32, All(Coat)); }
			for (int n = 0; n < 11; n++) { const double t = 2 * Pi * (n + .5) / 11; s.Bar({-.03 + .275 * std::cos(t), .268 * std::sin(t), -.79}, {.115 * std::cos(t), .140 * std::sin(t), .06}, .012, .005, 6, Coat.Times(.85)); }
			Belt(s, .12, .155, .122, Dark); s.Lathe({-.004, 0, .585}, {{.066, 0}, {.062, .02}, {.057, .075}, {.050, .078}}, 20, Linen); s.Blob({.066, 0, .600}, {.012, .020, .020}, 10, Brass);
			Buttons(s, .18, .50, 5, Linen);
			Head(s, neck, HEAD, .97, 0, hair); LongHair(s, HEAD, 1, hair, true);
			s.Lathe(HEAD + V3{-.015, 0, .080}, {{.09, -.006}, {.190, -.004}, {.225, .008}, {.190, .012}, {.110, .018}, {.102, .072}, {0, .080}}, 28, straw); s.Lathe(HEAD + V3{-.015, 0, .098}, {{.112, 0}, {.117, .003}, {.112, .032}, {.105, .034}}, 26, Coat.Times(.8));
			for (int n = 0; n < 3; n++) s.Blob(HEAD + V3{.055 - n * .045, .115, .125 + (n % 2) * .012}, {.030, .026, .028}, 10, Made(Surface::Plain, n == 1 ? 0xF1E3C4 : 0xC8505A, .7));
			break;
		}
		case piece::BODY_TEE: {
			const Paint hair = Made(Surface::Plain, 0x241C19, .9);
			Torso(s, Coat, -.09, .004); s.Lathe({-.004, 0, .565}, {{.108, 0}, {.092, .020}, {.074, .028}, {.070, .018}}, 24, Coat.Times(.8));
			{ const Placed p(s, Standing(s.at)); Loft(s, {At(.26, 0, .1650, .117, .1275), At(.34, 0, .1755, .1195, .1285)}, 28, All(Coat.Times(.7))); }
			Head(s, neck, HEAD, 1, 2, hair); ShortHair(s, HEAD, 1.03, hair);
			break;
		}
		case piece::BODY_SUMMER: {
			/* A light dress with a pony-tail. */
			const Paint hair = Made(Surface::Plain, 0x4A2E20, .9);
			Torso(s, Coat, -.02, 0); { const Placed p(s, Standing(s.at)); Loft(s, {At(-.34, 0, .232, .208, .208), At(-.20, 0, .206, .176, .176), At(-.05, 0, .172, .138, .140), At(.12, 0, .142, .107, .114)}, 32, All(Coat)); Loft(s, {At(-.365, 0, .238, .213, .213), At(-.325, 0, .233, .209, .209)}, 32, All(Linen)); }
			Belt(s, .125, .149, .120, Linen);
			for (double k : {-1.0, 1.0}) { Shirt(s, k, .44, SkinOf(1)); OverChest(s, .575, k * .088, .435, k * .006, .018, .009, Linen); }
			Head(s, neck, HEAD, .97, 1, hair); LongHair(s, HEAD, 1, hair, true); { const V3 tail[] = {HEAD + V3{-.14, 0, .07}, HEAD + V3{-.20, 0, .03}, HEAD + V3{-.20, 0, -.07}, HEAD + V3{-.175, 0, -.15}}; s.Tube(tail, .042, .014, 10, hair); s.Blob(HEAD + V3{-.135, 0, .068}, {.026, .036, .036}, 10, Coat.Times(.9)); }
			break;
		}
		case piece::BODY_PUFFER: {
			/* Quilted, with a woollen hat. */
			const Paint hair = Made(Surface::Plain, 0x3A2A20, .9), wool = Coat.Times(.6);
			Torso(s, Coat.Times(.8), -.12, .012);
			{ const Placed p(s, Standing(s.at)); std::vector<LoftCut> cut; for (int n = 0; n < 6; n++) for (int q = 0; q < 4; q++) { const double z = -.12 + (n + q / 4.0) * .108, bulge = .016 * std::sin(Pi * (q + .35) / 4), narrow = z > .42 ? (z - .42) * .55 : 0; cut.push_back(At(z, 0, .180 + bulge - narrow, .133 + bulge - narrow * .6, .137 + bulge - narrow * .6)); } Loft(s, cut, 28, All(Coat)); }
			s.Beam({.155, 0, -.11}, {.128, 0, .50}, {0, 1, 0}, .018, .014, Zinc, .003);
			s.Lathe({-.004, 0, .545}, {{.115, -.01}, {.122, .02}, {.108, .065}, {.090, .070}, {.075, .05}}, 24, Coat.Times(.9));
			Head(s, neck, HEAD, 1, 1, hair); ShortHair(s, HEAD, 1, hair, true);
			s.Lathe(HEAD + V3{-.014, 0, .040}, {{.112, 0}, {.128, .006}, {.128, .040}, {.118, .046}, {.108, .090}, {.065, .122}, {0, .130}}, 26, wool); s.Blob(HEAD + V3{-.014, 0, .185}, {.034, .034, .032}, 12, Made(Surface::Cloth, 0xF1E9D8, .95));
			break;
		}
		case piece::BODY_SCARF: {
			/* A long winter coat, a scarf around the neck and a hat with a narrow brim. */
			const Paint hair = Made(Surface::Plain, 0x3E2C20, .9), wool = Made(Surface::Cloth, 0xC9A24A, .95), hat = Made(Surface::Cloth, 0x3A3A40, .9);
			Torso(s, Coat, -.36, .035); Collar(s, Coat.Times(.75)); for (double k : {-1.0, 1.0}) { for (double z : {.05, .18, .31}) s.Blob({.124, k * .045, z}, {.012, .013, .013}, 8, Dark); } Pockets(s, -.03, .012, Coat.Times(.75));
			{ const V3 round[] = {{.075, .07, .60}, {.095, 0, .585}, {.075, -.07, .60}, {-.03, -.088, .625}, {-.078, 0, .63}, {-.03, .088, .625}, {.075, .07, .60}}; s.Tube(round, .036, .036, 10, wool); OverChest(s, .58, -.045, .33, -.05, .070, .018, wool); }
			Head(s, neck, HEAD, 1, 0, hair); ShortHair(s, HEAD, .98, hair, true);
			s.Lathe(HEAD + V3{-.008, 0, .062}, {{.10, -.004}, {.165, .004}, {.172, .014}, {.160, .016}, {.126, .020}, {.118, .088}, {.090, .112}, {.03, .100}, {0, .100}}, 28, hat); s.Lathe(HEAD + V3{-.008, 0, .080}, {{.125, 0}, {.129, .003}, {.126, .028}, {.120, .030}}, 28, Dark);
			break;
		}
		default: {
			const Paint hair = Made(Surface::Plain, i ? 0x3A2A22 : 0, .9);
			Torso(s, Coat, -.04, 0); { const Placed p(s, Standing(s.at)); Loft(s, {At(-.34, 0, .275, .255, .255), At(-.22, 0, .240, .215, .215), At(-.05, 0, .190, .155, .155), At(.10, 0, .152, .117, .122)}, 30, All(Coat)); }
			s.Lathe({0, 0, .545}, {{.105, .0}, {.112, .012}, {.075, .05}}, 20, Linen);
			const V3 h = HEAD + V3{0, 0, .05}; Head(s, neck, h, 1.30, 1, hair); { const Placed p(s, s.at.Moved(h)); s.Blob({-.030, 0, .040}, {.150, .148, .155}, 20, hair); for (double k : {-1.0, 1.0}) s.Blob({.078, k * .052, .122}, {.055, .066, .038}, 10, hair); }
			for (double k : {-1.0, 1.0}) { const V3 tail[] = {h + V3{-.04, k * .145, .06}, h + V3{-.06, k * .215, .07}, h + V3{-.06, k * .245, -.02}, h + V3{-.05, k * .235, -.12}}; s.Tube(tail, .040, .016, 10, hair); s.Blob(tail[0] + V3{-.005, k * .02, .005}, {.034, .034, .034}, 10, Made(Surface::Cloth, 0xD8503F, .7)); }
			break;
		}
	}
}

void Hand(Shape &s, const Paint &skin) { s.Blob({.072, 0, -.565}, {.036, .026, .045}, 12, skin); s.Bar({.085, 0, -.545}, {.108, 0, -.580}, .012, .010, 7, skin); }
void Arm(Shape &s, int tone)
{
	const V3 arm[] = {{0, 0, .0}, {.0, 0, -.14}, {.012, 0, -.28}, {.04, 0, -.41}, {.068, 0, -.52}};
	s.Blob({0, 0, -.012}, {.056, .050, .054}, 16, Coat); s.Tube(arm, .051, .037, 14, Coat); s.Lathe({.066, 0, -.535}, {{.036, 0}, {.043, .004}, {.043, .030}, {.036, .034}}, 14, Coat.Times(.8));
	Hand(s, SkinOf(tone));
}

/** The same arm in two, for near the camera. The origin of a forearm is its elbow. */
void UpperArm(Shape &s) { const V3 arm[] = {{0, 0, 0}, {0, 0, -.14}, {.012, 0, -.28}}; s.Blob({0, 0, -.012}, {.056, .050, .054}, 16, Coat); s.Tube(arm, .051, .045, 14, Coat); s.Blob({.012, 0, -.28}, {.045, .045, .045}, 12, Coat); }
void Forearm(Shape &s, int tone, bool bare)
{
	const Paint skin = SkinOf(tone), &cloth = bare ? skin : Coat;
	const Placed p(s, s.at.Moved({-.012, 0, .28})); const double k = bare ? .80 : 1;
	const V3 arm[] = {{.012, 0, -.28}, {.04, 0, -.41}, {.068, 0, -.52}};
	s.Blob(arm[0], {.0455 * k, .0455 * k, .0455 * k}, 12, cloth); s.Tube(arm, .044 * k, .037 * k, 14, cloth);
	if (bare) s.Bar({.068, 0, -.515}, {.072, 0, -.55}, .029, .026, 12, skin); else s.Lathe({.066, 0, -.535}, {{.036, 0}, {.043, .004}, {.043, .030}, {.036, .034}}, 14, Coat.Times(.8));
	Hand(s, skin);
}

/* ---- Things that they carry. The hand is at the origin, or as said. ---- */

void Shoes(Shape &s) { Loft(s, {{-.055, -.405, .030, .035, .035}, {-.02, -.400, .043, .045, .040}, {.05, -.412, .045, .035, .028}, {.115, -.420, .040, .020, .020}, {.145, -.422, .020, .012, .018}}, 16, [](V3 p) { return p.z < -.428 ? Dark : Shoe; }); }
void HandBag(Shape &s) { const Paint l = Made(Surface::Cloth, 0xA8543A, .6); s.Box({-.13, -.045, -.31}, {.13, .045, -.12}, l, .025); s.Box({-.132, -.05, -.18}, {.132, .05, -.115}, l.Times(.85), .02); const V3 grip[] = {{-.08, 0, -.12}, {-.055, 0, -.02}, {0, 0, .005}, {.055, 0, -.02}, {.08, 0, -.12}}; s.Tube(grip, .009, .009, 7, l.Times(.7)); s.Blob({0, .052, -.18}, {.016, .008, .012}, 8, Brass); }
void HandBasket(Shape &s)
{
	Random r(9301);
	for (int i = 0; i < 5; i++) s.Lathe({0, 0, -.32 + i * .034}, {{.115 + i * .007, 0}, {.129 + i * .007, .012}, {.129 + i * .007, .024}, {.115 + i * .007, .036}}, 22, i % 2 ? Pine : Pine.Times(.85));
	s.Lathe({0, 0, -.31}, {{.115, 0}, {.0, .01}}, 18, Oak); s.Lathe({0, 0, -.32}, {{0, 0}, {.115, 0.001}}, 18, Oak);
	const V3 grip[] = {{0, -.140, -.17}, {0, -.125, -.06}, {0, 0, .005}, {0, .125, -.06}, {0, .140, -.17}}; s.Tube(grip, .011, .011, 8, Oak);
	const uint32_t fruit[] = {0xD0452F, 0xE8A02E, 0x9CC04E}; for (int i = 0; i < 7; i++) { const double t = i * .9, q = i ? .07 : 0; s.Blob({q * std::cos(t), q * std::sin(t), -.165 + r.Around(.01)}, {.036, .036, .036}, 9, Made(Surface::Plain, fruit[i % 3], .5)); }
	s.Bar({.02, .02, -.18}, {.12, -.03, .02}, .026, .020, 9, Made(Surface::Plain, 0xD9A25A, .8)); 
}
void HandCase(Shape &s) { s.Box({-.19, -.06, -.34}, {.19, .06, -.05}, Leather, .02); for (double x : {-.11, .11}) s.Box({x - .014, -.064, -.344}, {x + .014, .064, -.046}, Leather.Times(.6), .006); s.Box({-.045, -.012, -.055}, {.045, .012, .012}, Leather.Times(.6), .008); for (double x : {-.11, .11}) s.Box({x - .02, .06, -.13}, {x + .02, .070, -.10}, Brass, .003); }
void Cane(Shape &s) { s.Bar({0, 0, -1}, {0, 0, .0}, .011, .012, 9, Oak); s.Bar({0, 0, -1}, {0, 0, -.96}, .014, .014, 9, Dark); const V3 grip[] = {{0, 0, -.02}, {.0, 0, .02}, {.03, 0, .045}, {.07, 0, .035}, {.08, 0, .01}}; s.Tube(grip, .013, .013, 8, Oak); }
void Umbrella(Shape &s)
{
	s.Bar({0, 0, -.12}, {0, 0, 1.02}, .009, .007, 8, Dark); const V3 grip[] = {{0, 0, -.10}, {0, 0, -.15}, {.03, 0, -.185}, {.06, 0, -.16}, {.062, 0, -.13}}; s.Tube(grip, .013, .013, 8, Oak);
	constexpr int N = 8, M = 7; const double R = .56;
	/* Eight pieces of cloth that hang a bit between the ribs. */
	auto at = [&](double a, double v, double out) { const double w = a - std::floor(a), sag = 1 - .10 * v * v * 4 * w * (1 - w), t = 2 * Pi * a / N, q = R * std::sin(v * 1.25) / std::sin(1.25) * sag; return V3{q * std::cos(t), q * std::sin(t), .985 - .30 * (1 - std::cos(v * 1.25)) / (1 - std::cos(1.25)) + out}; };
	for (int i = 0; i < N * 4; i++) for (int j = 0; j < M; j++) { const double a = i / 4.0, b = (i + 1) / 4.0 - 1e-9, v0 = double(j) / M, v1 = double(j + 1) / M; const Paint c = i / 4 % 2 ? Coat : Coat.Times(.88); s.Quad(at(a, v0, 0), at(a, v1, 0), at(b, v1, 0), at(b, v0, 0), c); s.Quad(at(b, v0, -.006), at(b, v1, -.006), at(a, v1, -.006), at(a, v0, -.006), c.Times(.6)); }
	for (int i = 0; i < N; i++) { std::vector<V3> rib; for (int j = 0; j <= 5; j++) rib.push_back(at(i, j / 5.0, -.010)); s.Tube(rib, .004, .004, 5, Zinc); s.Bar({0, 0, .66}, at(i, .55, -.012), .003, .003, 5, Zinc); }
}
void Balloon(Shape &s) { const V3 line[] = {{0, 0, 0}, {.02, .01, .35}, {-.01, 0, .75}, {0, 0, 1.12}}; s.Tube(line, .003, .003, 5, Linen); const Paint c = Made(Surface::Plain, 0xFFFFFF, .25, true); s.Blob({0, 0, 1.34}, {.165, .165, .20}, 26, c); s.Lathe({0, 0, 1.105}, {{.026, 0}, {.010, .022}, {.045, .055}}, 12, c.Times(.8)); s.Blob({.10, -.08, 1.43}, {.03, .03, .035}, 8, Made(Surface::Plain, 0xFFFFFF, .2)); }
void Ball(Shape &s) { const Paint a = Made(Surface::Plain, 0xD0452F, .4), b = Made(Surface::Plain, 0xF6F1E4, .4); constexpr int N = 12, M = 8; auto at = [](int i, int j) { const double t = 2 * Pi * i / N, u = Pi * j / M; return V3{std::sin(u) * std::cos(t), std::sin(u) * std::sin(t), std::cos(u)}; }; for (int i = 0; i < N; i++) for (int j = 0; j < M; j++) { const V3 n[] = {at(i, j), at(i, j + 1), at(i + 1, j + 1), at(i + 1, j)}; s.Quad({n[0] * .11, n[1] * .11, n[2] * .11, n[3] * .11}, {n[0], n[1], n[2], n[3]}, i / 2 % 2 ? a : b); } }
void Pram(Shape &s)
{
	/* On the ground. Whoever pushes it stands behind it, and the hands are at x = -.55, z = .97. */
	for (double x : {-.26, .28}) for (double k : {-1.0, 1.0}) { const Placed w(s, AlongY(s.at.Moved({x, k * .235, .17}))); s.Lathe({0, 0, -.015}, {{.140, 0}, {.170, .004}, {.170, .026}, {.140, .030}, {.140, 0}}, 24, Dark); for (int i = 0; i < 8; i++) { const double t = 2 * Pi * i / 8; s.Bar({.015 * std::cos(t), .015 * std::sin(t), 0}, {.145 * std::cos(t), .145 * std::sin(t), 0}, .005, .005, 5, Zinc); } s.Bar({0, 0, -.03}, {0, 0, .03}, .025, .025, 10, Zinc); }
	for (double x : {-.26, .28}) s.Bar({x, -.23, .17}, {x, .23, .17}, .010, .010, 7, Zinc);
	for (double k : {-1.0, 1.0}) { const V3 spring[] = {{-.26, k * .20, .17}, {-.12, k * .20, .28}, {.14, k * .20, .28}, {.28, k * .20, .17}}; s.Tube(spring, .011, .011, 7, Zinc); const V3 bar[] = {{-.28, k * .20, .52}, {-.42, k * .20, .78}, {-.53, k * .20, .96}}; s.Tube(bar, .011, .011, 7, Zinc); s.Bar({0, k * .20, .27}, {0, k * .18, .40}, .010, .010, 7, Zinc); }
	s.Bar({-.54, -.22, .97}, {-.54, .22, .97}, .017, .017, 9, Dark);
	Loft(s, {{-.36, .60, .13, .02, .10}, {-.30, .60, .20, .02, .20}, {0, .60, .225, .02, .25}, {.30, .60, .20, .02, .20}, {.40, .60, .12, .02, .10}}, 28, All(Coat));
	{ std::vector<V3> rim; for (int i = 0; i <= 24; i++) { const double t = 2 * Pi * i / 24; rim.push_back({.02 + .39 * std::cos(t), .215 * std::sin(t), .62}); } s.Tube(rim, .014, .014, 7, Linen); }
	s.Blob({.10, 0, .60}, {.25, .175, .09}, 16, Linen); s.Blob({-.13, 0, .66}, {.075, .07, .075}, 14, SkinOf(0)); s.Blob({-.15, 0, .69}, {.075, .074, .06}, 12, Made(Surface::Cloth, 0xF2D06A, .9));
	/* Hood in folds. */
	for (int i = 0; i < 6; i++) { const double a0 = Pi * (.52 + i * .075), a1 = a0 + Pi * .075; constexpr int M = 10; auto at = [&](double a, int j, double r) { const double u = Pi * j / M; return V3{-.10 + r * std::cos(a) * std::sin(u) * 1.15, .215 * std::cos(u) * r / .29, .62 + r * std::sin(a) * std::sin(u)}; }; const double r0 = i % 2 ? .285 : .30, r1 = i % 2 ? .30 : .285; for (int j = 0; j < M; j++) { s.Quad(at(a0, j, r0), at(a0, j + 1, r0), at(a1, j + 1, r1), at(a1, j, r1), Coat.Times(i % 2 ? .85 : 1)); s.Quad(at(a1, j, r1 - .008), at(a1, j + 1, r1 - .008), at(a0, j + 1, r0 - .008), at(a0, j, r0 - .008), Coat.Times(.6)); } }
}
void DogLead(Shape &s) { std::vector<V3> p; for (int i = 0; i <= 10; i++) { const double u = i / 10.0; p.push_back({u, 0, -.9 * 4 * u * (1 - u) * .55}); } s.Tube(p, .006, .006, 5, Made(Surface::Cloth, 0xB8402F, .7)); }
void Newspaper(Shape &s) { for (double k : {-1.0, 1.0}) { const Placed p(s, s.at.Turned(k * .30)); s.Box({-.004, k > 0 ? 0 : -.26, -.05}, {.004, k > 0 ? .26 : 0, .32}, Linen, .001); for (int i = 0; i < 7; i++) for (double q : {-.0055, .0055}) s.Box({q - .001, k > 0 ? .03 : -.23, .0 + i * .035}, {q + .001, k > 0 ? .23 : -.03, .012 + i * .035}, Zinc.Times(.7), .0002); s.Box({.0045, k > 0 ? .03 : -.23, .255}, {.0062, k > 0 ? .23 : -.03, .295}, Dark, .0003); } }

/* ---- Bicycle. ---- */

void Cycle(Shape &s)
{
	const Paint frame = Made(Surface::Metal, 0xFFFFFF, .35, true);
	const V3 crank{-.04, 0, .30}, seat{-.20, 0, .76}, head{.36, 0, .80}, fork{.41, 0, .64}, back{-.53, 0, .34}, front{.53, 0, .34};
	s.Bar(crank, seat, .017, .017, 12, frame); s.Bar(seat + V3{.01, 0, -.03}, head, .017, .017, 12, frame); s.Bar(crank, fork, .019, .019, 12, frame); s.Bar(fork + V3{.01, 0, -.03}, head + V3{-.02, 0, .06}, .021, .021, 12, frame);
	for (double k : {-1.0, 1.0}) { s.Bar(crank + V3{0, k * .02, 0}, back + V3{0, k * .05, 0}, .010, .010, 8, frame); s.Bar(seat + V3{0, k * .02, -.03}, back + V3{0, k * .05, 0}, .009, .009, 8, frame); const V3 f[] = {fork + V3{0, k * .03, -.03}, {.44, k * .05, .54}, front + V3{0, k * .05, 0}}; s.Tube(f, .013, .010, 8, frame); }
	s.Bar(seat, {-.225, 0, .88}, .012, .012, 9, Zinc); { const Placed p(s, s.at.Moved({-.22, 0, .90})); Loft(s, {{-.13, 0, .075, .035, .02}, {-.06, 0, .075, .03, .03}, {.05, 0, .03, .02, .03}, {.14, -.01, .02, .015, .02}}, 16, All(Leather)); }
	const V3 stem = head + V3{-.02, 0, .10}; s.Bar(head, stem + V3{0, 0, .10}, .013, .013, 9, Zinc); const V3 bar[] = {{.24, -.23, 1.00}, {.33, -.22, 1.01}, stem + V3{.02, -.08, .10}, stem + V3{.02, .08, .10}, {.33, .22, 1.01}, {.24, .23, 1.00}}; s.Tube(bar, .012, .012, 9, Zinc); for (double k : {-1.0, 1.0}) s.Bar({.31, k * .222, 1.008}, {.22, k * .232, .998}, .019, .019, 9, Dark);
	for (double x : {-.53, .53}) { std::vector<V3> guard; for (int i = 0; i <= 12; i++) { const double a = (x < 0 ? .05 : .30) * Pi + i * Pi * .62 / 12; guard.push_back({x + .375 * std::cos(a), 0, .34 + .375 * std::sin(a)}); } s.Tube(guard, .022, .022, 7, frame); }
	RoundLamp(s, {.44, 0, .86}, .045, .07, Zinc, Made(Surface::Lamp, 0xFFF0C8, .2)); s.Box({-.93, -.025, .50}, {-.90, .025, .55}, Made(Surface::Lamp, 0xD0382A, .3), .005);
	/* A rack with a basket at the front, a bell and a chain guard. */
	s.Box({-.84, -.07, .735}, {-.42, .07, .75}, Zinc, .004); for (double k : {-1.0, 1.0}) s.Bar({-.80, k * .06, .735}, back + V3{0, k * .055, 0}, .006, .006, 6, Zinc);
	s.Box({.46, -.15, .90}, {.70, .15, 1.08}, Pine, .02); s.Box({.475, -.135, 1.075}, {.685, .135, 1.083}, DarkOak, .002); s.Blob({.27, .13, 1.035}, {.022, .022, .018}, 10, Brass);
	s.Beam({-.55, -.055, .33}, {.03, -.055, .30}, {0, 0, 1}, .10, .012, frame, .005);
}
void CycleWheel(Shape &s) { const Placed w(s, AlongY(s.at)); s.Lathe({0, 0, -.018}, {{.305, .004}, {.330, 0}, {.340, .018}, {.330, .036}, {.305, .032}, {.305, .004}}, 40, Dark); s.Lathe({0, 0, -.012}, {{.292, 0}, {.306, 0.001}, {.306, .023}, {.292, .024}, {.292, 0}}, 40, Zinc); s.Bar({0, 0, -.04}, {0, 0, .04}, .018, .018, 10, Zinc); for (int i = 0; i < 18; i++) { const double t = 2 * Pi * i / 18, k = i % 2 ? .025 : -.025; s.Bar({.015 * std::cos(t), .015 * std::sin(t), k}, {.296 * std::cos(t + .15), .296 * std::sin(t + .15), 0}, .0022, .0022, 4, Zinc, false); } }
void CycleCrank(Shape &s) { { const Placed w(s, AlongY(s.at)); s.Lathe({0, 0, .045}, {{0, 0}, {.085, 0}, {.090, .004}, {.085, .008}, {0, .008}}, 24, Zinc); s.Bar({0, 0, -.08}, {0, 0, .08}, .014, .014, 9, Zinc); } for (double k : {-1.0, 1.0}) { s.Beam({0, k * .085, 0}, {k > 0 ? .17 : -.17, k * .085, 0}, {0, 0, 1}, .022, .012, Zinc, .003); s.Box({(k > 0 ? .17 : -.17) - .045, k * .125 - .04, -.012}, {(k > 0 ? .17 : -.17) + .045, k * .125 + .04, .012}, Dark, .004); } }

/* ---- Animals. Bodies have their origin where the legs begin, in the middle. ---- */

void Ear(Shape &s, V3 at, V3 up, V3 side, double wide, double deep, const Paint &out, const Paint &in)
{
	/* Pointed, with its hollow to the front. */
	const V3 u = Norm(up), w = Norm(side), f = Cross(w, u); const double h = Len(up);
	const V3 a = at - w * wide, b = at + w * wide, tip = at + u * h, back = at - f * deep + u * h * .15;
	auto face = [&](V3 p, V3 q, V3 r, V3 away, const Paint &c) { if (Dot(Cross(q - p, r - p), away) > 0) s.Tri(p, q, r, c); else s.Tri(p, r, q, c); };
	face(a, b, tip, f, in); face(a, back, tip, a - b - f * wide, out); face(b, back, tip, b - a - f * wide, out); face(a, b, back, -u, out);
}

void DogBody(Shape &s)
{
	Loft(s, {{-.29, .03, .045, .05, .05}, {-.24, .02, .085, .075, .085}, {-.10, .015, .088, .075, .080}, {.06, .01, .100, .085, .105}, {.20, .035, .092, .085, .100}, {.28, .075, .062, .065, .075}}, 26, [](V3 p) { return p.z < -.055 || (p.x > .22 && p.z < .04) ? Pale : Fur; });
	std::vector<V3> band; for (int i = 0; i <= 18; i++) { const double t = 2 * Pi * i / 18; band.push_back({.262 - .035 * std::sin(t), .070 * std::cos(t), .072 + .078 * std::sin(t)}); } s.Tube(band, .011, .011, 7, Made(Surface::Cloth, 0xC03A2C, .6)); s.Blob({.305, 0, -.012}, {.012, .012, .014}, 8, Brass);
}
void DogHead(Shape &s)
{
	Loft(s, {{-.07, -.02, .05, .055, .055}, {.0, .03, .058, .062, .065}, {.07, .09, .072, .072, .060}, {.13, .10, .066, .062, .055}, {.175, .080, .042, .038, .038}, {.24, .070, .036, .030, .034}, {.275, .068, .022, .020, .024}}, 24, [](V3 p) { return p.x > .16 || (std::abs(p.y) < .018 && p.z > .12) ? Pale : Fur; });
	s.Blob({.272, 0, .084}, {.020, .022, .016}, 10, Dark); for (double k : {-1.0, 1.0}) { s.Blob({.150, k * .046, .118}, {.012, .010, .013}, 8, Eye); const V3 ear[] = {{.07, k * .055, .155}, {.075, k * .098, .150}, {.085, k * .112, .085}, {.09, k * .105, .045}}; s.Tube(ear, .030, .018, 9, Fur.Times(.7)); }
	s.Blob({.225, 0, .036}, {.035, .017, .010}, 8, Made(Surface::Plain, 0xD8736A, .5));
}
void DogTail(Shape &s) { const V3 t[] = {{0, 0, 0}, {-.06, 0, .05}, {-.10, 0, .12}, {-.10, 0, .20}}; s.Tube(t, .026, .012, 9, Fur); s.Blob({-.10, 0, .205}, {.016, .016, .022}, 8, Pale); }
/** Legs are 1 m long, and 1 m wide ones would be a bit thicker than a cow's: both are made to fit. The top is a round hip. */
void PawLeg(Shape &s) { const Placed p(s, Standing(s.at)); Loft(s, {At(-1, .03, .085, .07, .15), At(-.93, .03, .090, .08, .14), At(-.86, 0, .070, .075, .08), At(-.55, -.03, .072, .080, .08), At(-.25, 0, .095, .120, .12), At(0, 0, .085, .130, .13), At(.10, 0, .03, .05, .05)}, 14, [](V3 p) { return p.x < -.82 ? Pale : Fur; }); }
void HoofLeg(Shape &s)
{
	{ const Placed p(s, Standing(s.at)); Loft(s, {At(-.92, .0, .036, .038, .038), At(-.86, 0, .040, .046, .040), At(-.72, 0, .028, .031, .030), At(-.54, -.012, .040, .050, .044), At(-.46, -.012, .045, .054, .050), At(-.28, .004, .066, .092, .080), At(-.10, .012, .078, .125, .112), At(.02, .014, .074, .125, .118), At(.16, .01, .030, .055, .055)}, 18, [](V3 p) { return p.x < -.84 ? Fur.Times(.55) : p.x < -.5 ? Fur.Times(.8) : Fur; }); }
	s.Lathe({.008, 0, -1}, {{0, 0}, {.056, 0}, {.046, .06}, {.034, .10}, {0, .10}}, 12, Dark);
}

void CatBody(Shape &s) { Loft(s, {{-.21, .03, .030, .035, .035}, {-.17, .02, .055, .055, .055}, {-.04, .01, .058, .052, .055}, {.09, .015, .058, .055, .060}, {.17, .045, .045, .048, .055}, {.21, .06, .030, .032, .035}}, 22, [](V3 p) { return p.z < -.03 ? Pale : std::sin(p.x * 70) > .55 ? Fur.Times(.72) : Fur; }); }
void CatHead(Shape &s)
{
	/* The neck is at the origin. */
	s.Blob({.045, 0, .045}, {.062, .062, .056}, 18, Fur); s.Blob({.095, 0, .026}, {.028, .036, .025}, 12, Pale); s.Blob({.122, 0, .036}, {.009, .010, .007}, 7, Made(Surface::Plain, 0xD8867A, .6));
	for (double k : {-1.0, 1.0}) { Ear(s, {.030, k * .040, .082}, {0, k * .012, .052}, {0, 1, 0}, .024, .020, Fur, Made(Surface::Plain, 0xE8B0A0, .8)); s.Blob({.094, k * .026, .058}, {.010, .010, .012}, 8, Made(Surface::Glass, 0x8FBF3A, .1)); s.Blob({.102, k * .027, .058}, {.004, .003, .010}, 6, Dark); for (int i = 0; i < 3; i++) s.Bar({.108, k * .018, .024}, {.112, k * .085, .014 + i * .014}, .0012, .0008, 4, Pale, false); }
	for (int i = 0; i < 3; i++) s.Beam({.03 + i * .014, (i - 1) * .020 - .004, .1005 - .003 * i}, {.066, (i - 1) * .020, .094}, {0, 1, 0}, .007, .005, Fur.Times(.7), .001);
}
void CatTail(Shape &s) { const V3 t[] = {{0, 0, 0}, {-.07, 0, .02}, {-.13, 0, .09}, {-.14, 0, .18}, {-.11, 0, .25}}; s.Tube(t, .020, .014, 9, Fur); s.Blob({-.108, 0, .252}, {.015, .015, .018}, 8, Fur.Times(.6)); }
void CatSits(Shape &s)
{
	s.Blob({-.05, 0, .095}, {.095, .080, .095}, 20, Fur); { const Placed p(s, Standing(s.at)); Loft(s, {At(.06, -.02, .072, .07, .07), At(.16, .02, .062, .062, .055), At(.25, .055, .045, .045, .042), At(.30, .065, .036, .034, .034)}, 20, [](V3 p) { return p.z < -.055 ? Pale : Fur; }); }
	for (double k : {-1.0, 1.0}) { s.Bar({.065, k * .028, .19}, {.085, k * .026, .02}, .022, .016, 10, Fur); s.Blob({.098, k * .026, .013}, {.026, .017, .013}, 9, Pale); s.Blob({.005, k * .072, .055}, {.060, .030, .050}, 12, Fur); s.Blob({.055, k * .078, .013}, {.035, .017, .013}, 8, Pale); }
	const V3 t[] = {{-.12, 0, .03}, {-.15, .08, .018}, {-.09, .14, .016}, {.01, .135, .016}, {.09, .10, .016}}; s.Tube(t, .020, .013, 9, Fur); s.Blob({.092, .099, .016}, {.016, .014, .013}, 8, Fur.Times(.6));
}
void FoxBody(Shape &s)
{
	Loft(s, {{-.27, .035, .035, .035, .04}, {-.21, .025, .070, .065, .070}, {-.02, .015, .072, .065, .068}, {.14, .03, .072, .070, .080}, {.24, .08, .052, .060, .065}, {.30, .135, .055, .055, .055}, {.36, .155, .058, .052, .048}, {.42, .135, .032, .030, .028}, {.50, .115, .016, .015, .014}}, 24, [](V3 p) { return (p.x > .15 && p.z < .06 + (p.x - .2) * .2) || (p.x > .36 && p.z < .13) ? Pale : Fur; });
	s.Blob({.505, 0, .120}, {.013, .013, .011}, 8, Dark); for (double k : {-1.0, 1.0}) { s.Blob({.405, k * .032, .162}, {.009, .008, .010}, 7, Eye); Ear(s, {.315, k * .040, .188}, {-.01, k * .012, .085}, {0, 1, 0}, .028, .022, Fur.Times(.45), Pale); }
	{ const Placed p(s, s.at.Moved({-.25, 0, .04}).Tipped(-.30)); Loft(s, {{-.38, -.0, .010, .012, .012}, {-.33, 0, .042, .042, .042}, {-.18, 0, .066, .064, .064}, {-.05, 0, .034, .034, .034}, {.02, 0, .022, .022, .022}}, 20, [](V3 p) { return p.x < -.27 ? Pale : Fur; }); }
}
void Rabbit(Shape &s)
{
	/* .3 m long, on the ground. */
	Loft(s, {{-.15, .075, .030, .035, .035}, {-.12, .080, .062, .062, .070}, {-.03, .080, .066, .068, .072}, {.07, .080, .048, .052, .055}, {.115, .105, .036, .040, .040}, {.15, .125, .040, .040, .036}, {.195, .115, .026, .026, .024}, {.21, .112, .012, .012, .012}}, 20, [](V3 p) { return p.z < .035 ? Pale : Fur; });
	s.Blob({-.158, 0, .105}, {.030, .028, .030}, 12, Pale); s.Blob({.212, 0, .116}, {.007, .009, .006}, 6, Made(Surface::Plain, 0xD8867A, .6));
	for (double k : {-1.0, 1.0}) { s.Blob({.170, k * .034, .132}, {.010, .008, .011}, 8, Eye); s.Blob({-.065, k * .060, .050}, {.062, .026, .048}, 12, Fur); s.Blob({-.02, k * .062, .012}, {.055, .017, .012}, 9, Pale); s.Bar({.085, k * .026, .065}, {.095, k * .026, .010}, .017, .012, 8, Fur); s.Blob({.105, k * .026, .009}, {.022, .012, .009}, 7, Pale); s.Blob({.115, k * .024, .215}, {.012, .020, .062}, 12, Fur); s.Blob({.123, k * .024, .212}, {.007, .012, .048}, 10, Made(Surface::Plain, 0xE8B0A0, .8)); }
}
/* The parts of a deer, in metres for one with its back at .97 m. PoseDeer in life.cpp puts them together, so their joints are rounded balls that slide into each other. */
/** Its origin is the middle of the body, DEER_HIGH above the ground. A deep chest, a belly that goes up to the back, and a round rump. */
Paint Blend(Paint a, const Paint &b, double u) { a.rgb = Mix(a.rgb, b.rgb, u); return a; }
void DeerBody(Shape &s)
{
	Loft(s, {{-.565, .085, .030, .040, .040}, {-.535, .075, .078, .100, .095}, {-.45, .055, .118, .150, .135}, {-.31, .035, .132, .162, .148}, {-.12, .010, .134, .158, .150}, {.08, .0, .138, .178, .160}, {.24, .0, .132, .200, .186}, {.36, .020, .112, .196, .180}, {.455, .055, .084, .150, .140}, {.52, .085, .040, .070, .070}, {.535, .09, .015, .025, .025}}, 40,
		[](V3 p) { return p.x < -.50 && p.z < .13 ? Pale : Blend(Fur.Times(p.z > .02 ? .90 - std::min(p.z - .02, .13) * 1.3 : .97), Pale, std::clamp((-.095 - p.z) / .06, 0.0, 1.0) * std::clamp((.42 - p.x) / .2, 0.0, .75)); });
	{ const V3 t[] = {{-.535, 0, .165}, {-.590, 0, .130}, {-.605, 0, .040}}; s.Tube(t, .026, .014, 10, Fur.Times(.65)); }
}
/** One of three parts of the neck, along x: a ball at each end, the second smaller. */
void DeerNeck(Shape &s)
{
	std::vector<LoftCut> cut;
	const double long_ = .19, wide = .088, high = .135, small = .79;
	for (int i = 1; i <= 6; i++) { const double a = i * Pi / 12, r = std::sin(a); cut.push_back({-high * .9 * std::cos(a), 0, wide * r, high * r, high * r}); }
	for (double x : {.035, long_ - .035}) { const double r = 1 + (small - 1) * x / long_; cut.push_back({x, 0, wide * r, high * r, high * r}); }
	for (int i = 6; i >= 1; i--) { const double a = i * Pi / 12, r = std::sin(a) * small; cut.push_back({long_ + high * .9 * small * std::cos(a), 0, wide * r, high * r, high * r}); }
	Loft(s, cut, 28, [](V3 p) { return Blend(Fur.Times(p.z > 0 ? 1 - p.z * 1.2 : 1), Pale, std::clamp((-.050 - p.z) / .055, 0.0, .8)); });
}
/** From the shoulder blade, which is inside the body, down to the knee. */
void DeerArm(Shape &s)
{
	const Placed p(s, Standing(s.at));
	Loft(s, {At(-.440, 0, .012, .014, .014), At(-.425, 0, .025, .029, .029), At(-.400, 0, .030, .034, .036), At(-.35, 0, .027, .031, .032), At(-.27, 0, .036, .050, .046), At(-.19, 0, .050, .078, .070), At(-.09, 0, .056, .098, .092), At(.0, 0, .046, .090, .090), At(.07, 0, .018, .040, .040)}, 20, All(Fur.Times(.95)));
}
/** From the hip over the thigh to the hock. */
void DeerThigh(Shape &s)
{
	const Placed p(s, Standing(s.at));
	Loft(s, {At(-.465, -.004, .010, .014, .014), At(-.448, -.004, .023, .032, .026), At(-.420, -.002, .028, .038, .032), At(-.36, 0, .025, .034, .034), At(-.28, .010, .038, .048, .056), At(-.19, .022, .056, .080, .098), At(-.09, .016, .070, .118, .132), At(.0, 0, .068, .125, .130), At(.075, -.01, .040, .075, .080), At(.10, -.01, .012, .025, .030)}, 22, All(Fur.Times(.95)));
}
/** From the knee or hock down to the hoof. */
void DeerShin(Shape &s)
{
	{ const Placed p(s, Standing(s.at)); Loft(s, {At(-.372, .012, .016, .018, .020), At(-.350, .008, .021, .023, .026), At(-.315, 0, .022, .029, .024), At(-.27, 0, .017, .021, .020), At(-.15, 0, .0175, .022, .021), At(-.06, 0, .022, .027, .027), At(.0, 0, .028, .033, .034), At(.022, 0, .020, .024, .025), At(.034, 0, .008, .010, .010)}, 16, All(Fur.Times(.82))); }
	s.Lathe({.016, 0, -.40}, {{0, 0}, {.034, 0}, {.028, .030}, {.019, .046}, {0, .046}}, 12, Dark);
}
/** Its origin is where the neck ends, and it looks along x. */
void DeerHead(Shape &s, bool stag)
{
	Loft(s, {{-.085, .010, .035, .040, .040}, {-.06, .012, .070, .070, .070}, {.0, .020, .083, .078, .080}, {.065, .012, .076, .066, .074}, {.12, -.010, .054, .046, .056}, {.18, -.030, .040, .034, .042}, {.235, -.043, .036, .030, .034}, {.262, -.046, .022, .020, .022}}, 26, [](V3 p) { return p.x > .205 || (p.z < -.045 && p.x > .02) ? Pale : p.z > .055 && p.x > -.02 ? Fur.Times(.8) : Fur; });
	s.Blob({.262, 0, -.032}, {.020, .025, .018}, 12, Dark);
	for (double k : {-1.0, 1.0}) {
		s.Blob({.066, k * .066, .032}, {.021, .014, .021}, 12, Eye); s.Blob({.074, k * .078, .041}, {.005, .004, .005}, 6, Linen);
		/* Ears stand up and to the side, with their hollow to the front. */
		const Frame old = s.at; s.at = old.Moved({-.035, k * .058, .060}).Rolled(-k * .95).Turned(k * .25);
		s.Blob({0, 0, .085}, {.022, .044, .095}, 14, Fur); s.Blob({.014, 0, .085}, {.013, .029, .072}, 12, Made(Surface::Plain, 0xF0C8B4, .85)); s.at = old;
	}
	if (!stag) return;
	const Paint horn = Made(Surface::Wood, 0xA98D66, .75), tip = Made(Surface::Wood, 0xF1E6CC, .6);
	for (double k : {-1.0, 1.0}) {
		const V3 beam[] = {{-.01, k * .035, .070}, {-.07, k * .095, .175}, {-.13, k * .195, .305}, {-.11, k * .245, .435}, {-.02, k * .235, .555}}; s.Tube(beam, .024, .012, 10, horn);
		s.Blob({-.01, k * .035, .075}, {.030, .030, .018}, 10, horn.Times(.8));
		const V3 tines[][2] = {{{-.025, k * .050, .100}, {.120, k * .085, .185}}, {{-.090, k * .125, .215}, {.050, k * .165, .315}}, {{-.130, k * .205, .325}, {-.215, k * .310, .430}}, {{-.105, k * .245, .445}, {-.165, k * .235, .580}}}; for (const auto &t : tines) { s.Bar(t[0], t[1], .015, .007, 8, horn); s.Blob(t[1], {.008, .008, .008}, 7, tip); }
		s.Blob(beam[4], {.013, .013, .013}, 8, tip);
	}
}
void CamelBody(Shape &s)
{
	Loft(s, {{-.86, .22, .08, .10, .12}, {-.76, .20, .24, .22, .24}, {-.42, .22, .30, .26, .26}, {-.02, .24, .32, .28, .30}, {.36, .22, .28, .26, .28}, {.66, .20, .22, .22, .24}, {.82, .22, .12, .15, .17}}, 32, All(Fur));
	Loft(s, {{-.52, .42, .04, .03, .05}, {-.38, .48, .14, .10, .10}, {-.10, .56, .17, .24, .20}, {.14, .50, .15, .16, .12}, {.32, .42, .05, .03, .05}}, 24, [](V3 p) { return p.z > .72 ? Fur.Times(.72) : Fur; });
	{ const V3 t[] = {{-.85, 0, .26}, {-.93, 0, .16}, {-.94, 0, -.10}}; s.Tube(t, .035, .016, 9, Fur); s.Blob({-.94, 0, -.15}, {.03, .03, .07}, 9, Fur.Times(.5)); }
}
void CamelHead(Shape &s)
{
	const V3 neck[] = {{-.10, 0, -.02}, {.14, 0, -.10}, {.36, 0, .04}, {.46, 0, .30}, {.50, 0, .56}, {.53, 0, .72}}; s.Tube(neck, .175, .085, 18, Fur); for (int i = 0; i < 8; i++) s.Blob({.30 + i * .022, 0, -.115 + i * i * .009}, {.05, .06, .09}, 10, Fur.Times(.72));
	Loft(s, {{.42, .76, .055, .07, .06}, {.52, .78, .090, .085, .085}, {.64, .76, .080, .065, .070}, {.76, .72, .066, .055, .062}, {.86, .70, .062, .045, .060}, {.90, .69, .040, .030, .040}}, 22, [](V3 p) { return p.x > .82 ? Fur.Times(1.15) : Fur; });
	for (double k : {-1.0, 1.0}) { s.Blob({.60, k * .078, .800}, {.022, .014, .020}, 8, Eye); s.Beam({.575, k * .085, .826}, {.635, k * .080, .824}, {0, 1, 0}, .03, .012, Fur.Times(.6), .004); s.Blob({.46, k * .10, .835}, {.025, .045, .035}, 10, Fur); s.Blob({.895, k * .025, .715}, {.010, .010, .007}, 6, Dark); }
	/* Halter of red wool. */
	{ std::vector<V3> o; for (int i = 0; i <= 16; i++) { const double t = 2 * Pi * i / 16; o.push_back({.74, .078 * std::cos(t), .722 + .066 * std::sin(t)}); } s.Tube(o, .011, .011, 6, Made(Surface::Cloth, 0xC03A2C, .7)); s.Blob({.74, 0, .64}, {.025, .025, .035}, 8, Made(Surface::Cloth, 0xE8B02E, .8)); }
}

/* ---- Birds. ---- */

void Pigeon(Shape &s)
{
	/* On its feet, .3 m long. */
	Loft(s, {{-.19, .100, .022, .008, .008}, {-.11, .110, .036, .022, .022}, {-.03, .125, .056, .045, .050}, {.05, .140, .055, .048, .055}, {.10, .185, .030, .032, .034}, {.125, .225, .028, .028, .028}, {.155, .228, .012, .012, .012}}, 18, [](V3 p) { return p.x > .05 && p.z > .15 ? Mix(Fur.rgb, Rgb(0x6FA58F), .55).x > 0 ? Paint{Mix(Fur.rgb, Rgb(0x6FA58F), .55), .35, Surface::Cloth, true} : Fur : p.x < -.13 ? Fur.Times(.5) : Fur; });
	s.Bar({.152, 0, .228}, {.182, 0, .220}, .007, .003, 7, Dark); for (double k : {-1.0, 1.0}) { s.Blob({.140, k * .024, .236}, {.006, .005, .006}, 6, Made(Surface::Plain, 0xE0702E, .3)); s.Blob({-.045, k * .050, .130}, {.085, .015, .036}, 12, Fur.Times(.9)); for (double x : {-.075, -.045}) s.Beam({x, k * .063, .150}, {x - .012, k * .062, .110}, {1, 0, 0}, .014, .006, Fur.Times(.35), .002); s.Bar({.0, k * .022, .085}, {.005, k * .022, .008}, .006, .006, 6, Made(Surface::Plain, 0xD0685A, .6)); for (double q : {-.5, 0.0, .5}) s.Bar({.005, k * .022, .007}, {.035, k * .022 + q * .025, .005}, .004, .002, 5, Made(Surface::Plain, 0xD0685A, .6)); }
}
void Bird(Shape &s) { Loft(s, {{-.24, .010, .045, .004, .004}, {-.15, .005, .022, .012, .012}, {-.06, 0, .042, .038, .042}, {.05, .005, .045, .040, .045}, {.12, .025, .032, .034, .034}, {.155, .025, .018, .020, .020}}, 16, All(Fur)); s.Bar({.150, 0, .024}, {.195, 0, .016}, .011, .003, 8, Made(Surface::Plain, 0xC79A3E, .5)); for (double k : {-1.0, 1.0}) s.Blob({.128, k * .027, .036}, {.006, .005, .006}, 6, Eye); }
/** Wing from the shoulder at the origin along y, `k` for its side. */
void Wing(Shape &s, double k, double span, double chord, const Paint &paint, const Paint &tip, const Paint &under)
{
	constexpr int N = 10; auto front = [&](double u) { return chord * (.40 + .30 * std::sin(std::min(u * 1.6, 1.0) * Pi * .5) - .95 * std::pow(std::max(0.0, u - .35), 1.6)); }; auto back = [&](double u) { return front(u) - chord * std::max(.08, (1.0 - .25 * u) * std::pow(1 - u * u * .96, .45)); };
	auto at = [&](double u, double v, double up) { const double x = front(u) + (back(u) - front(u)) * v; return V3{x, k * u * span, .05 * span * std::sin(u * Pi * .8) + up * chord * .07 * std::sin(Pi * std::pow(v, .6)) * (1 - .7 * u) + up * .0015}; };
	constexpr int M = 5;
	for (int i = 0; i < N; i++) for (int j = 0; j < M; j++) { const double u0 = double(i) / N, u1 = double(i + 1) / N, v0 = double(j) / M, v1 = double(j + 1) / M; const Paint &c = i >= N - 2 ? tip : paint; for (double side : {1.0, -1.0}) { V3 a = at(u0, v0, side), b = at(u1, v0, side), d = at(u1, v1, side), e = at(u0, v1, side); const Paint q = side < 0 ? (i >= N - 2 ? tip : under) : j >= 3 ? c.Times(.88) : c; if (k * side > 0) s.Quad(e, d, b, a, q); else s.Quad(a, b, d, e, q); } }
}
void Gull(Shape &s) { Loft(s, {{-.25, .012, .060, .005, .005}, {-.16, .005, .030, .018, .018}, {-.05, 0, .055, .048, .055}, {.08, .005, .056, .050, .055}, {.17, .030, .038, .040, .038}, {.21, .032, .022, .024, .022}}, 20, All(Pale)); s.Bar({.205, 0, .030}, {.265, 0, .018}, .012, .005, 8, Beak); for (double k : {-1.0, 1.0}) s.Blob({.182, k * .032, .045}, {.006, .005, .006}, 6, Eye); }
void Goose(Shape &s) { Loft(s, {{-.44, .02, .085, .008, .008}, {-.30, .01, .055, .035, .035}, {-.10, 0, .100, .085, .095}, {.12, .005, .092, .080, .090}, {.26, .03, .045, .045, .048}, {.44, .045, .030, .032, .032}, {.52, .050, .036, .036, .034}, {.57, .045, .020, .020, .020}}, 20, [](V3 p) { return p.x < -.26 ? Pale : p.x > .28 ? Fur.Times(.45) : p.z < -.04 ? Pale : Fur; }); s.Bar({.56, 0, .044}, {.63, 0, .030}, .016, .008, 8, Beak); }

/** On the water at z = 0. */
void Duck(Shape &s, bool drake)
{
	const Paint green = Made(Surface::Cloth, 0x1F6B4A, .3), chest = Made(Surface::Cloth, 0x6E4030, .8);
	Loft(s, {{-.24, .105, .020, .010, .012}, {-.19, .075, .060, .035, .045}, {-.06, .055, .095, .060, .085}, {.08, .055, .088, .060, .085}, {.15, .065, .055, .050, .060}, {.18, .075, .030, .035, .035}}, 24, [&](V3 p) { return drake && p.x > .09 ? chest : p.x < -.18 ? Dark : std::sin(p.x * 95 + p.y * 30) > .7 && !drake ? Fur.Times(.65) : Fur; });
	const Paint head = drake ? green : Fur; s.Bar({.13, 0, .08}, {.155, 0, .165}, .036, .030, 14, head, false); if (drake) s.Lathe({.142, 0, .115}, {{.030, 0}, {.037, .003}, {.036, .014}, {.030, .017}}, 16, Pale); s.Blob({.170, 0, .190}, {.050, .040, .040}, 16, head);
	Loft(s, {{.205, .182, .020, .012, .014}, {.235, .176, .020, .008, .008}, {.268, .174, .024, .005, .005}, {.275, .174, .012, .003, .003}}, 12, All(drake ? Made(Surface::Plain, 0xE0C03A, .5) : Beak.Times(.8)));
	for (double k : {-1.0, 1.0}) { s.Blob({.190, k * .033, .204}, {.007, .005, .007}, 6, Eye); s.Blob({-.055, k * .080, .072}, {.120, .024, .042}, 14, drake ? Fur.Times(1.08) : Fur.Times(.85)); s.Beam({-.12, k * .096, .080}, {-.06, k * .104, .078}, {0, 0, 1}, .022, .006, Made(Surface::Cloth, 0x3A5FA8, .4), .002); }
	{ const V3 curl[] = {{-.20, 0, .110}, {-.235, 0, .130}, {-.235, 0, .165}}; if (drake) s.Tube(curl, .007, .004, 6, Dark); }
}
void Duckling(Shape &s) { s.Blob({0, 0, .028}, {.062, .042, .042}, 16, Fur); s.Blob({-.055, 0, .048}, {.022, .018, .014}, 8, Fur); s.Blob({.048, 0, .088}, {.032, .029, .030}, 14, Fur); s.Blob({.080, 0, .082}, {.016, .012, .006}, 8, Beak); for (double k : {-1.0, 1.0}) { s.Blob({.062, k * .024, .096}, {.005, .004, .005}, 6, Eye); s.Blob({-.005, k * .040, .036}, {.032, .010, .018}, 8, Fur.Times(.8)); } s.Blob({.040, 0, .110}, {.026, .018, .012}, 8, Fur.Times(.7)); }
void Swan(Shape &s)
{
	const Paint white = Made(Surface::Cloth, 0xFBF9F2, .8, true);
	Loft(s, {{-.58, .24, .030, .02, .02}, {-.48, .18, .110, .07, .09}, {-.20, .12, .215, .13, .18}, {.12, .10, .205, .13, .17}, {.32, .11, .120, .11, .13}, {.38, .13, .060, .07, .07}}, 28, All(white));
	const V3 neck[] = {{.30, 0, .12}, {.42, 0, .24}, {.43, 0, .40}, {.36, 0, .56}, {.36, 0, .70}, {.44, 0, .77}}; s.Tube(neck, .075, .040, 16, white); s.Blob({.47, 0, .765}, {.070, .046, .046}, 16, white);
	Loft(s, {{.515, .762, .030, .026, .026}, {.57, .742, .022, .014, .014}, {.62, .725, .024, .008, .008}, {.63, .722, .010, .004, .004}}, 12, All(Beak)); s.Blob({.528, 0, .788}, {.020, .015, .015}, 8, Dark);
	for (double k : {-1.0, 1.0}) { s.Blob({.500, k * .038, .775}, {.009, .007, .009}, 6, Eye); for (int i = 0; i < 4; i++) { const Placed p(s, s.at.Moved({-.10 - i * .10, k * (.165 - i * .018), .20 + i * .02}).Tipped(.22)); s.Blob({0, 0, 0}, {.20 - i * .012, .055, .075 - i * .008}, 14, white.Times(1 - i * .02)); } }
}
void Butterfly(Shape &s)
{
	/* One side, along y, and half of the body. */
	const Paint c = Made(Surface::Cloth, 0xFFFFFF, .7, true);
	const Frame lie = [&] { Frame f = s.at; f.x = s.at.z; f.y = s.at.y; f.z = -s.at.x; return f; }();
	{ const Placed p(s, lie); for (double q : {-1.0, 1.0}) { const V3 rim[] = {{0, .004, q * .003}, {0, .012, q * .040}, {0, .030, q * .058}, {0, .050, q * .054}, {0, .060, q * .032}, {0, .048, q * .006}}; std::vector<V3> o(rim, rim + 6); if (q > 0) std::reverse(o.begin(), o.end()); s.Plate(o, -.0008, .0008, Dark); std::vector<V3> in; for (const V3 &v : o) in.push_back({0, .031 + (v.y - .031) * .84, q * .031 + (v.z - q * .031) * .82}); s.Plate(in, -.0016, .0016, c); } }
	s.Blob({0, 0, 0}, {.026, .0045, .0045}, 8, Dark);
}

} // namespace

Shape SoftHead(int which)
{
	Shape s; size_t neck = 0;
	auto hair = [](uint32_t rgb) { return Made(Surface::Plain, rgb, .9); };
	auto wool = [](uint32_t rgb) { return Made(Surface::Cloth, rgb, .9); };
	auto beard = [&](const Paint &p) { s.Blob(HEAD + V3{.050, 0, -.078}, {.066, .074, .056}, 14, p); s.Box({.108, -.034, .718}, {.124, .034, .731}, p, .005); };
	auto glasses = [&](const Paint &p) { for (double k : {-1.0, 1.0}) { std::vector<V3> o; for (int n = 0; n <= 12; n++) { const double t = 2 * Pi * n / 12; o.push_back(HEAD + V3{.112, k * .038 + .025 * std::cos(t), .022 + .021 * std::sin(t)}); } s.Tube(o, .004, .004, 5, p); s.Bar(HEAD + V3{.108, k * .062, .025}, HEAD + V3{.0, k * .104, .025}, .004, .004, 5, p); } };
	const V3 top = HEAD + V3{-.010, 0, 0};
	switch (which) {
		case 1: { // A bowler.
			const Paint h = hair(0x211A17), hat = wool(0x2C2A30);
			Head(s, neck, HEAD, 1, 1, h); ShortHair(s, HEAD, .98, h, true); s.Box({.108, -.030, .719}, {.124, .030, .731}, h, .005);
			s.Lathe(top + V3{0, 0, .060}, {{.10, .0}, {.158, -.002}, {.166, .010}, {.155, .012}, {.126, .012}, {.124, .060}, {.105, .105}, {.06, .128}, {0, .134}}, 28, hat); s.Lathe(top + V3{0, 0, .074}, {{.125, 0}, {.129, .003}, {.128, .024}, {.122, .026}}, 28, wool(0x6E3A34));
			break;
		}
		case 2: { // A flat cap and a beard.
			const Paint h = hair(0x8A4A28), cap = wool(0x7E7458);
			Head(s, neck, HEAD, 1, 0, h); ShortHair(s, HEAD, .98, h, true); beard(h);
			s.Lathe(top + V3{.0, 0, .058}, {{.112, 0}, {.130, .010}, {.146, .032}, {.112, .060}, {0, .070}}, 24, cap); s.Box(HEAD + V3{.07, -.075, .055}, HEAD + V3{.180, .075, .070}, cap.Times(.85), .006); s.Blob(HEAD + V3{-.010, 0, .130}, {.014, .014, .008}, 8, cap.Times(.8));
			break;
		}
		case 3: { // A cloche over fair hair.
			const Paint h = hair(0xD9B45E);
			Head(s, neck, HEAD, .97, 0, h); LongHair(s, HEAD, .97, h, false, true);
			s.Lathe(top + V3{-.004, 0, .030}, {{.118, .004}, {.146, -.014}, {.150, -.004}, {.130, .020}, {.126, .062}, {.100, .102}, {.05, .120}, {0, .124}}, 28, Coat.Times(.7)); s.Lathe(top + V3{-.004, 0, .050}, {{.129, 0}, {.133, .003}, {.131, .026}, {.126, .028}}, 28, wool(0xF1E3C4));
			break;
		}
		case 4: { // No hat: a knot of dark hair and a band.
			const Paint h = hair(0x1E1714);
			Head(s, neck, HEAD, .97, 2, h); LongHair(s, HEAD, 1, h, false); s.Blob(HEAD + V3{-.045, 0, .150}, {.060, .062, .050}, 14, h);
			const V3 band[] = {{-.01, .116, .0}, {.030, .094, .085}, {.040, .0, .135}, {.030, -.094, .085}, {-.01, -.116, .0}}; std::vector<V3> at; for (V3 v : band) at.push_back(HEAD + v); s.Tube(at, .012, .012, 7, wool(0xE0A02E));
			break;
		}
		case 5: { // A small straw hat with a ribbon, set to the front.
			const Paint h = hair(0x2A1D18), straw = wool(0xE6D3A4);
			Head(s, neck, HEAD, .97, 1, h); LongHair(s, HEAD, 1, h, true);
			s.Lathe(HEAD + V3{.012, 0, .098}, {{.09, -.004}, {.150, .0}, {.155, .008}, {.110, .012}, {.104, .050}, {0, .054}}, 26, straw); s.Lathe(HEAD + V3{.012, 0, .110}, {{.106, 0}, {.110, .003}, {.108, .024}, {.103, .026}}, 26, wool(0x4A6A9A));
			break;
		}
		case 6: { const Paint h = hair(0xE0BC68); Head(s, neck, HEAD, .97, 0, h); LongHair(s, HEAD, 1, h, false); const V3 tail[] = {HEAD + V3{-.10, 0, -.06}, HEAD + V3{-.135, 0, -.15}, HEAD + V3{-.130, 0, -.24}}; s.Tube(tail, .060, .030, 12, h); break; } // Long fair hair.
		case 7: { // A woollen cap and a short beard.
			const Paint h = hair(0x1E1714), cap = wool(0x3F6F7E);
			Head(s, neck, HEAD, 1, 2, h); ShortHair(s, HEAD, 1, h, true); beard(h);
			s.Lathe(top + V3{-.004, 0, .036}, {{.112, 0}, {.126, .006}, {.126, .036}, {.118, .042}, {.106, .088}, {.062, .118}, {0, .126}}, 26, cap);
			break;
		}
		case 8: { // A beret.
			const Paint h = hair(0x1E1714), cap = wool(0xA83A44);
			Head(s, neck, HEAD, .97, 2, h); LongHair(s, HEAD, 1, h, false);
			{ const Placed p(s, s.at.Moved(HEAD + V3{-.022, -.014, .092}).Rolled(.16)); s.Lathe({0, 0, 0}, {{.108, -.004}, {.118, .008}, {.158, .022}, {.150, .044}, {.08, .058}, {0, .060}}, 28, cap); s.Bar({0, 0, .055}, {0, 0, .078}, .007, .005, 7, cap); }
			break;
		}
		case 9: { const Paint h = hair(0x6E6A66); Head(s, neck, HEAD, 1, 1, h); ShortHair(s, HEAD, 1.02, h); beard(h); break; } // Grey, with a beard.
		case 10: { const Paint h = hair(0xC89A4E); Head(s, neck, HEAD, .97, 0, h); LongHair(s, HEAD, 1, h, false); glasses(Dark); break; }
		default: { // A large woollen hat over long hair.
			const Paint h = hair(0x3A2418), cap = wool(0xF0E6D2);
			Head(s, neck, HEAD, .97, 1, h); LongHair(s, HEAD, .98, h, false, true);
			s.Lathe(top + V3{-.006, 0, .036}, {{.116, 0}, {.132, .006}, {.132, .042}, {.122, .048}, {.114, .094}, {.068, .128}, {0, .136}}, 26, cap); s.Blob(top + V3{-.006, 0, .188}, {.038, .038, .036}, 12, wool(0xC0504A));
			break;
		}
	}
	return s;
}

void MakeLife(Shape &s, int i)
{
	size_t neck = 0;
	if (i <= piece::BODY_GIRL || (i >= piece::BODY_SUIT_A && i <= piece::BODY_STRAW) || (i >= piece::BODY_LONG && i <= piece::BODY_SCARF)) { PersonBody(s, i, neck); return; }
	if (i >= piece::BODY_CHEST) {
		const bool head = i >= piece::BODY_HEAD;
		PersonBody(s, piece::BodyOf(i - (head ? piece::BODY_HEAD : piece::BODY_CHEST)), neck);
		const auto at = s.triangles.begin() + static_cast<std::ptrdiff_t>(neck);
		if (head) s.triangles.erase(s.triangles.begin(), at); else s.triangles.erase(at, s.triangles.end());
		return;
	}
	switch (i) {
		case piece::PERSON_THIGH: { const Paint p = Made(Surface::Cloth, 0xFFFFFF, .9, true); s.Blob({0, 0, 0}, {.070, .076, .070}, 14, p); s.Bar({0, 0, 0}, {0, 0, -.42}, .070, .058, 14, p); s.Blob({0, 0, -.42}, {.058, .058, .058}, 12, p); break; }
		case piece::PERSON_SHIN: { const Paint p = Made(Surface::Cloth, 0xFFFFFF, .9, true); s.Bar({0, 0, 0}, {.0, 0, -.375}, .057, .046, 14, p); Shoes(s); break; }
		case piece::PERSON_CALF: { const Paint p = Made(Surface::Cloth, 0xFFFFFF, .9, true); s.Bar({0, 0, 0}, {.0, 0, -.375}, .057, .046, 14, p); break; }
		case piece::PERSON_SHOE: { const Placed p(s, s.at.Moved({0, 0, .375})); Shoes(s); break; } // Its origin is the ankle.
		case piece::PERSON_UPPER: UpperArm(s); break;
		case piece::PERSON_FORE_A: case piece::PERSON_FORE_B: case piece::PERSON_FORE_C: Forearm(s, i - piece::PERSON_FORE_A, false); break;
		case piece::PERSON_BARE_A: case piece::PERSON_BARE_B: case piece::PERSON_BARE_C: Forearm(s, i - piece::PERSON_BARE_A, true); break;
		case piece::PHONE: s.Box({-.006, -.036, -.03}, {.006, .036, .115}, Dark, .004); s.Box({-.0075, -.031, -.018}, {-.005, .031, .105}, Made(Surface::Glass, 0x9FC4DA, .2), .001); break;
		case piece::PERSON_ARM_A: case piece::PERSON_ARM_B: case piece::PERSON_ARM_C: Arm(s, i - piece::PERSON_ARM_A); break;
		case piece::HAND_BAG: HandBag(s); break;
		case piece::HAND_BASKET: HandBasket(s); break;
		case piece::HAND_CASE: HandCase(s); break;
		case piece::CANE: Cane(s); break;
		case piece::UMBRELLA: Umbrella(s); break;
		case piece::BALLOON: Balloon(s); break;
		case piece::BALL: Ball(s); break;
		case piece::PRAM: Pram(s); break;
		case piece::DOG_LEAD: DogLead(s); break;
		case piece::NEWSPAPER: Newspaper(s); break;
		case piece::CYCLE: Cycle(s); break;
		case piece::CYCLE_WHEEL: CycleWheel(s); break;
		case piece::CYCLE_CRANK: CycleCrank(s); break;
		case piece::DOG: DogBody(s); break;
		case piece::DOG_HEAD: DogHead(s); break;
		case piece::DOG_TAIL: DogTail(s); break;
		case piece::PAW_LEG: PawLeg(s); break;
		case piece::HOOF_LEG: HoofLeg(s); break;
		case piece::CAT: CatBody(s); break;
		case piece::CAT_HEAD: CatHead(s); break;
		case piece::CAT_TAIL: CatTail(s); break;
		case piece::CAT_SITS: CatSits(s); break;
		case piece::FOX: FoxBody(s); break;
		case piece::RABBIT: Rabbit(s); break;
		case piece::DEER: DeerBody(s); break;
		case piece::DEER_NECK: DeerNeck(s); break;
		case piece::DEER_ARM: DeerArm(s); break;
		case piece::DEER_THIGH: DeerThigh(s); break;
		case piece::DEER_SHIN: DeerShin(s); break;
		case piece::DEER_HEAD: DeerHead(s, false); break;
		case piece::STAG_HEAD: DeerHead(s, true); break;
		case piece::CAMEL: CamelBody(s); break;
		case piece::CAMEL_HEAD: CamelHead(s); break;
		case piece::PIGEON: Pigeon(s); break;
		case piece::BIRD: Bird(s); break;
		case piece::BIRD_WING_L: case piece::BIRD_WING_R: Wing(s, i == piece::BIRD_WING_L ? 1 : -1, .42, .16, Fur, Fur.Times(.75), Fur.Times(1.05)); break;
		case piece::SEAGULL: Gull(s); break;
		case piece::SEAGULL_WING_L: case piece::SEAGULL_WING_R: Wing(s, i == piece::SEAGULL_WING_L ? 1 : -1, .66, .23, Made(Surface::Cloth, 0xB9C2C8, .8), Dark, Made(Surface::Cloth, 0xFFFFFF, .85)); break;
		case piece::GOOSE: Goose(s); break;
		case piece::LAKE_DUCK: Duck(s, true); break;
		case piece::LAKE_DUCK_BROWN: Duck(s, false); break;
		case piece::DUCK_CHICK: Duckling(s); break;
		case piece::LAKE_SWAN: Swan(s); break;
		default: Butterfly(s); break;
	}
}

} // namespace rv::art
