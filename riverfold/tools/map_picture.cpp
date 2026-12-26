/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file map_picture.cpp Draws a new map as a picture, to see what the settings do without starting the game. */

#include "../src/sim/height_picture.h"
#include "../src/sim/town_list.h"
#include "../src/sim/industry.h"
#include "../src/sim/map_plan.h"

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>

using namespace rf;

namespace {

struct Colour { double r, g, b; };

Colour Mix(Colour a, Colour b, double t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }

Colour LandColour(const MapPlan &plan, Vec2 p, double height)
{
	/* The game adds noise to this line, see Land::SnowAt(). */
	if (height > plan.SnowLine() && plan.CoverAt(p) != GroundCover::Water && plan.CoverAt(p) != GroundCover::Field) return plan.CoverAt(p) == GroundCover::Wood ? Colour{168, 184, 176} : Colour{236, 240, 246};
	static constexpr Colour CROPS[9] = {{122, 92, 62}, {134, 104, 66}, {116, 128, 66}, {104, 142, 62}, {128, 158, 70}, {164, 170, 82}, {196, 178, 88}, {206, 184, 104}, {176, 156, 96}};
	switch (plan.CoverAt(p)) {
		case GroundCover::Water: return {};
		case GroundCover::Shore: return {214, 200, 154};
		case GroundCover::Field: return CROPS[plan.FieldAt(p)->crop];
		case GroundCover::Wood: return plan.ZoneShare(p, LandZone::Rainforest) > 0.5 ? Colour{34, 88, 40} : plan.Settings().climate == Climate::Toyland ? Colour{244, 170, 204} : Colour{58, 96, 52};
		case GroundCover::Desert: return {222, 196, 134};
		case GroundCover::Rocks: return {146, 142, 134};
		case GroundCover::Rough: return {140, 146, 88};
		default: return Mix({126, 162, 84}, {172, 160, 122}, Smooth(20, 260, height));
	}
}

} // namespace

/** map_picture FILE.ppm [seed=N] [width=KM] [height=KM] [metres=PER PIXEL] [x=M z=M side=M] [terrain=N] [climate=N] [snow=N] [desert=N] [highest=N] [roughness=N] [shape=N] [variety=N] [sea=N] [sides=N] [rivers=N] [towns=N] [industries=N] [trees=N] [land=N level=N] [picture=FILE turns=N] [list=FILE] */
int main(int argc, char **argv)
{
	if (argc < 2) {
		std::cerr << "Give the name of a .ppm file, and then settings such as seed=5 width=8 height=8 terrain=3\n";
		return 1;
	}
	auto value = [&](const char *name, double standard) {
		const size_t length = std::strlen(name);
		for (int i = 2; i < argc; i++) {
			if (std::strncmp(argv[i], name, length) == 0 && argv[i][length] == '=') return std::atof(argv[i] + length + 1);
		}
		return standard;
	};
	MapSettings s;
	auto choose = [&](const char *name, auto &setting) { setting = static_cast<std::remove_reference_t<decltype(setting)>>(static_cast<int>(value(name, static_cast<double>(setting)))); };
	choose("terrain", s.terrain); choose("climate", s.climate); choose("snow", s.snow_percent); choose("desert", s.desert_percent); choose("highest", s.highest_level); choose("roughness", s.roughness); choose("shape", s.shape); choose("variety", s.variety);
	choose("sea", s.sea); choose("sides", s.sea_sides); choose("rivers", s.rivers); choose("length", s.river_length); choose("bends", s.river_bends); choose("wetlands", s.wetlands); choose("towns", s.towns);
	choose("industries", s.industries); choose("trees", s.trees); choose("names", s.town_names); choose("land", s.land); choose("level", s.flat_level); choose("refinery", s.refinery_distance);
	const MapSize size{static_cast<int>(value("width", 8)), static_cast<int>(value("height", value("width", 8)))};
	if (!s.IsValid() || !IsValid(size)) {
		std::cerr << "These settings are not possible\n";
		return 1;
	}
	const int turns = static_cast<int>(value("turns", 0));
	std::optional<HeightPicture> picture;
	for (int i = 2; i < argc; i++) {
		if (std::strncmp(argv[i], "picture=", 8) != 0) continue;
		std::ifstream file(argv[i] + 8, std::ios::binary);
		const std::vector<uint8_t> data{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
		std::string error;
		picture = ReadHeightPicture(data, error);
		if (!picture) {
			std::cerr << error << '\n';
			return 1;
		}
		UsePicture(s, size, *picture, turns);
	}
	for (int i = 2; i < argc; i++) {
		if (std::strncmp(argv[i], "list=", 5) != 0) continue;
		std::ifstream file(argv[i] + 5, std::ios::binary);
		const std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
		std::string error;
		const auto towns = ReadTownList(text, error);
		if (!towns) {
			std::cerr << error << '\n';
			return 1;
		}
		UseTownList(s, size, *towns, picture ? &*picture : nullptr, turns);
	}
	const auto start = std::chrono::steady_clock::now();
	const MapPlan plan(static_cast<uint32_t>(value("seed", 1)), size, s);
	const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();

	const double x0 = value("x", 0), z0 = value("z", 0);
	const double side_x = value("side", size.width * 1024.0), side_z = value("side", size.height * 1024.0);
	const double step = value("metres", side_x / 1024);
	const int w = static_cast<int>(side_x / step), h = static_cast<int>(side_z / step);
	std::vector<unsigned char> pixels(static_cast<size_t>(w) * static_cast<size_t>(h) * 3);
	auto put = [&](int x, int y, Colour c) {
		if (x < 0 || y < 0 || x >= w || y >= h) return;
		unsigned char *p = &pixels[(static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * 3];
		p[0] = static_cast<unsigned char>(std::clamp(c.r, 0.0, 255.0));
		p[1] = static_cast<unsigned char>(std::clamp(c.g, 0.0, 255.0));
		p[2] = static_cast<unsigned char>(std::clamp(c.b, 0.0, 255.0));
	};
	double steepest = 0, slopes = 0, top = 0;
	size_t dry = 0, steep = 0, covers[7] = {};
	for (int y = 0; y < h; y++) {
		for (int x = 0; x < w; x++) {
			const Vec2 p{x0 + (x + 0.5) * step, z0 + (h - y - 0.5) * step};
			const MapPlan::Ground g = plan.At(p);
			if (g.IsWet()) {
				put(x, y, Mix({96, 156, 186}, {38, 84, 132}, Smooth(0, 12, g.water - g.height)));
				continue;
			}
			const double d = std::max(4.0, step);
			const Vec2 up{plan.At(p + Vec2{d, 0}).height - g.height, plan.At(p + Vec2{0, d}).height - g.height};
			const double slope = Length(up) / d;
			dry++;
			slopes += slope;
			steep += slope > 0.25;
			covers[static_cast<size_t>(plan.CoverAt(p))]++;
			steepest = std::max(steepest, slope);
			top = std::max(top, g.height);
			const double light = std::clamp(1.0 + (up.x - up.z) / d * 1.6, 0.45, 1.5);
			const Colour c = LandColour(plan, p, g.height);
			put(x, y, {c.r * light, c.g * light, c.b * light});
		}
	}
	auto disc = [&](Vec2 p, double radius, Colour c, bool ring) {
		const int cx = static_cast<int>((p.x - x0) / step), cy = h - 1 - static_cast<int>((p.z - z0) / step);
		const double r = std::max(2.0, radius / step);
		for (int y = -static_cast<int>(r); y <= r; y++) {
			for (int x = -static_cast<int>(r); x <= r; x++) {
				const double away = std::sqrt(x * x + y * y);
				if (away <= r && (!ring || away > r - 1.6)) put(cx + x, cy + y, c);
			}
		}
	};
	static constexpr Colour KINDS[] = {{250, 250, 250}, {200, 200, 200}, {20, 20, 20}, {250, 230, 60}, {170, 110, 50}, {20, 70, 20}, {120, 50, 140}, {240, 60, 200}, {240, 140, 30}, {70, 90, 170}, {90, 60, 90}, {250, 210, 90}, {150, 50, 30}, {255, 170, 170}, {225, 225, 170}, {90, 200, 220}, {255, 200, 0}, {200, 160, 0},
		{255, 255, 180}, {255, 90, 90}, {230, 230, 230}, {60, 150, 110}, {150, 230, 255}, {40, 90, 255}, {240, 140, 30}, {255, 170, 170}, {120, 200, 255}, {0, 0, 200}, {90, 60, 20},
		{255, 150, 200}, {200, 60, 160}, {60, 160, 70}, {70, 30, 15}, {255, 60, 60}, {210, 20, 40}, {250, 200, 40}, {255, 140, 30}, {150, 230, 245}, {170, 100, 30}, {245, 245, 255}};
	static_assert(std::size(KINDS) == INDUSTRY_KINDS);
	for (const TownSite &t : plan.Towns()) disc(t.centre, t.radius, t.city ? Colour{200, 40, 40} : Colour{180, 90, 80}, false);
	for (const IndustrySite &i : plan.Industries()) {
		disc(i.pos, std::max(i.radius, step * 3.5), KINDS[static_cast<size_t>(i.kind)], false);
		disc(i.pos, std::max(i.radius, step * 3.5) + step, {255, 255, 255}, true);
	}
	for (const Building &b : plan.Buildings()) {
		if (b.kind == BuildingKind::Lighthouse) disc(b.pos, step * 3, {255, 60, 60}, false);
		if (b.kind == BuildingKind::Transmitter) disc(b.pos, step * 3, {60, 255, 255}, false);
	}
	if (value("trees_too", 0) != 0) {
		for (int bz = static_cast<int>(z0 / 128); bz * 128 < z0 + side_z; bz++) {
			for (int bx = static_cast<int>(x0 / 128); bx * 128 < x0 + side_x; bx++) {
				for (const Tree &t : plan.TreesIn(bx, bz)) disc(t.pos, 3 * t.size, t.kind == 0 ? Colour{120, 150, 90} : t.kind == 1 ? Colour{36, 74, 34} : Colour{70, 100, 40}, false);
			}
		}
	}
	std::ofstream file(argv[1], std::ios::binary);
	file << "P6\n" << w << ' ' << h << "\n255\n";
	file.write(reinterpret_cast<const char *>(pixels.data()), static_cast<std::streamsize>(pixels.size()));

	std::cout << "Made in " << took << " s. Land " << 100.0 * static_cast<double>(dry) / (w * h) << "%, average slope " << 100 * slopes / static_cast<double>(dry) << "%, steeper than 25%: "
		<< 100.0 * static_cast<double>(steep) / static_cast<double>(dry) << "% of the land, steepest " << 100 * steepest << "%, highest " << top - Land::WATER_LEVEL << " m\n"
		<< plan.Rivers().size() << " rivers, " << plan.Lakes().size() << " lakes, " << plan.Towns().size() << " towns, " << plan.Industries().size() << " industries, " << plan.Fields().size() << " fields\n";
	static constexpr const char *COVERS[] = {"grass", "rough", "rocks", "fields", "woods", "shore"};
	for (size_t i = 0; i < std::size(COVERS); i++) std::cout << COVERS[i] << ' ' << 100.0 * static_cast<double>(covers[i]) / static_cast<double>(dry) << "%, ";
	int counts[static_cast<size_t>(IndustryKind::End)] = {};
	for (const IndustrySite &i : plan.Industries()) counts[static_cast<size_t>(i.kind)]++;
	for (size_t i = 0; i < std::size(counts); i++) std::cout << GetIndustrySpec(static_cast<IndustryKind>(i)).name << ' ' << counts[i] << (i + 1 < std::size(counts) ? ", " : "\n");
	for (size_t i = 0; i < std::min<size_t>(8, plan.Towns().size()); i++) std::cout << plan.Towns()[i].name << ' ' << plan.Towns()[i].people << (plan.Towns()[i].city ? " city" : "") << "; ";
	std::cout << '\n';
	return file ? 0 : 1;
}
