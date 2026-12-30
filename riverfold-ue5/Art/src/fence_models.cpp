// Riverfold: posts, wires and rails of the fences beside tracks. The posts stand at the origin. Wires and rails are 4 m long, in the middle of y.
#include "kit.h"

namespace rv::art {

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
		default: // Two rails of split wood.
			for (double z : {.48, .98}) { const double k = r.Around(.02); s.Bar({.075, -2.12, z + k}, {.075, 2.12, z - k}, .048, .040, 7, Vary(wood.Times(1.12), r, .1), true); }
	}
}

} // namespace rv::art
