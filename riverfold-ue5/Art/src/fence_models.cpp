// Riverfold: posts, wires and rails of the fences beside tracks. The posts stand at the origin. Wires and rails are 4 m long, in the middle of y.
#include "kit.h"

namespace rv::art {

namespace {

/** A hedge between fields, 4 m long: nobody clips it, so its top goes up and down. */
void WildHedge(Shape &s)
{
	Random r(1411);
	auto high = [](double y) { return 1.30 + .16 * std::sin(y * Pi / 2 + .6) + .10 * std::sin(y * Pi * 1.5); };
	auto wide = [](double y) { return .46 + .07 * std::sin(y * Pi + 1); };
	const Paint deep = Made(Surface::Leaf, 0x4B7833, .8), leaf = Made(Surface::Leaf, 0x6E9A42, .78), sun = Made(Surface::Leaf, 0x98B653, .76), bark = Made(Surface::Wood, 0x5E4A38, .95);
	for (int i = 0; i < 8; i++) { const double y = -1.75 + i * .5; s.Box({-wide(y) + .16, y - .26, -.3}, {wide(y) - .16, y + .26, high(y) - .22}, deep.Times(.35), .06); }
	for (int i = 0; i < 9; i++) { const double y = -1.8 + i * .45, x = r.Around(.1); s.Bar({x, y, -.3}, {x + r.Around(.15), y + r.Around(.12), .7}, .026, .014, 5, Vary(bark, r, .15), false); }
	for (int i = 0; i < 2600; i++) {
		const double y = r.In(-2.04, 2.04), a = r.In(-.25, Pi + .25), up = high(y), w = wide(y);
		/* Round above, and going in a little at the foot. */
		V3 n = Norm(V3{std::cos(a) * 1.2, r.Around(.35), std::sin(a)});
		const double level = std::sin(a) > .75 ? up : r.In(.10, up), in = std::min(1.0, .72 + level * .6) * (level > up - .3 ? std::sqrt(std::max(.05, 1 - std::pow((level - up + .3) / .34, 2))) : 1);
		const V3 p{(std::cos(a) >= 0 ? 1 : -1) * w * (level == up ? std::abs(std::cos(a)) : in) + r.Around(.05), y, level + r.Around(.05)};
		const V3 way = Norm(n * .7 + V3{r.Around(1), r.Around(1), r.Around(.8)});
		Leaf(s, p, way, n, r.In(.09, .14), r.In(.06, .085), Vary(level > up - .25 && r.Chance(.5) ? sun : r.Chance(.35) ? deep : leaf, r, .2));
	}
	/* Shoots that came up since the last time. */
	for (int i = 0; i < 26; i++) {
		const double y = r.In(-1.95, 1.95), x = r.Around(.25), z = high(y) - .06, long_ = r.In(.14, .38);
		const V3 to{x + r.Around(.09), y + r.Around(.09), z + long_};
		s.Bar({x, y, z}, to, .006, .003, 3, bark, false);
		for (double t = .25; t < 1; t += .2) Leaf(s, V3{x, y, z} + (to - V3{x, y, z}) * t, {r.Around(1), r.Around(1), .5}, {0, 0, 1}, .09, .055, Vary(sun, r, .2));
	}
	/* Hawthorn berries and dog roses. */
	for (int i = 0; i < 30; i++) { const double y = r.In(-1.9, 1.9), k = r.Chance(.5) ? 1 : -1; Bloom(s, {k * (wide(y) + .03), y, r.In(.5, 1.1)}, {k, 0, .3}, .032, Made(Surface::Leaf, i % 3 ? 0xF6ECEB : 0xE9A7B4, .7)); }
}

/** 4 m of high grass with wild flowers, about 1 m wide. */
void WildVerge(Shape &s)
{
	Random r(1423);
	const Paint grass = Made(Surface::Leaf, 0x7FA048, .85), dry = Made(Surface::Leaf, 0xB7AA66, .9), stalk = Made(Surface::Leaf, 0x6A8B3C, .85);
	auto place = [&] { return V3{r.Around(.46) * (r.Chance(.5) ? 1 : .6), r.In(-1.98, 1.98), -.02}; };
	for (int i = 0; i < 520; i++) Leaf(s, place(), {r.Around(.38), r.Around(.38), 1}, {r.Around(1), r.Around(1), .2}, r.In(.18, .46), r.In(.014, .024), Vary(r.Chance(.22) ? dry : grass, r, .2));
	auto stem = [&](double least, double most) { const V3 a = place(), b = a + V3{r.Around(.07), r.Around(.07), r.In(least, most)}; s.Bar(a, b, .006, .004, 3, Vary(stalk, r, .1), false); return b; };
	/* White umbels, poppies, daisies and cornflowers. */
	for (int i = 0; i < 11; i++) { const V3 top = stem(.55, .85); for (int k = 0; k < 7; k++) { const double a = k * 2 * Pi / 6; Bloom(s, top + (k < 6 ? V3{std::cos(a) * .055, std::sin(a) * .055, -.008} : V3{0, 0, .01}), {0, 0, 1}, .036, Made(Surface::Leaf, 0xF7F4E6, .8)); } }
	for (int i = 0; i < 26; i++) { const uint32_t petals[] = {0xD8402B, 0xF8F4EA, 0x5B78CF, 0xF1C63A}; const int kind = i % 7 < 3 ? 0 : 1 + i % 3; const V3 top = stem(.26, .50); Bloom(s, top, {r.Around(.4), r.Around(.4), 1}, kind == 0 ? .048 : .034, Made(Surface::Leaf, petals[kind], .75)); }
}

/** 4 m of stones out of the field, without mortar. The instance gives the colour. */
void DryWall(Shape &s)
{
	Random r(1433);
	const Paint stone = Made(Surface::Stone, 0xC9C2B4, .95, true);
	s.Box({-.13, -1.99, -.3}, {.13, 1.99, .72}, stone.Times(.35));
	for (int row = 0; row < 5; row++) {
		const double low = -.06 + row * .165, thick = .25 - row * .018;
		for (const double k : {1.0, -1.0}) for (double y = -2.0 + (row % 2) * -.14; y < 1.97;) {
			const double long_ = r.In(.22, .46), a = std::max(-2.0, y) + .008, b = std::min(2.0, y + long_) - .008, up = low + .165 + r.Around(.018), out = thick + r.Around(.025);
			if (b - a > .05) s.Box(k > 0 ? V3{.05, a, low} : V3{-out, a, low}, k > 0 ? V3{out, b, up} : V3{-.05, b, up}, Vary(stone, r, .16), .03);
			y += long_;
		}
	}
	/* Flat stones stand on their side on top. */
	for (double y = -1.98; y < 1.93;) { const double thick = r.In(.07, .13); s.Box({-.19 + r.Around(.03), y, .74}, {.19 + r.Around(.03), std::min(1.99, y + thick), .92 + r.Around(.04)}, Vary(stone.Times(.95), r, .16), .02); y += thick + .012; }
}

/** Canes that arch over each other, 1.7 m wide, with flowers and berries at the same time. */
void Bramble(Shape &s)
{
	Random r(1441);
	const Paint cane = Made(Surface::Wood, 0x7A4438, .85), leaf = Made(Surface::Leaf, 0x4F7F38, .75), young = Made(Surface::Leaf, 0x86A848, .75);
	for (int i = 0; i < 26; i++) {
		const double a = i * 2.399963 + r.Around(.3), q = r.In(.04, .22), reach = r.In(.5, .85), high = r.In(.38, .78), bend = r.Around(.5);
		auto on = [&](double t) { const double d = q + (reach - q) * t, b = a + bend * t; return V3{d * std::cos(b), d * std::sin(b), high * std::sin(Pi * (.10 + .84 * t)) - .06}; };
		const V3 path[] = {on(0), on(.12), on(.25), on(.37), on(.5), on(.62), on(.75), on(.87), on(1)};
		s.Tube(path, .008, .003, 5, Vary(cane, r, .2));
		for (int k = 1; k < 13; k++) {
			const V3 at = on(k / 13.0 + r.Around(.02)), out = Norm(V3{at.x, at.y, .35});
			const Paint p = Vary(r.Chance(.22) ? young : leaf, r, .2);
			for (int j = -1; j <= 1; j++) { const double turn = j * 1.05 + r.Around(.25); Leaf(s, at, Norm(V3{out.x * std::cos(turn) - out.y * std::sin(turn), out.x * std::sin(turn) + out.y * std::cos(turn), r.In(-.15, .35)}), {0, 0, 1}, r.In(.10, .15), r.In(.07, .10), p); }
			if (k % 4 == i % 4) Bloom(s, at + V3{0, 0, .05}, {out.x * .4, out.y * .4, 1}, .034, Made(Surface::Leaf, 0xFBEFF2, .7));
			else if (k % 4 == (i + 2) % 4) for (int j = 0; j < 3; j++) { const V3 b = at + V3{r.Around(.05), r.Around(.05), .045}; s.Box(b - V3{.014, .014, .014}, b + V3{.014, .014, .016}, Made(Surface::Leaf, j == 0 ? 0xB53A3E : 0x2E2036, .45), .006); }
		}
	}
}

/** 4 m of low wall that holds the foot of a bank and leans against it. Its front looks to -x. The instance gives the colour. */
void ToeWall(Shape &s)
{
	Random r(1451);
	const Paint stone = Made(Surface::Stone, 0xC2BAAA, .95, true);
	s.Box({.26, -1.99, -.5}, {1.15, 1.99, .72}, stone.Times(.35));
	for (int row = 0; row < 5; row++) {
		const double low = -.22 + row * .20, front = .02 + row * .045;
		for (double y = -2.0 - (row % 2) * .17; y < 1.97;) {
			const double long_ = r.In(.28, .62), a = std::max(-2.0, y) + .008, b = std::min(2.0, y + long_) - .008;
			if (b - a > .06) s.Box({front + r.Around(.02), a, low}, {front + .4, b, low + .20 + r.Around(.012)}, Vary(stone, r, .16), .03);
			y += long_;
		}
	}
	/* Flat stones on top, and grass that comes over them from the bank. */
	for (double y = -2.0; y < 1.95;) { const double long_ = r.In(.45, .85), b = std::min(2.0, y + long_); if (b - y > .1) s.Box({.12 + r.Around(.02), y + .006, .76}, {.66, b - .006, .85 + r.Around(.012)}, Vary(stone.Times(1.06), r, .10), .02); y = b; }
	s.Quad({.60, -2, .80}, {2.3, -2, 1.32}, {2.3, 2, 1.32}, {.60, 2, .80}, Made(Surface::Plain, 0x6F8A42, .95)); // Under the land where the bank is steeper than this.
	for (int i = 0; i < 240; i++) { const double back = r.In(0, 1); Leaf(s, {.56 + back, r.In(-1.98, 1.98), .78 + back * .31}, {r.In(-.7, .2), r.Around(.4), 1}, {r.Around(1), r.Around(1), .2}, r.In(.12, .30), r.In(.014, .022), Vary(Made(Surface::Leaf, r.Chance(.2) ? 0xB7AA66 : 0x7FA048, .85), r, .2)); }
	for (int i = 0; i < 9; i++) { const V3 at{.05 + r.In(0, .1), r.In(-1.8, 1.8), r.In(.12, .62)}; for (int k = 0; k < 7; k++) Leaf(s, at, {-1, r.Around(1), r.Around(.7)}, {-1, 0, .5}, r.In(.06, .11), .035, Vary(Made(Surface::Leaf, 0x6E9A42, .8), r, .2)); }
}

/** One of the steps up a bank: an old sleeper between two pegs, with gravel behind it. It goes up to +x. */
void BankStep(Shape &s)
{
	Random r(1459);
	const Paint wood = Made(Surface::Wood, 0x6E5B49, .95);
	s.Box({0, -.50, -.22}, {.13, .50, .02}, wood, .012);
	for (double k : {-1.0, 1.0}) s.Bar({-.03, k * .38, -.40}, {-.03, k * .38, .05}, .026, .024, 6, wood.Times(.8), true);
	s.Box({.12, -.46, -.22}, {.52, .46, 0}, Made(Surface::Stone, 0xB9AE98, .95), .01);
	for (int i = 0; i < 26; i++) { const V3 at{r.In(.17, .48), r.Around(.42), 0}; const double q = r.In(.012, .026); s.Box(at - V3{q, q * 1.3, q}, at + V3{q, q * 1.3, q * .7}, Vary(Made(Surface::Stone, 0xC8BEAA, .95), r, .25), .005); }
}

constexpr double SPAN_X[] = {-.8, -.4, .4, .8}; ///< Wires of a telegraph line.

const Paint Zinced = Made(Surface::Metal, 0xB9C0C4, .4);

/** A band of steel with a wave in it. The road is at -x. */
void Band(Shape &s, double from, double to, double back = 0)
{
	constexpr double wave[][2] = {{0, .42}, {-.075, .47}, {-.075, .53}, {-.01, .565}, {-.01, .605}, {-.075, .64}, {-.075, .70}, {0, .75}};
	for (size_t i = 0; i + 1 < std::size(wave); i++) {
		const V3 a{wave[i][0], from, wave[i][1]}, b{wave[i][0], to, wave[i][1]}, c{wave[i + 1][0], to, wave[i + 1][1]}, d{wave[i + 1][0], from, wave[i + 1][1]};
		const V3 off{back, 0, 0};
		s.Quad(a + (from < to ? off : V3{}), b, c, d + (from < to ? off : V3{}), Zinced);
		const V3 in{.006, 0, 0};
		s.Quad(d + in, c + in, b + in, a + in, Zinced.Times(.8));
	}
}

} // namespace

void MakeFence(Shape &s, int index)
{
	Random r(1300 + index);
	const Paint wood = Made(Surface::Wood, 0x9C9282, .95, true), wire = Made(Surface::Metal, 0x9BA0A2, .45);
	auto post = [&](V3 foot, V3 top, double q) {
		s.Bar(foot, top, q, q * .92, 8, Vary(wood, r, .08), false);
		/* Cut to a blunt point, so that rain runs off. */
		s.Bar(top, top + V3{0, 0, q * .9}, q * .92, q * .25, 8, wood.Times(1.15), true);
	};
	switch (index) {
		case piece::FIELD_POST:
			post({0, 0, -.5}, {0, 0, 1.18}, .055);
			for (double z : {.32, .62, .90, 1.12}) s.Box({.045, -.012, z - .02}, {.066, .012, z + .02}, wire.Times(.8)); // Staples.
			break;
		case piece::FIELD_END:
			post({0, 0, -.5}, {0, 0, 1.28}, .080);
			for (double k : {1.0, -1.0}) s.Bar({0, k * .95, -.1}, {0, k * .06, .92}, .040, .036, 7, Vary(wood, r, .1), true); // It holds the pull of the wires.
			break;
		case piece::FIELD_WIRES:
			for (double z : {.32, .62, .90, 1.12}) {
				/* They hang a little. */
				const double sag = r.In(.008, .03);
				V3 a{.066, -2, z};
				for (int i = 1; i <= 4; i++) { const double y = -2 + i, t = y / 2; const V3 b{.066, y, z - sag * (1 - t * t)}; s.Bar(a, b, .0055, .0055, 4, wire, false); a = b; }
			}
			for (int i = 0; i < 3; i++) { const double y = r.In(-1.7, 1.7); s.Box({.055, y - .012, .60}, {.078, y + .012, .66}, wire.Times(1.1)); }
			break;
		case piece::TRACK_POLE: {
			const Paint pole = Made(Surface::Wood, 0x8A6B4E, .85), cap = Made(Surface::Glass, 0xDDEBE6, .2);
			s.Bar({0, 0, -.5}, {0, 0, 6.9}, .13, .10, 10, pole);
			for (const double z : {5.65, 6.2}) {
				s.Box({-.95, -.16, z}, {.95, -.05, z + .11}, pole.Times(.9), .01);
				for (const double x : SPAN_X) s.Bar({x, -.1, z + .1}, {x, -.1, z + .25}, .045, .03, 8, cap);
			}
			break;
		}
		case piece::TRACK_SPAN:
			for (const double z : {5.8, 6.35}) for (const double x : SPAN_X) {
				std::vector<V3> line;
				for (int i = 0; i <= 8; i++) { const double t = i / 8.0; line.push_back({x, -20 + 40 * t, z - 3 * t * (1 - t)}); } // It hangs 0.75 m.
				s.Tube(line, .011, .011, 4, Made(Surface::Metal, 0x4A4A4C, .6));
			}
			break;
		case piece::FIELD_HEDGE: WildHedge(s); break;
		case piece::WILD_VERGE: WildVerge(s); break;
		case piece::DRY_WALL: DryWall(s); break;
		case piece::BRAMBLE: Bramble(s); break;
		case piece::TOE_WALL: ToeWall(s); break;
		case piece::BANK_STEP: BankStep(s); break;
		case piece::CRASH_RAIL:
			Band(s, -2.03, 2.03);
			for (double y : {-1.0, 1.0}) {
				s.Box({.10, y - .05, -.6}, {.15, y + .05, .74}, Zinced.Times(.85), .008);
				s.Box({.0, y - .06, .50}, {.11, y + .06, .67}, Zinced.Times(.75), .01);
				s.Box({-.022, y - .035, .572}, {-.012, y + .035, .598}, Zinced.Times(.6));
			}
			/* Seen by headlights. */
			s.Box({-.030, -.05, .57}, {-.012, .05, .60}, Made(Surface::Plain, 0xF2A93A, .25));
			break;
		case piece::CRASH_END: { // It goes down into the ground, to +y.
			const Frame down{{0, 0, .0}, {1, 0, 0}, Norm(V3{.10, 1, -.42}), Norm(V3{0, .42, 1})};
			const Placed placed(s, Frame{s.at.At(down.o), s.at.Way(down.x), s.at.Way(down.y), s.at.Way(down.z)});
			Band(s, 0, 2.1);
			s.Box({.005, .55, -.4}, {.05, .65, .72}, Zinced.Times(.85), .008);
			break;
		}
		case piece::ROAD_POST: {
			const Paint white = Made(Surface::Plain, 0xF4F2EA, .6), black = Made(Surface::Plain, 0x24262A, .6), eye = Made(Surface::Plain, 0xF4A238, .2);
			s.Box({-.035, -.06, -.3}, {.035, .06, .74}, white, .018); s.Box({-.037, -.062, .74}, {.037, .062, .92}, black, .018); s.Box({-.034, -.058, .92}, {.030, .058, 1.0}, white, .018);
			for (double k : {-1.0, 1.0}) s.Box({-.022, k > 0 ? .060 : -.067, .77}, {.022, k > 0 ? .067 : -.060, .89}, eye, .004);
			break;
		}
		case piece::SNOW_POLE: { // Shows where the road is when all is white.
			const Paint red = Made(Surface::Wood, 0xC8432E, .7), pale = Made(Surface::Wood, 0xE8DDC4, .8);
			const double cut[] = {-.4, 1.15, 1.45, 1.75, 2.05};
			for (int i = 0; i < 4; i++) s.Bar({0, 0, cut[i]}, {0, 0, cut[i + 1]}, .032 - i * .002, .030 - i * .002, 8, i % 2 ? red : pale, i == 3);
			break;
		}
		case piece::TALL_LAMP: { // The road is at -x.
			const Paint grey = Made(Surface::Metal, 0x8D979C, .5);
			s.Lathe({0, 0, -.5}, {{.17, 0}, {.17, .62}, {.12, .70}, {.105, 1.6}, {.075, 1.68}, {.05, 7.9}}, 12, grey);
			const V3 arm[] = {{0, 0, 7.35}, {-.12, 0, 7.75}, {-.5, 0, 8.02}, {-1.35, 0, 8.10}};
			s.Tube(arm, .045, .034, 8, grey);
			s.Box({-2.0, -.13, 8.03}, {-1.30, .13, 8.17}, grey.Times(.9), .05);
			s.Box({-1.93, -.10, 7.995}, {-1.45, .10, 8.04}, Made(Surface::Lamp, 0xFFE2AE, .4), .012);
			break;
		}
		case piece::LAMP_OIL: { // A lantern on a post of wood.
			s.Box({-.075, -.075, -.4}, {.075, .075, 2.0}, Made(Surface::Wood, 0x5B4632, .85), .015);
			s.Beam({0, 0, 1.55}, {0, .26, 1.86}, {1, 0, 0}, .05, .05, Made(Surface::Wood, 0x5B4632, .85), .008);
			s.Beam({0, -.26, 1.86}, {0, 0, 1.55}, {1, 0, 0}, .05, .05, Made(Surface::Wood, 0x5B4632, .85), .008);
			s.Box({-.17, -.30, 1.86}, {.17, .30, 1.91}, Made(Surface::Wood, 0x4E3B2A, .85), .01);
			Lantern(s, {0, 0, 2.62}, 1.5);
			break;
		}
		case piece::LAMP_SWAN: { // The neck of a swan, over the road at -x.
			const Paint green = Made(Surface::Metal, 0x4C6156, .55);
			s.Lathe({0, 0, -.4}, {{.15, 0}, {.15, .5}, {.11, .58}, {.11, 1.2}, {.065, 1.32}, {.05, 4.3}}, 14, green);
			const V3 neck[] = {{0, 0, 3.85}, {-.03, 0, 4.45}, {-.22, 0, 4.86}, {-.55, 0, 4.98}, {-.86, 0, 4.86}, {-1.0, 0, 4.68}};
			s.Tube(neck, .035, .028, 9, green);
			s.Lathe({-1.0, 0, 4.42}, {{.27, .02}, {.25, .07}, {.12, .18}, {.06, .27}, {0, .29}}, 18, green);
			s.Blob({-1.0, 0, 4.44}, {.14, .14, .09}, 12, Made(Surface::Lamp, 0xFFDDA0, .4));
			break;
		}
		case piece::LAMP_SLIM: {
			const Paint grey = Made(Surface::Metal, 0x878D90, .5);
			s.Lathe({0, 0, -.4}, {{.11, 0}, {.11, 1.5}, {.06, 1.56}, {.045, 5.3}}, 12, grey);
			s.Bar({0, 0, 4.85}, {-.62, 0, 5.02}, .026, .024, 8, grey, false);
			s.Box({-1.26, -.11, 4.98}, {-.58, .11, 5.12}, grey.Times(.85), .045);
			s.Box({-1.20, -.085, 4.945}, {-.72, .085, 4.99}, Made(Surface::Lamp, 0xFFCF8A, .4), .015);
			break;
		}
		case piece::LAMP_FLAT: {
			const Paint dark = Made(Surface::Metal, 0x3B4045, .45);
			s.Lathe({0, 0, -.4}, {{.07, 0}, {.07, 1.4}, {.05, 1.42}, {.045, 5.6}, {0, 5.62}}, 14, dark);
			s.Box({-1.10, -.12, 5.14}, {.04, .12, 5.19}, dark, .012);
			s.Box({-1.05, -.10, 5.125}, {-.62, .10, 5.142}, Made(Surface::Lamp, 0xFFF3DC, .3));
			break;
		}
		default: // Two rails of split wood.
			for (double z : {.48, .98}) { const double k = r.Around(.02); s.Bar({.075, -2.12, z + k}, {.075, 2.12, z - k}, .048, .040, 7, Vary(wood.Times(1.12), r, .1), true); }
	}
}

} // namespace rv::art
