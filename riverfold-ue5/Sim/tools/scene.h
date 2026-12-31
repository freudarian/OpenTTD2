// Riverfold: what the programs share that make saved games for pictures (scenes.cpp here, looks.cpp in Ui/tools).
// Beside the saved games they write FOLDER/scenes.txt, with a line for each picture:
//     saved game, what happens, x, y, direction of the camera, metres to it, its slope, the most seconds until it has happened, and maybe the name of the picture and what the game does first.
// What happens is one of the words of rv::Happened (rv/scene.h): the game asks the same question. What the game can do first stands in RvChecks.cpp, part "scenes".
// And FOLDER/list.txt says what each picture should show.
#pragma once
#include "../tests/common.h"
#include "rv/save.h"
#include "rv/scene.h"
#include <fstream>

static std::string folder, list, told;
static void Write(const std::string &name, const std::vector<uint8_t> &bytes) { std::ofstream(folder + "/" + name + ".riverfold", std::ios::binary).write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size())); }
static std::vector<uint8_t> Packed(const World &w) { return Pack(*w.Freeze(), {}, 1, Threads); }
static void Picture(const std::string &save, const char *what, Vec2 p, double turn, double far, double slope, double seconds, const std::string &name = {}, const std::string &first = {}, const std::string &shows = {})
{
	char line[400];
	std::snprintf(line, sizeof line, "%s %s %.1f %.1f %.0f %.0f %.0f %.0f %s %s\n", save.c_str(), what, p.x, p.y, turn, far, slope, seconds, name.c_str(), first.c_str());
	list += line;
	if (!name.empty()) told += name + ": " + shows + "\n";
}
static void Lists()
{
	std::ofstream(folder + "/scenes.txt", std::ios::binary) << list;
	if (!told.empty()) std::ofstream(folder + "/list.txt", std::ios::binary) << told;
}
static World Begin(uint32_t seed, Climate climate, int year, int size = 8)
{
	MapChoices c;
	c.seed = seed; c.width = c.depth = size; c.climate = climate; c.first_year = year;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::FirstYear] = year; g.settings[Setting::Rivals] = 0; g.settings[Setting::Disasters] = 0; g.settings[Setting::Unlimited] = 1;
	return World(g, Threads);
}
