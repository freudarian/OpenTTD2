// Riverfold: checks of stories and rivals that players write. script_test PART runs one part.
#include "common.h"
#include "rv/save.h"
#include <fstream>
#include <sstream>

static std::vector<std::string> Example(const char *name)
{
	std::ifstream in(std::string(RV_SOURCE) + "/../Scripted/" + name, std::ios::binary);
	if (!in) { std::printf("FAIL  Scripted/%s is not there. The test needs this folder beside Sim.\n", name); std::exit(1); }
	std::stringstream all;
	all << in.rdbuf();
	return LinesOf(all.str());
}
/** Lets a part run without a world. Gives what it wrote with log(), and the fault. */
static std::string Says(const std::string &text, int64_t *work = nullptr, Event event = Event::Start, std::vector<int64_t> about = {})
{
	Script s;
	std::vector<ScriptProblem> wrong;
	if (!s.Read(LinesOf("story test\n" + text), wrong)) return "line " + std::to_string(wrong[0].line) + ": " + wrong[0].text;
	std::string out;
	s.Call(event, about, [&](Word w, const std::vector<Value> &given, Value &, std::string &why) { if (w == Word::Log) { out += given[0].one.words + ";"; return true; } why = "no world"; return false; }, 0, work);
	for (const Script::Note &n : s.notes) out += "FAULT " + std::to_string(n.line) + ": " + n.text;
	return out;
}
static std::string Sum(const std::string &what) { return Says("on start\nlog(" + what + ")\nend"); }

static void TestLanguage()
{
	const std::pair<const char *, const char *> sums[] = {
		{"1 + 2 * 3", "7;"}, {"(1 + 2) * 3", "9;"}, {"10 - 3 - 2", "5;"}, {"7 / 2", "3;"}, {"-7 / 2", "-3;"}, {"7 % 3", "1;"}, {"-3 * -4", "12;"},
		{"1 < 2 and 2 < 3", "1;"}, {"not 1 == 2", "1;"}, {"yes and no or yes", "1;"}, {"\"a\" + 1 + 2", "a12;"}, {"\"a\" == \"a\"", "1;"}, {"1 == \"1\"", "0;"}, {"\"say \\\"hi\\\"\"", "say \"hi\";"},
		{"[1, 2, \"x\"]", "1, 2, x;"}, {"count([1, 2])", "2;"}, {"count(\"four\")", "4;"}, {"add([1], 2)", "1, 2;"}, {"has([1, \"b\"], \"b\")", "1;"}, {"[5, 6, 7][2]", "6;"},
		{"least(3, 4) + most(3, 4)", "7;"}, {"size(-5)", "5;"}, {"root(99)", "9;"}, {"root(1000000000000000)", "31622776;"}, {"1_000_000", "1000000;"}, {"most(b: 1, a: 9)", "9;"},
		{"[1, 2] == [1, 2]", "1;"}, {"1 / 0", "FAULT 3: Nothing can be divided by 0."}, {"1 + [1]", "FAULT 3: Here should be a number, not a list."}, {"[1][2]", "FAULT 3: The list has 1 things, and no number 2."},
		{"[[1]]", "FAULT 3: A list cannot be inside another list."}, {"900000000000000 * 2", "FAULT 3: This number becomes too large."}, {"root(\"x\")", "FAULT 3: \"a\" in root() must be a number."},
	};
	int bad = 0;
	for (auto &[what, want] : sums) if (const std::string got = Sum(what); got != want) { bad++; std::printf("      %s gives %s instead of %s\n", what, got.c_str(), want); }
	Check(bad == 0, "sums, texts and lists", double(std::size(sums)));
	Check(Says("keep n = 3\non start\nwhile n > 0\nif n == 2\nn = n - 1\nnext\nend\nlog(n)\nn = n - 1\nend\nlog(\"end\")\nend") == "3;1;end;", "while, next and what it keeps");
	Check(Says("on start\nlet l = [1, 2, 3]\nl[2] = 9\nfor x in l\nif x == 3\nbreak\nelse if x == 9\nlog(\"nine\")\nelse\nlog(x)\nend\nend\nend") == "1;nine;", "for, break, else if, and changing a list");
	Check(Says("on start\nlog(twice(4) + twice(1))\nend\nfunction twice(a)\nreturn a * 2\nend") == "10;", "functions, also below where they are used");
	Check(Says("function deep(n)\nif n == 0\nreturn 0\nend\nreturn 1 + deep(n - 1)\nend\non start\nlog(deep(12))\nend") == "12;", "a function that calls itself");
	Check(Says("on done(a, b)\nlog(a * 10 + b)\nend", nullptr, Event::Done, {4, 2}) == "42;" && Says("on done(a)\nlog(a)\nend", nullptr, Event::Done, {4, 2}) == "4;", "what an event gives");
	Check(Says("on start\nlog(add(\n  [1],   # a note\n  2\n))\nend") == "1, 2;", "a line that goes on between brackets");
}

static void TestWrong()
{
	const std::pair<const char *, int> texts[] = {
		{"", 0}, {"hello x\non start\nend", 1}, {"story Bad Key\non start\nend", 1}, {"story a\non start\nlog(1)", 3}, {"story a\non start\nlet x = \nend", 3}, {"story a\non start\nx = 1\nend", 3},
		{"story a\non start\nlog(1.5)\nend", 3}, {"story a\non start\nlog(\"x)\nend", 3}, {"story a\non lunch\nend", 2}, {"story a\non start\nend\non start\nend", 4}, {"story a\non start\nborrow(1)\nend", 3},
		{"rival a\non start\ngoal(\"carry\", 1)\nend", 3}, {"story a\non start\nlog()\nend", 3}, {"story a\non start\nlog(1, 2)\nend", 3}, {"story a\non start\nlog(words: 1)\nend", 3}, {"story a\non start\n1 + 1\nend", 3},
		{"story a\non start\nbreak\nend", 3}, {"story a\non start\nf(1)\nend\nfunction f(a, b)\nend", 3}, {"story a\nkeep x = y\non start\nend", 2}, {"story a\nkeep let = 1\non start\nend", 2}, {"story a\non start\nlog(1 $ 2)\nend", 3},
		{"story a\non start\nlog(1 < 2 < 3)\nend", 3}, {"story a\nkeep x = 1\n", 2}, {"story a\non start\nlog(9999999999999999)\nend", 3}, {"story a\non start(a)\nend", 2}, {"story a\non start\nyear = 1\nend", 3}, {"story a\non start\nlog(year)\nend", 3},
		{"story a\non start\nif 1\nelse\nelse\nend\nend", 5}, {"story a\nend", 2}, {"story a\non start\nlog(((((\nend", 0}, {"story a\nfunction\non start\nend", 2}, {"story a\nkeep l = [1, [2]]\non start\nend", 2},
	};
	int bad = 0;
	for (auto &[text, line] : texts) {
		std::vector<ScriptProblem> wrong;
		const bool read = ReadScript(LinesOf(text), wrong) != nullptr;
		if (read || wrong.size() != 1 || (line && wrong[0].line != line)) { bad++; std::printf("      line %d, not %d: %s\n--\n%s\n", wrong.empty() ? 0 : wrong[0].line, line, wrong.empty() ? "" : wrong[0].text.c_str(), text); }
	}
	Check(bad == 0, "every fault is found in the right line", double(std::size(texts)));
	std::vector<ScriptProblem> wrong;
	Check(ReadScript(Example("long-winter.txt"), wrong) && ReadScript(Example("coal-baron.txt"), wrong), "the examples are fine " + (wrong.empty() ? std::string() : std::to_string(wrong[0].line) + ": " + wrong[0].text));
}

/** Damaged texts, with a world that gives anything. */
static void TestWild()
{
	Random r{77};
	int read = 0, faults = 0;
	int64_t most = 0;
	const std::vector<std::string> examples[] = {Example("long-winter.txt"), Example("coal-baron.txt")};
	static const char *const pieces[] = {"(", ")", "[", "]", ",", "=", "==", "\"", "end", "if 1", "else", "while 1", "for x in [1]", "return", "-", "not", "+ 1", "on day", "function f(a)", "f(1)", "let q = q", "#", "1", "random(3)", ":"};
	for (int n = 0; n < 6000; n++) {
		std::vector<std::string> t = examples[n % 2];
		for (uint32_t k = 1 + r.Below(3); k > 0; k--) {
			std::string &l = t[1 + r.Below(uint32_t(t.size()) - 1)];
			const uint32_t how = r.Below(6);
			const size_t at = l.empty() ? 0 : r.Below(uint32_t(l.size()));
			if (how == 0) l.clear();
			else if (how == 1) l = pieces[r.Below(uint32_t(std::size(pieces)))];
			else if (how == 2) l.insert(at, std::string(" ") + pieces[r.Below(uint32_t(std::size(pieces)))] + " ");
			else if (how == 3 && !l.empty()) l.erase(at, 1 + r.Below(4));
			else if (how == 4) l = t[1 + r.Below(uint32_t(t.size()) - 1)];
			else if (!l.empty()) l[at] = char(r.Below(256));
		}
		Script s;
		std::vector<ScriptProblem> wrong;
		if (!s.Read(t, wrong)) { if (wrong.size() != 1 || wrong[0].text.empty()) { Check(false, "one sentence for each fault", n); return; } continue; }
		read++;
		for (int e = 0; e < int(Event::COUNT); e++) {
			int64_t work = 0;
			faults += !s.Call(Event(e), {1, 2, 3}, [&](Word, const std::vector<Value> &, Value &out, std::string &why) {
				const uint32_t what = r.Below(20);
				why = "chance";
				if (what == 0) return false;
				if (what < 4) out = Value(std::string("coal"));
				else if (what < 9) { std::vector<Atom> l; for (uint32_t k = r.Below(9); k > 0; k--) l.push_back({false, r.Below(50), {}}); out = Value(std::move(l)); }
				else out = Value(int64_t(r.Below(2000)));
				return true;
			}, 0, &work);
			most = std::max(most, work);
		}
		if (!s.Healthy()) { Check(false, "sound after anything", n); return; }
	}
	Check(read > 500 && faults > 500, "6,000 damaged texts: so many could still be read", read);
	Check(most < Script::WORK + 6000, "and each call ended in time", double(most));
}

static void TestLimits()
{
	int64_t work = 0;
	double t = Now();
	auto stops = [&](const std::string &text, const char *why) { const std::string s = Says(text, &work); if (s.find(why) == std::string::npos) std::printf("      %s\n", s.c_str()); return s.find(why) != std::string::npos; };
	Check(stops("on start\nwhile yes\nend\nend", "too long"), "a loop without an end stops", double(work));
	Check(stops("function f()\nf()\nend\non start\nf()\nend", "too deep"), "a function that calls itself for ever stops");
	Check(stops("on start\nlet s = \"xxxxxxxxxxxxxxxx\"\nwhile yes\ns = s + s\nend\nend", "too long"), "a text cannot fill the memory");
	Check(stops("on start\nlet l = [1]\nwhile yes\nl = add(l, 1)\nend\nend", "too long"), "nor can a list");
	std::string deep = "1";
	for (int i = 0; i < 30; i++) deep = "(" + deep + " + 1)";
	Check(Sum(deep) == "31;", "30 brackets inside each other");
	for (int i = 0; i < 500; i++) deep = "(" + deep + ")";
	Check(Sum(deep).find("Too many things") != std::string::npos, "but not 500");
	Check(Now() - t < 200, "all of that in milliseconds", Now() - t);
	Script s;
	std::vector<ScriptProblem> wrong;
	s.Read(LinesOf("story a\non day\nlog(1 / 0)\nend"), wrong);
	const Teller nobody = [](Word, const std::vector<Value> &, Value &, std::string &) { return true; };
	for (int i = 0; i < 30; i++) { s.Happens(Event::Day); s.Call(Event::Day, {}, nobody, i); }
	Check(s.off && s.faults == int(Script::FAULTS) && s.waiting.empty() && s.Healthy(), "after 20 faults it stops", double(s.notes.size()));
	/* What it keeps has a limit for everything together. */
	const char *fill = "story a\nkeep l = []\nkeep m = [0, 0]\nkeep t = \"xxxxxxxxxx\"\non start\nwhile count(t) < 1200\nt = t + t\nend\nend\non day\nl = add(l, t)\nend\non month\nm[1] = t\nend\non year\nl = []\nend";
	wrong.clear();
	Check(s.Read(LinesOf(fill), wrong), "a script that keeps more every day");
	auto tells = [&](Event e) { return s.Call(e, {}, nobody, 1); };
	bool fine = tells(Event::Start);
	int days = 0;
	while (days < 1000 && tells(Event::Day)) days++;
	const size_t full = s.Room();
	Check(fine && days > 100 && days < 1000 && full <= Script::KEEPS && full > Script::KEEPS - 2000 && s.keeps[0].list.size() == size_t(days) && s.Healthy(), "it can go on until there is no more room", double(full));
	Check(!tells(Event::Day) && s.Room() == full && s.notes.back().text.find("keeps too much") != std::string::npos, "then nothing is added, and it says why");
	Check(tells(Event::Year) && tells(Event::Day) && tells(Event::Month) && s.Healthy(), "after throwing something away it goes on");
	Script big = s;
	for (int i = 0; i < 300; i++) big.keeps[0].list.push_back(big.keeps[2].one);
	Check(!big.Healthy(), "a save with more is refused");
	std::string most = "story a\non day\nend";
	for (int k = 0; k < 49; k++) { most += "\nkeep k" + std::to_string(k) + "=[0"; for (int i = 1; i < 1000; i++) most += ",0"; most += "]"; }
	wrong.clear();
	const bool begins = s.Read(LinesOf(most), wrong);
	if (!begins) std::printf("      %s\n", wrong[0].text.c_str());
	Check(begins && s.Healthy(), "the longest text begins with less than that", double(s.Room()));
}

static NewGame Game(uint32_t seed)
{
	MapChoices c;
	c.rules = LandRules();
	c.seed = seed; c.width = c.depth = 8;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::FirstYear] = 1950; g.settings[Setting::Rivals] = 0;
	return g;
}
static void Run(World &w, int steps) { const Parallel p = Threads; for (int i = 0; i < steps; i++) { w.Step(&p); w.changed.clear(); } }
static bool Copies(World &w, int steps, std::string &why)
{
	auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
	if (!copy || copy->Digest() != w.Digest()) return false;
	for (uint32_t n = 0; n < 64; n++) if (copy->Piece(n) != w.Piece(n)) return false;
	Run(w, steps); Run(*copy, steps);
	return copy->Digest() == w.Digest();
}
static const StoryPage *Front(const World &w, uint8_t company) { auto c = w.Tale().careers.find(company); return c == w.Tale().careers.end() || c->second.open.empty() ? nullptr : &w.Tale().pages.at(c->second.open.front()); }

static void TestStory()
{
	World w(Game(11), Threads);
	std::string why;
	Check(!w.Do({1, ScriptCommand{PutScript{LinesOf("story x\non start\n1\nend")}}}, Threads).ok, "a text with a fault is refused");
	const Result put = w.Do({1, ScriptCommand{PutScript{Example("long-winter.txt")}}}, Threads);
	Check(put.ok, "the story is there " + put.message);
	if (!put.ok) return;
	Run(w, 200);
	Check(w.Tale().goals.empty(), "nothing happens before it begins");
	Check(w.Do({1, StoryCommand{BeginStory{1950, true, {}}}}, Threads).ok, "it begins");
	Run(w, 10);
	const Script &s = w.Written().all.at(put.id);
	for (const Script::Note &n : s.notes) std::printf("      line %d: %s\n", n.line, n.text.c_str());
	Check(w.Tale().goals.size() == 1 && Front(w, 1) && Front(w, 1)->title == "The long winter" && s.notes.empty(), "a goal and a page");
	if (!Front(w, 1)) return;
	for (const std::string &t : Front(w, 1)->text) std::printf("      %s\n", t.c_str());
	Check(Copies(w, 300, why), "a copy goes on the same " + why);
	Check(w.Do({1, StoryCommand{PressButton{Front(w, 1)->id, 0}}}, Threads).ok, "somebody reads it");
	Run(w, 200);
	Check(w.Tale().pages.empty(), "a page that was read makes room", double(w.Tale().pages.size()));
	/* As if a train had brought it. */
	auto bring = [&](uint32_t goal, int32_t amount) {
		const Goal g = w.Tale().goals.at(goal);
		Handed h;
		h.company = 1; h.kind = g.cargo; h.amount = amount; h.from = g.from; h.to = {Party::Type::Industry, 1};
		const_cast<Economy *>(w.Money())->handed.push_back(h);
		Run(w, 200);
	};
	const uint32_t first = w.Tale().goals.begin()->first;
	bring(first, 300);
	Check(Front(w, 1) && Front(w, 1)->buttons.size() == 2, "when it is done there is a question");
	if (!Front(w, 1)) return;
	const int64_t cash = w.Money()->companies.at(1).cash;
	w.Do({1, StoryCommand{PressButton{Front(w, 1)->id, 0}}}, Threads);
	Run(w, 10);
	Check(w.Tale().goals.size() == 2 && w.Money()->companies.at(1).cash > cash + 9000000, "the answer brings another goal, and money", double(w.Money()->companies.at(1).cash - cash) / 100);
	Check(std::any_of(w.Money()->news.begin(), w.Money()->news.end(), [](const News &n) { return n.kind == NewsKind::Message; }), "and news");
	Check(w.Tale().careers.at(1).end == Career::End::Playing, "it is not won yet");
	if (w.Tale().goals.size() < 2) return;
	bring(w.Tale().goals.rbegin()->first, 600);
	Check(w.Tale().careers.at(1).end == Career::End::Won && w.Tale().PointsOf(1) == 300, "won, with the points of both", double(w.Tale().PointsOf(1)));
	/* Too late, for a company that does nothing. */
	World late(Game(11), Threads);
	late.Do({1, ScriptCommand{PutScript{Example("long-winter.txt")}}}, Threads);
	late.Do({1, StoryCommand{BeginStory{1950, true, {}}}}, Threads);
	Run(late, World::MONTH * 13);
	Check(late.Tale().careers.at(1).end == Career::End::Lost && Copies(late, 100, why), "and lost when nobody brings anything " + why);
	Check(!ForHost({1, StoryCommand{PressButton{1, 0}}}) && ForHost({1, ScriptCommand{DropScript{1}}}), "only the host can change a story");
	Check(late.Do({1, ScriptCommand{StopScript{1, true}}}, Threads).ok && late.Written().all.at(1).off && late.Do({1, ScriptCommand{DropScript{1}}}, Threads).ok && late.Written().all.empty(), "stopped, and taken away");
}

static void TestRival()
{
	World w(Game(11), Threads);
	std::string why;
	const Result put = w.Do({1, ScriptCommand{PutScript{Example("coal-baron.txt")}}}, Threads);
	Check(put.ok, "the rival is there " + put.message);
	if (!put.ok) return;
	w.Do({1, EconomyCommand{ChangeSetting{Setting::Rivals, 2}}}, Threads);
	w.Do({1, EconomyCommand{StartCompany{true}}}, Threads);
	Run(w, 100);
	const Script &s = w.Written().all.at(put.id);
	const uint8_t me = s.company;
	Check(me && w.Money()->companies.at(me).name == "Blackstone Coal", "it leads a company, with a name of its own");
	if (!me) return;
	double most = 0;
	const Parallel p = Threads;
	for (int i = 0; i < World::MONTH * 36; i++) { const double t = Now(); w.Step(&p); w.changed.clear(); most = std::max(most, Now() - t); if (i == World::MONTH * 9) Check(Copies(w, 500, why), "a copy goes on the same " + why); }
	const Rival &r = w.Others().all.at(me);
	int mines = 0;
	for (const RivalLine &l : r.lines) mines += l.cargo == Cargo::Coal || l.cargo == Cargo::IronOre || l.cargo == Cargo::Stone || l.cargo == Cargo::Oil;
	for (const Script::Note &n : s.notes) std::printf("      %s %s\n", n.line ? ("line " + std::to_string(n.line)).c_str() : "", n.text.c_str());
	Check(r.lines.size() >= 2 && s.faults == 0, "after three years it has lines", double(r.lines.size()));
	Check(mines >= 2, "with mines first", mines);
	std::printf("      the longest step took %.0f ms, cash %.0fK, loan %.0fK\n", most, w.Money()->companies.at(me).cash / 1e5, w.Money()->companies.at(me).loan / 1e5);
	/* Another one comes: that is an ordinary one, because this text has a company already. */
	w.Do({1, EconomyCommand{StartCompany{true}}}, Threads);
	Run(w, 100);
	Check(w.Others().all.size() == 2 && w.Written().all.at(put.id).company == me, "the next company thinks for itself");
	w.Do({1, EconomyCommand{CloseCompany{me}}}, Threads);
	Run(w, 100);
	Check(w.Written().all.at(put.id).company == 0, "without a company it waits for a new one");
}

static void TestSame()
{
	static constexpr uint64_t EXPECTED = 0xab755ba5b0b31057;
	World w(Game(21), Threads);
	w.Do({1, EconomyCommand{ChangeSetting{Setting::Rivals, 1}}}, Threads);
	w.Do({1, ScriptCommand{PutScript{Example("coal-baron.txt")}}}, Threads);
	w.Do({1, ScriptCommand{PutScript{Example("long-winter.txt")}}}, Threads);
	w.Do({1, StoryCommand{BeginStory{1950, true, {}}}}, Threads);
	w.Do({1, EconomyCommand{StartCompany{true}}}, Threads);
	Run(w, World::MONTH * 14);
	std::printf("  0x%016llx\n", (unsigned long long)w.Digest());
	Check(w.Digest() == EXPECTED, "the same as on other computers");
}

int main(int count, char **args)
{
	struct Part { const char *name; void (*run)(); } parts[] = {{"language", TestLanguage}, {"wrong", TestWrong}, {"wild", TestWild}, {"limits", TestLimits}, {"story", TestStory}, {"rival", TestRival}, {"same", TestSame}};
	for (const Part &p : parts) if (count < 2 || !std::strcmp(args[1], p.name)) p.run();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
