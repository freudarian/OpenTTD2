// Riverfold: writes the skins, icons, faces and graphs as raw pixels, for tools/windows.py, which puts pictures of windows together without Unreal.
// Reads lines from standard input:  skin <number> <scale> <evening> <rrggbb>  |  icon <name> <size> <badge> <rrggbb> <evening>  |  face <width> <colour 1> <colour 2> <ten numbers>
//                                   graph <width> <height> <scale> <evening> <bars> <chosen> <lines>, then for each line: <rrggbb> <values> <value...>  |  sign <number> <rrggbb> <size>  |  barbutton <scene> <press> <scale> <size> <evening> <rrggbb>  |  ledge <length> <scale> <evening>  |  glyph <number> <rrggbb> <size>
// Writes for each: a line with width, height, two numbers and the ticks of a graph, then the pixels.
#include "rvart/bar.h"
#include "rvart/face.h"
#include "rvart/icon.h"
#include "rvart/panel.h"
#include <cmath>
#include <cstdio>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
using namespace rv::art;

static V3 Hex(std::istream &in) { std::string s; in >> s; return Rgb(static_cast<uint32_t>(std::stoul(s, nullptr, 16))); }
static void Send(int w, int h, double a, double b, const std::string &more, const std::vector<uint8_t> &px) { std::printf("%d %d %.17g %.17g%s\n", w, h, a, b, more.c_str()); std::fwrite(px.data(), 1, px.size(), stdout); }

int main()
{
	std::string line;
	while (std::getline(std::cin, line)) {
		std::istringstream in(line); std::string what; in >> what;
		if (what == "skin") {
			SkinArt s; int n = 0, evening = 0; in >> n >> s.scale >> evening; s.skin = static_cast<Skin>(n); s.mood = evening ? Mood::Evening : Mood::Day; s.accent = Hex(in);
			const SkinPicture p = DrawSkin(s); Send(p.side, p.side, p.corner, p.out, "", p.pixels);
		} else if (what == "icon") {
			IconArt a; std::string name; int badge = 0, evening = 0; in >> name >> a.size >> badge; a.badge = static_cast<Badge>(badge); a.accent = Hex(in); in >> evening; a.edge = PaletteOf(evening ? Mood::Evening : Mood::Day).edge;
			bool found = false; for (int i = 0; i < static_cast<int>(Icon::End) && !found; i++) if (name == NameOf(static_cast<Icon>(i))) { a.icon = static_cast<Icon>(i); found = true; }
			if (!found) std::fprintf(stderr, "no icon %s\n", name.c_str());
			Send(a.size, a.size, 0, 0, "", DrawIcon(a));
		} else if (what == "face") {
			FaceArt a; in >> a.width; a.height = a.width * 5 / 4; a.colours[0] = Hex(in); a.colours[1] = Hex(in); for (auto &p : a.parts) { int v = 0; in >> v; p = static_cast<uint8_t>(v); }
			Send(a.width, a.height, 0, 0, "", DrawFace(a));
		} else if (what == "graph") {
			GraphArt g; int evening = 0, bars = 0, n = 0; in >> g.width >> g.height >> g.scale >> evening >> bars >> g.chosen >> n; g.mood = evening ? Mood::Evening : Mood::Day; g.bars = bars != 0;
			for (int i = 0; i < n; i++) { GraphArt::Line l; l.colour = Hex(in); int m = 0; in >> m; for (int k = 0; k < m; k++) { std::string v; in >> v; l.values.push_back(v == "-" ? std::numeric_limits<double>::quiet_NaN() : std::stod(v)); } g.lines.push_back(l); }
			const GraphPicture p = DrawGraph(g); std::ostringstream t; t.precision(17); for (const auto &k : p.ticks) t << ' ' << k.value << ' ' << k.y;
			Send(g.width, g.height, p.left, p.step, t.str(), p.pixels);
		} else if (what == "sign") {
			int n = 0, size = 0; in >> n; const V3 c = Hex(in); in >> size; Send(size, size, 0, 0, "", DrawGraphSign(n, c, size));
		} else if (what == "barbutton") {
			BarArt b; int scene = 0, press = 0, evening = 0; in >> scene >> press >> b.scale >> b.size >> evening; b.scene = static_cast<Scene>(scene); b.press = static_cast<Press>(press); b.mood = evening ? Mood::Evening : Mood::Day; b.accent = Hex(in);
			const BarPicture p = DrawBarButton(b); std::ostringstream t; t.precision(17); for (double v : {p.wide, p.high, p.icon_x, p.icon_y, p.icon, p.key_x, p.key_y}) t << ' ' << v;
			Send(p.width, p.height, p.x, p.y, t.str(), p.pixels);
		} else if (what == "ledge") {
			double length = 0, scale = 1; int evening = 0; in >> length >> scale >> evening; const LedgePicture p = DrawBarLedge(length, scale, evening ? Mood::Evening : Mood::Day); Send(p.width, p.height, p.out, 0, "", p.pixels);
		} else if (what == "glyph") {
			int n = 0, size = 0; in >> n; const V3 c = Hex(in); in >> size; Send(size, size, 0, 0, "", DrawGlyph(static_cast<Glyph>(n), c, size));
		}
		std::fflush(stdout);
	}
}
