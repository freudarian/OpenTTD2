// Riverfold: what the keyboard does in a field of a window, for Need::Text and Need::Number.
#pragma once
#include "rvui/sheet.h"
#include <algorithm>

namespace rvui {

/** One question that is being answered. */
struct Field {
	std::string text;
	int64_t number = 0;
	std::string typed;                     ///< Of a number: the figures so far. Empty: nothing yet, so the first one takes the place of the old number.
	static constexpr size_t LONGEST = 160; ///< Bytes.

	void Begin(const Input &in) { this->text = in.text; this->number = in.number; this->typed.clear(); }
	static bool Types(const Input &in) { return in.need == Need::Text || in.need == Need::Number; }
	/** A letter as the keyboard of the player gives it, with accents, or 8 for the key that takes one back. */
	void Put(const Input &in, char32_t c)
	{
		if (in.need == Need::Text) {
			if (c == 8) { while (!this->text.empty()) { const bool more = (uint8_t(this->text.back()) & 0xC0) == 0x80; this->text.pop_back(); if (!more) break; } return; }
			if (c < 32 || c == 127 || (c >= 0x80 && c < 0xA0) || (c >= 0xD800 && c < 0xE000) || c > 0x10FFFF) return;
			std::string all;
			if (c < 0x80) all = char(c);
			else if (c < 0x800) { all = char(0xC0 | c >> 6); all += char(0x80 | (c & 63)); }
			else if (c < 0x10000) { all = char(0xE0 | c >> 12); all += char(0x80 | (c >> 6 & 63)); all += char(0x80 | (c & 63)); }
			else { all = char(0xF0 | c >> 18); all += char(0x80 | (c >> 12 & 63)); all += char(0x80 | (c >> 6 & 63)); all += char(0x80 | (c & 63)); }
			if (this->text.size() + all.size() <= LONGEST) this->text += all;
			return;
		}
		if (in.need != Need::Number) return;
		if (c == 8) {
			/* Taking away from a number that nobody typed yet: from what stands there. */
			if (this->typed.empty()) this->typed = std::to_string(this->number / Unit(in));
			this->typed.pop_back();
			if (this->typed == "-") this->typed.clear();
			this->number = this->typed.empty() ? std::clamp<int64_t>(0, in.least, in.most) : rv::NumberIn(this->typed) * Unit(in);
			return;
		}
		if (c == '-') { if (in.least < 0 && this->typed.empty()) this->typed = "-"; return; }
		if (c < '0' || c > '9' || this->typed.size() >= 15) return;
		if (this->typed == "0") this->typed.clear();
		this->typed += char(c);
		this->number = rv::NumberIn(this->typed) * Unit(in);
		/* More than there may be: the most. Less is possible for a moment, because more figures may follow. */
		if (this->number > in.most) { this->number = in.most; this->typed = std::to_string(in.most / Unit(in)); }
	}
	void Step(const Input &in, int by) { this->typed.clear(); this->number = std::clamp(this->number + by * std::max<int64_t>(1, in.step), in.least, in.most); }
	int64_t Answer(const Input &in) const { return std::clamp(this->number, in.least, in.most); }
	static int64_t Unit(const Input &in) { return in.measure == Measure::Money && in.unit.empty() ? 100 : 1; } ///< Money is in cents, and nobody types those.
};

} // namespace rvui
