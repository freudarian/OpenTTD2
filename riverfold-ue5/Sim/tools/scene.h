// Riverfold: what the programs share that make saved games for pictures (scenes.cpp here, looks.cpp in Ui/tools).
// Beside the saved games they write FOLDER/scenes.txt, with a line for each picture:
//     saved game, what happens, x, y, direction of the camera, metres to it, its slope, the most seconds until it has happened, and maybe the name of the picture and what the game does first.
// What happens is one of the words of rv::Happened (rv/test/scene.h): the game asks the same question. What the game can do first stands in RvChecks.cpp, part "scenes".
// And FOLDER/list.txt says what each picture should show, after the date in the game.
#pragma once
#include "../tests/common.h"
#include "rv/route.h"
#include "rv/save.h"
#include "rv/test/scene.h"
#include <fstream>

static std::string folder, list;
struct Told { std::string save, name, shows; };
static std::vector<Told> told;
static std::map<std::string, std::string> dates; ///< Of the saved games, because trees and grass have the colours of the season.
static void Write(const std::string &name, const std::vector<uint8_t> &bytes) { std::ofstream(folder + "/" + name + ".riverfold", std::ios::binary).write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size())); }
static std::vector<uint8_t> Packed(const World &w) { return Pack(*w.Freeze(), {}, 1, Threads); }
static void Picture(const std::string &save, const char *what, Vec2 p, double turn, double far, double slope, double seconds, const std::string &name = {}, const std::string &first = {}, const std::string &shows = {})
{
	char line[400];
	std::snprintf(line, sizeof line, "%s %s %.1f %.1f %.0f %.0f %.0f %.0f %s %s\n", save.c_str(), what, p.x, p.y, turn, far, slope, seconds, name.c_str(), first.c_str());
	list += line;
	if (!name.empty()) told.push_back({save, name, shows});
}
static void Lists()
{
	std::ofstream(folder + "/scenes.txt", std::ios::binary) << list;
	if (told.empty()) return;
	std::ofstream file(folder + "/list.txt", std::ios::binary);
	for (const Told &t : told) file << t.name << ": (" << dates[t.save] << ") " << t.shows << "\n";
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
static uint32_t Shed(World &w, Vec2 p) { const Result r = w.Do({1, BuildRoads{{RoadTool::Yard, Mm(p.x), Mm(p.y), Rule::Auto, true}}}, Threads); return r.ok ? r.id : 0; }
/** Builds a whole line where the land allows it. @param steps Gets one more for each part, to undo. @return Its edges, or nothing. */
static std::vector<uint32_t> Lay(World &w, const RouteWish &wish, int *steps = nullptr)
{
	const Route route = FindRoute(w.land, *w.Net(), *w.Around(1), wish);
	std::vector<uint32_t> made;
	Vec2 from = wish.a;
	for (Draft d : route.drafts) {
		const std::set<uint32_t> before = [&] { std::set<uint32_t> s; for (const EdgePtr &e : w.Net()->edges) if (e) s.insert(e->id); return s; }();
		d.ax = Mm(from.x); d.ay = Mm(from.y);
		const Result r = w.Do({1, Build{d}}, Threads);
		if (!r.ok) return {};
		if (steps) ++*steps;
		from = r.end.XY();
		for (const EdgePtr &e : w.Net()->edges) if (e && !before.contains(e->id)) made.push_back(e->id);
	}
	return made;
}
/** A place in the desert with nothing on it but its own ground. */
static std::optional<Vec2> Sand(const World &w)
{
	const Vec2 reach = w.Map()->Half() - Vec2{500, 500};
	for (int k = 0; k < 20000 && w.Map()->Choices().climate == Climate::South; k++) {
		const Vec2 p{(Hash01(k, 1, 9) * 2 - 1) * reach.x, (Hash01(k, 2, 9) * 2 - 1) * reach.y};
		bool good = true;
		for (int i = 0; i < 25 && good; i++) { const double x = p.x + (i % 5 - 2) * 80, y = p.y + (i / 5 - 2) * 80; good = w.land.Water(x, y) == Terrain::NO_WATER && w.Map()->GroundAt(x, y, w.land.Height(x, y)).desert > 0.9; }
		for (auto &[id, i] : w.Money()->industries) good &= i.site->Distance(p) > 300;
		if (good && w.Net()->Near(p.x - 200, p.y - 200, p.x + 200, p.y + 200).empty() && w.Homes()->Near(p - Vec2{250, 250}, p + Vec2{250, 250}).empty()) return p;
	}
	return {};
}
/** Goes on until it happens, and saves the world as it was a while before. Where: the place, once it has happened. */
static void Record(const std::string &name, const char *what, World &w, int most, const std::function<Vec2()> &where, double turn, double far, double slope, const std::string &picture = {}, const std::string &shows = {})
{
	constexpr int EVERY = 400; // 20 seconds.
	const Parallel threads = Threads;
	std::vector<uint8_t> before, last = Packed(w);
	int from = 0, tick = 0;
	Vec2 p;
	for (; tick < most; tick++) {
		p = where();
		if (Happened(w, what, p)) break;
		if (tick % EVERY == 0 && tick) { before = std::move(last); last = Packed(w); from = tick - EVERY; }
		w.Step(&threads);
		w.changed.clear();
	}
	if (before.empty()) before = std::move(last);
	std::string why;
	const auto again = Unpack(before, Threads, why, {}, w.Map());
	Check(tick < most && again && !Happened(*again, what, p), name + ": it is saved before it happens " + why, (tick - from) * World::STEP);
	if (!again) return;
	for (int i = from; i < tick; i++) again->Step(&threads);
	Check(Happened(*again, what, p), name + ": and it happens again after that");
	/* Not from inside or behind a building, when the camera is lower than most of them. */
	const bool low = far * Sin(-slope * PI / 180) < 20;
	const auto hidden = [&](double way) { const Vec2 back{-Cos(way * PI / 180), -Sin(way * PI / 180)}; for (double s = 2; low && s < far + 10 && w.Homes(); s += 2) if (w.Homes()->At(p + back * s, 1)) return true; return false; };
	for (int k = 0; k < 24 && hidden(turn); k++) turn += 15;
	Check(!hidden(turn), name + ": the camera sees it");
	Write(name, before);
	dates[name] = TextOf(w.Money()->Today());
	Picture(name, what, p, turn, far, slope, (tick - from) * World::STEP + 15, picture, picture.empty() ? "" : "clean", shows);
}
