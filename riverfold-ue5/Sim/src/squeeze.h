// Riverfold: numbers in few bits. Each number is written as yes and no, and what comes often takes less than one bit.
// Writing and reading learn in the same way from what went before, so nothing about the chances is in the file.
#pragma once
#include <array>
#include <bit>
#include <cstdint>
#include <vector>

namespace rv {

/** The chance that something is so, in steps of 1/4096. It moves a little with each answer. */
struct Chance {
	uint16_t yes = 2048;
	void Learn(bool so) { if (so) this->yes = uint16_t(this->yes + ((4096 - this->yes) >> 5)); else this->yes = uint16_t(this->yes - (this->yes >> 5)); }
};

/** Writes answers as one long number: each answer takes the part of what is left that fits its chance. */
class Squeezer {
public:
	explicit Squeezer(std::vector<uint8_t> &out) : out(out) {}
	void Answer(Chance &c, bool so)
	{
		const uint32_t part = (this->range >> 12) * c.yes;
		if (so) this->range = part; else { this->low += part; this->range -= part; }
		c.Learn(so);
		this->Fill();
	}
	/** Bits without a pattern. */
	void Plain(uint32_t v, int bits) { while (bits-- > 0) { this->range >>= 1; if (v >> bits & 1) this->low += this->range; this->Fill(); } }
	/** Must come last. */
	void End() { for (int i = 0; i < 5; i++) this->Shift(); }

private:
	void Fill() { while (this->range < (1u << 24)) { this->range <<= 8; this->Shift(); } }
	/** The highest byte goes out when nothing can be added to it any more. */
	void Shift()
	{
		if (uint32_t(this->low) < 0xFF000000u || this->low >> 32) {
			const uint8_t more = uint8_t(this->low >> 32);
			if (this->begun) this->out.push_back(uint8_t(this->held + more));
			for (; this->full > 0; this->full--) this->out.push_back(uint8_t(0xFF + more));
			this->held = uint8_t(this->low >> 24);
			this->begun = true;
		} else this->full++;
		this->low = (this->low & 0x00FFFFFF) << 8;
	}

	std::vector<uint8_t> &out;
	uint64_t low = 0;
	uint32_t range = UINT32_MAX;
	uint8_t held = 0;
	bool begun = false;
	uint64_t full = 0;
};

/** Reads them. Damaged bytes give wrong answers, never a read beyond the end. */
class Unsqueezer {
public:
	Unsqueezer(const uint8_t *at, const uint8_t *end) : at(at), end(end) { for (int i = 0; i < 4; i++) this->code = this->code << 8 | this->Next(); }
	bool Answer(Chance &c)
	{
		const uint32_t part = (this->range >> 12) * c.yes;
		const bool so = this->code < part;
		if (so) this->range = part; else { this->code -= part; this->range -= part; }
		c.Learn(so);
		this->Fill();
		return so;
	}
	uint32_t Plain(int bits)
	{
		uint32_t v = 0;
		while (bits-- > 0) { this->range >>= 1; const bool one = this->code >= this->range; if (one) this->code -= this->range; v = v << 1 | uint32_t(one); this->Fill(); }
		return v;
	}
	/** Whether exactly all bytes were used. */
	bool Beyond() const { return this->beyond; }
	bool AtEnd() const { return this->at == this->end && !this->beyond; }

private:
	uint8_t Next() { if (this->at < this->end) return *this->at++; this->beyond = true; return 0; }
	void Fill() { while (this->range < (1u << 24)) { this->range <<= 8; this->code = this->code << 8 | this->Next(); } }

	const uint8_t *at, *end;
	uint32_t range = UINT32_MAX, code = 0;
	bool beyond = false;
};

/** Whole numbers around zero. How many bits a number has is learned for each situation, its two highest bits for each size, the rest is written plainly. */
template <int SITUATIONS> class Numbers {
public:
	static constexpr int BITS = 25; ///< Numbers lie between -2^25 and 2^25.
	void Write(Squeezer &s, int situation, int32_t v)
	{
		const uint32_t m = v < 0 ? 0 - uint32_t(v) : uint32_t(v);
		const int size = std::bit_width(m);
		auto &chances = this->sizes[size_t(situation)];
		for (int i = 0; i < size; i++) s.Answer(chances[size_t(i)], true);
		if (size < BITS) s.Answer(chances[size_t(size)], false);
		if (size == 0) return;
		s.Answer(this->below[size_t(situation)], v < 0);
		int left = size - 1;
		for (size_t node = 1; node < 4 && left > 0;) { const bool one = m >> --left & 1; s.Answer(this->high[size_t(size)][node], one); node = node * 2 + one; }
		s.Plain(m & ((1u << left) - 1), left);
	}
	int32_t Read(Unsqueezer &s, int situation)
	{
		auto &chances = this->sizes[size_t(situation)];
		int size = 0;
		while (size < BITS && s.Answer(chances[size_t(size)])) size++;
		if (size == 0) return 0;
		const bool minus = s.Answer(this->below[size_t(situation)]);
		uint32_t m = 1;
		int left = size - 1;
		for (size_t node = 1; node < 4 && left > 0; left--) { const bool one = s.Answer(this->high[size_t(size)][node]); m = m << 1 | uint32_t(one); node = node * 2 + one; }
		m = m << left | s.Plain(left);
		return minus ? -int32_t(m) : int32_t(m);
	}

private:
	std::array<std::array<Chance, BITS>, SITUATIONS> sizes;
	std::array<Chance, SITUATIONS> below;
	std::array<std::array<Chance, 4>, BITS + 1> high;
};

/** Any bytes: each one is likely after the one before it. */
inline std::vector<uint8_t> SqueezeBytes(const std::vector<uint8_t> &bytes)
{
	std::vector<uint8_t> out;
	for (int i = 0; i < 8; i++) out.push_back(uint8_t(uint64_t(bytes.size()) >> (8 * i)));
	Squeezer s(out);
	std::vector<std::array<Chance, 256>> after(256);
	uint8_t last = 0;
	for (uint8_t b : bytes) {
		size_t node = 1;
		for (int k = 7; k >= 0; k--) { const bool one = b >> k & 1; s.Answer(after[last][node], one); node = node * 2 + one; }
		last = b;
	}
	s.End();
	return out;
}
inline bool UnsqueezeBytes(const std::vector<uint8_t> &bytes, std::vector<uint8_t> &out)
{
	out.clear();
	if (bytes.size() < 8) return false;
	uint64_t size = 0;
	for (int i = 7; i >= 0; i--) size = size << 8 | bytes[size_t(i)];
	if (size > 1u << 29) return false;
	Unsqueezer s(bytes.data() + 8, bytes.data() + bytes.size());
	std::vector<std::array<Chance, 256>> after(256);
	uint8_t last = 0;
	/* Not all room at once: a damaged size may ask for anything. */
	for (; size > 0 && !s.Beyond(); size--) {
		size_t node = 1;
		while (node < 256) node = node * 2 + s.Answer(after[last][node]);
		out.push_back(last = uint8_t(node));
	}
	return size == 0 && s.AtEnd();
}

} // namespace rv
