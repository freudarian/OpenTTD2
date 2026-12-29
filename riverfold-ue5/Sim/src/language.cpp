// Riverfold: reading a translation, and finding the sentence that fits.
#include "rv/language.h"
#include "rv/archive.h"
#include <algorithm>

namespace rv {

static constexpr size_t LONGEST = 4000000, MOST_ENTRIES = 40000, MOST_GAPS = 9;

static std::string Trim(const std::string &s)
{
	const size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
	return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

/** Cuts "{1} arrives in {2}." at its gaps. False: a gap is written wrongly, or two of them touch. */
static bool Cut(const std::string &text, std::vector<std::string> &pieces, std::vector<int> &gaps)
{
	pieces.assign(1, "");
	gaps.clear();
	for (size_t i = 0; i < text.size(); i++) {
		if (text[i] != '{') { if (text[i] == '}') return false; pieces.back() += text[i]; continue; }
		if (i + 2 >= text.size() || text[i + 1] < '1' || text[i + 1] > '9' || text[i + 2] != '}' || (!gaps.empty() && pieces.back().empty())) return false;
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
		const std::string line = Trim(text.substr(at, end - at));
		at = end + 1;
		number++;
		if (line.empty() || line[0] == '#') continue;
		if (!IsText(line)) { wrong("This is not a text in UTF-8."); continue; }
		const size_t cut = line.find_first_of(" \t");
		const std::string word = line.substr(0, cut), rest = cut == std::string::npos ? "" : Trim(line.substr(cut));
		if (line.size() > 2000) { wrong("This line is too long."); continue; }
		if (rest.empty()) { wrong("Something must come after \"" + word + "\"."); continue; }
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
			if (!e.gaps.empty()) this->open.push_back(now);
			this->all.push_back(std::move(e));
		} else if (word == "to" || word == "one" || word == "few") {
			if (now == SIZE_MAX) { wrong("First comes the English sentence, after \"en\"."); continue; }
			Entry &e = this->all[now];
			std::vector<std::string> pieces;
			std::vector<int> gaps;
			bool good = Cut(rest, pieces, gaps) || rest.find("}{") != std::string::npos;
			for (int g : gaps) good &= std::find(e.gaps.begin(), e.gaps.end(), g) != e.gaps.end();
			if (!good) { wrong("This has a gap that the English sentence does not have."); continue; }
			(word == "to" ? e.to : word == "one" ? e.one : e.few) = rest;
		} else wrong("A line begins with language, name, maker, en, to, one or few.");
	}
	std::stable_sort(this->open.begin(), this->open.end(), [&](size_t a, size_t b) { return this->all[a].letters > this->all[b].letters; });
	return problems.size() == before;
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
		found[size_t(e.gaps[i])] = text.substr(at, next - at);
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

std::string Language::Say(const std::string &english, int depth) const
{
	if (english.empty() || depth > 4) return english;
	if (auto e = this->whole.find(english); e != this->whole.end() && this->all[e->second].gaps.empty()) return this->all[e->second].to.empty() ? english : this->all[e->second].to;
	std::vector<std::string> found;
	for (size_t i : this->open) {
		const Entry &e = this->all[i];
		if (e.to.empty() || !Fits(e, english, found)) continue;
		const std::string *to = &e.to;
		for (int g : e.gaps) if (const int64_t n = NumberIn(found[size_t(g)]); n >= 0) {
			if (n == 1 && !e.one.empty()) to = &e.one;
			else if (n % 10 >= 2 && n % 10 <= 4 && n % 100 / 10 != 1 && !e.few.empty()) to = &e.few;
			break;
		}
		std::string out;
		for (size_t k = 0; k < to->size(); k++) {
			if ((*to)[k] == '{' && k + 2 < to->size()) { out += this->Say(found[size_t((*to)[k + 1] - '0')], depth + 1); k += 2; } else out += (*to)[k];
			if (out.size() > 20000) return english;
		}
		return out;
	}
	return english;
}

bool Language::Knows(const std::string &english) const
{
	std::vector<std::string> found;
	if (auto e = this->whole.find(english); e != this->whole.end()) return !this->all[e->second].to.empty();
	for (size_t i : this->open) if (!this->all[i].to.empty() && Fits(this->all[i], english, found)) return true;
	return false;
}

} // namespace rv
