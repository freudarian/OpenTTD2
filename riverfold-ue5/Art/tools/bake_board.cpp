// Riverfold: looks for the seats and windows of all vehicles, and writes src/board_data.cpp. Run it again when a vehicle that carries people changes.
#include "rvart/board.h"
#include "rvart/street.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace rv::art;

int main(int count, char **args)
{
	const auto all = FindBoards();
	std::FILE *f = count > 1 ? std::fopen(args[1], "w") : stdout;
	if (!f) return 1;
	std::fprintf(f, "// Riverfold: the places for people in every vehicle. Written by tools/bake_board.cpp: change that, not this.\n// How many pieces there are. Then for each body its number, how many places, and for each place: x, y, z, turned, tipped, high, wide.\n#include <cstdint>\nnamespace rv::art {\nextern const int16_t BOARD_DATA[];\nextern const int BOARD_SIZE;\nconst int16_t BOARD_DATA[] = {\n%d,\n", piece::COUNT);
	const auto cm = [](double v) { return static_cast<int>(std::lround(v * 100)); };
	for (const auto &[body, places] : all) {
		std::fprintf(f, "%d,%zu,", body, places.size());
		int seats = 0;
		for (const BoardPlace &p : places) {
			seats += p.high <= 0; const V3 x = p.at.x;
			std::fprintf(f, "%d,%d,%d,%d,%d,%d,%d,", cm(p.at.o.x), cm(p.at.o.y), cm(p.at.o.z), static_cast<int>(std::lround(std::atan2(x.y, x.x) * 1000)), static_cast<int>(std::lround(-std::asin(std::clamp(x.z, -1.0, 1.0)) * 1000)), cm(p.high), cm(p.wide));
		}
		std::fprintf(f, "\n");
		std::fprintf(stderr, "%s: %d seats, %zu windows\n", PieceAt(body).name.c_str(), seats, places.size() - seats);
	}
	std::fprintf(f, "};\nconst int BOARD_SIZE = sizeof(BOARD_DATA) / sizeof(BOARD_DATA[0]);\n} // namespace rv::art\n");
	return f == stdout ? 0 : std::fclose(f);
}
