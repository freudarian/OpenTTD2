# The line with small news

`rvui::Ticker` in `Ui/include/rvui/ticker.h`. It knows where every piece of the line at the lower edge is. The game only draws them. Tested without Unreal: `ui_ticker`.

## What the player sees

- Small news runs by from the right to the left, evenly, slow enough to read. Under the mouse it stands still.
- A click goes to the place. News without a place opens the window News.
- "Paused" and "Saving" stand still at the left end, in front of the news. "Saving" can be seen for at least a second, because most games are on the disk sooner than that. Behind the main menu "Paused" is left away.
- Accidents are red, news about others is a little dimmer.
- When there is nothing to tell, the whole line is gone.
- "Your choices", part "Windows and news": without "Running news" each line stands at the same place for a moment, one after the other. For who does not like movement.
- With much news it runs faster, at most twice as fast. More than twelve lines never wait: the oldest that nobody has seen yet stay only in the list of the window News.
- What becomes one line, a page of the newspaper, or nothing, is up to the settings of the window News (`NewsDesk::choice`), as before.

## Connecting it

Done in `RvTicker.cpp`, at the left of the bars; `-RvNoTicker` turns it off. Never built in Unreal yet. How it works:

    ticker.runs = taste.news_runs;
    while (ticker.Wants()) { auto line = desk.NextLine(now); if (!line) break; ticker.Add(*line, taste, language); }
    ticker.Signs(loop.Is().saving, together.Paused(), loop.InMenu(), language, seconds);
    if (ticker.Empty()) return;
    for (const Ticker::Piece &p : ticker.Step(seconds, wide, high, mouse, measure)) ...

- One `Ticker` for each player, beside the `NewsDesk`. `Clear()` when another world comes.
- `wide` and `high`: of the line, in units of a screen of 1080 high (divide pixels by `S`). `high` 32. `mouse`: from the left end of the line in the same units, or -1 when the mouse is not on the line, or a window lies over it.
- `measure`: the width of a text in the font of the line, in those units (`GetTextSize`).
- Draw the paper of the line first, clip to it, then each piece: the picture `icon` at `x`, `high` wide, and the text behind it at `x + 1.1 * high`. `shown` is how clear it is. First the news, and then the signs on a piece of paper of their own: the news goes under them. `over`: underline it, and show a hand.
- A click on the line: `ticker.Click(x, ask)` gives an `Act`, as every button does.
- `seconds` are real ones. The news also runs while the game is paused.
- Texts are translated and in the style of the player already.

**Check:** the line runs without jerks at 60 pictures a second; a click on an accident flies there; F5 shows "Saving"; the pause key shows "Paused"; the switch in "Your choices"; no line when there is no news.
