# Achievements

Twenty-four medals, most of them in bronze, silver and gold: 66 steps. Code: `rvui/medals.h`, `Ui/src/medals.cpp`. Window `Medals` (225), test `ui_annals`. Unlike the history book ([windows.md](windows.md), "The history book") they belong to the player, not to a company or a saved game.

## For the game

1. `FeatsOf(world, company)` says how far the player's company is. `ARvWorld` makes it with the other books, on the thread of the rules.
2. `Earn(reached, taste, &notes)` once in a while. It writes new medals into `Taste::medals`, which the game keeps with the rest of what the player likes ([likes.md](likes.md)): lines `medal = which level year company`. When it says yes, save them, play a sound and show `MedalPage(note, look, kit)` for each note.
3. In the main menu there is no world: `MakeMedals(shelf, ask)` shows the same window without the company.

## Choices, so that they can be changed

- Nothing is earned where money means nothing: after using the sandbox, in Creative, and with unlimited money. The window says why.
- Amounts of money rise with the prices of the years, as all costs do. Borrowed money does not count as money in the bank, and a profit counts when its year is over.
- A level never goes down again. A medal with one step is gold at once.
- "First on the line", "Takeover", "Great works", "Founder" and "The whole story" count in the history of the company. So they also count what it did before this version, as far as the last news of an old save goes.
- "Safe journey" counts the years since the last accident, and only with ten vehicles or more.
- The lessons count wherever they were finished.
- Playing together, everybody in a company earns its medals on their own computer.
- They stay on the computer. A shop such as Steam can take `Taste::medals` later: the number of a medal (its place in `Feats()`) never changes, so add new ones at the end.

## Another medal

One line in `Feats()`, one number in `FeatsOf`, and its Dutch. With a 25th the last group gets longer; the window makes rows of eight.
