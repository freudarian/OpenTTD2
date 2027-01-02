// Riverfold: every window of the tests is laid out and checked as the game does it, and drawn when RV_PNG names a folder.
#pragma once
#include "rvui/paint.h"
#include "rvart/face.h"
#include "rvui/ride.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <set>

namespace rvui {

struct Canvas {
	int w, h;
	std::vector<uint8_t> p;                                               // RGB.
	Canvas(int w, int h, uint32_t rgb) : w(w), h(h), p(size_t(w) * h * 3) { for (size_t i = 0; i < this->p.size(); i += 3) { this->p[i] = uint8_t(rgb >> 16); this->p[i + 1] = uint8_t(rgb >> 8); this->p[i + 2] = uint8_t(rgb); } }
	/** Part u, v, uw, vh of a picture in the rectangle: as a graphics card does it, with soft steps between the pixels. */
	void Put(const uint8_t *from, int fw, int fh, float x, float y, float w, float h, float u, float v, float uw, float vh, float alpha)
	{
		for (int py = std::max(0, int(std::lround(y))); py < std::min(this->h, int(std::lround(y + h))); py++) for (int px = std::max(0, int(std::lround(x))); px < std::min(this->w, int(std::lround(x + w))); px++) {
			const double a = u + (px + .5 - x) / w * uw - .5, b = v + (py + .5 - y) / h * vh - .5;
			const int x0 = int(std::floor(a)), y0 = int(std::floor(b));
			const double fx = a - x0, fy = b - y0;
			double c[4] = {};
			for (int k = 0; k < 4; k++) {
				const double part = (k & 1 ? fx : 1 - fx) * (k & 2 ? fy : 1 - fy);
				if (part < 1e-6) continue;
				const uint8_t *q = from + (size_t(std::clamp(y0 + (k >> 1), 0, fh - 1)) * fw + std::clamp(x0 + (k & 1), 0, fw - 1)) * 4;
				for (int i = 0; i < 4; i++) c[i] += part * q[i];
			}
			const double part = c[3] / 255 * alpha;
			uint8_t *to = &this->p[(size_t(py) * this->w + px) * 3];
			for (int i = 0; i < 3; i++) to[i] = uint8_t(std::lround(to[i] * (1 - part) + c[i] * part));
		}
	}
	/** PNG without packing it. */
	void Write(const std::string &name) const
	{
		static const std::vector<uint32_t> table = [] { std::vector<uint32_t> t(256); for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; t[i] = c; } return t; }();
		std::vector<uint8_t> raw, z = {0x78, 1};
		for (int y = 0; y < this->h; y++) { raw.push_back(0); raw.insert(raw.end(), this->p.begin() + long(y) * this->w * 3, this->p.begin() + long(y + 1) * this->w * 3); }
		uint32_t a = 1, b = 0;
		for (uint8_t v : raw) { a = (a + v) % 65521; b = (b + a) % 65521; }
		for (size_t i = 0; i < raw.size(); i += 65535) { const size_t n = std::min<size_t>(65535, raw.size() - i); z.push_back(i + n == raw.size()); for (uint16_t v : {uint16_t(n), uint16_t(~n)}) { z.push_back(uint8_t(v)); z.push_back(uint8_t(v >> 8)); } z.insert(z.end(), raw.begin() + long(i), raw.begin() + long(i + n)); }
		for (uint32_t v : {b, a}) { z.push_back(uint8_t(v >> 8)); z.push_back(uint8_t(v)); }
		std::ofstream out(name, std::ios::binary);
		out.write("\x89PNG\r\n\x1a\n", 8);
		auto chunk = [&](const char *kind, const std::vector<uint8_t> &data) {
			std::vector<uint8_t> all(kind, kind + 4);
			all.insert(all.end(), data.begin(), data.end());
			uint32_t c = ~0u;
			for (uint8_t v : all) c = table[(c ^ v) & 255] ^ (c >> 8);
			auto four = [&](uint32_t v) { for (int s = 24; s >= 0; s -= 8) out.put(char(v >> s)); };
			four(uint32_t(data.size())); out.write(reinterpret_cast<const char *>(all.data()), std::streamsize(all.size())); four(~c);
		};
		std::vector<uint8_t> head;
		for (uint32_t v : {uint32_t(this->w), uint32_t(this->h)}) for (int s = 24; s >= 0; s -= 8) head.push_back(uint8_t(v >> s));
		for (uint8_t v : {8, 2, 0, 0, 0}) head.push_back(v);
		chunk("IHDR", head); chunk("IDAT", z); chunk("IEND", {});
	}
};
/** A page on a canvas, as the game would do it. `pictures`: a folder with raw pictures for choices, which the picture script makes. */
[[maybe_unused]] static void Draw(Canvas &canvas, Atlas &atlas, const Page &page, const Sheet *sheet, const PageLook &look, int x, int y)
{
	Mesh mesh;
	do { atlas.Begin(1000); mesh = atlas.Weave(page); } while (!mesh.whole || mesh.turn != atlas.Turn());
	for (const Stroke &s : mesh.strokes) {
		if (s.piece < 0) { for (int i = s.from; i < s.from + s.count; i++) { const Quad &q = mesh.quads[size_t(i)]; canvas.Put(atlas.Pixels(), atlas.Side(), atlas.Side(), q.x + float(x), q.y + float(y), q.w, q.h, q.u, q.v, q.uw, q.vh, q.alpha); } continue; }
		const Element &p = page.items[size_t(s.piece)];
		std::vector<uint8_t> pixels;
		int w = 0, h = 0;
		if (p.kind == Element::Kind::Face) { rv::art::FaceArt f; f.parts = p.face->parts; f.colours[0] = rv::art::PaintOf(p.face->colours[0] % 16); f.colours[1] = rv::art::PaintOf(p.face->colours[1] % 16); f.width = w = int(s.w); f.height = h = int(s.h); pixels = rv::art::DrawFace(f); }
		else if (p.kind == Element::Kind::Graph && sheet) { SizeOf(p, atlas.Scale(), w, h); pixels = atlas.Graph(GraphOf(sheet->parts[size_t(p.part)], look), p.w, p.h)->pixels; }
		else if (p.kind == Element::Kind::View && sheet && sheet->parts[size_t(p.part)].image) { const Image &m = *sheet->parts[size_t(p.part)].image; w = m.wide; h = m.high; for (uint32_t c : m.pixels) for (int k : {16, 8, 0, 24}) pixels.push_back(uint8_t(c >> k)); }
		else if (p.kind == Element::Kind::Picture) { const char *folder = std::getenv("RV_PICTURES"); if (folder) if (std::ifstream in(std::string(folder) + "/" + p.name + ".raw", std::ios::binary); in) { pixels.assign((std::istreambuf_iterator<char>(in)), {}); w = 360; h = 270; if (pixels.size() != 360 * 270 * 4) pixels.clear(); } }
		else if (const char *story = p.kind == Element::Kind::Story || p.kind == Element::Kind::View ? std::getenv("RV_STORY") : nullptr) { std::ifstream in(story, std::ios::binary); pixels.assign((std::istreambuf_iterator<char>(in)), {}); w = 640; h = 360; if (pixels.size() != 640 * 360 * 4) pixels.clear(); } // Raw, 640 by 360.
		else if (p.kind == Element::Kind::Ride) { const char *folder = std::getenv("RV_PICTURES"); if (folder) if (std::ifstream in(std::string(folder) + "/" + RideFile(rv::Goods(), *p.ride) + ".raw", std::ios::binary); in) { pixels.assign((std::istreambuf_iterator<char>(in)), {}); const auto of = [](uint8_t n) { const rv::art::V3 c = rv::art::PaintOf(n); return std::array<float, 3>{float(c.x), float(c.y), float(c.z)}; }; pixels = DyeRide(pixels, {of(p.ride->colours[0]), p.ride->colours[1] == p.ride->colours[0] ? std::array<float, 3>{1, 1, 1} : of(p.ride->colours[1])}); w = RIDE_WIDE; h = RIDE_HIGH; } }
		if (pixels.empty()) { pixels.assign(64, 0); w = h = 4; for (int i = 0; i < 16; i++) { pixels[size_t(i) * 4] = 120; pixels[size_t(i) * 4 + 1] = 150; pixels[size_t(i) * 4 + 2] = 110; pixels[size_t(i) * 4 + 3] = 255; } }
		canvas.Put(pixels.data(), w, h, s.x + float(x), s.y + float(y), s.w, s.h, s.u * float(w), s.v * float(h), s.uw * float(w), s.vh * float(h), p.alpha);
	}
}
/** What is wrong with a page. Empty: nothing. */
[[maybe_unused]] static std::string Crooked(const Page &page, const Sheet *sheet)
{
	std::vector<const Element *> texts;
	for (const Element &i : page.items) {
		const double half = i.kind == Element::Kind::Text ? i.h * .5 : 0, y = i.kind == Element::Kind::Text ? i.y - half : i.y;
		const bool frame = i.kind == Element::Kind::Skin && i.skin == rv::art::Skin::Window;
		if (!frame && (i.x < -.5 || i.x + i.w > page.wide + 1.5)) return "outside the window: " + i.text + i.name + " " + std::to_string(int(i.kind)) + " skin " + std::to_string(int(i.skin)) + " " + std::to_string(i.x) + " + " + std::to_string(i.w);
		if (!i.body && !frame && (y < -.5 || y + i.h > page.high + 1.5)) return "above or below the window: " + i.text + i.name;
		if (i.kind == Element::Kind::Text) texts.push_back(&i);
	}
	for (size_t a = 0; a < texts.size(); a++) for (size_t b = a + 1; b < texts.size(); b++) {
		const Element &p = *texts[a], &q = *texts[b];
		if (p.layer != q.layer || p.body != q.body) continue;
		if (p.text == q.text && p.rgb != q.rgb) continue; // The shadow of a text on a sign.
		if (p.x + p.w > q.x + 1 && q.x + q.w > p.x + 1 && std::abs(p.y - q.y) < (p.h + q.h) * .3) return "two texts over each other: " + p.text + " / " + q.text;
	}
	for (const Hit &h : page.hits) if (h.w <= 0 || h.h <= 0 || h.x < -5 || h.x + h.w > page.wide + 5) return "a place for the mouse that is not there: " + (h.button ? h.button->text + h.button->icon : std::to_string(int(h.what)));
	if (sheet) {
		std::set<const Button *> known;
		for (const Hit &h : page.hits) if (h.button) known.insert(h.button);
		for (const Button &b : sheet->pages) if (!known.contains(&b)) return "a page that is not there: " + b.tip;
		for (const Part &p : sheet->parts) { for (const Button &b : p.buttons) if (!known.contains(&b)) return "a button that is not there: " + b.text + b.icon; for (const Row &r : p.rows) if (!r.cells.empty()) for (const Button &b : r.buttons) if (!known.contains(&b)) return "a button of a row that is not there: " + b.text + b.icon; }
	}
	return "";
}
/** Each window of the tests goes through this. Ends the test when its layout is wrong. */
[[maybe_unused]] static void Shown(const Sheet &sheet, const std::string &name)
{
	static Atlas atlas;
	if (sheet.gone) return;
	PageLook look;
	/* One with parts beside each other is wide, and must still work when it is not. */
	const double usual = std::any_of(sheet.parts.begin(), sheet.parts.end(), [](const Part &p) { return p.side != Part::Side::Whole || p.kind == Part::Kind::Book || p.kind == Part::Kind::Medals; }) ? WideOf(Window::NewGame) : 720;
	for (const double narrow : {usual / 720, 1.0, .62}) for (const bool pulls : {false, true}) {
		look.wide = 720 * narrow; look.pulls = pulls; look.tall = 900;
		const Page page = Lay(sheet, look, atlas);
		if (const std::string bad = Crooked(page, &sheet); !bad.empty()) { std::printf("LAYOUT of %s (%.0f wide): %s\n", name.c_str(), look.wide, bad.c_str()); std::fflush(stdout); if (!std::getenv("RV_GO_ON")) std::exit(1); }
		if (narrow == 1 && !pulls && std::getenv("RV_CUTS")) for (const Element &i : page.items) if (i.kind == Element::Kind::Text && i.text.size() > 3 && i.text.ends_with("...")) { std::printf("cut in %s: %s\n", name.c_str(), i.text.c_str()); }
	}
	const char *folder = std::getenv("RV_PNG"), *only = std::getenv("RV_ONLY");
	if (!folder || (only && ("," + std::string(only) + ",").find("," + name + ",") == std::string::npos)) return;
	look.pulls = false;
	look.wide = std::getenv("RV_WIDE") ? std::atof(std::getenv("RV_WIDE")) : usual;
	for (const rv::art::Mood mood : {rv::art::Mood::Day, rv::art::Mood::Evening}) {
		atlas.Set(std::getenv("RV_SCALE") ? std::atof(std::getenv("RV_SCALE")) : 4.0 / 3, mood);
		const Page page = Lay(sheet, look, atlas);
		Canvas canvas(int((page.wide + 40) * atlas.Scale()), int((page.high + 40) * atlas.Scale()), std::getenv("RV_GROUND") ? uint32_t(std::strtoul(std::getenv("RV_GROUND"), nullptr, 16)) : mood == rv::art::Mood::Day ? 0x7E9A5B : 0x2A3A44);
		Draw(canvas, atlas, page, &sheet, look, int(20 * atlas.Scale()), int(20 * atlas.Scale()));
		canvas.Write(std::string(folder) + "/" + name + (mood == rv::art::Mood::Day ? "" : "-dark") + ".png");
	}
	atlas.Set(4.0 / 3, rv::art::Mood::Day);
}

} // namespace rvui
