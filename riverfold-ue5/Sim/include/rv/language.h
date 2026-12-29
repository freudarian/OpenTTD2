// Riverfold: other languages. The rules speak English, and only the window translates, so players with other languages can play together.
#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace rv {

/** One translation, read from a text. See Docs/add-ons.md, "Languages". It never changes anything in a game. */
class Language {
public:
	struct Problem { int line = 0; std::string text; };
	std::string key, name, maker;          ///< "nl", "Nederlands".

	/** Reads a text in UTF-8 and adds it to what is there, so an add-on can bring only its own words. A sentence that is there already gets the newer translation. */
	bool Read(const std::string &text, std::vector<Problem> &problems);
	/** The translation of anything that the rules or the windows say. What is not known stays English. Safe on any thread. */
	std::string Say(const std::string &english) const { return this->Say(english, 0); }
	bool Knows(const std::string &english) const; ///< For makers: collect what is not known while playing.
	size_t Size() const { return this->all.size(); }

private:
	/** "{1} arrives in {2}." Pieces: what stands before, between and behind the gaps. */
	struct Entry {
		std::vector<std::string> pieces;
		std::vector<int> gaps;             ///< Which number each gap has.
		std::string to, one, few;          ///< One and few: when the first number in the sentence asks for it.
		size_t letters = 0;                ///< Of its own. The entry with the most of them fits best.
	};
	std::vector<Entry> all;
	std::unordered_map<std::string, size_t> whole; ///< Sentences without gaps, and the texts of all others.
	std::vector<size_t> open;              ///< Those with gaps, the longest first.

	std::string Say(const std::string &english, int depth) const;
	static bool Fits(const Entry &entry, const std::string &text, std::vector<std::string> &found);
};

} // namespace rv
