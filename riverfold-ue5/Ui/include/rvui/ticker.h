// Riverfold: the line at the lower edge where small news runs by, with "Paused" and "Saving" at its beginning. See Docs/ticker.md.
//
//     another world:   ticker.Clear();
//     each frame:      ticker.runs = taste.news_runs;
//                      while (ticker.Wants()) { auto line = desk.NextLine(now); if (!line) break; ticker.Add(*line, taste, language); }
//                      ticker.Signs(loop.Is().saving, together.Paused(), loop.InMenu(), language, seconds);
//                      if (!ticker.Empty()) for (const Ticker::Piece &p : ticker.Step(seconds, wide, high, mouse, measure)) draw p.icon and p.text at p.x;
//     a click:         if (auto act = ticker.Click(x, ask)) carry it out;
#pragma once
#include "rv/language.h"
#include "rv/paper.h"
#include "rvui/sheet.h"
#include "rv/safe.h"
#include <deque>
#include <optional>

namespace rvui {

/** The picture of a kind of news. */
const char *IconOf(rv::NewsGroup group);

class Ticker {
public:
	/** Something to draw. Clip it to the line: at its ends a piece is only partly there. All sizes are in the units of `wide`. */
	struct Piece {
		double x = 0, wide = 0;                ///< From the left end of the line. The picture comes first, as wide as the line is high, and then the text.
		const char *icon = "";
		std::string text;
		Tone tone = Tone::Normal;
		double shown = 1;                      ///< 0 to 1: how clear it is.
		bool over = false;                     ///< The mouse is on it.
		bool sign = false;                     ///< "Paused" or "Saving": it stands still, and in front of the news.
	};
	/** How wide a text will be. */
	using Measure = rv::SafeFunction<double(const std::string &text)>;

	static constexpr size_t MOST = 12;         ///< So many wait. When there is more, the oldest are only in the list of the past.
	static constexpr double GAP = 48, SPEED = 95, STANDS = 7; ///< Units between two lines, units in a second, and seconds that a line stands when nothing may run.

	bool runs = true;                          ///< Taste::news_runs. False: each line stands there for a moment.
	bool Wants() const { return this->all.size() < MOST; }
	void Add(const rv::Line &line, const Taste &taste, const rv::Language *language = nullptr); ///< Null: English.
	void Signs(bool saving, bool paused, bool menu, const rv::Language *language, double seconds); ///< In the menu everything stands still, so nothing is told about that.
	void Clear() { this->all.clear(); this->save_left = 0; this->saving = this->paused = false; this->drawn.clear(); }
	bool Empty() const { return this->all.empty() && !this->paused && this->save_left <= 0; } ///< Nothing to show: leave the whole line away.

	/** Moves the news. @param high Of the line: a picture is as wide. @param mouse Where it is on the line, or below 0: not there. The news stands still under it. */
	const std::vector<Piece> &Step(double seconds, double wide, double high, double mouse, const Measure &measure);
	/** To the place of a line, or to the list of all news. Nothing: there is no news at this place. */
	std::optional<Act> Click(double x, const Ask &ask) const;

private:
	struct News {
		std::string text;
		const char *icon = "";
		Tone tone = Tone::Normal;
		rv::Vec2 p;
		bool has_place = false;
		double x = 0, wide = -1, stood = 0;    ///< Wide below 0: not measured, so not on the line yet.
	};
	std::deque<News> all;                      ///< The first one is the furthest to the left.
	std::vector<Piece> drawn;
	std::vector<size_t> which;                 ///< For each piece the number in `all`.
	std::string save_text, pause_text;
	double save_left = 0, last_wide = 0;
	bool saving = false, paused = false;
};

} // namespace rvui
