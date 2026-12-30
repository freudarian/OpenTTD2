// Riverfold: which trees change with the year, for the game itself.
// shortcut: a copy of SeasonalOf in Art/src/trees.cpp, which only the editor builds (it needs MakePiece); replace it when that function moves to a file the game builds.
#include "rvart/street.h"

namespace rv::art {

int SeasonalOf(int index)
{
	switch (index) {
		case piece::OAK: return 1;
		case piece::BEECH: return 2;
		case piece::BIRCH: case piece::BIRCH_SNOW: case piece::POPLAR: return 3;
		case piece::WILLOW: case piece::WILLOW_SNOW: return 4;
		case piece::APPLE: return 5;
		case piece::HAZEL: case piece::HAZEL_SNOW: return 6;
		default: return 0;
	}
}

} // namespace rv::art
