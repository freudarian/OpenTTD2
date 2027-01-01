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
		if (word == "likes") { this->likes += rest + "\n"; continue; }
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
			std::string said = rest, title;
			/* "in button Open", "form of der Kohle", "when 1 f Die {1} ist voll." */
			for (int n = word == "in" || word == "form" ? 1 : word == "when" ? 2 : 0; n > 0; n--) {
				const size_t space = said.find_first_of(" \t");
				title += said.substr(0, space);
				said = space == std::string::npos ? "" : Trim(rv::Cut(said, space));
			}
			if (said.empty() || title.size() > 20) { wrong("After \"" + word + "\" comes " + (word == "when" ? "the number of a gap, a kind and the sentence." : "one short word and the translation.")); continue; }
			std::vector<std::string> pieces;
			std::vector<int> gaps;
			bool good = Cut(said, pieces, gaps, true);
			for (int g : gaps) good &= std::find(e.gaps.begin(), e.gaps.end(), g) != e.gaps.end();
			if (!good) { wrong("This has a gap that the English sentence does not have."); continue; }
			if (word == "to" || word == "one" || word == "few") { (word == "to" ? e.to : word == "one" ? e.one : e.few) = said; continue; }
			std::vector<Way> &ways = word == "in" ? e.places : word == "form" ? e.forms : e.whens;
			auto old = std::find_if(ways.begin(), ways.end(), [&](const Way &w) { return w.name == title; });
			if (old != ways.end()) old->to = said; else if (ways.size() < 20) ways.push_back({title, said}); else wrong("At most 20 of these for one sentence.");
		} else wrong("A line begins with language, name, maker, likes, base, ones, en, to, one, few, in, kind, form or when.");
	}
	this->Sort();
	return problems.size() == before;
}

void Language::Sort()
{
	/* By the first letter; or by the last one, for those that begin with a gap; or in the last list, for those that also end with one. */
	this->open.assign(513, {});
	for (size_t i = 0; i < this->all.size(); i++) if (const Entry &e = this->all[i]; !e.gaps.empty()) {
		const std::string &first = e.pieces.front(), &last = e.pieces.back();
		this->open[!first.empty() ? static_cast<unsigned char>(first[0]) : !last.empty() ? 256 + static_cast<unsigned char>(last.back()) : 512].push_back(uint32_t(i));
	}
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

/** Whether both are letters, so that a word would be cut in two: "Grow" and "th of" is not the fourth of something. */
static bool InWord(char a, char b) { auto letter = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c & 0x80); }; return letter(a) && letter(b); }

/** The first and the last piece stand at the ends. Those between are looked for from the left, or from the right. */
bool Language::Fits(const Entry &e, const std::string &text, std::vector<std::string> &found, bool back)
{
	const std::string &first = e.pieces.front(), &last = e.pieces.back();
	if (text.size() < e.letters + e.gaps.size() || text.compare(0, first.size(), first) || text.compare(text.size() - last.size(), last.size(), last)) return false;
	found.assign(MOST_GAPS + 1, "");
	size_t at = first.size(), end = text.size() - last.size();
	if (back) {
		for (size_t i = e.gaps.size(); i-- > 0;) {
			size_t from = at;
			if (i) {
				const std::string &piece = e.pieces[i];
				if (end < piece.size() + 1) return false;
				const size_t place = text.rfind(piece, end - piece.size() - 1);
				if (place == std::string::npos || place < at) return false;
				from = place + piece.size();
			}
			if (end <= from || InWord(from ? text[from - 1] : ' ', text[from]) || InWord(text[end - 1], end < text.size() ? text[end] : ' ')) return false;
			found[size_t(e.gaps[i])] = rv::Cut(text, from, end - from);
			if (i) end = from - e.pieces[i].size();
		}
		return true;
	}
	for (size_t i = 0; i < e.gaps.size(); i++) {
		size_t next = end;
		if (i + 1 < e.gaps.size()) {
			const std::string &piece = e.pieces[i + 1];
			next = text.find(piece, at + 1);
			if (next == std::string::npos || next + piece.size() > end) return false;
		}
		if (next <= at || InWord(text[at - (at > 0)], at ? text[at] : ' ') || InWord(text[next - 1], next < text.size() ? text[next] : ' ')) return false;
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
static std::string Capital(std::string s, bool dutch = false)
{
	if (s.empty()) return s;
	if (dutch && s.starts_with("ij")) return "IJ" + rv::Cut(s, 2);
	const auto c = static_cast<unsigned char>(s[0]);
	if (c >= 'a' && c <= 'z') s[0] = char(c - 'a' + 'A');
	else if (c == 0xC3 && s.size() > 1) if (const auto d = static_cast<unsigned char>(s[1]); d >= 0xA0 && d <= 0xBE && d != 0xB7) s[1] = char(d - 0x20); // Those of western Europe.
	return s;
}

/** "Kohle" for "coal" becomes "kohle" when only "Coal" is in the list. */
static std::string Small(std::string s)
{
	if (s.size() > 1 && s[0] >= 'A' && s[0] <= 'Z' && !(s[1] >= 'A' && s[1] <= 'Z')) s[0] = char(s[0] - 'A' + 'a');
	return s;
}

/** Changes: 1 when it must get a capital, -1 when it must lose one. */
const Language::Entry *Language::Word(const std::string &english, int &changes) const
{
	changes = 0;
	auto at = [&](const std::string &s) { auto e = this->whole.find(s); return e == this->whole.end() || this->all[e->second].to.empty() ? nullptr : &this->all[e->second]; };
	if (const Entry *e = at(english)) return e;
	if (english.empty()) return nullptr;
	std::string other = english;
	if (english[0] >= 'A' && english[0] <= 'Z') { other[0] = char(other[0] - 'A' + 'a'); changes = 1; }
	else if (english[0] >= 'a' && english[0] <= 'z') { other[0] = char(other[0] - 'a' + 'A'); changes = -1; }
	else return nullptr;
	return at(other);
}

template <typename F> void Language::Patterns(const std::string &english, std::vector<std::string> &found, F take) const
{
	if (this->open.empty() || english.empty()) return;
	const std::vector<uint32_t> *lists[] = {&this->open[static_cast<unsigned char>(english[0])], &this->open[256 + static_cast<unsigned char>(english.back())], &this->open[512]};
	size_t at[3] = {};
	while (true) {
		int best = -1;
		for (int l = 0; l < 3; l++) if (at[l] < lists[l]->size() && (best < 0 || this->all[(*lists[l])[at[l]]].letters > this->all[(*lists[best])[at[best]]].letters)) best = l;
		if (best < 0) return;
		const Entry &e = this->all[(*lists[best])[at[best]++]];
		if (e.to.empty() || !Fits(e, english, found)) continue;
		if (take(e)) return;
		/* "Large town, 300 people, $ 5" can be cut at either comma. */
		if (e.gaps.size() > 1 && e.gaps.size() < 4) if (std::vector<std::string> first_cut = found; Fits(e, english, found, true) && found != first_cut && take(e)) return;
	}
}

/** How much English is in what nobody could translate. Words with a capital are mostly names, so they count little. Units are the same everywhere. */
static int Left(const std::string &s)
{
	int n = 0;
	for (size_t i = 0; i < s.size();) {
		size_t end = i;
		while (end < s.size() && s[end] != ' ') end++;
		size_t letters = 0;
		while (i + letters < end && s[i + letters] >= 'a' && s[i + letters] <= 'z') letters++;
		const std::string word = rv::Cut(s, i, letters);
		n += letters >= 2 && word != "km" && word != "ha" && word != "ms" ? 1000 : 10 * (!letters && s[i] >= 'A' && s[i] <= 'Z' && end - i > 1);
		i = end + 1;
	}
	return n;
}

std::string Language::Put(const Entry &e, const std::vector<std::string> &found, int depth, Search &search, int &left) const
{
	int changes;
	const std::string *to = &e.to;
	for (int g : e.gaps) if (const int64_t n = NumberIn(found[size_t(g)]); n >= 0) {
		if (n <= 1 ? this->ones[n] && !e.one.empty() : false) to = &e.one;
		else if (n % 10 >= 2 && n % 10 <= 4 && n % 100 / 10 != 1 && !e.few.empty()) to = &e.few;
		break;
	}
	if (to == &e.to) for (const Way &w : e.whens) {
		const int g = w.name[0] - '0';
		if (g < 1 || g > 9) continue;
		if (const Entry *word = this->Word(found[size_t(g)], changes); word && word->kind == rv::Cut(w.name, 1)) { to = &w.to; break; }
	}
	std::string out;
	for (size_t k = 0; k < to->size(); k++) {
		if ((*to)[k] != '{') { out += (*to)[k]; continue; }
		const size_t end = to->find('}', k);
		const std::string &what = found[size_t((*to)[k + 1] - '0')];
		std::string said;
		if (end > k + 2) if (const Entry *word = this->Word(what, changes)) for (const Way &w : word->forms) if (w.name == to->substr(k + 3, end - k - 3)) said = w.to;
		if (said.empty()) {
			Said part = this->Find(what, "", depth + 1, search);
			said = std::move(part.text);
			left += part.left;
		}
		out += said;
		k = end;
		if (out.size() > 20000) return "";
	}
	return out;
}

/** Where a sentence ends and another one begins, or npos. */
static size_t NextSentence(const std::string &s)
{
	for (size_t at = 0; (at = s.find(". ", at)) != std::string::npos; at++) {
		const char c = at + 2 < s.size() ? s[at + 2] : ' ';
		if (at && ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '"' || c == '$' || (c & 0x80))) return at + 2;
	}
	return std::string::npos;
}

/**
 * Several sentences can fit: "A bus. It is late." is "{1}. {2}", but also "{1} is {2}". The one with the most letters of its own is taken,
 * unless words in its gaps stay English and another one does better.
 */
Language::Said Language::Find(const std::string &english, const char *place, int depth, Search &search) const
{
	if (english.empty()) return {};
	if (depth > 40) return {english, Left(english)};
	int changes = 0;
	if (const Entry *e = this->Word(english, changes)) {
		const std::string *to = &e->to;
		if (*place) for (const Way &w : e->places) if (w.name == place) to = &w.to;
		if (e->gaps.empty()) return {changes > 0 ? Capital(*to, this->key.starts_with("nl")) : changes < 0 ? Small(*to) : *to, 0};
	}
	if (const auto known = search.known.find(english); known != search.known.end()) return known->second;
	Said best;
	bool any = false;
	auto better = [&](Said now) { if (!now.text.empty() && (!any || now.left < best.left)) { best = std::move(now); any = true; } return any && best.left <= 1; };
	std::vector<std::string> found;
	this->Patterns(english, found, [&](const Entry &e) {
		if (any && --search.work < 0) return true;
		/* Of two that are equally good, the one with fewer parts: a whole sentence in a gap is better than a piece of one. */
		Said now{"", 1};
		now.text = this->Put(e, found, depth, search, now.left);
		if (e.to[0] == '{' && english[0] >= 'A' && english[0] <= 'Z') now.text = Capital(now.text, this->key.starts_with("nl"));
		return better(std::move(now));
	});
	/* Sentence by sentence, and a sentence that is in the list without its full stop. */
	if (!any || best.left > 1) if (const size_t cut = NextSentence(english); cut != std::string::npos) {
		Said a = this->Find(rv::Cut(english, 0, cut - 1), "", depth + 1, search), b = this->Find(rv::Cut(english, cut), "", depth + 1, search);
		better({a.text + " " + b.text, a.left + b.left + 1});
	}
	if ((!any || best.left > 1) && english.size() > 2 && english.back() == '.' && english[english.size() - 2] != '.') {
		Said a = this->Find(rv::Cut(english, 0, english.size() - 1), "", depth + 1, search);
		better({a.text + ".", a.left});
	}
	if (!any) best = {english, Left(english)};
	return search.known[english] = best;
}

std::string Language::Say(const std::string &english, const char *place) const
{
	Search search;
	std::string out;
	if (english.find('\n') == std::string::npos || this->whole.contains(english)) { out = this->Find(english, place, 0, search).text; return this->last ? this->last(out) : out; }
	for (size_t at = 0; at <= english.size();) {
		const size_t end = std::min(english.find('\n', at), english.size());
		out += (at ? "\n" : "") + this->Find(rv::Cut(english, at, end - at), place, 0, search).text;
		at = end + 1;
	}
	return this->last ? this->last(out) : out;
}

bool Language::Knows(const std::string &english) const
{
	std::vector<std::string> found;
	int changes;
	bool fits = this->Word(english, changes);
	if (!fits) this->Patterns(english, found, [&](const Entry &) { return fits = true; });
	return fits;
}

} // namespace rv
