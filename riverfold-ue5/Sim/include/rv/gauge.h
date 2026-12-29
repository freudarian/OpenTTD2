// Riverfold: how long each part of a step takes, for builders and for makers of add-ons. See Docs/add-ons.md.
//
// The rules never read a clock. Whoever wants to measure brings one along, and nothing in the game depends on it.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <string>

namespace rv {

struct Gauge {
	enum class Part : uint8_t { Economy, Stations, Traffic, Water, Story, Towns, Rivals, Woods, COUNT };
	struct Took { double last = 0, most = 0, sum = 0; }; ///< Milliseconds.
	std::function<double()> clock;         ///< Gives milliseconds.
	std::array<Took, size_t(Part::COUNT)> parts{};
	Took whole;
	int64_t steps = 0;

	void Begin() { if (this->clock) this->first = this->before = this->clock(); }
	void Done(Part part) { if (!this->clock) return; const double now = this->clock(); Add(this->parts[size_t(part)], now - this->before); this->before = now; }
	void End() { if (!this->clock) return; Add(this->whole, this->clock() - this->first); this->steps++; }
	std::string Text() const;              ///< A small table for the log.

private:
	double first = 0, before = 0;
	static void Add(Took &t, double ms) { t.last = ms; t.most = ms > t.most ? ms : t.most; t.sum += ms; }
};
const char *NameOf(Gauge::Part part);

} // namespace rv
