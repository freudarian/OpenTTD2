// Riverfold: windows in the language of the player. Everything is made in English, and one call translates it when it is ready. See Docs/languages.md.
#pragma once
#include "rv/language.h"
#include "rvui/tools.h"
#include "rv/safe.h"

namespace rvui {

/** Every text that the player sees, with the place where it stands: "title", "column", "button", "width" (only to measure a column), or nothing. For translating, and for a test of all texts. Not what the player typed. */
using EachText = rv::SafeFunction<void(std::string &text, const char *place)>;
void Texts(Sheet &sheet, const EachText &each);
void Texts(Preview &preview, const EachText &each);
void Texts(Button &button, const EachText &each);
void Texts(Act &act, const EachText &each);

/** The last thing before drawing, after Make, See, Use or Over. Also what a button answers later is translated then. The language must live as long as the window: keep it in a shared_ptr. Null: English. */
void Translate(const std::shared_ptr<const rv::Language> &language, Sheet &sheet);
void Translate(const std::shared_ptr<const rv::Language> &language, Preview &preview);
void Translate(const std::shared_ptr<const rv::Language> &language, Act &act);
/** To try windows with long texts and accents, before there is a translation. */
void Pretend(Sheet &sheet);
void Pretend(Preview &preview);

} // namespace rvui
