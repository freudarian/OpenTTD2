// Riverfold: how the player likes money, sizes and dates to be written. The rules and the windows always write "$ 1,250", "120 km/h" and "3 Mar 1925";
// one function changes those texts when they are ready. So nobody who makes a window has to think of it. See Docs/likes.md.
#pragma once
#include "rv/language.h"
#include "rvui/sheet.h"

namespace rvui {

struct Preview;
/** Any English text of the game in the style of the player. Not before a translation: see Finish(). For what comes from Make, See, Use and Over it is done already. */
std::string Written(const Style &style, const std::string &text);
inline std::string Written(const Taste &taste, const std::string &text) { return taste.tongue ? text : Written(taste.style, text); }
inline std::string Written(const Ask &ask, const std::string &text) { return ask.taste ? Written(*ask.taste, text) : text; }
/** In another language the style comes after the translation, which knows its own words for units and months. Call it once, before others may use the language. */
void Finish(rv::Language &language, const Style &style);
/** How money and numbers are usually written in that language, for who chooses it. Null: English. */
Style StyleOf(const rv::Language *language);
/** The number of a field (Need::Number) as text, for a slider or a field that changes: the player's own unit and sign. */
std::string TextOf(const Input &input, int64_t number);

/* For windows.cpp and the like. Each exactly once. With a taste that has a language only the fields change, and Finish() does the texts. */
void Dress(const Taste &taste, Sheet &sheet);
void Dress(const Taste &taste, Preview &preview);
void Dress(const Taste &taste, Button &button);
void Dress(const Style &style, Sheet &sheet);
void Dress(const Style &style, Preview &preview);
void Dress(const Style &style, Button &button);

} // namespace rvui
