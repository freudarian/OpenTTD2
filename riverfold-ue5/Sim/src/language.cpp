// Riverfold: reading a translation, and finding the sentence that fits.
#include "rv/language.h"
#include "rv/archive.h"
#include "rv/safe.h"
#include <algorithm>

namespace rv {

static constexpr size_t LONGEST = 4000000, MOST_ENTRIES = 40000, MOST_GAPS = 9;

static std::string Trim(const std::string &s)
{
	const size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
	return a == std::string::npos ? "" : rv::Cut(s, a, b - a + 1);
}

/** Cuts "{1} arrives in {2}." at its gaps. False: a gap is written wrongly, or two of them touch. A translation can ask for a form: {1.of}. */
static bool Cut(const std::string &text, std::vector<std::string> &pieces, std::vector<int> &gaps, bool forms = false)
{
	pieces.assign(1, "");
	gaps.clear();
	for (size_t i = 0; i < text.size(); i++) {
		if (text[i] != '{') { if (text[i] == '}') return false; pieces.back() += text[i]; continue; }
		if (forms && i + 2 < text.size() && text[i + 1] >= '1' && text[i + 1] <= '9' && text[i + 2] == '.') {
			const size_t end = text.find('}', i);
			if (end == std::string::npos || end == i + 3 || end > i + 30) return false;
			gaps.push_back(text[i + 1] - '0');
			pieces.push_back("");
			i = end;
			continue;
		}
		if (i + 2 >= text.size() || text[i + 1] < '1' || text[i + 1] > '9' || text[i + 2] != '}' || (!forms && !gaps.empty() && pieces.back().empty())) return false;
		gaps.push_back(text[i + 1] - '0');
		pieces.push_back("");
		i += 2;
	}
	return gaps.size() <= MOST_GAPS;
}

bool Language::Read(const std::string &text, std::vector<Problem> &problems)
{
	const size_t before = problems.size();
	int number = 0;
	auto wrong = [&](const std::string &what) { if (problems.size() < before + 100) problems.push_back({number, what}); };
	if (text.size() > LONGEST) { wrong("This text is too long."); return false; }
	size_t now = SIZE_MAX; // The entry that the next lines belong to.
	for (size_t at = text.compare(0, 3, "\xEF\xBB\xBF") ? 0 : 3; at < text.size();) {
		const size_t end = std::min(text.find('\n', at), text.size());
		const std::string line = Trim(rv::Cut(text, at, end - at));
		at = end + 1;
		number++;
		if (line.empty() || line[0] == '#') continue;
		if (!IsText(line)) { wrong("This is not a text in UTF-8."); continue; }
		const size_t cut = line.find_first_of(" \t");
		const std::string word = line.substr(0, cut), rest = cut == std::string::npos ? "" : Trim(rv::Cut(line, cut));
		if (line.size() > 2000) { wrong("This line is too long."); continue; }
		if (rest.empty()) { wrong("Something must come after \"" + word + "\"."); continue; }
		if (word == "base") { if (this->base.empty()) this->base = rest; continue; }
		if (word == "ones") { this->ones[0] = rest.find('0') != std::string::npos; this->ones[1] = rest.find('1') != std::string::npos; continue; }
		if (word == "language" || word == "name" || word == "maker") { std::string &to = word == "language" ? this->key : word == "name" ? this->name : this->maker; if (to.empty()) to = rest; continue; }
		if (word == "en") {
			Entry e;
			now = SIZE_MAX;
			if (!Cut(rest, e.pieces, e.gaps)) { wrong("Gaps are {1} to {9}, with at least one letter or space between them."); continue; }
			std::vector<int> sorted = e.gaps;
			std::sort(sorted.begin(), sorted.end());
			if (std::adjacent_find(sorted.begin(), sorted.end()) != sorted.end()) { wrong("Each gap has a number of its own."); continue; }
			for (const std::string &p : e.pieces) e.letters += p.size();
			if (!e.gaps.empty() && e.letters < 2) { wrong("This would fit everything."); continue; }
			if (auto old = this->whole.find(rest); old != this->whole.end()) { now = old->second; continue; }
			if (this->all.size() >= MOST_ENTRIES) { wrong("There are too many sentences."); break; }
			now = this->all.size();
			this->whole[rest] = now;
			e.english = rest;
			this->all.push_back(std::move(e));
		} else if (word == "to" || word == "one" || word == "few" || word == "in" || word == "form" || word == "kind" || word == "when") {
			if (now == SIZE_MAX) { wrong("First comes the English sentence, after \"en\"."); continue; }
			Entry &e = this->all[now];
			if (word == "kind") { if (rest.size() > 20) wrong("A kind is one short word."); else e.kind = rest; continue; }
			std::string text = rest, title;
			/* "in button Open", "form of der Kohle", "when 1 f Die {1} ist voll." */
			for (int n = word == "in" || word == "form" ? 1 : word == "when" ? 2 : 0; n > 0; n--) {
				const size_t space = text.find_first_of(" \t");
				title += text.substr(0, space);
				text = space == std::string::npos ? "" : Trim(rv::Cut(text, space));
			}
			if (text.empty() || title.size() > 20) { wrong("After \"" + word + "\" comes " + (word == "when" ? "the number of a gap, a kind and the sentence." : "one short word and the translation.")); continue; }
			std::vector<std::string> pieces;
			std::vector<int> gaps;
			bool good = Cut(text, pieces, gaps, true);
			for (int g : gaps) good &= std::find(e.gaps.begin(), e.gaps.end(), g) != e.gaps.end();
			if (!good) { wrong("This has a gap that the English sentence does not have."); continue; }
			if (word == "to" || word == "one" || word == "few") { (word == "to" ? e.to : word == "one" ? e.one : e.few) = text; continue; }
			std::vector<Way> &ways = word == "in" ? e.places : word == "form" ? e.forms : e.whens;
			auto old = std::find_if(ways.begin(), ways.end(), [&](const Way &w) { return w.name == title; });
			if (old != ways.end()) old->to = text; else if (ways.size() < 20) ways.push_back({title, text}); else wrong("At most 20 of these for one sentence.");
		} else wrong("A line begins with language, name, maker, base, ones, en, to, one, few, in, kind, form or when.");
	}
	this->Sort();
	return problems.size() == before;
}

void Language::Sort()
{
	this->open.assign(257, {});
	for (size_t i = 0; i < this->all.size(); i++) if (const Entry &e = this->all[i]; !e.gaps.empty()) this->open[e.pieces[0].empty() ? 256 : static_cast<unsigned char>(e.pieces[0][0])].push_back(uint32_t(i));
	for (std::vector<uint32_t> &some : this->open) std::stable_sort(some.begin(), some.end(), [&](uint32_t a, uint32_t b) { return this->all[a].letters > this->all[b].letters; });
}

void Language::Fill(const Language &other)
{
	for (const Entry &e : other.all) {
		auto have = this->whole.find(e.english);
		if (have != this->whole.end()) { if (this->all[have->second].to.empty()) this->all[have->second] = e; continue; }
		if (this->all.size() >= MOST_ENTRIES) break;
		this->whole[e.english] = this->all.size();
		this->all.push_back(e);
	}
	this->Sort();
}

void FillBases(std::vector<Language> &all)
{
	const std::vector<Language> before = all;
	for (Language &l : all) {
		const std::string first = l.key.substr(0, l.key.find('-'));
		const Language *base = nullptr;
		for (const Language &o : before) if (o.key != l.key && !l.base.empty() && o.key == l.base) base = &o;
		if (l.base.empty() && l.key != first) {
			for (const Language &o : before) if (o.key != l.key && o.key.substr(0, o.key.find('-')) == first && (!base || o.key == first)) base = &o;
		}
		if (base) l.Fill(*base);
	}
}

int Suits(const std::vector<Language> &all, const std::string &system)
{
	std::string want;
	for (const char c : system) { if (c == '.' || c == '@') break; want += c == '_' ? '-' : c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c; }
	auto small = [](std::string s) { for (char &c : s) if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a'); return s; };
	const std::string first = want.substr(0, want.find('-'));
	int best = -1, how = 0;
	for (size_t i = 0; i < all.size(); i++) {
		const std::string key = small(all[i].key);
		const int fits = key == want ? 3 : key == first ? 2 : !first.empty() && key.substr(0, key.find('-')) == first ? 1 : 0;
		if (fits > how) { how = fits; best = int(i); }
	}
	return best;
}

std::string Pretend(const std::string &s)
{
	static const std::pair<char, const char *> accents[] = {{'a', "ã"}, {'e', "é"}, {'i', "ï"}, {'o', "õ"}, {'u', "ü"}, {'n', "ñ"}, {'c', "ç"}, {'A', "Ä"}, {'E', "É"}, {'O', "Ö"}, {'U', "Ü"}};
	std::string out = "[";
	int letters = 0;
	for (size_t i = 0; i < s.size(); i++) {
		const char c = s[i];
		letters += (static_cast<unsigned char>(c) & 0xC0) != 0x80;
		const char *to = nullptr;
		for (auto &[from, accent] : accents) if (from == c) to = accent;
		if (to) out += to; else out += c;
	}
	/* Short words grow most. */
	for (int more = letters < 10 ? (letters + 1) / 2 : letters / 3, k = 0; k < more; k++) out += k % 6 == 0 ? " " : k % 6 == 3 ? "ß" : "o";
	return s.empty() ? s : out + "]";
}

/** The first and the last piece stand at the ends. Those between are looked for from the left. */
bool Language::Fits(const Entry &e, const std::string &text, std::vector<std::string> &found)
{
	const std::string &first = e.pieces.front(), &last = e.pieces.back();
	if (text.size() < e.letters + e.gaps.size() || text.compare(0, first.size(), first) || text.compare(text.size() - last.size(), last.size(), last)) return false;
	found.assign(MOST_GAPS + 1, "");
	size_t at = first.size();
	const size_t end = text.size() - last.size();
	for (size_t i = 0; i < e.gaps.size(); i++) {
		size_t next = end;
		if (i + 1 < e.gaps.size()) {
			const std::string &piece = e.pieces[i + 1];
			next = text.find(piece, at + 1);
			if (next == std::string::npos || next + piece.size() > end) return false;
		}
		if (next <= at) return false;
		found[size_t(e.gaps[i])] = rv::Cut(text, at, next - at);
		at = next + e.pieces[i + 1].size();
	}
	return true;
}

/** The number in "1,250" or "12". Less than 0: it is no number. */
static int64_t NumberIn(const std::string &s)
{
	int64_t n = 0;
	if (s.empty() || s.size() > 18) return -1;
	for (char c : s) if (c >= '0' && c <= '9') n = n * 10 + (c - '0'); else if (c != ',') return -1;
	return n;
}

/** "coal" for "Coal", at the beginning of a sentence. */
static std::string Capital(std::string s)
{
	if (s.empty()) return s;
	const auto c = static_cast<unsigned char>(s[0]);
	if (c >= 'a' && c <= 'z') s[0] = char(c - 'a' + 'A');
	else if (c == 0xC3 && s.size() > 1) if (const auto d = static_cast<unsigned char>(s[1]); d >= 0xA0 && d <= 0xBE && d != 0xB7) s[1] = char(d - 0x20); // Those of western Europe.
	return s;
}

const Language::Entry *Language::Word(const std::string &english, bool &capital) const
{
	capital = false;
	if (auto e = this->whole.find(english); e != this->whole.end() && !this->all[e->second].to.empty()) return &this->all[e->second];
	if (english.empty() || english[0] < 'A' || english[0] > 'Z') return nullptr;
	std::string small = english;
	small[0] = char(small[0] - 'A' + 'a');
	auto e = this->whole.find(small);
	capital = true;
	return e == this->whole.end() || this->all[e->second].to.empty() ? nullptr : &this->all[e->second];
}

const Language::Entry *Language::Pattern(const std::string &english, std::vector<std::string> &found) const
{
	if (this->open.empty() || english.empty()) return nullptr;
	const std::vector<uint32_t> &a = this->open[static_cast<unsigned char>(english[0])], &b = this->open[256];
	for (size_t i = 0, k = 0; i < a.size() || k < b.size();) {
		const bool first = k >= b.size() || (i < a.size() && this->all[a[i]].letters >= this->all[b[k]].letters);
		const Entry &e = this->all[first ? a[i++] : b[k++]];
		if (!e.to.empty() && Fits(e, english, found)) return &e;
	}
	return nullptr;
}

std::string Language::Say(const std::string &english, const char *place, int depth, int &work) const
{
	if (english.empty() || depth > 40 || --work < 0) return english;
	bool capital = false;
	if (const Entry *e = this->Word(english, capital)) {
		const std::string *to = &e->to;
		if (*place) for (const Way &w : e->places) if (w.name == place) to = &w.to;
		if (e->gaps.empty()) return capital ? Capital(*to) : *to;
	}
	std::vector<std::string> found;
	const Entry *e = this->Pattern(english, found);
	if (!e) return english;
	const std::string *to = &e->to;
	for (int g : e->gaps) if (const int64_t n = NumberIn(found[size_t(g)]); n >= 0) {
		if (n <= 1 ? this->ones[n] && !e->one.empty() : false) to = &e->one;
		else if (n % 10 >= 2 && n % 10 <= 4 && n % 100 / 10 != 1 && !e->few.empty()) to = &e->few;
		break;
	}
	if (to == &e->to) for (const Way &w : e->whens) {
		const int g = w.name[0] - '0';
		if (g < 1 || g > 9) continue;
		if (const Entry *word = this->Word(found[size_t(g)], capital); word && word->kind == rv::Cut(w.name, 1)) { to = &w.to; break; }
	}
	std::string out;
	for (size_t k = 0; k < to->size(); k++) {
		if ((*to)[k] != '{') { out += (*to)[k]; continue; }
		const size_t end = to->find('}', k);
		const std::string &what = found[size_t((*to)[k + 1] - '0')];
		std::string said;
		if (end > k + 2) if (const Entry *word = this->Word(what, capital)) for (const Way &w : word->forms) if (w.name == to->substr(k + 3, end - k - 3)) said = w.to;
		out += said.empty() ? this->Say(what, "", depth + 1, work) : said;
		k = end;
		if (out.size() > 20000) return english;
	}
	return out;
}

bool Language::Knows(const std::string &english) const
{
	std::vector<std::string> found;
	bool capital;
	return this->Word(english, capital) || this->Pattern(english, found);
}

} // namespace rv
