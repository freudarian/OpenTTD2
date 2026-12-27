// Riverfold: goods that lie on trucks and wagons.
#include "cargo.h"
#include <algorithm>
#include <cmath>

namespace rv::art {

void Stow(Goods goods, V3 colour, double fill, const Frame &deck, double length, double wide, const Adder &add)
{
	/* Goods in rows and layers: the first ones come at the front, below. */
	auto rows = [&](int piece, double long_one, int layers, double high, double low) {
		const int m = std::max(1, static_cast<int>(length / long_one + .15)), shown = static_cast<int>(std::ceil(fill * m * layers - 1e-6));
		const double step = (length - .10) / m;
		for (int layer = 0; layer < layers; layer++) for (int i = 0; i < m; i++) add(layer * m + i < shown ? piece : -1, deck.Moved({-.05 - (i + .5) * step, 0, low + layer * high}), colour, {std::min(1.0, step / long_one), wide * .97, 1}, 1);
	};
	switch (goods) {
		case Goods::Heap: {
			const int n = std::max(1, static_cast<int>(std::lround(length / 1.2)));
			for (int i = 0; i < n; i++) add(fill > .01 ? piece::HEAP_LOAD : -1, deck.Moved({-.03 - (i + .5) * (length - .06) / n, 0, -.10 + .30 * fill}), colour, {(length - .06) / n / 1.2, wide * .985, .35 + .65 * fill}, 1);
			break;
		}
		case Goods::Logs: rows(piece::LOG_LOAD, 4, 3, .335, .07); break;
		case Goods::Stack: rows(piece::STACK_LOAD, 2.4, 3, .41, 0); break;
		case Goods::Rolls: rows(piece::ROLL_LOAD, 1.2, 1, 1, .02); break;
		case Goods::Sacks: rows(piece::SACK_LOAD, 1.2, 3, .27, 0); break;
		case Goods::Crates: rows(piece::CRATE_LOAD, 1.2, 2, .43, 0); break;
		case Goods::Animals: {
			const int m = std::max(1, static_cast<int>(length / 1.15)), shown = static_cast<int>(std::ceil(fill * m - 1e-6));
			for (int i = 0; i < m; i++) {
				/* They stand across the deck and look out over the boards, to both sides. */
				const double k = i % 2 == 0 ? 1 : -1;
				const Frame cow = deck.Moved({-.05 - (i + .5) * (length - .1) / m, -k * .10 * wide, 0}).Turned(k * Pi / 2);
				const V3 coat = i % 3 == 0 ? V3{1, 1, 1} : i % 3 == 1 ? Rgb(0xD9A878) : Rgb(0x8C8480);
				add(i < shown ? piece::COW : -1, cow, coat, {1, 1, 1}, .80);
				add(i < shown ? piece::COW_HEAD : -1, cow.Moved({.84 * .8, 0, 1.06 * .8}).Tipped(-.35), coat, {1, 1, 1}, .80);
			}
			break;
		}
		default: break;
	}
}

} // namespace rv::art
