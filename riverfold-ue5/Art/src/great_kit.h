// Riverfold: what the makers of great works share. Not for the game itself.
#pragma once
#include "kit.h"

namespace rv::art::greatwork {

enum World : int { Mild, North, Dry, Wet, Toy }; ///< As WorldOf.

/** What a world builds with. */
struct Manner {
	int world;
	/* The walls take the colour of the instance, so that each work has its own. */
	Paint wall, second, trim, base, roof, ridge, accent, frame;
};
Manner MannerOf(int world);
inline const Paint Dark = Made(Surface::Plain, 0x2A2420, .95), Pane = Made(Surface::Glass, 0x35525F, .08), Glow = colour::Light;
Paint Sweet(int i); ///< Six colours of sweets.
double Bow(int world, double u);
void Opening(Shape &s, const Manner &m, double y, double z0, double half, double spring, int bars, const Paint &inside, double x = .04, bool sill = true);
struct Cut { double r, z; };

} // namespace rv::art::greatwork
