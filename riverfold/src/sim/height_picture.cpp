/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */



/**
 * @file height_picture.cpp Pictures that show the height of the land.
 * The rules are those of src/heightmap.cpp in OpenTTD. The formats are read here, so that every computer gets the same map without other libraries.
 */

#include "height_picture.h"

#include "map_settings.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace rf {

/** As RGBToGreyscale(). */
static uint8_t Grey(uint32_t red, uint32_t green, uint32_t blue) { return static_cast<uint8_t>((red * 19595 + green * 38470 + blue * 7471) / 65536); }

using Palette = std::array<std::array<uint8_t, 3>, 256>;

/** Heights of the colours of a palette. Sixteen colours that are not grey are the levels in their order. */
static std::array<uint8_t, 256> PaletteHeights(const Palette &palette, size_t size)
{
	std::array<uint8_t, 256> heights{};
	bool grey = true;
	for (size_t i = 0; i < size; i++) {
		grey &= palette[i][0] == palette[i][1] && palette[i][0] == palette[i][2];
		heights[i] = Grey(palette[i][0], palette[i][1], palette[i][2]);
	}
	if (size == 16 && !grey) {
		for (size_t i = 0; i < size; i++) heights[i] = static_cast<uint8_t>(i * 16);
	}
	return heights;
}

static bool IsPossibleSize(uint32_t width, uint32_t height) { return width > 0 && height > 0 && width <= HeightPicture::LARGEST_SIDE && height <= HeightPicture::LARGEST_SIDE; }

/* ---- PNG. After RFC 1950, RFC 1951 and the PNG specification. ---- */

namespace {

/** Unpacks the "deflate" format. */
class Inflater {
public:
	Inflater(std::span<const uint8_t> data, size_t most) : data(data), most(most) {}

	/** @return False when the data is damaged. */
	bool Run(std::vector<uint8_t> &out)
	{
		bool last = false;
		while (!last) {
			last = this->Bits(1) != 0;
			bool good = false;
			switch (this->Bits(2)) {
				case 0: good = this->Stored(out); break;
				case 1: good = this->Fixed(out); break;
				case 2: good = this->Dynamic(out); break;
				default: break;
			}
			if (!good || this->failed) return false;
		}
		return true;
	}

private:
	/** Codes sorted by their length, as the canonical Huffman codes of RFC 1951. */
	struct Codes {
		std::array<uint16_t, 16> counts{};
		std::array<uint16_t, 288> symbols{};

		void Make(const uint8_t *lengths, size_t size)
		{
			this->counts.fill(0);
			for (size_t i = 0; i < size; i++) this->counts[lengths[i]]++;
			this->counts[0] = 0;
			std::array<uint16_t, 16> starts{};
			for (size_t i = 1; i < 16; i++) starts[i] = static_cast<uint16_t>(starts[i - 1] + this->counts[i - 1]);
			for (size_t i = 0; i < size; i++) {
				if (lengths[i] != 0) this->symbols[starts[lengths[i]]++] = static_cast<uint16_t>(i);
			}
		}
	};

	std::span<const uint8_t> data;
	size_t most; ///< More output than this is an error.
	size_t at = 0;
	uint32_t kept = 0, kept_bits = 0;
	bool failed = false;

	uint32_t Bits(uint32_t count)
	{
		while (this->kept_bits < count) {
			if (this->at >= this->data.size()) {
				this->failed = true;
				return 0;
			}
			this->kept |= static_cast<uint32_t>(this->data[this->at++]) << this->kept_bits;
			this->kept_bits += 8;
		}
		const uint32_t value = this->kept & ((1u << count) - 1);
		this->kept >>= count;
		this->kept_bits -= count;
		return value;
	}

	int Symbol(const Codes &codes)
	{
		int code = 0, first = 0, index = 0;
		for (size_t length = 1; length < 16; length++) {
			code |= static_cast<int>(this->Bits(1));
			if (this->failed) return -1;
			const int count = codes.counts[length];
			if (code - count < first) return codes.symbols[static_cast<size_t>(index + code - first)];
			index += count;
			first = (first + count) << 1;
			code <<= 1;
		}
		return -1;
	}

	bool Stored(std::vector<uint8_t> &out)
	{
		this->kept = this->kept_bits = 0;
		if (this->data.size() - this->at < 4) return false;
		const size_t size = this->data[this->at] | this->data[this->at + 1] << 8, check = this->data[this->at + 2] | this->data[this->at + 3] << 8;
		this->at += 4;
		if ((size ^ check) != 0xFFFF || this->data.size() - this->at < size || out.size() + size > this->most) return false;
		out.insert(out.end(), this->data.begin() + static_cast<ptrdiff_t>(this->at), this->data.begin() + static_cast<ptrdiff_t>(this->at + size));
		this->at += size;
		return true;
	}

	bool Fixed(std::vector<uint8_t> &out)
	{
		std::array<uint8_t, 288> lengths;
		for (size_t i = 0; i < lengths.size(); i++) lengths[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
		Codes symbols, distances;
		symbols.Make(lengths.data(), lengths.size());
		lengths.fill(5);
		distances.Make(lengths.data(), 30);
		return this->Unpack(out, symbols, distances);
	}

	bool Dynamic(std::vector<uint8_t> &out)
	{
		static constexpr uint8_t ORDER[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
		const size_t symbol_count = this->Bits(5) + 257, distance_count = this->Bits(5) + 1, length_count = this->Bits(4) + 4;
		if (symbol_count > 286 || distance_count > 30) return false;
		std::array<uint8_t, 320> lengths{};
		for (size_t i = 0; i < length_count; i++) lengths[ORDER[i]] = static_cast<uint8_t>(this->Bits(3));
		Codes codes;
		codes.Make(lengths.data(), 19);
		lengths.fill(0);
		for (size_t i = 0; i < symbol_count + distance_count;) {
			const int symbol = this->Symbol(codes);
			if (symbol < 0) return false;
			if (symbol < 16) {
				lengths[i++] = static_cast<uint8_t>(symbol);
				continue;
			}
			if (symbol == 16 && i == 0) return false;
			const uint8_t value = symbol == 16 ? lengths[i - 1] : uint8_t{0};
			const size_t times = symbol == 16 ? 3 + this->Bits(2) : symbol == 17 ? 3 + this->Bits(3) : 11 + this->Bits(7);
			if (i + times > symbol_count + distance_count) return false;
			std::fill_n(lengths.begin() + static_cast<ptrdiff_t>(i), times, value);
			i += times;
		}
		Codes symbols, distances;
		symbols.Make(lengths.data(), symbol_count);
		distances.Make(lengths.data() + symbol_count, distance_count);
		return this->Unpack(out, symbols, distances);
	}

	bool Unpack(std::vector<uint8_t> &out, const Codes &symbols, const Codes &distances)
	{
		static constexpr uint16_t LENGTHS[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
		static constexpr uint8_t LENGTH_BITS[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
		static constexpr uint16_t DISTANCES[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
		static constexpr uint8_t DISTANCE_BITS[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
		while (true) {
			int symbol = this->Symbol(symbols);
			if (symbol < 0) return false;
			if (symbol == 256) return true;
			if (symbol < 256) {
				if (out.size() >= this->most) return false;
				out.push_back(static_cast<uint8_t>(symbol));
				continue;
			}
			symbol -= 257;
			if (symbol >= 29) return false;
			const size_t length = LENGTHS[symbol] + this->Bits(LENGTH_BITS[symbol]);
			const int far = this->Symbol(distances);
			if (far < 0 || far >= 30) return false;
			const size_t distance = DISTANCES[far] + this->Bits(DISTANCE_BITS[far]);
			if (this->failed || distance > out.size() || out.size() + length > this->most) return false;
			for (size_t i = 0; i < length; i++) out.push_back(out[out.size() - distance]);
		}
	}
};

} // namespace

/** Undo the filter of one row. The row before it is empty for the first one. */
static bool Unfilter(uint8_t filter, uint8_t *row, const uint8_t *before, size_t size, size_t pixel)
{
	if (filter > 4) return false;
	for (size_t i = 0; i < size; i++) {
		const int left = i >= pixel ? row[i - pixel] : 0, up = before != nullptr ? before[i] : 0, corner = before != nullptr && i >= pixel ? before[i - pixel] : 0;
		int guess = 0;
		switch (filter) {
			case 1: guess = left; break;
			case 2: guess = up; break;
			case 3: guess = (left + up) / 2; break;
			case 4: {
				const int a = std::abs(up - corner), b = std::abs(left - corner), c = std::abs(left + up - 2 * corner);
				guess = a <= b && a <= c ? left : b <= c ? up : corner;
				break;
			}
			default: break;
		}
		row[i] = static_cast<uint8_t>(row[i] + guess);
	}
	return true;
}

static std::optional<HeightPicture> ReadPng(std::span<const uint8_t> file, std::string &error)
{
	auto number = [&file](size_t at) { return static_cast<uint32_t>(file[at]) << 24 | static_cast<uint32_t>(file[at + 1]) << 16 | static_cast<uint32_t>(file[at + 2]) << 8 | file[at + 3]; };
	HeightPicture picture;
	uint32_t depth = 0, colours = 0;
	bool interlaced = false;
	Palette palette{};
	size_t palette_size = 0;
	std::vector<uint8_t> packed;
	error = "This PNG file is damaged.";
	for (size_t at = 8; at + 12 <= file.size();) {
		const size_t size = number(at);
		if (size > file.size() - at - 12) return std::nullopt;
		const char *type = reinterpret_cast<const char *>(&file[at + 4]);
		const uint8_t *body = file.data() + at + 8;
		if (std::memcmp(type, "IHDR", 4) == 0) {
			if (size != 13) return std::nullopt;
			picture.width = number(at + 8);
			picture.height = number(at + 12);
			depth = body[8];
			colours = body[9];
			interlaced = body[12] == 1;
			if (body[10] != 0 || body[11] != 0 || body[12] > 1) return std::nullopt;
		} else if (std::memcmp(type, "PLTE", 4) == 0) {
			palette_size = std::min<size_t>(size / 3, 256);
			for (size_t i = 0; i < palette_size; i++) palette[i] = {body[i * 3], body[i * 3 + 1], body[i * 3 + 2]};
		} else if (std::memcmp(type, "IDAT", 4) == 0) {
			packed.insert(packed.end(), body, body + size);
		} else if (std::memcmp(type, "IEND", 4) == 0) {
			break;
		}
		at += size + 12;
	}
	const bool possible = (colours == 0 && (depth == 1 || depth == 2 || depth == 4 || depth == 8 || depth == 16)) || (colours == 3 && (depth == 1 || depth == 2 || depth == 4 || depth == 8))
		|| ((colours == 2 || colours == 4 || colours == 6) && (depth == 8 || depth == 16));
	if (!possible || (colours == 3 && palette_size == 0) || packed.size() < 6) return std::nullopt;
	if (!IsPossibleSize(picture.width, picture.height)) {
		error = "This picture is too large. Its sides may have up to 8192 pixels.";
		return std::nullopt;
	}
	if ((packed[0] & 15) != 8 || (packed[1] & 32) != 0) return std::nullopt;

	/* An interlaced picture is seven smaller pictures. */
	struct Pass { uint32_t x, z, step_x, step_z; };
	static constexpr Pass PASSES[7] = {{0, 0, 8, 8}, {4, 0, 8, 8}, {0, 4, 4, 8}, {2, 0, 4, 4}, {0, 2, 2, 4}, {1, 0, 2, 2}, {0, 1, 1, 2}};
	static constexpr Pass WHOLE[1] = {{0, 0, 1, 1}};
	const std::span<const Pass> passes = interlaced ? std::span<const Pass>(PASSES) : std::span<const Pass>(WHOLE);
	const size_t channels = colours == 2 ? 3 : colours == 4 ? 2 : colours == 6 ? 4 : 1;
	const size_t pixel_bits = channels * depth;
	auto side = [](uint32_t whole, uint32_t first, uint32_t step) -> size_t { return whole > first ? (whole - first + step - 1) / step : 0; };
	size_t expected = 0;
	for (const Pass &p : passes) {
		const size_t w = side(picture.width, p.x, p.step_x);
		if (w > 0) expected += side(picture.height, p.z, p.step_z) * ((w * pixel_bits + 7) / 8 + 1);
	}
	std::vector<uint8_t> raw;
	raw.reserve(expected);
	if (!Inflater(std::span<const uint8_t>(packed).subspan(2), expected).Run(raw) || raw.size() != expected) return std::nullopt;

	const std::array<uint8_t, 256> heights = PaletteHeights(palette, palette_size);
	picture.pixels.resize(static_cast<size_t>(picture.width) * picture.height);
	size_t at = 0;
	for (const Pass &p : passes) {
		const size_t w = side(picture.width, p.x, p.step_x), h = side(picture.height, p.z, p.step_z);
		if (w == 0) continue;
		const size_t row_size = (w * pixel_bits + 7) / 8;
		const uint8_t *before = nullptr;
		for (size_t z = 0; z < h; z++) {
			uint8_t *row = &raw[at + 1];
			if (!Unfilter(raw[at], row, before, row_size, std::max<size_t>(1, pixel_bits / 8))) return std::nullopt;
			before = row;
			at += row_size + 1;
			uint8_t *line = &picture.pixels[(p.z + z * p.step_z) * picture.width];
			for (size_t x = 0; x < w; x++) {
				uint8_t &pixel = line[p.x + x * p.step_x];
				if (depth < 8) {
					const uint32_t most = (1u << depth) - 1;
					const uint32_t value = row[x * depth / 8] >> (8 - depth - x * depth % 8) & most;
					pixel = colours == 3 ? heights[value] : static_cast<uint8_t>(value * 255 / most);
				} else {
					/* The first byte of 16 bits is the important one. */
					const uint8_t *c = row + x * pixel_bits / 8;
					const size_t next = depth / 8;
					pixel = colours == 3 ? heights[*c] : channels >= 3 ? Grey(c[0], c[next], c[2 * next]) : *c;
				}
			}
		}
	}
	error.clear();
	return picture;
}

/* ---- BMP. After src/bmp.cpp. ---- */

static std::optional<HeightPicture> ReadBmp(std::span<const uint8_t> file, std::string &error)
{
	error = "This BMP file is damaged, or of a kind that cannot be read.";
	auto number = [&file](size_t at, int bytes = 4) {
		uint32_t value = 0;
		for (int i = 0; i < bytes; i++) value |= static_cast<uint32_t>(file[at + static_cast<size_t>(i)]) << (8 * i);
		return value;
	};
	if (file.size() < 26) return std::nullopt;
	const size_t start = number(10), header = number(14);
	const bool old = header == 12;
	if (!old && (header < 40 || file.size() < 54)) return std::nullopt;
	HeightPicture picture;
	picture.width = old ? number(18, 2) : number(18);
	picture.height = old ? number(20, 2) : number(22);
	const bool from_top = !old && picture.height > 0x7FFFFFFF;
	if (from_top) picture.height = 0 - picture.height;
	const uint32_t bits = number(old ? 24 : 28, 2), packing = old ? 0 : number(30);
	if (bits != 1 && bits != 4 && bits != 8 && bits != 24 && bits != 32) return std::nullopt;
	if (packing != 0 && !(packing == 1 && bits == 8) && !(packing == 2 && bits == 4) && !(packing == 3 && bits == 32)) return std::nullopt;
	if (!IsPossibleSize(picture.width, picture.height)) {
		error = "This picture is too large. Its sides may have up to 8192 pixels.";
		return std::nullopt;
	}
	std::array<uint8_t, 256> heights{};
	if (bits <= 8) {
		size_t size = old ? 0 : number(46);
		if (size == 0 || size > (size_t{1} << bits)) size = size_t{1} << bits;
		const size_t entry = old ? 3 : 4, first = 14 + header;
		if (first > file.size() || file.size() - first < size * entry) return std::nullopt;
		Palette palette{};
		for (size_t i = 0; i < size; i++) palette[i] = {file[first + i * entry + 2], file[first + i * entry + 1], file[first + i * entry]};
		heights = PaletteHeights(palette, size);
		if (size == 2) heights = {0, 16};
	}
	if (start > file.size()) return std::nullopt;
	picture.pixels.assign(static_cast<size_t>(picture.width) * picture.height, 0);
	auto put = [&](size_t x, size_t z, uint8_t value) {
		if (x < picture.width && z < picture.height) picture.pixels[(from_top ? z : picture.height - 1 - z) * picture.width + x] = value;
	};
	if (packing == 1 || packing == 2) {
		/* Runs of the same colour, or of the same two. */
		size_t at = start, x = 0, z = 0;
		while (at + 2 <= file.size() && z < picture.height) {
			const size_t count = file[at], value = file[at + 1];
			at += 2;
			auto colour = [&](size_t i, size_t two) { return heights[bits == 8 ? two : i % 2 == 0 ? two >> 4 : two & 15]; };
			if (count > 0) {
				for (size_t i = 0; i < count; i++) put(x++, z, colour(i, value));
			} else if (value == 0) {
				x = 0;
				z++;
			} else if (value == 1) {
				break;
			} else if (value == 2) {
				if (at + 2 > file.size()) return std::nullopt;
				x += file[at];
				z += file[at + 1];
				at += 2;
			} else {
				const size_t bytes = bits == 8 ? value : (value + 1) / 2;
				if (file.size() - at < bytes) return std::nullopt;
				for (size_t i = 0; i < value; i++) put(x++, z, colour(i, file[at + (bits == 8 ? i : i / 2)]));
				at += bytes + bytes % 2;
			}
		}
	} else {
		const size_t row_size = (static_cast<size_t>(picture.width) * bits + 31) / 32 * 4;
		if (file.size() - start < row_size * picture.height) return std::nullopt;
		for (size_t z = 0; z < picture.height; z++) {
			const uint8_t *row = file.data() + start + z * row_size;
			for (size_t x = 0; x < picture.width; x++) {
				if (bits <= 8) {
					put(x, z, heights[row[x * bits / 8] >> (8 - bits - x * bits % 8) & ((1u << bits) - 1)]);
				} else {
					const uint8_t *c = row + x * bits / 8;
					put(x, z, Grey(c[2], c[1], c[0]));
				}
			}
		}
	}
	error.clear();
	return picture;
}

std::optional<HeightPicture> ReadHeightPicture(std::span<const uint8_t> file, std::string &error)
{
	static constexpr uint8_t PNG[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
	if (file.size() > 8 && std::memcmp(file.data(), PNG, 8) == 0) return ReadPng(file, error);
	if (file.size() > 2 && file[0] == 'B' && file[1] == 'M') return ReadBmp(file, error);
	error = "Only PNG and BMP pictures can become a map.";
	return std::nullopt;
}

/* ---- On the map. After GreyscaleToMapHeights(). ---- */

void UsePicture(MapSettings &settings, MapSize size, const HeightPicture &picture, int turns)
{
	const int points_x = size.width * MapSettings::PICTURE_POINTS + 1, points_z = size.height * MapSettings::PICTURE_POINTS + 1;
	turns = (turns % 4 + 4) % 4;
	const bool aside = turns % 2 != 0;
	const double wide = picture.width, high = picture.height;
	/* Pixels between two points of the map, so that the whole picture fits. */
	const double step = std::max((aside ? high : wide) / points_x, (aside ? wide : high) / points_z);
	const int samples = std::clamp(static_cast<int>(std::ceil(step)), 1, 8);
	auto pixel = [&](int x, int z) { return picture.pixels[static_cast<size_t>(std::clamp(z, 0, static_cast<int>(picture.height) - 1)) * picture.width + static_cast<size_t>(std::clamp(x, 0, static_cast<int>(picture.width) - 1))]; };
	settings.picture.assign(static_cast<size_t>(points_x) * static_cast<size_t>(points_z), 0);
	for (int z = 0; z < points_z; z++) {
		for (int x = 0; x < points_x; x++) {
			double land = 0, height = 0;
			for (int i = 0; i < samples * samples; i++) {
				/* From the middle of the map to the middle of the picture. In the picture, down is south. */
				const double east = (x + 0.5 + (i % samples + 0.5) / samples - 0.5 - points_x * 0.5) * step;
				const double south = (points_z * 0.5 - z - 0.5 + (i / samples + 0.5) / samples - 0.5) * step;
				double px = east, pz = south;
				if (turns == 1) {
					px = south;
					pz = -east;
				} else if (turns == 2) {
					px = -east;
					pz = -south;
				} else if (turns == 3) {
					px = -south;
					pz = east;
				}
				px += wide * 0.5;
				pz += high * 0.5;
				if (px < 0 || pz < 0 || px > wide || pz > high) continue;
				const double fx = std::floor(px - 0.5), fz = std::floor(pz - 0.5), tx = px - 0.5 - fx, tz = pz - 0.5 - fz;
				for (int k = 0; k < 4; k++) {
					const uint8_t value = pixel(static_cast<int>(fx) + k % 2, static_cast<int>(fz) + k / 2);
					if (value == 0) continue;
					const double part = (k % 2 != 0 ? tx : 1 - tx) * (k / 2 != 0 ? tz : 1 - tz);
					land += part;
					height += part * value;
				}
			}
			/* Where more than half is land, it is land. */
			if (land * 2 <= samples * samples) continue;
			settings.picture[static_cast<size_t>(z) * static_cast<size_t>(points_x) + static_cast<size_t>(x)] = static_cast<uint16_t>(std::clamp(height / land * 257, 1.0, 65535.0));
		}
	}
}

} // namespace rf
