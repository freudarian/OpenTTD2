// Trial copy only: great works that towns ask for, to try the numbers. Not saved, no building on the map. Not for the game.
#pragma once
#include "rv/cargo.h"
#include "rv/knob.h"
#include <map>
namespace rv {
struct GreatKind { const char *name; int32_t people; double million; double years; int32_t tonnes[2]; int32_t visits, growth; };
inline const GreatKind &GreatOf(int k)
{
	static const GreatKind list[4] = {
		{"park", 800, 3, 1, {300, 0}, 300, 5}, {"market hall", 2000, 8, 1.5, {400, 200}, 500, 5}, {"theatre", 5000, 16, 2, {600, 400}, 900, 10}, {"stadium", 10000, 40, 3, {1500, 900}, 2000, 10},
	};
	return list[k];
}
struct GreatWork {
	int state = 0, kind = 0;         ///< 0 nothing, 1 asked, 2 being built.
	int32_t since = 0, ended = -100000, last = 0;
	uint8_t patron = 0;
	int steps = 0;                   ///< Paid.
	Cargo want[2] = {NOTHING, NOTHING};
	double need[2] = {0, 0}, got[2] = {0, 0}, carts = 0;
	int64_t bill = 0;                ///< A fifth, in cents of the first year.
	int less = 0;                    ///< Nobody wanted the last one, so now something smaller.
	int many[4]{};                   ///< Finished ones of each kind.
	uint64_t takes = 0;              ///< Kinds that builders take, also afterwards.
	double x = 0, y = 0;
	int32_t visits = 0, growth = 0;
	uint8_t friends[4]{};
};
}
