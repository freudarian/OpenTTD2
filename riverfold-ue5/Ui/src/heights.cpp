// Riverfold: a PNG becomes heights. See rvui/heights.h. Written from the PNG specification (W3C) and RFC 1950 and 1951.
#include "rvui/heights.h"
#include "rv/archive.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <functional>
#include <memory>

namespace rvui {

using namespace rv;

namespace {

/** All pieces with the picture itself, as one row of bits. */
struct Bits {
	std::vector<std::pair<const uint8_t *, const uint8_t *>> pieces;
	size_t piece = 0;
	uint64_t held = 0;
	int count = 0;
	bool out = false; ///< More was asked than there is.

	void Fill()
	{
		while (this->count <= 48 && this->piece < this->pieces.size()) {
			auto &[at, end] = this->pieces[this->piece];
			if (at == end) { this->piece++; continue; }
			this->held |= uint64_t(*at++) << this->count;
			this->count += 8;
		}
	}
	uint32_t Get(int n)
	{
		if (this->count < n) this->Fill();
		if (this->count < n) { this->out = true; return 0; }
		const uint32_t v = uint32_t(this->held & ((uint64_t(1) << n) - 1));
		this->held >>= n; this->count -= n;
		return v;
	}
};

/** A table of Huffman codes: how many there are of each length, and the signs in order. */
struct Codes {
	std::array<uint16_t, 16> many{};
	std::array<uint16_t, 320> sign{};
	/** False: no such codes can exist. Too few codes are only allowed for one single code. */
	bool Make(const uint8_t *length, int n)
	{
		this->many = {};
		for (int i = 0; i < n; i++) this->many[length[i]]++;
		int left = 1, used = n - this->many[0];
		this->many[0] = 0;
		for (int l = 1; l < 16; l++) { left = left * 2 - this->many[size_t(l)]; if (left < 0) return false; }
		std::array<uint16_t, 16> at{};
		for (size_t l = 1; l < 15; l++) at[l + 1] = uint16_t(at[l] + this->many[l]);
		for (int i = 0; i < n; i++) if (length[i]) this->sign[at[length[i]]++] = uint16_t(i);
		return left == 0 || used <= 1;
	}
	int Read(Bits &in) const
	{
		if (in.count < 15) in.Fill();
		int code = 0, first = 0, index = 0;
		for (int l = 1; l < 16 && l <= in.count; l++) {
			code |= int(in.held >> (l - 1) & 1);
			const int n = this->many[size_t(l)];
			if (code - first < n) { in.held >>= l; in.count -= l; return this->sign[size_t(index + code - first)]; }
			index += n; first = (first + n) * 2; code *= 2;
		}
		return -1;
	}
};

/** Unpacks. @param take Gets each byte, and says false when it has enough. @return False: this is damaged. */
template <class Take> bool Unpack(Bits &in, Take &&take)
{
	const uint32_t kind = in.Get(8), more = in.Get(8);
	if (in.out || (kind & 15) != 8 || kind >> 4 > 7 || (kind * 256 + more) % 31 || (more & 32)) return false;
	static constexpr uint16_t LONG[] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
	static constexpr uint8_t LONG_MORE[] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
	static constexpr uint16_t BACK[] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
	static constexpr uint8_t BACK_MORE[] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
	std::vector<uint8_t> window(32768);
	uint64_t made = 0;
	auto put = [&](uint8_t b) { window[made++ & 32767] = b; return take(b); };
	auto signs = std::make_unique<Codes>(), backs = std::make_unique<Codes>();
	for (bool last = false; !last;) {
		last = in.Get(1);
		const uint32_t way = in.Get(2);
		if (in.out || way == 3) return false;
		if (way == 0) {
			in.Get(in.count & 7);
			const uint32_t n = in.Get(16), not_n = in.Get(16);
			if (in.out || (n ^ not_n) != 0xFFFF) return false;
			for (uint32_t i = 0; i < n; i++) { const uint8_t b = uint8_t(in.Get(8)); if (in.out) return false; if (!put(b)) return true; }
			continue;
		}
		std::array<uint8_t, 320> length{};
		int first = 288, second = 30;
		if (way == 1) { for (int i = 0; i < 288; i++) length[size_t(i)] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8; for (int i = 0; i < 30; i++) length[size_t(288 + i)] = 5; }
		else {
			first = int(in.Get(5)) + 257; second = int(in.Get(5)) + 1;
			const int n = int(in.Get(4)) + 4;
			if (in.out || first > 286 || second > 30) return false;
			static constexpr uint8_t ORDER[] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
			std::array<uint8_t, 19> small{};
			for (int i = 0; i < n; i++) small[ORDER[i]] = uint8_t(in.Get(3));
			if (in.out || !signs->Make(small.data(), 19)) return false;
			for (int i = 0; i < first + second;) {
				const int s = signs->Read(in);
				if (s < 0) return false;
				if (s < 16) { length[size_t(i++)] = uint8_t(s); continue; }
				if (s == 16 && !i) return false;
				const uint8_t again = s == 16 ? length[size_t(i - 1)] : 0;
				int times = s == 16 ? 3 + int(in.Get(2)) : s == 17 ? 3 + int(in.Get(3)) : 11 + int(in.Get(7));
				if (in.out || i + times > first + second) return false;
				while (times--) length[size_t(i++)] = again;
			}
			if (!length[256]) return false;
		}
		const bool fixed = way == 1;
		if (!signs->Make(length.data(), first)) return false;
		if (!backs->Make(length.data() + first, second) && !fixed) return false; // The fixed ones leave two codes free.
		for (;;) {
			const int s = signs->Read(in);
			if (s < 0 || s > 285) return false;
			if (s == 256) break;
			if (s < 256) { if (!put(uint8_t(s))) return true; continue; }
			const uint32_t many = LONG[s - 257] + in.Get(LONG_MORE[s - 257]);
			const int d = backs->Read(in);
			if (d < 0 || d > 29) return false;
			const uint32_t back = BACK[d] + in.Get(BACK_MORE[d]);
			if (in.out || back > made) return false;
			for (uint32_t i = 0; i < many; i++) if (!put(window[(made - back) & 32767])) return true;
		}
	}
	return true;
}

uint32_t Four(const uint8_t *p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }

uint32_t SumOf(const uint8_t *p, size_t n)
{
	static const auto TABLE = [] { std::array<uint32_t, 256> t{}; for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ c >> 1 : c >> 1; t[i] = c; } return t; }();
	uint32_t c = 0xFFFFFFFFu;
	for (size_t i = 0; i < n; i++) c = TABLE[(c ^ p[i]) & 255] ^ c >> 8;
	return ~c;
}

/** Of a picture with few greys each step is a small cliff on a gentle slope. Every point may move half a step, so that they become slopes again. */
void Smooth(std::vector<float> &at, int w, int h, float step)
{
	const std::vector<float> was = at;
	std::vector<float> next = at;
	for (int round = 0; round < 24; round++) {
		for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
			const size_t i = size_t(y) * size_t(w) + size_t(x);
			if (was[i] <= 0) continue; // Black stays black: it may be the sea.
			const float mean = (at[i] * 2 + at[y ? i - size_t(w) : i] + at[y + 1 < h ? i + size_t(w) : i] + at[x ? i - 1 : i] + at[x + 1 < w ? i + 1 : i]) / 6;
			next[i] = std::clamp(mean, was[i] - step / 2, was[i] + step / 2);
		}
		std::swap(at, next);
	}
}

const std::string HIGHEST = "RiverfoldHighest";
constexpr uint16_t SHORE = 656; // One percent of the greys is sea.
const char *const DAMAGED = "This picture is damaged, or not complete.";

} // namespace

std::string ReadHeights(const std::string &png, HeightPicture &out)
{
	const auto *all = reinterpret_cast<const uint8_t *>(png.data());
	static constexpr uint8_t SIGN[] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
	if (png.size() < 33 || !std::equal(std::begin(SIGN), std::end(SIGN), all)) return "This is not a PNG picture.";
	if (png.size() > PICTURE_BYTES) return "This picture is too large.";
	int wide = 0, high = 0, depth = 0, colour = 0;
	std::array<uint8_t, 256> palette{};
	int colours = 0, top_is = 0;
	Bits in;
	bool end = false;
	for (size_t at = 8; !end;) {
		if (png.size() - at < 12) return DAMAGED;
		const uint32_t n = Four(all + at);
		if (n > png.size() - at - 12) return DAMAGED;
		const uint8_t *name = all + at + 4, *data = name + 4;
		if (SumOf(name, size_t(n) + 4) != Four(data + n)) return DAMAGED;
		auto is = [&](const char *what) { return std::equal(name, name + 4, what); };
		if (at == 8) {
			if (!is("IHDR") || n != 13) return DAMAGED;
			const uint32_t w = Four(data), h = Four(data + 4);
			if (w < 16 || h < 16) return "This picture is too small. It needs at least 16 points on each side.";
			if (w > uint32_t(PICTURE_WIDEST) || h > uint32_t(PICTURE_WIDEST)) return "This picture is too large. It may have 8,192 points on each side.";
			wide = int(w); high = int(h); depth = data[8]; colour = data[9];
			const bool good = colour == 0 ? depth == 1 || depth == 2 || depth == 4 || depth == 8 || depth == 16 : colour == 3 ? depth == 1 || depth == 2 || depth == 4 || depth == 8 : (colour == 2 || colour == 4 || colour == 6) && (depth == 8 || depth == 16);
			if (!good || data[10] || data[11] || data[12] > 1) return DAMAGED;
			if (data[12]) return "This picture is interlaced. Save it again without that.";
		} else if (is("PLTE")) {
			if (colours || !in.pieces.empty() || n % 3 || n > 768 || !n) return DAMAGED;
			colours = int(n / 3);
			for (int i = 0; i < colours; i++) palette[size_t(i)] = uint8_t((data[i * 3] * 299 + data[i * 3 + 1] * 587 + data[i * 3 + 2] * 114 + 500) / 1000);
		} else if (is("tEXt") && n > HIGHEST.size() + 1 && n < HIGHEST.size() + 8 && std::equal(HIGHEST.begin(), HIGHEST.end(), data) && !data[HIGHEST.size()]) {
			/* Of LandPicture: how high it is. */
			for (uint32_t i = uint32_t(HIGHEST.size()) + 1; i < n; i++) top_is = data[i] >= '0' && data[i] <= '9' && top_is >= 0 ? top_is * 10 + (data[i] - '0') : -1;
		} else if (is("IDAT")) in.pieces.push_back({data, data + n});
		else if (is("IEND")) end = true;
		else if (!(name[0] & 32)) return DAMAGED; // Something that must be understood, and is not.
		at += size_t(n) + 12;
	}
	if (in.pieces.empty() || (colour == 3 && !colours)) return DAMAGED;

	/* What is kept: the mean of all points that fall together. */
	const int longest = std::max(wide, high);
	const int w = longest <= PICTURE_KEEPS ? wide : std::max(2, int(int64_t(wide) * PICTURE_KEEPS / longest)), h = longest <= PICTURE_KEEPS ? high : std::max(2, int(int64_t(high) * PICTURE_KEEPS / longest));
	std::vector<double> sum(size_t(w) * size_t(h));
	std::vector<uint32_t> many(sum.size());
	std::vector<int> column(static_cast<size_t>(wide));
	for (int x = 0; x < wide; x++) column[size_t(x)] = int(int64_t(x) * w / wide);

	const int parts = colour == 2 ? 3 : colour == 4 ? 2 : colour == 6 ? 4 : 1, bits = parts * depth;
	const size_t bytes = (size_t(wide) * size_t(bits) + 7) / 8, step = std::max<size_t>(1, size_t(bits) / 8);
	std::vector<uint8_t> row(bytes), above(bytes);
	size_t at = 0;
	int y = 0, filter = -1;
	bool wrong = false;
	auto done = [&] {
		const size_t line = size_t(int64_t(y) * h / high) * size_t(w);
		for (int x = 0; x < wide; x++) {
			double grey = 0;
			if (depth < 8) {
				const int v = row[size_t(x) * size_t(depth) / 8] >> (8 - depth - x * depth % 8) & ((1 << depth) - 1);
				if (colour == 3) { if (v >= colours) { wrong = true; return; } grey = palette[size_t(v)] * 257.0; } else grey = v * 65535.0 / ((1 << depth) - 1);
			} else {
				const uint8_t *p = &row[size_t(x) * step];
				auto one = [&](int i) { return depth == 16 ? double(p[i * 2] << 8 | p[i * 2 + 1]) : p[i] * 257.0; };
				if (colour == 3) { if (*p >= colours) { wrong = true; return; } grey = palette[*p] * 257.0; } else grey = parts < 3 ? one(0) : one(0) * .299 + one(1) * .587 + one(2) * .114;
			}
			const size_t to = line + size_t(column[size_t(x)]);
			sum[to] += grey; many[to]++;
		}
	};
	const bool good = Unpack(in, [&](uint8_t b) {
		if (filter < 0) { filter = b; if (b > 4) wrong = true; return !wrong; }
		const int left = at >= step ? row[at - step] : 0, up = above[at], corner = at >= step ? above[at - step] : 0;
		int add = 0;
		switch (filter) {
			case 1: add = left; break;
			case 2: add = up; break;
			case 3: add = (left + up) / 2; break;
			case 4: { const int p = left + up - corner, a = std::abs(p - left), c = std::abs(p - up), d = std::abs(p - corner); add = a <= c && a <= d ? left : c <= d ? up : corner; break; }
			default: break;
		}
		row[at++] = uint8_t(b + add);
		if (at < bytes) return true;
		done();
		std::swap(row, above);
		at = 0; filter = -1;
		return ++y < high && !wrong;
	});
	if (!good || wrong || y < high) return DAMAGED;

	std::vector<float> grey(sum.size());
	for (size_t i = 0; i < sum.size(); i++) grey[i] = float(sum[i] / std::max(1u, many[i]));
	const auto [low, top] = std::minmax_element(grey.begin(), grey.end());
	const float least = *low, most = *top;
	if (most - least < 1) return "This picture has only one grey, so there would be no hills.";
	/* A large black part: that is how most pictures show the sea. */
	size_t black = 0;
	for (float &v : grey) { v -= least; black += v <= 0; }
	const bool sea = black * 100 > grey.size();
	if (depth <= 8) Smooth(grey, w, h, colour == 3 || depth == 8 ? 257.f : 65535.f / float((1 << depth) - 1));
	const float now = *std::max_element(grey.begin(), grey.end());
	HeightPicture made = out;
	made.width = w; made.height = h;
	made.grey.resize(grey.size());
	for (size_t i = 0; i < grey.size(); i++) made.grey[i] = uint16_t(std::clamp(std::lround(std::max(0.f, grey[i]) / now * 65535), 0l, 65535l));
	made.sea_level = sea ? SHORE : 0;
	made.turns = 0;
	if (top_is >= 1 && top_is <= 9000) made.highest = top_is;
	out = std::move(made);
	return "";
}

std::string LandPicture(const World &w, const Parallel &parallel, int widest)
{
	const Vec2 half = w.land.Reach();
	const double longest = std::max(half.x, half.y);
	const int wide = std::max(16, int(std::lround(widest * half.x / longest))), high = std::max(16, int(std::lround(widest * half.y / longest)));
	std::vector<float> z(size_t(wide) * size_t(high));
	std::vector<float> tops(static_cast<size_t>(high), 1.f);
	/* The first row is the north, and the first point of it the west: see HeightPicture. */
	parallel(high, [&](int row) {
		const double y = half.y - (row + .5) * 2 * half.y / high;
		for (int col = 0; col < wide; col++) {
			const double x = half.x - (col + .5) * 2 * half.x / wide;
			const float at = float(w.land.Height(x, y));
			z[size_t(row) * size_t(wide) + size_t(col)] = at;
			tops[size_t(row)] = std::max(tops[size_t(row)], at);
		}
	});
	const float top = std::ceil(*std::max_element(tops.begin(), tops.end()));

	std::string out("\x89PNG\r\n\x1a\n", 8);
	auto four = [](std::string &s, uint32_t v) { for (int k = 24; k >= 0; k -= 8) s.push_back(char(v >> k)); };
	auto chunk = [&](const char *kind, const std::string &data) {
		four(out, uint32_t(data.size()));
		const std::string all = kind + data;
		out += all;
		four(out, SumOf(reinterpret_cast<const uint8_t *>(all.data()), all.size()));
	};
	std::string head;
	four(head, uint32_t(wide)); four(head, uint32_t(high));
	head += std::string("\x10\0\0\0\0", 5); // 16 bits, grey.
	chunk("IHDR", head);
	chunk("tEXt", HIGHEST + std::string(1, '\0') + std::to_string(int(top)));
	/* Not packed: two megabytes for a whole map. */
	std::string raw;
	raw.reserve(size_t(high) * (size_t(wide) * 2 + 1));
	for (int row = 0; row < high; row++) {
		raw.push_back('\0');
		for (int col = 0; col < wide; col++) {
			const float at = z[size_t(row) * size_t(wide) + size_t(col)];
			const uint32_t grey = at < 0 ? 0 : SHORE + uint32_t(std::lround(double(at) / top * (65535 - SHORE)));
			raw.push_back(char(grey >> 8)); raw.push_back(char(grey));
		}
	}
	std::string packed("\x78\x01", 2);
	uint32_t a = 1, b = 0;
	for (const char c : raw) { a = (a + uint8_t(c)) % 65521; b = (b + a) % 65521; }
	for (size_t at = 0; at < raw.size(); at += 65535) {
		const size_t n = std::min<size_t>(65535, raw.size() - at);
		packed.push_back(at + n == raw.size() ? 1 : 0);
		for (const uint32_t v : {uint32_t(n), ~uint32_t(n)}) { packed.push_back(char(v)); packed.push_back(char(v >> 8)); }
		packed.append(raw, at, n);
	}
	four(packed, b << 16 | a);
	chunk("IDAT", packed);
	chunk("IEND", "");
	return out;
}

std::string FileNameOf(const std::string &name)
{
	std::string out;
	for (const char c : name) if (uint8_t(c) >= 32 && uint8_t(c) != 127 && !std::strchr("<>:\"/\\|?*", c)) out.push_back(c);
	out = rv::ShortText(out, 60);
	while (!out.empty() && (out.back() == ' ' || out.back() == '.')) out.pop_back();
	while (!out.empty() && (out.front() == ' ' || out.front() == '.')) out.erase(0, 1);
	/* Names that Windows keeps for itself. */
	std::string big;
	for (const char c : out.substr(0, out.find('.'))) big.push_back(char(c >= 'a' && c <= 'z' ? c - 32 : c));
	while (!big.empty() && big.back() == ' ') big.pop_back();
	const bool taken = big == "CON" || big == "PRN" || big == "AUX" || big == "NUL" || (big.size() == 4 && (big.starts_with("COM") || big.starts_with("LPT")) && big[3] >= '0' && big[3] <= '9');
	return out.empty() ? "Land" : taken ? "Land " + out : out;
}

void UseHeights(MapChoices &map, HeightPicture picture)
{
	const double shape = double(picture.width) / picture.height;
	const int32_t longest = std::max(map.width, map.depth), shorter = std::max<int32_t>(2, longest >> std::clamp<int>(int(std::lround(std::abs(std::log2(shape)))), 0, 4));
	map.width = shape >= 1 ? longest : shorter;
	map.depth = shape >= 1 ? shorter : longest;
	map.empty = false;
	map.town_wishes.clear();
	map.picture = std::make_shared<const HeightPicture>(std::move(picture));
}

/** From a part of the picture to a part of the map, both from the left and from the top: as MapMaker::PictureLand does it, the other way round. */
static Vec2 TurnedBy(Vec2 p, int quarters)
{
	for (int t = 0; t < (quarters & 3); t++) p = {p.y, 1 - p.x};
	return p;
}

static void PutAt(TownWish &t, Vec2 part, const MapChoices &map) { t.x = int32_t(std::lround((0.5 - part.x) * 1000 * map.width)); t.y = int32_t(std::lround((0.5 - part.y) * 1000 * map.depth)); }

std::string UseTowns(MapChoices &map, std::string text)
{
	if (!map.picture) return "First choose a picture.";
	if (text.starts_with("\xEF\xBB\xBF")) text.erase(0, 3);
	if (text.size() > 1u << 20) return "This text is too long for a list of towns.";
	std::vector<TownWish> towns;
	int wrong = 0;
	if (!ReadTowns(text, towns, wrong)) return wrong > 2000 ? "A map can have 2,000 towns at most." : "Line " + std::to_string(wrong) + " cannot be read. Write for each town: name, percent from the left, percent from the top, people.";
	Vec2 size{100, 100};
	for (const TownWish &t : towns) if (t.name == "size") {
		if (t.x < 2 || t.y < 2) return "The size of the picture is too small.";
		size = {double(t.x), double(t.y)};
	}
	std::erase_if(towns, [](const TownWish &t) { return t.name == "size"; });
	if (towns.empty()) return "There are no towns in this text.";
	for (TownWish &t : towns) {
		if (!IsText(t.name)) return "The names must be saved as UTF-8.";
		if (t.x < 0 || t.y < 0 || t.x > size.x || t.y > size.y) return t.name + " lies outside the picture.";
		if (t.people < 20) return t.name + " needs at least 20 people.";
		PutAt(t, TurnedBy({t.x / size.x, t.y / size.y}, map.picture->turns), map);
	}
	map.town_wishes = std::move(towns);
	map.towns = Amount::None;
	return "";
}

void KeepTowns(MapChoices &map, const MapChoices &was)
{
	if (!map.picture || !was.picture) { map.town_wishes.clear(); return; }
	for (TownWish &t : map.town_wishes) PutAt(t, TurnedBy({0.5 - t.x / 1000.0 / was.width, 0.5 - t.y / 1000.0 / was.depth}, map.picture->turns - was.picture->turns), map);
}

} // namespace rvui
