// Riverfold: other languages. The rules speak English, and only the window translates, so players with other languages can play together.
#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>
#include "rv/safe.h"

namespace rv {

/** One translation, read from a text. See Docs/languages.md. It never changes anything in a game. */
class Language {
public:
	struct Problem { int line = 0; std::string text; };
	std::string key, name, maker;          ///< "nl" or "pt-BR", "Nederlands".
	std::string likes;                     ///< How money and numbers are usually written there, as lines of the settings: "thousands = 1", "sign = €".
	SafeFunction<std::string(const std::string &)> last; ///< What still happens to a finished translation. Empty: nothing. Set it before others may use the language.
	std::string base;                      ///< The language whose sentences stand in for those that are missing. FillBases() does it.

	/** Reads a text in UTF-8 and adds it to what is there, so an add-on can bring only its own words. A sentence that is there already gets the newer translation. */
	bool Read(const std::string &text, std::vector<Problem> &problems);
	/** Takes from another one what is missing here. */
	void Fill(const Language &other);
	/** The translation of anything that the rules or the windows say. What is not known stays English. Safe on any thread.
	 * @param place Where it stands, for a word that needs another translation there: "button", "title", "column". */
	std::string Say(const std::string &english, const char *place = "") const;
	bool Knows(const std::string &english) const; ///< For makers: collect what is not known while playing.
	size_t Size() const { return this->all.size(); }

private:
	struct Way { std::string name, to; }; ///< A form of a word ("of" and "der Kohle"), a sentence for a kind of word, or a translation in one place.
	/** "{1} arrives in {2}." Pieces: what stands before, between and behind the gaps. */
	struct Entry {
		std::string english;
		std::vector<std::string> pieces;
		std::vector<int> gaps;             ///< Which number each gap has.
		std::string to, one, few;          ///< One and few: when the first number in the sentence asks for it.
		std::string kind;                  ///< Of a word: "f", "m", "n", or anything the translator likes. Sentences around it can ask for that.
		std::vector<Way> forms, places, whens; ///< The name of a When is the gap and the kind: "1f".
		size_t letters = 0;                ///< Of its own. The entry with the most of them fits best.
	};
	std::vector<Entry> all;
	std::unordered_map<std::string, size_t> whole; ///< Every English text.
	std::vector<std::vector<uint32_t>> open; ///< Those with gaps, in lists by a letter at one of their ends. The longest first.
	bool ones[2] = {false, true};          ///< Whether 0 and 1 are one thing.

	/** A translation, and how many words in it stayed English. */
	struct Said { std::string text; int left = 0; };
	/** What was said already for one sentence, and how much longer to look for something better. */
	struct Search { std::unordered_map<std::string, Said> known; int work = 100; };
	Said Find(const std::string &english, const char *place, int depth, Search &search) const;
	std::string Put(const Entry &entry, const std::vector<std::string> &found, int depth, Search &search, int &left) const;
	const Entry *Word(const std::string &english, int &changes) const;
	/** Calls `take` for each sentence with gaps that fits, the one with the most letters of its own first, until it says true. */
	template <typename F> void Patterns(const std::string &english, std::vector<std::string> &found, F take) const;
	void Sort();
	static bool Fits(const Entry &entry, const std::string &text, std::vector<std::string> &found, bool back = false);
};

/** Lets each language take from its base what it misses. Without a base, "pt-BR" takes it from "pt", or else from another "pt-". Call it once, when all files have been read. */
void FillBases(std::vector<Language> &languages);
/** The place in the list that suits the computer of the player: "pt-BR", "pt_BR.UTF-8" or "pt". -1: English. */
int Suits(const std::vector<Language> &languages, const std::string &system);
/** A pretend translation, to try windows with: accents on the letters, and a third longer, as German and French often are. Signs at both ends show a text that is cut off or put together. */
std::string Pretend(const std::string &english);

} // namespace rv
