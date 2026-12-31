// Riverfold: the file of a server.
#include "rvserver/plan.h"
#include "rvui/typed.h"
#include "rv/paths.h"
#include <algorithm>

namespace rvserver {

using namespace rv;

namespace {

std::string Trim(const std::string &text)
{
	size_t from = 0, to = text.size();
	auto blank = [](char c) { return c == ' ' || c == '\t' || c == '\r'; };
	while (from < to && blank(text[from])) from++;
	while (to > from && blank(text[to - 1])) to--;
	return Cut(text, from, to - from);
}

struct Choice {
	const char *name, *usual, *help;
	std::string (*set)(Plan &plan, const std::string &value); ///< Gives what is wrong, or nothing.
};

std::string Number(const std::string &text, int32_t least, int32_t most, int32_t &out)
{
	const std::string t = Trim(text);
	bool good = !t.empty() && t.size() < 10;
	for (char c : t) good &= c >= '0' && c <= '9';
	const int64_t n = good ? NumberIn(t) : 0;
	if (!good || n < least || n > most) return "Give a number from " + std::to_string(least) + " to " + std::to_string(most) + ".";
	out = int32_t(n);
	return "";
}
std::string YesNo(const std::string &text, bool &out)
{
	const std::string t = rvui::Lower(Trim(text));
	if (t != "yes" && t != "no") return "Say yes or no.";
	out = t == "yes";
	return "";
}

const std::vector<Choice> &Choices()
{
	static const std::vector<Choice> all{
		{"Name", "Riverfold", "How the server is called in the list of games.", [](Plan &p, const std::string &v) { if (v.empty() || v.size() > 60) return std::string("Give a name of at most 60 letters."); p.name = v; return std::string(); }},
		{"Port", "28470", "Where players come in. A router must let TCP on this port through for players from outside.", [](Plan &p, const std::string &v) { return Number(v, 1, 65535, p.port); }},
		{"Players", "16", "At most so many people at the same time.", [](Plan &p, const std::string &v) { return Number(v, 1, 250, p.players); }},
		{"Companies", "8", "At most so many companies of players.", [](Plan &p, const std::string &v) { return Number(v, 1, 15, p.companies); }},
		{"Found at home", "yes", "Computers in the same home see it in their list by themselves.", [](Plan &p, const std::string &v) { return YesNo(v, p.home); }},
		{"Players find each other", "no", "When this server stops for good, one of the players can go on, and the others join there by themselves. For that, players who agree to it get each other's internet address.", [](Plan &p, const std::string &v) { return YesNo(v, p.introduces); }},
		{"Pause when empty", "yes", "Time stands still while nobody plays.", [](Plan &p, const std::string &v) { return YesNo(v, p.empty_pause); }},
		{"Save every", "10", "Minutes between saving by itself. It also saves when it stops.", [](Plan &p, const std::string &v) { return Number(v, 1, 1440, p.save_every); }},
		{"Keep", "5", "So many of those saves are kept, in turn.", [](Plan &p, const std::string &v) { return Number(v, 1, 50, p.keep); }},
		{"Again in", "0", "In this year of the game a new world begins. 0: never.", [](Plan &p, const std::string &v) { return Number(v, 0, 10000, p.again_in); }},
		{"Open", "", "The name of a saved game to begin with. Nothing: the newest one, and without any a new world.", [](Plan &p, const std::string &v) { p.open = v; return std::string(); }},
		{"World", "0", "The number of a new world. The same number and the same choices give the same land. 0: by chance.", [](Plan &p, const std::string &v) { int32_t n = 0; std::string no = Number(v, 0, 999999999, n); p.world = uint32_t(n); return no; }},
		{"Add-ons", "", "For a new world: the names of their folders in \"addons\", with a comma between them.", [](Plan &p, const std::string &v) {
			p.addons.clear();
			for (size_t at = 0; at <= v.size();) { size_t end = v.find(',', at); if (end == std::string::npos) end = v.size(); if (std::string one = Trim(Cut(v, at, end - at)); !one.empty()) p.addons.push_back(one); at = end + 1; }
			return std::string();
		}},
		{"Control", "no", "Whether another program on this computer may control the server: rv_server control. It needs a password: type \"password control\" at the server.", [](Plan &p, const std::string &v) { return YesNo(v, p.control); }},
		{"Control port", "28471", "Where that program calls.", [](Plan &p, const std::string &v) { return Number(v, 1, 65535, p.control_port); }},
		{"Control from everywhere", "no", "Also from other computers. Safer is no, and a tunnel such as SSH or a VPN: see Docs/server.md.", [](Plan &p, const std::string &v) { return YesNo(v, p.control_everywhere); }},
		{"Commands in the game", "no", "Whether a player with the password of the managers can type commands in the console of the game. See Docs/server.md.", [](Plan &p, const std::string &v) { return YesNo(v, p.managers_type); }},
		{"Log", "no", "Everything that the server tells also goes to log.txt. The chat of the players is in it.", [](Plan &p, const std::string &v) { return YesNo(v, p.log); }},
	};
	return all;
}

} // namespace

std::string ReadPlan(const std::string &text, Plan &out)
{
	Plan plan;
	int number = 0;
	size_t begin = text.starts_with("\xEF\xBB\xBF") ? 3 : 0; // Some editors put this before a text.
	for (size_t at = begin; at < text.size();) {
		size_t end = text.find('\n', at);
		if (end == std::string::npos) end = text.size();
		const std::string line = Trim(Cut(text, at, end - at));
		at = end + 1;
		number++;
		if (line.empty() || line[0] == '#') continue;
		const std::string where = "Line " + std::to_string(number) + ": ";
		const size_t is = line.find('=');
		if (is == std::string::npos) return where + "write a name, = and a value, or begin the line with #.";
		const std::string name = Trim(Cut(line, 0, is)), value = Trim(Cut(line, is + 1));
		const Choice *c = nullptr;
		for (const Choice &x : Choices()) if (rvui::Lower(x.name) == rvui::Lower(name)) c = &x;
		if (std::string no = c ? c->set(plan, value) : rvui::SetTyped(plan.shelf, name, value); !no.empty()) return where + (c ? std::string(c->name) + ": " : "") + no;
	}
	if (const std::string no = plan.shelf.map.Problem(); !no.empty()) return "The new world: " + no;
	if (plan.control && plan.control_port == plan.port) return "Port and Control port must be different.";
	out = std::move(plan);
	return "";
}

std::string FirstPlan()
{
	std::string s = "# The choices of this server. A line that begins with # is only read by people.\n# After a change: stop the server and start it again.\n# Passwords do not stand here. Type \"password\" at the server.\n";
	for (const Choice &c : Choices()) s += std::string("\n# ") + c.help + "\n" + c.name + " = " + c.usual + "\n";
	s += "\n# The land and the rules of a NEW world. \"rv_server settings\" shows them all. The rules of a world that runs change with \"set\".\nFrom west to east = 8 km\nFrom south to north = 8 km\nClimate = Mild\nFirst year = 1950\n";
	return s;
}

std::string AllSettings(const Plan &plan)
{
	std::string s;
	for (const rvui::Typed &t : rvui::TypedOf(plan.shelf)) s += "# " + t.help + " " + t.may + ".\n" + t.name + " = " + t.value + "\n\n";
	return s;
}

} // namespace rvserver
