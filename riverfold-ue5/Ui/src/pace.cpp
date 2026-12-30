// Riverfold: how long each part of the game takes.
#include "rvui/pace.h"
#include "rvui/makers.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace rvui {

using namespace rv;

struct About { const char *name, *tip; };
static const About ABOUT[] = {
	{"Whole picture", "From one picture to the next"},
	{"Game", "Everything that the game itself does for a picture: the parts below"},
	{"Preparing to draw", "The engine sorts what can be seen and tells the graphics card"},
	{"Graphics card", "Light, shadows and all surfaces"},
	{"Rules, one step", "Vehicles, towns, industries and money. It happens beside the picture"},
	{"Looking at a step", "Copies from the rules what the picture needs"},
	{"Going on to a step", "Shows the next step of the rules"},
	{"Sounds", "Which sounds are near, and how loud"},
	{"Sky", "Sun, clouds and weather"},
	{"Add-ons", "Models and pictures of add-ons"},
	{"Land", "New and changed squares of the land"},
	{"Roads and tracks", "New and changed roads, tracks, bridges and stations"},
	{"Buildings", "Houses and industries that come nearer"},
	{"Small things", "What stands along streets and tracks near the camera"},
	{"Trains, ships and aircraft", "Where each one is, and which model it shows"},
	{"Road traffic", "Buses, trucks, cars and people"},
	{"Smoke", "Of engines, ships and chimneys"},
	{"Moving models", "Puts everything that moves in its place in the picture"},
	{"Lines while drawing", "The proposal below the mouse, and colours on the land"},
	{"Plants", "Trees and fields"},
	{"Seeing through", "What becomes glass"},
	{"Grass", "Grass near the camera"},
	{"Mouse, keys and camera", "What the player does"},
	{"Drawing windows", "All windows, bars and names on the screen"},
	{"Working out windows", "What stands in the open windows. Often it happens beside the picture"},
};
static_assert(sizeof(ABOUT) / sizeof(ABOUT[0]) == size_t(Cost::COUNT));
const char *NameOf(Cost cost) { return cost < Cost::COUNT ? ABOUT[size_t(cost)].name : ""; }

/** Not one of these happens once in each picture. */
static bool Alone(Cost c) { return c == Cost::Rules || c == Cost::Copy || c == Cost::Sheets; }

void Pace::Spent(Cost cost, double ms) { if (cost < Cost::COUNT && ms > 0) this->open[size_t(cost)] += ms; }
void Pace::Once(Cost cost, double ms) { if (cost < Cost::COUNT && ms >= 0) this->rings[size_t(cost)].Add(ms); }
void Pace::Frame(double whole, double game, double draw, double card)
{
	this->open[size_t(Cost::Frame)] = whole; this->open[size_t(Cost::Game)] = game; this->open[size_t(Cost::Draw)] = draw; this->open[size_t(Cost::Card)] = card;
	for (size_t c = 0; c < this->rings.size(); c++) if (!Alone(Cost(c))) this->rings[c].Add(this->open[c]);
	this->open.fill(0);
}

PaceNow Pace::Now() const
{
	PaceNow now;
	const Ring &frames = this->rings[size_t(Cost::Frame)];
	size_t slowest = 0;
	for (size_t i = 1; i < frames.count; i++) if (frames.values[i] > frames.values[slowest]) slowest = i;
	for (size_t c = 0; c < this->rings.size(); c++) {
		const Ring &r = this->rings[c];
		PaceNow::Of &of = now.all[c];
		of.count = int(r.count);
		for (size_t i = 0; i < r.count; i++) { of.mean += r.values[i]; of.longest = std::max(of.longest, double(r.values[i])); }
		if (r.count) of.mean /= double(r.count);
		if (r.count && !Alone(Cost(c))) of.then = r.values[slowest]; // All rings of pictures go round together.
	}
	for (size_t i = 0; i < frames.count; i++) now.frames.push_back(frames.values[(frames.next + KEEP - frames.count + i) % KEEP]);
	return now;
}

static std::string Ms(double ms)
{
	char text[32];
	std::snprintf(text, sizeof(text), ms < 9.95 ? "%.1f ms" : "%.0f ms", std::clamp(ms, 0.0, 999999.0));
	return text;
}

Sheet MakeSpeeds(const PaceNow &now, const Ask &ask)
{
	Sheet s;
	if (!Makers(ask)) { s.gone = true; return s; }
	s.title = "How long everything takes"; s.icon = "Clock"; s.company = ask.company;
	const PaceNow::Of &frame = now[Cost::Frame];
	if (frame.count < 2) {
		Part none;
		none.rows.push_back(Sentence("Nothing has been measured yet. It begins as soon as a game is shown.", Tone::Dim));
		s.parts.push_back(none);
		return s;
	}
	Part facts;
	facts.kind = Part::Kind::Facts;
	facts.rows.push_back(Fact("Pictures in a second", Say(Count(int64_t(std::lround(1000 / std::max(0.01, frame.mean)))))));
	facts.rows.push_back(Fact("The slowest picture", Say(Ms(frame.longest), frame.longest > 3 * frame.mean ? Tone::Warning : Tone::Normal)));
	/* These three work at the same time, so the longest of them decides. */
	Cost most = Cost::Game;
	for (const Cost c : {Cost::Draw, Cost::Card}) if (now[c].mean > now[most].mean) most = c;
	facts.rows.push_back(Fact("The speed depends on", Say(NameOf(most))));
	s.parts.push_back(std::move(facts));

	Part graph;
	graph.kind = Part::Kind::Graph; graph.title = "The last pictures, in milliseconds";
	Line line;
	line.name = "Whole picture";
	/* Two beside each other become the longer one: a slow picture must not disappear. */
	const size_t from = now.frames.size() % 2;
	for (size_t i = from; i + 1 < now.frames.size(); i += 2) line.values.push_back(std::max(now.frames[i], now.frames[i + 1]));
	graph.along.assign(line.values.size(), "");
	graph.lines.push_back(std::move(line));
	s.parts.push_back(std::move(graph));

	auto table = [&](const char *title, Cost first, Cost last, bool steps) {
		Part t;
		t.kind = Part::Kind::Table; t.title = title;
		t.columns = {Title(ask, 0, "Part", "Trains, ships and aircraft", false, true), Title(ask, 0, "Usually", "999 ms", true), Title(ask, 0, "Longest", "999 ms", true)};
		if (!steps) t.columns.push_back(Title(ask, 0, "In the slowest", "999 ms", true));
		std::vector<Cost> order;
		for (int c = int(first); c <= int(last); c++) if (now[Cost(c)].count) order.push_back(Cost(c));
		if (!steps && first != Cost::Frame) std::stable_sort(order.begin(), order.end(), [&](Cost a, Cost b) { return now[a].mean > now[b].mean; });
		for (const Cost c : order) {
			const PaceNow::Of &of = now[c];
			Row r;
			r.key = uint64_t(c);
			Cell name = Say(NameOf(c));
			name.tip = ABOUT[size_t(c)].tip;
			r.cells = {name, Say(Ms(of.mean), of.mean < 0.05 ? Tone::Dim : Tone::Normal), Say(Ms(of.longest), of.longest < 0.05 ? Tone::Dim : Tone::Normal)};
			if (!steps) r.cells.push_back(Say(Ms(of.then), of.then < 0.05 ? Tone::Dim : of.then > 8 && of.then > 3 * of.mean ? Tone::Warning : Tone::Normal));
			t.rows.push_back(std::move(r));
		}
		t.total = int32_t(t.rows.size());
		if (t.total) s.parts.push_back(std::move(t));
	};
	table("At the same time", Cost::Frame, Cost::Card, false);
	table("Beside the picture", Cost::Rules, Cost::Copy, true);
	table("What the game does for a picture", Cost::Trains, Cost::Windows, false);
	table("When it is needed", Cost::Sheets, Cost::Sheets, true);

	Part tools;
	tools.kind = Part::Kind::Buttons;
	Act copy;
	copy.copy = PlainText(s); copy.done = "Copied. You can paste it anywhere.";
	tools.buttons.push_back(Press(4, "Copy", "Copy as text", "Put all these names and values on the clipboard", copy));
	s.parts.insert(s.parts.begin() + 1, std::move(tools));
	return s;
}

} // namespace rvui
