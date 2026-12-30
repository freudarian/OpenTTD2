// Riverfold: goods that lie on trucks and wagons. Not for the game itself.
#pragma once
#include "rvart/road.h"
#include "rvart/safe.h"

namespace rv::art {

using Adder = SafeFunction<void(int piece, const Frame &at, V3 tint, V3 stretch, double scale)>;

/**
 * The number of pieces depends only on the kind of goods and the length. Kinds that travel closed in have none.
 * @param deck Middle of the front edge of the floor. The goods lie behind it.
 * @param wide Width of the deck, as a part of 2.4 m.
 */
void Stow(Goods goods, V3 colour, double fill, const Frame &deck, double length, double wide, const Adder &add);

} // namespace rv::art
