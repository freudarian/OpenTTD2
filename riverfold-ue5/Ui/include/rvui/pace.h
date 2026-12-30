// Riverfold: how long each part of the game takes, for makers. Behind the same switch as the inspector (Taste::makers). See Docs/makers.md.
//
//     while it works:   pace.Spent(Cost::Traffic, milliseconds);   // Of the picture that is being made now. More than one in a picture are added up.
//     a step:           pace.Once(Cost::Rules, milliseconds);      // What does not happen once in each picture.
//     each picture:     pace.Frame(whole, game, draw, card);       // Closes the picture before.
//     its window:       MakeSpeeds(pace.Now(), ask);               // Window::Speeds
// One thread at a time: whoever has more of them puts a lock around it.
#pragma once
#include "rvui/sheet.h"
#include <array>

namespace rvui {

enum class Cost : uint8_t {
	Frame, Game, Draw, Card,               ///< The whole picture, and the three that work on it at the same time.
	Rules, Copy,                           ///< Of a step, on another thread: these hold nothing up as long as a step is ready in time.
	Trains, Sounds, Sky, AddOns, Land, Lines, Homes, Near, Movers, Traffic, Smoke, Models, Preview, Plants, Glass, Grass, ///< Parts of Game.
	Player, Windows, Sheets,               ///< The mouse and the keys, drawing the windows, and working out what stands in them.
	COUNT
};
const char *NameOf(Cost cost);

struct PaceNow {
	struct Of { double mean = 0, longest = 0, then = 0; int count = 0; }; ///< Milliseconds. `then`: in the slowest picture.
	std::array<Of, size_t(Cost::COUNT)> all;
	std::vector<double> frames;            ///< The last ones, the oldest first.
	const Of &operator[](Cost c) const { return this->all[size_t(c)]; }
};

class Pace {
public:
	static constexpr size_t KEEP = 240;
	void Spent(Cost cost, double ms);
	void Once(Cost cost, double ms);
	void Frame(double whole, double game, double draw, double card);
	PaceNow Now() const;
	void Clear() { *this = Pace(); }
private:
	struct Ring { std::array<float, KEEP> values{}; size_t next = 0, count = 0; void Add(double v) { this->values[this->next] = float(v); this->next = (this->next + 1) % KEEP; if (this->count < KEEP) this->count++; } };
	std::array<Ring, size_t(Cost::COUNT)> rings;
	std::array<double, size_t(Cost::COUNT)> open{};
};

Sheet MakeSpeeds(const PaceNow &now, const Ask &ask);

} // namespace rvui
