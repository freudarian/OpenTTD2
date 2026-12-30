// Trial copy only: towns use a certain amount of food, goods and fuel. Much more than that, and the price falls. Not saved. Not for the game.
#pragma once
#include "rv/cargo.h"
#include "rv/knob.h"
#include <algorithm>
#include <map>
namespace rv {
struct Shop { int64_t month = 0; double year = 0; int64_t paid = 0, lost = 0; int age = 0; };
/** Tonnes in a year for each 1,000 people. */
inline double ShopUses(double people) { static const double each = Knob("S_NEED", 200), first = Knob("S_FIRST", 200); return first + people * each / 1000; }
inline double ShopPrice(double fill)
{
	static const bool on = Knob("S_ON", 0) != 0;
	static const double low = Knob("S_LOW", 50) / 100, wide = Knob("S_WIDE", 200) / 100; // Full at 1, the lowest price at 1 + wide.
	return on ? 1 - (1 - low) * std::clamp((fill - 1) / wide, 0.0, 1.0) : 1;
}
}
