// Models and sounds of add-ons: right ones, wrong ones, and many thousands of damaged ones. RV_WILD=100000 tries more.
#include "rvui/own.h"
#include "rvui/ride.h"
#include "rv/math.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>

using namespace rvui;
namespace fs = std::filesystem;
using File = std::vector<uint8_t>;

static int bad = 0;
static void Check(bool ok, const std::string &what, double value = 0) { if (!ok) { bad++; std::printf("WRONG: %s (%g)\n", what.c_str(), value); } }

static void Put32(File &f, uint32_t v) { for (int i = 0; i < 4; i++) f.push_back(uint8_t(v >> (8 * i))); }
static void Put16(File &f, uint32_t v) { f.push_back(uint8_t(v)); f.push_back(uint8_t(v >> 8)); }
static void PutF(File &f, float v) { uint32_t w; std::memcpy(&w, &v, 4); Put32(f, w); }
static File Glb(std::string words, File bin)
{
	while (words.size() % 4) words += ' ';
	while (bin.size() % 4) bin.push_back(0);
	File f{'g', 'l', 'T', 'F'};
	Put32(f, 2); Put32(f, uint32_t(28 + words.size() + bin.size()));
	Put32(f, uint32_t(words.size())); Put32(f, 0x4E4F534A); f.insert(f.end(), words.begin(), words.end());
	Put32(f, uint32_t(bin.size())); Put32(f, 0x004E4942); f.insert(f.end(), bin.begin(), bin.end());
	return f;
}
static File Png(uint32_t w, uint32_t h) { File f{0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n', 0, 0, 0, 13, 'I', 'H', 'D', 'R'}; for (uint32_t v : {w, h}) for (int i = 3; i >= 0; i--) f.push_back(uint8_t(v >> (8 * i))); f.resize(40); return f; }

/** A box as Blender would save it: long along z, up is y. The triangles turn left seen from outside. */
struct Box {
	double wide = 2.6, high = 3.6, length = 16;
	std::string node = "", material = R"({"name":"Company red","pbrMetallicRoughness":{"baseColorFactor":[0.5,0.25,1,1],"metallicFactor":0,"roughnessFactor":0.4}})", more = "", primitive = "";
	bool normals = true, picture = false;
	uint32_t picture_size = 64;
	File Make() const
	{
		File bin;
		std::vector<std::array<float, 3>> p, n;
		const float x = float(this->wide / 2), y = float(this->high), z = float(this->length / 2);
		auto side = [&](std::array<float, 3> a, std::array<float, 3> b, std::array<float, 3> c, std::array<float, 3> d, std::array<float, 3> out) { for (const auto &q : {a, b, c, d}) { p.push_back(q); n.push_back(out); } };
		side({-x, 0, z}, {x, 0, z}, {x, y, z}, {-x, y, z}, {0, 0, 1});
		side({x, 0, -z}, {-x, 0, -z}, {-x, y, -z}, {x, y, -z}, {0, 0, -1});
		side({x, 0, z}, {x, 0, -z}, {x, y, -z}, {x, y, z}, {1, 0, 0});
		side({-x, 0, -z}, {-x, 0, z}, {-x, y, z}, {-x, y, -z}, {-1, 0, 0});
		side({-x, y, z}, {x, y, z}, {x, y, -z}, {-x, y, -z}, {0, 1, 0});
		side({-x, 0, -z}, {x, 0, -z}, {x, 0, z}, {-x, 0, z}, {0, -1, 0});
		for (const auto &q : p) for (float v : q) PutF(bin, v);           // 0, 288
		for (const auto &q : n) for (float v : q) PutF(bin, v);           // 288, 288
		for (size_t i = 0; i < p.size(); i++) { PutF(bin, float(i % 4 == 1 || i % 4 == 2)); PutF(bin, float(i % 4 > 1)); } // 576, 192
		for (uint32_t s = 0; s < 6; s++) for (uint32_t c : {0, 1, 2, 0, 2, 3}) Put16(bin, s * 4 + c); // 768, 72
		const File png = Png(this->picture_size, 32);
		bin.insert(bin.end(), png.begin(), png.end());                    // 840, 40
		std::string s = R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0)" + this->node + R"(}],"meshes":[{"primitives":[{"attributes":{"POSITION":0)";
		if (this->normals) s += R"(,"NORMAL":1)";
		if (this->picture) s += R"(,"TEXCOORD_0":2)";
		s += R"(},"indices":3,"material":0)" + this->primitive + R"(}]}],"materials":[)" + this->material + "]" + this->more;
		s += R"(,"accessors":[{"bufferView":0,"componentType":5126,"count":24,"type":"VEC3"},{"bufferView":1,"componentType":5126,"count":24,"type":"VEC3"},{"bufferView":2,"componentType":5126,"count":24,"type":"VEC2"},{"bufferView":3,"componentType":5123,"count":36,"type":"SCALAR"}])";
		s += R"(,"bufferViews":[{"buffer":0,"byteLength":288},{"buffer":0,"byteOffset":288,"byteLength":288},{"buffer":0,"byteOffset":576,"byteLength":192},{"buffer":0,"byteOffset":768,"byteLength":72},{"buffer":0,"byteOffset":840,"byteLength":40}],"buffers":[{"byteLength":880}]})";
		return Glb(s, bin);
	}
};
static Box Painted() { Box b; b.picture = true; b.material = R"({"name":"Body","pbrMetallicRoughness":{"baseColorTexture":{"index":0}}})"; b.more = R"(,"textures":[{"source":0}],"images":[{"bufferView":4,"mimeType":"image/png"}])"; return b; }

/** Everything in a model must be safe to give to the graphics card. */
static bool Whole(const OwnModel &m)
{
	int triangles = 0;
	std::vector<OwnPart> all = m.parts;
	for (const OwnModel::Wheel &w : m.wheels) {
		if (w.shape < 0 || size_t(w.shape) >= m.turning.size() || !(w.round > 0) || m.wheels.size() > MOST_WHEELS || m.turning.size() > MOST_TURNING) return false;
		for (const OwnPart &p : m.turning[size_t(w.shape)]) all.push_back(p);
	}
	for (const OwnPart &p : all) {
		if (p.picture < -1 || p.picture >= int(m.pictures.size()) || p.corners.size() % 3) return false;
		triangles += int(p.corners.size() / 3);
		for (uint32_t c : p.corners) if (c >= p.points.size()) return false;
		for (const OwnPart::Point &q : p.points) { const float *all = q.p; for (size_t i = 0; i < sizeof(OwnPart::Point) / 4; i++) if (!std::isfinite(all[i]) || std::fabs(all[i]) > 1001) return false; }
	}
	return triangles == m.triangles && triangles > 0 && triangles <= MOST_TRIANGLES;
}
/** All sides look outwards: the turn of the corners, and the normals. */
static bool Outwards(const OwnModel &m)
{
	const double mid[3] = {(m.low[0] + m.high[0]) / 2., (m.low[1] + m.high[1]) / 2., (m.low[2] + m.high[2]) / 2.};
	for (const OwnPart &p : m.parts) for (size_t t = 0; t < p.corners.size(); t += 3) {
		const OwnPart::Point &a = p.points[p.corners[t]], &b = p.points[p.corners[t + 1]], &c = p.points[p.corners[t + 2]];
		const rv::Vec3 u{b.p[0] - a.p[0], b.p[1] - a.p[1], b.p[2] - a.p[2]}, v{c.p[0] - a.p[0], c.p[1] - a.p[1], c.p[2] - a.p[2]};
		const double n[3] = {u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
		double out = 0, same = 0;
		for (int k = 0; k < 3; k++) { out += n[k] * (a.p[k] - mid[k]); same += n[k] * a.n[k]; }
		if (out <= 0 || same <= 0) return false;
	}
	return true;
}

static void Models()
{
	OwnModel m;
	auto near = [](double a, double b) { return std::fabs(a - b) < 1e-3; };
	auto read = [&](const Box &b, const char *what) { const std::string why = ReadModel(b.Make(), m); Check(why.empty(), std::string(what) + ": " + why); if (why.empty()) { Check(Whole(m), std::string(what) + ": whole"); Check(Outwards(m), std::string(what) + ": outwards"); } return why.empty(); };
	Box b;
	if (read(b, "a box")) {
		Check(m.triangles == 12 && m.parts.size() == 1 && m.parts[0].points.size() == 24, "it has 12 triangles and 24 points");
		Check(near(m.low[0], -8) && near(m.high[0], 8) && near(m.low[1], -1.3) && near(m.high[2], 3.6) && near(m.low[2], 0), "long along x, and up is z");
		const OwnPart::Point &p = m.parts[0].points[0];
		Check(p.kind == 1 && p.grain == 0 && near(p.rough, 0.4) && near(p.rgb[1], 0.25), "it takes the colour of the company");
	}
	b.normals = false;
	if (read(b, "without normals")) Check(m.parts[0].points.size() == 36, "each triangle has its own points");
	b.normals = true;
	b.node = R"(,"scale":[-1,1,1])"; read(b, "mirrored");
	b.node = R"(,"scale":[1,2,-0.5])"; if (read(b, "mirrored and stretched")) Check(near(m.high[2], 7.2) && near(m.high[0], 4), "it is stretched");
	b.node = R"(,"rotation":[0,0.70710678,0,0.70710678],"translation":[1,2,3])"; if (read(b, "turned")) Check(near(m.high[1], -1 + 8) && near(m.low[2], 2) && near(m.high[0], 3 + 1.3), "a quarter turn, and then moved");
	b.node = R"(,"matrix":[1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,5,1])"; if (read(b, "with a matrix")) Check(near(m.high[0], 13), "moved forwards");
	b = Box(); b.material = R"({"doubleSided":true,"name":"window 3"})";
	{ const std::string why = ReadModel(b.Make(), m); Check(why.empty() && Whole(m) && m.triangles == 24 && m.parts[0].points[0].kind == -2, "both sides of a window: " + why); }
	b.material = R"({"name":"x","emissiveFactor":[1,0.5,0]})"; if (read(b, "a lamp")) Check(m.parts[0].points[0].kind == -1, "what glows is a lamp");
	if (read(Painted(), "with a picture")) Check(m.pictures.size() == 1 && m.pictures[0].wide == 64 && m.pictures[0].high == 32 && m.parts[0].picture == 0 && near(m.parts[0].points[2].uv[0], 1), "its picture");

	/* Wheels: the box again and again, by the names of its nodes. */
	auto parts = [&](const std::string &nodes, const std::string &roots, bool wheels) {
		Box x = Painted(); x.wide = .3; x.high = x.length = 1;
		x.node = R"(,"name":"body"})" + nodes + R"(,{"name":"end")";
		File f = x.Make();
		std::string s(f.begin() + 20, f.begin() + 20 + int(f[12] | f[13] << 8));
		const File bin(f.begin() + 28 + int(s.size()), f.end());
		s.replace(s.find(R"("nodes":[0])"), 11, R"("nodes":[)" + roots + "]");
		const std::string why = ReadModel(Glb(s, bin), m, wheels);
		Check(why.empty() && Whole(m), "wheels: " + why);
	};
	const std::string four = R"(,{"mesh":0,"name":"Wheel.001","translation":[1,0,2]},{"mesh":0,"name":"wheel","translation":[-1,0,2]},{"name":"WHEEL 3","translation":[1,0,-2],"children":[6]},{"mesh":0,"name":"Wheelhouse","translation":[0,3,0]},{"mesh":0,"name":"wheel_flat","scale":[1,0.5,1],"translation":[0,1,-3]},{"mesh":0,"name":"rim"})";
	parts(four, "0,1,2,3,4,5", true);
	Check(m.wheels.size() == 3 && m.turning.size() == 1 && m.parts.size() == 1 && m.triangles == 72, "three wheels of one shape, and the rest stands still", double(m.wheels.size()));
	if (m.wheels.size() == 3) Check(near(m.wheels[0].at[0], 2) && near(m.wheels[0].at[1], -1) && near(m.wheels[0].at[2], .5) && near(m.wheels[0].round, .5) && near(m.turning[0][0].points[0].p[2], -.5) && near(m.high[2], 4) && near(m.low[0], -3.5), "each around its own middle, and the size is that of all together");
	parts(four, "0,1,2,3,4,5", false);
	Check(m.wheels.empty() && m.parts.size() == 1 && m.triangles == 72 && near(m.high[2], 4), "a house has no wheels that turn");

	auto refused = [&](const Box &x, const char *with) { const std::string why = ReadModel(x.Make(), m); Check(why.find(with) != std::string::npos && m.parts.empty(), std::string("refused because of ") + with + ": " + why); };
	Box p = Painted(); p.picture_size = 4096; refused(p, "2048");
	p = Painted(); p.more = R"(,"textures":[{"source":0}],"images":[{"uri":"http://example.com/a.png"}])"; refused(p, "outside the file");
	b = Box(); b.node = R"(,"children":[0])"; refused(b, "hang together");
	b = Box(); b.node = R"(,"skin":0)"; refused(b, "bones");
	b = Box(); b.node = R"(,"translation":[5000,0,0])"; refused(b, "kilometre");
	b = Box(); b.node = R"(,"rotation":[0,0,0,0])"; refused(b, "nowhere");
	b = Box(); b.primitive = R"(,"mode":1)"; refused(b, "triangles only");
	b = Box(); b.more = R"(,"extensionsRequired":["KHR_draco_mesh_compression"])"; refused(b, "compression");
	b = Box(); b.node = R"(,"children":[)"; for (int i = 0; i < 40; i++) b.node += "["; refused(b, "description");
	File f = Box().Make(); f.resize(f.size() - 40); Check(!ReadModel(f, m).empty(), "a file that ends too early");
	Check(!ReadModel({}, m).empty(), "an empty file");
	int w = 0, h = 0;
	const File jpg{0xff, 0xd8, 0xff, 0xe0, 0, 4, 1, 1, 0xff, 0xc2, 0, 17, 8, 1, 0, 2, 0, 3, 0, 0};
	Check(PictureSize(jpg, w, h) && w == 512 && h == 256, "the size of a JPEG");
}

static File Load(const fs::path &p) { std::ifstream in(p, std::ios::binary); return File(std::istreambuf_iterator<char>(in), {}); }
static File Wave(int format, int bits, int channels, int rate, int frames)
{
	File f{'R', 'I', 'F', 'F'}; Put32(f, 0); for (char c : std::string("WAVEfmt ")) f.push_back(uint8_t(c));
	Put32(f, 16); Put16(f, uint32_t(format)); Put16(f, uint32_t(channels)); Put32(f, uint32_t(rate)); Put32(f, uint32_t(rate * channels * bits / 8)); Put16(f, uint32_t(channels * bits / 8)); Put16(f, uint32_t(bits));
	for (char c : std::string("data")) f.push_back(uint8_t(c));
	Put32(f, uint32_t(frames * channels * bits / 8));
	for (int i = 0; i < frames * channels; i++) {
		const double v = i % 2 ? -0.5 : 0.5;
		if (format == 3) PutF(f, float(v)); else if (bits == 8) f.push_back(uint8_t(128 + v * 256 / 2)); else { const int64_t n = int64_t(v * double(int64_t(1) << (bits - 1))); for (int k = 0; k < bits / 8; k++) f.push_back(uint8_t(n >> (8 * k))); }
	}
	return f;
}
static void Sounds()
{
	OwnSound s;
	for (auto [format, bits] : {std::pair{1, 8}, {1, 16}, {1, 24}, {1, 32}, {3, 32}}) for (int channels : {1, 2}) {
		const std::string why = ReadSound(Wave(format, bits, channels, 44100, 1000), s);
		Check(why.empty() && s.frames == 1000 && s.channels == channels && s.samples.size() == size_t(1000 * channels) && std::abs(s.samples[0] - 16384) < 200 && std::abs(s.samples[1] + 16384) < 200, "a wave of " + std::to_string(bits) + " bits: " + why, s.samples.empty() ? 0 : s.samples[0]);
	}
	Check(!ReadSound(Wave(1, 16, 3, 44100, 10), s).empty(), "three channels");
	Check(!ReadSound(Wave(1, 16, 1, 8000, 8000 * 61), s).empty(), "too long");
	Check(!ReadSound(Wave(1, 16, 1, 1000000, 100), s).empty(), "too fast");
	int count = 0;
	for (const auto &e : fs::directory_iterator(fs::path(SOUND_FILES) / "recorded")) if (e.path().extension() == ".ogg") {
		File f = Load(e.path());
		const std::string why = ReadSound(f, s);
		Check(why.empty() && s.ogg.size() == f.size() && s.frames > 1000, e.path().filename().string() + ": " + why);
		count++;
		f[f.size() / 2] ^= 4; Check(!ReadSound(f, s).empty() && s.ogg.empty(), "one wrong bit in the middle");
		f[f.size() / 2] ^= 4; f.pop_back(); Check(!ReadSound(f, s).empty(), "the last byte is missing");
	}
	Check(count > 30, "recordings of the game", count);
	Check(!ReadSound(Load(fs::path(SOUND_FILES) / "CREDITS.md"), s).empty(), "a text is no sound");
}

static void Loading()
{
	const fs::path root = fs::temp_directory_path() / ("rv_own_" + std::to_string(uintptr_t(&bad)));
	fs::remove_all(root);
	auto write = [&](const fs::path &p, const File &f) { fs::create_directories(p.parent_path()); std::ofstream(p, std::ios::binary).write(reinterpret_cast<const char *>(f.data()), std::streamsize(f.size())); };
	const std::string text = "addon wild\nname Wild\nmaker Me\nlicense CC0\nfile sound whistle s/a.wav\nfile sound horn2 s/a.wav\nfile sound nothing s/b.wav\nfile sound till s/c.ogg\n"
		"train one\n\tlike badger\n\tpicture m/one.glb\ntrain two\n\tlike one\ntrain three\n\tlike badger\n\tpicture m/large.glb\nchange house cottage\n\tpicture m/hut.glb\ntrain four\n\tlike badger\n\tpicture m/one.png\ntrain five\n\tlike badger\n\tpicture m/gone.glb\n";
	const fs::path mine = root / "b" / "wild";
	fs::create_directories(root / "a");
	write(mine / "addon.txt", File(text.begin(), text.end()));
	std::vector<rv::AddOnProblem> problems;
	auto goods = rv::MakeCatalog({{text, {}}}, problems);
	for (const auto &p : problems) std::printf("line %d: %s\n", p.line, p.text.c_str());
	Check(goods != nullptr, "the add-on can be used");
	if (!goods) return;
	Box b; b.length = goods->trains[size_t(goods->Find(rv::Good::Train, "wild:one"))].length / 10.0 - 0.2;
	write(mine / "m/one.glb", b.Make()); b.length = 60; write(mine / "m/large.glb", b.Make());
	b.length = 5; b.wide = 5; write(mine / "m/hut.glb", b.Make());
	write(mine / "m/one.png", Png(4, 4)); write(mine / "s/a.wav", Wave(1, 16, 1, 22050, 500)); write(mine / "s/b.wav", Wave(1, 16, 1, 22050, 500)); write(mine / "s/c.ogg", File{'O', 'g', 'g', 'S', 0});
	const OwnThings t = LoadOwn({root / "a", root / "b", root / "nowhere"}, *goods);
	auto look = [&](rv::Good k, const char *key) { const int n = goods->Find(k, key); for (const auto &l : t.looks) if (l.kind == k && l.number == n) return l.model; return std::shared_ptr<const OwnModel>(); };
	Check(look(rv::Good::Train, "wild:one") && look(rv::Good::Train, "wild:one") == look(rv::Good::Train, "wild:two"), "two trains share one model");
	Check(look(rv::Good::House, "cottage") != nullptr, "a house of the game got another look");
	Check(t.looks.size() == 3, "nothing else has one", double(t.looks.size()));
	Check(t.tones.size() == 2 && t.tones[0].name != t.tones[1].name && t.tones[0].sound == t.tones[1].sound, "one file for two sounds", double(t.tones.size()));
	for (const char *what : {"m/large.glb: It is larger than its numbers", "m/one.png: Only a .glb", "s/c.ogg: ", "no sound with this name", "m/gone.glb: "}) { bool there = false; for (const std::string &l : t.left) there |= l.find(what) != std::string::npos; Check(there, std::string("the maker hears: ") + what); }
	if (std::getenv("TELL")) for (const std::string &l : t.left) std::printf("%s\n", l.c_str());
	std::atomic<bool> stop{true};
	Check(LoadOwn({root / "b"}, *goods, &stop).looks.empty(), "nobody waits any more");
	auto none = rv::MakeCatalog({}, problems);
	Check(none && LoadOwn({root / "b"}, *none).looks.empty(), "without add-ons nothing is read");
	fs::remove_all(root);

	/* Near the camera there may be more of an aircraft than of a house, because a town has hundreds of houses. */
	OwnModel many; many.triangles = 9000; many.high[0] = 2; many.high[2] = 2;
	Check(WhyNotFits(*none, rv::Good::House, 0, many).find("8,000") != std::string::npos && WhyNotFits(*none, rv::Good::Train, 0, many).empty(), "9,000 triangles are too many for a house");
	const int32_t light = none->Find(rv::Good::Object, "lighthouse");
	Check(light >= 0 && WhyNotFits(*none, rv::Good::Object, light, many).find("8,000") != std::string::npos, "and for an object");
	OwnModel stone; stone.triangles = 12; stone.high[0] = 8.5; stone.high[1] = 2; stone.high[2] = 20;
	Check(light >= 0 && WhyNotFits(*none, rv::Good::Object, light, stone).empty(), "an object on its level ground");
	stone.high[0] = 12;
	Check(light >= 0 && !WhyNotFits(*none, rv::Good::Object, light, stone).empty(), "an object that is too wide");
	stone.high[0] = 2; stone.high[2] = 60;
	Check(light >= 0 && !WhyNotFits(*none, rv::Good::Object, light, stone).empty(), "an object higher than its number, which airports look at");
	many.triangles = 13000;
	Check(WhyNotFits(*none, rv::Good::Road, 0, many).find("12,000") != std::string::npos && WhyNotFits(*none, rv::Good::Aircraft, 0, many).empty(), "13,000 triangles are too many for a road vehicle");

	/* What the game repeats along a line: it must have the right length, and the room of the traffic stays free. */
	auto put = [](double x0, double y0, double z0, double x1, double y1, double z1) { // A triangle through a box.
		OwnModel m; m.triangles = 1; m.parts.resize(1);
		for (const auto &q : {std::array{x0, y0, z0}, std::array{x1, y1, z0}, std::array{x1, y1, z1}}) { OwnPart::Point p{}; for (size_t k = 0; k < 3; k++) p.p[k] = float(q[k]); m.parts[0].points.push_back(p); }
		m.parts[0].corners = {0, 1, 2};
		for (size_t k = 0; k < 3; k++) { m.low[k] = float(std::array{x0, y0, z0}[k]); m.high[k] = float(std::array{x1, y1, z1}[k]); }
		return m;
	};
	auto fits = [&](rv::Good k, int n, const OwnModel &m, const char *word, const char *what) { const std::string why = WhyNotFits(*none, k, n, m); Check(*word ? why.find(word) != std::string::npos : why.empty(), std::string(what) + ": " + why); };
	const int iron = none->Find(rv::Good::Bridge, "timber-trestle"), plain = none->Find(rv::Good::Track, "plain"), halt = none->Find(rv::Good::Station, "halt");
	Check(iron > 0 && plain >= 0 && halt >= 0, "a bridge, a track and a station to try");
	fits(rv::Good::Bridge, iron, put(0, -6, -1, .4, 6, 1.2), "", "the side of a bridge");
	fits(rv::Good::Bridge, iron, put(-3, -6, 7, 0, 6, 9), "", "half a roof above the traffic");
	fits(rv::Good::Bridge, iron, put(-3, -6, 5, 0, 6, 9), "in the way of the traffic", "a roof that is too low");
	fits(rv::Good::Bridge, iron, put(0, -.5, 0, .4, .5, 1), "2 to 50 metres", "a very short side");
	fits(rv::Good::Bridge, iron, put(0, 0, 0, .4, 12, 1), "middle", "a side beside its middle");
	fits(rv::Good::Bridge, iron, put(0, -6, 0, 9, 6, 1), "stand out", "a side that stands out");
	fits(rv::Good::Bridge, 9999, put(0, -6, 0, .4, 6, 1), "no such thing", "no bridge");
	fits(rv::Good::Track, plain, put(-1, -1.3, -.2, 1, 1.3, 0), "", "sleepers");
	fits(rv::Good::Track, plain, put(-1, 1.8, -.2, 1, 2.2, .5), "", "a rail for power beside the track");
	fits(rv::Good::Track, plain, put(-1, -2, -.2, 1, 2, .5), "in the way of the trains", "something across the rails");
	fits(rv::Good::Track, plain, put(-1, -2, -.2, 1, 4, 0), "2.5 metres", "a very wide track");
	fits(rv::Good::Track, none->Find(rv::Good::Track, "maglev"), put(-1, -1, -.2, 1, 1, 0), "only a track with rails", "a guideway");
	OwnModel heavy = put(-1, -1.3, -.2, 1, 1.3, 0); heavy.triangles = 301;
	fits(rv::Good::Track, plain, heavy, "150 triangles", "a heavy track");
	fits(rv::Good::Station, halt, put(-4, -11, -1, 4, 11, 9), "", "a station building");
	fits(rv::Good::Station, halt, put(-9, -11, -1, 9, 11, 9), "larger", "a station that stands in its platform");
	heavy.triangles = 8001;
	fits(rv::Good::Station, halt, heavy, "8,000", "a heavy station");

	/* Each vehicle of the game has its picture for the shop, made by Art/tools/vehicles.py. */
	for (const rv::Good kind : {rv::Good::Train, rv::Good::Road, rv::Good::Ship, rv::Good::Aircraft}) for (size_t n = 0; n < none->from[size_t(kind)].size(); n++) for (const bool toy : {false, true}) {
		const std::string name = RideFile(*none, {kind, int32_t(n), {}, toy});
		const File png = Load(fs::path(SOUND_FILES).parent_path() / "Art" / "pictures" / "choices" / (name + ".png"));
		Check(png.size() > 24 && png[18] == 1 && png[19] == 224 && (png[22] * 256 + png[23]) % RIDE_HIGH == 0, "the picture of " + name);
	}

	/* The example, made by Scripts/toy_box.py. */
	const fs::path examples = fs::path(SOUND_FILES).parent_path() / "AddOns";
	const File toys = Load(examples / "toy-box" / "addon.txt");
	problems.clear();
	const auto box = rv::MakeCatalog({{std::string(toys.begin(), toys.end()), {}}}, problems);
	Check(box && problems.empty(), problems.empty() ? "the example can be used" : problems[0].text);
	if (!box) return;
	const OwnThings toy = LoadOwn({examples}, *box);
	Check(toy.looks.size() == 6 && toy.tones.size() == 2 && toy.left.empty(), toy.left.empty() ? "the example brings six looks and two sounds" : toy.left[0], double(toy.looks.size()));
	for (const auto &l : toy.looks) if (l.kind == rv::Good::Road) Check(l.model->wheels.size() == 4 && l.model->turning.size() == 2, "the wheels of its bus turn", double(l.model->wheels.size()));
	for (const auto &l : toy.looks) if (l.kind == rv::Good::Road) {
		const std::vector<uint8_t> layers = DrawRide(*l.model, {}, false), red = DyeRide(layers, {{{.45f, .04f, .03f}, {1, 1, 1}}});
		size_t body = 0, paint = 0;
		for (size_t i = 0; i + 3 < red.size(); i += 4) { body += red[i + 3] > 128; paint += red[i + 3] > 128 && red[i] > 60 && red[i] > 2 * red[i + 1]; }
		Check(red.size() == size_t(RIDE_WIDE) * RIDE_HIGH * 4 && body > 15000 && paint * 4 > body, "its bus in the shop has the colour of the company", double(paint));
		std::vector<uint8_t> row = red;
		const int wide = ShrinkRide(row, 100);
		size_t small = 0;
		for (size_t i = 0; i + 3 < row.size(); i += 4) small += row[i + 3] > 128;
		Check(wide == 120 && row.size() == 120 * 50 * 4 && std::abs(double(small) * 16 / double(body) - 1) < .1, "and it is as large in a row of the list", double(small));
		Check(DyeRide(std::span(layers).first(layers.size() / 3), {}).empty() && DyeRide({}, {}).empty(), "half a picture is none");
		if (const char *folder = std::getenv("RV_PNG")) { std::ofstream out(std::string(folder) + "/own-bus.raw", std::ios::binary); out.write(reinterpret_cast<const char *>(layers.data()), std::streamsize(layers.size())); }
	}
	for (const auto &l : toy.looks) Check(Whole(*l.model) && (l.kind != rv::Good::House || l.model->pictures.size() == 1), "the models of the example");
}

/** Damaged files: every answer is right, except a crash, a hang, or points that do not exist. */
static void Wild()
{
	const char *more = std::getenv("RV_WILD");
	const int rounds = more ? std::atoi(more) : 20000;
	Box rolls = Painted(); rolls.wide = .3; rolls.high = rolls.length = 1; rolls.node = R"(,"name":"body","children":[1,2]},{"mesh":0,"name":"wheel 1","translation":[1,0,2]},{"mesh":0,"name":"wheel 2","scale":[1,1,1])";
	const std::vector<File> models{Box().Make(), Painted().Make(), rolls.Make()};
	std::vector<File> sounds{Wave(1, 16, 2, 22050, 60), Wave(3, 32, 1, 48000, 60)};
	{ File f = Load(fs::path(SOUND_FILES) / "recorded" / "buy.ogg"); f.resize(std::min<size_t>(f.size(), 9000)); sounds.push_back(f); }
	uint64_t state = 12345;
	auto next = [&] { state ^= state << 13; state ^= state >> 7; state ^= state << 17; return state; };
	int read = 0, heard = 0;
	const char *const numbers[] = {"-1", "4294967295", "1e308", "0.5", "99999999999", "0", "3", "null", "[]", "\"x\"", "-0", "1e-320", "65536"};
	for (int i = 0; i < rounds; i++) {
		File f = models[next() % models.size()];
		if (next() % 2) { // Another number in its words, with the lengths repaired: it comes much deeper than a wrong byte.
			std::string s(f.begin() + 20, f.begin() + 20 + int(f[12] | f[13] << 8));
			File bin(f.begin() + 28 + int(s.size()), f.end());
			for (uint64_t k = next() % 3 + 1; k; k--) { size_t at = next() % s.size(); while (at < s.size() && !(s[at] >= '0' && s[at] <= '9')) at++; if (at == s.size()) continue; size_t end = at; while (end < s.size() && ((s[end] >= '0' && s[end] <= '9') || s[end] == '.')) end++; s.replace(at, end - at, numbers[next() % std::size(numbers)]); }
			if (next() % 3 == 0 && !bin.empty()) bin[next() % bin.size()] = uint8_t(next());
			if (next() % 8 == 0) bin.resize(next() % (bin.size() + 1));
			f = Glb(s, bin);
		} else {
			for (uint64_t k = next() % 6 + 1; k; k--) f[next() % f.size()] = uint8_t(next());
			if (next() % 8 == 0) f.resize(next() % (f.size() + 1));
		}
		OwnModel m;
		if (ReadModel(f, m, true).empty()) { read++; Check(Whole(m), "a damaged model that was read is whole", i); } else Check(m.parts.empty() && m.pictures.empty(), "nothing is left of a wrong one", i);
		File g = sounds[next() % sounds.size()];
		for (uint64_t k = next() % 3 + 1; k; k--) g[next() % std::min<size_t>(g.size(), 200)] = uint8_t(next());
		if (next() % 8 == 0) g.resize(next() % (g.size() + 1));
		OwnSound s;
		if (ReadSound(g, s).empty()) { heard++; Check(s.frames > 0 && double(s.frames) <= s.rate * MOST_SECONDS && s.channels > 0 && s.channels < 3 && (s.ogg.empty() ? s.samples.size() == size_t(s.frames * s.channels) : s.samples.empty()), "a damaged sound that was read is whole", i); }
	}
	std::printf("%d rounds: %d models and %d sounds could still be read\n", rounds, read, heard);
	Check(read > rounds / 50, "the damage is not always so large that nothing is tried", read);
}

int main(int count, char **args)
{
	const std::string only = count > 1 ? args[1] : "";
	for (const auto &[name, test] : std::vector<std::pair<std::string, std::function<void()>>>{{"model", Models}, {"sound", Sounds}, {"load", Loading}, {"wild", Wild}}) if (only.empty() || only == name) test();
	std::printf(bad ? "%d wrong\n" : "all right\n", bad);
	return bad != 0;
}
