// Riverfold: models and sounds of add-ons. See own.h.
#include "rvui/own.h"
#include "rv/addon_files.h"
#include "rv/sound.h"
#include "rv/station.h"
#include "rv/safe.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstring>
#include <map>

namespace rvui {

using namespace rv;
using Bytes = std::span<const uint8_t>;

static uint32_t U16(Bytes b, size_t at) { return uint32_t(b[at]) | uint32_t(b[at + 1]) << 8; }
static uint32_t U32(Bytes b, size_t at) { return U16(b, at) | U16(b, at + 2) << 16; }
static bool Is(Bytes b, size_t at, std::string_view word) { return at <= b.size() && b.size() - at >= word.size() && std::memcmp(b.data() + at, word.data(), word.size()) == 0; }

/* ---------------------------------------------------------------- The words of a model */

namespace {

/** JSON, only read. It stops when there is too much of it, or when it goes too deep. */
struct Word {
	enum class Type : uint8_t { None, Yes, No, Number, Text, List, Map } type = Type::None;
	double number = 0;
	std::string text;
	std::vector<Word> list;                  ///< Of a map: the values.
	std::vector<std::string> names;          ///< Of a map.
	static const Word &Nothing() { static const Word none; return none; }
	const Word &operator[](std::string_view name) const { for (size_t i = 0; i < this->names.size(); i++) if (this->names[i] == name) return this->list[i]; return Nothing(); }
	const Word &At(size_t i) const { return this->type == Type::List && i < this->list.size() ? this->list[i] : Nothing(); }
	size_t Count() const { return this->type == Type::List ? this->list.size() : 0; }
	bool Has() const { return this->type != Type::None; }
	double Number(double otherwise) const { return this->type == Type::Number ? this->number : otherwise; }
	/** A whole number from 0 on. -1: it is none. */
	int64_t Whole() const { return this->type == Type::Number && this->number >= 0 && this->number <= 4e9 && this->number == std::floor(this->number) ? int64_t(this->number) : -1; }
	int64_t Whole(int64_t otherwise) const { return this->Has() ? this->Whole() : otherwise; }
};

class Reader {
public:
	explicit Reader(std::string_view s) : s(s) {}
	bool Read(Word &out) { if (!this->One(out, 0)) return false; this->Blank(); return this->at == this->s.size(); }
private:
	static constexpr int MOST = 200000, DEEP = 32;
	std::string_view s;
	size_t at = 0;
	int count = 0;
	void Blank() { while (this->at < this->s.size() && (this->s[this->at] == ' ' || this->s[this->at] == '\n' || this->s[this->at] == '\r' || this->s[this->at] == '\t')) this->at++; }
	bool Take(char c) { this->Blank(); if (this->at >= this->s.size() || this->s[this->at] != c) return false; this->at++; return true; }
	bool Take(std::string_view word) { if (this->at > this->s.size() || !this->s.substr(this->at).starts_with(word)) return false; this->at += word.size(); return true; } // throws: no, because it looks first.
	bool Text(std::string &out)
	{
		if (!this->Take('"')) return false;
		while (this->at < this->s.size()) {
			const char c = this->s[this->at++];
			if (c == '"') return true;
			if (uint8_t(c) < 32) return false;
			if (c != '\\') { out += c; continue; }
			if (this->at >= this->s.size()) return false;
			const char e = this->s[this->at++];
			if (e == 'u') { if (this->s.size() - this->at < 4) return false; this->at += 4; out += '?'; } // Names are only compared with ours, which have none of these.
			else out += e == 'n' || e == 'r' || e == 't' || e == 'b' || e == 'f' ? ' ' : e;
		}
		return false;
	}
	bool One(Word &out, int deep)
	{
		this->Blank();
		if (deep > DEEP || ++this->count > MOST || this->at >= this->s.size()) return false;
		const char c = this->s[this->at];
		if (c == '"') { out.type = Word::Type::Text; return this->Text(out.text); }
		if (c == '{' || c == '[') {
			const bool map = c == '{';
			const char end = map ? '}' : ']';
			out.type = map ? Word::Type::Map : Word::Type::List;
			this->at++;
			if (this->Take(end)) return true;
			do {
				if (map) { std::string name; if (!this->Text(name) || !this->Take(':')) return false; out.names.push_back(std::move(name)); }
				out.list.emplace_back();
				if (!this->One(out.list.back(), deep + 1)) return false;
			} while (this->Take(','));
			return this->Take(end);
		}
		if (this->Take("true")) { out.type = Word::Type::Yes; return true; }
		if (this->Take("false")) { out.type = Word::Type::No; return true; }
		if (this->Take("null")) return true;
		if (c != '-' && (c < '0' || c > '9')) return false; // Else "nan" and "inf" would be numbers.
		const char *from = this->s.data() + this->at, *end = this->s.data() + this->s.size();
		const auto [stop, error] = std::from_chars(from, end, out.number);
		if (error != std::errc() || !std::isfinite(out.number)) return false;
		out.type = Word::Type::Number;
		this->at += size_t(stop - from);
		return true;
	}
};

/** Three rows of four: how a node stands in the model. */
struct Stand {
	double m[3][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};
	Stand operator*(const Stand &o) const
	{
		Stand r;
		for (int i = 0; i < 3; i++) for (int j = 0; j < 4; j++) r.m[i][j] = this->m[i][0] * o.m[0][j] + this->m[i][1] * o.m[1][j] + this->m[i][2] * o.m[2][j] + (j == 3 ? this->m[i][3] : 0);
		return r;
	}
	double Turned() const { return this->m[0][0] * (this->m[1][1] * this->m[2][2] - this->m[1][2] * this->m[2][1]) - this->m[0][1] * (this->m[1][0] * this->m[2][2] - this->m[1][2] * this->m[2][0]) + this->m[0][2] * (this->m[1][0] * this->m[2][1] - this->m[1][1] * this->m[2][0]); }
	bool Sound() const { for (const auto &row : this->m) for (double v : row) if (!std::isfinite(v) || std::fabs(v) > 1e6) return false; return true; }
};

struct ModelReader {
	Bytes file, bin;
	Word doc;
	OwnModel &out;
	std::string why;
	int nodes = 0;
	uint64_t work = 0;                           ///< Points that were read. The same ones can be asked for again and again.
	std::vector<int> pictures;                   ///< For each picture of the file: its number in the model, -1 not looked at, -2 none.
	bool wheels = false;                         ///< Look for them.
	std::vector<OwnPart> *wheel = nullptr;       ///< The one that is being read.

	bool No(const char *text) { if (this->why.empty()) this->why = text; return false; }

	bool View(int64_t number, Bytes &part, int64_t &stride)
	{
		const Word &v = this->doc["bufferViews"].At(size_t(number));
		const int64_t from = v["byteOffset"].Whole(0), size = v["byteLength"].Whole();
		if (number < 0 || !v.Has() || v["buffer"].Whole() != 0 || from < 0 || size < 0 || uint64_t(from) > this->bin.size() || uint64_t(size) > this->bin.size() - uint64_t(from)) return this->No("Its numbers point outside the file.");
		stride = v["byteStride"].Whole(0);
		if (stride < 0 || stride > 252) return this->No("Its numbers point outside the file.");
		part = this->bin.subspan(size_t(from), size_t(size));
		return true;
	}
	/** Reads `want` numbers for each point, as far as the file has them. Whole numbers that stand for parts of one become so. */
	bool Numbers(int64_t number, int want, int least, std::vector<float> &to, size_t &count, bool corners = false)
	{
		const Word &a = this->doc["accessors"].At(size_t(number));
		if (number < 0 || !a.Has() || a["sparse"].Has() || !a["bufferView"].Has()) return this->No("Its points are written in a way that the game cannot read.");
		const std::string &shape = a["type"].text;
		const int has = shape == "SCALAR" ? 1 : shape == "VEC2" ? 2 : shape == "VEC3" ? 3 : shape == "VEC4" ? 4 : 0;
		const int64_t type = a["componentType"].Whole(), n = a["count"].Whole(), from = a["byteOffset"].Whole(0);
		const int size = type == 5120 || type == 5121 ? 1 : type == 5122 || type == 5123 ? 2 : type == 5125 || type == 5126 ? 4 : 0;
		if (has < least || size == 0 || (corners && (type != 5121 && type != 5123 && type != 5125)) || (!corners && type == 5125)) return this->No("Its points are written in a way that the game cannot read.");
		if (n <= 0 || n > int64_t(MOST_TRIANGLES) * 3) return this->No("It has too many triangles, or none.");
		Bytes part;
		int64_t stride = 0;
		if (!this->View(a["bufferView"].Whole(), part, stride)) return false;
		const uint64_t each = uint64_t(has) * uint64_t(size);
		if (stride == 0) stride = int64_t(each);
		if (from < 0 || uint64_t(stride) < each || uint64_t(from) + uint64_t(stride) * uint64_t(n - 1) + each > part.size()) return this->No("Its numbers point outside the file.");
		if (this->work += uint64_t(n); this->work > 4000000) return this->No("Its parts hang together in a way that the game cannot read.");
		count = size_t(n);
		to.assign(count * size_t(want), 1.f);
		const bool whole = a["normalized"].type != Word::Type::Yes;
		for (size_t i = 0; i < count; i++) for (int k = 0; k < std::min(has, want); k++) {
			const size_t at = size_t(from) + size_t(stride) * i + size_t(k) * size_t(size);
			float v = 0;
			switch (type) {
				case 5120: v = float(int8_t(part[at])); if (!whole) v = std::max(v / 127.f, -1.f); break;
				case 5121: v = float(part[at]); if (!whole) v /= 255.f; break;
				case 5122: v = float(int16_t(U16(part, at))); if (!whole) v = std::max(v / 32767.f, -1.f); break;
				case 5123: v = float(U16(part, at)); if (!whole) v /= 65535.f; break;
				default: { const uint32_t bits = U32(part, at); std::memcpy(&v, &bits, 4); }
			}
			if (!std::isfinite(v)) return this->No("Some of its points are nowhere.");
			to[i * size_t(want) + size_t(k)] = v;
		}
		return true;
	}
	/** The corners of the triangles. Each must be one of the points. */
	bool Corners(int64_t number, size_t points, std::vector<uint32_t> &to)
	{
		const Word &a = this->doc["accessors"].At(size_t(number));
		const int64_t type = a["componentType"].Whole(), n = a["count"].Whole(), from = a["byteOffset"].Whole(0);
		const int size = type == 5121 ? 1 : type == 5123 ? 2 : type == 5125 ? 4 : 0;
		if (number < 0 || !a.Has() || a["sparse"].Has() || a["type"].text != "SCALAR" || size == 0) return this->No("Its points are written in a way that the game cannot read.");
		if (n <= 0 || n > int64_t(MOST_TRIANGLES) * 3) return this->No("It has too many triangles, or none.");
		Bytes part;
		int64_t stride = 0;
		if (!this->View(a["bufferView"].Whole(), part, stride)) return false;
		if (stride == 0) stride = size;
		if (from < 0 || stride < size || uint64_t(from) + uint64_t(stride) * uint64_t(n - 1) + uint64_t(size) > part.size()) return this->No("Its numbers point outside the file.");
		to.resize(size_t(n));
		for (size_t i = 0; i < to.size(); i++) {
			const size_t at = size_t(from) + size_t(stride) * i;
			to[i] = size == 1 ? part[at] : size == 2 ? U16(part, at) : U32(part, at);
			if (to[i] >= points) return this->No("Its triangles have corners that do not exist.");
		}
		return true;
	}
	/** The number of a picture in the model, or -1 when it cannot be used. */
	bool Picture(int64_t texture, int &to)
	{
		to = -1;
		const int64_t image = this->doc["textures"].At(size_t(texture))["source"].Whole();
		const Word &w = this->doc["images"].At(size_t(image));
		if (texture < 0 || image < 0 || !w.Has()) return this->No("A picture on it cannot be read.");
		this->pictures.resize(this->doc["images"].Count(), -1);
		int &known = this->pictures[size_t(image)];
		if (known >= 0) { to = known; return true; }
		Bytes part;
		int64_t stride = 0;
		if (!this->View(w["bufferView"].Whole(), part, stride)) return false;
		OwnModel::Picture p;
		if (!PictureSize(part, p.wide, p.high)) return this->No("A picture on it cannot be read.");
		if (p.wide > MOST_PICTURE || p.high > MOST_PICTURE) return this->No("A picture on it has more than 2048 points on a side.");
		if (this->out.pictures.size() >= 4) return this->No("It has more than four pictures.");
		p.bytes.assign(part.begin(), part.end());
		to = known = int(this->out.pictures.size());
		this->out.pictures.push_back(std::move(p));
		return true;
	}
	static std::string Small(std::string s) { for (char &c : s) if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a'); return s; }

	bool Piece(const Word &primitive, const Stand &stand)
	{
		if (primitive["mode"].Whole(4) != 4) return this->No("It must be made of triangles only.");
		if (primitive["targets"].Count()) return this->No("It changes its shape, which the game cannot show.");
		const Word &has = primitive["attributes"];
		const Word &paint = primitive["material"].Has() ? this->doc["materials"].At(size_t(std::max<int64_t>(primitive["material"].Whole(), 0))) : Word::Nothing();
		const Word &base = paint["pbrMetallicRoughness"], &cover = base["baseColorTexture"];
		std::vector<float> places, normals, colours, uvs;
		std::vector<uint32_t> corners;
		size_t points = 0, others = 0;
		if (!this->Numbers(has["POSITION"].Whole(), 3, 3, places, points)) return false;
		if (has["NORMAL"].Has() && (!this->Numbers(has["NORMAL"].Whole(), 3, 3, normals, others) || others != points)) return this->No("Its lists of points do not have the same length.");
		if (has["COLOR_0"].Has() && (!this->Numbers(has["COLOR_0"].Whole(), 4, 3, colours, others) || others != points)) return this->No("Its lists of points do not have the same length.");
		int picture = -1;
		if (cover.Has()) {
			if (!this->Picture(cover["index"].Whole(), picture)) return false;
			const int64_t set = cover["texCoord"].Whole(0);
			if (set < 0 || set > 3) return this->No("A picture on it cannot be read.");
			if (!this->Numbers(has["TEXCOORD_" + std::to_string(set)].Whole(), 2, 2, uvs, others) || others != points) return this->No("Its lists of points do not have the same length.");
		}
		if (primitive["indices"].Has()) { if (!this->Corners(primitive["indices"].Whole(), points, corners)) return false; }
		else { corners.resize(points); for (size_t i = 0; i < points; i++) corners[i] = uint32_t(i); }
		if (corners.size() % 3) return this->No("It must be made of triangles only.");
		const bool both = paint["doubleSided"].type == Word::Type::Yes;
		const size_t more = corners.size() / 3 * (both ? 2 : 1);
		if (more > size_t(MOST_TRIANGLES - this->out.triangles)) return this->No("It has more than 40,000 triangles.");

		/* What the names of the materials mean: see Docs/own-looks.md. */
		const std::string name = Small(paint["name"].text);
		OwnPart::Point like{};
		const Word &factor = base["baseColorFactor"], &shine = paint["emissiveFactor"];
		for (int k = 0; k < 3; k++) like.rgb[k] = float(std::clamp(factor.At(size_t(k)).Number(1), 0.0, 1.0));
		like.rough = float(std::clamp(base["roughnessFactor"].Number(1), 0.05, 1.0));
		like.grain = base["metallicRoughnessTexture"].Has() || !base.Has() ? 0.f : float(std::clamp(base["metallicFactor"].Number(1), 0.0, 1.0));
		const bool glows = shine.At(0).Number(0) + shine.At(1).Number(0) + shine.At(2).Number(0) > 0.05;
		like.kind = name.starts_with("company second") ? 2.f : name.starts_with("company") ? 1.f : name.starts_with("window") ? -2.f : name.starts_with("lamp") || glows ? -1.f : 0.f;

		std::vector<OwnPart> &all = this->wheel ? *this->wheel : this->out.parts;
		size_t number = 0;
		while (number < all.size() && all[number].picture != picture) number++;
		if (number == all.size()) { all.emplace_back(); all.back().picture = picture; }
		OwnPart &part = all[number];
		/* A model looks along +z with y up and x at its left. The game looks along +x with z up and y at its right. */
		auto turn = [](const double (&v)[3], float (&to)[3]) { to[0] = float(v[2]); to[1] = float(-v[0]); to[2] = float(v[1]); };
		const double sign = stand.Turned() < 0 ? -1 : 1;
		/* Normals stand square to a surface that was stretched, too. */
		double flat[3][3];
		for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { const int a = (i + 1) % 3, b = (i + 2) % 3, c = (j + 1) % 3, d = (j + 2) % 3; flat[i][j] = (stand.m[a][c] * stand.m[b][d] - stand.m[a][d] * stand.m[b][c]) * sign; }
		auto make = [&](uint32_t i) {
			OwnPart::Point p = like;
			double v[3], n[3] = {0, 0, 0};
			for (int r = 0; r < 3; r++) v[r] = stand.m[r][0] * places[i * 3] + stand.m[r][1] * places[i * 3 + 1] + stand.m[r][2] * places[i * 3 + 2] + stand.m[r][3];
			turn(v, p.p);
			if (!normals.empty()) for (int r = 0; r < 3; r++) n[r] = flat[r][0] * normals[i * 3] + flat[r][1] * normals[i * 3 + 1] + flat[r][2] * normals[i * 3 + 2];
			const double l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
			for (double &x : n) x = l > 1e-9 ? x / l : 0;
			turn(n, p.n);
			if (!colours.empty()) for (int k = 0; k < 3; k++) p.rgb[k] *= std::clamp(colours[i * 4 + size_t(k)], 0.f, 1.f);
			if (!uvs.empty()) for (int k = 0; k < 2; k++) p.uv[k] = std::clamp(uvs[i * 2 + size_t(k)], -1000.f, 1000.f);
			return p;
		};
		std::vector<uint32_t> placed(normals.empty() ? 0 : points, UINT32_MAX), behind = both ? placed : std::vector<uint32_t>();
		for (size_t t = 0; t + 2 < corners.size(); t += 3) {
			/* The change of hands turns the triangles over, and a mirrored node does it again. */
			uint32_t three[3] = {corners[t], corners[t + 2], corners[t + 1]};
			if (sign < 0) std::swap(three[1], three[2]);
			for (int side = 0; side < (both ? 2 : 1); side++) {
				if (side) std::swap(three[1], three[2]);
				if (!normals.empty()) {
					std::vector<uint32_t> &known = side ? behind : placed;
					for (const uint32_t i : three) {
						if (known[i] == UINT32_MAX) { known[i] = uint32_t(part.points.size()); part.points.push_back(make(i)); if (side) for (float &x : part.points.back().n) x = -x; }
						part.corners.push_back(known[i]);
					}
					continue;
				}
				OwnPart::Point p[3] = {make(three[0]), make(three[1]), make(three[2])};
				double a[3], b[3];
				for (int k = 0; k < 3; k++) { a[k] = double(p[1].p[k]) - p[0].p[k]; b[k] = double(p[2].p[k]) - p[0].p[k]; }
				double n[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
				const double l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
				for (int k = 0; k < 3; k++) for (OwnPart::Point &q : p) q.n[k] = l > 1e-12 ? float(n[k] / l) : k == 2 ? 1.f : 0.f;
				for (const OwnPart::Point &q : p) { part.corners.push_back(uint32_t(part.points.size())); part.points.push_back(q); }
			}
		}
		this->out.triangles += int(more);
		return true;
	}
	/** "Wheel", "wheel.003" or "Wheel left", but not "Wheelhouse". */
	static bool IsWheel(const std::string &name) { const std::string s = Small(name); return s.starts_with("wheel") && (s.size() == 5 || s[5] < 'a' || s[5] > 'z'); }
	/** A wheel that was read gets its own middle. What is not round, or too much, joins the rest and stands still. */
	void Place(std::vector<OwnPart> &&made)
	{
		float low[3] = {1e30f, 1e30f, 1e30f}, high[3] = {-1e30f, -1e30f, -1e30f};
		for (const OwnPart &p : made) for (const OwnPart::Point &q : p.points) for (int k = 0; k < 3; k++) { low[k] = std::min(low[k], q.p[k]); high[k] = std::max(high[k], q.p[k]); }
		const float along = high[0] - low[0], tall = high[2] - low[2];
		OwnModel::Wheel w;
		for (int k = 0; k < 3; k++) w.at[k] = (low[k] + high[k]) / 2;
		w.round = std::max(along, tall) / 2;
		const bool round = w.round > 0.05f && w.round < 5 && std::min(along, tall) > 0.8f * 2 * w.round;
		if (round && this->out.wheels.size() < MOST_WHEELS) {
			std::vector<OwnPart> own = made;
			for (OwnPart &p : own) for (OwnPart::Point &q : p.points) for (int k = 0; k < 3; k++) q.p[k] -= w.at[k];
			auto same = [&](const std::vector<OwnPart> &o) {
				return std::equal(o.begin(), o.end(), own.begin(), own.end(), [](const OwnPart &a, const OwnPart &b) {
					return a.picture == b.picture && a.corners == b.corners && std::equal(a.points.begin(), a.points.end(), b.points.begin(), b.points.end(), [](const OwnPart::Point &p, const OwnPart::Point &q) {
						const float *x = p.p, *y = q.p;
						for (size_t i = 0; i < sizeof(OwnPart::Point) / 4; i++) if (!(std::fabs(x[i] - y[i]) < 1e-3f)) return false;
						return true;
					});
				});
			};
			std::vector<std::vector<OwnPart>> &all = this->out.turning;
			w.shape = int(std::find_if(all.begin(), all.end(), same) - all.begin());
			if (size_t(w.shape) == all.size() && all.size() < MOST_TURNING) all.push_back(std::move(own));
			if (size_t(w.shape) < all.size()) { this->out.wheels.push_back(w); return; }
		}
		for (OwnPart &p : made) {
			const auto at = std::find_if(this->out.parts.begin(), this->out.parts.end(), [&](const OwnPart &o) { return o.picture == p.picture; });
			if (at == this->out.parts.end()) { this->out.parts.push_back(std::move(p)); continue; }
			OwnPart &to = *at;
			const uint32_t first = uint32_t(to.points.size());
			to.points.insert(to.points.end(), p.points.begin(), p.points.end());
			for (const uint32_t i : p.corners) to.corners.push_back(first + i);
		}
	}
	bool Node(int64_t number, const Stand &under, int deep)
	{
		if (!this->wheels || this->wheel || !IsWheel(this->doc["nodes"].At(size_t(number))["name"].text)) return this->Branch(number, under, deep);
		std::vector<OwnPart> made;
		this->wheel = &made;
		const bool ok = this->Branch(number, under, deep);
		this->wheel = nullptr;
		if (ok && !made.empty()) this->Place(std::move(made));
		return ok;
	}
	bool Branch(int64_t number, const Stand &under, int deep)
	{
		const Word &n = this->doc["nodes"].At(size_t(number));
		if (number < 0 || !n.Has() || deep > 32 || ++this->nodes > 4000) return this->No("Its parts hang together in a way that the game cannot read.");
		if (n["skin"].Has()) return this->No("It has bones, which the game cannot show.");
		Stand own;
		if (n["matrix"].Count() == 16) { for (int c = 0; c < 4; c++) for (int r = 0; r < 3; r++) own.m[r][c] = n["matrix"].At(size_t(c * 4 + r)).Number(0); }
		else {
			double q[4], s[3];
			for (int k = 0; k < 4; k++) q[k] = n["rotation"].At(size_t(k)).Number(k == 3 ? 1 : 0);
			for (int k = 0; k < 3; k++) { s[k] = n["scale"].At(size_t(k)).Number(1); own.m[k][3] = n["translation"].At(size_t(k)).Number(0); }
			const double l = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
			if (!(l > 1e-6) || !std::isfinite(l)) return this->No("Some of its points are nowhere.");
			const double x = q[0] / l, y = q[1] / l, z = q[2] / l, w = q[3] / l;
			const double r[3][3] = {{1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)}, {2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)}, {2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)}};
			for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) own.m[i][j] = r[i][j] * s[j];
		}
		const Stand here = under * own;
		if (!here.Sound()) return this->No("Some of its points are nowhere.");
		if (n["mesh"].Has()) {
			const Word &all = this->doc["meshes"].At(size_t(std::max<int64_t>(n["mesh"].Whole(), 0)))["primitives"];
			for (size_t i = 0; i < all.Count(); i++) if (!this->Piece(all.At(i), here)) return false;
		}
		for (size_t i = 0; i < n["children"].Count(); i++) if (!this->Node(n["children"].At(i).Whole(), here, deep + 1)) return false;
		return true;
	}

	bool Read()
	{
		const Bytes b = this->file;
		if (b.size() > MOST_FILE) return this->No("It is larger than 16 MB.");
		if (b.size() < 20 || !Is(b, 0, "glTF") || U32(b, 4) != 2 || U32(b, 8) != b.size() || U32(b, 16) != 0x4E4F534A) return this->No("It is not a model with everything inside.");
		const uint64_t words = U32(b, 12);
		if (words > b.size() - 20 || words > (4u << 20)) return this->No("It is not a model with everything inside.");
		if (const uint64_t next = 20 + words; b.size() - next >= 8) {
			const uint64_t size = U32(b, size_t(next));
			if (U32(b, size_t(next) + 4) != 0x004E4942 || size > b.size() - next - 8) return this->No("It is not a model with everything inside.");
			this->bin = b.subspan(size_t(next) + 8, size_t(size));
		}
		if (!Reader(std::string_view(reinterpret_cast<const char *>(b.data()) + 20, size_t(words))).Read(this->doc)) return this->No("Its description cannot be read.");
		if (this->doc["extensionsRequired"].Count()) return this->No("It was saved with something extra that the game does not know. Save it without compression.");
		const Word &scene = this->doc["scenes"].At(size_t(std::max<int64_t>(this->doc["scene"].Whole(0), 0)))["nodes"];
		for (size_t i = 0; i < scene.Count(); i++) if (!this->Node(scene.At(i).Whole(), Stand(), 0)) return false;
		if (!this->out.triangles) return this->No("There is nothing to see in it.");
		for (int k = 0; k < 3; k++) { this->out.low[k] = 1e30f; this->out.high[k] = -1e30f; }
		auto measure = [&](const std::vector<OwnPart> &parts, const float (&from)[3]) {
			for (const OwnPart &p : parts) for (const OwnPart::Point &q : p.points) for (int k = 0; k < 3; k++) {
				const float v = q.p[k] + from[k];
				if (!(std::fabs(v) < 1000)) return false;
				this->out.low[k] = std::min(this->out.low[k], v); this->out.high[k] = std::max(this->out.high[k], v);
			}
			return true;
		};
		bool near = measure(this->out.parts, {0, 0, 0});
		for (const OwnModel::Wheel &w : this->out.wheels) near = near && measure(this->out.turning[size_t(w.shape)], w.at);
		if (!near) return this->No("It is larger than a kilometre. One unit in the model is one metre.");
		if (this->out.parts.empty()) return this->No("It has wheels only.");
		return true;
	}
};

} // namespace

uint64_t OwnModel::Weight() const
{
	uint64_t sum = 0;
	for (const OwnPart &p : this->parts) sum += p.points.size() * 40 + p.corners.size() * 4;
	for (const auto &shape : this->turning) for (const OwnPart &p : shape) sum += p.points.size() * 40 + p.corners.size() * 4;
	for (const Picture &p : this->pictures) sum += uint64_t(p.wide) * uint64_t(p.high) * 16 / 3; // With its smaller copies for far away.
	return sum;
}

std::string ReadModel(Bytes file, OwnModel &out, bool wheels)
{
	out = {};
	ModelReader r{file, {}, {}, out, {}, 0, 0, {}, wheels, nullptr};
	if (r.Read()) return "";
	out = {};
	return r.why.empty() ? "Its description cannot be read." : r.why;
}

bool PictureSize(Bytes b, int &wide, int &high)
{
	auto big = [&](size_t at) { return uint32_t(b[at]) << 8 | b[at + 1]; };
	uint32_t w = 0, h = 0;
	if (Is(b, 0, "\x89PNG\r\n\x1a\n") && b.size() >= 33 && Is(b, 12, "IHDR")) { w = big(16) << 16 | big(18); h = big(20) << 16 | big(22); }
	else if (Is(b, 0, "\xff\xd8\xff")) {
		for (size_t at = 2; b.size() >= 9 && at <= b.size() - 9;) {
			if (b[at] != 0xff) return false;
			const uint8_t kind = b[at + 1];
			if (kind == 0xff) { at++; continue; }
			if (kind == 0x01 || (kind >= 0xd0 && kind <= 0xd8)) { at += 2; continue; }
			if (kind == 0xd9 || kind == 0xda) return false; // The picture begins, and nobody said how large it is.
			if (kind >= 0xc0 && kind <= 0xcf && kind != 0xc4 && kind != 0xc8 && kind != 0xcc) { h = big(at + 5); w = big(at + 7); break; }
			const uint32_t size = big(at + 2);
			if (size < 2) return false;
			at += 2 + size;
		}
	}
	if (!w || !h || w > 1u << 20 || h > 1u << 20) return false;
	wide = int(w); high = int(h);
	return true;
}

/* ---------------------------------------------------------------- Sounds */

static const char *const ODD_SOUND = "Its sound must have one or two channels, from 8,000 to 96,000 points in a second, and last at most a minute.";
static bool Fits(int64_t rate, int64_t channels, int64_t frames) { return channels >= 1 && channels <= 2 && rate >= 8000 && rate <= 96000 && frames > 0 && double(frames) <= double(rate) * MOST_SECONDS; }

static std::string ReadWave(Bytes b, OwnSound &out)
{
	const char *const no = "Its sound is written in a way that the game cannot read.";
	int64_t format = 0, channels = 0, rate = 0, bits = 0;
	for (size_t at = 12; at <= b.size() && b.size() - at >= 8;) {
		const uint64_t size = U32(b, at + 4), room = b.size() - at - 8;
		if (Is(b, at, "fmt ")) {
			if (size < 16 || size > room) return no;
			format = U16(b, at + 8); channels = U16(b, at + 10); rate = U32(b, at + 12); bits = U16(b, at + 22);
			if (format == 0xFFFE && size >= 26) format = U16(b, at + 32);
		} else if (Is(b, at, "data")) {
			if (!((format == 1 && (bits == 8 || bits == 16 || bits == 24 || bits == 32)) || (format == 3 && bits == 32))) return no;
			if (channels < 1 || channels > 2) return ODD_SOUND;
			const Bytes d = b.subspan(at + 8, size_t(std::min(size, room))); // Some programs write a wrong length when they were stopped.
			const size_t each = size_t(bits / 8);
			const int64_t frames = int64_t(d.size() / (each * size_t(channels)));
			if (!Fits(rate, channels, frames)) return ODD_SOUND;
			out.rate = int(rate); out.channels = int(channels); out.frames = frames;
			out.samples.resize(size_t(frames * channels));
			for (size_t i = 0; i < out.samples.size(); i++) {
				const size_t p = i * each;
				if (format == 3) { float v; const uint32_t w = U32(d, p); std::memcpy(&v, &w, 4); out.samples[i] = std::isfinite(v) ? int16_t(std::lround(std::clamp(v, -1.f, 1.f) * 32767)) : int16_t(0); }
				else out.samples[i] = each == 1 ? int16_t((int(d[p]) - 128) * 256) : int16_t(U16(d, p + each - 2)); // The two highest bytes.
			}
			return "";
		}
		if (size > room) break;
		at += 8 + size_t(size + (size & 1));
	}
	return no;
}

/** Goes over all pages, so that a damaged file never reaches the part that unpacks it. */
static std::string ReadOgg(Bytes b, OwnSound &out)
{
	const char *const no = "It is not a whole .ogg with Vorbis in it.";
	static const std::vector<uint32_t> table = [] { std::vector<uint32_t> t(256); for (uint32_t i = 0; i < 256; i++) { uint32_t r = i << 24; for (int k = 0; k < 8; k++) r = r & 0x80000000u ? r << 1 ^ 0x04C11DB7u : r << 1; t[i] = r; } return t; }();
	uint32_t serial = 0, pages = 0;
	int64_t frames = 0, rate = 0, channels = 0;
	bool over = false;
	for (size_t at = 0; at < b.size();) {
		if (over || b.size() - at < 27 || !Is(b, at, "OggS") || b[at + 4] != 0) return no;
		const size_t many = b[at + 26];
		if (b.size() - at < 27 + many) return no;
		size_t size = 27 + many;
		for (size_t i = 0; i < many; i++) size += b[at + 27 + i];
		if (b.size() - at < size) return no;
		uint32_t sum = 0;
		for (size_t i = 0; i < size; i++) sum = sum << 8 ^ table[(sum >> 24 ^ (i >= 22 && i < 26 ? 0 : b[at + i])) & 255];
		if (sum != U32(b, at + 22) || U32(b, at + 18) != pages) return no;
		const uint8_t flags = b[at + 5];
		if (pages == 0) {
			const size_t p = at + 27 + many;
			if (!(flags & 2) || size - 27 - many < 30 || !Is(b, p, "\x01vorbis") || U32(b, p + 7) != 0) return no;
			serial = U32(b, at + 14); channels = b[p + 11]; rate = U32(b, p + 12);
			const int small = b[p + 28] & 15, large = b[p + 28] >> 4;
			if (small < 6 || large > 13 || small > large || !(b[p + 29] & 1)) return no;
		} else if ((flags & 2) || U32(b, at + 14) != serial) return no; // Several sounds in one file.
		const uint32_t low = U32(b, at + 6), high = U32(b, at + 10);
		if (!(low == UINT32_MAX && high == UINT32_MAX)) { // Else no packet ends here.
			const uint64_t so_far = uint64_t(high) << 32 | low;
			if (so_far > uint64_t(1) << 40 || int64_t(so_far) < frames) return no;
			frames = int64_t(so_far);
		}
		over = flags & 4;
		pages++;
		at += size;
	}
	if (pages < 2 || !over) return no;
	if (!Fits(rate, channels, frames)) return ODD_SOUND;
	out.rate = int(rate); out.channels = int(channels); out.frames = frames;
	out.ogg.assign(b.begin(), b.end());
	return "";
}

std::string ReadSound(Bytes b, OwnSound &out)
{
	out = {};
	if (b.size() > MOST_FILE) return "It is larger than 16 MB.";
	std::string no = Is(b, 0, "RIFF") && Is(b, 8, "WAVE") ? ReadWave(b, out) : Is(b, 0, "OggS") ? ReadOgg(b, out) : "Only .ogg and .wav can be played.";
	if (!no.empty()) out = {};
	return no;
}

/* ---------------------------------------------------------------- All of a game */

/** Whether a triangle may reach into a box: always when it does, and sometimes when it only comes near. */
static bool Reaches(const OwnModel &m, std::array<double, 3> low, std::array<double, 3> high)
{
	for (const OwnPart &p : m.parts) for (size_t t = 0; t + 2 < p.corners.size(); t += 3) {
		bool in = true;
		for (size_t k = 0; k < 3; k++) {
			const double a = p.points[p.corners[t]].p[k], b = p.points[p.corners[t + 1]].p[k], c = p.points[p.corners[t + 2]].p[k];
			in &= std::max({a, b, c}) > low[k] && std::min({a, b, c}) < high[k];
		}
		if (in) return true;
	}
	return false;
}

/** The game lays these again and again along a line. The room of the traffic must stay free, whatever is in the file. */
static std::string WhyNotRepeats(const Catalog &goods, Good kind, size_t n, const OwnModel &m)
{
	const bool track = kind == Good::Track;
	if (n >= (track ? goods.rails.size() : goods.bridges.size())) return "There is no such thing in this game.";
	if (track && (goods.rails[n].like == rv::Rail::Monorail || goods.rails[n].like == rv::Rail::Maglev)) return "A beam or a guideway cannot have a model of its own, only a track with rails.";
	const int along = track ? 0 : 1;
	const double length = double(m.high[along]) - m.low[along], shortest = track ? 0.5 : 2, longest = track ? 6 : 50;
	if (length < shortest || length > longest) return track ? "A piece of track must be 0.5 to 6 metres long. The game repeats it." : "The side of a bridge must be 2 to 50 metres long. The game repeats it.";
	if (std::abs(double(m.high[along]) + m.low[along]) > 0.2) return "Its middle along the line must stand at 0, or the pieces do not meet.";
	if (m.triangles > 150 * length) return "It may have at most 150 triangles for each metre of its length, because the game repeats it.";
	if (track) {
		if (std::max(-m.low[1], m.high[1]) > 2.5 || m.low[2] < -1 || m.high[2] > 0.6) return "A track may reach 2.5 metres to each side, 1 metre down and 0.6 metres up.";
		if (Reaches(m, {-1e9, -1.7, 0.1}, {1e9, 1.7, 1e9})) return "It stands in the way of the trains: less than 1.7 metres from the middle it may be at most 0.1 metres high.";
		return "";
	}
	if (m.high[0] > goods.bridges[n].room + 1 || m.low[0] < -7 || m.low[2] < -8 || m.high[2] > 60) return "The side of a bridge may stand out 1 metre more than its number `beside`, reach 7 metres inwards, 8 metres down and 60 metres up.";
	if (Reaches(m, {-1e9, -1e9, -0.2}, {-0.3, 1e9, 6.8})) return "It stands in the way of the traffic: up to 6.8 metres above the bridge it may reach at most 0.3 metres inwards.";
	return "";
}

std::string WhyNotFits(const Catalog &goods, Good kind, int32_t number, const OwnModel &m)
{
	const size_t n = size_t(number);
	if (kind == Good::Bridge || kind == Good::Track) return WhyNotRepeats(goods, kind, n, m);
	/* Metres along x and y. A little may hang over: buffers, mirrors and roofs. */
	double along = 0, across = 0;
	/* Towns have hundreds of houses, and trains many wagons. The models of the game get simpler far away, and these do not. */
	const int most = kind == Good::House || kind == Good::Object || kind == Good::Station ? 8000 : kind == Good::Train || kind == Good::Road ? 12000 : MOST_TRIANGLES;
	if (m.triangles > most) return most == 8000 ? "A house, a station or an object may have at most 8,000 triangles, because there can be hundreds of them." : "A train or road vehicle may have at most 12,000 triangles, because many of them drive at once.";
	switch (kind) {
		case Good::Train: if (n < goods.trains.size()) { along = goods.trains[n].length / 10.0; across = 4; } break;
		case Good::Road: if (n < goods.roads.size()) { along = goods.roads[n].length / 10.0; across = 3; } break;
		case Good::Ship: if (n < goods.ships.size()) { along = goods.ships[n].length / 10.0; across = std::max(6.0, along * 0.4); } break;
		case Good::Aircraft: if (n < goods.planes.size()) { along = goods.planes[n].length / 10.0; across = goods.planes[n].span / 10.0; } break;
		case Good::House: if (n < goods.houses.size()) { along = goods.houses[n].depth; across = goods.houses[n].width; } break;
		case Good::Industry: if (n < goods.works.size()) { along = goods.works[n].half_width * 2.0; across = goods.works[n].half_depth * 2.0; } break;
		case Good::Object: if (n < goods.marks.size()) along = across = goods.marks[n].room * 2.0; break;
		case Good::Station: if (n < goods.styles.size()) { along = rv::HALL_DEPTH; across = rv::HALL_WIDTH; } break;
		default: return "The game shows no model of its own for this.";
	}
	if (along <= 0) return "There is no such thing in this game.";
	const double spare = kind == Good::Train || kind == Good::Road ? 0.3 : 1.0, height = kind == Good::Object ? (n < goods.marks.size() ? goods.marks[n].height + 1.0 : 0) : kind == Good::House || kind == Good::Industry ? 250 : kind == Good::Train ? 5.5 : kind == Good::Road ? 4.8 : kind == Good::Station ? 40 : 80;
	const double x = std::max(-double(m.low[0]), double(m.high[0])), y = std::max(-double(m.low[1]), double(m.high[1]));
	if (x > along / 2 + spare || y > across / 2 + spare || m.high[2] > height) return "It is larger than its numbers say, or not in the middle. It would stick into what stands beside it.";
	if (std::max(m.high[0] - m.low[0], m.high[1] - m.low[1]) < 0.3) return "It is so small that nobody would see it. One unit in the model is one metre.";
	return "";
}

OwnThings LoadOwn(const std::vector<std::filesystem::path> &roots, const Catalog &goods, const std::atomic<bool> *stop)
{
	OwnThings out;
	/* What the game would ask for: only these files are read into shapes. */
	std::map<std::pair<std::string, std::string>, std::vector<std::pair<Good, int32_t>>> wanted;
	std::map<std::pair<std::string, std::string>, std::string> sounds;
	for (size_t kind = 0; kind < goods.from.size(); kind++) for (size_t i = 0; i < goods.from[kind].size(); i++) {
		const Origin &o = goods.from[kind][i];
		if (!o.picture.empty() && o.addon >= 0 && size_t(o.addon) < goods.addons.size()) wanted[{goods.addons[size_t(o.addon)].key, o.picture}].push_back({Good(kind), int32_t(i)});
	}
	/* The last add-on wins, as with everything else. */
	std::map<std::string, std::pair<std::string, std::string>> last;
	for (const AddOn &a : goods.addons) for (const AddOn::File &f : a.files) {
		if (f.kind != "sound") continue;
		bool known = false;
		for (int s = 0; s < SOUNDS && !known; s++) for (int k = 0; k < SpecOf(Sound(s)).kinds && !known; k++) { Timbre t; t.kind = uint8_t(k); known = FileOf(Sound(s), t) == f.key; }
		if (known) last[f.key] = {a.key, f.path}; else out.left.push_back(a.key + ", " + f.path + ": The game has no sound with this name.");
	}
	for (const auto &[name, file] : last) sounds[file] += (sounds[file].empty() ? "" : " ") + name;
	if (wanted.empty() && sounds.empty()) return out;

	std::map<std::pair<std::string, std::string>, bool> seen;
	uint64_t models = 0, tones = 0;
	int count = 0;
	for (const std::filesystem::path &root : roots) {
		for (const AddOnFile &f : StockOf(root, goods.used, out.left)) {
			if (stop && *stop) return {};
			const std::pair<std::string, std::string> name{f.note.addon, f.note.path};
			if (seen[name]) continue;
			seen[name] = true;
			const auto no = [&](const std::string &why) { out.left.push_back(name.first + ", " + name.second + ": " + why); };
			if (const auto w = wanted.find(name); w != wanted.end()) {
				auto model = std::make_shared<OwnModel>();
				std::string why = Is(*f.bytes, 0, "glTF") ? ReadModel(*f.bytes, *model, std::all_of(w->second.begin(), w->second.end(), [](const auto &is) { return is.first == Good::Train || is.first == Good::Road; })) : "Only a .glb can be the look of a thing.";
				if (why.empty() && (count + int(model->turning.size()) >= MOST_MODELS || models + model->Weight() > MOST_OF_MODELS)) why = "All add-ons together need too much memory.";
				if (!why.empty()) { no(why); continue; }
				bool used = false;
				for (const auto &[kind, number] : w->second) if (std::string odd = WhyNotFits(goods, kind, number, *model); odd.empty()) { out.looks.push_back({kind, number, model}); used = true; } else no(odd);
				if (used) { models += model->Weight(); count += 1 + int(model->turning.size()); }
			} else if (const auto s = sounds.find(name); s != sounds.end()) {
				auto sound = std::make_shared<OwnSound>();
				std::string why = ReadSound(*f.bytes, *sound);
				if (why.empty() && tones + sound->Weight() > MOST_OF_SOUNDS) why = "All add-ons together need too much memory.";
				if (!why.empty()) { no(why); continue; }
				tones += sound->Weight();
				for (size_t from = 0; from < s->second.size();) { const size_t end = std::min(s->second.find(' ', from), s->second.size()); out.tones.push_back({rv::Cut(s->second, from, end - from), sound}); from = end + 1; }
			}
		}
	}
	return out;
}

} // namespace rvui
