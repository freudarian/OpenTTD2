// Riverfold: for makers of stories and rivals. See Docs/scripts.md.
//   rv_script story.txt [more.txt ...]      says what is wrong and in which line
//   rv_script words [story|rival]           everything that a script can ask and do
//   rv_script play story.txt [years]        plays it in a small game with computer companies, and shows its notes, pages and news
#include "rv/world.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>

using namespace rv;

static bool Read(const char *path, std::vector<std::string> &lines)
{
	std::ifstream in(path, std::ios::binary);
	if (!in) { std::printf("%s cannot be opened\n", path); return false; }
	std::stringstream all;
	all << in.rdbuf();
	lines = LinesOf(all.str());
	return true;
}

static void Words(int kinds)
{
	std::printf("| When | Gives | |\n| --- | --- | --- |\n");
	for (int e = 0; e < int(Event::COUNT); e++) if (const EventSpec &s = SpecOf(Event(e)); s.kinds & kinds) std::printf("| `on %s` | %s | %s |\n", s.name, s.gives, s.help);
	std::printf("\n| Word | | Work |\n| --- | --- | --- |\n");
	for (int w = 0; w < int(Word::COUNT); w++) if (const WordSpec &s = SpecOf(Word(w)); s.kinds & kinds) {
		std::string p;
		for (const char *c = s.parameters; *c; c++) if (*c == '=' && c[1] == '[') { p += "=[]"; c += 2; } else if (*c == ' ') p += ", "; else if (*c != '$' && *c != '*' && *c != '[' && *c != ']') p += *c;
		std::printf("| `%s(%s)` | %s | %d |\n", s.name, p.c_str(), s.help, s.work);
	}
}

static int Play(const char *path, int years)
{
	const Parallel here = [](int n, const std::function<void(int)> &work) { for (int i = 0; i < n; i++) work(i); };
	PutScript put;
	if (!Read(path, put.lines)) return 1;
	MapChoices c;
	c.seed = 11;
	NewGame g;
	g.map = MapPlan::Make(c, here);
	g.settings[Setting::FirstYear] = 1950; g.settings[Setting::Rivals] = 2; g.settings[Setting::RivalMonths] = 1;
	World w(g, here);
	const Result r = w.Do({0, ScriptCommand{put}, 0}, here);
	if (!r.ok) { std::printf("%s\n", r.message.c_str()); return 1; }
	const bool story = w.Written().all.at(r.id).program->kind == ScriptKind::Story;
	if (story) w.Do({0, StoryCommand{BeginStory{1950, true, {}}}, 1}, here);
	uint32_t news = 0;
	size_t notes = 0;
	std::set<uint32_t> pages;
	for (int i = 0; i < World::MONTH * 12 * years; i++) {
		w.Step(); w.changed.clear();
		if (i % 20) continue;
		const Script &s = w.Written().all.at(r.id);
		for (const News &n : w.Money()->news) if (n.id >= news) { news = n.id + 1; if (n.kind == NewsKind::Message || n.kind == NewsKind::GoalDone || n.kind == NewsKind::GoalFailed || n.kind == NewsKind::StoryWon || n.kind == NewsKind::StoryLost) std::printf("%s  news  %s\n", TextOf(DateOf(n.day)).c_str(), n.text.c_str()); }
		for (; notes < s.notes.size() && s.notes.size() < Script::NOTES; notes++) std::printf("%s  %s  %s\n", TextOf(DateOf(s.notes[notes].day)).c_str(), s.notes[notes].line ? ("line " + std::to_string(s.notes[notes].line)).c_str() : "note", s.notes[notes].text.c_str());
		for (uint32_t id : s.pages) if (pages.insert(id).second) {
			const StoryPage &p = w.Tale().pages.at(id);
			std::printf("%s  page  %s\n", TextOf(w.Money()->Today()).c_str(), p.title.c_str());
			for (const std::string &t : p.text) std::printf("      %s\n", t.c_str());
			for (const PageButton &b : p.buttons) std::printf("      [%s]\n", b.text.c_str());
		}
	}
	for (auto &[id, o] : w.Others().all) if (w.Written().all.at(r.id).company == id) std::printf("%s has %zu lines, and is worth %s.\n", w.Money()->companies.at(id).name.c_str(), o.lines.size(), MoneyText(ValueOf(w.Money()->companies.at(id), {})).c_str());
	return 0;
}

int main(int count, char **args)
{
	if (count < 2) { std::printf("rv_script FILE ...\nrv_script words [story|rival]\nrv_script play FILE [years]\n"); return 2; }
	if (!std::strcmp(args[1], "words")) { Words(count < 3 ? 3 : !std::strcmp(args[2], "story") ? 1 : 2); return 0; }
	if (!std::strcmp(args[1], "play")) return count < 3 ? 2 : Play(args[2], count > 3 ? std::atoi(args[3]) : 3);
	int wrong = 0;
	for (int i = 1; i < count; i++) {
		std::vector<std::string> lines;
		std::vector<ScriptProblem> problems;
		if (!Read(args[i], lines)) { wrong++; continue; }
		if (const ProgramPtr p = ReadScript(lines, problems)) std::printf("%s: %s \"%s\", %zu lines. All fine.\n", args[i], p->kind == ScriptKind::Story ? "the story" : "the rival", p->name.c_str(), lines.size());
		for (const ScriptProblem &p : problems) { std::printf("%s:%d: %s\n", args[i], p.line, p.text.c_str()); wrong++; }
	}
	return wrong != 0;
}
