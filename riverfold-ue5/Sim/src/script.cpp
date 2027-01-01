// Riverfold: the language of scripts: reading a text, and doing what it says with a limit on the work.
#include "rv/script.h"
#include "rv/safe.h"
#include <algorithm>
#include <set>

namespace rv {

const EventSpec &SpecOf(Event event)
{
	static const EventSpec all[] = {
		{"start", "", "The scenario begins, or the rival gets its company.", 3},
		{"day", "", "Each day of the calendar.", 3},
		{"month", "", "The first day of each month.", 3},
		{"year", "", "The first day of each year.", 3},
		{"button", "company page button", "Somebody closed a page of this story. The first button is 1.", 1},
		{"done", "company goal", "A company reached a goal of this story.", 1},
		{"failed", "company goal", "Too late for a goal of this story.", 1},
		{"joins", "company", "There is a new company.", 1},
		{"think", "", "About every 20 seconds while the rival builds nothing. Only here it can ask for ideas.", 2},
		{"built", "line", "A new line is ready, with its first vehicles.", 2},
		{"gave_up", "", "What it chose did not work. The next ideas will not have it.", 2},
		{"closed", "line", "A line is gone.", 2},
	};
	static_assert(std::size(all) == size_t(Event::COUNT));
	return all[std::min(size_t(event), std::size(all) - 1)];
}

const WordSpec &SpecOf(Word word)
{
	static const WordSpec all[] = {
		{"count", "list*", "How many things are in a list, or letters in a text.", 3, 1},
		{"add", "list[] thing*", "The list with one more thing at the end.", 3, 1},
		{"has", "list[] thing*", "Whether it is in the list.", 3, 1},
		{"least", "a b", "The smaller number.", 3, 1},
		{"most", "a b", "The larger number.", 3, 1},
		{"size", "a", "Without the minus.", 3, 1},
		{"root", "a", "The square root, rounded down.", 3, 1},
		{"random", "below", "A number from 0 up to, but not including, this one.", 3, 1},
		{"pick", "list[]", "Something from the list, by chance.", 3, 1},
		{"money", "amount", "A text such as $ 1,250,000, in the money of each player.", 3, 5},

		{"year", "", "Of the calendar.", 3, 2},
		{"month", "", "From 1 to 12.", 3, 2},
		{"today", "", "The number of this day. Tomorrow is one more.", 3, 1},
		{"date", "year month=1 day=1", "The number of that day.", 3, 2},
		{"companies", "", "All of them.", 3, 5},
		{"towns", "", "The places of all towns, the largest first.", 3, 100},
		{"industries", "kind$=\"\"", "The places of all industries, or of one kind such as \"coal-mine\".", 3, 100},
		{"name", "place", "Of a town, an industry or a company.", 3, 5},
		{"people", "town=0", "How many live there, or on the whole map.", 3, 10},
		{"distance", "from to", "Metres between two places.", 3, 5},
		{"makes", "industry cargo$", "Units that it made in the last month.", 3, 5},
		{"taken", "industry cargo$", "Units of that which vehicles took away.", 3, 5},
		{"cargos_of", "industry", "A list of what it makes.", 3, 5},
		{"takes", "place cargo$", "Whether an industry or a town takes this cargo.", 3, 5},
		{"opinion", "town company", "What a town thinks of a company, from -1,000 to 1,000.", 3, 5},
		{"cash", "company", "Its money.", 3, 2},
		{"loan", "company", "What it owes the bank.", 3, 2},
		{"worth", "company", "The value of the company.", 3, 500},
		{"performance", "company", "From 0 to 1,000.", 3, 500},
		{"is_computer", "company", "Whether the computer leads it.", 3, 2},
		{"log", "text*", "Writes a note that only makers see.", 3, 20},

		{"goal", "kind$ amount cargo$=\"\" from=0 to=0 days=0 reward=0 points=0 company=0 again=0 text$=\"\"", "Gives a goal to a company, or to all. Kinds: carry, connect, value, cash, people, performance. Gives back its number.", 1, 200},
		{"drop_goal", "goal", "Takes it away.", 1, 100},
		{"have", "goal company", "How far a company is.", 1, 5},
		{"page", "title$ text* buttons[]=[] company=0 place=0", "Shows a page to a company, or to all. Text: one paragraph, or a list of them. Gives back its number.", 1, 200},
		{"news", "text$ company=0 place=0", "A line in the news.", 1, 100},
		{"give", "company amount", "Gives money, or takes it with a minus.", 1, 20},
		{"win", "company", "This company has won.", 1, 50},
		{"lose", "company", "This company cannot win any more.", 1, 50},
		{"production", "industry percent", "How much a mine or farm makes from now on, from 10 to 400 per cent.", 1, 20},

		{"me", "", "The company of this rival.", 2, 1},
		{"call_me", "name$", "Another name for the company.", 2, 20},
		{"ideas", "kind$=\"\" cargo$=\"\" from=0 to=0 most=20", "Lines that could earn money and can be paid, the best first. Kinds: town, coach, truck, train, ship, air, tram.", 2, 500},
		{"idea_kind", "idea", "How it goes.", 2, 1},
		{"idea_cargo", "idea", "What it carries.", 2, 1},
		{"idea_from", "idea", "The place where it begins.", 2, 1},
		{"idea_to", "idea", "The place where it goes.", 2, 1},
		{"idea_length", "idea", "Metres.", 2, 1},
		{"idea_cost", "idea", "About what it costs, with vehicles.", 2, 1},
		{"idea_profit", "idea", "About what it earns in a year.", 2, 1},
		{"choose", "idea", "Builds it. After that the rival thinks again when it is ready.", 2, 50},
		{"lines", "", "All lines of this rival.", 2, 5},
		{"line_kind", "line", "How it goes.", 2, 5},
		{"line_cargo", "line", "What it carries.", 2, 5},
		{"line_from", "line", "The place where it begins.", 2, 5},
		{"line_to", "line", "The place where it goes.", 2, 5},
		{"line_profit", "line", "What its vehicles earned this year and last year.", 2, 50},
		{"line_vehicles", "line", "How many.", 2, 5},
		{"buy_for", "line", "One more vehicle. Gives back whether that worked.", 2, 1000},
		{"close_line", "line", "Sells everything of this line.", 2, 100},
		{"borrow", "amount", "From the bank, rounded up to what it lends. Gives back whether that worked.", 2, 50},
		{"repay", "amount", "To the bank, rounded down. Gives back whether that worked.", 2, 50},
		{"can_spend", "", "Its money and what the bank still lends.", 2, 5},
	};
	static_assert(std::size(all) == size_t(Word::COUNT));
	return all[std::min(size_t(word), std::size(all) - 1)];
}

namespace {

/** One parameter of a word. */
struct Wants { std::string name; char type = '#'; bool needed = true; Value normal; }; // '#' a number, '$' a text, '[' a list, '*' anything.
const std::vector<Wants> &WantsOf(Word word)
{
	static const std::vector<std::vector<Wants>> all = [] {
		std::vector<std::vector<Wants>> out;
		for (int w = 0; w < int(Word::COUNT); w++) {
			out.emplace_back();
			std::string text = std::string(SpecOf(Word(w)).parameters) + " ";
			for (size_t at = 0, end; (end = text.find(' ', at)) != std::string::npos; at = end + 1) {
				std::string p = rv::Cut(text, at, end - at);
				if (p.empty()) continue;
				Wants one;
				if (const size_t is = p.find('='); is != std::string::npos) { one.needed = false; if (p[is + 1] == '"') one.normal = Value(std::string()); else if (p[is + 1] != '[') one.normal = Value(NumberIn(rv::Cut(p, is + 1))); p.resize(is); }
				if (p.back() == ']') { one.type = '['; p.resize(p.size() - 2); if (!one.needed) one.normal = Value(std::vector<Atom>{}); }
				else if (p.back() == '$' || p.back() == '*') { one.type = p.back(); p.pop_back(); }
				one.name = p;
				out.back().push_back(one);
			}
		}
		return out;
	}();
	return all[size_t(word)];
}

using Node = Program::Node;
using Type = Node::Type;

struct Token { enum class Kind : uint8_t { Name, Number, Text, Sign, Line, End } kind = Kind::End; int line = 0; std::string text; int64_t number = 0; };
/** What a function gives back after a fault: something empty. Nobody looks at it. */
struct Nothing { template <class T> operator T() const { return T{}; } };

/** Reads the text from the top, once. */
class Reader {
public:
	Program out;
	ScriptProblem wrong;                  // The first fault. After it the reader stands at the end, and everything stops there.
	bool bad = false;
	Reader(const std::vector<std::string> &lines) : lines(lines) { this->out.nodes.emplace_back(); }
	Nothing Fail(int line, std::string text)
	{
		if (!this->bad) this->wrong = {line, std::move(text)};
		this->bad = true;
		if (!this->tokens.empty()) this->at = this->tokens.size() - 1;
		return {};
	}

	void Read()
	{
		this->Head();
		if (!this->bad) this->Cut();
		if (!this->bad) this->Collect();
		if (this->bad) return;
		while (!this->Is(Token::Kind::End)) this->Part();
		if (!this->bad && this->out.events.empty()) return void(this->Fail(int(this->lines.size()), "Nothing happens in this script. It needs a part that begins with \"on\"."));
	}

private:
	struct Local { std::string name; };
	const std::vector<std::string> &lines;
	size_t first = 0;                     // The line behind the head.
	std::vector<Token> tokens;
	size_t at = 0;
	std::vector<std::string> locals;      // Of the function that is being read.
	std::map<std::string, int> keeps, functions;
	int deep = 0, loops = 0;

	void Head()
	{
		bool begun = false;
		for (; this->first < this->lines.size(); this->first++) {
			const std::string &l = this->lines[this->first];
			const int line = int(this->first) + 1;
			size_t a = l.find_first_not_of(' ');
			if (a == std::string::npos || l[a] == '#') continue;
			size_t b = std::min(l.find(' ', a), l.size());
			const std::string word = rv::Cut(l, a, b - a);
			size_t c = l.find_first_not_of(' ', b);
			std::string rest = c == std::string::npos ? "" : rv::Cut(l, c, l.find_last_not_of(' ') + 1 - c);
			if (!begun) {
				if (word != "story" && word != "rival") return void(this->Fail(line, "The first line must be \"story\" or \"rival\", and a short key."));
				this->out.kind = word == "story" ? ScriptKind::Story : ScriptKind::Rival;
				if (rest.empty() || rest.size() > 40 || rest.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") != std::string::npos) return void(this->Fail(line, "A key has small letters, digits and hyphens, for example \"long-winter\"."));
				this->out.key = this->out.name = rest;
				begun = true;
			} else if (word == "name" || word == "maker" || word == "about") {
				if (rest.empty() || rest.size() > 400) return void(this->Fail(line, "Write a short text behind \"" + word + "\"."));
				(word == "name" ? this->out.name : word == "maker" ? this->out.maker : this->out.about) = rest;
			} else if (word == "version") {
				if (rest.empty() || rest.size() > 6 || rest.find_first_not_of("0123456789") != std::string::npos) return void(this->Fail(line, "A version is a whole number."));
				this->out.version = int32_t(NumberIn(rest));
			} else return;
		}
		if (!begun) return void(this->Fail(1, "The first line must be \"story\" or \"rival\", and a short key."));
	}

	void Cut()
	{
		int open = 0;
		for (size_t n = this->first; n < this->lines.size(); n++) {
			const std::string &l = this->lines[n];
			const int line = int(n) + 1;
			for (size_t i = 0; i < l.size();) {
				const char c = l[i];
				auto letter = [](char s) { return (s >= 'a' && s <= 'z') || (s >= 'A' && s <= 'Z') || s == '_'; };
				auto digit = [](char s) { return s >= '0' && s <= '9'; };
				if (c == ' ') { i++; continue; }
				if (c == '#') break;
				Token t;
				t.line = line;
				if (letter(c)) {
					t.kind = Token::Kind::Name;
					while (i < l.size() && (letter(l[i]) || digit(l[i]))) t.text += l[i++];
					if (t.text.size() > 60) return void(this->Fail(line, "This name is too long."));
				} else if (digit(c)) {
					t.kind = Token::Kind::Number;
					for (; i < l.size() && (digit(l[i]) || (l[i] == '_' && i + 1 < l.size())); i++) if (l[i] != '_') { t.number = t.number * 10 + (l[i] - '0'); if (t.number > Script::MOST) return void(this->Fail(line, "This number is too large.")); }
					if (i < l.size() && (letter(l[i]) || l[i] == '.')) return void(this->Fail(line, "There are only whole numbers here."));
				} else if (c == '"') {
					t.kind = Token::Kind::Text;
					for (i++;; i++) {
						if (i >= l.size()) return void(this->Fail(line, "This text has no \" at the end."));
						if (l[i] == '"') break;
						if (l[i] == '\\' && i + 1 < l.size() && (l[i + 1] == '"' || l[i + 1] == '\\')) i++;
						t.text += l[i];
					}
					i++;
					if (t.text.size() > Script::TEXT) return void(this->Fail(line, "This text is too long."));
				} else {
					t.kind = Token::Kind::Sign;
					t.text = c;
					i++;
					if (i < l.size() && l[i] == '=' && (c == '=' || c == '!' || c == '<' || c == '>')) t.text += l[i++];
					if (std::string("+-*/%=<>()[],:").find(c) == std::string::npos && t.text != "!=") return void(this->Fail(line, "The sign \"" + (uint8_t(c) < 128 ? std::string(1, c) : std::string("?")) + "\" means nothing here."));
					open += c == '(' || c == '[' ? 1 : c == ')' || c == ']' ? -1 : 0;
				}
				this->tokens.push_back(std::move(t));
			}
			/* Between brackets a line can go on. */
			if (open <= 0) { open = 0; if (!this->tokens.empty() && this->tokens.back().kind != Token::Kind::Line) this->tokens.push_back({Token::Kind::Line, line, "", 0}); }
		}
		if (this->tokens.empty() || this->tokens.back().kind != Token::Kind::Line) this->tokens.push_back({Token::Kind::Line, int(this->lines.size()), "", 0});
		this->tokens.push_back({Token::Kind::End, int(this->lines.size()), "", 0});
		while (this->tokens[this->at].kind == Token::Kind::Line) this->at++;
	}

	/** First the names of everything, so that functions can stand in any order. */
	void Collect()
	{
		for (size_t i = 0; i + 1 < this->tokens.size(); i++) {
			if ((i && this->tokens[i - 1].kind != Token::Kind::Line) || this->tokens[i].kind != Token::Kind::Name || this->tokens[i].text != "function") continue;
			const Token &name = this->tokens[i + 1];
			if (name.kind != Token::Kind::Name) return void(this->Fail(name.line, "A function needs a name."));
			this->Free(name);
			this->functions[name.text] = int(this->out.functions.size());
			this->out.functions.push_back({name.text, name.line, 0, 0, -1});
		}
	}

	static int WordNamed(const std::string &name)
	{
		static const std::map<std::string, int> all = [] { std::map<std::string, int> m; for (int w = 0; w < int(Word::COUNT); w++) m[SpecOf(Word(w)).name] = w; return m; }();
		auto f = all.find(name);
		return f == all.end() ? -1 : f->second;
	}
	/** Whether a new thing can have this name. */
	void Free(const Token &t)
	{
		static const std::set<std::string> own{"on", "function", "keep", "let", "if", "else", "while", "for", "in", "end", "return", "break", "next", "and", "or", "not", "yes", "no", "story", "rival"};
		if (own.contains(t.text)) return void(this->Fail(t.line, "\"" + t.text + "\" is a word of the language. Choose another name."));
		if (this->keeps.contains(t.text) || this->functions.contains(t.text)) return void(this->Fail(t.line, "There is already something with the name \"" + t.text + "\"."));
	}

	const Token &Now() const { return this->tokens[this->at]; }
	bool Is(Token::Kind kind) const { return this->Now().kind == kind; }
	bool Is(const char *text) const { return (this->Now().kind == Token::Kind::Name || this->Now().kind == Token::Kind::Sign) && this->Now().text == text; }
	bool Take(const char *text) { if (!this->Is(text)) return false; this->at++; return true; }
	void Need(const char *text) { if (!this->Take(text)) return void(this->Fail(this->Now().line, std::string("Here should be \"") + text + "\"" + this->Seen())); }
	std::string Seen() const { return this->Is(Token::Kind::Line) ? ", not the end of the line." : this->Is(Token::Kind::End) ? ", not the end of the script." : this->Is(Token::Kind::Number) ? ", not a number." : ", not \"" + this->Now().text + "\"."; }
	void EndLine() { if (!this->Is(Token::Kind::Line)) return void(this->Fail(this->Now().line, "The line should end here" + this->Seen())); this->at++; }
	Token Name() { if (!this->Is(Token::Kind::Name)) return this->Fail(this->Now().line, "Here should be a name" + this->Seen()); return this->tokens[this->at++]; }
	int32_t Make(Type type, int line, std::vector<int32_t> parts = {}, int64_t number = 0, std::string text = {}) { this->out.nodes.push_back({type, line, number, std::move(text), std::move(parts)}); return int32_t(this->out.nodes.size()) - 1; }
	struct Deeper { Reader &r; Deeper(Reader &r) : r(r) { if (++r.deep > 40) r.Fail(r.Now().line, "Too many things inside each other. Make a function of a part."); } ~Deeper() { this->r.deep--; } };

	void Part()
	{
		const int line = this->Now().line;
		if (this->Take("keep")) {
			const Token name = this->Name();
			this->Free(name);
			this->Need("=");
			const Value v = this->Fixed();
			this->EndLine();
			this->keeps[name.text] = int(this->out.keeps.size());
			this->out.keeps.push_back({name.text, v});
			if (this->out.keeps.size() > 200) return void(this->Fail(line, "A script can keep at most 200 things. Use lists."));
		} else if (this->Take("on")) {
			const Token name = this->Name();
			int event = 0;
			while (event < int(Event::COUNT) && name.text != SpecOf(Event(event)).name) event++;
			if (event == int(Event::COUNT) || !(SpecOf(Event(event)).kinds >> int(this->out.kind) & 1)) {
				std::string all;
				for (int e = 0; e < int(Event::COUNT); e++) if (SpecOf(Event(e)).kinds >> int(this->out.kind) & 1) all += std::string(all.empty() ? "" : ", ") + SpecOf(Event(e)).name;
				return void(this->Fail(line, "\"" + name.text + "\" never happens here. There are: " + all + "."));
			}
			if (this->out.events.contains(Event(event))) return void(this->Fail(line, "There is already an \"on " + name.text + "\"."));
			const std::string gives = SpecOf(Event(event)).gives;
			const int most = gives.empty() ? 0 : 1 + int(std::count(gives.begin(), gives.end(), ' '));
			const int f = int(this->out.functions.size());
			this->out.functions.push_back({"on " + name.text, line, 0, 0, -1});
			this->out.events[Event(event)] = f;
			this->Body(f);
			if (this->out.functions[size_t(f)].parameters > most) return void(this->Fail(line, most ? "\"on " + name.text + "\" gives only: " + gives + "." : "\"on " + name.text + "\" gives nothing between brackets."));
		} else if (this->Take("function")) {
			const Token name = this->Name();
			if (!this->bad) this->Body(rv::ItemOf(this->functions, name.text));
		} else return void(this->Fail(line, "Here a part should begin, with \"on\", \"function\" or \"keep\"" + this->Seen()));
	}
	void Body(int f)
	{
		this->locals.clear();
		this->loops = 0;
		if (this->Take("(")) {
			while (!this->bad && !this->Is(")")) {
				const Token p = this->Name();
				this->Free(p);
				if (std::find(this->locals.begin(), this->locals.end(), p.text) != this->locals.end()) return void(this->Fail(p.line, "\"" + p.text + "\" is there twice."));
				this->locals.push_back(p.text);
				if (!this->Take(",") && !this->Is(")")) this->Need(")");
			}
			if (this->bad) return;
			this->at++;
		}
		const int parameters = int(this->locals.size());
		this->out.functions[size_t(f)].parameters = parameters;
		this->EndLine();
		const int32_t body = this->Block();
		this->Need("end");
		this->EndLine();
		Program::Function &fn = this->out.functions[size_t(f)];
		fn.locals = int(this->locals.size()); fn.body = body;
	}
	int32_t Block()
	{
		Deeper d(*this);
		const int line = this->Now().line;
		std::vector<int32_t> all;
		while (!this->Is("end") && !this->Is("else")) {
			if (this->Is(Token::Kind::End) || this->Is("on") || this->Is("function") || this->Is("keep")) return this->Fail(line, "Something that begins here has no \"end\".");
			all.push_back(this->Statement());
		}
		return this->Make(Type::Block, line, std::move(all));
	}
	int LocalNamed(const std::string &name) const { for (size_t i = 0; i < this->locals.size(); i++) if (this->locals[i] == name) return int(i); return -1; }
	int NewLocal(const Token &t)
	{
		if (const int have = this->LocalNamed(t.text); have >= 0) return have;
		this->Free(t);
		if (this->locals.size() >= 100) return this->Fail(t.line, "This part has too many names. Make a function of a piece of it.");
		this->locals.push_back(t.text);
		return int(this->locals.size()) - 1;
	}
	int32_t Statement()
	{
		const int line = this->Now().line;
		if (this->Take("let")) {
			const Token name = this->Name();
			this->Need("=");
			const int32_t v = this->Expression();
			this->EndLine();
			return this->Make(Type::SetLocal, line, {v}, this->NewLocal(name));
		}
		if (this->Take("if")) {
			std::vector<int32_t> parts{this->Expression()};
			this->EndLine();
			parts.push_back(this->Block());
			if (this->Take("else")) {
				if (this->Is("if")) { Deeper d(*this); parts.push_back(this->Statement()); return this->Make(Type::If, line, parts); } // It takes the "end" of all.
				this->EndLine();
				parts.push_back(this->Block());
			}
			this->Need("end");
			this->EndLine();
			return this->Make(Type::If, line, parts);
		}
		if (this->Take("while")) {
			const int32_t v = this->Expression();
			this->EndLine();
			this->loops++;
			const int32_t body = this->Block();
			this->loops--;
			this->Need("end");
			this->EndLine();
			return this->Make(Type::While, line, {v, body});
		}
		if (this->Take("for")) {
			const Token name = this->Name();
			this->Need("in");
			const int32_t v = this->Expression();
			this->EndLine();
			const int slot = this->NewLocal(name);
			this->loops++;
			const int32_t body = this->Block();
			this->loops--;
			this->Need("end");
			this->EndLine();
			return this->Make(Type::For, line, {v, body}, slot);
		}
		if (this->Is("break") || this->Is("next")) {
			const Type t = this->Is("break") ? Type::Break : Type::Next;
			if (!this->loops) return this->Fail(line, "This only works between \"while\" or \"for\" and its \"end\".");
			this->at++;
			this->EndLine();
			return this->Make(t, line);
		}
		if (this->Take("return")) {
			const int32_t v = this->Is(Token::Kind::Line) ? -1 : this->Expression();
			this->EndLine();
			return this->Make(Type::Return, line, {v});
		}
		/* A name with = or [ ] = behind it, or something to do. */
		const int32_t left = this->Expression();
		if (this->Take("=")) {
			const Node to = this->out.nodes[size_t(left)];
			const int32_t v = this->Expression();
			this->EndLine();
			if (to.type == Type::Local) return this->Make(Type::SetLocal, line, {v}, to.number);
			if (to.type == Type::Keep) return this->Make(Type::SetKeep, line, {v}, to.number);
			if (to.type == Type::Item) {
				const Node list = this->out.nodes[size_t(to.parts[0])];
				if (list.type == Type::Local) return this->Make(Type::SetItem, line, {to.parts[1], v}, list.number);
				if (list.type == Type::Keep) return this->Make(Type::SetKeepItem, line, {to.parts[1], v}, list.number);
			}
			return this->Fail(line, "Before the = should be a name.");
		}
		this->EndLine();
		if (const Type t = this->out.nodes[size_t(left)].type; t != Type::Own && t != Type::World) return this->Fail(line, "This does nothing. Did you mean \"let\" or \"if\"?");
		return left;
	}

	/** What a kept thing is at the start: no sums and no words of the world. */
	Value Fixed()
	{
		const bool minus = this->Take("-");
		if (this->Is(Token::Kind::Number)) return Value((minus ? -1 : 1) * this->tokens[this->at++].number);
		if (minus) return this->Fail(this->Now().line, "Here should be a number" + this->Seen());
		if (this->Is(Token::Kind::Text)) return Value(this->tokens[this->at++].text);
		if (this->Take("yes")) return Value(1);
		if (this->Take("no")) return Value(0);
		this->Need("[");
		std::vector<Atom> list;
		while (!this->bad && !this->Take("]")) {
			if (this->Is("[")) return this->Fail(this->Now().line, "A list cannot be inside another list.");
			list.push_back(this->Fixed().one);
			if (list.size() > Script::LIST) return this->Fail(this->Now().line, "This list is too long.");
			if (!this->Is("]")) this->Need(",");
		}
		return Value(std::move(list));
	}

	int32_t Expression() { return this->Level(0); }
	int32_t Level(int level)
	{
		if (level == 2 && this->Is("not")) { Deeper d(*this); const int line = this->Now().line; this->at++; const int32_t v = this->Level(2); return this->Make(Type::Not, line, {v}); }
		if (level == 6) return this->Single();
		static const std::vector<std::pair<const char *, Type>> signs[] = {
			{{"or", Type::Or}}, {{"and", Type::And}},
			{{"==", Type::Same}, {"!=", Type::Other}, {"<", Type::Below}, {">", Type::Above}, {"<=", Type::AtMost}, {">=", Type::AtLeast}},
			{{"+", Type::Plus}, {"-", Type::Less}}, {{"*", Type::Times}, {"/", Type::Over}, {"%", Type::Rest}}, {},
		};
		int32_t left = this->Level(level + 1);
		for (int n = 0;;) {
			const int line = this->Now().line;
			const Type *found = nullptr;
			for (auto &[sign, type] : signs[level]) if (this->Is(sign)) found = &type;
			if (!found) return left;
			if (level == 2 && n) return this->Fail(line, "Compare two things, and join that with \"and\" or \"or\".");
			if (++n > 60) return this->Fail(line, "This is too long. Divide it.");
			this->at++;
			const int32_t right = this->Level(level + 1);
			left = this->Make(*found, line, {left, right});
		}
	}
	int32_t Single()
	{
		Deeper d(*this);
		const int line = this->Now().line;
		if (this->Take("-")) { const int32_t v = this->Single(); return this->Make(Type::Minus, line, {v}); }
		int32_t out = -1;
		if (this->Is(Token::Kind::Number)) out = this->Make(Type::Number, line, {}, this->tokens[this->at++].number);
		else if (this->Is(Token::Kind::Text)) out = this->Make(Type::Text, line, {}, 0, this->tokens[this->at++].text);
		else if (this->Take("yes")) out = this->Make(Type::Number, line, {}, 1);
		else if (this->Take("no")) out = this->Make(Type::Number, line, {}, 0);
		else if (this->Take("(")) { out = this->Expression(); this->Need(")"); }
		else if (this->Take("[")) {
			std::vector<int32_t> all;
			while (!this->bad && !this->Take("]")) { all.push_back(this->Expression()); if (!this->Is("]")) this->Need(","); if (all.size() > Script::LIST) return this->Fail(line, "This list is too long."); }
			out = this->Make(Type::List, line, std::move(all));
		} else if (this->Is(Token::Kind::Name)) {
			const Token name = this->Name();
			if (this->Take("(")) out = this->Call(name);
			else if (const int slot = this->LocalNamed(name.text); slot >= 0) out = this->Make(Type::Local, line, {}, slot);
			else if (auto k = this->keeps.find(name.text); k != this->keeps.end()) out = this->Make(Type::Keep, line, {}, k->second);
			else if (WordNamed(name.text) >= 0 || this->functions.contains(name.text)) return this->Fail(line, "\"" + name.text + "\" needs brackets: " + name.text + "()");
			else return this->Fail(line, "Nothing has the name \"" + name.text + "\". For a new one, write: let " + name.text + " = ...");
		} else return this->Fail(line, "Something is missing here" + this->Seen());
		while (this->Take("[")) { const int32_t which = this->Expression(); this->Need("]"); out = this->Make(Type::Item, line, {out, which}); }
		return out;
	}
	int32_t Call(const Token &name)
	{
		std::vector<int32_t> given;
		std::vector<std::string> names;
		while (!this->bad && !this->Is(")")) {
			std::string to;
			if (this->Is(Token::Kind::Name) && this->tokens[this->at + 1].kind == Token::Kind::Sign && this->tokens[this->at + 1].text == ":") { to = this->Now().text; this->at += 2; }
			else if (!names.empty() && !names.back().empty()) return this->Fail(this->Now().line, "Behind something with a name, everything needs its name.");
			names.push_back(to);
			given.push_back(this->Expression());
			if (!this->Take(",") && !this->Is(")")) this->Need(")");
		}
		if (this->bad) return 0;
		this->at++;
		if (auto own = this->functions.find(name.text); own != this->functions.end()) {
			for (const std::string &n : names) if (!n.empty()) return this->Fail(name.line, "Only the words of the game have parameters with a name.");
			this->calls.push_back({name.line, own->second, int(given.size())});
			return this->Make(Type::Own, name.line, std::move(given), own->second);
		}
		const int w = WordNamed(name.text);
		if (w < 0) return this->Fail(name.line, "There is no function with the name \"" + name.text + "\".");
		if (!(SpecOf(Word(w)).kinds >> int(this->out.kind) & 1)) return this->Fail(name.line, "\"" + name.text + "\" is only for a " + (this->out.kind == ScriptKind::Story ? "rival" : "story") + ".");
		const std::vector<Wants> &wants = WantsOf(Word(w));
		std::vector<int32_t> parts(wants.size(), -1);
		const std::string form = name.text + "(" + [&] { std::string s; for (const Wants &p : wants) s += (s.empty() ? "" : ", ") + p.name; return s; }() + ")";
		for (size_t i = 0; i < given.size(); i++) {
			size_t to = i;
			if (!names[i].empty()) { to = 0; while (to < wants.size() && wants[to].name != names[i]) to++; }
			if (to >= wants.size()) return this->Fail(name.line, (names[i].empty() ? "That is too much for " : "There is no \"" + names[i] + "\" in ") + form + ".");
			if (parts[to] >= 0) return this->Fail(name.line, "\"" + wants[to].name + "\" is there twice.");
			parts[to] = given[i];
		}
		for (size_t i = 0; i < wants.size(); i++) if (wants[i].needed && parts[i] < 0) return this->Fail(name.line, "\"" + wants[i].name + "\" is missing in " + form + ".");
		return this->Make(Type::World, name.line, std::move(parts), w);
	}

public:
	struct Called { int line, function, given; };
	std::vector<Called> calls;            // Looked at when everything was read.
};

/* ---------------------------------------------------------------- Doing it */

class Machine {
public:
	int64_t work = 0;
	ScriptProblem wrong;                  // The first fault. After it nothing is done any more.
	bool bad = false;
	Nothing Fail(int line, std::string text) { if (!this->bad) this->wrong = {line, std::move(text)}; this->bad = true; return {}; }
	Machine(Script &s, const Teller &ask) : s(s), p(*s.program), ask(ask) {}
	Value Run(int f, std::vector<Value> given)
	{
		const Program::Function &fn = this->p.functions[size_t(f)];
		if (this->depth >= 25) return this->Fail(fn.line, "Functions call each other too deep.");
		this->depth++;
		std::vector<Value> mine = std::move(given);
		mine.resize(size_t(fn.locals));
		std::swap(mine, this->locals);
		this->back = {};
		this->Do(fn.body);
		Value out = std::move(this->back);
		this->back = {};
		std::swap(mine, this->locals);
		this->depth--;
		return out;
	}

private:
	enum class Flow { On, Break, Next, Return };
	/** Each step costs work, and so many inside each other would fill the memory of a thread. */
	struct Nest { Machine &m; Nest(Machine &m, int line) : m(m) { m.Pay(1, line); if (++m.nest > 250) m.Fail(line, "Too many things inside each other."); } ~Nest() { this->m.nest--; } };
	Script &s;
	const Program &p;
	const Teller &ask;
	std::vector<Value> locals;
	Value back;
	int depth = 0, nest = 0;
	bool counted = false;
	size_t room = 0;                      // What the kept things take, once one of them changes.

	/** Whether something new fits among what it keeps, in the place of something old. */
	bool Room(size_t now, size_t was, int line)
	{
		if (!this->counted) { this->counted = true; this->room = this->s.Room(); }
		if (now > was && this->room - was + now > Script::KEEPS) { this->Fail(line, "This script keeps too much. Throw something away first, or keep shorter texts and lists."); return false; }
		this->room = this->room - was + now;
		return true;
	}

	void Pay(int64_t units, int line) { this->work += units; if (this->work > Script::WORK) return void(this->Fail(line, "This takes too long. Spread the work over more days, or look at fewer things.")); }
	static int64_t Weight(const Atom &a) { return 1 + int64_t(a.words.size()) / 16; }
	static int64_t Weight(const Value &v) { int64_t n = Weight(v.one); for (const Atom &a : v.list) n += Weight(a); return n; }
	const Value &Copied(const Value &v, int line) { this->Pay(Weight(v), line); return v; }
	int64_t Number(const Value &v, int line) { if (v.many || v.one.text) return this->Fail(line, "Here should be a number, not a " + std::string(v.many ? "list." : "text.")); return v.one.number; }
	bool True(const Value &v, int line) { return Number(v, line) != 0; }
	int64_t Fits(int64_t n, int line) { if (n > Script::MOST || n < -Script::MOST) return this->Fail(line, "This number becomes too large."); return n; }
	Atom Single(Value v, int line) { if (v.many) return this->Fail(line, "A list cannot be inside another list."); return std::move(v.one); }
	static std::string Written(const Value &v)
	{
		if (!v.many) return v.one.text ? v.one.words : std::to_string(v.one.number);
		std::string out;
		for (const Atom &a : v.list) { out += (out.empty() ? "" : ", ") + (a.text ? a.words : std::to_string(a.number)); if (out.size() > Script::TEXT) break; }
		return out;
	}
	size_t Which(int64_t n, size_t size, int line) { if (n < 1 || n > int64_t(size)) return this->Fail(line, "The list has " + std::to_string(size) + " things, and no number " + std::to_string(n) + "."); return size_t(n - 1); }

	Flow Do(int32_t at)
	{
		const Node &n = this->p.nodes[size_t(at)];
		const Nest here(*this, n.line);
		if (this->bad) return {};
		switch (n.type) {
			case Type::Block:
				for (int32_t part : n.parts) if (const Flow f = this->Do(part); this->bad || f != Flow::On) return f;
				return Flow::On;
			case Type::SetLocal: { Value v = this->Of(n.parts[0]); if (!this->bad) this->locals[size_t(n.number)] = std::move(v); return Flow::On; }
			case Type::SetKeep: {
				Value v = this->Of(n.parts[0]);
				if (this->bad) return Flow::On;
				Value &old = this->s.keeps[size_t(n.number)];
				if (this->Room(Script::RoomOf(v), Script::RoomOf(old), n.line)) old = std::move(v);
				return Flow::On;
			}
			case Type::SetItem: case Type::SetKeepItem: {
				const int64_t which = Number(this->Of(n.parts[0]), n.line);
				Atom v = Single(this->Of(n.parts[1]), n.line);
				Value &list = n.type == Type::SetItem ? this->locals[size_t(n.number)] : this->s.keeps[size_t(n.number)];
				if (!list.many) return this->Fail(n.line, "This is not a list.");
				if (const size_t k = this->Which(which, list.list.size(), n.line); !this->bad && (n.type == Type::SetItem || this->Room(Script::RoomOf(v), Script::RoomOf(list.list[k]), n.line))) list.list[k] = std::move(v);
				return Flow::On;
			}
			case Type::If:
				if (True(this->Of(n.parts[0]), n.line)) return this->Do(n.parts[1]);
				return n.parts.size() > 2 ? this->Do(n.parts[2]) : Flow::On;
			case Type::While:
				while (True(this->Of(n.parts[0]), n.line)) { this->Pay(1, n.line); if (const Flow f = this->Do(n.parts[1]); f == Flow::Break) break; else if (f == Flow::Return) return f; }
				return Flow::On;
			case Type::For: {
				const Value list = this->Of(n.parts[0]);
				if (!list.many) return this->Fail(n.line, "\"for\" needs a list.");
				for (const Atom &a : list.list) {
					this->Pay(Weight(a), n.line);
					if (this->bad) break;
					Value v; v.one = a;
					this->locals[size_t(n.number)] = std::move(v);
					if (const Flow f = this->Do(n.parts[1]); f == Flow::Break) break; else if (f == Flow::Return) return f;
				}
				return Flow::On;
			}
			case Type::Break: return Flow::Break;
			case Type::Next: return Flow::Next;
			case Type::Return: this->back = n.parts[0] >= 0 ? this->Of(n.parts[0]) : Value(); return Flow::Return;
			default: this->Of(at); return Flow::On;
		}
	}

	Value Of(int32_t at)
	{
		const Node &n = this->p.nodes[size_t(at)];
		const Nest here(*this, n.line);
		if (this->bad) return {};
		switch (n.type) {
			case Type::Number: return Value(n.number);
			case Type::Text: this->Pay(int64_t(n.text.size()) / 16, n.line); return Value(n.text);
			case Type::Local: return this->Copied(this->locals[size_t(n.number)], n.line);
			case Type::Keep: return this->Copied(this->s.keeps[size_t(n.number)], n.line);
			case Type::List: { std::vector<Atom> all; for (int32_t part : n.parts) all.push_back(Single(this->Of(part), n.line)); return Value(std::move(all)); }
			case Type::Item: {
				/* Without a copy of the whole list. */
				const Node &from = this->p.nodes[size_t(n.parts[0])];
				Value made;
				const bool local = from.type == Type::Local, keep = from.type == Type::Keep;
				if (!local && !keep) made = this->Of(n.parts[0]);
				const int64_t which = Number(this->Of(n.parts[1]), n.line);
				const Value &list = local ? this->locals[size_t(from.number)] : keep ? this->s.keeps[size_t(from.number)] : made;
				if (!list.many) return this->Fail(n.line, "This is not a list.");
				Value v;
				if (const size_t k = this->Which(which, list.list.size(), n.line); !this->bad) v.one = list.list[k];
				this->Pay(Weight(v.one), n.line);
				return v;
			}
			case Type::Not: return Value(int64_t(!True(this->Of(n.parts[0]), n.line)));
			case Type::Minus: return Value(-Number(this->Of(n.parts[0]), n.line));
			case Type::And: return Value(int64_t(True(this->Of(n.parts[0]), n.line) && True(this->Of(n.parts[1]), n.line)));
			case Type::Or: return Value(int64_t(True(this->Of(n.parts[0]), n.line) || True(this->Of(n.parts[1]), n.line)));
			case Type::Own: {
				std::vector<Value> given;
				for (int32_t part : n.parts) given.push_back(this->Of(part));
				if (this->bad) return {};
				return this->Run(int(n.number), std::move(given));
			}
			case Type::World: return this->Say(n);
			default: break;
		}
		const Value a = this->Of(n.parts[0]), b = this->Of(n.parts[1]);
		if (this->bad) return {};
		if (n.type == Type::Same || n.type == Type::Other) return Value(int64_t((a == b) == (n.type == Type::Same)));
		if (n.type == Type::Plus && !a.many && !b.many && (a.one.text || b.one.text)) {
			std::string t = Written(a) + Written(b);
			if (t.size() > Script::TEXT) return this->Fail(n.line, "This text becomes too long.");
			this->Pay(int64_t(t.size()) / 16, n.line);
			return Value(std::move(t));
		}
		const int64_t x = Number(a, n.line), y = Number(b, n.line);
		if (this->bad) return {};
		switch (n.type) {
			case Type::Plus: return Value(Fits(x + y, n.line));
			case Type::Less: return Value(Fits(x - y, n.line));
			case Type::Times:
				if (x && y && (x < 0 ? -x : x) > Script::MOST / (y < 0 ? -y : y)) return this->Fail(n.line, "This number becomes too large.");
				return Value(x * y);
			case Type::Over: case Type::Rest:
				if (!y) return this->Fail(n.line, "Nothing can be divided by 0.");
				return Value(n.type == Type::Over ? x / y : x % y);
			case Type::Below: return Value(int64_t(x < y));
			case Type::Above: return Value(int64_t(x > y));
			case Type::AtMost: return Value(int64_t(x <= y));
			default: return Value(int64_t(x >= y));
		}
	}

	Value Say(const Node &n)
	{
		const Word word = Word(n.number);
		const WordSpec &spec = SpecOf(word);
		const std::vector<Wants> &wants = WantsOf(word);
		std::vector<Value> g;
		for (size_t i = 0; i < wants.size(); i++) {
			g.push_back(n.parts[i] < 0 ? wants[i].normal : this->Of(n.parts[i]));
			const Value &v = g.back();
			const char type = wants[i].type;
			if (type == '*' || (type == '[' ? v.many : type == '$' ? !v.many && v.one.text : !v.many && !v.one.text)) continue;
			return this->Fail(n.line, "\"" + wants[i].name + "\" in " + spec.name + "() must be a " + (type == '[' ? "list." : type == '$' ? "text." : "number."));
		}
		this->Pay(spec.work, n.line);
		if (this->bad) return {};
		switch (word) {
			case Word::Count: return Value(int64_t(g[0].many ? g[0].list.size() : g[0].one.words.size()));
			case Word::Add:
				if (g[0].list.size() >= Script::LIST) return this->Fail(n.line, "A list can hold at most 1,000 things.");
				g[0].list.push_back(this->Single(std::move(g[1]), n.line));
				return std::move(g[0]);
			case Word::Has: return Value(int64_t(!g[1].many && std::find(g[0].list.begin(), g[0].list.end(), g[1].one) != g[0].list.end()));
			case Word::Least: return Value(std::min(g[0].one.number, g[1].one.number));
			case Word::Most: return Value(std::max(g[0].one.number, g[1].one.number));
			case Word::Size: return Value(std::max(g[0].one.number, -g[0].one.number));
			case Word::Root: {
				const int64_t a = g[0].one.number;
				if (a < 0) return this->Fail(n.line, "A number below 0 has no root.");
				int64_t low = 0, high = 31700000;
				while (low < high) { const int64_t m = (low + high + 1) / 2; if (m * m <= a) low = m; else high = m - 1; }
				return Value(low);
			}
			case Word::Random:
				if (g[0].one.number < 1 || g[0].one.number > 4000000000) return this->Fail(n.line, "random() needs a number from 1 to 4,000,000,000.");
				return Value(int64_t(this->s.random.Below(uint32_t(g[0].one.number))));
			case Word::Pick: {
				if (g[0].list.empty()) return this->Fail(n.line, "There is nothing in this list to pick.");
				Value v;
				v.one = g[0].list[this->s.random.Below(uint32_t(g[0].list.size()))];
				return v;
			}
			case Word::Log: g[0] = Value(Written(g[0])); break;
			default: break;
		}
		Value out;
		std::string why;
		if (!this->ask(word, g, out, why)) return this->Fail(n.line, std::string(spec.name) + "(): " + why);
		this->Pay(Weight(out), n.line);
		return out;
	}
};

} // namespace

std::vector<std::string> LinesOf(const std::string &text)
{
	std::vector<std::string> out(1);
	for (size_t i = text.starts_with("\xEF\xBB\xBF") ? 3 : 0; i < text.size(); i++) {
		if (text[i] == '\n') out.emplace_back();
		else if (text[i] == '\t') out.back() += "    ";
		else if (text[i] != '\r') out.back() += text[i];
	}
	if (out.size() > 1 && out.back().empty()) out.pop_back();
	return out;
}

ProgramPtr ReadScript(const std::vector<std::string> &lines, std::vector<ScriptProblem> &problems)
{
	size_t letters = 0;
	for (const std::string &l : lines) letters += l.size();
	if (lines.size() > Script::LINES || letters > Script::LETTERS) { problems.push_back({0, "A script can have at most 3,000 lines and 100,000 letters."}); return nullptr; }
	for (size_t i = 0; i < lines.size(); i++) if (!IsText(lines[i])) { problems.push_back({int(i) + 1, "This line has a sign that cannot be used."}); return nullptr; }
	Reader r(lines);
	r.Read();
	for (const Reader::Called &c : r.calls) if (const Program::Function &f = r.out.functions[size_t(c.function)]; !r.bad && f.parameters != c.given) r.Fail(c.line, "\"" + f.name + "\" needs " + std::to_string(f.parameters) + " things between its brackets, not " + std::to_string(c.given) + ".");
	if (r.bad) { problems.push_back(r.wrong); return nullptr; }
	return std::make_shared<const Program>(std::move(r.out));
}

/* ---------------------------------------------------------------- One script in a game */

bool Script::Read(std::vector<std::string> text, std::vector<ScriptProblem> &problems)
{
	ProgramPtr made = ReadScript(text, problems);
	if (!made) return false;
	this->lines = std::move(text);
	this->program = std::move(made);
	this->Restart();
	return true;
}

void Script::Restart()
{
	this->keeps.clear();
	for (auto &[name, v] : this->program->keeps) this->keeps.push_back(v);
	this->waiting.clear();
	this->notes.clear();
	this->pages.clear();
	this->off = false;
	this->faults = 0;
}

void Script::Happens(Event event, std::vector<int64_t> about)
{
	if (this->off || !this->Hears(event)) return;
	/* When it cannot keep up, the days are the first that it misses. */
	if (event == Event::Day) for (const Waiting &w : this->waiting) if (w.event == event) return;
	if (this->waiting.size() < WAITING) this->waiting.push_back({event, std::move(about)});
}

bool Script::Call(Event event, const std::vector<int64_t> &about, const Teller &ask, int32_t day, int64_t *work)
{
	if (!this->program) return true;
	auto f = this->program->events.find(event);
	if (this->off || f == this->program->events.end()) return true;
	std::vector<Value> given(about.begin(), about.end());
	given.resize(size_t(this->program->functions[size_t(f->second)].parameters));
	const ProgramPtr keep = this->program; // The text could be changed by what it does.
	Machine m(*this, ask);
	m.Run(f->second, std::move(given));
	if (m.bad) {
		this->Write(day, m.wrong.line, m.wrong.text);
		if (++this->faults >= int32_t(FAULTS)) { this->off = true; this->waiting.clear(); this->Write(day, m.wrong.line, "Too many faults: this script has stopped."); }
	}
	if (work) *work = m.work;
	return !m.bad;
}

void Script::Write(int32_t day, int32_t line, const std::string &text)
{
	if (this->notes.size() >= NOTES) this->notes.erase(this->notes.begin());
	this->notes.push_back({day, line, text});
}

bool Script::Healthy() const
{
	if (!this->program || this->keeps.size() != this->program->keeps.size() || this->waiting.size() > WAITING || this->notes.size() > NOTES || this->faults < 0) return false;
	auto fits = [](const Atom &a) { return a.words.size() <= TEXT && a.number >= -MOST && a.number <= MOST; };
	for (const Value &v : this->keeps) { if (!fits(v.one) || v.list.size() > LIST) return false; for (const Atom &a : v.list) if (!fits(a)) return false; }
	if (this->Room() > KEEPS) return false;
	for (const Waiting &w : this->waiting) if (w.about.size() > 8) return false;
	return true;
}

bool Scripts::Loaded()
{
	if (this->all.size() > MOST) return false;
	for (auto &[id, s] : this->all) {
		std::vector<ScriptProblem> problems;
		s.program = ReadScript(s.lines, problems);
		if (!id || id >= this->next || s.id != id || !s.Healthy()) return false;
	}
	return true;
}

Script *Scripts::Of(uint8_t company)
{
	if (company) for (auto &[id, s] : this->all) if (s.company == company && s.program->kind == ScriptKind::Rival) return &s;
	return nullptr;
}

void Scripts::Tell(ScriptKind kind, Event event, const std::vector<int64_t> &about)
{
	for (auto &[id, s] : this->all) if (s.program->kind == kind && (kind == ScriptKind::Story || s.company)) s.Happens(event, about);
}

} // namespace rv
